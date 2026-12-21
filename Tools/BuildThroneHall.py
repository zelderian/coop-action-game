# Збирає рівень /Game/Maps/Lvl_ThroneHall (тронний зал, сірі блоки). Запуск: Tools\BuildThroneHall.bat (редактор закритий).
# УВАГА: перезаписує рівень повністю, ручні правки в ньому зникнуть. Ворогів створює BuildTestLevel.py
import math
import unreal

MAP = "/Game/Maps/Lvl_ThroneHall"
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


def light(name, loc, color, intensity, radius, hall=True):
    a = spawn(unreal.PointLight, loc, name=name, folder="Light")
    c = a.point_light_component
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_editor_property("intensity", intensity)
    c.set_editor_property("attenuation_radius", radius)
    c.set_light_color(unreal.LinearColor(*color))
    c.set_editor_property("cast_shadows", False)
    if hall:
        a.set_editor_property("tags", ["HallLight"])  # гасне, коли Магістр випускає темряву


# ----- Притвор 24 x 18 м на заході, ворота, кругла арена радіусом 20 м -----
W = "Walls"
H, R = 1100, 2050
box("Floor", "Base", (-1100, 0, -100), (7800, 5200, 100))
box("Ceiling", "Base", (-1100, 0, H), (7800, 5200, 100), DARK)
box("Porch_W", W, (-4680, 0, 0), (160, 2000, H), DARK)
box("Porch_N", W, (-3360, 980, 0), (2500, 160, H), DARK)
box("Porch_S", W, (-3360, -980, 0), (2500, 160, H), DARK)
SIDES = 24
width = 2 * R * math.tan(math.pi / SIDES) + 60
for i in range(SIDES):
    a = 360.0 / SIDES * i
    if i == SIDES // 2:
        continue  # тут ворота
    box("Ring_%d" % i, W, (R * math.cos(math.radians(a)), R * math.sin(math.radians(a)), 0), (120, width, H), DARK, (0, a, 0))
# Прохід 4 м від притвору до арени
box("Gate_L", W, (-2100, 330, 0), (200, 260, H), LIGHT)
box("Gate_R", W, (-2100, -330, 0), (200, 260, H), LIGHT)
box("Gate_Top", W, (-2100, 0, 480), (200, 420, H - 480), LIGHT)
box("Porch_E1", W, (-2180, 700, 0), (160, 560, H), DARK)
box("Porch_E2", W, (-2180, -700, 0), (160, 560, H), DARK)
gate = spawn(unreal.igruliaGate, (-2100, 0, 240), name="Gate", folder="Goal")
gate.set_actor_scale3d(unreal.Vector(0.8, 4.0, 4.8))
gate.mesh.set_material(0, DARK)

# ----- Притвор: колони, за якими можна сховатися від хвилі стража -----
for i, (x, y) in enumerate(((-3900, 500), (-3900, -500), (-2900, 560), (-2900, -560))):
    box("PorchPillar_%d" % i, "Columns", (x, y, 0), (160, 160, H), LIGHT)

# ----- Арена: чотири колони, трон, купи старих лат по колу -----
for i, a in enumerate((60, 120, 240, 300)):
    box("Pillar_%d" % i, "Columns", (1150 * math.cos(math.radians(a)), 1150 * math.sin(math.radians(a)), 0), (170, 170, H), LIGHT, (0, a, 0))
box("ThroneStep", "Throne", (1720, 0, 0), (420, 900, 40), LIGHT)
box("Throne", "Throne", (1800, 0, 40), (170, 220, 120), DARK)
box("ThroneBack", "Throne", (1880, 0, 40), (50, 260, 520), DARK)
for i, a in enumerate((30, 90, 150, 210, 270, 330)):
    spawn(unreal.igruliaArmorPile, (1520 * math.cos(math.radians(a)), 1520 * math.sin(math.radians(a)), 0), (0, a * 2, 0), "ArmorPile_%d" % i, "Goal")

for i, y in enumerate((-250, 0, 250)):
    spawn(unreal.PlayerStart, (-4420, y, 100), (0, 0, 0), "PlayerStart_%d" % i, "Start")

director = spawn(unreal.igruliaWaveDirector, (0, 0, 2), name="WaveDirector", folder="Start")
director.set_editor_property("goal", unreal.EigruliaGoal.BOSS)
director.set_editor_property("guard_data", unreal.load_asset("/Game/Enemies/DA_GateGuard"))
director.set_editor_property("guard_location", unreal.Vector(-2650, 0, 2))
director.set_editor_property("boss_data", unreal.load_asset("/Game/Enemies/DA_Magister"))
director.set_editor_property("portal_location", unreal.Vector(1250, 0, 0))

# ----- Світло: тьмяний зал, свічки по колу. У третій фазі гасне все, крім слабкого сяйва -----
sky = spawn(unreal.SkyLight, (0, 0, 500), name="Ambient", folder="Light")
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
sky.light_component.set_editor_property("cubemap", unreal.load_asset("/Engine/EngineResources/GrayLightTextureCube"))
sky.light_component.set_editor_property("intensity", 0.07)
sky.light_component.set_light_color(unreal.LinearColor(0.6, 0.6, 1.0))
sky.set_editor_property("tags", ["HallLight"])
for i, x in enumerate((-4200, -3000)):
    light("Porch_%d" % i, (x, 0, 700), (1.0, 0.6, 0.3), 140.0, 2400.0)
for i, a in enumerate((0, 60, 120, 180, 240, 300)):
    light("Candle_%d" % i, (1650 * math.cos(math.radians(a)), 1650 * math.sin(math.radians(a)), 520), (1.0, 0.55, 0.25), 130.0, 2200.0)
light("Chandelier", (0, 0, 850), (1.0, 0.75, 0.5), 260.0, 3000.0)
light("DarkGlow", (0, 0, 900), (0.45, 0.2, 1.0), 130.0, 3200.0, False)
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
nav = spawn(unreal.NavMeshBoundsVolume, (-1100, 0, 400), name="NavBounds", folder="Base")
ext = nav.get_actor_bounds(False)[1]
assert ext.x > 1, "nav volume has no brush"
nav.set_actor_scale3d(unreal.Vector(3900 / ext.x, 2600 / ext.y, 700 / ext.z))

assert levels.save_current_level()
unreal.log("IGR THRONE DONE actors=%d" % len(actors.get_all_level_actors()))
