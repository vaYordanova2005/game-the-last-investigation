#!/usr/bin/env python3
"""
Bakes what is written on the backs of the family's photographs.

    python Tools/make_photo_backs.py

Writes photo_backs (_Diffuse / _nor_dx / _arm) into Art/Source/Textures: a 2048 atlas of three backs
(BACKS below, shared with MasterBedroomActor.cpp and DarkroomActor.cpp: PhotoBack). Each is the text
the user approved for the notebook (12-09, 12-22), in the same hand (Caveat, SIL OFL), written on the
back of the very photograph it is about. Import: build_art.py -ArtStage=surfaces -ArtOnly=photo_backs.
"""
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

from make_cellar_art import TEXTURES, age_paper, noise
from make_library_art import normal_from_height, save_set, to_u8

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT = os.path.join(ROOT, "Content", "Fonts", "Caveat-Regular.ttf")
SIZE = 2048

# name -> x, y, w, h: the proportions of the prints they are on.
BACKS = {
    "family": (0, 0, 1280, 1024),
    "car": (0, 1024, 1280, 1024),
    "kiss": (1280, 0, 768, 960),
}

TEXTS = {
    "kiss": ("Eleanor", [
        "The first time I saw Eleanor she was laughing at me. I had walked into the wrong lecture and sat through all of it rather than get up, and she was the only one in the room who noticed.",
        "We were married on the 14th of June. I was so nervous I dropped the ring, and the whole church watched it roll under the front pew. She said that was how she knew it would last: it came back.",
        "She has never asked much of me. Only that, whatever happens, I come home."]),
    "family": ("Lily", [
        "Lily was born in a storm, three weeks early, and she has been in a hurry ever since.",
        "The summer she turned eleven we took her to China. She chose the red dress herself and would not take it off for three days, and she made us dress up too, so that the photograph would match. She laughed so much while it was taken that we had to take it twice.",
        "She is playing the violin at her school concert in October. I have promised to be there, in the front row."]),
    "car": ("Us", [
        "We stopped at the first lay-by on the way home, because Lily said a new car has to have its photograph taken, like a new baby.",
        "She calls it the Whale, because it is big and grey. Before we were home she had hung a little yellow duck from the mirror, so that I would not be lonely when I drive without them.",
        "Eleanor made me promise never to hurry in it, least of all in the rain. I told her it was the safest car on the road."]),
}


def wrap(draw, text, font, width):
    lines, line = [], ""
    for word in text.split():
        trial = (line + " " + word).strip()
        if draw.textlength(trial, font=font) > width and line:
            lines.append(line)
            line = word
        else:
            line = trial
    return lines + [line]


def lay_out(draw, title, paragraphs, w, h, margin):
    """The largest hand the whole text fits in."""
    for size in range(90, 20, -1):
        font = ImageFont.truetype(FONT, size)
        step = size * 1.02
        blocks = [wrap(draw, p, font, w - 2 * margin) for p in paragraphs]
        height = size * 1.9 + sum(len(b) * step for b in blocks) + (len(blocks) - 1) * step * 0.45
        if height <= h - 2 * margin:
            return font, ImageFont.truetype(FONT, int(size * 1.45)), step, blocks
    raise RuntimeError("the text does not fit")


def make_back(name, seed):
    _, _, w, h = BACKS[name]
    title, paragraphs = TEXTS[name]
    ink = Image.new("L", (w, h), 0)
    draw = ImageDraw.Draw(ink)
    margin = int(min(w, h) * 0.07)
    font, big, step, blocks = lay_out(draw, title, paragraphs, w, h, margin)
    rng = np.random.default_rng(seed)
    draw.text((margin, margin * 0.7), title, font=big, fill=255)
    y = margin * 0.7 + font.size * 1.9
    for block in blocks:
        for line in block:
            # No ruled lines on the back of a photograph: each sits a hair off the last.
            draw.text((margin + rng.uniform(-3, 5), y + rng.uniform(-1.5, 1.5)), line, font=font, fill=245)
            y += step
        y += step * 0.45
    ink = np.asarray(ink.filter(ImageFilter.GaussianBlur(0.5)), dtype=np.float32) / 255.0
    ink *= 0.86 + 0.14 * noise(w, h, 60, seed + 3, octaves=2)
    paper = np.ones((h, w, 3), dtype=np.float32) * np.array([0.86, 0.83, 0.75])
    paper *= (0.96 + 0.06 * noise(w, h, 140, seed + 1, octaves=3))[..., None]
    paper = age_paper(paper, seed + 2, foxing=0.4, damp=0.25, edge=0.5, dust=0.35)
    return paper * (1 - ink[..., None]) + np.array([0.075, 0.09, 0.17]) * ink[..., None]


def main():
    out = np.ones((SIZE, SIZE, 3), dtype=np.float32) * np.array([0.80, 0.77, 0.70])
    for k, (name, (x, y, w, h)) in enumerate(BACKS.items()):
        out[y:y + h, x:x + w] = make_back(name, 1401 + k * 10)
    arm = np.zeros((SIZE, SIZE, 3), dtype=np.float32)
    arm[..., 0] = 1.0
    arm[..., 1] = 0.85
    save_set("photo_backs", out, normal_from_height(noise(SIZE, SIZE, 300, 1399, octaves=2) * 0.2, 1.0), to_u8(arm))
    print("Wrote photo_backs to", TEXTURES)


if __name__ == "__main__":
    main()
