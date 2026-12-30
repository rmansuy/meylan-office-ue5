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


if __name__ == "__main__":
    with ProcessPoolExecutor() as pool:
        work = [pool.submit(record, name, take, *TONES[name], line)
                for name, lines in read_lines().items() if name in (sys.argv[1:] or TONES)
                for take, line in enumerate(lines, 1)]
        for one in work:
            one.result()
    print(len(work), "lines")
