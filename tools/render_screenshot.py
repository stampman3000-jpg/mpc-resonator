#!/usr/bin/env python3
"""Draw the 1280×628 picture an MPC makes from a Plugin Skins folder.

The firmware paints TUI.json: the tab background, then each control's film-strip
frame, button image and value label. This composites those same assets. It does
not redraw knobs or lettering.

Parameter positions and the strings under the knobs come from a host_sim dump
(--params). That dump is the plugin's normalised defaults and its display text.
Where the skin lists replacementStrings, those choice names are shown instead,
which is what the MPC does. Focus rings and overlays stay hidden.

    python3 tools/render_screenshot.py "Plugin Skins" \\
        --params build/native/instrument.json --tab LID \\
        -o screenshots/resonator.png

Titillium Web is the MPC UI font. Point FONT_DIR or OPEN_MPC at it, the same
way tools/artwork.py does. Unknown font names fall back to Titillium Web.
"""

import argparse
import json
import math
import os
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


SCREEN = (1280, 628)
ROOT = Path(__file__).resolve().parents[1]

# style name in TUI.json -> file stem used by the Open MPC font pack
STYLE_FILE = {
    "Black": "Black",
    "Bold": "Bold",
    "BoldItalic": "BoldItalic",
    "Book": "Regular",
    "BookItalic": "Italic",
    "Italic": "Italic",
    "Light": "Light",
    "LightItalic": "LightItalic",
    "Medium": "Regular",  # the firmware treats Medium as Regular
    "Regular": "Regular",
    "SemiBold": "SemiBold",
    "SemiBoldItalic": "SemiBoldItalic",
    "Thin": "Light",
    "ThinItalic": "LightItalic",
}
FAMILY_FILE = {
    "Titillium Web": "TitilliumWeb",
    "Roboto": "Roboto",
    "Nexa": "Nexa",
}


def font_directory():
    if os.environ.get("FONT_DIR"):
        return Path(os.environ["FONT_DIR"])
    open_mpc = Path(os.environ.get("OPEN_MPC", ROOT.parent / "open-mpc"))
    return open_mpc / "tools/html_art/fonts"


def load_font(family, style, height):
    """Load the face at the JSON height, in pixels, the way the label asks."""
    directory = font_directory()
    family_stem = FAMILY_FILE.get(family, "TitilliumWeb")
    style_stem = STYLE_FILE.get(style, "Regular")
    candidates = [
        directory / f"{family_stem}-{style_stem}.ttf",
        directory / f"{family_stem}-Regular.ttf",
        directory / "TitilliumWeb-Regular.ttf",
    ]
    for path in candidates:
        if path.is_file():
            return ImageFont.truetype(path, height)
    raise SystemExit(
        "Set OPEN_MPC to the Open MPC checkout, or FONT_DIR to the Titillium Web fonts."
    )


def parse_colour(text):
    if text is None:
        return (0, 0, 0, 0)
    text = str(text).strip()
    if text in ("", "0"):
        return (0, 0, 0, 0)
    if len(text) == 6:
        text = "ff" + text
    if len(text) != 8:
        return (0, 0, 0, 0)
    alpha = int(text[0:2], 16)
    red = int(text[2:4], 16)
    green = int(text[4:6], 16)
    blue = int(text[6:8], 16)
    return (red, green, blue, alpha)


def parse_rect(text):
    parts = str(text).replace(",", " ").replace(";", " ").split()
    if len(parts) != 4:
        raise ValueError(f"Bad rectangle {text!r}")
    return tuple(float(part) for part in parts)


def quantise(normalised, count):
    """Map a 0..1 value onto count steps. Half steps round away from zero."""
    if count <= 1:
        return 0
    scaled = min(1.0, max(0.0, normalised)) * (count - 1)
    index = int(math.floor(scaled + 0.5))
    return max(0, min(count - 1, index))


def resolve_handle(handle_map, name):
    seen = set()
    while name in handle_map and name not in seen:
        seen.add(name)
        name = handle_map[name]
    return name


class Skin:
    def __init__(self, directory, params_path):
        self.directory = Path(directory)
        document = json.loads((self.directory / "TUI.json").read_text())
        page = document["pageData"]
        definitions = page["componentDefinitions"]["localComponentDefinitions"]
        self.components = {item["key"]: item["value"] for item in definitions}
        self.replacements = {item["key"]: item["value"] for item in page.get("replacementStrings", [])}
        self.tabs = page["tabs"]
        self.params = {}
        if params_path:
            dumped = json.loads(Path(params_path).read_text())
            self.params = {item["index"]: item for item in dumped["params"]}
        self.images = {}
        self.fonts = {}
        self.notes = []

    def image(self, name):
        if not name:
            return None
        if name not in self.images:
            path = self.directory / name
            if not path.is_file():
                raise SystemExit(f"Missing skin image {path}")
            with Image.open(path) as opened:
                self.images[name] = opened.convert("RGBA")
        return self.images[name]

    def font(self, family, style, height):
        key = (family, style, round(float(height), 2))
        if key not in self.fonts:
            self.fonts[key] = load_font(family, style, key[2])
        return self.fonts[key]

    def parameter(self, handle):
        if not handle.startswith("Parameter "):
            return None
        suffix = handle.split(" ", 1)[1]
        if not suffix.isdigit():
            return None
        return self.params.get(int(suffix))

    def normalised(self, handle):
        param = self.parameter(handle)
        if param is None:
            return 0.0
        return min(1.0, max(0.0, float(param["default"])))

    def value_text(self, handle, label_type, literal):
        if label_type == "Text":
            return literal or ""
        param = self.parameter(handle)
        if label_type == "Name":
            return "" if param is None else param["name"]
        choices = self.replacements.get(handle)
        if choices:
            return choices[quantise(self.normalised(handle), len(choices))]
        if param is None:
            return ""
        return param["display"]


def paste(canvas, image, left, top):
    canvas.alpha_composite(image, (int(round(left)), int(round(top))))


def paste_centered(canvas, image, box):
    """Film strips and buttons are drawn at their native size, never scaled."""
    x, y, w, h = box
    paste(canvas, image, x + (w - image.width) / 2, y + (h - image.height) / 2)


def fill(canvas, box, colour):
    if colour[3] == 0:
        return
    x, y, w, h = (int(round(v)) for v in box)
    if w <= 0 or h <= 0:
        return
    layer = Image.new("RGBA", (w, h), colour)
    paste(canvas, layer, x, y)


def background_image(canvas, box, image):
    x, y, w, h = (int(round(v)) for v in box)
    if image.width == w and image.height == h:
        paste(canvas, image, x, y)
        return
    # A background fills its component. Same-size art is pasted unchanged.
    scaled = image.resize((w, h), Image.Resampling.LANCZOS)
    paste(canvas, scaled, x, y)


def apply_case(text, case):
    if case == "Upper Case":
        return text.upper()
    if case == "Lower Case":
        return text.lower()
    return text


def draw_text(canvas, box, text, font, colour, justification):
    """Draw one label and report whether the glyphs leave the rectangle."""
    x, y, w, h = (int(round(v)) for v in box)
    if w <= 0 or h <= 0 or text == "":
        return {"text": text, "box": (x, y, w, h), "clipped": False, "ink": None}
    flags = set(justification.split())
    advance = font.getlength(text)
    if "right" in flags:
        origin_x = w - advance
    elif "horizontallyCentred" in flags:
        origin_x = (w - advance) / 2
    else:
        origin_x = 0
    ascent, descent = font.getmetrics()
    if "bottom" in flags:
        top = h - (ascent + descent)
    elif "verticallyCentred" in flags:
        top = (h - (ascent + descent)) / 2
    else:
        top = 0
    # Pillow's bbox is relative to the top of the ascent.
    ink_left, ink_top, ink_right, ink_bottom = font.getbbox(text)
    ink = (
        x + origin_x + ink_left,
        y + top + ink_top,
        x + origin_x + ink_right,
        y + top + ink_bottom,
    )
    clipped = ink[0] < x - 0.5 or ink[1] < y - 0.5 or ink[2] > x + w + 0.5 or ink[3] > y + h + 0.5
    layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ImageDraw.Draw(layer).text((origin_x, top + ascent), text, font=font, fill=colour, anchor="ls")
    paste(canvas, layer, x, y)
    return {"text": text, "box": (x, y, w, h), "clipped": clipped, "ink": ink}


def film_frame(image, count, index):
    frame_height = image.height // count
    top = index * frame_height
    return image.crop((0, top, image.width, top + frame_height))


def visible(entry, focused):
    when = entry["bounds"].get("whenVisible", "Always")
    if when == "WhenFocussed":
        return focused
    if when == "WhenNotFocussed":
        return not focused
    return True


def child_box(entry, origin, parent_size):
    bounds = entry["bounds"]
    kind = bounds.get("boundsType", "Absolute")
    if kind == "Relative":
        raise SystemExit("Relative bounds are not used by this skin and are not drawn.")
    x, y, w, h = parse_rect(bounds["bounds"])
    if kind == "Proportional":
        x, y, w, h = x * parent_size[0], y * parent_size[1], w * parent_size[0], h * parent_size[1]
    return (origin[0] + x, origin[1] + y, w, h)


def child_map(parent_map, entry):
    mapping = dict(parent_map)
    for item in entry.get("handle remapping", {}).get("map", []):
        mapping[item["key"]] = resolve_handle(parent_map, item["value"])
    return mapping


def draw_knob(skin, canvas, data, box, handle):
    count = int(data["numFrames"])
    index = quantise(skin.normalised(handle), count)
    if data.get("invert"):
        index = count - 1 - index
    frame = film_frame(skin.image(data["filmStrip"]), count, index)
    paste_centered(canvas, frame, box)
    return index


def draw_button(skin, canvas, data, box, handle):
    group = int(data.get("numButtonsInGroup", 1))
    steps = max(group, 2)
    lit = quantise(skin.normalised(handle), steps) == int(data.get("buttonId", 1))
    image = skin.image(data["onImage"] if lit else data["offImage"])
    paste_centered(canvas, image, box)
    return lit


def draw_label(skin, canvas, data, box, handle, placed):
    style = data["textStyle"]
    font_info = style["font"]
    font = skin.font(font_info["name"], font_info["style"], font_info["height"])
    text = apply_case(skin.value_text(handle, data["type"], data.get("text")), style.get("case", "Original"))
    report = draw_text(canvas, box, text, font, parse_colour(style["colour"]), style.get("justification", "left"))
    placed.append(report)
    return report


def draw_builtin(skin, canvas, controls, kind, data, box, handle, placed):
    if kind == "Knob" and data.get("knobType") == "FilmStrip":
        draw_knob(skin, canvas, data, box, handle)
        draw_knob(skin, controls, data, box, handle)
        return
    if kind == "Button":
        draw_button(skin, canvas, data, box, handle)
        draw_button(skin, controls, data, box, handle)
        return
    if kind == "Label":
        report = draw_label(skin, canvas, data, box, handle, placed)
        # The panel wells are part of the background. Overlap means the glyphs
        # land on a knob, fader or key, not on that painted well.
        report["overlaps"] = ink_hits(controls, report["ink"])
        return
    if kind == "Image":
        colour = parse_colour(data.get("colour"))
        fill(canvas, box, colour)
        image = skin.image(data.get("image", ""))
        if data.get("imageType") == "FilmStrip":
            count = int(data["numFrames"])
            index = quantise(skin.normalised(data.get("handleName", handle)), count)
            image = film_frame(image, count, index)
        if image is not None:
            background_image(canvas, box, image)
            background_image(controls, box, image)
        return
    if kind == "Focus":
        return
    skin.notes.append(f"skipped {kind}")


def ink_hits(controls, ink):
    """True when text pixels sit on a control that was already drawn."""
    if ink is None:
        return False
    left = max(0, int(math.floor(ink[0])))
    top = max(0, int(math.floor(ink[1])))
    right = min(controls.width, int(math.ceil(ink[2])))
    bottom = min(controls.height, int(math.ceil(ink[3])))
    if right <= left or bottom <= top:
        return False
    alpha = controls.crop((left, top, right, bottom)).getchannel("A")
    pixels = alpha.load()
    for y in range(alpha.height):
        for x in range(alpha.width):
            if pixels[x, y] > 140:
                return True
    return False


def draw_component(skin, canvas, controls, definition, origin, size, handle_map, placed, focused=False):
    background = definition["backgroundData"]["focussed" if focused else "unfocussed"]
    fill(canvas, (origin[0], origin[1], size[0], size[1]), parse_colour(background.get("colour")))
    image = skin.image(background.get("image") or "")
    if image is not None:
        background_image(canvas, (origin[0], origin[1], size[0], size[1]), image)
    for entry in definition.get("componentsData", []):
        if not visible(entry, focused):
            continue
        box = child_box(entry, origin, size)
        mapping = child_map(handle_map, entry)
        data = entry["componentData"]
        kind = data["type"]
        if kind in skin.components:
            draw_component(skin, canvas, controls, skin.components[kind], (box[0], box[1]), (box[2], box[3]), mapping, placed)
            continue
        handle = resolve_handle(mapping, data.get("data", {}).get("handleName", ""))
        draw_builtin(skin, canvas, controls, kind, data.get("data", {}), box, handle, placed)


def render(directory, params_path, tab_name=None):
    skin = Skin(directory, params_path)
    tab = skin.tabs[0]
    if tab_name:
        matches = [item for item in skin.tabs if item["tabName"] == tab_name]
        if not matches:
            names = ", ".join(item["tabName"] for item in skin.tabs)
            raise SystemExit(f"No tab {tab_name!r}. Tabs: {names}")
        tab = matches[0]
    canvas = Image.new("RGBA", SCREEN, (0, 0, 0, 255))
    controls = Image.new("RGBA", SCREEN, (0, 0, 0, 0))
    placed = []
    draw_component(skin, canvas, controls, tab["componentDefinition"], (0, 0), SCREEN, {}, placed)
    return canvas, placed, skin.notes


def report_problems(placed, notes):
    problems = list(notes)
    for item in placed:
        if not item["text"]:
            continue
        if item["clipped"]:
            problems.append(f"clipped {item['text']!r} in {item['box']}")
        if item.get("overlaps"):
            problems.append(f"overlaps {item['text']!r} in {item['box']}")
    texts = [item for item in placed if item["ink"] is not None]
    for index, item in enumerate(texts):
        for other in texts[index + 1:]:
            a, b = item["ink"], other["ink"]
            if a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]:
                problems.append(f"text collision {item['text']!r} and {other['text']!r}")
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("skin", type=Path, help="Folder containing TUI.json and its PNG assets")
    parser.add_argument("-o", "--output", type=Path, required=True)
    parser.add_argument("--params", type=Path, help="host_sim dump (instrument.json) for defaults and display strings")
    parser.add_argument("--tab", help="Tab name to draw. Defaults to the first tab.")
    args = parser.parse_args()
    canvas, placed, notes = render(args.skin, args.params, args.tab)
    problems = report_problems(placed, notes)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(args.output, optimize=True)
    shown = ", ".join(item["text"] for item in placed if item["text"])
    print(f"wrote {args.output} ({canvas.width}x{canvas.height})")
    print(f"values: {shown}")
    if problems:
        print("layout problems:", file=sys.stderr)
        for problem in problems:
            print(f"  {problem}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
