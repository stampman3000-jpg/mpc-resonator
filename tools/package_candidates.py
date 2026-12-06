#!/usr/bin/env python3
"""Validate Resonator and package the instrument for each MPC architecture."""

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from textwrap import fill
from xml.etree import ElementTree as ET
from zipfile import ZIP_DEFLATED, ZipFile


ROOT = Path(__file__).resolve().parents[1]
ARCHES = {"armv7": ("file32", "pluginList-arm"), "aarch64": ("file64", "pluginList-arm-64bit")}


def stage(sdk, directory, skin_dir):
    manifest_source = ROOT / "plugin/Resonator/plugin.json"
    config = json.loads(manifest_source.read_text())
    folder = directory / f"{config['manufacturer']} - VST - {config['name']}"
    (folder / "VST").mkdir(parents=True)
    shutil.copy2(manifest_source, folder / "plugin.json")
    for arch, (key, _) in ARCHES.items():
        filename = Path(config[key])
        shutil.copy2(ROOT / "build" / arch / filename.name, folder / filename)
    shutil.copytree(skin_dir / "Resonator", folder / "Plugin Skins")
    for name in ("LICENSE", "NOTICE.md"):
        shutil.copy2(ROOT / name, folder / name)
    (folder / "licenses").mkdir()
    shutil.copy2(sdk / "LICENSE", folder / "licenses" / "Akai-MIT.txt")

    version = ET.Element("plugincontent", version="1.0")
    ET.SubElement(version, "version").text = config["version"] + ".0"
    ET.SubElement(version, "uiversion").text = "0.1.0.0"
    ET.indent(version, space="    ")
    ET.ElementTree(version).write(folder / "version.xml", encoding="utf-8", xml_declaration=True)
    params_path = ROOT / "build/native/instrument.json"
    subprocess.run([sys.executable, str(sdk / "tools/validate.py"), str(folder),
                    "--params", str(params_path), "--strict"], check=True)
    return folder, config


def registration(root, folder, config, binary):
    uid = int.from_bytes(config["uid"].encode("ascii"), "big")
    ET.SubElement(root, "PLUGIN", {
        "name": config["name"], "descriptiveName": config["name"], "format": "VST",
        "category": config["category"], "manufacturer": config["manufacturer"],
        "version": config["version"], "file": f"DRIVE_ROOT/VST2 Plugins/{folder.name}/{binary}",
        "uid": f"{uid:x}", "isInstrument": "1",
        "fileTime": "0", "infoUpdateTime": "0", "numInputs": str(config["numInputs"]),
        "numOutputs": str(config["numOutputs"]), "isShell": "0",
    })


def package(folder, config, arch, destination, skin):
    key, list_name = ARCHES[arch]
    plugin_list = ET.Element(list_name)
    version = config["version"]
    variant = "" if skin == "graphite" else "-" + skin
    zip_path = destination / f"{config['name']}-{version}{variant}-candidate-mpc-{arch}.zip"
    binary = config[key]
    with ZipFile(zip_path, "w", ZIP_DEFLATED, compresslevel=9) as archive:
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
        archive.writestr("INSTALL.txt", f"""{config['name']} {version} MPC instrument candidate ({arch})

{fill(config['description'], width=76)}

Copy the {folder.name} folder into VST2 Plugins on your drive.

MPC OS 3.10.1 or later uses Preferences > Enhancements (Beta) > Enable
Enhancements and External Plugin Support.
Open Resonator as an instrument.

For manual registration, use {list_name}.xml for the
{list_name} section of MPC.settings. Replace DRIVE_ROOT with the
actual absolute drive path. Preserve existing entries and settings.
""")

    with ZipFile(zip_path) as archive:
        corrupt = archive.testzip()
        if corrupt:
            raise RuntimeError(f"Invalid ZIP member {corrupt}")
        manifest = json.loads(archive.read(f"{folder.name}/plugin.json"))
        if manifest[key] != binary or f"{folder.name}/{binary}" not in archive.namelist():
            raise RuntimeError(f"Missing {arch} binary for {folder.name}")
        if len([name for name in archive.namelist() if name.endswith(".so")]) != 1:
            raise RuntimeError(f"Wrong binary count for {arch}")
    print(zip_path.relative_to(ROOT), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("--skin", choices=("graphite", "toybox", "painted-lid"), default="graphite")
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    skin_dir = ROOT / "build" / ("skins" if args.skin == "graphite" else f"skins-{args.skin}")
    out = ROOT / "dist"
    out.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="candidate-", dir=ROOT / "build") as temporary:
        folder, config = stage(sdk, Path(temporary), skin_dir)
        for arch in ARCHES:
            package(folder, config, arch, out, args.skin)


if __name__ == "__main__":
    main()
