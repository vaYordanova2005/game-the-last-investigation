"""
Builds the man the finale follows (AFinaleSceneActor) in Blender, headless: the hanged man's body and
clothes (Tools/make_hanged_man.py, MakeHuman through MPFB, CC0), whole, standing in the rig's rest pose,
with his skeleton and skin weights. He is posed in the game, bone by bone, off the scene's clock.

    blender --background --factory-startup --python Tools/make_finale_man.py

Then build_art.py -ArtStage=man. The colours are the hanged man's without the darkening towards the
collar. Exported in centimetres, front -Y in Blender. Preview: Saved/FinaleManPreview/.
"""

import os
import sys

import bpy
from mathutils import Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blender_kit as K  # noqa: E402
import make_hanged_man as H  # noqa: E402

NAME = "finale_man"


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    props, assets, humans, targets = H.mpfb()
    body = humans.create_human()
    for key, value in H.MACROS:
        props.set_value(key, value, entity_reference=body)
    targets.reapply_macro_details(body)
    humans.set_character_skin(assets.find_asset_absolute_path(H.SKIN, asset_subdir="skins"), body, skin_type="GAMEENGINE")
    rig = humans.add_builtin_rig(body, "game_engine")
    slot_of = {body.name: "Skin"}
    for subdir, file_name, kind, slot in H.ASSETS:
        path = assets.find_asset_absolute_path(file_name, asset_subdir=subdir)
        piece = humans.add_mhclo_asset(path, body, asset_type=kind, material_type="GAMEENGINE")
        slot_of[piece.name] = slot
    bpy.context.view_layer.update()

    # The clothes' fitting and the masks applied, the armature not, the weights kept.
    depsgraph = bpy.context.evaluated_depsgraph_get()
    pieces = []
    for obj in [o for o in bpy.context.scene.objects if o.type == "MESH" and o.name in slot_of]:
        for modifier in obj.modifiers:
            if modifier.type == "ARMATURE":
                modifier.show_viewport = False
        bpy.context.view_layer.update()
        depsgraph = bpy.context.evaluated_depsgraph_get()
        mesh = bpy.data.meshes.new_from_object(obj.evaluated_get(depsgraph), preserve_all_data_layers=True, depsgraph=depsgraph)
        mesh.transform(obj.matrix_world)
        slot = slot_of[obj.name]
        for index, material in enumerate(mesh.materials):
            if material is not None:
                material.name = slot if index == 0 else "{}{}".format(slot, index)
        copy = bpy.data.objects.new(slot + "_whole", mesh)
        bpy.context.scene.collection.objects.link(copy)
        # The weights came with the mesh; the groups' names do too, or are given back in the same order.
        if not copy.vertex_groups:
            for group in obj.vertex_groups:
                copy.vertex_groups.new(name=group.name)
        pieces.append(copy)
    for obj in [o for o in bpy.context.scene.objects if o not in pieces and o is not rig]:
        bpy.data.objects.remove(obj, do_unlink=True)

    folder = os.path.join(K.MODEL_DIR, NAME)
    os.makedirs(folder, exist_ok=True)
    H.export_textures(pieces, folder, NAME)
    man = H.join(pieces, NAME)
    bones = {b.name for b in rig.data.bones}
    for group in [g for g in man.vertex_groups if g.name not in bones]:
        man.vertex_groups.remove(group)

    # Soles on the ground, everything in centimetres, so that no bone carries a scale.
    sole = min(v.co.z for v in man.data.vertices)
    world = rig.matrix_world.copy()
    rig.parent = None
    rig.matrix_world = Matrix.Identity(4)
    to_cm = Matrix.Scale(100.0, 4) @ Matrix.Translation((0.0, 0.0, -sole))
    rig.data.transform(to_cm @ world)
    man.data.transform(to_cm)
    man.modifiers.clear()
    man.modifiers.new("Rig", "ARMATURE").object = rig
    man.parent = rig
    rig.name = rig.data.name = "Rig"
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    for obj in scene.objects:
        obj.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(folder, NAME + ".fbx"), use_selection=True, object_types={"ARMATURE", "MESH"},
                             add_leaf_bones=False, bake_anim=False, mesh_smooth_type="FACE", use_armature_deform_only=False)
    open(os.path.join(folder, "SKELETAL"), "w").close()
    print("MAN verts", len(man.data.vertices), "dims", [round(d, 1) for d in man.dimensions], [m.name for m in man.data.materials])
    loose = sum(1 for v in man.data.vertices if not v.groups)
    print("MAN unweighted", loose)
    for b in rig.data.bones:
        print("MAN bone", b.name, "<", b.parent.name if b.parent else None, [round(c, 1) for c in b.head_local], [round(c, 1) for c in b.tail_local])


if __name__ == "__main__":
    main()
