#!/usr/bin/env bash
# Build and validate Resonator FX for both MPC generations and package the local candidates.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
sdk="$(cd "${MPC_SDK:?Set MPC_SDK to the official Akai SDK 1.2 checkout}" && pwd)"
open_mpc="$(cd "${OPEN_MPC:-$root/../open-mpc}" && pwd)"
project=plugin/ResonatorFX
bundle="$project/build/Stampman3000 - VST - Resonator FX"
jobs="${JOBS:-4}"
cd "$root"

make -j "$jobs" MPC_SDK="$sdk" test-fx
python3 "$sdk/tools/build.py" "$project" --target native --no-ui --no-validate
python3 tools/toybox_skin.py --sdk "$sdk" --insert "$project/build/params.json" --skin painted-lid --out "$project/skins"
python3 "$sdk/tools/build.py" "$project" --no-validate

test_arm() {
    local platform="$1" image="$2" arch="$3" binary="$4" legacy="$5"
    docker run --pull never --rm --network none --platform "$platform" --user "$(id -u):$(id -g)" \
        --mount "type=bind,source=$root,target=/work" \
        --mount "type=bind,source=$sdk,target=/sdk,readonly" \
        -w /work "$image" bash -euc '
            build="build/fx-check-$1"
            binary="$2"
            legacy="$3"
            make -j "$4" BUILD="$build" MPC_SDK=/sdk "$build/host_sim" "$build/insert_levels"
            "$build/host_sim" "$binary" test --block 256 --playing
            if [ -n "$legacy" ]; then
                "$build/insert_levels" "$binary" "$legacy"
            else
                "$build/insert_levels" "$binary"
            fi
        ' bash "$arch" "$bundle/VST/$binary" "$legacy" "$jobs"
}

test_arm linux/arm/v7 arm32v7/gcc:11-bullseye armv7 resonator-fx-arm32.so "${FX_LEGACY_ARMV7:-}"
test_arm linux/arm64 arm64v8/gcc:12-bookworm aarch64 resonator-fx-arm64.so "${FX_LEGACY_AARCH64:-}"

python3 -B tools/package_candidates.py "$sdk" --open-mpc "$open_mpc" --fx --release
python3 -B tools/package_candidates.py "$sdk" --open-mpc "$open_mpc" --fx --deploy
