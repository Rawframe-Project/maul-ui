# Layout

The host writes sizes, flex fields and edges, and reads back rectangles. The solver has to give the same rectangles on every platform, agree with a reference anyone can check, and do no work for a tree that did not change. The reference is the browser: the solver implements CSS Flexible Box Layout Level 1 for the properties Maul UI has, with CSS's initial values as defaults. A difference from Chrome is a defect unless this page names it.

## Contents

- [The model](#the-model)
- [Sizes and lines](#sizes-and-lines)
- [Aspect ratio](#aspect-ratio)
- [Absolute nodes](#absolute-nodes)
- [Baselines](#baselines)
- [Right to left and the safe area](#right-to-left-and-the-safe-area)
- [Measurement and caching](#measurement-and-caching)
- [Conformance](#conformance)
- [Where it parts from Chrome](#where-it-parts-from-chrome)

## The model

Every node is a flex container and every box is a border box. Defaults are CSS's: a row, grow 0, shrink 1, an automatic basis and sizes, `align-items: stretch`, `justify-content: flex-start`.

A size, minimum, maximum or basis is automatic, or `scale x parent content extent + offset`, which is CSS's `calc(scale * 100% + offset)` (Scale+Offset, as Roblox's `UDim`). Against an indefinite extent a value with a scale is automatic, and a value without one is a plain length. Padding, border, margin and gap are lengths.

A root lays out in the space the host gives. An automatic width fits its content within that space, as fit-content does, and an automatic height is its content's height. The free height limits nothing in the root: its content is asked at an open height, as in browsers, and only percentages and a height the root's style gives read it.

A column offers its content no more width than its own maximum, so a larger space gives the same answer, and content that wraps ends its lines where the box ends.

Results are unrounded binary32 logical units relative to the parent's border box. Snapping to device pixels happens in the draw list, per command kind ([Draw list](draw-list.md#snapping)), so layout stays independent of the device scale.

The solver is split by concern: [flex.c](../../src/flex.c) runs CSS Flexbox's section 9 for a container's in-flow children, [flex_item.c](../../src/flex_item.c) sizes one item, [flex_resolve.c](../../src/flex_resolve.c) resolves flexible lengths, [absolute.c](../../src/absolute.c) places absolute nodes, and [solve.c](../../src/solve.c) answers sizing queries from a node's cache or computes them. Algorithms reach their children only through `solve`, so the modules that size a node and the ones that call back into it do not include each other.

## Sizes and lines

- The automatic minimum of a flex item is CSS Flexbox's section 4.5 content-based minimum. It costs a min-content pass per item, so an item whose flex base size is its content or its definite size, neither ever below it, computes it only when its line shrinks. An item with no children and no host content needs no pass: its min-content size is its padding and border within its limits, as the solver sizes such a leaf.
- A wrapping container collects children into lines by their outer hypothetical sizes and the gap, resolves flexible lengths per line, and places the lines by `align-content` (stretch by default, as CSS's `normal`). A container that does not wrap has one line as large as its inner cross size. When that size is exact, a stretched item without a ratio takes it and is not laid out for its hypothetical cross size (CSS Flexbox section 9.4 steps 7, 8 and 11), which nothing would read: a list of rows in a column is then sized once for its height and laid out once, not asked its fit-content width first.
- Flexible lengths are resolved by the loop of CSS Flexbox section 9.7. Its float sums carry a relative slack, so a clamp within rounding of a limit violates nothing, as browsers' fixed-point sums find. Each pass freezes at least one item, so a line of n items takes at most n passes. A pass whose total violation exceeds the line's slack, while every clamp lies within its own item's slack, freezes all of them. This is a base so large that its float steps are wider than the line.
- At its narrowest, a wrapping container is as wide as its widest child. A wrapping column whose height is its content's breaks its lines only at its maximum height. A wrapping column of open width is as wide as its lines' contributions, each item's width with its height left open.
- Automatic margins on flex items take positive free space before `justify-content`. On the cross axis they center or push an item, which is then not stretched. On overflow the start margin is zero.
- `space-around` and `space-evenly` pack at the start when the children overflow, as CSS Box Alignment's safe fallback does. `space-between` always does.
- A scroll container's automatic minimum is 0, as CSS's, and its extent is measured as the furthest end of its children ([Scrolling and lists](scrolling.md)).

## Aspect ratio

A node's ratio (width over height of its border box) turns a definite size on one axis into the other, within that axis's limits.

- A flex item with a definite cross size takes its flex base size from it (CSS Flexbox 9.2.3 B).
- An item whose main size flexes takes its cross size from the flexed size.
- On the axis the ratio gives, an automatic minimum is the content's min-content size, so the ratio never crushes content (CSS Sizing 4).
- A size that came through the ratio does not count as a specified size for a flex item's automatic minimum.

Ratios meet stretching, percentages and limits in ways the specification leaves to engines. The corpus records each case where Chrome and Firefox agree, and the solver follows them. Where the two engines part, the solver may follow either, and the fixture says which.

## Absolute nodes

An absolute node takes no part in its parent's flex layout or size. Its Scale+Offset insets and sizes resolve against the parent's padding box, CSS's containing block.

- Both insets of an axis stretch an automatic size between them.
- Otherwise the width is fit-content and the height is the content's.
- With no inset the node sits where it would as the parent's only flex item.
- Automatic margins center it between two insets.

Its anchor point then moves it back by that fraction of its own size, as Roblox's `AnchorPoint` and a CSS `translate` do. In-flow nodes ignore the anchor.

## Baselines

Children aligned by `baseline` in a row share their line's baseline, flush as a group with the line's cross start (its bottom under `wrap-reverse`), and the line holds their largest ascent and descent. In a column the cross axis is the inline axis, so `baseline` is `start`, as it is for an absolute node.

A node's first baseline is its host content's, from the baseline function the layout input names. A container's comes from its first line: from that line's baseline-aligned children if it has any, else from its child first in the container's direction (the last when reversed), as Chrome reads CSS Flexbox section 8.5. A node without one has the bottom of its border box, as CSS synthesizes it. Baselines are found where a line needs them and not cached.

## Right to left and the safe area

A node's direction is inherit (the default), left to right or right to left. A root that inherits is left to right. Every edge, inset and the anchor's x are logical. The solver lays each container out with start on the left and mirrors its children's horizontal positions when it is right to left.

The inherited direction travels in a node's sizing input, and a node's last full layout records the direction it was done in. A change on an ancestor therefore lays out again exactly the inheriting nodes. Sizes depend on direction only through the safe area, and the size cache keys on it.

The host gives the surface's safe-area insets with the space (`muiLayoutInput`), physical as platforms report them. A node names the logical edges (`safeArea`) whose padding is at least the inset on the physical side each falls on, as CSS's `max(env(safe-area-inset-left), ...)` and Flutter's `SafeArea` pad: where content meets the surface's edge, a bar's background reaches the edge while its content does not. Nothing is consumed, so a node below one that asks pads again. New insets are noted on every node that names an edge, in the other roots and in detached subtrees too, as the context keeps only the insets last given and a later layout with the same ones would not find them new. A root's next layout turns the notes below it into requests. A note alone owes nothing, so two surfaces with different insets both come to rest. The solver keeps the padding it computes beside the authored one, which stays the style's. Content boxes, scroll extents, virtual lists and ranges read the computed padding.

## Measurement and caching

Host content is measured by the measure function the layout input names, called only inside `muiNode_ComputeLayout` and only for nodes marked as host content. Results are cached per node until the node, a descendant or its content changes ([layout_node.h](../../src/layout_node.h)). An answer of NaN, or a baseline of +infinity, is content that could not be measured now: the solver counts it and flags the node, which is sized as empty. Once the layout ends, each flagged node is marked as if its content changed, so the next layout measures it again, and `muiNode_ComputeLayout` answers `mui_errorCapacity`. Marking waits for the end because a change bounded below the root is laid out before the layout's own marks are swept, and the subtree is walked only when something could not be measured. A cached size also answers a constraint it provably answers the same way, by the rules Yoga's measure cache uses:

- an exact size equal to an unshrunk result;
- a max-content result that fits;
- a smaller space the result still fits.

An exact height held indefinite, as a column of open height gives its items (CSS Flexbox section 9.8), is answered by an entry asked an open height when the node's height is its content's: the flag changes only what percentages, ratios and the node's own limits read, which keep it from being so. A column's item asked its hypothetical cross size at its flexed height thus finds the answer its base left.

A query with both sizes exact needs no computation, and host content is never measured for one. This includes the final placement: a host lays its content out at the node's rectangle.

A single-line row measured at an exact width and an open height, as a column asks its rows, is then laid out at that width and the height it found. When nothing below it sizes itself from a definite size above it, the final pass places the items as that measure sized them instead of sizing them again ([flex_item.c](../../src/flex_item.c)), provided the row's last flex run was that measure, at the same direction and inner height, every item is a leaf whose height has no limits or an item whose height is a length, neither stretched, and every answer its cache holds fits the line. An item whose height is a length takes the same size in both passes, so percentages inside it resolve against the same size in both and do not count as sizing from above. The final pass would ask the same queries but for the items' heights, at most the line's space instead of open, and an answer that fits that space answers it the same, as the measure function's contract says. A leaf whose cache replaced an answer may have lost one the measure read, so its row is sized again.

A run is bounded by the change ([layout_bound.c](../../src/layout_bound.c)). A parent reads of a child only its answers to the sizing queries it asked, each kept in the child's cache, and its baseline where one is aligned by. A node whose layout was requested is solved again under the queries its cache held. When every answer holds and no baseline is read through it, it is laid out alone at its last size and its parent is left as it is. When one does not, or when the node was empty and is no more, since a parent takes an empty item's smallest size without asking, its parent is cleared and checked the same way, up to the root, which the whole solve then takes. A node whose subtree is unchanged and whose size is the same keeps its children's rectangles without visiting them. A root laid out again in the space it last took, nothing below it owing layout, is not solved at all: the context keeps the last root it solved, that root's space and its size, and solving any other root, which may hold nodes of this one, replaces them. The steps after the solve, virtual lists, scrolling and popups, still run, and each returns at once when its store is empty, as styling does when nothing owes it.

## Conformance

`test/layout/*.txt` holds the fixture corpus: layouts written for Maul UI with Chrome's rectangles, about 1,700 of them. [gen_layout_fixtures.py](../../tools/gen_layout_fixtures.py) turns the corpus into the tables `test_layout_fixtures` runs. With `--oracle` it renders each fixture in headless Chrome through [layout_oracle.mjs](../../tools/layout_oracle.mjs) and writes the rectangles back. Comparisons allow 1/32 unit, twice Chrome's 1/64 pixel step. CI checks that the tables match the corpus and does not run Chrome.

[random_layouts.py](../../tools/random_layouts.py) draws random layouts in the corpus format to compare with Chrome, and reduces one that disagrees to a smallest case, optionally against Firefox too, so a reduction does not slide into a case where the engines themselves disagree. [Development](../operations/development.md#layout-fixtures) gives the procedure.

The cost of following the browser is that the solver carries CSS's subtleties, such as the min-content pass for automatic minimums, and takes no shortcut that would later need a compatibility flag.

## Where it parts from Chrome

Host content that is an image (an `img` in a browser) is laid out as any other host content, since the solver sees a measure function and not what it measures. Chrome and Firefox treat an image apart in three places:

- **A limit on one axis.** In a browser a maximum height also makes an image narrower, and a minimum width also makes it higher. Here the limit moves its own axis alone, except that an image wider than its maximum width is measured again at that width. With the node's `aspectRatio` set to the image's, a limit moves both, as in a browser, for an image without padding or borders (`test/layout/images.txt`).
- **Two opposite insets.** An absolute image with both insets on an axis and an automatic size there is stretched between them, as any box is. A browser keeps the image's size. A program that wants that gives the node its size, or one inset on the axis.
- **A percentage size or maximum.** A browser counts such an image as having no width when it looks for the narrowest its container can be, so the container can shrink below the image. Here the image's own width counts. A program gives the container a width, or gives the image its size in units. Where the container is a flex item of a node that has a width, a minimum width of 0 is enough.
