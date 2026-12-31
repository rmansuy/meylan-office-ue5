"""Makes the sounds of the weapons: Import/sounds/<name>_<n>.wav, computed here.

Usage: tools/make_sounds.py [name ...], then tools/make_assets.sh import
"""
import array
import math
import random
import sys
import wave
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "Import" / "sounds"
RATE = 44100
ONLY = set(sys.argv[1:])


class Sound:
    """Samples from -1 to 1, made by adding parts."""

    def __init__(self, seconds):
        self.samples = [0.0] * int(seconds * RATE)

    def noise(self, rng, start, fade, level, low, high=0.0):
        """Noise between two frequencies, that fades: divided by e after `fade` seconds."""
        a, b = (1 - math.exp(-2 * math.pi * f / RATE) for f in (low, high))
        slow = slower = 0.0
        for i in range(int(start * RATE), len(self.samples)):
            slow += a * (rng.uniform(-1, 1) - slow)
            slower += b * (slow - slower)
            self.samples[i] += level * (slow - slower) * math.exp(-(i / RATE - start) / fade)
        return self

    def motor(self, seconds, begin, end, level):
        """An electric motor that goes from a note to another."""
        phase = 0.0
        for i in range(int(seconds * RATE)):
            t = i / (seconds * RATE)
            phase += 2 * math.pi * (begin + (end - begin) * t) / RATE
            sound = math.sin(phase) + 0.5 * math.sin(2.01 * phase) + 0.35 * math.sin(5.03 * phase)
            self.samples[i] += level * sound * min(t * 12, 1, (1 - t) * 8) * (0.35 + 0.65 * max(begin, end) ** -1 * (begin + (end - begin) * t))
        return self

    def save(self, name, take, peak):
        if ONLY and name not in ONLY:
            return
        loudest, end, fade = max(map(abs, self.samples)), len(self.samples), int(0.01 * RATE)
        data = array.array("h", (int(32767 * s * peak / loudest * min((end - i) / fade, 1)) for i, s in enumerate(self.samples)))
        with wave.open(str(OUT / f"{name}_{take}.wav"), "wb") as file:
            file.setnchannels(1)
            file.setsampwidth(2)
            file.setframerate(RATE)
            file.writeframes(data.tobytes())


def main():
    rng = random.Random(11)
    Sound(0.60).motor(0.60, 70, 420, 0.6).noise(rng, 0, 0.3, 0.3, 2500, 500).save("barrels_start", 1, 0.55)
    Sound(1.30).motor(1.30, 420, 50, 0.6).noise(rng, 0, 0.5, 0.3, 2000, 400).save("barrels_stop", 1, 0.55)


main()
