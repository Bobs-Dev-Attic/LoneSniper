"""Imports the prepared sounds and builds /Game/Audio/DA_Sounds, which the game plays from.

First run Audio/prepare_sounds.py. Then in Unreal: Window > Output Log, switch the command
box from Cmd to Python, and:

    import setup_sounds; setup_sounds.run("C:/path/to/LoneSniper/Saved/Sounds")

Volumes come from Audio/takes.csv the first time only; change them in DA_Sounds afterwards.
"""

import csv
import glob
import os
import re

FOLDER = "/Game/Audio"


def takes_of(name, files):
    """The files <name>_1.wav, <name>_2.wav, ... in order."""
    found = [(int(m[1]), f) for f in files if (m := re.fullmatch(re.escape(name) + r"_(\d+)\.wav", os.path.basename(f)))]
    return [f for _, f in sorted(found)]


def run(source):
    import unreal

    table = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Audio", "takes.csv")
    with open(table, encoding="utf-8") as file:
        rows = list(csv.DictReader(file))
    files = glob.glob(os.path.join(source, "*.wav"))

    tasks = []
    for path in files:
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", path)
        task.set_editor_property("destination_path", f"{FOLDER}/Takes")
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        tasks.append(task)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    tools.import_asset_tasks(tasks)

    path = f"{FOLDER}/DA_Sounds"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        library = unreal.EditorAssetLibrary.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.SoundLibrary)
        library = tools.create_asset("DA_Sounds", FOLDER, unreal.SoundLibrary, factory)

    old = {str(k): v.get_editor_property("volume") for k, v in library.get_editor_property("sounds").items()}
    sounds = unreal.Map(unreal.Name, unreal.SoundTakes)
    total = 0
    for row in rows:
        name = row["Id"]
        waves = []
        for file in takes_of(name, files):
            wave = unreal.EditorAssetLibrary.load_asset(f"{FOLDER}/Takes/{os.path.splitext(os.path.basename(file))[0]}")
            if wave:
                wave.set_editor_property("looping", name.endswith("_loop"))
                waves.append(wave)
        if not waves:
            unreal.log_warning(f"setup_sounds: nothing for {name}")
        entry = unreal.SoundTakes()
        entry.set_editor_property("takes", waves)
        entry.set_editor_property("volume", old.get(name, float(row["Volume"])))
        sounds[name] = entry
        total += len(waves)
    library.set_editor_property("sounds", sounds)
    unreal.EditorAssetLibrary.save_directory(FOLDER, only_if_is_dirty=False, recursive=True)
    unreal.log(f"setup_sounds: {total} takes for {len(rows)} sounds saved in {path}")
