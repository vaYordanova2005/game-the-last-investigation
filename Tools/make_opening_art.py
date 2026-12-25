"""
The lit things in the car of the opening scene (Tools/make_opening_car.py): the instrument cluster and
the phone's screen, drawn as pictures.

    python Tools/make_opening_art.py

Writes Art/Source/Generated/opening_cluster.png, opening_phone.png and opening_phone/NN.png, the call's
timer a second at a time. The font is Inter, which comes
with Blender (SIL Open Font License).
"""
import glob
import math
import os

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Art", "Source", "Generated")
FONT = glob.glob(os.path.join(os.environ["LOCALAPPDATA"], "Programs", "blender-*", "*", "datafiles", "fonts", "Inter.woff2"))[0]
S = 2


def font(size):
    return ImageFont.truetype(FONT, int(size * S))


def glow(im, radius, gain):
    """The light round lit figures behind a plastic lens."""
    soft = im.filter(ImageFilter.GaussianBlur(radius * S)).point(lambda v: min(255, int(v * gain)))
    return Image.composite(im, soft, im.convert("L").point(lambda v: min(255, v * 3)))


def dial(d, cx, cy, r, top, step, minor, value, label, first=0):
    """A round gauge from first to top, 240 degrees of it, its needle at value."""
    white, red = (225, 230, 235), (255, 70, 40)

    def p(v, rad):
        a = math.radians(210 - 240 * (v - first) / (top - first))
        return cx + math.cos(a) * rad, cy - math.sin(a) * rad
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=(50, 54, 60), width=3 * S)
    v = first
    while v <= top + 1e-6:
        major = abs((v - first) / step - round((v - first) / step)) < 1e-6
        d.line([p(v, r * 0.95), p(v, r * (0.83 if major else 0.89))], fill=white if major else (120, 125, 130),
               width=(4 if major else 2) * S)
        if major:
            d.text(p(v, r * 0.68), str(int(round(v))), font=font(21), fill=white, anchor="mm")
        v += minor
    d.text((cx, cy + r * 0.45), label, font=font(15), fill=(130, 136, 142), anchor="mm")
    d.line([p(value, -r * 0.12), p(value, r * 0.86)], fill=red, width=6 * S)
    d.ellipse([cx - r * 0.13, cy - r * 0.13, cx + r * 0.13, cy + r * 0.13], fill=(22, 24, 27), outline=(70, 74, 80), width=2 * S)


def cluster():
    w, h = 1200 * S, 440 * S
    im = Image.new("RGB", (w, h), (2, 2, 3))
    d = ImageDraw.Draw(im)
    dial(d, 270 * S, 225 * S, 195 * S, 8, 1, 0.5, 2.1, "x1000 rpm")
    dial(d, 930 * S, 225 * S, 195 * S, 140, 20, 10, 30, "mph")
    # Between them, a small screen: gear, what is left in the tank, the outside temperature.
    d.rounded_rectangle([510 * S, 95 * S, 690 * S, 355 * S], 10 * S, fill=(5, 8, 11), outline=(35, 40, 45), width=2 * S)
    d.text((600 * S, 165 * S), "D", font=font(74), fill=(230, 236, 240), anchor="mm")
    d.text((600 * S, 240 * S), "6\u00b0C", font=font(26), fill=(170, 180, 190), anchor="mm")
    for i in range(8):
        d.rectangle([(532 + i * 17) * S, 300 * S, (545 + i * 17) * S, 316 * S], fill=(170, 180, 190) if i < 3 else (35, 40, 45))
    # Main beam and lights.
    for x, colour in ((560, (60, 130, 255)), (640, (60, 220, 110))):
        d.pieslice([(x - 14) * S, 42 * S, (x + 14) * S, 70 * S], 90, 270, fill=colour)
        for k in range(4):
            d.line([(x + 5) * S, (45 + k * 7) * S, (x + 22) * S, (45 + k * 7) * S], fill=colour, width=3 * S)
    glow(im, 7, 0.8).resize((w // S, h // S), Image.LANCZOS).save(os.path.join(OUT, "opening_cluster.png"))


# The call has been going this long, in seconds, as the picture comes up, and this many are drawn.
CALL_FROM, CALL_SECONDS = 47, 24


def phone(seconds, name):
    w, h = 400 * S, 840 * S
    im = Image.new("RGB", (w, h), (0, 0, 0))
    d = ImageDraw.Draw(im)
    for y in range(h):
        t = y / h
        d.line([0, y, w, y], fill=(int(14 + 8 * t), int(24 + 12 * t), int(36 + 14 * t)))
    d.ellipse([130 * S, 120 * S, 270 * S, 260 * S], fill=(72, 88, 104))
    d.ellipse([175 * S, 150 * S, 225 * S, 200 * S], fill=(150, 164, 176))
    d.pieslice([155 * S, 208 * S, 245 * S, 298 * S], 180, 360, fill=(150, 164, 176))
    d.text((200 * S, 318 * S), "Office", font=font(44), fill=(236, 240, 244), anchor="mm")
    d.text((200 * S, 372 * S), "{:02d}:{:02d}".format(seconds // 60, seconds % 60), font=font(36), fill=(160, 172, 184), anchor="mm")
    for i in range(6):
        x, y = 90 + (i % 3) * 110, 500 + (i // 3) * 100
        on = i == 2
        d.ellipse([(x - 34) * S, (y - 34) * S, (x + 34) * S, (y + 34) * S], fill=(225, 230, 235) if on else (44, 58, 72))
        d.ellipse([(x - 9) * S, (y - 9) * S, (x + 9) * S, (y + 9) * S], fill=(30, 40, 50) if on else (150, 162, 174))
    d.ellipse([160 * S, 705 * S, 240 * S, 785 * S], fill=(214, 44, 40))
    d.arc([178 * S, 734 * S, 222 * S, 778 * S], 205, 335, fill=(255, 255, 255), width=9 * S)
    im.resize((w // S, h // S), Image.LANCZOS).save(os.path.join(OUT, name))


if __name__ == "__main__":
    cluster()
    phone(CALL_FROM, "opening_phone.png")
    os.makedirs(os.path.join(OUT, "opening_phone"), exist_ok=True)
    for i in range(CALL_SECONDS):
        phone(CALL_FROM + i, os.path.join("opening_phone", "{:02d}.png".format(i)))
    print("wrote the cluster and the phone")
