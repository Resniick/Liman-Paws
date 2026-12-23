"""Synthesizes small sounds of the world: a splash, a find and a pet.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_world_sounds.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from liman_sound import ENVELOPE, FILTER, MULTIPLY_AUDIO, NOISE, SINE, Sound, mixer

FOLDER = "/Game/Audio/World"


def faded(s, audio, attack, decay):
    """Shapes a sound over time and ends it."""
    shape = s.add(ENVELOPE, {
        "Trigger": s.on_play, "Attack Time": attack, "Decay Time": decay, "Attack Curve": 0.8, "Decay Curve": 2.2})
    s.play(s.out(s.add(MULTIPLY_AUDIO, {
        "PrimaryOperand": audio, "AdditionalOperands": s.out(shape, "Out Envelope")}), "Out"))
    s.finish_on(s.out(shape, "On Done"))


def splash():
    s = Sound("MS_Splash", one_shot=True)
    spray = s.add(NOISE, {})
    body = s.add(FILTER, {"In": s.out(spray, "Audio"), "Cutoff Frequency": 700.0, "Resonance": 1.0})
    drops = s.add(FILTER, {"In": s.out(spray, "Audio"), "Cutoff Frequency": 3600.0, "Resonance": 1.0})
    mix = s.add(mixer(2), {
        "In 0": s.out(body, "Band Pass"), "Gain 0": 6.0, "In 1": s.out(drops, "Band Pass"), "Gain 1": 2.0})
    faded(s, s.out(mix, "Out"), 0.015, 0.7)
    s.save(FOLDER)


def chime(name, notes, decay, attack=0.005):
    """Soft bell: a few pure notes together. notes is [(Hz, loudness)]."""
    s = Sound(name, one_shot=True)
    pins = {}
    for index, (pitch, gain) in enumerate(notes):
        pins[f"In {index}"] = s.out(s.add(SINE, {"Frequency": pitch}), "Audio")
        pins[f"Gain {index}"] = gain
    faded(s, s.out(s.add(mixer(len(notes)), pins), "Out"), attack, decay)
    s.save(FOLDER)


splash()
chime("MS_Shiny", [(1318.5, 0.22), (1975.5, 0.16), (2637.0, 0.07)], decay=0.7)
chime("MS_Pet", [(523.3, 0.2), (659.3, 0.16), (784.0, 0.14)], decay=1.1, attack=0.03)
unreal.log("make_world_sounds done")
