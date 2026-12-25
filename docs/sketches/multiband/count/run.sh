#!/bin/sh
# Copyright 2026 Timothy Place
#
# Counts one key, with catenae's scripts/icount.py over the sketch's own build (../build.sh):
#
#   ./run.sh KEY [rows|images ...]     KEY: host, m4-softfp, m4f, m33 or m55
#
#   rows     the counted rows, Release: out/counts-KEY.json; on the host also out/report-host.txt, what
#            the counted noise does to each band, and that count_tables.h is what tables_main.cpp writes
#   images   the code images, MinSizeRel, and catenae's link-stage gate on each: out/images-KEY.json
#
# Both by default; the host has no images. PLUGIN names the counting plugin for a board, catenae's
# tools/qemu_insn_plugin/insn_count.c built as its .github/workflows/bench.yml builds it. MB_BUILD,
# CATENAE_ROOT, CATEDYN_ROOT, GTEST_SOURCE and JOBS are ../build.sh's. Keys share no directory, so all
# five can run at once.
set -eu

[ $# -ge 1 ] || {
    echo "usage: ./run.sh KEY [rows|images ...]" >&2
    exit 2
}
here=$(cd "$(dirname "$0")" && pwd)
root=${CATENAE_ROOT:-$(cd "$here/../../../../../catenae" && pwd)}
key=$1
shift
[ $# -gt 0 ] || set -- rows images
plugin=
if [ "$key" != host ]; then
    [ -n "${PLUGIN:-}" ] || {
        echo "run.sh: PLUGIN names the counting plugin for $key" >&2
        exit 2
    }
    plugin="--plugin $PLUGIN"
fi
mkdir -p "$here/out"

# build TYPE: the tree of this key and type, its part built, and $tree its directory.
build() {
    tree=$(KEY=$key TYPE=$1 "$here/../build.sh" -t)
    KEY=$key TYPE=$1 TESTS=0 "$here/../build.sh" count >"$tree.build.log" 2>&1 || {
        grep -E -m 20 'error|Error' "$tree.build.log" >&2 || tail -40 "$tree.build.log" >&2
        echo "run.sh: $tree did not build ($tree.build.log)" >&2
        exit 1
    }
}

mkdir -p "${MB_BUILD:-${TMPDIR:-/tmp}/catedyn-sketch-multiband}"
for what in "$@"; do
    case $what in
    rows)
        build Release
        if [ "$key" = host ]; then
            "$tree/count/mb_count_tables" | diff - "$here/count_tables.h"
            "$tree/count/mb_count_report" >"$here/out/report-host.txt"
        fi
        rm -f "$here/out/counts-$key.json"
        # shellcheck disable=SC2086
        python3 -B "$root/scripts/icount.py" --key "$key" --build-dir "$tree/icount/count" --prefix mb_icount_ \
            --report-only --record "$here/out/counts-$key.json" $plugin
        ;;
    images)
        [ "$key" != host ] || continue
        build MinSizeRel
        python3 -B "$here/images.py" "$root" "$key" "$tree/images"
        ;;
    *)
        echo "run.sh: $what is rows or images" >&2
        exit 2
        ;;
    esac
done
