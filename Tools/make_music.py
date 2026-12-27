"""Computes the two songs that are ours: the rave at the cats' club and the pop on the car radio. Notes and sounds are
worked out here from nothing; there are no samples and nothing from any other song.

Run with: Tools/run-blender.ps1 -Script Tools/make_music.py   (for Blender's numpy; Blender itself is not used)
"""
import os
import wave

import numpy as np

RATE = 44100
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def hz(note):
    """A note as semitones above or below the A above middle C."""
    return 440.0 * 2 ** (note / 12.0)


def seconds(length):
    return np.arange(int(length * RATE)) / RATE


def fade(t, attack, release):
    return np.clip(t / attack, 0, 1) * np.clip((t[-1] - t) / release, 0, 1)


def saw(freq, t, spread=0.0, voices=1):
    out = 0
    for i in range(voices):
        off = (i - (voices - 1) / 2) * spread
        out = out + 2 * np.mod(t * freq * (1 + off) + i * 0.37, 1.0) - 1
    return out / voices


def soften(x, cutoff):
    """Takes away what is above the cutoff, in Hz."""
    spectrum = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    return np.fft.irfft(spectrum / (1 + (f / cutoff) ** 4), len(x))


def kick(deep=52.0):
    t = seconds(0.32)
    phase = 2 * np.pi * (deep * t + 110 * 0.035 * (1 - np.exp(-t / 0.035)))
    return np.sin(phase) * np.exp(-t / 0.11) * fade(t, 0.001, 0.05)


def noise(length, decay, low, dice):
    t = seconds(length)
    x = dice.standard_normal(len(t))
    x = x - soften(x, low)
    return x * np.exp(-t / decay) * fade(t, 0.001, 0.01)


class Song:
    def __init__(self, bpm, bars):
        self.beat = 60.0 / bpm
        self.length = bars * 4 * self.beat
        self.out = np.zeros(int(self.length * RATE))

    def put(self, at, sound, loud=1.0):
        """At so many beats. What runs over the end comes in again at the start, so that the song goes round without a seam."""
        start = int(at * self.beat * RATE)
        index = (start + np.arange(len(sound))) % len(self.out)
        np.add.at(self.out, index, sound * loud)

    def save(self, *where):
        path = os.path.join(ROOT, "SourceAudio", "Music", *where)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        x = self.out / np.max(np.abs(self.out)) * 1.6
        x = np.tanh(x) * 0.86
        with wave.open(path, "wb") as file:
            file.setnchannels(1)
            file.setsampwidth(2)
            file.setframerate(RATE)
            file.writeframes((x * 32767).astype("<i2").tobytes())
        print(f"made {path}: {self.length:.1f} s")


def rave():
    """128 beats a minute, in A minor, sixteen bars: it builds, drops out for two bars, and comes back."""
    song, dice = Song(128, 16), np.random.default_rng(9)
    bassline = [-36, -36, -36, -24, -36, -36, -33, -31]
    chords = [(0, 3, 7), (-4, 0, 3), (-2, 2, 5), (-5, -2, 2)]
    hook = [0, None, 12, None, 7, None, 10, 12, None, 7, None, 3, 5, None, 7, None]
    for bar in range(16):
        quiet, start = bar in (8, 9), bar * 4
        root = chords[(bar // 2) % 4][0]
        for beat in range(4):
            if not quiet:
                song.put(start + beat, kick(), 1.0)
                song.put(start + beat + 0.5, noise(0.09, 0.025, 7000, dice), 0.22)
                if beat in (1, 3):
                    song.put(start + beat, noise(0.2, 0.05, 1200, dice), 0.3)
        for i, step in enumerate(bassline):
            t = seconds(song.beat * 0.42)
            note = saw(hz(step + root), t, 0.006, 3) * fade(t, 0.004, 0.05)
            if i % 2 and not quiet:                                       # between the kicks, where there is room
                song.put(start + i * 0.5, soften(note, 700), 0.55)
        t = seconds(song.beat * 4)
        pad = sum(saw(hz(n - 12), t, 0.004, 5) for n in chords[(bar // 2) % 4]) * fade(t, 0.35, 0.5)
        song.put(start, soften(pad, 1400 if quiet else 900), 0.16 if quiet else 0.09)
        if bar >= 4:
            for i, step in enumerate(hook):
                if step is not None:
                    t = seconds(song.beat * 0.24)
                    note = saw(hz(step + root), t, 0.008, 3) * np.exp(-t / 0.09) * fade(t, 0.003, 0.02)
                    song.put(start + i * 0.25, soften(note, 3500 if bar >= 10 else 1800), 0.3)
    for i in range(16):                                                     # a roll of snares back into the beat
        song.put(38 + i * 0.125, noise(0.08, 0.03, 1500, dice), 0.1 + i * 0.018)
    song.save("Club", "kitten_rave.wav")


def pop():
    """104 beats a minute, in C, sixteen bars: a sunny tune for driving with the window down."""
    song, dice = Song(104, 16), np.random.default_rng(31)
    # C, G, A minor, F: the root and the two notes above it.
    chords = [(-9, -5, -2), (-14, -10, -7), (-12, -9, -5), (-16, -12, -9)]
    verse = [(0, 3, 1), (1, 3, 0.5), (1.5, 5, 0.5), (2, 7, 1.5), (4, 5, 1), (5, 3, 0.5), (5.5, 2, 0.5), (6, -2, 1.5),
             (8, 0, 1), (9, 3, 0.5), (9.5, 7, 0.5), (10, 10, 1.5), (12, 8, 0.75), (12.75, 7, 0.75), (13.5, 3, 0.5), (14, 5, 1.5)]
    refrain = [(0, 7, 0.5), (0.5, 7, 0.5), (1, 10, 1), (2, 12, 1.5), (4, 10, 0.5), (4.5, 7, 0.5), (5, 5, 1), (6, 7, 1.5),
               (8, 8, 0.5), (8.5, 8, 0.5), (9, 7, 1), (10, 3, 1.5), (12, 5, 1), (13, 7, 0.5), (13.5, 5, 0.5), (14, 3, 2)]

    def ring(note, length, bright):
        t = seconds(length)
        f = hz(note)
        x = np.sin(2 * np.pi * f * t + bright * np.exp(-t / 0.3) * np.sin(2 * np.pi * f * t)) + 0.2 * np.sin(4 * np.pi * f * t)
        return x * np.exp(-t / (0.5 + length * 0.3)) * fade(t, 0.006, 0.06)

    for bar in range(16):
        start, chord = bar * 4, chords[bar % 4]
        song.put(start, kick(60), 0.7)
        song.put(start + 2, kick(60), 0.7)
        song.put(start + 2.75, kick(60), 0.35)
        for beat in (1, 3):
            song.put(start + beat, noise(0.18, 0.045, 1400, dice), 0.26)
        for i in range(8):
            song.put(start + i * 0.5, noise(0.05, 0.012, 8000, dice), 0.13 if i % 2 else 0.08)
        for at, step, length in ((0, 0, 0.9), (1.5, 0, 0.4), (2, 7, 0.9), (3, 0, 0.45), (3.5, 4, 0.45)):
            t = seconds(song.beat * length)
            f = hz(chord[0] - 12 + step)
            song.put(start + at, (np.sin(2 * np.pi * f * t) + 0.3 * np.sin(4 * np.pi * f * t)) * fade(t, 0.008, 0.06), 0.42)
        for at in (0.5, 1.5, 2.5, 3.5):                                     # chords on the off beats
            for note in chord:
                song.put(start + at, ring(note, song.beat * 0.4, 1.2), 0.09)
    for block, tune in enumerate((verse, verse, refrain, refrain)):
        for at, step, length in tune:
            song.put(block * 16 + at, ring(step, song.beat * length, 2.2), 0.3)
    song.save("Radio", "window_down.wav")


rave()
pop()
