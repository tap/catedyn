#!/bin/sh
# Copyright 2026 Timothy Place
#
# The observer's patch, proved over a copy of catedyn's tree; the tree itself is not touched.
#
#   patch/prove.sh          writes patch/out/observer.txt, and returns 0 when every line of it holds
#
# It copies the tree, applies reduction.patch, and:
#   - runs the sketch's observer tests over the copy, where each also holds the member to the free
#     function, under g++ and clang++-18;
#   - compiles every run() the patch stands beside (run_bodies.cpp) from either tree for the host at
#     -O3, the M4F and the soft-float M4 at -Os, and compares the code, byte for byte;
#   - runs catenae's five source checks over the copy;
#   - changes the free function in four ways that are each wrong, and asks that the tests say so;
#   - with BATTERY=1 also builds the copy's own battery and runs it (some minutes).
#
#   MB_BUILD, GTEST_SOURCE, CATENAE_ROOT, JOBS    as build.sh reads them
set -eu

here=$(cd "$(dirname "$0")" && pwd)
sketch=$(cd "$here/.." && pwd)
catedyn=$(cd "$sketch/../../.." && pwd)
root=${CATENAE_ROOT:-$(cd "$sketch/../../../../catenae" && pwd)}
build=${MB_BUILD:-${TMPDIR:-/tmp}/catedyn-sketch-multiband}
jobs=${JOBS:-$(nproc 2>/dev/null || echo 4)}
copy=$build/observer/catedyn
work=$build/observer
rm -rf "$copy" "$work/mutant"
mkdir -p "$copy" "$here/out"
tar -C "$catedyn" --exclude=./.git --exclude='./build*' --exclude=./docs/sketches -cf - . | tar -C "$copy" -xf -
patch -s -d "$copy" -p1 <"$here/reduction.patch"

bad=0
report=$work/report.txt
say() { echo "$1" | tee -a "$report"; }
holds() { # what, command...
    what=$1
    shift
    if "$@" >"$work/last.log" 2>&1; then say "  holds   $what"; else
        say "  FAILED  $what"
        tail -20 "$work/last.log" >&2
        bad=1
    fi
}
: >"$report"

say "the sketch's observer tests over the patched copy"
for cxx in g++ clang++-18; do
    CXX=$cxx TESTS=0 MB_BUILD=$work/trees CATEDYN_ROOT=$copy "$sketch/build.sh" tests >"$work/build.log" 2>&1 || {
        cat "$work/build.log" >&2
        exit 1
    }
    grep -q "has the observer's patch" "$work/build.log"
    image=$(CXX=$cxx "$sketch/build.sh" -B "$work/trees" -t)/tests/mb_tests_tests
    holds "$cxx: the member is the free function, which is the last frame's gain" "$image" "--gtest_filter=*observer*"
    say "          $(tail -1 "$work/last.log")"
done
generated=$(CXX=g++ "$sketch/build.sh" -B "$work/trees" -t)/catedyn/catenae/generated/include

say "every run() beside it, five formats, filtered, keyed and held too, the code before and after"
code() { # tree, object, compiler and flags...
    tree=$1
    object=$2
    shift 2
    "$@" -std=c++17 -fno-exceptions -fno-rtti -I"$generated" -I"$root/include" -I"$tree/include" -c \
        "$here/run_bodies.cpp" -o "$object"
}
same_code() { # what, objdump, compiler and flags...
    what=$1
    dump=$2
    shift 2
    code "$catedyn" "$work/before.o" "$@"
    code "$copy" "$work/after.o" "$@"
    for side in before after; do "$dump" -dr "$work/$side.o" | sed 1,3d >"$work/$side.txt"; done
    holds "$what: $("${dump%objdump}nm" "$work/after.o" | grep -c ' T ') runs, $(grep -cE '^ +[0-9a-f]+:' "$work/after.txt") lines of code and relocations, the same" \
        cmp "$work/before.txt" "$work/after.txt"
}
same_code "g++ -O3, the host" objdump g++ -O3
same_code "clang++-18 -O3, the host" objdump clang++-18 -O3
arm="arm-none-eabi-g++ -mcpu=cortex-m4 -mthumb -Os -ffunction-sections -Wno-psabi"
# shellcheck disable=SC2086
same_code "-Os, the M4F" arm-none-eabi-objdump $arm -mfpu=fpv4-sp-d16 -mfloat-abi=hard
# shellcheck disable=SC2086
same_code "-Os, the M4 with no FPU" arm-none-eabi-objdump $arm -mfloat-abi=soft

say "catenae's source checks over the copy"
for check in check_guards check_layout check_umbrella check_detail check_budgets; do
    holds "$check.py" python3 -B "$root/scripts/$check.py" --root "$copy"
done
holds "clang-format on the five headers" clang-format-18 --dry-run -Werror "$copy/include/catedyn/compressor.h" \
    "$copy/include/catedyn/expander.h" "$copy/include/catedyn/gate.h" "$copy/include/catedyn/limiter.h" \
    "$copy/include/catedyn/detail/dynamics_kernel.h"

say "mutants of the free function, each of which the tests must fail"
tree=$(CXX=g++ "$sketch/build.sh" -B "$work/trees" -t)
mutant() { # what, sed expression
    rm -rf "$work/mutant"
    mkdir -p "$work/mutant/catedyn_sketch"
    sed "$2" "$sketch/include/catedyn_sketch/reduction.h" >"$work/mutant/catedyn_sketch/reduction.h"
    if cmp -s "$work/mutant/catedyn_sketch/reduction.h" "$sketch/include/catedyn_sketch/reduction.h"; then
        say "  FAILED  $1: the mutant changes nothing"
        bad=1
        return 0
    fi
    # The test's own compile command, over the tree without the member, the mutant's header ahead of the sketch's.
    g++ -O1 -std=c++17 -fno-exceptions -fno-rtti -I"$work/mutant" -I"$sketch/include" -I"$sketch/tests" \
        -I"$generated" -I"$root/include" -I"$root/tests/support" -I"$catedyn/include" \
        -isystem "$root/docs/sketches/multiband/include" -isystem "$root/docs/sketches/multiband/holder" \
        -isystem "$gtest/googletest/include" "$sketch/tests/test_observer.cpp" -o "$work/mutant/tests" $libraries
    if "$work/mutant/tests" >"$work/last.log" 2>&1; then
        say "  FAILED  $1: the tests pass"
        bad=1
    else
        say "  caught  $1: $(grep -c "^\[  FAILED  \].*(" "$work/last.log" || true) tests fail"
    fi
}
gtest=$(sed -n 's/^FETCHCONTENT_SOURCE_DIR_GOOGLETEST:[^=]*=//p' "$tree/CMakeCache.txt")
[ -n "$gtest" ] || gtest=$tree/_deps/googletest-src
libraries=$(find "$tree" -name '*.a' | grep -E 'catedyn|catenae|gtest|sketch' | grep -v gmock | tr '\n' ' ')
libraries="$(find "$tree" -name check_trap.cpp.o) -Wl,--start-group $libraries -Wl,--end-group -lpthread"
mutant "the first one-pole's y1 for y" 's/state\.reduced/state.held/'
mutant "bits read as nepers" 's/k_db_per_bit = 6.0205/k_db_per_bit = 8.6858/'
mutant "the reduction's sign turned" 's/return nepers \*/return -nepers */'
mutant "dB per neper short in its sixth digit" 's/8\.68588/8.68580/'

if [ "${BATTERY:-0}" != 0 ]; then
    say "the copy's own battery, g++ at boundary"
    gtest_flag=
    [ -z "${GTEST_SOURCE:-}" ] || gtest_flag="-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$GTEST_SOURCE"
    # shellcheck disable=SC2086
    cmake -S "$copy" -B "$work/battery" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCATEDYN_CATENAE_ROOT="$root" \
        -DCATEDYN_CHECK_PIN=OFF -DCATEDYN_BUILD_EXAMPLES=OFF -DCATEDYN_BUILD_CAPI=OFF $gtest_flag >"$work/battery.log" 2>&1
    cmake --build "$work/battery" -j "$jobs" >>"$work/battery.log" 2>&1
    holds "ctest" ctest --test-dir "$work/battery" -j "$jobs"
    say "          $(grep "tests passed" "$work/last.log")"
else
    say "the copy's own battery was not run (BATTERY=1)"
fi

[ $bad = 0 ] && say "every line holds" || say "a line FAILED"
cp "$report" "$here/out/observer.txt"
exit $bad
