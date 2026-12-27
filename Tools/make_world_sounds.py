"""Synthesizes small sounds of the world: a splash, a find, a pet, the bell of the tram, motors and horns, and things that break.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_world_sounds.py
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from liman_sound import ENVELOPE, FILTER, LADDER, MULTIPLY_AUDIO, NOISE, SAW, SINE, Sound, mixer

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


def crash(name, notes, rush, decay):
    """Something hard breaking: a burst of noise with the ring of the pieces in it. rush is [(Hz, loudness)]."""
    s = Sound(name, one_shot=True)
    noise = s.add(NOISE, {})
    pins, index = {}, 0
    for cutoff, gain in rush:
        pins[f"In {index}"] = s.out(s.add(FILTER, {"In": s.out(noise, "Audio"), "Cutoff Frequency": cutoff, "Resonance": 2.0}), "Band Pass")
        pins[f"Gain {index}"] = gain
        index += 1
    for pitch, gain in notes:
        pins[f"In {index}"] = s.out(s.add(SINE, {"Frequency": pitch}), "Audio")
        pins[f"Gain {index}"] = gain
        index += 1
    faded(s, s.out(s.add(mixer(index), pins), "Out"), 0.002, decay)
    s.save(FOLDER)


splash()
crash("MS_GlassBreak", [(3140.0, 0.12), (4370.0, 0.10), (5830.0, 0.08), (7290.0, 0.05)], [(4600.0, 2.2), (8200.0, 1.4)], decay=0.5)
crash("MS_PotBreak", [(395.0, 0.16), (640.0, 0.10)], [(520.0, 4.5), (1900.0, 1.6)], decay=0.32)
chime("MS_Shiny", [(1318.5, 0.22), (1975.5, 0.16), (2637.0, 0.07)], decay=0.7)
chime("MS_Pet", [(523.3, 0.2), (659.3, 0.16), (784.0, 0.14)], decay=1.1, attack=0.03)
chime("MS_TramBell", [(1174.7, 0.20), (1187.0, 0.12), (2806.0, 0.09), (4730.0, 0.05)], decay=1.3, attack=0.002)   # a brass bell, a little out of tune with itself
unreal.log("make_world_sounds done")


def horn():
    """Two notes, not quite in tune, as of a small car whose driver is not really angry."""
    s = Sound("MS_Horn", one_shot=True)
    pins = {}
    for index, (pitch, gain) in enumerate([(415.0, 0.16), (523.0, 0.14)]):
        reed = s.add(SAW, {"Frequency": pitch})
        pins[f"In {index}"] = s.out(s.add(FILTER, {"In": s.out(reed, "Audio"), "Cutoff Frequency": 1500.0, "Resonance": 1.6}), "Band Pass")
        pins[f"Gain {index}"] = gain * 3.0
    faded(s, s.out(s.add(mixer(2), pins), "Out"), 0.012, 0.42)
    s.save(FOLDER)


def hum():
    """A motor and its tires on the road. Its pitch is turned with the speed."""
    s = Sound("MS_TrafficHum", one_shot=False)
    motor = s.add(LADDER, {"In": s.out(s.add(SAW, {"Frequency": 74.0}), "Audio"), "Cutoff Frequency": 340.0, "Resonance": 1.2})
    second = s.add(LADDER, {"In": s.out(s.add(SAW, {"Frequency": 111.7}), "Audio"), "Cutoff Frequency": 420.0, "Resonance": 1.2})
    noise = s.add(NOISE, {})
    tires = s.add(FILTER, {"In": s.out(noise, "Audio"), "Cutoff Frequency": 780.0, "Resonance": 0.8})
    s.play(s.out(s.add(mixer(3), {"In 0": s.out(motor, "Out"), "Gain 0": 0.20, "In 1": s.out(second, "Out"), "Gain 1": 0.12, "In 2": s.out(tires, "Band Pass"), "Gain 2": 0.55}), "Out"))
    s.save(FOLDER)


horn()
hum()
