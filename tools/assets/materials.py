"""The materials: surfaces of the blocks, glass, models, leaves and the flash of the pistol."""
import unreal

from assets.common import Graph


# Soft bumps, and the grass made with them: the same around the office and further, so that they join.
NOISE_CODE = """
#define NOISE_HASH(p) frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453)
struct FNoise {
    float At(float2 p) {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3 - 2 * f);
        return lerp(lerp(NOISE_HASH(i), NOISE_HASH(i + float2(1, 0)), f.x),
                    lerp(NOISE_HASH(i + float2(0, 1)), NOISE_HASH(i + float2(1, 1)), f.x), f.y);
    }
    float3 Meadow(float2 p) {
        float dry = 0.45 * At(p / 41) + 0.30 * At(p / 9) + 0.25 * lerp(At(p * 0.9), 0.5, saturate(fwidth(p.x) + fwidth(p.y)));
        return lerp(float3(0.050, 0.098, 0.018), float3(0.120, 0.160, 0.042), smoothstep(0.2, 0.8, dry));
    }
} Noise;
"""

# What a surface looks like. World is in the axes of the rules: metres, y up, north is -z.
SURFACE_CODE = NOISE_CODE + """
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
if (Grass > 0.5) C = Noise.Meadow(World.xz);

// The relief seen from the three axes: the same density everywhere, without stretching.
float4 Bump = float4(0, 0, 0, 0.5);
if (Bumps > 0.5) {
    Bump = 0;
    float3 Weights = pow(abs(N), 6), At = World * Repeats;
    float3 DX = ddx(At), DY = ddy(At);
    Weights /= Weights.x + Weights.y + Weights.z;
    int Side = int(Grain + 0.5);
    // Loose: each place takes another part of the picture, so that nothing is seen twice.
    float Part = Noise.At(float2(World.x + World.y * 0.7, World.z - World.y * 0.7) * 0.6) * 8, Which = floor(Part);
    float2 Here = sin(float2(3, 7) * Which), Next = sin(float2(3, 7) * (Which + 1));
    for (int Axis = 0; Axis < 3; ++Axis) {
        if (Weights[Axis] < 0.01) continue;
        int A = (Axis + 1) % 3, B = (Axis + 2) % 3;
        if (B == Side) { B = A; A = Side; }
        float2 Spot = float2(At[A], At[B]), SX = float2(DX[A], DX[B]), SY = float2(DY[A], DY[B]);
        float3 Seen = Relief.SampleGrad(ReliefSampler, Spot + Here * Loose, SX, SY).rgb;
        if (Loose > 0.5) {
            float3 Other = Relief.SampleGrad(ReliefSampler, Spot + Next, SX, SY).rgb;
            Seen = lerp(Seen, Other, smoothstep(0.2, 0.8, frac(Part) - 0.1 * dot(Seen - Other, 1)));
        }
        Bump[A] += (Seen.r * 2 - 1) * Weights[Axis];
        Bump[B] += (Seen.g * 2 - 1) * Weights[Axis];
        Bump.w += Seen.b * Weights[Axis];
    }
    C *= 1 + Contrast * (2 * Bump.w - 1);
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


# The land, seen from far away: grass, forests, rock and snow, by height and slope. Open and Trees: see Landscape.
LAND_CODE = NOISE_CODE + """
#define SEEN(at) Relief.SampleGrad(ReliefSampler, at, ddx(at), ddy(at)).rgb
#define HASH2(p) frac(sin(float2(dot(p, float2(127.1, 311.7)), dot(p, float2(269.5, 183.3)))) * 43758.5453)
float3 World = float3(Place.y, Place.z, -Place.x) / 100;
float3 N = normalize(float3(Facing.y, Facing.z, -Facing.x));
float Far = length(Place - Eyes) / 100;

// The same stone at three sizes, on the sides and from above.
float3 Weights = pow(abs(N), 4);
Weights /= Weights.x + Weights.y + Weights.z;
float2 A = World.zy, B = World.xz, D = World.xy;
float3 Bump = 0;
float Grain = 0;
float Sizes[3] = {311, 83, 23}, Parts[3] = {0.40, 0.36, 0.24};
for (int i = 0; i < 3; ++i) {
    float2 a = A / Sizes[i] + i * 0.37, b = B / Sizes[i] + i * 0.61, d = D / Sizes[i] + i * 0.13;
    float3 X = SEEN(a), Y = SEEN(b), Z = SEEN(d);
    Bump += float3(0, X.g * 2 - 1, X.r * 2 - 1) * Weights.x * Parts[i];
    Bump += float3(Y.r * 2 - 1, 0, Y.g * 2 - 1) * Weights.y * Parts[i];
    Bump += float3(Z.r * 2 - 1, Z.g * 2 - 1, 0) * Weights.z * Parts[i];
    Grain += (X.b * Weights.x + Y.b * Weights.y + Z.b * Weights.z) * Parts[i];
}
float Uneven = saturate((Grain - 0.5) * 2.2 + 0.5);

// The tops of the trees: each point belongs to the nearest one.
float2 At = World.xz / 8.5 + 0.9 * float2(Noise.At(World.xz / 19), Noise.At(World.zx / 23)), Cell = floor(At);
float Near = 9;
float2 Away = 0, Tree = 0;
for (int u = -1; u <= 1; ++u)
    for (int v = -1; v <= 1; ++v) {
        float2 c = Cell + float2(u, v), to = c + HASH2(c) - At;
        if (dot(to, to) < Near) { Near = dot(to, to); Away = to; Tree = HASH2(c + 17); }
    }
float Clear = 1 - smoothstep(500, 1500, Far);  // further, the trees are smaller than a pixel
float Alone = smoothstep(330, 560, length(World.xz));  // nearer, there are real trees: only their shade here
float Top = Alone * lerp(0.62, saturate(1.15 - 1.25 * sqrt(Near)), Clear);

float High = World.y + 90 * (Uneven - 0.5);
float Steep = 1 - N.y;
float Woods = smoothstep(0.70, 0.98, Trees + 0.2 * (Uneven - 0.5)) * (1 - smoothstep(300, 430, High)) * (1 - smoothstep(0.34, 0.50, Steep + 0.10 * (Uneven - 0.5)));
float Stone = max(smoothstep(0.25, 0.40, Steep + 0.16 * (Uneven - 0.5)) * smoothstep(40, 120, World.y), smoothstep(470, 640, High) * 0.8);
float Snow = smoothstep(400, 590, High + 130 * (0.5 - Open)) * (1 - smoothstep(0.36, 0.56, Steep + 0.22 * (Uneven - 0.5)));

float3 Grass = lerp(Noise.Meadow(World.xz), float3(0.125, 0.140, 0.062), smoothstep(60, 400, World.y));
float3 Rock = lerp(float3(0.080, 0.082, 0.088), float3(0.275, 0.275, 0.280), Uneven);
Rock *= 0.86 + 0.28 * frac(sin(floor((World.y + 14 * Uneven + 0.12 * World.x) / 11) * 12.99) * 43758.5);  // layers
float3 Forest = lerp(float3(0.010, 0.024, 0.010), float3(0.036, 0.064, 0.020), Top) * lerp(0.95, 0.65 + 0.7 * Tree.x, Clear);
Forest = lerp(Forest, Forest * float3(1.7, 1.35, 0.9), step(0.72, Tree.y) * 0.6);  // some with leaves

float3 C = lerp(Grass, Rock, Stone);
C = lerp(C, Forest, Woods * (1 - Stone));
C = lerp(C, float3(0.80, 0.83, 0.88), Snow);
C *= lerp(0.50, 1.15, smoothstep(0.15, 0.75, Open));
C *= lerp(1, 0.55 + 0.5 * Uneven, Stone * (1 - Snow));

float3 Turned = N + Bump * lerp(0.35, 1.5, Stone) * (1 - 0.7 * Snow) * (1 - Woods);
Turned += float3(-Away.x, 0, -Away.y) * 0.8 * Woods * Clear * Alone * (1 - Stone);
Turned = normalize(Turned);
Bent = float3(-Turned.z, Turned.x, Turned.y);
Rough = lerp(0.95, 0.6, Snow);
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
    graph.material.set_editor_property("two_sided", True)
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
    for parameter in ("Bumps", "Grass", "Tiles", "Panels", "Glow", "HasPicture", "Screen", "Repeats", "Contrast", "Loose"):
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


def make_land():
    graph = Graph("/Game/Materials/M_Land")
    graph.material.set_editor_property("tangent_space_normal", False)
    graph.material.set_editor_property("two_sided", True)
    relief = graph.node(unreal.MaterialExpressionTextureObject, texture=unreal.load_asset("/Game/Textures/surfaces/concrete"),
                        sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    opened = graph.node(unreal.MaterialExpressionComponentMask, r=True, g=False, b=False, a=False)
    trees = graph.node(unreal.MaterialExpressionComponentMask, r=False, g=True, b=False, a=False)
    for part in (opened, trees):
        graph.link(graph.node(unreal.MaterialExpressionVertexColor), "", part)
    code = graph.code("Land", LAND_CODE, {
        "Place": graph.node(unreal.MaterialExpressionWorldPosition), "Facing": graph.node(unreal.MaterialExpressionVertexNormalWS),
        "Eyes": graph.node(unreal.MaterialExpressionCameraPositionWS), "Relief": relief, "Open": opened, "Trees": trees}, {"Bent": 3, "Rough": 1})
    graph.result(code, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(code, "Bent", unreal.MaterialProperty.MP_NORMAL)
    graph.result(code, "Rough", unreal.MaterialProperty.MP_ROUGHNESS)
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
    graph.material.set_editor_property("used_with_instanced_static_meshes", True)
    color = graph.node(unreal.MaterialExpressionVectorParameter, parameter_name="Color", default_value=unreal.LinearColor(0.02, 0.03, 0.035))
    rough = graph.node(unreal.MaterialExpressionConstant, r=0.04)
    edge = graph.node(unreal.MaterialExpressionFresnel, exponent=5.0, base_reflect_fraction=0.05)
    thin = graph.node(unreal.MaterialExpressionLinearInterpolate, const_b=0.5)
    graph.link(graph.scalar("Thin", 0.06), "", thin, "A")
    graph.link(edge, "", thin, "Alpha")
    graph.result(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.result(thin, "", unreal.MaterialProperty.MP_OPACITY)
    graph.finish()


PUFF_CODE = """
float2 p = UV * 2 - 1;
float2 q = p * 2.2 + Seed * 7.3;
float bumps = 0;
float part = 0.5;
for (int i = 0; i < 4; ++i)
{
    bumps += part * sin(q.x + 1.7 * sin(q.y * 1.3 + Seed)) * sin(q.y + 1.3 * sin(q.x * 1.1));
    q = float2(q.x * 0.8 - q.y * 0.6, q.x * 0.6 + q.y * 0.8) * 2.03;
    part *= 0.55;
}
float soft = saturate(1 - length(p) * (1 + 0.35 * bumps));
Alpha = saturate(soft * soft * (1.1 + bumps)) * saturate((1 - length(p)) * 4) * Strength * 0.55;
return float3(Red, Green, Blue);
"""

MARK_CODE = """
float2 p = UV * 2 - 1;
float turn = atan2(p.y, p.x);
float wobble = 0.12 * sin(turn * 3 + Seed * 5) + 0.09 * sin(turn * 7 + Seed * 11) + 0.05 * sin(turn * 13 + Seed * 3);
float far = length(p) * (1 + wobble);
float hole = 1 - smoothstep(0.20, 0.30, far);
float chipped = 1 - smoothstep(0.50, 0.62, far);
float dust = saturate(1 - far) * 0.35;
Alpha = max(max(hole, chipped * 0.85), dust);
float3 around = Steel > 0.5 ? float3(0.45, 0.45, 0.47) : float3(Red, Green, Blue) * 0.72 + 0.06;
around *= 0.75 + 0.5 * saturate(p.y + 0.5);
return lerp(around, float3(0.012, 0.012, 0.014), hole);
"""


def make_sprite(name, text, parts, burns=False):
    """A flat picture for an instanced plane. parts: what its numbers are, after the color. burns: it makes its own light."""
    graph = Graph("/Game/Materials/" + name)
    if burns:
        graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
        graph.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    else:
        graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        graph.material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    graph.material.set_editor_property("two_sided", True)
    graph.material.set_editor_property("used_with_instanced_static_meshes", True)
    inputs = {"UV": graph.node(unreal.MaterialExpressionTextureCoordinate)}
    for number, part in enumerate(["Red", "Green", "Blue"] + parts):
        inputs[part] = graph.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=number)
    code = graph.code(name, text, inputs, {"Alpha": 1})
    graph.result(code, "return", unreal.MaterialProperty.MP_EMISSIVE_COLOR if burns else unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(code, "Alpha", unreal.MaterialProperty.MP_OPACITY)
    if not burns:
        graph.result(graph.node(unreal.MaterialExpressionConstant, r=0.9), "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.finish()


def make_puff():
    make_sprite("M_Puff", PUFF_CODE, ["Strength", "Seed"])


def make_fire():
    """The same shape, white hot in the middle."""
    make_sprite("M_Fire", PUFF_CODE.replace("return float3(Red, Green, Blue);", "return float3(Red, Green, Blue) * (4 + 46 * Alpha * Alpha);"), ["Strength", "Seed"], True)


STARS_CODE = """
// A grid of squares on the sky, with at most one star in each of them.
float3 way = normalize(Way);
float2 at = float2(atan2(way.y, way.x) * 57.3 * cos(asin(way.z) * 0.9), asin(way.z) * 57.3) * 0.75;
float2 square = floor(at);
float3 h = frac(sin(float3(dot(square, float2(12.9898, 78.233)), dot(square, float2(39.346, 11.135)), dot(square, float2(73.156, 52.235)))) * 43758.5453);
float away = length(at - square - 0.2 - 0.6 * h.xy);
float large = 0.045 + 0.05 * h.z * h.z * h.z;
float light = pow(saturate(1 - away / large), 2) * (0.25 + 2.2 * pow(h.z, 6)) * step(0.35, h.x);
return light * lerp(float3(1, 0.86, 0.72), float3(0.72, 0.84, 1), h.y) * saturate(way.z * 6) * Night * Bright;
"""


def make_stars():
    """On a sphere around everything."""
    graph = Graph("/Game/Materials/M_Stars")
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    graph.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    graph.material.set_editor_property("two_sided", True)
    graph.material.set_editor_property("disable_depth_test", False)
    way = graph.node(unreal.MaterialExpressionCameraVectorWS)
    back = graph.node(unreal.MaterialExpressionMultiply, const_b=-1.0)
    graph.link(way, "", back, "A")
    code = graph.code("Stars", STARS_CODE, {"Way": back, "Night": graph.scalar("Night", 1), "Bright": graph.scalar("Bright", 1)}, {})
    graph.result(code, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    graph.finish()


def make_mark():
    make_sprite("M_Mark", MARK_CODE, ["Seed", "Steel"])


BLOOD_CODE = """
// The first axis goes up along a wall. Color.r: the shape, g: a pool, b: how far it has run.
float2 p = float2(UV.y, UV.x) * 2 - 1;
float seed = Color.r * 61 + 3;
float turn = atan2(p.y, p.x), far = length(p);
float wobble = 0.16 * sin(turn * 3 + seed) + 0.11 * sin(turn * 5 + seed * 2.3) + 0.07 * sin(turn * 11 + seed * 5.1);
float thick;
if (Color.g > 0.5)
    thick = 1 - smoothstep(0.74, 0.84, far * (1 + wobble * 0.55));
else
{
    float spikes = pow(abs(sin(turn * 6.5 + seed * 1.7) * sin(turn * 4 + seed * 3.1)), 3) * 0.30;
    thick = 1 - smoothstep(0.30, 0.36, far * (1 + wobble) - spikes);
    for (int i = 0; i < 22; ++i)
    {
        float3 h = frac(sin(float3(i * 12.9898 + seed, i * 78.233 + seed * 1.3, i * 37.719 + seed * 2.1)) * 43758.5453);
        float away = 0.32 + 0.60 * h.y * h.y + 0.06 * h.x;
        float2 at = away * float2(cos(h.x * 6.2832), sin(h.x * 6.2832));
        float2 d = p - at;
        float2 way = at / away;
        float along = dot(d, way), aside = dot(d, float2(-way.y, way.x));  // long, away from the middle
        float size = 0.016 + 0.050 * h.z * h.z;
        thick = max(thick, 1 - smoothstep(0.7, 1.0, length(float2(along / (1 + 1.5 * h.y), aside)) / size));
    }
    if (Color.b > 0.01)
        for (int j = 0; j < 7; ++j)
        {
            float3 h = frac(sin(float3(j * 41.3 + seed, j * 17.7 + seed * 1.9, j * 93.1 + seed * 0.7)) * 24634.6345);
            float x = (h.x - 0.5) * 0.56, end = -(0.18 + 0.72 * h.y) * Color.b;
            float wide = 0.010 + 0.014 * h.z;
            float inside = 1 - smoothstep(wide * 0.6, wide, abs(p.x - x - 0.008 * sin(p.y * 21 + seed)));
            float bead = 1 - smoothstep(wide * 1.0, wide * 1.5, length(p - float2(x, end)));
            thick = max(thick, max(inside * step(end, p.y) * step(p.y, 0.05), bead));
        }
}
Alpha = thick * 0.96;
float edge = saturate(thick * 1.4 - 0.4);
return lerp(float3(0.20, 0.004, 0.004), float3(0.105, 0.0015, 0.002), edge);
"""


def make_blood():
    """Stains, projected on what is under them."""
    graph = Graph("/Game/Materials/M_Blood")
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    graph.material.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    code = graph.code("Blood", BLOOD_CODE, {"UV": graph.node(unreal.MaterialExpressionTextureCoordinate), "Color": graph.node(unreal.MaterialExpressionDecalColor)}, {"Alpha": 1})
    graph.result(code, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(code, "Alpha", unreal.MaterialProperty.MP_OPACITY)
    graph.result(graph.node(unreal.MaterialExpressionConstant, r=0.28), "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.finish()


PUDDLE_CODE = NOISE_CODE + """
// Way: how far the water runs to come here; Reach: how far it has come. Place is in centimetres.
float2 at = Place.xy / 100;
float ahead = Reach - Way + 0.55 * (Noise.At(at * 2.1) - 0.5) + 0.16 * (Noise.At(at * 7.3) - 0.5);
float deep = saturate(ahead / 0.5);
Alpha = smoothstep(0, 0.035, ahead) * 0.86;
// Small waves that leave the toilets, crossed by others.
float2 slope = 0;
for (int i = 0; i < 4; ++i)
{
    float turn = i * 2.4 + 0.6, tight = 9 + i * 7;
    float2 along = float2(cos(turn), sin(turn));
    slope += along * cos(dot(at, along) * tight + 3 * Noise.At(at * 1.7 + i) - Time * (1.6 + 0.7 * i)) * 0.034;
}
Normal = normalize(float3(slope * (0.3 + 0.7 * deep), 1));
float foam = (1 - smoothstep(0.02, 0.10, ahead)) * 0.35;
return lerp(lerp(float3(0.30, 0.36, 0.38), float3(0.13, 0.22, 0.26), deep), 0.75, foam);
"""


def make_puddle():
    """The water on the floor: a decal in the shape of a mesh, so that the floor keeps its light."""
    graph = Graph("/Game/Materials/M_Puddle")
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    graph.material.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    graph.material.set_editor_property("tangent_space_normal", False)
    graph.material.set_editor_property("two_sided", True)
    way = graph.node(unreal.MaterialExpressionComponentMask, r=True, g=False, b=False, a=False)
    graph.link(graph.node(unreal.MaterialExpressionTextureCoordinate), "", way, "")
    code = graph.code("Puddle", PUDDLE_CODE, {"Place": graph.node(unreal.MaterialExpressionWorldPosition), "Way": way,
                      "Reach": graph.scalar("Reach", 3), "Time": graph.node(unreal.MaterialExpressionTime)}, {"Alpha": 1, "Normal": 3})
    graph.result(code, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(code, "Alpha", unreal.MaterialProperty.MP_OPACITY)
    graph.result(code, "Normal", unreal.MaterialProperty.MP_NORMAL)
    graph.result(graph.node(unreal.MaterialExpressionConstant, r=0.05), "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.finish()


FALL_CODE = NOISE_CODE + """
// UV.x: around the bowl, in metres; UV.y: down from the edge, in metres; less than 0: the water in the bowl.
float thick;
if (UV.y < 0)
{
    float ripple = sin(length(UV + float2(0, 2)) * 90 - Time * 9);
    thick = 0.62 + 0.10 * ripple;
}
else
{
    float fast = Time * 1.5;
    float sheet = Noise.At(float2(UV.x * 26, UV.y * 3 - fast));
    float threads = Noise.At(float2(UV.x * 70, UV.y * 5 - fast * 1.6));
    thick = smoothstep(0.22, 0.75, sheet * 0.65 + threads * 0.45) * 0.80 + 0.05;
}
Alpha = saturate(thick);
return lerp(float3(0.16, 0.26, 0.30), float3(0.75, 0.82, 0.85), smoothstep(0.55, 0.85, thick));
"""


def make_fall():
    """The water that runs down the bowl."""
    graph = Graph("/Game/Materials/M_Fall")
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    graph.material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    graph.material.set_editor_property("two_sided", True)
    code = graph.code("Fall", FALL_CODE, {"UV": graph.node(unreal.MaterialExpressionTextureCoordinate), "Time": graph.node(unreal.MaterialExpressionTime)}, {"Alpha": 1})
    graph.result(code, "return", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(code, "Alpha", unreal.MaterialProperty.MP_OPACITY)
    graph.result(graph.node(unreal.MaterialExpressionConstant, r=0.08), "", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.finish()


PAINT_CODE = """
// What has a strong color in the picture is paint: it takes the color of this car, and keeps its shadows.
float high = max(Picture.r, max(Picture.g, Picture.b)), low = min(Picture.r, min(Picture.g, Picture.b));
float paint = smoothstep(0.35, 0.6, (high - low) / max(high, 0.001));
return lerp(Picture, Tint * saturate(high / Bright), paint);
"""


def make_car_paint():
    """As M_Model, for the body of a car: any color can take the place of the one of its picture."""
    graph = Graph("/Game/Materials/M_CarPaint")
    for use in ("used_with_instanced_static_meshes", "used_with_nanite"):
        graph.material.set_editor_property(use, True)
    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")
    kind = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
    picture, look = (graph.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=white, sampler_type=kind) for name in ("Color", "Rough"))
    tint = graph.node(unreal.MaterialExpressionVectorParameter, parameter_name="Paint Tint", default_value=unreal.LinearColor(0.5, 0.5, 0.5))
    graph.result(graph.code("Paint", PAINT_CODE, {"Picture": picture, "Tint": tint, "Bright": graph.scalar("Bright", 1)}, {}), "", unreal.MaterialProperty.MP_BASE_COLOR)
    graph.result(look, "G", unreal.MaterialProperty.MP_ROUGHNESS)
    graph.finish()


def make_model_material(name="M_Model", people=False):
    """For the furniture: a color, a relief (slopes with green upwards), the roughness in green and the metal in blue."""
    graph = Graph("/Game/Materials/" + name)
    graph.material.set_editor_property("two_sided", True)
    for use in ("used_with_skeletal_mesh",) if people else ("used_with_instanced_static_meshes", "used_with_nanite"):
        graph.material.set_editor_property(use, True)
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
