#!/bin/sh
# Copyright 2026 Timothy Place
#
# Counts one key, with catenae's scripts/icount.py over the sketch's own build (../build.sh):
#
#   ./run.sh KEY [rows|small|sizes|images|probes|left ...]     KEY: host, m4-softfp, m4f, m33 or m55
#
#   rows     the counted rows, Release: out/counts-KEY.json; on the host also out/report-host.txt, what
#            the counted noise does to each band, and that count_tables.h is what tables_main.cpp writes
#   small    the same rows at MinSizeRel, as catedyn's boards and sizes are built: out/small-KEY.json
#   sizes    the bytes of a chain whose bands are chains: out/sizes-KEY.txt
#   images   the code images, MinSizeRel, and catenae's link-stage gate on each: out/images-KEY.json
#   probes   the size and stack probes, MinSizeRel, by catenae's scripts/ceilings.py: out/probes-KEY.json
#   left     rows, small and images again over a copy of catenae with its patches/left, which takes back what
#            its headers ask to be inlined: out/left-KEY.json, out/left-small-KEY.json, out/left-images-KEY.json
#
# All six by default, a board's; the host has no images and no probes. PLUGIN names the counting plugin for a
# board, catenae's tools/qemu_insn_plugin/insn_count.c built as its .github/workflows/bench.yml builds it.
# MB_BUILD, CATENAE_ROOT, CATEDYN_ROOT, GTEST_SOURCE and JOBS are ../build.sh's. Keys share no directory, so
# all five can run at once.
set -eu

[ $# -ge 1 ] || {
    echo "usage: ./run.sh KEY [rows|small|sizes|images|probes|left ...]" >&2
    exit 2
}
here=$(cd "$(dirname "$0")" && pwd)
root=${CATENAE_ROOT:-$(cd "$here/../../../../../catenae" && pwd)}
trees=${MB_BUILD:-${TMPDIR:-/tmp}/catedyn-sketch-multiband}
key=$1
shift
if [ $# -eq 0 ]; then
    set -- rows small sizes left
    [ "$key" = host ] || set -- "$@" images probes
fi
plugin=
if [ "$key" != host ]; then
    [ -n "${PLUGIN:-}" ] || {
        echo "run.sh: PLUGIN names the counting plugin for $key" >&2
        exit 2
    }
    plugin="--plugin $PLUGIN"
fi
mkdir -p "$here/out" "$trees"

# build TYPE: the tree of this key and type, its part built, and $tree its directory.
build() {
    tree=$(KEY=$key TYPE=$1 "$here/../build.sh" -B "$trees" -t)
    KEY=$key TYPE=$1 TESTS=0 CATENAE_ROOT=$root "$here/../build.sh" -B "$trees" count >"$tree.build.log" 2>&1 || {
        grep -E -m 20 'error|Error' "$tree.build.log" >&2 || tail -40 "$tree.build.log" >&2
        echo "run.sh: $tree did not build ($tree.build.log)" >&2
        exit 1
    }
}

# count NAME: every row of $tree, to out/NAME-KEY.json.
count() {
    rm -f "$here/out/$1-$key.json"
    # shellcheck disable=SC2086
    python3 -B "$root/scripts/icount.py" --key "$key" --build-dir "$tree/icount/count" --prefix mb_icount_ \
        --report-only --record "$here/out/$1-$key.json" $plugin
}

for what in "$@"; do
    case $what in
    rows)
        build Release
        if [ "$key" = host ]; then
            "$tree/count/mb_count_tables" | diff - "$here/count_tables.h"
            "$tree/count/mb_count_report" >"$here/out/report-host.txt"
        fi
        count counts
        ;;
    small)
        build MinSizeRel
        count small
        ;;
    sizes)
        build MinSizeRel
        python3 -B "$here/images.py" sizes "$root" "$key" "$tree/count/mb_count_sizes" "$here/out/sizes-$key.txt"
        ;;
    images)
        [ "$key" != host ] || continue
        build MinSizeRel
        python3 -B "$here/images.py" images "$root" "$key" "$tree/images" "$here/out/images-$key.json"
        ;;
    probes)
        [ "$key" != host ] || continue
        build MinSizeRel
        # A tree whose workshop.toml is probes.toml, and --update to a record in it, since no ceiling is set.
        mkdir -p "$tree.probes"
        cp "$here/probes.toml" "$tree.probes/workshop.toml"
        rm -f "$here/out/probes-$key.json"
        python3 -B "$root/scripts/ceilings.py" measure --root "$tree.probes" --key "$key" --build-dir "$tree" \
            --ceilings "$tree.probes/ceilings.json" --update --record "$here/out/probes-$key.json"
        ;;
    left)
        (
            as_it_is=$root
            root=$trees/left-$key/catenae
            trees=$trees/left-$key
            rm -rf "$root"
            mkdir -p "$root/docs/sketches"
            # The checkout as it stands, without its history and without what no build here reads.
            for part in CMakeLists.txt cmake include src platform tools scripts tests workshop.toml; do
                cp -r -p "$as_it_is/$part" "$root/"
            done
            cp -r -p "$as_it_is/docs/sketches/multiband" "$root/docs/sketches/"
            for change in "$as_it_is"/docs/sketches/multiband/bench/patches/left/*.patch; do
                patch -s -p1 -d "$root/docs/sketches/multiband" <"$change"
            done
            build Release
            count left
            build MinSizeRel
            count left-small
            [ "$key" = host ] || python3 -B "$here/images.py" images "$root" "$key" "$tree/images" \
                "$here/out/left-images-$key.json"
        )
        ;;
    *)
        echo "run.sh: $what is rows, small, sizes, images, probes or left" >&2
        exit 2
        ;;
    esac
done
