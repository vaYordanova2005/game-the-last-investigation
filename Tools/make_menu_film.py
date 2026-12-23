"""
The film behind the main menu, Content/Movies/menu.mp4: the house in the storm, thirty seconds that
come round without a cut. Everything in it is ours: the frames are the game's own, the mist and the
figures in the window are laid in here.

1. The frames, 1920 x 1080 at 24 a second, into Saved/RoomFilm (about eight minutes on the MX250):

    UnrealEditor-Cmd.exe <uproject> Room01 -game -nosound -windowed -ForceRes -resx=1920 -resy=1080
        -ExecCmds="r.SetRes 1920x1080w" -FullQuality -UseFixedTimeStep -FPS=24 -RoomShot=5 -RoomShotFly
        -RoomShotNoLantern -RoomFilm=816
        -RoomFilmStrikes=168:189.5:38:60+456:260.5:35:110+672:229.5:38:45

   from the place the user chose with -MenuCamera (12-23: 1922.2 3019.2 -111.4 214.60 11.50 90.0 0),
   turned ten degrees to leave the left to the words. Saved/MenuCamera.txt has to say:
   1922.2 3019.2 -111.4 204.60 11.50 100.0 0
   Another view needs its own WINDOW and mist (Laying.mist).

2. python Tools/make_menu_film.py [frame ...]     lays the rest in, into Saved/MenuFilm; with frame
                                                  numbers, only those
3. blender --background --factory-startup --python Tools/make_menu_film.py     encodes it

The strikes are at 5, 17 and 26 seconds (their frames less LEAD, over FPS): the menu's thunder goes by
them (MenuStrikes in TheLastInvestigationGameModeBase.cpp).
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FRAMES = os.path.join(ROOT, "Saved", "RoomFilm")
LAID = os.path.join(ROOT, "Saved", "MenuFilm")
OUT = os.path.join(ROOT, "Content", "Movies", "menu.mp4")
FPS, LEAD, LENGTH, OVERLAP = 24, 48, 720, 48
W, H = 1920, 1080

# Lily's window (left, top, right, bottom), and when somebody stands in it.
WINDOW = (1419, 591, 1464, 665)
GLASS = ((1420, 593), (1455, 596), (1461, 662), (1425, 662))    # its corners: it is seen at a slant
SEEN = (19.2, 22.4)


def encode():
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.sequence_editor_create()
    strips = scene.sequence_editor.strips
    names = sorted(n for n in os.listdir(LAID) if n.endswith(".png"))
    assert len(names) == LENGTH, len(names)
    strip = strips.new_image("film", os.path.join(LAID, names[0]), 1, 1)
    for name in names[1:]:
        strip.elements.append(name)
    r = scene.render
    r.resolution_x, r.resolution_y, r.resolution_percentage = W, H, 100
    r.fps, r.fps_base = FPS, 1.0
    scene.frame_start, scene.frame_end = 1, LENGTH
    scene.view_settings.view_transform = "Standard"
    scene.sequencer_colorspace_settings.name = "sRGB"
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "VIDEO"
    r.image_settings.file_format = "FFMPEG"
    r.ffmpeg.format = "MPEG4"
    r.ffmpeg.codec = "H264"
    r.ffmpeg.constant_rate_factor = "HIGH"
    r.ffmpeg.ffmpeg_preset = "GOOD"
    r.ffmpeg.gopsize = 24
    r.ffmpeg.audio_codec = "NONE"
    r.filepath = OUT
    bpy.ops.render.render(animation=True)
    print("wrote", OUT, os.path.getsize(OUT) // 1024, "KB")


# ---------------------------------------------------------------------------------------------

def tile_noise(np, h, w, low, power, seed, stretch=6.0):
    """Cloudy noise that meets itself at every edge: white in the spectrum, falling off with fineness,
    and longer than it is high by the stretch."""
    rng = np.random.default_rng(seed)
    fy, fx = np.fft.fftfreq(h)[:, None] * h, np.fft.rfftfreq(w)[None, :] * w * (h / w) * stretch
    f = np.sqrt(fy * fy + fx * fx)
    shape = np.where(f < low, 0.0, 1.0 / np.maximum(f, 1.0) ** power)
    x = np.fft.irfft2(shape * np.exp(2j * np.pi * rng.random(shape.shape)), (h, w))
    x = (x - x.mean()) / x.std()
    # Eased towards its ends, never cut off there: that left flat pale patches.
    return (0.5 + 0.5 * np.tanh(x * 0.52)).astype(np.float32)


class Laying:
    def __init__(self):
        import numpy as np
        from PIL import Image
        self.np, self.Image = np, Image
        y, x = np.mgrid[0:H, 0:W].astype(np.float32)
        self.u, self.v = x / W, y / H
        # Two sheets for each bank of mist, drifting against each other, so that it turns over.
        self.sheets = [tile_noise(np, 512, 2048, 1.6, 1.55, s, stretch=5.0) for s in (1, 2, 3, 4)]
        # And four slow lines for their tops, with nothing sharp in them: that came down as streaks.
        self.sheets += [tile_noise(np, 512, 2048, 0.8, 3.2, s) for s in (11, 12, 13, 14)]
        self.calm = self.sky_level(self.source(LEAD + 24))
        still = np.median(np.stack([self.source(LEAD + k) for k in range(0, 72, 6)]), axis=0)
        l, t, r, b = WINDOW
        pane = still[t:b, l:r].mean(axis=2)
        # Everything behind the glazing bars, the curtain too.
        self.panes = np.clip((62.0 - pane) / 14.0, 0, 1)[..., None]
        from PIL import ImageDraw
        glass = Image.new("L", (r - l, b - t), 0)
        ImageDraw.Draw(glass).polygon([(x - l, y - t) for x, y in GLASS], fill=255)
        self.panes = self.panes * (np.asarray(glass).astype(np.float32) / 255.0)[..., None]
        self.figures = self.draw_figures(r - l, b - t)

    def source(self, i):
        path = os.path.join(FRAMES, "frame_{:05d}.png".format(i))
        return self.np.asarray(self.Image.open(path).convert("RGB")).astype(self.np.float32)

    def sky_level(self, f):
        return float(f[40:300:4, 900:1700:4].mean())

    def draw_figures(self, w, h):
        """A woman and a girl beside her, from the waist up, black against whatever is behind them."""
        from PIL import ImageDraw, ImageFilter
        s = 16
        im = self.Image.new("L", (w * s, h * s), 0)
        d = ImageDraw.Draw(im)

        def person(cx, top, scale):
            def p(x, y):
                return ((cx + x * scale) * s, (top + y * scale) * s)
            d.ellipse([*p(-3.3, 0), *p(3.3, 8.6)], fill=255)
            d.polygon([p(-3.6, 3), p(3.6, 3), p(4.6, 14), p(-4.6, 14)], fill=255)      # the hair, down
            d.polygon([p(-2, 8), p(2, 8), p(6.6, 13), p(7.4, 22), p(6.6, 34), p(7.6, 80), p(-7.6, 80), p(-6.6, 34), p(-7.4, 22), p(-6.6, 13)], fill=255)
        person(w * 0.33, h * 0.24, 1.12)
        person(w * 0.73, h * 0.47, 0.92)
        im = im.filter(ImageFilter.GaussianBlur(s * 0.5)).resize((w, h), self.Image.LANCZOS)
        return (self.np.asarray(im).astype(self.np.float32) / 255.0)[..., None]

    def sheet(self, k, u, v):
        np, s = self.np, self.sheets[k]
        h, w = s.shape
        x, y = (u % 1.0) * w, (v % 1.0) * h
        x0, y0 = x.astype(np.int32), y.astype(np.int32)
        fx, fy = x - x0, y - y0
        x0 %= w
        y0 %= h
        x1, y1 = (x0 + 1) % w, (y0 + 1) % h
        return (s[y0, x0] * (1 - fx) + s[y0, x1] * fx) * (1 - fy) + (s[y1, x0] * (1 - fx) + s[y1, x1] * fx) * fy

    # The banks, far to near: where the top lies, how softly it comes up, how far the top rolls, how
    # thick it is, its grain along and up, how many times it goes past in the film and which way.
    BANKS = ((0.640, 0.12, 0.030, 0.50, 2, 2.0, 1), (0.700, 0.15, 0.040, 0.50, 1, 1.5, -1),
             (0.780, 0.18, 0.050, 0.52, 1, 1.1, 1), (0.865, 0.20, 0.060, 0.55, 1, 0.8, -1))

    def mist(self, turn):
        """
        How much of every pixel is mist; turn is 0 to 1 over the film. It lies in long flat banks one
        behind another, a veil with thicker and thinner in it and never a hole: lumps read as cotton.
        """
        np = self.np
        # A quarter the size each way: there is nothing fine in mist, and it is most of the work.
        u, v = self.u[2::4, 2::4], self.v[2::4, 2::4]
        clear = np.ones_like(u)
        for i, (top, soft, roll, body, along, up, way) in enumerate(self.BANKS):
            # The top rolls by a noise taken along one line, so that it is an edge and not a texture.
            crest = self.sheet(4 + i, u * along + way * turn, np.full_like(v, 0.13 + 0.2 * i)) - 0.5
            grain = self.sheet((i + 1) % 4, u * along - way * turn, v * up + crest * 0.25)
            a = np.clip((v - top - crest * roll * 4.0) / soft, 0, 1)
            a = a * a * (3 - 2 * a)
            clear *= 1 - a * body * (0.22 + 1.45 * np.clip(grain - 0.12, 0, 0.8) ** 1.25)
        a = (1 - clear).astype(np.float32)
        return np.asarray(self.Image.fromarray(a).resize((W, H), self.Image.BICUBIC))

    def frame(self, k):
        np = self.np
        f = self.source(LEAD + k)
        if k < OVERLAP:
            # The film's end runs on under its beginning.
            a = k / OVERLAP
            f = f * a + self.source(LEAD + LENGTH + k) * (1 - a)
        flash = float(np.clip((self.sky_level(f) - self.calm - 0.6) / 34.0, 0, 1))
        t = k / FPS

        l, top, r, b = WINDOW
        if SEEN[0] < t < SEEN[1]:
            up = min(1.0, (t - SEEN[0]) / 0.7) * min(1.0, (SEEN[1] - t) / 0.12)
            shiver = 0.88 + 0.12 * np.sin(t * 21.0) * np.sin(t * 8.3)
            y = np.linspace(0.75, 1.1, b - top)[:, None, None]
            light = np.array([96, 74, 44], np.float32) * y * up * shiver
            here = f[top:b, l:r] + light * self.panes
            f[top:b, l:r] = here * (1 - 0.95 * self.figures * self.panes * min(1.0, up * 1.5))

        a = np.clip(self.mist(t * FPS / LENGTH), 0, 1)[..., None]
        lit = np.array([0.84, 0.94, 1.08], np.float32)
        f = f * (1 - a) + lit * (37 + 84 * flash) * a

        # Darker towards every edge. What the words stand on is the menu's own (SMainMenu).
        u, v = self.u, self.v
        edge = 1 - 0.38 * np.clip(np.hypot((u - 0.56) / 0.72, (v - 0.5) / 0.74) - 0.55, 0, 1)
        f = f * edge[..., None]
        # Between strikes it is lifted a good way: as filmed, half of it cannot be made out.
        lifted = 255 * np.clip(f / 255, 0, 1) ** 0.80 * 1.32
        f = f + (lifted - f) * (1 - 0.75 * flash)
        # The flash turns the leaves and the brick their own colours: pulled back towards the night's.
        grey = f.mean(axis=2, keepdims=True)
        f = grey * np.array([0.94, 0.99, 1.09], np.float32) * 0.45 + f * 0.55
        rng = np.random.default_rng(9000 + k)
        f = f * 1.12 + rng.normal(0, 1.1, (H, W, 1)).astype(np.float32)
        self.Image.fromarray(np.clip(f, 0, 255).astype(np.uint8)).save(os.path.join(LAID, "film_{:04d}.png".format(k)), compress_level=1)
        return k


LAYER = None


def one(k):
    global LAYER
    if LAYER is None:
        LAYER = Laying()
    return LAYER.frame(k)


def lay(only):
    from multiprocessing import Pool
    os.makedirs(LAID, exist_ok=True)
    with Pool(1 if only else 4) as pool:
        for done in pool.imap_unordered(one, only or range(LENGTH), 1 if only else 12):
            if done % 120 == 0:
                print("laid", done, flush=True)


if __name__ == "__main__":
    if "bpy" in sys.modules or "blender" in os.path.basename(sys.executable).lower() or "--background" in sys.argv:
        encode()
    else:
        lay([int(a) for a in sys.argv[1:]])
