"""Builds an enemy look, /Game/Enemies/DA_Enemy, from the characters and animations in a folder.

In Unreal: Window > Output Log, switch the command box from Cmd to Python, then:

    import setup_enemy; setup_enemy.run("/Game/Characters/Mannequins")
    import setup_enemy; setup_enemy.run("/Game/Mixamo/Soldier")

Or import a Mixamo character and a folder of its clips from disk first:

    import setup_enemy; setup_enemy.import_fbx("C:/path/Vanguard.fbx", "C:/path/clips")

The enemies take turns through all the looks in /Game/Enemies. To add one instead of replacing DA_Enemy, name it:

    import setup_enemy; setup_enemy.run("/Game/Mixamo/Soldier", look="DA_Enemy_Soldier")

Clips are chosen by name. Open the look afterwards to check or change them.
"""

import re

# Tried in order against names in lower case with spaces, dashes and underscores removed.
ROLES = {
    "idle": [r"rifle.*idle$", r"idle$", r"idle"],
    "walk": [r"rifle.*walk(fwd|forward)", r"walk.*(fwd|forward)", r"rifle.*walk|walk.*rifle", r"walk"],
    "run": [r"rifle.*(jog|run)(fwd|forward)", r"(jog|run).*(fwd|forward)", r"rifle.*run|run.*rifle", r"run|jog"],
    "aim": [r"rifle.*(ads|aim).*idle|rifle.*idle.*(ads|aim)", r"(ads|aim).*idle|idle.*(ads|aim)", r"rifle.*(ads|aim)$"],
    "cover": [r"rifle.*crouch.*idle", r"crouch.*idle|idle.*crouch", r"kneel.*idle|idle.*kneel", r"crouch$|kneel$"],
}
REJECT = r"offset|start|stop|turn|pivot|jump|death|dying|land|reload|fire|firing|additive|left|right|back|bwd|pistol"


def pick(names):
    """Maps each role to the best matching name, or None."""
    plain = {name: re.sub(r"[\s_\-]", "", name.lower()) for name in names}
    usable = sorted((n for n in names if not re.search(REJECT, plain[n])), key=lambda n: (len(n), n))
    result = {}
    for role, patterns in ROLES.items():
        pool = [
            n for n in usable
            if (role == "cover" or not re.search(r"crouch|kneel", plain[n]))
            and (role == "aim" or not re.search(r"ads|aim", plain[n]))
        ]
        result[role] = next((n for p in patterns for n in pool if re.search(p, plain[n])), None)
    return result


def pick_deaths(names):
    """Returns the body-shot clips, those for shots from behind, and the head-shot clips by role (or None)."""
    deaths = sorted(n for n in names if re.search(r"death|dying", n.lower()))
    heads = [n for n in deaths if re.search(r"head", n.lower())]
    body = [n for n in deaths if n not in heads]
    behind = [n for n in body if "back" in n.lower()]
    return [n for n in body if n not in behind], behind, {
        "headshot_front": next((n for n in heads if "front" in n.lower() and "crouch" not in n.lower()), None),
        "headshot_back": next((n for n in heads if "back" in n.lower() and "crouch" not in n.lower()), None),
        "headshot_crouching": next((n for n in heads if "crouch" in n.lower() and "back" not in n.lower()), None),
    }


def pick_reload(names):
    """The enemy reloads crouched behind a wall, so other reload clips do not fit."""
    return next((n for n in sorted(names) if re.search(r"reload", n.lower()) and re.search(r"crouch|kneel", n.lower())), None)


def import_fbx(character, clips):
    """Imports into /Game/Mixamo/<file name>, which git ignores, and makes it the enemy."""
    import setup_player

    folder = setup_player.import_character(character, clips)
    if folder:
        run(folder)


def run(folder, mesh_name=None, look="DA_Enemy"):
    import unreal

    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    assets = registry.get_assets_by_path(folder, recursive=True) or []

    def of_class(name):
        return [a for a in assets if str(a.asset_class_path.asset_name) == name]

    meshes = of_class("SkeletalMesh")
    if mesh_name:
        meshes = [m for m in meshes if str(m.asset_name) == mesh_name]
    if not meshes:
        unreal.log_error(f"setup_enemy: no matching skeletal mesh in {folder}")
        return
    meshes.sort(key=lambda m: ("manny" not in str(m.asset_name).lower(), str(m.asset_name)))
    mesh = meshes[0]

    # Clips made for another skeleton would distort the mesh.
    skeleton = str(mesh.get_tag_value("Skeleton"))
    clips = {
        str(a.asset_name): a
        for a in of_class("AnimSequence")
        if str(a.get_tag_value("Skeleton")) == skeleton
        and str(a.get_tag_value("AdditiveAnimType")) in ("AAT_None", "None", "")
    }

    path = f"/Game/Enemies/{look}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        data = unreal.EditorAssetLibrary.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.EnemyCharacterData)
        data = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            look, "/Game/Enemies", unreal.EnemyCharacterData, factory
        )

    data.set_editor_property("mesh", mesh.get_asset())
    unreal.log(f"setup_enemy: mesh = {mesh.asset_name}, {len(clips)} usable clips")
    import setup_player

    for role, name in pick(list(clips)).items():
        if name and role in ("walk", "run"):
            setup_player.match_speed(clips[name].get_asset(), data.get_editor_property(f"{role}_speed"), (0, 1))
        data.set_editor_property(role, clips[name].get_asset() if name else None)
        (unreal.log if name else unreal.log_warning)(f"setup_enemy: {role} = {name or 'NOT FOUND'}")
    reload = pick_reload(clips)
    data.set_editor_property("reload", clips[reload].get_asset() if reload else None)
    unreal.log(f"setup_enemy: reload = {reload or 'none'}")
    deaths, behind, headshots = pick_deaths(clips)
    data.set_editor_property("deaths_from_behind", [clips[name].get_asset() for name in behind])
    unreal.log(f"setup_enemy: deaths from behind = {', '.join(behind) or 'none'}")
    data.set_editor_property("deaths", [clips[name].get_asset() for name in deaths])
    unreal.log(f"setup_enemy: deaths = {', '.join(deaths) or 'none'}")
    for role, name in headshots.items():
        data.set_editor_property(role, clips[name].get_asset() if name else None)
        unreal.log(f"setup_enemy: {role} = {name or 'none'}")
    unreal.EditorAssetLibrary.save_loaded_asset(data)
    unreal.log(f"setup_enemy: saved {path}. Press Play to see it.")
