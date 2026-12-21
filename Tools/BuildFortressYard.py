# Збирає рівень /Game/Maps/Lvl_FortressYard (двір фортеці, сірі блоки). Запуск: Tools\BuildFortressYard.bat (редактор закритий).
# УВАГА: перезаписує рівень повністю, ручні правки в ньому зникнуть. Ворогів створює BuildTestLevel.py
import math
import unreal

MAP = "/Game/Maps/Lvl_FortressYard"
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


# ----- Земля: двір 80 x 70 м і смуга навколо, звідки заходять вороги -----
box("Ground", "Base", (0, 0, -100), (11000, 10000, 100))
for n, c, s in (("N", (0, 5000, 0), (11000, 100, 1200)), ("S", (0, -5000, 0), (11000, 100, 1200)),
                ("E", (5500, 0, 0), (100, 10000, 1200)), ("W", (-5500, 0, 0), (100, 10000, 1200))):
    box("Cliff_" + n, "Base", c, s, DARK)

# ----- Мури з розбитими воротами на сході й проломами -----
W = "Walls"
H, T = 650, 160
box("East_0", W, (4000, 2100, 0), (T, 2800, H), DARK)
box("East_1", W, (4000, -2100, 0), (T, 2800, H), DARK)
box("West_0", W, (-4000, 2200, 0), (T, 2600, H), DARK)
box("West_1", W, (-4000, -400, 0), (T, 1800, H), DARK)
box("West_2", W, (-4000, -2900, 0), (T, 1200, H), DARK)
box("North_0", W, (-1900, 3500, 0), (4200, T, H), DARK)
box("North_1", W, (2650, 3500, 0), (2700, T, H), DARK)
box("South_0", W, (-2900, -3500, 0), (2200, T, H), DARK)
box("South_1", W, (1650, -3500, 0), (4700, T, H), DARK)
# Вежі воріт і повалена стулка
for y in (850, -850):
    box("GateTower_%d" % y, W, (4000, y, 0), (500, 420, 950), LIGHT)
box("GateDoor", W, (3350, -380, 0), (420, 260, 30), DARK, (0, 25, 0))
# Уламки біля проломів: сховатися або застрибнути
for i, (x, y, yaw) in enumerate(((450, 3100, 20), (1050, 3150, -35), (-1500, -3100, 15), (-950, -3050, 50), (-3600, -1500, 80))):
    box("Rubble_%d" % i, W, (x, y, 0), (240, 140, 100), GRAY, (0, yaw, 0))

# ----- Точка в центрі й укриття навколо -----
C = "Yard"
box("Statue", C, (0, 0, 0), (180, 180, 60), LIGHT)
box("StatueBroken", C, (0, 0, 60), (110, 110, 170), DARK, (0, 30, 0))
for i, (x, y, yaw) in enumerate(((900, 900, 45), (900, -900, -45), (-900, 900, -45), (-900, -900, 45))):
    box("Cover_%d" % i, C, (x, y, 0), (420, 80, 115), LIGHT, (0, yaw, 0))
for i, (x, y) in enumerate(((2100, 1500), (2100, -1500), (-2100, 1600), (-2100, -1600))):
    box("Column_%d" % i, C, (x, y, 0), (170, 170, 480), LIGHT)
box("Cart", C, (-2400, 200, 0), (300, 160, 130), GRAY, (0, 70, 0))

# ----- Помости для подвійного стрибка: північний з рампою, південний тільки стрибками -----
P = "Platforms"
box("NorthWalk", P, (-2300, 3100, 0), (2400, 620, 260), LIGHT)
ramp("NorthRamp", P, -100, 3100, 0, 1000, 420, 260, 180)
box("SouthWalk", P, (2400, -3050, 0), (2200, 700, 240), LIGHT)
box("SouthStep", P, (900, -2950, 0), (320, 420, 120), GRAY)
box("SouthTower", P, (3300, -3000, 240), (400, 500, 210), DARK)
box("EastBlock", P, (3200, 2700, 0), (700, 700, 220), LIGHT)

# ----- Гравці заходять із заходу, портал відкриється біля воріт -----
for i, y in enumerate((-250, 0, 250)):
    spawn(unreal.PlayerStart, (-3300, y - 300, 100), (0, 0, 0), "PlayerStart_%d" % i, "Start")

enemy = lambda name: unreal.load_asset("/Game/Enemies/" + name)


def unit(name, cost, first_wave, max_alive):
    result = unreal.igruliaWaveUnit()
    result.set_editor_property("data", enemy(name))
    result.set_editor_property("cost", cost)
    result.set_editor_property("first_wave", first_wave)
    result.set_editor_property("max_alive", max_alive)
    return result


director = spawn(unreal.igruliaWaveDirector, (0, 0, 0), name="WaveDirector", folder="Start")
director.set_editor_property("units", [
    unit("DA_Swordsman", 1, 1, 12), unit("DA_Archer", 2, 2, 4), unit("DA_Halberdier", 2, 2, 4), unit("DA_DarkPriest", 3, 3, 2)])
director.set_editor_property("elites", [enemy("DA_BlackKnight"), enemy("DA_ShadowAssassin")])
director.set_editor_property("next_map", "/Game/Maps/Lvl_CathedralHall")
director.set_editor_property("portal_location", unreal.Vector(3300, 250, 0))
director.set_editor_property("spawn_points", [unreal.Vector(*p) for p in (
    (4700, 0, 20), (750, 4250, 20), (-1250, -4250, 20), (-4700, -1800, 20))])

# ----- Світло -----
sun = spawn(unreal.DirectionalLight, (0, 0, 2000), (-38, -60, 0), "Sun", "Light")
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_editor_property("intensity", 5.0)
sun.light_component.set_editor_property("atmosphere_sun_light", True)
sky = spawn(unreal.SkyLight, (0, 0, 2000), name="Sky", folder="Light")
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property("real_time_capture", True)
spawn(unreal.SkyAtmosphere, (0, 0, 0), name="Atmosphere", folder="Light")
spawn(unreal.ExponentialHeightFog, (0, 0, 0), name="Fog", folder="Light")
look = spawn(unreal.PostProcessVolume, (0, 0, 0), name="FastLook", folder="Light")
look.set_editor_property("unbound", True)
settings = look.get_editor_property("settings")
settings.set_editor_property("override_dynamic_global_illumination_method", True)
settings.set_editor_property("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.NONE)
settings.set_editor_property("override_reflection_method", True)
settings.set_editor_property("reflection_method", unreal.ReflectionMethod.SCREEN_SPACE)
look.set_editor_property("settings", settings)

# ----- Навігація -----
nav = spawn(unreal.NavMeshBoundsVolume, (0, 0, 600), name="NavBounds", folder="Base")
ext = nav.get_actor_bounds(False)[1]
assert ext.x > 1, "nav volume has no brush"
nav.set_actor_scale3d(unreal.Vector(5600 / ext.x, 5100 / ext.y, 1000 / ext.z))

assert levels.save_current_level()
unreal.log("IGR YARD DONE actors=%d" % len(actors.get_all_level_actors()))
