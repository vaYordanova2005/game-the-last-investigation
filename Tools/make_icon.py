"""
The game's icon, out of the game's own pictures of the house (Saved/icon_shots.ps1 films them into
Saved/Icon). A desktop shows it at 16 to 48 pixels, so it is judged there: `sheet` lays every candidate
out at the sizes Windows really uses. The user chose the turret (2026-12-29), dark and with no light in it.

    blender --background --factory-startup --python Tools/make_icon.py     the start-up picture's frames, out of menu.mp4
    python Tools/make_icon.py              Build/Windows/Application.ico, Content/Splash/Splash.bmp
    python Tools/make_icon.py sheet        Saved/Icon/candidates.png
"""
import os
import sys

try:
    import bpy                                                  # inside Blender: only to read the film
except ImportError:
    bpy = None
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHOTS = os.path.join(ROOT, "Saved", "Icon")
CHOSEN = "turret"
FILM = (121, 122, 123, 124)     # the menu film's first strike, to the left of the house
SIZES = (256, 128, 64, 48, 32, 24, 16)

# name: view, crop (left, top, side), exposure, gamma
CANDIDATES = {
    "whole": ("house_wide", (30, 60, 960), 1.1, 0.8),
    "turret": ("tower_wide", (150, 50, 660), 1.1, 0.8),
    "gables": ("house", (255, 130, 640), 1.1, 0.8),
}


def plate(view):
    """The house at the top of the flash, without the rain: a drop is only ever brighter than what is
    behind it, and never in the same place twice, so the darker of the bright frames are the picture."""
    kept = os.path.join(SHOTS, view + "_plate.png")
    if not os.path.exists(kept):
        frames = [np.asarray(Image.open(os.path.join(SHOTS, view, "frame_%05d.png" % n)).convert("RGB")) for n in range(30, 44)]
        light = [f.mean() for f in frames]
        bright = np.sort(np.stack([f for f, l in zip(frames, light) if l > 0.8 * max(light)]), axis=0)
        Image.fromarray(bright[max(1, len(bright) // 3 - 1)]).save(kept)
    return Image.open(kept).convert("RGB")


def grade(picture, exposure, gamma):
    a = np.asarray(picture, np.float32) / 255.0
    # Brighter where the house is, hardly at all where the sky already burns, or the bolt is a white blot.
    a = a * (1.0 + (exposure - 1.0) * (1.0 - np.clip(a.max(axis=2, keepdims=True) / 0.55, 0, 1)) ** 1.3) ** (1 / gamma)
    a *= np.array([0.93, 0.98, 1.10], np.float32)
    h, w = a.shape[:2]
    y, x = np.mgrid[0:h, 0:w]
    away = np.hypot((x - w / 2) / (w / 2), (y - h / 2) / (h / 2))
    a *= (1.0 - 0.7 * np.clip(away - 0.62, 0, 1))[..., None]
    return Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8))


def rounded(picture, size):
    """Down to its size, sharpened a little once it is small, with the corners taken off."""
    small = picture.resize((size, size), Image.LANCZOS)
    if size <= 64:
        small = small.filter(ImageFilter.UnsharpMask(radius=0.8, percent=70, threshold=0))
    mask = Image.new("L", (size * 4, size * 4), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, size * 4 - 1, size * 4 - 1), radius=size * 4 * 0.12, fill=255)
    small.putalpha(mask.resize((size, size), Image.LANCZOS))
    return small


def build(name):
    view, (left, top, side), exposure, gamma = CANDIDATES[name]
    return grade(plate(view).crop((left, top, left + side, top + side)).resize((1024, 1024), Image.LANCZOS), exposure, gamma)


def sheet():
    names = list(CANDIDATES)
    page = Image.new("RGB", (40 + 300 * len(names), 520), (58, 98, 132))
    for i, name in enumerate(names):
        picture = build(name)
        picture.save(os.path.join(SHOTS, name + ".png"))
        x = 40 + 300 * i
        big = rounded(picture, 256)
        page.paste(big, (x, 40), big)
        for size, dx in ((64, 0), (48, 84), (32, 152), (16, 204)):
            icon = rounded(picture, size)
            page.paste(icon, (x + dx, 330 + 64 - size), icon)
        ImageDraw.Draw(page).text((x, 430), str(i + 1), fill=(255, 255, 255), font_size=40)
    page.save(os.path.join(SHOTS, "candidates.png"))


def icon():
    picture = build(CHOSEN)
    out = os.path.join(ROOT, "Build", "Windows", "Application.ico")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    pictures = [rounded(picture, size) for size in SIZES]
    pictures[0].save(out, sizes=[(size, size) for size in SIZES], append_images=pictures[1:])


def film_frames():
    scene = bpy.context.scene
    scene.sequence_editor_create().strips.new_movie("menu", os.path.join(ROOT, "Content", "Movies", "menu.mp4"), 1, 1)
    r = scene.render
    r.resolution_x, r.resolution_y, r.resolution_percentage = 1920, 1080, 100
    scene.view_settings.view_transform = "Standard"
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "IMAGE"
    r.image_settings.file_format = "PNG"
    for number in FILM:
        scene.frame_set(number)
        r.filepath = os.path.join(SHOTS, "menu_%d.png" % number)
        bpy.ops.render.render(write_still=True)


def splash():
    """What stands on the screen for the seconds before the game has a window of its own: the whole house,
    as in the menu, with the title lying on the mist at its foot."""
    w, h = 960, 540
    frames = np.stack([np.asarray(Image.open(os.path.join(SHOTS, "menu_%d.png" % n)).convert("RGB")) for n in FILM])
    light = frames.mean(axis=(1, 2, 3))
    bright = np.sort(frames[light > 0.85 * light.max()], axis=0)            # the long drops are never twice in one place
    picture = Image.fromarray(bright[len(bright) // 3]).crop((480, 130, 1920, 940)).resize((w, h), Image.LANCZOS)
    a = np.asarray(picture, np.float32)
    down = np.linspace(0, 1, h)[:, None]
    across = np.linspace(-1, 1, w)[None, :]
    a *= (1 - 0.72 * np.clip((down - 0.66) / 0.3, 0, 1) ** 1.2)[..., None]  # dark enough under the words
    a *= (1 - 0.45 * np.clip(np.hypot(across * 0.9, down * 1.5 - 0.75) - 0.62, 0, 1))[..., None]
    page = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    face = ImageFont.truetype(os.path.join(ROOT, "Content", "Fonts", "Cinzel-Regular.ttf"), 34)
    draw = ImageDraw.Draw(page)
    text, apart = "THE LAST INVESTIGATION", 7
    x = (w - sum(draw.textlength(c, face) + apart for c in text) + apart) / 2
    for c in text:
        draw.text((x, h - 82), c, font=face, fill=(226, 224, 218))
        x += draw.textlength(c, face) + apart
    out = os.path.join(ROOT, "Content", "Splash", "Splash.bmp")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    page.save(out)


if __name__ == "__main__":
    if bpy:
        film_frames()
    elif "sheet" in sys.argv:
        sheet()
    else:
        icon()
        splash()
