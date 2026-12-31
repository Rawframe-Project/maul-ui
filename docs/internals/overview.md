# Overview

Maul UI is a retained UI core. The host keeps its interface as a tree of nodes in a context. It writes sizes, flex fields, classes and content, and reads back rectangles, a draw-command list and an accessibility update. The library owns no window, no GPU and no document format. This page states the library's profile within the Maul family and the shape every other page assumes.

## Profile

- **Determinism.** The same tree and the same inputs give the same bits on every platform, compiler and architecture. This covers computed layout, resolved style, the bytes of the draw list, the accessibility tree, shaped runs, rasterized glyphs and distance fields. The rules behind it:
  - Geometry is binary32 arithmetic with no contraction.
  - Only the exactly rounded functions in [libm-allowed.txt](../../tools/libm-allowed.txt) come from the platform. The exponentials, powers, roots and trigonometry of colour fonts and color conversion are the library's own ([motion_math.c](../../src/motion_math.c)); those of easing curves, springs and scrolling's flings are [Maul Tween](https://github.com/Rawframe-Project/maul-tween)'s, written to the same rule ([Style](style.md#transitions)). The larger and the smaller of two numbers are the library's own too ([minmax.h](../../src/minmax.h)): of a zero and a negative zero the C library may return either.
  - `test_same_bits` lays out, draws and tells 300 random trees, edited over several frames, and compares fingerprints of every rectangle, draw list and accessibility update with three recorded values. Every platform CI tests the text component on must give the same three.
  - The floating-point environment is the library's own: round to nearest, subnormals kept, every exception masked. Each public function that computes floats, and each function a platform calls in an accessibility adapter that does, enters it and leaves the thread's as it found it ([fpenv.h](../../src/fpenv.h)). Its work runs in a worker the compiler may not inline, since compilers move arithmetic across the writes to the control register. An entry inside an entry does not switch again. Host code the library calls (measure, baseline, paint, access text, event, allocator and action functions, and the accessibility tree's change functions) runs in the thread's own environment, and the library enters again when it returns. WebAssembly has only round to nearest with subnormals kept, so nothing switches there. `test_host_float` runs a scene on a thread in every rounding mode, with flush-to-zero and denormals-are-zero off and on.
  - Time enters only as the timestamps the host passes in.
  - No result depends on pointer values, hash iteration or allocation order. Children are visited in the order the host gave them.
  - FreeType and HarfBuzz are pinned releases whose results are integers ([Text](text.md#dependencies)).
- **Versions.** From 1.0.0 the API holds across 1.x, the ABI within a minor version, and every result above within a minor version too: results change only in a minor release, whose notes say what changes, or in a patch release that corrects one to what the documentation promised. The reference renderer and the window glue follow Maul RHI and Maul Window and sit outside this until both reach 1.0 ([Versions](../user/getting-started.md#versions)).
- **Threads.** The library starts no thread. A context or a text service is used by one thread at a time. Separate contexts on separate threads give the same results as on one, which `test_threads` checks under ThreadSanitizer. The accessibility adapters answer their platform on the thread the platform calls on, from their own copy of the tree ([Accessibility](accessibility.md)).
- **Memory.** The context is the owner object. It takes the caller's allocator and reserves everything its limits name at creation ([context.c](../../src/context.c)):
  - Memory is allocated when the host creates nodes, styles or fonts, sets an accessibility text, or enables accessibility for a first root.
  - Running a frame (style, layout, emission) and handling input allocate nothing. A limit reached refuses with `mui_errorCapacity` rather than growing.
  - The text service is a second owner object. It grows its scratch buffers to the largest text it has handled, then allocates nothing more for frames, of new text too (`test_frame_memory`). Creating, setting or editing a text allocates in that call.
  - HarfBuzz allocates from the C library ([Text](text.md#memory)).
- **Untrusted input.** Every argument is validated and refused with a status in every build. An argument a correct host never passes counts one misuse against the live context or service (`muiContext_GetMisuse`), so a host can watch for its own bugs in release builds. Bad data that another program controls is refused with `mui_errorFormat` and counts none, so that program cannot move the counter: a font file too short or malformed, and a screen reader's request whose number is not finite or names offsets of a text that changed since its adapter's last update. Every `mui_errorInvalid` is therefore a host's bug. The adapters drop a client's numbers that are not finite or lie past a range's ends before they reach the host.
- **Stale ids.** Ids outlive their objects by design: a host keeps node ids in its own structures, and records and notifications name nodes the host may destroy before it reads them. A stale id therefore counts no misuse; the call returns `mui_errorStale`, and a getter returns the zeroed value. Fonts, the PNG images of colour bitmap fonts with their zlib streams, and the AT-SPI calls of other programs are hostile bytes. Each has a fuzz target.
- **Outputs on failure.** A call whose first parameter is an owner object (a context, a text service, an access tree, a glyph atlas, an adapter or a window glue) clears every output on any failure, before it checks that object, as the family's conventions require (Errors and assertions): a NULL object and a stale id leave zeros. The count or length a too-small buffer needed is the one output a failure defines. Clearing first, such a call also leaves zeros with `mui_empty`, an answer that reads nothing, unless its header says what it gives then. A caller's array or buffer (an access tree's names, ids and rectangles, a relation's targets, a glyph's pixels, an atlas's updates) is zeroed over its whole capacity whenever the call answers anything but `mui_success`, a too-small one included, so no part of an earlier answer, or a cut one, is read as the answer ([outputs.h](../../src/outputs.h)). A call refused with `mui_errorBusy` writes none of its outputs, buffers and single values alike, as the conventions ask: maul-ui answers busy only to host code that an owner's own call is running (its allocator, a measure, paint or access text function, the clipboard writer, or the event function for a call that feeds input), and that call may have written or be filling any of them. So the busy check comes first, before the clears ([context.h](../../src/context.h) `muiRefusesBusy`, [text_service.h](../../src/text_service.h) `muiRefusesBusyText`), and the window glue writes a call's output only when the call it makes is not refused as busy. [test_reentry.c](../../test/test_reentry.c) and [test_reentry_text.c](../../test/test_reentry_text.c) call back in with every output filled with a pattern and check that it is left. Calls whose first parameter is not an owner, a def's creation or a `muiTextHost`'s editing primitives, leave their outputs as they were, or say what they write. [test_outputs.c](../../test/test_outputs.c) checks the context's calls and [test_outputs_text.c](../../test/test_outputs_text.c) the text component's; the access tree's, the window glue's and the adapters' suites check theirs.
- **Assertions.** `MUI_ASSERT` ([invariant.h](../../src/invariant.h)) checks internal invariants only. It traps in builds without `NDEBUG` (Debug, the sanitizers, fuzzing) and compiles out of Release, whose per-node loops must not pay for it.
- **Dependencies.**
  - The core needs the C library and libm, and builds Maul Tween into the library.
  - The text component, on by default, builds FreeType, HarfBuzz and Maul Unicode into the library.
  - Each accessibility adapter uses its platform's accessibility API, and the Linux one opens libdbus-1 at run time.
  - The reference renderer needs Maul RHI, and the window glue needs Maul Window. Each is a library of its own beside the core (`rhi/`, `window/`), which the core and the text component never include.
- **No engine concept in the API.** No public identifier names an engine's concepts (world, entity, asset, game, scripting and the like). [check_litmus.py](../../tools/check_litmus.py) enforces this, so any engine or plain application can drive Maul UI over its own tree.
- **Size.** In wasm at `-Oz` with link-time optimization, a program that exports every public function links at most 200,000 bytes of the core and 640,000 more for the text component with FreeType and HarfBuzz. The core's ceiling rose from 160,000 to 176,000 when its curves and springs moved to Maul Tween, whose springs' closed form and exactly reduced sine take about 3.2 KB more than the library's own did. It rose to 200,000 when the measure stopped counting stubs. The measured program used to take every function's address without calling any, and link-time optimization emptied 53 of the core's public functions to a trap, about 13 KB the measure missed. Exported, every function keeps its body. [size_report.py](../../tools/size_report.py) measures both, and a release checks them ([Development](../operations/development.md#benchmarks-and-size)).

## The frame

A frame is a handful of calls, each over one root:

1. `muiNode_ComputeLayout` runs the style pass over the nodes whose style was requested ([Style](style.md)), advances running transitions and scroll motion, and solves layout for what changed ([Layout](layout.md)). Host content is measured through the measure function the layout input names. Popups are placed and virtual lists report their windows here.
2. `muiNode_BuildDrawList` paints the root into the context's draw list, copying what did not change from the last list ([Draw list](draw-list.md)).
3. Input arrives between frames as event records the host passes in. Hit testing reads the last layout, and routing reaches one host function ([Interaction](interaction.md)).
4. With a root enabled for accessibility, `muiNode_BuildAccessUpdate` gives the nodes that changed since the last update ([Accessibility](accessibility.md)).

Each stage marks what the next must redo, and a pass descends only into marked subtrees ([Node tree](node-tree.md#dirty-tracking)). A frame where nothing changed visits no node, and `muiContext_GetWorkCounts` lets a test hold a frame to its cost.

No stage feeds an earlier one within a frame. A condition that reads a node's size sees the last layout, and the frame after shows its effect ([Style](style.md#conditions)). `muiNode_IsUpdatePending` tells the host a frame is owed: by such a condition, a running transition, an easing scroll or a fling.

## Host code the library calls

The library calls into the host only inside the call that needs it:

- the allocator;
- the measure, baseline and paint functions of a frame;
- the event function during routing;
- the accessibility text function while an update is built.

A function the context is running may read the context but not change it. A change is refused with `mui_errorBusy` and counted as misuse. The event function is the exception: it may edit the tree, focus and capture, but not feed input ([Interaction](interaction.md#routing)).

Host code may also not change another object the running call reads. A text component call given a `muiTextHost` holds the host's context for the whole call ([context_hold.h](../../src/context_hold.h)): the service's allocator, FreeType's memory through it and the clipboard writer may read that context, and a change to it is refused and counted as if the context's own host code made it. Without the hold, an allocator that destroyed the context while the service laid a text out made the call read freed memory. No other call reads a second object across host code: an atlas reads its service's font record only before it allocates, an access tree reads an update only before it reports changes, and an adapter's tree is its own.

## Where the code comes from

These files are altered versions of other projects' code, in whole or in the part named. Each opens with both copyright lines, the license identifiers, and what is theirs and what is ours.

| File | Follows | License | Text |
|---|---|---|---|
| [navigate.c](../../src/navigate.c), and `Toward` in [event.c](../../src/event.c) with `muiScrollIsNear` in [scroll.c](../../src/scroll.c); `muiAndroidTraverse` in [android_text.c](../../src/android_text.c); the oracle in [test_navigate.c](../../test/test_navigate.c) | Android's `FocusFinder`, `ScrollView` and `View` | Apache License 2.0 | [Apache-2.0-android.txt](../../LICENSES/Apache-2.0-android.txt) |
| [inflate.c](../../src/inflate.c) and [its table generator](../../tools/gen_inflate_tables.py) | Mark Adler's puff | zlib | [Zlib-puff.txt](../../LICENSES/Zlib-puff.txt) |
| [multi_field.c](../../src/multi_field.c), and the median and coverage in [test_field_quality.c](../../test/test_field_quality.c) | msdfgen | MIT | [MIT-msdfgen.txt](../../LICENSES/MIT-msdfgen.txt) |
| [access.h](../../include/maul-ui/access.h) (the roles), [ns_roles.m](../../src/ns_roles.m), [atspi_roles.c](../../src/atspi_roles.c), [uia_props.c](../../src/uia_props.c), [android_node.c](../../src/android_node.c), [AccessProvider.java](../../java/maul/ui/AccessProvider.java) | AccessKit's roles and tables, derived from Chromium's | MIT, and BSD 3-Clause | [MIT-accesskit.txt](../../LICENSES/MIT-accesskit.txt), [BSD-3-Clause-chromium.txt](../../LICENSES/BSD-3-Clause-chromium.txt) |
| The filter and the names in [access_view.c](../../src/access_view.c), `isAccessibilitySelectorAllowed` in [ns_node.m](../../src/ns_node.m) | AccessKit's consumer and macOS adapter, derived in part from Chromium | MIT, and BSD 3-Clause | The two above |
| [ns_events.m](../../src/ns_events.m) | AccessKit's macOS adapter | MIT | [MIT-accesskit.txt](../../LICENSES/MIT-accesskit.txt) |
| The traits in [uikit_traits.m](../../src/uikit_traits.m); the container's look and `muiAriaJsAnnounce` in [aria_page.c](../../src/aria_page.c) | Flutter's iOS and web semantics | BSD 3-Clause | [BSD-3-Clause-flutter.txt](../../LICENSES/BSD-3-Clause-flutter.txt) |
| [color.c](../../src/color.c) | Björn Ottosson's Oklab conversion | MIT | [MIT-oklab.txt](../../LICENSES/MIT-oklab.txt) |
| [solve.c](../../src/solve.c) (`AxisAnswers`) | Yoga's measure cache | MIT | [MIT-yoga.txt](../../LICENSES/MIT-yoga.txt) |
| [motion_math.c](../../src/motion_math.c) (constants) | fdlibm | Sun's notice | [SunPro-fdlibm.txt](../../LICENSES/SunPro-fdlibm.txt) |
| [quad.frag](../../rhi/shaders/quad.frag), [quad.wgsl](../../rhi/shaders/quad.wgsl), and [quad_container.h](../../rhi/shaders/quad_container.h), which holds them compiled | Evan Wallace's shadow, Inigo Quilez's rounded box, Oklab and msdfgen's median | CC0 1.0, and MIT | [CC0-1.0-wallace.txt](../../LICENSES/CC0-1.0-wallace.txt), [MIT-quilez.txt](../../LICENSES/MIT-quilez.txt), and Oklab's and msdfgen's above |

Other files name a project whose behavior or published method they follow, in code of our own; [issue 547](https://github.com/Rawframe-Project/maul-ui/issues/547) answers for each of them, and says how the rest were compared. [Licenses](../user/licenses.md) says what a program that ships the library carries.

## What lives where

- [Node tree](node-tree.md): the context block, ids, links and dirty tracking.
- [Layout](layout.md): the flex solver, conformance with browsers, caching.
- [Style](style.md): layers, conditions, transitions, tokens and themes.
- [Draw list](draw-list.md): commands, clips, transforms, snapping and retained emission.
- [Interaction](interaction.md): hit testing, pointers, focus, routing, drags, ranges, popups and exits. [Scrolling and lists](scrolling.md): scroll containers, motion and virtual lists.
- [Text](text.md), [Glyphs](glyphs.md) and [Text editing](text-editing.md): the text component.
- [Accessibility](accessibility.md): the update, the consumer tree and the six adapters.
- [Reference renderer](renderer.md), [Window glue](window-glue.md) and [The web](web.md): the parts beside the core.
- [Glossary](glossary.md), and [Maul conventions](maul-conventions.md), the family's rules.
