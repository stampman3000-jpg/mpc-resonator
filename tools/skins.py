#!/usr/bin/env python3
"""Draw A/B/C previews and bind the B panel to both MPC plugin binaries."""

import argparse
import json
from pathlib import Path
import sys

from PIL import Image

from artwork import DIAL, GRAPH, PALETTES, ROOT, artwork_b, body_graph, draw_preview, encoder, row_layout


PLAY = (
    ("Body", "Decay", "Damping", "Material"),
    ("Exciter", "Hardness", "Stiffness", "Position"),
    ("FM Target", "FM Ratio", "FM Amount", "Inharm"),
    ("Size", "Spread", "Tone", "Level"),
)
TRIM = (
    ("Head", "Hardness", "Stiffness", "Vel to Hard"),
    ("Material", "Decay", "Tone", "Drive"),
)
INSERT = (
    ("Body", "Decay", "Damping", "Mix"),
    ("Material", "Inharm", "Position", "Size"),
    ("FX Tuning", "Root Note", "FM Ratio", "FM Amount"),
    ("Spread", "Tone", "Drive", "Level"),
)
PLAY_GROUPS = ("BODY", "EXCITER", "FM", "TUNE  /  OUT")
TRIM_GROUPS = ("RESPONSE", "COLOUR")
INSERT_GROUPS = ("RESONATOR", "MATERIAL", "TUNING  /  FM", "OUTPUT")
DIAL_FRAMES = 81


def argb(colour):
    return "ff" + colour.lstrip("#")


def image_strip(frames, path):
    first = frames[0]
    strip = Image.new("RGBA", (first.width, first.height * len(frames)))
    for index, frame in enumerate(frames):
        strip.paste(frame, (0, index * first.height))
    strip.save(path, optimize=True)


def bounds(x, y, w, h):
    return f"{x} {y} {w} {h}"


def handle(parameter):
    return f"Parameter {parameter['index']}"


def component(ui, name, overlay, width, height):
    accent, ink, dim = map(argb, PALETTES["B"])
    piece = ui.obj(("version", 1), ("handleName", "Data"))
    children = [
        ui.entry("focus", "Focus", ui.focus_data(accent), bounds(0, 0, width, height), "No", "Show", "WhenFocussed"),
        ui.entry("encoder", "Knob", ui.knob_filmstrip_data("encoder.png", DIAL_FRAMES),
                 bounds(0, 4, DIAL, DIAL), "No", "Show", "Always"),
        ui.entry("label", "Label", ui.label_data("Text", dim, 18, "left verticallyCentred", name.upper()),
                 bounds(85, 10, width - 85, 26), "No", "Show", "Always"),
        ui.entry("value", "Label", ui.label_data("Value", accent if overlay == "menu overlay" else ink,
                                                27, "left verticallyCentred"),
                 bounds(85, 34, width - 85, 36), "No", "Show", "Always"),
    ]
    definition = ui.component_definition(ui.control_actions(overlay), children, "00000000")
    return piece, definition


def qlinks(ui, tabs, parameters, quick, variant):
    empty = {f"Q-Link {i}": -1 for i in range(1, 17)}
    maps = []
    for index, (_, rows, _) in enumerate(tabs, start=1):
        mapping = empty.copy()
        for row, names in enumerate(rows):
            for column, name in enumerate(names):
                mapping[f"Q-Link {ui.slot_qlink(row, column)}"] = parameters[name]["index"]
        maps.append({"Tab": index, "SubTab": 1, "Bank Direction": "RowTopDown", "Q-Links": mapping})

    play = [name for row in tabs[0][1] for name in row]
    priority = quick if variant else quick[:4]
    program = (list(priority) + [name for name in play if name not in priority])[:16]
    return {
        "version": 4,
        "info": {"version": 1, "type": "CompleteDescription"},
        "Screen Mode Q-Links": {"version": 4, "map": maps},
        "Program Mode Q-Links": {f"Q-Link {i}": parameters[name]["index"]
                                 for i, name in enumerate(program, start=1)},
    }


def skin(ui, directory, title, tabs, parameters, quick, face_strip, body_strip):
    directory.mkdir(parents=True, exist_ok=True)
    (directory / "encoder.png").write_bytes(face_strip)
    (directory / "body-modes.png").write_bytes(body_strip)
    obj = ui.obj
    definitions = {
        "knob overlay": ui.overlay_component("KnobOverlay", ui.knob_overlay_data(), "00000000"),
        "size overlay": ui.overlay_component("KnobOverlay", ui.knob_overlay_data(True), "00000000"),
        "menu overlay": ui.overlay_component("MenuOverlay", ui.menu_overlay_data(), "00000000"),
    }
    body = parameters["Body"]
    graphic = obj(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"),
                  ("image", "body-modes.png"), ("numFrames", len(body["choices"])), ("handleName", "Data"))
    rendered_tabs = []
    for index, (name, rows, groups) in enumerate(tabs):
        background = name.lower() + ".png"
        artwork_b(title, groups).result().save(directory / background, optimize=True)
        entries = [ui.entry("body diagram", "Image", graphic, bounds(*GRAPH), "No", "Show", "Always",
                            remap=[("Data", handle(body))])]
        for control, x, y, w, h in row_layout("B", rows):
            parameter = parameters[control]
            overlay = "menu overlay" if parameter["choices"] else "size overlay" if control == "Size" else "knob overlay"
            marker, definition = component(ui, control, overlay, w, h)
            key = f"control {parameter['index']}"
            definitions.setdefault(key, definition)
            entries.append(ui.entry(control, key, marker, bounds(x, y, w, h), "Yes", "Hide", "Always",
                                    remap=[("Data", handle(parameter))]))
        rects = [bounds(361, 115 + row * 120, 864, 93) for row in range(len(rows))]
        deck = ui.component_definition([], entries, "ff0c1013", bg_image=background)
        rendered_tabs.append(obj(("version", 1), ("tabName", name), ("fnKeyIndex", index), ("fnKeySubIndex", 0),
                                 ("componentDefinition", deck), ("qlinkBoundsData", rects)))

    local = [obj(("key", key), ("value", component)) for key, component in definitions.items()]
    replacements = [obj(("key", handle(p)), ("value", p["choices"])) for p in parameters.values() if p["choices"]]
    info = obj(("version", 1), ("type", "CompleteDescription"))
    components = obj(("version", 2), ("importFiles", []), ("localComponentDefinitions", local))
    page = obj(("version", 1), ("componentDefinitions", components), ("replacementStrings", replacements),
               ("info", info), ("tabs", rendered_tabs))
    (directory / "TUI.json").write_text(ui.dump_json(obj(("pageData", page))) + "\n")
    for suffix in ("", " - 8by1"):
        data = qlinks(ui, tabs, parameters, quick, bool(suffix))
        (directory / f"Q-Links{suffix}.json").write_text(json.dumps(data, indent=2) + "\n")


def read_params(path):
    params = json.loads(path.read_text())["params"]
    return {param["name"]: param for param in params}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--instrument", type=Path, required=True)
    parser.add_argument("--insert", type=Path, required=True)
    args = parser.parse_args()
    sys.path.insert(0, str(args.sdk.resolve() / "tools"))
    import gen_ui as ui

    instrument = read_params(args.instrument)
    insert = read_params(args.insert)
    for draft in "ABC":
        draw_preview(ROOT / f"docs/ui-drafts/{draft}/preview.png", draft, PLAY, PLAY_GROUPS, instrument)
    assets = ROOT / "build/skins"
    assets.mkdir(parents=True, exist_ok=True)
    image_strip([encoder("B", i / (DIAL_FRAMES - 1)) for i in range(DIAL_FRAMES)], assets / "encoder.png")
    image_strip([body_graph(body) for body in instrument["Body"]["choices"]], assets / "body-modes.png")
    face_strip = (assets / "encoder.png").read_bytes()
    body_strip = (assets / "body-modes.png").read_bytes()
    skin(ui, assets / "Resonator", "Resonator", (("PLAY", PLAY, PLAY_GROUPS), ("TRIM", TRIM, TRIM_GROUPS)),
         instrument, ("Decay", "Hardness", "Position", "FM Amount", "Body", "Exciter", "Damping", "Tone"),
         face_strip, body_strip)
    fx_head = (("Head", "Body", "Decay", "Root Note"),)
    skin(ui, assets / "ResonatorFX", "Resonator FX", (("INSERT", INSERT, INSERT_GROUPS), ("HEAD", fx_head, ("MEMBRANE",))), insert,
         ("Mix", "Decay", "Position", "FM Amount", "Body", "Damping", "Root Note", "Tone"), face_strip, body_strip)


if __name__ == "__main__":
    main()
