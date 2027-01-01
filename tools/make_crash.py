"""Makes the noises of the furniture that breaks: Import/sounds/crash_<n>.wav and plates_<n>.wav.

Usage: python3 tools/make_crash.py <folder of https://kenney.nl/assets/impact-sounds>, then tools/make_assets.sh import
"""
import array
import math
import random
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

SOUNDS = Path(__file__).resolve().parent.parent / "Import" / "sounds"
AUDIO = Path(sys.argv[1]) / "Audio"
RATE = 44100


def read(path):
    with wave.open(str(path)) as file:
        return [s / 32768 for s in array.array("h", file.readframes(file.getnframes()))]


def load(name):
    with tempfile.TemporaryDirectory() as folder:
        out = Path(folder) / "a.wav"
        subprocess.run(["afconvert", "-f", "WAVE", "-d", f"LEI16@{RATE}", "-c", "1", str(AUDIO / f"{name}.ogg"), str(out)], check=True)
        return read(out)


def slowed(samples, speed):
    """Lower and longer."""
    return [samples[int(i * speed)] for i in range(int(len(samples) / speed))]


def mix(*sounds):
    """Each one: (samples, seconds before it, level)."""
    out = [0.0] * max(int(at * RATE) + len(s) for s, at, _ in sounds)
    for samples, at, level in sounds:
        top = max(map(abs, samples))
        for i, s in enumerate(samples, int(at * RATE)):
            out[i] += s * level / top
    return out


def save(name, samples, drive):
    top, fade = max(map(abs, samples)), int(0.05 * RATE)
    out = array.array("h", (int(32767 * 0.9 * math.tanh(drive * s / top) * min(1, (len(samples) - i) / fade)) for i, s in enumerate(samples)))
    with wave.open(str(SOUNDS / f"{name}.wav"), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes(out.tobytes())


dice = random.Random(4)
for n in range(1, 6):
    heavy, planks = load(f"impactWood_heavy_00{n - 1}"), [load(f"impactPlank_medium_00{i}") for i in range(5)]
    falls = [(slowed(dice.choice(planks), dice.uniform(0.75, 1.25)), 0.10 + 0.11 * i + dice.uniform(0, 0.07), 0.55 * 0.8 ** i) for i in range(6)]
    save(f"crash_{n}", mix((slowed(heavy, 0.7), 0, 1), (heavy, 0.015, 0.6), (read(SOUNDS / f"wall_{1 + n % 4}.wav"), 0, 0.35), *falls), 1.8)
    plates = [load(f"impactPlate_{kind}_00{i}") for kind in ("light", "medium") for i in range(5)]
    falls = [(slowed(dice.choice(plates), dice.uniform(0.9, 1.5)), 0.07 + 0.08 * i + dice.uniform(0, 0.05), 0.5 * 0.78 ** i) for i in range(6)]
    save(f"plates_{n}", mix((load(f"impactPlate_heavy_00{n - 1}"), 0, 1), *falls), 1.5)
