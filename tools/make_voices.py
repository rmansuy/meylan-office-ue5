"""Makes the lines of Lolo, of the player and of the boss: Import/sounds/<name>_<n>.wav.

Said by a voice of macOS, then made higher or deeper, and clearer: they must be understood over the
helicopter and the shots. Usage: tools/make_voices.py [name ...], then tools/make_assets.sh import
"""
import array
import math
import re
import subprocess
import sys
import tempfile
import wave
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "Import" / "sounds"
RATE = 44100
VOICE = "Daniel"  # `say -v '?'` lists the others

LINES = Path(__file__).resolve().parent.parent / "Content" / "Data" / "voices.txt"
PAUSE = " [[slnc 180]] "  # between two sentences, in milliseconds

# name: (words per minute, how much higher than the voice). Close to the voice: the further, the harder to follow.
TONES = {
    "hero_jump": (145, 0.86),
    "hero_axe": (145, 0.86),
    "hero_flood": (145, 0.86),
    "lolo_axe": (152, 1.09),
    "lolo_chop": (155, 1.09),
    "lolo_help": (155, 1.10),
    "lolo_brave": (150, 1.07),
    "lolo_punch": (155, 1.09),
    "lolo_kidnapped": (160, 1.13),
    "lolo_freed": (150, 1.09),
    "lolo_relieved": (148, 1.08),
    "lolo_won": (150, 1.10),
    "lolo_lost": (155, 1.12),
    "boss_here": (140, 0.88),
    "boss_taunt": (150, 0.88),
}
# Screams have no words on the screen. name: for each one, the voice, what it reads, how
# many seconds it lasts, how much higher.
SCREAMS = {
    "scream_hurt": [("Daniel", "Aaargh!", 0.55, 1.45), ("Rocko (English (US))", "Aaaah!", 0.60, 1.50), ("Reed (English (US))", "Ow! Aaah!", 0.80, 1.40),
                    ("Rishi", "Aaaow!", 0.60, 1.45), ("Eddy (English (US))", "Aaaargh!", 0.65, 1.50), ("Daniel", "Oww! Aah!", 0.85, 1.45)],
    "scream_death": [("Daniel", "Aaaaaaaaaargh!", 1.3, 1.60), ("Rocko (English (US))", "Aaaaaaaaaah!", 1.4, 1.65), ("Reed (English (US))", "Nooo! Aaaaaaaah!", 1.6, 1.50),
                     ("Rishi", "Aaaaaaaaaah!", 1.2, 1.60), ("Eddy (English (US))", "Aaaaaaaaaargh!", 1.5, 1.70)],
    "scream_player": [("Daniel", "Argh!", 0.40, 1.02), ("Daniel", "Ow!", 0.38, 1.00), ("Daniel", "Ugh!", 0.35, 0.98)],
}
VOICES = {"boss_here": "Ralph", "boss_taunt": "Ralph"}  # the others have VOICE


def read_lines():
    lines, name = {}, None
    for line in LINES.read_text().splitlines():
        if line.startswith("["):
            name = line.strip("[]")
            lines[name] = []
        elif line and not line.startswith("#"):
            lines[name].append(line)
    return lines


def clearer(samples, deep):
    """Without the rumble, with more of what makes the consonants, and as loud from the first word to the last."""
    def share(frequency):
        return 1 - math.exp(-2 * math.pi * frequency / RATE)

    peak = max(1, max(abs(s) for s in samples))
    rumble, body = share(70 if deep else 150), share(1800)
    rising, falling = share(40), share(2.5)
    low = middle = level = 0.0
    out = []
    for s in samples:
        s /= peak
        low += rumble * (s - low)
        s -= low
        middle += body * (s - middle)
        s += 1.1 * (s - middle)
        level += (rising if abs(s) > level else falling) * (abs(s) - level)
        s *= (0.25 / max(level, 0.02)) ** 0.7
        out.append(math.tanh(1.2 * s))
    peak = max(abs(s) for s in out)
    return array.array("h", (round(s / peak * 0.97 * 32767) for s in out))


def record(name, take, speed, higher, line):
    with tempfile.TemporaryDirectory() as folder:
        said = Path(folder) / "said.wav"
        # The same samples played faster or slower: higher or deeper. The speed of the speech makes up for it.
        subprocess.run(["say", "-v", VOICES.get(name, VOICE), "-r", str(round(speed / higher)), "-o", said, "--file-format=WAVE",
                        f"--data-format=LEI16@{round(RATE / higher)}", re.sub(r"(?<=[a-z][.!?]) ", PAUSE, line)], check=True)
        with wave.open(str(said)) as f:
            samples = array.array("h", f.readframes(f.getnframes()))
    with wave.open(str(OUT / f"{name}_{take}.wav"), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(clearer(samples, higher < 1).tobytes())


def longer(samples, count):
    """As many samples as that, at the same pitch: pieces over each other, each one placed where it fits the last."""
    piece, half, search = 1764, 882, 420
    out = [0.0] * (count + piece)
    at = done = 0
    while done < count:
        target = int((len(samples) - piece - search) * min(1, done / max(1, count - half)))
        if done:
            follows = samples[at + half:at + piece:7]
            at = max(range(max(0, target - search), max(1, target + search), 5),
                     key=lambda i: sum(a * b for a, b in zip(follows, samples[i:i + half:7])))
        for i in range(piece):
            out[done + i] += samples[at + i] * (0.5 - 0.5 * math.cos(2 * math.pi * i / piece))
        done += half
    return out[:count]


def scream(name, take, voice, text, seconds, higher):
    """A voice that is forced: rough, saturated, that slides down at the end."""
    with tempfile.TemporaryDirectory() as folder:
        said = Path(folder) / "said.wav"
        subprocess.run(["say", "-v", voice, "-r", "120", "-o", said, "--file-format=WAVE", f"--data-format=LEI16@{RATE}", text], check=True)
        with wave.open(str(said)) as f:
            read = array.array("h", f.readframes(f.getnframes()))
    loud = [i for i, s in enumerate(read) if abs(s) > 500]
    read = read[max(0, loud[0] - 200):loud[-1] + 200]
    read = longer(list(read), max(len(read), round(seconds * higher * RATE)))
    out, at = [], 0.0
    while at < len(read) - 2:
        part = at / len(read)
        i = int(at)
        out.append(read[i] + (read[i + 1] - read[i]) * (at - i))
        # Higher in the middle, and trembling.
        at += higher * (0.92 + 0.20 * math.sin(math.pi * min(1, part * 1.3)) + 0.012 * math.sin(2 * math.pi * 6.5 * len(out) / RATE))
    peak = max(abs(s) for s in out)
    low = level = 0.0
    done = []
    for i, s in enumerate(out):
        s /= peak
        low += 0.03 * (s - low)
        s -= low
        level += (0.006 if abs(s) > level else 0.0003) * (abs(s) - level)
        s *= (0.3 / max(level, 0.05)) ** 0.8
        t = i / RATE
        s *= 1 + 0.45 * math.sin(2 * math.pi * 68 * t + 2 * math.sin(2 * math.pi * 11 * t))  # what makes a scream rough
        done.append(math.tanh(3.2 * s) * min(1, i / 150, (len(out) - i) / 2500))
    peak = max(abs(s) for s in done)
    with wave.open(str(OUT / f"{name}_{take}.wav"), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(array.array("h", (round(s / peak * 0.92 * 32767) for s in done)).tobytes())


if __name__ == "__main__":
    with ProcessPoolExecutor() as pool:
        work = [pool.submit(record, name, take, *TONES[name], line)
                for name, lines in read_lines().items() if name in (sys.argv[1:] or TONES)
                for take, line in enumerate(lines, 1)]
        work += [pool.submit(scream, name, take, *how) for name, all_of_them in SCREAMS.items() if name in (sys.argv[1:] or SCREAMS)
                 for take, how in enumerate(all_of_them, 1)]
        for one in work:
            one.result()
    print(len(work), "lines")
