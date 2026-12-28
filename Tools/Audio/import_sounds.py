"""Imports the WAV files in the wav folder beside this script into /Game/Audio, under the names the app looks for.
Safe to run again after replacing a WAV file.

UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<full path to this file>"
    -EnablePlugins=PythonScriptPlugin -unattended -nosplash
"""
import os
import unreal

FOLDER = "/Game/Audio"
WAVS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wav")
# Asset name, and whether it loops.
SOUNDS = {"SFX_Success": False, "SFX_Failure": False, "SFX_Unlock": False, "SFX_Reveal": False, "SFX_Sonar": False,
          "MUS_Ambient": True, "ENG_Ship": True, "ENG_Helicopter": True, "ENG_Plane": True}

for name, loops in SOUNDS.items():
    source = os.path.join(WAVS, name + ".wav")
    if not os.path.isfile(source):
        raise RuntimeError("TLDM audio: missing " + source)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    path = FOLDER + "/" + name
    sound = unreal.EditorAssetLibrary.load_asset(path)
    if not isinstance(sound, unreal.SoundWave):
        raise RuntimeError("TLDM audio: could not import " + path)
    sound.set_editor_property("looping", loops)
    if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError("TLDM audio: could not save " + path)
    unreal.log("TLDM audio: {} imported, {:.2f} s, looping={}".format(
        name, sound.get_editor_property("duration"), sound.get_editor_property("looping")))
