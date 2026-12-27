"""
Part two of the finale as a film: Saved/finale_end.mp4 (24 frames a second, 1280 x 720).

1. The room, filmed by the game (AFinaleEndActor), and what the mirror gives back of it:
   ... Room01 -game -windowed -nosound -resx=1280 -resy=720 -usefixedtimestep -fps=24 -FinaleEnd
2. python Tools/make_finale_end.py picture     the reflection in the black glass and the drifting fog, into
                                               Saved/FinaleEndLaid (numpy + Pillow)
   python Tools/make_finale_end.py sound       Saved/finale_end.wav
3. blender --background --factory-startup --python Tools/make_finale_end.py -- film

The user (2026-12-27): in front of the hanged man the voices begin, red fog, dark, it trembles a little, Eleanor and Lily
talk over each other; he looks into the face, "This can't be.. this.. this..."; he turns to the mirror, sees that it is
him, "..ME?", and it is cut off there. Short. After the black, for a moment, only the hanged man in the empty red room,
and a sad piano (-FinaleEndLast films that shot alone).

His face in the glass is the user's own picture of the detective, standing in for a clip in which he moves.
"""
import glob
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAVED = os.path.join(ROOT, "Saved")
FRAMES = os.path.join(SAVED, "FinaleEnd")
LAID = os.path.join(SAVED, "FinaleEndLaid")
PICTURE = os.path.join(ROOT, "Art", "Source", "Reference", "Photos", "detective_face.jpg")
WAV = os.path.join(SAVED, "finale_end.wav")
OUT = os.path.join(SAVED, "finale_end.mp4")
FPS, W, H = 24, 1280, 720

# When he speaks; the picture and the sound both end with his last word.
CANT, ME, OVER = 10.9, 19.75, 20.33
BLACK = 1.5
# The shot after the black, and the black it ends in, where the piano dies away.
LAST, AFTER = 4.42, 2.25
PARTS = 4

# The room's own frame, in cm: MasterBedroomActor.h (MirrorSeat, BuildMirror, HookAnchor), make_bedroom.py (mirror).
SEAT, LEAN = (80.0, 296.5), math.asin((315.0 - 296.5 - 0.6) / 204.0)
GLASS_PROUD, GLASS_HALF, SPRING, FOOT = 3.2, 39.5, 158.0, 6.5
HOOK_Y = 60.0
# What the picture closes in on at the end, in pixels from the middle, right and up.
AIM = (-40.0, -45.0)
# The picture: where his eyes are in it, and how many cm a pixel of it is on him.
EYES, CM = (735.0, 187.0), 0.088
OUTLINE = ((735, 26), (690, 38), (655, 70), (645, 110), (658, 170), (668, 225), (682, 275), (640, 285), (590, 340), (565, 420),
           (552, 600), (548, 767), (1072, 767), (1060, 600), (1035, 480), (1000, 385), (905, 335), (885, 265), (830, 222),
           (838, 170), (836, 110), (815, 65), (780, 36))


def smooth(a, b, t):
    x = min(1.0, max(0.0, (t - a) / (b - a)))
    return x * x * (3 - 2 * x)


def cameras():
    out = []
    for line in open(os.path.join(FRAMES, "camera.txt")):
        name, *numbers = line.split()
        if name.startswith("f"):
            out.append((name, [float(n) for n in numbers]))
    return [c for c in out if c[1][0] < OVER]


def picture():
    """In four parts at once."""
    import subprocess
    os.makedirs(LAID, exist_ok=True)
    for old in glob.glob(os.path.join(LAID, "*.jpg")):
        os.remove(old)
    parts = [subprocess.Popen([sys.executable, os.path.abspath(__file__), "part%d" % k]) for k in range(PARTS)]
    if any([p.wait() for p in parts]):
        raise SystemExit("a part failed")


def lay_pictures(part=0, parts=1):
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter

    def linear(path_or_image):
        x = np.asarray(path_or_image if isinstance(path_or_image, Image.Image) else Image.open(path_or_image).convert("RGB"), np.float32) / 255
        return x ** 2.2

    def sample(image, u, v):
        """Bilinear, clamped."""
        h, w = image.shape[:2]
        u, v = np.clip(u, 0, w - 1.001), np.clip(v, 0, h - 1.001)
        i, j = u.astype(int), v.astype(int)
        a, b = (u - i)[..., None], (v - j)[..., None]
        return ((image[j, i] * (1 - a) + image[j, i + 1] * a) * (1 - b) + (image[j + 1, i] * (1 - a) + image[j + 1, i + 1] * a) * b)

    # He stands in the dark: only what the red light finds of him, the face first. The lantern in his hand is left out
    # (it stands on the bed by now).
    shot = Image.open(PICTURE).convert("RGB")
    mask = Image.new("L", shot.size)
    ImageDraw.Draw(mask).polygon(OUTLINE, fill=255)
    mask = np.asarray(mask.filter(ImageFilter.GaussianBlur(5)), np.float32) / 255
    face = linear(shot)
    light = face @ np.array((0.40, 0.45, 0.15), np.float32)
    y, x = np.mgrid[0:shot.size[1], 0:shot.size[0]].astype(np.float32)
    near = np.exp(-(((x - 735) / 190) ** 2 + ((y - 215) / 230) ** 2))
    light = light * (0.10 + 0.90 * near)
    him = np.dstack([light, light * 0.05, light * 0.03, mask]).astype(np.float32)
    room = linear(Image.open(os.path.join(FRAMES, "mirror.jpg")).convert("RGB").filter(ImageFilter.GaussianBlur(1.6)))
    seen = [float(n) for n in next(l for l in open(os.path.join(FRAMES, "camera.txt")) if l.startswith("mirror")).split()[1:]]
    far = (W / 2) / math.tan(math.radians(seen[7] / 2))

    normal = np.array((0.0, -math.cos(LEAN), math.sin(LEAN)), np.float32)
    up = np.array((0.0, math.sin(LEAN), math.cos(LEAN)), np.float32)
    foot = (np.array((SEAT[0], SEAT[1], 0.0)) + normal * GLASS_PROUD).astype(np.float32)
    sx, sy = np.meshgrid(np.arange(W, dtype=np.float32) + 0.5 - W / 2, H / 2 - np.arange(H, dtype=np.float32) - 0.5)
    rng = np.random.default_rng(330)

    def reflection(c):
        """What the glass gives back from there, and where the glass is."""
        time, ex, ey, ez, pitch, yaw, roll, fov = c
        p, w, r = (math.radians(a) for a in (pitch, yaw, roll))
        ahead = np.array((math.cos(p) * math.cos(w), math.cos(p) * math.sin(w), math.sin(p)))
        right = np.array((-math.sin(w), math.cos(w), 0.0))
        over = np.cross(ahead, right)
        # A positive roll leans the head to the right.
        right, over = right * math.cos(r) - over * math.sin(r), over * math.cos(r) + right * math.sin(r)
        focal = (W / 2) / math.tan(math.radians(fov / 2))
        ray = (ahead * focal + sx[..., None] * right + sy[..., None] * over).astype(np.float32)
        eye = np.array((ex, ey, ez), np.float32)
        against = ray @ normal
        t = ((foot - eye) @ normal) / np.where(np.abs(against) < 1e-3, 1e-3, against)
        hit = eye + ray * t[..., None]
        a, b = (hit - foot)[..., 0], (hit - foot) @ up
        # Inside the arch: how far from its edge, in cm, softened over half a one.
        inside = np.where(b > SPRING, GLASS_HALF - np.hypot(a, b - SPRING), np.minimum(GLASS_HALF - np.abs(a), b - FOOT))
        glass = np.clip(inside * 2 + 0.5, 0, 1) * (t > 0) * (against < 0)
        back = ray - 2 * against[..., None] * normal
        by = np.minimum(back[..., 1], -1e-3)
        # The room, as far off as the hanged man is.
        q = hit + back * ((HOOK_Y - hit[..., 1]) / by)[..., None]
        depth = np.maximum(seen[2] - q[..., 1], 1.0)
        behind = sample(room, W / 2 + (q[..., 0] - seen[1]) / depth * far, H / 2 - (q[..., 2] - seen[3]) / depth * far)
        # Himself, on the upright plane his eyes are in.
        s = hit + back * ((ey - hit[..., 1]) / by)[..., None]
        u, v = EYES[0] + (s[..., 0] - ex) / CM, EYES[1] - (s[..., 2] - ez) / CM
        man = sample(him, u, v)
        within = ((u > 0) & (u < him.shape[1] - 1) & (v > 0)).astype(np.float32)
        cover = (man[..., 3] * within)[..., None]
        lit = 0.05 + 2.1 * smooth(17.2, 19.4, time)
        lit *= 1 + 0.10 * math.sin(time * 6.1)
        return behind * 0.75 * (1 - cover) + man[..., :3] * cover * lit, glass[..., None]

    # Fog: soft sheets of noise that drift, held to the room as the eye turns.
    def cloud(w, h, first):
        out = np.zeros((h, w), np.float32)
        for k in range(5):
            n = first * 2 ** k
            small = rng.random((max(2, n * h // w), n)).astype(np.float32)
            big = Image.fromarray(np.pad(small, ((0, 1), (0, 1)), mode="wrap")).resize((w, h), Image.BICUBIC)
            out += np.asarray(big) * 0.55 ** k
        out = (out - out.mean()) / out.std()
        return np.log1p(np.exp(out * 1.6)) * 0.42

    sheets = [cloud(2048, 512, 6), cloud(2048, 512, 9)]
    all_of_them = cameras()
    for k, (name, c) in enumerate(all_of_them):
        if k % parts != part:
            continue
        x = linear(os.path.join(FRAMES, name + ".jpg"))
        time, yaw = c[0], c[5]
        if yaw < -178:
            # Half a frame of open shutter, as the game's own blur.
            after = all_of_them[min(k + 1, len(all_of_them) - 1)][1]
            layer, glass = 0.0, 0.0
            steps = 5 if yaw > -262 else 1
            for n in range(steps):
                at = (n / steps - 0.4) * 0.5 if steps > 1 else 0.0
                one, where = reflection([p + (q - p) * at for p, q in zip(c, after)])
                layer, glass = layer + one * where / steps, glass + where / steps
            x = x * (1 - glass) + x * glass * 0.6 + layer
        fog = 0.0
        for n, sheet in enumerate(sheets):
            u = (sx[2::4, 2::4] + W / 2) * 0.55 + yaw * -9.0 + time * (26 + 17 * n) + 700 * n
            v = (H / 2 - sy[2::4, 2::4]) * 0.55 - c[4] * 5 + 60 + 25 * n
            fog = fog + sample(sheet[..., None], np.mod(u, 2047), v)[..., 0]
        low = np.clip(0.55 - sy / H, 0.15, 1.05)
        amount = 0.030 * smooth(0.4, 7, time) * (1 - 0.45 * smooth(17, 19.4, time))
        # Soft enough to be worked out on every fourth pixel.
        fog = np.asarray(Image.fromarray(fog.astype(np.float32)).resize((W, H), Image.BICUBIC)) * low
        x = x * (1 - np.clip(fog * 0.10, 0, 0.35))[..., None] + (fog * amount)[..., None] * np.array((1.0, 0.035, 0.02), np.float32)
        # Everything else falls away: his eyes close in on the face in the glass.
        near = 1 + 0.42 * smooth(17.0, 20.6, time)
        if near > 1:
            x = sample(x, (sx - AIM[0]) / near + AIM[0] + W / 2, H / 2 - (sy - AIM[1]) / near - AIM[1])
        x = np.clip(x, 0, 1) ** (1 / 2.2) * 255 + rng.normal(0, 1.3, (H, W, 1))
        Image.fromarray(np.clip(x, 0, 255).astype(np.uint8)).save(os.path.join(LAID, name + ".jpg"), quality=95)


def sound():
    import numpy as np
    sys.path.insert(0, os.path.join(ROOT, "Tools"))
    from make_finale_sound import RATE, TAKES, GAME, band, ends, in_room, load, loud, mono
    voices = os.path.join(ROOT, "Art", "Source", "Audio", "Finale")
    out = np.zeros((int((OVER + BLACK) * RATE), 2))
    t = np.arange(len(out)) / RATE

    def lay(x, at, side=0.0):
        i = int(at * RATE)
        if i < 0:
            x, i = x[-i:], 0
        n = min(len(x), len(out) - i)
        both = x if x.ndim > 1 else np.stack([x, x], 1)
        out[i:i + n] += (both * (1 - max(side, 0) * 0.75, 1 + min(side, 0) * 0.75))[:n]

    # He speaks alone: what is round him draws back for it, and closes over him again.
    def aside(amount):
        return np.interp(t, (CANT - 0.5, CANT, CANT + 3.4, CANT + 4.2, ME - 0.2, ME - 0.02), (1, amount, amount, 1, 1, 0.25))[:, None]

    # The whispering (approved, 60 s, its height at 55), its last wave come to its height on the mirror.
    bed = load(voices, "bed.wav")
    first = int((55.0 - (ME - 0.3)) * RATE)
    bed = bed[first:first + len(out)]
    out[:len(bed)] += bed * 1.25 * np.interp(t[:len(bed)], (0, 0.6, 3.5, 9, ME), (0, 0.0, 0.8, 1.0, 1.35))[:, None]
    # The room trembling: a rumble that comes and goes, with enough over 150 Hz for a laptop.
    rng = np.random.default_rng(27)
    low = band(rng.standard_normal(len(out)), 45, 260)
    slow = band(rng.standard_normal(len(out)), 0, 5, 1)
    low = low / low.std() * (1 + 0.5 * slow / slow.std()).clip(0.1)
    lay(low * 0.022 * np.interp(t, (0.8, 5, 13, ME), (0, 0.8, 1.2, 2.2)), 0.0)

    # Eleanor and Lily, nearer and nearer and over each other. Each file's first word is 0.9 s in.
    hers, childs = load(voices, "eleanor.wav"), load(voices, "lily.wav")
    crowd = out.copy() * 0
    keep = out.copy()
    out[:] = 0
    for x, at, level, side, dull in (
            (childs, 2.9, 0.50, -0.7, 0), (hers, 5.3, 0.85, 0.35, 0), (childs, 7.6, 0.62, 0.8, 0),
            (hers, 8.9, 0.40, -0.8, 1700), (childs, 9.9, 0.45, -0.3, 2200),
            (hers, 12.0, 0.36, 0.8, 1500), (childs, 13.2, 0.40, 0.6, 2000),
            (childs, 14.9, 0.80, -0.8, 0), (hers, 15.6, 0.85, 0.7, 0), (childs, 16.8, 0.70, 0.5, 0),
            (hers, 17.4, 0.75, -0.7, 0), (childs, 18.3, 0.85, 0.0, 0), (hers, 18.6, 0.60, 0.4, 0)):
        lay((band(x, 0, dull) if dull else x) * level, at - 0.9, side)
    crowd, out[:] = out.copy(), 0
    out += 0.72 * (keep * aside(0.28) + crowd * aside(0.16))

    # His heart, as in part one, already fast; it does not slow down.
    take = mono(load(TAKES, "freesound_finale", "701100.wav"))
    from scipy.signal import resample_poly

    def knock(start, long, dies):
        x = resample_poly(take[int(start * RATE):int((start + long) * RATE)], 3, 4)
        x = loud(ends(x, 0.008, 0.05) * np.exp(-np.arange(len(x)) / (dies * RATE)), 1.0)
        over = loud(band(np.tanh(9.0 * x), 170, 750) * np.exp(-np.arange(len(x)) / (0.06 * RATE)), 1.0)
        return loud(0.75 * np.tanh(1.6 * loud(band(x, 35, 220), 1.0)) + 0.9 * over, 1.0)

    one, two = knock(1.12, 0.26, 0.12), knock(1.95, 0.24, 0.08)
    at = 9.3
    while at < ME - 0.15:
        far = (at - 9.3) / (ME - 9.3)
        every = 0.85 - 0.48 * far
        level = (0.16 + 0.34 * far ** 1.5) * (0.6 if CANT - 0.3 < at < CANT + 3.0 else 1.0)
        lay(one * level, at)
        lay(two * level * 0.75, at + min(0.28, 0.4 * every))
        at += every

    # His breath, short and frightened, before he speaks and on the way to the glass.
    air = band(mono(load(TAKES, "freesound_finale", "554906.wav")), 110, 7500)
    for part, at, peak in (((0.95, 1.85), 6.6, 0.12), ((2.1, 3.1), 7.5, 0.13), ((0.95, 1.85), 10.05, 0.22),
                           ((3.4, 4.45), 14.55, 0.24), ((4.5, 5.6), 16.0, 0.20), ((0.95, 1.85), 18.75, 0.26)):
        lay(in_room(loud(ends(air[int(part[0] * RATE):int(part[1] * RATE)], 0.05, 0.12), peak), 0.12, 0.06, 3000, 7), at)

    # The detective, very quiet, not believing what he sees: whispered over and drawn out by the same room as theirs
    # (make_eleanor_voice.py his). The first word of each file is 0.9 s in.
    for what, at, level in (("line", CANT, 1.0), ("me", ME, 1.25)):
        lay(load(voices, "he_{}.wav".format(what)) * level, at - 0.9)

    # Cut off, in the middle of everything.
    i, n = int(OVER * RATE), int(0.004 * RATE)
    out[i - n:i] *= np.linspace(1, 0, n)[:, None]
    out[i:] = 0
    peak = np.abs(out).max()
    out = np.where(np.abs(out) > 0.75, np.sign(out) * (0.75 + 0.22 * np.tanh((np.abs(out) - 0.75) / 0.22)), out)
    # After the black: nothing but the piano.
    end = np.zeros((int(math.ceil((LAST + AFTER) * RATE)), 2))
    out = np.concatenate([out, end])
    piano = os.path.join(TAKES, "freesound_finale", PIANO[0])
    if os.path.exists(piano):
        t = np.arange(len(out)) / RATE
        begin, over = OVER + PIANO[2], len(out) / RATE
        x = mono(load(TAKES, "freesound_finale", PIANO[0]))[int(PIANO[1] * RATE):][:int((over - begin) * RATE)]
        x = np.stack([x, x], 1) * (PIANO[3] / np.abs(x).max())
        i = int(begin * RATE)
        out[i:i + len(x)] += x * np.interp(t[i:i + len(x)], (begin, begin + 0.03, over - 0.9, over - 0.05), (0, 1, 1, 0))[:, None]
    else:
        print("no piano:", piano)
    from scipy.io import wavfile
    wavfile.write(WAV, RATE, (out * 32767).astype(np.int16))
    print("wrote", WAV, "peak before the limit", round(float(peak), 2))
    for a in range(0, int(OVER) + 1):
        part = band(out[a * RATE:(a + 1) * RATE].mean(1), 150, 0)
        print(a, round(20 * math.log10(np.sqrt((part ** 2).mean()) + 1e-9), 1), end="  ")
    print()


# The piano: the file, from where in it, how long after the cut it begins, how loud (the user: the violin before it was
# far too loud, and not the tune). Its second chord brings him in, its fifth the black; the tune comes to rest there.
PIANO = ("415186.wav", 16.62, 0.45, 0.15)


def film():
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.sequence_editor_create()
    r = scene.render
    r.resolution_x, r.resolution_y, r.resolution_percentage, r.fps = W, H, 100, FPS
    scene.view_settings.view_transform = "Standard"
    scene.sequencer_colorspace_settings.name = "sRGB"
    names = sorted(glob.glob(os.path.join(LAID, "*.jpg")))
    strips = scene.sequence_editor.strips
    strip = strips.new_image("room", names[0], 2, 1)
    for one in names[1:]:
        strip.elements.append(os.path.basename(one))
    strip.frame_final_duration = len(names)
    after = 1 + len(names) + int(BLACK * FPS)
    last = sorted(glob.glob(os.path.join(FRAMES, "g*.jpg")))[:int(LAST * FPS)]
    strip = strips.new_image("last", last[0], 2, after)
    for one in last[1:]:
        strip.elements.append(os.path.basename(one))
    strip.frame_final_duration = len(last)
    strips.new_sound("sound", WAV, 1, 1)
    scene.frame_start, scene.frame_end = 1, after - 1 + len(last) + int(AFTER * FPS)
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "VIDEO"
    r.image_settings.file_format = "FFMPEG"
    r.ffmpeg.format, r.ffmpeg.codec, r.ffmpeg.audio_codec = "MPEG4", "H264", "AAC"
    r.ffmpeg.constant_rate_factor = "HIGH"
    r.filepath = OUT
    bpy.ops.render.render(animation=True)
    print("wrote", OUT, os.path.getsize(OUT) // 1024, "KB", len(names), "frames")


if __name__ == "__main__":
    if sys.argv[-1].startswith("part"):
        lay_pictures(int(sys.argv[-1][4:]), PARTS)
    else:
        {"picture": picture, "sound": sound, "film": film}[sys.argv[-1]]()
