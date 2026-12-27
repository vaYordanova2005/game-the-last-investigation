"""
The finale after the report, a draft: the user's Google Flow clips and, between them, stills of the game.

blender --background --factory-startup --python Tools/make_finale_flow.py
Clips in Saved/Flow/clips, the game's frames in Saved/FinaleFilm (make_finale_video.py). Flow's own sound is
never used: run Tools/make_finale_sound.py first (USER-CHOSEN: his heart at every blink, no music). Writes
Saved/finale_flow.mp4.
"""

import glob
import os

import bpy

SAVED = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Saved")
FPS = 24
# What plays, in order: a clip or the game ("r" report, "t" scene), from and to in its own seconds, and how long
# the black between it and the one before it takes, going down and coming up: a blink. USER-APPROVED (12-26) after
# hard cuts and match dissolves were both tried; do not change the cut without asking.
CUT = [
    ("r", 27.3, 33.3, 0.0),
    ("1_sofa.mp4", 0.0, 7.6, 0.0),
    ("t", 11.7, 14.6, 1.3),
    ("t", 23.4, 26.4, 0.7),
    ("5_takes_lantern_c.mp4", 0.0, 3.3, 0.8),
    ("6_to_the_bed_a.mp4", 0.7, 5.4, 0.7),
    ("t", 42.2, 47.2, 1.1),
]
# Every shot after the report goes in this much while it lasts; a clip starts a little in, to lose its edges.
PUSH, CROP, CROP_RIGHT = 1.035, 1.045, 18
# The strike that ends the report. It also hides one man changing for the other.
FLASHES = (1,)
FLASH = ((-0.04, 0.0), (0.0, 0.6), (0.12, 0.12), (0.2, 0.42), (0.75, 0.0))

def stills(kind, start, end):
    names = sorted(glob.glob(os.path.join(SAVED, "FinaleFilm", kind + "*.jpg")))
    return [n for n in names if start <= float(os.path.basename(n)[1:-4]) < end]


def vignette(strips, stop):
    """The same dark corners over the game and the clips, so that they look shot with one lens."""
    import numpy as np
    y, x = np.mgrid[0:720, 0:1280].astype(np.float32)
    far = np.hypot((x - 639.5) / 735.0, (y - 359.5) / 600.0)
    pixels = np.zeros((720, 1280, 4), np.float32)
    pixels[..., 3] = np.clip((far - 0.45) / 0.65, 0.0, 1.0) ** 1.6 * 0.6
    image = bpy.data.images.new("vignette", 1280, 720, alpha=True)
    image.pixels.foreach_set(pixels.ravel())
    image.filepath_raw = os.path.join(SAVED, "Flow", "vignette.png")
    image.file_format = "PNG"
    image.save()
    strip = strips.new_image("vignette", image.filepath_raw, 3 + len(CUT), 1)
    strip.frame_final_duration = stop
    strip.blend_type = "ALPHA_OVER"


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.sequence_editor_create()
    r = scene.render
    r.resolution_x, r.resolution_y, r.resolution_percentage = 1280, 720, 100
    r.fps = FPS
    scene.view_settings.view_transform = "Standard"
    scene.sequencer_colorspace_settings.name = "sRGB"
    strips = scene.sequence_editor.strips
    at = 1
    for i, (name, start, end, over) in enumerate(CUT):
        clip = name.endswith(".mp4")
        after = CUT[i + 1][3] if i + 1 < len(CUT) else 0.0
        up, down = round(over * 0.55 * FPS), round(after * 0.45 * FPS)
        if clip:
            strip = strips.new_movie(name, os.path.join(SAVED, "Flow", "clips", name), 2 + i, 1, fit_method="FIT")
            first = int(start * FPS)
            strip.frame_start = at - first
            strip.frame_offset_start = first
            strip.frame_final_duration = int((end - start) * FPS)
        else:
            names = stills(name, start, end)
            strip = strips.new_image("game%d" % i, names[0], 2 + i, at)
            for one in names[1:]:
                strip.elements.append(os.path.basename(one))
            strip.frame_final_duration = len(names)
        last = at + strip.frame_final_duration - 1
        strip.blend_type = "ALPHA_OVER"
        size = CROP if clip else 1.0
        strip.transform.offset_x = CROP_RIGHT if clip else 0
        for frame, scale in ((at, size), (last, size * (PUSH if i else 1.0))):
            strip.transform.scale_x = strip.transform.scale_y = scale
            strip.transform.keyframe_insert("scale_x", frame=frame)
            strip.transform.keyframe_insert("scale_y", frame=frame)
        keys = [(at, 0.0), (at + up, 1.0)] if up else []
        if down:
            keys += [(last - down, 1.0), (last, 0.0)]
        if i == len(CUT) - 1:
            keys += [(last - 40, 1.0), (last - 4, 0.0)]
        for frame, value in keys:
            strip.blend_alpha = value
            strip.keyframe_insert("blend_alpha", frame=frame)
        if i in FLASHES:
            flash = strips.new_effect("flash%d" % i, "COLOR", 2 + len(CUT), frame_start=at - 1, length=24)
            flash.color = (0.80, 0.88, 1.0)
            flash.blend_type = "ADD"
            for when, value in FLASH:
                flash.blend_alpha = value
                flash.keyframe_insert("blend_alpha", frame=at + round(when * FPS))
        print("cut", name, round((at - 1) / FPS, 2), "to", round(last / FPS, 2))
        at = last + 1
        stop = last
    vignette(strips, stop)
    at = stop + 1
    # The sound is Tools/make_finale_sound.py's; it runs on in the black after the picture (its TAIL).
    sound = strips.new_sound("sound", os.path.join(SAVED, "finale_flow.wav"), 1, 1)
    scene.frame_start, scene.frame_end = 1, at - 1 + int(1.5 * FPS)
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "VIDEO"
    r.image_settings.file_format = "FFMPEG"
    r.ffmpeg.format = "MPEG4"
    r.ffmpeg.codec = "H264"
    r.ffmpeg.constant_rate_factor = "MEDIUM"
    r.ffmpeg.audio_codec = "AAC"
    r.filepath = os.path.join(SAVED, "finale_flow.mp4")
    bpy.ops.render.render(animation=True)
    print("wrote", r.filepath, os.path.getsize(r.filepath) // 1024, "KB", at - 1, "frames")


main()
