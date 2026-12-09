#!/usr/bin/env python3
"""Validate Resonator and package the instrument for each MPC architecture."""

import argparse
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from textwrap import fill
from xml.etree import ElementTree as ET
from zipfile import ZIP_DEFLATED, ZipFile


ROOT = Path(__file__).resolve().parents[1]
ARCHES = {"armv7": ("file32", "pluginList-arm"), "aarch64": ("file64", "pluginList-arm-64bit")}
TILE = "Plugin Skins/browser_images/soundsmode.png"
SOURCE_REPO = "stampman3000-jpg/mpc-resonator"


def stage(sdk, directory, skin_dir):
    manifest_source = ROOT / "plugin/Resonator/plugin.json"
    config = json.loads(manifest_source.read_text())
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", config["version"]) or config["uid"] != "Rsn1":
        raise ValueError("Expected a numeric X.Y.Z version and the original Rsn1 UID")
    folder = directory / f"{config['manufacturer']} - VST - {config['name']}"
    (folder / "VST").mkdir(parents=True)
    shutil.copy2(manifest_source, folder / "plugin.json")
    for arch, (key, _) in ARCHES.items():
        filename = Path(config[key])
        shutil.copy2(ROOT / "build" / arch / filename.name, folder / filename)
    shutil.copytree(skin_dir / "Resonator", folder / "Plugin Skins",
                    ignore=shutil.ignore_patterns(".DS_Store"))
    with (folder / TILE).open("rb") as tile:
        header = tile.read(24)
    if len(header) != 24 or header[:16] != b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR" or struct.unpack(">II", header[16:]) != (270, 110):
        raise ValueError(f"Expected a 270 × 110 PNG at {TILE}")
    for source in (folder / "Plugin Skins").rglob("*"):
        if source.is_file() and source.suffix not in {".png", ".json"}:
            raise ValueError(f"Unexpected skin file {source.relative_to(folder)}")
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


def catalogue_archives(folder, config, open_mpc):
    tools = open_mpc / "tools"
    version = config["version"]
    stem = f"{config['name']}-{version}"
    release = folder.parent / "catalogue"
    subprocess.run([sys.executable, "-B", str(tools / "sdk_release.py"), str(folder),
                    "--version", version, "--id", "resonator", "--repo", SOURCE_REPO,
                    "--license", "MIT", "-o", str(release)], check=True)
    archives = {arch: release / f"{stem}-mpc-{arch}.zip" for arch in ARCHES}
    for archive in archives.values():
        subprocess.run([sys.executable, "-B", str(tools / "catalog_check.py"), str(archive),
                        "--catalog", "--require-portable", "--expect-id", "resonator",
                        "--expect-repo", SOURCE_REPO], check=True)
    return archives


def package_deploy(folder, config, archives):
    """Write the plugin payload at the ZIP root for folder-only installs."""
    stem = f"{config['name']}-{config['version']}"
    deploy = folder.parent / "deploy"
    deploy.mkdir()
    for arch, (key, _) in ARCHES.items():
        source_zip = archives[arch]
        filename = source_zip.name
        other_key = "file64" if key == "file32" else "file32"
        manifest = {name: value for name, value in config.items() if name != other_key}
        prefix = f"{stem}/portable/{folder.name}/"
        with ZipFile(source_zip) as catalogue, ZipFile(deploy / filename, "w", ZIP_DEFLATED, compresslevel=9) as archive:
            for source in sorted(folder.rglob("*")):
                if not source.is_file():
                    continue
                relative = source.relative_to(folder).as_posix()
                if relative in {"plugin.json", config[other_key]}:
                    continue
                archive.write(source, f"{folder.name}/{relative}")
            archive.writestr(f"{folder.name}/plugin.json", json.dumps(manifest, indent=2) + "\n")
            for name in ("mpc-plugin.json", "plugin-meta.xml"):
                archive.writestr(f"{folder.name}/{name}", catalogue.read(prefix + name))

        with ZipFile(deploy / filename) as archive:
            files = [Path(name) for name in archive.namelist()]
            if archive.testzip() is not None or {path.parts[0] for path in files} != {folder.name}:
                raise ValueError(f"Invalid deploy ZIP {filename}")
            if any(path.suffix.lower() in {".sh", ".xpl"} or path.name == ".DS_Store" or
                   {"banks", "presets"}.intersection(part.lower() for part in path.parts) for path in files):
                raise ValueError(f"Unexpected installer or preset file in {filename}")
            if [path.as_posix() for path in files if path.suffix == ".so"] != [f"{folder.name}/{config[key]}"]:
                raise ValueError(f"Wrong binary in {filename}")
            if f"{folder.name}/{TILE}" not in archive.namelist():
                raise ValueError(f"Missing Sounds-tab tile in {filename}")

    return [deploy / archive.name for archive in archives.values()]


def move_archives(archives, destination):
    for path in archives:
        target = destination / path.name
        path.replace(target)
        print(target.relative_to(ROOT), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("--skin", choices=("graphite", "toybox", "painted-lid"), default="graphite")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--deploy", action="store_true", help="write validated folder-only MPC test ZIPs")
    mode.add_argument("--release", action="store_true", help="write validated Open MPC installer ZIPs")
    parser.add_argument("--open-mpc", type=Path, default=ROOT.parent / "open-mpc")
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    skin_dir = ROOT / "build" / ("skins" if args.skin == "graphite" else f"skins-{args.skin}")
    out = ROOT / "dist"
    out.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="candidate-", dir=ROOT / "build") as temporary:
        folder, config = stage(sdk, Path(temporary), skin_dir)
        if args.deploy or args.release:
            archives = catalogue_archives(folder, config, args.open_mpc.resolve())
            move_archives(package_deploy(folder, config, archives) if args.deploy else archives.values(), out)
        else:
            for arch in ARCHES:
                package(folder, config, arch, out, args.skin)


if __name__ == "__main__":
    main()
