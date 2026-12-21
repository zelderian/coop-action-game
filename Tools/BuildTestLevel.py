# Збирає тестовий полігон /Game/Maps/Lvl_Test. Запуск: Tools\BuildTestLevel.bat (редактор закритий).
# УВАГА: перезаписує рівень повністю, ручні правки в ньому зникнуть
import sys
import unreal

MAP = "/Game/Maps/Lvl_Test"
DATA = "/Game/Enemies/DA_Swordsman"

assets = unreal.EditorAssetLibrary
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


# ----- Дані ворогів: створюються один раз, далі числа міняємо в самих ассетах -----
def enemy_data(name, **values):
    path = "/Game/Enemies/" + name
    if not assets.does_asset_exist(path):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.igruliaEnemyData)
        data = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, "/Game/Enemies", unreal.igruliaEnemyData, factory)
        for key, value in values.items():
            data.set_editor_property(key, value)
        assets.save_asset(path, False)
    return unreal.load_asset(path)


def attack(**values):
    result = unreal.igruliaEnemyAttack()
    for key, value in values.items():
        result.set_editor_property(key, value)
    return result


swordsman = enemy_data("DA_Swordsman")
halberdier = enemy_data(
    "DA_Halberdier", max_health=90, run_speed=340, circle_speed=170, turn_speed=130, has_shield=True,
    attack_damage=20, attack_range=300, attack_radius=50, windup_time=0.8, attack_cooldown=2.0, double_strike_chance=0,
    extra_attacks=[
        attack(damage=20, reach=230, radius=130, windup_time=1.0, recovery_time=0.8),
        attack(damage=5, reach=140, radius=80, windup_time=0.45, knockback=650, with_shield=True)],
    body_color=unreal.LinearColor(0.12, 0.05, 0.03, 1), body_width=0.95, weapon_length=2.2)
archer = enemy_data(
    "DA_Archer", max_health=40, run_speed=420, circle_speed=300, ranged=True, attack_damage=12, windup_time=1.0,
    attack_cooldown=2.0, double_strike_chance=0, body_color=unreal.LinearColor(0.03, 0.1, 0.05, 1), body_width=0.55, weapon_length=0.9)
priest = enemy_data(
    "DA_DarkPriest", max_health=50, run_speed=400, circle_speed=300, priest=True, attack_damage=15, windup_time=0.9,
    attack_cooldown=3.5, double_strike_chance=0, body_color=unreal.LinearColor(0.12, 0.02, 0.18, 1), body_width=0.6, weapon_length=1.8)

affix = unreal.EigruliaAffix
knight = enemy_data(
    "DA_BlackKnight", max_health=350, run_speed=390, circle_speed=210, turn_speed=230, has_core=False,
    elite=True, affixes=[affix.FIRE, affix.FROST, affix.BLEED], xp_reward=100,
    attack_damage=30, attack_range=240, attack_radius=110, windup_time=1.0, attack_cooldown=1.8,
    double_strike_chance=0.3, second_windup_time=0.6, double_strike_recovery=1.2,
    extra_attacks=[attack(damage=30, reach=1000, windup_time=1.5, recovery_time=2.0, wave=True, cooldown=8, min_distance=0)],
    body_color=unreal.LinearColor(0.01, 0.01, 0.015, 1), weapon_length=1.7)

assassin = enemy_data(
    "DA_ShadowAssassin", max_health=200, run_speed=620, circle_speed=380, turn_speed=600, has_core=False,
    elite=True, affixes=[affix.FIRE, affix.FROST, affix.BLEED], xp_reward=100, shadow=True, stun_time=2.0,
    attack_damage=25, attack_range=190, attack_radius=80, windup_time=0.3, second_windup_time=0.3, attack_cooldown=3.5,
    double_strike_chance=0, combo_hits=3, emerge_sound=unreal.load_asset("/Engine/VREditor/Sounds/UI/Teleport_Mode_Entered"),
    body_color=unreal.LinearColor(0.02, 0.008, 0.03, 1), weapon_length=0.55)

# Страж воріт: посилений Чорний лицар, прив'язаний до місця. Власний дизайн буде пізніше
guard = enemy_data(
    "DA_GateGuard", max_health=500, run_speed=400, circle_speed=220, turn_speed=240, has_core=False,
    elite=True, affixes=[affix.FIRE, affix.FROST, affix.BLEED], xp_reward=150, title="GUARD OF THE GATE", leash_radius=1700, sight_range=1500,
    attack_damage=28, attack_range=250, attack_radius=110, windup_time=0.9, second_windup_time=0.55, combo_hits=2, combo_damage_scale=0.7,
    attack_cooldown=1.6, double_strike_chance=0, double_strike_recovery=1.1,
    extra_attacks=[
        attack(damage=30, reach=1100, windup_time=1.4, recovery_time=1.8, wave=True, cooldown=9, min_distance=0),
        attack(damage=30, reach=380, windup_time=1.2, recovery_time=1.4, slam=True, knockback=600, cooldown=8)],
    absorb=unreal.EigruliaAbsorb.DARK_WAVE, body_color=unreal.LinearColor(0.03, 0.025, 0.012, 1), weapon_length=1.8)

# Магістр ордену. Stages: 1 = лицар, 2 = збирач, 4 = темрява. Правила фаз у igruliaMagister.cpp
magister = enemy_data(
    "DA_Magister", actor_class=unreal.igruliaMagister, max_health=1100, run_speed=430, circle_speed=230, turn_speed=300, has_core=False,
    elite=True, xp_reward=400, title="MAGISTER OF THE ORDER", leash_radius=2050, sight_range=1500,
    attack_damage=24, attack_range=240, attack_radius=105, windup_time=0.75, second_windup_time=0.5, combo_hits=3, combo_damage_scale=0.6,
    attack_cooldown=1.3, double_strike_chance=0, double_strike_recovery=1.2,
    extra_attacks=[
        attack(damage=26, reach=180, radius=100, lunge=600, windup_time=0.95, recovery_time=1.1, cooldown=6, min_distance=330),
        attack(damage=30, reach=420, windup_time=1.3, recovery_time=1.4, slam=True, knockback=700, cooldown=9, stages=6),
        attack(damage=32, reach=360, radius=170, windup_time=1.1, recovery_time=1.0, cooldown=5, stages=2),
        attack(damage=24, reach=1400, windup_time=1.2, recovery_time=1.4, wave=True, cooldown=8, min_distance=250, stages=4)],
    body_color=unreal.LinearColor(0.2, 0.19, 0.2, 1), weapon_length=1.5)

# Що команда поглинає з еліт (поле з'явилося пізніше за самі асети)
for data, power in ((knight, unreal.EigruliaAbsorb.DARK_WAVE), (assassin, unreal.EigruliaAbsorb.SHADOW)):
    if data.get_editor_property("absorb") == unreal.EigruliaAbsorb.NONE:
        data.set_editor_property("absorb", power)
        assets.save_loaded_asset(data, False)

# Спеціалісти дають більше досвіду за рядових (поле з'явилося пізніше за самі асети)
for data, reward in ((halberdier, 20), (archer, 15), (priest, 25)):
    if data.get_editor_property("xp_reward") == 10:
        data.set_editor_property("xp_reward", reward)
        assets.save_loaded_asset(data, False)

# ----- Моделі, зброя і колір (лише для ще не одягнених) -----
sys.path.insert(0, unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "Tools")
import EnemyLooks
EnemyLooks.dress_all()

# ----- Рівень -----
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


# Масштаб по горизонталі (висоти не змінюються) і зсув по Y. Паркур має свій: там важлива точна відстань прірв
K = 0.8
OY = 0


def at(loc):
    return unreal.Vector(loc[0] * K, loc[1] * K + OY, loc[2])


def spawn(cls, loc, rot=(0, 0, 0), name=None, folder=None):
    actor = actors.spawn_actor_from_class(cls, at(loc), unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
    assert actor, cls
    if name:
        actor.set_actor_label(name)
    if folder:
        actor.set_folder_path(folder)
    return actor


def box(name, folder, center, size, mat=GRAY, rot=(0, 0, 0)):
    """center по X і Y, низ по Z. Розміри в см"""
    a = spawn(unreal.StaticMeshActor, (center[0], center[1], center[2] + size[2] / 2), rot, name, folder)
    c = a.static_mesh_component
    c.set_static_mesh(CUBE)
    c.set_material(0, mat)
    a.set_actor_scale3d(unreal.Vector(size[0] * K / 100, size[1] * K / 100, size[2] / 100))
    return a


def ramp(name, folder, x, y, z, length, width, height, yaw=0):
    """Підйом уздовж yaw від (x, y, z)"""
    import math
    angle = math.degrees(math.atan2(height, length * K))
    hyp = math.hypot(length * K, height) / K
    r = math.radians(yaw)
    cx, cy = x + math.cos(r) * length / 2, y + math.sin(r) * length / 2
    return box(name, folder, (cx, cy, z + height / 2 - 20), (hyp, width, 20), LIGHT, (angle, yaw, 0))


def text(value, loc, yaw, size=60):
    t = spawn(unreal.TextRenderActor, loc, (0, yaw, 0), "Text_" + value.split("\n")[0], "Text")
    t.text_render.set_editor_property("text", value)
    t.text_render.set_world_size(size)
    t.text_render.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    t.text_render.set_text_render_color(unreal.Color(r=255, g=190, b=60, a=255))


def pad(label, loc, action, count=1, spawn_at=(0, 0, 0), yaw=0, label_yaw=180, squad=()):
    p = spawn(unreal.igruliaTestPad, loc, (0, label_yaw, 0), "Pad_" + label, "Pads")
    p.set_editor_property("action", action)
    p.set_editor_property("label_text", label)
    p.set_editor_property("enemy_count", count)
    p.set_editor_property("enemy_data", swordsman)
    p.set_editor_property("squad", list(squad))
    p.set_editor_property("spawn_location", at(spawn_at))
    p.set_editor_property("spawn_yaw", yaw)


# ----- Підлога і зовнішні стіни -----
box("Floor", "Base", (500, 1000, -100), (15000, 11000, 100))
for n, c, s in (("N", (500, 6500, 0), (15000, 100, 900)), ("S", (500, -4500, 0), (15000, 100, 900)),
                ("E", (8000, 1000, 0), (100, 11000, 900)), ("W", (-7000, 1000, 0), (100, 11000, 900))):
    box("Wall_" + n, "Base", c, s, DARK)

# ----- Старт: гравці дивляться на арену (схід, +X) -----
for i, y in enumerate((-200, 0, 200)):
    spawn(unreal.PlayerStart, (-900, y, 100), (0, 0, 0), "PlayerStart_%d" % i, "Start")
pad("HEAL TEAM", (-900, -900, 5), unreal.EigruliaPadAction.HEAL_TEAM)

pad("KAEL", (-900, 900, 5), unreal.EigruliaPadAction.BECOME_KAEL)
pad("NAOMI", (-900, 1250, 5), unreal.EigruliaPadAction.BECOME_NAOMI)
pad("START RUN", (-900, -550, 5), unreal.EigruliaPadAction.START_RUN)
pad("XP + ECHO", (-900, -1250, 5), unreal.EigruliaPadAction.GIVE_REWARD)
pad("THRONE HALL", (-900, -1600, 5), unreal.EigruliaPadAction.GO_TO_BOSS)
pad("ELITE POWERS", (-900, -1950, 5), unreal.EigruliaPadAction.LEARN_POWERS)

dummy = unreal.load_object(None, "/Game/ThirdPerson/Blueprints/BP_Dummy.BP_Dummy_C")
for i, y in enumerate((-1500, -1750, -2000)):
    d = actors.spawn_actor_from_class(dummy, at((0, y, 100)), unreal.Rotator(yaw=90))
    d.set_actor_label("Dummy_%d" % i)
    d.set_folder_path("Start")
text("DUMMIES", (0, -2300, 300), 90)

# ----- Арена: 40 x 40 м, вхід із заходу, колони, поміст -----
A = "Arena"
box("ArenaWall_W1", A, (2000, -1300, 0), (80, 1800, 450), DARK)
box("ArenaWall_W2", A, (2000, 1300, 0), (80, 1800, 450), DARK)
box("ArenaWall_S", A, (4250, -2200, 0), (4580, 80, 450), DARK)
box("ArenaWall_N", A, (4250, 2200, 0), (4580, 80, 450), DARK)
box("ArenaWall_E", A, (6500, 0, 0), (80, 4480, 450), DARK)
for i, (x, y) in enumerate(((3200, -1100), (3200, 1100), (5200, -1100), (5200, 1100))):
    box("Pillar_%d" % i, A, (x, y, 0), (160, 160, 400), LIGHT)
box("Cover_0", A, (4200, -1600, 0), (400, 80, 110), LIGHT)
box("Cover_1", A, (4200, 1600, 0), (400, 80, 110), LIGHT)
box("Deck", A, (6000, 0, 0), (900, 1400, 200), LIGHT)
ramp("DeckRamp", A, 4850, 0, 0, 700, 400, 200)
text("ARENA\nPARKOUR >>     RUINS: behind you", (1950, 0, 560), 180, 90)

SPAWN = unreal.EigruliaPadAction.SPAWN_ENEMIES
for label, y, count in (("1 ENEMY", -600, 1), ("2 ENEMIES", -300, 2), ("3 ENEMIES", 0, 3), ("5 ENEMIES", 300, 5), ("8 ENEMIES", 600, 8)):
    pad(label, (1300, y, 5), SPAWN, count, (4300, 0, 60), 180)
# Вишки для лучників: гравець теж може на них залізти
for i, (x, y) in enumerate(((2700, -1750), (2700, 1750), (5900, -1700), (5900, 1700))):
    box("ArcherTower_%d" % i, A, (x, y, 0), (420, 420, 320), LIGHT)
pad("HALBERDIER", (800, -600, 5), SPAWN, 1, (4300, 0, 60), 180, squad=[halberdier])
pad("2 ARCHERS", (800, -200, 5), SPAWN, 1, (4300, 0, 60), 180, squad=[archer, archer])
pad("SQUAD", (800, 200, 5), SPAWN, 1, (4300, 0, 60), 180, squad=[archer, swordsman, halberdier, swordsman, archer])
pad("BIG SQUAD", (800, 600, 5), SPAWN, 1, (4300, 0, 60), 180,
    squad=[archer, swordsman, halberdier, swordsman, halberdier, swordsman, archer])
pad("PRIEST", (800, -1000, 5), SPAWN, 1, (4300, 0, 60), 180, squad=[swordsman, priest, swordsman])
pad("PRIEST SQUAD", (800, 1000, 5), SPAWN, 1, (4300, 0, 60), 180,
    squad=[archer, swordsman, halberdier, priest, swordsman, swordsman])
pad("BLACK KNIGHT", (800, -1400, 5), SPAWN, 1, (4300, 0, 60), 180, squad=[knight])
pad("KNIGHT + SQUAD", (800, 1400, 5), SPAWN, 1, (4300, 0, 60), 180, squad=[swordsman, swordsman, knight, halberdier, archer])
pad("ASSASSIN", (300, -1400, 5), SPAWN, 1, (4300, 0, 60), 180, squad=[assassin])
pad("ASSASSIN + SQUAD", (300, 1400, 5), SPAWN, 1, (4300, 0, 60), 180, squad=[swordsman, assassin, swordsman, archer])
pad("CLEAR", (1300, 900, 5), unreal.EigruliaPadAction.CLEAR_ENEMIES)

# ----- Паркур (північ, +Y): стрибок ~127 см, подвійний ~250 см -----
P = "Parkour"
K, OY = 1.0, -500
text("PARKOUR", (-1500, 2100, 400), -90, 120)
# Сходинки: висота росте, остання тільки подвійним стрибком
z = 0
for i, step in enumerate((50, 80, 100, 110, 200)):
    z += step
    box("Step_%d" % i, P, (-1500 + i * 350, 2700, 0), (300, 400, z), LIGHT if i % 2 else GRAY)
# Прірви на висоті 540: 250, 350, 450 (одинарний), 600 (подвійний)
edge = -1500 + 4 * 350 + 150
for i, gap in enumerate((250, 350, 450, 600)):
    edge += gap
    box("Gap_%d_%dcm" % (i, gap), P, (edge + 150, 2700, 440), (300, 300, 100), LIGHT if i % 2 else GRAY)
    text("%d" % gap, (edge + 150, 2860, 470), 90, 50)
    edge += 300
# Кінцева площадка, вузька балка назад, вежа
box("EndPlatform", P, (edge + 350, 3000, 0), (700, 900, 540), DARK)
box("Beam", P, (edge - 1000, 3350, 500), (2000, 40, 40), LIGHT)
box("BeamEnd", P, (edge - 2200, 3350, 0), (400, 400, 540), GRAY)
tower = (edge - 2200, 4400)
box("Tower", P, (tower[0], tower[1], 0), (500, 500, 1300), DARK)
for i, (dx, dy) in enumerate(((0, -450), (450, -300), (450, 300), (0, 450), (-450, 300), (-450, -300))):
    box("TowerStep_%d" % i, P, (tower[0] + dx, tower[1] + dy, 540 + i * 120), (260, 260, 40), LIGHT)
text("TOP", (tower[0], tower[1], 1420), -90, 100)
ramp("ParkourReturn", P, edge + 350, 5200, 0, 1750, 400, 540, -90)

# Біг по стіні: прірва 1000 см, стіна ліворуч
box("WallRunStart", P, (-2500, 4000, 0), (500, 400, 300), GRAY)
box("WallRunEnd", P, (-1000, 4000, 0), (500, 400, 300), GRAY)
box("WallRunWall", P, (-1750, 4240, 0), (1500, 80, 800), DARK)
text("WALL RUN", (-1750, 4190, 600), -90, 80)
# Стрибки від стіни до стіни, щоб піднятися нагору
box("Chimney_A", P, (-3500, 3800, 0), (500, 60, 750), DARK)
box("Chimney_B", P, (-3500, 4120, 0), (500, 60, 750), DARK)
box("ChimneyTop", P, (-3950, 3960, 0), (400, 500, 750), LIGHT)
text("WALL JUMP", (-3240, 3960, 800), 0, 60)
# Вороги, які лізуть за гравцем
pad("CLIMBERS", (-1500, 2100, 5), SPAWN, 1, (0, 4300, 60), -90, -90, squad=[swordsman, swordsman, halberdier, archer, swordsman])
K, OY = 0.8, 0

# ----- Руїни (захід, -X): коридори й укриття для бою в тісноті -----
R = "Ruins"
text("RUINS", (-2400, 0, 560), 0, 120)
box("RuinWall_0", R, (-2500, -1400, 0), (80, 2000, 400), DARK)
box("RuinWall_1", R, (-2500, 1200, 0), (80, 1600, 400), DARK)
box("RuinWall_2", R, (-3400, 500, 0), (80, 2000, 400), DARK)
box("RuinWall_3", R, (-3400, -2100, 0), (80, 1200, 400), DARK)
box("RuinWall_4", R, (-4700, -500, 0), (80, 2400, 400), DARK)
box("RuinWall_5", R, (-4050, -2700, 0), (1380, 80, 400), DARK)
box("RuinWall_6", R, (-4300, 1500, 0), (1800, 80, 400), DARK)
box("Balcony", R, (-5900, -300, 0), (900, 2400, 300), LIGHT)
ramp("BalconyRamp", R, -5900, 2000, 0, 1100, 400, 300, -90)
for i, (cx, cy) in enumerate(((-4050, 300), (-4100, -1200), (-5100, 900), (-3000, -700))):
    box("RuinCover_%d" % i, R, (cx, cy, 0), (200, 80, 110), LIGHT)
pad("3 IN RUINS", (-1900, -400, 5), SPAWN, 3, (-4050, -600, 60), 0, 0)
# Два загони: одного чіпаєш, останній біжить по допомогу до другого
pad("4 IN RUINS", (-1900, 400, 5), SPAWN, 4, (-5200, -2000, 60), 0, 0)

# ----- Світло -----
sun = spawn(unreal.DirectionalLight, (0, 0, 2000), (-48, 35, 0), "Sun", "Light")
sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sun.light_component.set_editor_property("intensity", 6.0)
sun.light_component.set_editor_property("atmosphere_sun_light", True)
sky = spawn(unreal.SkyLight, (0, 0, 2000), name="Sky", folder="Light")
sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
sky.light_component.set_editor_property("real_time_capture", True)
spawn(unreal.SkyAtmosphere, (0, 0, 0), name="Atmosphere", folder="Light")
spawn(unreal.ExponentialHeightFog, (0, 0, 0), name="Fog", folder="Light")

# Без Lumen: на тестовому рівні важливіша плавність, ніж світло
look = spawn(unreal.PostProcessVolume, (0, 0, 0), name="FastLook", folder="Light")
look.set_editor_property("unbound", True)
settings = look.get_editor_property("settings")
settings.set_editor_property("override_dynamic_global_illumination_method", True)
settings.set_editor_property("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.NONE)
settings.set_editor_property("override_reflection_method", True)
settings.set_editor_property("reflection_method", unreal.ReflectionMethod.SCREEN_SPACE)
look.set_editor_property("settings", settings)

# ----- Навігація (сітка будується під час гри, RuntimeGeneration=Dynamic) -----
nav = spawn(unreal.NavMeshBoundsVolume, (500, 1000, 600), name="NavBounds", folder="Base")
ext = nav.get_actor_bounds(False)[1]
unreal.log("IGR nav brush extent: %s" % ext)
assert ext.x > 1, "nav volume has no brush"
nav.set_actor_scale3d(unreal.Vector(7600 * K / ext.x, 5600 * K / ext.y, 1000 / ext.z))

assert levels.save_current_level()
unreal.log("IGR DONE actors=%d nav=%s" % (len(actors.get_all_level_actors()), nav.get_actor_bounds(False)[1]))
