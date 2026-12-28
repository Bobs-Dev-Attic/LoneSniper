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


class Graph:
    """Builds a material from nodes."""

    def __init__(self, name):
        self.lib = unreal.MaterialEditingLibrary
        self.material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def node(self, kind, x, y, **values):
        made = self.lib.create_material_expression(
            self.material, getattr(unreal, "MaterialExpression" + kind), x, y)
        for name, value in values.items():
            made.set_editor_property(name, value)
        return made

    def link(self, source, target, pin, output=""):
        if not self.lib.connect_material_expressions(source, output, target, pin):
            raise RuntimeError(f"cannot connect {pin} of {target.get_name()}")

    def output(self, source, name, pin=""):
        if not self.lib.connect_material_property(source, pin, getattr(unreal.MaterialProperty, "MP_" + name)):
            raise RuntimeError(f"cannot connect {name}")

    def colour(self, name, r, g, b, y):
        return self.node("VectorParameter", -1000, y, parameter_name=name,
                         default_value=unreal.LinearColor(r, g, b, 1.0))

    def patches(self, metres, levels, low, high, y):
        """A 0..1 mask of irregular patches."""
        noise = self.node("Noise", -1000, y, scale=0.01 / metres, levels=levels, output_min=0.0, output_max=1.0,
                          noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_TEX, turbulence=False)
        step = self.node("SmoothStep", -700, y, const_min=low, const_max=high)
        self.link(noise, step, "Value")
        return step

    def blend(self, a, b, mask, x, y):
        return self.combine("LinearInterpolate", x, y, A=a, B=b, Alpha=mask)

    def combine(self, kind, x, y, **inputs):
        made = self.node(kind, x, y)
        for pin, source in inputs.items():
            self.link(source, made, pin)
        return made

    def flat(self, y):
        """1 on level ground, 0 where it is too steep for grass: 30 to 40 degrees."""
        up = self.node("ComponentMask", -700, y, r=False, g=False, b=True, a=False)
        self.link(self.node("VertexNormalWS", -1000, y), up, "")
        flat = self.node("SmoothStep", -500, y, const_min=0.76, const_max=0.86)
        self.link(up, flat, "Value")
        return flat

    def soil(self, y):
        return self.patches(9, 4, 0.62, 0.72, y)

    def grass(self):
        """Green with drier patches. The landscape and the blades of grass on it share this."""
        return self.blend(self.colour("Grass", 0.045, 0.075, 0.018, -900),
                          self.colour("DryGrass", 0.17, 0.14, 0.055, -700),
                          self.patches(35, 4, 0.35, 0.65, -500), -500, -800)

    def finish(self):
        self.lib.recompile_material(self.material)
        return self.material


def _material():
    """Grass with drier and bare patches, and rock where it is steep. Needs no textures."""
    path = f"{FOLDER}/M_Terrain"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    g = Graph("M_Terrain")
    grass = g.blend(g.grass(), g.colour("Soil", 0.09, 0.055, 0.03, -300), g.soil(-100), -300, -600)
    shade = g.blend(g.node("Constant", -700, 300, r=0.65), g.node("Constant", -700, 400, r=1.2),
                    g.patches(0.5, 3, 0.2, 0.8, 100), -500, 300)
    rock = g.blend(g.colour("Rock", 0.13, 0.12, 0.105, 500), g.colour("DarkRock", 0.05, 0.047, 0.043, 700),
                   g.patches(4, 5, 0.3, 0.7, 900), -500, 600)
    ground = g.blend(rock, grass, g.flat(1100), -200, 0)
    g.output(g.combine("Multiply", 0, 0, A=ground, B=shade), "BASE_COLOR")
    g.output(g.node("Constant", 0, 200, r=0.95), "ROUGHNESS")
    g.output(g.node("Constant", 0, 300, r=0.2), "SPECULAR")
    return g.finish()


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
