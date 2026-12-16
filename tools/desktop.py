#!/usr/bin/env python3
"""Generate desktop GUI layouts (GUI-Popout.json and GUI-ProgramEdit.json) for Resonator."""

import argparse
import os
from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[1]

POPOUT_TABS = {
    "PLAY": [
        ("Body", "combo"),
        ("Head", "combo"),
        ("Decay", "knob"),
        ("Damping", "knob"),
        ("Material", "knob"),
        ("Exciter", "combo"),
        ("Hardness", "knob"),
        ("Stiffness", "knob"),
        ("Position", "knob"),
        ("Level", "knob"),
    ],
    "FM & COLOUR": [
        ("FM Target", "combo"),
        ("FM Ratio", "knob"),
        ("FM Amount", "knob"),
        ("Inharm", "knob"),
        ("Size", "knob_bi"),
        ("Spread", "knob"),
        ("Tone", "knob"),
        ("Drive", "knob"),
        ("Vel to Hard", "knob"),
    ],
}

PROGRAM_EDIT_CONTROLS = [
    ("Body", "combo"),
    ("Head", "combo"),
    ("Decay", "knob"),
    ("Damping", "knob"),
    ("Material", "knob"),
    ("Position", "knob"),
    ("Exciter", "combo"),
    ("Hardness", "knob"),
    ("FM Target", "combo"),
    ("FM Amount", "knob"),
    ("Tone", "knob"),
    ("Level", "knob"),
]


def make_layout(Layout, params_json):
    return Layout(
        str(params_json),
        accent="ffe0b878",
        text="fff2e4c6",
        dim="ffb4c4ce",
        background="ff182127",
        panel="ff243846",
        rule="ff4c6778",
        kit={"theme": "mpc-red", "accent": "ffe0b878"},
    )


def place_cell(layout, name, kind, x, y, w):
    if kind == "combo":
        return layout.combo_cell(name, x, y + 36, w=w)
    if kind == "knob_bi":
        return layout.knob_cell(name, x, y, w=w, kind="knob_bi")
    return layout.knob_cell(name, x, y, w=w)


def build_popout(Layout, params_json, skins_dir):
    layout = make_layout(Layout, params_json)
    root = layout.text("RESONATOR", 40, 20, 420, 64, layout.TITLE, layout.accent, "Bold")
    root += layout.tabs("page", list(POPOUT_TABS), 480, 24, w=280)
    for index, (tab_name, controls) in enumerate(POPOUT_TABS.items()):
        cells = []
        for pos, (param, kind) in enumerate(controls):
            col, row = pos % 5, pos // 5
            cells += place_cell(layout, param, kind, col * 320, row * 252, w=288)
        root += layout.group(
            cells, 40, 120, 1600, 520,
            when=layout.on_tab("page", index),
            name=tab_name,
        )
    layout.save(str(skins_dir / "GUI-Popout.json"), "Resonator", root, 1680, 680, scale=0.5)


def build_program_edit(Layout, params_json, skins_dir):
    layout = make_layout(Layout, params_json)
    root = layout.text("RESONATOR", 40, 18, 420, 60, layout.TITLE, layout.accent, "Bold")
    cells = []
    for pos, (param, kind) in enumerate(PROGRAM_EDIT_CONTROLS):
        col, row = pos % 6, pos // 6
        cells += place_cell(layout, param, kind, col * 268, row * 252, w=244)
    root += layout.group(cells, 40, 108, 1608, 560, name="MAIN")
    layout.save(str(skins_dir / "GUI-ProgramEdit.json"), "Resonator", root, 1688, 718, scale=0.5)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, default=Path(os.environ.get("MPC_SDK", "")))
    parser.add_argument("--params", type=Path, default=ROOT / "plugin/Resonator/build/params.json")
    parser.add_argument("--out", type=Path, default=ROOT / "plugin/Resonator/skins")
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    sys.path.insert(0, str(sdk / "tools"))
    from gui_builder import Layout

    args.out.mkdir(parents=True, exist_ok=True)
    build_popout(Layout, args.params, args.out)
    build_program_edit(Layout, args.params, args.out)


if __name__ == "__main__":
    main()
