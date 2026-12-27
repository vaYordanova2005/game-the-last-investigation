"""
The whole finale after the report in one film: Saved/finale_whole.mp4, from the two approved parts in
Saved/FinaleApproved (part1: make_finale_flow.py and make_finale_sound.py; part2: make_finale_end.py).

blender --background --factory-startup --python Tools/make_finale_whole.py
... -- game     Content/Movies/finale.mp4: the same from the strike on. The six seconds of the report before it
                are the game's own there (AFinaleSceneActor), and the strike hides the change from one to the other.

Nothing in either part is changed. Part one ends in silence and a second and a half of black; part two comes up out of it.
"""
import os
import sys

import bpy

SAVED = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Saved")
PARTS = os.path.join(SAVED, "FinaleApproved")
GAME = sys.argv[-1] == "game"
OUT = os.path.join(os.path.dirname(SAVED), "Content", "Movies", "finale.mp4") if GAME else os.path.join(SAVED, "finale_whole.mp4")
# The first frame of the strike: make_finale_flow.CUT's report is six seconds.
STRIKE = 6 * 24 + 1

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.sequence_editor_create()
r = scene.render
r.resolution_x, r.resolution_y, r.resolution_percentage, r.fps = 1280, 720, 100, 24
scene.view_settings.view_transform = "Standard"
scene.sequencer_colorspace_settings.name = "sRGB"
at = 1
for part in ("part1", "part2"):
    # The picture from the film, the sound from its own file: not squeezed twice.
    picture = scene.sequence_editor.strips.new_movie(part, os.path.join(PARTS, part + ".mp4"), 2, at)
    scene.sequence_editor.strips.new_sound(part + " sound", os.path.join(PARTS, part + ".wav"), 1, at)
    print("WHOLE", part, "from", round((at - 1) / 24, 2), "s,", picture.frame_final_duration, "frames")
    at += picture.frame_final_duration
scene.frame_start, scene.frame_end = STRIKE if GAME else 1, at - 1
if hasattr(r.image_settings, "media_type"):
    r.image_settings.media_type = "VIDEO"
r.image_settings.file_format = "FFMPEG"
r.ffmpeg.format, r.ffmpeg.codec, r.ffmpeg.audio_codec = "MPEG4", "H264", "AAC"
r.ffmpeg.constant_rate_factor = "HIGH"
r.ffmpeg.audio_bitrate = 256
r.filepath = OUT
bpy.ops.render.render(animation=True)
print("WHOLE wrote", OUT, os.path.getsize(OUT) // 1024, "KB,", round((at - scene.frame_start) / 24, 2), "s")
