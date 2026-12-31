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

    def tone(self, start, fade, level, begin, end=None):
        """A note, that slides from a frequency to another."""
        end, phase = end or begin, 0.0
        for i in range(int(start * RATE), len(self.samples)):
            t = i / RATE - start
            phase += 2 * math.pi * (end + (begin - end) * math.exp(-t / (fade * 0.6))) / RATE
            self.samples[i] += level * math.sin(phase) * min(t / 0.002, 1) * math.exp(-t / fade)
        return self

    def clack(self, rng, start, level, pitch):
        """Metal against metal."""
        self.noise(rng, start, 0.006, 1.5 * level, 9000, 1200).noise(rng, start, 0.025, 0.8 * level, 3000, 400)
        return self.tone(start, 0.030, 0.25 * level, pitch).tone(start, 0.018, 0.18 * level, pitch * 2.7)

    def slide(self, rng, start, seconds, level):
        """Metal along metal."""
        slow = 0.0
        for i in range(int(seconds * RATE)):
            slow += 0.35 * (rng.uniform(-1, 1) - slow)
            self.samples[int(start * RATE) + i] += level * slow * math.sin(math.pi * i / (seconds * RATE))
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
    for take in range(1, 4):
        r = rng.uniform(0.94, 1.06)
        shotgun = Sound(0.9).noise(rng, 0, 0.016, 1.6, 9000, 600).noise(rng, 0, 0.09, 2.8, 1700 * r)
        shotgun.noise(rng, 0.01, 0.28, 1.5, 480 * r).tone(0, 0.13, 1.3, 130 * r, 36).save("shotgun", take, 0.95)
        gun = Sound(0.30).noise(rng, 0, 0.008, 1.5, 11000, 1000).noise(rng, 0, 0.035, 2.2, 2300 * r)
        gun.noise(rng, 0.005, 0.09, 1.2, 600 * r).tone(0, 0.06, 1.2, 150 * r, 45).save("machine_gun", take, 0.85)
        # Pulled, then pushed: at the moments when the pump moves in the hands.
        pump = Sound(0.85).slide(rng, 0.26, 0.16, 0.5).clack(rng, 0.42, 0.9, 640 * r)
        pump.slide(rng, 0.56, 0.16, 0.5).clack(rng, 0.72, 1.0, 820 * r).save("pump", take, 0.7)
    for take in range(1, 3):
        r = rng.uniform(0.96, 1.04)
        pistol = Sound(1.3).clack(rng, 0.18, 0.6, 900 * r).slide(rng, 0.22, 0.14, 0.4)  # the magazine goes out
        pistol.clack(rng, 0.72, 0.9, 560 * r).slide(rng, 0.98, 0.10, 0.5).clack(rng, 1.10, 1.0, 1050 * r).save("reload_pistol", take, 0.65)
        gun = Sound(2.8).clack(rng, 0.40, 0.7, 480 * r).slide(rng, 0.46, 0.25, 0.5).clack(rng, 1.30, 0.6, 380 * r)
        gun.clack(rng, 1.48, 1.0, 430 * r).slide(rng, 2.10, 0.14, 0.6).clack(rng, 2.26, 0.8, 700 * r).clack(rng, 2.44, 1.0, 860 * r)
        gun.save("reload_machine_gun", take, 0.7)
        Sound(0.12).clack(rng, 0, 0.6, 1500 * r).save("empty", take, 0.45)
        Sound(0.30).slide(rng, 0, 0.12, 0.4).clack(rng, 0.14, 0.7, 720 * r).save("take", take, 0.5)

    Sound(0.60).motor(0.60, 70, 420, 0.6).noise(rng, 0, 0.3, 0.3, 2500, 500).save("barrels_start", 1, 0.55)
    Sound(1.30).motor(1.30, 420, 50, 0.6).noise(rng, 0, 0.5, 0.3, 2000, 400).save("barrels_stop", 1, 0.55)

    for take in range(1, 4):
        # A window: the blow, then many pieces that ring as they fall.
        glass = Sound(1.3).noise(rng, 0, 0.03, 1.6, 12000, 2500).noise(rng, 0.01, 0.16, 0.9, 11000, 3500)
        for _ in range(26):
            start = min(abs(rng.gauss(0, 0.38)), 1.15)
            glass.tone(start, rng.uniform(0.02, 0.07), rng.uniform(0.05, 0.22), rng.uniform(2600, 7800))
        glass.save("glass", take, 0.85)
        # A bullet on metal, that leaves with a whistle.
        r = rng.uniform(0.85, 1.2)
        metal = Sound(0.45).clack(rng, 0, 1.0, 1300 * r).tone(0.01, 0.16, 0.22, 3400 * r, 1500 * r)
        metal.tone(0, 0.10, 0.2, 2150 * r).save("metal", take, 0.75)
        case = Sound(0.40)
        for start, level in ((0, 1), (0.11, 0.55), (0.18, 0.35), (0.225, 0.2)):
            pitch = rng.uniform(4300, 5200)
            case.tone(start, 0.035, 0.5 * level, pitch).tone(start, 0.025, 0.3 * level, pitch * 1.52)
        case.save("case", take, 0.5)
        # The player is hit: a dull blow in the chest.
        r = rng.uniform(0.9, 1.1)
        Sound(0.35).noise(rng, 0, 0.03, 1.4, 900 * r).tone(0, 0.10, 1.2, 115 * r, 48).save("wound", take, 0.85)
        # The axe through the air, then in somebody.
        air = Sound(0.34)
        slow = slower = 0.0
        for i in range(len(air.samples)):
            t = i / len(air.samples)
            speed = math.sin(math.pi * t ** 0.8) ** 3
            pitch = 300 + 1500 * r * speed
            slow += (1 - math.exp(-2 * math.pi * pitch / RATE)) * (rng.uniform(-1, 1) - slow)
            slower += (1 - math.exp(-2 * math.pi * 0.35 * pitch / RATE)) * (slow - slower)
            air.samples[i] = (slow - slower) * speed
        air.save("axe", take, 0.6)
        blow = Sound(0.40).noise(rng, 0, 0.012, 1.4, 5000, 500).noise(rng, 0, 0.05, 1.8, 700 * r)
        blow.tone(0, 0.09, 1.3, 140 * r, 45).tone(0.004, 0.05, 0.18, 1900 * r).save("axe_hit", take, 0.85)
        # Wet: bubbles and drops after a blow.
        gore = Sound(0.75).noise(rng, 0, 0.05, 1.6, 1300 * r, 120).tone(0, 0.07, 0.9, 95 * r, 40)
        for _ in range(16):
            start = min(abs(rng.gauss(0, 0.22)), 0.6)
            pitch = rng.uniform(220, 900)
            gore.noise(rng, start, rng.uniform(0.008, 0.03), rng.uniform(0.3, 0.9), 2.2 * pitch, pitch)
            gore.tone(start, rng.uniform(0.010, 0.03), rng.uniform(0.1, 0.3), pitch, pitch * 1.7)
        gore.save("gore", take, 0.8)
        # A hacker gets the gun ready: two dry clicks.
        Sound(0.30).clack(rng, 0, 0.8, 1150 * r).clack(rng, 0.13, 1.0, 1500 * r).save("aim", take, 0.8)


def make_water():
    rng = random.Random(23)
    for take in range(1, 4):
        # Water that runs: each one comes as the one before goes, 0.6 s later.
        water = Sound(1.2).noise(rng, 0, 60, 0.5, 2600, 500).noise(rng, 0, 60, 0.5, 900, 180)
        for _ in range(26):
            pitch = rng.uniform(260, 1100)
            water.tone(rng.uniform(0, 1.1), rng.uniform(0.012, 0.045), rng.uniform(0.03, 0.12), pitch, pitch * rng.uniform(1.3, 1.9))
        count = len(water.samples)
        water.samples = [s * math.sin(math.pi * i / count) ** 2 for i, s in enumerate(water.samples)]
        water.save("water", take, 0.5)
        # A foot in a puddle.
        r = rng.uniform(0.85, 1.15)
        splash = Sound(0.45).noise(rng, 0, 0.03, 1.2, 1500 * r, 200).noise(rng, 0.03, 0.09, 1.0, 5200 * r, 900)
        for _ in range(12):
            pitch = rng.uniform(500, 1800)
            splash.tone(rng.uniform(0.02, 0.3), rng.uniform(0.008, 0.02), rng.uniform(0.05, 0.16), pitch, pitch * 1.6)
        splash.save("splash", take, 0.6)


main()
make_water()
