# Cover earcons — design

**Lead review amendments (binding, override the body below):**
- A1. The side words are `CoverSideNorth="north side"` (`south side`, `east side`, `west side`), not a
  bare "north": step and preview lines already carry bearings like "4 north-east", and a bare
  compass word after one is ambiguous. Russian keeps "с севера" etc. Checklist lines that say
  "north" mean "north side".
- A2. P3 sharpened: the Highlander plays a SoundCue with `Actor.PlaySound` on the sound manager
  (`XComSoundManager.PlaySoundEvent`, Issue #10), and UE3 spatialises only MONO sources, so the
  stereo-baked East/West cues should keep their pan while the mono `_Mid` cue is the one at risk
  (it may pan with the camera). The verifier checks Mid after a camera rotation too. If Mid
  drifts, the first fix is to make `_Mid` a dual-mono STEREO wave (identical channels) in the
  writer/generator, which stays on PlaySoundEvent; the AudioComponent fallback is the last resort
  and needs the user's sign-off.
- A3. The soldier-switch knocks carry no side words, by design; a re-read (LT+A / Delete) gives them.

Player request: hear a sound instead of the words "high cover" / "low cover" when the cursor
steps, jumps to an ally or a destination, or a soldier arrives. Design only; the implementer
builds exactly this.

## Sounds already in play (must not be confused)

- **"Bump bump" on a soldier switch** is `SoundFX.AlienInRangeCue`, played by
  `UITacticalHUD_Enemies.OnActiveUnitChanged` (:228-260) when `iNumVisibleEnemies > 0`.
- **LOS earcons**: sine tones at 1590 Hz (Gained, 458 ms) and 2084 Hz (Lost, 349 ms). Both peak
  at -4 dBFS, mean -13.9 dB, mono 22.05 kHz.
- **Wall tones**: sustained noise beds at about 235 / 480 / 900 Hz, hard-panned east and west.
- **`SoundTacticalUI.CoverHighlightCue`** (`XComActionIconManager.CoverIconHighlightSound`, played
  natively). We don't know whether it fires on our cursor (probe P2).

## 1. Scope

| Surface | Change | Why |
|---|---|---|
| Cursor step, floor key, floor poll, plant, recenter, scanner go-there (`DescribeTile`) | cue + compass words | the user's core ask |
| Re-read (`CursorAnnounce`, verbose) | cue + compass words; "No cover" stays as text | the player asked for the read, so the empty answer is spoken |
| Move preview (`BuildMovePreview`) | cue + compass words; the "No cover" warning stays as text | the destination case |
| Arrival line (`X2AccessTacticalEvents` ~1951) | cue + compass words; "No cover" stays as text | "whenever we move" |
| Soldier switch (`X2AccessUnitReader.DescribeSelection`) | **new**: the cue only, no words | "focus to an ally". This line has no cover words today, so it adds sound without adding speech |
| Cover ring entries (`X2AccessObjectScanner` ~2171) | cue on announce + compass label | destinations, and one cue language everywhere |
| Squad ring cover detail, Positions labels (`CoverWords(ECoverType)`) | unchanged | a summary or worst-against-enemies value with no edges, in the game's own word. Open question |
| Shot readout / target cover / target-preview strip | unchanged | Agree with the lean: these give the ENEMY's cover. A knock there would read as "my cover" |

## 2. Direction

**One knock per covered edge**, in the same order as the words (engine flag order N, S, E, W,
which is `CoverEdgeWords`' loop). Each knock's pan is baked into the sample: **east hard right,
west hard left, north and south centred**, the same compass as the wall tones. The knock
carries the height. A **short compass word** per edge carries the side, so N and S stay
distinct and the knock count always matches the word count: a full north plus a half east
corner sounds knock(full, centre), knock(half, right), "north, east".
Not baked into combinations: 3^4 - 1 = 80 WAVs. Instead a timer-driven sequence on an actor,
**0.14 s** onset to onset. A typical one or two edges take at most 0.30 s. Every new landing cancels
the pending sequence, so nothing trails into the next step. Fully-sonic N/S (brightness or pitch
bend) was rejected: it adds a third dimension to a 100 ms sound heard at stepping speed.

## 3. The sounds

A struck-block "knock": a decaying sine, a second partial an octave up, and a 1 ms noise click.
It is percussive and pitched, so it can't be taken for the sustained LOS sines or the noise
beds. It's one hit per edge, never a same-pitch double thump like "bump bump".
- **High (full) cover**: 392 Hz, longer, peak -3 dBFS.
- **Low (half) cover**: the same block a perfect fifth up (587.33 Hz), shorter, peak -6 dBFS.

Full is lower, longer and louder: more mass sounds lower and rings longer. The user's own words
are full/half, and the low register keeps the knocks below 1.2 kHz, more than an octave under
the LOS tones. Measured output: High peak -3.0 / mean -15.7 dB, Low -6.0 / -18.9 dB. That's level
with the LOS WAVs for clips a third as long.

| File (in `Sounds/`) | Cue | Content |
|---|---|---|
| `X2Access_CoverHigh_Mid.center.wav` | `X2Access_CoverHigh_Mid` | high knock, mono |
| `X2Access_CoverHigh_East.right.wav` | `X2Access_CoverHigh_East` | same samples, right |
| `X2Access_CoverHigh_West.left.wav` | `X2Access_CoverHigh_West` | same samples, left |
| `X2Access_CoverLow_Mid.center.wav` / `_East.right` / `_West.left` | `X2Access_CoverLow_*` | low knock |

All are 44.1 kHz, 16-bit, mono (`make_sound_upk.py` applies the pan tag). The envelope is a
0.5 ms attack tau, then exponential decay: High f0 tau 40 ms, partial tau 20 ms, 160 ms total;
Low 25 / 12 ms, 110 ms total. The partial is at 0.35 amplitude, the click at -18 dB, with a
10 ms raised-cosine tail. The exact generator is below. It has been run and measured, and it is
deterministic.

## 4. No cover

Steps stay **silent**: no knock is the baseline, as today, where steps say nothing. On verbose
surfaces (re-read, arrival) and in the **move-preview warning**, "No cover" stays as **text**.
That warning gates the second confirm press, and a missing sound isn't something you can perceive.

## 5. Timing

The knocks start when the cover clause is built. That's before native speaks the line, the same
as `CueSight`. If the LOS cue fired on the **same landing**, the knocks start **+0.12 s** later
so the two onsets don't fuse. The knocks sit 1.4 to 2.5 octaves below the LOS tones, so the
overlap doesn't mask either one. On a soldier switch the knocks wait **0.45 s**, but only when
the soldier has a visible enemy, the game's own condition for "bump bump" (P1 sets the real value).

## 6. Setting

`[X2AccessCompanion.X2AccessCoverCues]` in `Config/XComGame.ini`:
`Mode=1` (0 words only, today's behaviour; **1 knocks + compass words**, the default; 2 knocks + the
full words, for learning), `EdgeSpacing=0.14`, `SightOffset=0.12`, `SelectDelay=0.45`. Loudness
follows the game's SFX slider. Mode 0 is the speech-only fallback.
New vocab keys `CoverSideNorth/South/East/West` go in `X2AccessVocab`, `.int` ("north"...) and
`.rus` ("с севера", "с юга", "с востока", "с запада"). They're separate keys so the direction
can be declined, and so they don't use `CompassNorth`'s nominative. `FullCover*`/`HalfCover*`/`NoCover`
stay. Their "High/Low cover" wording matches the game's `TargetHighCover`/`TargetLowCover`.

## 7. Parity

The game draws `UI_3D.Cover.CoverFull` / `CoverHalf` shield meshes on every cover edge within
`CoverIconTileRange` of the path destination (`XComActionIconManager`, defaultproperties :85-86).
Each sits on its edge's side and is tinted `FlankedColor` when flanked
(`XComPathingPawn.UpdatePathTileData`). The knocks show the same thing a sighted player sees at
the cursor: one mark per covered edge, full or half, on its side. Our knocks are for the
cursor tile only, as the words were; the ring covers the neighbours. Flanked stays a word.

## 8. Implementation plan

1. **`tools/make_cover_earcons.py`**: the script below. Run it once and commit the six WAVs.
2. **New `X2AccessCoverCues extends Actor config(Game)`**, modelled on `X2AccessWallTones`. It
   exists only for the timer, and holds no references. `Get(bCreate)` finds it by `DynamicActors`.
   Static `Play(int Flags, optional float Delay)`: when Mode is 0 it returns. Otherwise it clears
   the timer and queues one cue key per edge where `Flags & (COVER_North<<Dir)` (Dir 0..3).
   Height comes from `COVER_NLow<<Dir`. The slot is Mid for N/S, East, or West. It plays at once,
   or after `SetTimer(Delay)`. `NextKnock` calls `` `SOUNDMGR.PlaySoundEvent(key) `` (the
   CLAUDE.md earcon rule) and re-arms `EdgeSpacing`. **`Play(0)` cancels.** Every landing calls
   it, covered or not. `Volume` is applied in the generator (peak dB) and not at runtime. Fallback
   if P3 fails: six `AudioComponent`s built as in `X2AccessWallTones.Build`
   (`bAllowSpatialization=false`), with `Stop(); Play()` per knock. That deviates from the
   PlaySoundEvent rule, so the user signs off on it first.
3. **`X2AccessTileReader`**:
   - `CoverEdgeWords`: Mode 1 returns `CoverSide*` comma-joined (`AppendComma`). Modes 0/2 return
     today's words.
   - `DescribeCoverEdges(..., optional out int CueFlags)` sets `CP.Flags & 0xFF`, or 0.
   - `FlankersAtTile` :750 tests `(CP.Flags & 0x0F) != 0` instead of non-empty words.
   - `CueSight` sets a new `bSightCuedNow`.
   - `DescribeTile` calls `Play(CueFlags, bSightCuedNow ? SightOffset : 0)` and then clears the
     flag. On the never-seen branch it calls `Play(0)`.
   - `BuildMovePreview` calls `Play(CueFlags)`.
4. **`X2AccessTacticalEvents`** arrival: take `CueFlags`. Play them when the line is pushed. A held
   line stores them (`HeldArrivalCover`) and plays them in `FlushHeldArrival`, and drop clears them.
5. **`X2AccessUnitReader.DescribeSelection`** looks up the soldier's cover point. It calls
   `Play(Flags, VisibleEnemies > 0 ? SelectDelay : 0)` and adds no words.
6. **`X2AccessObjectScanner`**: add `CoverFlags` to `AccessMarker`, set it at :2171, and in
   `AnnounceCategory` call `Play(Entries[Idx].CoverFlags)` (0 cancels).
7. **`XComGameData.ini`**: add six `+SoundCuePaths="X2AccessSounds.X2Access_CoverHigh_Mid"` lines
   (`_East`, `_West`, and the same for `CoverLow`). **`XComGame.ini`**: the section in §6.
   Run `python tools/check_localization.py`. Update `docs/surfaces/tactical.md`.

**Probe first**
- P1: read `SoundFX.AlienInRangeCue` `Duration` (`just dev-props`), then set `SelectDelay` to
  that value + 0.1 s.
- P2: does `CoverHighlightCue` fire when our cursor lands on cover? If it does, report it. The
  knocks may then need the same offset as for LOS.
- P3: does `PlaySoundEvent` (which runs `Actor.PlaySound` on the sound manager) keep the baked
  pan? The east knock must be right-ear only and the west left-ear only. The Mid knock (a mono cue,
  like the LOS ones) must stay centred, and all of them must hold after rotating the camera 90°.
  If not, use the AudioComponent fallback in step 2.

**Live checklist** (Mode=1)
1. Step along a sandbag line: one higher, shorter knock on each step, plus "north" or similar. A
   west edge plays in the left ear.
2. Step onto a corner with a high north edge and a low east edge: a low centre knock, a higher
   right knock, then "north, east".
3. Step into open ground: silent. Hold the stick across a cover run: no knock trails a step.
4. Step across fog onto cover: the LOS tone first, the knocks about 0.12 s later, both audible.
5. Switch soldiers with the bumper while enemies are visible: "bump bump", then the knocks of the
   new soldier's tile. With no enemy visible, the knocks come at once.
6. Move preview to an open tile: "No cover" is spoken, and the second press is required. To a
   covered tile: knocks and "4 tiles, east".
7. Arrival after a move: the knocks plus "Arrived ..., east".
8. Cover ring browse: knocks per entry. Go-there: the knocks play again on landing.
9. Mode=0: exactly today's speech, no knocks. Mode=2: knocks plus "High cover north".

## Generator: `tools/make_cover_earcons.py`

```python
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
```
