# Performance

How fast Maul UI does its work next to the libraries a program would otherwise use for the same work, and the targets it holds itself to. `bench/` measures the library against its own baseline ([Development](development.md#benchmarks-and-size)); `tools/compare/` measures it against its rivals.

- [What is compared](#what-is-compared)
- [Running the comparison](#running-the-comparison)
- [Results](#results)
- [Targets](#targets)

## What is compared

| Work | Maul UI | Rivals |
|---|---|---|
| Layout | `muiNode_ComputeLayout` | Yoga 3.2.2, retained and incremental as Maul UI is; Clay 0.14, which declares and lays out the whole tree every frame |
| Text | a text block laid out by `muiMeasureText`: fonts found, bidirectional text ordered, shaped and broken into lines | `hb_shape` of HarfBuzz 14.5.1, the version Maul UI pins, on the same paragraph as one buffer |
| A whole frame | `muiNode_ComputeLayout` and `muiNode_BuildDrawList`, text as glyph runs | Clay 0.14; Dear ImGui 1.93.0, immediate mode, into its draw lists; RmlUi 6.3, retained, HTML and CSS-like, into the geometry its render interface is given |

Every rival is fetched at a fixed commit in `tools/compare/CMakeLists.txt` and built from source in Release: Yoga with its own CMake file and flags (`-O2`), Clay's single header compiled into the harness. Maul UI is built from the checkout as it ships, with floating-point contraction off.

A scene is a tree written once, and each library builds it its own way:

- **list**: a column of 1,000 rows, each an icon, a label of measured text, a spacer that grows and a badge, centered in the row: 5,001 nodes.
- **deep**: eight levels of three children, rows and columns in turn, each sized by its content, with leaves of fixed sizes: 3,280 nodes.
- **wrap**: 2,000 boxes of varied sizes in a row that wraps: 2,001 nodes. Clay has no wrapping, so it is Maul UI and Yoga alone.

Text is measured by the same function in every library, 7 units a character and 16 tall, so the scenes time layout and not a font. Yoga runs with the web's defaults and without rounding to its pixel grid, so that the three follow the same rules. Before it times anything, the comparison lays every scene out in each library, then resizes and edits it, and checks that every node's rectangle is the same in all of them: timings of different results compare nothing.

### Layout

The retained libraries are timed on four steps: **build** makes the tree, lays it out and frees it; **resize** changes the root's width; **edit** changes one label's text, or one leaf's width; **static** changes nothing. Clay has one step, **frame**, which declares and lays out the whole tree whatever changed: that is its cost for each of the four. Each step is timed as the best of five runs of about 0.2 s after a warm-up, and its instructions counted by callgrind over ten steps.

### Text

Three paragraphs of about 2,000 bytes each: Latin words in Liberation Sans (from the test fonts), Arabic in Noto Sans Arabic and Japanese in Noto Sans JP (from Google Fonts' repository at a fixed commit, checked by their hash), at size 16. Maul UI lays each out in a node 600 wide. HarfBuzz is built from the same archive as Maul UI's, but as HarfBuzz builds itself, with its own Unicode data; the two define the same symbols, so each is a program of its own (`compare_text`, `compare_harfbuzz`). Before it times anything, the comparison lays each paragraph out on one line in Maul UI and shapes it with HarfBuzz, and checks that every glyph is the same, at the same place to 0.05 units.

Maul UI is timed on three steps: **shape** gives the block the script's other paragraph, so all of it is analyzed, shaped and broken again; **width** changes the node's width, to one of 97 widths in turn, which breaks the lines again without shaping; **edit** types one letter in the middle of the paragraph, or takes it out again. HarfBuzz has one, **shape**: it breaks no lines, orders no bidirectional text and picks no fonts, so it is the least that laying out a paragraph can cost.

### A whole frame

A dashboard of twelve panels, four in each of three lines, each 300 wide with a title and 30 rows: an icon of 16 by 16, a label of one or two words, a spacer that grows, a value and a bar 80 by 6 with its fill. 2,548 nodes in Maul UI, 732 texts in Liberation Sans at 14. Each library draws it its own way:

- **Maul UI** lays it out with flexbox and builds its draw list, its text shaped and placed as glyph runs.
- **Clay** declares and lays it out whole into render commands. Its text commands are strings, which a renderer has still to turn into glyphs, and it measures text by a table of advances without kerning, as a host gives it, so its frame does less than the others'.
- **Dear ImGui** draws each panel as a window at its place, a row as its icon, label, value and a progress bar, into its draw lists of vertices, with its glyphs from its own atlas and no shaping. Its renderer side marks the textures it asks for as made.
- **RmlUi** loads the dashboard as a document whose RCSS lays it out with flexbox, as Maul UI does, then updates and renders it into geometry, with its FreeType font engine on the FreeType Maul UI builds. Its render interface draws nothing.

The retained libraries, Maul UI and RmlUi, are timed on three steps: **build** makes the dashboard, draws its first frame and frees it; **static** draws a frame with nothing changed; **change** gives 50 rows, spread over the panels, a new value and fill, then draws a frame. Clay and Dear ImGui have one, **frame**, which is their cost whatever changed. Before timing, the comparison draws the dashboard once in each and checks that each drew every label: every glyph in Maul UI's draw list (spaces too, which it places), a text command a label in Clay's, a textured quad a glyph in Dear ImGui's, and at least four vertices a glyph in RmlUi's geometry.

## Running the comparison

```sh
tools/compare/run.sh             # every case; writes out/compare/results.txt
tools/compare/run.sh 'frame'     # the cases whose name matches
```

It runs on Linux (on Windows, in the workspace's WSL distribution through its `tools/linux.sh`) with clang 20, and needs `valgrind`. Run it on a quiet machine, through the workspace's heavy-job wrapper. Timings are never a CI gate, and CI does not build `tools/compare/`.

## Results

Recorded on an AMD Ryzen 9 9950X, Ubuntu 24.04 under WSL 2, clang 20, Release, while other jobs ran on the machine: times moved by up to 50 % between runs, instruction counts did not move. Each cell is the time of one step and its instructions. A ratio is Maul UI's instructions over the fastest rival's for the same work in the same run, so above 1 means Maul UI does more.

| Scene, step | Maul UI | Yoga | Clay, a frame | Ratio |
|---|---|---|---|---|
| list, build | 1,226 us, 29.5 M | 2,793 us, 71.6 M | 389 us, 7.16 M | 4.12 |
| list, resize | 365 us, 9.86 M | 1,064 us, 28.4 M | 389 us, 7.16 M | 1.38 |
| list, edit | 5.34 us, 33.4 k | 154 us, 4.90 M | 389 us, 7.16 M | 0.007 |
| list, static | 0.036 us, 1,024 | 0.024 us, 617 | 389 us, 7.16 M | 1.66 |
| deep, build | 1,101 us, 25.7 M | 9,870 us, 241 M | 292 us, 4.67 M | 5.50 |
| deep, resize | 0.344 us, 7,671 | 10.0 us, 184 k | 292 us, 4.67 M | 0.04 |
| deep, edit | 1.38 us, 33.6 k | 200 us, 2.86 M | 292 us, 4.67 M | 0.01 |
| deep, static | 0.038 us, 1,024 | 0.029 us, 612 | 292 us, 4.67 M | 1.67 |
| wrap, build | 597 us, 9.04 M | 1,326 us, 33.4 M | | 0.27 |
| wrap, resize | 182 us, 3.53 M | 662 us, 14.5 M | | 0.24 |
| wrap, edit | 204 us, 3.53 M | 722 us, 14.4 M | | 0.25 |
| wrap, static | 0.057 us, 1,024 | 0.034 us, 617 | | 1.66 |

| Paragraph, step | Maul UI | `hb_shape` | Ratio |
|---|---|---|---|
| Latin, shape | 80.9 us, 1.59 M | 44.6 us, 751 k | 2.12 |
| Latin, width | 1.58 us, 29.4 k | | |
| Latin, edit | 42.0 us, 1.01 M | | 1.35 |
| Arabic, shape | 197 us, 3.38 M | 186 us, 2.05 M | 1.65 |
| Arabic, width | 0.93 us, 16.4 k | | |
| Arabic, edit | 61.0 us, 1.55 M | | 0.76 |
| Japanese, shape | 150 us, 2.62 M | 23.2 us, 354 k | 7.39 |
| Japanese, width | 1.53 us, 29.7 k | | |
| Japanese, edit | 44.5 us, 1.01 M | | 2.86 |

An edit's ratio is over `hb_shape` of the whole paragraph, since HarfBuzz alone can only shape it again. Maul UI's text rows are those of release 1.3.9, with its paragraph analysis finding breaks and script runs in one pass (#500), an edit shaping again only a window around it (#498's first step, #505) and Maul Unicode 1.3.2 (#506), measured on #506's head, whose tree is the release's. Release 1.3.8 counted 3.02, 4.09 and 3.33 M for new text and 3.08, 4.15 and 3.32 M for an edit. `hb_shape`'s rows are those of the first run.

| Dashboard, step | Maul UI | RmlUi | Clay, a frame | Dear ImGui, a frame | Ratio |
|---|---|---|---|---|---|
| build | 3.10 ms, 41.2 M | 43.8 ms, 567.7 M | 289 us, 3.37 M | 128 us, 1.86 M | 22.1 |
| static | 0.061 us, 1,232 | 230 us, 4.08 M | 289 us, 3.37 M | 128 us, 1.86 M | 0.0007 |
| change | 228 us, 4.12 M | 31.0 ms, 379.6 M | 289 us, 3.37 M | 128 us, 1.86 M | 2.22 |

A dashboard's ratio is over Dear ImGui's frame, the fastest rival's for every step. A static frame costs Maul UI a constant 1,232 instructions; RmlUi renders its whole document again. In a changed frame, Maul UI's text is cheap (0.53 M measuring the 50 values, 0.18 M setting them) and laying the panels they reach out again is most of it (3.28 M).

In the deep scene nothing below the root depends on its width, so a resize lays out the root alone; Yoga visits more of the tree to learn that. One box's width in a wrapping row breaks its lines again, so the wrap scene's edit is a whole layout in both libraries.

The layout and dashboard rows are measured with a stretched item in a single line of an exact cross size not laid out for its hypothetical cross size, which nothing reads (#493's first step). Before it, on the same machine, the list built in 41.7 M and edited a label in 1.91 M, as every row was first asked its fit-content width, and the dashboard built in 55.3 M and changed in 6.12 M; the deep and wrap scenes take no such step and do some 1 % more for the check.

## Targets

Maul UI aims to be no slower than the fastest rival doing the same work on the same machine, counted in instructions, which do not move with the machine's load.

| Target | Met | Issue |
|---|---|---|
| Building a tree and laying it out no slower than a Clay frame of it | No (4.12, 5.50) | [#493](https://github.com/Rawframe-Project/maul-ui/issues/493) |
| Laying a whole tree out again no slower than a Clay frame | No (1.38) | [#494](https://github.com/Rawframe-Project/maul-ui/issues/494) |
| An edit no slower than Yoga's or a Clay frame | Yes (0.007, 0.01, 0.25) | |
| A static layout no slower than Yoga's | No (1.66) | [#495](https://github.com/Rawframe-Project/maul-ui/issues/495) |
| Building and laying out a wrapping row no slower than Yoga | Yes (0.27, 0.24) | |
| New text laid out at no more than twice `hb_shape` on the same paragraph | Arabic only (2.12, 1.65, 7.39) | [#497](https://github.com/Rawframe-Project/maul-ui/issues/497) |
| A typed letter under a tenth of laying the paragraph out from new text | No (0.64, 0.46, 0.39) | [#498](https://github.com/Rawframe-Project/maul-ui/issues/498) |
| A static frame of the dashboard no slower than Dear ImGui's frame | Yes (0.0007) | |
| A frame with 50 rows changed no slower than Dear ImGui's frame | No (2.22) | [#502](https://github.com/Rawframe-Project/maul-ui/issues/502) |
| Building the dashboard and its first frame no slower than Dear ImGui's frame | No (22.1) | [#493](https://github.com/Rawframe-Project/maul-ui/issues/493) |

When a change moves a row, run `tools/compare/run.sh` for its cases, quote both runs in the pull request, and record the row here.
