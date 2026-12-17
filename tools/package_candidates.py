#!/usr/bin/env python3
"""Validate Resonator and package separate Gen1 (file32) and Gen2 (file64) hardware archives."""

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

from catalog_desktop import include_desktop

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "plugin/Resonator"
FX_PROJECT = ROOT / "plugin/ResonatorFX"
ARCHES = {"armv7": ("file32", "pluginList-arm"), "aarch64": ("file64", "pluginList-arm-64bit")}
DESKTOP_KEYS = {"macOS-arm64", "macOS-intel64", "windows-intel64", "windows-arm64"}
TILE = "Plugin Skins/browser_images/soundsmode.png"
ICON = "Plugin Skins/browser_images/trackedit.png"
SOURCE_REPO = "stampman3000-jpg/mpc-resonator"
FACTORY_COUNT = 20


def check_png_size(path, expected_size):
    with path.open("rb") as fh:
        header = fh.read(24)
    if (len(header) != 24 or header[:16] != b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR"
            or struct.unpack(">II", header[16:]) != expected_size):
        raise ValueError(f"Expected a {expected_size[0]} x {expected_size[1]} PNG at {path}")


def copy_licenses(sdk, folder):
    for name in ("LICENSE", "NOTICE.md"):
        shutil.copy2(ROOT / name, folder / name)
    (folder / "licenses").mkdir()
    shutil.copy2(sdk / "LICENSE", folder / "licenses" / "Akai-MIT.txt")


def stage_fx(sdk, directory):
    config = json.loads((FX_PROJECT / "plugin.json").read_text())
    if config["uid"] != "RsnF" or not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", config["version"]):
        raise ValueError("Expected a numeric X.Y.Z version and the original RsnF UID")
    name = f"{config['manufacturer']} - VST - {config['name']}"
    folder = directory / name
    shutil.copytree(FX_PROJECT / "build" / name, folder, ignore=shutil.ignore_patterns(".DS_Store"))
    copy_licenses(sdk, folder)
    check_png_size(folder / TILE, (270, 110))
    check_png_size(folder / ICON, (64, 64))
    result = subprocess.run([sys.executable, str(sdk / "tools/validate.py"), str(folder),
                             "--params", str(FX_PROJECT / "build/params.json")],
                            check=True, text=True, stdout=subprocess.PIPE)
    print(result.stdout, end="", flush=True)
    # The insert keeps its December control sizes and carries art for catalogue packaging.
    allowed = ("WARN   TUI.json: 16 labels with text smaller than 22 px (19)",
               "WARN   Plugin Skins/browser_images: the MPC shows these images for instruments only")
    if any(line.startswith("WARN") and not line.startswith(allowed) for line in result.stdout.splitlines()):
        raise ValueError("Resonator FX SDK validation reported unexpected warnings")
    return folder, config


def stage(sdk, directory, skin_dir):
    manifest_source = PROJECT / "plugin.json"
    config = json.loads(manifest_source.read_text())
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", config["version"]) or config["uid"] != "Rsn1":
        raise ValueError("Expected a numeric X.Y.Z version and the original Rsn1 UID")
    bundle_name = f"{config['manufacturer']} - VST - {config['name']}"
    sdk_bundle = PROJECT / "build" / bundle_name
    folder = directory / bundle_name
    (folder / "VST").mkdir(parents=True)
    shutil.copy2(manifest_source, folder / "plugin.json")
    for arch, (key, _) in ARCHES.items():
        filename = Path(config[key])
        sdk_bin = sdk_bundle / filename
        docker_bin = ROOT / "build" / arch / filename.name
        shutil.copy2(sdk_bin if sdk_bin.is_file() else docker_bin, folder / filename)

    skin_source = sdk_bundle / "Plugin Skins" if (sdk_bundle / "Plugin Skins").is_dir() else (skin_dir / "Resonator")
    shutil.copytree(skin_source, folder / "Plugin Skins",
                    ignore=shutil.ignore_patterns(".DS_Store"))
    check_png_size(folder / TILE, (270, 110))
    check_png_size(folder / ICON, (64, 64))
    for source in (folder / "Plugin Skins").rglob("*"):
        if source.is_file() and source.suffix not in {".png", ".json"}:
            raise ValueError(f"Unexpected skin file {source.relative_to(folder)}")

    presets_source = sdk_bundle / "Presets"
    if not presets_source.is_dir():
        raise ValueError(f"Missing Factory Presets folder at {presets_source}")
    shutil.copytree(presets_source, folder / "Presets", ignore=shutil.ignore_patterns(".DS_Store"))
    xpls = sorted((folder / "Presets").glob("*.xpl"))
    if len(xpls) != FACTORY_COUNT or any("-Factory-" not in p.name for p in xpls):
        raise ValueError(f"Expected {FACTORY_COUNT} Factory XPL presets in {folder / 'Presets'}")

    copy_licenses(sdk, folder)

    version = ET.Element("plugincontent", version="1.0")
    ET.SubElement(version, "version").text = config["version"] + ".0"
    ET.SubElement(version, "uiversion").text = "0.1.0.0"
    ET.indent(version, space="    ")
    ET.ElementTree(version).write(folder / "version.xml", encoding="utf-8", xml_declaration=True)
    params_path = PROJECT / "build/params.json"
    if not params_path.is_file():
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


def hardware_manifest(config, keep_key):
    drop = ({"file32", "file64"} - {keep_key}) | DESKTOP_KEYS
    return {k: v for k, v in config.items() if k not in drop}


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
        manifest = hardware_manifest(config, key)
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
        if f"{folder.name}/{TILE}" not in archive.namelist() or f"{folder.name}/{ICON}" not in archive.namelist():
            raise RuntimeError(f"Missing browser images in {zip_path.name}")
    print(zip_path.relative_to(ROOT), flush=True)


def catalogue_archives(folder, config, open_mpc, include_mac, plugin_id):
    tools = open_mpc / "tools"
    version = config["version"]
    slug = re.sub(r"[^A-Za-z0-9]+", "-", config["name"]).strip("-")
    stem = f"{slug}-{version}"
    release = folder.parent / "catalogue"
    subprocess.run([sys.executable, "-B", str(tools / "sdk_release.py"), str(folder),
                    "--version", version, "--id", plugin_id, "--repo", SOURCE_REPO,
                    "--license", "MIT", "-o", str(release)], check=True)
    archives = {arch: release / f"{stem}-mpc-{arch}.zip" for arch in ARCHES}
    if include_mac:
        sdk_bundle = PROJECT / "build" / folder.name
        built = json.loads((sdk_bundle / "plugin.json").read_text())
        if any(built[field] != config[field] for field in ("name", "manufacturer", "uid", "version")):
            raise ValueError("built plugin.json differs from source")
        for archive in archives.values():
            include_desktop(archive, sdk_bundle, built)
    for archive in archives.values():
        subprocess.run([sys.executable, "-B", str(tools / "catalog_check.py"), str(archive),
                        "--catalog", "--require-portable", "--expect-id", plugin_id,
                        "--expect-repo", SOURCE_REPO], check=True)
    return archives


def package_deploy(folder, config, archives, factory_count):
    """Write the plugin payload at the ZIP root for folder-only installs."""
    deploy = folder.parent / "deploy"
    deploy.mkdir()
    paths = []
    for arch, (key, _) in ARCHES.items():
        source_zip = archives[arch]
        stem = source_zip.name.removesuffix(f"-mpc-{arch}.zip")
        generation = "Gen1" if key == "file32" else "Gen2"
        filename = f"{stem}-{generation}.zip"
        other_key = "file64" if key == "file32" else "file32"
        manifest = hardware_manifest(config, key)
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
            if any(path.suffix.lower() == ".sh" or path.name == ".DS_Store" or
                   "banks" in (part.lower() for part in path.parts) for path in files):
                raise ValueError(f"Unexpected installer or bank file in {filename}")
            xpls = [path for path in files if path.suffix.lower() == ".xpl"]
            if len(xpls) != factory_count or any("-Factory-" not in p.name for p in xpls):
                raise ValueError(f"Expected exactly {factory_count} Factory XPLs in {filename}")
            if [path.as_posix() for path in files if path.suffix == ".so"] != [f"{folder.name}/{config[key]}"]:
                raise ValueError(f"Wrong binary in {filename}")
            if f"{folder.name}/{TILE}" not in archive.namelist() or f"{folder.name}/{ICON}" not in archive.namelist():
                raise ValueError(f"Missing browser images in {filename}")

        paths.append(deploy / filename)

    return paths


def move_archives(archives, destination):
    for path in archives:
        target = destination / path.name
        path.replace(target)
        print(target.relative_to(ROOT), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("--skin", choices=("graphite", "toybox", "painted-lid"), default="painted-lid")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--deploy", action="store_true", help="write validated folder-only MPC test ZIPs")
    mode.add_argument("--release", action="store_true", help="write validated Open MPC installer ZIPs")
    parser.add_argument("--open-mpc", type=Path, default=ROOT.parent / "open-mpc")
    parser.add_argument("--fx", action="store_true", help="package the SDK Resonator FX insert")
    args = parser.parse_args()
    if args.fx and not (args.release or args.deploy):
        parser.error("--fx requires --release or --deploy")
    sdk = args.sdk.resolve()
    skin_dir = ROOT / "build" / ("skins" if args.skin == "graphite" else f"skins-{args.skin}")
    out = ROOT / "dist"
    out.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="candidate-", dir=ROOT / "build") as temporary:
        folder, config = stage_fx(sdk, Path(temporary)) if args.fx else stage(sdk, Path(temporary), skin_dir)
        if args.deploy or args.release:
            archives = catalogue_archives(folder, config, args.open_mpc.resolve(),
                                          include_mac=args.release and not args.fx,
                                          plugin_id="resonator-fx" if args.fx else "resonator")
            deploy = package_deploy(folder, config, archives, 0 if args.fx else FACTORY_COUNT) if args.deploy else ()
            move_archives(deploy if args.deploy else archives.values(), out)
        else:
            for arch in ARCHES:
                package(folder, config, arch, out, args.skin)


if __name__ == "__main__":
    main()
