"""Makes the blast of the grenades and their bounces from other recordings of the game: Import/sounds/blast_<n>.wav, bounce_<n>.wav.

Usage: python3 tools/make_blast.py, then tools/make_assets.sh import
"""
import array
import math
import wave
from pathlib import Path

SOUNDS = Path(__file__).resolve().parent.parent / "Import" / "sounds"
RATE = 44100


def load(name):
    with wave.open(str(SOUNDS / f"{name}.wav")) as file:
        return [s / 32768 for s in array.array("h", file.readframes(file.getnframes()))]


def slowed(samples, speed):
    """Lower and longer."""
    out, place = [], 0.0
    while place < len(samples) - 1:
        i = int(place)
        out.append(samples[i] + (samples[i + 1] - samples[i]) * (place - i))
        place += speed
    return out


def muffled(samples, frequency):
    share, level, out = 1 - math.exp(-2 * math.pi * frequency / RATE), 0.0, []
    for s in samples:
        level += share * (s - level)
        out.append(level)
    return out


def mix(*sounds):
    """Each one: (samples, seconds before it, level)."""
    out = [0.0] * max(int(at * RATE) + len(s) for s, at, _ in sounds)
    for samples, at, level in sounds:
        top = max(map(abs, samples))
        for i, s in enumerate(samples, int(at * RATE)):
            out[i] += s * level / top
    return out


def save(name, samples, drive, seconds):
    samples = samples[:int(seconds * RATE)]
    top, last = max(map(abs, samples)), len(samples) * 0.4
    out = array.array("h")
    for i, s in enumerate(samples):
        fade = min(1, (len(samples) - i) / last)
        out.append(int(32767 * 0.96 * math.tanh(drive * s / top) * fade * fade))
    with wave.open(str(SOUNDS / f"{name}.wav"), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes(out.tobytes())


for n in (1, 2, 3):
    gun = load(f"shotgun_{n}")
    save(f"blast_{n}", mix((slowed(gun, 0.42 + 0.03 * n), 0, 1), (muffled(slowed(gun, 0.25), 180), 0.01, 0.9), (gun, 0, 0.5),
                           (slowed(load(f"wall_{n}"), 0.6), 0.25, 0.25), (slowed(load(f"wall_{n + 1}"), 0.8), 0.6, 0.15)), 3, 3.2)
    save(f"bounce_{n}", mix((slowed(load(f"metal_{n}"), 1.3), 0, 0.6), (load(f"case_{n}"), 0, 0.5), (load(f"wall_{n}")[:RATE // 8], 0, 0.5)), 1, 0.3)
