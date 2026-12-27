"""Builds the hilly test range: the map /Game/Maps/Range with a landscape that can be sculpted.

First run: python Terrain/make_heightmap.py Saved/Terrain/heights.r16
Then in Unreal: Window > Output Log, switch the command box from Cmd to Python, and:

    import setup_terrain; setup_terrain.run()

It stops if the map exists, because building again would undo any sculpting. To do that
anyway: setup_terrain.run(replace=True)
"""

import os

import unreal

MAP = "/Game/Maps/Range"
FOLDER = "/Game/Terrain"


def _material():
    """Grass with drier and bare patches, and rock where it is steep. Needs no textures."""
    path = f"{FOLDER}/M_Terrain"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_Terrain", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    lib = unreal.MaterialEditingLibrary

    def node(kind, x, y, **values):
        made = lib.create_material_expression(material, getattr(unreal, "MaterialExpression" + kind), x, y)
        for name, value in values.items():
            made.set_editor_property(name, value)
        return made

    def link(source, target, pin, output=""):
        if not lib.connect_material_expressions(source, output, target, pin):
            raise RuntimeError(f"cannot connect {pin} of {target.get_name()}")

    def colour(name, r, g, b, y):
        return node("VectorParameter", -1000, y, parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1.0))

    def patches(metres, levels, low, high, y):
        """A 0..1 mask of irregular patches."""
        noise = node("Noise", -1000, y, scale=0.01 / metres, levels=levels, output_min=0.0, output_max=1.0,
                     noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_TEX, turbulence=False)
        step = node("SmoothStep", -700, y, const_min=low, const_max=high)
        link(noise, step, "Value")
        return step

    def blend(a, b, mask, x, y):
        made = node("LinearInterpolate", x, y)
        link(a, made, "A")
        link(b, made, "B")
        link(mask, made, "Alpha")
        return made

    grass = blend(colour("Grass", 0.045, 0.075, 0.018, -900), colour("DryGrass", 0.17, 0.14, 0.055, -700),
                  patches(35, 4, 0.35, 0.65, -500), -500, -800)
    grass = blend(grass, colour("Soil", 0.09, 0.055, 0.03, -300), patches(9, 4, 0.62, 0.72, -100), -300, -600)
    shade = blend(node("Constant", -700, 300, r=0.65), node("Constant", -700, 400, r=1.2),
                  patches(0.5, 3, 0.2, 0.8, 100), -500, 300)
    rock = blend(colour("Rock", 0.13, 0.12, 0.105, 500), colour("DarkRock", 0.05, 0.047, 0.043, 700),
                 patches(4, 5, 0.3, 0.7, 900), -500, 600)
    up = node("ComponentMask", -700, 1100, r=False, g=False, b=True, a=False)
    link(node("VertexNormalWS", -1000, 1100), up, "")
    flat = node("SmoothStep", -500, 1100, const_min=0.76, const_max=0.86)  # 40 to 30 degrees
    link(up, flat, "Value")
    ground = blend(rock, grass, flat, -200, 0)
    final = node("Multiply", 0, 0)
    link(ground, final, "A")
    link(shade, final, "B")
    lib.connect_material_property(final, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(node("Constant", 0, 200, r=0.95), "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.connect_material_property(node("Constant", 0, 300, r=0.2), "", unreal.MaterialProperty.MP_SPECULAR)
    lib.recompile_material(material)
    return material


def run(replace=False):
    if unreal.EditorAssetLibrary.does_asset_exist(MAP) and not replace:
        unreal.log_warning(f"setup_terrain: {MAP} exists. Use run(replace=True) to lose any changes made to it.")
        return
    heights = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                           "Terrain", "heights.r16")
    material = _material()
    dirt = unreal.TerrainBuilder.make_dirt(f"{FOLDER}/PM_Dirt")
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if not unreal.TerrainBuilder.build_level(heights, material, dirt):
        raise RuntimeError(f"Cannot use {heights}. Run Terrain/make_heightmap.py first.")
    unreal.EditorAssetLibrary.save_loaded_assets([material, dirt], only_if_is_dirty=False)
    if not unreal.EditorLoadingAndSavingUtils.save_map(world, MAP):
        raise RuntimeError(f"Cannot save {MAP}")
    unreal.log(f"setup_terrain: saved {MAP}")
