"""Imports a Mixamo character with its animations and makes it the player.

In Unreal: Window > Output Log, switch the command box from Cmd to Python, then:

    import setup_player; setup_player.run("C:/path/Ch15_nonPBR.fbx", "C:/path/clips")

The second argument is a folder of clips downloaded "without skin"; leave it out if there
are none yet. Run it again after adding clips: the character itself is imported only once.
Clips are chosen by name. Open /Game/Player/DA_Player to check or change them.
"""

import os
import re

# Tried in order against names in lower case with spaces, dashes and underscores removed.
ROLES = {
    "idle": [r"rifle.*aim.*idle|aim.*rifle.*idle", r"rifle.*idle", r"idle"],
    "forward": [r"rifle.*(run|jog)", r"run|jog", r"rifle.*walk|walk.*rifle", r"walk"],
    "backward": [r"(run|jog).*back|back.*(run|jog)", r"back"],
    "left": [r"strafe.*left|left.*strafe", r"left"],
    "right": [r"strafe.*right|right.*strafe", r"right"],
    "crouch_idle": [r"crouch.*idle|idle.*crouch", r"kneel.*idle|idle.*kneel"],
    "crouch_move": [r"crouch.*walk|walk.*crouch", r"crouch.*(run|move)"],
    "crouch_backward": [r"crouch.*back|back.*crouch"],
    "reload": [r"reload.*stand", r"reload"],
}
REJECT = r"start|stop|turn|pivot|jump|death|dying|reload|fire|firing|hit|pistol|tpose"


def pick(names):
    """Maps each role to the best matching name, or None."""
    plain = {name: re.sub(r"[\s_\-]", "", name.lower()) for name in names}
    ordered = sorted(names, key=lambda n: (len(n), n))
    usable = [n for n in ordered if not re.search(REJECT, plain[n])]
    result = {}
    for role, patterns in ROLES.items():
        pool = [
            n for n in (ordered if role == "reload" else usable)
            if role.startswith("crouch") == bool(re.search(r"crouch|kneel", plain[n]))
            and (role in ("backward", "left", "right", "crouch_backward") or not re.search(r"back|left|right|strafe", plain[n]))
        ]
        result[role] = next((n for p in patterns for n in pool if re.search(p, plain[n])), None)
    return result


def _import(source, folder, name, skeleton=None):
    """Imports a character, or only its animation when a skeleton is given."""
    import unreal

    pipeline = unreal.InterchangeGenericAssetsPipeline()
    pipeline.set_editor_property("use_source_name_for_asset", True)
    pipeline.set_editor_property("asset_name", name)
    shared = pipeline.get_editor_property("common_skeletal_meshes_and_animations_properties")
    if skeleton:
        shared.set_editor_property("import_only_animations", True)
        shared.set_editor_property("skeleton", skeleton)
        pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    else:
        pipeline.get_editor_property("mesh_pipeline").set_editor_property("create_physics_asset", True)
        pipeline.get_editor_property("animation_pipeline").set_editor_property("import_animations", False)

    params = unreal.ImportAssetParameters()
    params.set_editor_property("is_automated", True)
    params.set_editor_property("replace_existing", True)
    params.set_editor_property("override_pipelines", [unreal.SoftObjectPath(pipeline.get_path_name())])
    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    if not manager.import_asset(folder, manager.create_source_data(source), params):
        unreal.log_error(f"setup_player: could not import {source}")
    unreal.EditorAssetLibrary.save_directory(folder, only_if_is_dirty=True, recursive=True)


def _assets(folder, kind):
    import unreal

    paths = unreal.EditorAssetLibrary.list_assets(folder, recursive=True)
    return [a for a in map(unreal.EditorAssetLibrary.load_asset, paths) if isinstance(a, kind)]


# Direction of travel in the mesh's space, where +Y is forwards and +X is left.
TRAVEL = {"forward": (0, 1), "backward": (0, -1), "left": (1, 0), "right": (-1, 0), "crouch_move": (0, 1),
          "crouch_backward": (0, -1)}


def _ground_speed(clip, travel):
    """How fast the planted feet move against the direction of travel, cm/s."""
    import statistics
    import unreal

    poses = unreal.AnimPoseExtensions
    options = unreal.AnimPoseEvaluationOptions()
    length = clip.get_play_length()
    frames = max(2, round(length * 30))
    samples = [poses.get_anim_pose_at_time(clip, length * i / frames, options) for i in range(frames + 1)]
    bones = [str(b) for b in poses.get_bone_names(samples[0])]
    speeds = []
    for endings in (("LeftFoot", "foot_l"), ("RightFoot", "foot_r")):
        bone = next((b for b in bones if b.endswith(endings)), None)
        if bone:
            path = [poses.get_bone_pose(s, bone, unreal.AnimPoseSpaces.WORLD).translation for s in samples]
            floor = min(p.z for p in path)
            for a, b in zip(path, path[1:]):
                back = -((b.x - a.x) * travel[0] + (b.y - a.y) * travel[1]) * frames / length
                if back > 0 and max(a.z, b.z) < floor + 2:  # a foot swinging forwards is not planted
                    speeds.append(back)
    return statistics.median(speeds) if speeds else 0.0


def match_speed(clip, speed, travel):
    """Sets the clip's play rate so that the feet do not slide at the player's speed."""
    import unreal

    ground = _ground_speed(clip, travel)
    rate = min(2.5, max(0.5, speed / ground)) if ground > 20 else 1.0
    clip.set_editor_property("rate_scale", rate)
    unreal.EditorAssetLibrary.save_loaded_asset(clip)
    unreal.log(f"setup_player: {clip.get_name()} moves at {ground:.0f} cm/s, played at {rate:.2f}x")


def import_character(character, clips=None):
    """Imports the character once, and every clip in the folder. Returns the content folder."""
    import unreal

    name = re.sub(r"\W", "_", os.path.splitext(os.path.basename(character))[0]).split("_")[0]
    folder = f"/Game/Mixamo/{name}"  # ignored by git
    if not _assets(folder, unreal.SkeletalMesh):
        _import(character, folder, name)
    meshes = _assets(folder, unreal.SkeletalMesh)
    if not meshes:
        unreal.log_error(f"setup_player: no skeletal mesh in {folder}")
        return None
    skeleton = meshes[0].get_editor_property("skeleton")

    for file in sorted(os.listdir(clips)) if clips else []:
        clip, extension = os.path.splitext(file)
        if extension.lower() == ".fbx" and not os.path.samefile(os.path.join(clips, file), character):
            clip = re.sub(r"\W+", "_", clip)
            _import(os.path.join(clips, file), f"{folder}/Animations", clip, skeleton)

    return folder


def run(character, clips=None):
    folder = import_character(character, clips)
    if folder:
        use(folder)


def use(folder):
    """Makes the character in a content folder the player, with the clips found there."""
    import unreal

    mesh = _assets(folder, unreal.SkeletalMesh)[0]
    skeleton = mesh.get_editor_property("skeleton")

    path = "/Game/Player/DA_Player"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        data = unreal.EditorAssetLibrary.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.PlayerCharacterData)
        data = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "DA_Player", "/Game/Player", unreal.PlayerCharacterData, factory
        )

    found = {a.get_name(): a for a in _assets(folder, unreal.AnimSequence)
             if a.get_editor_property("skeleton") == skeleton}
    data.set_editor_property("mesh", mesh)
    unreal.log(f"setup_player: mesh = {mesh.get_path_name()}, {len(found)} clips")
    player = unreal.get_default_object(unreal.SniperCharacter)
    movement = player.get_editor_property("character_movement")
    for role, clip in pick(list(found)).items():
        if clip and role in TRAVEL:
            if role == "backward":
                speed = player.get_editor_property("backward_speed")
            elif role.startswith("crouch"):
                speed = movement.get_editor_property("max_walk_speed_crouched")
            else:
                speed = movement.get_editor_property("max_walk_speed")
            match_speed(found[clip], speed, TRAVEL[role])
        data.set_editor_property(role, found[clip] if clip else None)
        (unreal.log if clip else unreal.log_warning)(f"setup_player: {role} = {clip or 'none yet'}")
    unreal.EditorAssetLibrary.save_loaded_asset(data)
    unreal.log(f"setup_player: saved {path}. Press Play to see it.")
