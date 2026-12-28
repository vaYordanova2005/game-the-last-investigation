"""
The README's pictures, out of the trailer's laid frames (Saved/TrailerLaid, by Tools/make_trailer_film.py).

    python Tools/make_readme_media.py
        Docs/trailer.webp   a silent, looping preview of the trailer
        Docs/*.jpg          four stills
    blender --background --factory-startup --python Tools/make_readme_media.py -- film
        Saved/trailer_github.mp4   the whole trailer under 10 MB, the most GitHub takes for its own player
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "Tools"))
DOCS = os.path.join(ROOT, "Docs")
# shot, seconds into it, seconds long. None of the figures: they are the trailer's to show.
PREVIEW = [("house", 0.0, 2.0), ("hall", 0.7, 1.7), ("library", 0.0, 1.5), ("music", 0.0, 1.5), ("wine", 0.0, 1.4),
           ("darkroom", 0.0, 1.4), ("kitchen", 0.0, 1.4), ("title", 1.6, 4.4)]
STILLS = {"hall": 1.6, "library": 1.3, "music": 0.7, "kitchen": 0.7}
WIDE, EVERY = 800, 2            # twelve frames a second


def pictures():
    from PIL import Image
    from make_trailer_film import BAR, FPS, H, LAID, W, times
    first = {name: at for name, at, *_ in times()[0] if name}

    def frame(name, seconds, wide):
        with Image.open(os.path.join(LAID, "f%05d.jpg" % (first[name] + round(seconds * FPS)))) as im:
            return im.convert("RGB").crop((0, BAR, W, H - BAR)).resize((wide, wide * (H - 2 * BAR) // W), Image.LANCZOS)

    os.makedirs(DOCS, exist_ok=True)
    for name, at in STILLS.items():
        frame(name, at, 1280).save(os.path.join(DOCS, name + ".jpg"), quality=88)
    film = [frame(name, start + k / FPS, WIDE) for name, start, long in PREVIEW for k in range(0, round(long * FPS), EVERY)]
    out = os.path.join(DOCS, "trailer.webp")
    film[0].save(out, save_all=True, append_images=film[1:], duration=round(1000 * EVERY / FPS), loop=0, quality=62, method=4)
    print(len(film), "frames", os.path.getsize(out) // 1024, "KB")


def film():
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    strips = scene.sequence_editor_create().strips
    r = scene.render
    r.resolution_x, r.resolution_y, r.resolution_percentage, r.fps = 1280, 720, 100, 24
    scene.view_settings.view_transform = "Standard"
    scene.sequencer_colorspace_settings.name = "sRGB"
    path = os.path.join(ROOT, "Trailer", "trailer.mp4")
    strip = strips.new_movie("film", path, 2, 1, fit_method="FIT")
    strips.new_sound("sound", path, 1, 1)
    scene.frame_start, scene.frame_end = 1, strip.frame_final_duration
    if hasattr(r.image_settings, "media_type"):
        r.image_settings.media_type = "VIDEO"
    r.image_settings.file_format = "FFMPEG"
    f = r.ffmpeg
    f.format, f.codec, f.audio_codec, f.audio_bitrate = "MPEG4", "H264", "AAC", 160
    f.constant_rate_factor, f.video_bitrate, f.maxrate, f.minrate, f.buffersize = "NONE", 1080, 2400, 0, 4800
    f.ffmpeg_preset = "BEST"
    r.filepath = os.path.join(ROOT, "Saved", "trailer_github.mp4")
    bpy.ops.render.render(animation=True)
    print("FILM", scene.frame_end, "frames", os.path.getsize(r.filepath) / 1e6, "MB")


if __name__ == "__main__":
    film() if "film" in sys.argv else pictures()
