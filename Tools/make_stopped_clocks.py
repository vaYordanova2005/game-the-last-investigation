"""Stops the downloaded clocks at half past three.

Every clock in the house keeps the same time (the user's call, 2026-12-11: 3:30, the witching
hour), and it is the study safe's code. Three of the clocks are Poly Haven models whose hands stand
where the photographer left them: the long-case clock and the alarm clock at twelve, the mantel
clock at three. This script turns the hands about their arbors and writes <model>_stopped.fbx
beside the downloaded file, which build_art.py prefers over it. The download is never touched.

Run with Blender:
    blender --background --factory-startup --python Tools/make_stopped_clocks.py
then import with
    UnrealEditor-Cmd ... -ArtStage=models "-ArtOnly=mantel_clock_01,vintage_grandfather_clock_01,alarm_clock_01"

Frames: in Blender all three faces look along -Y. Seen from in front, the viewer's right is +X, so
a hand pointing up is turned clockwise by a positive rotation about +Y: (0, 0, 1) goes to
(sin A, 0, cos A). The FBX round trip mirrors Y on the way into the game and back out of the
viewer's side, so the dial reads the same there (a hand at +X is at three).
"""

import math
import os

import bmesh
import bpy
from mathutils import Matrix, Vector

PROJECT_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
MODEL_DIR = os.path.join(PROJECT_DIR, "Art", "Source", "Models")

# Half past three, in degrees clockwise from twelve.
HOUR_ANGLE = (3.0 + 30.0 / 60.0) * 30.0
MINUTE_ANGLE = 30.0 * 6.0


def load(model_id):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=os.path.join(MODEL_DIR, model_id, model_id + "_2k.fbx"))
    # The rigs are empty armatures the meshes hang off; the game imports a static mesh, so they go,
    # with every mesh keeping where it was.
    for obj in list(bpy.data.objects):
        if obj.type == "MESH" and obj.parent is not None:
            world = obj.matrix_world.copy()
            obj.parent = None
            obj.matrix_world = world
        for mod in list(getattr(obj, "modifiers", [])):
            if mod.type == "ARMATURE":
                obj.modifiers.remove(mod)
    for obj in list(bpy.data.objects):
        if obj.type != "MESH":
            bpy.data.objects.remove(obj, do_unlink=True)


def turn_about(pivot, degrees):
    """The world matrix that turns a hand clockwise (as seen from in front) about its arbor."""
    return Matrix.Translation(pivot) @ Matrix.Rotation(math.radians(degrees), 4, "Y") @ Matrix.Translation(-pivot)


def tip_angle(points, pivot):
    """Degrees clockwise from twelve of the point farthest from the arbor."""
    far = max(points, key=lambda p: (Vector((p.x, 0.0, p.z)) - Vector((pivot.x, 0.0, pivot.z))).length)
    return math.degrees(math.atan2(far.x - pivot.x, far.z - pivot.z)) % 360.0


def set_hand(obj, pivot, target):
    """Turns a separate hand object so its tip points at the target angle."""
    points = [obj.matrix_world @ v.co for v in obj.data.vertices]
    now = tip_angle(points, pivot)
    obj.matrix_world = turn_about(pivot, target - now) @ obj.matrix_world
    print("  {}: {:.1f} -> {:.1f}".format(obj.name, now, target))


def export(model_id):
    bpy.ops.object.select_all(action="SELECT")
    path = os.path.join(MODEL_DIR, model_id, model_id + "_stopped.fbx")
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"},
                             bake_anim=False, add_leaf_bones=False, use_custom_props=False,
                             mesh_smooth_type="FACE")
    print("Wrote " + path)


def longcase():
    model_id = "vintage_grandfather_clock_01"
    load(model_id)
    hour = bpy.data.objects[model_id + "_HourHand"]
    minute = bpy.data.objects[model_id + "_MinuteHand"]
    pivot = minute.matrix_world.translation.copy()
    set_hand(hour, pivot, HOUR_ANGLE)
    set_hand(minute, pivot, MINUTE_ANGLE)
    export(model_id)


def alarm():
    model_id = "alarm_clock_01"
    load(model_id)
    hour = bpy.data.objects[model_id + "_hour_hand"]
    minute = bpy.data.objects[model_id + "_minute_hand"]
    pivot = minute.matrix_world.translation.copy()
    set_hand(hour, pivot, HOUR_ANGLE)
    set_hand(minute, pivot, MINUTE_ANGLE)
    # The second hand stays at twelve: a clock stopped on the half hour stopped on the minute.
    export(model_id)


def mantel():
    """The mantel clock is one mesh; its hands are two loose pieces whose UVs sit in the atlas's
    hands corner (u 0.1..0.42, v 0.68..0.9). The arbor is the dial's centre, under the crystal."""
    model_id = "mantel_clock_01"
    load(model_id)
    obj = bpy.data.objects[model_id]
    pivot = Vector((0.0, 0.0, bpy.data.objects[model_id + "_glass"].matrix_world.translation.z))
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    uv = bm.loops.layers.uv.active
    seen = set()
    hands = []
    for face in bm.faces:
        if face.index in seen:
            continue
        stack, part = [face], []
        seen.add(face.index)
        while stack:
            f = stack.pop()
            part.append(f)
            for edge in f.edges:
                for g in edge.link_faces:
                    if g.index not in seen:
                        seen.add(g.index)
                        stack.append(g)
        uvs = [loop[uv].uv for f in part for loop in f.loops]
        cu = sum(u.x for u in uvs) / len(uvs)
        cv = sum(u.y for u in uvs) / len(uvs)
        if 0.1 < cu < 0.42 and 0.68 < cv < 0.9:
            hands.append({v for f in part for v in f.verts})
    assert len(hands) == 2, "expected the mantel clock's two hands, found {}".format(len(hands))
    # The longer is the minute hand.
    reach = [max((Vector((v.co.x, 0.0, v.co.z)) - Vector((pivot.x, 0.0, pivot.z))).length for v in verts) for verts in hands]
    minute, hour = (hands[0], hands[1]) if reach[0] > reach[1] else (hands[1], hands[0])
    for verts, target, label in ((hour, HOUR_ANGLE, "hour"), (minute, MINUTE_ANGLE, "minute")):
        now = tip_angle([v.co for v in verts], pivot)
        turn = turn_about(pivot, target - now)
        for v in verts:
            v.co = turn @ v.co
        print("  {} hand: {:.1f} -> {:.1f}".format(label, now, target))
    bm.normal_update()
    # Turning vertices leaves custom split normals pointing the old way; the hands are flat plates
    # facing the viewer, and a turn about the axis they face along does not change their normals.
    bm.to_mesh(obj.data)
    bm.free()
    export(model_id)


if __name__ == "__main__":
    longcase()
    alarm()
    mantel()
