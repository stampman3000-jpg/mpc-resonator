"""Raster parts and faceplates for the wooden MPC skin studies."""

from functools import lru_cache
from math import cos, pi, sin
from random import Random

from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageOps

from artwork import Panel, ROOT, SCALE, face, pixels


SOURCES = ROOT / "docs/ui-drafts/toybox-assets"
KEY_SIZE = (130, 111)
KNOB_SIZE = (68, 60)
FADER_SIZE = (120, 52)
FADERS = {"Position", "FM Amount", "Spread", "Level", "Drive"}
LID_PRINT = "#f2e4c6"

COLORS = {
    "D": ("plywood", "#564736", "#cfc1a7", "#1b322c", "#bdceac"),
    "E": ("fine-grained-wood", "#201a17", "#6e5742", "#303731", "#dac2a0"),
    "F": ("fine-grained-wood", "#3d2a20", "#987859", "#243d52", LID_PRINT),
}


@lru_cache(maxsize=None)
def texture(name):
    path = SOURCES / (name + ".jpg")
    if not path.is_file():
        raise SystemExit(f"Missing {path}. See docs/ui-drafts/toybox-assets/README.md.")
    with Image.open(path) as source:
        return ImageOps.autocontrast(source.convert("L"), cutoff=2)


def wood(p, box, name, dark, light, radius, turn=False):
    x0, y0, x1, y1 = pixels(box)
    size = (x1 - x0, y1 - y0)
    grain = texture(name)
    if turn:
        grain = grain.transpose(Image.Transpose.ROTATE_90)
    grain = ImageOps.fit(grain, size)
    image = ImageOps.colorize(grain, dark, light).convert("RGBA")
    mask = Image.new("L", size)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size[0] - 1, size[1] - 1), radius * SCALE, fill=255)
    p.image.paste(image, (x0, y0), mask)


@lru_cache(maxsize=None)
def handwriting(size):
    marker = "/System/Library/Fonts/Supplemental/Marker Felt.ttc"
    try:
        return ImageFont.truetype(marker, size * SCALE)
    except OSError:
        return face(size, "Bold")


@lru_cache(maxsize=None)
def lid_face(size):
    source = SOURCES / "fraunces.ttf"
    if not source.is_file():
        return face(size, "Bold")
    font = ImageFont.truetype(source, size * SCALE)
    settings = {b"Optical Size": 20, b"Weight": 720, b"Softness": 75, b"Wonky": 1}
    font.set_variation_by_axes([settings[axis["name"]] for axis in font.get_variation_axes()])
    return font


def lid_heading(p, text, x, y, size, anchor="mm"):
    p.draw.text(pixels((x, y)), text, font=lid_face(size), fill=LID_PRINT, anchor=anchor)


def tape(p, label, cx, cy, width, height, size, angle=0, *, pen=False, paper="#e7dfcb", ink="#252b24"):
    """Fix a torn paper ticket by its blank ends, outside the printed area."""
    margin, tape_inset, gap = 15, 11, 4
    w, h = width + margin * 2, height + 12
    ticket = Panel((w, h))
    cut = Random(label)
    edges = [*range(margin, w - margin, 6), w - margin]
    top = [(x, 5 + cut.randrange(4)) for x in edges]
    bottom = [(x, h - 5 - cut.randrange(4)) for x in reversed(edges)]
    corners = top + bottom
    ticket.draw.polygon([pixels(xy) for xy in corners], fill=paper)
    ticket.line(top, "#f7efdc")
    ticket.line(bottom, "#a69b82")
    clear = Panel((w, h))
    for edge, sign in ((margin, 1), (w - margin, -1)):
        strip = [(edge - sign * 12, 3), (edge + sign * 7, 1),
                 (edge + sign * tape_inset, h - 4), (edge - sign * 8, h - 2)]
        clear.draw.polygon([pixels(xy) for xy in strip], fill=(250, 245, 214, 83))
        clear.line([strip[0], strip[1], strip[2]], (255, 255, 239, 160))
        clear.line([strip[3], strip[0]], (103, 91, 75, 130))
        clear.line([(edge - sign * 2, 7), (edge + sign * 4, h - 6)], (255, 255, 244, 105))
    ticket.image.alpha_composite(clear.image)
    clearance = (width / 2 - tape_inset - gap) * SCALE
    for letter_size in range(size, 0, -1):
        font = handwriting(letter_size) if pen else face(letter_size, "Bold")
        left, _, right, _ = font.getbbox(label, anchor="mm")
        if max(-left, right) <= clearance:
            break
    ticket.draw.text(pixels((w / 2, h / 2 - 1)), label, font=font, fill=ink, anchor="mm")
    turned = ticket.image.rotate(angle, expand=True, resample=Image.Resampling.BICUBIC)
    x, y = pixels((cx, cy))
    origin = (x - turned.width // 2, y - turned.height // 2)
    shadow = Image.new("RGBA", turned.size, (27, 19, 12))
    shadow.putalpha(turned.getchannel("A").filter(ImageFilter.GaussianBlur(3)).point(lambda a: a * 0.48))
    p.image.alpha_composite(shadow, (origin[0] + 2, origin[1] + 5))
    p.image.alpha_composite(turned, origin)


def tray(p, box, felt):
    x0, y0, x1, y1 = box
    p.rect((x0, y0 + 4, x1, y1 + 5), "#2b231b", radius=15)
    p.rect(box, "#382d25", "#634b35", radius=15, weight=2)
    inner = (x0 + 5, y0 + 6, x1 - 5, y1 - 5)
    p.rect(inner, felt, "#17231f", radius=10, weight=2)
    p.line([(x0 + 14, y1 - 2), (x1 - 14, y1 - 2)], "#baa485")
    p.line([(x0 + 16, y0 + 9), (x1 - 16, y0 + 9)], "#101f19")


def case(draft, title):
    name, shadow, light, _, _ = COLORS[draft]
    p = Panel(color="#171a18")
    wood(p, (11, 10, 1269, 616), name, shadow, light, 22, turn=draft != "E")
    p.rect((11, 10, 1268, 615), None, "#554b3c" if draft != "F" else "#70533c", radius=22, weight=2)
    p.rect((20, 19, 1259, 607), None, "#372c25" if draft == "E" else "#a7997f", radius=17)
    for x in (30, 1250):
        for y in (30, 594):
            p.screw(x, y, "#a49b83")
    if draft == "F":
        right = round(75 + lid_face(51).getlength(title) / SCALE + 24)
        p.rect((52, 31, right + 1, 94), "#3c2c21", radius=6)
        p.rect((52, 28, right, 90), "#202c32", "#b89970", radius=5)
        lid_heading(p, title, 75, 57, 51, "lm")
    else:
        tape(p, title.upper(), 223 if draft != "E" else 638, 62, 322, 59, 45, 2 if draft == "D" else -2,
             pen=True)
    return p


def shape_art(p, name, cx, cy, ink, edge):
    if name == "Bar":
        p.rect((cx - 34, cy - 14, cx + 34, cy + 13), ink, edge, radius=5)
        p.line([(cx - 27, cy - 7), (cx + 28, cy - 7)], edge)
    elif name == "Bell":
        contour = [(cx + x, cy + y) for x, y in ((-32, 16), (-24, 8), (-19, -8), (-12, -16),
                                                    (0, -20), (12, -16), (19, -8), (24, 8), (32, 16))]
        p.draw.polygon([pixels(point) for point in contour], fill=ink)
        p.line(contour + [contour[0]], edge, 2)
        p.disk(cx, cy + 19, 4, edge)
    elif name == "Plate":
        contour = [(cx - 33, cy - 9), (cx + 10, cy - 19), (cx + 33, cy + 9), (cx - 9, cy + 19)]
        p.draw.polygon([pixels(point) for point in contour], fill=ink)
        p.line(contour + [contour[0]], edge, 2)
        p.line([(cx - 21, cy - 5), (cx + 8, cy - 13)], edge)
    elif name == "Membrane":
        p.disk(cx, cy, 24, ink, edge)
        p.disk(cx, cy, 18, None, edge)
        for i in range(8):
            ang = i * pi / 4
            p.disk(cx + 22 * cos(ang), cy + 22 * sin(ang), 1.5, edge)
    elif name == "Tube":
        p.rect((cx - 28, cy - 13, cx + 28, cy + 13), ink, edge, radius=5)
        p.arc(cx + 25, cy, 12, 95, 266, edge, 2)
        p.line([(cx - 20, cy - 6), (cx + 17, cy - 6)], edge)
    else:
        p.disk(cx - 31, cy, 5, ink, edge)
        p.disk(cx + 31, cy, 5, ink, edge)
        p.line([(cx - 30, cy), (cx, cy - 12), (cx + 30, cy)], edge, 2)
        p.line([(cx - 30, cy), (cx + 30, cy)], ink, 2)


BODY_COLORS = ("#6f5558", "#a8754d", "#4c6969", "#8b594f", "#586a4c", "#45576d")


def key_tile(draft, name, index, on):
    p = Panel(KEY_SIZE)
    name_wood, _, _, _, accent = COLORS[draft]
    p.rect((3, 7, 128, 109), "#101f18", radius=9)
    wood(p, (4, 3, 126, 103), name_wood, "#5f482e", "#c4b08a", 8)
    p.rect((4, 3, 125, 102), None, accent if on else "#b09b79", radius=8, weight=2)
    p.rect((11, 10, 119, 94), (48, 44, 30, 55) if not on else (255, 244, 207, 48), radius=6)
    if (SOURCES / "shapes-atlas.png").is_file():
        paste_part(p, atlas_part("shapes-atlas.png", index), 65, 43, 83, 58, -34 if name == "Plate" else 0)
    else:
        shape_art(p, name, 65, 46, BODY_COLORS[index], "#362e27")
    p.rect((16, 76, 114, 94), "#d5deb9" if on else "#dbcdb4", radius=2)
    p.text(name.upper(), 65, 84, 15, "#142d23" if on else "#30291e", "Bold", "mm")
    if on:
        p.disk(113, 14, 3.3, "#e0ecc5")
    return p.result()


@lru_cache(maxsize=None)
def hardware(index):
    path = SOURCES / "hardware-atlas.png"
    if not path.is_file():
        fallback = Panel((100, 100))
        colors = ("#345247", "#8d433c", "#e1d7c2", "#e5dfd2", "#625544", "#5f7884")
        if index == 3:
            fallback.rect((22, 10, 78, 90), colors[index], "#968771", radius=10)
        else:
            wood(fallback, (8, 8, 92, 92), "plywood", "#392d21", colors[index], 42)
        fallback.line([(50, 18), (50, 43)], "#3e382f" if index in (2, 3) else "#f0ebd9", 4)
        return fallback.result()
    return atlas_part(path.name, index)


@lru_cache(maxsize=None)
def atlas_part(filename, index):
    with Image.open(SOURCES / filename) as atlas:
        width, height = atlas.width // 3, atlas.height // 2
        x, y = index % 3 * width, index // 3 * height
        cell = atlas.crop((x, y, x + width, y + height))
    alpha = cell.getchannel("A")
    box = alpha.point(lambda a: 255 if a >= 130 else 0).getbbox()
    cell.putalpha(alpha.point(lambda a: max(0, min(255, int((a - 50) * 1.42)))))
    return cell.crop(box)


def paste_part(p, part, cx, cy, width, height, rotation=0):
    sprite = ImageOps.contain(part, pixels((width, height)), Image.Resampling.LANCZOS)
    sprite = sprite.rotate(rotation, resample=Image.Resampling.BICUBIC, expand=True)
    x, y = pixels((cx, cy))
    origin = (x - sprite.width // 2, y - sprite.height // 2)
    shadow = Image.new("RGBA", sprite.size, "#21170d")
    shadow.putalpha(sprite.getchannel("A").point(lambda a: a * .71))
    p.image.alpha_composite(shadow, (origin[0] + 1, origin[1] + 3))
    p.image.alpha_composite(sprite, origin)


def dial(draft, value):
    p = Panel(KNOB_SIZE)
    _, _, _, _, accent = COLORS[draft]
    cx, cy = 34, 30
    p.disk(cx, cy + 1, 27, "#1c2a24", "#929272")
    for i in range(9):
        angle = (141 + 258 * i / 8) * pi / 180
        dot = accent if i / 8 <= value else "#566e5d"
        p.line([(cx + r * cos(angle), cy + r * sin(angle)) for r in (24, 27)], dot)
    paste_part(p, hardware({"D": 0, "E": 4, "F": 2}[draft]), cx, cy - 1, 44, 44, 130 - 260 * value)
    return p.result()


def fader(draft, value):
    p = Panel(FADER_SIZE)
    _, _, _, _, accent = COLORS[draft]
    p.rect((7, 17, 113, 36), "#161c17", "#99916f", radius=7)
    p.line([(15, 26), (105, 26)], "#546e58", 3)
    p.line([(15, 26), (15 + 90 * value, 26)], accent, 2)
    for x in range(14, 108, 15):
        p.line([(x, 13), (x, 9)], "#c2c1a5")
    paste_part(p, hardware(1 if draft == "D" else 3), 16 + 88 * value, 26, 27, 33)
    return p.result()


def paste(p, bitmap, x, y):
    p.image.alpha_composite(bitmap.resize(pixels(bitmap.size), Image.Resampling.LANCZOS), pixels((x, y)))


def write_sounds_tile(skin, title="Resonator"):
    """Use the Painted Lid wordmark and materials in the instrument browser."""
    grain, dark, light, blue, cream = COLORS["F"]
    p = Panel((270, 110), "#171a18")
    case_bounds = (1, 1, 269, 109)
    if (SOURCES / f"{grain}.jpg").is_file():
        wood(p, case_bounds, grain, dark, light, 9, turn=True)
    else:
        p.metal(case_bounds, light, dark, 9, seed=9)
    p.rect((5, 5, 264, 104), None, "#a7997f", radius=7)
    tray(p, (12, 12, 257, 94), blue)
    lid_heading(p, title, 25, 48, 26 if title == "Resonator FX" else 29, "lm")
    p.text("PHYSICAL MODELLING", 27, 72, 10, cream, "Bold")

    p.rect((190, 27, 242, 80), "#263740", "#b89970", radius=6)
    atlas = "shapes-atlas.png"
    if (SOURCES / atlas).is_file():
        paste_part(p, atlas_part(atlas, 3), 216, 53, 41, 41)
    else:
        shape = Panel((60, 60))
        shape_art(shape, "Membrane", 30, 30, "#c5aa7c", "#674b33")
        paste_part(p, shape.image, 216, 53, 48, 48)

    images = skin / "browser_images"
    images.mkdir(parents=True, exist_ok=True)
    p.result().convert("RGB").save(images / "soundsmode.png", optimize=True)
    write_track_edit_icon(images)


def write_track_edit_icon(images):
    """Render the round 64 x 64 Track Edit icon in Painted Lid's wood and slate-blue palette."""
    from skin_art import track_edit_icon

    grain, dark, light, blue, cream = COLORS["F"]
    badge = Panel((128, 128), "#243d52")
    if (SOURCES / f"{grain}.jpg").is_file():
        wood(badge, (0, 0, 128, 128), grain, "#6e4b2c", "#d9ad73", 0, turn=True)
    else:
        badge.rect((0, 0, 128, 128), "#c5985f")
    # Warm painted wood rim framing the Painted Lid slate-blue felt disc.
    badge.disk(64, 64, 52, blue, cream)
    badge.disk(64, 64, 46, None, "#b89970")
    images.mkdir(parents=True, exist_ok=True)
    track_edit_icon(badge.result(), str(images / "trackedit.png"), glow="auto")
