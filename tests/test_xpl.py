#!/usr/bin/env python3
"""Verify Factory XPL files, host_sim renders, legacy 1.1.1 chunks, and offline JSON-to-XPL conversion."""

import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "plugin/Resonator"
SDK = Path(os.environ["MPC_SDK"]).resolve()
sys.path.insert(0, str(SDK / "tools"))
sys.path.insert(0, str(ROOT / "tools"))

import presets
from xpl import convert


def main():
    build_tests = ROOT / "build_tests"
    build_tests.mkdir(exist_ok=True)
    manifest = presets.load_manifest(str(PROJECT))
    desc = presets.describe(str(PROJECT), manifest)
    bundle = PROJECT / "build" / presets.folder_name(manifest)
    paths = sorted((bundle / "Presets").glob("*.xpl"))
    assert len(paths) == 20, f"Expected 20 Factory XPLs, got {len(paths)}"
    assert not desc["programs"], f"Expected no built-in programs, got {desc['programs']}"

    factory_names = [p.name for p in paths]
    assert factory_names[0] == "001-Factory-Glass Bloom.xpl", factory_names[0]
    assert factory_names[-1] == "020-Factory-Tension Cloud.xpl", factory_names[-1]

    legacy = os.getenv("RESONATOR_LEGACY")
    chunks = []
    render_indices = (0, 2, 5, 12)  # Glass Bloom, Steel Pan, Black Sheet, Kick Shell
    for i, path in enumerate(paths):
        xpl = presets.read_xpl(path)
        assert xpl["plugin"]["file"] == "VST:Resonator"
        uid, _, _, chunk = presets.fxb_unwrap(xpl["state"])
        assert uid == desc["vst"]["uniqueID"] and "-Factory-" in path.name
        values, extra = presets.parse_chunk(chunk)
        assert len(values) == 19 and len(extra) == 0
        if legacy:
            cpath = build_tests / f"factory_{i:02d}.chunk"
            cpath.write_bytes(chunk)
            chunks.append(cpath)
        if i not in render_indices:
            continue
        wav = build_tests / (path.stem + ".wav")
        cmd = [str(SDK / ".sdk-tools/host_sim"), desc["_library"], "render", "--seconds", "2", "--out", str(wav)]
        for p in desc["params"]:
            val = values[p["id"]]
            label = p["choices"][round(val)] if p["choices"] else f"{val:.9g}"
            cmd.extend(["--set", f'{p["name"]}={label}'])
        log = subprocess.check_output(cmd, text=True)
        print(f"RENDER {path.name}: {log.splitlines()[0]}")
        peak, rms = map(float, re.search(r"peak ([-.\d]+) dBFS, RMS ([-.\d]+)", log).groups())
        assert -65 < rms <= peak <= 0 and wav.stat().st_size > 100000, log

    if legacy:
        exe = build_tests / "legacy_chunks"
        subprocess.run(["clang++", "-std=c++17", "-I", str(SDK / "framework"),
                        str(ROOT / "tests/legacy_chunks.cpp"), "-ldl", "-o", str(exe)], check=True)
        old_lib = Path(legacy)
        if old_lib.is_dir():
            old_lib = old_lib / "resonator-1.1.1.dylib"
        subprocess.run([str(exe), str(old_lib), desc["_library"], *map(str, chunks)], check=True)

    # Test offline JSON-to-XPL converter against fixtures/banks/ and synthetic packs.
    fixtures = ROOT / "tests/fixtures/banks"
    with tempfile.TemporaryDirectory() as tmp:
        scratch = Path(tmp)
        tree = scratch / "Scrap_Kit"
        (tree / "Soft_Hits").mkdir(parents=True)
        shutil.copyfile(fixtures / "tiny.json", tree / "Tiny.json")
        shutil.copyfile(fixtures / "loose.json", tree / "Soft_Hits/Loose_Name.JSON")
        shutil.copyfile(fixtures / "long-label.json", tree / "Label.json")
        (tree / "broken.json").write_text('{"params":{"level":1.,}}')
        (tree / "other-plugin.json").write_text('{"params":{"unrelated":12}}')
        out_root = scratch / "out"
        out_dir = convert(tree, output_root=out_root, sdk_dir=SDK)
        exported = sorted(p.name for p in out_dir.glob("*.xpl"))
        assert len(exported) == 3, exported
        # Must sort strictly after all 20 Factory XPLs.
        assert sorted(factory_names + exported, key=str.lower) == factory_names + exported
        # Check exact values on Paper Bell (tiny.json: base spread=12, decay=1234, level=35, head=99->Dry(3), drive=-2->0).
        bell_path = next(p for p in out_dir.glob("*.xpl") if "Paper Bell" in p.name)
        assert "-Scrap Kit-Bell-Paper Bell.xpl" in bell_path.name, bell_path.name
        bell_xpl = presets.read_xpl(bell_path)
        assert bell_xpl["plugin"]["file"] == "VST:Resonator"
        _, _, _, chunk = presets.fxb_unwrap(bell_xpl["state"])
        vals, _ = presets.parse_chunk(chunk)
        assert vals["level"] == 35.0
        assert vals["head"] == 3.0
        assert vals["drive"] == 0.0
        assert vals["spread"] == 12.0
        assert abs(vals["decay"] - 1234.0) < 0.01

        # Check Playful -> Misc mapping from long-label.json and pick:false skip.
        misc_paths = [p for p in out_dir.glob("*.xpl") if "-Misc-" in p.name]
        assert len(misc_paths) == 1, exported

        # Check single-preset file Loose_Name.JSON inherited folder category "Soft Hits" and filename stem.
        loose_paths = [p for p in out_dir.glob("*.xpl") if "-Soft Hits-Loose Name.xpl" in p.name]
        assert len(loose_paths) == 1, exported

        # Check re-export replaces older converter exports without clobbering unrelated user files.
        first_export = out_dir / exported[0]
        first_export.rename(out_dir / "001-Scrap Kit-Bell-Old Export.xpl")
        user_file = out_dir / "001-Scrap Kit-User Custom.xpl"
        user_file.write_text("User file")
        convert(tree, output_root=out_root, sdk_dir=SDK)
        after = sorted(p.name for p in out_dir.glob("*.xpl"))
        assert user_file.name in after and "001-Scrap Kit-Bell-Old Export.xpl" not in after
        assert user_file.read_text() == "User file"

        banks = scratch / "Resonator Banks"
        banks.mkdir()
        tree.rename(banks / tree.name)
        (banks / "File Pack.json").write_text('{"name":"Hit","params":{"level":71}}')
        outputs = convert(banks, output_root=scratch / "root-out", sdk_dir=SDK)
        assert {path.name for path in outputs} == {"File Pack", "Scrap Kit"}
        assert (scratch / "root-out/File Pack/100-File Pack-Hit.xpl").is_file()
        assert sorted(p.name for p in (scratch / "root-out/Scrap Kit").glob("*.xpl")) == exported
        print("PASS  Banks root keeps the separate JSON file and folder pack names")
        print("PASS: offline JSON-to-XPL converter matches BankLoader rules, sorts after Factory, and preserves user files")


if __name__ == "__main__":
    main()
