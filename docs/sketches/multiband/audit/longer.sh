#!/bin/sh
# Copyright 2026 Timothy Place
#
# The audit's longer runs over copies of the two checkouts, neither of which is touched, each with its sketch
# as it was audited in the sketch's place (README.md).
#
#   ./longer.sh [line] [os] [m55]        all three by default
#
#   line   named_chain.patch, the line of MC44 naming the chain itself, through the sketch's own
#          patch/prove_chain_type.sh with catenae's battery: about 25 minutes; writes out/named_chain.txt
#   os     rows of the sketch's count part in a MinSizeRel tree, as catedyn's size legs are built, and again
#          with the section's two functions always inlined, on m4f, m55 and the host, and a mono row the
#          part leaves out on the M55 in Release: about 10 minutes; writes out/os.txt
#   m55    the measures' tests on the M55's board at the audit level, whose Limits run in double: about 10
#          minutes; writes out/m55.txt
#
#   AUDIT_BUILD, CATENAE_ROOT, JOBS   as checks.sh reads them; out/ is of catenae at 4df664a
#   GTEST_SOURCE                      a GoogleTest checkout at f8d7d77 (v1.14.0)
#   PLUGIN                            catenae's instruction counter for QEMU (bench/README.md), for os
set -eu

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../../.." && pwd)
catenae=${CATENAE_ROOT:-$(cd "$root/../catenae" && pwd)}
work=${AUDIT_BUILD:-${TMPDIR:-/tmp}/catedyn-audit-multiband}/longer
jobs=${JOBS:-2}
out=$here/out
export JOBS="$jobs"
mkdir -p "$work" "$out"

# stage FROM TO: a copy of a checkout, without its history. Where it keeps its sketch as audited, that is laid
# where the sketch is and the sketch as it is now is left out; else the checkout is copied as it stands.
stage() {
    rm -rf "$2"
    mkdir -p "$2"
    kept=$1/docs/sketches/multiband/as_audited
    if [ -d "$kept" ]; then
        tar -C "$1" --exclude=./.git --exclude='./build*' --exclude=./docs/sketches/multiband -cf - . | tar -C "$2" -xf -
        mkdir -p "$2/docs/sketches/multiband"
        tar -C "$kept" --exclude=./project -cf - . | tar -C "$2/docs/sketches/multiband" -xf -
        cp "$kept"/project/* "$2/docs/sketches/multiband/"
    else
        tar -C "$1" --exclude=./.git --exclude='./build*' -cf - . | tar -C "$2" -xf -
    fi
}

line() {
    stage "$root" "$work/line/catedyn"
    sketch=$work/line/catedyn/docs/sketches/multiband
    cp "$here/named_chain.patch" "$sketch/patch/chain_type.patch"
    CATENAE_ROOT=$catenae CATEDYN_ROOT=$work/line/catedyn MB_BUILD=$work/line/trees BATTERY=1 \
        "$sketch/patch/prove_chain_type.sh"
    cp "$sketch/patch/out/chain-type.txt" "$out/named_chain.txt"
}

# rows KEY TYPE TREE CATENAE ROW...: configures a tree of the copy's count part, builds the rows and counts them.
rows() {
    key=$1 type=$2 tree=$work/os/$3 over=$4 log=$work/os/$3.log
    shift 4
    case $key in
    host) tools=-DCMAKE_CXX_COMPILER=g++ plugin= ;;
    m4f) tools="-DCMAKE_TOOLCHAIN_FILE=$catenae/cmake/arm-cortex-m4-mps2.cmake -DCATENAE_M4_FPU=ON" plugin="--plugin $PLUGIN" ;;
    m55) tools="-DCMAKE_TOOLCHAIN_FILE=$catenae/cmake/arm-cortex-m55-mps3.cmake" plugin="--plugin $PLUGIN" ;;
    esac
    gtest=
    [ -z "${GTEST_SOURCE:-}" ] || gtest="-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$GTEST_SOURCE"
    # shellcheck disable=SC2086
    cmake -S "$work/os/catedyn/docs/sketches/multiband" -B "$tree" -DCMAKE_BUILD_TYPE="$type" \
        -DCATENAE_CHECKS=boundary -DCATENAE_ROOT="$over" -DCATEDYN_ROOT="$work/os/catedyn" -DMB_PARTS=count \
        $tools $gtest >"$log" 2>&1
    targets=
    for row in "$@"; do
        targets="$targets mb_icount_$row"
    done
    # shellcheck disable=SC2086
    cmake --build "$tree" -j "$jobs" --target $targets >>"$log" 2>&1
    rm -rf "$tree.rows" "$tree.json"
    mkdir "$tree.rows"
    for row in "$@"; do
        cp "$tree/icount/count/mb_icount_$row"* "$tree.rows/"
    done
    # shellcheck disable=SC2086
    python3 -B "$catenae/scripts/icount.py" --key "$key" --build-dir "$tree.rows" --prefix mb_icount_ --report-only \
        --record "$tree.json" $plugin >>"$log" 2>&1
}

os() {
    : "${PLUGIN:?the instruction counter, bench/README.md in catenae}"
    stage "$root" "$work/os/catedyn"
    stage "$catenae" "$work/os/catenae"
    part=$work/os/catedyn/docs/sketches/multiband/count/CMakeLists.txt
    # The rows in a MinSizeRel tree too, and the mono row of the form that ramps.
    python3 -B - "$part" "$work/os/catenae/docs/sketches/multiband/include/sketch/nodes.h" <<'PY'
import pathlib, sys
part, nodes = map(pathlib.Path, sys.argv[1:])
text = part.read_text()
for old, new in (('if(NOT CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")\n', "if(TRUE)\n"),
                 ("    mb_count_row(mb3_silent MULTIBAND LEVEL SILENT)\n",
                  "    mb_count_row(mb3_silent MULTIBAND LEVEL SILENT)\n"
                  "    mb_count_row(mb3_mono_ramps_rest MULTIBAND CH 1 FORM RAMPS)\n")):
    assert text.count(old) == 1, old
    text = text.replace(old, new)
part.write_text(text)
text = nodes.read_text()
for name in ("constexpr two_pole_nodes<T> two_pole_tick(", "constexpr T two_pole_allpass("):
    assert text.count(name) == 1, name
    text = text.replace(name, "__attribute__((always_inline)) inline " + name)
nodes.write_text(text)
PY
    every="harness_loud harness_n1 comp_loud mb3_loud mb3_const mb3_ramps_rest mb5_loud mb3_o8_loud sum3_loud mb3_n1 mb3_n1_ramps_rest"
    for key in m4f m55 host; do
        # shellcheck disable=SC2086
        rows $key MinSizeRel os-$key "$catenae" $every
        # shellcheck disable=SC2086
        rows $key MinSizeRel os-inlined-$key "$work/os/catenae" $every
    done
    rows m55 Release release-m55 "$catenae" harness_mono harness_loud mb3_mono mb3_mono_ramps_rest mb3_loud
    python3 -B "$here/counts.py" "$here/../as_audited/count/out" "$work/os" >"$out/os.txt"
}

m55() {
    stage "$root" "$work/m55/catedyn"
    build=$work/m55/catedyn/docs/sketches/multiband/build.sh
    tree=$(KEY=m55 LEVEL=audit "$build" -B "$work/m55/trees" -t)
    KEY=m55 LEVEL=audit TESTS=0 CATENAE_ROOT=$catenae "$build" -B "$work/m55/trees" measure >"$work/m55/build.log" 2>&1
    {
        echo "The measures' tests on the M55's board at the audit level: the last test begun, and what stopped it"
        ctest --test-dir "$tree" -R '^mb_measure_tests_emulated$' -V 2>&1 | tr -d '\r' | sed -E 's/^[0-9]+: //; s/ \([0-9]+ ms\)$//' \
            >"$work/m55/run.log" || true
        echo "  tests passed before it: $(grep -c '^\[       OK \]' "$work/m55/run.log")"
        grep '^\[ RUN ' "$work/m55/run.log" | tail -1
        sed -n '/^\[ RUN /h; /^\[ RUN /!H; ${x;p;}' "$work/m55/run.log" | sed 1d | grep -v '^$' | grep -v ' sec$' | head -1
        heap() { printf '%d' "0x$(arm-none-eabi-nm "$tree/measure/mb_measure_tests" | sed -n "s/ . __heap_$1__\$//p")"; }
        echo "  the image's heap: $(($(heap end) - $(heap start))) bytes; the test's noise, its input and one output, in double, 3 x 96000 x 8: $((3 * 96000 * 8))"
    } >"$out/m55.txt"
}

# catenae's checkout with its sketch as audited, which every part builds over.
stage "$catenae" "$work/catenae"
catenae=$work/catenae

[ $# -gt 0 ] || set -- line os m55
for part in "$@"; do
    $part
done
