#!/usr/bin/env bash
# Copyright 2026 Timothy Place
#
# Throwaway: counts the sketch's eight workloads and catedyn's expander rows on catenae's six keys,
# with catenae's scripts/icount.py. Its output is counts.txt.
#
#   CATENAE=DIR PLUGIN=libinsncount.so HEXAGON_TOOLCHAIN_ROOT=DIR QEMU_HEXAGON=DIR \
#     docs/sketches/gate/count.sh BUILD_ROOT > docs/sketches/gate/counts.txt
#
# CATENAE is a checkout at catedyn.pin, PLUGIN catenae's tools/qemu_insn_plugin/insn_count.c built
# against QEMU 8.2.2's header, QEMU_HEXAGON a directory holding a plugin-enabled qemu-hexagon 8.2.2,
# as catedyn's .github/workflows/bench.yml makes each.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="${1:?usage: $0 BUILD_ROOT}"
: "${CATENAE:?a checkout of catenae at the pin}"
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
    targets=$(cd "$build" && echo sketch_icount_{gate_f32,gate0_f32,hard_expander_f32,gate_q31,gate0_q31,hard_expander_q31,gate_key1_f32,gate_key1_q31} \
        catedyn_icount_{expander_f32,expander_q31,expander_key1_f32,expander_key1_q31})
    cmake --build "$build" -j 8 --target $targets > "$build.build.log" 2>&1
    plugin=()
    if [ "$key" != host ]; then plugin=(--plugin "$PLUGIN"); fi
    echo "== $key"
    for prefix in sketch_icount_ catedyn_icount_; do
        PATH="${QEMU_HEXAGON:-}:$PATH" python3 "$CATENAE/scripts/icount.py" --key "$key" --build-dir "$build" \
            --prefix "$prefix" "${plugin[@]}" --report-only 2>&1 | grep -E "insns|checksum|^[a-z_0-9]+:" || true
    done
done
