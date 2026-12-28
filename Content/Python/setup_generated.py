"""Makes a generated character the player or the enemy: one with a skeleton but no animations of its own.

The skeleton must use Unreal's mannequin bone names (pelvis, spine_01, upperarm_l ...). In Unreal:
Window > Output Log, switch the command box from Cmd to Python, then:

    import setup_generated; setup_generated.run("C:/path/SK_Character_00001_.fbx", "GreenSoldier")

or, to add a look for the enemies, who take turns through all of them:

    import setup_generated; setup_generated.run("C:/path/SK_Character_00004_.fbx", "Fighter1", look="DA_Enemy_Fighter1")

The animations are copied from the Mixamo player or enemy that is already in the project. To go back:

    import setup_player; setup_player.use("/Game/Mixamo/Ch15")
    import setup_enemy; setup_enemy.run("/Game/Mixamo/Vanguard")
"""

import os

import setup_player

PLAYER_CLIPS = "/Game/Mixamo/Ch15"
ENEMY_CLIPS = "/Game/Mixamo/Vanguard"
MATERIAL = "/Game/Player/M_Generated"


def _new(folder, name, kind, factory):
    """Makes an asset, replacing the one from an earlier run."""
    import unreal

    path = f"{folder}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, kind, factory)


def _material():
    """Colour, normals, and one picture holding occlusion, roughness and metal in red, green and blue."""
    import unreal

    if unreal.EditorAssetLibrary.does_asset_exist(MATERIAL):
        return unreal.EditorAssetLibrary.load_asset(MATERIAL)
    folder, name = MATERIAL.rsplit("/", 1)
    material = _new(folder, name, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("used_with_skeletal_mesh", True)
    edit, pins, kinds = unreal.MaterialEditingLibrary, unreal.MaterialProperty, unreal.MaterialSamplerType
    for i, (parameter, default, kind, outputs) in enumerate((
        ("BaseColor", "/Engine/EngineResources/WhiteSquareTexture", kinds.SAMPLERTYPE_COLOR,
         {"RGB": pins.MP_BASE_COLOR}),
        ("Normal", "/Engine/EngineMaterials/DefaultNormal", kinds.SAMPLERTYPE_NORMAL, {"RGB": pins.MP_NORMAL}),
        ("ORM", "/Engine/EngineMaterials/DefaultDiffuse_TC_Masks", kinds.SAMPLERTYPE_MASKS,
         {"R": pins.MP_AMBIENT_OCCLUSION, "G": pins.MP_ROUGHNESS, "B": pins.MP_METALLIC}),
    )):
        node = edit.create_material_expression(
            material, unreal.MaterialExpressionTextureSampleParameter2D, -400, 300 * i)
        node.set_editor_property("parameter_name", parameter)
        node.set_editor_property("texture", unreal.load_asset(default))
        node.set_editor_property("sampler_type", kind)
        for output, pin in outputs.items():
            edit.connect_material_property(node, output, pin)
    edit.recompile_material(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material)
    return material


def _paint(mesh, folder, stem):
    """Uses the three pictures saved beside the character."""
    import unreal

    look = _new(folder, "MI_Character", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(look, _material())
    settings = unreal.TextureCompressionSettings
    for parameter, compression in (("BaseColor", settings.TC_DEFAULT), ("Normal", settings.TC_NORMALMAP),
                                   ("ORM", settings.TC_MASKS)):
        task = unreal.AssetImportTask()
        task.set_editor_properties({"filename": f"{stem}_{parameter}.png", "destination_path": folder,
                                    "destination_name": f"T_{parameter}", "automated": True,
                                    "replace_existing": True})
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        texture = unreal.load_asset(f"{folder}/T_{parameter}")
        texture.set_editor_property("srgb", parameter == "BaseColor")
        texture.set_editor_property("compression_settings", compression)
        # The generator's normals point up where Unreal's point down.
        texture.set_editor_property("flip_green_channel", parameter == "Normal")
        unreal.EditorAssetLibrary.save_loaded_asset(texture)
        unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(look, parameter, texture)
    materials = mesh.get_editor_property("materials")
    for slot in materials:
        slot.set_editor_property("material_interface", look)
    mesh.set_editor_property("materials", materials)


def _rig(mesh, folder):
    """Tells Unreal which bones are the legs, arms and so on. Returns the rig."""
    import unreal

    rig = _new(folder, f"IK_{mesh.get_name()}", unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    control = unreal.IKRigController.get_controller(rig)
    control.set_skeletal_mesh(mesh)
    if not control.apply_auto_generated_retarget_definition():
        unreal.log_error(f"setup_generated: did not recognise the skeleton of {mesh.get_name()}")
    return rig


def _bend_legs(rig):
    """Lets each leg bend to put its foot somewhere, without moving the hips."""
    import unreal

    control = unreal.IKRigController.get_controller(rig)
    for chain, side in (("LeftLeg", "l"), ("RightLeg", "r")):
        goal = control.add_new_goal(f"{chain}Goal", f"foot_{side}")
        solver = control.add_solver("/Script/IKRig.IKRigLimbSolver")
        control.set_start_bone(f"thigh_{side}", solver)
        control.set_end_bone(f"foot_{side}", solver)
        control.connect_goal_to_solver(goal, solver)
        control.set_retarget_chain_goal(chain, goal)


def _height(mesh, *endings):
    """Height of a bone above the soles in the character's rest pose."""
    import unreal

    poses = unreal.AnimPoseExtensions
    pose = poses.get_reference_pose(mesh.get_editor_property("skeleton"))
    bone = next(b for b in poses.get_bone_names(pose) if str(b).endswith(endings))
    bounds = mesh.get_bounds()
    soles = bounds.origin.z - bounds.box_extent.z
    return poses.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation.z - soles


def _level_feet(control, mesh):
    """Aligning the legs tilts the feet with them. Turns them back to how they rest on the ground."""
    import unreal

    side_of = unreal.RetargetSourceOrTarget.TARGET
    poses, spaces = unreal.AnimPoseExtensions, unreal.AnimPoseSpaces
    pose = poses.get_reference_pose(mesh.get_editor_property("skeleton"))
    for side in "lr":
        turned = poses.get_bone_pose(pose, "pelvis", spaces.WORLD).rotation
        for bone in (f"thigh_{side}", f"calf_{side}"):
            turned = (turned * poses.get_bone_pose(pose, bone, spaces.LOCAL).rotation
                      * control.get_rotation_offset_for_retarget_pose_bone(bone, side_of))
        foot = f"foot_{side}"
        turned = turned * poses.get_bone_pose(pose, foot, spaces.LOCAL).rotation
        level = poses.get_bone_pose(pose, foot, spaces.WORLD).rotation
        control.set_rotation_offset_for_retarget_pose_bone(foot, turned.inversed() * level, side_of)


def _copy_clips(donor, target, folder):
    """Remakes the clips of the character in the donor folder for the target."""
    import unreal

    source = setup_player._assets(donor, unreal.SkeletalMesh)[0]

    sides = unreal.RetargetSourceOrTarget
    retargeter = _new(folder, "RTG_Mixamo", unreal.IKRetargeter, unreal.IKRetargetFactory())
    control = unreal.IKRetargeterController.get_controller(retargeter)
    rigs = {sides.SOURCE: _rig(source, folder), sides.TARGET: _rig(target, folder)}
    _bend_legs(rigs[sides.TARGET])
    for side, mesh in ((sides.SOURCE, source), (sides.TARGET, target)):
        control.set_ik_rig(side, rigs[side])
        control.set_preview_mesh(side, mesh)
    control.add_default_ops()
    names = [str(control.get_op_name(i)) for i in range(control.get_num_retarget_ops())]
    # These clips play on the spot, so the root bone stays on the ground.
    control.set_retarget_op_enabled(names.index("Root Motion"), False)
    chains = control.add_retarget_op("/Script/IKRig.IKRetargetIKChainsOp")
    control.set_parent_op_by_name(control.get_op_name(chains), "Run IK Rig")
    for side in rigs:
        control.assign_ik_rig_to_all_ops(side, rigs[side])
    control.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
    control.auto_align_all_bones(sides.TARGET)
    _level_feet(control, target)

    # Feet go where they were in the clip. Otherwise they hover and stand too close together,
    # because the hips are narrower. The hips go there too, but at a height that suits the legs.
    hips = control.get_op_controller(names.index("Pelvis Motion"))
    settings = hips.get_settings()
    settings.set_editor_property("blend_to_source_translation", 1.0)
    settings.set_editor_property("blend_to_source_translation_weights", unreal.Vector(1, 1, 0))
    hips.set_settings(settings)
    lift = _height(target, "foot_l") - _height(source, "LeftFoot")
    feet = next(control.get_op_controller(i) for i in range(control.get_num_retarget_ops())
                if isinstance(control.get_op_controller(i), unreal.IKRetargetIKChainsController))
    settings = feet.get_settings()
    limbs = []
    for chain in ("LeftLeg", "RightLeg"):
        limb = unreal.RetargetIKChainSettings()
        limb.set_editor_properties({"target_chain_name": chain, "enable_ik": True, "blend_to_source": 1.0,
                                    "static_offset": unreal.Vector(0, 0, lift)})
        limbs.append(limb)
    settings.set_editor_property("chains_to_retarget", limbs)
    feet.set_settings(settings)
    unreal.log(f"setup_generated: ankles {lift:+.1f} cm")

    inputs = unreal.IKRetargetBatchOperationInputs()
    inputs.set_editor_properties({
        "assets_to_retarget": [unreal.EditorAssetLibrary.find_asset_data(clip.get_path_name())
                               for clip in setup_player._assets(donor, unreal.AnimSequence)],
        "source_mesh": source, "target_mesh": target, "ik_retarget_asset": retargeter,
        "target_path": f"{folder}/Animations", "overwrite_existing_files": True,
    })
    made = unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
    unreal.log(f"setup_generated: copied {len(made)} clips from {donor}")


def run(character, name, look=None):
    """Makes the character the player, or the enemy look with the given name (DA_Enemy is the first)."""
    import unreal

    folder = f"/Game/Characters/{name}"  # ignored by git: the clips are Mixamo's
    if not setup_player._assets(folder, unreal.SkeletalMesh):
        setup_player._import(character, folder, name)
    mesh = setup_player._assets(folder, unreal.SkeletalMesh)[0]
    _paint(mesh, folder, os.path.splitext(character)[0])
    _copy_clips(ENEMY_CLIPS if look else PLAYER_CLIPS, mesh, folder)
    unreal.EditorAssetLibrary.save_directory(folder, only_if_is_dirty=False, recursive=True)
    if look:
        import setup_enemy

        setup_enemy.run(folder, look=look)
    else:
        setup_player.use(folder)
