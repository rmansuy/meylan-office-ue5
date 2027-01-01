"""The bodies of Lolo and of the hackers, and the animations of the mannequins of Unreal made to fit them."""
import os

import unreal

from assets.common import ASSETS, IMPORT, LIBRARY, fresh
from assets.materials import make_model_material

TARGET = "/Game/Characters/People"
MANNEQUINS = "/Game/Characters/Mannequins/"
ANIMATIONS = ("Unarmed/BS_Idle_Walk_Run", "Unarmed/Attack/MM_Attack_01", "Unarmed/Attack/MM_Attack_02", "Unarmed/Jump/MM_Fall_Loop",
              "Pistol/MF_Pistol_Idle_ADS", "Pistol/MF_Pistol_Walk_Fwd", "Rifle/MF_Rifle_Idle_ADS", "Rifle/MF_Rifle_Walk_Fwd",
              "Pistol/MF_Pistol_Jog_Fwd", "Rifle/MF_Rifle_Jog_Fwd")
# An example of Unreal has the only one who crouches: make_assets.sh turns it on.
EXAMPLES = "/MoverExamples/Characters/Mannequins/"
CROUCHING = ("Animations/Manny/MM_Unarmed_Crouch_Idle",)
FIRST = "regular"  # the others share its skeleton


def import_people():
    """Import/people/<name>: model.fbx, and for each of its materials the pictures <material>_color, _normal and _rough."""
    make_model_material("M_Person", people=True)
    if unreal.EditorAssetLibrary.does_directory_exist(TARGET):
        unreal.EditorAssetLibrary.delete_directory(TARGET)
    source = os.path.join(IMPORT, "people")
    names = [name for name in sorted(os.listdir(source)) if os.path.isdir(os.path.join(source, name))]
    names.sort(key=lambda name: name != FIRST)
    skeleton = None
    for name in names:
        mesh = import_body(os.path.join(source, name), name, skeleton)
        skeleton = skeleton or mesh.skeleton
        dress(mesh, os.path.join(source, name), name)
        unreal.log_warning("MADE person %s: %s, materials %s" % (name, mesh.get_bounds().box_extent.to_tuple(), [str(slot.material_slot_name) for slot in mesh.materials]))
    fit_all_animations()


def fit_all_animations():
    fit_animations(MANNEQUINS, ["Anims/" + name for name in ANIMATIONS])
    fit_animations(EXAMPLES, CROUCHING)


def import_body(folder, name, skeleton):
    pipeline = unreal.InterchangeGenericAssetsPipeline()
    pipeline.material_pipeline.set_editor_property("import_materials", False)
    pipeline.material_pipeline.texture_pipeline.set_editor_property("import_textures", False)
    pipeline.animation_pipeline.set_editor_property("import_animations", False)
    # The file also has simpler bodies, for far away: only the best one is kept.
    pipeline.mesh_pipeline.set_editor_property("combine_skeletal_meshes_behavior", unreal.InterchangeCombineSkeletalMeshesBehavior.DO_NOT_COMBINE)
    pipeline.common_meshes_properties.set_editor_property("import_lods", False)
    if skeleton:
        pipeline.common_skeletal_meshes_and_animations_properties.set_editor_property("skeleton", skeleton)
    choice = unreal.InterchangePipelineStackOverride()
    choice.add_pipeline(pipeline)
    task = unreal.AssetImportTask()
    task.filename, task.destination_path = os.path.join(folder, "model.fbx"), TARGET + "/" + name
    task.automated = task.replace_existing = True
    task.options = choice
    ASSETS.import_asset_tasks([task])
    library = unreal.EditorAssetLibrary
    made = {type(asset): asset for asset in map(unreal.load_asset, library.list_assets(TARGET + "/" + name))}
    for kind, prefix in ((unreal.SkeletalMesh, "SKM_"), (unreal.PhysicsAsset, "PA_"), (unreal.Skeleton, "SK_")):
        if kind in made:
            library.rename_asset(made[kind].get_path_name().split(".")[0], TARGET + "/" + prefix + name)
    return made[unreal.SkeletalMesh]


def dress(mesh, folder, name):
    pictures = {}
    for file in sorted(os.listdir(folder)):
        base, kind = os.path.splitext(file)
        if kind != ".jpg":
            continue
        task = unreal.AssetImportTask()
        task.filename, task.destination_path, task.destination_name = os.path.join(folder, file), TARGET + "/" + name, "T_" + base
        task.automated = task.replace_existing = True
        ASSETS.import_asset_tasks([task])
        texture = unreal.load_asset(TARGET + "/" + name + "/T_" + base)
        slot, what = base.rsplit("_", 1)
        if what != "color":
            texture.set_editor_property("srgb", False)
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if what == "normal"
                                        else unreal.TextureCompressionSettings.TC_DEFAULT)
        unreal.EditorAssetLibrary.save_loaded_asset(texture)
        pictures.setdefault(slot, {})[what] = texture

    materials = mesh.materials
    for index, material in enumerate(materials):
        slot = str(material.material_slot_name)
        if slot not in pictures:  # hair and weapons that are not used: the game hides them
            continue
        made = fresh("%s/%s/MI_%s" % (TARGET, name, slot), unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        made.set_editor_property("parent", unreal.load_asset("/Game/Materials/M_Person"))
        for parameter in ("Color", "Normal", "Rough"):
            LIBRARY.set_material_instance_texture_parameter_value(made, parameter, pictures[slot][parameter.lower()])
        LIBRARY.update_material_instance(made)
        unreal.EditorAssetLibrary.save_loaded_asset(made)
        material.material_interface = made
        materials[index] = material
    mesh.set_editor_property("materials", materials)
    unreal.EditorAssetLibrary.save_directory(TARGET)


def rig_of(mesh, chains=None):
    """Which bones make the spine, an arm, a leg... Unreal knows it by itself for its own mannequins."""
    rig = unreal.new_object(unreal.IKRigDefinition)
    control = unreal.IKRigController.get_controller(rig)
    control.set_skeletal_mesh(mesh)
    if not chains:
        control.apply_auto_generated_retarget_definition()
        return rig
    control.set_retarget_root("Bip01-Pelvis")
    control.set_root_motion_bone("Bip01")
    for name, (start, end) in chains.items():
        if str(control.add_retarget_chain(name, "Bip01-" + start, "Bip01-" + end, "")) != name:
            raise RuntimeError("cannot add the chain " + name)
    return rig


def bones_of_people():
    # The legs hang from the first bone of the spine, and the arms from the neck: these two stay still.
    chains = {"Spine": ("Spine1", "Spine2"), "Head": ("Head", "Head")}
    for side in ("Left", "Right"):
        for name, (start, end) in {"Leg": ("Thigh", "Foot"), "Foot": ("Toe0", "Toe0"), "Clavicle": ("Clavicle", "Clavicle"), "Arm": ("UpperArm", "Hand")}.items():
            chains[side + name] = (side[0] + "-" + start, side[0] + "-" + end)
        for number, finger in enumerate(("Thumb", "Index", "Middle", "Ring", "Pinky")):
            chains[side + finger] = ("%s-Finger%d" % (side[0], number), "%s-Finger%d2" % (side[0], number))
    return chains


def fit_animations(folder, animations):
    """Needs the plugin IKRig, that make_assets.sh turns on. Its rigs stay in memory: the game has no use for them."""
    source, target = unreal.RetargetSourceOrTarget.SOURCE, unreal.RetargetSourceOrTarget.TARGET
    body, mannequin = unreal.load_asset(TARGET + "/SKM_" + FIRST), unreal.load_asset(folder + "Meshes/SKM_Manny_Simple")
    retargeter = unreal.new_object(unreal.IKRetargeter)
    control = unreal.IKRetargeterController.get_controller(retargeter)
    for side, rig, mesh in ((source, rig_of(mannequin), mannequin), (target, rig_of(body, bones_of_people()), body)):
        control.set_ik_rig(side, rig)
        control.set_preview_mesh(side, mesh)
    control.add_default_ops()
    for side in (source, target):
        control.assign_ik_rig_to_all_ops(side, control.get_ik_rig(side))
    control.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    # Only the arms and the legs are held in another way than those of the mannequin: both backs are straight.
    limbs = ["Bip01-%s-%s" % (side, bone) for side in "LR" for bone in ("Clavicle", "UpperArm", "Forearm", "Hand", "Thigh", "Calf")]
    control.auto_align_bones(limbs, unreal.RetargetAutoAlignMethod.CHAIN_TO_CHAIN, target)
    names = [str(control.get_op_name(index)) for index in range(control.get_num_retarget_ops())]
    for index, name in enumerate(names):
        if "IK" in name:
            control.set_retarget_op_enabled(index, False)
    unreal.log_warning("MADE retargeter: %s, spine from %s" % (names, control.get_source_chain("Spine")))

    inputs = unreal.IKRetargetBatchOperationInputs()
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    inputs.assets_to_retarget = [registry.get_asset_by_object_path(unreal.load_asset(folder + name).get_path_name()) for name in animations]
    inputs.source_mesh, inputs.target_mesh, inputs.ik_retarget_asset = mannequin, body, retargeter
    inputs.target_path = TARGET + "/Anims"
    inputs.include_referenced_assets = inputs.overwrite_existing_files = True
    for result in unreal.IKRetargetBatchOperation.run_batch_retarget_with_results(inputs):
        unreal.log_warning("MADE animation %s: %s %s" % (result.source_asset.asset_name, result.status, result.reason))
    for path in unreal.EditorAssetLibrary.list_assets(TARGET + "/Anims"):
        animation = unreal.load_asset(path)
        if isinstance(animation, unreal.AnimSequence):
            # The first bone of these bodies rests 90 cm high, not on the ground as in the animations.
            animation.set_editor_property("root_motion_root_lock", unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
    unreal.EditorAssetLibrary.save_directory(TARGET + "/Anims")
