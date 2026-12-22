# Maul UI

A retained UI core in C: the host keeps its interface as a tree of nodes, writes sizes, styles and content, and reads back rectangles, a draw list and accessibility updates. A reference renderer on Maul RHI (`rhi/`) and a glue to Maul Window (`window/`) sit beside it. [overview.md](docs/internals/overview.md) explains how the parts fit, and [maul-conventions.md](docs/internals/maul-conventions.md) has the Maul family's rules. Tests, documentation and pull requests follow the [repository standard](https://github.com/Rawframe-Project/.github/blob/main/docs/repository-standard.md).

It never compromises on:

1. **Same bits everywhere:** layout, style, draw list, accessibility tree, shaped text and glyph images.
2. **A static frame costs nothing.** No stage visits a node no edit reached, and a frame allocates nothing.
3. **The host owns its program.** No window, thread or GPU of its own; host code runs only inside the call that needs it.
4. **Hostile input.** Every argument, font and byte from another program is refused with a status in every build.
5. **Behave as the platforms do.** Layout agrees with Chrome; input, focus, editing and accessibility follow the behavior the internals pages name.

## Commands

```sh
tools/check.sh quick            # what the pre-push hook runs; builds nothing
tools/check.sh changed          # adds the tests the changes reach
tools/check.sh pr               # what the pull request check runs on Linux; full goes further
cmake --preset linux-clang-20-asan && cmake --build --preset linux-clang-20-asan
ctest --preset linux-clang-20-asan -L text_editor             # one suite, by label
ctest --test-dir out/linux-clang-20-asan -LE integration      # what needs no device, bus or browser
python3 tools/gen_layout_fixtures.py                          # after editing test/layout/*.txt
```

CI is the full check: before a push, run the tests the change reaches, not a whole tier. `linux-parts` builds the renderer, the window glue and the samples. [test-environments.md](docs/operations/test-environments.md) says how the other platforms' cells run.

## What to know before a change

- **Never touch a real session.** Tests and the Orca walk start their own Xvfb and `dbus-daemon`. Never point one at a `DISPLAY` or session bus in use, and never run the Windows tests on a desktop someone uses.
- **Layout expectations are Chrome's,** written by `gen_layout_fixtures.py --oracle`. A fixture the solver gets wrong is a solver bug; never edit a rectangle to pass.
- **Generated files** (fixtures, inflate tables, the quad container, test fonts and images) come from the scripts [development.md](docs/operations/development.md#generated-files) names.
- **Memory.** Running a frame never allocates; a new bound is a named limit in a def, with a default. The text service's scratch and HarfBuzz are the only exceptions.
- **Float environment.** A public function that computes floats enters the library's environment around one `MUI_NOINLINE` worker, and every call into host code restores the host's (`src/fpenv.h`).
- **Host code** the context is running may read it, not change it (`src/host_call.h`). The event function may edit the tree, focus and capture, but not feed input.
- **Draw list.** Records are fixed-size and zeroed before they are written. A change to what a command means changes `rhi/` in the same pull request.
- **Web JavaScript** exists once, as `EM_JS` functions named `muiAriaJs*` in `src/aria_page.c`; `tools/gen_web_glue.py` makes the wasm32-wasi imports.
- **Android.** A Java member reached through JNI needs a rule in `java/proguard-rules.pro`.
- **Windows.** Never include a UI Automation header: its const variables break a C program that includes it too. The adapter declares what it uses, and `test_uia` compares that with the SDK.
- **A dependency's new pin** is a pull request of its own that names what changed.
- **Shared family files.** A file that also exists under `maul/files/` in the organization's `.github` repository, or that `maul/libraries.txt` there names for this library, is synced from it. Change it there first.

## Testing

- A layout change is proven by fixtures Chrome rendered. Where Chrome and Firefox part, say which one the fixture follows.
- Golden draw lists are few and pin the format; check other drawing by the properties that matter.
- `WHITEBOX` suites are for a unit with a contract of its own, never for private state.

## Pull requests

Scopes: `tree`, `layout`, `style`, `draw`, `text`, `edit`, `glyph`, `input`, `focus`, `scroll`, `virtual`, `access`, `uia`, `atspi`, `aria`, `macos`, `ios`, `android`, `web`, `rhi`, `window`, `samples`, `build`, `bench`, `tools`, `family`.

A change of results (a layout, a draw list's bytes, shaped text, a glyph image) says who sees it.
