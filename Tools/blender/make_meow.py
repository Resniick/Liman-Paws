"""Synthesizes the meows, without any recording. Blender is only used for the Python that comes with it.

Run with: Tools/run-blender.ps1 -Script Tools/blender/make_meow.py
Then: Tools/run-editor-script.ps1 -Script Tools/make_cat_voice.py

A meow is made the way a cat makes it. The vocal cords give a buzz with a pitch that rises and falls. The throat and
mouth let some of its overtones through better than others. Those loud spots, the formants, move as the mouth opens and
closes, which is what the ear hears as "m-i-a-o-w". Breath, a trembling pitch and a rough edge make it alive.

Pictures of the sounds go to Saved/SoundCheck, with what was measured.
"""
import os
import sys
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT, CHECK = os.path.join(ROOT, "SourceAudio", "Cat"), os.path.join(ROOT, "Saved", "SoundCheck")
RATE, STEP = 48000, 240  # samples a second, and samples between two looks at the mouth

# Formants in Hz for a throat about 9 cm long.
MOUTH = {
    "m": (420, 1750, 3500, 5600, 7700),   # shut: it hums through the nose
    "i": (760, 2750, 4250, 6000, 8000),
    "e": (1000, 2550, 4300, 6000, 8000),
    "a": (1420, 2350, 4350, 6100, 8100),  # wide open
    "o": (980, 1750, 4050, 5900, 7900),
    "u": (640, 1350, 3800, 5700, 7800),
}
OPEN = {"m": 0.10, "i": 0.50, "e": 0.75, "a": 1.0, "o": 0.70, "u": 0.30}


def smooth(values, width):
    if width < 2:
        return values
    bell = np.hanning(int(width) + 2)[1:-1]
    padded = np.pad(values, (len(bell), len(bell)), mode="edge")
    return np.convolve(padded, bell / bell.sum(), "same")[len(bell):-len(bell)]


def curve(points, at, soft):
    """Through points of (share of the time, value), without corners."""
    return smooth(np.interp(at, [p[0] for p in points], [p[1] for p in points]), soft * len(at))


def drift(dice, count, rate, speed):
    """A slow random wobble of about 1."""
    coarse = dice.normal(size=int(count / rate * speed) + 4)
    return smooth(np.interp(np.arange(count) * speed / rate, np.arange(len(coarse)), coarse), rate / speed)


def throat(formants, widths, f):
    """How well a tone of f Hz comes through, as a complex number."""
    through = np.ones(np.broadcast(formants[0], f).shape, complex)
    for center, width in zip(formants, widths):
        through = through * center ** 2 / (center ** 2 - f ** 2 + 1j * width * f)
    return through


def meow(seconds, pitch, mouth, loud, seed, size=1.0, breath=0.05, rough=0.0, trill=0.0):
    """pitch and loud are (share of the time, value), mouth is (share of the time, letter). A bigger cat has a longer throat."""
    dice = np.random.default_rng(seed)
    count = int(seconds * RATE)
    at = np.arange(count) / count
    looks = np.arange(0, count + STEP, STEP) / count
    effort = np.clip(curve(loud, at, 0.05), 0, None)
    f0 = curve(pitch, at, 0.17) * (1 + 0.010 * drift(dice, count, RATE, 7) + 0.0045 * drift(dice, count, RATE, 45))
    turns = np.cumsum(f0) / RATE

    letters = [(p, MOUTH[letter]) for p, letter in mouth]
    formants = [curve([(p, f[i]) for p, f in letters], looks, 0.07) / size * (1 + 0.012 * drift(dice, len(looks), RATE / STEP, 6)) for i in range(5)]
    opening = curve([(p, OPEN[letter]) for p, letter in mouth], looks, 0.05)
    # A wide mouth lets energy out, so its formants are broader.
    widths = [base * (0.8 + 0.7 * opening) for base in (130, 190, 300, 420, 600)]
    force = np.interp(looks, at, effort)
    slow_f0 = np.interp(looks, at, f0)

    sound = np.zeros(count)
    for k in range(1, int(15000 / f0.min()) + 1):
        f = slow_f0 * k
        tilt = k ** -(1.35 - 0.95 * np.clip(force, 0, 1))  # A louder voice is a brighter one.
        through = throat(formants, widths, f) * tilt * np.clip((15500 - f) / 1500, 0, 1) * (1 + (f / 3600) ** 2)  # and a small throat has more formants than these five
        shimmer = 1 + 0.07 * drift(dice, len(looks), RATE / STEP, 16)
        strength = np.interp(at, looks, np.abs(through) * shimmer)
        shift = np.interp(at, looks, np.unwrap(np.angle(through)))
        sound += strength * np.sin(2 * np.pi * k * turns + shift)
    # Vocal cords do not close alike every time: every other pulse is weaker, most of all as the voice breaks off.
    edge = rough * (0.35 + 0.65 * np.clip(np.abs(at - 0.45) * 2.4 - 0.35, 0, 1)) * (1 + 0.5 * drift(dice, count, RATE, 9))
    sound *= 1 + np.clip(edge, 0, 0.6) * np.sin(np.pi * turns)
    if trill:  # "Mrr": the tongue flutters at the start.
        flutter = trill * np.clip(1 - at / 0.30, 0, 1) ** 0.6
        sound *= 1 - flutter * (0.5 + 0.5 * np.sin(2 * np.pi * np.cumsum(26 + 3 * drift(dice, count, RATE, 5)) / RATE))

    # Breath goes the same way as the voice, in puffs.
    size_fft, hop = 1024, 256
    noise, air = dice.normal(size=count + size_fft), np.zeros(count + size_fft)
    window, tones = np.hanning(size_fft), np.fft.rfftfreq(size_fft, 1 / RATE)
    for start in range(0, count, hop):
        now = start / count
        shape = np.abs(throat([np.interp(now, looks, f) for f in formants], [np.interp(now, looks, w) * 1.5 for w in widths], tones))
        shape *= np.clip(tones / 900, 0, 1) * np.clip((14000 - tones) / 5000, 0, 1)
        air[start:start + size_fft] += np.fft.irfft(np.fft.rfft(noise[start:start + size_fft] * window) * shape) * window
    air = air[:count] * (0.65 + 0.35 * np.sin(2 * np.pi * turns))
    level = np.sqrt(np.mean(sound ** 2))
    more = 1 + 1.6 * np.clip(1 - at / 0.10, 0, 1) + 1.8 * np.clip((at - 0.78) / 0.22, 0, 1)
    sound = sound / level + breath * more * air / np.sqrt(np.mean(air ** 2))

    lips = np.interp(at, looks, 0.35 + 0.65 * opening)
    sound *= effort * lips * np.clip(at * seconds / 0.018, 0, 1) * np.clip((1 - at) * seconds / 0.07, 0, 1) ** 1.5

    # A breath of the street around it. Entirely dry, it would sound as if it were inside the player's head.
    tail = dice.normal(size=int(0.16 * RATE)) * np.exp(-np.arange(int(0.16 * RATE)) / (0.030 * RATE))
    tail = smooth(tail, 9)
    tail[:int(0.007 * RATE)] = 0
    tail *= 0.16 / np.sqrt(np.sum(tail ** 2))
    tail[0] = 1
    longer = len(sound) + len(tail)
    fft = 1 << int(np.ceil(np.log2(longer)))
    sound = np.fft.irfft(np.fft.rfft(sound, fft) * np.fft.rfft(tail, fft), fft)[:longer]
    return 0.72 * sound / np.abs(sound).max(), f0


def save(name, sound):
    with wave.open(os.path.join(OUT, f"{name}.wav"), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes((np.clip(sound, -1, 1) * 32767).astype("<i2").tobytes())


def spectrum(sound, size=2048, hop=240):
    frames = np.stack([sound[i:i + size] * np.hanning(size) for i in range(0, max(len(sound) - size, 1), hop)])
    return np.abs(np.fft.rfft(frames, axis=1))


def picture(sounds, path):
    """Time to the right, pitch upwards to 10 kHz, brighter is louder."""
    import bpy
    rows = []
    for sound in sounds:
        padded = np.pad(sound, (1024, max(int(1.45 * RATE) - len(sound), 1024)))
        db = 20 * np.log10(spectrum(padded)[:290, :427].T + 1e-6)
        rows.append(np.clip((db - db.max() + 65) / 65, 0, 1))
    wide = min(r.shape[1] for r in rows)
    rows = [np.pad(r[:, :wide], ((4, 4), (4, 4)), constant_values=1) for r in rows]
    rows += [np.zeros_like(rows[0])] * (-len(rows) % 3)
    sheet = np.concatenate([np.concatenate(rows[i:i + 3], 1) for i in range(0, len(rows), 3)][::-1], 0)
    sheet = np.repeat(sheet, 2, 1)
    image = bpy.data.images.new("Sounds", sheet.shape[1], sheet.shape[0])
    image.pixels = np.stack((sheet ** 1.0, sheet ** 1.6, sheet ** 3.0, np.ones_like(sheet)), -1).astype(np.float32).ravel()
    image.filepath_raw, image.file_format = path, "PNG"
    image.save()


SWELL = [(0, 0.22), (0.10, 0.40), (0.26, 0.95), (0.45, 1.0), (0.72, 0.62), (0.90, 0.28), (1, 0.08)]
VOICES = {
    # A greeting: short, up and down again.
    "meow_1": dict(seconds=0.72, pitch=[(0, 520), (0.12, 575), (0.36, 735), (0.60, 690), (1, 455)],
                   mouth=[(0, "m"), (0.09, "m"), (0.20, "i"), (0.42, "a"), (0.66, "o"), (0.9, "u"), (1, "m")], loud=SWELL, seed=3, breath=0.055, rough=0.10),
    "meow_2": dict(seconds=0.58, pitch=[(0, 560), (0.30, 790), (0.55, 760), (1, 560)],
                   mouth=[(0, "m"), (0.08, "m"), (0.20, "i"), (0.45, "e"), (0.72, "o"), (1, "u")], loud=SWELL, seed=11, breath=0.07, rough=0.07),
    "meow_3": dict(seconds=0.86, pitch=[(0, 470), (0.15, 520), (0.42, 660), (0.68, 610), (1, 400)],
                   mouth=[(0, "m"), (0.12, "m"), (0.24, "e"), (0.46, "a"), (0.74, "o"), (1, "u")], loud=SWELL, seed=19, breath=0.05, rough=0.14),
    "meow_4": dict(seconds=0.66, pitch=[(0, 430), (0.24, 520), (0.48, 720), (0.70, 700), (1, 590)],  # "mrr-ow?"
                   mouth=[(0, "m"), (0.26, "m"), (0.40, "i"), (0.60, "a"), (0.85, "o"), (1, "u")],
                   loud=[(0, 0.35), (0.22, 0.42), (0.42, 0.95), (0.60, 1.0), (0.85, 0.42), (1, 0.08)], seed=27, breath=0.05, rough=0.08, trill=0.75),
    # Wants that fish now: long, loud and complaining.
    "yowl_1": dict(seconds=1.22, pitch=[(0, 440), (0.14, 560), (0.36, 700), (0.62, 665), (0.82, 560), (1, 390)],
                   mouth=[(0, "m"), (0.06, "m"), (0.16, "e"), (0.36, "a"), (0.66, "a"), (0.86, "o"), (1, "u")],
                   loud=[(0, 0.3), (0.12, 0.7), (0.28, 1.05), (0.62, 1.0), (0.85, 0.55), (1, 0.1)], seed=35, breath=0.06, rough=0.24),
    "yowl_2": dict(seconds=1.05, pitch=[(0, 480), (0.20, 640), (0.45, 640), (0.60, 720), (0.80, 610), (1, 420)],
                   mouth=[(0, "m"), (0.07, "m"), (0.18, "i"), (0.40, "a"), (0.70, "a"), (0.88, "o"), (1, "u")],
                   loud=[(0, 0.3), (0.14, 0.75), (0.30, 1.0), (0.62, 1.05), (0.86, 0.5), (1, 0.1)], seed=43, breath=0.06, rough=0.20),
    # Kaptan: an old, big tomcat with a worn voice.
    "kaptan_1": dict(seconds=0.80, pitch=[(0, 330), (0.15, 370), (0.40, 450), (0.66, 410), (1, 285)],
                     mouth=[(0, "m"), (0.12, "m"), (0.25, "e"), (0.46, "a"), (0.72, "o"), (1, "u")], loud=SWELL, seed=51, size=1.16, breath=0.11, rough=0.34),
}

os.makedirs(OUT, exist_ok=True)
os.makedirs(CHECK, exist_ok=True)
made = []
for name, how in VOICES.items():
    sound, f0 = meow(**how)
    save(name, sound)
    made.append(sound)
    power = (spectrum(sound) ** 2).sum(0)
    tones = np.fft.rfftfreq(2048, 1 / RATE)
    print(f"LOOK {name}: {len(sound) / RATE:.2f} s, pitch {f0.min():.0f} to {f0.max():.0f} Hz, middle of the sound {np.sum(power * tones) / power.sum():.0f} Hz, "
          f"above 2 kHz {power[tones > 2000].sum() / power.sum():.2f}, average {np.sqrt(np.mean(sound ** 2)):.3f}")
picture(made, os.path.join(CHECK, "meows.png"))
print("DONE")
sys.exit(0)
