"""Bake the notebook's open spread: Content/UI/notebook_spread.png.

An old leather-bound notebook lying open, after Silent Hill f's journal (the user's reference):
grey washed paper curving down into the gutter, foxing, a water ring, ink spatters (no
weeds: the user took them out). Each page's ink drawing (left page) is baked by
make_illustrations() from the user's own photographs. The words are not in the image:
the game sets them on the pages (SNotebook). The page rectangles are shared with SNotebook.cpp
(SpreadW/H, PageInset*, GutterHalf) and must stay in step.

Run: python Tools/make_notebook_art.py   (numpy + Pillow; free)
"""
import os
import numpy as np
from PIL import Image, ImageFilter

W, H = 1600, 1000
# The paper of both pages together, inside the cover's edge (shared with SNotebook.cpp).
PAPER = (70, 52, W - 70, H - 58)
GUTTER_X = W // 2

rng = np.random.default_rng(1104)
OUT = os.path.join(os.path.dirname(__file__), "..", "Content", "UI", "notebook_spread.png")


def fbm(h, w, octaves=5, base=4, seed=0):
    """Smooth value noise summed over octaves, 0..1."""
    r = np.random.default_rng(seed)
    acc = np.zeros((h, w))
    amp, total = 1.0, 0.0
    for o in range(octaves):
        n = base * 2 ** o
        grid = r.random((n + 1, int(n * w / h) + 2))
        img = Image.fromarray((grid * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)
        acc += amp * np.asarray(img, dtype=np.float64) / 255.0
        total += amp
        amp *= 0.5
    return acc / total


def main():
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float64)

    # Leather: dark brown, grain and wear, under everything.
    grain = fbm(H, W, octaves=6, base=24, seed=3)
    wear = fbm(H, W, octaves=4, base=3, seed=4)
    leather = np.stack([0.13, 0.085, 0.055]) [None, None, :] * (0.7 + 0.5 * grain[..., None]) * (0.8 + 0.4 * wear[..., None])
    img = leather.copy()

    # Paper: aged cream, the page edges darkened, the gutter falling into shadow.
    x0, y0, x1, y1 = PAPER
    inside = (xx >= x0) & (xx < x1) & (yy >= y0) & (yy < y1)
    tone = fbm(H, W, octaves=5, base=5, seed=5)
    fibre = fbm(H, W, octaves=3, base=160, seed=6)
    paper = np.stack([0.56, 0.54, 0.50])[None, None, :] * (0.88 + 0.16 * tone[..., None] + 0.05 * fibre[..., None])
    # Each page darkens towards its outer edges (handled and aged) ...
    edge = np.minimum.reduce([xx - x0, x1 - xx, yy - y0, y1 - yy])
    ragged = edge + 25.0 * (fbm(H, W, octaves=3, base=8, seed=7) - 0.5)
    paper *= (0.72 + 0.28 * np.clip(ragged / 60.0, 0, 1))[..., None]
    # ... and curves down into the gutter.
    g = np.abs(xx - GUTTER_X)
    paper *= (0.35 + 0.65 * np.clip(g / 90.0, 0, 1) ** 0.55)[..., None]
    # Foxing: small brown spots, more near the edges.
    for _ in range(140):
        cx, cy = rng.uniform(x0, x1), rng.uniform(y0, y1)
        near = min(cx - x0, x1 - cx, cy - y0, y1 - cy)
        if near > 180 and rng.random() < 0.7:
            continue
        r = rng.uniform(2, 9)
        d = np.hypot(xx - cx, yy - cy)
        spot = np.clip(1 - d / r, 0, 1) ** 1.5 * rng.uniform(0.15, 0.45)
        paper *= (1 - spot[..., None] * np.array([0.35, 0.5, 0.7]))
    # A water ring on the right page, low down: a cup was put on it once.
    cx, cy, R = W * 0.79, H * 0.8, 70
    d = np.hypot(xx - cx, yy - cy)
    ring = np.exp(-((d - R) / 3.5) ** 2) * 0.35 + np.clip(1 - d / R, 0, 1) * 0.06
    paper *= (1 - ring[..., None] * np.array([0.3, 0.45, 0.65]))
    # Ink: a few spatters and runs, as if a brush was shaken over the open book.
    ink = np.zeros((H, W))
    for _ in range(26):
        cx, cy = rng.uniform(x0, x1), rng.uniform(y0, y1)
        if abs(cx - GUTTER_X) < 60:
            continue
        r = rng.uniform(1.5, 7.0)
        ink = np.maximum(ink, np.clip(1.2 - np.hypot(xx - cx, yy - cy) / r, 0, 1))
        for _ in range(rng.integers(3, 12)):
            a = rng.uniform(0, 2 * np.pi)
            dist = rng.uniform(r * 1.5, r * 7)
            sx, sy = cx + np.cos(a) * dist, cy + np.sin(a) * dist
            sr = rng.uniform(0.6, 2.2)
            ink = np.maximum(ink, np.clip(1.2 - np.hypot(xx - sx, yy - sy) / sr, 0, 1))
    mark = np.clip(ink * 0.85, 0, 1)
    paper *= (1 - mark[..., None] * 0.88)
    img[inside] = paper[inside]

    # The page block's edge: a thin line of shadow round the paper.
    border = inside & (edge < 2.5)
    img[border] *= 0.55

    out = Image.fromarray((np.clip(img, 0, 1) ** (1 / 1.0) * 255).astype(np.uint8))
    out = out.filter(ImageFilter.GaussianBlur(0.6))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    out.save(OUT)
    print("wrote", os.path.normpath(OUT))


# Each page's drawing: (output name, source photograph, horizontal centre of the crop 0..1).
# The photographs are the user's own (Art/Source/Reference/Photos, gitignored); without them the
# drawing is skipped and the page shows only paper.
# Each drawing is of the very photograph that opens the page (the user's rule, 12-09): the prints
# in Room01's drawers are make_bedroom_art.py's "kiss" (wedding_kiss) and "family" (family_china).
# A crop (left, top, right, bottom, 0..1) in place of the centre: a wide photograph that has to stay
# wide, drawn by pencil_drawing() instead. The darkroom's print is make_darkroom_art.py's family_car.
ILLUSTRATIONS = [
    ("notebook_eleanor", "wedding_kiss.png", 0.5),
    ("notebook_lily", "family_china.png", 0.46),
    ("notebook_car", "family_car.png", (0.12, 0.02, 0.99, 0.98)),
]
# The left page's drawing box (shared with SNotebook.cpp: NotebookArtW/H).
ART_W, ART_H = 640, 800
PHOTOS = os.path.join(os.path.dirname(__file__), "..", "Art", "Source", "Reference", "Photos")


def ink_drawing(src, centre):
    """A photograph turned into an ink wash on transparent ground: a few flat washes of tone,
    the edges drawn in line, the whole bleeding out ragged towards the edges. (Dry black strokes
    behind the figure were tried and taken out: on a light face they cut straight across it.) RGBA, ink colour, alpha = how much ink."""
    im = Image.open(src).convert("L")
    # Crop to the box's proportions round the given centre.
    aspect = ART_W / ART_H
    w, h = im.size
    cw = min(w, int(h * aspect))
    ch = int(cw / aspect)
    left = int(np.clip(centre * w - cw / 2, 0, w - cw))
    im = im.crop((left, (h - ch) // 2, left + cw, (h - ch) // 2 + ch)).resize((ART_W, ART_H), Image.LANCZOS)
    g = np.asarray(im, dtype=np.float64) / 255.0
    lo, hi = np.percentile(g, 2), np.percentile(g, 98)
    g = np.clip((g - lo) / max(hi - lo, 1e-3), 0, 1)

    # Washes: the tone in four soft steps, laid flat as a brush lays it.
    soft = np.asarray(Image.fromarray((g * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2.2)), dtype=np.float64) / 255.0
    dark = 1.0 - soft
    steps = np.floor(dark * 4.0) / 4.0
    wash = 0.46 * steps + 0.24 * dark
    # Line: the edges of the photograph, inked.
    edge = np.asarray(Image.fromarray((soft * 255).astype(np.uint8)).filter(ImageFilter.FIND_EDGES), dtype=np.float64) / 255.0
    line = np.clip((edge - 0.03) * 12.0, 0, 1)
    ink = np.clip(np.maximum(wash, line * 0.95), 0, 1)

    yy, xx = np.mgrid[0:ART_H, 0:ART_W].astype(np.float64)
    # Bleed out to nothing towards the edges, raggedly, and sooner at the bottom.
    nx = (xx / ART_W - 0.5) / 0.46
    ny = (yy / ART_H - 0.45) / 0.5
    r = np.sqrt(nx ** 2 * 0.9 + ny ** 2)
    rag = fbm(ART_H, ART_W, octaves=4, base=6, seed=12)
    fade = np.clip((0.98 - r + 0.4 * (rag - 0.5)) / 0.32, 0, 1)
    # And never reach the box's own edges: a straight crop line reads as a photograph's edge.
    box_edge = np.minimum.reduce([xx, ART_W - 1 - xx, yy, ART_H - 1 - yy])
    fade *= np.clip((box_edge + 30.0 * (rag - 0.5)) / 90.0, 0, 1)
    alpha = np.clip(ink * fade, 0, 1)

    out = np.zeros((ART_H, ART_W, 4), dtype=np.uint8)
    out[..., 0] = 14
    out[..., 1] = 12
    out[..., 2] = 11
    out[..., 3] = (np.clip(alpha * 1.15, 0, 1) * 240).astype(np.uint8)
    return Image.fromarray(out, "RGBA")


def blurred(a, radius):
    im = Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(radius))
    return np.asarray(im, dtype=np.float64) / 255.0


def pencil_drawing(src, crop):
    """A wide photograph as a pencil drawing over a smooth wash, the full width of the box. The faces
    here are a hand's breadth of the picture: ink_drawing()'s four flat steps of tone turned them to
    blotches (the user: it looks very bad), so the tone is continuous and the line is a dodge.
    Baked at twice the box, for the faces."""
    im = Image.open(src).convert("L")
    w, h = im.size
    im = im.crop((int(crop[0] * w), int(crop[1] * h), int(crop[2] * w), int(crop[3] * h)))
    dw, box_h = ART_W * 2, ART_H * 2
    dh = int(dw * im.height / im.width)
    g = np.asarray(im.resize((dw, dh), Image.LANCZOS), dtype=np.float64) / 255.0
    lo, hi = np.percentile(g, 1), np.percentile(g, 99)
    g = np.clip((g - lo) / max(hi - lo, 1e-3), 0, 1)

    soft = blurred(g, 1.5)
    dodge = np.clip(soft / np.maximum(1.0 - blurred(1.0 - soft, 14), 0.03), 0, 1)
    pencil = np.clip((1.0 - dodge) * 1.8, 0, 1)
    wash = 0.75 * (1.0 - blurred(g, 2.5)) ** 1.25
    grain = blurred(0.5 + 0.25 * np.random.default_rng(5).normal(0, 1, (dh, dw)), 0.8)
    ink = (1.0 - (1.0 - pencil) * (1.0 - wash)) * (0.8 + 0.4 * grain)

    # Frayed at the edges; less at the top, where his hair is close to it and the sky is empty anyway.
    yy, xx = np.mgrid[0:dh, 0:dw].astype(np.float64)
    rag = fbm(dh, dw, octaves=5, base=5, seed=12)
    edge = np.minimum.reduce([xx, dw - 1 - xx, yy * 2.5, dh - 1 - yy])
    fade = np.clip((edge + 130.0 * (rag - 0.5) - 25.0) / 130.0, 0, 1)
    fade = fade * fade * (3.0 - 2.0 * fade) * np.clip(edge / 40.0, 0, 1)

    out = np.zeros((box_h, dw, 4), dtype=np.uint8)
    out[..., :3] = (14, 12, 11)
    top = (box_h - dh) // 2
    out[top:top + dh, :, 3] = (np.clip(ink * fade, 0, 1) * 245).astype(np.uint8)
    return Image.fromarray(out, "RGBA")


def make_illustrations():
    for name, photo, centre in ILLUSTRATIONS:
        src = os.path.join(PHOTOS, photo)
        if not os.path.exists(src):
            print("skipped", name, "(no", photo + ")")
            continue
        path = os.path.join(os.path.dirname(OUT), name + ".png")
        draw = pencil_drawing if isinstance(centre, tuple) else ink_drawing
        draw(src, centre).save(path)
        print("wrote", os.path.normpath(path))


if __name__ == "__main__":
    main()
    make_illustrations()
