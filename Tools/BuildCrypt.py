# Збирає рівень /Game/Maps/Lvl_Crypt (крипта, сірі блоки). Запуск: Tools\BuildCrypt.bat (редактор закритий).
# УВАГА: перезаписує рівень повністю, ручні правки в ньому зникнуть. Ворогів створює BuildTestLevel.py
import math
import unreal

MAP = "/Game/Maps/Lvl_Crypt"
assets = unreal.EditorAssetLibrary
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if assets.does_asset_exist(MAP):
    assert levels.load_level(MAP)
    for old in actors.get_all_level_actors():
        if not isinstance(old, (unreal.WorldSettings, unreal.Brush)) or isinstance(old, unreal.Volume):
            actors.destroy_actor(old)
else:
    assert levels.new_level(MAP)

CUBE = unreal.load_asset("/Engine/BasicShapes/Cube")
GRAY = unreal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray")
LIGHT = unreal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray_02")
DARK = unreal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_TopDark")


def spawn(cls, loc, rot=(0, 0, 0), name=None, folder=None):
    actor = actors.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
    assert actor, cls
    if name:
        actor.set_actor_label(name)
    if folder:
        actor.set_folder_path(folder)
    return actor


def box(name, folder, center, size, mat=GRAY, rot=(0, 0, 0)):
    """center по X і Y, низ по Z. Розміри в см"""
    a = spawn(unreal.StaticMeshActor, (center[0], center[1], center[2] + size[2] / 2), rot, name, folder)
    a.static_mesh_component.set_static_mesh(CUBE)
    a.static_mesh_component.set_material(0, mat)
    a.set_actor_scale3d(unreal.Vector(size[0] / 100, size[1] / 100, size[2] / 100))
    return a


def ramp(name, folder, x, y, z, length, width, height, yaw):
    """Підйом уздовж yaw від (x, y, z)"""
    angle = math.degrees(math.atan2(height, length))
    r = math.radians(yaw)
    return box(name, folder, (x + math.cos(r) * length / 2, y + math.sin(r) * length / 2, z + height / 2 - 20),
               (math.hypot(length, height), width, 20), LIGHT, (angle, yaw, 0))


def light(name, loc, color, intensity, radius):
    a = spawn(unreal.PointLight, loc, name=name, folder="Light")
    c = a.point_light_component
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_editor_property("intensity", intensity)
    c.set_editor_property("attenuation_radius", radius)
    c.set_light_color(unreal.LinearColor(*color))
    c.set_editor_property("cast_shadows", False)


# ----- Крипта 90 x 36 м: вхід на заході, п'єдестал на сході. Дві перегородки ведуть зигзагом -----
W = "Walls"
H, T = 1000, 160
NICHES = (-3100, -500, 1900, 3300)
box("Floor", "Base", (0, 0, -100), (10200, 5200, 100))
box("Ceiling", "Base", (0, 0, H), (9400, 4000, 100), DARK)
box("West", W, (-4580, 0, 0), (T, 3800, H), DARK)
box("East", W, (4580, 0, 0), (T, 3800, H), DARK)
for side, tag in ((1, "N"), (-1, "S")):
    y = side * 1880
    edges = [-4500] + [v for x in NICHES for v in (x - 260, x + 260)] + [4500]
    for i in range(0, len(edges), 2):
        box("%s_%d" % (tag, i), W, ((edges[i] + edges[i + 1]) / 2, y, 0), (edges[i + 1] - edges[i], T, H), DARK)
    # Ніші з похованнями: звідти встають лати
    for i, x in enumerate(NICHES):
        box("%s_Lintel_%d" % (tag, i), W, (x, y, 400), (520, T, H - 400), DARK)
        box("%s_Back_%d" % (tag, i), W, (x, side * 2420, 0), (720, 100, 500), DARK)
        box("%s_Top_%d" % (tag, i), W, (x, side * 2180, 400), (720, 480, 60), DARK)
        for dx in (-310, 310):
            box("%s_Side_%d_%d" % (tag, i, dx), W, (x + dx, side * 2180, 0), (100, 440, 450), DARK)

box("PartitionA", W, (-1800, -600, 0), (T, 2400, H), DARK)   # прохід на півночі
box("PartitionB", W, (900, 600, 0), (T, 2400, H), DARK)      # прохід на півдні

# ----- Стовпи склепіння -----
C = "Columns"
for i, (x, y) in enumerate(((-3700, 1000), (-3700, -1000), (-2500, 1000), (-2500, -1000), (-1000, 700), (-1000, -700), (200, 700), (200, -700),
                            (1900, 1000), (1900, -1000), (3000, 1000), (3000, -1000))):
    box("Pillar_%d" % i, C, (x, y, 0), (200, 200, H), LIGHT)

# ----- Саркофаги: перешкоди й низькі укриття. Один ряд розбитий -----
S = "Tombs"
for i, (x, y, yaw) in enumerate(((-3100, 450, 0), (-3100, -450, 0), (-2350, 250, 8), (-1150, 0, 90), (-400, 350, 0), (-400, -450, 12),
                                 (350, 0, 90), (1700, 400, 0), (1700, -300, -6), (2500, 500, 0), (2500, -500, 0))):
    box("Tomb_%d" % i, S, (x, y, 0), (270, 120, 95), LIGHT, (0, yaw, 0))
    box("Lid_%d" % i, S, (x, y, 95), (290, 140, 18), GRAY, (0, yaw + (14 if i % 3 == 0 else 0), 0))

# ----- Хори над середньою залою: висота для лучників і для Каэля -----
G = "Choir"
box("Choir", G, (-500, -1020, 0), (1300, 520, 300), LIGHT)
ramp("ChoirRamp", G, 780, -1020, 0, 630, 420, 300, 180)

# ----- Лампада на вході, п'єдестал у кінці -----
box("LanternStone", "Goal", (-3900, 0, 0), (110, 110, 60), LIGHT)
box("Dais", "Goal", (3700, 0, 0), (900, 1100, 40), LIGHT)
box("Relic", "Goal", (4300, 0, 0), (120, 360, 650), LIGHT)

for i, y in enumerate((-250, 0, 250)):
    spawn(unreal.PlayerStart, (-4300, y, 100), (0, 0, 0), "PlayerStart_%d" % i, "Start")

enemy = lambda name: unreal.load_asset("/Game/Enemies/" + name)


def unit(name, cost, first_wave, max_alive):
    result = unreal.igruliaWaveUnit()
    result.set_editor_property("data", enemy(name))
    result.set_editor_property("cost", cost)
    result.set_editor_property("first_wave", first_wave)
    result.set_editor_property("max_alive", max_alive)
    return result


director = spawn(unreal.igruliaWaveDirector, (3700, 0, 42), name="WaveDirector", folder="Start")
director.set_editor_property("goal", unreal.EigruliaGoal.CARRY)
director.set_editor_property("hold_radius", 220.0)
director.set_editor_property("next_map", "/Game/Maps/Lvl_ThroneHall")
director.set_editor_property("item_location", unreal.Vector(-3900, 0, 62))
director.set_editor_property("wave_interval", 26.0)
director.set_editor_property("base_credits", 4.0)
director.set_editor_property("credits_per_wave", 1.0)
director.set_editor_property("max_alive", 12)
director.set_editor_property("elite_progress", 0.45)
director.set_editor_property("units", [
    unit("DA_Swordsman", 1, 1, 8), unit("DA_Halberdier", 2, 1, 3), unit("DA_DarkPriest", 3, 2, 2), unit("DA_Archer", 2, 2, 2)])
director.set_editor_property("elites", [enemy("DA_ShadowAssassin")])  # крипта це його місце
director.set_editor_property("portal_location", unreal.Vector(3500, -1000, 0))
director.set_editor_property("spawn_points", [unreal.Vector(x, side * 2150, 20) for x in NICHES for side in (1, -1)])

# ----- Світло: майже темрява. Холодні жили на стовпах, свічки в нішах, решту робить лампада -----
sky = spawn(unreal.SkyLight, (0, 0, 500), name="Ambient", folder="Light")
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
sky.light_component.set_editor_property("cubemap", unreal.load_asset("/Engine/EngineResources/GrayLightTextureCube"))
sky.light_component.set_editor_property("intensity", 0.06)
sky.light_component.set_light_color(unreal.LinearColor(0.55, 0.65, 1.0))
for i, (x, y) in enumerate(((-2900, 0), (-500, 900), (-500, -900), (2000, 0))):
    light("Cold_%d" % i, (x, y, 750), (0.35, 0.45, 1.0), 260.0, 2200.0)
light("AltarGlow", (3900, 0, 500), (0.5, 0.12, 1.0), 160.0, 1800.0)
for i, x in enumerate(NICHES):
    for side in (1, -1):
        light("Niche_%d_%d" % (i, side), (x, side * 2150, 250), (0.5, 0.15, 1.0), 220.0, 800.0)
look = spawn(unreal.PostProcessVolume, (0, 0, 0), name="FastLook", folder="Light")
look.set_editor_property("unbound", True)
settings = look.get_editor_property("settings")
settings.set_editor_property("override_dynamic_global_illumination_method", True)
settings.set_editor_property("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.NONE)
# Темрява лишається темрявою: око не звикає
for key in ("min", "max"):
    settings.set_editor_property("override_auto_exposure_%s_brightness" % key, True)
    settings.set_editor_property("auto_exposure_%s_brightness" % key, 1.0)
settings.set_editor_property("override_reflection_method", True)
settings.set_editor_property("reflection_method", unreal.ReflectionMethod.SCREEN_SPACE)
look.set_editor_property("settings", settings)

# ----- Навігація -----
nav = spawn(unreal.NavMeshBoundsVolume, (0, 0, 500), name="NavBounds", folder="Base")
ext = nav.get_actor_bounds(False)[1]
assert ext.x > 1, "nav volume has no brush"
nav.set_actor_scale3d(unreal.Vector(4700 / ext.x, 2500 / ext.y, 800 / ext.z))

assert levels.save_current_level()
unreal.log("IGR CRYPT DONE actors=%d" % len(actors.get_all_level_actors()))
