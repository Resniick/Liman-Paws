"""Gives the cats their voices: brings in the meows from SourceAudio/Cat, and synthesizes hissing and purring.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_cat_voice.py
Then: Tools/run-editor-script.ps1 -Script Tools/import_cat.py

What a file is for shows in how its name begins: meow (friendly), yowl (demanding) or kaptan (the old cat, one file).
Tools/blender/make_meow.py makes them. To use recordings instead, put them there in place of the others, and say in
AUDIO_CREDITS.md where they come from.
"""
import glob
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import liman_assets
import liman_import
from liman_sound import ENVELOPE, FILTER, LADDER, LFO, MULTIPLY_AUDIO, NOISE, SAW, Sound, mixer

FOLDER = "/Game/Cat/Voice"
FROM = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "SourceAudio", "Cat"))
FORMATS = (".wav", ".mp3", ".ogg", ".flac")


def envelope(s, attack, decay):
    return s.add(ENVELOPE, {
        "Trigger": s.on_play, "Attack Time": attack, "Decay Time": decay, "Attack Curve": 0.7, "Decay Curve": 1.3})


def hiss():
    s = Sound("MS_CatHiss", one_shot=True)
    loudness = envelope(s, 0.05, 0.7)
    air = s.add(NOISE, {})
    teeth = s.add(FILTER, {"In": s.out(air, "Audio"), "Cutoff Frequency": 5200.0, "Resonance": 1.2})
    throat = s.add(FILTER, {"In": s.out(air, "Audio"), "Cutoff Frequency": 2100.0, "Resonance": 1.5})
    mix = s.add(mixer(2), {
        "In 0": s.out(teeth, "Band Pass"), "Gain 0": 5.5, "In 1": s.out(throat, "Band Pass"), "Gain 1": 2.8})
    s.play(s.out(s.add(MULTIPLY_AUDIO, {
        "PrimaryOperand": s.out(mix, "Out"), "AdditionalOperands": s.out(loudness, "Out Envelope")}), "Out"))
    s.finish_on(s.out(loudness, "On Done"))
    s.save(FOLDER)


def purr():
    """About 26 pulses a second, louder breathing in than out.

    Small speakers cannot play 26 Hz, so most of the sound is the overtones and the breath fluttering with it.
    """
    s = Sound("MS_CatPurr", one_shot=False)
    pulse = s.add(SAW, {"Frequency": 26.0})
    rumble = s.add(LADDER, {"In": s.out(pulse, "Audio"), "Cutoff Frequency": 620.0, "Resonance": 1.2})
    chest = s.add(FILTER, {"In": s.out(rumble, "Out"), "Cutoff Frequency": 210.0, "Resonance": 1.4})
    air = s.add(NOISE, {})
    breath_tone = s.add(FILTER, {"In": s.out(air, "Audio"), "Cutoff Frequency": 420.0, "Resonance": 1.0})
    flutter = s.add(LFO, {"Frequency": 26.0, "Min Value": 0.1, "Max Value": 1.0})
    breath = s.add(MULTIPLY_AUDIO, {
        "PrimaryOperand": s.out(breath_tone, "Band Pass"), "AdditionalOperands": s.out(flutter, "Out")})
    mix = s.add(mixer(2), {
        "In 0": s.out(chest, "Band Pass"), "Gain 0": 1.6, "In 1": s.out(breath, "Out"), "Gain 1": 3.0})
    breathing = s.add(LFO, {"Frequency": 0.75, "Min Value": 0.45, "Max Value": 1.0})
    s.play(s.out(s.add(MULTIPLY_AUDIO, {
        "PrimaryOperand": s.out(mix, "Out"), "AdditionalOperands": s.out(breathing, "Out")}), "Out"))
    s.save(FOLDER)


def recorded(kind, name):
    """Brings in every file of a kind as name1, name2 and so on, and forgets those there were more of before."""
    files = [file for file in sorted(glob.glob(os.path.join(FROM, f"{kind}*"))) if file.lower().endswith(FORMATS)]
    if not files:
        raise RuntimeError(f"There is no {kind} in SourceAudio/Cat")
    for number, file in enumerate(files, 1):
        path = f"{FOLDER}/{name}{number}"
        sound = liman_import.bring(file, path, factory=unreal.SoundFactory())
        liman_assets.save(sound, path)
        unreal.log(f"{path}: {sound.get_editor_property('duration'):.2f} s")
    number = len(files) + 1
    while unreal.EditorAssetLibrary.does_asset_exist(f"{FOLDER}/{name}{number}"):
        unreal.EditorAssetLibrary.delete_asset(f"{FOLDER}/{name}{number}")
        number += 1


recorded("meow", "SW_CatMeow")
recorded("yowl", "SW_CatYowl")
recorded("kaptan", "SW_KaptanMeow")
hiss()
purr()
unreal.log("make_cat_voice done")
