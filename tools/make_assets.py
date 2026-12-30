"""Makes what the game needs in Content: textures, sounds, materials and the level.

Run it with tools/make_assets.sh. It replaces what it made before, and leaves the rest alone.
"""
import os
import shutil
import sys

import unreal

IMPORT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Import")
LIBRARY = unreal.MaterialEditingLibrary
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()

# What a surface looks like. World is in the axes of the rules: metres, y up, north is -z.
SURFACE_CODE = """
#define NOISE_HASH(p) frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453)
struct FNoise {
    float At(float2 p) {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3 - 2 * f);
        return lerp(lerp(NOISE_HASH(i), NOISE_HASH(i + float2(1, 0)), f.x),
                    lerp(NOISE_HASH(i + float2(0, 1)), NOISE_HASH(i + float2(1, 1)), f.x), f.y);
    }
} Noise;
float3 World = float3(Place.y, Place.z, -Place.x) / 100;
float3 N = normalize(float3(Facing.y, Facing.z, -Facing.x));
float3 C = pow(max(Color, 0), 2.2);
bool OnPicture = HasPicture > 0.5 && UV.x > -0.5;
if (OnPicture) C = PictureColor;
Glows = OnPicture ? (Screen > 0.5 ? C * Glow : 0) : (Screen > 0.5 ? 0 : C * Glow);
if (OnPicture && Screen > 0.5) C = 0.02;
if (Tiles > 0.5) {
    float2 Tile = floor(World.xz);
    C *= fmod(abs(Tile.x + Tile.y), 2) < 1 ? 1 : 0.75;
}
if (Grass > 0.5) C *= 0.35 + 0.4 * Noise.At(World.xz * 0.35) + 0.2 * Noise.At(World.xz * 2.1);

// The relief seen from the three axes: the same density everywhere, without stretching.
float4 Bump = float4(0, 0, 0, 0.5);
if (Bumps > 0.5) {
    Bump = 0;
    float3 Weights = pow(abs(N), 6), At = World * 2;
    float3 DX = ddx(At), DY = ddy(At);
    Weights /= Weights.x + Weights.y + Weights.z;
    int Side = int(Grain + 0.5);
    for (int Axis = 0; Axis < 3; ++Axis) {
        int A = (Axis + 1) % 3, B = (Axis + 2) % 3;
        if (B == Side) { B = A; A = Side; }
        float3 Seen = Relief.SampleGrad(ReliefSampler, float2(At[A], At[B]), float2(DX[A], DX[B]), float2(DY[A], DY[B])).rgb;
        Bump[A] += (Seen.r * 2 - 1) * Weights[Axis];
        Bump[B] += (Seen.g * 2 - 1) * Weights[Axis];
        Bump.w += Seen.b * Weights[Axis];
    }
    C *= 0.82 + 0.36 * Bump.w;
}
if (Panels > 0.5 && N.y < -0.5) {  // ceiling panels of 62.5 cm in a metal grid
    float2 At = frac(World.xz / 0.625 + 0.5) - 0.5, Away = abs(At) * 0.625, Blur = fwidth(World.xz) + 1e-4;
    float2 Lines = (1 - smoothstep(0.009 - Blur, 0.009 + Blur, Away)) * min(0.018 / Blur, 1);
    float2 Edge = (1 - smoothstep(0.009, 0.021, Away)) * min(0.012 / Blur, 1) * (1 - Lines);
    Bump.xz -= sign(At) * Edge * 0.45;
    C *= lerp(0.95 + 0.07 * NOISE_HASH(floor(World.xz / 0.625 + 0.5)), 0.45, max(Lines.x, Lines.y));
}
if (!OnPicture) C *= 0.96 + 0.08 * Noise.At(float2(World.x + World.y * 0.7, World.z - World.y * 0.7) * 0.9);
float3 Turned = normalize(N + Bump.xyz);
Bent = float3(-Turned.z, Turned.x, Turned.y);
Rough = clamp(Look.x + (0.5 - Bump.w) * 0.2, 0.08, 1);
return C;
"""


def fresh(path, kind, factory):
    """An empty asset at this path, in place of the one already there."""
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    folder, name = path.rsplit("/", 1)
    return ASSETS.create_asset(name, folder, kind, factory)


def import_files(folder, target):
    tasks = []
    for name in sorted(os.listdir(folder)):
        if name.startswith("."):
            continue
        task = unreal.AssetImportTask()
        task.filename = os.path.join(folder, name)
        task.destination_path = target
        task.destination_name = os.path.splitext(name)[0]
        task.automated = task.replace_existing = task.save = True
        tasks.append(task)
    ASSETS.import_asset_tasks(tasks)
    made = [unreal.load_asset(target + "/" + task.destination_name) for task in tasks]
    if None in made:
        raise RuntimeError("an import failed in " + folder)
    return made


def import_all():
    for folder in ("surfaces", "posters", "screens", "characters"):
        for texture in import_files(os.path.join(IMPORT, folder), "/Game/Textures/" + folder):
            if folder == "surfaces":  # slopes and heights, not colors
                texture.set_editor_property("srgb", False)
                texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
            unreal.EditorAssetLibrary.save_loaded_asset(texture)
    import_files(os.path.join(IMPORT, "sounds"), "/Game/Sounds")


class Graph:
    def __init__(self, path):
        self.material = fresh(path, unreal.Material, unreal.MaterialFactoryNew())
        self.path = path
        self.count = 0

    def node(self, kind, **properties):
        node = LIBRARY.create_material_expression(self.material, kind, -900, self.count * 90)
        self.count += 1
        for name, value in properties.items():
            node.set_editor_property(name, value)
        return node

    def scalar(self, name, value=0.0):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def link(self, node, output, target, name=""):
        if not LIBRARY.connect_material_expressions(node, output, target, name):
            raise RuntimeError("cannot connect " + name)

    def result(self, node, output, target):
        if not LIBRARY.connect_material_property(node, output, target):
            raise RuntimeError("cannot connect a result")

    def finish(self):
        LIBRARY.recompile_material(self.material)
        unreal.EditorAssetLibrary.save_loaded_asset(self.material)


def make_surface(name, instanced):
    graph = Graph("/Game/Materials/" + name)
    graph.material.set_editor_property("tangent_space_normal", False)
    if instanced:
        graph.material.set_editor_property("used_with_instanced_static_meshes", True)
        graph.material.set_editor_property("used_with_nanite", True)
        data = [graph.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=i) for i in range(6)]

        def joined(nodes):
            whole = nodes[0]
            for node in nodes[1:]:
                both = graph.node(unreal.MaterialExpressionAppendVector)
                graph.link(whole, "", both, "A")
                graph.link(node, "", both, "B")
                whole = both
            return whole

        color, look, grain = joined(data[:3]), joined(data[3:5]), data[5]
        metal = data[4]
    else:
        color = graph.node(unreal.MaterialExpressionVertexColor)
        look = graph.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=1)
        both = graph.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=2)
        grain = graph.node(unreal.MaterialExpressionComponentMask, r=True, g=False, b=False, a=False)
        graph.link(both, "", grain)
        metal = graph.node(unreal.MaterialExpressionComponentMask, r=False, g=True, b=False, a=False)
        graph.link(look, "", metal)

    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")
    relief = graph.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name="Relief",
                        texture=unreal.load_asset("/Game/Textures/surfaces/plaster"),
                        sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    uv = graph.node(unreal.MaterialExpressionTextureCoordinate, coordinate_index=0)
    picture = graph.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="Picture", texture=white)
    graph.link(uv, "", picture, "UVs")

    inputs = {
        "Place": (graph.node(unreal.MaterialExpressionWorldPosition), ""),
        "Facing": (graph.node(unreal.MaterialExpressionVertexNormalWS), ""),
        "Color": (color, ""), "Look": (look, ""), "Grain": (grain, ""), "UV": (uv, ""),
        "Relief": (relief, ""), "PictureColor": (picture, "RGB"),
    }
    for parameter in ("Bumps", "Grass", "Tiles", "Panels", "Glow", "HasPicture", "Screen"):
        inputs[parameter] = (graph.scalar(parameter), "")

    three, one = unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT1
    code = graph.node(unreal.MaterialExpressionCustom, code=SURFACE_CODE, output_type=three, description="Surface")
    pins = []
    for pin in inputs:
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", pin)
        pins.append(entry)
    code.set_editor_property("inputs", pins)
    outputs = []
    for output, kind in (("Bent", three), ("Rough", one), ("Glows", three)):
        entry = unreal.CustomOutput()
        entry.set_editor_property("output_name", output)
        entry.set_editor_property("output_type", kind)
        outputs.append(entry)
    code.set_editor_property("additional_outputs", outputs)
    for pin, (node, output) in inputs.items():
        graph.link(node, output, code, pin)

    graph.result(code, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(code, "Bent", unreal.MaterialProperty.MP_NORMAL)
    graph.result(code, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.result(code, "Glows", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    graph.result(metal, "", unreal.MaterialProperty.MP_METALLIC)
    graph.finish()


def make_block():
    """The cube of Unreal as a Nanite mesh: thousands of them cost little, shadows included."""
    path = "/Game/Meshes/SM_Block"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    block = unreal.EditorAssetLibrary.duplicate_asset("/Engine/BasicShapes/Cube", path)
    block.set_material(0, unreal.load_asset("/Game/Materials/M_SurfaceInstanced"))
    settings = block.get_editor_property("nanite_settings")
    settings.set_editor_property("enabled", True)
    unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(block, settings, True)
    unreal.EditorAssetLibrary.save_loaded_asset(block)


def make_glass():
    graph = Graph("/Game/Materials/M_Glass")
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    graph.material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    color = graph.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.02, 0.03, 0.035))
    rough = graph.node(unreal.MaterialExpressionConstant, r=0.04)
    edge = graph.node(unreal.MaterialExpressionFresnel, exponent=5.0, base_reflect_fraction=0.05)
    thin = graph.node(unreal.MaterialExpressionLinearInterpolate, const_a=0.06, const_b=0.5)
    graph.link(edge, "", thin, "Alpha")
    graph.result(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.result(thin, "", unreal.MaterialProperty.MP_OPACITY)
    graph.finish()


FLASH_CODE = """
float2 p = UV * 2 - 1;
float far = length(p);
float turn = atan2(p.y, p.x);
float ray = pow(abs(cos(turn * Points * 0.5)), 6) * (0.75 + 0.25 * sin(turn * 3 + Points));
float star = saturate(1 - far / (0.28 + 0.7 * ray));
float core = saturate(1 - far / 0.3);
float light = star * star + core * core * 2;
return lerp(float3(1.0, 0.28, 0.05), float3(1.0, 0.80, 0.45), saturate(light)) * light * Strength;
"""


def make_flash():
    """The flame at the end of the pistol: a star of light."""
    graph = Graph("/Game/Materials/M_Flash")
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    graph.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    graph.material.set_editor_property("two_sided", True)
    code = graph.node(unreal.MaterialExpressionCustom, code=FLASH_CODE, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Flash")
    sources = {"UV": graph.node(unreal.MaterialExpressionTextureCoordinate), "Points": graph.scalar("Points", 5), "Strength": graph.scalar("Strength", 1)}
    pins = []
    for pin in sources:
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", pin)
        pins.append(entry)
    code.set_editor_property("inputs", pins)
    for pin, node in sources.items():
        graph.link(node, "", code, pin)
    bright = graph.node(unreal.MaterialExpressionMultiply, const_b=60.0)
    graph.link(code, "", bright, "A")
    graph.result(bright, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    graph.finish()


def import_weapon():
    """The pistol that comes with the templates of Unreal, and how the mannequins hold it."""
    templates = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.root_dir()), "Templates", "TemplateResources")
    content = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
    weapons = os.path.join(templates, "Standard", "Weapons", "Content")
    files = {os.path.join(weapons, "Rifle", "Materials", "M_Weapon.uasset"): "Weapons/Rifle/Materials",
             os.path.join(templates, "High", "Characters", "Content", "Mannequins", "Anims", "Pistol", "MF_Pistol_Idle_ADS.uasset"): "Characters/Mannequins/Anims/Pistol"}
    for folder, names in {"Materials": ("MI_Weapon_Pistol",), "Meshes": ("SKM_Pistol", "SK_Pistol", "PA_Pistol"),
                          "Textures": ("T_Pistol_D", "T_Pistol_N", "T_Pistol_Masks", "T_Pistol_AORM")}.items():
        for name in names:
            files[os.path.join(weapons, "Pistol", folder, name + ".uasset")] = "Weapons/Pistol/" + folder
    for source, folder in files.items():
        os.makedirs(os.path.join(content, folder), exist_ok=True)
        if not os.path.exists(os.path.join(content, folder, os.path.basename(source))):
            shutil.copy(source, os.path.join(content, folder))
    make_flash()


def make_model_material():
    """For the furniture: a color, a relief (slopes as in OpenGL), the roughness in green and the metal in blue."""
    graph = Graph("/Game/Materials/M_Model")
    graph.material.set_editor_property("two_sided", True)
    graph.material.set_editor_property("used_with_instanced_static_meshes", True)
    graph.material.set_editor_property("used_with_nanite", True)
    kinds = unreal.MaterialSamplerType
    white, flat, black = (unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"),
                          unreal.load_asset("/Engine/EngineMaterials/FlatNormal"), unreal.load_asset("/Engine/EngineResources/Black"))

    def picture(name, texture, kind):
        return graph.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=texture, sampler_type=kind)

    graph.result(picture("Color", white, kinds.SAMPLERTYPE_COLOR), "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(picture("Normal", flat, kinds.SAMPLERTYPE_NORMAL), "RGB", unreal.MaterialProperty.MP_NORMAL)
    graph.result(picture("Rough", white, kinds.SAMPLERTYPE_COLOR), "G", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.result(picture("Metal", black, kinds.SAMPLERTYPE_COLOR), "B", unreal.MaterialProperty.MP_METALLIC)
    graph.finish()


LEAVES = {"fir": (0.62, 1.15, 0.6), "leafy": (0.85, 1.1, 0.75)}  # greener than their pictures


def import_models(kind_of_models):
    """Import/<kind>/<name>: model.glb or model.fbx, or one file for each of its shapes, and for each of
    their materials the pictures <material>_color, _normal, _look (roughness and metal together) or
    _rough and _metal, and _alpha for the leaves."""
    source = os.path.join(IMPORT, kind_of_models.lower())
    for name in sorted(os.listdir(source)):
        folder, target = os.path.join(source, name), "/Game/%s/%s" % (kind_of_models, name)
        if not os.path.isdir(folder) or os.environ.get("MEYLAN_ONLY", name) not in name:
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
        made = fresh("%s/MI_%s_%d" % (target, name, index), unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        made.set_editor_property("parent", unreal.load_asset("/Game/Materials/" + ("M_Foliage" if "alpha" in pictures else "M_Model")))
        for parameter, texture in {"Color": pictures.get("color"), "Normal": pictures.get("normal"), "Alpha": pictures.get("alpha"),
                                   "Rough": pictures.get("look") or pictures.get("rough"),
                                   "Metal": pictures.get("look") or pictures.get("metal")}.items():
            if texture:
                LIBRARY.set_material_instance_texture_parameter_value(made, parameter, texture)
        if "alpha" in pictures and folder in LEAVES:
            LIBRARY.set_material_instance_vector_parameter_value(made, "Tint", unreal.LinearColor(*LEAVES[folder]))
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


def make_foliage_material():
    """As M_Model, for leaves: cut out of their picture, the sun shines through them, no two trees have the same green."""
    graph = Graph("/Game/Materials/M_Foliage")
    graph.material.set_editor_property("two_sided", True)
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    graph.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    graph.material.set_editor_property("used_with_instanced_static_meshes", True)
    graph.material.set_editor_property("used_with_nanite", True)
    kinds = unreal.MaterialSamplerType
    white, flat = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"), unreal.load_asset("/Engine/EngineMaterials/FlatNormal")

    def picture(name, texture, kind):
        return graph.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=texture, sampler_type=kind)

    def times(a, output, b):
        product = graph.node(unreal.MaterialExpressionMultiply)
        graph.link(a, output, product, "A")
        graph.link(b, "", product, "B")
        return product

    shade = graph.node(unreal.MaterialExpressionLinearInterpolate, const_a=0.75, const_b=1.35)
    graph.link(graph.node(unreal.MaterialExpressionPerInstanceRandom), "", shade, "Alpha")
    color = times(picture("Color", white, kinds.SAMPLERTYPE_COLOR), "RGB", shade)
    color = times(color, "", graph.node(unreal.MaterialExpressionVectorParameter, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1)))
    through = times(color, "", graph.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.7, 0.8, 0.3)))
    graph.result(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(through, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    graph.result(picture("Normal", flat, kinds.SAMPLERTYPE_NORMAL), "RGB", unreal.MaterialProperty.MP_NORMAL)
    graph.result(picture("Rough", white, kinds.SAMPLERTYPE_COLOR), "G", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.result(picture("Alpha", white, kinds.SAMPLERTYPE_COLOR), "R", unreal.MaterialProperty.MP_OPACITY_MASK)
    graph.finish()


def import_trees():
    make_model_material()
    make_foliage_material()
    import_models("Trees")


def import_vehicles():
    """The car that comes with the templates of Unreal."""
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


def make_level():
    path = "/Game/Maps/Meylan"
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        levels.load_level(path)
        actors.destroy_actors(actors.get_all_level_actors())
    elif not levels.new_level(path):
        raise RuntimeError("cannot make the level")

    def add(kind, name, rotation=unreal.Rotator()):
        actor = actors.spawn_actor_from_class(kind, unreal.Vector(0, 0, 0), rotation)
        actor.set_actor_label(name)
        return actor

    add(unreal.OfficeActor, "Office")
    # The sun of the first game: to (0.35, 0.8, -0.5) in the axes of the rules.
    to_sun = unreal.Vector(0.5, 0.35, 0.8)
    sun = add(unreal.DirectionalLight, "Sun", unreal.MathLibrary.make_rot_from_x(to_sun * -1.0)).get_component_by_class(unreal.DirectionalLightComponent)
    sun.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.set_editor_property("intensity", 8.0)
    sun.set_editor_property("use_temperature", True)
    sun.set_editor_property("temperature", 5000.0)
    sun.set_editor_property("atmosphere_sun_light", True)
    add(unreal.SkyAtmosphere, "Sky")
    sky = add(unreal.SkyLight, "SkyLight").get_component_by_class(unreal.SkyLightComponent)
    sky.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.set_editor_property("real_time_capture", True)
    fog = add(unreal.ExponentialHeightFog, "Fog").get_component_by_class(unreal.ExponentialHeightFogComponent)
    fog.set_editor_property("fog_density", 0.004)
    fog.set_editor_property("fog_height_falloff", 0.05)

    volume = add(unreal.PostProcessVolume, "Picture")
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    for name, value in {
        "auto_exposure_min_brightness": -2.5, "auto_exposure_max_brightness": 2.5, "auto_exposure_bias": 0.4,
        "auto_exposure_speed_up": 4.0, "auto_exposure_speed_down": 3.0, "bloom_intensity": 0.35, "motion_blur_amount": 0.0,
        "vignette_intensity": 0.2, "color_saturation": unreal.Vector4(1, 1, 1, 0.86),
    }.items():
        settings.set_editor_property("override_" + name, True)
        settings.set_editor_property(name, value)
    volume.set_editor_property("settings", settings)
    levels.save_current_level()


STEPS = {"import": import_all, "furniture": import_furniture, "trees": import_trees, "vehicles": import_vehicles, "weapon": import_weapon, "materials": lambda: (make_surface("M_Surface", False), make_surface("M_SurfaceInstanced", True), make_glass(), make_block()),
         "level": make_level}
for step in (sys.argv[1:] or STEPS):
    STEPS[step]()
    unreal.log_warning("MADE " + step)
