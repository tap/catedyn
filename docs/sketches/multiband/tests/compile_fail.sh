#!/bin/sh
# Copyright 2026 Timothy Place
#
# The compile-fail cases: each source of tests/compile_fail/ must fail to compile with its
# "// Expect: " text (a regular expression) among the compiler's messages, and must compile with
# MB_CF_CONTROL defined, which takes its defect away. A case that says "// Alone" prints that one error
# and no other; of the rest the line says how many errors were printed.
#
#   tests/compile_fail.sh [SCRATCH]     what CTest runs (tests.compile_fail): prints a line a case, its
#                                       compilers' messages under SCRATCH, and returns 0 when all hold
#   RECORD=1 tests/compile_fail.sh ...  also writes tests/out/compile-fail.txt
#
#   GENERATED                    the headers a configured tree of build.sh generates
#                                (<tree>/catedyn/catenae/generated/include)
#   CATENAE_ROOT, CATEDYN_ROOT   as build.sh reads them
#   COMPILERS                    "g++ clang++-18" by default; one that is not there is skipped and said
set -eu

here=$(cd "$(dirname "$0")" && pwd)
sketch=$(cd "$here/.." && pwd)
catedyn=${CATEDYN_ROOT:-$(cd "$sketch/../../.." && pwd)}
root=${CATENAE_ROOT:-$(cd "$sketch/../../../../catenae" && pwd)}
scratch=${1:-${TMPDIR:-/tmp}}
generated=${GENERATED:-$(CXX=g++ "$sketch/build.sh" -t)/catedyn/catenae/generated/include}
[ -d "$generated" ] || {
    echo "compile_fail.sh: no generated headers at $generated: configure a tree with build.sh first" >&2
    exit 2
}
log=$scratch/compile-fail.log
flags="-std=c++17 -fno-exceptions -fno-rtti -fsyntax-only -Wall -Wextra -Wpedantic -I$generated -I$root/include
       -I$catedyn/include -I$sketch/include -isystem $root/docs/sketches/multiband/include"

cases() {
    bad=0
    for cxx in ${COMPILERS:-g++ clang++-18}; do
        command -v "$cxx" >/dev/null 2>&1 || {
            echo "== $cxx is not here"
            continue
        }
        echo "== $($cxx --version | head -1)"
        for case in "$here"/compile_fail/*.cpp; do
            name=$(basename "$case" .cpp)
            expect=$(sed -n 's|^// Expect: ||p' "$case")
            # shellcheck disable=SC2086
            if $cxx $flags "$case" >"$log" 2>&1; then
                echo "  FAILED  $name: it compiles"
                bad=1
            elif ! grep -Eq "$expect" "$log"; then
                echo "  FAILED  $name: it does not say \"$expect\""
                bad=1
            elif grep -q "^// Alone" "$case" && [ "$(grep -c "error:" "$log")" != 1 ]; then
                echo "  FAILED  $name: it prints $(grep -c "error:" "$log") errors and not one"
                bad=1
            elif count=$(grep -c "error:" "$log") && ! $cxx $flags -Werror -DMB_CF_CONTROL "$case" >"$log" 2>&1; then
                echo "  FAILED  $name: its control does not compile"
                bad=1
            else
                echo "  ok      $name: refused with \"$expect\"$(grep -q "^// Alone" "$case" && echo ", alone" || echo ", errors printed: $count"); its control compiles"
            fi
        done
    done
    [ $bad = 0 ] && echo "every case is refused as expected, and every control compiles" || echo "a case FAILED"
}

cases >"$scratch/compile-fail.txt"
cat "$scratch/compile-fail.txt"
[ "${RECORD:-0}" = 0 ] || cp "$scratch/compile-fail.txt" "$here/out/compile-fail.txt"
grep -q "^every case is refused" "$scratch/compile-fail.txt"
