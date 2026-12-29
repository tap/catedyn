#!/bin/sh
# Copyright 2026 Timothy Place
#
# Builds the audit's programs over the sketch as it was audited, ../as_audited, and runs them, about a
# minute (README.md).
#
#   ./checks.sh        writes out/bands.txt, moves.txt, readings.txt, fixed.txt and cases.txt
#
#   AUDIT_BUILD    where the trees go, ${TMPDIR:-/tmp}/catedyn-audit-multiband by default
#   CATENAE_ROOT   the catenae checkout, the one beside catedyn by default: its library, and its sketch as
#                  audited, docs/sketches/multiband/as_audited, or the sketch itself where there is none, as
#                  at 4df664a
#   JOBS           2 by default
#
# Every program is compiled by g++, which runs, and by clang++-18, -Wall -Wextra -Wpedantic as errors.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
sketch=$(cd "$here/../as_audited" && pwd)
root=$(cd "$here/../../../.." && pwd)
catenae=${CATENAE_ROOT:-$(cd "$root/../catenae" && pwd)}
theirs=$catenae/docs/sketches/multiband/as_audited
[ -d "$theirs" ] || theirs=$catenae/docs/sketches/multiband
work=${AUDIT_BUILD:-${TMPDIR:-/tmp}/catedyn-audit-multiband}
jobs=${JOBS:-2}
out=$here/out
mkdir -p "$work/objects" "$out"

# catenae's generated config.h, and the sources the programs link.
cmake -S "$catenae" -B "$work/config" -DCATENAE_BUILD_TESTS=OFF -DCATENAE_BUILD_EXAMPLES=OFF >"$work/config.log" 2>&1
flags="-std=c++17 -O2 -ffp-contract=off -fno-exceptions -fno-rtti"
paths="-isystem $sketch -isystem $sketch/include -isystem $root/include -isystem $theirs/include -isystem $theirs/holder
    -isystem $catenae/include -isystem $work/config/generated/include"
paths=$(echo $paths)
strict="-Wall -Wextra -Wpedantic -Werror"
sources="$(ls "$root"/src/*.cpp) $theirs/src/nodes.cpp $theirs/crossover/crossover_design.cpp $catenae/src/svf_design.cpp
    $catenae/src/biquad_design.cpp $catenae/src/handler/trap.cpp"

for source in $sources; do
    echo "g++ $flags $paths -c $source -o $work/objects/$(basename "$source" .cpp).o"
done | xargs -P "$jobs" -I{} sh -c '{}'

# build PROGRAM: by both compilers, linked by the first.
for program in ${PROGRAMS:-bands moves readings fixed}; do
    echo "clang++-18 $flags $strict $paths -fsyntax-only $here/$program.cpp"
    echo "g++ $flags $strict $paths $here/$program.cpp $work/objects/*.o -o $work/$program"
done | xargs -P "$jobs" -I{} sh -c '{}'
[ -z "${PROGRAMS:-}" ] || exit 0

# Two programs at a time, the longest first.
for program in "moves AB" "moves C" "readings" "fixed" "bands"; do
    set -- $program
    echo "$work/$1 ${2:-} >$work/$1${2:-}.txt"
done | xargs -P "$jobs" -I{} sh -c '{}'
cat "$work/movesAB.txt" "$work/movesC.txt" >"$out/moves.txt"
for program in readings fixed bands; do
    cp "$work/$program.txt" "$out/$program.txt"
done

# catenae's chain.h as it is, with the design's line and with the audit's.
for line in "line $sketch/patch/chain_type.patch" "named $here/named_chain.patch"; do
    set -- $line
    mkdir -p "$work/$1/include/catenae"
    cp "$catenae/include/catenae/chain.h" "$work/$1/include/catenae/"
    patch -s -d "$work/$1" -p1 <"$2"
done

# met TREE CASE: what each compiler makes of a case.
met() {
    said=
    for compiler in g++ clang++-18; do
        # shellcheck disable=SC2086
        if $compiler $flags -Wall -Wextra $4 $paths -DAUDIT_CASE="$2" -fsyntax-only "$here/cases.cpp" >"$work/$1.$2.$compiler" 2>&1; then
            said="$said $compiler compiles it;"
        else
            count=$(grep -c ' error: ' "$work/$1.$2.$compiler")
            said="$said $compiler: $count errors;"
            [ "$count" != 1 ] || said="${said%s;};"
        fi
    done
    printf '  %s:%s\n' "$3" "$said"
    for compiler in g++ clang++-18; do
        [ ! -s "$work/$1.$2.$compiler" ] ||
            grep ' error: ' "$work/$1.$2.$compiler" |
            sed -E "s/^.*\/([a-z_]+\.(h|cpp)):([0-9]+):[0-9]+: error: (static assertion failed( due to requirement '.*')?: )?/      $compiler, \1:\3: /" |
            cut -c1-260
    done
}

{
    for tree in "none catenae's chain as it is" "line The design's line, chain_body" "named The line naming the chain itself"; do
        name=${tree%% *}
        echo "${tree#* }"
        over=
        [ "$name" = none ] || over="-isystem $work/$name/include"
        case $name in
        none) cases="5 8 9 10 11 12 13 14 15 16 17" ;;
        line) cases="1 2 3 4 5 6 7 8" ;;
        named) cases="1 2 3 4 5 6 7 8" ;;
        esac
        for case in $cases; do
            met "$name" "$case" "$(sed -n "s/.*CASE $case: //p" "$here/cases.cpp")" "$over"
        done
    done
} >"$out/cases.txt"
echo "checks.sh: $(ls "$out" | wc -l) files in $out"
