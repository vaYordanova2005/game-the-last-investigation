"""
Builds the small things the finale's start needs (12-20), in Blender, headless, and exports each as
an FBX the art pipeline imports:

    living_tv_remote    the television's remote control, lying on the living room's coffee table

Run:
    blender --background --factory-startup --python Tools/make_finale.py
then
    Saved/run_art.ps1 -Stage models -Only living_tv_remote

The remote lies flat: origin on the middle of its underside, its length along local Y with the
end that points at the set (the infra-red window) at +Y, the buttons on +Z. Material slots are set
by name in C++ (ALivingRoomActor::BuildTelevisionRemote): Plastic, Rubber, Power, Window.
"""

import os
import sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blender_kit as K  # noqa: E402
from blender_kit import Part, cbox, ellipsoid  # noqa: E402

PREVIEW_DIR = os.path.join(K.ROOT, "Saved", "FinalePreview")

FLAT = 100.0
SLOTS = {
    "Plastic": ((0.03, 0.03, 0.03, 1.0), FLAT),
    "Rubber": ((0.12, 0.12, 0.12, 1.0), FLAT),
    "Power": ((0.45, 0.04, 0.03, 1.0), FLAT),
    "Window": ((0.02, 0.0, 0.0, 1.0), FLAT),
}

# Shared with LivingRoomActor.h (RemoteLength, RemoteWidth, RemoteHeight).
REMOTE_L = 17.0
REMOTE_W = 4.6
REMOTE_H = 1.9


def tv_remote():
    """A plain black remote of the kind every flat set came with: a rounded slab, a red power button
    by the top end, a pad of grey rubber number keys, the rocker pads for channel and volume, and a
    dark infra-red window on the top end. Two of the number keys are worn shiny (1 and 0)."""
    body = Part("Plastic", bevel=0.6, segments=3)
    rubber = Part("Rubber", bevel=0.15, segments=2)
    power = Part("Power", bevel=0.2, segments=2)
    window = Part("Window", bevel=0.1)
    L, W, H = REMOTE_L, REMOTE_W, REMOTE_H
    cbox(body, 0.0, 0.0, H * 0.5, W, L, H)
    top = H
    # The infra-red window on the top end, flush with the curve of the body.
    cbox(window, 0.0, L * 0.5 - 0.05, H * 0.55, W * 0.6, 0.25, H * 0.45)
    # Power, top right.
    ellipsoid(power, (W * 0.25, L * 0.5 - 1.6, top), (0.45, 0.45, 0.2), rings=6, sides=14)
    # Twelve number keys, three across.
    y0 = L * 0.5 - 3.4
    for row in range(4):
        for col in range(3):
            x = (col - 1) * 1.25
            y = y0 - row * 1.0
            cbox(rubber, x, y, top + 0.1, 0.9, 0.62, 0.3)
    # Channel and volume rockers, and a few round keys below.
    for sx in (-1, 1):
        cbox(rubber, sx * 1.2, y0 - 5.0, top + 0.12, 0.85, 1.9, 0.32)
    ellipsoid(rubber, (0.0, y0 - 5.0, top + 0.05), (0.55, 0.55, 0.22), rings=6, sides=14)
    for k in range(3):
        ellipsoid(rubber, ((k - 1) * 1.2, y0 - 7.4, top + 0.05), (0.32, 0.32, 0.16), rings=5, sides=10)
    return [body, rubber, power, window]


MODELS = [
    ("living_tv_remote", tv_remote),
]


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    baked = []
    for name, make in MODELS:
        obj = K.bake(make(), name, SLOTS)
        K.export(obj)
        open(os.path.join(K.MODEL_DIR, name, "GENERATED"), "w").close()
        baked.append(obj)
        dims = obj.dimensions
        print("FINALE baked {} ({} verts, {:.1f} x {:.1f} x {:.1f} cm)".format(name, len(obj.data.vertices), dims.x * 100, dims.y * 100, dims.z * 100))
    K.preview(baked, PREVIEW_DIR, "models", [
        ("top", (0.0, -0.25, 0.3), (0.0, 0.0, 0.0)),
    ])


if __name__ == "__main__":
    main()
