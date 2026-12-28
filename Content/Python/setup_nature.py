"""Adds rocks, grass, trees and shrubs to the map /Game/Maps/Range, keeping any sculpting.

First run: python Terrain/make_props.py Saved/Terrain
Then in Unreal: Window > Output Log, switch the command box from Cmd to Python, and:

    import setup_nature; setup_nature.run()
"""

import os

import unreal

from setup_terrain import FOLDER, MAP, Graph


def _exists(name):
    return unreal.EditorAssetLibrary.does_asset_exist(f"{FOLDER}/{name}")


def _import(name, material):
    source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                          "Terrain", name + ".obj")
    if not _exists(name):
        if not os.path.exists(source):
            raise RuntimeError(f"{source} is missing. Run Terrain/make_props.py first.")
        task = unreal.AssetImportTask()
        for key, value in {"filename": source, "destination_path": FOLDER, "destination_name": name,
                           "automated": True, "save": False, "replace_existing": True}.items():
            task.set_editor_property(key, value)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = unreal.load_asset(f"{FOLDER}/{name}")
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError(f"{name} was not imported")
    mesh.set_material(0, material)
    unreal.TerrainBuilder.prepare_prop(mesh, "Rock" in name)
    size = mesh.get_bounding_box()
    unreal.log(f"setup_nature: {name} is {size.max - size.min}")
    return mesh


def _allow_copies(material):
    """Without these the game shows Unreal's plain grey material instead."""
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("used_with_nanite", True)


def _rock():
    if _exists("M_Rock"):
        return unreal.load_asset(f"{FOLDER}/M_Rock")
    g = Graph("M_Rock")
    _allow_copies(g.material)
    stone = g.blend(g.colour("Rock", 0.10, 0.092, 0.08, 0), g.colour("DarkRock", 0.035, 0.032, 0.029, 200),
                    g.patches(0.6, 6, 0.3, 0.7, 400), -500, 100)
    stone = g.blend(stone, g.colour("Lichen", 0.12, 0.125, 0.07, 600), g.patches(0.25, 5, 0.6, 0.72, 800), -300, 200)
    g.output(stone, "BASE_COLOR")
    g.output(g.node("Constant", 0, 200, r=0.9), "ROUGHNESS")
    g.output(g.node("Constant", 0, 300, r=0.3), "SPECULAR")
    return g.finish()


def _grass():
    if _exists("M_Grass"):
        return unreal.load_asset(f"{FOLDER}/M_Grass")
    g = Graph("M_Grass")
    _allow_copies(g.material)
    g.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    g.material.set_editor_property("two_sided", True)
    height = g.node("ComponentMask", -700, 300, r=False, g=True, b=False, a=False)
    g.link(g.node("TextureCoordinate", -1000, 300), height, "")
    # OBJ files count V upwards and Unreal downwards.
    up = g.node("OneMinus", -500, 300)
    g.link(height, up, "")
    shade = g.blend(g.node("Constant", -500, 400, r=0.45), g.node("Constant", -500, 500, r=1.5), up, -300, 400)
    colour = g.combine("Multiply", -100, 0, A=g.grass(), B=shade)
    g.output(colour, "BASE_COLOR")
    g.output(colour, "SUBSURFACE_COLOR")
    g.output(g.node("Constant", 0, 200, r=0.75), "ROUGHNESS")
    g.output(g.node("Constant", 0, 300, r=0.15), "SPECULAR")
    wind = g.node("MaterialFunctionCall", 0, 500, material_function=unreal.load_asset(
        "/Engine/Functions/Engine_MaterialFunctions01/WorldPositionOffset/SimpleGrassWind"))
    g.link(g.node("Constant", -300, 600, r=0.6), wind, "WindIntensity")
    g.link(up, wind, "WindWeight")
    g.link(g.node("Constant", -300, 700, r=0.7), wind, "WindSpeed")
    g.link(g.node("Constant3Vector", -300, 800), wind, "AdditionalWPO")
    g.output(wind, "WORLD_POSITION_OFFSET")
    return g.finish()


def _grass_type(meshes):
    """Short grass that the landscape grows around the player, wherever its material is grass."""
    made = not _exists("LG_Grass")
    if made:
        grass = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "LG_Grass", FOLDER, unreal.LandscapeGrassType, unreal.LandscapeGrassTypeFactory())
    else:
        grass = unreal.load_asset(f"{FOLDER}/LG_Grass")
    varieties = []
    for mesh, density in zip(meshes, (240.0, 60.0)):  # tufts on 10 square metres
        v = unreal.GrassVariety()
        v.set_editor_property("grass_mesh", mesh)
        v.set_editor_property("grass_density", unreal.PerPlatformFloat(density))
        v.set_editor_property("start_cull_distance", unreal.PerPlatformInt(4500))
        v.set_editor_property("end_cull_distance", unreal.PerPlatformInt(7000))
        v.set_editor_property("scaling", unreal.GrassScaling.UNIFORM)
        v.set_editor_property("scale_x", unreal.FloatInterval(0.7, 1.25))
        v.set_editor_property("random_rotation", True)
        v.set_editor_property("align_to_surface", True)
        v.set_editor_property("cast_dynamic_shadow", False)
        varieties.append(v)
    grass.set_editor_property("grass_varieties", varieties)

    if made:  # the landscape's material says where it grows
        g = Graph.__new__(Graph)
        g.lib = unreal.MaterialEditingLibrary
        g.material = unreal.load_asset(f"{FOLDER}/M_Terrain")
        bare = g.node("OneMinus", -500, 1700)
        g.link(g.soil(1700), bare, "")
        weight = g.combine("Multiply", -300, 1600, A=bare, B=g.flat(1500))
        entry = unreal.GrassInput()
        entry.set_editor_property("name", "Grass")
        entry.set_editor_property("grass_type", grass)
        out = g.node("LandscapeGrassOutput", 0, 1600, grass_types=[entry])
        g.link(weight, out, "Grass")
        g.finish()
    return grass


def run():
    rock, blade = _rock(), _grass()
    for number in (1, 2, 3, 4):
        _import(f"SM_Rock_{number}", rock)
    tufts = [_import(f"SM_Grass_{number}", blade) for number in (1, 2)]
    _grass_type(tufts)
    unreal.EditorAssetLibrary.save_directory(FOLDER, only_if_is_dirty=False)

    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
    if unreal.TerrainBuilder.add_nature() and not unreal.EditorLoadingAndSavingUtils.save_map(world, MAP):
        raise RuntimeError(f"Cannot save {MAP}")
    unreal.log(f"setup_nature: {MAP} has its plants and rocks")
