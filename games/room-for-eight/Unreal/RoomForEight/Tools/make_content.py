"""Generates the placeholder materials, sounds and map for the firing lane.

Run it with the project closed. Materials need a renderer, so NullRHI will not do:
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
random.seed(808)
assets = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.EditorAssetLibrary
edit = unreal.MaterialEditingLibrary


def material(name, grain):
    path = "/Game/Materials/" + name
    if library.does_asset_exist(path):
        library.delete_asset(path)
    m = assets.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    color = edit.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1))
    rough = edit.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, 500)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.8)
    glow = edit.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, 300)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.0)
    emit = edit.create_material_expression(m, unreal.MaterialExpressionMultiply, -500, 250)
    edit.connect_material_expressions(color, "", emit, "A")
    edit.connect_material_expressions(glow, "", emit, "B")
    base = color
    if grain:
        # World-space mottling at two scales, so bare ground still shows how fast you are moving.
        amount = edit.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, -300)
        amount.set_editor_property("parameter_name", "Grain")
        amount.set_editor_property("default_value", 0.3)
        total = None
        for i, scale in enumerate((0.004, 0.03)):
            noise = edit.create_material_expression(m, unreal.MaterialExpressionNoise, -900, -700 + i * 200)
            noise.set_editor_property("scale", scale)
            noise.set_editor_property("levels", 3)
            noise.set_editor_property("output_min", 0.0)
            noise.set_editor_property("output_max", 0.5)
            if total is None:
                total = noise
            else:
                add = edit.create_material_expression(m, unreal.MaterialExpressionAdd, -650, -600)
                edit.connect_material_expressions(total, "", add, "A")
                edit.connect_material_expressions(noise, "", add, "B")
                total = add
        dark = edit.create_material_expression(m, unreal.MaterialExpressionMultiply, -500, -450)
        edit.connect_material_expressions(total, "", dark, "A")
        edit.connect_material_expressions(amount, "", dark, "B")
        keep = edit.create_material_expression(m, unreal.MaterialExpressionOneMinus, -380, -350)
        edit.connect_material_expressions(dark, "", keep, "")
        base = edit.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, -100)
        edit.connect_material_expressions(color, "", base, "A")
        edit.connect_material_expressions(keep, "", base, "B")
    edit.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    edit.connect_material_property(emit, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    edit.recompile_material(m)
    library.save_asset(path)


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
    yield "S_Reload", mix((click(900, 0.02), 0.8, 0.28), (thud(0.12, 0.03, 900), 0.8, 0.3), (click(700, 0.02), 1.0, 1.36), (thud(0.15, 0.04, 700), 1.2, 1.38), (click(1500, 0.02), 0.9, 1.66), (click(1100, 0.02), 0.9, 1.76)), 0.7
    yield "S_HitBody", mix((thud(0.09, 0.02, 1800), 1.0, 0), (tone(0.07, 420, 260, 0.02), 0.6, 0)), 0.6
    yield "S_HitHinge", mix((tone(0.35, 1320, 1290, 0.09), 0.7, 0), (tone(0.35, 2090, 2070, 0.06), 0.4, 0), (thud(0.08, 0.015, 3000), 0.8, 0)), 0.7
    yield "S_Break", mix((thud(0.4, 0.09, 900), 1.2, 0), (tone(0.5, 900, 180, 0.12, 0.08), 0.5, 0.01), *[(click(random.uniform(1200, 3200), 0.02), 0.35, random.uniform(0.02, 0.3)) for _ in range(9)]), 0.8
    yield "S_Impact", mix((thud(0.15, 0.03, 2600), 1.0, 0), (click(1700), 0.3, 0)), 0.6
    yield "S_StepSalt", mix((shape(low(high(noise(0.16), 900), 5200), 0.006, 0.035), 1.0, 0), (thud(0.1, 0.025, 260), 1.6, 0)), 0.55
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
    arc = high(noise(1.6), 2200)
    gate = low([1.0 if random.random() < 0.55 else 0.15 for _ in range(len(arc) // 220 + 1) for _ in range(220)], 900)
    yield "S_WeldLoop", loop([x * g * 0.7 + 0.22 * math.copysign(1, math.sin(2 * math.pi * 100 * i / RATE)) * g for i, (x, g) in enumerate(zip(arc, gate))]), 0.55


def import_sounds():
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "GeneratedAudio")
    os.makedirs(folder, exist_ok=True)
    tasks = []
    for name, samples, level in sounds():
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
    for name in ("S_FlameLoop", "S_WeldLoop"):
        sound = library.load_asset("/Game/Audio/" + name)
        sound.set_editor_property("looping", True)
        library.save_asset("/Game/Audio/" + name)
    unreal.log("RFE_CONTENT sounds %d" % len(tasks))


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


material("M_Flat", False)
material("M_Grain", True)
import_sounds()
make_map()
unreal.log("RFE_CONTENT done")
unreal.SystemLibrary.quit_editor()
