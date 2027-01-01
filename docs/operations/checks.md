# Checks

What verifies a change, locally and in CI, and the time each may take.

## Contents

- [Locally](#locally)
- [Tests and labels](#tests-and-labels)
- [In CI](#in-ci)
- [Fuzzing](#fuzzing)
  - [Fuzz corpus](#fuzz-corpus)
- [Budgets](#budgets)

## Locally

`tools/check.sh` runs the Linux checks in four tiers; each includes the one before it. Its builds are the CI cells' presets from `CMakePresets.json`, in `out/<preset>`, and the other trees go to `out/check-*`, each with its log beside it.

| Tier | Runs | Budget |
|---|---|---|
| `quick` | The source, module, length, API documentation, snippet, text header, litmus, float environment, nodiscard and test hygiene rules, the shader container's stamp, the organization's documentation check, and `clang-format` on the changed C and Objective-C files. It builds nothing. | under 1 minute |
| `changed` | Also clang-tidy in a Release and a Debug build on the changed C sources of the core, the renderer and the glue that the `pr` tier checks (all of them when a header of `src/`, `include/`, `rhi/` or `window/` changed), and the tests whose labels the changed files reach, integration tests left out: the core's in `linux-clang-20-asan`, the renderer's and the glue's in `linux-parts`. | under 2 minutes |
| `pr` | Every rule on every file, the layout fixture tables against the corpus, that the documentation site builds, clang-tidy over the core's, the renderer's and the glue's sources in a Release and a Debug build, the whole `linux-clang-20-asan` and `linux-parts` suites, and 10 seconds of fuzzing per target. | under 10 minutes |
| `full` | Also the other Linux presets (ThreadSanitizer, shared, the core alone, the parts without text and with GCC, Clang and GCC Release) and 60 seconds per fuzz target. | under 20 minutes |

The pre-push hook (`tools/hooks/pre-push`) runs `quick`. Before a push, build what changed and run the tests it reaches, as `changed` does; CI builds and tests every push on every platform, and nothing merges until it is green. In the workspace, run `pr` and `full` through the workspace's heavy-job wrapper. The macOS, iOS, Android, Windows and web cells run in CI; [Test environments](test-environments.md) says how to run each by hand.

The sanitizer presets build with assertions on at `-O1`, as the sanitizers advise: the seeded simulations and measurements below run several times faster than at `-O0`, and nothing is compiled out.

## Tests and labels

Each suite is `test/test_<name>.c` (or `.m`), one executable registered with CTest as `<name>` and labeled `<name>`, so `ctest --preset <preset> -L <name>` runs one. A suite checks behavior through the public headers; the few that include `src/` (marked `WHITEBOX` in `CMakeLists.txt`) test an internal unit against its own specification, such as the inflater against RFC 1951 or the number formatter against the C library, or reach a state a public call cannot, such as a counter at its last value. A shared build leaves those out.

- `integration`: tests that drive a real device or system: the renderer's pixels and the samples on lavapipe or WebGPU, the AT-SPI adapter on a private bus, the ARIA adapter in headless Chrome, and the Windows, macOS, iOS and Android adapters. They may read the clock, take about a second each, and stay out of the `changed` tier.
- `quarantine`: a test that fails now and then without a fault in the change under test ([Quarantine](#quarantine)). Every test preset and every tier of `tools/check.sh` leave it out.
- `large`: a test that needs gigabytes or minutes at the library's own limits, such as `text_mask_limit`, a password of 716 MB whose mask would pass `MUI_MAX_TEXT_BYTES`, and `layout_bound_long`, 50,000 random histories of `layout_bound`. Every test preset and the `changed` and `pr` tiers leave it out; the `full` tier and the `large` job run it, one at a time. Each one has a smaller test of the same bound, run in every cell: `text_mask` makes masks under limits of a few bytes.

Some suites are seeded simulations rather than examples: `layout_bound` edits a tree at random and compares the bounded layout with one solved from nothing, `text_fuzz` and `color_glyph` read seeded damaged fonts and random text, `field_quality` measures distance fields against exact coverage, `virtual_hold` edits a list in any order beside one that gets the same input and no edits, and `text_undo` undoes and redoes random editing against a model that keeps every text. A seed reproduces a run, so a failure prints its seed and step.

The family's test hygiene check (`tools/check_test_hygiene.py`) rejects a sleep, a wall clock, a retry loop or a skip in the test sources, and a test without a label in a configured build; `check.sh` runs it over the tree and after each preset's configure. A use that must stay, such as an integration test's wait for a browser or a bus, carries `// hygiene: <reason>` (`# hygiene:` in CMake) on its line or the line before.

A test that cannot run exits 77, which CTest reports as skipped, and every CI cell fails on a skipped or unrun test, so a platform that did not start never passes with nothing tested. The renderer's test presets set `MUI_RHI_REQUIRED=1`, so a missing device fails rather than skips, and CTest fails a test whose output holds a Vulkan validation error. A failed test job uploads its CTest logs, kept for a week.

### Quarantine

A failing test is never rerun to pass. One that fails without a fault in the change under test is quarantined, as [maul-conventions.md](../internals/maul-conventions.md) says:

1. An issue records the failure and its run.
2. The test, or the one check that failed split into a test of its own, takes the `quarantine` label: through `maul_add_test(<name> QUARANTINE)`, or `maul_quarantine(<name>)` for a test registered another way.
3. The test presets leave the label out, so no required job runs it, and the `quarantine` job runs it at night through the family's `tools/run_quarantine.sh`. There a failure is a warning and a line in the job summary, while a test that is skipped or not run, a sanitizer report or a crash fails the night.
4. The test leaves quarantine when its issue's fix lands and 14 nights in a row have passed it.

No test is quarantined now.

## In CI

`.github/workflows/ci.yml` runs on every pull request, every push to `main` and every night. The Linux jobs run in the organization's CI image, pinned by digest, and install nothing. The ruleset requires only its `required` job, which passes when every other job passed or was skipped, and the title check.

| Job | What it guards |
|---|---|
| `changes` | Whether a pull request changes anything beyond documentation; when it does not, the build jobs are skipped. A release pull request that adds only its notes and version lines skips them too ([Release](release.md#steps)). |
| `walked` | Whether a pull request changes what the screen readers read: the adapters walked, the focus, the window glue, Maul Window's pin (`cmake/Window.cmake`), the two samples or the walks themselves. When it does not, the walks are skipped. |
| `docs` | The organization's documentation check, run from the pinned commit of `.github`, over the whole repository. |
| `zizmor` | The workflows: injection, persisted credentials, permissions, unpinned actions. |
| `checks` | `clang-format`, the family's rules (the float environment and nodiscard rules among them), the text header list, the litmus check, test hygiene and the labels of `linux-clang-20-asan`'s and `linux-parts`' tests, the layout fixture tables, the shader container's stamp, that the documentation site builds, and clang-tidy in a Release build, where the assertions compile out, and a Debug build, with them live, its findings in the library's own headers kept by the header filter `tools/tidy_filter.sh` prints. It runs on documentation changes too. |
| `build` | One call of the organization's `cpp.yml` per preset: GCC 14 on x86-64 and on arm64, Clang 20 in Release, Clang with AddressSanitizer and UBSan (each test repeated up to three times on a pull request, so a flaky one fails before it merges), Clang with ThreadSanitizer, the shared library, the core without the text component, the renderer and the glue on lavapipe with Clang and the sanitizers, with GCC 14, and without text, macOS on its runner and `clang-cl` on Windows, through Ninja, since Visual Studio's generator calls no compiler cache. All build with warnings as errors. Each cell keeps FreeType's and HarfBuzz's tarballs in a `downloads-` cache entry keyed by its runner, its preset and `cmake/TextDependencies.cmake`, through `MAUL_DOWNLOAD_DIR`, saved on `main`: once kept, a download that fails cannot fail the cell, and the build checks each kept tarball against its pinned SHA-256. |
| `msvc-headers` | Every public header compiled by MSVC's `cl` as C17 and C++17 with `/W4 /WX`. |
| `fuzz` | Every fuzz target from its seeds and the cached corpus: 20 seconds each on a pull request, 120 on `main` and at night. On `main` the corpus is then minimized and saved ([Fuzz corpus](#fuzz-corpus)). |
| `samples-x11` | Each sample presented on an X11 window under Xvfb through Maul Window's X11 backend, on lavapipe under the validation layer, its last frame read back and checked. |
| `ios-simulator` | The iOS adapter and its tests built on every pull request; on `main` and at night, run in a booted simulator of the newest runtime. A simulator's boot and first launch take longer than the pull request budget leaves. |
| `android-emulator` | Every test in an Android 11 emulator on the Linux runner with KVM, the accessibility adapter's as an application. |
| `web-wasi` | The core built by Clang for wasm32-wasi in the CI image, the tests under Node's WASI and the ARIA test in headless Chrome. |
| `web-emscripten` | The library, the renderer and the glue built by Emscripten: the tests under Node, the ARIA adapter, the renderer's pixels and the samples in headless Chrome's WebGPU, and the renderer's WGSL. It runs on the runner, which has Emscripten, and hands the built samples to `web-canvas`. |
| `web-canvas` | Each Emscripten sample presenting into a canvas from the browser's frames, its last frame checked, in the CI image, whose lavapipe gives Chrome's compositor the Vulkan it needs. |
| `voiceover`, `nvda`, `nvda-chrome` | On `main`, at night and on a pull request that changes what they read (`walked`): VoiceOver on the macOS runner, NVDA on the Windows runner, and NVDA over the ARIA adapter in Chrome walk the controls and text samples through Guidepup, each walk checking the phrases its steps file expects in order ([Test environments](test-environments.md#screen-readers)). A walk is never retried; a miss is investigated as a bug. |
| `size` | The wasm each part adds to a program at `-Oz` with link-time optimization; a part over its ceiling fails ([Development](development.md#benchmarks-and-size)). |
| `windows-generator` | At night and on a manual run only: the library, the window glue, the tests and the benchmarks built on Windows with Visual Studio's generator, as [Getting started](../user/getting-started.md#building-and-installing) tells a user to, and the tests run (the preset `windows-clang-cl`). |
| `quarantine` | At night and on a manual run only: the quarantined tests of `linux-clang-20-asan` ([Quarantine](#quarantine)). |
| `large` | On `main`, at night and on a manual run: the tests labeled `large` in `linux-clang-20-asan`, one at a time ([Tests and labels](#tests-and-labels)). |
| `prune-caches` | On `main` only, last: the organization's `cache-prune.yml` deletes every cache entry of `main` that a newer one replaced. Those are the build cells' `ccache-` and `mesa-` entries, keyed by commit, and the fuzz corpus, keyed by run. The `downloads-` and `text-downloads-` entries are keyed by their pin file, not replaced, so they stay, and one a pin left behind expires unused. The repository's 10 GB then holds one entry per cache, and GitHub never evicts the corpus to make room. |

The other jobs that build the text component (`checks`, `fuzz`, `samples-x11`, `ios-simulator`, `android-emulator`, `web-emscripten`, the walks, `size`, `quarantine` and `large`) keep the same tarballs through `.github/actions/text-downloads`, called as `$/.github/actions/text-downloads`: GitHub's self-repository form, which zizmor requires, resolves to the running commit without a checkout, so the action cannot come from whatever files a step left in the workspace. Before their first configure the action restores a `text-downloads-` entry keyed by the runner (its system and architecture), the job and the hash of `cmake/TextDependencies.cmake`, as `cpp.yml` keys its own, into `.cache/downloads`, the folder `ci.yml` names in `MAUL_DOWNLOAD_DIR` (CMake takes a relative one from the source folder). As their last step it saves the folder on `main` when no entry has that key yet, so a pull request reads only what `main` kept and gets nothing until `main` has run once with a successful download. A restored tarball is never trusted as it is: the build checks it against its pinned SHA-256 and downloads again one that differs. Once kept, a failed download from GitHub's or SourceForge's hosts cannot fail these jobs either.

A pull request the `walked` job finds nothing in skips the walks. One that changes only how `ci.yml` runs them is checked before it merges by dispatching `ci.yml` on its branch: `gh workflow run ci.yml --ref <branch>`.

`pr-title.yml` checks that the pull request title is a conventional commit with a scope from `AGENTS.md`, and `pr-gate.yml` closes a pull request from outside the organization unless it closes an issue labeled `accepted`. `codeql.yml` runs CodeQL in the CI image, built with GCC 14, on every pull request and on `main`. `scorecard.yml` grades the repository's security practices weekly, and Dependabot proposes updates of the pinned actions and of the browser tests' lockfile once a week.

## Fuzzing

The fuzz targets (`test/fuzz_<area>.c`, built with `-DMAUL_UI_FUZZ=ON` and Clang, the library instrumented too) cover the bytes the library reads from outside: zlib streams, PNG images, font files, text with edits of every kind, D-Bus calls to the AT-SPI adapter, accessibility updates a host builds by hand, which `fuzz_access` applies to an access tree whole or not at all, and draw lists a host builds by hand, which `fuzz_rhi` draws with the reference renderer on Maul RHI's test driver, built with `-DMAUL_UI_RHI=ON`. `fuzz_api` covers the API's own untrusted input: sequences of public calls with ids that may be stale or made up and layout and visual values written raw, given to two contexts alike. Both must answer every call with the same status, and when the second's nodes are all marked changed, the first's bounded layout must give the same rectangles and the same draw list bytes. Each target runs with assertions on and checks properties that hold for any input: no crash, no read or write past a buffer, no undefined behavior, no broken invariant. The first breach of any of them stops the run with the input that caused it. `tools/fuzz_seed.py` writes their seeds; `fuzz_api`'s include one for each family of calls, each ending in that comparison on a painted tree. A crash a fuzzer finds becomes a test in its module's suite ([Development](development.md#a-fuzz-finding)).

### Fuzz corpus

The targets run in one job, so their corpora carry over from run to run in one Actions cache entry, `fuzz-corpus-<run id>`, holding a directory per target. Every run restores the latest entry, a pull request's included, so a change that breaks a harness's promise fails on its own pull request and not later on `main`, and `tools/fuzz_seed.py` adds the seeds as the floor. A pull request's run only reads the cache. Runs on `main` (a push, the night, a manual run) then minimize each target's corpus into a fresh directory through `tools/fuzz_target.sh --merge`, which reruns every input and fails on a finding as a run does (libFuzzer's own merge exits 0 on a crash). They swap the merged corpora in only when every merge passed, and save a new entry. A run in which a target found something saves nothing, since its corpus holds inputs near the finding. The cache is not secret, since a fork's pull request can run its own workflow and restore it, so it holds nothing the seeds would not lead to. A target whose minimized corpus passes 10 MB fails the step, and the corpora are not saved, so one target cannot crowd the others out of the cache. The step's summary lists each target's inputs and size. The run's last job, `prune-caches`, deletes the entry this one replaced.

## Budgets

Over a budget, tests are pruned or merged before anything else is added. The pull request check's longest jobs are the Android emulator and the Emscripten build; the whole Linux suite runs in under a minute once built. The iOS simulator run, most of it booting, is on `main` and at night.
