"""
The announcement trailer to the user's own script (Trailer/SCRIPT.txt): Saved/trailer.mp4, 1920 x 1080, a minute.

    Saved/trailer.ps1 "-FullQuality" 1920 1080 3000                                     the shots in the house
    blender --background --factory-startup --python Tools/make_trailer_clips.py          frames of films and clips
    python Tools/make_trailer_film.py [from to]                                          Saved/TrailerLaid, in seconds
    python Tools/make_trailer_sound.py                                                   Saved/trailer.wav
    blender --background --factory-startup --python Tools/make_trailer_film.py -- film   Saved/trailer.mp4

CUT is the whole trailer: the sound reads its times from here.
"""
import glob
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAVED = os.path.join(ROOT, "Saved")
LAID = os.path.join(SAVED, "TrailerLaid")
W, H, FPS = 1920, 1080, 24
BAR = 60                        # black over and under: two to one, and the lantern still in frame

# name, seconds, from where in the source, and how it is looked at. No source: black.
# lift: gamma, under one opens the dark; gain; sat; cool: towards the storm's blue;
# zoom: from, to, about look; catch: the flame catches; weaker: it goes; rise: seconds out of the black.
# USER (12-27): the wheel, then the wrecked car, and nothing of the game's own intro; those two and Lily by her bed
# are the only clips that are not the game; none of the game's scares but the hanged one; the running is good; no
# clock and no doll ("random").
BRAKES = 1.50                   # a whole number of frames
HOUSE = dict(lift=0.80, gain=1.08)
FAST = dict(lift=0.95, gain=0.85)
CUT = [
    ("", 2.0, 0, {}),
    # No closing in on it (USER).
    ("wheel", 3.1, 0.0, dict(lift=1.50, gain=0.66, sat=0.60, cool=0.30)),
    # The brakes and her scream are heard in the black (USER, 12-28: over the wheel they came while the car only drove
    # on); then the blow, and nothing.
    ("", BRAKES + 2.1, 0, {}),
    ("wreck", 4.3, 0.4, dict(lift=1.12, gain=0.90, sat=0.90, zoom=(1.0, 1.12), look=(0.55, 0.52), rise=0.9)),
    ("", 0.8, 0, {}),
    ("house", 2.0, 0.0, dict(lift=0.85, gain=1.1, zoom=(1.12, 1.18))),
    ("", 0.7, 0, {}),
    ("hall", 2.4, 0.5, dict(HOUSE, catch=True)),
    ("library", 1.5, 0.55, HOUSE),
    ("music", 1.5, 0.55, HOUSE),
    ("wine", 1.4, 0.8, dict(lift=0.72, gain=1.15)),
    ("darkroom", 1.7, 0.6, dict(lift=1.05, gain=0.95)),
    ("kitchen", 1.4, 0.5, HOUSE),
    ("lily", 2.4, 0.0, dict(lift=1.12, gain=0.88, sat=0.88, zoom=(1.0, 1.10), look=(0.62, 0.55))),
    ("", 0.6, 0, {}),
    ("slam", 0.65, 0.18, FAST),
    ("picture", 0.80, 0.40, FAST),
    ("slam3", 0.50, 0.24, FAST),
    ("turn", 0.75, 0.17, dict(lift=1.0, gain=0.8)),
    ("run", 1.25, 0.15, HOUSE),
    ("slam2", 0.45, 0.28, FAST),
    ("run2", 0.55, 0.10, dict(lift=1.10, gain=0.75)),
    ("run3", 0.95, 0.40, dict(lift=0.72, gain=1.2)),
    ("dying", 4.9, 0.0, dict(HOUSE, weaker=True)),
    ("", 1.5, 0, {}),
    ("hanged", 1.2, 0.30, dict(lift=0.92, gain=1.45)),
    ("", 1.5, 0, {}),
    ("stairs0", 0.62, 0.21, dict(lift=0.88, gain=1.1)),
    ("", 0.7, 0, {}),
    ("stairs1", 0.62, 0.21, dict(lift=0.88, gain=1.1)),
    ("", 0.5, 0, {}),
    ("stairs2", 0.50, 0.21, dict(lift=0.88, gain=1.15, zoom=(1.0, 1.22), look=(0.5, 0.62))),
    ("", 1.0, 0, {}),
    ("title", 7.4, 0, {}),
    ("", 1.0, 0, {}),
]

# The title: when each letter first catches, and when they have all caught for good.
TITLE = ("THE LAST", "INVESTIGATION")
LETTER_FROM, LETTER_EVERY = 0.35, 0.155
TITLE_WHOLE = LETTER_FROM + LETTER_EVERY * 20 + 0.5     # the current holds
TITLE_OUT = 6.7                                         # and is gone, all at once


def times():
    """Every shot with the frame it starts on: (name, first frame, frames, from, how)."""
    at, out = 0, []
    for name, seconds, start, how in CUT:
        n = round(seconds * FPS)
        out.append((name, at, n, start, how))
        at += n
    return out, at


def letter_light(i, t, rng):
    """How brightly the letter burns: it catches, dies, catches again; now and then the whole sign sags."""
    import math
    on = LETTER_FROM + LETTER_EVERY * i
    if t < on or t > TITLE_OUT:
        return 0.0
    since = t - on
    k = int(t * FPS)
    if since < 0.5:
        # A few struck frames before it holds.
        return (0.0, 1.0, 0.25, 0.0, 0.85, 0.10, 0.60, 0.0, 1.0, 0.45, 0.8, 0.55)[min(int(since * FPS), 11)]
    level = 0.72 + 0.10 * math.sin(17.0 * t + 1.7 * i)
    if rng[k % len(rng), i] < 0.10 and t < TITLE_WHOLE + 0.8:
        level *= 0.15
    if TITLE_OUT - 0.55 < t:
        # The current goes.
        level *= (1.0, 0.2, 0.9, 0.05, 0.7, 0.0, 0.35, 1.0, 0.0, 0.5, 0.0, 0.15, 0.0, 0.0)[min(int((t - TITLE_OUT + 0.55) * FPS), 13)]
    return level


def lay(job):
    """One frame of the trailer."""
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter, ImageFont
    name, first, n, start, how, k = job
    out = os.path.join(LAID, "f%05d.jpg" % (first + k))
    grain = np.random.default_rng(first + k)
    if not name:
        Image.new("RGB", (W, H)).save(out, quality=95)
        return
    t = k / FPS
    if name == "title":
        files = sorted(glob.glob(os.path.join(SAVED, "TrailerClips", "house_still", "f*.jpg")))
        x = np.asarray(Image.open(files[min(k, len(files) - 1)]).convert("RGB").resize((W, H)), np.float32) / 255
        # Nearly not there; a far flash shows a little more of it.
        seen = 0.20 * min(1.0, t / 2.5) * (1.0 if t < TITLE_OUT else max(0.0, 1 - (t - TITLE_OUT) / 0.35))
        seen *= 1.0 + 1.6 * np.exp(-max(0.0, t - TITLE_WHOLE - 0.3) * 5.0) * (t > TITLE_WHOLE + 0.3)
        x = x ** 1.1 * seen
        rng = np.random.default_rng(330).random((240, 32))
        sheet = Image.new("L", (W, H))
        draw = ImageDraw.Draw(sheet)
        i = 0
        for line, size, gap, y in ((TITLE[0], 74, 34, 408), (TITLE[1], 128, 30, 500)):
            font = ImageFont.truetype(os.path.join(ROOT, "Content", "Fonts", "Cinzel-Regular.ttf"), size)
            wide = sum(font.getlength(c) + gap for c in line) - gap
            px = (W - wide) / 2
            for c in line:
                if c != " ":
                    draw.text((px, y), c, font=font, fill=int(255 * letter_light(i, t, rng)))
                    i += 1
                px += font.getlength(c) + gap
        words = np.asarray(sheet, np.float32)[..., None] / 255
        near = np.asarray(sheet.filter(ImageFilter.GaussianBlur(9)), np.float32)[..., None] / 255
        far = np.asarray(sheet.filter(ImageFilter.GaussianBlur(46)), np.float32)[..., None] / 255
        x = x * (1 - words) + words * np.array((0.93, 0.91, 0.86)) + near * 0.30 * np.array((0.80, 0.86, 1.0)) + far * 0.42 * np.array((0.55, 0.68, 1.0))
    else:
        folder = next(d for d in (os.path.join(SAVED, "Trailer", name), os.path.join(SAVED, "TrailerClips", name)) if os.path.isdir(d))
        files = sorted(glob.glob(os.path.join(folder, "f*.jpg")))
        im = Image.open(files[min(round(start * FPS) + k, len(files) - 1)]).convert("RGB")
        a, b = how.get("zoom", (1.0, 1.0))
        z = a + (b - a) * k / max(n - 1, 1)
        w, h = im.width / z, im.width / z * H / W
        cx, cy = im.width / 2, im.height / 2
        if name == "house":
            cx = im.width * 0.56
        if "look" in how:
            # The part of the frame it closes in on, kept inside the picture.
            cx, cy = im.width * how["look"][0], im.height * how["look"][1]
        h = min(h, im.height)
        cx, cy = min(max(cx, w / 2), im.width - w / 2), min(max(cy, h / 2), im.height - h / 2)
        h = min(h, im.height)
        im = im.resize((W, H), Image.LANCZOS, box=(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2))
        if im.width > 1.4 * 1280 and files and folder.startswith(os.path.join(SAVED, "TrailerClips")):
            im = im.filter(ImageFilter.UnsharpMask(2.2, 45, 2))
        x = np.asarray(im, np.float32) / 255
        x = x ** how.get("lift", 1.0) * how.get("gain", 1.0)
        grey = x @ np.array((0.30, 0.59, 0.11), np.float32)
        x = grey[..., None] + (x - grey[..., None]) * how.get("sat", 0.92)
        cool = how.get("cool", 0.0)
        x = x * np.array((1 - 0.45 * cool, 1 - 0.12 * cool, 1 + 0.25 * cool), np.float32)
        yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
        far = ((xx / W - 0.5) * 1.15) ** 2 + ((yy / H - 0.5) * 1.0) ** 2
        x = x * np.clip(1.10 - 1.25 * far, 0, 1.05)[..., None]
        if how.get("weaker"):
            # Weaker and weaker, and it shivers more the less there is of it.
            left = float(np.interp(t, (0, 1.0, 3.2, 4.4, 4.65, 4.75), (1.0, 0.92, 0.55, 0.30, 0.12, 0.0)))
            shiver = np.random.default_rng(77).uniform(-1, 1, 200)[k]
            x = x * max(0.0, left * (1 + (0.10 + 0.45 * (1 - left)) * shiver * (t > 0.8)))
        if how.get("catch"):
            # The flame comes back.
            x = x * (0.0, 0.05, 0.45, 0.15, 0.30, 0.75, 0.55, 0.9, 1.0)[min(k, 8)]
        if how.get("rise"):
            x = x * min(1.0, t / how["rise"]) ** 1.5
    x = x + grain.normal(0, 0.011, (H, W, 1)) * (0.35 + x.mean(-1, keepdims=True))
    x[:BAR] = 0
    x[-BAR:] = 0
    Image.fromarray((np.clip(x, 0, 1) * 255).astype(np.uint8)).save(out, quality=95)


def picture():
    from multiprocessing import Pool
    os.makedirs(LAID, exist_ok=True)
    cut, total = times()
    span = [float(a) * FPS for a in sys.argv[1:3]] if len(sys.argv) > 2 else (0, total)
    jobs = [(name, first, n, start, how, k) for name, first, n, start, how in cut for k in range(n) if span[0] <= first + k < span[1]]
    with Pool(4) as pool:
        pool.map(lay, jobs, chunksize=8)
    print("laid", len(jobs), "of", total, "frames,", round(total / FPS, 2), "s")


def film():
    import bpy
    _, total = times()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.sequence_editor_create()
    r = scene.render
    r.resolution_x, r.resolution_y, r.resolution_percentage, r.fps = W, H, 100, FPS
    scene.view_settings.view_transform = "Standard"
    scene.sequencer_colorspace_settings.name = "sRGB"
    strip = scene.sequence_editor.strips.new_image("laid", os.path.join(LAID, "f00000.jpg"), 2, 1)
    for i in range(1, total):
        strip.elements.append("f%05d.jpg" % i)
    strip.frame_final_duration = total
    sound = os.path.join(SAVED, "trailer.wav")
    if os.path.exists(sound):
        scene.sequence_editor.strips.new_sound("sound", sound, 1, 1)
    scene.frame_start, scene.frame_end = 1, total
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "VIDEO"
    r.image_settings.file_format = "FFMPEG"
    r.ffmpeg.format, r.ffmpeg.codec, r.ffmpeg.audio_codec = "MPEG4", "H264", "AAC"
    r.ffmpeg.constant_rate_factor, r.ffmpeg.audio_bitrate = "HIGH", 256
    r.filepath = os.path.join(SAVED, "trailer.mp4")
    bpy.ops.render.render(animation=True)
    print("TRAILER", round(total / FPS, 2), "s", os.path.getsize(r.filepath) // 1024, "KB")


if __name__ == "__main__":
    film() if "film" in sys.argv else picture()
