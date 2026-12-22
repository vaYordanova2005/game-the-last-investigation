"""
Eleanor as she is in the darkroom, right behind him: the woman of make_figures.py, drowned. The head
over on one shoulder, the mouth hanging open, the eyes white and staring, the skin gone grey.
USER-CHOSEN (12-22), without the wet hair over the face: the mouth has to be seen in half a second.
MakeHuman's own expression shapes, teeth and skins, all CC0. Leave "mouth-open" at 1: past it the
face tears.

    blender --background --factory-startup --python Tools/make_scare_woman.py

Model figure_woman_scare, slots Skin, Dress, Shoes, Eyes, Teeth, Hair (cutout), Skirt. Previews in
Saved/FiguresPreview/.
"""
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blender_kit as K  # noqa: E402
import make_figures as F  # noqa: E402
import make_hanged_man as H  # noqa: E402

NAME = "figure_woman_scare"
TALL = 1.63
SHAPES = (("mouth-open", 1.0), ("eye-left-opened-up", 1.5), ("eye-right-opened-up", 1.5),
          ("eyebrows-left-inner-up", 1.0), ("eyebrows-right-inner-up", 1.0))


def with_expression(targets):
    """MPFB's own macro step, and the expression on top of it, before the clothes and teeth are fitted."""
    macro = targets.reapply_macro_details

    def apply(body, *args, **kwargs):
        out = macro(body, *args, **kwargs)
        root = os.path.join(os.path.dirname(sys.modules[targets.__module__].__file__), "..", "data", "targets", "expression", "units", "caucasian")
        for name, weight in SHAPES:
            key = targets.load_target(body, os.path.join(root, name + ".target.gz"), weight=1.0, name=name)
            key = key or body.data.shape_keys.key_blocks[name]
            key.slider_max = 3.0
            key.value = weight
        return out
    targets.reapply_macro_details = staticmethod(apply)


def bsdf_of(material):
    return next(n for n in material.node_tree.nodes if n.type == "BSDF_PRINCIPLED")


def drown(material, eyes, mouth):
    """The live skin gone to a mottled grey, black sockets, a black run down from the mouth."""
    tree = material.node_tree
    bsdf = bsdf_of(material)
    source = bsdf.inputs["Base Color"].links[0].from_socket
    grey = tree.nodes.new("ShaderNodeHueSaturation")
    grey.inputs["Saturation"].default_value, grey.inputs["Value"].default_value = 0.22, 0.9
    tree.links.new(source, grey.inputs["Color"])
    out = S.multiply(tree, grey.outputs[0], S.ramp(tree, S.noise(tree, 22.0, 10.0, 1.5), ((0.35, (0.35, 0.38, 0.42)), (0.65, (1.0, 1.0, 1.0)))))
    coords = tree.nodes.new("ShaderNodeTexCoord")
    for centre, reach in [(e, 0.036) for e in eyes] + [(mouth, 0.026), (mouth + Vector((0.0, 0.042, 0.0)), 0.046)]:
        far = tree.nodes.new("ShaderNodeVectorMath")
        far.operation = "DISTANCE"
        far.inputs[1].default_value = centre
        tree.links.new(coords.outputs["Object"], far.inputs[0])
        unit = tree.nodes.new("ShaderNodeMath")
        unit.operation = "DIVIDE"
        unit.inputs[1].default_value = reach
        tree.links.new(far.outputs["Value"], unit.inputs[0])
        out = S.multiply(tree, out, S.ramp(tree, unit.outputs[0], ((0.45, (0.02, 0.015, 0.015)), (1.0, (1.0, 1.0, 1.0)))))
    tree.links.new(out, bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.38


class S:
    """make_scare_face.py's node helpers (it renders on import, so they are read out of it)."""


def borrow():
    text = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_scare_face.py"), encoding="utf-8").read()
    scope = {"__file__": os.path.abspath(__file__), "__name__": "borrowed"}
    exec(compile(text.replace("\nmain()\n", "\n"), "make_scare_face.py", "exec"), scope)
    for name in ("ramp", "noise", "multiply"):
        setattr(S, name, staticmethod(scope[name]))


def bake_colour(obj, folder):
    """The skin as drown() has it, out of its nodes into one map on its own UVs."""
    material = obj.data.materials[0]
    tree, bsdf = material.node_tree, bsdf_of(material)
    source = bsdf.inputs["Base Color"].links[0].from_socket
    output = next(n for n in tree.nodes if n.type == "OUTPUT_MATERIAL")
    glow = tree.nodes.new("ShaderNodeEmission")
    tree.links.new(source, glow.inputs["Color"])
    tree.links.new(glow.outputs[0], output.inputs["Surface"])
    image = bpy.data.images.new("skin", 2048, 2048, alpha=False)
    node = tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    tree.nodes.active = node
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 1
    scene.render.bake.margin = 8
    for other in scene.objects:
        other.select_set(other == obj)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.bake(type="EMIT")
    path = os.path.join(folder, "scare_woman_skin.png")
    image.filepath_raw, image.file_format = path, "PNG"
    image.save()
    node.image = bpy.data.images.load(path, check_existing=False)
    tree.links.new(node.outputs["Color"], bsdf.inputs["Base Color"])
    tree.links.new(bsdf.outputs[0], output.inputs["Surface"])


def cloud(obj, folder):
    """The eyes clouded over: no iris to speak of."""
    for node in obj.data.materials[0].node_tree.nodes:
        if node.type == "TEX_IMAGE" and node.image and any(l.to_node.type == "BSDF_PRINCIPLED" for l in node.outputs["Color"].links):
            rgba, w, h = F.pixels_of(bpy.path.abspath(node.image.filepath))
            rgba[:, :, :3] = rgba[:, :, :3] * 0.35 + np.array([0.89, 0.89, 0.88]) * 0.65
            path = os.path.join(folder, "scare_woman_eyes.png")
            H.write_png(path, rgba, w, h)
            node.image = bpy.data.images.load(path, check_existing=False)


def tuck(teeth, skin, mouth):
    """The lower gums stand out through the open jaw's chin: put back behind the skin. In the mouth
    itself the skin in front is the throat, far behind them, and they are left."""
    tree = BVHTree.FromObject(skin, bpy.context.evaluated_depsgraph_get())
    for v in teeth.data.vertices:
        hit = tree.ray_cast(Vector((v.co.x, -2.0, v.co.z)), Vector((0.0, 1.0, 0.0)))[0]
        if hit is not None and -0.004 < hit.y - v.co.y < 0.024:
            v.co.y = hit.y + 0.004
    # What still hangs under the chin, with only the neck behind it, goes.
    bm = bmesh.new()
    bm.from_mesh(teeth.data)
    low = []
    for v in bm.verts:
        hit = tree.ray_cast(Vector((v.co.x, -2.0, v.co.z)), Vector((0.0, 1.0, 0.0)))[0]
        if v.co.z < mouth.z - 0.030 and (hit is None or hit.y > v.co.y):
            low.append(v)
    print("SCARE gums taken off:", len(low), "of", len(bm.verts))
    bmesh.ops.delete(bm, geom=low, context="VERTS")
    bm.to_mesh(teeth.data)
    bm.free()


def main():
    borrow()
    spec = F.FIGURES["figure_woman"]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    H.MACROS, H.SKIN = spec["macros"], "middleage_caucasian_female.mhmat"
    # The head over on one shoulder and pushed at him.
    H.POSE = F.STAND + (("neck_01", (0.10, -0.42, 1.0)), ("head", (0.42, -0.12, 1.0)))
    H.ASSETS = (("clothes", "female_elegantsuit01.mhclo", "Clothes", "Dress"), ("clothes", spec["shoes"], "Clothes", "Shoes"),
                ("eyes", "high-poly.mhclo", "Eyes", "Eyes"), ("teeth", "teeth_base.mhclo", "Teeth", "Teeth"),
                ("hair", "long01.mhclo", "Hair", "Hair"))
    with_expression(H.mpfb()[3])
    pieces, landmarks = H.build_human()
    # On the floor, and as tall as she is elsewhere but for the head laid over.
    floor = min(v.co.z for o in pieces for v in o.data.vertices)
    skin, eyes, teeth = (next(o for o in pieces if o.name.startswith(n)) for n in ("Skin", "Eyes", "Teeth"))
    scale = TALL / (max(v.co.z for v in skin.data.vertices) - floor)
    for obj in pieces:
        obj.data.transform(Matrix.Scale(scale, 4) @ Matrix.Translation(Vector((0.0, 0.0, -floor))))
    points = np.array([v.co[:] for v in eyes.data.vertices])
    centres = [Vector(points[side].mean(axis=0)) for side in (points[:, 0] > points[:, 0].mean(), points[:, 0] <= points[:, 0].mean())]
    mouth = Vector(np.array([v.co[:] for v in teeth.data.vertices]).mean(axis=0)) + Vector((0.0, -0.03, 0.0))
    middle = (centres[0] + centres[1]) / 2.0
    tuck(teeth, skin, mouth)

    work = os.path.join(K.ROOT, "Saved", "FiguresWork")
    os.makedirs(work, exist_ok=True)
    F.recolour(pieces, NAME, spec["dress"])
    drown(skin.data.materials[0], centres, mouth)
    bake_colour(skin, work)
    cloud(eyes, work)
    collar = ((landmarks["neck_low"].z - floor) * scale) + 0.012 * TALL
    pieces.append(F.skirt([o for o in pieces if o.name.startswith(("Skin", "Dress"))], TALL, spec, 0.118 * TALL))
    F.cover(skin, collar, (spec["hem"] + 0.03) * TALL, TALL)
    # The chin hangs lower than the collar: it is still a chin.
    for poly in skin.data.polygons:
        if poly.center.z > collar - 0.06 and poly.center.y < mouth.y + 0.075:
            poly.material_index = 0
    folder = os.path.join(K.MODEL_DIR, NAME)
    os.makedirs(folder, exist_ok=True)
    H.export_textures(pieces, folder, NAME)
    figure = H.join(pieces, NAME)
    K.export(figure)
    open(os.path.join(folder, "GENERATED"), "w").close()
    # HorrorDirectorActor.cpp has the eyes' place (HorrorScareEye).
    print("SCARE eyes at x {:.1f} y {:.1f} z {:.1f} cm, slots {}".format(middle.x * 100, -middle.y * 100, middle.z * 100, [m.name for m in figure.data.materials]))
    F.render(figure, NAME, TALL)


main()
