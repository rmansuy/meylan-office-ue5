"""The furniture, the trees and the cars of Import, the car and the pistol of the templates of Unreal."""
import os
import shutil

import unreal

from assets.common import ASSETS, IMPORT, LIBRARY, fresh
from assets.materials import make_car_paint, make_flash, make_foliage_material, make_model_material


LEAVES = {"fir": (0.62, 1.15, 0.6), "leafy": (0.85, 1.1, 0.75)}  # greener than their pictures
# How bright the paint of each car is in its picture, where it is the brightest. The suv is black: it stays so.
PAINTS = {"compact": 1.0, "coupe": 0.82, "hatchback": 1.0, "minivan": 0.114, "offroad": 0.025, "pickup": 0.136, "sedan": 0.354, "sport": 0.95, "suv": 1.0, "wagon": 0.354}


def import_models(kind_of_models):
    """Import/<kind>/<name>: model.glb or model.fbx, or one file for each of its shapes, and for each of
    their materials the pictures <material>_color, _normal, _look (roughness and metal together) or
    _rough and _metal, and _alpha for the leaves."""
    source = os.path.join(IMPORT, kind_of_models.lower())
    for name in sorted(os.listdir(source)):
        folder, target = os.path.join(source, name), "/Game/%s/%s" % (kind_of_models, name)
        if not os.path.isdir(folder) or name not in os.environ.get("MEYLAN_ONLY", name).split(","):
            continue
        if unreal.EditorAssetLibrary.does_directory_exist(target):
            unreal.EditorAssetLibrary.delete_directory(target)
        materials, models = {}, []
        for file in sorted(os.listdir(folder)):
            base, kind = os.path.splitext(file)
            if kind in (".glb", ".fbx"):
                models.append(file)
                continue
            if kind not in (".jpg", ".png"):
                continue
            task = unreal.AssetImportTask()
            task.filename, task.destination_path, task.destination_name = os.path.join(folder, file), target, "T_" + base
            task.automated = task.replace_existing = True
            ASSETS.import_asset_tasks([task])
            texture = unreal.load_asset(target + "/T_" + base)
            slot, what = base.rsplit("_", 1)
            if what == "normal":
                texture.set_editor_property("srgb", False)
                texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                texture.set_editor_property("flip_green_channel", True)
            elif what != "color":
                texture.set_editor_property("srgb", False)
                texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            unreal.EditorAssetLibrary.save_loaded_asset(texture)
            materials.setdefault(slot, {})[what] = texture

        pipeline = unreal.InterchangeGenericAssetsPipeline()
        pipeline.material_pipeline.set_editor_property("import_materials", False)
        pipeline.material_pipeline.texture_pipeline.set_editor_property("import_textures", False)
        pipeline.mesh_pipeline.set_editor_property("combine_static_meshes_behavior", unreal.InterchangeCombineStaticMeshesBehavior.ALL)
        pipeline.mesh_pipeline.set_editor_property("build_nanite", True)
        pipeline.mesh_pipeline.set_editor_property("generate_lightmap_u_vs", False)
        for model in models:
            base = os.path.splitext(model)[0]
            import_model(os.path.join(folder, model), target, name if base == "model" else base, materials, pipeline)


def import_model(file, target, name, materials, pipeline):
    choice = unreal.InterchangePipelineStackOverride()
    choice.add_pipeline(pipeline)
    task = unreal.AssetImportTask()
    task.filename, task.destination_path = file, target
    task.automated = task.replace_existing = True
    task.options = choice
    before = set(unreal.EditorAssetLibrary.list_assets(target))
    ASSETS.import_asset_tasks([task])
    meshes = [unreal.load_asset(path) for path in unreal.EditorAssetLibrary.list_assets(target) if path not in before]
    meshes = [mesh for mesh in meshes if isinstance(mesh, unreal.StaticMesh)]
    if len(meshes) != 1:
        raise RuntimeError("%s: %d meshes instead of one" % (name, len(meshes)))
    mesh = meshes[0]
    if any("alpha" in pictures for pictures in materials.values()):
        settings = mesh.get_editor_property("nanite_settings")  # far leaves get larger, not fewer
        settings.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
        unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(mesh, settings, True)

    folder = target.rsplit("/", 1)[1]
    slots = [str(slot.material_slot_name) for slot in mesh.static_materials]
    for index, slot in enumerate(slots):
        pictures = materials.get(slot) or (list(materials.values())[0] if len(materials) == 1 else None)
        if not pictures:
            raise RuntimeError("%s: no picture for the material %s" % (name, slot))
        painted = target.startswith("/Game/Cars/") and slot == "body"
        made = fresh("%s/MI_%s_%d" % (target, name, index), unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        made.set_editor_property("parent", unreal.load_asset("/Game/Materials/" + ("M_Foliage" if "alpha" in pictures else "M_CarPaint" if painted else "M_Model")))
        for parameter, texture in {"Color": pictures.get("color"), "Normal": pictures.get("normal"), "Alpha": pictures.get("alpha"),
                                   "Rough": pictures.get("look") or pictures.get("rough"),
                                   "Metal": pictures.get("look") or pictures.get("metal")}.items():
            if texture:
                LIBRARY.set_material_instance_texture_parameter_value(made, parameter, texture)
        if "alpha" in pictures and folder in LEAVES:
            LIBRARY.set_material_instance_vector_parameter_value(made, "Tint", unreal.LinearColor(*LEAVES[folder]))
        if painted:
            LIBRARY.set_material_instance_scalar_parameter_value(made, "Bright", PAINTS[folder])
        LIBRARY.update_material_instance(made)
        unreal.EditorAssetLibrary.save_loaded_asset(made)
        mesh.set_material(index, made)
    path = target + "/SM_" + name
    unreal.EditorAssetLibrary.rename_asset(mesh.get_path_name().split(".")[0], path)
    unreal.EditorAssetLibrary.save_asset(path)
    size = mesh.get_bounding_box()
    unreal.log_warning("MADE model %s: from %s to %s, materials %s" % (name, size.min.to_tuple(), size.max.to_tuple(), slots))


def import_furniture():
    make_model_material()
    import_models("Furniture")


def import_trees():
    make_model_material()
    make_foliage_material()
    import_models("Trees")


def import_vehicles():
    """The cars of Import, and the one that comes with the templates of Unreal."""
    make_model_material()
    make_car_paint()
    import_models("Cars")
    library = unreal.EditorAssetLibrary
    source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.root_dir()), "Templates", "TemplateResources", "Standard", "Vehicles", "Content")
    target = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "Vehicles")
    for car, meshes in {"SportsCar": ("SM_SportsCar", "SM_SportsCar_Glass", "SM_SportsCar_Wheel")}.items():
        if not os.path.isdir(os.path.join(target, car)):
            shutil.copytree(os.path.join(source, car, "Materials"), os.path.join(target, car, "Materials"))
            for mesh in meshes:
                shutil.copy(os.path.join(source, car, mesh + ".uasset"), os.path.join(target, car))
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/Vehicles"], True)
    for path in library.list_assets("/Game/Vehicles"):
        asset = unreal.load_asset(path)
        if isinstance(asset, unreal.Material):
            asset.set_editor_property("used_with_instanced_static_meshes", True)
            if asset.get_editor_property("blend_mode") == unreal.BlendMode.BLEND_OPAQUE:
                asset.set_editor_property("used_with_nanite", True)
            LIBRARY.recompile_material(asset)
            library.save_loaded_asset(asset)
        elif isinstance(asset, unreal.StaticMesh) and "Glass" not in path:
            settings = asset.get_editor_property("nanite_settings")
            settings.set_editor_property("enabled", True)
            unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(asset, settings, True)
            library.save_loaded_asset(asset)


def import_weapon():
    """The pistol that comes with the templates of Unreal, and how the mannequins hold a pistol and a rifle."""
    templates = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.root_dir()), "Templates", "TemplateResources")
    content = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
    weapons = os.path.join(templates, "Standard", "Weapons", "Content")
    animations = os.path.join(templates, "High", "Characters", "Content", "Mannequins", "Anims")
    files = {os.path.join(animations, kind, "MF_%s_Idle_ADS.uasset" % kind): "Characters/Mannequins/Anims/" + kind for kind in ("Pistol", "Rifle")}
    files.update({os.path.join(animations, kind, "Walk", "MF_%s_Walk_Fwd.uasset" % kind): "Characters/Mannequins/Anims/" + kind for kind in ("Pistol", "Rifle")})
    for folder, names in {"Pistol/Materials": ("MI_Weapon_Pistol",), "Pistol/Meshes": ("SKM_Pistol", "SK_Pistol", "PA_Pistol"),
                          "Pistol/Textures": ("T_Pistol_D", "T_Pistol_N", "T_Pistol_Masks", "T_Pistol_AORM"),
                          "Rifle/Materials": ("M_Weapon",)}.items():
        for name in names:
            files[os.path.join(weapons, folder, name + ".uasset")] = "Weapons/" + folder
    for source, folder in files.items():
        os.makedirs(os.path.join(content, folder), exist_ok=True)
        if not os.path.exists(os.path.join(content, folder, os.path.basename(source))):
            shutil.copy(source, os.path.join(content, folder))
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/Weapons"], True)
    make_flash()
