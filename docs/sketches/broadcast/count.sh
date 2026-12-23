#!/usr/bin/env bash
# Copyright 2026 Timothy Place
#
# Throwaway: counts the sketch's eighteen workloads on catenae's six keys with catenae's
# scripts/icount.py, each inside its one bracket. Its output is counts.txt, which table.py
# tabulates, and it ends with what the counted signal does to the chain, from the host's build.
#
#   CATENAE=DIR PLUGIN=libinsncount.so HEXAGON_TOOLCHAIN_ROOT=DIR QEMU_HEXAGON=DIR \
#     docs/sketches/broadcast/count.sh BUILD_ROOT > docs/sketches/broadcast/counts.txt
#
# CATENAE is a checkout at catenae.pin, PLUGIN catenae's tools/qemu_insn_plugin/insn_count.c built
# against QEMU 8.2.2's header, QEMU_HEXAGON a directory holding a plugin-enabled qemu-hexagon 8.2.2,
# as catedyn's .github/workflows/bench.yml makes each.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="${1:?usage: $0 BUILD_ROOT}"
: "${CATENAE:?a checkout of catenae at the pin}"
rows="broadcast_f32 broadcast_q31 tp_limiter_f32 limiter_f32 tp_limiter_q31 limiter_q31 tp0_limiter_f32
      tp0_limiter_q31 overhead_f32 overhead_q31 broadcast_q15 overhead_q15 upto_hp_f32 upto_agc_f32 upto_comp_f32
      upto_hp_q31 upto_agc_q31 upto_comp_q31"
for key in ${KEYS:-m4-softfp m4f m33 m55 hexagon host}; do
    case $key in
        m4-softfp) toolchain=(-DCMAKE_TOOLCHAIN_FILE="$CATENAE/cmake/arm-cortex-m4-mps2.cmake" -DCATENAE_M4_FPU=OFF) ;;
        m4f) toolchain=(-DCMAKE_TOOLCHAIN_FILE="$CATENAE/cmake/arm-cortex-m4-mps2.cmake" -DCATENAE_M4_FPU=ON) ;;
        m33) toolchain=(-DCMAKE_TOOLCHAIN_FILE="$CATENAE/cmake/arm-cortex-m33-mps2.cmake") ;;
        m55) toolchain=(-DCMAKE_TOOLCHAIN_FILE="$CATENAE/cmake/arm-cortex-m55-mps3.cmake") ;;
        hexagon) toolchain=(-DCMAKE_TOOLCHAIN_FILE="$CATENAE/cmake/hexagon-linux-musl.cmake") ;;
        host) toolchain=(-DCMAKE_CXX_COMPILER=g++-13) ;;
    esac
    mkdir -p "$root"
    build="$root/$key"
    cmake -S "$here" -B "$build" -DCMAKE_BUILD_TYPE=Release "${toolchain[@]}" -DCATEDYN_CATENAE_ROOT="$CATENAE" \
        > "$build.configure.log" 2>&1
    targets="$(for r in $rows; do echo "sketch_icount_$r"; done)"
    cmake --build "$build" -j 8 --target $targets > "$build.build.log" 2>&1
    plugin=()
    if [ "$key" != host ]; then plugin=(--plugin "$PLUGIN"); fi
    echo "== $key"
    PATH="${QEMU_HEXAGON:-}:$PATH" python3 "$CATENAE/scripts/icount.py" --key "$key" --build-dir "$build" \
        --prefix sketch_icount_ "${plugin[@]}" --report-only 2>&1 | grep -E "insns|checksum|^[a-z_0-9]+:" || true
done
# What the counted signal does to the chain, from the host's build: the report the README describes.
if [ -d "$root/host" ]; then
    cmake --build "$root/host" -j 8 --target count_report_f32 count_report_q31 > "$root/host.report.log" 2>&1
    echo "== the counted signal, float"
    "$root/host/count_report_f32"
    echo "== the counted signal, q31"
    "$root/host/count_report_q31"
fi
