"""Makes most of the noises and all the screams from real recordings: Import/sounds/<name>_<n>.wav.

Usage: python3 tools/cut_sounds.py <folder> [name ...], then tools/make_assets.sh import
<folder> has the open packs of Import/sounds/LICENSE.txt, each one in a folder with the name of its page.
Needs macOS, and the Python packages numpy, scipy and miniaudio.
"""
import subprocess
import sys
import tempfile
import wave
from math import gcd
from pathlib import Path

import miniaudio
import numpy as np
from scipy.signal import butter, resample_poly, sosfilt

OUT = Path(__file__).resolve().parent.parent / "Import" / "sounds"
RATE = 44100
PACKS = Path(sys.argv[1])
ONLY = set(sys.argv[2:])
GUNS = PACKS / "the-free-firearm-sound-library" / "Prepared SFX Library"
SFX = PACKS / "100-cc0-sfx-2"
METAL = PACKS / "100-cc0-metal-and-wood-sfx"
BREAKING = PACKS / "75-cc0-breaking-falling-hit-sfx"
WET = PACKS / "40-cc0-water-splash-slime-sfx"
IMPACTS = PACKS / "kenney-impact-sounds" / "Audio"
YELLS = PACKS / "male-gruntyelling-sounds" / "yelling sounds"

# How loud the loudest tenth of a second of each sound is, in decibels: the volumes of sound_director.cpp count on it.
LEVELS = {"shot": -11, "shotgun": -8, "machine_gun": -10, "scream_hurt": -10, "scream_death": -9, "scream_player": -10}


def load(path):
    path = str(path)
    if path.endswith(".ogg"):
        file = miniaudio.vorbis_read_file(path)
        samples, channels, rate = np.array(file.samples, dtype=np.float32), file.nchannels, file.sample_rate
    else:
        with tempfile.TemporaryDirectory() as folder:
            subprocess.run(["afconvert", "-f", "WAVE", "-d", "LEI16", path, folder + "/a.wav"], check=True, capture_output=True)
            with wave.open(folder + "/a.wav") as file:
                samples = np.frombuffer(file.readframes(file.getnframes()), np.int16).astype(np.float32)
                channels, rate = file.getnchannels(), file.getframerate()
    samples = samples.reshape(-1, channels) / 32768
    loudest = samples[:, np.argmax(np.abs(samples).max(0))]
    return pitch(loudest, 1) if rate == RATE else resample_poly(loudest, RATE // gcd(rate, RATE), rate // gcd(rate, RATE))


def pitch(samples, higher):
    """Played faster or slower."""
    if higher == 1:
        return samples.copy()
    return np.interp(np.arange(0, len(samples) - 1, higher), np.arange(len(samples)), samples)


def part(samples, start, seconds, fade=0.3):
    """From a moment, for some seconds, the last share of them fading."""
    out = samples[int(start * RATE):int((start + seconds) * RATE)].copy()
    edge, last = min(60, len(out)), max(1, int(len(out) * fade))
    out[:edge] *= np.linspace(0, 1, edge)
    out[-last:] *= np.linspace(1, 0, last) ** 2
    return out / max(1e-6, np.abs(out).max())


def whole(path, higher=1.0, fade=0.1):
    """All of a file, without the silence at both ends."""
    samples = load(path)
    heard = np.flatnonzero(np.abs(samples) > 0.02 * np.abs(samples).max())
    start = max(0, heard[0] - 100)
    return part(pitch(samples[start:heard[-1] + 400], higher), 0, 60, fade)


def mix(*sounds):
    """Each one: (samples, seconds before it, level)."""
    out = np.zeros(max(int(at * RATE) + len(s) for s, at, _ in sounds))
    for samples, at, level in sounds:
        out[int(at * RATE):int(at * RATE) + len(samples)] += level * samples
    return out


def through(samples, kind, frequency):
    return sosfilt(butter(2, frequency, kind, fs=RATE, output="sos"), samples)


def blows(samples, apart):
    """When each blow begins, in samples."""
    level = np.sqrt(np.convolve(samples ** 2, np.ones(220) / 220, "same"))
    found, last = [], -RATE * 10
    for i in np.flatnonzero((level[1:] >= level.max() * 0.25) & (level[:-1] < level.max() * 0.25)):
        if i - last > apart * RATE:
            found.append(i / RATE)
        last = i
    return found


def loudness(samples):
    size = min(RATE // 10, len(samples))
    return 10 * np.log10(np.convolve(samples ** 2, np.ones(size) / size, "valid").max() + 1e-12)


def save(name, sounds):
    if ONLY and name not in ONLY:
        return
    old = sorted(OUT.glob(name + "_[0-9]*.wav"))
    wanted = LEVELS.get(name)
    if wanted is None:
        wanted = LEVELS[name] = float(np.mean([loudness(load(path)) for path in old]))
    for path in old:
        path.unlink()
    for number, samples in enumerate(sounds, 1):
        samples = samples / np.abs(samples).max()
        for _ in range(8):  # as loud as wanted; what is too high is bent, not cut
            samples = np.tanh(samples * 10 ** ((wanted - loudness(samples)) / 20) / 0.96) * 0.96
        with wave.open(str(OUT / f"{name}_{number}.wav"), "wb") as file:
            file.setnchannels(1)
            file.setsampwidth(2)
            file.setframerate(RATE)
            file.writeframes((samples * 32767).astype("<i2").tobytes())
    print(f"{name:20} {len(sounds)} sounds, {wanted:.0f} dB")


def shot(near, far, number, seconds, drive, weight):
    """A shot heard from close and from further. The crack hides all the rest: it is pushed down, and the low notes up."""
    sounds = []
    for path, level in ((near, 1), (far, 0.5)):
        samples = load(GUNS / path)
        starts = blows(samples, 0.9)
        sounds.append((part(samples, max(0, starts[number % len(starts)] - 0.003), seconds, 0.5), 0, level))
    out = mix(*sounds)
    out += weight * through(out, "low", 160)
    return through(np.tanh(drive * out / np.abs(out).max()), "high", 30) * np.linspace(1, 0, len(out)) ** 0.5


def make_weapons():
    save("shot", [shot("Walther PPQ/X_39P.wav", "Walther PPQ/X_31P.wav", i, 1.3, 5, 1.2) for i in range(3)])
    save("shotgun", [shot("Mossberg/N_30P.wav", "Mossberg/N_26P.wav", i, 1.9, 7, 2.2) for i in range(3)])
    save("machine_gun", [shot("AK-47/C_28P.wav", "AK-47/C_31P.wav", i, 0.5, 6, 1.6) for i in range(4)])
    pistol, rifle = load(PACKS / "handgun-reload-sound-effect/reload.wav"), PACKS / "gun-reload-sounds"
    save("reload_pistol", [part(pistol, 0, 1.5, 0.1), part(pitch(pistol, 1.05), 0, 1.5, 0.1)])
    save("reload_machine_gun", [mix((whole(rifle / a), 0.3, 1), (whole(rifle / b), 1.75, 0.9))[:int(2.9 * RATE)]
                                for a, b in (("assaultriflereload1_0.wav", "shotguncock_0.wav"), ("gunreload1.wav", "shotguncock_0.wav"))])
    # The pump moves in the hands from 0.26 to 0.8 s.
    rack, cock = part(load(PACKS / "shotgun-reload-sound-effects/ShotgunSounds/Rack.mp3"), 0.45, 0.68), whole(rifle / "shotguncock_0.wav")
    save("pump", [mix((s, 0.28, 1)) for s in (rack, pitch(rack, 1.05), cock)])
    save("aim", [cock, pitch(cock, 1.08), pitch(cock, 0.94)])
    save("empty", [whole(SFX / f"sfx100v2_switch_0{i}.ogg") for i in (1, 2)])
    save("take", [whole(SFX / "sfx100v2_lock_open_01.ogg"), whole(METAL / "lock_open_01.ogg")])
    save("case", [whole(BREAKING / f"bfh1_metal_falling_0{i}.ogg", h) for i, h in ((3, 1.25), (4, 1.3), (5, 1.25), (3, 1.4))])


def make_impacts():
    glass = lambda kind, i, h=1: whole(BREAKING / f"bfh1_glass_{kind}_0{i}.ogg", h)
    save("glass", [mix((glass("breaking", i), 0, 1), (glass("falling", 1 + i % 4), 0.25, 0.5)) for i in range(1, 7)])
    save("metal", [whole(METAL / f"metal_hit_0{i}.ogg") for i in (2, 4, 5)] + [whole(BREAKING / f"bfh1_metal_hit_0{i}.ogg") for i in (3, 6)])
    rock = lambda kind, i: whole(BREAKING / f"bfh1_rock_{kind}_0{i}.ogg")
    thud = lambda i, h=1: whole(BREAKING / f"bfh1_hit_0{i}.ogg", h)
    save("wall", [mix((rock("breaking", 1 + i % 3), 0, 1), (rock("falling", 4 + i), 0.05, 0.5), (thud(7, 1.3), 0, 0.5)) for i in range(4)])
    slime = lambda i, h=1: whole(WET / f"slime_{i:02}.ogg", h)
    meat = load(PACKS / "ripping-into-meat/rippingintomeat_0.mp3")
    chunks = [part(meat, max(0, at - 0.01), 0.55, 0.4) for at in blows(meat, 0.25)[:12]]
    squish = lambda i: whole(PACKS / f"squish-sounds-effects/squish_0{i}.mp3")
    save("hit", [mix((thud(7, 1.1 + 0.05 * i), 0, 1), (slime((4, 10, 15, 16)[i], 1.1), 0.01, 0.7)) for i in range(4)])
    save("gore", [mix((chunks[2 * i], 0, 1), (slime((9, 13, 15, 3, 10)[i], 0.8), 0.06, 0.8), (squish(2 + i), 0.15, 0.6)) for i in range(5)])
    save("axe_hit", [mix((thud(2, 1.1), 0, 1), (chunks[1 + 2 * i], 0, 1), (whole(METAL / "wood_cracking_01.ogg", 1.2)[:RATE // 4], 0.01, 0.4)) for i in range(4)])
    save("axe", [pitch(whole(PACKS / f"swishes-sound-pack/swishes/swish-{i}.wav"), 0.5) for i in (3, 5, 7, 9)])
    save("punch", [mix((whole(IMPACTS / f"impactPunch_heavy_00{i}.ogg"), 0, 1), (thud(8), 0, 0.3)) for i in range(5)])
    save("wound", [mix((thud(2, h), 0, 1), (slime(16), 0.01, 0.4)) for h in (1, 1.1, 0.92)])
    save("down", [mix((thud(7, 0.8 * h), 0, 0.7), (thud(2, 0.8 * h), 0.22, 1), (whole(METAL / "wood_falling_01.ogg", 0.8), 0.25, 0.15)) for h in (1, 1.08, 0.93)])
    save("landing", [mix((thud(2, 0.9), 0, 1), (whole(SFX / "sfx100v2_footstep_02.ogg"), 0.02, 0.5))])
    save("truck_doors", [mix((whole(METAL / "metal_open_01.ogg"), 0, 0.7), (whole(METAL / "metal_slam_01.ogg", 0.8), 0.55, 1))])
    save("parachute", [mix((whole(SFX / "sfx100v2_air_02.ogg", 0.7), 0, 1), (thud(2, 0.8), 0.08, 0.6))])


def make_steps_and_water():
    concrete = [whole(IMPACTS / f"footstep_concrete_00{i}.ogg", h) for h in (1, 0.93) for i in range(5)]
    save("step", concrete)
    splash = lambda i: whole(WET / f"splash_{i:02}.ogg")
    save("splash", [mix((whole(SFX / f"sfx100v2_footstep_wet_0{1 + i % 3}.ogg"), 0, 1), (splash((9, 14, 3, 10, 15)[i])[:RATE // 2], 0, 0.7)) for i in range(5)])
    # These last twice as long as the time between two of them: one comes as the other goes.
    def turns(samples, seconds, starts):
        window = np.sin(np.pi * np.arange(int(seconds * RATE)) / (seconds * RATE)) ** 2
        return [samples[int(at * RATE):int(at * RATE) + len(window)] * window for at in starts]
    save("water", turns(load(WET / "loop_water_02.ogg"), 1.2, (0.2, 1.5, 2.8, 4.1, 5.4)))
    save("rotor", turns(load(PACKS / "helicopter-sounds/helicopter_0.mp3"), 2.4, (0.1, 0.8, 1.5)))


def make_screams():
    def yell(name):
        return np.tanh(1.8 * whole(YELLS / (name + ".wav"), fade=0.15))
    yells = {path.stem: yell(path.stem) for path in sorted(YELLS.glob("*yell*.wav")) if not path.stem.startswith(".")}
    seconds = {name: len(samples) / RATE for name, samples in yells.items()}
    order = sorted(yells, key=lambda name: (int("".join(c for c in name.split("yell")[1])), name))  # the four men in turn
    save("scream_hurt", [yells[name] for name in order if 0.35 < seconds[name] < 0.95][:12])
    save("scream_death", [yells[name] for name in order if 1.1 < seconds[name] < 2.3][:10])
    save("scream_player", [yell(f"3grunt{i}") for i in (1, 2, 3, 4, 5)])


make_weapons()
make_impacts()
make_steps_and_water()
make_screams()
