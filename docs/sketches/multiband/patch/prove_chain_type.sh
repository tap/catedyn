#!/bin/sh
# Copyright 2026 Timothy Place
#
# The one line of catenae's that MC22's `reductions(state)` needs, MC44's, proved over a copy of the checkout;
# the checkout itself is not touched.
#
#   patch/prove_chain_type.sh      writes patch/out/chain-type.txt, and returns 0 when every line of it holds
#
# It copies the catenae checkout, applies chain_type.patch, which has the state of a chain name the chain a caller
# wrote, not a base of it, at either check level, and:
#   - runs the sketch's tests over the copy under g++ and clang++-18 at both levels, two more of them than over
#     the checkout, that the name is the type written, a stage with traits and with its own chunk, and
#     `reductions(state)`'s own; and compares every line they print, the bytes of each state among
#     them, with the committed record of the checkout's;
#   - compiles catenae's own chain tests, tests/test_chain.cpp, from either tree and compares the code;
#   - runs catenae's checks of the layout and the budgets, and clang-format, over the copy;
#   - with BATTERY=1 also builds the copy's own main image, its control image and its compile-fail cases at both
#     levels and runs them (many minutes).
#
#   MB_BUILD, GTEST_SOURCE, CATENAE_ROOT, JOBS    as build.sh reads them
set -eu

here=$(cd "$(dirname "$0")" && pwd)
sketch=$(cd "$here/.." && pwd)
root=${CATENAE_ROOT:-$(cd "$sketch/../../../../catenae" && pwd)}
build=${MB_BUILD:-${TMPDIR:-/tmp}/catedyn-sketch-multiband}
jobs=${JOBS:-$(nproc 2>/dev/null || echo 4)}
work=$build/chain-type
copy=$work/catenae
rm -rf "$copy"
mkdir -p "$copy" "$here/out"
tar -C "$root" --exclude=./.git --exclude='./build*' -cf - . | tar -C "$copy" -xf -
patch -s -d "$copy" -p1 <"$here/chain_type.patch"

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

say "the sketch's tests over the patched copy"
for cxx in g++ clang++-18; do
    for level in boundary audit; do
        tree=$(CXX=$cxx LEVEL=$level "$sketch/build.sh" -B "$work/trees" -t)
        CXX=$cxx LEVEL=$level TESTS=0 CATENAE_ROOT=$copy "$sketch/build.sh" -B "$work/trees" tests \
            >"$work/build.log" 2>&1 || {
            tail -40 "$work/build.log" >&2
            exit 1
        }
        grep -q "has a chain state that names its chain" "$work/build.log"
        holds "$cxx, $level" "$tree/tests/mb_tests_tests" --gtest_print_time=0 --gtest_color=no
        say "          $(tail -1 "$work/last.log")"
        grep "^\[ tests \]" "$work/last.log" >"$work/lines.txt" || true
        grep "^\[ tests \]" "$sketch/tests/out/tests-$(basename "$tree").txt" >"$work/record.txt"
        holds "$cxx, $level: its $(wc -l <"$work/lines.txt") lines are the record's" cmp "$work/lines.txt" "$work/record.txt"
    done
done

say "catenae's tests/test_chain.cpp, the code before and after"
generated=$(CXX=g++ "$sketch/build.sh" -B "$work/trees" -t)
gtest=$(sed -n 's/^FETCHCONTENT_SOURCE_DIR_GOOGLETEST:[^=]*=//p' "$generated/CMakeCache.txt")
[ -n "$gtest" ] || gtest=$generated/_deps/googletest-src
for cxx in g++ clang++-18; do
    for level in boundary audit; do
        generated=$(CXX=$cxx LEVEL=$level "$sketch/build.sh" -B "$work/trees" -t)/catedyn/catenae/generated/include
        for side in before after; do
            [ $side = before ] && tree=$root || tree=$copy
            # From within either tree, so that no path of the tree's own is in the code.
            (cd "$tree" && "$cxx" -O2 -std=c++17 -fno-exceptions -fno-rtti -DNDEBUG -I"$generated" -Iinclude \
                -Itests/support -Itests/fixtures -Itests -isystem "$gtest/googletest/include" -c tests/test_chain.cpp \
                -o "$work/$side.o")
            objdump -dr "$work/$side.o" | sed 1,3d | c++filt >"$work/$side.txt"
        done
        holds "$cxx -O2, $level: $(grep -cE '^ +[0-9a-f]+:' "$work/after.txt") lines of code and relocations, the same" \
            cmp "$work/before.txt" "$work/after.txt"
    done
done

say "catenae's checks over the copy"
for check in check_layout check_budgets; do
    holds "$check.py" python3 -B "$copy/scripts/$check.py" --root "$copy"
done
holds "clang-format on chain.h" clang-format-18 --dry-run -Werror "$copy/include/catenae/chain.h"

if [ "${BATTERY:-0}" != 0 ]; then
    gtest_flag=
    [ -z "${GTEST_SOURCE:-}" ] || gtest_flag="-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$GTEST_SOURCE"
    say "the copy's own chain batteries, g++"
    for level in boundary audit; do
        # shellcheck disable=SC2086
        cmake -S "$copy" -B "$work/battery-$level" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ \
            -DCATENAE_CHECKS=$level $gtest_flag >"$work/battery.log" 2>&1
        cmake --build "$work/battery-$level" -j "$jobs" --target catenae_tests catenae_tests_control \
            >>"$work/battery.log" 2>&1
        for image in catenae_tests catenae_tests_control; do
            holds "$image, $level" "$(find "$work/battery-$level" -name $image -type f -perm -u+x)" --gtest_brief=1
            say "          $(tail -1 "$work/last.log")"
        done
        holds "the compile-fail cases, $level" ctest --test-dir "$work/battery-$level" -L compile_fail -j "$jobs"
        say "          $(grep "tests passed" "$work/last.log")"
    done
else
    say "the copy's own battery was not run (BATTERY=1)"
fi

[ $bad = 0 ] && say "every line holds" || say "a line FAILED"
cp "$report" "$here/out/chain-type.txt"
exit $bad
