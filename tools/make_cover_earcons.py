"""Generate the cover earcons into Sounds/ (spec: docs/cover-earcons-design.md).

    python tools/make_cover_earcons.py [out_dir]   # default mods/X2AccessCompanion/Sounds

Stdlib only and deterministic (seeded noise), so a rerun rewrites byte-identical WAVs and
tools/make_sound_upk.py leaves the package alone. One mono knock per height, written under the
three pan-tagged names; the pan itself is applied by make_sound_upk.py from the tag.
"""
import math
import os
import random
import struct
import sys
import wave

RATE = 44100
# height: f0 Hz, f0 decay tau s, 2nd partial ratio, its amplitude, its tau s, duration s, peak dBFS
SPECS = {
    "High": (392.00, 0.040, 2.0, 0.35, 0.020, 0.160, -3.0),
    "Low": (587.33, 0.025, 2.0, 0.35, 0.012, 0.110, -6.0),
}
PANS = (("Mid", "center"), ("East", "right"), ("West", "left"))
ATTACK_TAU = 0.0005   # tone onset, s
CLICK_TAU = 0.0008    # strike transient decay, s
CLICK_GAIN = 0.125    # -18 dB against the tone
FADE = 0.010          # raised-cosine tail, s
SEED = 1234


def knock(f0, tau0, ratio, amp1, tau1, dur, peak_db):
    rng = random.Random(SEED)
    n = int(round(dur * RATE))
    fade_n = FADE * RATE
    prev = 0.0
    out = []
    for i in range(n):
        t = i / RATE
        tone = (math.sin(2 * math.pi * f0 * t) * math.exp(-t / tau0)
                + amp1 * math.sin(2 * math.pi * f0 * ratio * t) * math.exp(-t / tau1))
        w = rng.uniform(-1.0, 1.0)
        click = 0.5 * (w - prev) * math.exp(-t / CLICK_TAU)  # first difference = high-passed noise
        prev = w
        s = (1.0 - math.exp(-t / ATTACK_TAU)) * tone + CLICK_GAIN * click
        tail = n - i
        if tail < fade_n:
            s *= 0.5 - 0.5 * math.cos(math.pi * tail / fade_n)
        out.append(s)
    gain = 10 ** (peak_db / 20.0) / max(abs(x) for x in out)
    return [x * gain for x in out]


def write(path, samples):
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", max(-32767, min(32767, int(round(x * 32767)))))
                               for x in samples))


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_dir = argv[0] if argv else os.path.join(root, "mods", "X2AccessCompanion", "Sounds")
    for height, spec in SPECS.items():
        samples = knock(*spec)
        for slot, tag in PANS:
            path = os.path.join(out_dir, f"X2Access_Cover{height}_{slot}.{tag}.wav")
            write(path, samples)
            print(path)


if __name__ == "__main__":
    main(sys.argv[1:])
