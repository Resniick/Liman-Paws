"""Synthesizes the cat's voice. No recordings are used.

Run with: Tools/run-editor-script.ps1 -Script Tools/make_cat_voice.py

A voice is a buzzing source (a sawtooth) shaped by the mouth. Opening the mouth moves a band-pass filter upwards,
which is what turns a buzz into "meow".
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from liman_sound import (
    ENVELOPE, FILTER, LADDER, LFO, MAP_RANGE, MULTIPLY_AUDIO, NOISE, SAW, SINE, Sound, mixer)

FOLDER = "/Game/Cat/Voice"


def envelope(s, attack, decay):
    return s.add(ENVELOPE, {
        "Trigger": s.on_play, "Attack Time": attack, "Decay Time": decay, "Attack Curve": 0.7, "Decay Curve": 1.3})


def scaled(s, value, low, high):
    """Stretches a 0 to 1 value to a range."""
    node = s.add(MAP_RANGE, {
        "In": value, "In Range A": 0.0, "In Range B": 1.0, "Out Range A": low, "Out Range B": high, "Clamped": True})
    return s.out(node, "Out Value")


def meow(name, attack, decay, pitch, mouth, roll, gain):
    """pitch and mouth are (closed, open) in Hz. roll is how strongly the voice trembles, from 0 to 1."""
    s = Sound(name, one_shot=True)
    loudness = envelope(s, attack, decay)
    opening = envelope(s, attack * 2.2, decay * 0.8)
    open_amount = s.out(opening, "Out Envelope")
    note = scaled(s, open_amount, *pitch)

    buzz = s.add(SAW, {"Frequency": note})
    body = s.add(SINE, {"Frequency": note})
    formant = s.add(FILTER, {
        "In": s.out(buzz, "Audio"), "Cutoff Frequency": scaled(s, open_amount, *mouth), "Resonance": 2.0})
    nose = s.add(FILTER, {"In": s.out(buzz, "Audio"), "Cutoff Frequency": 3100.0, "Resonance": 2.0})
    voice = s.add(mixer(3), {
        "In 0": s.out(formant, "Band Pass"), "Gain 0": 0.8 * gain,
        "In 1": s.out(body, "Audio"), "Gain 1": 0.22 * gain,
        "In 2": s.out(nose, "Band Pass"), "Gain 2": 0.16 * gain})

    tremble = s.add(LFO, {"Frequency": 27.0, "Min Value": 1.0 - roll, "Max Value": 1.0})
    rolled = s.add(MULTIPLY_AUDIO, {
        "PrimaryOperand": s.out(voice, "Out"), "AdditionalOperands": s.out(tremble, "Out")})
    s.play(s.out(s.add(MULTIPLY_AUDIO, {
        "PrimaryOperand": s.out(rolled, "Out"), "AdditionalOperands": s.out(loudness, "Out Envelope")}), "Out"))
    s.finish_on(s.out(loudness, "On Done"))
    s.save(FOLDER)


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


meow("MS_CatChirp", attack=0.05, decay=0.40, pitch=(430.0, 700.0), mouth=(850.0, 2100.0), roll=0.45, gain=0.8)
meow("MS_CatYowl", attack=0.16, decay=0.85, pitch=(360.0, 540.0), mouth=(700.0, 1600.0), roll=0.12, gain=0.9)
hiss()
purr()
unreal.log("make_cat_voice done")
