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

## Running the comparison

```sh
tools/compare/run.sh             # every case; writes out/compare/results.txt
tools/compare/run.sh 'text'      # the cases whose name matches
```

It runs on Linux (on Windows, in the workspace's WSL distribution through its `tools/linux.sh`) with clang 20, and needs `valgrind`. Run it on a quiet machine, through the workspace's heavy-job wrapper. Timings are never a CI gate, and CI does not build `tools/compare/`.

## Results

Recorded on an AMD Ryzen 9 9950X, Ubuntu 24.04 under WSL 2, clang 20, Release, while other jobs ran on the machine: times moved by up to 50 % between runs, instruction counts did not move. Each cell is the time of one step and its instructions. A ratio is Maul UI's instructions over the fastest rival's for the same work in the same run, so above 1 means Maul UI does more.

| Scene, step | Maul UI | Yoga | Clay, a frame | Ratio |
|---|---|---|---|---|
| list, build | 2,106 us, 41.7 M | 3,167 us, 71.6 M | 418 us, 7.16 M | 5.83 |
| list, resize | 407 us, 10.1 M | 1,207 us, 28.4 M | 418 us, 7.16 M | 1.41 |
| list, edit | 88.2 us, 1.91 M | 171 us, 4.90 M | 418 us, 7.16 M | 0.39 |
| list, static | 0.046 us, 1,024 | 0.025 us, 617 | 418 us, 7.16 M | 1.66 |
| deep, build | 1,160 us, 25.4 M | 10,506 us, 241 M | 248 us, 4.67 M | 5.44 |
| deep, resize | 0.365 us, 7,570 | 9.81 us, 184 k | 248 us, 4.67 M | 0.04 |
| deep, edit | 1.44 us, 33.2 k | 121 us, 2.86 M | 248 us, 4.67 M | 0.01 |
| deep, static | 0.046 us, 1,024 | 0.023 us, 612 | 248 us, 4.67 M | 1.67 |
| wrap, build | 463 us, 9.00 M | 1,024 us, 33.4 M | | 0.27 |
| wrap, resize | 172 us, 3.49 M | 581 us, 14.5 M | | 0.24 |
| wrap, edit | 165 us, 3.49 M | 604 us, 14.4 M | | 0.24 |
| wrap, static | 0.046 us, 1,024 | 0.027 us, 617 | | 1.66 |

| Paragraph, step | Maul UI | `hb_shape` | Ratio |
|---|---|---|---|
| Latin, shape | 191 us, 3.02 M | 44.6 us, 751 k | 4.02 |
| Latin, width | 1.93 us, 29.4 k | | |
| Latin, edit | 214 us, 3.08 M | | 4.10 |
| Arabic, shape | 301 us, 4.09 M | 186 us, 2.05 M | 2.00 |
| Arabic, width | 1.40 us, 16.4 k | | |
| Arabic, edit | 292 us, 4.15 M | | 2.03 |
| Japanese, shape | 223 us, 3.33 M | 23.2 us, 354 k | 9.42 |
| Japanese, width | 2.20 us, 29.7 k | | |
| Japanese, edit | 215 us, 3.32 M | | 9.37 |

An edit's ratio is over `hb_shape` of the whole paragraph, since HarfBuzz alone can only shape it again.

In the deep scene nothing below the root depends on its width, so a resize lays out the root alone; Yoga visits more of the tree to learn that. One box's width in a wrapping row breaks its lines again, so the wrap scene's edit is a whole layout in both libraries.

## Targets

Maul UI aims to be no slower than the fastest rival doing the same work on the same machine, counted in instructions, which do not move with the machine's load.

| Target | Met | Issue |
|---|---|---|
| Building a tree and laying it out no slower than a Clay frame of it | No (5.83, 5.44) | [#493](https://github.com/Rawframe-Project/maul-ui/issues/493) |
| Laying a whole tree out again no slower than a Clay frame | No (1.41) | [#494](https://github.com/Rawframe-Project/maul-ui/issues/494) |
| An edit no slower than Yoga's or a Clay frame | Yes (0.39, 0.01, 0.24) | |
| A static layout no slower than Yoga's | No (1.66) | [#495](https://github.com/Rawframe-Project/maul-ui/issues/495) |
| Building and laying out a wrapping row no slower than Yoga | Yes (0.27, 0.24) | |
| New text laid out at no more than twice `hb_shape` on the same paragraph | Arabic only (4.02, 2.00, 9.42) | [#497](https://github.com/Rawframe-Project/maul-ui/issues/497) |
| A typed letter under a tenth of laying the paragraph out from new text | No (1.02, 1.02, 0.99) | [#498](https://github.com/Rawframe-Project/maul-ui/issues/498) |

When a change moves a row, run `tools/compare/run.sh` for its cases, quote both runs in the pull request, and record the row here.
