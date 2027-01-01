"""Makes the sound of the motorbike of the end from a recording: Import/sounds/ride_1.wav.

Usage: python3 tools/make_ride.py <folder>, then tools/make_assets.sh import
<folder> has moto.wav: "Starting a motorcycle" of Import/sounds/LICENSE.txt, with 16 bits and one channel.
The times of game/ride.cpp follow it: the motor starts and waits, they leave after 5.5 seconds, pass, then go away.
"""
import array
import math
import sys
import wave
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "Import" / "sounds" / "ride_1.wav"
WAITS = (0.0, 5.0)     # seconds of the recording
LEAVES = (29.2, 47.0)
OVER = 0.5             # both are heard meanwhile
FADE = 4.0
LOUDEST = -4           # decibels

with wave.open(str(Path(sys.argv[1]) / "moto.wav")) as file:
    rate = file.getframerate()
    heard = array.array("h", file.readframes(file.getnframes()))


def part(times):
    return [s / 32768 for s in heard[int(times[0] * rate):int(times[1] * rate)]]


waits, leaves, over = part(WAITS), part(LEAVES), int(OVER * rate)
out = waits[:-over]
for i in range(over):
    share = i / over
    out.append(waits[i - over] * math.cos(share * math.pi / 2) + leaves[i] * math.sin(share * math.pi / 2))
out += leaves[over:]
last = int(FADE * rate)
for i in range(last):
    out[i - last] *= 1 - i / last
gain = 10 ** (LOUDEST / 20) / max(map(abs, out))
with wave.open(str(OUT), "wb") as file:
    file.setnchannels(1)
    file.setsampwidth(2)
    file.setframerate(rate)
    file.writeframes(array.array("h", (int(s * gain * 32767) for s in out)).tobytes())
print(f"{OUT.name}: {len(out) / rate:.1f} s")
