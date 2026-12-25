#!/bin/sh
# Copyright 2026 Timothy Place
#
# What a band refuses (README.md): each source of measure/compile_fail/ must fail to compile with its
# "// Expect: " text among the compiler's messages, and compile with MB_CF_CONTROL defined.
#
#   measure/compile_fail.sh [SCRATCH]     what CTest runs (measure.compile_fail), and what run.sh saves in
#                                         out/compile-fail.txt; GENERATED, CATENAE_ROOT, CATEDYN_ROOT and
#                                         COMPILERS as ../tests/compile_fail.sh reads them
set -eu

here=$(cd "$(dirname "$0")" && pwd)
sketch=$(cd "$here/.." && pwd)
catedyn=${CATEDYN_ROOT:-$(cd "$sketch/../../.." && pwd)}
root=${CATENAE_ROOT:-$(cd "$sketch/../../../../catenae" && pwd)}
log=${1:-${TMPDIR:-/tmp}}/measure-compile-fail.log
generated=${GENERATED:-$(CXX=g++ "$sketch/build.sh" -t)/catedyn/catenae/generated/include}
flags="-std=c++17 -fno-exceptions -fno-rtti -fsyntax-only -Wall -Wextra -Wpedantic -Werror -I$generated -I$root/include
       -I$catedyn/include -I$sketch/include -isystem $root/docs/sketches/multiband/include"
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
            said="FAILED  $name: it compiles"
        elif ! grep -Eq "$expect" "$log"; then
            said="FAILED  $name: it does not say \"$expect\""
        elif ! $cxx $flags -DMB_CF_CONTROL "$case" >"$log" 2>&1; then
            said="FAILED  $name: its control does not compile"
        else
            said="ok      $name: refused with \"$expect\"; its control compiles"
        fi
        echo "  $said"
        case "$said" in FAILED*) bad=1 ;; esac
    done
done
exit $bad
