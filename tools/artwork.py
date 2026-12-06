"""Raster artwork for the three Resonator panel studies and the MPC skin."""

from functools import lru_cache
from math import cos, pi, sin
import os
from pathlib import Path
from random import Random

from PIL import Image, ImageColor, ImageDraw, ImageFont


ROOT = Path(__file__).resolve().parents[1]
SIZE = (1280, 628)
SCALE = 2
DIAL = 76
GRAPH = (49, 154, 263, 347)


def pixels(values):
    return tuple(round(value * SCALE) for value in values)


def blend(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(ImageColor.getrgb(a), ImageColor.getrgb(b)))


@lru_cache(maxsize=None)
def face(size, weight):
    open_mpc = Path(os.environ.get("OPEN_MPC", ROOT.parent / "open-mpc"))
    fonts = Path(os.environ.get("FONT_DIR", open_mpc / "tools/html_art/fonts"))
    path = fonts / f"TitilliumWeb-{weight}.ttf"
    if not path.is_file():
        raise SystemExit("Set OPEN_MPC to the Open MPC checkout, or FONT_DIR to the Titillium Web fonts.")
    return ImageFont.truetype(path, size * SCALE)


class Panel:
    def __init__(self, size=SIZE, color=(0, 0, 0, 0)):
        self.size = size
        self.image = Image.new("RGBA", pixels(size), color)
        self.draw = ImageDraw.Draw(self.image)

    def rect(self, bounds, color, edge=None, radius=0, weight=1):
        self.draw.rounded_rectangle(pixels(bounds), radius * SCALE, fill=color, outline=edge, width=weight * SCALE)

    def disk(self, x, y, radius, color, edge=None):
        self.draw.ellipse(pixels((x - radius, y - radius, x + radius, y + radius)), color, edge, SCALE)

    def line(self, points, color, weight=1):
        self.draw.line([pixels(point) for point in points], fill=color, width=weight * SCALE, joint="curve")

    def arc(self, x, y, radius, start, end, color, weight=1):
        self.draw.arc(pixels((x - radius, y - radius, x + radius, y + radius)), start, end, color, weight * SCALE)

    def text(self, value, x, y, size, color, weight="SemiBold", anchor="lm", spacing=0):
        font = face(size, weight)
        if spacing:
            for glyph in value:
                self.draw.text(pixels((x, y)), glyph, font=font, fill=color, anchor="lm")
                x += font.getlength(glyph) / SCALE + spacing
        else:
            self.draw.text(pixels((x, y)), value, font=font, fill=color, anchor=anchor)

    def metal(self, bounds, top, bottom, radius, seed):
        x0, y0, x1, y1 = pixels(bounds)
        size = (x1 - x0, y1 - y0)
        gradient = Image.new("RGB", (1, size[1]))
        gradient.putdata([blend(top, bottom, i / size[1]) for i in range(size[1])])
        gradient = gradient.resize(size)
        grain = Image.frombytes("L", size, Random(seed).randbytes(size[0] * size[1]))
        grain = Image.merge("RGB", (grain, grain, grain))
        texture = Image.blend(gradient, grain, .026).convert("RGBA")
        mask = Image.new("L", size)
        ImageDraw.Draw(mask).rounded_rectangle((0, 0, size[0] - 1, size[1] - 1), radius * SCALE, fill=255)
        self.image.paste(texture, (x0, y0), mask)

    def screw(self, x, y, tint):
        self.disk(x, y + 1, 5, "#0a0c0e")
        self.disk(x, y, 4, tint, "#0e1115")
        self.line([(x - 2, y + 1), (x + 2, y - 1)], "#11161c")

    def result(self):
        return self.image.resize(self.size, Image.Resampling.LANCZOS)


PALETTES = {
    "A": ("#7dbbfa", "#edf2f6", "#9caab6"),
    "B": ("#78e9c5", "#edf5f2", "#9eafad"),
    "C": ("#b8ffec", "#eff5ff", "#acbee5"),
}


def polar(radius, degrees):
    radians = degrees * pi / 180.0
    return cos(radians) * radius, sin(radians) * radius


def encoder(draft, value):
    p = Panel((DIAL, DIAL))
    accent, _, _ = PALETTES[draft]
    center = DIAL / 2
    angle = round(138 + 264 * value)
    p.arc(center, center, 34, 138, 402, "#35414a" if draft == "A" else "#324442")
    if angle > 138:
        p.arc(center, center, 34, 138, angle, accent, 2)

    if draft == "C":
        p.disk(center, center + 3, 31, "#060e31")
        p.disk(center, center + 1, 30, "#537298", "#0a1536")
        p.disk(center, center, 27, "#a7b8c9", "#d5e2ef")
        for tick in range(24):
            outer = polar(26, tick * 15)
            inner = polar(23, tick * 15)
            p.line([(center + v[0], center + v[1]) for v in (inner, outer)], "#8d9fb6")
        p.metal((16, 15, 60, 59), "#e9f3ff", "#a8bbc9", 22, 34)
        dot_color = "#153278"
    elif draft == "A":
        p.disk(center, center + 2, 29, "#090c0f")
        p.disk(center, center, 28, "#313840", "#424c55")
        p.metal((13, 13, 63, 63), "#34404a", "#141a20", 25, 7)
        p.arc(center, center, 24, 180, 348, "#52616d")
        dot_color = "#e6f0fc"
    else:
        p.disk(center, center + 2, 30, "#080d0f")
        p.disk(center, center, 29, "#334046", "#4b5a60")
        for tick in range(30):
            outer = polar(28, tick * 12)
            inner = polar(23, tick * 12)
            shade = "#54636a" if 13 <= tick <= 27 else "#202a2e"
            p.line([(center + v[0], center + v[1]) for v in (inner, outer)], shade)
        p.metal((14, 14, 62, 62), "#40494e", "#242b30", 24, 23)
        p.arc(center, center, 23, 186, 345, "#6c797f")
        p.arc(center, center, 22, 16, 162, "#1a2229")
        dot_color = "#d6fff2"

    inner, outer = polar(14, angle), polar(22, angle)
    p.line([(center + v[0], center + v[1]) for v in (inner, outer)], dot_color, 3)
    return p.result()


def row_layout(draft, rows):
    if draft == "B":
        return [(name, 368 + col * 216, 119 + row * 120, 202, 85)
                for row, controls in enumerate(rows) for col, name in enumerate(controls)]
    if draft == "A":
        return [(name, 192 + col * 255, 109 + row * 123, 231, 89)
                for row, controls in enumerate(rows) for col, name in enumerate(controls)]
    return [(name, 45 + row * 301, 171 + col * 99, 285, 84)
            for row, controls in enumerate(rows) for col, name in enumerate(controls)]


def artwork_a(title, groups):
    p = Panel(color="#111417")
    p.metal((12, 12, 1268, 616), "#292e33", "#191e23", 9, 16)
    p.rect((12, 12, 1267, 615), None, "#454b50", 9)
    p.text(title.upper(), 47, 48, 37, "#f1f4f6", "Bold", spacing=2.5)
    p.rect((963, 30, 1231, 68), "#101920", "#35434f", 4)
    p.disk(980, 50, 3, "#7dbbfa")
    p.text("Glass Bloom", 994, 49, 21, "#c4ddf7")
    for i, group in enumerate(groups):
        y = 100 + i * 123
        p.rect((35, y, 1245, y + 103), "#1b2025", "#303840", 5)
        p.line([(35, y + 4), (1245, y + 4)], "#282f36")
        p.text(group, 54, y + 50, 17, "#a3b3c4", "Bold", spacing=1.1)
        p.line([(168, y + 19), (168, y + 85)], "#35404a")
    return p


def artwork_b(title, groups):
    p = Panel(color="#0c1013")
    p.metal((11, 11, 1269, 617), "#292e32", "#151b20", 10, 19)
    p.rect((11, 11, 1268, 616), None, "#404b50", 10)
    for x in (24, 1256):
        for y in (25, 602):
            p.screw(x, y, "#455058")
    p.rect((42, 36, 46, 64), "#78e9c5", radius=2)
    p.text(title.upper(), 59, 48, 36, "#eaf2ef", "Bold", spacing=2.0)
    p.text("AUDIO IN  /  BODY  /  OUT" if title.endswith("FX") else "EXCITER  /  BODY  /  OUT",
           1226, 50, 16, "#acbfbd", "SemiBold", "rm")
    p.line([(41, 76), (1239, 76)], "#465258")
    p.line([(41, 77), (1239, 77)], "#151c20")
    p.rect((32, 90, 331, 586), "#10171b", "#4a575d", 8)
    p.rect((36, 94, 327, 582), "#171f23", "#0e1216", 6)
    p.text("BODY MODES", 52, 118, 18, "#b8c8c7", "Bold", spacing=1.7)
    p.rect((47, 151, 314, 505), "#080f12", "#33444a", 8)
    p.rect((50, 529, 313, 560), "#121b1e", "#26383a", 4)
    p.text("EXCITATION", 69, 543, 13, "#8daaa7", "Bold")
    p.line([(143, 545), (198, 545)], "#4f6b69")
    p.line([(194, 542), (198, 545), (194, 548)], "#4f6b69")
    p.disk(211, 545, 3.2, "#78e9c5")
    p.text("RING", 230, 543, 13, "#b1cbc5", "Bold")

    for i, group in enumerate(groups):
        y = 90 + i * 120
        p.rect((353, y + 2, 1246, y + 112), "#0d1317", radius=6)
        p.rect((353, y, 1246, y + 109), "#20282d", "#3e4a50", 6)
        p.rect((354, y + 1, 1245, y + 23), "#303a40", radius=5)
        p.line([(364, y + 24), (1235, y + 24)], "#3a494f")
        p.text(group, 375, y + 11, 14, "#b6c9c7", "Bold", spacing=1.1)
        for x in (571, 787, 1003):
            p.line([(x, y + 35), (x, y + 96)], "#303d42")
    return p


def artwork_c(title, groups):
    p = Panel(color="#061132")
    p.metal((10, 10, 1270, 617), "#214bcb", "#102f87", 18, 125)
    p.rect((10, 10, 1269, 616), None, "#6f91ee", 18)
    p.text(title.upper(), 48, 60, 50, "#f4f7ff", "Bold", spacing=-.5)
    p.rect((911, 33, 1226, 89), "#040c26", "#6589e2", 7)
    p.text("BELL", 936, 61, 23, "#b8ffec", "Bold", spacing=2)
    p.text("MALLET", 1202, 61, 23, "#b8ffec", "Bold", "rm")
    p.line([(1047, 50), (1047, 72)], "#465d99")
    for i, group in enumerate(groups):
        x = 35 + i * 301
        p.rect((x, 117, x + 289, 587), "#071951", "#809be6", 8)
        p.rect((x + 2, 119, x + 287, 171), "#e2ebff" if i == 0 else "#10296b", radius=6)
        p.text(group, x + 17, 143, 23, "#0c205e" if i == 0 else "#e4ecff", "Bold", spacing=1)
        for boundary in (259, 358, 457):
            p.line([(x + 18, boundary), (x + 270, boundary)], "#203976")
        for y in (125, 579):
            p.screw(x + 278, y, "#4e68b2")
    return p


def body_graph(body):
    p = Panel(GRAPH[2:], "#0b1418")
    turquoise, dim = "#78e9c5", "#345755"
    for y in range(17, 281, 19):
        p.line([(14, y), (249, y)], "#17282d")
    for x in range(17, 248, 19):
        p.line([(x, 14), (x, 276)], "#17282d")
    p.line([(131, 17), (131, 242)], "#284449")

    if body == "Bell":
        for shift, ink in ((0, turquoise), (5, "#436c68"), (10, "#2c494a")):
            for polarity in (-1, 1):
                curve = []
                for y in range(0, 165, 2):
                    t = y / 164
                    width = 12 + 59 * sin(2.02 * t) + 30 * t ** 10
                    curve.append((131 + polarity * (width + shift * sin(pi * t)), 31 + y + shift))
                p.line(curve, ink, 2 if shift == 0 else 1)
        p.line([(32, 196), (232, 196)], turquoise, 2)
        p.arc(132, 196, 24, 10, 171, dim)
        p.disk(132, 210, 8, "#325b53", turquoise)
        p.line([(132, 59), (132, 201)], "#416263")
        for x in (63, 199):
            p.disk(x, 147, 3.5, turquoise)
        subtitle = "Bell shell"
    elif body == "Membrane":
        for radius in (91, 64, 41, 18):
            p.disk(131, 114, radius, None, turquoise if radius == 91 else dim)
        for i in range(12):
            x, y = polar(91, i * 30)
            p.line([(131, 114), (131 + x, 114 + y)], dim)
        p.disk(159, 138, 4, turquoise)
        subtitle = "Circular drumhead"
    elif body == "Plate":
        p.rect((36, 41, 227, 202), "#111f22", turquoise, 4)
        for i in range(6):
            points = [(x, 59 + 24 * i + 10 * sin(x * .055 + i * .57)) for x in range(41, 224, 3)]
            p.line(points, turquoise if i == 2 else dim)
        p.disk(170, 133, 4, turquoise)
        subtitle = "Rectangular plate"
    else:
        if body == "Bar":
            p.rect((29, 78, 233, 154), "#132427", turquoise, 4)
            p.rect((42, 150, 63, 163), dim, radius=2)
            p.rect((195, 150, 216, 163), dim, radius=2)
            subtitle = "Flexural bar"
        elif body == "Tube":
            p.rect((35, 76, 225, 155), "#132427", turquoise, 3)
            for x in (35, 225):
                p.arc(x, 115, 39, 74, 286, dim)
            subtitle = "Acoustic tube"
        else:
            p.disk(26, 115, 5, turquoise)
            p.disk(236, 115, 5, turquoise)
            p.line([(26, 115), (236, 115)], dim)
            subtitle = "Tensioned string"
        for n, ink in ((1, turquoise), (2, "#51968c"), (3, dim)):
            p.line([(x, 115 + 29 * sin(n * pi * (x - 27) / 208)) for x in range(27, 236, 2)], ink)

    p.line([(21, 241), (242, 241)], "#324e50")
    for n, color in ((1, turquoise), (2, "#57a696"), (3, "#386961")):
        p.line([(x, 264 + 13 * sin(n * pi * (x - 22) / 220)) for x in range(22, 243, 2)], color)
    p.line([(21, 288), (242, 288)], "#324e50")
    p.text(subtitle, 131, 313, 20, "#b9d7cf", "SemiBold", "mm")
    return p.result()


def draw_preview(destination, draft, rows, groups, parameters):
    artwork = {"A": artwork_a, "B": artwork_b, "C": artwork_c}[draft]
    p = artwork("Resonator", groups)
    accent, ink, dim = PALETTES[draft]
    if draft == "B":
        p.image.alpha_composite(body_graph("Bell").resize(pixels(GRAPH[2:]), Image.Resampling.LANCZOS),
                                pixels(GRAPH[:2]))
    for name, x, y, width, _height in row_layout(draft, rows):
        parameter = parameters[name]
        dial = encoder(draft, parameter["default"]).resize((DIAL * SCALE, DIAL * SCALE), Image.Resampling.LANCZOS)
        p.image.alpha_composite(dial, pixels((x, y + 4)))
        p.text(name.upper(), x + 85, y + 24, 16, dim, "Bold")
        unit = parameter["label"]
        value = parameter["display"] + (" " if unit in {"ms", "st"} else "") + unit
        p.text(value, x + 85, y + 51, 25, accent if parameter["choices"] else ink, "SemiBold")
    destination.parent.mkdir(parents=True, exist_ok=True)
    p.result().save(destination, optimize=True)
