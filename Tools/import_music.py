"""Imports the music in SourceAudio/Music and builds the tension layer used when there is no combat track.

Run with: Tools/run-editor-script.ps1 -Script Tools/import_music.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from liman_sound import LADDER, LFO, MULTIPLY_AUDIO, SAW, SINE, Sound, mixer

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
FORMATS = (".mp3", ".wav", ".ogg", ".flac")


def import_folder(mood):
    source = os.path.join(PROJECT, "SourceAudio", "Music", mood)
    tasks = []
    for file in sorted(os.listdir(source)):
        name, extension = os.path.splitext(file)
        if extension.lower() not in FORMATS:
            continue
        task = unreal.AssetImportTask()
        task.filename = os.path.join(source, file)
        task.destination_path = f"/Game/Audio/Music/{mood}"
        task.destination_name = "SW_" + "".join(word.capitalize() for word in name.split("_"))
        task.automated = task.replace_existing = task.save = True
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for task in tasks:
        path = f"{task.destination_path}/{task.destination_name}"
        track = unreal.load_asset(path)
        if not track:
            raise RuntimeError(f"Could not import {task.filename}")
        unreal.log(f"imported {path}, {track.get_editor_property('duration'):.0f} s")


def build_tension_bed():
    """A low, slowly breathing drone. Two notes a half step apart give the unease."""
    s = Sound("MS_TensionBed", one_shot=False)
    root = s.add(SINE, {"Frequency": 55.0})
    clash = s.add(SINE, {"Frequency": 58.27})
    brightness = s.add(LFO, {"Frequency": 0.07, "Min Value": 140.0, "Max Value": 420.0})
    growl = s.add(SAW, {"Frequency": 110.4})
    dark_growl = s.add(LADDER, {
        "In": s.out(growl, "Audio"), "Cutoff Frequency": s.out(brightness, "Out"), "Resonance": 1.5})
    mix = s.add(mixer(3), {
        "In 0": s.out(root, "Audio"), "Gain 0": 0.45,
        "In 1": s.out(clash, "Audio"), "Gain 1": 0.18,
        "In 2": s.out(dark_growl, "Out"), "Gain 2": 0.25})
    pulse = s.add(LFO, {"Frequency": 0.9, "Min Value": 0.55, "Max Value": 1.0})
    s.play(s.out(s.add(MULTIPLY_AUDIO, {
        "PrimaryOperand": s.out(mix, "Out"), "AdditionalOperands": s.out(pulse, "Out")}), "Out"))
    s.save("/Game/Audio/Music")


def goes_round(mood):
    """A song that begins again when it ends."""
    import_folder(mood)
    for path in unreal.EditorAssetLibrary.list_assets(f"/Game/Audio/Music/{mood}", recursive=False):
        track = unreal.load_asset(path)
        track.set_editor_property("looping", True)
        unreal.EditorAssetLibrary.save_loaded_asset(track)


goes_round("Club")
goes_round("Radio")
import_folder("Ambient")
import_folder("Combat")
build_tension_bed()
unreal.log("import_music done")
