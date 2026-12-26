#!/bin/sh
# Copyright 2026 Timothy Place
#
# Builds the multiband compressor's sketch and runs a part's tests (README.md).
#
#   ./build.sh [-B DIR] PART...        PART is tests, or any other directory here that holds a
#                                      CMakeLists.txt, or all
#   ./build.sh [-B DIR] -r PART...     builds the parts' counted workloads alone (mb_rows_PART)
#   ./build.sh [-B DIR] -t             prints the tree these settings name, and builds nothing
#
# It configures one tree for each compiler, check level and key, under DIR: catedyn's library, the
# catenae checkout it is built on, catenae's multiband sketch and the parts named. It builds the
# parts' targets and runs their tests with CTest.
#
#   -B DIR, MB_BUILD       where the trees go; ${TMPDIR:-/tmp}/catedyn-sketch-multiband by default,
#                          outside the repository
#   LEVEL                  boundary (default) or audit: the check level, a tree each
#   CXX                    g++ (default) or clang++-18, on the host
#   KEY                    host (default); m4-softfp, m4f, m33 or m55 build with arm-none-eabi-g++
#                          and run the tests under qemu-system-arm, as catedyn's legs do
#   TYPE                   CMAKE_BUILD_TYPE; Release on the host and MinSizeRel on a board, as
#                          catedyn's legs are. The counts are of Release on every key
#   CATENAE_ROOT           the catenae checkout; the one beside catedyn by default
#   CATEDYN_ROOT           the catedyn tree; this one by default, or a copy with the observer's patch
#   TESTS=0                build only
#   RECORD=1               also write to PART/out/PART-<tree>.txt the lines the part's tests print that
#                          open "[ PART ]", and GoogleTest's count of the tests run, passed and failed
#   GTEST_SOURCE           a GoogleTest checkout at f8d7d77 (v1.14.0), where none can be fetched
#   JOBS                   parallel jobs, the machine's processors by default
set -eu

here=$(cd "$(dirname "$0")" && pwd)
build=${MB_BUILD:-${TMPDIR:-/tmp}/catedyn-sketch-multiband}
print_tree=0
rows=0
while [ $# -gt 0 ]; do
    case "$1" in
    -B)
        build=$2
        shift 2
        ;;
    -t)
        print_tree=1
        shift
        ;;
    -r)
        rows=1
        shift
        ;;
    -h | --help)
        sed -n '2,/^set -eu$/{/^set -eu$/!p;}' "$0"
        exit 0
        ;;
    *) break ;;
    esac
done
[ $# -gt 0 ] || [ "$print_tree" = 1 ] || {
    echo "usage: ./build.sh [-B DIR] PART...   (tests, another part, all)" >&2
    exit 2
}

catedyn=${CATEDYN_ROOT:-$(cd "$here/../../.." && pwd)}
root=${CATENAE_ROOT:-$(cd "$here/../../../../catenae" && pwd)}
level=${LEVEL:-boundary}
key=${KEY:-host}
type=${TYPE:-}
jobs=${JOBS:-$(nproc 2>/dev/null || echo 4)}
case "$level" in boundary | audit) ;; *)
    echo "LEVEL is boundary or audit (got '$level')" >&2
    exit 2
    ;;
esac

toolchain=
case "$key" in
host) ;;
m4-softfp) toolchain="-DCMAKE_TOOLCHAIN_FILE=$root/cmake/arm-cortex-m4-mps2.cmake -DCATENAE_M4_FPU=OFF" ;;
m4f) toolchain="-DCMAKE_TOOLCHAIN_FILE=$root/cmake/arm-cortex-m4-mps2.cmake -DCATENAE_M4_FPU=ON" ;;
m33) toolchain="-DCMAKE_TOOLCHAIN_FILE=$root/cmake/arm-cortex-m33-mps2.cmake" ;;
m55) toolchain="-DCMAKE_TOOLCHAIN_FILE=$root/cmake/arm-cortex-m55-mps3.cmake" ;;
*)
    echo "KEY is host, m4-softfp, m4f, m33 or m55 (got '$key'); there is no Hexagon toolchain here" >&2
    exit 2
    ;;
esac
if [ "$key" = host ]; then
    cxx=${CXX:-g++}
    tree=$build/host-$(basename "$cxx")-$level
    compiler_flag="-DCMAKE_CXX_COMPILER=$cxx"
    default_type=Release
else
    tree=$build/$key-$level
    compiler_flag=
    default_type=MinSizeRel
fi
[ -n "$type" ] || type=$default_type
[ "$type" = "$default_type" ] || tree=$tree-$type
if [ "$print_tree" = 1 ]; then
    echo "$tree"
    exit 0
fi

generator=
command -v ninja >/dev/null 2>&1 && generator="-G Ninja"
gtest=
[ -z "${GTEST_SOURCE:-}" ] || gtest="-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$GTEST_SOURCE"

parts=$*
if [ "$parts" = all ]; then
    parts=
    for file in "$here"/*/CMakeLists.txt; do
        [ -f "$file" ] && parts="$parts $(basename "$(dirname "$file")")"
    done
fi
list=
for part in $parts; do
    [ -f "$here/$part/CMakeLists.txt" ] || {
        echo "no part '$part' (no $part/CMakeLists.txt)" >&2
        exit 2
    }
    list="$list;$part"
done
list=${list#;}

echo "== $tree (catedyn at $catedyn, catenae at $root)"
mkdir -p "$build"
# shellcheck disable=SC2086
cmake -S "$here" -B "$tree" $generator -DCMAKE_BUILD_TYPE="$type" -DCATENAE_CHECKS="$level" \
    -DCATENAE_ROOT="$root" -DCATEDYN_ROOT="$catedyn" "-DMB_PARTS=$list" $compiler_flag $toolchain $gtest \
    >"$tree.configure.log" 2>&1 || {
    cat "$tree.configure.log" >&2
    exit 1
}
grep "mb: " "$tree.configure.log" || true

status=0
for part in $parts; do
    if [ "$rows" = 1 ]; then
        cmake --build "$tree" -j "$jobs" --target "mb_rows_$part" || exit 1
        continue
    fi
    cmake --build "$tree" -j "$jobs" --target "mb_part_$part" || exit 1
    [ "${TESTS:-1}" != 0 ] || continue
    [ -x "$tree/$part/mb_${part}_tests" ] || [ -f "$tree/$part/CTestTestfile.cmake" ] || continue
    ctest --test-dir "$tree" -L "^$part\$" -j "$jobs" --output-on-failure --no-tests=ignore || status=1
    [ "${RECORD:-0}" != 0 ] && [ -x "$tree/$part/mb_${part}_tests" ] || continue
    mkdir -p "$here/$part/out"
    record=$part/out/$part-$(basename "$tree").txt
    # The image once more by itself: on the host directly, on a board as CTest runs it, under the
    # emulator, whose every line CTest prefixes with the test's number.
    if [ "$key" = host ]; then
        "$tree/$part/mb_${part}_tests" --gtest_print_time=0 --gtest_color=no 2>&1
    else
        ctest --test-dir "$tree" -R "^mb_${part}_tests_emulated\$" -V 2>&1 | sed -E 's/^[0-9]+: //'
    fi | tr -d '\r' | grep -E "^\[ *($part|=+|PASSED|FAILED) *\]" | sed -E 's/ \([0-9]+ ms total\)$//' \
        >"$here/$record" || status=1
    echo "== recorded $record"
done
exit $status
