#!/usr/bin/env python3
"""
Bakes the darkroom's prints, film and labels into one texture set the art pipeline imports.

    python Tools/make_darkroom_art.py

Writes darkroom_paper (_Diffuse / _nor_dx / _arm) into Art/Source/Textures: a 2048 atlas of the
rectangles below (pixel x, y, w, h), shared with Tools/make_darkroom.py (ATLAS) and
DarkroomActor.cpp (DarkroomRects):

    wedding   the same wedding photograph as on her nightstand upstairs: he printed it here
    family    the same beach photograph as under the bedroom's television
    violin    the girl with her violin, at a music stand
    house     this house on a summer afternoon, the lawn mown
    dark_a    a print left too long under the enlarger: nearly black, two figures under an umbrella
              only just there in it
    dark_b    another, black through
    road      the print in the fixer: a wet road at night, two lamps far off, rain. Pale, as a print
              is that was pulled out of the developer too soon
    contact   a contact sheet: thirty frames, the family's summer, some ringed in grease pencil
    negs      a strip of colour negative: orange base, six frames, sprocket holes
    dev, stop, fix   the chemical bottles' labels (ARGENTA, an invented maker), each with its step
              in the process in a ring: 1, 2, 3. The only place the order of the trays is shown
              (the developing puzzle, 12-19)
    car0..car6   the print the detective develops himself (the puzzle): the user's photograph of
              the family by their new car, with 11 10 burned into its corner in orange, as an old
              camera dated its pictures. car0 is the blank sheet, car6 the finished print; the ones
              between are the image rising in the developer (DarkroomActor.cpp steps through them)
    howto     ARGENTA's instruction card, pinned over the sink (the user's ask, 12-19): how a print is
              made, the enlarger first, then the three baths in turn
    tape_dev, tape_stop, tape_fix   masking tape on the bench rail in front of each tray, the
              chemical's name on it in grease pencil
    timer     the darkroom timer's dial, sixty seconds round

Printed things say what printed things say (a maker, a chemical, the seconds); nothing written says
anything (the 09-30 decision). Faces small and soft, as in the bedroom's photographs.
"""

import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from make_bedroom_art import PICTURES as BEDROOM_PICTURES, make_family, make_wedding, photo_finish
from make_cellar_art import FONT_BLACK, FONT_BOLD, FONT_REGULAR, SS, TEXTURES, age_paper, centred, font, noise
from make_library_art import normal_from_height, paint, portrait_head, save_set, soft_shape, to_u8

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PREVIEW = os.path.join(ROOT, "Saved", "DarkroomPreview")
SIZE = 2048

# Must stay in step with make_darkroom.py (ATLAS) and DarkroomActor.cpp (DarkroomRects).
RECTS = {
    "wedding": (0, 0, 256, 320),
    "family": (272, 0, 320, 256),
    "violin": (608, 0, 256, 320),
    "house": (880, 0, 320, 256),
    "dark_a": (1216, 0, 256, 320),
    "dark_b": (1488, 0, 320, 256),
    "road": (0, 336, 320, 256),
    "contact": (336, 336, 512, 640),
    "negs": (864, 336, 1024, 128),
    "dev": (864, 480, 256, 320),
    "stop": (1136, 480, 256, 320),
    "fix": (1408, 480, 256, 320),
    "timer": (1680, 480, 256, 256),
    "filmbox": (0, 992, 256, 384),
    "canister": (272, 992, 256, 96),
    "mountains": (560, 1000, 384, 256),
    "wall": (960, 1000, 256, 320),
    # The developing puzzle (12-19): the print's stages, then the trays' tapes.
    "car0": (0, 1392, 320, 256),
    "car1": (336, 1392, 320, 256),
    "car2": (672, 1392, 320, 256),
    "car3": (1008, 1392, 320, 256),
    "car4": (1344, 1392, 320, 256),
    "car5": (1680, 1392, 320, 256),
    "car6": (0, 1664, 320, 256),
    "tape_dev": (336, 1664, 240, 56),
    "tape_stop": (592, 1664, 240, 56),
    "tape_fix": (848, 1664, 240, 56),
    "howto": (1104, 1664, 512, 340),
}

# The print's stages in the developer: car0 is the blank sheet, CAR_STAGES - 1 the finished print.
CAR_STAGES = 7
# The code burned into the print's corner. Must match DarkroomActor.h (DarkroomPrint::Code).
PRINT_CODE = "1110"


def grid(name):
    w, h = RECTS[name][2:]
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    return w, h, yy, xx


def make_violin():
    """The girl at a music stand, the violin up under her chin, a window behind. Portrait."""
    w, h, yy, xx = grid("violin")
    rgb = np.array([0.70, 0.64, 0.55]) * (0.9 + 0.2 * noise(w, h, 30, 801))[..., None]
    window = soft_shape(w, h, lambda d: d.rectangle([150, 30, 240, 180], fill=255), 3)
    rgb = paint(rgb, window, (0.92, 0.90, 0.84), None, 0.9)
    floor = soft_shape(w, h, lambda d: d.rectangle([0, 250, w, h], fill=255), 2)
    rgb = paint(rgb, floor, (0.42, 0.30, 0.20), 0.85 + 0.15 * np.sin(xx / 6.0) ** 2)
    stand = soft_shape(w, h, lambda d: (d.line([(200, 160), (200, 290)], fill=255, width=4), d.rectangle([168, 140, 232, 170], fill=255)), 1.5)
    rgb = paint(rgb, stand, (0.10, 0.09, 0.08), None, 0.95)
    dress = soft_shape(w, h, lambda d: d.polygon([(70, 300), (80, 190), (100, 160), (140, 160), (160, 190), (170, 300)], fill=255), 3)
    rgb = paint(rgb, dress, (0.36, 0.42, 0.60), 0.75 + 0.3 * np.clip(1 - ((xx - 120) / 50) ** 2, 0, 1))
    violin = soft_shape(w, h, lambda d: d.polygon([(132, 150), (178, 168), (172, 182), (126, 164)], fill=255), 1.5)
    rgb = paint(rgb, violin, (0.40, 0.18, 0.06), None, 0.95)
    bow = soft_shape(w, h, lambda d: d.line([(100, 200), (190, 130)], fill=255, width=2), 1)
    rgb = paint(rgb, bow, (0.85, 0.80, 0.70), None, 0.8)
    rgb = portrait_head(rgb, w, h, 120, 134, 15, 18, (0.88, 0.70, 0.58), (0.52, 0.36, 0.18),
                        lambda d: (d.ellipse([102, 110, 138, 150], fill=255), d.ellipse([126, 128, 142, 176], fill=255)), 803)
    return photo_finish(rgb, 805)


def make_house():
    """The house in summer, from the lawn: the grey façade, its windows, the trees either side."""
    w, h, yy, xx = grid("house")
    rgb = np.array([0.60, 0.70, 0.82]) * (1 - yy / h * 0.2)[..., None]
    trees = soft_shape(w, h, lambda d: (d.ellipse([-40, 40, 90, 200], fill=255), d.ellipse([240, 30, 370, 210], fill=255)), 6)
    rgb = paint(rgb, trees, (0.16, 0.26, 0.12), 0.8 + 0.4 * noise(w, h, 10, 811))
    house = soft_shape(w, h, lambda d: (d.rectangle([70, 80, 250, 200], fill=255), d.polygon([(60, 82), (160, 30), (260, 82)], fill=255)), 1.5)
    rgb = paint(rgb, house, (0.56, 0.54, 0.50), 0.9 + 0.1 * noise(w, h, 20, 813))
    for cx in (100, 140, 180, 220):
        for cy in (100, 150):
            win = soft_shape(w, h, lambda d, cx=cx, cy=cy: d.rectangle([cx - 8, cy - 14, cx + 8, cy + 14], fill=255), 1)
            rgb = paint(rgb, win, (0.12, 0.13, 0.15), None, 0.95)
    lawn = soft_shape(w, h, lambda d: d.rectangle([0, 200, w, h], fill=255), 2)
    rgb = paint(rgb, lawn, (0.30, 0.44, 0.18), 0.85 + 0.25 * noise(w, h, 6, 815))
    return photo_finish(rgb, 817)


def overexposed(rgb, seed, amount):
    """A print left under the lamp: the blacks gone solid, the highlights grey, a ghost of the
    picture left in the middle tones."""
    lum = rgb.mean(axis=-1, keepdims=True)
    dark = np.clip(lum - amount, 0.0, 1.0) * 0.35 + 0.02
    h, w, _ = rgb.shape
    dark *= (0.85 + 0.3 * noise(w, h, 40, seed))[..., None]
    return np.concatenate([dark * 1.05, dark, dark * 0.95], axis=-1)


def make_dark_a():
    """Two figures under an umbrella on a pavement, printed far too dark: there, if you look."""
    w, h, yy, xx = grid("dark_a")
    rgb = np.array([0.80, 0.80, 0.80]) * np.ones((h, w, 1))
    umbrella = soft_shape(w, h, lambda d: d.chord([60, 80, 200, 170], 180, 360, fill=255), 2)
    rgb = paint(rgb, umbrella, (0.45, 0.45, 0.45))
    woman = soft_shape(w, h, lambda d: (d.polygon([(110, 300), (114, 150), (150, 150), (156, 300)], fill=255), d.ellipse([118, 116, 146, 148], fill=255)), 3)
    rgb = paint(rgb, woman, (0.55, 0.55, 0.55))
    girl = soft_shape(w, h, lambda d: (d.polygon([(80, 300), (84, 210), (108, 210), (112, 300)], fill=255), d.ellipse([84, 184, 106, 208], fill=255)), 3)
    rgb = paint(rgb, girl, (0.58, 0.58, 0.58))
    return overexposed(rgb, 821, 0.38)


def make_dark_b():
    w, h, yy, xx = grid("dark_b")
    rgb = np.array([0.6, 0.6, 0.6]) * (0.9 + 0.2 * noise(w, h, 50, 825))[..., None]
    return overexposed(rgb, 827, 0.55)


def make_road():
    """A wet road at night, from a car: the verge, the crown of the road shining, two lamps far off
    and the rain across them. Underdeveloped: grey where it should be black, the lamps hardly white."""
    w, h, yy, xx = grid("road")
    rgb = np.ones((h, w, 3), dtype=np.float32) * 0.18
    road = soft_shape(w, h, lambda d: d.polygon([(0, h), (130, 120), (190, 120), (w, h)], fill=255), 3)
    rgb = paint(rgb, road, (0.30, 0.30, 0.31), 0.8 + 0.4 * np.clip((yy - 120) / 140, 0, 1))
    sheen = soft_shape(w, h, lambda d: d.polygon([(150, 125), (170, 125), (200, h), (120, h)], fill=255), 8)
    rgb = paint(rgb, sheen, (0.62, 0.62, 0.62), None, 0.6)
    for cx in (150, 172):
        lamp = soft_shape(w, h, lambda d, cx=cx: d.ellipse([cx - 5, 112, cx + 5, 122], fill=255), 2)
        glow = soft_shape(w, h, lambda d, cx=cx: d.ellipse([cx - 22, 96, cx + 22, 138], fill=255), 12)
        rgb = paint(rgb, glow, (0.70, 0.70, 0.68), None, 0.5)
        rgb = paint(rgb, lamp, (0.95, 0.95, 0.92))
    rain = Image.new("L", (w, h), 0)
    d = ImageDraw.Draw(rain)
    rng = np.random.default_rng(831)
    for _ in range(260):
        x, y = rng.uniform(0, w), rng.uniform(0, h)
        d.line([(x, y), (x - 3, y + rng.uniform(8, 18))], fill=int(rng.uniform(60, 160)), width=1)
    rgb = paint(rgb, np.asarray(rain, dtype=np.float32) / 255.0, (0.75, 0.75, 0.75), None, 0.5)
    # Pulled too soon: the whole print lifted towards the paper's grey, and uneven where the
    # developer did not reach.
    rgb = rgb * 0.55 + 0.32
    rgb *= (0.9 + 0.2 * noise(w, h, 60, 833))[..., None]
    gray = rgb.mean(axis=-1, keepdims=True)
    return np.clip(np.concatenate([gray, gray, gray * 0.97], axis=-1), 0, 1)


def thumbnails():
    """Thirty small frames for the contact sheet: the family's prints, cropped and repeated."""
    w_p, h_p = BEDROOM_PICTURES["family"][2:]
    sources = [make_family(), make_wedding(), make_violin(), make_house()]
    frames = []
    rng = np.random.default_rng(841)
    for k in range(30):
        src = sources[k % 4]
        sh, sw, _ = src.shape
        cw, ch = int(sw * rng.uniform(0.6, 0.9)), int(sh * rng.uniform(0.6, 0.9))
        x0, y0 = int(rng.uniform(0, sw - cw)), int(rng.uniform(0, sh - ch))
        crop = src[y0:y0 + ch, x0:x0 + cw]
        img = Image.fromarray(to_u8(crop)).resize((70, 52), Image.LANCZOS)
        frames.append(np.asarray(img, dtype=np.float32) / 255.0)
    return frames


def make_contact():
    """Six strips of five frames in black film rebate on a white sheet, three frames ringed."""
    w, h, yy, xx = grid("contact")
    rgb = np.ones((h, w, 3), dtype=np.float32) * np.array([0.88, 0.87, 0.84])
    frames = thumbnails()
    ring = Image.new("L", (w, h), 0)
    rd = ImageDraw.Draw(ring)
    for row in range(6):
        y = 40 + row * 98
        rgb[y - 10:y + 66, 20:w - 20] = 0.04
        for col in range(5):
            x = 34 + col * 92
            gray = frames[row * 5 + col].mean(axis=-1, keepdims=True)
            rgb[y:y + 52, x:x + 70] = np.concatenate([gray, gray, gray], axis=-1) * 0.85 + 0.04
            if (row, col) in ((0, 2), (2, 4), (4, 1)):
                rd.ellipse([x - 8, y - 8, x + 78, y + 60], outline=255, width=3)
    rgb = paint(rgb, np.asarray(ring.filter(ImageFilter.GaussianBlur(0.8)), dtype=np.float32) / 255.0, (0.70, 0.12, 0.08))
    return age_paper(rgb, 843, foxing=0.3, damp=0.3, edge=0.5, dust=0.5)


def make_negs():
    """A strip of colour negative: the orange mask, six frames of the summer inverted, holes."""
    w, h, yy, xx = grid("negs")
    base = np.array([0.72, 0.42, 0.22])
    rgb = np.ones((h, w, 3), dtype=np.float32) * base
    frames = thumbnails()
    for k in range(6):
        x = 20 + k * 166
        img = Image.fromarray(to_u8(frames[k * 3])).resize((150, 84), Image.LANCZOS)
        f = np.asarray(img, dtype=np.float32) / 255.0
        rgb[22:106, x:x + 150] = (1.0 - f) * base * 1.1 + base * 0.15
    for x in range(8, w, 24):
        for y in (4, h - 16):
            rgb[y:y + 12, x:x + 12] = 0.05
    rgb *= (0.92 + 0.12 * noise(w, h, 30, 851))[..., None]
    return np.clip(rgb, 0, 1)


def make_label(name, title, step, seed):
    """A chemical bottle's paper label: the maker, the chemical, a rule, and the chemical's step in
    the process, large, in a ring: the one place the room says which tray comes first."""
    w, h, yy, xx = grid(name)
    img = Image.new("RGB", (w * SS, h * SS), (226, 214, 186))
    d = ImageDraw.Draw(img)
    d.rectangle([10 * SS, 10 * SS, (w - 10) * SS, (h - 10) * SS], outline=(30, 26, 22), width=3 * SS)
    centred(d, "ARGENTA", w * SS / 2, 34 * SS, font(FONT_BOLD, 30), (120, 28, 22), spacing=4 * SS)
    d.line([(30 * SS, 96 * SS), ((w - 30) * SS, 96 * SS)], fill=(30, 26, 22), width=2 * SS)
    lines = title.split("\n")
    for k, line in enumerate(lines):
        centred(d, line, w * SS / 2, (130 + k * 46) * SS, font(FONT_BOLD, 30), (28, 24, 20))
    cx, cy, r = w * SS / 2, 258 * SS, 36 * SS
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=(120, 28, 22), width=4 * SS)
    centred(d, str(step), cx, cy - 41 * SS, font(FONT_BLACK, 54), (28, 24, 20))
    img = img.resize((w, h), Image.LANCZOS)
    rgb = np.asarray(img, dtype=np.float32) / 255.0
    # Chemical runs down the label, and the stain where a wet thumb held it.
    run = soft_shape(w, h, lambda dd: dd.rectangle([int(w * 0.6), 0, int(w * 0.68), h], fill=255), 6)
    rgb = paint(rgb, run * (0.5 + 0.5 * noise(w, h, 20, seed)), (0.55, 0.45, 0.28), None, 0.6)
    return age_paper(rgb, seed, foxing=0.8, damp=0.8, edge=0.9, dust=0.7)


def make_timer():
    """A darkroom timer's face: sixty seconds round, every fifth figured, on a black dial."""
    w, h, yy, xx = grid("timer")
    img = Image.new("RGB", (w * SS, h * SS), (18, 18, 18))
    d = ImageDraw.Draw(img)
    cx, cy, r = w * SS / 2, h * SS / 2, w * SS * 0.46
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=(200, 196, 180), width=2 * SS)
    for k in range(60):
        a = math.radians(k * 6 - 90)
        r0 = r * (0.80 if k % 5 == 0 else 0.88)
        d.line([(cx + math.cos(a) * r0, cy + math.sin(a) * r0), (cx + math.cos(a) * r * 0.95, cy + math.sin(a) * r * 0.95)],
               fill=(200, 196, 180), width=(3 if k % 5 == 0 else 1) * SS)
        if k % 5 == 0:
            text = str(k)
            fnt = font(FONT_BOLD, 20)
            tw = d.textlength(text, font=fnt)
            d.text((cx + math.cos(a) * r * 0.64 - tw / 2, cy + math.sin(a) * r * 0.64 - 12 * SS), text, font=fnt, fill=(200, 196, 180))
    centred(d, "ARGENTA", cx, cy + r * 0.25, font(FONT_REGULAR, 14), (150, 40, 30), spacing=2 * SS)
    img = img.resize((w, h), Image.LANCZOS)
    return np.asarray(img, dtype=np.float32) / 255.0


def make_filmbox():
    """The front of a box of roll film: a yellow carton, a red band, the maker and the exposures."""
    w, h, yy, xx = grid("filmbox")
    img = Image.new("RGB", (w * SS, h * SS), (214, 160, 20))
    d = ImageDraw.Draw(img)
    d.rectangle([0, int(h * 0.55) * SS, w * SS, int(h * 0.78) * SS], fill=(160, 30, 22))
    centred(d, "ARGENTA", w * SS / 2, 40 * SS, font(FONT_BOLD, 34), (30, 20, 12), spacing=3 * SS)
    centred(d, "FILM", w * SS / 2, 100 * SS, font(FONT_BOLD, 52), (30, 20, 12))
    centred(d, "36 EXP", w * SS / 2, int(h * 0.60) * SS, font(FONT_BOLD, 34), (240, 220, 180))
    centred(d, "ISO 400", w * SS / 2, int(h * 0.84) * SS, font(FONT_REGULAR, 26), (30, 20, 12))
    img = img.resize((w, h), Image.LANCZOS)
    rgb = np.asarray(img, dtype=np.float32) / 255.0
    return age_paper(rgb, 881, foxing=0.3, damp=0.4, edge=0.8, dust=0.6)


def make_canister():
    """The label round a 35mm cassette: yellow and black, the maker along it."""
    w, h, yy, xx = grid("canister")
    img = Image.new("RGB", (w * SS, h * SS), (210, 156, 22))
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, int(w * 0.28) * SS, h * SS], fill=(24, 20, 16))
    centred(d, "ARGENTA 400", w * SS * 0.62, 30 * SS, font(FONT_BOLD, 26), (30, 20, 12))
    img = img.resize((w, h), Image.LANCZOS)
    return np.asarray(img, dtype=np.float32) / 255.0


FAMILY_BEACH_SOURCE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Art", "Source", "Reference", "Photos", "family_beach.png")
# Crop of the source (x, y, w, h), 5:4 like the print: the three of them to the knees.
FAMILY_BEACH_CROP = (0, 10, 341, 273)


def make_family_beach():
    """The user's photograph of the family on the shore (made in Google Flow), on the drying line."""
    if not os.path.exists(FAMILY_BEACH_SOURCE):
        return make_family()
    x, y, w, h = FAMILY_BEACH_CROP
    rw, rh = RECTS["family"][2:]
    img = Image.open(FAMILY_BEACH_SOURCE).convert("RGB").crop((x, y, x + w, y + h)).resize((rw, rh), Image.LANCZOS)
    return photo_finish(np.asarray(img, dtype=np.float32) / 255.0, 1301)


WEDDING_KISS_SOURCE = os.path.join(os.path.dirname(FAMILY_BEACH_SOURCE), "wedding_kiss.png")
# Crop of the source (x, y, w, h), 4:5 like the print: the kiss at the altar.
WEDDING_KISS_CROP = (148, 0, 485, 606)


def make_wedding_kiss():
    """The user's photograph of the kiss at the altar (made in Google Flow), on the drying line."""
    if not os.path.exists(WEDDING_KISS_SOURCE):
        return make_wedding()
    x, y, w, h = WEDDING_KISS_CROP
    rw, rh = RECTS["wedding"][2:]
    img = Image.open(WEDDING_KISS_SOURCE).convert("RGB").crop((x, y, x + w, y + h)).resize((rw, rh), Image.LANCZOS)
    return photo_finish(np.asarray(img, dtype=np.float32) / 255.0, 1303)


BIRTHDAY_SOURCE = os.path.join(os.path.dirname(FAMILY_BEACH_SOURCE), "birthday_violin.png")
# Crop of the source (x, y, w, h), 4:5 like the print: the cake and the girl with her violin.
BIRTHDAY_CROP = (95, 0, 483, 604)


def make_birthday():
    """The user's photograph of the girl's birthday in the garden (made in Google Flow), on the line."""
    if not os.path.exists(BIRTHDAY_SOURCE):
        return make_violin()
    x, y, w, h = BIRTHDAY_CROP
    rw, rh = RECTS["violin"][2:]
    img = Image.open(BIRTHDAY_SOURCE).convert("RGB").crop((x, y, x + w, y + h)).resize((rw, rh), Image.LANCZOS)
    return photo_finish(np.asarray(img, dtype=np.float32) / 255.0, 1305)


UMBRELLAS_SOURCE = os.path.join(os.path.dirname(FAMILY_BEACH_SOURCE), "umbrellas_rain.png")
# Crop of the source (x, y, w, h), 4:5 like the print: the two of them under their umbrellas.
UMBRELLAS_CROP = (252, 0, 486, 607)


def make_umbrellas():
    """The user's photograph of the woman and the girl under umbrellas in the rain (made in Google
    Flow), in place of the over-exposed print of the same two (dark_a, also the test strip)."""
    if not os.path.exists(UMBRELLAS_SOURCE):
        return make_dark_a()
    x, y, w, h = UMBRELLAS_CROP
    rw, rh = RECTS["dark_a"][2:]
    img = Image.open(UMBRELLAS_SOURCE).convert("RGB").crop((x, y, x + w, y + h)).resize((rw, rh), Image.LANCZOS)
    return photo_finish(np.asarray(img, dtype=np.float32) / 255.0, 1307)


FAMILY_IRELAND_SOURCE = os.path.join(os.path.dirname(FAMILY_BEACH_SOURCE), "family_ireland.png")
# Crop of the source (x, y, w, h), 5:4 like the print: the three of them, the ruins behind.
FAMILY_IRELAND_CROP = (5, 0, 760, 608)


def make_family_ireland():
    """The user's photograph of the three of them by the ruins in the hills (made in Google Flow),
    pinned on the door in place of the house in summer. The contact sheet still draws make_house()."""
    if not os.path.exists(FAMILY_IRELAND_SOURCE):
        return make_house()
    x, y, w, h = FAMILY_IRELAND_CROP
    rw, rh = RECTS["house"][2:]
    img = Image.open(FAMILY_IRELAND_SOURCE).convert("RGB").crop((x, y, x + w, y + h)).resize((rw, rh), Image.LANCZOS)
    return photo_finish(np.asarray(img, dtype=np.float32) / 255.0, 1309)


MOUNTAINS_SOURCE = os.path.join(os.path.dirname(FAMILY_BEACH_SOURCE), "karst_mountains.png")
# Crop of the source (x, y, w, h), 3:2 like the print; the top right corner carries a UI icon, so
# the crop stops under it.
MOUNTAINS_CROP = (0, 50, 1000, 667)


def make_mountains():
    """Green conical hills under haze: Willian Justen de Vasconcellos on Unsplash (Unsplash License,
    free; Art/CREDITS.md), a holiday print on the drying line."""
    x, y, w, h = MOUNTAINS_CROP
    rw, rh = RECTS["mountains"][2:]
    img = Image.open(MOUNTAINS_SOURCE).convert("RGB").crop((x, y, x + w, y + h)).resize((rw, rh), Image.LANCZOS)
    return photo_finish(np.asarray(img, dtype=np.float32) / 255.0, 1315)


def stock_print(name, source, crop, seed):
    """A free stock photograph (Art/CREDITS.md) cropped to a print's rectangle, aged like the others."""
    x, y, w, h = crop
    rw, rh = RECTS[name][2:]
    img = Image.open(os.path.join(os.path.dirname(FAMILY_BEACH_SOURCE), source)).convert("RGB")
    img = img.crop((x, y, x + w, y + h)).resize((rw, rh), Image.LANCZOS)
    return photo_finish(np.asarray(img, dtype=np.float32) / 255.0, seed)


CAR_SOURCE = "family_car.png"
# Crop of the source (x, y, w, h): the three of them and the car, to the print's 5:4.
CAR_CROP = (90, 0, 778, 622)
# Seven segments of a date-back's LED figures: a, b, c, d, e, f, g (top, top right, bottom right,
# bottom, bottom left, top left, middle).
SEGMENTS = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "6": "afgedc",
            "7": "abc", "8": "abcdefg", "9": "abcdfg"}


def seven_segment(d, x, y, digit, w, h, t, fill):
    """One figure of an old camera's date stamp, its top left corner at x, y."""
    xs = {"l": x, "r": x + w - t}
    ys = {"t": y, "m": y + (h - t) / 2, "b": y + h - t}
    bars = {"a": (xs["l"], ys["t"], w, t), "g": (xs["l"], ys["m"], w, t), "d": (xs["l"], ys["b"], w, t),
            "f": (xs["l"], ys["t"], t, (h + t) / 2), "b": (xs["r"], ys["t"], t, (h + t) / 2),
            "e": (xs["l"], ys["m"], t, (h + t) / 2), "c": (xs["r"], ys["m"], t, (h + t) / 2)}
    for seg in SEGMENTS[digit]:
        bx, by, bw, bh = bars[seg]
        d.rectangle([bx, by, bx + bw, by + bh], fill=fill)


def date_stamp(rgb):
    """The code burned into the print's bottom right corner in orange, as a camera dated its
    pictures: two pairs of figures, 11 10, a hair of glow round them where the light spread."""
    h, w, _ = rgb.shape
    glow = Image.new("L", (w * SS, h * SS), 0)
    d = ImageDraw.Draw(glow)
    fw, fh, ft, gap, pair = 13 * SS, 24 * SS, 4 * SS, 5 * SS, 11 * SS
    total = 4 * fw + 2 * gap + pair
    x = (w - 20) * SS - total
    y = (h - 20) * SS - fh
    for k, digit in enumerate(PRINT_CODE):
        seven_segment(d, x, y, digit, fw, fh, ft, 255)
        x += fw + (pair if k == 1 else gap)
    glow = glow.resize((w, h), Image.LANCZOS)
    core = np.asarray(glow, dtype=np.float32) / 255.0
    halo = np.asarray(glow.filter(ImageFilter.GaussianBlur(2.2)), dtype=np.float32) / 255.0
    orange = np.array([1.0, 0.52, 0.12])
    out = rgb * (1.0 - core[..., None]) + orange * core[..., None]
    return np.clip(out + orange * halo[..., None] * 0.35, 0, 1)


def make_car_stages():
    """The print he develops: the user's photograph of the family by their new car, the date stamp
    in its corner, and the image rising out of a blank sheet in the developer. Shadows come up
    first, the highlights last, as on real paper."""
    x, y, w, h = CAR_CROP
    rw, rh = RECTS["car0"][2:]
    img = Image.open(os.path.join(os.path.dirname(FAMILY_BEACH_SOURCE), CAR_SOURCE)).convert("RGB")
    img = img.crop((x, y, x + w, y + h)).resize((rw, rh), Image.LANCZOS)
    full = photo_finish(date_stamp(np.asarray(img, dtype=np.float32) / 255.0), 1331)
    paper = np.array([0.90, 0.88, 0.84])
    density = np.clip((paper - full) / paper, 0, 1)
    mean = density.mean(axis=2, keepdims=True)
    stages = []
    for k in range(CAR_STAGES):
        t = k / (CAR_STAGES - 1)
        a = np.clip((t * 1.6 - (1.0 - mean) * 0.6) / 1.0, 0, 1)
        a = a * a * (3 - 2 * a)
        stage = full if k == CAR_STAGES - 1 else paper - (paper - full) * a
        stages.append(np.clip(stage, 0, 1))
    return stages


def make_howto():
    """The paper maker's card, pinned up over the sink: how a print is made, in four lines."""
    w, h, yy, xx = grid("howto")
    img = Image.new("RGB", (w * SS, h * SS), (228, 216, 190))
    d = ImageDraw.Draw(img)
    d.rectangle([10 * SS, 10 * SS, (w - 10) * SS, (h - 10) * SS], outline=(30, 26, 22), width=3 * SS)
    ink = (28, 24, 20)
    centred(d, "ARGENTA", w * SS / 2, 22 * SS, font(FONT_BOLD, 30), (120, 28, 22), spacing=4 * SS)
    centred(d, "MAKING A PRINT", w * SS / 2, 64 * SS, font(FONT_BOLD, 26), ink, spacing=2 * SS)
    d.line([(60 * SS, 104 * SS), ((w - 60) * SS, 104 * SS)], fill=ink, width=2 * SS)
    centred(d, "First, expose the paper", w * SS / 2, 118 * SS, font(FONT_REGULAR, 24), ink)
    centred(d, "under the enlarger.", w * SS / 2, 150 * SS, font(FONT_REGULAR, 24), ink)
    centred(d, "Then the baths, in turn:", w * SS / 2, 192 * SS, font(FONT_REGULAR, 24), ink)
    for k, word in enumerate(("1  DEVELOPER", "2  STOP BATH", "3  FIXER")):
        centred(d, word, w * SS / 2, (232 + k * 30) * SS, font(FONT_BOLD, 24), ink)
    img = img.resize((w, h), Image.LANCZOS)
    rgb = np.asarray(img, dtype=np.float32) / 255.0
    return age_paper(rgb, 891, foxing=0.6, damp=0.5, edge=0.8, dust=0.6)


def make_tape(name, word, seed):
    """A strip of masking tape stuck on the bench rail, the chemical written on it in grease pencil."""
    w, h, yy, xx = grid(name)
    img = Image.new("RGB", (w * SS, h * SS), (206, 186, 140))
    d = ImageDraw.Draw(img)
    centred(d, word, w * SS / 2, 4 * SS, font(FONT_BOLD, 26), (24, 20, 18), spacing=2 * SS)
    img = img.resize((w, h), Image.LANCZOS)
    rgb = np.asarray(img, dtype=np.float32) / 255.0
    # Torn ends: a ragged edge of the bench showing through at each end.
    edge = noise(w, h, 6, seed) * 10
    torn = (xx < 6 + edge) | (xx > w - 7 - edge)
    rgb[torn] = np.array([0.20, 0.16, 0.11])
    return age_paper(rgb, seed, foxing=0.3, damp=0.6, edge=0.5, dust=0.8)


def main():
    os.makedirs(PREVIEW, exist_ok=True)
    atlas = np.ones((SIZE, SIZE, 3), dtype=np.float32) * np.array([0.80, 0.78, 0.72])
    makers = {
        "wedding": make_wedding_kiss, "family": make_family_beach, "violin": make_birthday, "house": make_family_ireland,
        "dark_a": make_umbrellas, "dark_b": lambda: stock_print("dark_b", "cow.png", (0, 80, 374, 299), 1317),
        "road": lambda: stock_print("road", "surfer.png", (40, 0, 651, 521), 1319), "contact": make_contact, "negs": make_negs,
        "dev": lambda: make_label("dev", "DEVELOPER", 1, 861), "stop": lambda: make_label("stop", "STOP\nBATH", 2, 862),
        "fix": lambda: make_label("fix", "FIXER", 3, 863), "timer": make_timer,
        "filmbox": make_filmbox, "canister": make_canister,
        "mountains": make_mountains,
        "wall": lambda: stock_print("wall", "great_wall.png", (5, 40, 492, 615), 1321),
        "tape_dev": lambda: make_tape("tape_dev", "DEVELOPER", 881), "tape_stop": lambda: make_tape("tape_stop", "STOP", 882),
        "tape_fix": lambda: make_tape("tape_fix", "FIXER", 883), "howto": make_howto,
    }
    for k, stage in enumerate(make_car_stages()):
        makers["car%d" % k] = (lambda img: lambda: img)(stage)
    for name, make in makers.items():
        x, y, w, h = RECTS[name]
        tile = make()
        # The bedroom's prints come back with their white border: fit them to the rectangle.
        if tile.shape[0] != h or tile.shape[1] != w:
            tile = np.asarray(Image.fromarray(to_u8(tile)).resize((w, h), Image.LANCZOS), dtype=np.float32) / 255.0
        atlas[y:y + h, x:x + w] = tile
    # Prints are glossy paper, labels matt, film a little shiny.
    arm = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    arm[..., 0] = 1.0
    arm[..., 1] = 0.85
    for name in ("wedding", "family", "violin", "house", "dark_a", "dark_b", "road", "negs", "mountains", "wall") + tuple(
            "car%d" % k for k in range(CAR_STAGES)):
        x, y, w, h = RECTS[name]
        arm[y:y + h, x:x + w, 1] = 0.4
    height = noise(SIZE, SIZE, 200, 871, octaves=2) * 0.2
    save_set("darkroom_paper", atlas, normal_from_height(height, 1.0), to_u8(arm))
    Image.fromarray(to_u8(atlas), "RGB").resize((1024, 1024), Image.LANCZOS).save(os.path.join(PREVIEW, "darkroom_paper.png"))
    print("Wrote darkroom_paper to", TEXTURES)


if __name__ == "__main__":
    main()
