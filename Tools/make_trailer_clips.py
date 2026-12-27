"""
The trailer's frames out of films that already exist: Saved/TrailerClips/<name>/f####.jpg at 24 a second, and its
sounds as wav beside their mp3s. Run once, before Tools/make_trailer_film.py.

    blender --background --factory-startup --python Tools/make_trailer_clips.py [-- name,name or sounds]
"""
import glob
import os
import sys
import wave

import aud
import bpy
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Saved", "TrailerClips")
FPS = 24
# name: film, from, to, in its own seconds. The user's clips are in Trailer/ by the start of their names.
CLIPS = {
    "house": ("Content/Movies/menu.mp4", 4.6, 6.6),
    "house_still": ("Content/Movies/menu.mp4", 7.5, 16.5),
    "wheel": ("Trailer/Messenger_creation_BE0E*", 0.0, 3.3),
    "lily": ("Trailer/Messenger_creation_910E*", 0.0, 2.45),
    "wreck": ("Trailer/bc88fd27*", 0.0, 7.9),
}

only = sys.argv[sys.argv.index("--") + 1].split(",") if "--" in sys.argv else list(CLIPS)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.sequence_editor_create()
scene.view_settings.view_transform = "Standard"
scene.sequencer_colorspace_settings.name = "sRGB"
r = scene.render
r.image_settings.file_format, r.image_settings.quality = "JPEG", 96
strips = scene.sequence_editor.strips
for name in [n for n in only if n in CLIPS]:
    film, start, end = CLIPS[name]
    path = glob.glob(os.path.join(ROOT, film))[0]
    for old in list(strips):
        strips.remove(old)
    strip = strips.new_movie("film", path, 1, 1)
    r.resolution_x, r.resolution_y, r.resolution_percentage = strip.elements[0].orig_width, strip.elements[0].orig_height, 100
    rate = strip.elements[0].orig_fps
    count = int((end - start) * FPS)
    for i in range(count):
        scene.frame_set(min(1 + round((start + i / FPS) * rate), strip.frame_final_duration))
        r.filepath = os.path.join(OUT, name, "f%04d.jpg" % i)
        bpy.ops.render.render(write_still=True)
    print("CLIP", name, count, "frames from", os.path.basename(path)[:28], round(rate), "fps")

if "--" not in sys.argv or only == ["sounds"]:
    for path in glob.glob(os.path.join(ROOT, "Art/Source/Audio/Trailer/*/*.mp3")) + glob.glob(os.path.join(ROOT, "Art/Source/Audio/Trailer/*/*.ogg")):
        wav = os.path.splitext(path)[0] + ".wav"
        if not os.path.exists(wav):
            sound = aud.Sound(path)
            x, rate = sound.data(), int(sound.specs[0])
            with wave.open(wav, "wb") as f:
                f.setnchannels(x.shape[1])
                f.setsampwidth(2)
                f.setframerate(rate)
                f.writeframes((np.clip(x, -1, 1) * 32767).astype(np.int16).tobytes())
    print("CLIP sounds done")
