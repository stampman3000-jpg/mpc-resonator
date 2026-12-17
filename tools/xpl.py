#!/usr/bin/env python3
"""Generate Factory presets.json from dsp/Presets.h and convert legacy JSON banks to .xpl."""

import argparse
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "plugin/Resonator"
MAX_BANK_BYTES = 2 * 1024 * 1024

# Mirrors dsp/Parameters.h exactly (stable parameter ID, min, max, default, choices or None).
PARAM_SPECS = [
    ("level",      0.0,   100.0,   78.0, None),
    ("body",       0.0,     5.0,    1.0, ["Bar", "Bell", "Plate", "Membrane", "Tube", "String"]),
    ("exciter",    0.0,     3.0,    0.0, ["Mallet", "Noise", "Pluck", "Bow"]),
    ("hardness",   0.0,   100.0,   62.0, None),
    ("stiffness",  0.0,   100.0,   76.0, None),
    ("velocity",   0.0,   100.0,   46.0, None),
    ("decay",     45.0,  6500.0, 1720.0, None),
    ("material",   0.0,   100.0,   68.0, None),
    ("damping",    0.0,   100.0,   32.0, None),
    ("inharmonic", 0.0,   100.0,   33.0, None),
    ("position",   0.0,   100.0,   27.0, None),
    ("size",     -12.0,    12.0,    0.0, None),
    ("fm_target",  0.0,     1.0,    1.0, ["Exciter", "Modes"]),
    ("fm_ratio",  0.25,     8.0,   1.41, None),
    ("fm_amount",  0.0,   100.0,   22.0, None),
    ("spread",     0.0,   100.0,   36.0, None),
    ("tone",       0.0,   100.0,   85.0, None),
    ("drive",      0.0,   100.0,    9.0, None),
    ("head",       0.0,     3.0,    0.0, ["Open", "Kettle", "Twin", "Dry"]),
]

SPEC_BY_ID = {spec[0]: spec for spec in PARAM_SPECS}


def default_values():
    return {pid: default for pid, _, _, default, _ in PARAM_SPECS}


def clean_label(text):
    """Strip hyphens, illegal filename characters, control chars, trailing dots, and cap at 60 chars."""
    cleaned = re.sub(r'[\x00-\x1f\x7f/\\:*?"<>|\-]', " ", str(text))
    cleaned = " ".join(cleaned.split()).rstrip(".")
    return cleaned[:60].rstrip(". ")


def clean_filename_stem(name):
    return clean_label(name.replace("_", " ").replace("-", " "))


def apply_parameters(values, dictionary):
    """Apply plain values from a legacy JSON dict using BankLoader.cpp rules."""
    if not isinstance(dictionary, dict):
        return False
    valid = False
    for pid, lo, hi, _, choices in PARAM_SPECS:
        if pid not in dictionary:
            continue
        raw = dictionary[pid]
        if isinstance(raw, bool):
            plain = float(int(raw))
        elif isinstance(raw, (int, float)) and math.isfinite(raw):
            plain = float(raw)
        else:
            continue
        clamped = min(max(plain, lo), hi)
        if choices is not None:
            clamped = float(int(math.floor(clamped + 0.5)))
        values[pid] = clamped
        valid = True
    return valid


def format_preset_values(values):
    """Convert plain numeric dict to SDK presets.json values (choice labels + clean numbers)."""
    out = {}
    for pid, _, _, _, choices in PARAM_SPECS:
        v = float(values[pid])
        if choices is not None:
            idx = max(0, min(len(choices) - 1, int(math.floor(v + 0.5))))
            out[pid] = choices[idx]
        elif v.is_integer():
            out[pid] = int(v)
        else:
            out[pid] = round(v, 6)
    return out


def _pick_flag(item):
    val = item.get("pick")
    if isinstance(val, bool):
        return 1 if val else 0
    return -1


def _add_legacy_preset(presets, item, base, has_base, fallback_name, category):
    if not isinstance(item, dict):
        return
    params = item.get("params")
    if params is not None and not isinstance(params, dict):
        return
    values = dict(base)
    if not apply_parameters(values, params) and not has_base:
        return
    group = item.get("category")
    if not isinstance(group, str) or not group:
        group = category
    if group in ("Playful", "playful"):
        group = "Misc"
    name = item.get("name")
    if not isinstance(name, str) or not name:
        name = fallback_name
    presets.append({"name": name, "category": group, "values": values})


def load_legacy_file(path, category="User"):
    """Load one legacy JSON bank or single-preset file using exact BankLoader.cpp rules."""
    presets = []
    if not path.is_file() or path.stat().st_size <= 0 or path.stat().st_size > MAX_BANK_BYTES:
        return presets
    try:
        root = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, ValueError):
        return presets
    if not isinstance(root, dict):
        return presets

    items = root.get("presets")
    candidates = items is None
    if candidates:
        items = root.get("candidates")

    base = default_values()
    if items is None:
        _add_legacy_preset(presets, root, base, False, clean_filename_stem(path.stem), category)
        return presets
    if not isinstance(items, list):
        return presets

    has_base = apply_parameters(base, root.get("base"))
    any_picked = candidates and any(_pick_flag(item) == 1 for item in items if isinstance(item, dict))
    for item in items:
        if not isinstance(item, dict):
            continue
        selected = _pick_flag(item)
        if (any_picked and selected != 1) or (not candidates and selected == 0):
            continue
        _add_legacy_preset(presets, item, base, has_base, "Preset", category)
    return presets


def scan_legacy_directory(root_dir, depth=0, category="User"):
    """Recursively scan a legacy bank directory matching BankLoader.cpp ordering and category rules."""
    presets = []
    if depth > 8 or not root_dir.is_dir():
        return presets
    entries = sorted(p.name for p in root_dir.iterdir() if not p.name.startswith("."))
    for name in entries:
        child = root_dir / name
        if child.is_symlink():
            continue
        if child.is_dir():
            next_cat = clean_filename_stem(name) if depth == 0 else category
            presets.extend(scan_legacy_directory(child, depth + 1, next_cat))
        elif child.suffix.lower() == ".json":
            presets.extend(load_legacy_file(child, category))
    if depth == 0:
        presets.sort(key=lambda p: p["category"])
    return presets


def dump_factory_from_header():
    """Compile a small helper against dsp/Presets.h to extract the 20 factory presets verbatim."""
    cxx = shutil.which("clang++") or shutil.which("c++") or shutil.which("g++")
    if not cxx:
        raise RuntimeError("No C++ compiler found to dump dsp/Presets.h")
    code = r"""
#include "Presets.h"
#include <cstdio>
int main() {
    std::puts("[");
    const std::size_t n = std::size(resonator::instrumentPresets);
    for (std::size_t i = 0; i < n; ++i) {
        const auto& p = resonator::instrumentPresets[i];
        std::printf("  {\"name\": \"%s\", \"values\": {", p.name);
        for (std::size_t k = 0; k < resonator::ParameterCount; ++k) {
            std::printf("%s\"%s\": %.9g", k ? ", " : "", resonator::parameterInfo[k].id, p.values[k]);
        }
        std::printf("}}%s\n", i + 1 < n ? "," : "");
    }
    std::puts("]");
}
"""
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "dump_factory.cpp"
        exe = Path(tmp) / "dump_factory"
        src.write_text(code, encoding="utf-8")
        subprocess.run([cxx, "-std=c++17", "-I", str(ROOT / "dsp"), str(src), "-o", str(exe)], check=True)
        out = subprocess.check_output([str(exe)], text=True)
    return json.loads(out)


def check_unique_entries(entries):
    seen = {}
    for entry in entries:
        key = (entry.get("group", "").lower(), entry.get("folder", "").lower(), entry["name"].lower())
        if key in seen:
            raise ValueError(f"Duplicate preset name in bank: {entry.get('folder', '')}/{entry['name']}")
        seen[key] = True


def write_factory_presets_json(project=PROJECT):
    sounds = dump_factory_from_header()
    entries = []
    for index, sound in enumerate(sounds):
        name = clean_label(sound["name"])
        if not name:
            raise ValueError(f"Empty factory preset name at index {index}")
        entry = {
            "name": name,
            "folder": "Factory",
            "values": format_preset_values(sound["values"]),
        }
        if index == 0:
            entry["number"] = 1
        entries.append(entry)
    check_unique_entries(entries)
    out = project / "presets" / "presets.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps({"presets": entries}, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {len(entries)} Factory presets to {out.relative_to(ROOT)}", flush=True)
    return out


def _sdk_presets(sdk_dir):
    tools_dir = str(Path(sdk_dir).resolve() / "tools")
    if tools_dir not in sys.path:
        sys.path.insert(0, tools_dir)
    import presets as sdk
    return sdk


def previous_exports(output, folder, manifest, sdk):
    exports = set()
    if not output.is_dir():
        return exports
    for path in output.glob("*.xpl"):
        parts = sdk.parse_preset_filename(path.stem)
        if path.is_symlink() or not path.is_file():
            continue
        if parts["group"] != folder and parts["folder"] != folder:
            continue
        try:
            plugin = sdk.read_xpl(path)["plugin"]
        except (sdk.PresetError, ValueError):
            continue
        if (plugin.get("sdkPresets") == sdk.SDK_STAMP_VERSION
                and plugin.get("file") == sdk.plugin_identifier(manifest)
                and plugin.get("uid") == f"{sdk.plugin_uid(manifest):x}"
                and plugin.get("manufacturer") == manifest["manufacturer"]):
            exports.add(path.name)
    return exports


def factory_count(project=PROJECT):
    return len(json.loads((project / "presets/presets.json").read_text(encoding="utf-8"))["presets"])


def convert(source_path, output_root=ROOT / "dist", sdk_dir=None, folder_name=None,
            first_number=None, project=PROJECT, *, banks_root=False):
    """Export a legacy pack, or export each pack from a banks root."""
    source_path = Path(source_path)
    if source_path.is_dir() and (banks_root or source_path.name.casefold() in {"resonator banks", "banks"}):
        if folder_name is not None:
            raise ValueError("--folder applies to a single pack")
        packs = []
        for child in sorted(source_path.iterdir()):
            if child.name.startswith(".") or child.is_symlink():
                continue
            if child.is_dir():
                presets = scan_legacy_directory(child)
            elif child.suffix.lower() == ".json":
                presets = load_legacy_file(child)
            else:
                continue
            if presets:
                packs.append((clean_filename_stem(child.name if child.is_dir() else child.stem), presets))
        if not packs:
            raise ValueError(f"No valid Resonator presets found in {source_path}")
        names = [name.casefold() for name, _ in packs]
        if len(set(names)) != len(names):
            raise ValueError(f"Duplicate pack names after filename cleanup in {source_path}")
        sdk = _sdk_presets(sdk_dir or os.environ["MPC_SDK"])
        next_number = factory_count(project) + 1 if first_number is None else int(first_number)
        outputs = []
        for name, presets in packs:
            outputs.append(export_pack(presets, name, output_root, next_number, project, sdk))
            next_number += len(presets)
        return outputs

    sdk = _sdk_presets(sdk_dir or os.environ["MPC_SDK"])
    if source_path.is_dir():
        raw_presets = scan_legacy_directory(source_path)
        default_folder = clean_filename_stem(source_path.name)
    else:
        raw_presets = load_legacy_file(source_path)
        default_folder = clean_filename_stem(source_path.stem)

    if not raw_presets:
        raise ValueError(f"No valid Resonator presets found in {source_path}")
    return export_pack(raw_presets, folder_name or default_folder, output_root, first_number, project, sdk)


def _close(got, expected):
    got, expected = float(got), float(expected)
    return abs(got - expected) <= 1e-3 * max(1.0, abs(got), abs(expected))


def export_pack(raw_presets, folder_name, output_root, first_number, project, sdk, flat=False):
    folder = clean_label(folder_name)
    if not folder or folder.lower() == "factory":
        raise ValueError("Use a pack name other than 'Factory' containing valid filename characters")
    entries = []
    for item in raw_presets:
        name = clean_label(item["name"])
        if not name:
            name = "Preset"
        entry = {"name": name, "folder": folder, "values": format_preset_values(item["values"])}
        entries.append(entry)

    check_unique_entries(entries)

    # MPC's scrollable preset list stops at a gap in the numbers. Number on
    # straight after Factory (001-020 -> 021+) with no gap.
    min_start = factory_count(project) + 1
    start = min_start if first_number is None else int(first_number)
    if start < min_start or start + len(entries) - 1 > 99999:
        raise ValueError(f"start must be at least {min_start} and leave room for the whole bank")
    entries[0]["number"] = start

    output = Path(output_root) if flat else Path(output_root) / folder
    if output.is_symlink() or (flat and output.exists()):
        raise ValueError(f"choose a new export directory: {output}" if flat else
                         f"Output must be a directory, not a symlink: {output}")
    output.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        stage = Path(tmp)
        (stage / "plugin.json").symlink_to(project / "plugin.json")
        (stage / "build").symlink_to(project / "build")
        (stage / "presets").mkdir()
        (stage / "presets/presets.json").write_text(json.dumps({"presets": entries}, indent=2) + "\n", encoding="utf-8")
        manifest = sdk.load_manifest(str(project))
        desc = sdk.describe(str(project), manifest)
        resolved = sdk.resolve(json.loads((stage / "presets/presets.json").read_text()), desc, sdk.Report())
        sdk.build(str(stage), str(stage))
        if flat:
            ids = [p["id"] for p in desc["params"]]
            for entry in resolved:
                path = stage / "Presets" / (entry["stem"] + ".xpl")
                values, _ = sdk.parse_chunk(sdk.fxb_unwrap(sdk.read_xpl(path)["state"])[3])
                if list(values) != ids:
                    raise ValueError(f"{path.name} does not store Resonator's parameter list")
                for pid, exp in zip(ids, entry["values"]):
                    if not _close(values[pid], exp):
                        raise ValueError(f"{path.name} {pid}: file has {values[pid]}, loader has {exp}")
        files = {preset.name: preset for preset in (stage / "Presets").glob("*.xpl")}
        old = previous_exports(output, folder, sdk.load_manifest(str(project)), sdk)
        for name in files.keys() - old:
            dest = output / name
            if dest.exists() or dest.is_symlink():
                raise FileExistsError(f"Export would overwrite existing file: {dest}")
        output.mkdir(exist_ok=True)
        for name, preset in files.items():
            preset.replace(output / name)
        for name in old - files.keys():
            (output / name).unlink(missing_ok=True)
    print(f"Converted {len(entries)} presets into {output}", flush=True)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("factory", help="Generate plugin/Resonator/presets/presets.json from dsp/Presets.h")
    conv = sub.add_parser("convert", help="Convert a legacy JSON bank file or directory to .xpl files")
    conv.add_argument("source", type=Path)
    conv.add_argument("--out", type=Path, default=ROOT / "dist")
    conv.add_argument("--banks-root", action="store_true", help="treat a custom directory as a banks root")
    conv.add_argument("--folder", type=str, default=None)
    conv.add_argument("--start", "--first-number", dest="first_number", type=int, default=None,
                      help="first preset number (default: 21, right after Factory; pass when stacking packs)")
    conv.add_argument("--sdk", type=Path, default=None)
    args = parser.parse_args()
    if args.command == "factory":
        write_factory_presets_json()
    else:
        convert(args.source, output_root=args.out, sdk_dir=args.sdk,
                folder_name=args.folder, first_number=args.first_number, banks_root=args.banks_root)


if __name__ == "__main__":
    main()
