"""
The pictures of the game's page on itch.io, into Itch/: out of the trailer and the menu's film, no new shots.

    blender --background --factory-startup --python Tools/make_itch_media.py     the trailer's frames, into Saved/ItchFrames
    blender --background --factory-startup --python Tools/make_icon.py           the menu film's, if Saved/Icon has not got them
    python Tools/make_itch_media.py

    Itch/cover.png            630 x 500, what is seen in every list
    Itch/banner.png           960 wide, over the text in place of the title
    Itch/screenshot_*.jpg     1920 wide
"""
import os
import sys

try:
    import bpy                                                  # inside Blender: only to read the film
except ImportError:
    bpy = None
    import numpy as np
    from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "Tools"))
FRAMES = os.path.join(ROOT, "Saved", "ItchFrames")
OUT = os.path.join(ROOT, "Itch")
# shot of the trailer, seconds into it. None of the figures: they are the game's to show.
SHOTS = {"hall": 1.6, "music": 0.7, "kitchen": 0.7, "darkroom": 0.9}
MENU = (121, 122, 123, 124)     # make_icon.py's: the menu film's first strike


def trailer_frames():
    from make_trailer_film import FPS, times
    first = {name: at for name, at, *_ in times()[0] if name}
    scene = bpy.context.scene
    scene.sequence_editor_create().strips.new_movie("film", os.path.join(ROOT, "Trailer", "trailer.mp4"), 1, 1)
    r = scene.render
    r.resolution_x, r.resolution_y, r.resolution_percentage = 1920, 1080, 100
    scene.view_settings.view_transform = "Standard"
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "IMAGE"
    r.image_settings.file_format = "PNG"
    for name, at in SHOTS.items():
        scene.frame_set(1 + first[name] + round(at * FPS))
        r.filepath = os.path.join(FRAMES, name + ".png")
        bpy.ops.render.render(write_still=True)


def house():
    """The house under the strike, 1920 x 1080, the long drops taken out (they are never twice in one place)."""
    frames = np.stack([np.asarray(Image.open(os.path.join(ROOT, "Saved", "Icon", "menu_%d.png" % n)).convert("RGB")) for n in MENU])
    light = frames.mean(axis=(1, 2, 3))
    bright = np.sort(frames[light > 0.85 * light.max()], axis=0)
    return bright[len(bright) // 3].astype(np.float32)


def words(page, text, middle, top, size, apart, colour=(230, 227, 219)):
    face = ImageFont.truetype(os.path.join(ROOT, "Content", "Fonts", "Cinzel-Regular.ttf"), size)
    draw = ImageDraw.Draw(page)
    x = middle - (sum(draw.textlength(c, face) + apart for c in text) - apart) / 2
    for c in text:
        draw.text((x, top), c, font=face, fill=colour)
        x += draw.textlength(c, face) + apart


def dark_foot(a, start, over, how):
    """Down into the dark from start, so that words can lie on it."""
    down = np.linspace(0, 1, a.shape[0])[:, None, None]
    return a * (1 - how * np.clip((down - start) / over, 0, 1) ** 1.1)


def cover():
    # Twice the size, then down. Room for the title comes from under the house, where the mist goes dark.
    a = house()[60:1010, 395:1905]
    a = np.concatenate([a, np.repeat(a[-1:], round(a.shape[1] * 500 / 630) - a.shape[0], axis=0)])
    a = dark_foot(a, 0.60, 0.22, 0.97)
    page = Image.fromarray(np.clip(a * 1.12, 0, 255).astype(np.uint8)).resize((1260, 1000), Image.LANCZOS)
    words(page, "THE LAST", 630, 745, 62, 26)
    words(page, "INVESTIGATION", 630, 815, 116, 12)
    page.resize((630, 500), Image.LANCZOS).save(os.path.join(OUT, "cover.png"))


def banner():
    a = dark_foot(house()[190:930, 200:1920], 0.62, 0.36, 0.9)
    across = np.abs(np.linspace(-1, 1, a.shape[1]))[None, :, None]
    a *= 1 - np.clip((across - 0.82) / 0.18, 0, 1) ** 1.5             # no edge at the sides of the page
    page = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).resize((1920, 826), Image.LANCZOS)
    words(page, "THE LAST INVESTIGATION", 960, 690, 78, 18)
    page.resize((960, 413), Image.LANCZOS).save(os.path.join(OUT, "banner.png"))


def screenshots():
    from make_trailer_film import BAR, H
    for i, name in enumerate(["house"] + list(SHOTS)):
        if name == "house":
            picture = Image.fromarray(np.clip(house(), 0, 255).astype(np.uint8))
        else:
            picture = Image.open(os.path.join(FRAMES, name + ".png")).convert("RGB").crop((0, BAR, 1920, H - BAR))
        picture.save(os.path.join(OUT, "screenshot_%d_%s.jpg" % (i + 1, name)), quality=92)


if __name__ == "__main__":
    if bpy:
        trailer_frames()
    else:
        os.makedirs(OUT, exist_ok=True)
        cover()
        banner()
        screenshots()
