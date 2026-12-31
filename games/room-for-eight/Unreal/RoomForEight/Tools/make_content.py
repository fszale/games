"""Builds every material, mesh asset, sound and the map from generated files.

Run Tools/make_art.py first, then this with the project closed. Materials need a renderer, so NullRHI will not do:
  UnrealEditor-Cmd.exe RoomForEight.uproject -ExecutePythonScript=Tools/make_content.py -unattended -RenderOffscreen -NoSound
Every sound is synthesised here from noise and sine waves. Nothing is sampled or downloaded.
"""
import array
import math
import os
import random
import wave

import unreal

RATE = 44100
ONLY = [n for n in os.environ.get("RFE_ONLY", "").split(",") if n]
random.seed(808)
assets = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary


ART = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "GeneratedArt")
MP = unreal.MaterialProperty
# Colours match RFEColor in RoomForEight.h, as linear values.


def rgb(h, k=1.0):
    c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    c = [x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c]
    return unreal.LinearColor(c[0] * k, c[1] * k, c[2] * k, 1)


def import_textures():
    names = sorted(f[:-4] for f in os.listdir(ART) if f.startswith("T_") and f.endswith(".png"))
    names.remove("T_Moon")  # Already baked into the sky.
    names = [n for n in names if not ONLY or n in ONLY]
    tasks = []
    for name in names:
        t = unreal.AssetImportTask()
        t.filename, t.destination_path, t.destination_name = os.path.join(ART, name + ".png"), "/Game/Textures", name
        t.automated = t.replace_existing = t.save = True
        tasks.append(t)
    assets.import_asset_tasks(tasks)
    for name in names:
        t = library.load_asset("/Game/Textures/" + name)
        normal, sky = name.endswith("_N"), name == "T_Sky"
        t.set_editor_property("srgb", sky)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if normal else unreal.TextureCompressionSettings.TC_BC7)
        t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_SKYBOX if sky else unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if normal else unreal.TextureGroup.TEXTUREGROUP_WORLD)
        if sky:
            t.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
        library.save_asset("/Game/Textures/" + name, False)
    unreal.log("RFE_CONTENT textures %d" % len(names))


class Graph:
    """A material whose shading lives in one block of HLSL. Inputs are named, extra outputs go straight to material pins."""

    def __init__(self, name, **settings):
        self.path = "/Game/Materials/" + name
        if library.does_asset_exist(self.path):
            library.delete_asset(self.path)
        self.m = assets.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
        for k, v in settings.items():
            self.m.set_editor_property(k, v)
        self.inputs, self.y = [], -900

    def node(self, kind, **settings):
        self.y += 130
        n = edit.create_material_expression(self.m, getattr(unreal, "MaterialExpression" + kind), -900, self.y)
        for k, v in settings.items():
            n.set_editor_property(k, v)
        return n

    def feed(self, name, node, pin=""):
        self.inputs.append((name, node, pin))
        return self

    def scalar(self, **values):
        for k, v in values.items():
            self.feed(k, self.node("ScalarParameter", parameter_name=k, default_value=v))
        return self

    def color(self, **values):
        for k, v in values.items():
            self.feed(k, self.node("VectorParameter", parameter_name=k, default_value=v))
        return self

    def texture(self, name, asset, normal=False):
        kind = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
        if asset == "T_Sky":
            kind = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
        return self.feed(name, self.node("TextureObjectParameter", parameter_name=name, texture=library.load_asset("/Game/Textures/" + asset), sampler_type=kind))

    def weather(self, *names):
        """Shared values that the weather sets while the game runs."""
        for k in names:
            n = self.node("CollectionParameter", collection=library.load_asset("/Game/Materials/MPC_Weather"))
            n.set_editor_property("parameter_name", k)
            self.feed(k, n)
        return self

    def world(self):
        cut = self.node("TruncateLWC")
        edit.connect_material_expressions(self.node("WorldPosition"), "", cut, "")
        return self.feed("P", cut).feed("Up", self.node("VertexNormalWS"))

    def vertex(self):
        """Vertex colour with its alpha, as VC."""
        c, a = self.node("VertexColor"), self.node("AppendVector")
        edit.connect_material_expressions(c, "", a, "A")
        edit.connect_material_expressions(c, "A", a, "B")
        return self.feed("VC", a)

    def shade(self, code, outputs):
        """outputs: list of (HLSL name, width, material property). The first is the return value."""
        kinds = {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 3: unreal.CustomMaterialOutputType.CMOT_FLOAT3}
        c = edit.create_material_expression(self.m, unreal.MaterialExpressionCustom, -300, 0)
        c.set_editor_property("code", code)
        c.set_editor_property("output_type", kinds[outputs[0][1]])
        pins = []
        for name, _, _ in self.inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        c.set_editor_property("inputs", pins)
        extra = []
        for name, width, _ in outputs[1:]:
            out = unreal.CustomOutput()
            out.set_editor_property("output_name", name)
            out.set_editor_property("output_type", kinds[width])
            extra.append(out)
        c.set_editor_property("additional_outputs", extra)
        for name, node, pin in self.inputs:
            if not edit.connect_material_expressions(node, pin, c, name):
                unreal.log_error("RFE_CONTENT could not connect %s" % name)
        for i, (name, _, target) in enumerate(outputs):
            if target is None:
                continue
            if not edit.connect_material_property(c, "return" if i == 0 and extra else "" if i == 0 else name, target):
                unreal.log_error("RFE_CONTENT could not output %s" % name)
        self.code = c
        return self

    def done(self):
        edit.recompile_material(self.m)
        library.save_asset(self.path, False)
        return self.m


def instance(name, parent, scalars=(), colors=(), textures=()):
    path = "/Game/Materials/" + name
    if library.does_asset_exist(path):
        library.delete_asset(path)
    i = assets.create_asset(name, "/Game/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(i, parent)
    for k, v in dict(scalars).items():
        edit.set_material_instance_scalar_parameter_value(i, k, v)
    for k, v in dict(colors).items():
        edit.set_material_instance_vector_parameter_value(i, k, v)
    for k, v in dict(textures).items():
        edit.set_material_instance_texture_parameter_value(i, k, library.load_asset("/Game/Textures/" + v))
    edit.update_material_instance(i)
    library.save_asset(path, False)


RING = """
// Rings from falling drops: one drop per cell, each with its own clock.
#define RING(uv, t, out2) { float2 c = floor(uv), f = frac(uv) - 0.5; float h = frac(sin(dot(c, float2(127.1, 311.7))) * 43758.5); float2 o = f - (float2(h, frac(h * 57.3)) - 0.5) * 0.5; float a = frac(t + h), l = length(o); float w = sin((l - a * 0.45) * 52) * smoothstep(0.07, 0, abs(l - a * 0.45)) * (1 - a); out2 += o / max(l, 0.01) * w; }
"""

SURFACE = RING + """
float2 uv = UV / Tile;
float4 k = Texture2DSample(Mask, MaskSampler, uv);
float4 big = Texture2DSample(Mask, MaskSampler, uv * 0.23 + 0.37);
float2 nxy = (Texture2DSample(Relief, ReliefSampler, uv).xy * 2 - 1) * Bump;
Normal = normalize(float3(nxy, sqrt(saturate(1 - dot(nxy, nxy)))));
float edge = VC.r, open = VC.g, tint = VC.b;
// Bare material shows where an edge is rubbed or the pattern says the coat has gone.
float bare = smoothstep(0.42, 0.62, Wear * (edge * (0.35 + 0.9 * big.r) + k.b * 0.85 + (big.b - 0.4) * 0.35));
float halo = saturate(smoothstep(0.22, 0.5, Wear * (edge * 0.7 + k.b * 0.85 + (big.b - 0.4) * 0.5)) - bare);
float3 coat = Color.rgb * lerp(1 - Vary, 1 + Vary, tint) * lerp(0.82, 1.14, big.r);
coat = lerp(coat, Stain.rgb, saturate((k.b * 0.7 + big.b * 0.7 - 0.38) * Dirt));
coat = lerp(coat, Rust.rgb * (0.6 + 0.8 * k.r), halo * RustAmount);
float3 base = lerp(coat, Bare.rgb * (0.7 + 0.5 * k.r), bare);
base *= lerp(0.45, 1, open);
// Standing walls: rain draws dirt down them and blown salt climbs from the foot and lies on ledges.
float wall = Weather * saturate(1.2 - abs(Up.z) * 1.6);
float drip = Texture2DSample(Mask, MaskSampler, float2(dot(P.xy, float2(-Up.y, Up.x)) / 190, P.z / 1500 + 0.31)).b;
base = lerp(base, Stain.rgb * 1.15, wall * smoothstep(0.20, 0.52, drip) * 0.62);
float dust = Weather * (1 - Wet) * max(smoothstep(62, -6, P.z + (big.r - 0.5) * 90) * step(-25, P.z), smoothstep(0.55, 0.95, Up.z) * smoothstep(0.35, 0.7, big.r + (k.r - 0.5) * 0.5) * 0.55);
base = lerp(base, float3(0.115, 0.092, 0.064) * (0.75 + 0.4 * k.g), dust * 0.72);
Rough = saturate(lerp(Roughness + (k.g - 0.5) * RoughVary + (1 - open) * 0.2, BareRough + (k.g - 0.5) * 0.35, bare));
float splat = Weather * smoothstep(95, 0, P.z + (big.r - 0.5) * 150 + (k.g - 0.5) * 40) * step(-25, P.z);
base = lerp(base, float3(0.060, 0.046, 0.031) * (0.7 + 0.6 * k.r), splat * 0.85);
Metal = lerp(Metallic, BareMetal, bare) * (1 - max(dust, splat));
Rough = lerp(Rough, 0.92, dust * 0.8);
// Rain: whatever faces up runs with water and darkens. Beads and streaks break it up.
float film = saturate(Wet * Rainy * (0.55 + 0.6 * saturate(Up.z)) * lerp(0.55, 1.25, big.g));
float run = Texture2DSample(Mask, MaskSampler, float2(dot(P.xy, float2(-Up.y, Up.x)) / 90, P.z / 420 + Time * 0.11 * Rain)).b;
film = saturate(film + run * Rain * Rainy * 0.5 * saturate(1.3 - abs(Up.z)));
base *= 1 - film * 0.38;
Rough = lerp(Rough, 0.13 + 0.16 * k.g, film);
float2 nn = nxy * lerp(1, 0.55, film);
if (Up.z > 0.8 && Rain > 0.05) { float2 r2 = 0; RING(P.xy / 21, Time * 1.6, r2) RING(P.xy / 21 + 7.3, Time * 1.3, r2) nn += r2 * Rain * Rainy * 0.55; }
Normal = normalize(float3(nn, sqrt(saturate(1 - dot(nn, nn)))));
// Mucus on anything alive: a thick clear coat that creeps downwards and gathers in the low places.
float ooze = Texture2DSample(Mask, MaskSampler, uv * 0.55 + float2(0.13, Time * 0.013)).r;
float goo = Slime * saturate(0.35 + smoothstep(0.62, 0.30, ooze) * 0.9 + (1 - open) * 0.4);
base = lerp(base, base * 0.55 + SlimeColor.rgb * (0.10 + 0.35 * k.b), goo * 0.75);
Rough = lerp(Rough, 0.05 + 0.10 * ooze, goo);
// Mud thrown up from the ground builds on armor over a game.
float caked = smoothstep(1.02 - Mud, 1.16 - Mud, big.r * 0.55 + k.g * 0.25 + (1 - open) * 0.35 + 0.12) * step(0.01, Mud);
base = lerp(base, float3(0.052, 0.039, 0.026) * (0.7 + 0.6 * k.r), caked * 0.92);
Rough = lerp(Rough, 0.42, caked);
Metal *= 1 - caked;
// Backlit things need an edge: the sky caught at a grazing angle, broken up by the relief.
float graze = Fres * saturate(0.35 + k.r) * open;
base = lerp(base, Sheen.rgb, graze * SheenAmount);
Emit = SlimeColor.rgb * goo * Fres * 0.10 + Sheen.rgb * graze * SheenAmount * 0.16 + GlowColor.rgb * (Hit * 1.5 * (0.25 + k.b) + Glow * (0.25 + k.b) + Seam * pow(saturate(k.b), 3));
Occ = lerp(0.35, 1, open) * lerp(0.75, 1, k.r);
return base;
"""

TRIPLANAR = """
float3 w = pow(abs(Up), 6); w /= dot(w, 1);
float3 q = P / (Tile * 100);
float3 s = sign(Up);
float2 uvx = float2(q.y, -q.z), uvy = float2(q.x, -q.z), uvz = q.xy;
#define PICK(T, S, m) (Texture2DSample(T, S, uvx * m) * w.x + Texture2DSample(T, S, uvy * m) * w.y + Texture2DSample(T, S, uvz * m) * w.z)
float4 k = PICK(Mask, MaskSampler, 1);
float4 big = PICK(Mask, MaskSampler, 0.17);
#define NXY(uv, m) ((Texture2DSample(Relief, ReliefSampler, uv * m).xy * 2 - 1))
float2 a = NXY(uvx, 1) + NXY(uvx, 0.23), b = NXY(uvy, 1) + NXY(uvy, 0.23), c = NXY(uvz, 1) + NXY(uvz, 0.23);
float3 n = Up + Bump * (float3(0, a.x, -a.y) * w.x + float3(b.x, 0, -b.y) * w.y + float3(c.x, c.y, 0) * w.z);
n = normalize(n);
Normal = n;
float3 base = lerp(Low.rgb, High.rgb, saturate(k.r * 0.55 + big.r * 0.6 - 0.1 + VC.r * 0.5)) * lerp(0.8, 1.2, VC.b);
base = lerp(base, Stain.rgb, saturate(big.b * 1.4 - 0.75) * 0.6);
// Salt settles on ledges and rides up from the foot.
float lie = smoothstep(CapFrom, CapFrom + 0.22, n.z + (k.r - 0.5) * 0.35 + (big.b - 0.5) * 0.3);
lie = max(lie, smoothstep(60, -10, P.z + big.r * 60) * 0.75) * Cap;
base = lerp(base, CapColor.rgb * (0.8 + 0.3 * k.b), lie);
base *= lerp(0.4, 1, VC.g);
Rough = saturate(lerp(Roughness + (k.g - 0.6) * 0.6, 0.9, lie));
float film = Wet * saturate(0.45 + 0.6 * n.z) * lerp(0.5, 1.1, big.g);
base *= 1 - 0.40 * film;
Rough = lerp(Rough, 0.16 + 0.25 * k.g, saturate(film) * WetAmount);
Occ = lerp(0.4, 1, VC.g) * lerp(0.6, 1, k.r);
return base;
"""

SALT = RING + """
float2 uv = P.xy / (Tile * 100);
float dist = length(P - Eye);
float4 k = Texture2DSample(Mask, MaskSampler, uv);
float4 far1 = Texture2DSample(Mask, MaskSampler, uv.yx * 0.137 + 0.21);
float4 far2 = Texture2DSample(Mask, MaskSampler, uv * 0.021 + 0.57);
float4 g1 = Texture2DSample(Grit, GritSampler, uv * 2.3);
float2 fine = Texture2DSample(Relief, ReliefSampler, uv).xy * 2 - 1;
float2 wide = Texture2DSample(Relief, ReliefSampler, uv.yx * 0.137 + 0.21).yx * 2 - 1;
float2 rough2 = Texture2DSample(GritRelief, GritReliefSampler, uv * 2.3).xy * 2 - 1;
// Dark grit shows through where the wind has stripped the crust. It fills the low places first.
float strip = (far1.b - 0.5) * 1.3 + (far2.b - 0.5) * 2.0 + (Up.z < 0.985 ? 0.12 : 0);
float grit = smoothstep(0.10, 0.34, strip + (0.42 - k.r) * 0.95 + (g1.r - 0.5) * 0.35) * GritAmount;
float near1 = saturate(1 - dist / 5200);
float level = saturate(1 - abs(1 - Up.z) * 30);
// Churned mud: the height that water has to climb.
float high = k.r * 0.34 + far1.r * 0.34 + far2.r * 0.40 + (g1.r - 0.5) * 0.10 * near1;
float pool = smoothstep(0.015, 0.075, lerp(0.30, 0.565, Fill) - high) * level;
float soak = smoothstep(-0.16, 0.05, lerp(0.30, 0.565, Fill) - high);
float2 crust = fine * lerp(1.25, 0.08, saturate(dist / 6000)) + wide * lerp(0.75, 0.16, saturate((dist - 3000) / 30000));
float2 nxy = lerp(crust, rough2 * lerp(0.9, 0.1, saturate(dist / 5000)) + wide * 0.5, grit) * Bump;
float2 rip = 0;
if (Rain > 0.03 && dist < 2600)
{
    RING(P.xy / 34, Time * 1.5, rip) RING(P.xy / 34 + 3.7, Time * 1.2 + 0.4, rip) RING(P.xy / 55 + 9.1, Time * 1.1, rip)
    rip *= Rain * saturate(1 - dist / 2600);
}
// Wind drags slow wavelets over open water.
float2 lap = (Texture2DSample(Relief, ReliefSampler, P.xy / 900 + Time * 0.012).xy - 0.5) * 0.05 * (0.4 + Rain);
nxy = lerp(nxy, rip * 0.42 + lap, pool);
Normal = normalize(Up + float3(nxy, 0));
float3 base = lerp(Low.rgb, High.rgb, saturate(0.02 + k.r * 0.9 + (far2.b - 0.5) * 0.6 + (far1.r - 0.35) * 0.5));
// Something grows in it.
base = lerp(base, Stain.rgb, saturate((far1.b - 0.44) * 2.1 + (k.b - 0.5) * 0.9) * 0.75);
base = lerp(base, Dirt.rgb * (0.45 + 1.1 * g1.r), grit);
base *= lerp(0.55, 1, VC.g);
base *= lerp(1, 0.52, saturate(soak * 0.8 + Wet * 0.45));
float3 water = lerp(float3(0.010, 0.011, 0.008), float3(0.030, 0.034, 0.014), saturate(far1.b * 1.4 - 0.4));
base = lerp(base, water, pool * 0.9);
float slick = saturate(Wet * 0.65 + soak * 0.7);
Rough = lerp(0.82 + (k.g - 0.8) * 0.5, 0.26 + 0.30 * k.g + 0.10 * g1.r, slick);
Rough = saturate(lerp(Rough, 0.035 + 0.05 * Rain, pool));
Occ = lerp(lerp(0.62, 1, saturate(k.r * 1.6)) * lerp(1, 0.6 + 0.4 * g1.r, grit), 1, pool);
return base;
"""


def weather_values():
    path = "/Game/Materials/MPC_Weather"
    if not library.does_asset_exist(path):
        assets.create_asset("MPC_Weather", "/Game/Materials", unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
        c = library.load_asset(path)
        rows = []
        for k, v in (("Rain", 0.0), ("Wet", 0.55), ("Fill", 0.45), ("Bolt", 0.0), ("Dim", 0.0)):
            row = unreal.CollectionScalarParameter()
            row.set_editor_property("parameter_name", k)
            row.set_editor_property("default_value", v)
            rows.append(row)
        c.set_editor_property("scalar_parameters", rows)
        library.save_asset(path, False)


def materials():
    weather_values()
    lit = [("Base", 3, MP.MP_BASE_COLOR), ("Normal", 3, MP.MP_NORMAL), ("Rough", 1, MP.MP_ROUGHNESS), ("Occ", 1, MP.MP_AMBIENT_OCCLUSION)]
    g = Graph("M_Flat", used_with_instanced_static_meshes=True, used_with_nanite=True)
    g.color(Color=unreal.LinearColor(0.5, 0.5, 0.5, 1)).scalar(Glow=0.0, Roughness=0.8, Body=1.0, Metallic=0.0)
    g.shade("Emit = Color.rgb * Glow; Rough = Roughness; Metal = Metallic; return Color.rgb * Body;",
            [("Base", 3, MP.MP_BASE_COLOR), ("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Rough", 1, MP.MP_ROUGHNESS), ("Metal", 1, MP.MP_METALLIC)])
    flat = g.done()
    for name, color, glow, body, rough in (
            ("M_Lamp", unreal.LinearColor(1, 0.56, 0.20, 1), 6, 0.5, 0.3), ("M_Coral", rgb("FF6A58"), 3.2, 0.6, 0.3), ("M_Hinge", rgb("F4E3CF"), 0.55, 0.9, 0.35),
            ("M_Heat", unreal.LinearColor(1, 0.22, 0.04, 1), 0.05, 0.10, 0.45), ("M_Weld", unreal.LinearColor(1, 0.30, 0.06, 1), 0.05, 0.10, 0.6),
            ("M_Exhaust", unreal.LinearColor(0.55, 0.75, 1, 1), 1.6, 0.1, 0.5), ("M_NavLight", rgb("FFB564"), 7, 0.3, 0.4), ("M_Mint", rgb("A5F2DC"), 3, 0.4, 0.4), ("M_VisorHeat", unreal.LinearColor(1, 0.34, 0.05, 1), 3.5, 0.3, 0.25)):
        instance(name, flat, dict(Glow=glow, Body=body, Roughness=rough), dict(Color=color))

    g = Graph("M_Surface", used_with_nanite=True)
    g.texture("Relief", "T_Paint_N", True).texture("Mask", "T_Paint_M")
    g.feed("UV", g.node("TextureCoordinate")).vertex().world().scalar(Weather=0.0)
    g.color(Color=rgb("245456"), Bare=unreal.LinearColor(0.30, 0.29, 0.27, 1), Stain=unreal.LinearColor(0.035, 0.028, 0.022, 1), Rust=unreal.LinearColor(0.17, 0.065, 0.025, 1), GlowColor=rgb("FF806F"))
    g.scalar(Tile=1.6, Bump=0.45, Wear=0.9, Dirt=1.0, RustAmount=0.9, Vary=0.15, Roughness=0.55, RoughVary=0.6, BareRough=0.38, Metallic=0.1, BareMetal=1.0, Glow=0.0, Seam=0.0)
    g.weather("Wet", "Rain").feed("Time", g.node("Time")).color(SlimeColor=unreal.LinearColor(0.42, 0.50, 0.16, 1)).scalar(Rainy=0.75, Slime=0.0)
    g.feed("Mud", g.node("ScalarParameter", parameter_name="Mud", default_value=0.0, use_custom_primitive_data=True, primitive_data_index=2))
    # Set per component as primitive data 0, so a whole pack shares one material and still flashes one at a time.
    g.feed("Hit", g.node("ScalarParameter", parameter_name="Hit", default_value=0.0, use_custom_primitive_data=True, primitive_data_index=0))
    # The plain surface normal: the material's own one comes out of the same node.
    fres = g.node("Fresnel", exponent=2.6, base_reflect_fraction=0.02)
    edit.connect_material_expressions(g.node("VertexNormalWS"), "", fres, "Normal")
    g.feed("Fres", fres).color(Sheen=unreal.LinearColor(0.5, 0.6, 0.8, 1)).scalar(SheenAmount=0.0)
    g.shade(SURFACE, lit + [("Metal", 1, MP.MP_METALLIC), ("Emit", 3, MP.MP_EMISSIVE_COLOR)])
    surface = g.done()
    dark = unreal.LinearColor(0.045, 0.047, 0.052, 1)
    ceramic, weave, shell, enamel = [dict(Relief="T_%s_N" % n, Mask="T_%s_M" % n) for n in ("Ceramic", "Weave", "Shell", "Enamel")]
    hide = dict(Relief="T_Hide_N", Mask="T_Hide_M")
    instance("M_Petrol", surface, dict(Metallic=0.15, Roughness=0.58), dict(Color=unreal.LinearColor(0.020, 0.062, 0.062, 1)))
    instance("M_Steel", surface, dict(Metallic=0.8, Roughness=0.50, Dirt=0.8, RustAmount=0.7), dict(Color=dark, Bare=unreal.LinearColor(0.26, 0.25, 0.23, 1)))
    instance("M_Deck", surface, dict(Metallic=0.8, Roughness=0.52, Dirt=1.1, Wear=1.05, Vary=0.25), dict(Color=unreal.LinearColor(0.075, 0.075, 0.078, 1)))
    instance("M_Rust", surface, dict(Metallic=0.4, Roughness=0.75, Dirt=0.9, Wear=0.75, Tile=2.2), dict(Color=unreal.LinearColor(0.12, 0.075, 0.045, 1), Bare=unreal.LinearColor(0.22, 0.12, 0.06, 1)))
    instance("M_Saffron", surface, dict(Metallic=0.0, Roughness=0.55, Wear=1.0, Dirt=0.7), dict(Color=rgb("F2AA26", 0.85), Bare=rgb("245456", 0.6)))
    instance("M_Copper", surface, dict(Metallic=1.0, Roughness=0.32, Wear=0.7, Dirt=0.7, RustAmount=0.5, Tile=0.5), dict(Color=unreal.LinearColor(0.50, 0.25, 0.13, 1), Bare=unreal.LinearColor(0.80, 0.42, 0.22, 1), Stain=unreal.LinearColor(0.07, 0.04, 0.03, 1), Rust=unreal.LinearColor(0.06, 0.12, 0.10, 1)))
    instance("M_Rubber", surface, dict(Metallic=0.0, Roughness=0.72, Wear=0.55, BareMetal=0.0, BareRough=0.6, RustAmount=0.1), dict(Color=unreal.LinearColor(0.022, 0.021, 0.021, 1), Bare=unreal.LinearColor(0.07, 0.065, 0.06, 1)))
    instance("M_Ceramic", surface, dict(Tile=1.0, Bump=0.9, Metallic=0.0, Roughness=0.48, Wear=0.72, BareMetal=0.0, BareRough=0.85, Dirt=1.15, RustAmount=0.75, Vary=0.18, RoughVary=0.5),
             dict(Color=unreal.LinearColor(0.50, 0.44, 0.34, 1), Bare=unreal.LinearColor(0.20, 0.17, 0.14, 1), Stain=unreal.LinearColor(0.20, 0.15, 0.10, 1), Rust=unreal.LinearColor(0.24, 0.17, 0.11, 1)), ceramic)
    instance("M_Weave", surface, dict(Rainy=0.45, Tile=0.16, Metallic=0.0, Roughness=0.88, Wear=0.0, Dirt=0.35, RoughVary=0.2, Bump=1.3), dict(Color=rgb("2A2628", 1.9), Stain=unreal.LinearColor(0.075, 0.055, 0.042, 1)), weave)
    instance("M_Glove", surface, dict(Tile=0.10, Metallic=0.0, Roughness=0.70, Wear=0.25, BareMetal=0.0, BareRough=0.6, Dirt=0.6, RoughVary=0.4, Bump=0.8), dict(Color=unreal.LinearColor(0.036, 0.030, 0.027, 1), Bare=unreal.LinearColor(0.12, 0.09, 0.07, 1)), weave)
    instance("M_Shell", surface, dict(Tile=0.55, Metallic=0.35, Roughness=0.36, Wear=0.45, BareMetal=0.2, BareRough=0.35, Dirt=0.85, RustAmount=0.0, Bump=1.55, Vary=0.4, Seam=0.03, SheenAmount=0.55, Slime=0.85, Rainy=0.5),
             dict(Color=unreal.LinearColor(0.050, 0.046, 0.044, 1), Bare=unreal.LinearColor(0.22, 0.17, 0.15, 1), Stain=unreal.LinearColor(0.105, 0.052, 0.036, 1), Sheen=unreal.LinearColor(0.38, 0.44, 0.46, 1)), shell)
    # Raw wet tissue between the plates, and the pale skin of the new kinds.
    instance("M_Flesh", surface, dict(Tile=1.6, Metallic=0.0, Roughness=0.3, Wear=0.35, BareMetal=0.0, BareRough=0.25, Dirt=0.9, RustAmount=0.0, Bump=1.5, Vary=0.4, Seam=0.10, SheenAmount=0.4, Slime=0.6, Rainy=0.4),
             dict(Color=unreal.LinearColor(0.165, 0.030, 0.034, 1), Bare=unreal.LinearColor(0.33, 0.17, 0.15, 1), Stain=unreal.LinearColor(0.060, 0.010, 0.020, 1), Sheen=unreal.LinearColor(0.60, 0.46, 0.40, 1)), hide)
    instance("M_Pale", surface, dict(Tile=1.9, Metallic=0.0, Roughness=0.35, Wear=0.3, BareMetal=0.0, BareRough=0.3, Dirt=1.0, RustAmount=0.0, Bump=1.2, Vary=0.35, Seam=0.0, SheenAmount=0.35, Slime=0.9, Rainy=0.4),
             dict(Color=unreal.LinearColor(0.235, 0.205, 0.165, 1), Bare=unreal.LinearColor(0.34, 0.27, 0.22, 1), Stain=unreal.LinearColor(0.110, 0.050, 0.045, 1), Sheen=unreal.LinearColor(0.60, 0.62, 0.55, 1)), hide)
    instance("M_Tooth", surface, dict(Metallic=0.0, Roughness=0.22, Wear=0.35, Dirt=1.0, RustAmount=0.0, BareMetal=0.0, Bump=0.4, Slime=0.5), dict(Color=unreal.LinearColor(0.40, 0.33, 0.20, 1), Bare=unreal.LinearColor(0.24, 0.16, 0.08, 1), Stain=unreal.LinearColor(0.12, 0.06, 0.03, 1)))

    # The same coats on things that have stood outside for years.
    instance("M_PetrolWall", surface, dict(Metallic=0.1, Roughness=0.66, Weather=1.0, Dirt=1.2, Wear=1.0), dict(Color=unreal.LinearColor(0.024, 0.047, 0.050, 1)))
    instance("M_SteelWall", surface, dict(Metallic=0.8, Roughness=0.55, Dirt=0.9, RustAmount=0.9, Weather=1.0), dict(Color=dark, Bare=unreal.LinearColor(0.26, 0.25, 0.23, 1)))
    instance("M_CeramicWall", surface, dict(Tile=1.0, Bump=0.9, Metallic=0.0, Roughness=0.55, Wear=0.78, BareMetal=0.0, BareRough=0.85, Dirt=1.25, RustAmount=0.75, Vary=0.30, RoughVary=0.5, Weather=1.0),
             dict(Color=unreal.LinearColor(0.47, 0.43, 0.36, 1), Bare=unreal.LinearColor(0.20, 0.17, 0.14, 1), Stain=unreal.LinearColor(0.17, 0.14, 0.11, 1), Rust=unreal.LinearColor(0.24, 0.17, 0.11, 1)), ceramic)

    # Lethari enamel, brass and inlay. The violet and jade never appear on anything human.
    instance("M_Indigo", surface, dict(Tile=0.85, Metallic=0.25, Roughness=0.30, Wear=0.86, Dirt=0.0, RustAmount=0.0, RoughVary=0.3, Vary=0.35, Bump=0.5, BareMetal=0.9, BareRough=0.34, SheenAmount=0.5), dict(Color=unreal.LinearColor(0.062, 0.040, 0.155, 1), Bare=unreal.LinearColor(0.62, 0.50, 0.33, 1), Stain=unreal.LinearColor(0.02, 0.012, 0.07, 1), Sheen=unreal.LinearColor(0.42, 0.34, 0.75, 1)), enamel)
    instance("M_Brass", surface, dict(Metallic=0.95, Roughness=0.40, Wear=0.62, Dirt=1.3, RustAmount=0.55, Tile=0.6), dict(Color=unreal.LinearColor(0.215, 0.155, 0.095, 1), Bare=unreal.LinearColor(0.62, 0.47, 0.28, 1), Stain=unreal.LinearColor(0.040, 0.044, 0.038, 1), Rust=unreal.LinearColor(0.07, 0.13, 0.11, 1)))
    instance("M_Gold", surface, dict(Metallic=1.0, Roughness=0.2, Wear=0.2, Dirt=0.1, RustAmount=0.0), dict(Color=unreal.LinearColor(0.90, 0.60, 0.18, 1)))
    instance("M_Ivory", surface, dict(Metallic=0.0, Roughness=0.32, Wear=0.3, Dirt=0.5, RustAmount=0.0, BareMetal=0.0, Bump=0.3), dict(Color=unreal.LinearColor(0.68, 0.60, 0.46, 1), Bare=unreal.LinearColor(0.35, 0.28, 0.20, 1), Stain=unreal.LinearColor(0.30, 0.22, 0.14, 1)))
    instance("M_Jade", surface, dict(Metallic=0.0, Roughness=0.26, Wear=0.0, Dirt=0.25, RustAmount=0.0, RoughVary=0.2, Bump=0.6, Tile=0.28, Vary=0.75, Seam=0.06, SheenAmount=0.9), dict(Color=unreal.LinearColor(0.30, 0.44, 0.36, 1), Stain=unreal.LinearColor(0.30, 0.17, 0.27, 1), Sheen=unreal.LinearColor(0.75, 0.55, 0.80, 1), GlowColor=rgb("4FF0B0")), shell)
    # The three soldiers. Painted plate that chips to primer, never to bright metal, so the colour reads far away.
    plate = dict(Tile=1.1, Bump=0.55, Metallic=0.05, Roughness=0.56, Wear=0.72, BareMetal=0.35, BareRough=0.5, Dirt=1.35, RustAmount=0.3, Vary=0.14, RoughVary=0.5)
    instance("M_ArmorRed", surface, plate, dict(Color=unreal.LinearColor(0.235, 0.014, 0.010, 1), Bare=unreal.LinearColor(0.16, 0.13, 0.11, 1), Stain=unreal.LinearColor(0.05, 0.018, 0.012, 1), Rust=unreal.LinearColor(0.10, 0.03, 0.02, 1)))
    instance("M_ArmorSlate", surface, plate, dict(Color=unreal.LinearColor(0.070, 0.096, 0.122, 1), Bare=unreal.LinearColor(0.34, 0.35, 0.35, 1), Stain=unreal.LinearColor(0.045, 0.040, 0.036, 1), Rust=unreal.LinearColor(0.10, 0.065, 0.04, 1)))
    instance("M_ArmorWhite", surface, plate, dict(Color=unreal.LinearColor(0.56, 0.57, 0.56, 1), Bare=unreal.LinearColor(0.22, 0.22, 0.21, 1), Stain=unreal.LinearColor(0.26, 0.22, 0.17, 1), Rust=unreal.LinearColor(0.30, 0.20, 0.12, 1)))
    instance("M_HiVis", surface, dict(plate, Wear=0.4, Dirt=0.5, BareMetal=0.0), dict(Color=unreal.LinearColor(0.90, 0.23, 0.015, 1), Bare=unreal.LinearColor(0.35, 0.10, 0.03, 1)))
    instance("M_Saddle", surface, dict(Tile=0.12, Metallic=0.0, Roughness=0.74, Wear=0.4, BareMetal=0.0, BareRough=0.6, Dirt=0.6, Bump=0.8), dict(Color=unreal.LinearColor(0.105, 0.058, 0.028, 1), Bare=unreal.LinearColor(0.20, 0.13, 0.07, 1)), weave)
    glass = dict(Metallic=0.9, Roughness=0.08, Wear=0.0, Dirt=0.12, RustAmount=0.0, RoughVary=0.1, Bump=0.03)
    instance("M_VisorGold", surface, glass, dict(Color=unreal.LinearColor(0.46, 0.27, 0.07, 1)))
    instance("M_VisorSky", surface, dict(glass, Metallic=0.6), dict(Color=unreal.LinearColor(0.10, 0.20, 0.25, 1)))
    instance("M_Visor", surface, dict(Metallic=0.2, Roughness=0.10, Wear=0.0, Dirt=0.15, RustAmount=0.0, RoughVary=0.1, Bump=0.05), dict(Color=unreal.LinearColor(0.012, 0.014, 0.018, 1)))
    for name, color, glow, body in (("M_JadeGlow", rgb("4FF0B0"), 4.0, 0.4), ("M_Acid", rgb("C8F04A"), 2.6, 0.5), ("M_AcidGlow", unreal.LinearColor(0.62, 0.52, 0.08, 1), 1.1, 0.5), ("M_Maw", unreal.LinearColor(0.16, 0.025, 0.022, 1), 0.02, 0.8)):
        instance(name, flat, dict(Glow=glow, Body=body, Roughness=0.3), dict(Color=color))

    g = Graph("M_Rock", used_with_nanite=True, tangent_space_normal=False)
    g.texture("Relief", "T_Rock_N", True).texture("Mask", "T_Rock_M").world().vertex()
    g.color(Low=unreal.LinearColor(0.022, 0.026, 0.034, 1), High=unreal.LinearColor(0.150, 0.162, 0.185, 1), Stain=unreal.LinearColor(0.07, 0.055, 0.045, 1), CapColor=unreal.LinearColor(0.115, 0.092, 0.064, 1))
    g.weather("Wet").scalar(WetAmount=1.0, Tile=4.5, Bump=0.9, Roughness=0.62, CapFrom=0.62, Cap=1.0)
    g.shade(TRIPLANAR, lit)
    rock = g.done()
    salt = dict(Relief="T_Salt_N", Mask="T_Salt_M")
    instance("M_SaltChunk", rock, dict(Tile=3.0, Roughness=0.85, Cap=0.0), dict(Low=unreal.LinearColor(0.040, 0.032, 0.023, 1), High=unreal.LinearColor(0.165, 0.135, 0.100, 1), Stain=unreal.LinearColor(0.055, 0.066, 0.028, 1)), salt)
    instance("M_Peaks", rock, dict(WetAmount=0.2, Tile=260.0, Bump=0.22, CapFrom=0.60, Roughness=0.9), dict(Low=unreal.LinearColor(0.022, 0.027, 0.038, 1), High=unreal.LinearColor(0.075, 0.090, 0.115, 1), CapColor=unreal.LinearColor(0.16, 0.175, 0.185, 1)))

    g = Graph("M_Salt", used_with_nanite=True, tangent_space_normal=False)
    eye = g.node("TruncateLWC")
    edit.connect_material_expressions(g.node("CameraPositionWS"), "", eye, "")
    g.texture("Relief", "T_Salt_N", True).texture("Mask", "T_Salt_M").world().vertex().feed("Eye", eye)
    g.texture("GritRelief", "T_Rock_N", True).texture("Grit", "T_Rock_M")
    g.weather("Rain", "Wet", "Fill").feed("Time", g.node("Time"))
    g.color(Low=unreal.LinearColor(0.046, 0.036, 0.025, 1), High=unreal.LinearColor(0.190, 0.158, 0.118, 1), Stain=unreal.LinearColor(0.062, 0.074, 0.030, 1), Dirt=unreal.LinearColor(0.040, 0.036, 0.034, 1)).scalar(Tile=7.0, Bump=1.0, GritAmount=0.72)
    g.shade(SALT, lit)
    g.done()

    g = Graph("M_Sail", two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE, blend_mode=unreal.BlendMode.BLEND_MASKED)
    g.vertex().feed("UV", g.node("TextureCoordinate")).texture("Mask", "T_Shell_M")
    g.color(Color=unreal.LinearColor(0.62, 0.20, 0.13, 1)).scalar(Roughness=0.16)
    g.feed("Glow", g.node("ScalarParameter", parameter_name="Glow", default_value=0.4, use_custom_primitive_data=True, primitive_data_index=1))
    g.shade("""
float4 k = Texture2DSample(Mask, MaskSampler, UV * float2(0.6, 1.3));
float vein = saturate(VC.a), tip = VC.r;
float3 pale = lerp(Color.rgb, float3(1.0, 0.86, 0.74), 0.55);
float3 skin = lerp(Color.rgb * float3(0.42, 0.20, 0.20), pale * 0.62, smoothstep(0.05, 1.0, UV.y)) * (0.55 + 0.7 * k.r);
// Fine threads between the ribs, like a leaf held against the light.
float thread = smoothstep(0.62, 0.95, abs(frac(UV.x * 15 + 0.35 * sin(UV.y * 21) + k.r * 0.5) - 0.5) * 2) * 0.45;
Through = lerp(skin * float3(1.9, 1.35, 1.2), Color.rgb * 0.22, saturate(vein * 0.7 + thread * 0.5));
Emit = Color.rgb * Glow * (0.03 + 0.10 * UV.y + 0.75 * vein * (0.2 + 0.8 * UV.y) + 0.10 * tip);
Rough = Roughness + 0.2 * k.g;
// The far edge is worn through: holes and tatters, dithered so they stay soft.
float torn = tip * 0.9 + pow(tip, 4) * 0.9 + smoothstep(0.55, 1.0, UV.y) * 0.25 - vein * 0.8;
Cut = lerp(0.93, 0.0, saturate((torn - k.g * 0.75 - 0.05) * 3.0));
return lerp(skin, pale * 0.55, vein * 0.55);
""", [("Base", 3, MP.MP_BASE_COLOR), ("Through", 3, MP.MP_SUBSURFACE_COLOR), ("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Rough", 1, MP.MP_ROUGHNESS), ("Cut", 1, MP.MP_OPACITY_MASK)])
    g.done()

    sail = library.load_asset("/Game/Materials/M_Sail")
    instance("M_Gill", sail, dict(), dict(Color=rgb("B78CF0")))
    instance("M_AcidSac", sail, dict(Roughness=0.08), dict(Color=rgb("C8E04A")))
    # The shield skin over a bunker: a mint lattice that is nearly clear until something hits it. Primitive data: charge, flash.
    g = Graph("M_Shield", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    g.world().color(Color=rgb("A5F2DC"))
    for i, k in enumerate(("Charge", "Flash")):
        g.feed(k, g.node("ScalarParameter", parameter_name=k, default_value=0.0, use_custom_primitive_data=True, primitive_data_index=i))
    g.feed("Time", g.node("Time")).feed("Soft", g.node("DepthFade", fade_distance_default=40.0))
    g.weather("Rain")
    g.shade(RING + """
float3 w = abs(Up);
float2 q = (w.x > w.y && w.x > w.z ? P.yz : w.y > w.z ? P.xz : P.xy) / 46;
q.x += 0.5 * fmod(floor(q.y), 2);
float2 f = abs(frac(q) - 0.5);
float line1 = smoothstep(0.40, 0.49, max(f.x, f.y));
float wave = 0.5 + 0.5 * sin(P.z * 0.03 + P.y * 0.011 - Time * 2.4);
Alpha = saturate((0.012 + line1 * (0.05 + 0.05 * wave)) * Charge + Flash * (0.10 + 0.55 * line1)) * Soft;
// Every drop that hits it leaves a ring of light.
float2 s2 = (w.x > w.y && w.x > w.z ? P.yz : w.y > w.z ? P.xz : P.xy), r2 = 0;
RING(s2 / 42, Time * 1.4, r2) RING(s2 / 42 + 5.5, Time * 1.15, r2) RING(s2 / 70 + 2.2, Time * 0.9, r2)
float hit = saturate(length(r2) * 1.3) * Rain * saturate(Charge * 2);
Alpha = saturate(Alpha + hit * 0.30 * Soft);
return Color.rgb * (0.5 + 1.4 * Flash + 0.8 * hit);""", [("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Alpha", 1, MP.MP_OPACITY)])
    g.done()

    for name, blend in (("M_Smoke", unreal.BlendMode.BLEND_TRANSLUCENT), ("M_Fire", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)):
        g = Graph(name, blend_mode=blend, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, used_with_instanced_static_meshes=True)
        g.feed("UV", g.node("TextureCoordinate")).texture("Sheet", "T_Puffs")
        for i, k in enumerate(("R", "G", "B", "A", "Pick")):
            g.feed(k, g.node("PerInstanceCustomData", data_index=i, const_default_value=1.0 if i < 4 else 0.0))
        g.weather("Dim", "Bolt")
        g.scalar(Light=0.40 if name == "M_Smoke" else 1.0)
        fade = g.node("DepthFade", fade_distance_default=60.0)
        g.feed("Soft", fade)
        code = """
float2 uv = (saturate(UV) * 0.985 + 0.0075 + float2(fmod(Pick, 4), floor(Pick / 4))) / float2(4, 2);
float4 t = Texture2DSample(Sheet, SheetSampler, uv);
"""
        if name == "M_Smoke":
            g.shade(code + "Alpha = saturate(t.a * A * Soft); return float3(R, G, B) * lerp(0.55, 1.15, t.r) * Light * (1 - 0.55 * Dim + 1.6 * Bolt);", [("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Alpha", 1, MP.MP_OPACITY)])
        else:
            # Premultiplied: it glows, and it also covers what is behind it, so it still reads against bright salt.
            g.shade(code + "Alpha = saturate(t.a * min(A, 1.2) * 0.6 * Soft); return lerp(float3(R, G, B), float3(1, 0.5, 0.16), t.g * 0.3) * (t.a * (0.7 + 2.2 * t.g * t.g) * A * Soft * Light);", [("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Alpha", 1, MP.MP_OPACITY)])
        g.done()

    # Marks that stay: 0 a shot, 1 a blast, 2 acid, 3 what a broken creature leaves.
    g = Graph("M_Mark", material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    g.feed("UV", g.node("TextureCoordinate")).feed("Time", g.node("Time")).texture("Noise", "T_Rock_M").scalar(Kind=0.0, Born=-100.0, Seed=0.0)
    g.shade("""
float2 q = UV * 2 - 1;
float r = length(q), a = atan2(q.y, q.x);
float4 n = Texture2DSampleLevel(Noise, NoiseSampler, UV * 0.35 + Seed, 0);
float ray = Texture2DSampleLevel(Noise, NoiseSampler, float2(a * 0.35 + Seed, 0.2 + r * 0.05), 0).g;
float edge = r + (n.r - 0.5) * 0.55 + (ray - 0.6) * 0.7;
float age = Time - Born;
float3 c = float3(0.012, 0.012, 0.014);
Emit = 0; Rough = 0.85;
if (Kind < 0.5)
{
    float hole = smoothstep(0.34, 0.22, r + (n.r - 0.5) * 0.2), ring = smoothstep(0.85, 0.35, edge);
    Alpha = max(hole * 0.95, ring * 0.55);
    c = lerp(float3(0.30, 0.29, 0.28), c, hole);
    Emit = float3(1, 0.32, 0.06) * hole * 6 * exp(-age * 5);
}
else if (Kind < 1.5)
{
    Alpha = smoothstep(0.95, 0.25, edge) * 0.88;
    Emit = float3(0.12, 0.9, 0.5) * smoothstep(0.5, 0.0, edge) * n.b * 2.5 * exp(-age * 1.3);
}
else if (Kind < 2.5)
{
    Alpha = smoothstep(0.72, 0.52, edge) * 0.86;
    c = float3(0.055, 0.065, 0.012);
    Rough = 0.2;
    Emit = float3(0.55, 0.9, 0.08) * smoothstep(0.75, 0.55, edge) * (0.3 + n.b) * 1.2 * exp(-age * 0.5);
}
else if (Kind < 3.5)
{
    // What runs out of them glows faintly for a long time.
    Alpha = smoothstep(0.70, 0.55, edge) * 0.92;
    c = float3(0.036, 0.040, 0.008);
    Rough = 0.06;
    Emit = float3(0.42, 0.75, 0.10) * smoothstep(0.55, 0.0, edge) * n.b * (0.10 + 0.8 * exp(-age * 0.35));
}
else if (Kind < 4.5)
{
    // A step pressed into mud. Water stands in it.
    float2 p = q * float2(1.0, 2.3);
    float sole = smoothstep(0.80, 0.55, length(p) + (n.r - 0.5) * 0.35), rim = smoothstep(1.0, 0.8, length(p)) - sole;
    Alpha = max(sole * 0.85, rim * 0.35);
    c = lerp(float3(0.10, 0.08, 0.056), float3(0.016, 0.014, 0.010), sole);
    Rough = lerp(0.6, 0.07, sole);
}
else
{
    // The snail's trail behind the wet ones.
    Alpha = smoothstep(0.85, 0.35, abs(q.y) + (n.r - 0.5) * 0.8) * smoothstep(1.0, 0.7, abs(q.x)) * 0.6;
    c = float3(0.040, 0.046, 0.016);
    Rough = 0.05;
}
Alpha *= smoothstep(1.0, 0.9, r);
return c;""", [("Base", 3, MP.MP_BASE_COLOR), ("Rough", 1, MP.MP_ROUGHNESS), ("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Alpha", 1, MP.MP_OPACITY)])
    g.done()

    # Craft are over 300 m out. Scene fog would erase them, so they carry their own light and a fixed share of haze.
    g = Graph("M_Hull", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, use_translucency_vertex_fog=False)
    g.world().vertex().scalar(Haze=0.22)
    g.shade("""
float sun = saturate(dot(Up, normalize(float3(0.81, 0.51, 0.29))));
float sky = 0.5 + 0.5 * Up.z;
float3 lit = float3(0.030, 0.052, 0.058) * (0.5 + 1.6 * sky) + float3(0.42, 0.34, 0.26) * sun * 0.55;
Alpha = 1;
return lerp(lit * (0.7 + 0.5 * VC.g), float3(0.40, 0.42, 0.46), Haze);""", [("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Alpha", 1, MP.MP_OPACITY)])
    g.done()

    g = Graph("M_Sky", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, is_sky=True)
    g.feed("UV", g.node("TextureCoordinate")).texture("Sky", "T_Sky").weather("Dim", "Bolt").scalar(Light=1.0)
    g.shade("float3 c = Texture2DSampleLevel(Sky, SkySampler, UV, 0).rgb; float l = dot(c, float3(0.3, 0.59, 0.11)); c = lerp(c, l * float3(0.80, 1.0, 0.88), 0.35 + 0.4 * Dim); return (c * lerp(0.80, 0.26, Dim) + float3(0.5, 0.65, 0.85) * Bolt * (0.12 + 2 * l)) * Light;", [("Emit", 3, MP.MP_EMISSIVE_COLOR)])
    g.done()
    g = Graph("M_CloudLayer", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, use_translucency_vertex_fog=False)
    g.feed("UV", g.node("TextureCoordinate")).vertex().feed("Time", g.node("Time")).texture("Clouds", "T_Clouds").weather("Dim", "Bolt")
    g.color(Dark=unreal.LinearColor(0.10, 0.12, 0.16, 1), Bright=unreal.LinearColor(0.42, 0.44, 0.48, 1)).scalar(Cover=0.26)
    g.shade("""
float4 a = Texture2DSample(Clouds, CloudsSampler, UV + Time * float2(0.0011, 0.0005));
float4 b = Texture2DSample(Clouds, CloudsSampler, UV * 2.7 - Time * float2(0.0004, 0.0013));
Alpha = saturate(a.a * (0.45 + 0.75 * b.a) + Dim * 0.35) * VC.a * lerp(Cover, 0.9, Dim);
return lerp(Dark.rgb, Bright.rgb, saturate(a.r * 0.7 + b.r * 0.4 - 0.15)) * lerp(0.85, 0.34, Dim) * float3(0.92, 1, 0.94) + float3(0.6, 0.75, 1.0) * Bolt * b.a;
""", [("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Alpha", 1, MP.MP_OPACITY)])
    g.done()
    # Rain: streaks on nested tubes round the eye. Two layers each, and the tubes differ in size, so it has depth.
    g = Graph("M_Rain", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, disable_depth_test=False)
    g.feed("UV", g.node("TextureCoordinate")).feed("Time", g.node("Time")).weather("Bolt", "Dim").scalar(Amount=1.0, Size=6.0)
    g.feed("Soft", g.node("DepthFade", fade_distance_default=80.0))
    g.shade("""
float sum = 0;
for (int i = 0; i < 2; i++)
{
    float2 u = float2(UV.x * lerp(210, 460, saturate(Size / 26)) * (1 + 0.37 * i), UV.y * (2.2 + 0.4 * Size) + Time * (5.2 + i * 1.1) / (0.35 + Size * 0.05));
    u.x += UV.y * 5.0;
    float c = floor(u.x), h = frac(sin(c * 91.7 + i * 17.0 + Size) * 43758.5), h2 = frac(h * 71.3);
    float y = frac(u.y + h * 7.0), x = frac(u.x) - 0.5;
    float len = lerp(0.16, 0.50, h2);
    sum += step(h2, Amount * 0.95) * smoothstep(0.5, 0.08, abs(x)) * smoothstep(0, 0.02, y) * smoothstep(len, len * 0.35, y) * lerp(0.4, 1, frac(h * 13.7));
}
float ends = smoothstep(0, 0.22, UV.y) * smoothstep(1, 0.8, UV.y);
Alpha = saturate(sum * ends * Soft * (0.25 + 0.75 * Amount) * (0.27 + 0.5 * Bolt));
return float3(0.50, 0.56, 0.58) * lerp(0.75, 0.42, Dim) + Bolt;""", [("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Alpha", 1, MP.MP_OPACITY)])
    g.done()

    # What lightning shows far out: a dark shape cut from a white sky, with the haze thickening round its feet.
    g = Graph("M_FarShape", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, use_translucency_vertex_fog=False)
    g.world()
    g.shade("""
Alpha = lerp(0.35, 0.94, smoothstep(0, 1100, P.z));
return float3(0.014, 0.020, 0.024);""", [("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Alpha", 1, MP.MP_OPACITY)])
    g.done()

    g = Graph("M_Splash", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, used_with_instanced_static_meshes=True)
    g.feed("UV", g.node("TextureCoordinate")).weather("Bolt", "Dim")
    for i, k in enumerate(("R", "G", "B", "A", "Pick")):
        g.feed(k, g.node("PerInstanceCustomData", data_index=i, const_default_value=0.5))
    g.shade("""
float2 q = float2(UV.x * 2 - 1, 1 - UV.y);
float crown = 0;
for (int i = 0; i < 7; i++)
{
    float h = frac(sin((i + Pick * 91) * 12.99) * 43758.5), a = lerp(-1.0, 1.0, (i + 0.5) / 7.0);
    float2 tip = float2(a * (0.55 + 0.3 * h), 0.30 + 0.6 * h * (1 - a * a * 0.6));
    float t = saturate(dot(q, tip) / dot(tip, tip));
    crown += smoothstep(0.10, 0.02, length(q - tip * t)) * (0.25 + 0.75 * t) + smoothstep(0.13, 0.05, length(q - tip));
}
Alpha = saturate(crown) * A * 0.45;
return float3(R, G, B) * lerp(1, 0.5, Dim) + Bolt * 0.6;""", [("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Alpha", 1, MP.MP_OPACITY)])
    g.done()

    # Strands of slime and the skin of an egg: thin, clear and very shiny.
    g = Graph("M_Slime", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    fres = g.node("Fresnel", exponent=2.0, base_reflect_fraction=0.08)
    g.vertex().feed("Fres", fres).feed("UV", g.node("TextureCoordinate")).feed("Time", g.node("Time")).texture("Mask", "T_Shell_M").color(Color=unreal.LinearColor(0.30, 0.36, 0.11, 1)).scalar(Body=0.22, Roughness=0.04)
    g.shade("""
float4 k = Texture2DSample(Mask, MaskSampler, UV * float2(0.7, 0.25) - float2(0, Time * 0.03));
Alpha = saturate(Body * (0.5 + k.r) + Fres * 0.65);
Rough = Roughness;
Emit = Color.rgb * (0.02 + 0.05 * k.b + 0.05 * Fres);
return Color.rgb * (0.35 + 0.5 * k.r);""", [("Base", 3, MP.MP_BASE_COLOR), ("Rough", 1, MP.MP_ROUGHNESS), ("Emit", 3, MP.MP_EMISSIVE_COLOR), ("Alpha", 1, MP.MP_OPACITY)])
    slime = g.done()
    instance("M_EggSkin", slime, dict(Body=0.55, Roughness=0.08), dict(Color=unreal.LinearColor(0.42, 0.33, 0.14, 1)))

    # Water and dirt on the visor. The picture behind each drop bends.
    g = Graph("M_VisorWet", material_domain=unreal.MaterialDomain.MD_POST_PROCESS)
    scene = g.node("SceneTexture")
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    g.feed("UV", g.node("TextureCoordinate")).feed("Scene", scene).feed("Time", g.node("Time")).texture("Noise", "T_Rock_M").scalar(Water=0.0, Dirt=0.0, Slime=0.0)
    g.shade("""
float2 v = GetDefaultSceneTextureUV(Parameters, 14);
float2 aspect = float2(View.ViewSizeAndInvSize.x * View.ViewSizeAndInvSize.w, 1);
float2 vu = (v - View.ViewRectMin.xy * View.BufferSizeAndInvSize.zw) / (View.ViewSizeAndInvSize.xy * View.BufferSizeAndInvSize.zw);
float2 bend = 0; float shine = 0;
for (int i = 0; i < 3; i++)
{
    float scale = i == 0 ? 7 : i == 1 ? 12 : 22;
    float2 u = vu * aspect * scale * float2(1, 0.62) + i * 3.7;
    float col = floor(u.x), hc = frac(sin(col * 41.3 + i * 7.7) * 43758.5);
    // The large ones run down in jerks. The small ones sit until they dry.
    if (i < 2) { float t = Time * (0.10 + 0.22 * hc); u.y -= (t + 0.35 * sin(t * 5.1 + hc * 9)) * 1.3; }
    float2 c = floor(u), f = frac(u) - 0.5;
    float h = frac(sin(dot(c, float2(127.1, 311.7)) + i) * 43758.5), h2 = frac(h * 91.7);
    float2 o = f - (float2(h, h2) - 0.5) * 0.55;
    o.y *= 0.8;
    float live = i < 2 ? step(h2, Water * 0.36) : step(h2, Water * 0.5) * saturate(sin(frac(Time * 0.11 + h) * 3.14) * 3);
    float size = lerp(0.07, 0.20, frac(h * 17.3));
    float d = length(o), in1 = smoothstep(size, size * 0.72, d) * live;
    bend += o / max(size, 0.01) * in1 * (0.028 - 0.007 * i);
    shine += in1 * smoothstep(0.35, 0.9, dot(normalize(o + 1e-4), float2(-0.5, -0.85))) * smoothstep(size * 0.3, size * 0.8, d);
    if (i < 2) { float trail = smoothstep(size * 0.55, 0, abs(f.x - (h - 0.5) * 0.55)) * smoothstep(-0.1, 0.45, -(o.y)) * live; bend.x += trail * 0.004 * sin(u.y * 40); }
}
float2 at = v + bend * View.ViewSizeAndInvSize.xy * View.BufferSizeAndInvSize.zw;
float2 lo = View.ViewRectMin.xy * View.BufferSizeAndInvSize.zw, hi = lo + View.ViewSizeAndInvSize.xy * View.BufferSizeAndInvSize.zw;
float3 c0 = SceneTextureLookup(clamp(at, lo + 0.001, hi - 0.001), 14, false).rgb;
c0 += shine * 0.10 * (0.2 + c0);
// Mud sits at the rim of the glass and never quite reaches the middle.
float2 e = abs(vu * 2 - 1);
float rim = pow(max(e.x * 0.95, e.y), 2.2);
float4 n = Texture2DSampleLevel(Noise, NoiseSampler, vu * aspect * 1.1, 0), n2 = Texture2DSampleLevel(Noise, NoiseSampler, vu * aspect * 4.3 + 0.4, 0);
float spot = smoothstep(1.06 - Dirt * 0.55, 1.22 - Dirt * 0.55, rim * 0.62 + n.r * 0.55 + n2.r * 0.22) * step(0.01, Dirt);
c0 = lerp(c0, c0 * 0.22 + float3(0.012, 0.009, 0.006), spot * 0.85);
float goo = smoothstep(1.10 - Slime * 0.7, 1.32 - Slime * 0.7, rim * 0.5 + n.b * 0.8 + n2.g * 0.3) * step(0.01, Slime);
return lerp(c0, c0 * float3(0.75, 0.95, 0.35) + float3(0.02, 0.035, 0.0), goo * 0.7);""", [("Emit", 3, MP.MP_EMISSIVE_COLOR)])
    g.done()
    unreal.log("RFE_CONTENT materials")


def meshes():
    # Large still things use Nanite. Held, moving and see-through things do not.
    nanite = {"SM_Bunker", "SM_Causeway", "SM_Trench", "SM_Cover", "SM_Salt", "SM_Rock", "SM_RockFar", "SM_Rubble", "SM_Peaks", "SM_Rack", "SM_Switch",
              "SM_Barracks", "SM_Wreck", "SM_Locker", "SM_Sandbags", "SM_StriderHull", "SM_AnchorHull", "SM_SkiffHull", "SM_SkiffRing", "SM_LethariPilot"}
    solid = {"SM_Rock", "SM_RockFar", "SM_Dune"}
    # RFE_ONLY=SM_Skirl,SM_Rock redoes just those.
    only = ONLY
    made = 0
    for f in sorted(os.listdir(ART)):
        name = f[:-8]
        if not f.endswith(".rfemesh") or (only and name not in only):
            continue
        path = "/Game/Art/" + name
        mesh = library.load_asset(path) if library.does_asset_exist(path) else assets.create_asset(name, "/Game/Art", unreal.StaticMesh, None)
        if unreal.RFEArt.build_mesh(mesh, os.path.join(ART, f), name in nanite, name in solid):
            library.save_asset(path, False)
            made += 1
        else:
            unreal.log_error("RFE_CONTENT failed mesh " + name)
    unreal.log("RFE_CONTENT meshes %d" % made)


def low(samples, cutoff):
    a = 1 - math.exp(-2 * math.pi * cutoff / RATE)
    y, out = 0.0, []
    for x in samples:
        y += a * (x - y)
        out.append(y)
    return out


def high(samples, cutoff):
    return [x - y for x, y in zip(samples, low(samples, cutoff))]


def noise(seconds):
    return [random.uniform(-1, 1) for _ in range(int(RATE * seconds))]


def shape(samples, attack, decay):
    return [x * min(1, i / RATE / max(attack, 1e-5)) * math.exp(-i / RATE / decay) for i, x in enumerate(samples)]


def tone(seconds, start, end, decay, wobble=0.0):
    out, phase = [], 0.0
    n = int(RATE * seconds)
    for i in range(n):
        t = i / n
        f = start * (end / start) ** t * (1 + wobble * math.sin(2 * math.pi * 23 * i / RATE))
        phase += 2 * math.pi * f / RATE
        out.append(math.sin(phase) * math.exp(-i / RATE / decay))
    return out


def mix(*layers):
    n = max(len(s) + int(at * RATE) for s, _, at in layers)
    out = [0.0] * n
    for samples, gain, at in layers:
        o = int(at * RATE)
        for i, x in enumerate(samples):
            out[o + i] += x * gain
    return out


def loop(samples, fade=0.15):
    n = int(RATE * fade)
    body = samples[:-n]
    for i in range(n):
        k = i / n
        body[i] = body[i] * math.sqrt(k) + samples[len(samples) - n + i] * math.sqrt(1 - k)
    return body


def click(freq, decay=0.012):
    return mix((shape(noise(0.05), 0.0002, 0.004), 0.7, 0), (tone(0.08, freq, freq * 0.8, decay), 0.6, 0))


def sounds():
    hiss = lambda s, d, c: shape(high(noise(s), c), 0.004, d)
    thud = lambda s, d, c: shape(low(noise(s), c), 0.001, d)
    yield "S_Shot", mix((shape(noise(0.12), 0.0002, 0.012), 0.9, 0), (thud(0.35, 0.06, 1400), 1.6, 0), (tone(0.2, 170, 48, 0.05), 1.1, 0), (thud(0.5, 0.16, 500), 0.8, 0.02), (click(2600), 0.18, 0.045)), 0.95
    yield "S_Dry", mix((click(1800), 1, 0)), 0.5
    # Magazine out, fresh one home, bolt back and forward. Timed to the 1.5 second reload.
    yield "S_Reload", mix((click(900, 0.02), 0.8, 0.22), (thud(0.12, 0.03, 900), 0.8, 0.24), (click(700, 0.02), 1.0, 1.07), (thud(0.15, 0.04, 700), 1.2, 1.09), (click(1500, 0.02), 0.9, 1.31), (click(1100, 0.02), 0.9, 1.39)), 0.7
    yield "S_Jump", mix((shape(low(noise(0.2), 900), 0.02, 0.05), 1.0, 0), (thud(0.1, 0.025, 320), 1.0, 0)), 0.4
    yield "S_Shrug", mix((tone(0.3, 980, 940, 0.08), 0.5, 0), (tone(0.3, 1470, 1450, 0.05), 0.3, 0), (thud(0.1, 0.02, 1600), 0.8, 0)), 0.55
    yield "S_Resupply", mix((click(1000, 0.03), 0.8, 0), (click(1250, 0.03), 0.8, 0.09), (tone(0.35, 620, 620, 0.1), 0.35, 0.16), (tone(0.4, 930, 930, 0.12), 0.35, 0.22)), 0.5
    yield "S_Case", mix((tone(0.18, 4100, 4050, 0.03), 0.6, 0), (tone(0.14, 6300, 6250, 0.02), 0.4, 0.004), (click(2800), 0.3, 0)), 0.4
    yield "S_Crust", mix((shape(low(high(noise(0.9), 300), 2600), 0.02, 0.22), 1.0, 0), (thud(0.6, 0.14, 200), 1.8, 0), *[(click(random.uniform(500, 1600), 0.02), 0.5, random.uniform(0, 0.6)) for _ in range(14)]), 0.8
    yield "S_HitBody", mix((thud(0.09, 0.02, 1800), 1.0, 0), (tone(0.07, 420, 260, 0.02), 0.6, 0)), 0.6
    yield "S_HitHinge", mix((tone(0.35, 1320, 1290, 0.09), 0.7, 0), (tone(0.35, 2090, 2070, 0.06), 0.4, 0), (thud(0.08, 0.015, 3000), 0.8, 0)), 0.7
    yield "S_Break", mix((thud(0.4, 0.09, 900), 1.2, 0), (tone(0.5, 900, 180, 0.12, 0.08), 0.5, 0.01), *[(click(random.uniform(1200, 3200), 0.02), 0.35, random.uniform(0.02, 0.3)) for _ in range(9)]), 0.8
    yield "S_Impact", mix((thud(0.15, 0.03, 2600), 1.0, 0), (click(1700), 0.3, 0)), 0.6
    # Mud: the sole goes in with a slap and comes out with a suck.
    yield "S_StepSalt", mix((shape(low(high(noise(0.2), 250), 2300), 0.005, 0.035), 1.0, 0), (thud(0.12, 0.03, 240), 1.8, 0), (shape(tone(0.10, 230, 620, 0.06, 0.2), 0.03, 0.03), 0.5, 0.09), (shape(low(high(noise(0.12), 600), 2600), 0.03, 0.03), 0.5, 0.10)), 0.55
    yield "S_StepDeck", mix((tone(0.3, 210, 190, 0.05), 0.6, 0), (tone(0.3, 517, 505, 0.035), 0.3, 0), (thud(0.1, 0.02, 900), 1.0, 0)), 0.6
    yield "S_Land", mix((thud(0.25, 0.06, 420), 1.6, 0), (hiss(0.15, 0.03, 1500), 0.3, 0)), 0.7
    yield "S_Slide", shape(low(high(noise(0.85), 500), 3600), 0.03, 0.32), 0.6
    yield "S_Vault", mix((shape(low(noise(0.3), 1300), 0.05, 0.09), 1.0, 0), (thud(0.12, 0.03, 700), 1.2, 0.05), (thud(0.14, 0.04, 380), 1.6, 0.3)), 0.6
    yield "S_SpikeWarn", mix((tone(0.75, 340, 880, 2.0, 0.03), 0.6, 0), (tone(0.75, 510, 1330, 2.0, 0.02), 0.3, 0)), 0.6
    yield "S_SpikeFire", mix((tone(0.25, 1500, 260, 0.07), 0.8, 0), (shape(high(noise(0.2), 1200), 0.001, 0.04), 0.7, 0)), 0.8
    yield "S_SpikePass", shape(low(high(noise(0.3), 1500), 6500), 0.05, 0.06), 0.7
    yield "S_SpikeHit", mix((thud(0.25, 0.05, 1500), 1.3, 0), (tone(0.4, 760, 730, 0.1), 0.4, 0)), 0.85
    yield "S_Hurt", mix((thud(0.3, 0.07, 500), 1.8, 0), (tone(0.25, 120, 60, 0.08), 1.0, 0), (shape(noise(0.06), 0.001, 0.012), 0.5, 0)), 0.9
    yield "S_Down", mix((tone(1.3, 190, 42, 0.5), 1.0, 0), (thud(0.6, 0.16, 300), 1.6, 0.1)), 0.8
    yield "S_Vent", shape(high(noise(0.9), 1900), 0.02, 0.28), 0.6
    yield "S_Overheat", mix(*[(tone(0.13, 880, 860, 0.08), 0.7, i * 0.15) for i in range(3)], (hiss(0.6, 0.16, 1500), 0.5, 0)), 0.7
    yield "S_Deny", mix((tone(0.12, 220, 200, 0.05), 1, 0), (tone(0.16, 165, 150, 0.06), 1, 0.13)), 0.6
    yield "S_Equip", mix((click(700, 0.03), 1, 0), (thud(0.15, 0.04, 800), 1.1, 0.02), (click(1300, 0.03), 0.8, 0.14)), 0.6
    yield "S_Brace", mix((thud(0.3, 0.07, 600), 1.6, 0), (tone(0.6, 320, 312, 0.14), 0.6, 0), (tone(0.6, 847, 830, 0.09), 0.3, 0)), 0.85
    yield "S_Seal", mix((tone(0.9, 440, 440, 0.3), 0.5, 0), (tone(0.9, 660, 660, 0.3), 0.4, 0.09), (thud(0.2, 0.05, 700), 1.0, 0)), 0.7
    rumble, crackle = low(noise(2.2), 420), high(low(noise(2.2), 3800), 700)
    yield "S_FlameLoop", loop([a * 2.4 + b * 0.5 * (1 + 0.3 * math.sin(i / 900)) for i, (a, b) in enumerate(zip(rumble, crackle))]), 0.75
    # The siege.
    clank = lambda f, d: mix((tone(d * 4, f, f * 0.985, d), 0.6, 0), (tone(d * 3, f * 2.31, f * 2.27, d * 0.6), 0.35, 0), (tone(d * 2, f * 3.87, f * 3.8, d * 0.4), 0.2, 0))
    yield "S_Claw", mix((shape(low(high(noise(0.3), 1400), 6000), 0.02, 0.06), 1.0, 0), (clank(410, 0.05), 0.8, 0.03), (thud(0.2, 0.05, 700), 1.0, 0.02)), 0.75
    yield "S_Leap", mix((tone(0.35, 240, 620, 0.2, 0.09), 0.7, 0), (shape(high(noise(0.3), 900), 0.05, 0.08), 0.6, 0)), 0.7
    yield "S_Spray", mix((shape(low(high(noise(0.7), 700), 3600), 0.03, 0.22), 1.0, 0), (tone(0.5, 210, 90, 0.2, 0.12), 0.5, 0)), 0.75
    yield "S_Lob", mix((tone(0.4, 130, 330, 0.16, 0.05), 0.9, 0), (thud(0.25, 0.06, 500), 1.2, 0.02)), 0.8
    yield "S_Splash", mix((shape(low(noise(0.5), 2200), 0.004, 0.10), 1.2, 0), (shape(high(noise(0.9), 3000), 0.05, 0.35), 0.35, 0.04)), 0.7
    yield "S_Grind", mix((shape(low(noise(1.4), 900), 0.25, 0.7), 1.5, 0), (tone(1.3, 74, 58, 0.9, 0.18), 1.0, 0), (thud(0.6, 0.14, 420), 2.6, 1.0), (clank(150, 0.16), 1.0, 1.0)), 0.95
    yield "S_Needle", mix((tone(0.18, 2600, 1500, 0.05), 0.7, 0), (shape(high(noise(0.12), 3000), 0.001, 0.02), 0.6, 0)), 0.6
    yield "S_Hush", shape(low(low(noise(2.4), 300), 300), 0.9, 1.1), 0.7
    yield "S_Bolt", mix((tone(0.3, 1250, 430, 0.07, 0.02), 0.8, 0), (tone(0.35, 1880, 620, 0.05), 0.4, 0), (thud(0.12, 0.03, 1200), 0.9, 0)), 0.7
    yield "S_BoltHit", mix((clank(720, 0.05), 0.7, 0), (shape(high(noise(0.2), 2400), 0.001, 0.04), 0.7, 0)), 0.6
    yield "S_Charge", mix((tone(1.2, 180, 720, 2.0, 0.01), 0.5, 0), (tone(1.2, 271, 1083, 2.0, 0.01), 0.3, 0)), 0.55
    yield "S_Mortar", mix((thud(1.0, 0.22, 300), 2.6, 0), (clank(98, 0.3), 1.2, 0), (tone(0.7, 90, 34, 0.25), 1.4, 0)), 0.95
    yield "S_Blast", mix((thud(1.4, 0.3, 420), 2.8, 0), (shape(noise(0.3), 0.0005, 0.05), 1.0, 0), (tone(0.9, 70, 28, 0.3), 1.5, 0), (clank(530, 0.12), 0.4, 0.02)), 0.95
    yield "S_Beam", mix((tone(0.7, 920, 880, 0.6, 0.03), 0.5, 0), (tone(0.7, 1384, 1330, 0.6, 0.05), 0.4, 0), (shape(high(noise(0.7), 2500), 0.05, 0.4), 0.3, 0)), 0.55
    yield "S_Shell", mix((clank(330, 0.10), 0.8, 0), (clank(495, 0.08), 0.6, 0.06), (clank(660, 0.08), 0.5, 0.12)), 0.6
    yield "S_Drop", mix((tone(1.4, 1400, 160, 2.0), 0.35, 0), (shape(low(noise(1.4), 1500), 1.0, 2.0), 0.7, 0), (thud(1.0, 0.22, 340), 3.2, 1.38), (clank(120, 0.3), 1.2, 1.38)), 0.95
    yield "S_ShieldHit", mix((tone(0.6, 740, 725, 0.16), 0.5, 0), (tone(0.6, 1112, 1090, 0.12), 0.4, 0), (thud(0.2, 0.04, 900), 0.8, 0)), 0.6
    yield "S_ShieldDown", mix((tone(1.2, 740, 190, 0.5), 0.6, 0), (tone(1.2, 1112, 280, 0.4), 0.4, 0), (thud(0.4, 0.1, 700), 1.2, 0)), 0.8
    yield "S_Crack", mix((thud(0.5, 0.1, 800), 1.8, 0), (clank(240, 0.12), 0.8, 0.01), *[(click(random.uniform(400, 1500), 0.02), 0.4, random.uniform(0.03, 0.4)) for _ in range(9)]), 0.85
    yield "S_Alarm", mix(*[(mix((tone(0.34, 587, 587, 0.5), 0.6, 0), (tone(0.34, 440, 440, 0.5), 0.6, 0.36)), 1.0, i * 0.76) for i in range(2)]), 0.6
    yield "S_Collapse", mix((thud(3.0, 0.8, 260), 3.2, 0), (shape(low(noise(2.6), 1500), 0.3, 0.8), 1.2, 0.1), (tone(2.2, 82, 24, 0.9), 1.6, 0), *[(clank(random.uniform(90, 420), 0.18), 0.7, random.uniform(0, 1.4)) for _ in range(8)]), 1.0
    yield "S_Rebuilt", mix((clank(196, 0.4), 0.8, 0), (tone(1.4, 293.7, 293.7, 0.5), 0.5, 0.1), (tone(1.4, 440, 440, 0.5), 0.5, 0.26), (tone(1.4, 587.3, 587.3, 0.6), 0.5, 0.42)), 0.8
    yield "S_Ready", mix((tone(0.7, 587.3, 587.3, 0.2), 0.6, 0), (tone(0.7, 880, 880, 0.2), 0.6, 0.14), (tone(1.0, 1174.7, 1174.7, 0.35), 0.5, 0.28)), 0.6
    yield "S_Pick", mix((tone(0.10, 880, 880, 0.05), 0.7, 0), (click(1900), 0.3, 0)), 0.45
    yield "S_Order", mix((tone(0.12, 660, 660, 0.06), 0.7, 0), (tone(0.18, 990, 990, 0.08), 0.7, 0.10), (shape(high(noise(0.06), 2500), 0.001, 0.02), 0.4, 0.26)), 0.5
    yield "S_HornSwarm", mix(*[(tone(3.0, f, f * 1.12, 1.6, 0.05), g, 0) for f, g in ((73, 0.8), (110, 0.6), (147, 0.4), (221, 0.25))], (shape(low(noise(3.0), 700), 0.6, 1.2), 0.8, 0)), 0.85
    yield "S_HornLethari", mix(*[(tone(3.2, f, f, 1.5), g, at) for f, g, at in ((146.8, 0.8, 0), (220, 0.6, 0.25), (311, 0.45, 0.5), (622, 0.2, 0.75))], (clank(98, 0.6), 0.8, 0)), 0.8

    # Fourth iteration.
    yield "S_Kill", mix((tone(0.16, 1240, 1220, 0.04), 0.5, 0), (tone(0.22, 1860, 1850, 0.06), 0.5, 0.05), (thud(0.12, 0.03, 700), 0.9, 0)), 0.5
    yield "S_Throw", mix((shape(low(high(noise(0.3), 500), 3200), 0.05, 0.08), 0.9, 0), (click(2100, 0.015), 0.35, 0.0)), 0.5
    yield "S_Grenade", mix((shape(noise(0.25), 0.0004, 0.03), 1.1, 0), (thud(1.1, 0.2, 600), 2.6, 0), (tone(0.7, 95, 32, 0.2), 1.5, 0), (thud(1.6, 0.5, 220), 1.2, 0.05)), 0.95
    yield "S_PeekUp", mix((shape(low(high(noise(0.42), 350), 2400), 0.16, 0.10), 1.0, 0), (click(760, 0.02), 0.25, 0.34)), 0.35
    yield "S_PeekDown", mix((shape(low(high(noise(0.3), 250), 1700), 0.06, 0.08), 1.0, 0), (thud(0.12, 0.03, 380), 0.8, 0.16)), 0.35
    yield "S_Splat", mix((shape(low(noise(0.7), 1100), 0.003, 0.13), 1.5, 0), (thud(0.4, 0.08, 300), 1.6, 0), *[(shape(low(high(noise(0.09), 400), 2600), 0.004, 0.02), 0.5, random.uniform(0.08, 0.75)) for _ in range(16)]), 0.85
    yield "S_Heart", mix((tone(0.22, 74, 46, 0.07), 1.0, 0), (thud(0.12, 0.03, 180), 0.8, 0), (tone(0.22, 66, 42, 0.07), 0.8, 0.24)), 0.7
    yield "S_Tick", mix((tone(0.09, 760, 750, 0.03), 0.7, 0), (click(1500, 0.01), 0.3, 0)), 0.4
    yield "S_Cannon", mix((shape(noise(0.5), 0.0003, 0.045), 1.5, 0), (thud(3.6, 0.9, 260), 3.4, 0), (tone(2.8, 62, 21, 0.9), 2.4, 0), (tone(1.2, 130, 38, 0.25), 1.4, 0), (shape(low(noise(3.6), 900), 0.02, 1.1), 0.8, 0.12), (clank(210, 0.5), 0.5, 0.30), (shape(low(noise(2.4), 400), 0.4, 0.8), 1.0, 0.7)), 0.98
    yield "S_CannonHit", mix((shape(noise(0.35), 0.0004, 0.05), 1.0, 0), (thud(2.4, 0.6, 320), 3.0, 0), (tone(1.6, 78, 24, 0.5), 2.0, 0), *[(click(random.uniform(400, 1500), 0.02), 0.3, random.uniform(0.3, 1.8)) for _ in range(22)]), 0.95
    yield "S_CannonLoad", mix((clank(180, 0.12), 0.9, 0), (thud(0.4, 0.1, 500), 1.2, 0.02), (clank(260, 0.1), 0.7, 0.42), (tone(0.5, 120, 210, 0.3), 0.35, 0.45)), 0.55
    yield "S_CannonUnfold", mix(*[(clank(f, 0.2), 0.9, at) for f, at in ((150, 0), (190, 0.55), (170, 0.95), (120, 1.7))], (shape(low(noise(2.2), 700), 0.2, 0.9), 0.9, 0), (thud(1.0, 0.25, 220), 3.0, 1.7)), 0.85
    air = low(noise(9.0), 260)
    swell = [math.exp(-((i / RATE - 5.6) / 2.6) ** 2) for i in range(len(air))]
    yield "S_Airship", mix(([a * s * 3.2 * (1 + 0.25 * math.sin(2 * math.pi * 11 * i / RATE)) for i, (a, s) in enumerate(zip(air, swell))], 1, 0), *[(shape(tone(1.3, f, f * 0.99, 2.0), 0.08, 1.0), 0.5, at) for at in (0.0, 1.5) for f in (146.8, 220.0, 293.7)]), 0.9

    # Fifth iteration: mud, rain and what is in it. Wet sounds are many small bursts, each with its own pitch.
    def wet(seconds, count, low_f=300, high_f=1900, spread=1.0):
        return mix((shape(low(noise(seconds), 900), 0.01, seconds * 0.3), 0.6, 0), *[(shape(tone(0.07, f, f * random.uniform(0.5, 1.9), 0.03, 0.3), 0.008, 0.02), random.uniform(0.2, 0.7), random.uniform(0, seconds * 0.8 * spread)) for f in (random.uniform(low_f, high_f) for _ in range(count))],
                   *[(shape(low(high(noise(0.08), 500), 3000), 0.006, 0.02), random.uniform(0.2, 0.6), random.uniform(0, seconds * 0.8 * spread)) for _ in range(count)])

    def throat(seconds, start, end, rough=31.0, wet_part=0.35, attack=0.08):
        """A voice: a buzzing pitch through two moving resonances, with a rattle on top."""
        n, phase, y1, y2, v1, v2, out = int(RATE * seconds), 0.0, 0.0, 0.0, 0.0, 0.0, []
        for i in range(n):
            t = i / n
            f = start * (end / start) ** t * (1 + 0.07 * math.sin(2 * math.pi * 5.3 * i / RATE) + 0.05 * random.uniform(-1, 1))
            phase = (phase + f / RATE) % 1.0
            x = (1 - 2 * phase) * (0.6 + 0.4 * math.sin(2 * math.pi * rough * i / RATE)) + random.uniform(-1, 1) * wet_part
            env = min(1, t / attack) * (1 - t) ** 0.7
            for k, (c, q) in enumerate(((f * 4.5 * (1 + 0.6 * math.sin(math.pi * t)), 0.10), (f * 11 * (1 + 0.3 * t), 0.14))):
                w = 2 * math.sin(math.pi * min(c, 9000) / RATE)
                if k == 0:
                    v1 += w * (x - y1 - q * 2 * v1); y1 += w * v1
                else:
                    v2 += w * (x - y2 - q * 2 * v2); y2 += w * v2
            out.append((y1 * 0.7 + y2 * 0.4 + x * 0.12) * env)
        return out

    drops = lambda seconds, per: mix(([0.0] * int(RATE * seconds), 1, 0), *[(shape(tone(0.03, f, f * 1.25, 0.008), 0.001, 0.008), random.uniform(0.05, 0.5), random.uniform(0, seconds - 0.05)) for f in (random.uniform(700, 3800) for _ in range(int(seconds * per)))])
    yield "S_Rain", loop([a * 0.42 + b * 1.7 + c * 0.5 for a, b, c in zip(high(low(noise(6.4), 6500), 900), low(noise(6.4), 420), drops(6.4, 240))], 0.4), 0.55
    yield "S_RainRoof", loop([a * 2.6 + c * 0.5 for a, c in zip(low(noise(6.4), 700), low(drops(6.4, 330), 1500))], 0.4), 0.6
    roll = lambda s, c: low(low(noise(s), c), c)
    yield "S_Thunder", mix(*[(shape(roll(4.2, 190), 0.25, random.uniform(0.5, 1.2)), random.uniform(1.5, 3.6), at) for at in (0, 0.5, 1.1, 1.9, 2.6)]), 0.85
    yield "S_ThunderNear", mix((shape(noise(0.5), 0.0004, 0.05), 1.3, 0), (shape(high(noise(0.7), 1500), 0.002, 0.10), 0.8, 0.06), *[(shape(roll(4.0, 260), 0.01 + 0.1 * at, random.uniform(0.5, 1.1)), 4.2, at) for at in (0, 0.3, 0.9, 1.7)]), 1.0
    yield "S_Flare", mix((thud(0.3, 0.06, 800), 1.8, 0), (shape(high(noise(1.8), 1200), 0.05, 0.6), 0.6, 0.02), (tone(1.5, 600, 1500, 0.8, 0.02), 0.14, 0.05)), 0.7
    yield "S_FlarePop", mix((shape(noise(0.2), 0.0004, 0.02), 1, 0), (thud(0.6, 0.12, 500), 1.6, 0), (shape(high(low(noise(3.6), 5200), 1700), 0.1, 1.4), 0.35, 0.05)), 0.6
    yield "S_Missile", mix((shape(noise(0.3), 0.0006, 0.04), 1.0, 0), (thud(0.6, 0.15, 500), 2.0, 0), (shape(low(high(noise(1.7), 300), 3600), 0.05, 0.5), 1.0, 0.03), (tone(1.4, 420, 210, 0.5, 0.04), 0.25, 0.04)), 0.85
    yield "S_MountShot", mix((shape(noise(0.12), 0.0002, 0.016), 1.0, 0), (thud(0.4, 0.075, 1000), 2.2, 0), (tone(0.24, 128, 38, 0.06), 1.5, 0), (clank(320, 0.03), 0.18, 0.02)), 0.95
    yield "S_BeltOut", mix((click(1500), 1, 0), (click(1300), 0.7, 0.07), (clank(240, 0.08), 0.9, 0.16), (thud(0.3, 0.06, 700), 1.2, 0.17), (hiss(0.8, 0.25, 1700), 0.5, 0.2)), 0.7
    yield "S_BeltReady", mix((clank(300, 0.05), 0.8, 0), (click(900, 0.02), 1.0, 0.09), (click(1400, 0.02), 1.0, 0.17), (thud(0.14, 0.03, 900), 1.2, 0.17)), 0.65
    yield "S_CannonLand", mix((thud(1.4, 0.25, 260), 3.4, 0), (clank(110, 0.3), 1.0, 0.01), (clank(172, 0.2), 0.6, 0.08), (wet(0.9, 14), 0.7, 0.04), (hiss(1.4, 0.4, 1500), 0.4, 0.25)), 0.95
    yield "S_Hiss", mix((shape(high(low(noise(1.1), 7500), 2200), 0.03, 0.35), 1, 0), (shape(low(noise(0.8), 800), 0.05, 0.2), 0.5, 0)), 0.5
    yield "S_Burst", mix((thud(0.7, 0.12, 380), 2.6, 0), (wet(1.2, 34, 160, 1300), 1.3, 0), (shape(low(noise(0.9), 1500), 0.003, 0.16), 1.4, 0)), 0.95
    yield "S_Shrike", mix((throat(0.9, 620, 1250, 47, 0.5, 0.05), 1.0, 0), (throat(0.6, 940, 520, 61, 0.6), 0.6, 0.25)), 0.75
    yield "S_Sliver", mix((throat(1.5, 170, 95, 23, 0.9, 0.3), 1.0, 0), (wet(1.3, 9, 900, 2600), 0.35, 0.1), (shape(high(noise(1.4), 2600), 0.4, 0.5), 0.25, 0)), 0.7
    yield "S_Nest", mix((throat(2.4, 62, 48, 13, 0.5, 0.3), 1.2, 0), (wet(2.2, 30, 140, 900), 0.9, 0.1), (thud(0.9, 0.3, 160), 2.0, 0.2)), 0.8
    yield "S_GlutRoar", mix((throat(3.4, 58, 41, 17, 0.55, 0.10), 1.5, 0), (throat(3.0, 131, 74, 29, 0.7, 0.14), 0.9, 0.08), (throat(2.4, 390, 170, 41, 0.9, 0.10), 0.35, 0.15), (shape(low(noise(3.4), 160), 0.2, 1.6), 3.0, 0), (wet(2.8, 22, 160, 900), 0.3, 0.4)), 1.0
    yield "S_GlutRetch", mix((throat(1.7, 84, 190, 27, 0.9, 0.5), 1.1, 0), (wet(1.6, 40, 170, 1500), 1.0, 0.25), (thud(0.6, 0.15, 260), 1.6, 1.1)), 0.9
    yield "S_GlutGrunt", mix((throat(0.9, 76, 52, 21, 0.6, 0.06), 1.2, 0), (wet(0.7, 8, 200, 900), 0.4, 0.05)), 0.85
    yield "S_GlutStep", mix((thud(1.0, 0.2, 140), 3.6, 0), (wet(0.7, 16, 180, 1100), 0.6, 0.03)), 0.85
    yield "S_GlutStamp", mix((thud(1.8, 0.4, 190), 4.0, 0), (tone(1.1, 66, 24, 0.35), 2.0, 0), (wet(1.4, 34, 160, 1300), 0.9, 0.04), (shape(noise(0.2), 0.0005, 0.02), 0.5, 0)), 1.0
    yield "S_GlutDie", mix((throat(4.6, 78, 27, 15, 0.7, 0.05), 1.6, 0), (throat(3.6, 260, 60, 33, 0.9, 0.05), 0.7, 0.1), (wet(4.6, 90, 130, 1200), 1.0, 0.8), (thud(1.8, 0.5, 170), 4.0, 3.2), (shape(low(noise(2.0), 1300), 0.02, 0.4), 1.0, 3.2)), 1.0

    arc = high(noise(1.6), 2200)
    gate = low([1.0 if random.random() < 0.55 else 0.15 for _ in range(len(arc) // 220 + 1) for _ in range(220)], 900)
    yield "S_Flyby", flyby(), 0.6
    yield "S_WeldLoop", loop([x * g * 0.7 + 0.22 * math.copysign(1, math.sin(2 * math.pi * 100 * i / RATE)) * g for i, (x, g) in enumerate(zip(arc, gate))]), 0.55


def flyby():
    """Two beating low rotors under filtered wind. Kept dull and steady so it never reads as a warning."""
    n = int(RATE * 6.15)
    air = low(low(noise(n / RATE), 260), 260)
    out = []
    for i in range(n):
        t = i / RATE
        # Every frequency fits whole cycles into the six second loop.
        hum = 0.5 * math.sin(2 * math.pi * 46 * t) + 0.4 * math.sin(2 * math.pi * 47.5 * t) + 0.2 * math.sin(2 * math.pi * 92 * t) + 0.08 * math.sin(2 * math.pi * 139.5 * t)
        out.append(air[i] * 7 + hum * (0.8 + 0.2 * math.sin(2 * math.pi * t / 3)))
    return loop(out)


def import_sounds():
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "GeneratedAudio")
    os.makedirs(folder, exist_ok=True)
    tasks = []
    for name, samples, level in sounds():
        if ONLY and name not in ONLY:
            continue
        peak = max(abs(x) for x in samples) or 1
        data = array.array("h", (int(max(-1, min(1, x / peak * level)) * 32000) for x in samples))
        path = os.path.join(folder, name + ".wav")
        with wave.open(path, "wb") as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(RATE)
            f.writeframes(data.tobytes())
        task = unreal.AssetImportTask()
        task.filename, task.destination_path, task.destination_name = path, "/Game/Audio", name
        task.automated = task.replace_existing = task.save = True
        tasks.append(task)
    assets.import_asset_tasks(tasks)
    for name in ("S_FlameLoop", "S_WeldLoop", "S_Flyby", "S_Rain", "S_RainRoof"):
        if ONLY and name not in ONLY:
            continue
        sound = library.load_asset("/Game/Audio/" + name)
        sound.set_editor_property("looping", True)
        library.save_asset("/Game/Audio/" + name)
    unreal.log("RFE_CONTENT sounds %d" % len(tasks))


def import_music():
    """The loops from Tools/make_music.py. All seven have the same length and stay in step because none may stop when silent."""
    names = ["Mus_" + n for n in ("Breath", "Drums", "Pulse", "Voices", "Answer", "March", "Glass")]
    tasks = []
    for name in names:
        task = unreal.AssetImportTask()
        task.filename, task.destination_path, task.destination_name = os.path.join(ART, name + ".wav"), "/Game/Audio", name
        task.automated = task.replace_existing = task.save = True
        tasks.append(task)
    assets.import_asset_tasks(tasks)
    for name in names:
        sound = library.load_asset("/Game/Audio/" + name)
        sound.set_editor_property("looping", True)
        sound.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
        library.save_asset("/Game/Audio/" + name, False)
    unreal.log("RFE_CONTENT music %d" % len(names))


def import_voices():
    """What Tools/make_voices.py recorded. The game finds each one by its name and shows only the caption for any that is missing."""
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "GeneratedVoice")
    names = sorted(f[:-4] for f in os.listdir(folder) if f.startswith("V_") and f.endswith(".wav")) if os.path.isdir(folder) else []
    tasks = []
    for name in names:
        if ONLY and name not in ONLY:
            continue
        task = unreal.AssetImportTask()
        task.filename, task.destination_path, task.destination_name = os.path.join(folder, name + ".wav"), "/Game/Audio/Voice", name
        task.automated = task.replace_existing = task.save = True
        tasks.append(task)
    assets.import_asset_tasks(tasks)
    unreal.log("RFE_CONTENT voices %d" % len(tasks))


def make_map():
    path = "/Game/Maps/SingingCut"
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if library.does_asset_exist(path):
        unreal.log("RFE_CONTENT map kept")
        return
    levels.new_level(path)
    cut = actors.spawn_actor_from_class(unreal.load_class(None, "/Script/RoomForEight.RFESingingCut"), unreal.Vector(0, 0, 0))
    cut.set_actor_label("Singing Cut graybox")
    start = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(60, -2340, 95))
    start.set_actor_label("Reed start")
    levels.save_current_level()
    unreal.log("RFE_CONTENT map saved")


# RFE_PARTS=materials,meshes redoes only those. Meshes look up their materials, so do both after a material change.
steps = dict(textures=import_textures, materials=materials, meshes=meshes, sounds=import_sounds, music=import_music, voices=import_voices, map=make_map)
for step in os.environ.get("RFE_PARTS", ",".join(steps)).split(","):
    steps[step]()
unreal.log("RFE_CONTENT done")
unreal.SystemLibrary.quit_editor()
