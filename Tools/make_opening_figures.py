"""
The woman and the girl as the car finds them on the road in the opening scene: half way across, their
faces turned into its lights. She has the blue umbrella of the photograph (umbrellas_rain) and of the
news report up in one hand and the other arm thrown out in front of the girl, who has her violin's case.

    blender --background --factory-startup --python Tools/make_opening_figures.py [-- preview]

The bodies are Tools/make_figures.py's Eleanor and Lily, in the same dresses, in another pose and with
fright on their faces. Nothing here goes to the game: Saved/OpeningFilm/figures.blend holds two
objects, opening_woman and opening_girl, for Tools/make_opening_film.py. Metres, feet on z = 0, front -Y.
"""
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blender_kit as K  # noqa: E402
import make_figures as F  # noqa: E402
import make_hanged_man as H  # noqa: E402
import make_scare_woman as Scare  # noqa: E402

OUT = os.path.join(K.ROOT, "Saved", "OpeningFilm")
# The mouth stays all but shut: opened, its inside came out through the cheeks, and it was a mask.
FRIGHT = (("mouth-open", 0.10), ("eye-left-opened-up", 0.9), ("eye-right-opened-up", 0.9),
          ("eyebrows-left-inner-up", 0.55), ("eyebrows-right-inner-up", 0.55))
# Wet cloth is darker cloth.
WET = 0.30
# How far the bodies are turned out of the car's way, across the road, and the heads back to it.
ACROSS = 38.0

POSES = {
    "figure_woman": (
        ("spine_03", (0.03, 0.05, 1.0)),
        ("upperarm_r", (-0.66, -0.36, -0.66)), ("lowerarm_r", (-0.12, -0.60, 0.79)), ("hand_r", (0.20, -0.45, 0.85)),
        ("upperarm_l", (0.80, -0.42, -0.42)), ("lowerarm_l", (0.72, -0.66, -0.22)), ("hand_l", (0.75, -0.60, 0.10)),
        ("thigh_l", (0.04, -0.34, -1.0)), ("thigh_r", (-0.03, 0.22, -1.0)), ("calf_l", (0.0, 0.05, -1.0)), ("calf_r", (0.0, 0.42, -1.0)),
        ("neck_01", (0.0, -0.10, 1.0)), ("head", (0.0, 0.0, 1.0))),
    "figure_girl": (
        ("spine_03", (-0.03, 0.08, 1.0)),
        ("upperarm_l", (0.24, 0.05, -1.0)), ("lowerarm_l", (0.12, -0.18, -1.0)), ("hand_l", (0.05, -0.12, -1.0)),
        ("upperarm_r", (-0.35, -0.70, -0.50)), ("lowerarm_r", (0.22, -0.70, 0.50)), ("hand_r", (0.16, -0.25, 0.95)),
        ("thigh_l", (0.03, 0.26, -1.0)), ("thigh_r", (-0.03, -0.32, -1.0)), ("calf_l", (0.0, 0.50, -1.0)), ("calf_r", (0.0, 0.04, -1.0)),
        ("neck_01", (0.0, -0.14, 1.0)), ("head", (0.0, -0.02, 1.0))),
}
# The hands closed on something: the umbrella, the case.
CLOSED = {"figure_woman": "r", "figure_girl": "l"}


def material(name, colour, rough, metal=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*colour, 1)
    b.inputs["Roughness"].default_value, b.inputs["Metallic"].default_value = rough, metal
    return m


def mesh_object(name, bm, mat):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    mesh.shade_smooth()
    mesh.materials.append(mat)
    o = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


def umbrella(hand, way):
    """Eight ribs, the cloth drawn tight between them and scalloped at the hem; way: up its shaft."""
    way = Vector(way).normalized()
    x = way.orthogonal().normalized()
    frame = Matrix((x, way.cross(x), way)).transposed().to_4x4()
    frame.translation = hand
    top, radius, drop, per = 0.74, 0.56, 0.27, 10
    cloth = material("UmbrellaCloth", (0.012, 0.028, 0.085), 0.42)
    steel = material("UmbrellaSteel", (0.05, 0.05, 0.055), 0.3, 1.0)
    bm = bmesh.new()
    rows = []
    for r in range(13):
        v = r / 12
        row = []
        for s in range(8 * per):
            a = 2 * math.pi * s / (8 * per)
            between = math.sin(math.pi * (s % per) / per)       # 0 on a rib, 1 half way to the next
            reach = radius * math.sin(v * 1.28) / math.sin(1.28) * (1 - 0.115 * between * v)
            z = top - drop * v ** 2.1 - 0.022 * between * math.sin(math.pi * min(1, v * 1.1))
            row.append(bm.verts.new((reach * math.cos(a), reach * math.sin(a), z)) if r else None)
        rows.append(row)
    peak = bm.verts.new((0, 0, top))
    n = 8 * per
    for s in range(n):
        bm.faces.new((peak, rows[1][s], rows[1][(s + 1) % n]))
        for r in range(1, 12):
            bm.faces.new((rows[r][s], rows[r + 1][s], rows[r + 1][(s + 1) % n], rows[r][(s + 1) % n]))
    canopy = mesh_object("canopy", bm, cloth)
    part = K.Part("x", smooth=True)
    K.tube(part, [(0, 0, -0.10), (0, 0, top + 0.06)], 0.0045, 8)
    for s in range(8):
        a = 2 * math.pi * s / 8
        line = []
        for r in range(1, 13):
            v = r / 12
            reach = radius * math.sin(v * 1.28) / math.sin(1.28)
            line.append((reach * math.cos(a), reach * math.sin(a), top - drop * v ** 2.1 - 0.004))
        K.tube(part, line, 0.0018, 6)
        half = line[6]
        K.tube(part, [(0, 0, top - 0.24), half], 0.0016, 6)
    ribs = mesh_object("ribs", part.bm, steel)
    part = K.Part("x", smooth=True)
    hook = [(0, 0, 0.05), (0, 0, -0.10)] + [(0.035 - 0.035 * math.cos(t), 0, -0.10 - 0.035 * math.sin(t)) for t in (0.5, 1.0, 1.6, 2.2, 2.8, 3.3)]
    K.tube(part, hook, 0.0095, 12)
    handle = mesh_object("handle", part.bm, material("UmbrellaHandle", (0.055, 0.022, 0.010), 0.35))
    for o in (canopy, ribs, handle):
        o.data.transform(frame)
    return [canopy, ribs, handle]


def violin_case(hand):
    """Shut, hanging from the hand by its handle: a long box, its corners rounded, narrower at the neck."""
    outline = [(-0.40, 0.055), (-0.385, 0.085), (-0.34, 0.105), (-0.05, 0.118), (0.02, 0.115), (0.12, 0.085), (0.34, 0.062), (0.385, 0.050), (0.40, 0.025)]
    ring = outline + [(x, -y) for x, y in outline[::-1]]
    bm = bmesh.new()
    rows = []
    for f, z in ((0.90, -0.060), (0.985, -0.050), (1.0, -0.030), (1.0, 0.030), (0.985, 0.050), (0.90, 0.060)):
        rows.append([bm.verts.new((x * f, z, y * f)) for x, y in ring])
    for a, b in zip(rows, rows[1:]):
        for i in range(len(ring)):
            bm.faces.new((a[i], a[(i + 1) % len(ring)], b[(i + 1) % len(ring)], b[i]))
    bm.faces.new(rows[0][::-1])
    bm.faces.new(rows[-1])
    box = mesh_object("case", bm, material("CaseCloth", (0.020, 0.012, 0.010), 0.55))
    part = K.Part("x", smooth=True)
    K.tube(part, [(-0.07, 0, 0.115), (-0.06, 0, 0.145), (0.0, 0, 0.152), (0.06, 0, 0.145), (0.07, 0, 0.115)], 0.008, 10)
    grip = mesh_object("case_grip", part.bm, material("CaseGrip", (0.03, 0.014, 0.008), 0.4))
    # Along the way she is walking, its neck forward, and tipped a little.
    frame = Matrix.Translation(Vector(hand) - Vector((0, 0, 0.150))) @ Matrix.Rotation(math.radians(-90), 4, "Z") @ Matrix.Rotation(math.radians(9), 4, "Y")
    for o in (box, grip):
        o.data.transform(frame)
    return [box, grip]


def build(name, spec):
    """make_figures.build without the export, with hands that hold and a head that turns."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    H.MACROS, H.SKIN, H.POSE = spec["macros"], spec["skin"], POSES[name]
    H.ASSETS = (("clothes", "female_elegantsuit01.mhclo", "Clothes", "Dress"), ("clothes", spec["shoes"], "Clothes", "Shoes"),
                ("eyes", "high-poly.mhclo", "Eyes", "Eyes"), ("eyebrows", "eyebrow001.mhclo", "Eyebrows", "Brows"),
                ("hair", spec["hair"], "Hair", "Hair"))
    aim, marks = H.aim, {}

    def aim_and_note(rig, bone, direction):
        aim(rig, bone, direction)
        if bone != "head":
            return
        head = rig.pose.bones["head"]
        head.matrix = Matrix.Translation(head.head) @ Matrix.Rotation(math.radians(-ACROSS * 0.8), 4, "Z") @ Matrix.Translation(-head.head) @ head.matrix
        side = CLOSED[name]
        for finger, angles in (("index", (50, 70, 40)), ("middle", (55, 75, 40)), ("ring", (58, 75, 40)), ("pinky", (60, 75, 40))):
            for joint, a in enumerate(angles):
                b = rig.pose.bones["{}_0{}_{}".format(finger, joint + 1, side)]
                b.rotation_mode = "XYZ"
                b.rotation_euler = (math.radians(a), 0, 0)
        bpy.context.view_layer.update()
        for s in "lr":
            marks["wrist_" + s] = rig.matrix_world @ rig.pose.bones["hand_" + s].head
            marks["knuckle_" + s] = rig.matrix_world @ rig.pose.bones["middle_01_" + s].head
            marks["finger_" + s] = rig.matrix_world @ rig.pose.bones["middle_02_" + s].tail
    H.aim = aim_and_note
    macro = H.mpfb()[3].reapply_macro_details
    Scare.SHAPES = FRIGHT
    Scare.with_expression(H.mpfb()[3])
    try:
        pieces, landmarks = H.build_human()
    finally:
        H.aim = aim
        H.mpfb()[3].reapply_macro_details = staticmethod(macro)
    body = next(o for o in pieces if o.name.startswith("Skin"))
    floor = min(v.co.z for o in pieces for v in o.data.vertices)
    scale = spec["tall"] / (max(v.co.z for v in body.data.vertices) - floor)
    put = Matrix.Scale(scale, 4) @ Matrix.Translation(Vector((0, 0, -floor)))
    for o in pieces:
        o.data.transform(put)
    marks = {k: put @ v for k, v in marks.items()}
    height = spec["tall"]
    collar = (landmarks["neck_low"].z - floor) * scale + 0.012 * height
    dress = next(o for o in pieces if o.name.startswith("Dress"))
    skirt = F.skirt([body, dress], height, spec, 0.118 * height)
    pieces.append(skirt)
    # The wind has the skirt, more of it the lower down.
    top = 0.635 * height
    for v in skirt.data.vertices:
        t = max(0.0, (top - v.co.z) / top)
        v.co.x += 0.10 * t ** 1.6 + 0.018 * t * math.sin(9 * v.co.z + 4 * v.co.y)
        v.co.y += 0.05 * t ** 1.6
    # The body under the dress is made of the dress, but a hand is a hand wherever it is held.
    kept = {}
    F.cover(body, collar, (spec["hem"] + 0.03) * height, height)
    cloth = len(body.data.materials) - 1
    for poly in body.data.polygons:
        for s in "lr":
            a, b = marks["wrist_" + s], marks["finger_" + s]
            t = max(0.0, min(1.0, (poly.center - a).dot(b - a) / (b - a).length_squared))
            if (poly.center - (a + (b - a) * t)).length < 0.075 * height / 1.68:
                poly.material_index = 0
                kept[s] = kept.get(s, 0) + 1
    F.recolour(pieces, "opening_" + name, [c * WET for c in spec["dress"]])
    green = bpy.data.materials["Skirt"]
    green.use_nodes = True
    b = next(n for n in green.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*(c * WET for c in spec["dress"]), 1)
    # Wet through.
    for m in {m for o in pieces for m in o.data.materials if m}:
        node = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if node:
            cloth_like = m.name.startswith(("Skirt", "Dress"))
            node.inputs["Roughness"].default_value = 0.62 if cloth_like else 0.42
            node.inputs["Specular IOR Level"].default_value = 0.25 if cloth_like else 0.4
    for poly in body.data.polygons:
        poly.use_smooth = True
    side = CLOSED[name]
    hold = (marks["knuckle_" + side] + marks["finger_" + side]) * 0.5
    pieces += umbrella(hold, (0.16, 0.26, 1.0)) if name == "figure_woman" else violin_case(hold)
    print("OPENING {}: hold {}, hand faces {}".format(name, tuple(round(c, 2) for c in hold), kept), cloth)
    figure = H.join(pieces, name.replace("figure", "opening"))
    path = os.path.join(OUT, name + ".blend")
    bpy.ops.file.pack_all()
    bpy.data.libraries.write(path, {figure}, fake_user=True)
    return path


def together(paths):
    """Both of them in one file, where they stand to each other, turned across the road."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for path, at, turn in ((paths[0], (0.0, 0.0), ACROSS), (paths[1], (0.62, -0.24), ACROSS + 6)):
        with bpy.data.libraries.load(path, link=False) as (src, into):
            into.objects = src.objects
        for o in into.objects:
            bpy.context.scene.collection.objects.link(o)
            o.matrix_world = Matrix.Translation((at[0], at[1], 0)) @ Matrix.Rotation(math.radians(turn), 4, "Z")
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "figures.blend"))


def preview():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(OUT, "figures.blend"))
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.eevee.taa_render_samples = 16
    scene.render.resolution_x, scene.render.resolution_y = 900, 900
    world = bpy.data.worlds.new("w")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.06, 0.08, 1)
    scene.world = world
    for x in (-0.6, 0.6):
        l = bpy.data.objects.new("l", bpy.data.lights.new("l", "POINT"))
        l.data.energy, l.location = 260, (x, -5, 0.7)
        scene.collection.objects.link(l)
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    for name, at, look, lens in (("both", (0.3, -5.2, 1.35), (0.3, 0, 1.0), 62), ("faces", (0.3, -3.0, 1.45), (0.33, 0, 1.45), 85)):
        cam.location, cam.data.lens = at, lens
        cam.rotation_euler = (Vector(look) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(K.ROOT, "Saved", "OpeningPreview", "figures_{}.png".format(name))
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    random.seed(1)
    os.makedirs(OUT, exist_ok=True)
    if "preview" not in sys.argv:
        together([build(n, F.FIGURES[n]) for n in ("figure_woman", "figure_girl")])
    preview()
