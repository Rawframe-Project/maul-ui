#!/usr/bin/env bash
# Builds Maul UI and its rivals (tools/compare/CMakeLists.txt), checks
# that they give the same results on every scene, and measures each case
# two ways: its time a step, the best of five runs on the host clock, and
# its instructions a step, counted by callgrind on the steps alone.
# Linux only. Run it on an idle machine; timings are never a CI gate.
#
#     tools/compare/run.sh [case-pattern]
#
# Writes out/compare/results.txt: case, microseconds a step,
# instructions a step.

set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
out=$root/out/compare
pattern=${1:-.}
mkdir -p "$out"

CC=clang-20 CXX=clang++-20 cmake -S "$root/tools/compare" -B "$out/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release >/dev/null
harnesses=(compare_layout compare_text compare_harfbuzz compare_frame)
cmake --build "$out/build" --target "${harnesses[@]}" >/dev/null

results=$out/results.txt
: >"$results"
# Timings of different work compare nothing: a scene on which the
# libraries part stops the run. The layout harness compares its libraries
# itself; the text harnesses print every glyph and its place, which must
# be the same glyphs at the same places, to 0.05 unit: the libraries add
# the same advances in a different order.
"$out/build/compare_layout" check | tee -a "$results"
"$out/build/compare_text" check >"$out/glyphs-maul.txt"
"$out/build/compare_harfbuzz" check >"$out/glyphs-harfbuzz.txt"
if [ "$(wc -l <"$out/glyphs-maul.txt")" != "$(wc -l <"$out/glyphs-harfbuzz.txt")" ] ||
    ! paste -d ' ' "$out/glyphs-maul.txt" "$out/glyphs-harfbuzz.txt" | awk '
        $1 != $4 || $2 != $5 || $3 - $6 > 0.05 || $6 - $3 > 0.05 { print; wrong = 1 }
        END { exit wrong }' | head -20; then
    echo "text: Maul UI and HarfBuzz give different glyphs" | tee -a "$results"
    exit 1
fi
echo "text: $(wc -l <"$out/glyphs-maul.txt") glyphs, the same in Maul UI and HarfBuzz" |
    tee -a "$results"
"$out/build/compare_frame" check | tee -a "$results"
for harness in "${harnesses[@]}"; do
    binary=$out/build/$harness
    for case in $("$binary" list | grep -E "$pattern"); do
        # A case its library cannot express is reported, and the run goes
        # on.
        if ! timed=$("$binary" time "$case"); then
            printf '%-28s %s\n' "$case" "$([[ $timed == *refused ]] && echo refused || echo failed)" |
                tee -a "$results"
            continue
        fi
        micro=$(echo "$timed" | awk '{print $3}')
        valgrind --tool=callgrind --toggle-collect=Measured --callgrind-out-file="$out/$case.cg" \
            "$binary" count "$case" >"$out/$case.count" 2>/dev/null
        steps=$(awk '{print $3}' "$out/$case.count")
        ir=$(callgrind_annotate "$out/$case.cg" 2>/dev/null | awk '/PROGRAM TOTALS/ {gsub(",", "", $1); print $1}')
        per=$(awk -v ir="$ir" -v s="$steps" 'BEGIN {printf "%.0f", ir / s}')
        printf '%-28s %12s us %14s instructions\n' "$case" "$micro" "$per" | tee -a "$results"
    done
done
