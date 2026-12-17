#!/usr/bin/env python3
"""Render the wooden panel studies and assemble a playable wooden skin."""

import argparse
import json
from pathlib import Path
import sys

from skins import argb, bounds, handle, image_strip, qlinks, read_params
from woodwork import (COLORS, FADERS, FADER_SIZE, KEY_SIZE, KNOB_SIZE, LID_PRINT, ROOT,
                      case, dial, fader, key_tile, lid_heading, paste, tape, tray, write_sounds_tile)


PLAY = (
    ("Body", "Head", "Decay", "Damping"),
    ("Exciter", "Hardness", "Stiffness", "Position"),
    ("FM Target", "FM Ratio", "FM Amount", "Inharm"),
    ("Size", "Spread", "Tone", "Level"),
)
BENCH = (
    ("Body", "Head", "Decay", "Damping"),
    ("Exciter", "Hardness", "Stiffness", "Vel to Hard"),
    ("Material", "Position", "FM Amount", "Inharm"),
    ("Size", "Drive", "Tone", "Level"),
)
INSERT = (
    ("Body", "Head", "Decay", "Damping"),
    ("FX Tuning", "Root Note", "Position", "Size"),
    ("FM Ratio", "FM Amount", "Inharm", "Mix"),
    ("Spread", "Tone", "Drive", "Level"),
)
INSERT_BENCH = (INSERT[0], ("Material", "Root Note", "Position", "Size"), INSERT[2], INSERT[3])
GROUPS = ("SHAPES", "STRIKE", "FM", "OUTPUT")
FRAMES = 49
SKIN_DRAFTS = {"toybox": "D", "painted-lid": "F"}


def keys(draft):
    if draft == "D":
        return [(52 + i % 3 * 137, 171 + i // 3 * 119) for i in range(6)]
    if draft == "E":
        return [(193 + i * 169, 131) for i in range(6)]
    return [(871 + i % 2 * 168, 151 + i // 2 * 134) for i in range(6)]


def body_bounds(draft):
    xs, ys = zip(*keys(draft))
    w, h = KEY_SIZE
    pad = 6
    return min(xs) - pad, min(ys) - pad, max(xs) - min(xs) + w + 2 * pad, max(ys) - min(ys) + h + 2 * pad


def bank_bounds(draft):
    if draft == "D":
        return [bounds(39, 160, 432, 423)] + [bounds(493, 148 + i * 150, 748, 125) for i in range(3)]
    return [bounds(229, 113, 554, 115)] + [bounds(43, 113 + i * 116, 740, 115) for i in range(1, 4)]


def controls(draft, rows):
    if draft == "D":
        left = [(name, 54 + i * 138, 458, 130, 117) for i, name in enumerate(rows[0][1:])]
        right = [(name, 501 + i * 185, 152 + row * 150, 177, 109)
                 for row, group in enumerate(rows[1:]) for i, name in enumerate(group)]
        return left + right
    if draft == "E":
        return [(name, 49 + (r % 2 * 4 + c) * 150, 306 + r // 2 * 148, 140, 106)
                for r, row in enumerate(rows) for c, name in enumerate(row) if name != "Body"]
    return [(name, 51 + c * 186, 117 + r * 116, 166, 107)
            for r, row in enumerate(rows) for c, name in enumerate(row) if name != "Body"]


def plate(draft, title, rows, groups, insert=False):
    p = case(draft, title)
    _, _, _, felt, _ = COLORS[draft]
    if draft == "D":
        tray(p, (34, 115, 476, 592), felt)
        tape(p, "PICK A SHAPE", 144, 140, 141, 26, 18, -3, pen=True)
        p.line([(51, 437), (458, 437)], "#73816b")
        for index, group in enumerate(groups[1:]):
            y = 113 + index * 150
            tray(p, (488, y, 1245, y + 145), felt)
            tape(p, group, 560, y + 16, 100, 22, 17, 1 - index * 2, pen=True)
            for x in (681, 866, 1051):
                p.line([(x, y + 49), (x, y + 124)], "#455f51")
    elif draft == "E":
        tray(p, (36, 115, 1243, 255), felt)
        tape(p, "SHAPES", 103, 172, 94, 31, 23, 2, pen=True)
        for index, group in enumerate(groups):
            x, y = 38 + index % 2 * 603, 273 + index // 2 * 148
            tray(p, (x, y, x + 594, y + 139), felt)
            tape(p, group, x + 87, y + 18, 129, 25, 18, -3 + index * 2, pen=True)
    else:
        tray(p, (35, 105, 801, 590), felt)
        tray(p, (830, 116, 1246, 590), "#263740")
        lid_heading(p, "Body", 1039, 133, 25)
        lid_heading(p, "Ring", 134, 161, 29)
        p.line([(113, 185), (155, 185)], "#b3936f")
        for y in (230, 345, 460):
            p.line([(56, y), (783, y)], "#526c7b")
    for i, (name, x, y, w, h) in enumerate(controls(draft, rows)):
        caption = "MEMBRANE HEAD" if name == "Head" else name.upper()
        if draft == "F":
            p.text(caption, x + w / 2, y + 10, 16, LID_PRINT, "Bold", "mm")
            well, edge = "#162a35", "#5f7480"
        else:
            ticket_width = min(w - 24, max(78, len(caption) * 7 + 30))
            tape(p, caption, x + w / 2, y + 11, ticket_width, 22, 12 if name == "Head" else 14,
                 (-3, 1, 2, 0, -1)[i % 5], paper="#e4dcc4")
            well, edge = "#152720", "#526552"
        half_width, top, bottom = (43, 30, 7) if insert else (48, 29, 3)
        p.rect((x + w / 2 - half_width, y + h - top, x + w / 2 + half_width, y + h - bottom),
               well, edge, radius=4)
    return p


def control_art(name, w, h, insert=False):
    width, height = FADER_SIZE if name in FADERS else KNOB_SIZE
    fader_y, knob_y, label_height = (32, 24, 24) if insert else (26, 20, 28)
    y = fader_y if name in FADERS else knob_y
    return ((w - width) // 2, min(y, h - label_height - height), width, height)


def preview(draft, rows, parameters):
    groups = ("HEAD / RING", *GROUPS[1:]) if draft == "E" else GROUPS
    p = plate(draft, "Resonator", rows, groups)
    demo = dict(parameters)
    for name, choice in (("Body", "Membrane"), ("Head", "Twin")):
        parameter = dict(demo[name])
        parameter["default"] = parameter["choices"].index(choice) / (len(parameter["choices"]) - 1)
        parameter["display"] = choice
        demo[name] = parameter
    for i, (name, (x, y)) in enumerate(zip(demo["Body"]["choices"], keys(draft))):
        paste(p, key_tile(draft, name, i, name == demo["Body"]["display"]), x, y)
    for name, x, y, w, h in controls(draft, rows):
        param = demo[name]
        f = fader if name in FADERS else dial
        widget_x, widget_y, _, _ = control_art(name, w, h)
        paste(p, f(draft, param["default"]), x + widget_x, y + widget_y)
        p.text(param["display"] + param["label"], x + w / 2, y + h - 16, 18, COLORS[draft][-1], "Bold", "mm")
    folder = ROOT / "docs/ui-drafts" / draft
    folder.mkdir(parents=True, exist_ok=True)
    p.result().save(folder / "preview.png", optimize=True)


def body_control(ui, draft, choices, body):
    children = []
    x0, y0, _, _ = body
    for i, (label, (x, y)) in enumerate(zip(choices, keys(draft))):
        stem = "body-" + label.lower()
        button = ui.button_data(stem + "-on.png", stem + ".png", i, len(choices))
        children.append(ui.entry(label, "Button", button, bounds(x - x0, y - y0, *KEY_SIZE), "No", "Show", "Always"))
    return ui.component_definition(ui.control_actions("menu overlay"), children, "00000000")


def parameter_control(ui, draft, parameter, w, h, insert):
    name = parameter["name"]
    choice = bool(parameter["choices"])
    overlay = "menu overlay" if choice else "size overlay" if name == "Size" else "knob overlay"
    film = ui.knob_filmstrip_data("fader.png" if name in FADERS else "dial.png", FRAMES,
                                "Horizontal" if name in FADERS else "Vertical")
    accent = argb(COLORS[draft][-1])
    text_size, value_top, value_height = (19, 30, 22) if insert else (22, 28, 26)
    value = ui.label_data("Value", accent, text_size, "horizontallyCentred verticallyCentred")
    children = [
        ui.entry("focus", "Focus", ui.focus_data(accent), bounds(0, 0, w, h), "No", "Show", "WhenFocussed"),
        ui.entry("handle", "Knob", film, bounds(*control_art(name, w, h, insert)), "No", "Show", "Always"),
        ui.entry("value", "Label", value, bounds(0, h - value_top, w, value_height), "No", "Show", "Always"),
    ]
    return ui.component_definition(ui.control_actions(overlay), children, "00000000")


def assets(directory, draft, choices):
    directory.mkdir(parents=True, exist_ok=True)
    for i, name in enumerate(choices):
        for on in (False, True):
            suffix = "-on" if on else ""
            key_tile(draft, name, i, on).save(directory / f"body-{name.lower()}{suffix}.png", optimize=True)
    for render in (dial, fader):
        image_strip([render(draft, i / (FRAMES - 1)) for i in range(FRAMES)], directory / (render.__name__ + ".png"))


def skin(ui, directory, draft, title, pages, parameters, quick):
    insert = title == "Resonator FX"
    obj = ui.obj
    choice = parameters["Body"]["choices"]
    assets(directory, draft, choice)
    write_sounds_tile(directory, title)
    body = body_bounds(draft)
    definitions = {
        "shape keys": body_control(ui, draft, choice, body),
        "knob overlay": ui.overlay_component("KnobOverlay", ui.knob_overlay_data(), "00000000"),
        "size overlay": ui.overlay_component("KnobOverlay", ui.knob_overlay_data(True), "00000000"),
        "menu overlay": ui.overlay_component("MenuOverlay", ui.menu_overlay_data(), "00000000"),
    }
    marker = obj(("version", 1), ("handleName", "Data"))
    tabs = []
    for index, (tab, rows, groups) in enumerate(pages):
        background = tab.lower() + ".png"
        plate(draft, title, rows, groups, insert).result().save(directory / background, optimize=True)
        entries = [ui.entry("Body", "shape keys", marker, bounds(*body), "Yes", "Hide", "Always",
                            remap=[("Data", handle(parameters["Body"]))])]
        for name, x, y, w, h in controls(draft, rows):
            parameter = parameters[name]
            definition = f"woodwork {parameter['index']} {w}"
            definitions.setdefault(definition, parameter_control(ui, draft, parameter, w, h, insert))
            entries.append(ui.entry(name, definition, marker, bounds(x, y, w, h), "Yes", "Hide", "Always",
                                    remap=[("Data", handle(parameter))]))
        deck = ui.component_definition([], entries, "ff171a18", bg_image=background)
        tabs.append(obj(("version", 1), ("tabName", tab), ("fnKeyIndex", index), ("fnKeySubIndex", 0),
                        ("componentDefinition", deck), ("qlinkBoundsData", bank_bounds(draft))))

    local = [obj(("key", key), ("value", value)) for key, value in definitions.items()]
    defs = obj(("version", 2), ("importFiles", []), ("localComponentDefinitions", local))
    replacements = [obj(("key", handle(p)), ("value", p["choices"])) for p in parameters.values() if p["choices"]]
    page = obj(("version", 1), ("componentDefinitions", defs), ("replacementStrings", replacements),
               ("info", obj(("version", 1), ("type", "CompleteDescription"))), ("tabs", tabs))
    (directory / "TUI.json").write_text(ui.dump_json(obj(("pageData", page))) + "\n")
    for suffix in ("", " - 8by1"):
        mapping = qlinks(ui, pages, parameters, quick, bool(suffix))
        (directory / f"Q-Links{suffix}.json").write_text(json.dumps(mapping, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, required=True)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--instrument", type=Path)
    source.add_argument("--insert", type=Path)
    parser.add_argument("--skin", choices=SKIN_DRAFTS, default="toybox")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    sys.path.insert(0, str(args.sdk.resolve() / "tools"))
    import gen_ui as ui

    draft = SKIN_DRAFTS[args.skin]
    tab = "TOYBOX" if draft == "D" else "LID"
    if args.insert:
        target = args.out or ROOT / "build" / f"skins-{args.skin}" / "ResonatorFX"
        skin(ui, target, draft, "Resonator FX", ((tab, INSERT, ("SHAPES", "TUNING", "FM / MIX", "OUTPUT")),
             ("BENCH", INSERT_BENCH, ("SHAPES", "MATERIAL", "FM / MIX", "OUTPUT"))), read_params(args.insert),
             ("Mix", "Decay", "Position", "FM Amount", "Body", "Head", "Damping", "Root Note"))
        return
    instrument = read_params(args.instrument)
    for study in "DEF" if draft == "D" else draft:
        preview(study, PLAY, instrument)
    target = args.out if args.out else ROOT / "build" / f"skins-{args.skin}" / "Resonator"
    skin(ui, target, draft, "Resonator", ((tab, PLAY, GROUPS),
         ("BENCH", BENCH, ("SHAPES", "TOUCH", "MATERIAL", "OUTPUT"))), instrument,
         ("Decay", "Hardness", "Position", "FM Amount", "Body", "Head", "Exciter", "Damping"))


if __name__ == "__main__":
    main()
