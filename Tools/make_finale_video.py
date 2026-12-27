"""
A film of the finale with its sound, to look at outside the game: Saved/finale.mp4.

1. blender --background --factory-startup --python Tools/make_finale_video.py -- news
   the news recording as stills, for -FinaleNews (Saved/NewsFrames).
2. The game, frame by frame (24 a second, however long each takes), with -nosound:
   ... Room01 -game -windowed -resx=1280 -resy=720 -usefixedtimestep -fps=24 -Finale -FinaleFilm=0.03
   -FinaleNews=<Saved/NewsFrames> "-LogCmds=LogTemp Verbose" -abslog=<Saved/Logs/film.log>
3. python Tools/make_finale_video.py            the sound, from the log's own list of what played where
4. blender ... -- film                          the two together
   blender ... -- cut                           the same without CUTS

The sound is laid here from the game's own files, quieter with distance from the camera of the moment;
it is close to the game's mix, not a recording of it.
"""

import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SAVED = os.path.join(ROOT, "Saved")
NEWS = os.path.join(SAVED, "NewsFrames")
FRAMES = os.path.join(SAVED, "FinaleFilm")
AUDIO = os.path.join(ROOT, "Art", "Source", "Audio", "Game")
MOVIE = os.path.join(ROOT, "Content", "Movies", "news.mp4")
LOG = os.path.join(SAVED, "Logs", "film.log")
WAV = os.path.join(SAVED, "finale.wav")
OUT = os.path.join(SAVED, "finale.mp4")
FPS = 24
# The set's snow before the recording (FinaleTuneSeconds), less the fade up (FinaleFadeIn) that is not filmed.
TUNE = 2.5 - 1.6
# What the user has taken out of the whole film, in its own seconds: "-- cut" writes finale_cut.mp4 without it.
CUTS = ((42.0, 44.0), (48.0, 50.0), (58.0, 60.0))
CUT_WAV = os.path.join(SAVED, "finale_cut.wav")
CUT_OUT = os.path.join(SAVED, "finale_cut.mp4")


def frames():
    return sorted(glob.glob(os.path.join(FRAMES, "r*"))) + sorted(glob.glob(os.path.join(FRAMES, "t*")))


def scene_of(width, height, end):
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.sequence_editor_create()
    r = scene.render
    r.resolution_x, r.resolution_y, r.resolution_percentage = width, height, 100
    r.fps, r.fps_base = FPS, 1.0
    scene.frame_start, scene.frame_end = 1, end
    scene.view_settings.view_transform = "Standard"
    scene.sequencer_colorspace_settings.name = "sRGB"
    return bpy, scene


def news():
    import bpy
    clip = bpy.data.movieclips.load(MOVIE)
    seconds = clip.frame_duration / clip.fps
    print("news", clip.frame_duration, clip.fps, list(clip.size))
    bpy, scene = scene_of(960, 540, int(seconds * FPS))
    strip = scene.sequence_editor.strips.new_movie("news", MOVIE, 1, 1, fit_method="FIT")
    print("strip", strip.frame_final_duration)
    import aud
    sound = aud.Sound(MOVIE)
    # Its last packet cannot be read; without it the file is whole.
    sound.limit(0.0, seconds - 0.1).resample(48000, False).write(os.path.join(SAVED, "news.wav"))
    os.makedirs(NEWS, exist_ok=True)
    scene.render.image_settings.file_format = "JPEG"
    scene.render.image_settings.quality = 95
    scene.render.filepath = os.path.join(NEWS, "news_####")
    bpy.ops.render.render(animation=True)


def cut():
    names = frames()
    kept = [n for i, n in enumerate(names) if not any(a <= i / FPS < b for a, b in CUTS)]
    film(kept, CUT_WAV, CUT_OUT)


def film(names=None, wav=WAV, out=OUT):
    names = names or frames()
    bpy, scene = scene_of(1280, 720, len(names))
    strips = scene.sequence_editor.strips
    strip = strips.new_image("film", names[0], 1, 1)
    for name in names[1:]:
        strip.elements.append(os.path.basename(name))
    strips.new_sound("sound", wav, 2, 1)
    r = scene.render
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "VIDEO"
    r.image_settings.file_format = "FFMPEG"
    r.ffmpeg.format = "MPEG4"
    r.ffmpeg.codec = "H264"
    r.ffmpeg.constant_rate_factor = "MEDIUM"
    r.ffmpeg.ffmpeg_preset = "GOOD"
    r.ffmpeg.audio_codec = "AAC"
    r.ffmpeg.audio_bitrate = 192
    r.filepath = out
    bpy.ops.render.render(animation=True)
    print("wrote", out, os.path.getsize(out) // 1024, "KB", len(names), "frames")


def sound():
    import numpy as np
    from scipy.io import wavfile
    from scipy.signal import resample_poly, butter, sosfilt
    rate = 48000

    def load(path):
        r, d = wavfile.read(path)
        d = d.astype(np.float32) / (np.iinfo(d.dtype).max if d.dtype.kind == "i" else 1.0)
        if d.ndim == 1:
            d = np.stack([d, d], 1)
        return d if r == rate else resample_poly(d, rate, r, axis=0).astype(np.float32)

    names = frames()
    report = sum(1 for n in names if os.path.basename(n).startswith("r")) / FPS
    total = len(names) / FPS
    out = np.zeros((int(total * rate) + rate, 2), np.float32)

    def lay(d, at, gain):
        i = max(int(at * rate), 0)
        n = min(len(d), len(out) - i)
        if n > 0:
            out[i:i + n] += d[:n] * gain

    text = open(LOG, encoding="utf-8", errors="ignore").read()
    start = float(re.search(r"Finale starts ([\d.]+)", text).group(1))
    cameras = [tuple(map(float, m)) for m in re.findall(r"Finale camera ([-\d.]+) ([-\d]+) ([-\d]+) ([-\d]+)", text)]
    played = re.findall(r"House sound (\w+) ([\d.]+) ([-\d]+) ([-\d]+) ([-\d]+) ([\d.]+) ([\d.]+)", text)
    for name, when, x, y, z, volume, falloff in played:
        at = float(when) - start
        path = os.path.join(AUDIO, name + ".wav")
        if at < -1.0 or not os.path.isfile(path):
            print("skipped", name, at)
            continue
        eye = [c for c in cameras if c[0] <= at + 0.01][-1][1:]
        far = np.linalg.norm(np.array(eye) - np.array([float(x), float(y), float(z)]))
        lay(load(path), report + at, float(volume) * max(0.0, 1.0 - max(0.0, far - 200.0) / float(falloff)))
    # The strike's thunder is played flat, not at a place.
    lay(load(os.path.join(AUDIO, "thunder_near_1.wav")), report, 1.0)
    lay(load(os.path.join(SAVED, "news.wav")), TUNE, 0.75)
    # Indoors the storm is a murmur.
    sos = butter(2, 1400, "low", fs=rate, output="sos")
    for name, gain in (("house_rain", 0.10), ("house_wind", 0.10)):
        d = load(os.path.join(AUDIO, name + ".wav"))
        d = np.tile(d, (len(out) // len(d) + 1, 1))[:len(out)]
        out += sosfilt(sos, d, axis=0).astype(np.float32) * gain
    out = out[:int(total * rate)]
    n = rate
    out[-n:] *= np.linspace(1, 0, n)[:, None]
    peak = np.abs(out).max()
    if peak > 0.97:
        out = np.tanh(out / peak * 1.2) / np.tanh(1.2) * 0.97
    wavfile.write(WAV, rate, (out * 32767).astype(np.int16))
    # The cut one: each join faded over a tenth of a second, so that it does not click.
    parts, at = [], 0
    for a, b in CUTS + ((total, total),):
        parts.append(out[at:int(a * rate)])
        at = int(b * rate)
    whole = parts[0]
    n = rate // 10
    for part in parts[1:]:
        ramp = np.linspace(0, 1, n)[:, None]
        # The end of the one before runs on, backwards and fading, under the new beginning.
        joined = part.copy()
        joined[:n] = part[:n] * ramp + whole[-n:][::-1] * (1 - ramp)
        whole = np.concatenate([whole, joined])
    wavfile.write(CUT_WAV, rate, (whole * 32767).astype(np.int16))
    print("sound", round(total, 1), "s, report", round(report, 1), "s,", len(played), "sounds, peak", round(float(peak), 2))


if __name__ == "__main__":
    if "--" in sys.argv:
        {"news": news, "film": film, "cut": cut}[sys.argv[sys.argv.index("--") + 1]]()
    else:
        sound()
