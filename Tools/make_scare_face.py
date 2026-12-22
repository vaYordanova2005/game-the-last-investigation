"""
Renders the face that fills the screen when the notebook is closed after the nursery: Lily's own
(make_figures.py: the same MakeHuman girl, all CC0), gone black, the eyes far too wide.

    blender --background --factory-startup --python Tools/make_scare_face.py

Writes Content/UI/scare_lily.png, 1920 x 1080. USER-APPROVED as it is, the wet hair across the
eyes and the bare balls behind it: it frightened her. Do not tidy it.
"""
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blender_kit as K  # noqa: E402
import make_figures as F  # noqa: E402
import make_hanged_man as H  # noqa: E402

OUT = os.path.join(K.ROOT, "Content", "UI", "scare_lily.png")
# How far round each eye the skin is pulled, how far the lids go, and the eyeball, in metres.
PULL, OPEN, BALL = 0.034, 0.0085, 0.0175


def nodes_of(name):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    tree = material.node_tree
    return material, tree, next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")


def ramp(tree, source, stops):
    node = tree.nodes.new("ShaderNodeValToRGB")
    while len(node.color_ramp.elements) < len(stops):
        node.color_ramp.elements.new(0.5)
    for element, (at, colour) in zip(node.color_ramp.elements, stops):
        element.position, element.color = at, tuple(colour) + (1.0,)
    tree.links.new(source, node.inputs[0])
    return node.outputs[0]


def noise(tree, scale, detail=8.0, distortion=0.0):
    node = tree.nodes.new("ShaderNodeTexNoise")
    coords = tree.nodes.new("ShaderNodeTexCoord")
    node.inputs["Scale"].default_value, node.inputs["Detail"].default_value = scale, detail
    node.inputs["Distortion"].default_value = distortion
    tree.links.new(coords.outputs["Object"], node.inputs["Vector"])
    return node.outputs[0]


def multiply(tree, a, b):
    node = tree.nodes.new("ShaderNodeMix")
    node.data_type, node.blend_type = "RGBA", "MULTIPLY"
    node.inputs["Factor"].default_value = 1.0
    colours = [s for s in node.inputs if s.type == "RGBA"]
    tree.links.new(a, colours[0])
    tree.links.new(b, colours[1])
    return next(s for s in node.outputs if s.type == "RGBA")


def blacken(material):
    """No skin left: soot, a grey so dark only the light's edges find the face, with ash lying in
    patches and a surface gone to pores and creases. Neutral, or it reads as brown."""
    tree = material.node_tree
    bsdf = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    soot = ramp(tree, noise(tree, 30.0, 12.0, 1.2), ((0.42, (0.0035, 0.0036, 0.004)), (0.60, (0.014, 0.014, 0.015)), (0.78, (0.075, 0.075, 0.078))))
    tree.links.new(soot, bsdf.inputs["Base Color"])
    tree.links.new(ramp(tree, noise(tree, 45.0, 10.0, 0.8), ((0.38, (0.30,) * 3), (0.62, (0.78,) * 3))), bsdf.inputs["Roughness"])
    normal = None
    for scale, distortion, strength, distance in ((55.0, 2.2, 0.75, 0.0022), (420.0, 0.4, 0.55, 0.0006)):
        bump = tree.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = strength, distance
        tree.links.new(noise(tree, scale, 12.0, distortion), bump.inputs["Height"])
        if normal:
            tree.links.new(normal, bump.inputs["Normal"])
        normal = bump.outputs["Normal"]
    tree.links.new(normal, bsdf.inputs["Normal"])


def strands(middle, crown):
    """Wet black hair hanging over the face in thin ropes, thickest at the temples."""
    rng = np.random.default_rng(12)
    curve = bpy.data.curves.new("strands", "CURVE")
    curve.dimensions, curve.bevel_depth, curve.bevel_resolution = "3D", 0.00085, 2
    for _ in range(330):
        side = rng.choice((-1.0, 1.0))
        x = side * (0.075 - abs(rng.normal(0.0, 0.021)))
        if rng.random() < 0.10:
            x = rng.uniform(-0.05, 0.05)
        length, wave, phase = rng.uniform(0.16, 0.30), rng.uniform(0.001, 0.005), rng.uniform(0, 6.28)
        lean = rng.normal(-0.10 * x / 0.075, 0.09)
        spline = curve.splines.new("POLY")
        count = 40
        spline.points.add(count - 1)
        clump = rng.uniform(-0.004, 0.004)
        for i, point in enumerate(spline.points):
            v = i / (count - 1)
            px = x + lean * v * length + wave * np.sin(phase + 7.0 * v) + clump * v
            # Over the brow, then hanging clear in front of the face.
            py = middle.y - 0.022 - 0.024 * min(v * 5.0, 1.0) + 3.4 * px * px + 0.002 * np.sin(phase * 2 + 4 * v)
            if v < 0.2:
                py += 0.055 * (1.0 - v / 0.2) ** 2
            point.co = (px, py, crown - 0.028 - length * v, 1.0)
            point.radius = float(rng.uniform(0.5, 1.0) if i == 0 else spline.points[0].radius * (1.0 - 0.75 * v))
    obj = bpy.data.objects.new("strands", curve)
    bpy.context.scene.collection.objects.link(obj)
    material, tree, bsdf = nodes_of("Strand")
    bsdf.inputs["Base Color"].default_value = (0.012, 0.010, 0.009, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.34
    curve.materials.append(material)


def eye(centre, look):
    """A bare staring eyeball: bloodshot white, a small washed-out iris, a pin of a pupil."""
    bpy.ops.mesh.primitive_uv_sphere_add(segments=96, ring_count=64, radius=BALL, location=centre)
    ball = bpy.context.object
    # Poles on the gaze: local +Z is where it looks.
    ball.rotation_euler = (look - centre).to_track_quat("Z", "Y").to_euler()
    bpy.ops.object.shade_smooth()
    material, tree, bsdf = nodes_of("Stare")
    coords = tree.nodes.new("ShaderNodeTexCoord")
    split = tree.nodes.new("ShaderNodeSeparateXYZ")
    tree.links.new(coords.outputs["Object"], split.inputs[0])
    unit = tree.nodes.new("ShaderNodeMath")
    unit.operation = "DIVIDE"
    unit.inputs[1].default_value = BALL
    tree.links.new(split.outputs["Z"], unit.inputs[0])
    # cos of the angle off the gaze: pupil, iris, its dark rim, then the white.
    zones = ramp(tree, unit.outputs[0], ((0.0, (0.34, 0.12, 0.09)), (0.62, (0.74, 0.62, 0.55)), (0.948, (0.80, 0.77, 0.72)),
                                         (0.958, (0.05, 0.06, 0.07)), (0.970, (0.42, 0.50, 0.52)), (0.9945, (0.30, 0.37, 0.39)),
                                         (0.9962, (0.0, 0.0, 0.0))))
    veins = ramp(tree, noise(tree, 210.0, 3.0, 2.5), ((0.475, (1.0, 1.0, 1.0)), (0.50, (0.62, 0.10, 0.07)), (0.525, (1.0, 1.0, 1.0))))
    out = multiply(tree, zones, veins)
    tree.links.new(out, bsdf.inputs["Base Color"])
    tree.links.new(out, bsdf.inputs["Emission Color"])
    bsdf.inputs["Emission Strength"].default_value = 0.10
    bsdf.inputs["Roughness"].default_value = 0.06
    ball.data.materials.append(material)


def widen(skin, centre):
    """The lids dragged back off the eye and laid over the bigger ball."""
    for v in skin.data.vertices:
        dx, dz = v.co.x - centre.x, v.co.z - centre.z
        r = float(np.hypot(dx, dz))
        if r > PULL or v.co.y > centre.y + 0.012 or r < 1e-6:
            continue
        # Taller than wide: that is what fear does to an eye.
        up = abs(dz) / r
        reach = OPEN * (0.55 + 0.65 * up)
        out = reach + r * (PULL - reach) / PULL
        v.co.x, v.co.z = centre.x + dx * out / r, centre.z + dz * out / r
        if out < BALL * 0.985:
            v.co.y = min(v.co.y, centre.y - float(np.sqrt(BALL ** 2 - out ** 2)) - 0.0012)


def main():
    spec = F.FIGURES["figure_girl"]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    H.MACROS, H.SKIN = spec["macros"], spec["skin"]
    # The chin down, looking up at him from under her brow.
    H.POSE = F.STAND + (("neck_01", (0.0, -0.20, 1.0)), ("head", (0.16, -0.24, 1.0)))
    H.ASSETS = (("clothes", "female_elegantsuit01.mhclo", "Clothes", "Dress"),
                ("eyes", "high-poly.mhclo", "Eyes", "Eyes"),
                ("hair", spec["hair"], "Hair", "Hair"))
    pieces, _ = H.build_human()
    skin, eyes, hair, dress = (next(o for o in pieces if o.name.startswith(n)) for n in ("Skin", "Eyes", "Hair", "Dress"))
    F.recolour(pieces, "scare", spec["dress"])
    points = np.array([v.co[:] for v in eyes.data.vertices])
    centres = [Vector(points[side].mean(axis=0)) for side in (points[:, 0] > 0, points[:, 0] < 0)]
    middle = (centres[0] + centres[1]) / 2.0
    top = max(v.co.z for v in skin.data.vertices)
    print("EYES", centres, "top", top)
    bpy.data.objects.remove(eyes)
    lens = middle + Vector((0.0, -0.46, 0.012))
    # Finer, so the pulled lids are round.
    bpy.context.view_layer.objects.active = skin
    fine = skin.modifiers.new("fine", "SUBSURF")
    fine.levels = fine.render_levels = 2
    bpy.ops.object.modifier_apply(modifier="fine")
    strands(middle, top)
    for centre in centres:
        # Set a little back, so the bigger ball does not stand out of her head.
        centre.y += 0.003
        widen(skin, centre)
        eye(centre, lens)
    for material in {m for m in skin.data.materials if m}:
        blacken(material)
    for obj, dark in ((hair, 0.030), (dress, 0.004)):
        for material in obj.data.materials:
            tree = material.node_tree
            bsdf = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
            rgb = tree.nodes.new("ShaderNodeRGB")
            rgb.outputs[0].default_value = (dark, dark * 0.9, dark * 0.8, 1.0)
            tree.links.new(multiply(tree, bsdf.inputs["Base Color"].links[0].from_socket, rgb.outputs[0]), bsdf.inputs["Base Color"])

    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    scene.view_settings.view_transform = "Standard"
    scene.world = bpy.data.worlds.new("dark")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.0, 0.0, 0.0, 1.0)
    # The lantern under her chin, and a cold edge down one side.
    for energy, colour, size, where in ((7.0, (1.0, 0.86, 0.70), 0.03, (-0.14, -0.30, -0.26)), (3.0, (0.80, 0.88, 1.0), 0.06, (0.20, -0.42, 0.16)),
                                        (16.0, (0.72, 0.82, 1.0), 0.04, (0.34, 0.10, 0.06)), (9.0, (0.72, 0.82, 1.0), 0.04, (-0.34, 0.08, 0.10))):
        light = bpy.data.objects.new("light", bpy.data.lights.new("light", "POINT"))
        light.data.energy, light.data.color, light.data.shadow_soft_size = energy, colour, size
        light.location = middle + Vector(where)
        scene.collection.objects.link(light)
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.lens, camera.data.clip_start = 56.0, 0.01
    camera.location = lens
    camera.rotation_euler = (middle + Vector((0.0, 0.0, -0.022)) - lens).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(camera)
    scene.camera = camera
    raw = os.path.join(K.ROOT, "Saved", "FiguresPreview", "scare_raw.png")
    scene.render.filepath = raw
    bpy.ops.render.render(write_still=True)

    # Dark at the edges, coarse grain, a hair of colour fringe.
    rgba, w, h = F.pixels_of(raw)
    y, x = np.mgrid[0:h, 0:w]
    far = np.hypot((x - w / 2) / (w * 0.42), (y - h / 2) / (h * 0.62))
    edge = np.clip(1.25 - far, 0.0, 1.0)[:, :, None] ** 0.8
    rgb = np.stack([np.roll(rgba[:, :, 0], 3, 1), rgba[:, :, 1], np.roll(rgba[:, :, 2], -3, 1)], axis=2)
    grain = np.random.default_rng(3).normal(0.0, 0.022, (h, w, 1))
    rgba[:, :, :3] = np.clip(rgb * edge + grain * edge, 0.0, 1.0)
    rgba[:, :, 3] = 1.0
    H.write_png(OUT, rgba, w, h)
    print("WROTE", OUT)


main()
