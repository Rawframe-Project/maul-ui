#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sirac Ozmen
"""Says what a new FreeType or HarfBuzz pin changes, over real fonts and texts.

Builds the library at two commits and compares what each makes of the
same input through the public API (tools/text_pins.c):

- the images of up to 400 glyphs of every font, at 13, 32 and 96 pixels;
- the words of the Universal Declaration of Human Rights in the languages
  below, each word with the spaces beside it, laid out as a text block in
  a few fonts that have its characters. Every paragraph is compared whole
  too, so a change that no single word shows is still told.

The texts come from the repository of the Unicode UDHR project at the
commit below and are kept in the output folder; none is in this one. A
font is any file the folders given hold, so the numbers depend on the
machine: a pull request that moves a pin says which fonts it used.

Usage: compare_text_pins.py OLD NEW [--fonts FOLDER]... [--fonts-per-text N]
                            [--jobs N] [--out FOLDER]

OLD and NEW are commits. Runs on Linux, with CMake, Ninja and the compiler
CC and CXX name (clang-20 and clang++-20 when unset). Writes every
difference to differences.txt in the output folder and exits with 0
whether or not there are any: what changed is for a person to judge.
"""

import argparse
import concurrent.futures
import os
import subprocess
import urllib.request
import xml.etree.ElementTree

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEXTS = "https://raw.githubusercontent.com/eric-muller/udhr/" \
        "e6a1b6f8cb048fba115d6b81bab47875a4eca0d8/data/udhr/udhr_{}.xml"
LANGUAGES = """amh arb ben bod bul chr_cased cmn_hans div dzo ell_monotonic
    ell_polytonic eng guj heb hin hye jpn kan kat khk_mong khm kor lao mal mar
    mnw mya nep pan pes_1 pol rus san shn sin tam tel tha tur uig_arab urd vie
    ydd""".split()
FONT_FOLDERS = ["/usr/share/fonts", os.path.join(ROOT, "test", "fonts")]


def run(command, **options):
    return subprocess.run(command, check=True, **options)


def build(commit, folder):
    """Builds the library at a commit, and the tool of this checkout with it."""
    source, tree = os.path.join(folder, "source"), os.path.join(folder, "build")
    if not os.path.isdir(source):
        run(["git", "-C", ROOT, "worktree", "add", "--force", "--detach", source, commit],
            stdout=subprocess.DEVNULL)
    run(["git", "-C", source, "checkout", "--quiet", "--detach", commit])
    cc, cxx = os.environ.get("CC", "clang-20"), os.environ.get("CXX", "clang++-20")
    with open(os.path.join(folder, "build.log"), "w", encoding="utf-8") as log:
        run(["cmake", "-S", source, "-B", tree, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
             f"-DCMAKE_C_COMPILER={cc}", f"-DCMAKE_CXX_COMPILER={cxx}",
             "-DMAUL_UI_BUILD_TESTS=OFF", "-DMAUL_UI_BUILD_BENCH=OFF"], stdout=log, stderr=log)
        run(["cmake", "--build", tree], stdout=log, stderr=log)
    item, program = os.path.join(tree, "text_pins.o"), os.path.join(tree, "text_pins")
    run([cc, "-std=c17", "-O2", "-I", os.path.join(source, "include"), "-c",
         os.path.join(ROOT, "tools", "text_pins.c"), "-o", item])
    archives = [os.path.join(top, name) for top, _, names in os.walk(tree) for name in names
                if name.endswith(".a")]
    run([cxx, item, "-Wl,--start-group", *archives, "-Wl,--end-group", "-lm", "-o", program])
    return program


def texts(folder):
    """The texts as files of one paragraph a line, fetched once."""
    os.makedirs(folder, exist_ok=True)
    paths = []
    for language in LANGUAGES:
        path = os.path.join(folder, language + ".txt")
        if not os.path.exists(path):
            with urllib.request.urlopen(TEXTS.format(language), timeout=60) as answer:
                tree = xml.etree.ElementTree.fromstring(answer.read())
            lines = [" ".join("".join(element.itertext()).split()) for element in tree.iter()
                     if element.tag.rsplit("}", 1)[-1] in ("para", "title")]
            with open(path, "w", encoding="utf-8", newline="\n") as file:
                file.write("\n".join(line for line in lines if line) + "\n")
        paths.append(path)
    return paths


def fonts(folders):
    found = [os.path.join(top, name) for folder in folders for top, _, names in os.walk(folder)
             for name in names if name.lower().endswith((".ttf", ".otf", ".ttc"))]
    return sorted(found)


def spread(items, count):
    """At most count of the items, evenly over the list."""
    return items if len(items) <= count else [items[i * len(items) // count] for i in range(count)]


def output(command):
    return run(command, stdout=subprocess.PIPE).stdout.decode("utf-8", "replace").split("\n")[:-1]


def keyed(lines):
    """Lines by their first two fields and how often those came before."""
    found, seen = {}, {}
    for line in lines:
        kind, what, result = line.split("\t", 2)
        seen[kind, what] = seen.get((kind, what), 0) + 1
        found[kind, what, seen[kind, what]] = result
    return found


def compare(programs, arguments):
    """Both programs' lines by what they are of: how many of each kind,
    those that differ, as (kind, what, before, after), and the fonts drawn.
    A font only one build accepts has lines from that one alone."""
    before, after = (keyed(output([program, *arguments])) for program in programs)
    counts, differ, drawn = {}, [], set()
    for key in dict.fromkeys([*before, *after]):
        kind, what, _ = key
        if arguments[0] == "images":
            drawn.add(kind)
            what, kind = f"{os.path.basename(kind)} {what}", "image"
        counts[kind] = counts.get(kind, 0) + 1
        was, now = before.get(key, "nothing"), after.get(key, "nothing")
        if was != now:
            differ.append((kind, what, was, now))
    return counts, differ, drawn


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("old")
    parser.add_argument("new")
    parser.add_argument("--fonts", action="append")
    parser.add_argument("--fonts-per-text", type=int, default=4)
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--out", default=os.path.join(ROOT, "out", "text-pins"))
    options = parser.parse_args()
    programs = [build(commit, os.path.join(options.out, name))
                for name, commit in (("old", options.old), ("new", options.new))]
    text_paths = texts(os.path.join(options.out, "texts"))
    font_paths = fonts(options.fonts or FONT_FOLDERS)
    parts = [part for part in (font_paths[i::32] for i in range(32)) if part]
    with concurrent.futures.ThreadPoolExecutor(options.jobs) as pool:
        covered = [line.split("\t") for lines in
                   pool.map(lambda part: output([programs[0], "covers", *text_paths, "--", *part]),
                            parts) for line in lines]
        pairs = [(text, font) for text in text_paths
                 for font in spread(sorted(f for t, f in covered if t == text),
                                    options.fonts_per_text)]
        jobs = [["images", *part] for part in parts] + [["words", *pair] for pair in pairs]
        results = list(pool.map(lambda job: compare(programs, job), jobs))
    totals = {}
    with open(os.path.join(options.out, "differences.txt"), "w", encoding="utf-8") as file:
        for job, (counts, differ, _) in zip(jobs, results):
            for kind, count in counts.items():
                total = totals.setdefault(kind, [0, 0])
                total[0] += count
                total[1] += sum(1 for item in differ if item[0] == kind)
            where = " ".join(os.path.basename(path) for path in job[1:]) if job[0] == "words" else ""
            for item in differ:
                file.write("\t".join((where, *item)) + "\n")
    bare = [os.path.basename(text) for text in text_paths if text not in {t for t, _ in pairs}]
    drawn = set().union(*(fonts_drawn for _, _, fonts_drawn in results))
    print(f"{len(drawn)} of {len(font_paths)} fonts drawn; {len(text_paths) - len(bare)} texts in "
          f"{len(pairs)} pairs of text and font")
    if bare:
        print("no font has: " + " ".join(bare))
    for kind, (count, changed) in sorted(totals.items()):
        print(f"{count} {kind}s, {changed} differ")
    print("each is in " + os.path.join(options.out, "differences.txt"))


if __name__ == "__main__":
    main()
