"""Generate the flanked earcon into Sounds/ (NS-100).

    python tools/make_flanked_earcon.py [out_dir]   # default mods/X2AccessCompanion/Sounds

Stdlib only and deterministic, so a rerun rewrites a byte-identical WAV and tools/make_sound_upk.py
leaves the package alone. One mono cue, X2Access_Flanked.wav (no pan tag: centred, like the
line-of-sight tones): a quick DESCENDING two-note buzz, 740 Hz then 494 Hz, about 200 ms. A
band-limited square wave (odd harmonics only) keeps it harsh and reedy, which sets it apart from the
cover knocks (decaying sine pairs, 390-590 Hz) and the soft line-of-sight tones.
"""
import math
import os
import struct
import sys
import wave

RATE = 44100
NOTES = ((740.0, 0.085), (493.88, 0.105))  # Hz, seconds
GAP = 0.010          # silence between the notes, s
HARMONICS = 7        # odd harmonics summed into the square
ATTACK = 0.004       # raised-cosine onset per note, s
RELEASE = 0.020      # raised-cosine tail per note, s
PEAK_DB = -4.0


def note(freq, dur):
    n = int(round(dur * RATE))
    a, r = ATTACK * RATE, RELEASE * RATE
    out = []
    for i in range(n):
        t = i / RATE
        s = sum(math.sin(2 * math.pi * freq * k * t) / k for k in range(1, 2 * HARMONICS, 2))
        if i < a:
            s *= 0.5 - 0.5 * math.cos(math.pi * i / a)
        tail = n - i
        if tail < r:
            s *= 0.5 - 0.5 * math.cos(math.pi * tail / r)
        out.append(s)
    return out


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_dir = argv[0] if argv else os.path.join(root, "mods", "X2AccessCompanion", "Sounds")
    samples = []
    for k, (freq, dur) in enumerate(NOTES):
        if k:
            samples += [0.0] * int(round(GAP * RATE))
        samples += note(freq, dur)
    gain = 10 ** (PEAK_DB / 20.0) / max(abs(x) for x in samples)
    path = os.path.join(out_dir, "X2Access_Flanked.wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", max(-32767, min(32767, int(round(x * gain * 32767)))))
                               for x in samples))
    print(path, f"{len(samples) / RATE * 1000:.0f} ms")


if __name__ == "__main__":
    main(sys.argv[1:])
