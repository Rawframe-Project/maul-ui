<h1 align="center">Maul UI</h1>

<p align="center"><b>The whole interface of your game or app, as a list of things to draw.</b><br>
Layout, style, text, input and accessibility in C. You keep the window, the loop and the renderer.<br>
Works in any engine. MIT.</p>

<p align="center">
<a href="https://github.com/Rawframe-Project/maul-ui/actions/workflows/ci.yml"><img src="https://github.com/Rawframe-Project/maul-ui/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
<a href="https://github.com/Rawframe-Project/maul-ui/releases"><img src="https://img.shields.io/github/v/release/Rawframe-Project/maul-ui?color=ff7a1a" alt="Release"></a>
<a href="LICENSE"><img src="https://img.shields.io/github/license/Rawframe-Project/maul-ui?color=565d65" alt="License: MIT"></a>
<a href="https://scorecard.dev/viewer/?uri=github.com/Rawframe-Project/maul-ui"><img src="https://api.scorecard.dev/projects/github.com/Rawframe-Project/maul-ui/badge" alt="OpenSSF Scorecard"></a>
</p>

<p align="center"><img src="docs/media/hero.webp" width="100%" alt="Four interfaces, one after another. In a game's inventory, an axe is dragged into the weapon slot while the panel beside it compares the two weapons. In a chat, a message is typed and sent, among messages in English, Arabic, Japanese and Hindi. A settings page is worked by keys alone, and a preview follows. In a work app, a table of 12,480 orders is sorted, filtered and edited."></p>

<p align="center"><a href="docs/user/getting-started.md">Get started</a> · <a href="docs/README.md">Documentation</a> · <a href="https://rawframe-project.github.io/maul-ui/api.html">API reference</a></p>

A game, a chat, a settings page, a work app: these four are real Maul UI interfaces, driven by pointer and keyboard events and drawn from its draw lists. They share no theme: the look is yours, down to the last line.

## See it move

<table>
<tr>
<td width="50%"><img src="docs/media/layout.webp" width="100%" alt="A shop page shrinks from 920 to 390 units wide. Its side bar becomes a bar at the bottom and three columns become two. Then the page switches to Arabic and mirrors, and grows back."><br><b>Layout.</b> CSS flexbox: the same tree fits a desktop and a phone, and mirrors for right-to-left languages.</td>
<td width="50%"><img src="docs/media/text.webp" width="100%" alt="Messages are typed into one text field and sent: English, with a word selected and corrected, then Arabic from right to left, Japanese and Hindi."><br><b>Text.</b> The same field takes English, Arabic, Japanese and Hindi, with selection, undo, input methods and color emoji.</td>
</tr>
<tr>
<td width="50%"><img src="docs/media/keys.webp" width="100%" alt="A settings form is worked with Tab, arrows, Space and Enter. Beside it stands what a screen reader is told about each control, and the line of the focused one changes with it: Music, slider, 80."><br><b>Keyboard and screen reader.</b> Focus moves by key or gamepad, and assistive technology gets each control's name, role and value.</td>
<td width="50%"><img src="docs/media/list.webp" width="100%" alt="A scroll bar is dragged through a list of 100,000 rows to its end and back, while a counter shows that between 15 and 21 of the rows exist as nodes."><br><b>Long lists.</b> A list of 100,000 rows of one height keeps only the rows in view, and a few around them, as nodes.</td>
</tr>
</table>

## How it fits in

<img src="docs/media/pipeline.svg" width="100%" alt="Your program sends input and time to Maul UI, which keeps the tree, the layout, the text and the focus. It gives back a draw list for your renderer and an access tree for the screen reader.">

You build a tree of nodes once and change it when something changes. Each frame takes three calls and one loop:

```c
const muiLayoutInput space = {width, height, muiMeasureText, &text, nowNs};
const muiDrawInput target = {1, pixelsPerUnit, muiPaintText, &text};
muiDrawList list;
if (muiNode_ComputeLayout(ui, screen, &space) == mui_success &&
    muiNode_BuildDrawList(ui, screen, &target) == mui_success &&
    muiContext_GetDrawList(ui, &list) == mui_success)
{
    for (uint32_t i = 0; i < list.commandCount; i++)
    {
        DrawCommand(&list, &list.commands[i]); // yours: a box, a shadow, an image or glyphs
    }
}
```

A screen that does not change costs next to nothing. The library starts no threads and calls your code only inside the call that needs it. Once a screen is built, a frame allocates nothing, unless it lays out a longer text than any before it. To write `DrawCommand`, see [Drawing](docs/user/drawing.md#writing-a-renderer).

## One list, any renderer

<img src="docs/media/one-list.webp" width="100%" alt="Three devices on a wall show the same lamp control: a flat screen in full color, a green character terminal, and a board of flip-dots. A slider moves, and the number, the bar and the buttons change on all three at once.">

Maul UI never draws. It hands over plain data, and these three renderers read the same list in every frame: a GPU, a terminal of 30 by 22 characters, and a board of 84 by 112 discs that are either light or dark. The GPU one comes with the library as a reference; the other two were written for this clip, and each fits the list to the few characters or discs it has. Blender drew the wall and the three devices around those pictures.

So the interface fits the renderer you already have, and moves with you when you change it. The list has the same bytes on every platform, so a test can check a whole screen without opening a window.

## Quick start

You need CMake 3.25 and GCC 14, Clang 19, Apple Clang, or `clang-cl` on Windows, plus a C++ compiler for the text part. Your own code can be C17 or C++17.

```sh
git clone https://github.com/Rawframe-Project/maul-ui.git
cd maul-ui
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix /path/to/prefix
```

On Windows, add `-T ClangCL` to the first `cmake` line and `--config Release` to the other two. Visual Studio needs its component "C++ Clang tools for Windows" for that.

```cmake
find_package(maul-ui REQUIRED CONFIG)
target_link_libraries(app PRIVATE maul-ui::maul-ui)
```

On Ubuntu 24.04 the default GCC 13 is too old: run `sudo apt install git cmake gcc-14 g++`, then `export CC=gcc-14`, and delete any `build/` folder made before that. pkg-config knows the library as `maul-ui`.

Then build [your first screen](docs/user/getting-started.md#a-first-screen). To try the sample controls, menus, dialogs and pickers in a window, configure with `-DMAUL_UI_WINDOW=ON -DMAUL_UI_RHI=ON`.

## Platforms

| Platform | Built with | Accessibility |
|---|---|---|
| Windows | `clang-cl` | UI Automation |
| macOS | Xcode 16 | NSAccessibility |
| iOS | Xcode 16 | UIAccessibility |
| Android | NDK r28 | Android accessibility |
| Linux | GCC 14 or Clang 19 | AT-SPI |
| The web | Emscripten, or Clang's wasm32-wasi | ARIA |

CI builds and tests all six, with iOS in the simulator, Android in the emulator and the web in Node and headless Chrome.

## How fast is it?

<img src="docs/media/benchmark.svg" width="100%" alt="Maul UI against Yoga 3.2.2, layout: edit one label of 5,001 nodes 4.64 to 158 µs, resize the list 337 to 1,062 µs, build the list 1,187 to 2,643 µs, lay it out, nothing changed 0.027 to 0.022 µs. Maul UI against Clay 0.14, layout: edit one label of 5,001 nodes 4.64 to 366 µs, resize the list 337 to 366 µs, build the list 1,187 to 366 µs. Maul UI against Dear ImGui 1.93.0, a whole screen: a frame, nothing changed 0.036 to 77.5 µs, a frame, 50 rows changed 119 to 77.5 µs, build it and draw once 1,860 to 77.5 µs. Maul UI against RmlUi 6.3, a whole screen: a frame, nothing changed 0.036 to 247 µs, a frame, 50 rows changed 119 to 24,700 µs, build it and draw once 1,860 to 36,600 µs. Maul UI against HarfBuzz 14.5.1, a new paragraph: Arabic 197 to 186 µs, Latin 80.9 to 44.6 µs, Japanese 150 to 23.2 µs.">

Each heading is one match. The bar runs to the side of the winner, orange for Maul UI and grey for the rival, and the two times stand on the right. The bars are on a logarithmic scale and stop at 100 times: read the factors, not the lengths.

- **Ahead:** Maul UI remembers its work. A frame in which nothing changed costs almost nothing, and a small change costs what it touches.
- **Behind:** a large screen built from nothing, and new text. Dear ImGui and Clay do less there: they describe the screen anew in each frame and do not shape its text. HarfBuzz shapes a paragraph, but breaks no lines and picks no fonts. With 50 changed rows Dear ImGui is ahead as well.
- **Even:** a resized list beside Clay. Maul UI took a little less time, but 1.31 times the instructions.
- **Not in the chart:** the whole screen beside Clay, which leaves its text as strings there. It needs 211 µs a frame, whatever changed; Maul UI needs 1,860 µs to build the screen, and 119 µs for 50 changed rows.

The times were taken while other jobs ran and moved by up to 50% between runs, so take a small factor as even. The [performance page](docs/operations/performance.md) has the method, the instruction counts, every number and the open targets.

## Maul UI, Dear ImGui or Clay?

| Choose | If you need |
|---|---|
| Maul UI | An interface for players and customers: styled and animated, in left-to-right and right-to-left scripts, usable with a gamepad or a screen reader |
| [Dear ImGui](https://github.com/ocornut/imgui/tree/v1.93.0) 1.93.0 | Tools and debug windows in C++, quickly, with ready-made widgets and many backends. [Its README](https://github.com/ocornut/imgui/blob/v1.93.0/docs/README.md) says that right-to-left text, text shaping and accessibility are not supported |
| [Clay](https://github.com/nicbarker/clay/tree/v0.14) 0.14 | A small layout library: one header, no dependencies, the whole screen described anew each frame |

Maul UI has no ready-made widgets. A button is a node with a style and a role, and the [samples](samples) show how to build the usual controls.

## What is inside

- **Style**: classes with hover, focus and pressed looks, conditions on size and device, themes, and transitions that run on a curve or a spring. A fixed order of layers decides, so there is no cascade to puzzle over.
- **Layout**: flexbox tested against rectangles measured in Chrome, with gaps, aspect ratios, baselines, absolute placement and the safe areas of phones.
- **Text**: font families, variable fonts, rich text, password fields, and glyphs as plain, distance-field or color images.
- **Input**: mouse, touch, pen, keys and gamepads, with focus for up to eight players, drag and drop, sliders, flings and popups.
- **Exits**: a removed node can play its way out before it goes.
- **Drawing**: rounded clips, transforms, gradients, shadows and nine-slice images, in a list made to batch well.

## Learn more

[Layout](docs/user/layout.md) · [Styling](docs/user/styling.md) · [Text](docs/user/text.md) · [Input](docs/user/input.md) · [Accessibility](docs/user/accessibility.md) · [Testing](docs/user/testing.md) · [How it works](docs/internals/overview.md) · [Changelog](CHANGELOG.md)

Maul UI is one of the Maul C libraries. It uses [Maul Tween](https://github.com/Rawframe-Project/maul-tween) for motion and [Maul Unicode](https://github.com/Rawframe-Project/maul-unicode) for text. The optional window glue and reference renderer use [Maul Window](https://github.com/Rawframe-Project/maul-window) and [Maul RHI](https://github.com/Rawframe-Project/maul-rhi).

## Stable API

Maul UI is at 1.x and stays there: a program that builds against one release builds against every later one. Layouts and draw lists keep the same bits across the patch releases of a minor version. The window glue and the reference renderer are outside this promise until the libraries they build on reach 1.0; see [Versions](docs/user/getting-started.md#versions).

## Contributing

Bug reports and questions are welcome. Pull requests are accepted for issues a maintainer has approved; see [CONTRIBUTING.md](https://github.com/Rawframe-Project/.github/blob/main/CONTRIBUTING.md). Maul UI is developed with AI coding agents, directed and reviewed by its maintainers; outside contributions follow the [AI policy](https://github.com/Rawframe-Project/.github/blob/main/AI_POLICY.md).

## License

Maul UI is under the [MIT license](LICENSE). Some of its files follow code from Android, puff, msdfgen, AccessKit and Chromium, Flutter, Yoga, fdlibm, Oklab, Inigo Quilez and Evan Wallace, and stay under those licenses too; each file says what is theirs, and the texts are in [LICENSES/](LICENSES). The text part, on by default, builds [FreeType](https://freetype.org) and [HarfBuzz](https://harfbuzz.github.io) into the library under their own licenses; [Licenses](docs/user/licenses.md) says what a program that ships them carries. With `-DMAUL_UI_TEXT=OFF` neither is included.
