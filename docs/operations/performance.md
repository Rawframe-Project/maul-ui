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

Every rival is fetched at a fixed commit in `tools/compare/CMakeLists.txt` and built from source in Release: Yoga with its own CMake file and flags (`-O2`), Clay's single header compiled into the harness. Maul UI is built from the checkout as it ships, with floating-point contraction off.

A scene is a tree written once, and each library builds it its own way:

- **list**: a column of 1,000 rows, each an icon, a label of measured text, a spacer that grows and a badge, centered in the row: 5,001 nodes.
- **deep**: eight levels of three children, rows and columns in turn, each sized by its content, with leaves of fixed sizes: 3,280 nodes.
- **wrap**: 2,000 boxes of varied sizes in a row that wraps: 2,001 nodes. Clay has no wrapping, so it is Maul UI and Yoga alone.

Text is measured by the same function in every library, 7 units a character and 16 tall, so the scenes time layout and not a font. Yoga runs with the web's defaults and without rounding to its pixel grid, so that the three follow the same rules. Before it times anything, the comparison lays every scene out in each library, then resizes and edits it, and checks that every node's rectangle is the same in all of them: timings of different results compare nothing.

The retained libraries are timed on four steps: **build** makes the tree, lays it out and frees it; **resize** changes the root's width; **edit** changes one label's text, or one leaf's width; **static** changes nothing. Clay has one step, **frame**, which declares and lays out the whole tree whatever changed: that is its cost for each of the four. Each step is timed as the best of five runs of about 0.2 s after a warm-up, and its instructions counted by callgrind over ten steps.

## Running the comparison

```sh
tools/compare/run.sh             # every case; writes out/compare/results.txt
tools/compare/run.sh 'list'      # the cases whose name matches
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

When a change moves a row, run `tools/compare/run.sh` for its cases, quote both runs in the pull request, and record the row here.
