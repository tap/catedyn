#!/bin/sh
# Copyright 2026 Timothy Place
#
# Builds the measurements and saves what each prints in measure/out/ (README.md).
#
#   measure/run.sh [PROGRAM...]     curve, wide, gains, ceiling, dry, bands, motion, moves, steps, bypass,
#                                   times, tails, fixed, room, ends; with none, all of them and the
#                                   compile-fail case
#
# MB_BUILD, CXX, CATENAE_ROOT and GTEST_SOURCE as ../build.sh reads them. Two at a time.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
all=${*:-moves steps room motion wide curve gains ceiling dry bands bypass times tails fixed ends}
TESTS=0 "$here/../build.sh" measure
tree=$("$here/../build.sh" -t)
mkdir -p "$here/out"
# shellcheck disable=SC2086
printf '%s\n' $all | xargs -P 2 -I '{}' sh -c "'$tree/measure/mb_measure_{}' >'$here/out/{}.txt' && echo 'measure/out/{}.txt'"
[ $# -gt 0 ] || {
    GENERATED="$tree/catedyn/catenae/generated/include" "$here/compile_fail.sh" >"$here/out/compile-fail.txt"
    echo measure/out/compile-fail.txt
}
