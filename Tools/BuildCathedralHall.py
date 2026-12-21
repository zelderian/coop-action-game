# Збирає рівень /Game/Maps/Lvl_CathedralHall (зал собору, сірі блоки). Запуск: Tools\BuildCathedralHall.bat (редактор закритий).
# УВАГА: перезаписує рівень повністю, ручні правки в ньому зникнуть. Ворогів створює BuildTestLevel.py
import math
import unreal

MAP = "/Game/Maps/Lvl_CathedralHall"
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


# ----- Неф 72 x 40 м: вхід на заході, вівтар на сході. Дах обвалився, тому згори світло -----
W = "Walls"
H, T = 1100, 160
box("Floor", "Base", (0, 0, -100), (8400, 5200, 100))
box("West", W, (-3680, 0, 0), (T, 4200, H), DARK)
box("East", W, (3680, 0, 0), (T, 4200, H), DARK)
for side, tag in ((1, "N"), (-1, "S")):
    y = side * 2080
    # Дві бокові каплиці в кожній стіні: звідти заходять вороги
    for i, (x, length) in enumerate(((-2750, 2020), (0, 2200), (2750, 2020))):
        box("%s_%d" % (tag, i), W, (x, y, 0), (length, T, H), DARK)
    for i, x in enumerate((-1420, 1420)):
        box("%s_Chapel_%d" % (tag, i), W, (x, side * 2520, 0), (900, 100, 500), DARK)
        box("%s_Lintel_%d" % (tag, i), W, (x, y, 420), (640, T, H - 420), DARK)
        for j, dx in enumerate((-400, 400)):
            box("%s_ChapelSide_%d%d" % (tag, i, j), W, (x + dx, side * 2320, 0), (100, 400, 500), DARK)

# ----- Два ряди колон: за ними ховаються від стріл і хвиль лицаря -----
C = "Columns"
for side in (1, -1):
    for i, x in enumerate((-2500, -1500, -500, 500, 1500)):
        if (side, x) in ((1, -500), (-1, 500)):
            # Дві впали: низьке укриття впоперек нефа
            box("Fallen_%d_%d" % (side, i), C, (x, side * 620, 0), (150, 620, 130), LIGHT, (0, side * 25, 0))
            box("Stump_%d_%d" % (side, i), C, (x, side * 1050, 0), (190, 190, 150), LIGHT)
        else:
            box("Column_%d_%d" % (side, i), C, (x, side * 950, 0), (190, 190, 900), LIGHT)
# Арки між колонами тримають решту даху
for i, x in enumerate((-2500, -1500, 1500)):
    box("Arch_%d" % i, C, (x, 0, 900), (170, 2100, 120), DARK)

# ----- Галереї над боковими нефами: північна з рампою, на південну Каэль застрибує, решта стріляє знизу -----
G = "Galleries"
box("NorthGallery", G, (300, 1750, 0), (2000, 500, 330), LIGHT)
ramp("NorthRamp", G, -1900, 1750, 0, 1200, 420, 330, 0)
box("SouthGallery", G, (-300, -1750, 0), (2000, 500, 330), LIGHT)
ramp("SouthRamp", G, 1900, -1750, 0, 1200, 420, 330, 180)

# ----- Лави: перешкоди для строю, через них легко перестрибнути -----
P = "Pews"
for i, x in enumerate((-2000, -1000, 0)):
    for side in (1, -1):
        box("Pew_%d_%d" % (i, side), P, (x, side * 430, 0), (60, 380, 70), GRAY, (0, (i * 7 - 6) * side, 0))

# ----- Вівтар: тут чекає еліта -----
A = "Altar"
box("Dais", A, (2900, 0, 0), (1100, 1800, 45), LIGHT)
box("Altar", A, (3250, 0, 45), (160, 420, 110), DARK)
box("Relic", A, (3560, 0, 0), (120, 300, 800), LIGHT)

# ----- Гравці заходять із заходу, портал відкривається там само за вівтарем -----
for i, y in enumerate((-250, 0, 250)):
    spawn(unreal.PlayerStart, (-3250, y, 100), (0, 0, 0), "PlayerStart_%d" % i, "Start")

enemy = lambda name: unreal.load_asset("/Game/Enemies/" + name)


def unit(name, cost, first_wave, max_alive):
    result = unreal.igruliaWaveUnit()
    result.set_editor_property("data", enemy(name))
    result.set_editor_property("cost", cost)
    result.set_editor_property("first_wave", first_wave)
    result.set_editor_property("max_alive", max_alive)
    return result


director = spawn(unreal.igruliaWaveDirector, (2200, 0, 0), name="WaveDirector", folder="Start")
director.set_editor_property("goal", unreal.EigruliaGoal.KILL_ELITE)
director.set_editor_property("next_map", "/Game/Maps/Lvl_Crypt")
director.set_editor_property("hold_radius", 2600.0)  # бій починається, коли хтось пройшов перші колони
director.set_editor_property("wave_interval", 30.0)
director.set_editor_property("base_credits", 4.0)
director.set_editor_property("credits_per_wave", 1.0)
director.set_editor_property("max_alive", 12)
director.set_editor_property("units", [
    unit("DA_Swordsman", 1, 1, 8), unit("DA_Archer", 2, 1, 3), unit("DA_Halberdier", 2, 2, 3), unit("DA_DarkPriest", 3, 2, 1)])
director.set_editor_property("elites", [enemy("DA_BlackKnight"), enemy("DA_ShadowAssassin")])
director.set_editor_property("portal_location", unreal.Vector(2750, 600, 45))
director.set_editor_property("spawn_points", [unreal.Vector(*p) for p in (
    (-1420, 2320, 20), (1420, 2320, 20), (-1420, -2320, 20), (1420, -2320, 20))])

# ----- Світло: холодне згори, фіолетове біля вівтаря, тепле в каплицях -----
sun = spawn(unreal.DirectionalLight, (0, 0, 2000), (-58, 30, 0), "Sun", "Light")
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_editor_property("intensity", 2.5)
sun.light_component.set_editor_property("atmosphere_sun_light", True)
sky = spawn(unreal.SkyLight, (0, 0, 2000), name="Sky", folder="Light")
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property("real_time_capture", True)
spawn(unreal.SkyAtmosphere, (0, 0, 0), name="Atmosphere", folder="Light")
spawn(unreal.ExponentialHeightFog, (0, 0, 0), name="Fog", folder="Light")
light("AltarGlow", (3000, 0, 450), (0.5, 0.12, 1.0), 3500.0, 2200.0)
for i, (x, y) in enumerate(((-1420, 2250), (1420, 2250), (-1420, -2250), (1420, -2250))):
    light("ChapelGlow_%d" % i, (x, y, 260), (1.0, 0.5, 0.2), 900.0, 1100.0)
look = spawn(unreal.PostProcessVolume, (0, 0, 0), name="FastLook", folder="Light")
look.set_editor_property("unbound", True)
settings = look.get_editor_property("settings")
settings.set_editor_property("override_dynamic_global_illumination_method", True)
settings.set_editor_property("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.NONE)
settings.set_editor_property("override_reflection_method", True)
settings.set_editor_property("reflection_method", unreal.ReflectionMethod.SCREEN_SPACE)
look.set_editor_property("settings", settings)

# ----- Навігація -----
nav = spawn(unreal.NavMeshBoundsVolume, (0, 0, 500), name="NavBounds", folder="Base")
ext = nav.get_actor_bounds(False)[1]
assert ext.x > 1, "nav volume has no brush"
nav.set_actor_scale3d(unreal.Vector(4000 / ext.x, 2500 / ext.y, 800 / ext.z))

assert levels.save_current_level()
unreal.log("IGR HALL DONE actors=%d" % len(actors.get_all_level_actors()))
