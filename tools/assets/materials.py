"""The materials: surfaces of the blocks, glass, models, leaves and the flash of the pistol."""
import unreal

from assets.common import Graph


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


def make_model_material():
    """For the furniture: a color, a relief (slopes with green upwards), the roughness in green and the metal in blue."""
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
