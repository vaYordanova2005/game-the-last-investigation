"""
Builds the woman and the girl of the horror moments in Blender, headless, and exports them as FBX
models the art pipeline imports.

    blender --background --factory-startup --python Tools/make_figures.py

They are Eleanor and Lily: blonde, the girl twelve, in the dresses of the family's own photographs
(Lily's red one from China, Eleanor's dark green one from the umbrellas in the rain). The bodies,
skins, hair and the dresses' bodices are MakeHuman's through MPFB, exactly as the hanged man's
(make_hanged_man.py, whose functions this uses; the assets are CC0). MakeHuman has no long dress, so
the skirt is generated: a closed sheet swept round the hips and legs, falling in folds.

Frame: centimetres, front local +Y, origin on the floor between the feet. Models:
    figure_woman, figure_girl
Slots: Skin, Dress, Hair (cutout), Eyes, Skirt (the dress's colour, set in C++).

Previews: Saved/FiguresPreview/.
"""

import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blender_kit as K  # noqa: E402
import make_hanged_man as H  # noqa: E402

PREVIEW_DIR = os.path.join(K.ROOT, "Saved", "FiguresPreview")

BLONDE = (0.80, 0.64, 0.40)
BROWS = (0.42, 0.31, 0.19)
# Standing dead still, the arms hanging, the head a little down.
STAND = (
    ("upperarm_l", (0.27, 0.02, -1.0)), ("upperarm_r", (-0.27, 0.02, -1.0)),
    ("lowerarm_l", (0.19, -0.10, -1.0)), ("lowerarm_r", (-0.19, -0.10, -1.0)),
    ("hand_l", (0.12, -0.06, -1.0)), ("hand_r", (-0.12, -0.06, -1.0)),
    ("thigh_l", (0.03, 0.0, -1.0)), ("thigh_r", (-0.03, 0.0, -1.0)),
    ("calf_l", (0.0, 0.03, -1.0)), ("calf_r", (0.0, 0.03, -1.0)),
)

FIGURES = {
    "figure_woman": dict(
        macros=(("gender", 0.0), ("age", 0.56), ("african", 0.0), ("asian", 0.0), ("caucasian", 1.0),
                ("muscle", 0.45), ("weight", 0.42), ("height", 0.55)),
        skin="young_caucasian_female.mhmat", hair="ponytail01.mhclo", shoes="shoes01.mhclo",
        dress=(0.030, 0.105, 0.062), hem=0.05, flare=0.085, folds=15, tall=1.68,
        pose=STAND + (("neck_01", (0.0, -0.25, 1.0)), ("head", (0.05, -0.16, 1.0)))),
    "figure_girl": dict(
        macros=(("gender", 0.0), ("age", 0.215), ("african", 0.0), ("asian", 0.0), ("caucasian", 1.0),
                ("muscle", 0.45), ("weight", 0.40), ("height", 0.55)),
        skin="young_caucasian_female.mhmat", hair="long01.mhclo", shoes="shoes01.mhclo",
        dress=(0.33, 0.030, 0.028), hem=0.22, flare=0.095, folds=13, tall=1.48,
        pose=STAND + (("neck_01", (0.0, -0.40, 1.0)), ("head", (0.0, -0.36, 1.0)))),
}


def pixels_of(path):
    image = bpy.data.images.load(path, check_existing=False)
    w, h = image.size
    return np.array(image.pixels[:], dtype=np.float32).reshape(h, w, 4), w, h


def recolour(objects, name, dress):
    """The hair to blonde by its own light and dark; the bodice to the dress's one colour, keeping
    only its folds (the shipped blouse is striped, so its light and dark is taken from its AO map)."""
    work = os.path.join(K.ROOT, "Saved", "FiguresWork")
    os.makedirs(work, exist_ok=True)
    for material in {m for o in objects for m in o.data.materials if m is not None and m.use_nodes}:
        slot = material.name.lower()
        if slot not in ("hair", "dress", "eyes", "brows"):
            continue
        for node in material.node_tree.nodes:
            if node.type != "TEX_IMAGE" or node.image is None:
                continue
            if not any(l.to_node.type == "BSDF_PRINCIPLED" for l in node.outputs["Color"].links):
                continue
            source = bpy.path.abspath(node.image.filepath)
            if slot == "eyes":
                blue = os.path.join(os.path.dirname(source), "blue_eye.png")
                node.image = bpy.data.images.load(blue, check_existing=False)
                continue
            rgba, w, h = pixels_of(source)
            if slot == "hair":
                lum = rgba[:, :, :3].mean(axis=2)
                inked = lum[rgba[:, :, 3] > 0.5]
                shade = np.clip(0.28 + 0.62 * lum / max(float(np.percentile(inked, 92)), 1e-3), 0.0, 1.15)
                colour = BLONDE
            elif slot == "brows":
                shade, colour = np.ones((h, w), np.float32), BROWS
            else:
                ao = source.replace("_diffuse", "_ao")
                shade = pixels_of(ao)[0][:, :, 0] if os.path.exists(ao) else np.ones((h, w), np.float32)
                if shade.shape != (h, w):
                    shade = np.ones((h, w), np.float32)
                shade = 0.35 + 0.65 * shade
                colour = [c ** (1.0 / 2.2) for c in dress]
            for c in range(3):
                rgba[:, :, c] = np.clip(shade * colour[c], 0.0, 1.0)
            path = os.path.join(work, "{}_{}.png".format(name, slot))
            H.write_png(path, rgba, w, h)
            node.image = bpy.data.images.load(path, check_existing=False)


def skirt(pieces, height, spec, reach):
    """The skirt, from the waist to the hem: at every height it stands off the widest the body is
    there or anywhere above, opening towards the hem, in folds that deepen as they fall. Closed (a
    sheet with a thickness), because the material is single-sided. Blender metres, front -Y."""
    waist, hem = 0.635 * height, spec["hem"] * height
    sectors, rows = 192, 60
    points = np.array([v.co[:] for o in pieces for v in o.data.vertices])
    # The arms hang beside the waist: up there only what is well inside them is the body.
    narrow = np.where(points[:, 2] > 0.56 * height, 0.72, 1.0)
    points = points[(np.abs(points[:, 0]) < reach * narrow) & (points[:, 2] < waist + 0.02)]
    centre = np.array([0.0, points[np.abs(points[:, 2] - waist) < 0.03][:, 1].mean()])
    angles = np.arctan2(points[:, 1] - centre[1], points[:, 0])
    radii = np.hypot(points[:, 0], points[:, 1] - centre[1])
    theta = np.linspace(-math.pi, math.pi, sectors, endpoint=False)
    hull = np.zeros((rows + 1, sectors))
    zs = np.linspace(waist, hem, rows + 1)
    for r, z in enumerate(zs):
        near = np.abs(points[:, 2] - z) < 0.025
        for s, t in enumerate(theta):
            d = (angles[near] - t + math.pi) % (2.0 * math.pi) - math.pi
            hit = radii[near][np.abs(d) < 0.12]
            hull[r, s] = hit.max() if hit.size else 0.0
        if r:
            # Cloth hangs from the widest thing above it.
            hull[r] = np.maximum(hull[r], hull[r - 1])
    for _ in range(14):
        hull = (np.roll(hull, 1, 1) + hull * 2.0 + np.roll(hull, -1, 1)) / 4.0
        hull[1:-1] = (hull[:-2] + hull[1:-1] * 2.0 + hull[2:]) / 4.0
    rng = np.random.default_rng(7)
    phases = rng.uniform(0, 2 * math.pi, 4)
    outer = np.zeros((rows + 1, sectors, 3))
    inner = np.zeros_like(outer)
    for r, z in enumerate(zs):
        v = r / rows
        for s, t in enumerate(theta):
            drift = 0.35 * v * math.sin(t * 2.0 + phases[0])
            fold = (math.sin(spec["folds"] * (t + drift * 0.3) + phases[1])
                    + 0.45 * math.sin((spec["folds"] - 4) * t + phases[2] + v)
                    + 0.25 * math.sin((spec["folds"] + 9) * t + phases[3]))
            depth = 0.0025 + 0.020 * v ** 0.8
            rad = hull[r, s] + 0.007 + spec["flare"] * height * 0.6 * v ** 1.35 + fold * depth
            lift = 0.008 * math.sin(3.0 * t + phases[0]) * v
            for store, off in ((outer, 0.0), (inner, -0.004)):
                store[r, s] = (math.cos(t) * (rad + off), centre[1] + math.sin(t) * (rad + off), z + lift)
    # The waistband is drawn in to the bodice.
    outer[0, :, :2] = centre + (outer[0, :, :2] - centre) * 0.965
    inner[0, :, :2] = centre + (inner[0, :, :2] - centre) * 0.93
    verts = [tuple(p) for p in outer.reshape(-1, 3)] + [tuple(p) for p in inner.reshape(-1, 3)]
    base = (rows + 1) * sectors
    faces = []
    for r in range(rows):
        for s in range(sectors):
            n = (s + 1) % sectors
            a, b, c, d = r * sectors + s, r * sectors + n, (r + 1) * sectors + n, (r + 1) * sectors + s
            faces += [(d, c, b, a), (base + a, base + b, base + c, base + d)]
    for s in range(sectors):
        n = (s + 1) % sectors
        faces.append((s, n, base + n, base + s))
        k = rows * sectors
        faces.append((k + n, k + s, base + k + s, base + k + n))
    mesh = bpy.data.meshes.new("Skirt_baked")
    mesh.from_pydata(verts, [], faces)
    uv = mesh.uv_layers.new(name="UVMap")
    for poly in mesh.polygons:
        ss = [mesh.loops[i].vertex_index % base % sectors for i in poly.loop_indices]
        wrap = max(ss) - min(ss) > sectors / 2
        for i, s in zip(poly.loop_indices, ss):
            r = mesh.loops[i].vertex_index % base // sectors
            uv.data[i].uv = ((s + (sectors if wrap and s < sectors / 2 else 0)) / sectors * 6.0, r / rows * 4.0)
        poly.use_smooth = True
    material = bpy.data.materials.new("Skirt")
    material.diffuse_color = tuple(spec["dress"]) + (1.0,)
    mesh.materials.append(material)
    obj = bpy.data.objects.new("Skirt_baked", mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def cover(body, collar, hem, height):
    """Everything of the body between the collar and the hem, but the hands, is cloth: the bodice is
    cut open at the neck and a body shows through it where the two meshes cross, so the skin under
    the dress is made of the dress."""
    # The neckline is cut through the faces, level: along their own edges it was a saw.
    bm = bmesh.new()
    bm.from_mesh(body.data)
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0.0, 0.0, collar), plane_no=(0.0, 0.0, 1.0))
    bm.to_mesh(body.data)
    bm.free()
    material = bpy.data.materials.get("Skirt")
    body.data.materials.append(material)
    index = len(body.data.materials) - 1
    for poly in body.data.polygons:
        c = poly.center
        hand = abs(c.x) > 0.10 * height and c.z < 0.52 * height
        if hem < c.z < collar and not hand:
            poly.material_index = index


def render(obj, name, height):
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x, scene.render.resolution_y = 600, 900
    world = bpy.data.worlds.new("preview")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.055, 0.07, 1.0)
    scene.world = world
    for m in obj.data.materials:
        if m.name.startswith("Skirt"):
            m.use_nodes = True
            bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
            bsdf.inputs["Base Color"].default_value = m.diffuse_color
            bsdf.inputs["Roughness"].default_value = 0.8
    for energy, where in ((70.0, (1.6, -2.4, 2.1)), (70.0, (-1.6, 2.4, 2.1))):
        light = bpy.data.objects.new("key", bpy.data.lights.new("key", "POINT"))
        light.data.energy, light.data.shadow_soft_size, light.location = energy, 0.15, where
        scene.collection.objects.link(light)
    target = bpy.data.objects.new("target", None)
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.lens = 50.0
    scene.collection.objects.link(target)
    scene.collection.objects.link(camera)
    camera.constraints.new("TRACK_TO").target = target
    scene.camera = camera
    mid, top = height * 0.5, height * 0.93
    for label, where, look in (("front", (0.5, -3.6, 1.3), mid), ("back", (-0.7, 3.6, 1.3), mid),
                               ("side", (3.6, 0.0, 1.3), mid), ("face", (0.12, -0.95, top), top)):
        camera.location, target.location = where, (0.0, 0.0, look)
        scene.render.filepath = os.path.join(PREVIEW_DIR, "{}_{}.png".format(name, label))
        bpy.ops.render.render(write_still=True)


def build(name, spec):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    H.MACROS, H.SKIN, H.POSE = spec["macros"], spec["skin"], spec["pose"]
    H.ASSETS = (("clothes", "female_elegantsuit01.mhclo", "Clothes", "Dress"),
                ("clothes", spec["shoes"], "Clothes", "Shoes"),
                ("eyes", "high-poly.mhclo", "Eyes", "Eyes"),
                ("eyebrows", "eyebrow001.mhclo", "Eyebrows", "Brows"),
                ("hair", spec["hair"], "Hair", "Hair"))
    pieces, landmarks = H.build_human()
    body = next(o for o in pieces if o.name.startswith("Skin"))
    floor = min(v.co.z for o in pieces for v in o.data.vertices)
    # Stood on the floor, at the height she is.
    scale = spec["tall"] / (max(v.co.z for v in body.data.vertices) - floor)
    for obj in pieces:
        obj.data.transform(Matrix.Scale(scale, 4) @ Matrix.Translation(Vector((0.0, 0.0, -floor))))
    height = spec["tall"]
    collar = ((landmarks["neck_low"].z - floor) * scale) + 0.012 * height
    under = [o for o in pieces if o.name.startswith(("Skin", "Dress"))]
    pieces.append(skirt(under, height, spec, 0.118 * height))
    cover(body, collar, (spec["hem"] + 0.03) * height, height)
    recolour(pieces, name, spec["dress"])
    folder = os.path.join(K.MODEL_DIR, name)
    os.makedirs(folder, exist_ok=True)
    H.export_textures(pieces, folder, name)
    figure = H.join(pieces, name)
    K.export(figure)
    open(os.path.join(folder, "GENERATED"), "w").close()
    print("FIGURE {}: {:.1f} cm tall, {} verts, slots {}".format(
        name, height * 100, len(figure.data.vertices), [m.name for m in figure.data.materials]))
    render(figure, name, height)


if __name__ == "__main__":
    # After "--": the figures to build (all of them without it).
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(FIGURES)
    for figure_name in wanted:
        build(figure_name, FIGURES[figure_name])
