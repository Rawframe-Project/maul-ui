#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sirac Ozmen
#
# Random layouts against Chrome, a development tool
# beside gen_layout_fixtures.py.
#
# "generate SEED COUNT" prints COUNT random fixtures drawn from SEED in the
# corpus format: trees up to three levels deep, at most three children a
# node, most keys the corpus knows; --wide adds scaled dimensions with an
# offset, automatic margins, baseline alignment and anchors, under names
# random_<seed>w_<n>, leaving the default draws as they were; --words
# draws the --wide layouts again, some host content made words that wrap
# (from a stream of its own, so the layouts are otherwise the same),
# under names random_<seed>t_<n>; --deep draws word layouts in trees up
# to five levels deep and four children a node, leaves only after 40
# nodes (55 at most, under the fixture test's 64), under names
# random_<seed>d_<n>; --reach draws the --deep layouts again with what
# the other draws never try, fractional grow and shrink factors,
# negative margins and insets as scaled dimensions (from a stream of its
# own, so the trees are otherwise the same), under names
# random_<seed>r_<n>; --scroll draws the --reach layouts again with some
# nodes scroll containers (from a stream of its own again), under names
# random_<seed>s_<n>; --placed draws the --reach layouts again with some
# items made absolute and given insets, ratios, limits, padding and
# borders far more often (from a stream of its own again), under names
# random_<seed>p_<n>; --ratio draws the --reach layouts again with some
# in-flow items given a ratio, with the sizes, percentages, limits, bases
# and alignments a ratio meets, far more often (from a stream of its own
# again), under names random_<seed>a_<n>; --limits draws the --reach
# layouts again with minimum and maximum sizes, percentages among them,
# on many in-flow items, with bases beside them and some containers made
# wrapping columns (from a stream of its own again), under names
# random_<seed>l_<n>; --spaces draws the --deep layouts again in spaces
# from a narrow phone's to a wide screen's, and smaller, most roots sized
# by their content, under names random_<seed>x_<n>; --text draws the
# --spaces layouts again with content made words of different lengths,
# many with minimum and maximum widths, under names random_<seed>u_<n>;
# --images draws them again with content made images, many with sizes and
# limits, under names random_<seed>i_<n> (each from a stream of its
# own). Put them in a file under test/layout/, render it with gen_layout_fixtures.py
# --oracle and run test_layout_fixtures to see which part from Chrome; the
# ones that agree may stay in the corpus.
#
# "reduce FILE NAME" shrinks fixture NAME of corpus file FILE, which parts
# from Chrome, to a smallest case that still does. It copies the tree's
# tracked files to a temporary directory, builds the fixture test there,
# and drops subtrees and keys while Chrome and the library still part,
# rendering each round's candidates in one Chrome call. Only the nodes
# and numbers that part in the case count: a candidate is kept while
# one of them (a node known by its place in the case, and the same
# number of its rectangle or extent) still parts, so that a reduction
# does not slide to another parting. It prints the reduced fixture with
# Chrome's rectangles and the library's answers.
# With --firefox it renders each round in that Firefox executable too
# and keeps a candidate only while a node where Chrome and Firefox agree
# parts from the library: where the engines part, the library may follow
# either, and a reduction against Chrome alone can slide into such a
# case.
#
# Both need what --oracle needs: Node and puppeteer (MUI_NODE_MODULES);
# reduce also needs CMake and a C23 compiler (CC names one if the default
# is older).
#
# usage: random_layouts.py generate SEED COUNT
#            [--wide | --words | --deep | --reach | --scroll | --placed | --ratio
#             | --limits | --spaces | --text | --images]
#        random_layouts.py reduce FILE NAME [--firefox EXECUTABLE]

import os
import random
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def call(args, **options):
    """Runs a command; on failure, exits with its output."""
    result = subprocess.run(args, capture_output=True, text=True, **options)
    if result.returncode != 0:
        sys.exit(f"random layouts: {' '.join(args)} failed:\n{result.stdout}{result.stderr}")
    return result.stdout


class Generator:
    """Draws fixtures; a seed always draws the same ones."""

    def __init__(self, seed, wide=False, words=False, deep=False, reach=False, scroll=False,
                 placed=False, ratio=False, limits=False, spaces=False, text=False,
                 images=False):
        reach = reach or scroll or placed or ratio or limits
        spaces = spaces or text or images
        deep = deep or reach or spaces
        self.rng = random.Random(seed)
        # Wide draws add keys the default leaves out; the default's draws
        # stay as they were, so its seeds keep their layouts.
        self.wide = wide or words or deep
        # Words come from a stream of their own: a seed's word layouts are
        # its wide ones, some content wrapping.
        self.words = random.Random(seed ^ 0x5A5A5A5A) if words or deep else None
        # (levels, children a node, nodes before only leaves): past the
        # last, each open container (one a level) adds three leaves at most.
        self.shape = (5, 4, 40) if deep else (3, 3, None)
        self.nodes = 0
        # Reach draws come from a stream of their own too: a seed's reach
        # layouts are its deep ones, some keys replaced.
        self.reach = random.Random(seed ^ 0x3C3C3C3C) if reach else None
        # So do scroll draws: a seed's scroll layouts are its reach ones,
        # some nodes scroll containers.
        self.scroll = random.Random(seed ^ 0x69696969) if scroll else None
        # And placed draws: a seed's placed layouts are its reach ones,
        # some items absolute boxes with the keys that size them.
        self.placed = random.Random(seed ^ 0x2D2D2D2D) if placed else None
        # And ratio draws: a seed's ratio layouts are its reach ones, some
        # in-flow items given a ratio and what it meets.
        self.ratio = random.Random(seed ^ 0x52415449) if ratio else None
        # And limits draws: a seed's limits layouts are its reach ones,
        # many in-flow items given minimum and maximum sizes.
        self.limits = random.Random(seed ^ 0x4C494D53) if limits else None
        # And space, text and image draws: a seed's space layouts are its
        # deep ones, and its text and image layouts those with other content.
        self.spaces = random.Random(seed ^ 0x53504143) if spaces else None
        self.text = random.Random(seed ^ 0x54455854) if text else None
        self.images = random.Random(seed ^ 0x494D4147) if images else None

    def available(self):
        """The space a fixture is laid out in."""
        if not self.spaces:
            return "500x400"
        return (f"{self.spaces.choice([10, 40, 90, 163, 240, 320, 390, 768, 1440, 3840])}x"
                f"{self.spaces.choice([10, 60, 200, 320, 600, 844, 1080, 2160])}")

    def opening(self, keys):
        """A root's keys, most often without its sizes, so that the space
        gives them, and then with a maximum now and then."""
        s = self.spaces
        dropped = {key for key in ("width", "height") if s.random() < 0.75}
        kept = [key for key in keys if key.split("=", 1)[0] not in dropped | {"aspect"}]
        names = {key.split("=", 1)[0] for key in kept}
        for limit in ("max-width", "max-height"):
            if limit not in names and s.random() < 0.2:
                kept.append(f"{limit}={s.choice(['50', '161', '300', '75%', '100%-20'])}")
        return kept

    def hosting(self, keys):
        """Keys with a leaf's content made words or an image, with the
        sizes and limits that meet it."""
        h = self.text or self.images
        if h is None or not any(key.startswith("content=") for key in keys) or h.random() < 0.2:
            return keys
        replace = {}
        # An image has no percentages: CSS lets one shrink to nothing in its
        # container's narrowest width, which the library, asking a measure
        # function, cannot know to do.
        shares = ["50%", "75%"] if self.text else []
        if self.text:
            words = [h.choice([5, 10, 20, 30, 50, 90, 140]) for _ in range(h.randint(2, 8))]
            replace["content"] = f"{'+'.join(map(str, words))}x{h.choice([10, 16])}"
        else:
            replace["image"] = h.choice(["100x80", "40x40", "30x120", "200x50", "16x16"])
        for limit, chance in (("min-width", 0.15), ("max-width", 0.5), ("min-height", 0.1),
                              ("max-height", 0.15)):
            if h.random() < chance:
                replace[limit] = h.choice(["10", "40", "100", "150"] + shares)
        for size, chance in (("width", 0.2), ("height", 0.2)):
            if self.images and h.random() < chance:
                replace[size] = h.choice(["20", "50", "120"])
        dropped = set(replace) | {"content", "aspect", "scroll"}
        dropped |= {"width", "height"} if h.random() < 0.7 else set()
        kept = [key for key in keys if key.split("=", 1)[0] not in dropped]
        if self.images:
            kept = [key for key in kept if "%" not in key]
        return kept + [f"{key}={value}" for key, value in replace.items()]

    def reached(self, keys, root):
        """Keys with some replaced by what only the reach draws try."""
        r = self.reach
        replace = {}
        if not root and r.random() < 0.2:
            replace["grow"] = r.choice(["0.25", "0.5", "0.75"])
        if not root and r.random() < 0.15:
            replace["shrink"] = r.choice(["0.25", "0.5"])
        if not root and r.random() < 0.12:
            replace["margin"] = ",".join(r.choice(["-10", "-5", "0", "5"]) for _ in range(4))
        for inset in ("start", "end", "top", "bottom"):
            if any(key.startswith(inset + "=") for key in keys) and r.random() < 0.5:
                replace[inset] = r.choice(["10%", "25%", "50%-10", "100%-20"])
        kept = [key for key in keys if key.split("=", 1)[0] not in replace]
        return kept + [f"{key}={value}" for key, value in replace.items()]

    def placing(self, keys):
        """Keys with an item made absolute, with insets, a ratio, limits,
        padding and a border far more often than the other draws."""
        p = self.placed
        if p.random() >= 0.3:
            return keys
        replace = {"position": "absolute"}
        for inset in ("start", "end", "top", "bottom"):
            if p.random() < 0.5:
                replace[inset] = p.choice(["0", "10", "25%", "50%-10", "100%-20"])
        if p.random() < 0.6:
            replace["aspect"] = p.choice(["0.5", "1", "1.5", "2"])
        for limit in ("min-width", "min-height", "max-width", "max-height"):
            if p.random() < 0.3:
                replace[limit] = p.choice(["0", "3", "10", "40", "50%", "75%"])
        for edge in ("padding", "border"):
            if p.random() < 0.3:
                replace[edge] = p.choice(["2", "7,3,3,0", "0,0,10,10", "30,0,0,0"])
        kept = [key for key in keys if key.split("=", 1)[0] not in replace]
        return kept + [f"{key}={value}" for key, value in replace.items()]

    def ratioing(self, keys):
        """Keys with an item kept in flow and given a ratio, with the sizes,
        percentages, limits, bases and alignments a ratio meets, far more
        often than the other draws."""
        q = self.ratio
        if q.random() >= 0.4:
            return keys
        replace = {"aspect": q.choice(["0.5", "1", "1.5", "2", "3"])}
        for size in ("width", "height"):
            if q.random() < 0.3:
                replace[size] = q.choice(["0", "20", "60", "25%", "50%", "100%", "50%+10"])
        for limit in ("min-width", "min-height", "max-width", "max-height"):
            if q.random() < 0.2:
                replace[limit] = q.choice(["0", "10", "40", "50%", "100%"])
        if q.random() < 0.25:
            replace["basis"] = q.choice(["0", "20", "50%"])
        if q.random() < 0.3:
            replace["align-self"] = q.choice(["stretch", "start", "center", "baseline"])
        dropped = set(replace) | {"position", "start", "end", "top", "bottom", "anchor"}
        kept = [key for key in keys if key.split("=", 1)[0] not in dropped]
        return kept + [f"{key}={value}" for key, value in replace.items()]

    def limiting(self, keys):
        """Keys with an item kept in flow and given minimum and maximum
        sizes, percentages and percentages with an offset among them, and
        a basis beside them, far more often than the other draws."""
        m = self.limits
        if m.random() >= 0.5:
            return keys
        replace = {}
        for limit in ("min-width", "min-height", "max-width", "max-height"):
            if m.random() < 0.35:
                replace[limit] = m.choice(["0", "10", "40", "100", "25%", "50%", "100%",
                                           "50%+10", "100%-5", "75%-20"])
        if m.random() < 0.3:
            replace["basis"] = m.choice(["0", "20", "60", "50%", "100%-10"])
        if m.random() < 0.2:
            replace["height"] = m.choice(["20", "50%", "100%", "50%+10"])
        dropped = set(replace) | {"position", "start", "end", "top", "bottom", "anchor"}
        kept = [key for key in keys if key.split("=", 1)[0] not in dropped]
        return kept + [f"{key}={value}" for key, value in replace.items()]

    def lining(self, keys):
        """Container keys with some made a wrapping column, where limits
        meet the lines they break."""
        m = self.limits
        if m.random() >= 0.3:
            return keys
        replace = {"direction": m.choice(["column", "column-reverse"]),
                   "wrap": m.choice(["wrap", "wrap-reverse"])}
        kept = [key for key in keys if key.split("=", 1)[0] not in replace]
        return kept + [f"{key}={value}" for key, value in replace.items()]

    def dimension(self):
        r = self.rng.random()
        if r < 0.45:
            return None
        if r < 0.8:
            return str(self.rng.choice([0, 10, 20, 30, 40, 60, 80, 120, 150]))
        scale = f"{self.rng.choice([10, 25, 50, 75, 100])}%"
        if self.wide and self.rng.random() < 0.4:
            return scale + self.rng.choice(["+", "-"]) + str(self.rng.choice([5, 10, 20]))
        return scale

    def edges(self):
        if self.rng.random() < 0.6:
            return None
        if self.rng.random() < 0.5:
            return str(self.rng.choice([0, 2, 5, 10]))
        return ",".join(str(self.rng.choice([0, 3, 7])) for _ in range(4))

    def pick(self, chance, key, values):
        return [f"{key}={self.rng.choice(values)}"] if self.rng.random() < chance else []

    def item_keys(self):
        keys = self.pick(0.25, "grow", [0, 1, 2]) + self.pick(0.2, "shrink", [0, 1, 3])
        if self.rng.random() < 0.15:
            basis = self.dimension()
            keys += [f"basis={basis}"] if basis else []
        aligns = ["auto", "stretch", "start", "end", "center"] + (["baseline"] if self.wide else [])
        keys += self.pick(0.2, "align-self", aligns)
        if self.rng.random() < 0.08:
            keys.append("position=absolute")
            for inset in ("start", "end", "top", "bottom"):
                keys += self.pick(0.4, inset, [0, 5, 10, 20])
            if self.wide and self.rng.random() < 0.3:
                keys.append(f"anchor={self.rng.choice([0, 0.5, 1])},{self.rng.choice([0, 0.5, 1])}")
        return keys

    def node(self, depth, root=False):
        """A node and its subtree as (keys, children), depth from the root."""
        keys = []
        for key in ("width", "height"):
            value = self.dimension()
            if root and value is None and self.rng.random() < 0.5:
                value = str(self.rng.choice([200, 300, 400]))
            keys += [f"{key}={value}"] if value else []
        for key in ("min-width", "min-height", "max-width", "max-height"):
            if self.rng.random() < 0.12:
                value = self.dimension()
                keys += [f"{key}={value}"] if value else []
        if not root:
            keys += self.item_keys()
        keys += self.pick(0.12, "aspect", [0.5, 1, 1.5, 2])
        for key in ("margin", "border", "padding"):
            value = self.edges()
            if key == "margin" and self.wide and self.rng.random() < 0.15:
                value = ",".join(self.rng.choice(["auto", "0", "5"]) for _ in range(4))
            if value and not (key == "margin" and root):
                keys.append(f"{key}={value}")
        if self.reach:
            keys = self.reached(keys, root)
        if self.placed and not root:
            keys = self.placing(keys)
        if self.ratio and not root:
            keys = self.ratioing(keys)
        if self.limits and not root:
            keys = self.limiting(keys)
        if self.scroll and self.scroll.random() < 0.15:
            keys.append(f"scroll={self.scroll.choice(['horizontal', 'vertical', 'both'])}")
        if self.spaces and root:
            keys = self.opening(keys)
        levels, _, most = self.shape
        self.nodes += 1
        full = most is not None and self.nodes > most
        if depth >= levels or full or self.rng.random() < (0.35 if depth > 0 else 0.0):
            if self.rng.random() < 0.6:
                width = self.rng.choice([10, 20, 30, 50, 80])
                content = f"content={width}x{self.rng.choice([10, 16, 20, 40])}"
                if self.words and self.words.random() < 0.5:
                    content += f"*{self.words.randint(2, 8)}"
                keys.append(content)
            return self.hosting(keys), []
        return self.container(keys, depth)

    def container(self, keys, depth):
        r = self.rng
        keys = keys + self.pick(0.4, "direction", ["row", "row-reverse", "column", "column-reverse"])
        keys += self.pick(0.3, "wrap", ["nowrap", "wrap", "wrap-reverse"])
        aligns = ["start", "end", "center", "space-between", "space-around", "space-evenly"]
        keys += self.pick(0.3, "justify", aligns)
        items = ["stretch", "start", "end", "center"] + (["baseline"] if self.wide else [])
        keys += self.pick(0.3, "align-items", items)
        keys += self.pick(0.2, "align-content", ["stretch"] + aligns)
        keys += self.pick(0.15, "row-gap", [0, 4, 10]) + self.pick(0.15, "column-gap", [0, 4, 10])
        keys += self.pick(0.1, "dir", ["ltr", "rtl"])
        if self.limits:
            keys = self.lining(keys)
        return keys, [self.node(depth + 1) for _ in range(r.randint(1, self.shape[1]))]


def render(name, available, nodes):
    """A fixture's text from (depth, keys) pairs, rectangles left zero."""
    lines = [f"fixture {name} available={available}"]
    for depth, keys in nodes:
        # A scroll container without content has its extent too.
        names = [key.split("=", 1)[0] for key in keys]
        host = "content" in names or "image" in names
        zeros = " 0 0" if "scroll" in names and not host else ""
        lines.append("  " * depth + " ".join(["node"] + keys) + " => 0 0 0 0" + zeros)
    return "\n".join(lines)


def flatten(tree, depth=0):
    keys, kids = tree
    nodes = [(depth, keys)]
    for kid in kids:
        nodes += flatten(kid, depth + 1)
    return nodes


def generate(seed, count, draws=""):
    generator = Generator(seed, draws == "--wide", draws == "--words", draws == "--deep",
                          draws == "--reach", draws == "--scroll", draws == "--placed",
                          draws == "--ratio", draws == "--limits", draws == "--spaces",
                          draws == "--text", draws == "--images")
    tags = {'--wide': 'w', '--words': 't', '--deep': 'd', '--reach': 'r', '--scroll': 's',
            '--placed': 'p', '--ratio': 'a', '--limits': 'l', '--spaces': 'x', '--text': 'u',
            '--images': 'i'}
    tag = f"{seed}{tags.get(draws, '')}"
    out = [f"# Random layouts, seed {tag} (tools/random_layouts.py).", "# chrome 0", ""]
    for i in range(count):
        generator.nodes = 0
        tree = generator.node(0, root=True)
        out += [render(f"random_{tag}_{i}", generator.available(), flatten(tree)), ""]
    return "\n".join(out)


class Reducer:
    """A copy of the tree with the fixture test built, run on candidates."""

    def __init__(self, work, firefox=None):
        self.firefox = firefox
        self.source = os.path.join(work, "src")
        self.build = os.path.join(work, "build")
        files = call(["git", "-C", ROOT, "ls-files", "-z"]).split("\0")
        for name in filter(None, files):
            target = os.path.join(self.source, name)
            os.makedirs(os.path.dirname(target), exist_ok=True)
            if os.path.isfile(os.path.join(ROOT, name)):
                shutil.copy2(os.path.join(ROOT, name), target)
        self.corpus = os.path.join(self.source, "test", "layout")
        for name in os.listdir(self.corpus):
            os.remove(os.path.join(self.corpus, name))
        self.write([])
        options = ["TEXT", "ATSPI", "ACCESS_TREE", "BUILD_BENCH", "BUILD_SAMPLES"]
        call(["cmake", "-S", self.source, "-B", self.build, "-DCMAKE_BUILD_TYPE=Debug"] +
             [f"-DMAUL_UI_{option}=OFF" for option in options])

    def write(self, candidates, available="500x400"):
        text = ["# chrome 0", ""]
        for i, nodes in enumerate(candidates):
            text += [render(f"cand_{i}", available, [(d, k) for d, k, _ in nodes]), ""]
        with open(os.path.join(self.corpus, "cand.txt"), "w", encoding="utf-8") as f:
            f.write("\n".join(text))

    def render(self, firefox=None):
        """Renders the candidates in Chrome, or in the Firefox executable."""
        env = {k: v for k, v in os.environ.items() if k != "MUI_ORACLE_FIREFOX"}
        if firefox:
            env["MUI_ORACLE_FIREFOX"] = firefox
        tool = os.path.join(self.source, "tools", "gen_layout_fixtures.py")
        call([sys.executable, tool, "--oracle"], cwd=self.source, env=env)

    def run(self, candidates, available):
        """Each candidate's parting numbers as (node, number) pairs, the
        node by its index in the case reduced and the number by its place
        in the node's line, where the library parts from Chrome (with
        Firefox, where Firefox agrees with Chrome), and the output."""
        self.write(candidates, available)
        firefox = {}
        if self.firefox:
            self.render(self.firefox)
            firefox = rendered(os.path.join(self.corpus, "cand.txt"))
        self.render()
        call(["cmake", "--build", self.build, "--target", "test_layout_fixtures"])
        test = os.path.join(self.build, "test_layout_fixtures")
        result = subprocess.run([test], capture_output=True, text=True)
        output = result.stdout + result.stderr
        parting = {}
        for m in re.finditer(r"^cand_(\d+) node (\d+): (got|extent) ([^,]*), Chrome (.*)$",
                             output, re.M):
            index, node = int(m.group(1)), int(m.group(2))
            name, original = f"cand_{index}", candidates[index][node][2]
            got = [float(v) for v in m.group(4).split()]
            chrome = [float(v) for v in m.group(5).split()]
            offset = 0 if m.group(3) == "got" else 4
            if not self.firefox:
                parting.setdefault(index, set()).update(
                    (original, offset + i) for i, (a, b) in enumerate(zip(got, chrome))
                    if abs(a - b) > (1 / 32 if offset == 0 else 1.0))
                continue
            # Extents within a pixel, as the fixture test compares them;
            # rectangles within the engines' rounding. Firefox agrees with
            # Chrome on every number and parts from the library on one.
            numbers = firefox[name][node]
            ff, near = (numbers[:4], 0.05) if m.group(3) == "got" else (numbers[4:], 1.0)
            agrees = len(ff) == len(chrome) and all(abs(a - b) < near for a, b in zip(ff, chrome))
            if agrees:
                parting.setdefault(index, set()).update(
                    (original, offset + i) for i, (a, b) in enumerate(zip(ff, got))
                    if abs(a - b) >= near)
        return parting, output


def rendered(path):
    """Each fixture's rendered numbers in a corpus file, node by node."""
    fixtures = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.startswith("fixture "):
                nodes = fixtures.setdefault(line.split()[1], [])
            elif "=>" in line:
                nodes.append([float(v) for v in line.split("=>")[1].split()])
    return fixtures


def candidates(nodes):
    """Each node's subtree dropped, then each key of each node dropped."""
    for i in range(1, len(nodes)):
        end = i + 1
        while end < len(nodes) and nodes[end][0] > nodes[i][0]:
            end += 1
        yield nodes[:i] + nodes[end:]
    for i, (depth, keys, original) in enumerate(nodes):
        for k in range(len(keys)):
            yield nodes[:i] + [(depth, keys[:k] + keys[k + 1:], original)] + nodes[i + 1:]


def reduce(path, name, firefox=None):
    text = open(path, encoding="utf-8").read()
    match = re.search(r"^fixture " + re.escape(name) + r" available=(\S+)\n(.*?)(?:\n\n|\Z)",
                      text, re.S | re.M)
    if match is None:
        sys.exit(f"random layouts: no fixture {name} in {path}")
    available = match.group(1)
    nodes = []
    for line in match.group(2).splitlines():
        if line.strip().startswith("node"):
            depth = (len(line) - len(line.lstrip(" "))) // 2
            nodes.append((depth, line.split("=>")[0].split()[1:], len(nodes)))
    with tempfile.TemporaryDirectory(prefix="mui-reduce-") as work:
        reducer = Reducer(work, firefox)
        parting, output = reducer.run([nodes], available)
        if 0 not in parting:
            sys.exit(f"random layouts: {name} agrees with Chrome" +
                     (" wherever Firefox does" if firefox else ""))
        # A candidate is kept only while a node that parted in the case
        # still parts: a parting elsewhere would be another case.
        targets = parting[0]
        while True:
            options = list(candidates(nodes))
            parting, _ = reducer.run(options, available) if options else ({}, "")
            kept = [i for i, parted in parting.items() if parted & targets]
            if not kept:
                break
            nodes = options[min(kept)]
        _, output = reducer.run([nodes], available)
        print(open(os.path.join(reducer.corpus, "cand.txt"), encoding="utf-8").read())
        print(output)


def main():
    args = sys.argv[1:]
    draws = ([], ["--wide"], ["--words"], ["--deep"], ["--reach"], ["--scroll"], ["--placed"],
             ["--ratio"], ["--limits"], ["--spaces"], ["--text"], ["--images"])
    if len(args) in (3, 4) and args[0] == "generate" and args[3:] in draws:
        print(generate(int(args[1]), int(args[2]), "".join(args[3:])))
    elif len(args) in (3, 5) and args[0] == "reduce" and args[3:4] in ([], ["--firefox"]):
        reduce(args[1], args[2], args[4] if len(args) == 5 else None)
    else:
        sys.exit("usage: random_layouts.py generate SEED COUNT"
                 " [--wide | --words | --deep | --reach | --scroll | --placed | --ratio"
                 " | --limits | --spaces | --text | --images]"
                 " | reduce FILE NAME [--firefox EXECUTABLE]")


if __name__ == "__main__":
    main()
