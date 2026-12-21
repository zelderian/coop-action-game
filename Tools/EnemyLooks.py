# Вигляд ворогів: матеріал світіння, зброя, шолом, колір. Рівень не чіпає.
# Кожен ворог одягається один раз. Далі вигляд міняємо в самих ассетах /Game/Enemies (розділи Model і Animation)
import unreal

assets = unreal.EditorAssetLibrary
GLOW = "/Game/Enemies/M_EnemyGlow"


def glow_material():
    if assets.does_asset_exist(GLOW):
        return unreal.load_asset(GLOW)
    edit = unreal.MaterialEditingLibrary
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_EnemyGlow", "/Game/Enemies", unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    edit.set_material_usage(material, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)

    def constant(value, x, y):
        node = edit.create_material_expression(material, unreal.MaterialExpressionConstant, x, y)
        node.set_editor_property("r", value)
        return node

    def join(cls, a, b, x, y):
        node = edit.create_material_expression(material, cls, x, y)
        edit.connect_material_expressions(a, "", node, "A")
        edit.connect_material_expressions(b, "", node, "B")
        return node

    color = edit.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -700, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1, 0.25, 0, 1))
    # Краї світяться сильніше, але видно і всю модель
    rim = edit.create_material_expression(material, unreal.MaterialExpressionFresnel, -700, 250)
    strength = join(unreal.MaterialExpressionAdd, rim, constant(0.12, -700, 400), -450, 300)
    result = join(unreal.MaterialExpressionMultiply, color, strength, -200, 100)
    edit.connect_material_property(result, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(material)
    assets.save_asset(GLOW, False)
    return material


def dress(name, head, head_at, head_size, **values):
    path = "/Game/Enemies/" + name
    data = unreal.load_asset(path)
    if not data or data.get_editor_property("glow_material"):
        return
    data.set_editor_property("glow_material", glow_material())
    data.set_editor_property("head_mesh", unreal.load_asset("/Engine/BasicShapes/" + head))
    data.set_editor_property("head_offset", unreal.Transform(location=head_at, rotation=[0, 0, 0], scale=head_size))
    for key, value in values.items():
        data.set_editor_property(key, value)
    assets.save_asset(path, False)


def color(r, g, b):
    return unreal.LinearColor(r, g, b, 1)


def dress_all():
    nothing = unreal.igruliaActionClip()
    style = unreal.EigruliaWeaponStyle
    dress("DA_Swordsman", "Cylinder", [4, 0, 8], [0.27, 0.22, 0.26], weapon_style=style.SWORD, weapon_length=1.0,
          body_color=color(0.1, 0.11, 0.14))
    dress("DA_Halberdier", "Cylinder", [4, 0, 8], [0.28, 0.25, 0.28], weapon_style=style.HALBERD, mesh_scale=1.1,
          body_color=color(0.25, 0.07, 0.04))
    dress("DA_Archer", "Sphere", [-2, 0, 9], [0.25, 0.22, 0.29], weapon_style=style.BOW, mesh_scale=0.95,
          weapon_length=0.9, attack_clip=nothing, second_attack_clip=nothing, body_color=color(0.05, 0.16, 0.07))
    dress("DA_DarkPriest", "Sphere", [-2, 0, 12], [0.26, 0.24, 0.42], weapon_style=style.STAFF, weapon_length=1.8,
          attack_clip=nothing, second_attack_clip=nothing, body_color=color(0.16, 0.03, 0.25))

    dress("DA_BlackKnight", "Cylinder", [4, 0, 9], [0.28, 0.24, 0.32], weapon_style=style.SWORD, mesh_scale=1.25,
          weapon_length=1.6, body_color=color(0.012, 0.012, 0.018))

    dress("DA_ShadowAssassin", "Sphere", [-3, 0, 10], [0.27, 0.23, 0.36], weapon_style=style.DAGGERS, mesh_scale=0.97,
          attack_clip=nothing, second_attack_clip=nothing, body_color=color(0.02, 0.008, 0.03))

    dress("DA_GateGuard", "Cylinder", [4, 0, 9], [0.3, 0.26, 0.34], weapon_style=style.SWORD, mesh_scale=1.35)
    dress("DA_Magister", "Cylinder", [3, 0, 12], [0.26, 0.23, 0.42], weapon_style=style.SWORD, mesh_scale=1.3)


if __name__ == "__main__":
    dress_all()
    print("IGR looks done")
