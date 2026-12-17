#!/usr/bin/env bash
# Local checks, SDK 1.2 complete plugin build (ARMv7 + AArch64 + macOS arm64/intel64),
# Docker ARM verification, and optional local hardware packages.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
sdk="$(cd "${MPC_SDK:?Set MPC_SDK to the official Akai SDK 1.2 checkout}" && pwd)"
jobs="${JOBS:-4}"
armv7_image=arm32v7/gcc:11-bullseye
arm64_image=arm64v8/gcc:12-bookworm
mac_targets="macOS-arm64,macOS-intel64"
project="$root/plugin/Resonator"
cd "$root"

package_args=()
extra_mounts=()
case "${1:-}" in
    "") skin="${SKIN:-painted-lid}" ;;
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

# 1. Native engine, plugin ABI, host_sim, renders, and skin preview targets
make -j "$jobs" MPC_SDK="$sdk" test test-plugin "$ui_target" renders build/native/bench_engine

# 2. Generate Factory presets.json from dsp/Presets.h
python3 tools/xpl.py factory

# 3. SDK 1.2 native build -> plugin/Resonator/build/params.json
python3 "$sdk/tools/build.py" "$project" --target native --no-presets --no-ui --no-validate

# 4. Stage selected touch skin + browser images + desktop GUI layouts into plugin/Resonator/skins
rm -rf "$project/skins" "$project/browser_images"
mkdir -p "$project/skins" "$project/browser_images"
if [ "$skin" = "graphite" ]; then
    python3 tools/skins.py --sdk "$sdk" --instrument "$project/build/params.json" --out "$project/skins"
else
    python3 tools/toybox_skin.py --sdk "$sdk" --instrument "$project/build/params.json" --skin "$skin" --out "$project/skins"
fi
cp "$project/skins/browser_images/soundsmode.png" "$project/browser_images/soundsmode.png"
cp "$project/skins/browser_images/trackedit.png" "$project/browser_images/trackedit.png"
python3 tools/desktop.py --sdk "$sdk" --params "$project/build/params.json" --out "$project/skins"

# 5. Full SDK 1.2 build: ARMv7 + AArch64 + unsigned macOS-arm64 & macOS-intel64 in one plugin folder
python3 "$sdk/tools/build.py" "$project" --desktop --desktop-platforms "$mac_targets" --mac-sign none --no-validate

# Verify the built manifest really has all four targets with relative, non-symlink paths
python3 - "$project" "$mac_targets" <<'PY'
import json
from pathlib import Path
import sys

project = Path(sys.argv[1])
source = json.loads((project / "plugin.json").read_text())
bundle = project / "build" / f"{source['manufacturer']} - VST - {source['name']}"
manifest = json.loads((bundle / "plugin.json").read_text())
for key in ("file32", "file64", *sys.argv[2].split(",")):
    library = manifest.get(key)
    if not isinstance(library, str) or not library.strip():
        raise SystemExit(f"{bundle.name}: missing {key} in built plugin.json")
    relative = Path(library)
    if relative.is_absolute() or ".." in relative.parts:
        raise SystemExit(f"{bundle.name}: {key} must be relative inside the plugin folder")
    target = bundle / relative
    if not target.exists():
        raise SystemExit(f"{bundle.name}: {key} target missing: {target}")
    paths = (target, *(bundle / parent for parent in relative.parents))
    if any(path.is_symlink() for path in paths):
        raise SystemExit(f"{bundle.name}: {key} resolves through a symlink")
for img in ("soundsmode.png", "trackedit.png"):
    p = bundle / "Plugin Skins" / "browser_images" / img
    if not p.is_file():
        raise SystemExit(f"{bundle.name}: missing browser image {p}")
print(f"VERIFIED complete SDK 1.2 bundle: {bundle}")
PY

# 6. Strict SDK validation, preset checks, UI previews, and XPL/legacy tests
python3 "$sdk/tools/validate.py" "$project" --strict
python3 "$sdk/tools/presets.py" check "$project"
python3 "$sdk/tools/preview_ui.py" "$project" --out docs/previews/Resonator
MPC_SDK="$sdk" python3 tests/test_xpl.py
MPC_SDK="$sdk" python3 tests/test_bank_to_xpl.py

# 7. Docker ARMv7 and AArch64 engine + VST2 ABI + host_sim verification & benchmarks
container linux/arm/v7 "$armv7_image" make -j "$jobs" BUILD=build/armv7 MPC_SDK=/sdk \
    'ARCH_FLAGS=-march=armv7-a -mtune=cortex-a17 -mfpu=neon-vfpv4 -mfloat-abi=hard' \
    LIB_SUFFIX=-arm32.so test test-plugin build/armv7/bench_engine

container linux/arm64 "$arm64_image" make -j "$jobs" BUILD=build/aarch64 MPC_SDK=/sdk \
    'ARCH_FLAGS=-march=armv8-a -mtune=cortex-a55' LIB_SUFFIX=-arm64.so test test-plugin

build/native/bench_engine | tee build/native/bench.txt
container linux/arm/v7 "$armv7_image" ./build/armv7/bench_engine | tee build/armv7/bench.txt

# 8. Package local hardware archives (Gen1 file32 / Gen2 file64)
container linux/arm64 python:3.11-slim python3 -B tools/package_candidates.py /sdk --skin "$skin" ${package_args[@]+"${package_args[@]}"}
