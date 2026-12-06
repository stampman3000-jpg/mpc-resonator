#!/usr/bin/env python3
"""Validate the two local builds and zip the instrument and insert per architecture."""

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from xml.etree import ElementTree as ET
from zipfile import ZIP_DEFLATED, ZipFile


ROOT = Path(__file__).resolve().parents[1]
ARCHES = {"armv7": ("file32", "pluginList-arm"), "aarch64": ("file64", "pluginList-arm-64bit")}
PLUGINS = {"Resonator": "instrument", "ResonatorFX": "insert"}


def stage(sdk, directory, plugin, dump, skin_dir):
    manifest_source = ROOT / f"plugin/{plugin}/plugin.json"
    config = json.loads(manifest_source.read_text())
    folder = directory / f"{config['manufacturer']} - VST - {config['name']}"
    (folder / "VST").mkdir(parents=True)
    shutil.copy2(manifest_source, folder / "plugin.json")
    for arch, (key, _) in ARCHES.items():
        filename = Path(config[key])
        shutil.copy2(ROOT / "build" / arch / filename.name, folder / filename)
    shutil.copytree(skin_dir / plugin, folder / "Plugin Skins")
    for name in ("LICENSE", "NOTICE.md"):
        shutil.copy2(ROOT / name, folder / name)
    (folder / "licenses").mkdir()
    shutil.copy2(sdk / "LICENSE", folder / "licenses" / "Akai-MIT.txt")

    version = ET.Element("plugincontent", version="1.0")
    ET.SubElement(version, "version").text = config["version"] + ".0"
    ET.SubElement(version, "uiversion").text = "0.1.0.0"
    ET.indent(version, space="    ")
    ET.ElementTree(version).write(folder / "version.xml", encoding="utf-8", xml_declaration=True)
    params_path = ROOT / f"build/native/{dump}.json"
    subprocess.run([sys.executable, str(sdk / "tools/validate.py"), str(folder),
                    "--params", str(params_path), "--strict"], check=True)
    return folder, config


def registration(root, folder, config, binary):
    uid = int.from_bytes(config["uid"].encode("ascii"), "big")
    ET.SubElement(root, "PLUGIN", {
        "name": config["name"], "descriptiveName": config["name"], "format": "VST",
        "category": config["category"], "manufacturer": config["manufacturer"],
        "version": config["version"], "file": f"DRIVE_ROOT/VST2 Plugins/{folder.name}/{binary}",
        "uid": f"{uid:x}", "isInstrument": "1" if config["kind"] == "instrument" else "0",
        "fileTime": "0", "infoUpdateTime": "0", "numInputs": str(config["numInputs"]),
        "numOutputs": str(config["numOutputs"]), "isShell": "0",
    })


def package(folders, arch, destination, skin):
    key, list_name = ARCHES[arch]
    plugin_list = ET.Element(list_name)
    first_plugin = folders[0][1]
    version = first_plugin["version"]
    kind = {"instrument": "-instrument", "effect": "-fx"}[first_plugin["kind"]] if len(folders) == 1 else ""
    variant = "" if skin == "graphite" else "-" + skin
    zip_path = destination / f"resonator{kind}-{version}{variant}-candidate-mpc-{arch}.zip"
    with ZipFile(zip_path, "w", ZIP_DEFLATED, compresslevel=9) as archive:
        for folder, config in folders:
            binary = config[key]
            for source in sorted(folder.rglob("*")):
                if not source.is_file():
                    continue
                relative = source.relative_to(folder)
                if relative == Path("plugin.json") or (source.suffix == ".so" and relative.as_posix() != binary):
                    continue
                archive.write(source, (Path(folder.name) / relative).as_posix())
            # The firmware selects the file32/file64 key for its own architecture.
            manifest = {k: v for k, v in config.items() if k == key or k not in {"file32", "file64"}}
            archive.writestr(f"{folder.name}/plugin.json", json.dumps(manifest, indent=2) + "\n")
            registration(plugin_list, folder, config, binary)

        ET.indent(plugin_list, space="    ")
        archive.writestr(f"{list_name}.xml", ET.tostring(plugin_list, encoding="utf-8", xml_declaration=True))
        folder_list = "\n".join(f"  {folder.name}" for folder, _ in folders)
        usage = {
            "instrument": "Open Resonator as an instrument.",
            "effect": "Add Resonator FX to an insert slot. It uses Root Note when the host supplies no MIDI.",
        }
        plugin_usage = "\n".join(usage[config["kind"]] for _, config in folders)
        archive.writestr("INSTALL.txt", f"""{first_plugin['name']} {version} local candidate ({arch})

Copy each folder listed below into VST2 Plugins on your drive.
{folder_list}

MPC OS 3.10.1 or later uses Preferences > Enhancements (Beta) > Enable
Enhancements and External Plugin Support.
{plugin_usage}

For manual registration, use {list_name}.xml for the
{list_name} section of MPC.settings. Replace DRIVE_ROOT with the
actual absolute drive path. Preserve existing entries and settings.
""")

    with ZipFile(zip_path) as archive:
        corrupt = archive.testzip()
        if corrupt:
            raise RuntimeError(f"Invalid ZIP member {corrupt}")
        for folder, config in folders:
            manifest = json.loads(archive.read(f"{folder.name}/plugin.json"))
            if manifest[key] != config[key] or f"{folder.name}/{manifest[key]}" not in archive.namelist():
                raise RuntimeError(f"Missing {arch} binary for {folder.name}")
        if len([name for name in archive.namelist() if name.endswith(".so")]) != len(folders):
            raise RuntimeError(f"Wrong binary count for {arch}")
    print(zip_path.relative_to(ROOT), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("--skin", choices=("graphite", "toybox", "painted-lid"), default="graphite")
    parser.add_argument("--split", action="store_true", help="write separate instrument and FX ZIPs")
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    skin_dir = ROOT / "build" / ("skins" if args.skin == "graphite" else f"skins-{args.skin}")
    out = ROOT / "dist"
    out.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="candidate-", dir=ROOT / "build") as temporary:
        folders = [stage(sdk, Path(temporary), plugin, dump, skin_dir) for plugin, dump in PLUGINS.items()]
        bundles = [[folder] for folder in folders] if args.split else [folders]
        for arch in ARCHES:
            for bundle in bundles:
                package(bundle, arch, out, args.skin)


if __name__ == "__main__":
    main()
