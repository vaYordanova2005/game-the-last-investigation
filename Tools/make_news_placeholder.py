"""
Renders the finale's placeholder recording, Content/Movies/news.mp4 (12-20): eight seconds of
colour bars with a caption and a beeping tone, H.264 + AAC in an MP4, made entirely in Blender
(its own FFmpeg) so nothing is downloaded. It only stands in until the user drops her own video
(made with Google Flow) at the same path; the game loads the file by path, so no code changes.

Run:
    blender --background --factory-startup --python Tools/make_news_placeholder.py
"""

import math
import os
import struct
import wave

import bpy

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Content", "Movies", "news.mp4")
WAV = os.path.join(ROOT, "Saved", "news_placeholder_tone.wav")

FPS = 25
SECONDS = 8
W, H = 640, 360

BARS = [
    (0.75, 0.75, 0.75), (0.75, 0.75, 0.0), (0.0, 0.75, 0.75), (0.0, 0.75, 0.0),
    (0.75, 0.0, 0.75), (0.75, 0.0, 0.0), (0.0, 0.0, 0.75),
]


def write_tone():
    """A 1 kHz tone, half a second on, half a second off: the test card's beep."""
    rate = 44100
    os.makedirs(os.path.dirname(WAV), exist_ok=True)
    with wave.open(WAV, "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(rate)
        frames = bytearray()
        for i in range(rate * SECONDS):
            t = i / rate
            on = (t % 1.0) < 0.5
            v = 0.25 * math.sin(2.0 * math.pi * 1000.0 * t) if on else 0.0
            frames += struct.pack("<h", int(v * 32767))
        out.writeframes(bytes(frames))


def flat(name, colour):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (colour[0], colour[1], colour[2], 1.0)
    return mat


def plane(name, x, y, sx, sy, colour, z=0.0):
    bpy.ops.mesh.primitive_plane_add(size=1.0, location=(x, y, z))
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (sx, sy, 1.0)
    obj.data.materials.append(flat(name, colour))
    return obj


def text(body, x, y, size, colour, z=0.02):
    bpy.ops.object.text_add(location=(x, y, z))
    obj = bpy.context.active_object
    obj.data.body = body
    obj.data.size = size
    obj.data.align_x = "CENTER"
    obj.data.align_y = "CENTER"
    obj.data.materials.append(flat("text_" + body[:8], colour))
    return obj


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    write_tone()
    scene = bpy.context.scene
    scene.render.resolution_x, scene.render.resolution_y = W, H
    scene.render.resolution_percentage = 100
    scene.render.fps = FPS
    scene.frame_start, scene.frame_end = 1, FPS * SECONDS
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "FLAT"
    scene.display.shading.color_type = "MATERIAL"
    scene.view_settings.view_transform = "Standard"

    # The picture is 16 x 9 units, seen square on by an orthographic camera.
    camera_data = bpy.data.cameras.new("camera")
    camera_data.type = "ORTHO"
    camera_data.ortho_scale = 16.0
    camera = bpy.data.objects.new("camera", camera_data)
    camera.location = (0.0, 0.0, 10.0)
    scene.collection.objects.link(camera)
    scene.camera = camera

    for i, colour in enumerate(BARS):
        plane("bar{}".format(i), -8.0 + 16.0 / 7.0 * (i + 0.5), 1.0, 16.0 / 7.0, 7.0, colour)
    plane("band", 0.0, -3.0, 16.0, 3.0, (0.02, 0.02, 0.03), z=0.01)
    text("PLACEHOLDER - NEWS RECORDING", 0.0, -2.4, 0.62, (0.9, 0.9, 0.9))
    text("replace Content/Movies/news.mp4", 0.0, -3.5, 0.45, (0.55, 0.55, 0.6))

    # A white block crossing the band left to right over the eight seconds: the picture is moving.
    marker = plane("marker", -7.6, -4.3, 0.5, 0.25, (1.0, 1.0, 1.0), z=0.02)
    marker.keyframe_insert("location", frame=1)
    marker.location.x = 7.6
    marker.keyframe_insert("location", frame=FPS * SECONDS)

    # The tone, through the sequencer (the scene still renders the camera: no picture strips).
    editor = scene.sequence_editor_create()
    strips = editor.strips if hasattr(editor, "strips") else editor.sequences
    strips.new_sound("tone", WAV, 1, 1)

    settings = scene.render.image_settings
    if hasattr(settings, "media_type"):
        settings.media_type = "VIDEO"
    settings.file_format = "FFMPEG"
    scene.render.ffmpeg.format = "MPEG4"
    scene.render.ffmpeg.codec = "H264"
    scene.render.ffmpeg.constant_rate_factor = "MEDIUM"
    scene.render.ffmpeg.audio_codec = "AAC"
    scene.render.ffmpeg.audio_channels = "STEREO"
    scene.render.ffmpeg.audio_mixrate = 44100
    scene.render.ffmpeg.audio_bitrate = 128
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    if os.path.exists(OUT):
        os.remove(OUT)
    scene.render.filepath = OUT
    bpy.ops.render.render(animation=True)
    print("NEWS placeholder written to {} ({} bytes)".format(OUT, os.path.getsize(OUT) if os.path.exists(OUT) else 0))


if __name__ == "__main__":
    main()
