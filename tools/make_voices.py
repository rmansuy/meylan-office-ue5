"""Makes the lines of Lolo, of the player and of the boss: Import/sounds/<name>_<n>.wav.

Said by a voice model that runs on this Mac, from a description of each character. No two takes are
the same: several are made, and the closest to the voice of the character is kept.

Usage: python3 tools/make_voices.py <model> <takes> [name ...], then tools/make_assets.sh import
model: the folder of Qwen3-TTS-12Hz-1.7B-VoiceDesign (from Hugging Face, Apache 2.0 licence).
takes: a folder outside the project that keeps all the takes; delete those of a line that has changed.
Needs a Mac with an Apple chip, and the Python packages mlx-audio, numpy and scipy.
"""
import sys
import wave
import zlib
from pathlib import Path

import numpy as np
from scipy.signal import butter, resample_poly, sosfilt

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "Import" / "sounds"
LINES = ROOT / "Content" / "Data" / "voices.txt"
RATE = 44100
LOUDNESS = -15   # decibels, of the words
FEWEST, MOST = 2, 6  # takes of a line

WHO = {
    "hero": "An American action movie hero, a man of about 45. Very deep, gravelly, raspy bass voice. Slow, cocky, dry and mocking, "
            "with a smirk. Close to the microphone.",
    "lolo": "A small, nervous French IT manager, a man of about 40 with a light French accent. {} Comical.",
    "boss": "A menacing villain, a man of about 50 with a very low, cold, slow voice and a slight Eastern European accent. {}",
}
MOODS = {
    "lolo_help": "Panicked, out of breath, voice cracking, shouting for help.",
    "lolo_brave": "Scared but defiant, shouting, voice cracking.",
    "lolo_punch": "Excited and surprised by his own courage, shouting.",
    "lolo_axe": "Suddenly brave and excited, loud.",
    "lolo_chop": "Wildly excited, shouting in triumph.",
    "lolo_kidnapped": "Terrified, screaming, out of breath, being carried away.",
    "lolo_freed": "Hugely relieved, joyful, out of breath.",
    "lolo_relieved": "Exhausted and relieved, catching his breath, normal volume.",
    "lolo_won": "Overjoyed, shouting with happiness.",
    "lolo_lost": "Desperate, screaming.",
    "boss_here": "Calm, threatening, cruelly polite.",
    "boss_taunt": "Loud, mocking and threatening, cruelly polite.",
}
# How high each one speaks, in hertz: the lowest, the best, the highest.
PITCHES = {"hero": (75, 108, 145), "lolo": (190, 330, 450), "boss": (70, 100, 150)}


def read_lines():
    lines, name = {}, None
    for line in LINES.read_text().splitlines():
        if line.startswith("["):
            name = line.strip("[]")
            lines[name] = []
        elif line and not line.startswith("#"):
            lines[name].append(line)
    return lines


def read(path):
    with wave.open(str(path)) as file:
        assert file.getframerate() == RATE and file.getnchannels() == 1
        return np.frombuffer(file.readframes(file.getnframes()), np.int16) / 32768


def write(path, samples):
    with wave.open(str(path), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes((np.clip(samples, -1, 1) * 32767).astype("<i2").tobytes())


def pitch(samples):
    """In the middle of the loud parts."""
    slow = resample_poly(samples, 1, 4)
    rate, size, found = RATE / 4, int(0.08 * RATE / 4), []
    for start in range(0, len(slow) - size, size // 4):
        part = slow[start:start + size]
        if np.sqrt((part ** 2).mean()) < 0.6 * np.sqrt((slow ** 2).mean()):
            continue
        part = part - part.mean()
        same = np.correlate(part, part, "full")[size - 1:]
        lowest = int(rate / 450)
        best = lowest + np.argmax(same[lowest:int(rate / 55)])
        if same[best] > 0.45 * same[0]:
            found.append(rate / best)
    return float(np.median(found)) if found else 0


def words(samples):
    """Without the silence at both ends, nor the long ones between."""
    size = RATE // 100
    level = np.sqrt((samples[:len(samples) // size * size].reshape(-1, size) ** 2).mean(1))
    heard = np.flatnonzero(level > 0.02 * level.max())
    keep, last = [], heard[0]
    for i in heard:
        if i - last > 45:
            keep += list(range(last + 1, last + 23)) + list(range(i - 22, i + 1))
        else:
            keep += list(range(last + 1, i + 1))
        last = i
    keep = [max(0, heard[0] - 2), max(0, heard[0] - 1), heard[0]] + keep + list(range(last + 1, min(len(level), last + 8)))
    parts = [samples[i * size:(i + 1) * size].copy() for i in keep]
    edge = np.linspace(0, 1, size // 2)
    for i in range(1, len(keep)):
        if keep[i] != keep[i - 1] + 1:
            parts[i - 1][-len(edge):] *= edge[::-1]
            parts[i][:len(edge)] *= edge
    parts[-1] *= np.linspace(1, 0, size)
    return np.concatenate(parts)


def wrong(samples, who, line):
    """How far a take is from what it should be: below 1, it is good."""
    low, best, high = PITCHES[who]
    heard = pitch(samples)
    if not heard:
        return 9
    off = np.log(heard / best) / np.log((high if heard > best else low) / best)
    said = len(line) / (len(words(samples)) / RATE)  # letters in a second
    return max(off, 0.6 * off + 0.4 * abs(np.log(said / 14)) / np.log(1.7), abs(np.log(said / 14)) / np.log(2.1))


def finish(samples):
    """Without the rumble, clear, and as loud as the others."""
    samples = sosfilt(butter(2, 70, "high", fs=RATE, output="sos"), words(samples))
    samples = samples + 0.35 * sosfilt(butter(1, 2500, "high", fs=RATE, output="sos"), samples)
    for _ in range(8):
        level = np.sqrt(np.convolve(samples ** 2, np.ones(2205) / 2205, "same"))
        loud = 20 * np.log10(np.sqrt((samples[level > 0.3 * level.max()] ** 2).mean()))
        samples = np.tanh(samples * 10 ** ((LOUDNESS - loud) / 20) / 0.95) * 0.95
    return samples


def main():
    takes, only = Path(sys.argv[2]), sys.argv[3:]
    takes.mkdir(parents=True, exist_ok=True)
    model = None

    def say(name, number, take, line):
        nonlocal model
        import mlx.core as mx
        from mlx_audio.tts.utils import load_model
        model = model or load_model(sys.argv[1])
        mx.random.seed(zlib.crc32(f"{name}{number}{take}".encode()))
        how = WHO[name.split("_")[0]].format(MOODS.get(name, ""))
        said = model.generate(line, instruct=how, lang_code="english", temperature=0.8, verbose=False)
        return resample_poly(np.concatenate([np.array(part.audio).ravel() for part in said]), 147, 80)

    for name, lines in read_lines().items():
        if only and name not in only:
            continue
        kept = []
        for number, line in enumerate(lines, 1):
            best = (99, None, 0)
            for take in range(1, MOST + 1):
                path = takes / f"{name}_{number}_{take}.wav"
                if not path.exists():
                    if take > FEWEST and best[0] < 1:
                        break
                    write(path, say(name, number, take, line))
                samples = read(path)
                best = min(best, (wrong(samples, name.split("_")[0], line), take, samples), key=lambda one: one[0])
            write(OUT / f"{name}_{number}.wav", finish(best[2]))
            kept.append(f"{number}:{best[1]} ({best[0]:.2f}, {pitch(best[2]):.0f} Hz)")
        for old in OUT.glob(name + "_[0-9]*.wav"):
            if int(old.stem.rsplit("_", 1)[1]) > len(lines):
                old.unlink()
        print(name, " ".join(kept), flush=True)


main()
