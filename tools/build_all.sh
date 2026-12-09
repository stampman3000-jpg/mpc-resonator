#!/usr/bin/env bash
# Local checks, ARM Docker builds, and MPC packages.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
sdk="$(cd "${MPC_SDK:?Set MPC_SDK to the official Akai SDK checkout}" && pwd)"
jobs="${JOBS:-4}"
armv7_image=arm32v7/gcc:11-bullseye
arm64_image=arm64v8/gcc:12-bookworm
cd "$root"

package_args=()
extra_mounts=()
case "${1:-}" in
    "") skin="${SKIN:-graphite}" ;;
    --deploy|--release)
        skin="${SKIN:-painted-lid}"
        open_mpc="$(cd "${OPEN_MPC:-$root/../open-mpc}" && pwd)"
        extra_mounts=(--mount "type=bind,source=$open_mpc,target=/open-mpc,readonly")
        package_args=("$1" --open-mpc /open-mpc)
        ;;
    *) printf 'Usage: bash tools/build_all.sh [--deploy|--release]\n' >&2; exit 1 ;;
esac

case "$skin" in
    graphite) ui_target=ui ;;
    toybox|painted-lid) ui_target="$skin" ;;
    *) printf 'SKIN must be graphite, toybox or painted-lid.\n' >&2; exit 1 ;;
esac

container() {
    local platform="$1" image="$2"
    shift 2
    docker run --pull never --rm --network none --platform "$platform" --user "$(id -u):$(id -g)" \
        --mount "type=bind,source=$root,target=/work" \
        --mount "type=bind,source=$sdk,target=/sdk,readonly" \
        ${extra_mounts[@]+"${extra_mounts[@]}"} \
        -w /work "$image" "$@"
}

make -j "$jobs" MPC_SDK="$sdk" test test-plugin "$ui_target" renders build/native/bench_engine

container linux/arm/v7 "$armv7_image" make -j "$jobs" BUILD=build/armv7 MPC_SDK=/sdk \
    'ARCH_FLAGS=-march=armv7-a -mtune=cortex-a17 -mfpu=neon-vfpv4 -mfloat-abi=hard' \
    LIB_SUFFIX=-arm32.so test test-plugin build/armv7/bench_engine

container linux/arm64 "$arm64_image" make -j "$jobs" BUILD=build/aarch64 MPC_SDK=/sdk \
    'ARCH_FLAGS=-march=armv8-a -mtune=cortex-a55' LIB_SUFFIX=-arm64.so test test-plugin

build/native/bench_engine | tee build/native/bench.txt
container linux/arm/v7 "$armv7_image" ./build/armv7/bench_engine | tee build/armv7/bench.txt

container linux/arm64 python:3.11-slim python3 -B tools/package_candidates.py /sdk --skin "$skin" ${package_args[@]+"${package_args[@]}"}
