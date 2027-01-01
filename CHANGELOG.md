# Changelog

All notable changes to this project are recorded here, grouped as Added,
Changed, Fixed, Removed and Security. The project uses [Semantic
Versioning](https://semver.org/). From 1.0.0 a program that builds
against 1.y builds against any later 1.z, the ABI holds within a minor
version, and results change only in a minor release, whose entry says
what changes, or in a patch release correcting one to what the
documentation promised. `maul-ui-rhi` and `maul-ui-window` sit outside
that promise until Maul RHI and Maul Window reach 1.0. Before 1.0.0, any
release could change the API, the ABI and every data format.

## [1.8.0](https://github.com/Rawframe-Project/maul-ui/compare/v1.7.1...v1.8.0) (2027-01-02)

3,200 random layouts were rendered in Chrome 160 and laid out by 1.7.1, as it
was released, and by 1.8.0. 1.7.1 got 432 wrong that 1.8.0 gets right, and
none is the other way. They were laid out in spaces from 10 to 3840 wide,
with words of different lengths, stood in for by boxes, and with images. 298
differ from Chrome in both: 254 are images with a limit or with two opposite
insets, and in all others but one Firefox differs from Chrome too. What a
program can do about the images is in
[Where it parts from Chrome](https://github.com/Rawframe-Project/maul-ui/blob/v1.8.0/docs/internals/layout.md#where-it-parts-from-chrome).

Nearly all of them are text that wraps: it now takes the width it may have,
as in Chrome and Firefox. A box sized by its text was as wide as the text's
widest line, so its width hung on where the lines happened to end, and a
centered paragraph was centered in that narrower box.

**You will see it first at the box itself.** Its background, its border
and the area that can be pressed are as wide as the space once the text
wraps, so a chat bubble or a tooltip with a maximum width no longer hugs
its lines.

No function or type changes. As a minor release it has an ABI version of
its own.

**What an application does:**

- **Every program:** compile it again with the new headers, as for every
  minor release: an object made with a def of 1.7 is refused with
  `mui_errorVersion`.
- **If a box should hug its text:** measure that text with a function of
  the program's own. The
  [guide](https://github.com/Rawframe-Project/maul-ui/blob/v1.8.0/docs/user/text.md)
  has its code, `MeasureHugging`.
- **If an image should fit the surface:** give the root a height, or the
  image a maximum one. The height that is free no longer scales it.
- **If an image has a minimum or maximum size:** set its node's
  `aspectRatio` too, as was needed before. Without it the limit changes one
  side alone, where a browser changes both.
- **If it calls `muiMeasureText` itself** with a width of at most some
  size: text that wraps answers that size, where it answered its widest
  line.

**Which results change:**

Text that wraps in a box sized by its content. In a column 100 wide, with
lines of 90 and 40:

| | 1.7.1 | 1.8.0 |
|---|---|---|
| The box | 90 wide | 100 wide |
| Where centered lines begin | 0 and 25 | 5 and 30 |
| Where lines aligned to the end, or right to left, begin | 0 and 50 | 10 and 60 |
| The box where the column centers it, and its text with it | at 5 | at 0 |
| The box where the column sets it at the end | at 10 | at 0 |

Wrapped text in a box with a maximum width of 161, whose widest line is
147:

| Free width | 1.7.1 | 1.8.0 |
|---|---|---|
| 390 | 161 | 161 |
| 163 | 147 | 161 |
| 390, measured by a host's own function that answers the widest line | 161 | 147 |

- Such a function is now asked for at most the box's maximum, where it was
  asked for more or without a limit.
- Text with a word longer than its space, in a box sized by it: the box is
  lower where more words fit beside each other at the long word's width.
- Content measured by the program that answers wider than its own maximum
  width: it is asked for its height at that maximum, so an image that keeps
  its ratio may become lower.
- Content whose width follows its height, such as an image, in a root with
  an automatic height, or in rows alone below it: it is asked at an open
  height, where it was asked for at most the free one. Its measure function
  gets `mui_measureMaxContent`, as it did in a column, with a size of 0 that
  means nothing.

Text on one line, text in a box with a width of its own and text stretched
by its column keep their layout. Styles, line breaks at a given width,
glyph images and motion curves are those of 1.7.1.

### Changed

- Text: text that wraps, in a box sized by it, is as wide as the space it
  may have, or as its longest word
  ([#598](https://github.com/Rawframe-Project/maul-ui/pull/598)).

### Fixed

- Layout: a box with a maximum width gives one width whatever larger space
  is free, and whatever space it had before
  ([#592](https://github.com/Rawframe-Project/maul-ui/issues/592),
  [#598](https://github.com/Rawframe-Project/maul-ui/pull/598)).
- Text: a box around text with a word longer than its space is as high as
  the lines drawn in it. It could have an empty line at its bottom
  ([#599](https://github.com/Rawframe-Project/maul-ui/issues/599),
  [#600](https://github.com/Rawframe-Project/maul-ui/pull/600)).
- Layout: the height that is free around a root no longer limits what is
  in it
  ([#597](https://github.com/Rawframe-Project/maul-ui/issues/597),
  [#601](https://github.com/Rawframe-Project/maul-ui/pull/601)).

## [1.7.1](https://github.com/Rawframe-Project/maul-ui/compare/v1.7.0...v1.7.1) (2027-01-01)

Three rare layout faults are mended. In each, a layout that solved only
what an edit had changed gave something else than one from nothing. Random
trees, each edited 40 times and compared after every edit, brought them to
light: of 500,000 such histories one still differs, by the case named
below.

No function or type changes, and a program built with 1.7.0's headers
needs no change.

**Which results change:** the three below, and only after an edit to a
tree that was laid out before. A layout from nothing is that of 1.7.0, and
so are styles, line breaks, shaped text, glyph images and motion curves.

**Still open:** a box sized by its content, with a maximum width, can keep
that width after its space got smaller, where its text, broken into other
lines, needs less. It is mended in the next minor release
([#592](https://github.com/Rawframe-Project/maul-ui/issues/592)).

### Fixed

- Layout: a box whose height comes from its aspect ratio, within a minimum
  or maximum that is a share of its parent's height, keeps that limit when
  something inside it changes. What takes a percentage of its height was
  sized from another one
  ([#591](https://github.com/Rawframe-Project/maul-ui/issues/591),
  [#593](https://github.com/Rawframe-Project/maul-ui/pull/593)).
- Layout: a box that pads for a safe-area inset keeps it on the correct side
  when the text direction above it has changed
  ([#590](https://github.com/Rawframe-Project/maul-ui/issues/590),
  [#593](https://github.com/Rawframe-Project/maul-ui/pull/593)).
- Scrolling: a scroll container that is leaving, its exit popped, reports
  the scroll extent a layout from nothing gives
  ([#589](https://github.com/Rawframe-Project/maul-ui/issues/589),
  [#593](https://github.com/Rawframe-Project/maul-ui/pull/593)).

## [1.7.0](https://github.com/Rawframe-Project/maul-ui/compare/v1.6.0...v1.7.0) (2027-01-01)

A list can now be as long as you like. Far down a very long one, rows used
to stand apart from where they belong, by two pixels at row 200,000 and
by thirty at row 10,000,000, and a slow scroll did not move it at all.
Rows now stand within a pixel of their place at any length, and every
scroll moves them.

A log or a chat that adds a line at its end pays the same for it in a list
of ten rows and one of 200,000. And undo brings text back as it looked:
a bold word deleted and undone is bold again.

A panel that a program fills after its first layout gets its size at once.
An empty item with a given basis, which `flex: 1` has too, could keep its
old size when its first child came in, and the child stuck out of it. That
was so since 1.3.13.

On Android the on-screen keyboard stays when the user turns the phone.

There are three new functions, all for long lists. No other function or
type changes. As a minor release it has an ABI version of its own.

**What an application does:**

- **Every program:** compile it again with the new headers, as for every
  minor release: an object made with a def of 1.6 is refused with
  `mui_errorVersion`. Maul RHI stays as 1.6.0 takes it.
- **With `maul-ui-window`:** also take Maul Window 0.18.6 and compile
  against its headers. Its functions and types are those of 0.18.5.
- **If it shows the on-screen keyboard:** ask for it when the user taps a
  field too, not only as the focus enters one. A keyboard the user closed
  now stays closed until the program asks again, so a tap on the field
  that still has the focus would bring none. Let the window accept text as
  well (`muiNode_SetWindowTextCaret`): on Android the back key closes the
  keyboard only then
  ([guide](https://github.com/Rawframe-Project/maul-ui/blob/v1.7.0/docs/user/maul-window.md)).
- **With lists of more than some 25,000 rows:** to take a list to a row,
  or along a scrollbar the program draws, read the row's place with
  `muiNode_GetVirtualItemPosition` and set it with
  `muiNode_SetScrollPosition`, which use doubles. The calls in floats
  still work and still round.
- **With a header in such a list, or any child that is not one of its
  items:** put it beside the list, not in it. A list with such a child
  stays as it was in 1.6.0
  ([guide](https://github.com/Rawframe-Project/maul-ui/blob/v1.7.0/docs/user/scrolling-and-lists.md)).
- **With an editor of styled text:** if the program put the styles back
  itself after an undo, it no longer has to. Doing so does no harm.

**Which results change:**

- Where rows are drawn, hit and told to assistive technology in a list
  scrolled past 524,288 units, some 25,000 rows of 21 units. A shorter
  list keeps every bit.
- The size of an item that was laid out empty and then got its first
  child, as below, and what lies beside it.
- The spans of a text block after `muiTextBlock_Undo` and
  `muiTextBlock_Redo`, and so how that text is laid out and drawn: text
  that came back plain now has its style, as in Chrome, Firefox and Qt.
- The caret after a redo in text whose bytes are not all characters, as
  below.

Everything else, styles, layouts, line breaks, glyph images and motion
curves, is that of 1.6.0.

### Added

- Virtual lists: rows keep their place at any length.
  `muiNode_SetScrollPosition`, `muiNode_GetScrollPosition` and
  `muiNode_GetVirtualItemPosition` set and read places in doubles, and End
  goes to the very end of a list of any length
  ([#576](https://github.com/Rawframe-Project/maul-ui/issues/576),
  [#584](https://github.com/Rawframe-Project/maul-ui/pull/584)).
- Window glue: `maul-ui-window` builds with Maul Window 0.18.6, with which
  an on-screen keyboard on Android stays when the phone is turned. Its own
  API is unchanged
  ([#587](https://github.com/Rawframe-Project/maul-ui/pull/587)).

### Changed

- Virtual lists of estimated heights: one row added at the end of 200,000
  takes 0.19 us instead of 129, and one in the middle 70 instead of 136.
  50 rows set before 10,000 take about 10 us, as before. Timed on x64
  ([#579](https://github.com/Rawframe-Project/maul-ui/issues/579),
  [#585](https://github.com/Rawframe-Project/maul-ui/pull/585)).
- Scrolling a list of 100,000 rows from top to bottom takes about 1 % more
  instructions than in 1.6.0
  ([#584](https://github.com/Rawframe-Project/maul-ui/pull/584)).

### Fixed

- Layout: an item of a row or column that was laid out while it was empty
  grows with its first child. It kept its size until something else made
  its parent lay out again, if it had a given basis, or a size of its own
  in a line that shrinks
  ([#588](https://github.com/Rawframe-Project/maul-ui/pull/588)).
- Text editing: undo and redo bring text back in the style its spans gave
  it when it went, whatever spans were set in between. It came back plain
  ([#582](https://github.com/Rawframe-Project/maul-ui/issues/582),
  [#586](https://github.com/Rawframe-Project/maul-ui/pull/586)).
- Text editing: a redo leaves the caret after the character its bytes
  make, never inside it. It takes text that is not well-formed UTF-8 to
  see
  ([#581](https://github.com/Rawframe-Project/maul-ui/pull/581)).

## [1.6.0](https://github.com/Rawframe-Project/maul-ui/compare/v1.5.0...v1.6.0) (2026-12-31)

A long list no longer fights the finger. When a player flicked up through
a chat or a log whose rows have different heights, the list jumped as it
met rows it had not measured yet, and it jumped by the height of whatever
was added when older messages loaded above. What is on the screen now
stays where it is, and a flick, a wheel step or a drag goes on from there.

Layout is faster, most of all in a build with GCC, and telling a screen
reader about a long text takes about half the time on x64. A layout and a
draw list are now the same to the last bit with every compiler and on
every platform we test; until now the sign of a zero could differ.

No function or type of Maul UI changes, but as a minor release it has an
ABI version of its own.

**What an application does:**

- **With only `maul-ui`:** compile the program again with the new
  headers, as for every minor release: an object made with a def of 1.5
  is refused with `mui_errorVersion`. Nothing else has to change in it.
- **With `maul-ui-rhi`:** also take Maul RHI 0.52.1. There is nothing to
  cook. If the program compares the numbers of `mrhiDevice_GetMemory`
  with a limit of its own, look at that limit again: they count memory
  they did not count before.
- **With `maul-ui-window`:** also take Maul Window 0.18.5 and compile
  against its headers: `mwinWindowDef` has a new last field,
  `background`. A def from `mwinDefaultWindowDef` needs no other change.
  A new window is black until the first picture on Windows and macOS too,
  or has the color `background` gives. For screen readers on Windows,
  make the window hidden, give it its accessibility root, and show it
  right before the first picture; the
  [guide](https://github.com/Rawframe-Project/maul-ui/blob/v1.6.0/docs/user/maul-window.md#accessibility)
  has the order, and the samples follow it.
- **If it ships the window glue, with any earlier release too:** pass on
  the texts of Maul Window that
  [Licenses](https://github.com/Rawframe-Project/maul-ui/blob/v1.6.0/docs/user/licenses.md)
  names. They were missing from its notices until now.

**Which results change:**

- A zero in a rectangle, in what is drawn and in what assistive
  technology is told may have the other sign, -0 for 0 or 0 for -0. No
  value changes. It matters only to a program that compares or hashes the
  bytes.
- In Tibetan text, a vowel sign right after a space, a slip in writing,
  now stands on a dotted circle instead of over the next letter, and the
  text after it moves by about half an em. In the Universal Declaration
  of Human Rights in 43 languages and scripts nothing else moved. HarfBuzz
  lists more changes for text that has none there, such as malformed
  syllables and some Khmer and Hangul.
- The scroll offset of a virtual list after an edit above what it shows,
  as below.
- The padding of a node that kept safe-area insets which had gone, as
  below.

Styles, line breaks, glyph images and motion curves are those of 1.5.0.

### Added

- Text: HarfBuzz 15.2.0 shapes it
  ([#569](https://github.com/Rawframe-Project/maul-ui/pull/569)).
- Window glue: `maul-ui-window` builds with Maul Window 0.18.5. Its own
  API is unchanged
  ([#571](https://github.com/Rawframe-Project/maul-ui/pull/571)).

### Changed

- Layout takes less time: 4 to 24 % for a list of 40,001 nodes, 2 to 30 %
  for a deep tree and 2 to 24 % for a game's HUD. GCC on x64 gains most,
  ARM least
  ([#567](https://github.com/Rawframe-Project/maul-ui/pull/567)).
- Accessibility: an update of 1 MB of text takes 52 % less time with GCC
  and 59 % less with Clang, on a Ryzen 9 9950X. The version released was
  not timed on Windows or ARM
  ([#567](https://github.com/Rawframe-Project/maul-ui/pull/567)).
- Text: a glyph larger than about 68 pixels of width and height together
  takes a block of memory from the text service's allocator while it is
  drawn. If the allocator refuses, the call answers `mui_errorCapacity`
  ([#566](https://github.com/Rawframe-Project/maul-ui/pull/566)).
- Building Maul UI for the first time takes 3 to 6 seconds less on a
  machine with 4 cores
  ([#573](https://github.com/Rawframe-Project/maul-ui/pull/573)).

### Fixed

- Virtual lists: what a list shows stays in place when items above it
  are inserted, removed, measured or set anew. Near the end of a list,
  more items inserted above than were left below made it jump, as when a
  chat loads its older messages; and any change above pulled the view
  back while a wheel step, a flick or a finger moved the list. In a list
  of estimated heights a flick up was enough. Input that comes between
  such an edit and the next layout counts too, and `muiNode_GetRect` of a
  bound item is up to date right after the edit
  ([#577](https://github.com/Rawframe-Project/maul-ui/issues/577),
  [#578](https://github.com/Rawframe-Project/maul-ui/pull/578)).
- Layouts and draw lists have the same bits with every compiler. The sign
  of a zero could differ: of 40,200 random trees, 356 differed between
  GCC and Clang, and now none does. A test holds every platform to one
  recorded result. Lengths so large that their sums overflow can still
  give a NaN, whose bits are the processor's
  ([#575](https://github.com/Rawframe-Project/maul-ui/issues/575),
  [#574](https://github.com/Rawframe-Project/maul-ui/pull/574)).
- Layout: new safe-area insets reach every node that pads by them. A page
  that was out of the tree when the status bar went away came back with a
  gap at its top, and so could a second surface of the same context
  ([#580](https://github.com/Rawframe-Project/maul-ui/pull/580)).
- Text: FreeType 2.15.0, which mends CVE-2026-50811 and CVE-2026-95512.
  Neither can be reached through Maul UI; a program that uses the
  FreeType Maul UI fetches for other things may reach the first
  ([#561](https://github.com/Rawframe-Project/maul-ui/issues/561),
  [#566](https://github.com/Rawframe-Project/maul-ui/pull/566)).
- Renderer: with Maul RHI 0.52.1, a program on Direct3D 12 or Vulkan no
  longer makes all the textures its frames declare again whenever a frame
  needs a little more memory than any before, which showed as a stutter
  ([#572](https://github.com/Rawframe-Project/maul-ui/pull/572)).
- Samples: NVDA reads their windows from the start. It could miss the
  accessibility tree of a window that showed before the tree was given
  ([#571](https://github.com/Rawframe-Project/maul-ui/pull/571)).

## [1.5.0](https://github.com/Rawframe-Project/maul-ui/compare/v1.4.1...v1.5.0) (2026-12-29)

A button that shows its own text now has a name on the web, where it had
none, and is no longer read with its name twice elsewhere. On Windows
screen readers are told when nodes come and go, and a web program no
longer loses the keyboard when the focused element leaves the page. The
reference renderer moves to Maul RHI 0.52.0.

No function or type of Maul UI changes, but as a minor release it has an
ABI version of its own. Layouts, styles, draw lists, line breaks, shaped
text, glyph images, motion curves and the accessibility tree built from a
context are those of 1.4.1.

**What an application does:**

- **With only `maul-ui`:** compile the program again with the new
  headers, as for every minor release: an object made with a def of 1.4
  is refused with `mui_errorVersion`. Nothing else has to change in it.
- **With `maul-ui-rhi`:** also take Maul RHI 0.52.0 and compile against
  its headers. The renderer's API is unchanged, and its container is
  inside the library, so there is nothing to cook for it.
- **If its tests read the program through a platform's accessibility
  API:** a button, link, tab, option or cell that shows its own text no
  longer gives that text as its value too, so it has no Value pattern on
  Windows. Read its name instead.
- **If it ships the renderer, with any earlier release too:** pass on
  `LICENSES/BSD-3-Clause-tlsf.txt` of Maul RHI, which was missing from
  its notices until now.

**If the program also calls Maul RHI itself**, it goes over sixteen minor
releases, from 0.36.0 to 0.52.0. Follow the changes in
[Maul RHI's changelog](https://github.com/Rawframe-Project/maul-rhi/blob/v0.52.0/CHANGELOG.md).
These can stop it.

Shaders and the cook:

- 0.52.0: every container cooked before it is refused with
  `mrhi_errorVersion`. Cook them all again: those shipped, those kept for
  own materials, and any cache on a player's disk.
- 0.52.0: `mrhiCreateShader` refuses, with `mrhi_errorFormat`, a shader
  that reads a texture whose sample type is not `float` through a
  filtering sampler. The cook refuses that since 0.43.0, and a texture
  and sampler in one slot too. Since 0.52.0 it also refuses a comparison
  sampler on a texture that is not `depth`.
- 0.47.0: `mrhiCreateShader` refuses subgroup operations over clusters on
  every device, with `mrhi_errorUnsupported`, and so does the cook. The
  cook also refuses a binding whose stages leave out a use that only the
  WGSL has.
- 0.46.0: the cook refuses a binding whose stages leave out an entry
  point that uses it, SPIR-V with a capability the library asks of no
  device (`DrawParameters`, `Int16` and others), and one whose feature
  the reflection does not ask for.
- 0.38.2: Metal no longer fuses a multiply and an add, and uses the
  precise math functions, so its results change in their last bits. An
  own cook should open its MSL with `#pragma clang fp contract(off)`.

At run time:

- 0.51.2, Direct3D 12: a program that holds the queue with a fence of its
  own must signal it before its next submission, or from another thread.
  Otherwise that submission can wait for ever.
- 0.50.1, Direct3D 12: a frame with indirect work is refused with
  `mrhi_errorCapacity` where the card's driver refuses the library's own
  program for it. Do not submit it again; ask with
  `mrhiDevice_PrepareIndirect` (0.51.0) while the program loads.
- 0.43.0, Vulkan: a native pass finds a sampled depth texture in
  `VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL`.
- 0.42.0: a buffer, or a part of a texture, that one draw or dispatch
  binds both to be written and to be only read is refused with
  `mrhi_errorInvalid`; so is a pass with targets that does it in its
  draws together.
- 0.40.0, Metal: source Metal refuses is told by the pipeline's answer,
  `mrhi_errorPlatform`, and no longer by the shader's status.
- 0.39.6, Metal: a part of a transient that no pass of the frame wrote no
  longer reads as zeros. Clear what you read.
- 0.39.0: `mrhiImportSharedTexture` answers a malformed description with
  `mrhi_errorFormat`, not `mrhi_errorInvalid`.
- 0.38.1 and 0.38.2: `interStageVariables` is one lower on Vulkan, and
  adapters that lack what the library uses are no longer listed on Vulkan
  and Direct3D 12 (0.46.0 again on Vulkan).

A driver built outside Maul RHI's tree has to follow its driver interface
up to version 35.

### Changed

- The reference renderer (`maul-ui-rhi`) builds with Maul RHI 0.52.0, and
  its shader container is in Maul RHI's format version 6, which 0.52.0
  requires. Its pictures are the same on Vulkan. On Metal a multiply and
  an add are no longer fused: of 109 pictures compared one differs, in 2
  of its 16,384 bytes, by 1 of 255. Direct3D 12 and WebGPU run the same
  shader bytes as before; their pictures were not compared
  ([#554](https://github.com/Rawframe-Project/maul-ui/pull/554)).

### Fixed

- The name of a button, link, tab, option or cell that shows its text
  itself, with no label set. On the web it had no name, unless something
  inside it had one. On Windows, macOS, iOS and Android the text was
  given as its value too, so NVDA said "Cancel, button, Cancel". Now the
  text is the name on all of them and no longer a value beside it; on the
  web, a node with children keeps their names, as before. Linux was right
  already. A text that differs from the label stays a value, and so does
  a text being edited in place
  ([#562](https://github.com/Rawframe-Project/maul-ui/issues/562),
  [#563](https://github.com/Rawframe-Project/maul-ui/pull/563)).
- The UI Automation adapter raises structure changed events: a node that
  came, went or changed its place among its siblings. A screen reader
  that keeps what it read had to look again by itself. It takes 52 bytes
  a node more, 213 KB at the default 4,096 nodes
  ([#551](https://github.com/Rawframe-Project/maul-ui/issues/551),
  [#559](https://github.com/Rawframe-Project/maul-ui/pull/559)).
- The ARIA adapter: when the element with the DOM focus leaves the page,
  the program's focused node takes the focus. With none, the canvas just
  before the host element takes it, or else the element that had it
  before the adapter's. Before, it fell to the page's body, and the
  program heard no key until the user clicked the canvas. Destroying the
  adapter gives the focus back the same way, and a focus the page sets
  itself is left alone. From the canvas, the program's next focused node
  takes the focus again
  ([#552](https://github.com/Rawframe-Project/maul-ui/issues/552),
  [#555](https://github.com/Rawframe-Project/maul-ui/pull/555),
  [#565](https://github.com/Rawframe-Project/maul-ui/pull/565)).
- [Licenses](https://github.com/Rawframe-Project/maul-ui/blob/v1.5.0/docs/user/licenses.md)
  names the BSD 3-Clause text of TLSF that a program with the renderer
  passes on
  ([#554](https://github.com/Rawframe-Project/maul-ui/pull/554)).

## [1.4.1](https://github.com/Rawframe-Project/maul-ui/compare/v1.4.0...v1.4.1) (2026-12-27)

This release brings the license texts that Maul UI owes. Some of its
files follow other projects' code, and neither the files nor the package
had those projects' copyright lines and licenses. No function or type
changes, and layouts, styles, draw lists, line breaks, shaped text, glyph
images, motion curves and the accessibility tree built from a context are
those of 1.4.0.

**If you ship a program with Maul UI inside, pass on the texts with it**,
in its documentation or beside it: `LICENSE`, everything in `LICENSES/`,
and the texts of the libraries built in. This holds for every earlier
release too, from 0.0.1 on: they lack these texts, so take them from this
one. [Licenses](https://github.com/Rawframe-Project/maul-ui/blob/v1.4.1/docs/user/licenses.md)
lists what each is for.

### Changed

- Maul UI now builds with Maul Unicode 1.3.9 and Maul Tween 1.4.0, which
  carry their own license texts. Maul Unicode's segmentation, script runs
  and case conversion are faster, with the same results. A program that
  also calls Maul Tween itself builds again with its headers, whose ABI
  version is 1.4, and reads its notes: some results changed there, in
  functions Maul UI does not call
  ([#550](https://github.com/Rawframe-Project/maul-ui/pull/550)).

### Fixed

- The files that follow code from Android, puff, msdfgen, AccessKit and
  Chromium, Flutter, Yoga, fdlibm, Oklab, Inigo Quilez and Evan Wallace
  name them, with their copyright lines and licenses, and say what is
  theirs and what is ours. The texts are in `LICENSES/`
  ([#547](https://github.com/Rawframe-Project/maul-ui/issues/547),
  [#548](https://github.com/Rawframe-Project/maul-ui/pull/548)).
- An installed package carries license texts, where it had none:
  `share/licenses/maul-ui/` holds `LICENSE`, the texts of `LICENSES/`,
  and a folder each for Maul Tween, Maul Unicode, FreeType and HarfBuzz
  where they are built in
  ([#548](https://github.com/Rawframe-Project/maul-ui/pull/548),
  [#550](https://github.com/Rawframe-Project/maul-ui/pull/550)).

## [1.4.0](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.15...v1.4.0) (2026-12-26)

This release gives an empty text field the height of a line, as browsers
do, which can move a layout that holds one, and frames that lay out new
text no longer take memory from the program's allocators. No function or
type changes, but as a minor release it has an ABI version of its own: a
program is built again with its headers. But for empty fields, layouts,
draw lists and the accessibility tree built from a context are those of
1.3.15, and so are styles, line breaks, shaped text, glyph images and
motion curves.

### Changed

- Editing: an empty block opted into editing
  (`muiTextBlock_SetEditing`), a read-only one too, measures the height
  of a line, where it was 0 by 0, and has that line's baseline. A field
  whose height comes from its content no longer grows at the first
  letter, and what follows it while it is empty moves down by a line. In
  a row aligned by baselines, an empty field of any height lines up by
  its text's baseline and no longer by its bottom edge. Elsewhere a
  field with a height of its own, or stretched by its row, does not
  move. Its width is still 0, and empty text that is not a field still
  takes no room. A program that opts an empty block into editing or out
  of it now marks its nodes' content changed
  ([#542](https://github.com/Rawframe-Project/maul-ui/pull/542)).

### Fixed

- Text: a frame that lays out a new text takes no memory from the
  service's allocator once the service and the block have held one as
  long, as the documentation says; HarfBuzz still allocates from the C
  library, as before. Each such frame allocated new buffers for the
  text's items and glyphs, for a password's bullets after every edit,
  and, with accessibility on, for an edited paragraph's words. Setting
  or editing a text still allocates in that call. A block now keeps the
  room of the longest text it has had
  ([#541](https://github.com/Rawframe-Project/maul-ui/pull/541)).

## [1.3.15](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.14...v1.3.15) (2026-12-22)

This release makes writing layout properties cheaper, and with it
building a tree. The API and the ABI are those of 1.3.14, and so are
layouts, styles, draw lists, line breaks, shaped text, glyph images,
motion curves and the accessibility tree built from a context.

### Changed

- Style: `muiNode_SetLayoutValues` checks and copies the properties of a
  write in one loop for each kind of value, instead of looking up the
  kind of each property, and an item whose width and height are both
  settled is sized without resolving its limits first. Which values are
  accepted or refused does not change. Building and laying out the
  comparison's list takes 20.2 M instructions (21.3 M in 1.3.14), its
  deep tree 18.0 M (18.7 M), its wrapping row 6.71 M (7.21 M) and the
  dashboard 26.4 M (26.6 M)
  ([#535](https://github.com/Rawframe-Project/maul-ui/pull/535)).

## [1.3.14](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.13...v1.3.14) (2026-12-21)

This release makes laying out rows that hold boxes of a given height
cheaper. The API and the ABI are those of 1.3.13, and so are layouts,
styles, draw lists, line breaks, shaped text, glyph images, motion
curves and the accessibility tree built from a context.

### Changed

- Layout: a single-line row whose items include a box with children is
  placed as its measure sized it, instead of being sized again, when
  the box's height is a length with no limits or aspect ratio, even if
  what is inside the box is sized as a percentage of it. In 1.3.13 only
  a row whose items all had no children was. Building the comparison's
  dashboard, whose rows each hold a bar with a fill, takes 26.6 M
  instructions (28.7 M in 1.3.13), and a frame with 50 of its rows
  changed 2.31 M (2.62 M)
  ([#526](https://github.com/Rawframe-Project/maul-ui/pull/526)).

## [1.3.13](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.12...v1.3.13) (2026-12-05)

This release makes building a tree and laying it out for the first time
cheaper. The API and the ABI are those of 1.3.12, and so are layouts,
styles, draw lists, line breaks, shaped text, glyph images, motion
curves and the accessibility tree built from a context. Building and
laying out the comparison's list takes 21.4 M instructions (28.4 M in
1.3.12), its deep tree 18.9 M (21.0 M), its wrapping row 7.24 M
(8.57 M), the dashboard 28.7 M (40.9 M), and a dashboard frame with 50
rows changed 2.62 M (4.17 M).

### Changed

- Layout: a single-line row's final pass places its items as the
  measure just before it sized them, at the same width and height,
  instead of sizing them again. It relies on what `muiMeasureFunction`
  already requires: content that fits within a size measures the same
  within any smaller one it still fits
  ([#522](https://github.com/Rawframe-Project/maul-ui/pull/522)).
- Layout: an item with no children and no host content takes its
  padding and border as its automatic minimum without being sized for
  it, and a node's layout values are checked in a loop that inlines the
  check ([#524](https://github.com/Rawframe-Project/maul-ui/pull/524)).
- Layout: the automatic minimum of an item of a definite size is
  computed only when its line shrinks, as for an item sized by its
  content, since that size caps it
  ([#525](https://github.com/Rawframe-Project/maul-ui/pull/525)).

## [1.3.12](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.11...v1.3.12) (2026-12-04)

This release makes building a tree cheaper and moves the reference
renderer to Maul RHI 0.36.0. The API and the ABI are those of 1.3.11,
and so are layouts, styles, draw lists, line breaks, shaped text, glyph
images, motion curves and the accessibility tree built from a context.
A program that also calls Maul RHI itself follows its releases, as
below.

### Changed

- Tree: `muiCreateNode` fills a new node with the defaults in place
  instead of copying them through temporaries, and a property's floats
  are validated by comparison. Building and laying out the comparison's
  list takes 28.4 M instructions (29.6 M in 1.3.11), its deep tree
  21.0 M (21.8 M), its wrapping row 8.57 M (9.05 M) and the dashboard
  40.9 M (41.4 M)
  ([#519](https://github.com/Rawframe-Project/maul-ui/pull/519)).

### Fixed

- The reference renderer (`maul-ui-rhi`) builds with Maul RHI 0.36.0,
  and its shader container is in Maul RHI's format version 4, which
  0.36.0 requires; what it draws is unchanged. A program that calls
  Maul RHI itself now takes 0.36.0 and must cook its own containers
  again at version 4 with that release's tools, as 1.3.9 said for
  0.31.0: Maul RHI refuses a version 3 container with
  `mrhi_errorVersion`, and its tools pin Vulkan SDK 1.4.341.1's
  compilers from 0.32.0. The renderer's own calls are unchanged
  ([#521](https://github.com/Rawframe-Project/maul-ui/pull/521)).

## [1.3.11](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.10...v1.3.11) (2026-12-04)

This release moves the window glue to Maul Window 0.17.0 and makes a
layout with nothing to do cheaper. The API and the ABI are those of
1.3.10, and so are layouts, styles, draw lists, line breaks, shaped
text, glyph images, motion curves and the accessibility tree built from
a context. A program that also calls Maul Window itself can use what
0.17.0 adds, as below.

### Changed

- Layout: a root laid out again in the space it last took, with nothing
  below it changed, keeps its size without being solved, and styling
  and popup placement return at once when there is nothing for them to
  do. Such a layout takes 513 instructions in the comparison's scenes
  (1,024 in 1.3.10), and a dashboard frame with nothing changed 664
  (1,247)
  ([#516](https://github.com/Rawframe-Project/maul-ui/pull/516)).

### Fixed

- The window glue (`maul-ui-window`) builds with Maul Window 0.17.0,
  which adds borderless fullscreen on a chosen monitor
  (`mwinWindow_RequestFullscreen`), the system's time zone
  (`mwinContext_GetTimeZone` and `mwin_eventTimeZoneChanged`) and a
  phone's or tablet's motion sensors, and makes Linux frames cheaper.
  The glue passes the time zone event to the program, as it passes
  every record it does not feed to the context; nothing it does with a
  record changes. Maul Window 0.17.0 is built on Maul Unicode 1.3.1, as
  0.16.1 was
  ([#518](https://github.com/Rawframe-Project/maul-ui/pull/518)).

## [1.3.10](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.9...v1.3.10) (2026-12-04)

This release lays out flex containers with less work and keeps a
range's value within its limits. The API and the ABI are those of
1.3.9, and so are layouts, styles, draw lists, line breaks, shaped
text, glyph images, motion curves and the accessibility tree built from
a context, apart from the range values corrected below.

### Changed

- Layout: an item stretched across a single line of a known cross size
  takes the line's size without being laid out for its hypothetical
  cross size, which Flexbox never reads for it
  ([#511](https://github.com/Rawframe-Project/maul-ui/pull/511)), and a
  column's item asked its height held indefinite is answered from the
  size its max-content height query cached instead of being laid out
  again ([#513](https://github.com/Rawframe-Project/maul-ui/pull/513)).
  Rectangles are the same. Building and laying out the comparison's
  list takes 29.6 M instructions (41.7 M in 1.3.9), its deep tree
  21.8 M (25.4 M) and the dashboard 41.4 M (55.3 M); an edit of one
  label in the list takes 33.6 k (1.91 M), and a dashboard frame with
  50 rows changed 4.17 M (6.12 M).

### Fixed

- A range whose step is below a float's spacing at its maximum, or far
  above its minimum's magnitude, could store a value past its limits
  through `muiNode_SetValueRange`, `muiNode_SetRangeValue`, the keys
  or the pointer, which `muiNode_GetValueRange` and the accessibility
  tree then reported. The value is now held within the minimum and the
  maximum; every other range keeps its values
  ([#508](https://github.com/Rawframe-Project/maul-ui/pull/508)).

## [1.3.9](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.8...v1.3.9) (2026-11-29)

This release makes text faster to lay out and to edit, and moves the
reference renderer and the window glue to Maul RHI 0.31.0 and Maul
Window 0.16.1. The API and the ABI are those of 1.3.8, and so are
layouts, styles, draw lists, line breaks, shaped text, glyph images,
motion curves and the accessibility tree built from a context. A
program that also calls Maul RHI or Maul Window itself follows their
releases, as below.

### Changed

- Text: a paragraph's line breaks and script runs are found in one
  pass, and Maul UI now builds with Maul Unicode 1.3.2, whose bidi, line
  breaking, script runs and decoding are faster with the same results.
  Laying out a 2,000-byte paragraph from new text takes 1.59 M
  instructions in Latin (3.02 M in 1.3.8), 3.38 M in Arabic (4.09 M)
  and 2.62 M in Japanese (3.33 M)
  ([#500](https://github.com/Rawframe-Project/maul-ui/pull/500),
  [#506](https://github.com/Rawframe-Project/maul-ui/pull/506)).
- Text: an edit inside one paragraph shapes again only a window around
  the change, as browsers keep shaping results across an edit, and
  shapes the paragraph whole where that would not give the same
  glyphs. A typed letter in such a paragraph takes 1.01 M instructions
  in Latin (3.08 M in 1.3.8), 1.55 M in Arabic (4.15 M) and 1.01 M in
  Japanese (3.32 M)
  ([#505](https://github.com/Rawframe-Project/maul-ui/pull/505)).
- The reference renderer (`maul-ui-rhi`) builds with Maul RHI 0.31.0,
  and its shader container is in Maul RHI's format version 3, which
  0.30.0 and later require. A program that creates the device it hands
  the renderer follows Maul RHI's breaking changes from 0.16.0 to
  0.31.0; the renderer's own calls are unchanged
  ([#506](https://github.com/Rawframe-Project/maul-ui/pull/506)).
- The window glue (`maul-ui-window`) builds with Maul Window 0.16.1. A
  program that calls Maul Window itself follows 0.16.0's breaking
  changes: `mwinShowMessageBox` reports which button answered,
  `mwinLimits.textBytesPerWindow` is a `uint32_t`, and a raw gamepad's
  controls are read by number. Configuring now accepts a Maul Window
  built with a Maul Unicode of Maul UI's major release and no newer
  than Maul UI's, instead of exactly Maul UI's, and refuses a newer one
  or another major
  ([#506](https://github.com/Rawframe-Project/maul-ui/pull/506)).

## [1.3.8](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.7...v1.3.8) (2026-11-29)

This release places popups as each layout should, whatever was laid out
before: a popup set or cleared is laid out at the next layout, a popup
inside another is placed after the one holding it, and every layout
starts from where layout puts a popup, so popups anchored at each other
no longer move on with each layout. The API and the ABI are those of
1.3.7, and so are styles, draw lists, line breaks, shaped text, glyph
images, motion curves and the accessibility tree built from a context;
layouts change only where popups were placed wrongly, as below.

### Fixed

- `muiNode_SetPopup` and `muiNode_ClearPopup` marked nothing for
  layout. A cleared popup kept its placed rectangle until something
  else laid its parent out, and `muiNode_IsUpdatePending` stayed false
  after either call, so a host that lays out only when an update is
  pending never placed a new popup, nor put a cleared one back. Both
  now lay the node and its parent out at the next layout
  ([#482](https://github.com/Rawframe-Project/maul-ui/pull/482)).
- A popup inside another popup and anchored outside it was placed
  before the popup holding it, which then carried it away from its
  anchor: a popup at an anchor's end, inside one below that anchor,
  ended 10 to the right and 50 below where it belonged. It is now
  placed after the one holding it, beside its anchor
  ([#486](https://github.com/Rawframe-Project/maul-ui/pull/486)).
- A placed popup's rectangle stood in for layout's place at the next
  layout when its parent was clean. Popups anchored at each other, a
  cycle placed as it stands, moved on with every layout, and a popup
  whose anchor left the root kept its last placed rectangle. Each layout
  now first puts popups back where layout put them, so such popups keep
  the places their first layout gives, and an unplaced one stands where
  its own style puts it
  ([#489](https://github.com/Rawframe-Project/maul-ui/pull/489)).

## [1.3.7](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.6...v1.3.7) (2026-11-28)

This release keeps a value range's value finite when its nearest step is
past a float, and finds a double- or triple-clicked word or paragraph
from the press instead of reading the text from its start. It also
removes undefined behaviour from reading a node's access text after an
edit and from finding a glyph whose sbix graphic claims 2^31 rows, and
refuses an alias set in a null theme as misuse. The API and the ABI are
those of 1.3.6, and so are layouts, styles, draw lists, line breaks,
shaped text, glyph images, motion curves and the accessibility tree
built from a context, apart from the value of a range whose nearest
step overflowed a float.

### Fixed

- A value range whose step is above half a float's largest could still
  take an infinite value: a range from 0 to 3.4e38 with a step of 2e38
  snapped 3.4e38, or End, to two steps, 4e38, which is `inf` as a float,
  and `muiNode_SetRangeValue`, the keys and the accessibility tree
  carried `inf`. Such a value is now snapped in doubles, as a span wider
  than a float has been since 1.3.6, and lands on 2e38. A range whose
  nearest step is a finite float gives the results it gave
  ([#461](https://github.com/Rawframe-Project/maul-ui/pull/461)).
- A double or triple click, and every drag move after one, read the
  text from its start to find the word or paragraph around the pointer,
  so selecting by words or paragraphs near the end of a long text took
  time in proportion to the whole text on each move. Both are now found
  from the press, the word with Maul Unicode's
  `muniSegmentIterator_FindBreaksAround`. What each selects is unchanged
  ([#450](https://github.com/Rawframe-Project/maul-ui/pull/450)).
- Reading a node's access text after an edit that left a text without
  words, as `muiNode_BuildAccessUpdate` and every adapter do, passed a
  null pointer to `memmove`, undefined behaviour even for no bytes. The
  words kept are now moved only when there are some. The words read are
  unchanged
  ([#468](https://github.com/Rawframe-Project/maul-ui/pull/468)).
- A font whose sbix graphic claims 2^31 - 1 rows, with its origin above
  the baseline, overflowed a signed 32-bit sum while the glyph was
  found, before its PNG was refused as past the largest image. The sum
  is now made in 64 bits; such a graphic is still refused as malformed,
  and no glyph image changes
  ([#453](https://github.com/Rawframe-Project/maul-ui/pull/453)).
- `muiTheme_SetTokenAlias` answered `mui_errorStale` for a null theme,
  as for a destroyed one, without counting misuse. It now refuses it as
  `mui_errorInvalid` and counts it in `muiContext_GetMisuse`, as every
  other theme edit does
  ([#455](https://github.com/Rawframe-Project/maul-ui/pull/455)).

## [1.3.6](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.5...v1.3.6) (2026-11-28)

This release makes the text service refuse a text whose buffers would
wrap a 32-bit size: on a 32-bit target such as wasm32, a text of some
hundreds of megabytes reserved buffers smaller than it then filled and
wrote past them. It keeps a value range's value finite when the range is
wider than a float holds, stops the first draw list after a scroll from
painting every node again, and finds what a Backspace or Delete removes
without reading the text before the caret. It also moves maul-ui-window
to Maul Window 0.15.0 and the library to Maul Unicode 1.2.0. The API and
the ABI are those of 1.3.5, and so are layouts, styles, draw lists, line
breaks, shaped text, glyph images, motion curves and the accessibility
tree built from a context. maul-ui-window follows Maul Window and sits
outside the 1.x promise until Window reaches 1.0.

### Changed

- maul-ui-window takes Maul Window 0.15.0, from 0.14.0, and the library
  Maul Unicode 1.2.0, from 1.1.2, as Window 0.15.0 is built on it.
  Window 0.15.0 renames `mwinMessageButtons` to `mwinMessageChoice`; the
  glue opens no message box, so it names neither. On Windows, a generic
  HID pad with more than 64 buttons down at once now reads its buttons,
  so the glue gets the d-pad, face and shoulder presses it turns into
  navigation from such a pad, and navigates on them as for any pad.
  Maul Unicode 1.2.0 gives the results 1.1.2 gave, and adds the call
  deletions now find their cluster with (below)
  ([#421](https://github.com/Rawframe-Project/maul-ui/pull/421)).
- A build that downloads HarfBuzz tries the BLFS mirror at OSU OSL when
  GitHub's release download fails. The tarball is checked against the
  same pinned SHA-256 whichever URL serves it, so what is built is the
  same
  ([#418](https://github.com/Rawframe-Project/maul-ui/pull/418)).

### Fixed

- The text service sized its scratch and its blocks' buffers as a count
  times an item's size, unchecked. Where `size_t` is 32 bits, a text
  large enough (about 215 MB of one-byte characters for the glyph
  buffer, an item past 512 MB for the shaping scratch) wrapped such a
  size, and the service wrote past the buffer it got. Such a text is now
  refused as memory run out, with `mui_errorCapacity` from the public
  calls. Every result on a 64-bit target and for smaller texts is
  unchanged
  ([#416](https://github.com/Rawframe-Project/maul-ui/pull/416)).
- A value range whose span is wider than a float holds, as from -3e38 to
  3e38, could take an infinite value: with a step too small to count
  from the minimum in a float, `muiNode_SetValueRange` and
  `muiNode_SetRangeValue` stored `inf`. Without a step, an arrow key
  jumped to an end; without a thumb, a press on the track paged the
  wrong way; and a drag landed on an end. Such a range's steps, key
  step, track share and drag are now worked in doubles, and a value more
  than 2^53 steps from the minimum is left as given. A range whose span
  fits a float gives the results it gave
  ([#447](https://github.com/Rawframe-Project/maul-ui/pull/447)).
- The draw list build after one whose only change was a scroll offset
  painted every node again instead of copying the subtrees no edit
  reached, which `muiWorkCounts.paintCount` shows. It now copies them,
  as after any other build. The list's bytes are unchanged
  ([#435](https://github.com/Rawframe-Project/maul-ui/pull/435)).
- `muiTextBlock_FindDeletion`, and the editor's Backspace and Delete,
  read the text from its start to find the grapheme cluster around the
  caret, so a deletion near the end of a long text took time in
  proportion to the whole text. They now find it from the caret with
  Maul Unicode's `muniSegmentIterator_FindBreaksAround`. What a deletion
  removes is unchanged
  ([#439](https://github.com/Rawframe-Project/maul-ui/pull/439)).

## [1.3.5](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.4...v1.3.5) (2026-11-05)

This release makes the accessibility tree and the platform adapters
refuse sizes and values they took unchecked: on a 32-bit target some
sizes wrapped and let a copy or a conversion write past its buffer, and
some values an assistive technology client sends were read as others.
It also moves maul-ui-window to Maul Window 0.14.0 and the library to
Maul Unicode 1.1.2. The API and the ABI are those of 1.3.4, and so are
layouts, styles, draw lists, line breaks, shaped text, glyph images,
motion curves and the accessibility tree built from a context.
maul-ui-window follows Maul Window and sits outside the 1.x promise
until Window reaches 1.0.

### Changed

- maul-ui-window takes Maul Window 0.14.0, from 0.13.0, and the library
  Maul Unicode 1.1.2, from 1.0.0, as Window 0.14.0 is built on it.
  Window 0.14.0 renames the `mwinMouseButton` constants, with the same
  values. The glue names none of them and reads a button by its number,
  so what it does is unchanged. Maul Unicode 1.1.2 gives the results
  1.0.0 gave: it now refuses an iterator no init call set up, and Maul
  UI sets up every one it uses. Line breaking costs 1 to 2% more
  ([#413](https://github.com/Rawframe-Project/maul-ui/pull/413)).

### Fixed

- `muiAccessTree_Apply` sized its copy of each array a node points at
  as a count times an item's size, unchecked. On a 32-bit target a
  count large enough wrapped that size, so the tree copied a few bytes
  but kept the whole count, and every adapter that walked the array
  read past the copy. Such an update is now refused with
  `mui_errorCapacity`, as for memory run out, and changes nothing
  ([#399](https://github.com/Rawframe-Project/maul-ui/pull/399)).
- On 32-bit Android, the room for the text a client sets on a field
  (`ACTION_SET_TEXT`), as UTF-8, could wrap for a text past
  1,431,655,764 UTF-16 units, and the conversion wrote past it. Such a
  text is now refused as memory run out, and the host is asked nothing
  ([#400](https://github.com/Rawframe-Project/maul-ui/pull/400)).
- On Windows, `GetBoundingRectangles` on a text range over 2^30 lines
  or more wrapped its array's 32-bit element count and wrote past the
  array. It now answers `E_OUTOFMEMORY`, as when the array cannot be
  made ([#402](https://github.com/Rawframe-Project/maul-ui/pull/402)).
- The UI Automation adapter took values UI Automation does not name: a
  text unit outside character to document was read as the document,
  an endpoint other than the start as the end, a `GetText` length below
  -1 as no limit, and a scroll amount outside the five named ones was
  answered `S_OK`, scrolling the other axis alone. Each is now refused
  with `E_INVALIDARG`, as `Navigate` already refused an unknown
  direction, and changes nothing. UI Automation's own client passes
  none of these on, so a screen reader through it is unaffected
  ([#407](https://github.com/Rawframe-Project/maul-ui/pull/407)).
- The AT-SPI adapter's `GetCharacterExtents`, `GetRangeExtents` and
  `GetOffsetAtPoint` read a coordinate type past the parent's as the
  window's. They now answer `InvalidArgs`, as the Component methods do
  ([#410](https://github.com/Rawframe-Project/maul-ui/pull/410)).
- On iOS, `positionFromPosition:inDirection:offset:` negated or added
  an extreme offset in signed arithmetic that overflowed, which is
  undefined behaviour, and read a direction UIKit does not name as
  down. It now gives nil for both, as for a position outside the text
  ([#408](https://github.com/Rawframe-Project/maul-ui/pull/408)).

## [1.3.4](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.3...v1.3.4) (2026-11-05)

This release makes the accessibility tree refuse node texts that are
not UTF-8, which could end a program through D-Bus, and moves
maul-ui-window to Maul Window 0.13.0, from 0.12.0. The API and the ABI
are those of 1.3.3, and so are layouts, styles, draw lists, line
breaks, shaped text, glyph images, motion curves and the accessibility
tree built from a context. maul-ui-window follows Maul Window and sits
outside the 1.x promise until Window reaches 1.0.

### Changed

- maul-ui-window takes Maul Window 0.13.0, from 0.12.0. Before 1.0
  Window's package matches its version exactly, so a program on Window
  0.13.0 could not use maul-ui-window without linking two releases of
  it. Window 0.13.0 changes how a drop is read on macOS, iOS and
  Android, and how an Android drag meets a drop still being copied.
  The glue reads no drop or drag, so what it does is unchanged
  ([#395](https://github.com/Rawframe-Project/maul-ui/pull/395)).

### Fixed

- `muiAccessTree_Apply` accepted node texts that are not UTF-8, or
  that hold a NUL, though `maul-ui/access.h` says each is UTF-8. The
  AT-SPI adapter passes node texts to D-Bus, and libdbus ends the
  whole program on a string that is not UTF-8. So a host that sent a
  broken label could have its process aborted when an assistive
  technology read it. Such an update is now refused with
  `mui_errorInvalid`, counted as misuse, and changes nothing
  ([#393](https://github.com/Rawframe-Project/maul-ui/pull/393)).

## [1.3.3](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.2...v1.3.3) (2026-11-05)

This release makes a C program built with GCC 14 in its C23 mode warn
when it drops a status Maul UI returns, as Clang and C++17 compilers
already did. The API and the ABI are those of 1.3.2, and so are
layouts, styles, draw lists, line breaks, shaped text, glyph images,
motion curves and the accessibility tree.

### Fixed

- `MUI_NODISCARD`, which marks every function that returns a status,
  expanded to nothing under GCC 14 in C23 mode (`-std=c23`), because
  GCC 14 reports its C23 as `__STDC_VERSION__` 202000L, not 202311L.
  It is now `[[nodiscard]]` there too, so a host that drops a status
  gets a warning, and a host that builds with `-Werror` gets an error
  ([#374](https://github.com/Rawframe-Project/maul-ui/pull/374)).

## [1.3.2](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.1...v1.3.2) (2026-11-04)

This release moves maul-ui-window to Maul Window 0.12.0, from 0.11.0,
and fixes five internal counters that, after 2^32 events, read an old
stamp as current again. The API and the ABI are those of 1.3.1, and so
are layouts, styles, draw lists, line breaks, shaped text, glyph images,
motion curves and the accessibility tree. maul-ui-window follows Maul
Window and sits outside the 1.x promise until Window reaches 1.0.

### Changed

- maul-ui-window takes Maul Window 0.12.0, from 0.11.0. Before 1.0
  Window's package matches its version exactly, so a program on Window
  0.12.0 could not use maul-ui-window without linking two releases of
  it. Window 0.12.0 changes `mwinRequest_GetDialogFiles`, which takes a
  `truncatedOut` argument, and how Android and iOS drops end. The glue
  reads neither dialog files nor Window's drops, so what it does is
  unchanged
  ([#369](https://github.com/Rawframe-Project/maul-ui/pull/369)).

### Fixed

- After 2^32 calls of `muiAccessTree_Apply`, an update in which two
  nodes list each other could be accepted instead of refused with
  `mui_errorInvalid`. The two nodes then stayed held, each the other's
  parent and reached from no root, until the tree was destroyed, and
  the host was never told they were removed
  ([#367](https://github.com/Rawframe-Project/maul-ui/pull/367)).
- Four more internal stamps no longer read as current again after 2^32
  events ([#367](https://github.com/Rawframe-Project/maul-ui/pull/367)):
  - AT-SPI: nodes new or moved under a node told 2^32 structure passes
    earlier are told to clients.
  - Accessibility updates: a child its parent lists again after 2^32
    child lists without it is sent again.
  - Popups: after 2^32 sets, Escape closes the newest open popup, not an
    older one.
  - Glyph atlas: an entry whose plot was evicted 2^32 times since it was
    placed no longer reads as live, so it no longer draws whatever glyph
    the plot holds now.

  The stamps are now 64-bit, so the records that keep them in the
  access tree, the AT-SPI adapter, popups and the glyph table take 4 to
  8 bytes more each, and each atlas plot 4.

## [1.3.1](https://github.com/Rawframe-Project/maul-ui/compare/v1.3.0...v1.3.1) (2026-11-04)

This release moves maul-ui-window to Maul Window 0.11.0, from 0.8.0,
and the text component to Maul Unicode 1.0.0, from 0.13.0. The glue's
gamepad navigation now reaches Windows HID pads with many controls, and
Window's fixes to clipboard reads, input method text and compositions
reach the glue. The API and the ABI are those of 1.3.0, and so are
layouts, styles, draw lists, line breaks, shaped text, glyph images,
motion curves and the accessibility tree. maul-ui-window follows Maul
Window and sits outside the 1.x promise until Window reaches 1.0.

### Changed

- Maul Unicode is pinned at 1.0.0, from 0.13.0. No source file changed
  from 0.13.0 and its data is still Unicode 18.0.0, so the text
  component compiles the same code and no result moves. Maul Window
  0.11.0 builds against Unicode 1.0.0, so the two pins move together
  ([#358](https://github.com/Rawframe-Project/maul-ui/pull/358)).

### Fixed

- On Windows, maul-ui-window's gamepad navigation reaches a generic HID
  pad whose descriptor has more than 32 button or more than 32 value
  capabilities, as `docs/user/maul-window.md` says it does: d-pad and
  stick directions, confirm and cancel, and the shoulders. Window 0.10.0
  gave such a pad no buttons, or no axes and hats, and did not add a
  pad left with neither; 0.11.0 takes its controls from the first 32
  capabilities of the Button and Generic Desktop pages
  ([#358](https://github.com/Rawframe-Project/maul-ui/pull/358)).
- maul-ui-window takes Maul Window 0.10.0, whose input fixes reach the
  glue ([#353](https://github.com/Rawframe-Project/maul-ui/pull/353)):
  - On X11, a paste takes only the answer to its own clipboard read, not
    a late answer to an earlier read that ran out of time.
  - On X11, input method text past `textBytesPerWindow` posts an input
    state reset; before, it was dropped or ended with no reset. On X11
    and Wayland, a compose sequence of 64 bytes or more types its text
    when it fits, then resets, instead of typing nothing. On a reset the
    glue lets go of held modifiers, buttons, pen buttons and touches,
    and tells the host to give the block an empty preedit.
  - On Windows, a composition's caret, selection or clause inside a
    surrogate pair ends before the pair, and a composition string whose
    second read fails is refused.
  - On the web, a lone surrogate in pushed text or a typed character
    becomes U+FFFD instead of losing the text.
  - On Windows, a HID gamepad whose reports cannot be read is turned
    away instead of being added and never moving.

## [1.3.0](https://github.com/Rawframe-Project/maul-ui/compare/v1.2.0...v1.3.0) (2026-11-04)

This release states the length of an accessibility update's children
array, so the access tree checks every update the library builds
against it, and fixes a password's mask past the text limit and two
ways the access tree read through or outside an update. The API grows
by one field at the end of `muiAccessUpdate`. Layouts, styles, draw
lists, line breaks, shaped text, glyph images and motion curves are
those of 1.2.0.

### Changed

- `muiAccessUpdate` gains `childCount`, the length of its `children`
  array. `muiNode_BuildAccessUpdate` sets it, and `muiAccessTree_Apply`,
  which every adapter's `Apply` calls, refuses a node whose children
  reach past it, a wrapping sum included. With `childCount` 0 the
  length is not stated, so `Apply` cannot check the children against
  it and keeping them in range is the caller's, as before. Positional
  initializers of `muiAccessUpdate` get a missing-field warning
  (`-Wmissing-field-initializers`) until they add `childCount`; 0
  keeps their behaviour
  ([#344](https://github.com/Rawframe-Project/maul-ui/pull/344)).

### Fixed

- A password of more than 715,827,882 grapheme clusters, a third of
  `MUI_MAX_TEXT_BYTES`, is no longer laid out with a wrong mask. Up to
  1,431,655,765 clusters its mask passed the text limit, and past that
  its 32-bit length wrapped (2 bytes at 1,431,655,766 clusters). Such
  a password now measures and paints as when memory runs out, counted
  by `muiTextService_GetLayoutFailureCount`, and accessibility does not
  read it
  ([#336](https://github.com/Rawframe-Project/maul-ui/pull/336)).
- `muiAccessTree_Apply` refuses, with `mui_errorInvalid` and no change,
  a NULL entry in an update's nodes and a node whose links are counted
  with no array. It read through both
  ([#341](https://github.com/Rawframe-Project/maul-ui/pull/341)).
- `muiAccessTree_Apply` with change callbacks no longer reads outside
  the tree when an update sends a node again and lets it go in the
  same apply: the old root sent with no parent, or a child its parent
  stops listing. Such a node is told once, as removed
  ([#348](https://github.com/Rawframe-Project/maul-ui/pull/348)).

## [1.2.0](https://github.com/Rawframe-Project/maul-ui/compare/v1.1.0...v1.2.0) (2026-11-03)

This release changes which text segments count as words, for word
movement and for the words a screen reader steps through, to follow
Unicode's word properties as ICU does, and takes Maul Tween 1.0.0. The
API and ABI are those of 1.1.0, and so are layouts, styles, draw lists,
line breaks, shaped text, glyph images and motion curves.

### Changed

- Words are the word segments Maul Unicode's
  `muniSegmentIterator_GetWordKind` calls words, as ICU's rule status
  does, in place of Maul UI's own test for a letter or a number. Word
  movements (`muiNode_MoveTextPosition`, and the keys that move or
  delete by word) and `muiAccessWord` change for segments that hold
  these code points and no other letter or number
  ([#331](https://github.com/Rawframe-Project/maul-ui/pull/331)):
  - No longer words: 912 of the 915 General_Category No code points,
    such as superscripts (²), fractions (¼), enclosed digits (① ❶ ⒈),
    CJK enclosed numbers (㈠ ㊀), Ethiopic (፲), Tamil (௰), Kanbun (㆒)
    and counting rods (𝍠); and the halfwidth katakana voiced sound marks
    U+FF9E and U+FF9F when no letter or kana comes before them.
  - Now words: the circled and squared letters (Ⓐ ⓐ 🄰 🅰 🅿), modifier
    and tone letters, some Armenian, Hebrew and Syriac punctuation, the
    symbols and punctuation of Myanmar, New Tai Lue, Ahom, Tai Tham and
    Tai Viet, katakana and hiragana symbols, and the Arabic and Kaithi
    number signs.
- Maul Tween is pinned at 1.0.0, from 0.16.0. Maul UI calls none of the
  player and path functions whose results 0.17.0 changed, and its
  springs, decays, easings and rubber band give the same results
  ([#330](https://github.com/Rawframe-Project/maul-ui/pull/330)).

## [1.1.0](https://github.com/Rawframe-Project/maul-ui/compare/v1.0.0...v1.1.0) (2026-11-03)

This release moves Maul UI to Maul Window 0.8.0 and Maul Unicode
0.13.0. The API and ABI are those of 1.0.0, and so are layouts, styles,
draw lists, line breaks, shaped text and glyph images: Maul Unicode
0.13.0 carries the same Unicode 18.0.0 data, and the one result it
changes, Greek and Armenian case conversion, is one Maul UI does not
use. The window glue, `maul-ui-window`, sits outside the 1.x promise
until Maul Window reaches 1.0 and follows Maul Window 0.8.0's API; its
one change in behavior is the caret below.

### Changed

- Maul Window is pinned at 0.8.0, from 0.7.0, and Maul Unicode at
  0.13.0, from 0.8.0. A program on the window glue builds against Maul
  Window 0.8.0, with that release's renames in its own code
  (`mwinEvent.kind` and `mwinEventKind` for `type` and
  `mwinEventType`), and against Maul Unicode 0.13.0 when it provides
  its own
  ([#324](https://github.com/Rawframe-Project/maul-ui/pull/324)).
- Window glue: when `muiNode_SetWindowCaret` stops text input with the
  null id, the window now keeps its caret, where it was cleared before,
  as Maul Window 0.8.0 does. Text and compositions arrive without
  control characters, which Maul Window 0.8.0 drops
  ([#324](https://github.com/Rawframe-Project/maul-ui/pull/324)).

## [1.0.0](https://github.com/Rawframe-Project/maul-ui/compare/v0.7.1...v1.0.0) (2026-11-03)

This is the first stable release. From here a program that builds
against 1.y builds against any later 1.z and means the same, the ABI
holds within a minor version, and results (layouts, styles, draw-list
bytes, accessibility trees, line breaks, shaped text, glyph images and
motion curves) change only in a minor release whose notes say so, or in
a patch release correcting one to what the documentation promised. The
reference renderer, `maul-ui-rhi`, and the window glue,
`maul-ui-window`, follow Maul RHI and Maul Window and sit outside that
promise until both reach 1.0. The API is that of 0.7.1, and so are
layouts, styles, draw lists, shaped text and glyph images; a program
built against 0.7.1 is built again, as against any release before 1.0.
The two fixes below are the renderer's.

### Changed

- The version promise above is stated in Getting started's Versions
  section and in the release rules. The CMake package now accepts any
  later 1.y release, where it accepted only its exact version, and a
  shared library's `SOVERSION` is the major and minor version
  ([#319](https://github.com/Rawframe-Project/maul-ui/pull/319)).

### Fixed

- Renderer: once the glyph atlas had pages, a frame of boxes and
  shadows alone failed to record (`muiRhiRenderer_Record` answered
  `mui_errorPlatform`) and drew nothing, for example after a screen's
  last text went away. Such a frame now draws
  ([#322](https://github.com/Rawframe-Project/maul-ui/pull/322)).
- Renderer: a hand-built draw list whose glyph runs named the same
  glyphs many times could wrap the instance count past 32 bits, and
  packing then wrote past the instance buffer. Such a list is now
  refused with `mui_errorCapacity`
  ([#317](https://github.com/Rawframe-Project/maul-ui/pull/317)).

## [0.7.1](https://github.com/Rawframe-Project/maul-ui/compare/v0.7.0...v0.7.1) (2026-11-03)

This release fixes two checks in the Maul Window glue and takes Maul
Tween 0.16.0. A preedit's caret is now checked the same way in both
calls that take one, and asking for the keyboard for a node that is
gone is refused. The API and ABI are the same as in 0.7.0, and so are
layouts, styles, draw lists, shaped text and glyph images. A context
reserves 8 bytes more for each transition and animation its limits
allow.

### Changed

- Maul Tween is pinned at 0.16.0, from 0.12.0. Maul UI's springs,
  decays, bezier easings and rubber band give the same results. Its
  easing records grow from 72 to 80 bytes on 64-bit, so a context
  reserves 2,560 bytes more at the default limits of 64 transitions and
  256 animations
  ([#312](https://github.com/Rawframe-Project/maul-ui/pull/312)).

### Fixed

- Window glue: `muiTextBlock_SetPreedit` took a preedit's caret
  unchecked, so a caret past the preedit or inside a character named an
  offset outside the composition or inside a character.
  `muiTextBlock_ShowPreedit` refused every caret of a preedit longer
  than `INT32_MAX` with `mui_errorInvalid`, where the text is refused
  for its length with `mui_errorLimit`. Both calls now take a caret of
  -1 (hidden) or a character boundary of the text, and refuse anything
  else with `mui_errorInvalid` before the block changes
  ([#304](https://github.com/Rawframe-Project/maul-ui/pull/304)).
- Window glue: `muiNode_RequestWindowKeyboard` asked for a plain-text
  keyboard for a node that is gone, or for a host without a context,
  and answered `mui_success`. It now refuses them with
  `mui_errorStale` and `mui_errorInvalid` before it asks Maul Window
  for anything; the null id still hides the keyboard
  ([#308](https://github.com/Rawframe-Project/maul-ui/pull/308)).

## [0.7.0](https://github.com/Rawframe-Project/maul-ui/compare/v0.6.2...v0.7.0) (2026-11-03)

This release gives every byte offset into a text the `size_t` of the
text's length, an item of the API review before 1.0.0
([#297](https://github.com/Rawframe-Project/maul-ui/issues/297)). A
program written for 0.6 has to rebuild against the new headers and
hold offsets, ranges and lengths into a text as `size_t`. The AT-SPI
adapter now reads the characters before a text's first word as a word.
Layouts, draw lists, shaped text and glyph images are the same as in
0.6.2, and so is every result for an offset inside 32 bits.

### Changed

- **Breaking:** byte offsets and byte lengths into a text are `size_t`
  wherever they were `uint32_t`: `muiTextBlock_Replace`'s range and
  `muiTextSpan`; `muiTextPosition.offset`, `muiCompositionSegment`, and
  the ranges and outputs of `muiNode_GetTextRangeRects`,
  `muiTextBlock_FindDeletion`, `muiTextBlock_SetComposition` and
  `muiTextBlock_GetComposition`; `muiTextSelection.anchor`,
  `muiTextBlock_EraseTo` and `muiTextBlock_Compose`'s caret;
  `muiAccessWord`, `muiAccessCluster`, `muiAccessTextMarks`' selection
  and `lineStarts`, `muiAccessNode.textLength` and `muiAccessRequest`'s
  range; `muiAccessTree_GetTextRects` and
  `muiAccessTree_GetTextOffsetAt`; and `muiTextBlock_SetPreedit`'s
  offset. Code that fills or reads them as `uint32_t` has to use
  `size_t`, and on 64-bit the records holding them grow. An offset past
  32 bits is now refused or clamped as any offset past the text is,
  where it was cut to 32 bits before and could name another place
  ([#302](https://github.com/Rawframe-Project/maul-ui/pull/302)).
- **Breaking:** `MUI_NO_OFFSET` (`SIZE_MAX`, in `maul-ui/base.h`) names
  an absent offset. Window glue: `muiTextBlock_SetPreedit` gives its
  caret as a `size_t`, `MUI_NO_OFFSET` where the input method hides it
  or the composition ended, in place of an `int32_t` with -1
  ([#302](https://github.com/Rawframe-Project/maul-ui/pull/302)).
- **Breaking:** `muiAccessTree_Apply` refuses a node whose text is
  longer than `MUI_MAX_TEXT_BYTES` with `mui_errorLimit` and counts it
  as misuse, where it took any `uint32_t` length before
  ([#302](https://github.com/Rawframe-Project/maul-ui/pull/302)).

### Fixed

- AT-SPI adapter: the characters before a text's first word read as
  nothing. For `"  hello"`, the word at offset 0 or 1 was an empty
  string, the word start after offset 0 was offset 0 again, and the
  word start before offset 3 was empty. As GTK, Chrome and Firefox do,
  and as the other adapters already did, the text's start is now a word
  start, so a reader gets the spaces, then `hello` after them
  ([#299](https://github.com/Rawframe-Project/maul-ui/pull/299)).

## [0.6.2](https://github.com/Rawframe-Project/maul-ui/compare/v0.6.1...v0.6.2) (2026-11-02)

This release fixes what the 1.0.0 hardening pass
([#233](https://github.com/Rawframe-Project/maul-ui/issues/233)) found
in the text queries a host calls with a content box width: they now
refuse a width that is no size instead of answering NaN or infinite
positions. The API and ABI are the same as in 0.6.1. Layouts, draw
lists, shaped text and glyph images are the same.

### Fixed

- Text component: `muiNode_HitTestText`, `muiNode_GetTextCaret`,
  `muiNode_GetTextRangeRects` and `muiNode_MoveTextPosition` laid out
  a NaN, infinite or negative width as a size. They answered
  `mui_success` with a NaN or infinite caret x or rectangles, and moved
  an editing block's scroll to follow a caret laid out at that width.
  Each now refuses such a width with `mui_errorInvalid` before laying
  anything out, so its outputs and the editing scroll stay as they
  were. `muiNode_GetTextCaret` also refuses an affinity out of range,
  as `muiNode_MoveTextPosition` already did, where it read one as
  downstream
  ([#290](https://github.com/Rawframe-Project/maul-ui/pull/290)).

## [0.6.1](https://github.com/Rawframe-Project/maul-ui/compare/v0.6.0...v0.6.1) (2026-11-01)

This release fixes what the 1.0.0 hardening pass
([#233](https://github.com/Rawframe-Project/maul-ui/issues/233)) found.
A virtual list no longer hides items after one estimated far above its
measure, token aliases can no longer form a cycle through themes, an
undo history past 4 GiB no longer overwrites itself, and the AT-SPI
adapter no longer leaks or answers `InvalidArgs` when memory runs out.
The API and ABI are the same as in 0.6.0. Layouts, draw lists, shaped
text and glyph images are the same, except a virtual list's offsets as
said below. Debug and sanitizer builds now check more of the library's
internal invariants; Release builds do not.

### Changed

- The AT-SPI adapter needs libdbus 1.12 or later, which it loads when
  the application is created. With an older libdbus,
  `muiCreateAtspiApp` answers `mui_errorPlatform`, as it does when the
  accessibility bus cannot be reached
  ([#277](https://github.com/Rawframe-Project/maul-ui/pull/277)).

### Fixed

- Virtual lists: measuring an item estimated far above its size lost
  the change to rounding, so the items after it could be placed on top
  of it. With three items estimated at 1e30 and item 0 measured at 10,
  item 1 began at 0 instead of 10, and a Debug build stopped at an
  assertion. Every offset is now exactly what a fresh build from the
  sizes gives; elsewhere offsets can differ from 0.6.0's in the last
  bits of a double
  ([#232](https://github.com/Rawframe-Project/maul-ui/pull/232)).
- Style: token aliases could form a cycle through a theme, after a
  theme's reset, or across nested themes, which left the tokens in it
  `mui_empty` on the nodes under the theme. The aliases of the context
  and of every live theme, taken together, now never form a cycle:
  `muiToken_SetAlias` and `muiTheme_SetTokenAlias` refuse an alias that
  could close one with `mui_errorInvalid` and count one misuse. This
  also refuses some aliases that no nesting of themes would close
  ([#255](https://github.com/Rawframe-Project/maul-ui/pull/255)).
- Text component: an editing block's undo history counted its bytes in
  32 bits. Past 4 GiB of recorded edits it wrapped, wrote new edits over
  older ones, and an undo put back the wrong bytes. A 64-bit history now
  grows past 4 GiB, given the memory; a 32-bit one refuses the edit that
  would not fit with `mui_errorCapacity` and keeps the text and the
  history
  ([#246](https://github.com/Rawframe-Project/maul-ui/pull/246)).
- Text component: a triple click selected a paragraph up to any
  mandatory line break. It now ends at the paragraph separators of
  UAX #9 only (LF, CR, U+001C to U+001E, NEL and U+2029), as AppKit
  does, so it selects across U+2028, a vertical tab or a form feed
  ([#270](https://github.com/Rawframe-Project/maul-ui/pull/270)).
- AT-SPI: a reply or event that failed part-way through, for want of
  memory, leaked the D-Bus containers it had opened. They are now let
  go
  ([#277](https://github.com/Rawframe-Project/maul-ui/pull/277)).
- AT-SPI: a call on the `Accessible`, `Component`, `Action` or `Text`
  interface that ran out of memory answered
  `org.freedesktop.DBus.Error.InvalidArgs`, telling the screen reader
  its call was wrong. It now answers `NoMemory`, as `Properties`
  already did; `InvalidArgs` is kept for bad arguments
  ([#278](https://github.com/Rawframe-Project/maul-ui/pull/278)).
- Building the tests: a regenerated test font now makes CMake configure
  again, so the tests embed its new bytes
  ([#264](https://github.com/Rawframe-Project/maul-ui/pull/264)).

## [0.6.0](https://github.com/Rawframe-Project/maul-ui/compare/v0.5.0...v0.6.0) (2026-10-31)

This release finishes the review of Maul UI's API before 1.0.0
([#199](https://github.com/Rawframe-Project/maul-ui/issues/199)) and
builds against Maul RHI 0.15.0. A program written for 0.5 has to
rebuild against the new headers, rename the counters listed below, read
a notification's typed fields instead of its `detail`, and give a
string's length in event and request records as `size_t`. Typing,
pasting and deleting beside a composition, and edits that run out of
memory, no longer lose text or undo history. Layouts, draw lists,
shaped text and glyph images are the same as in 0.5.0.

### Changed

- **Breaking:** a string's byte length is `size_t` in
  `muiTextEvent.length`, `muiEvent.length` and
  `muiAccessRequest.length`, as it already was in every parameter.
  Code that fills or reads these fields as `uint32_t` has to use
  `size_t`. On 64-bit, `muiTextEvent` grows from 24 to 32 bytes and
  `muiEvent` from 72 to 80, with `length` now right after `text`;
  `muiAccessRequest` keeps its 56. Offsets and ranges inside a text stay
  `uint32_t`. `muiNode_RouteText` refuses a text longer than
  `MUI_MAX_TEXT_BYTES` with `mui_errorLimit`, and the text guide states
  the rule
  ([#203](https://github.com/Rawframe-Project/maul-ui/pull/203)).
- **Breaking:** `muiNotification.detail` is replaced by four typed
  fields: `notificationsDropped` for `mui_notificationDropped`, `player`
  (`uint8_t`) for the focus kinds, `reason` (`muiDismissReason`) for
  `mui_notificationPopupDismissed` and `action` (`muiAccessAction`) for
  `mui_notificationAccessAction`. Each is 0 for the other kinds. Code
  that read `detail` reads the field of its kind, with no cast.
  `muiDismissReason` and `muiAccessAction` are now declared in
  `maul-ui/context.h`; their values stay in `maul-ui/popup.h` and
  `maul-ui/access.h`. The record grows from 16 to 28 bytes, so a
  context takes 12 bytes more for each notification its limit allows
  ([#225](https://github.com/Rawframe-Project/maul-ui/pull/225),
  [#230](https://github.com/Rawframe-Project/maul-ui/pull/230)).
- **Breaking:** counters are named for what they count.
  `muiTextService_GetFailures` is now
  `muiTextService_GetLayoutFailureCount`, and `muiVirtualList.count` is
  now `itemCount`. What each counts is the same
  ([#212](https://github.com/Rawframe-Project/maul-ui/pull/212)).
- **Breaking:** `muiDrawGradient.kind` is a `muiGradientKind`, an
  `int32_t`, instead of a `uint32_t`. Code that stores or compares it as
  `uint32_t` takes the type instead. The record keeps its 96 bytes and
  its layout, and draw lists have the same bytes
  ([#216](https://github.com/Rawframe-Project/maul-ui/pull/216)).
- **Breaking:** the renderer builds against Maul RHI 0.15.0. A host that
  hands the renderer its device, or builds Maul UI against its own copy
  of Maul RHI, has to use that release. Maul RHI's own changelog says
  what changed in its API. The renderer's shaders and pixels are the
  same
  ([#211](https://github.com/Rawframe-Project/maul-ui/pull/211)).
- `muiDrawSink_GetVisibleRect` takes a `const muiDrawSink*`, so a paint
  function holding a const sink can call it without a cast. Callers
  with a non-const sink compile unchanged
  ([#222](https://github.com/Rawframe-Project/maul-ui/pull/222)).
- The kinds a drag offers and a node accepts have a type of their own,
  `muiDropKinds`, declared in `maul-ui/pointer.h` and used by
  `muiInteractionStyle.accepts`, `muiContext_OfferDrop` and
  `muiPointerRecord.dropKind`. It is still `uint32_t`, so no caller
  changes
  ([#223](https://github.com/Rawframe-Project/maul-ui/pull/223)).

### Fixed

- Text component: `muiTextBlock_Type` and `muiTextBlock_Paste` read a
  text past `MUI_MAX_TEXT_BYTES`, and grew the service's scratch to its
  size, before they refused it; a string shorter than the length given
  with it was read past its end. Every way a text comes in now refuses
  such a length with `mui_errorLimit` before reading a byte. A
  `muiTextBlock_Compose` refused for its segments, its length or its
  fit, or for want of memory, took the selection out anyway; it now
  keeps the text, the selection and the undo history. A composition
  over a selection goes at the selection's start
  ([#202](https://github.com/Rawframe-Project/maul-ui/pull/202)).
- Text component: `muiNode_HandleEditEvent` read through a NULL pointer
  for a text event with no text and a nonzero length. It now answers
  `mui_errorInvalid` and counts one misuse
  ([#210](https://github.com/Rawframe-Project/maul-ui/pull/210)).
- Text component: an edit that ran out of memory emptied the block's
  whole undo history. It now answers `mui_errorCapacity` with the text,
  the selection and the history as they were
  ([#215](https://github.com/Rawframe-Project/maul-ui/pull/215)).
- Text component: typing, pasting or deleting while a composition was
  shown took the composition out as a change of its own first, so a
  call then refused for its limit or for want of memory lost the
  composition's text. The composition now goes in the same change as
  the edit, and a refused edit leaves it shown
  ([#220](https://github.com/Rawframe-Project/maul-ui/pull/220),
  [#226](https://github.com/Rawframe-Project/maul-ui/pull/226)).
- `muiDrawSink_GetVisibleRect` with a NULL output on a live sink counted
  no misuse, while the other sink calls count one for a bad argument. It
  now counts one on the sink's context
  ([#228](https://github.com/Rawframe-Project/maul-ui/pull/228)).

## [0.5.0](https://github.com/Rawframe-Project/maul-ui/compare/v0.4.0...v0.5.0) (2026-10-31)

Maul UI now follows the Maul family's rules for enumeration types,
counter names and the outputs of a call that does not succeed, and
builds against Maul RHI 0.14.0. A program written for 0.4 has to
rebuild against the new headers, rename the counters listed below, and
stop reading the part of an answer a call wrote before it failed.
Layouts, draw lists, shaped text and glyph images have the same content
as in 0.4.0, but a draw command's image record lays out its repeat
fields differently.

### Changed

- **Breaking:** every public enumeration type is `int32_t` for a kind,
  mode or choice, and `uint32_t` for a set of bits. Before, most were
  `uint8_t` or `uint16_t`, so the structs that hold them change layout:
  among others `muiLayoutStyle`, `muiVisualStyle`, `muiTextStyle`,
  `muiEvent`, `muiPointerRecord`, `muiAccessNode`, `muiCondition`,
  `muiEnvironment` and `muiTextEditRules` grow. `muiDrawCommand` keeps
  its 152 bytes, but an image command's `repeatX` is four bytes, so its
  `repeatY` moves from offset 89 to 92. `muiPropertyMask` stays
  `uint64_t`. Every check of a kind refuses -1 and `INT32_MIN` as well
  as values past the last. `muiNode_RouteKey` refuses a key code above
  0xFFFF, and `muiNode_MoveTextPosition` refuses a starting position
  whose affinity is neither value
  ([#192](https://github.com/Rawframe-Project/maul-ui/pull/192)).
- **Breaking:** counters are named for what they count.
  `muiWorkCounts`' `styled`, `sized`, `measured` and `painted` are now
  `styleCount`, `sizeCount`, `measureCount` and `paintCount`, and
  `muiPointerRecord.dropped` is now `recordsDropped`. What each counts
  is the same
  ([#193](https://github.com/Rawframe-Project/maul-ui/pull/193)).
- **Breaking:** a call whose first parameter is an owner object now
  zeroes the caller's array or buffer over its whole capacity whenever
  it answers anything but `mui_success` or `mui_errorBusy`: a failure,
  `mui_empty` and a capacity failure alike. Before, it left the array as
  it was, or wrote the part of the answer that fit. This covers
  `muiNode_GetAccessRelation`, `muiAccessTree_GetShownChildren`,
  `muiAccessTree_GetName`, `muiAccessTree_GetTextRects`,
  `muiAccessTree_Write`, the four `muiTextService_Render` calls and
  `muiGlyphAtlas_TakeUpdates`. After a capacity failure, ask again with
  the count or length the call gives
  ([#166](https://github.com/Rawframe-Project/maul-ui/pull/166)).
- **Breaking:** a call refused with `mui_errorBusy`, because host code
  its owner was running made it, writes none of its outputs, single
  values and buffers alike. Before, it cleared them, though the call in
  progress may have been filling them: for example an allocator calling
  `muiTextBlock_Undo` while text was typed set the outer call's
  `changed` to false. A creation still clears the id it gives on any
  failure. A program that read a cleared output after a busy refusal
  now reads what was there before the call
  ([#173](https://github.com/Rawframe-Project/maul-ui/pull/173)).
- **Breaking:** the renderer builds against Maul RHI 0.14.0. A host that
  hands the renderer its device, or builds Maul UI against its own copy
  of Maul RHI, has to use that release. Maul RHI's own changelog says
  what changed in its API. The renderer's shaders and pixels are the
  same
  ([#195](https://github.com/Rawframe-Project/maul-ui/pull/195)).
- The window glue: at a Maul Window input reset of the window that holds
  a field, a host now takes the field's composition out with an empty
  preedit (`muiTextBlock_ShowPreedit`), as Maul Window asks since its
  0.6.0. A reset of another window, or a gamepad's, leaves it. The glue
  cannot do this itself, because the host hands preedits to its field.
  The headers, the user guide and the text sample say and do so
  ([#161](https://github.com/Rawframe-Project/maul-ui/pull/161)).

### Fixed

- Text component: `muiDestroyFont`, `muiDestroyFontFamily` and
  `muiDestroyTextBlock` freed the object's memory before its id went
  stale. An allocator's free that read the object back could read freed
  memory: `muiFontFamily_MatchFace` on the family being destroyed read
  its freed faces, and `muiTextBlock_GetText` answered a pointer into
  freed text. The id is now stale before any free runs, and such a call
  answers `mui_errorStale`
  ([#189](https://github.com/Rawframe-Project/maul-ui/pull/189)).
- Samples: a window's surface took the first 8-bit color in Rec. 709 it
  listed, whatever its transfer and range, so on a display whose driver
  lists a linear or extended color first the samples showed wrong
  colors. They now ask Maul RHI for 8-bit sRGB
  (`mrhiSuggestSurfaceColor`)
  ([#197](https://github.com/Rawframe-Project/maul-ui/pull/197)).

## [0.4.0](https://github.com/Rawframe-Project/maul-ui/compare/v0.3.3...v0.4.0) (2026-10-30)

Maul UI now follows the Maul family's rules for names, results and
outputs, and builds against the latest Maul Tween, Maul Unicode, Maul
RHI and Maul Window. A program written for 0.3 has to change the names
and result checks listed under Changed and Removed. Apart from the
fixes below, layouts, shaped text and glyph images are the same as in
0.3.3. Draw lists have the same content, but a box record is now 132
bytes.

### Changed

- **Breaking:** public functions are renamed by the family's naming
  rule. A call on one object is now `muiObject_Verb`, where the object
  is the kind of the call's first id, or the context or service the call
  acts on. Creation, defaults and calls that act on no object keep
  `muiVerbNoun`. Parameters and behaviour are the same unless noted.
  `muiNode_CapturePointer` takes the node before the pointer, and
  `muiNode_EnableAccess` takes a bool in place of the old enable and
  disable pair
  ([#149](https://github.com/Rawframe-Project/maul-ui/pull/149)). Every
  new name in this release, with those of the changes below:

  | 0.3 | 0.4 |
  |---|---|
  | `muiResultName` | `muiGetResultName` |
  | `muiAccessRoleName` | `muiGetAccessRoleName` |
  | `muiNodeIdOfAccess` | `muiGetNodeOfAccessId` |
  | `muiAccessIdOf` | `muiNode_GetAccessId` |
  | `muiGetContextMisuse` | `muiContext_GetMisuse` |
  | `muiGetWorkCounts` | `muiContext_GetWorkCounts` |
  | `muiNextNotification` | `muiContext_TakeNotification` |
  | `muiNextPointerRecord` | `muiContext_TakePointerRecord` |
  | `muiDispatchPointerRecord` | `muiContext_DispatchPointerRecord` |
  | `muiPerformAccessAction` | `muiContext_PerformAccessAction` |
  | `muiGetDrawList` | `muiContext_GetDrawList` |
  | `muiSetClickRule` | `muiContext_SetClickRule` |
  | `muiSetDragThreshold` | `muiContext_SetDragThreshold` |
  | `muiSetScrollRule` | `muiContext_SetScrollRule` |
  | `muiSetContextEnvironment` | `muiContext_SetEnvironment` |
  | `muiGetContextEnvironment` | `muiContext_GetEnvironment` |
  | `muiSetAccessTextFunction` | `muiContext_SetAccessTextFunction` |
  | `muiSetEventFunction` | `muiContext_SetEventFunction` |
  | `muiFocus_Set` | `muiContext_SetFocus` |
  | `muiFocus_Get` | `muiContext_GetFocus` |
  | `muiPointer_ReleaseCapture` | `muiContext_ReleasePointerCapture` |
  | `muiPointer_GetState` | `muiContext_GetPointerState` |
  | `muiPointer_Offer` | `muiContext_OfferDrop` |
  | `muiPointer_SetCapture(context, pointer, nodeId)` | `muiNode_CapturePointer(context, nodeId, pointer)` |
  | `muiComputeLayout` | `muiNode_ComputeLayout` |
  | `muiIsUpdatePending` | `muiNode_IsUpdatePending` |
  | `muiBuildDrawList` | `muiNode_BuildDrawList` |
  | `muiBuildAccessUpdate` | `muiNode_BuildAccessUpdate` |
  | `muiHitTest` | `muiNode_HitTest` |
  | `muiFocus_Move` | `muiNode_MoveFocus` |
  | `muiFocus_MoveToward` | `muiNode_MoveFocusToward` |
  | `muiKeyInput` | `muiNode_RouteKey` |
  | `muiTextInput` | `muiNode_RouteText` |
  | `muiNavigationInput` | `muiNode_RouteNavigation` |
  | `muiWheelInput` | `muiNode_RouteWheel` |
  | `muiPointerInput` | `muiNode_RoutePointer` |
  | `muiAccess_Enable(context, rootId)` | `muiNode_EnableAccess(context, rootId, true)` |
  | `muiAccess_Disable(context, rootId)` | `muiNode_EnableAccess(context, rootId, false)` |
  | `muiNode_SetItem` | `muiNode_BindVirtualItem` |
  | `muiNode_ClearItem` | `muiNode_UnbindVirtualItem` |
  | `muiNode_GetItem` | `muiNode_GetBoundVirtualItem` |
  | `muiSetTokenValue` | `muiToken_SetValue` |
  | `muiSetTokenAlias` | `muiToken_SetAlias` |
  | `muiGetTokenValue` | `muiToken_GetValue` |
  | `muiTextHitTest` | `muiNode_HitTestText` |
  | `muiTextGetCaret` | `muiNode_GetTextCaret` |
  | `muiTextGetRangeRects` | `muiNode_GetTextRangeRects` |
  | `muiTextMove` | `muiNode_MoveTextPosition` |
  | `muiTextEditEvent` | `muiNode_HandleEditEvent` |
  | `muiTextEditMove` | `muiNode_MoveEditCaret` |
  | `muiTextEditPress` | `muiNode_HandleEditPress` |
  | `muiTextEditDrag` | `muiNode_HandleEditDrag` |
  | `muiTextPerformAccessAction` | `muiPerformTextAccessAction` |
  | `muiTextEditDef`, `muiDefaultTextEditDef` | `muiTextEditRules`, `muiDefaultTextEditRules` |
  | `muiTextBaseline` | `muiMeasureTextBaseline` |
  | `muiAccessTextOf` | `muiReadAccessText` |
  | `muiGetTextServiceMisuse` | `muiTextService_GetMisuse` |
  | `muiGetTextServiceFailures` | `muiTextService_GetFailures` |
  | `muiSetDefaultFont` | `muiTextService_SetDefaultFont` |
  | `muiSetFallbackFonts` | `muiTextService_SetFallbackFonts` |
  | `muiRenderGlyph` | `muiTextService_RenderGlyph` |
  | `muiRenderColorGlyph` | `muiTextService_RenderColorGlyph` |
  | `muiRenderGlyphField` | `muiTextService_RenderGlyphField` |
  | `muiRenderGlyphMultiField` | `muiTextService_RenderGlyphMultiField` |
  | `muiGlyphAtlas_Get` | `muiGlyphAtlas_GetGlyph` |
  | `muiGlyphAtlas_GetColor` | `muiGlyphAtlas_GetColorGlyph` |
  | `muiGlyphAtlas_GetField` | `muiGlyphAtlas_GetGlyphField` |
  | `muiGlyphAtlas_GetMultiField` | `muiGlyphAtlas_GetGlyphMultiField` |
  | `muiGlyphAtlas_NextFrame` | `muiGlyphAtlas_BeginFrame` |
  | `muiGetAccessTreeMisuse` | `muiAccessTree_GetMisuse` |
  | `muiAccessTree_Count` | `muiAccessTree_GetNodeCount` |
  | `muiGetAndroidAdapterMisuse` | `muiAndroidAdapter_GetMisuse` |
  | `muiGetAriaAdapterMisuse` | `muiAriaAdapter_GetMisuse` |
  | `muiGetAtspiAppMisuse` | `muiAtspiApp_GetMisuse` |
  | `muiGetNsAdapterMisuse` | `muiNsAdapter_GetMisuse` |
  | `muiGetUiaAdapterMisuse` | `muiUiaAdapter_GetMisuse` |
  | `muiGetUikitAdapterMisuse` | `muiUikitAdapter_GetMisuse` |
  | `muiAriaActionFunction`, `muiAtspiActionFunction`, `muiAndroidActionFunction`, `muiNsActionFunction`, `muiUiaActionFunction`, `muiUikitActionFunction`, `muiWindowAccessActionFunction` | `muiAccessActionFunction` |
  | `muiRangeAxis`, `muiListAxis` (`mui_rangeHorizontal`, `mui_listVertical`, ...) | `muiAxis` (`mui_axisHorizontal`, `mui_axisVertical`) |
  | `muiTextDirection` (`mui_textInherit`, `mui_textLeftToRight`, `mui_textRightToLeft`), `muiDirectionMatch` (`mui_directionAny`, ...) | `muiInlineDirection` (`mui_inlineInherit`, `mui_inlineLeftToRight`, `mui_inlineRightToLeft`) |
  | `mui_popupNone`, `mui_popupMenu`, `mui_popupListBox`, `mui_popupTree`, `mui_popupGrid`, `mui_popupDialog` (aria-haspopup) | `mui_hasPopupNone`, `mui_hasPopupMenu`, `mui_hasPopupListBox`, `mui_hasPopupTree`, `mui_hasPopupGrid`, `mui_hasPopupDialog` |
  | `muiRange` (a condition's interval) | `muiInterval` |
  | `muiWindowSetComposition` | `muiTextBlock_SetPreedit` |
  | `muiWindowCompose` | `muiTextBlock_ShowPreedit` |
  | `muiWindowGlue_Paste` | `muiTextBlock_PasteFromWindow` |
  | `muiWindowGlue_WriteClipboard` | `muiWriteWindowClipboard` |
  | `muiWindowGlue_SetCaret` | `muiNode_SetWindowCaret` |
  | `muiWindowGlue_SetTextCaret` | `muiNode_SetWindowTextCaret` |
  | `muiWindowGlue_RequestKeyboard` | `muiNode_RequestWindowKeyboard` |
  | `muiWindowAccess_HasAdapter` | `muiWindowAccess_IsAdapterCreated` |

- **Breaking:** fields renamed. `muiWindowGlueDef.gamepads` is now
  `enableGamepads`
  ([#149](https://github.com/Rawframe-Project/maul-ui/pull/149)).
  `muiRhiRendererDef.imageContext` is now `imageUser`,
  `muiWindowGlueDef.gamepadContext` is now `gamepadUser`, and
  `muiLayoutInput.measureUser` is now `user`, which goes to both the
  measure and the baseline functions
  ([#104](https://github.com/Rawframe-Project/maul-ui/pull/104)).
  `muiNotification.count` is now `detail`. A dropped pointer record
  gives its count in the new `muiPointerRecord.dropped`, and its
  `clickCount` is 0
  ([#108](https://github.com/Rawframe-Project/maul-ui/pull/108)).
- **Breaking:** a value range's and a virtual list's `axis` take
  `muiAxis`. `muiNode_GetScrollThumb` takes a `muiAxis` in place of
  `bool horizontal`, and refuses an unknown axis. A layout style's
  `textDirection` and a condition's `direction` take
  `muiInlineDirection`. For a condition, inherit holds for either
  direction, as "any" did
  ([#95](https://github.com/Rawframe-Project/maul-ui/pull/95)).
- **Breaking:** results take the family's values. `mui_errorFormat` is
  now -8, `mui_errorVersion` is -7, and `mui_errorState` is -6. What
  `mui_errorState` used to mean, host code calling back into the object
  it serves, is now `mui_errorBusy` (-10). `mui_errorState` now answers
  the editor's calls on a block that is not editing, which used to be
  `mui_errorInvalid`, and counts no misuse. `mui_errorUnsupported` (-4)
  is new. It answers an atlas getter on an atlas of another format,
  which used to be `mui_errorInvalid`, and a WOFF or WOFF2 font, which
  used to be `mui_errorFormat`. `mui_errorLimit` (-9) is new too. It
  answers a count or size past a published bound, which used to be
  `mui_errorInvalid`, and counts one misuse. Each such bound is now a
  `MUI_MAX_` or `MUI_MIN_` constant, and a context limit can be at most
  2^31 - 2
  ([#126](https://github.com/Rawframe-Project/maul-ui/pull/126)).
- **Breaking:** a call whose first parameter is a context, text service,
  access tree, glyph atlas, draw sink, adapter, AT-SPI application or
  window glue now clears its outputs when it fails, before checking
  anything: zeros, null ids, NULL, false or 0. It also leaves zeros with
  `mui_empty`, unless its header says otherwise. A count, length or
  image size that a capacity failure reports is still given. The class
  getters copy their result only on success. Each output's documentation
  says what a failure leaves
  ([#87](https://github.com/Rawframe-Project/maul-ui/pull/87)).
- **Breaking:** `muiTextBlock_SetEditing` refuses NULL rules with
  `mui_errorInvalid`. End editing with the new
  `muiTextBlock_ClearEditing`
  ([#150](https://github.com/Rawframe-Project/maul-ui/pull/150)).
- **Breaking:** a measure function's NaN width or height, and a baseline
  function's +infinity, now mean content that could not be measured.
  They used to be read as 0 and as no baseline. `muiNode_ComputeLayout`
  lays such content out as empty, measures it again on the next layout,
  and answers `mui_errorCapacity`. A paint function that could not paint
  calls the new `muiDrawSink_Fail`, so the node is painted again on the
  next build, which answers `mui_errorCapacity`. The text component does
  both when memory runs out
  ([#136](https://github.com/Rawframe-Project/maul-ui/pull/136)).
- **Breaking:** while a text call given a `muiTextHost` runs, host code
  it calls (the service's allocator, FreeType's memory through it, the
  clipboard writer) may read the host's context but not change it. A
  change answers `mui_errorBusy` and counts one misuse, and
  `muiDestroyContext` does nothing
  ([#130](https://github.com/Rawframe-Project/maul-ui/pull/130)).
- **Breaking:** style: `muiState` is a `uint16_t`, so eight states can
  be added later without moving anything. The conditions' variants start
  at 17 (`mui_variantCondition0`), and variants 9 to 16 are refused.
  `muiNode_SetStates` refuses a bit that names no state
  ([#91](https://github.com/Rawframe-Project/maul-ui/pull/91)).
- **Breaking:** draw list: the records lose their reserved fields, so a
  box record is 132 bytes. The other records keep their sizes
  ([#122](https://github.com/Rawframe-Project/maul-ui/pull/122)).
- **Breaking:** glyphs: `muiAtlasFormat` is a `uint8_t`, so a glyph
  atlas def's and an atlas page's `format` are one byte. The constants
  keep their names and values
  ([#88](https://github.com/Rawframe-Project/maul-ui/pull/88)).
- **Breaking:** the dependencies move to Maul Tween 0.12.0, Maul Unicode
  0.8.0, Maul RHI 0.13.0 and Maul Window 0.7.0. A program that builds
  Maul UI against its own copy of one of them has to provide the same
  release. Each one's own changelog says what changed in its API
  ([#152](https://github.com/Rawframe-Project/maul-ui/pull/152),
  [#155](https://github.com/Rawframe-Project/maul-ui/pull/155),
  [#156](https://github.com/Rawframe-Project/maul-ui/pull/156)).
  - The renderer: a host that hands the renderer its device uses Maul
    RHI 0.13.0. Its own shader containers have to be version 2, and
    pipeline caches written by an older Maul RHI are refused. New
    buffers and textures read as zeros in the first frame that uses
    them, cleared in a pass of Maul RHI's own, so the host's pass ids
    start at 2
    ([#109](https://github.com/Rawframe-Project/maul-ui/pull/109)). On
    D3D12, the quad shader's float math now runs as written, as it does
    on the other APIs, so a pixel can differ from 0.3 by rounding
    ([#156](https://github.com/Rawframe-Project/maul-ui/pull/156)).
  - The window glue: configuring stops, with a message naming both
    releases, when the Maul Unicode release that Maul Window names
    differs from Maul UI's
    ([#155](https://github.com/Rawframe-Project/maul-ui/pull/155)).
- The library is smaller on WebAssembly, where entering the float
  environment now costs nothing
  ([#115](https://github.com/Rawframe-Project/maul-ui/pull/115)). On
  32-bit x86 it is built with SSE math, as the rest of the family is
  ([#69](https://github.com/Rawframe-Project/maul-ui/pull/69)).

### Added

- `muiTextBlock_ClearEditing` ends a block's editing
  ([#150](https://github.com/Rawframe-Project/maul-ui/pull/150)).
- `muiNode_IsAccessEnabled` tells whether a root's accessibility is on
  ([#149](https://github.com/Rawframe-Project/maul-ui/pull/149)).
- `muiDrawSink_Fail` lets a paint function report that it could not
  paint ([#136](https://github.com/Rawframe-Project/maul-ui/pull/136)).
- `mui_errorUnsupported`, `mui_errorLimit` and the `MUI_MAX_` and
  `MUI_MIN_` bounds they answer for
  ([#126](https://github.com/Rawframe-Project/maul-ui/pull/126)).

### Fixed

- Accessibility, macOS: with VoiceOver on, Tab could move the focus back
  to the control it had just left, or stop moving it. A focus move
  between nodes that are shown anyway no longer reports a shown change,
  so VoiceOver is no longer told that the layout changed. Android sends
  no subtree change for such a move, as Android's own views do
  ([#121](https://github.com/Rawframe-Project/maul-ui/pull/121),
  [#142](https://github.com/Rawframe-Project/maul-ui/pull/142)).
- Text component: a host's allocator that destroyed or changed the
  context during a text call (a hit test, caret, range or editor call)
  could make the call read freed memory
  ([#130](https://github.com/Rawframe-Project/maul-ui/pull/130)).
- Glyphs: a colour font with a reversed COLR clip box, or with a CBDT or
  sbix bitmap of 2^28 pixels or more, could make
  `muiTextService_RenderColorGlyph` and a colour atlas write past their
  memory. Such a glyph is now refused with `mui_errorFormat`, and the
  font's other glyphs draw as before. The PNG decoder counts its sizes
  in 64 bits
  ([#120](https://github.com/Rawframe-Project/maul-ui/pull/120)).
- Text component: when memory runs out, an editing field scrolled to its
  caret answered hit tests, carets and range rectangles for the
  unscrolled text. These calls now answer `mui_errorCapacity`. A replace
  from a screen reader whose paste failed left the selection moved; it
  now restores the selection
  ([#135](https://github.com/Rawframe-Project/maul-ui/pull/135)).
- Text component: text that could not be measured or painted for lack of
  memory stayed empty until the host marked it changed. Now it is
  measured and painted again on the next frame
  ([#136](https://github.com/Rawframe-Project/maul-ui/pull/136)).
- Editing: after an edit took out a composition whose two sides join
  into one character (ill-formed UTF-8), the caret could land inside
  that character. It now goes to the next character start
  ([#97](https://github.com/Rawframe-Project/maul-ui/pull/97)).
- Layout: a flex column with an aspect ratio, stretched in a single-line
  row of definite height, resolved its children's percentage heights
  against its ratio's height instead of its stretched height, as Chrome
  and Firefox do
  ([#128](https://github.com/Rawframe-Project/maul-ui/pull/128)).

### Removed

- `muiNode_SetLayoutStyle`. Call `muiNode_SetLayoutValues` with
  `MUI_LAYOUT_PROPERTIES`
  ([#108](https://github.com/Rawframe-Project/maul-ui/pull/108)).
- `MUI_MAX_DRAW_STOPS`. Use `MUI_MAX_GRADIENT_STOPS`, which is also 4
  ([#108](https://github.com/Rawframe-Project/maul-ui/pull/108)).

## [0.3.3](https://github.com/Rawframe-Project/maul-ui/releases/tag/v0.3.3) (2026-10-25)

### Fixed

- A fling's decay rate comes from Maul Tween's
  `mtwnMakeDecayFromDeceleration`, whose logarithm is correctly rounded
  more often than maul-ui's own. The rate changes in its last bit for
  about 0.9% of deceleration rates; the default, 0.998, is unchanged,
  and iOS's "fast" 0.99 moves by one ulp. No fling or drag output moved
  in a grid of 60,047 fling frames and 23,780 drags at 0.998 and 0.99,
  nor in 320 million sampled offsets at 0.99, but an offset within
  about 1e-16 of a float rounding boundary may still round differently
  ([#66](https://github.com/Rawframe-Project/maul-ui/pull/66)).

## [0.3.2](https://github.com/Rawframe-Project/maul-ui/releases/tag/v0.3.2) (2026-10-25)

### Fixed

- With overscroll on, a pan that catches the children at or past the
  scrollport's extent beyond a limit goes on from where they are. The
  pan used to start at the limit, so the children jumped back by the
  whole overscroll on the first move: 201 units under the finger after
  a fast fling in the reproduction in
  [#64](https://github.com/Rawframe-Project/maul-ui/issues/64). Such a pan now takes a band twice as wide
  as the overscroll it caught, for that pan only. Twice is the
  library's own choice, and what iOS does here is unverified. Below the
  scrollport's extent nothing changes, and the spring back after
  release is unchanged
  ([#63](https://github.com/Rawframe-Project/maul-ui/pull/63)).

### Changed

- The text component's wasm is 557,106 bytes, from 615,064 (87% of its
  640,000 budget, from 96%). FreeType is built without the Adobe Glyph
  List, which only makes a Unicode charmap from glyph names: the text
  component maps characters through HarfBuzz and calls no FreeType
  charmap or glyph-name function. The bytecode interpreter stays,
  since FreeType runs it for tricky fonts. Results do not change
  ([#62](https://github.com/Rawframe-Project/maul-ui/pull/62)).

## [0.3.1](https://github.com/Rawframe-Project/maul-ui/releases/tag/v0.3.1) (2026-10-25)

### Fixed

- On Windows, a program using maul-ui-window now times flings, double
  clicks and wheel latching from when the input happened, as on every
  other platform. Input that waited behind a long frame or a modal loop
  was timed by that wait: a fling could take the wrong velocity, two
  clicks could be counted wrongly as a double click or not, and a wheel
  turn could latch to the wrong scroll container. maul-ui-window now
  takes Maul Window 0.4.0, which stamps Windows input with the time it
  happened. Gamepad repeat is unchanged.
  ([#59](https://github.com/Rawframe-Project/maul-ui/pull/59))

### Changed

- The reference renderer takes Maul RHI 0.3.0 (from 0.0.1). Drawing is
  unchanged on Vulkan. On D3D12 the renderer's upload can now run on
  the copy queue, with the drawing waiting for it. Maul RHI's changelog
  lists what else changes for a program that also calls it directly.
  ([#58](https://github.com/Rawframe-Project/maul-ui/pull/58))
- The core takes Maul Tween 0.2.1 (from 0.1.0) and the text component
  Maul Unicode 0.1.0 (from 0.0.1). Results are unchanged. In wasm the
  core grows by about 0.5 KB and the text component by 0.3 KB.
  ([#56](https://github.com/Rawframe-Project/maul-ui/pull/56),
  [#57](https://github.com/Rawframe-Project/maul-ui/pull/57))

## [0.3.0](https://github.com/Rawframe-Project/maul-ui/releases/tag/v0.3.0) (2026-10-25)

### Changed

- **Breaking:** with overscroll on, a touch pan past a limit moves the
  children by Maul Tween's rubber band, iOS's `c x d / (c x + d)`
  computed in double and rounded once, in place of Maul UI's own float
  form. During such a drag the overscroll offset, and so the drawn
  transform and the draw list's bytes, can change in the last bits: by
  at most 2.4e-4 units, which no screen shows, and toward the exact
  value near the limit, where the float form lost precision. Springing
  back, flings and scrolling without overscroll are unchanged.
  ([#50](https://github.com/Rawframe-Project/maul-ui/pull/50))
- Flings and the spring back from overscroll come from Maul Tween's
  decay and spring. On every input measured they give the same bits as
  before; elsewhere a value can rarely differ by one float step.
  ([#49](https://github.com/Rawframe-Project/maul-ui/pull/49))

## [0.2.1](https://github.com/Rawframe-Project/maul-ui/releases/tag/v0.2.1) (2026-10-25)

### Fixed

- With overscroll on, a touch fling no longer throws the content far
  past a limit that layout moved behind where the fling began, when the
  fling heads back toward it. A fling up at 1,000 units a second from
  357, whose limit fell from 400 to 100, drew the content about 20,650
  units past the new limit and brought it back over about 400 ms. Such a
  fling now stops at the new limit, as one moving away from it already
  did. Other flings, and all scrolling without overscroll, are
  unchanged.
  ([#47](https://github.com/Rawframe-Project/maul-ui/pull/47))

## [0.2.0](https://github.com/Rawframe-Project/maul-ui/releases/tag/v0.2.0) (2026-10-24)

### Changed

- Easing curves and springs come from Maul Tween, the family's
  animation library, in place of Maul UI's own. Maul UI now fetches
  Maul Tween 0.1.0 and links it. A timed transition with an easing
  keyword or a cubic Bezier, and rarely a spring, can give a value one
  float step from what 0.1.0 gave, toward the exact curve: about 1% of
  values on a curve and about 3 in 100,000 on a spring. Linear
  transitions, and the frame on which a spring comes to rest, are
  unchanged.
  ([#37](https://github.com/Rawframe-Project/maul-ui/pull/37))

### Fixed

- A host that runs its threads with flush-to-zero, denormals-are-zero
  or another rounding mode now gets the same layout, drawing, hit
  testing, accessibility and text results as every other host. Every
  call that computes (public functions, and the calls platforms make
  into the accessibility adapters) switches to the library's
  floating-point setting and gives the thread's back on return.
  Functions the host passes (measure, baseline, paint, access text,
  events, the clipboard writer, the allocator and the adapters' action
  functions) run in the host's own setting. Results in the default
  setting do not change.
  ([#42](https://github.com/Rawframe-Project/maul-ui/pull/42))
- Ill-formed UTF-8 is shaped the way the rest of the text component
  reads it: each maximal ill-formed subpart becomes one U+FFFD, so caret
  moves and hit tests no longer land inside a character.
  ([#28](https://github.com/Rawframe-Project/maul-ui/pull/28))
- An edit whose bytes join the characters beside them no longer leaves
  the caret inside the joined character, where the next keystroke split
  it. A composition's caret at its end is checked too.
  ([#29](https://github.com/Rawframe-Project/maul-ui/pull/29))
- Undo after `muiTextBlock_EndComposition` no longer loses text: the
  kept composition is recorded in the edit history.
  ([#30](https://github.com/Rawframe-Project/maul-ui/pull/30))
- The WebGPU quad shader embedded in the renderer matches its source
  again.
  ([#25](https://github.com/Rawframe-Project/maul-ui/pull/25))

## [0.1.0](https://github.com/Rawframe-Project/maul-ui/compare/v0.0.1...v0.1.0) (2026-10-24)

A release of fixes that change the API: a program built against 0.0.1
must be rebuilt, and code that compares results to `mui_errorInvalid`
may need to look for `mui_errorFormat` instead.

### Changed

- The access tree, AT-SPI application and ARIA, Android,
  NSAccessibility, UI Automation and UIKit adapter defs carry the
  version of the headers the program was built with, as the context
  and text service defs do. A def built against other headers is
  refused with `mui_errorVersion` before anything else in it is read
  ([#22](https://github.com/Rawframe-Project/maul-ui/pull/22)).
- Bad data that another program controls is refused with
  `mui_errorFormat` and no longer counts as misuse, so every
  `mui_errorInvalid` is now a bug in the host
  ([#19](https://github.com/Rawframe-Project/maul-ui/pull/19)):
  - `muiCreateFont` returns `mui_errorFormat` for font data shorter
    than a header or longer than 2^31 - 1 bytes;
  - `muiPerformAccessAction` returns it for a screen reader's value or
    point that is not finite;
  - `muiTextPerformAccessAction` returns it for offsets that are not
    character starts of the text as it is now, or a field no longer
    editing.

### Removed

- The library no longer exports `muiDefaultAccessTreeDef`,
  `muiDefaultAtspiAppDef`, `muiDefaultAriaAdapterDef`,
  `muiDefaultAndroidAdapterDef`, `muiDefaultNsAdapterDef`,
  `muiDefaultUiaAdapterDef` or `muiDefaultUikitAdapterDef`. They are
  `static inline` in the headers, so they stamp the program's version
  ([#22](https://github.com/Rawframe-Project/maul-ui/pull/22)).

### Fixed

- Layout no longer hangs on a child far wider than its row that is
  shrunk onto its minimum width
  ([#17](https://github.com/Rawframe-Project/maul-ui/issues/17)).
- The NSAccessibility, Android and ARIA adapters no longer pass a
  screen reader's value that is not finite, or lies outside the
  range, to the program's action function, as the AT-SPI and UI
  Automation adapters already did not
  ([#19](https://github.com/Rawframe-Project/maul-ui/pull/19)).

## [0.0.1](https://github.com/Rawframe-Project/maul-ui/releases/tag/v0.0.1) (2026-10-23)

The first release: a retained UI core that lays out, styles, draws,
takes input and speaks to screen readers, the same on every platform.

### Added

- A context holding the interface as a tree of nodes, with ids that
  never name a destroyed node's successor, limits fixed at creation and
  no allocation during a frame.
- CSS flexbox layout with wrapping, gaps, automatic margins, aspect
  ratios, absolute placement with anchors, baseline alignment,
  right-to-left mirroring and safe-area padding, held to Chrome on over
  a thousand fixtures. A frame where nothing changed does no work.
- Style in fixed layers: classes and node types with state variants,
  conditions on a node's size and on the viewport, input modality, text
  scale and reduced motion, and values set on the node itself. Design
  tokens with aliases, themes scoped to subtrees, and transitions,
  timed or spring, that move colors in Oklab.
- A draw list of boxes with rounded corners, borders and gradients,
  shadows, nine-slice images and glyph runs, with clip chains and
  transforms a renderer can batch across, snapped to device pixels and
  the same bytes on every platform. Content the program draws itself
  goes into the list through a paint function.
- A text component on FreeType and HarfBuzz: shaping, bidirectional
  text, line breaking, rich-text spans, font fallback, families and
  variable fonts, and glyph images as coverage, multi-channel distance
  fields and colour (COLR, CBDT and sbix).
- Text fields with selection, word and line movement, undo, input
  method compositions, passwords, number filters, maximum lengths, PC
  and Mac keymaps and the program's clipboard.
- Input: hit testing through rounded clips, scrolling and scales;
  hover, press, clicks and pointer capture; focus for up to eight
  players with Tab order and directional navigation for keys and
  gamepads; drags, drag and drop, sliders; routing to the program with
  what the interface leaves passed to the game behind it.
- Scrolling with eased steps, touch panning, flings and optional
  overscroll; virtual lists that keep only the rows near the viewport
  and hold the scroll position through edits; popups placed beside an
  anchor and dismissed by a press outside or Escape; dialogs and menus
  as layers; exits that play out before a node goes.
- An accessibility tree built from what the interface already holds,
  with adapters for UI Automation, AT-SPI, NSAccessibility,
  UIAccessibility, Android and the web's ARIA, including text being read
  and edited.
- `maul-ui-rhi`, a reference renderer on Maul RHI, which can also draw
  a panel in 3D against the scene's depth.
- `maul-ui-window`, the glue to Maul Window: input, gamepads, input
  methods, the clipboard, the on-screen keyboard and the platform's
  accessibility adapter for a window.
- Support for Linux, Windows with `clang-cl`, macOS, iOS, Android and
  the web, with Emscripten or Clang's wasm32-wasi; a static or shared
  library, a CMake package and a pkg-config module.

### Changed

- For programs moving from an earlier build of Maul UI (0.6.1 and
  before): `MUI_DEF_VERSION` is now `MUI_ABI_VERSION`, and before 1.0 it
  carries the whole version, patch included. `muiCreateContext` and
  `muiCreateTextService` now refuse a def built with the headers of any
  other release, another patch release too, with `mui_errorVersion`.
  `muiDefaultContextDef` and `muiDefaultTextServiceDef` are inline and
  stamp the headers' version, so build against the headers of the exact
  library you link.
