# Next steps — the backlog

What is NOT done yet: fixes built but never heard in game, checks that need the physical pad, known
defects and queued work. `CLAUDE.md` holds the rules; this file holds only open items. **What to do
first is decided in `accessibility-audit-2026-10-30.md` section 7** (Priority 1 is one journey on a
controller with speech only); this file holds the detail, and the audit's order wins where the two
differ. Doc paths below are relative to `docs/`.

## Rules

- **Every item has a stable ID (`NS-0xx`), a status, a priority and one line in the index.** A new
  item takes the next unused ID (never reuse one) and adds its index line in the same commit.
- **Status**: `fixed-unverified` (built and merged, not yet heard in game), `needs-pad` (needs the
  physical pad or the user's hands), `open` (not started), `blocked` (the item says on what).
- **Priority**: `P1` the controller journey (load, Avenger, Geoscape launch, win a mission, speech
  only); `P2` makes it faster or covers mouse mode; `P3` everything else; `process` tooling.
- **An item leaves this file in the same commit that verifies it in game.** No "done" marks and no
  changelog; git history keeps it. A partly verified item keeps only what is still unheard.
- **Per-round verification checklists live in the verifier's brief and report, never here.**
- **This file is not a rule store.** Durable engine facts go to `engine-notes.md`, surface rules to
  `surfaces/*.md`, key facts to `input-map.md`, rules that bite the next surface to `CLAUDE.md`.
  An item may point at them; it does not restate them.
- Index order: priority, then status (`fixed-unverified`, `needs-pad`, `open`, `blocked`), then ID.

## Index

<!-- index:start -->
| ID | Status | Priority | Title |
|---|---|---|---|
| [NS-001](#ns-001-round-12-tactical-fixes) | fixed-unverified | P1 | Round 12 tactical fixes |
| [NS-008](#ns-008-hacking-on-the-pad) | fixed-unverified | P1 | Hacking on the pad |
| [NS-030](#ns-030-round-12-geoscape-and-strategy-fixes) | fixed-unverified | P1 | Round 12 Geoscape and strategy fixes |
| [NS-040](#ns-040-round-12-avenger-and-armory-fixes) | fixed-unverified | P1 | Round 12 Avenger and Armory fixes |
| [NS-099](#ns-099-loot-recovery-screen-reads-only-its-title) | fixed-unverified | P1 | Loot recovery screen reads only its title |
| [NS-100](#ns-100-flanked-earcon) | fixed-unverified | P1 | Flanked earcon |
| [NS-102](#ns-102-speech-normalisation-full-rank-names-and-capitalised-words) | fixed-unverified | P1 | Speech normalisation: full rank names and capitalised words |
| [NS-127](#ns-127-area-attack-lines-never-name-who-was-hit) | fixed-unverified | P1 | Area attack lines never name who was hit |
| [NS-128](#ns-128-fire-on-the-ground-and-paths-through-it-are-silent) | fixed-unverified | P1 | Fire on the ground and paths through it are silent |
| [NS-130](#ns-130-burning-explosive-objects-are-silent) | fixed-unverified | P1 | Burning explosive objects are silent |
| [NS-132](#ns-132-jaws-cuts-a-line-short-when-the-next-arrives) | fixed-unverified | P1 | JAWS cuts a line short when the next arrives |
| [NS-138](#ns-138-enemy-extraction-point-is-never-located) | fixed-unverified | P1 | Enemy extraction point is never located |
| [NS-139](#ns-139-the-mind-controller-is-not-identified-when-targeting) | fixed-unverified | P1 | The mind controller is not identified when targeting |
| [NS-145](#ns-145-evac-go-there-lands-outside-the-zone-and-no-evac-spot-finder) | fixed-unverified | P1 | Evac go-there lands outside the zone, and no evac spot finder |
| [NS-146](#ns-146-go-there-toward-a-far-enemy-offers-no-dash-and-barely-closes-in) | fixed-unverified | P1 | Go-there toward a far enemy offers no dash and barely closes in |
| [NS-147](#ns-147-dash-spots-toward-an-enemy-are-dropped-when-they-leave-no-shot) | fixed-unverified | P1 | Dash spots toward an enemy are dropped when they leave no shot |
| [NS-148](#ns-148-x-on-a-far-enemy-or-evac-zone-offers-no-short-move) | fixed-unverified | P1 | X on a far enemy or evac zone offers no short move |
| [NS-149](#ns-149-a-won-hack-is-announced-as-missed) | fixed-unverified | P1 | A won hack is announced as missed |
| [NS-150](#ns-150-the-ascension-gate-platform-is-not-located) | fixed-unverified | P1 | The Ascension Gate platform is not located |
| [NS-151](#ns-151-a-ranked-recruit-reads-no-choice-at-every-rank-but-the-newest) | fixed-unverified | P1 | A ranked recruit reads no choice at every rank but the newest |
| [NS-152](#ns-152-go-there-toward-a-far-marker-circles-instead-of-closing-in) | fixed-unverified | P1 | Go-there toward a far marker circles instead of closing in |
| [NS-153](#ns-153-free-aim-names-enemies-the-throw-then-misses) | fixed-unverified | P1 | Free aim names enemies the throw then misses |
| [NS-154](#ns-154-rocket-launcher-aim-names-the-target-the-rocket-never-reaches) | fixed-unverified | P1 | Rocket launcher aim names the target the rocket never reaches |
| [NS-003](#ns-003-one-go-there-button-with-shooting-spots) | fixed-unverified | P2 | One go-there button with shooting spots |
| [NS-004](#ns-004-flank-state-on-soldier-switch) | fixed-unverified | P2 | Flank state on soldier switch |
| [NS-006](#ns-006-single-press-move-when-the-preview-has-no-warning) | fixed-unverified | P2 | Single-press move when the preview has no warning |
| [NS-007](#ns-007-compact-relative-positions) | fixed-unverified | P2 | Compact relative positions |
| [NS-009](#ns-009-firefight-speech-edge-cases) | fixed-unverified | P2 | Firefight speech edge cases |
| [NS-010](#ns-010-mission-narration-first-pass) | fixed-unverified | P2 | Mission narration first pass |
| [NS-011](#ns-011-pod-reveal-and-reinforcement-drop-edge-cases) | fixed-unverified | P2 | Pod reveal and reinforcement drop edge cases |
| [NS-012](#ns-012-path-hazards-and-sightings-edge-cases) | fixed-unverified | P2 | Path hazards and sightings edge cases |
| [NS-013](#ns-013-evac-and-the-skyranger-call-on-the-pad) | fixed-unverified | P2 | Evac and the Skyranger call on the pad |
| [NS-014](#ns-014-targets-stop-and-the-commands-chosen-gate) | fixed-unverified | P2 | Targets stop and the Commands Chosen gate |
| [NS-015](#ns-015-chosen-reveal-and-screens-inside-a-cutscene) | fixed-unverified | P2 | Chosen reveal and screens inside a cutscene |
| [NS-031](#ns-031-round-10-strategy-residual) | fixed-unverified | P2 | Round 10 strategy residual |
| [NS-032](#ns-032-round-8-strategy-residual) | fixed-unverified | P2 | Round 8 strategy residual |
| [NS-033](#ns-033-geoscape-clock-kinds-and-locks-in-mouse-mode) | fixed-unverified | P2 | Geoscape clock, kinds and locks in mouse mode |
| [NS-035](#ns-035-dark-events-board-residual) | fixed-unverified | P2 | Dark Events board residual |
| [NS-042](#ns-042-staffing-built-facilities-and-the-upgrade-screen) | fixed-unverified | P2 | Staffing built facilities and the upgrade screen |
| [NS-058](#ns-058-context-help-on-question-mark) | fixed-unverified | P2 | Context help on question mark |
| [NS-063](#ns-063-vocab-resolution-checks) | fixed-unverified | P2 | Vocab resolution checks |
| [NS-090](#ns-090-the-lost-have-no-go-there-spots) | fixed-unverified | P2 | The Lost have no go-there spots |
| [NS-091](#ns-091-go-there-toward-any-out-of-range-target) | fixed-unverified | P2 | Go-there toward any out-of-range target |
| [NS-094](#ns-094-audio-tone-glossary) | fixed-unverified | P2 | Audio tone glossary |
| [NS-095](#ns-095-focus-lands-on-the-first-section-after-a-sub-screen-returns) | fixed-unverified | P2 | Focus lands on the first section after a sub-screen returns |
| [NS-111](#ns-111-confirmation-popups-land-on-their-buttons) | fixed-unverified | P2 | Confirmation popups land on their buttons |
| [NS-113](#ns-113-lt-chords-leak-their-button-on-the-geoscape) | fixed-unverified | P2 | LT chords leak their button on the Geoscape |
| [NS-121](#ns-121-right-stick-reads-the-research-details) | fixed-unverified | P2 | Right stick reads the research details |
| [NS-125](#ns-125-engineering-build-items-on-the-pad) | fixed-unverified | P2 | Engineering build items on the pad |
| [NS-129](#ns-129-bleed-out-countdown-is-not-spoken) | fixed-unverified | P2 | Bleed-out countdown is not spoken |
| [NS-131](#ns-131-lt-rb-before-the-free-aim-starts-reads-free-aim-no-target) | fixed-unverified | P2 | LT+RB before the free aim starts reads "Free aim, no target" |
| [NS-133](#ns-133-last-known-enemy-positions-in-the-scanner) | fixed-unverified | P2 | Last known enemy positions in the scanner |
| [NS-060](#ns-060-physical-pad-on-the-directinput-path) | needs-pad | P2 | Physical pad on the DirectInput path |
| [NS-057](#ns-057-mouse-mode-run-past-the-shell) | open | P2 | Mouse-mode run past the shell |
| [NS-097](#ns-097-controller-native-menu-input) | open | P2 | Controller-native menu input |
| [NS-017](#ns-017-tile-cursor-first-passes) | fixed-unverified | P3 | Tile cursor first passes |
| [NS-020](#ns-020-object-scanner-rings-residual-checks) | fixed-unverified | P3 | Object scanner rings residual checks |
| [NS-021](#ns-021-tactical-readouts-first-passes) | fixed-unverified | P3 | Tactical readouts first passes |
| [NS-022](#ns-022-tactical-narration-gaps) | fixed-unverified | P3 | Tactical narration gaps |
| [NS-023](#ns-023-small-tactical-reports-from-2026-11-02) | fixed-unverified | P3 | Small tactical reports from 2026-11-02 |
| [NS-024](#ns-024-tactical-wording-defects) | fixed-unverified | P3 | Tactical wording defects |
| [NS-025](#ns-025-hacking-odds-before-commit) | fixed-unverified | P3 | Hacking odds before commit |
| [NS-029](#ns-029-tactical-legacy-pack-mission-half) | fixed-unverified | P3 | Tactical Legacy Pack mission half |
| [NS-037](#ns-037-strategy-chains-unexercised-branches) | fixed-unverified | P3 | Strategy chains unexercised branches |
| [NS-038](#ns-038-mission-blade-punts) | fixed-unverified | P3 | Mission blade punts |
| [NS-041](#ns-041-photobooth-review-is-unread) | fixed-unverified | P3 | Photobooth review is unread |
| [NS-043](#ns-043-avenger-hud-and-ant-farm-residual) | fixed-unverified | P3 | Avenger HUD and ant farm residual |
| [NS-044](#ns-044-armory-and-soldier-screens-first-passes) | fixed-unverified | P3 | Armory and soldier screens first passes |
| [NS-045](#ns-045-chosen-dossier-and-bond-screens) | fixed-unverified | P3 | Chosen dossier and bond screens |
| [NS-046](#ns-046-black-market) | fixed-unverified | P3 | Black market |
| [NS-047](#ns-047-campaign-endings-and-the-memorial) | fixed-unverified | P3 | Campaign endings and the memorial |
| [NS-051](#ns-051-legacy-listeners-join-with-a-bare-full-stop) | fixed-unverified | P3 | Legacy listeners join with a bare full stop |
| [NS-053](#ns-053-pause-menu-mod-rows) | fixed-unverified | P3 | Pause menu mod rows |
| [NS-054](#ns-054-mod-config-menu) | fixed-unverified | P3 | Mod Config Menu |
| [NS-055](#ns-055-tactical-legacy-pack-shell-half) | fixed-unverified | P3 | Tactical Legacy Pack shell half |
| [NS-106](#ns-106-small-tactical-fixes-from-the-2026-11-05-reports-batch-gb) | fixed-unverified | P3 | Small tactical fixes from the 2026-11-05 reports (batch GB) |
| [NS-107](#ns-107-small-strategy-fixes-from-the-ns-103-reports) | fixed-unverified | P3 | Small strategy fixes from the NS-103 reports |
| [NS-108](#ns-108-round-19-batch-ha-small-tactical-fixes) | fixed-unverified | P3 | Round 19 batch HA small tactical fixes |
| [NS-109](#ns-109-small-strategy-fixes-from-the-ns-088-reports) | fixed-unverified | P3 | Small strategy fixes from the NS-088 reports |
| [NS-018](#ns-018-targeting-across-floors) | open | P3 | Targeting across floors |
| [NS-026](#ns-026-path-marker-exact-parity-read) | open | P3 | Path-marker exact-parity read |
| [NS-027](#ns-027-rooms-partition) | open | P3 | Rooms partition |
| [NS-028](#ns-028-more-earcons) | open | P3 | More earcons |
| [NS-034](#ns-034-ufo-and-covert-action-ring-entries) | open | P3 | UFO and covert action ring entries |
| [NS-039](#ns-039-strategy-panels-still-unread) | open | P3 | Strategy panels still unread |
| [NS-062](#ns-062-camera-bindings-and-the-gog-tutorial) | open | P3 | Camera bindings and the GOG tutorial |
| [NS-072](#ns-072-distribution-to-the-workshop) | open | P3 | Distribution to the Workshop |
| [NS-073](#ns-073-third-party-mod-support) | open | P3 | Third-party mod support |
| [NS-124](#ns-124-build-items-resources-stop-unreachable-by-pad) | open | P3 | Build Items resources stop unreachable by pad |
| [NS-056](#ns-056-my2k-legal-documents) | blocked | P3 | My2K legal documents |
| [NS-074](#ns-074-gog-build-on-a-gog-machine) | blocked | P3 | GOG build on a GOG machine |
| [NS-075](#ns-075-install-check-on-non-steam-copies) | blocked | P3 | Install check on non-Steam copies |
| [NS-067](#ns-067-curated-save-library) | open | process | Curated save library |
| [NS-069](#ns-069-dev-server-resets-connections) | open | process | Dev server resets connections |
| [NS-070](#ns-070-sdk-dump-under-the-highlander-beta) | open | process | SDK dump under the Highlander beta |
| [NS-071](#ns-071-dev-harness-tile-and-tactical-endpoints) | open | process | Dev harness tile and tactical endpoints |
| [NS-077](#ns-077-worktree-deploy-inputs) | open | process | Worktree deploy inputs |
| [NS-066](#ns-066-tactical-regress-scenario) | blocked | process | Tactical regress scenario |
<!-- index:end -->

## Tactical

### NS-153 Free aim names enemies the throw then misses
`fixed-unverified` · `P1` · `X2AccessTacticalReader.DescribeAim` / `ArcLanding` / `BuildThrowSpots`, `X2AccessVocab`

User 2026-11-12: a grenade line said "blocked" yet named an enemy, and the throw did no damage; they also wanted to know whether a
target is at the centre or the edge, and the recommended spot to prefer blasts that hit several enemies. Built and heard on the r33
and Campaign 10 saves: every aim line resolves the arc synchronously and describes the blast at the real landing ("9 tiles north.
Blocked, lands 8 tiles north, up. Blast: nothing"); units read "at the centre" / "at the edge" by the ApplyFalloff ring; `/` (LT + RB)
on an enemy and `]` (LT + X / LT + B) step throw spots ("Throw spot 2 of 5, hits 1 enemy. 9 tiles north-east. Blast: Advent Trooper at
the edge"); a throw at spot 2 killed the named trooper. Details and the measurement: `surfaces/tactical.md`, free aim.

Hear (still unheard): two enemies within two tiles of each other, where the spot line should read "hits 2 enemies" and name both;
the Second Wave Explosive Falloff clause on Delete (the option was off); the blaster launcher (its landing resolves through
`CalculateBlasterBombTrajectoryToTarget`, never run); a civilian or squadmate in a throw spot's blast.

### NS-154 Rocket launcher aim names the target the rocket never reaches
`fixed-unverified` · `P1` · `X2AccessTacticalReader.BlastCentre` / `StraightImpact` / `BlockedPhrase`, `X2AccessVocab` (`BlockedHits`)

User 2026-11-12: SPARK-001's Rocket Launcher, LT + RB on a Superheavy Turret one floor up: "Blast: Superheavy Turret at the centre", fired, no damage. The rocket flies straight and blows up at the first blocked tile on the line (`X2TargetingMethod_RocketLauncher.Update`), and the old gate skipped it. Now `BlastCentre` runs the method's own `Update(0.0)` then `GetTargetLocations`; the line says "Blocked, hits 2 tiles east, up" and names the blast there, throw spots verify by the real impact. Heard on the Turn 4 autosave: clean spot "5 tiles east, 1 floor up. Blast: Superheavy Turret at the centre", fired, "Turret, 3 damage ... killed"; blocked aims read "Blocked, hits 1 tile north, up". A grenade step still reads "Blocked, lands".

Hear (still unheard): the exact repro (the user's save has 0 rocket charges); a rocket behind a low wall that the left/right peek clears; the Russian line.

### NS-131 LT+RB before the free aim starts reads "Free aim, no target"
`fixed-unverified` · `P2` · `src/gamepad.cpp`, `src/free_aim.cpp`, `src/aim_chain.h`, `X2AccessTacticalReader.uc` (`freeaimpending`)

Round 31 (2026-11-06, Campaign 8 Wolf Tower): heard and passed. Grenade selected (A: "Free aim, no target. A to aim"), scanner selection set, LT+RB: 22:13:28.564 "FreeAim: LT+RB raised the aim (A sent)", 22:13:28.601 "FreeAim: active", "Aiming. On your own tile. Warning: friendly fire ...", layer `targeting -> freeaim`, then 22:13:28.621 "aim is live, aiming at the scanner selection" and "Aiming. 3 tiles west. Warning: friendly fire, Corporal Matthew White in blast". With an out-of-range enemy selected (22:08:17) the aim came up and said "Out of range". On a shot with a target list LT+RB still cycles (22:15:31 Sectoid, 22:15:34 Spectral Zombie).

2026-11-07 (fresh launch, Campaign 13): LT+RB on Throw Frag Grenade with nothing selected raised the aim and said "No marker selected" (11:17:46.505). Still unheard: the aim line at an in-range ENEMY, and the 1.5 s "aim chain gave up" path.
### NS-130 Burning explosive objects are silent
`fixed-unverified` · `P1` · `X2AccessExplosives.uc`, `X2AccessObjectScanner.uc`, `X2AccessUnitReader.uc`, `X2AccessMissionPoll.uc`

Round 31 (Wolf Tower): heard 22:15:43.488 "Explosive object burning, 8 tiles south." (a flatbed lit by a zombie explosion) and, next turn, 22:18:48.276 "Explosive object exploded at Sectoid." then "Sectoid, 6 damage, 2 of 8 health." once, no doubling. Not heard: the "beside <soldier>" variant, the scanner row "Burning explosive object" (round 31: the Objects ring held only doors, because it iterated InteractiveObjects and cars and tanks are plain destructibles. Fixed in code: `AddBurningExplosives` now lists each lit prop the squad has seen, found through its fuse effect, label "Burning explosive object", go-there like any object; unlit props are still NOT listed, design pending. To hear: light a car or tank, open the Objects ring, find the row with its bearing and reach words, press go-there on it; check it vanishes after it explodes), the in-blast-range phrase on selection and at turn start (nobody stood in a blast), an xctl shot of the flames (a shot of the burning trucks was taken, flames visible).
### NS-132 JAWS cuts a line short when the next arrives
`fixed-unverified` (speech half) / `open` (commlink half) · `P1` · `tts.cpp`, `speech_pacer.cpp`, Prism's JAWS backend (`input-map.md`, speech)

User 2026-11-06 (JAWS, Wolf Tower): "Explosive object exploded." (23:40:05.619) was cut off by
"Central: We need to get our people back on their feet, Commander!" (23:40:06.241); 2026-11-07: turn-start
lines are cut too. Finding: Prism's JAWS backend calls `SayString(text, flush)` with our `interrupt`
(always false) as `flush`, and JAWS still drops the string it is reading when the next one arrives; NVDA's
backend calls `nvdaController_speakText`, which queues. Prism has no is-speaking query for JAWS. Measured
over 3591 spoken lines (X2Access.log, .1.log): 14% of consecutive lines are under 250 ms apart, 21% under
500 ms, 38% under 1 s; at turn starts "Your Turn", the burn/explosion tick, "N enemies in squad view...",
the selected-soldier line and the status lines follow each other 4-110 ms and 0.6-1.4 s apart, while a
50-character line takes about 3.5 s to read.

Fix (JAWS only; `prism_backend_name == "JAWS"`): `TTS::Speak` hands each line to `SpeechPacer`
(`src/speech_pacer.h`, pure and unit-tested, `tests/graph/SpeechPacerTests.cpp`) and `TTS::Pump()`, run
after the narrator flush every game tick, sends what is due. Event narration (Combat, Alert) waits 200 ms
for company and is joined into ONE utterance, each line keeping its end punctuation ("Your Turn. Explosive
object exploded. ..."); after a send, the next one waits for the previous utterance's estimated speaking
time (14 chars/s, 0.3-8 s) and never more than 2.5 s from the line's arrival. Focus and Aid lines (answers
to a key press) leave at the end of the tick they arrive in, with whatever is pending joined ahead of them
(nothing dropped, same order as before); a focus line within 400 ms of a key or pad press (`TTS::NotePress`, called
from the window procedure and the pad poll) is never paced; a focus line with no recent press (the
turn-start auto-selected soldier) less than 150 ms after another send is paced with a 1.2 s ceiling. `TTS::Silence` and `SetEnabled(false)`
clear pending text; the text-entry echo bypasses the pacer. Other readers are untouched.
What to hear (JAWS): a turn start reads "Your Turn", the explosion and burn lines, the squad-view line and
the soldier line one after another with nothing cut, in order; the Explosive object line is followed
(after its speaking time, at most 2.5 s) by the Central line; arrowing through a list is immediate.
Watch for: a combat line arriving ~200 ms later than before; a long turn-start run slower than the
reader's real pace is cut at the 2.5 s ceiling; a system focus line right after a press-caused one.

Regression found on first deploy (2026-11-07 02:45): "Speech failed on 'JAWS': Internal backend error" on the
second send, then `RebindBackend` took OneCore for the rest of the session (Prism never reports a change while
JAWS stays up). Root cause NOT proven offline. The COM-thread hypothesis is only half supported: the first
JAWS send (the greeting, via `Pump()` on the game tick) worked from a thread other than the binding (init)
thread, and the pre-pacer build also spoke from the game thread, so cross-thread use alone did not break it.
What the code does establish: the init thread exits after load and with it the apartment the JAWS proxy was
made in; the re-bind ran on a thread with no `CoInitializeEx`, where `CoCreateInstance` fails and Prism's
`create_best` silently falls through to OneCore (that part of the log is explained); the failed send itself is
one code for any HRESULT or a FALSE from JAWS. Changes: the backend is bound by the first `Pump()` on the game
thread, which then owns every create/speak/stop (other threads park lines, `Pump` routes them) with an STA
initialised there; a failed send is retried once on the same backend; a dropped backend is asked for again
every 5 s on a later line; the failure log now carries thread, apartment HRESULT and JFWUI2 presence.
To confirm in game (JAWS): `COM on speech thread N: CoInitializeEx = ...`, `Speech backend thread is N`,
`Speech backend now 'JAWS' (was 'none')` all with the same N and no "Speech failed" lines. If a failure still
shows, read it: `apartment hr=0x800401F0` means no COM, `type=` MTA/STA tells which; `Speech on 'JAWS'
recovered on the immediate retry` is a transient; `Speech backend back to 'JAWS'` is the probe winning.

Also from the same report: the user hears the Chosen and Central commlink lines although they keep
subtitles off. The commlink reader is gated on the engine's subtitle flag
(`X2AccessTransientReader.PollCommLink` ~118, `surfaces/strategy.md` "The commlink obeys the game's
SUBTITLE SETTING"), so either Show Subtitles is on in the user's options, or the engine flag is true
while the option reads off (the `XComEngine.ini` `bSubtitlesEnabled=true` vs profile split noted in
`engine-notes.md`). Check which on the user's machine (is the line drawn on screen?) before changing
anything.

### NS-127 Area attack lines never name who was hit
`fixed-unverified` · `P1` · combat log (`X2AccessTacticalEvents`, `BuildAbilityLine` / `MultiTargetNames`), `X2AccessVocab`

Round 31: the Spectral Zombie death explosion passed (22:15:43.229): "Spectral Zombie: Explosion at Squaddie Mary Ryan, Corporal Maricruz Martinez." followed by the damage lines. Observation: a civilian also hit in the same blast ("Julie Dumont, 4 damage.", then killed) is not named in the explosion line (only squad units were); decide whether that is intended. Still unheard: the Advent Purifier's death explosion; the Warlock's cast line reads "Warlock: Spectral Zombie." (this Chosen's ability name).
### NS-128 Fire on the ground and paths through it are silent
`fixed-unverified` · `P1` · combat log (`X2AccessTacticalEvents.FireLineOnce`), melee targeting line (`X2AccessTacticalReader.DescribeAttackPath`), `X2AccessHelper.PathHazardWords`

Round 31: the move preview says "Dash, ends in Fire, Seen by 1. walk 7 tiles" (22:11:01) and, for a dash, "Dash, path crosses Fire. walk 14 tiles" (turn 1, go-there on the objective marker). Still unheard: "Fire on N tiles, around <unit> / <direction>" after a Purifier flamethrower, burning car or incendiary (no Purifier or incendiary reached), and "path crosses fire" / "ends in fire" on a melee move-attack (Rend / Slash). Smoke is still not spoken.
### NS-129 Bleed-out countdown is not spoken
`fixed-unverified` · `P2` · `X2AccessHelper.BleedOutWords`

Heard 2026-11-06 (Campaign 8, Wolf Tower, controller mode): the scanner's Squad entry "Tatyana Smirnova, Bleeding Out: 2, ... 1 of 9 health", the turn-start "Cannot act: Smirnova Bleeding Out: 1" and the squad brief "Done: Smirnova Bleeding Out: 1" all matched the game's unit flag counter (`m_nCriticallyWoundedTurns` read 1). Still unheard: the `;` sheet line (a downed soldier cannot be selected, so it needs another route to that readout, if one exists); the Stabilize ability beside a bleeding-out ally with a medikit soldier next to them.

### NS-001 Round 12 tactical fixes
`fixed-unverified` · `P1` · `X2AccessTacticalEvents`, `X2AccessObjectScanner`, `X2AccessTacticalReader`, `recipe_tactical.cpp`, `gamepad.cpp` (merged 5a590d2, d1db506 + 59aa962)

Heard 2026-11-04 on a normal mission (Campaign 5 Gatecrasher, controller mode): HUD entry on the first
ability, aim start line once, bumper target cycle, shot punctuation on a one-victim kill, objective
marker named "Plant X4". Still unheard:
- Pod-reveal hold: heard in the round 14 journey and again 2026-11-06 (two pods) ("Enemy sighted: ADVENT Priest, Advanced Trooper."
  before the arrival line). Still unheard: the 6 s fallback and the 10 s / 40 s caps.
- Shot punctuation with several victims (semicolons). Gatecrasher's pods never stood close enough for
  one grenade; needs a bigger pod. (Frozen scanner order and "Blocked, lands" on its own line were
  heard 2026-11-05, pad and keyboard.)
- Loot toast: "Collected automatically, nothing to pick up." (the "Loot available" line was heard
  in journey 14, the mission-end variant 2026-11-05 and "(1) Advent Trooper Corpse dropped. Recovered at mission end,
  nothing to pick up." four times 2026-11-06).
- Noise indicator: "Noise heard, <direction>" plus rough distance, at the arrow.
- Mouse mode: HUD entry, aim start line and the shot readout were heard 2026-11-05; the rest is owed.


### NS-099 Loot recovery screen reads only its title
`fixed-unverified` · `P1` · `LootName` in `recipe_tactical.cpp` (`surfaces/tactical.md`, loot receipt; NS-021)

Not exercised 2026-11-06 (round 26 too: three troopers and an officer died, none dropped loot: 'Corpse dropped. Recovered at mission end, nothing to pick up'; round 25: a trooper dropped "Loot available for pickup, expires in 3 turns", the squad was three dead by the time the last soldier could walk 18 tiles, and the marker expired; the Loot ring entry is "Loot: Advent Trooper, expires in 3 turns"). Earlier: (round 16 and the tactical sweep): no loot marker appeared (every corpse said "Recovered at mission end").

Cause (log 18:10:19 and 18:21:36): the rows WERE there and the first item was spoken 1 ms after the
title ("ADVENT Trooper, Advanced Auto-Loader, 1 of 2"); "0 focus targets" is a log artifact. Only the
opening line lacked the items. Fix: it now reads title, looter, then every item with its xN suffix.
Verifier: loot a corpse or crate on a Gatecrasher mission (kill an ADVENT Trooper or Officer, move onto
its Loot marker) in controller AND mouse mode; hear "LOOT RECOVERY, <rank name>, <item>, <item xN>", then
the first item stop, the next, then OK; Enter closes. No doubled title. Unproven: that the reported
"found only by moving the stick" was the first item line being cut by the user's reader rather than a
build-time empty list; if a haul ever speaks fewer items than shown, look there.

### NS-100 Flanked earcon
`fixed-unverified` · `P1` · `X2AccessCoverCues`, `X2AccessTileReader`, `X2AccessUnitReader`, `X2AccessObjectScanner`, `X2AccessPositionAdvisor`, `Sounds/X2Access_Flanked.wav`

Not exercised 2026-11-06 (round 16): no soldier stood on a flanked cover tile in Campaign 11 Gatecrasher Turn 2 (soldier switch, cursor, Squad ring and every go-there spot read unflanked, no "flanked" word and no cue line anywhere). Needs a save with a half-cover tile an enemy sees from the side. The tactical sweep (Campaign 11, five enemies in sight) again found no
spoken "flanked" and no flanked tile on a soldier switch, cursor or move, and the tone cannot be proven from the harness
(no log line, closed in round 25: 'earcon played' now logs); the glossary entry resolves (NS-094).

Round 25 log evidence (NS-117 closed): 'earcon played X2Access_Flanked' 8 times in one Gatecrasher run, cover knocks 80+, 'X2Access_LOS_Gained' once, and no spoken "flanked" except the go-there phrase "not flanked by visible enemies". Still by ear: that the tone is the descending buzz and never doubles with a word.

Verify by ear: a descending two-note buzz (harsh, unlike the knocks) sounds INSTEAD of the word
"flanked", once per line, after the cover knocks, on the soldier switch, cursor tile, move preview
(its warning keeps "Seen by N", no dangling comma), arrival line, Squad and cover ring entries, and
Positions and go-there spots. A line with no flank stays silent, a new step cancels a pending tone.
The tone must be in the NS-094 glossary. Round 17 also cancels a queued tone on the empty-ring and
empty-set go-there answers and rebuilds the Positions cache when the cue Mode changes.


### NS-102 Speech normalisation: full rank names and capitalised words
`fixed-unverified` · `P1` · `src/speech_normalise.cpp`, `src/speech_normalise_loader.cpp`, `X2AccessRanks.uc`, `X2AccessVocab`, `localization.md`

Heard through 2026-11-06 (rounds 16, 18, 23 and the tactical sweep): startup counts, soldier switch, memorial,
View Soldiers, load list, bonds, squad select, text-entry echo, the tactical switch ("Rookie Hugo Torres"),
after action ("Kia, Rookie, Chepurnov, Missions, 1, Kills, 0"), the promotion alert ("Squaddie Elisabeth
Mulder, Sharpshooter"); the sweep's ring (501 lines) has no double space, no `[A-Z]{3,}` run, no short rank.
- Not heard: the Loot recovery receipt (NS-099), and the Russian pass (user 2026-11-05).

### NS-003 One go-there button with shooting spots
`fixed-unverified` · `P2` · `X2AccessPositionAdvisor.uc`, `X2AccessObjectScanner`, `object_scanner.cpp`, `gamepad.cpp`

User playtest 2026-11-03 (controller, Campaign 6); a request, not yet a design.
LT+B (Positions, which plant the cursor as you step) and LT+RB (plant on any other scanner selection)
behave differently, and the difference is confusing. Wanted: one button that cycles through every
option for the selected category or item; when the item has only one option, that is simply where
the cursor goes. And for an ENEMY (or any target), the options should include good tactical spots to
shoot it FROM — positions with a shot on that enemy (cover, not flanked by visible enemies), not just
the tile next to it. Natural shape: the Positions advisor (`X2AccessPositionAdvisor.uc`) gains a
target mode that scores reachable tiles by "has a shot on this unit" plus its usual terms, and the
scanner's go-there verb offers those spots for an enemy selection, the objective-ward spots for a
marker, and the marker tile itself as the fallback. The user also asked (same session) about steering
toward the objective: Positions only uses the objective direction as a tie-break with no enemy in
view; a stronger "toward the objective" weight belongs in the same rework. Fog rule unchanged:
visible enemies only.

Built (fa3a16b): apostrophe / pad LT+B (LT+RB an alias outside free aim) steps the options of the
current scanner selection and plants each silently. Heard 2026-11-04: enemy ("Shot on ADVENT Trooper,
No cover, 1 shot, Dash, 8 tiles south-east, 3 of 5", about 50 ms from press to speech, "checked 237 of
427 reachable tiles" spoken on the first step), LT+RB alias, marker (its tile first, then spots), A
after a plant, no second tile readout. Still unheard: "No spot with a shot on <name> this turn", the
Positions ring stepped with nothing selected after a soldier switch, and the log line when
`UITacticalHUD_EnemyPreview.StandardAbilityTarget` is none. The flank disagreement is fixed (one shared
test, `surfaces/tactical.md`, "One flank test"); heard 2026-11-04 that spot labels now match the
preview ("High Cover, not flanked ..." previews "High cover east. Seen by 1"). Still unheard: a spot
label that says "flanked" (none of the five spots was). With an enemy selected, the Positions ring is
reached by Ctrl+PageDown.

### NS-004 Flank state on soldier switch
`fixed-unverified` · `P2` · `X2AccessUnitReader` (selection line), `X2AccessTileReader.DoesFlankCover` (merged b67e9b0)

User playtest 2026-11-03. When LB/RB (or Tab/E/Q) switches soldiers, the line should say whether
that soldier is currently flanked (by a visible enemy) — the same fact the game draws as the
red/yellow shield on the unit flag. Today the switch reads name, health and actions
(`X2AccessUnitReader` selection line). Use the tile reader's flank test (`DoesFlankCover`, as the
move preview's "flanked" does) against visible enemies only.

Built (b67e9b0), then moved onto the shared flank test (`surfaces/tactical.md`, "One flank test"): the
old `IsFlanked(, true)` counted only flankers the SELECTED soldier sees, so a flanker only a squadmate
sees kept it silent. Heard 2026-11-04: "Rk. Roberto Fernandez. 5 of 5 health. 2 actions. 2 enemies
visible. flanked" on loading the Gatecrasher save. Heard 2026-11-05 (Campaign 3 Forge, pad): RB onto a
flanked soldier ("Col. Jeremy Lee. 19 of 19 health, armour 1. 2 actions. 1 enemy visible. flanked"), and
the Squad ring agreeing ("Jeremy Lee, 2 actions, flanked"). Still unheard: the two agreeing AFTER a move.

### NS-006 Single-press move when the preview has no warning
`fixed-unverified` · `P2` · `X2AccessTileReader.CursorMoveTo`, `BuildMovePreview`

User playtest 2026-11-03. Two presses of A to move is by design: the first press previews the move
(tiles, dash, path risks such as "breaks concealment", cover at the end, seen-by count), the second
commits — the blind stand-in for a sighted player hovering the path, and a guard against an
accidental move that breaks concealment or spends the turn.
**Decided by the user: single press when the preview has no warnings.** Keep the two-press confirm
whenever a warning applies, and speak the warning first so the player knows why it asks. Proposed
warning list (the user confirmed 2026-11-04, a dash included): the path
breaks concealment or is seen while concealed; any path risk or hazard the preview reports (noise,
overwatch / reaction-fire markers, fire, acid); the destination has no cover; the destination is
flanked by a visible enemy; the move is a dash (spends the turn); the clamped "Out of range, nearest
..." case. With no warning, one press speaks the short preview ("4 tiles, High cover east") and
commits through the same path and guards as today's second press (`CursorMoveTo`,
`BuildMovePreview`, PendingMoveUnitID / PendingRaiseCount). Same behaviour for Backspace in
mouse/keyboard mode; help pages, `input-map.md` and `surfaces/tactical.md` to follow.

Built (merge after 22fd610): one press moves when nothing warns; a warning leads and keeps the confirm.
Heard 2026-11-04 (controller, Campaign 5 Gatecrasher): a covered tile moves on one A ("1 tile. Low cover
east. Moving"), a dash and a no-cover tile speak first and need a second A ("Dash. 6 tiles. Low cover
south. Seen by 1. Press again to move"), no double move. Heard 2026-11-04 after the shared flank test: a flanked cover
tile warns first and waits ("Seen by 1, flanked. 4 tiles. Low cover north. Press again to move"), its
unflanked neighbour commits on one press ("4 tiles. Low cover south. Low cover west. Seen by 1.
Moving"). Heard 2026-11-06 (sweep, concealed squad, pods 16 tiles off): three one-move walks ("walk 8 tiles. south side. In sight of 5. Moving")
and two dashes ("Dash. walk 10 tiles. west side. Seen by 3. Press again to move") behaved as written. Still unheard: a concealed
path that "breaks concealment" (none of those paths did), a path hazard. Overwatch and
reaction-fire markers are native-only and not in the list (NS-026).

### NS-007 Compact relative positions
`fixed-unverified` · `P2` · `X2AccessTileReader.OffsetWords` and its callers

User playtest 2026-11-03. Offsets are too verbose today: "14 tiles, 3 north, 6 west, 8 down" or
"2 north, 1 west, 3 up". Wanted: one distance, then one direction — "7 tiles west, down", "3 tiles
north-west, up", "2 tiles south, down". Proposed design: distance = straight-line horizontal
distance, Round(Sqrt(dx² + dy²)), at least 1 when there is any horizontal offset; direction = 8-way
compass from the north/east components (45-degree sectors, keeping `OffsetWords`' NORTH_DX
calibration); height = a floor count, "2 floors down", "1 floor up" (the user chose this on 2026-11-04 over a
bare "up" / "down"). The one composer is `OffsetWords`, but several callers prepend their own separate tile count (object scanner `FormatMarker`, the Positions entries,
the enemy strip and aim lines in `X2AccessTacticalReader`, `X2AccessTacticalEvents` ~2341, the
"Nearest" refusal, the grenade "lands ..." line); each must say the distance once. The move
preview's "4 tiles" is the walk length, not an offset, and stays. Check native (`src/free_aim.cpp`,
`src/tile_reader.cpp`) for its own offset text. A first agent pass was started and stopped on the
user's request; nothing from it was merged.

Built (same merge): "7 tiles north-west, 2 floors down"; storeys are (|dz| + 1) / 4 in integers, so 1-2
levels read a bare "up" / "down" and 3-5 levels "1 floor" (a two-level step used to read "1 floor up").
Heard 2026-11-04: scanner, enemy and squad rings, the enemy-moved line, "south-east", "north-east", bare
"up" / "down". Heard 2026-11-06 (sweep): "9 tiles north, 2 floors up" and "1 floor up" on ladders, bare "up" on
enemies and markers, "28 tiles west, up" on a moved officer. Still unheard: "floors down", the aim and sighting lines.

### NS-008 Hacking on the pad
`fixed-unverified` · `P1` · `hacking_screen.cpp`, Hack pad layer (`input-map.md`), round 8 batch X

On the pad: D-pad left/right speak a card, A hacks, B cancels, the opening line names A and B; the
tutorial box says "Press A to close." Also unheard: the cancel line, and a hack whose slot 0 is
`bBadThing`.

### NS-009 Firefight speech edge cases
`fixed-unverified` · `P2` · `X2AccessObjectScanner`, `X2AccessTacticalReader`, `X2AccessTacticalEvents` (`surfaces/tactical.md`, last section)

Heard 2026-11-05 and 2026-11-06 (controller, Campaigns 3, 7 and 11): "No actions left" in the Squad ring; action
counts; the target line ending distance and bearing (two troopers differ); "Hit N percent" only on a targetable
enemy ("spotted by the squad" has none); LT+LB "5 enemies in squad view. Ready: Mulder 2 actions; Chepurnov 2
actions; ... Done: Chepurnov; Torres" in squad order; "Your Turn" then the brief then one soldier line, three
turns running; "Rookie Bernhard Schulz: Overwatch." and an enemy "Advent Trooper: Overwatch." Still unheard:
1. Squad ring "overwatch" word on a soldier standing on overwatch; the I brief silent while the shot HUD is up
   and still re-reading the tutorial message.
2. Turn start brief: a stunned soldier, leftover points, turn 1, a loaded save, the tutorial (silent).
3. Arrival line: overwatch-interrupted move (one line), a move that kills the mover (none), panicked
   soldier (silent).

### NS-010 Mission narration first pass
`fixed-unverified` · `P2` · `X2AccessMissionPoll.uc`, `X2AccessTacticalEvents` (`surfaces/tactical.md`, "HUD facts with no event")

Heard 2026-11-05 and 2026-11-06 (controller, in-game loads and a played Gatecrasher, Campaign 11): a concealed
load speaks one line with no operation name ("Squad concealed"); "Squad concealment broken" once at the shot;
ALIEN ACTIVITY once per enemy turn (five turns, "Alien activity"); "Neutralize all enemy targets, completed"
once; enemy overwatch on the Enemies ring ("Overwatch, 2 tiles west"); Ctrl+X reads a failed timer row as
"..., failed". Found: a load with no heading row and no concealment (Supply Raid, haven defence) speaks NO
line; decide whether that is right (nothing drawn to report) or the line should still mark the start.
Still unheard:
1. Orientation after the dropship intro (`OPERATION: <name>. SQUAD CONCEALED`) on a fresh start.
2. Reinforcement countdown: "REINFORCEMENTS INCOMING, in 3 turns." at 3, 2, 1, nothing on landing.
3. Turn banners THE LOST and CHOSEN ACTION. If the Lost say nothing, read `LastTurnBanner` on the CDO.
4. Tutorial: no duplicate orientation, alien banner via the replay branch, objective ticks.

### NS-011 Pod reveal and reinforcement drop edge cases
`fixed-unverified` · `P2` · `X2AccessTacticalEvents.OnScamperBegin`, `OnSpawnReinforcementsComplete`, `BuildRevealLine`, `BuildReinforcementLine`

The plain reveal has been heard (2026-11-06 sweep: two pods in a row, "Enemy sighted: 2 Advent Trooper." then "Enemy sighted: Advent Officer, 2
Advent Trooper.", each before the cinematic ended; the count does not pluralise the noun, NS-116). Still owed: a troop transport drop speaks "Reinforcements by troop
transport: ..." and then NO "Enemy sighted" for the same units (`NarratedSpawnUnits` on the CDO); a
Lost swarm says nothing at spawn and "Enemy sighted: 8 Lost." at the reveal; the tutorial's first
reveal speaks through the replay branch (else check `RevealAIEvent`); a first-of-type reveal adds
"New enemy type". Shape-count: no "Enemy sighted:." with an empty roster.

### NS-012 Path hazards and sightings edge cases
`fixed-unverified` · `P2` · `X2AccessTileReader` (hazard clause), sightings in `X2AccessTacticalEvents` (`surfaces/tactical.md`, last section)

1. Move preview through fire, poison, acid; an immune unit keeps the clause silent. Unverified:
   `IsImmuneToWorldHazard` takes the effect class name; whether the game pins smoke; killzone and
   laser-scope markers are unclaimed (see NS-026).
2. Sightings while concealed were heard 2026-11-05 ("ADVENT Trooper in view, 13 tiles south."). Heard
   2026-11-06 (sweep): "Advent Trooper moved, 23 tiles west." per mover and "3 more enemies moved in view"
   on a big turn. Still owed: a patrol crossing (moved, out of view), no line interleaved with a reveal.
3. Hypothesis: in a tutorial replay `EnemyVisibleAtFrame` may return false for lack of a cached
   visibility record, keeping tutorial sightings silent. Run the tutorial to find out.

### NS-013 Evac and the Skyranger call on the pad
`fixed-unverified` · `P2` · `recipe_tactical.cpp` (Commands stop), `surfaces/tactical.md`

Heard 2026-11-04: the CALL SKYRANGER node, placing the zone, the EVAC ability and the evacuation. Still
unheard: no node on a mission without evac, and mouse mode keeping slot 6 only ("Place evac zone", Enter
raises free aim; keyboard Enter on a blocked tile is still silent, the refusal claim is pad only).

### NS-014 Targets stop and the Commands Chosen gate
`fixed-unverified` · `P2` · `X2AccessTacticalReader.BuildEnemyRecords` / `SelectEnemyHead`, `ChosenActivatedRawCall` in `game_ui_tactical.cpp`

Heard 2026-11-05 with ONE head (Sectopod, controller): A on the Targets stop raises the shot HUD on it
("Fire Weapon, 1 of 11. Sectopod, 1 of 1, HIT 100 percent, ...") and the layer yields. Heard
2026-11-05 with a pod of three (pad and keyboard): Left/Right walk the heads best shot first (46, 26, 25
percent), and keyboard Enter raises the shot HUD on the chosen head. The pad's A aims at the wrong
head (fixed in round 16). Still owed: "not targetable" and "via squadsight" where they apply, and that hit
chance sweeps on a twelve-head strip cost no visible frame (else key the cache on `m_arrTargets` plus
the ability). Commands stop on a Chosen mission: six buttons before the reveal (no "Button 7"), the
seventh with its label and key after it; if an unlabelled seventh survives, log the returned pointer
beside `ReadMouseControls`' count.

### NS-015 Chosen reveal and screens inside a cutscene
`fixed-unverified` · `P2` · `X2AccessPopupReader.DescribeChosenReveal`, per-screen `bShowDuringCinematic` refusal

On a mission with a Chosen: the reveal announces itself; Tab steps class+name+nickname, STRENGTHS and
traits, WEAKNESSES and traits, the rival faction, one button; an unrevealed trait reads as the game's
"unknown" wording; the log shows `cinematic mode on` without a layer-wide `UI gated`; the tactical HUD
does not attach during the cutscene; Escape mid-cinematic opens a readable pause menu. Weaknesses
disabled by a Dark Event (`bIgnoreWeaknesses`) get no words: a parity gap, not a defect.

### NS-017 Tile cursor first passes
`fixed-unverified` · `P3` · `X2AccessTileReader`, `X2AccessCamera_TileFollow.uc` (`surfaces/tactical.md`, tile cursor)

- Camera follow (needs a sighted look or `just dev-shot`): the camera glides with each cursor step
  and the path preview matches; Ctrl+Q twice then `C` turns back the short way; heading unchanged
  after a shot, an enemy turn and a reveal; follows again after a load; WASD and edge scroll still
  pan; soldier switch still centres.
- Roof band: in a MegaBlock room "floor 3 of 3" (not "of 4"); climbing onto the roof "On roof" once;
  off the edge "Outside". Does a ground-floor doorway tile centre fall inside its floor volume?
- Ceiling model: off a roof "Down 4", back "Up 4"; `Ctrl+,` on open ground speaks the floor without
  moving; a crate top says "Up 1. Cannot stand here" and Backspace "Cannot stand there. Nearest ...";
  past the range "Out of range. Nearest ...". Shape-count `Up N`/`Down N`.
- Fog gate: a soldier with NO moves left on a fogged tile another could reach goes quiet (correct;
  confirm deliberately). Map edge: an "opening" on the outermost ring would need a
  `TileDataIsBorderTile*` test (`rooms-recon.md` §2.1), not a radius. `AddFrontier` cost is untimed
  (~6,400 calls on 80×80), and "out of range" on every opening may be a wasted word.
- Detection readout on a hacked tower: the ring before and after the hack.

### NS-018 Targeting across floors
`open` · `P3` · `X2AccessTacticalReader.ResolveAimFloor`, `PushAim`, `EnsureAimPlanted`

World mode lands on the highest surface under the floor level; targeting still steps one tile down
and pushes no floor state. Open question: does any targeting method or the melee pathing pawn care
about `m_iRequestedFloor`, and should free aim step off a roof as world mode does? Throw a grenade
onto a roof from the ground and compare the spoken land tile with `GetTargetLocations`.

### NS-020 Object scanner rings residual checks
`fixed-unverified` · `P3` · `X2AccessObjectScanner` (`surfaces/tactical.md`, object scanner)

- Cover ring `J`: shape-count both high and low cover and a spread of widths; a sandbag line is one
  entry, a car up to four; the selection survives cursor steps; `/` plants a standable tile and
  Backspace accepts it; `J` swallows the vanilla hotkey, `Ctrl+J` reaches it, `Shift+J` walks back
  without cycling. Design: is `COVER_MAX = 16` a ring or a list on a dense map; the "Half cover north.
  Full cover east" sentence join inside a comma line.
- Exits ring `V` (model exercised via `/call`, the key never pressed): `V`/`Shift+V` reach the
  handler, `Ctrl+V` still interacts; `/` plants on the near side of a door; a door that
  `objects.interact` does not list. On door-poor maps the ring was all ladders (`rooms-recon.md`
  §9); do not redesign off one map — try a door-dense plot first.
- Supply crates: `B` before any mark (no detail word; `marked` there means the material test is
  wrong); "marked by ADVENT" never heard; a crate ADVENT takes (a `MissionIcon_Advent` token needs a
  table entry); a dead VIP leaves the ring.
- Destroyed objectives: the live turret word; destroy the Mobile Power Generator
  while turrets stand and check whether a blast-only turret still wears a flag.
- One-key-one-entry guard: on a mission with evac, `B` reaches the zone forward and counts 2, not 3.
- Evac zone in the tile readout: every tile in `GetEvacMinMax` says "Evac zone", including one level
  below; "no clearance" never on ordinary ground (shape-count).

### NS-021 Tactical readouts first passes
`fixed-unverified` · `P3` · `X2AccessTacticalReader.DescribeTargetBlast`, `X2AccessHelper.UnlistedPenaltyWords` / `StunWords`, `X2AccessTileReader.DescribeSight`

- Blast clause: a Reaper's Remote Start reads a wider footprint than a shot on the same car; a unit
  target gains no clause. Suspects: `GetUnitsOnTile` Z versus the box, `GetAOETiles` for an effect
  that draws nothing.
- Unit conditions: a six-soldier squad counts 6 of 6 (no GREMLIN phantom); a stunned soldier reads
  the same words on `,`, `;` and the Targets stop; a disoriented soldier reads the game's word. If
  the ring entry reads as a paragraph, trim the penalty list.
- Target preview on Alt (keyboard): the game's own strip rises under the same press; Alt+F4 still
  quits; with "Show Target Preview" off only Alt answers. Design: drop the "VISIBLE TARGETS:" heading
  on the per-step form; both clauses answer about the cursor tile even out of range.
- Loot: no pickup line for a kill with no drop, for explosive loot destruction, or for a drop a
  nearby soldier collects at once; the tutorial replay never speaks loot from a future frame. The loot receipt screen (walk onto a corpse): the HUD layer detaches, the receipt
  attaches under the corpse's name, OK releases the visualizer (a silent stall means it did not attach).

### NS-022 Tactical narration gaps
`fixed-unverified` · `P3` · `X2AccessTacticalEvents`

Not narrated, in rough value order: the reinforcement flare appearing (`ReinforcementSpawnerCreated`;
the scanner lists it); the "surprised" clause on a reveal (`SurprisedScamperUnitIDs` plus
`X2Action_RevealAIBegin.SurprisedText`, check the CDO holds the word); the Chosen arriving;
will/panic thresholds. Panic, shields and evac events are built but unheard. Each is one
`AddCHEvent`; the cost is judgement about spam. `UnitMoveFinished` is not a base-game event.

Built (round 14, DO): "Reinforcement flare: <offset>." on `ReinforcementSpawnerCreated` (after the
orientation, countdown > 0); "<SurprisedText>: <roster>." on a reveal; the second panic voice removed
(the game's toast speaks). Chosen arrival and will thresholds skipped (covered / not drawn). Journey 14 heard the flare line
("Reinforcement flare: 21 tiles west, 1 floor up."). Still unheard: the surprised clause, and no
second voice on a panic.

### NS-023 Small tactical reports from 2026-11-02
`fixed-unverified` · `P3` · cover loss line, enemy count wording

Round 21, offline. Destroyed cover: the cover of every standing unit is read at the ability's block START
(only for a state carrying XComGameState_EnvironmentDamage) and again at block COMPLETE, after damage and death;
units that lost a cover edge or height, and that the player sees, are named in one line per action
("Cover destroyed near <names>.", X2AccessTacticalEvents.CoverCheckOnce). Replay uses the same builder, with units
within a tile of damage in a frame that lists destroyed actors (world data is not in history). Enemy count: the two
counts were different questions (squad brief: every hostile the squad sees; readout: what this soldier sees, the strip),
so each now says which: "3 enemies in squad view" and "2 enemies in sight of this soldier".
Heard 2026-11-06 (round 22, pad, Campaign 11 Turn 2): the enemy-count wording. Selecting a soldier says "2 enemies in
sight of this soldier"; I and LT+LB say "5 enemies in squad view. Ready: ...". STILL UNHEARD after OUR grenade: the cover line (2026-11-06 sweep: a Frag Grenade killed a trooper on low cover with no
line). FAILURE heard instead, three times, after ENEMY shots at our soldiers: "Advent Officer: Fire Weapon at Rookie
Hugo Torres, Miss." then "Cover destroyed near Advent Trooper." and "Advent Trooper: Fire Weapon at Rookie Bernhard
Schulz, Miss." preceded by the same line: the named unit is a trooper, not the soldier whose cover a miss chewed
(or the cover really was the trooper's and the line is right but misleading); find which.
Round 25 (offline): CAUSE of the enemy-shot lines: the snapshot and the check read each unit's CURRENT tile, and the history runs ahead of the visualization, so an ADVENT Trooper that walked between the two (Launch log: 'Advent Trooper moved' follows each line) stood on new ground with other cover. The snapshot now keeps each unit's tile and a unit that moved is skipped. The grenade silence: the dead trooper is excluded by design, so the snapshot also keeps the cover of the tiles the damage names (DamageTiles) and a tile that lost cover with no unit to name says 'Cover destroyed.'. Unproven offline: that DamageTiles is filled at block start for a grenade; the log lines 'cover snapshot frame', 'cover lost by unit' and 'cover check frame' (tiles that lost cover, moved and skipped) show it.
Round 25 verifier (pad, Gatecrasher, Frag Grenade from 6 tiles on a trooper on Low Cover): "Throw Grenade at Advent Trooper, Hit.", "4 damage.", "killed!" and NO cover line. Launch log: 'cover snapshot frame 344 damage tiles 36', 'cover check frame 344 unit names 0 moved and skipped 0 tiles that lost cover 0' (DamageTiles IS filled at block start; nothing reads as lost at Completed, so world data is probably not rebuilt yet or the cover object survived: read the tile's cover after the throw). Enemy shots and moves (about 10 across 4 turns) produced no stray cover line (fixed). Round 26 verifier (pad, Gatecrasher, Campaign 13 'sweep base 1'; three Frag Grenades on troopers on Low or High Cover, all killed): every throw logged 'cover snapshot frame N damage tiles 1..39 destroyed actors 0' and 'cover check ... tiles that lost cover 0 destroyed actors 0', no 'cover watch armed', no 'cover recheck ... poll', no 'cover line from damage state' (the watch arms only on destroyed actors N>0), and no cover line spoken: silence is correct there. STILL UNHEARD: a throw with destroyed actors above 0 (needs a visibly destructible car, crate or low wall beside a unit; the benches and planters of the Monument plaza were not destroyable). Verify: a grenade on low cover beside an enemy; check the line follows the damage lines, and that a unit whose cover
is untouched is not named. Unconfirmed offline: that world data is already rebuilt by Completed, and that
DestroyedActors is filled in the saved frame (replay).
Round 26 (offline, fixed-unverified): the round 25 log shows the check ran about 6 s after the snapshot (block Completed, after the terrain action's HandleDestructionVisuals) and still read 0 lost tiles, so timing alone is unlikely to be the whole story: either the cover point data is not rebuilt by then, or the grenade destroyed no cover (the log never counted destroyed actors). The SDK gives no event or X2Action that marks the tile cover flags changing (UpdateTileDataCache and ProcessDamageTiles are native). So the check now uses BOTH sources: tile flags first; when they show nothing yet but the damage state lists DestroyedActors and a damage tile had cover at the snapshot, X2AccessCoverWatch re-reads the tiles every 0.25 s for up to 2 s (speaking with names as soon as they show it), and on the last poll falls back to the damage state and says 'Cover destroyed here.'. One line per action, queued after the damage and kill lines. Verify (Gatecrasher, pad): grenade a trooper on low cover. The log tells which case: 'cover snapshot ... destroyed actors N', 'cover check ... covered tiles C destroyed actors N', then if armed 'cover watch armed', 'cover recheck ... poll P ... tiles that lost cover', and 'cover line from damage state' only on the fallback. destroyed actors 0 with no cover line means the cover survived and silence is right. A grenade that destroys a far window beside an uncovered blast zone must stay silent (covered tiles 0), and a window destroyed near covered tiles may false-positive: report it.

### NS-024 Tactical wording defects
`fixed-unverified` · `P3` · tile cursor recenter, no-target readout

The no-target readout doubles a full stop and repeats the same fact in two languages (the localized
string already ends in a period and carries the meaning). Recentering says the unit's name three times.

Traced offline in round 13 (257c7ee): both already fixed by e1c4ffd / a1bad09. Heard 2026-11-04: recenter
names the unit once ("Ally: Roberto Fernández. High cover east. Your tile"). Still unheard: the no-target
readout (one full stop, one language).

### NS-025 Hacking odds before commit
`fixed-unverified` · `P3` · hacking reader, `XComGameState_Ability.GetUISummary_HackingBreakdown`

A spoken form of the mouse-hover-only `UITacticalHUD_HackingTooltip`, so a player can judge a hack
before spending the action. Three voices can land on the hack outcome (the reveal line, the
`UIWorldMessageMgr` flyover poll in the tutorial, `X2AccessTacticalEvents`/`X2AccessReplayNarration`);
check each where it fires.

Round 14 (DO): `GetUISummary_HackingBreakdown` is a stub in the shipped game, so the tooltip draws
nothing for anyone (parity: nothing to read); the hacking screen already speaks the odds before
commit. Built: the ability line no longer says "Hit" on a hack (`RollsToHit`). Hear one hack, then
delete this item.

### NS-026 Path-marker exact-parity read
`open` · `P3` · native, `XComPathingPawn` (`concealment-recon.md` §4-§5)

By-name reflection of `XComPathingPawn`'s five private marker arrays (`TArray<TTile>`, no offsets).
It audits the recon's §4 assumptions (game markers against our recompute on a settled hover) and is
the only route to `LaserScopeMarkers` / `KillZoneMarkers`. Read only where the path has settled
(`CursorMoveTo`, or a `/tile` endpoint, NS-071).

### NS-027 Rooms partition
`open` · `P3` · `X2AccessTileProbe`, `rooms-recon.md` §8.6-§9

The exits half shipped (NS-020). The room partition, the "leads to <room>" clause and the per-room
"% unexplored" wait on it. Facts so far are in `rooms-recon.md`. Owed: §8.6 maps 2 and 3
(interior-heavy, open wilderness; map 2's falsifier for (a) vs (c) is one `BL`/`BO`/`BN` edge;
doorways unmeasured, boundary to try = obstacle tiles ∪ wall edges ∪ door threshold edges); §8.7
as the scoring function (no room straddles an `XComFloorVolume`, every door edge on a boundary);
`ProbeRoomsColumn` first in any run; the both-ends `FaceIsWall` fix needs `just uscript`; §8.5's
`TileStaticFlags` constants have no `static_assert`. Windows and drop-downs cannot be listed by
script. Delete `X2AccessTileProbe` (recon instrumentation in a shipping package) once §8.6/§8.7 are
answered.

### NS-028 More earcons
`open` · `P3` · `mods/X2AccessCompanion/Sounds/`, `Config/XComGameData.ini`

Candidates in value order: a tone under "Seen by N" while walking the cursor; the two-press move
prompt; HUD layer enter/leave; the boundary thud on Map edge / Top floor / Bottom floor; "input is
yours again". Each is a parity question first. A settings toggle per cue is owed once there are more
than two.

### NS-029 Tactical Legacy Pack mission half
`fixed-unverified` · `P3` · eight recipes (`surfaces/tactical.md`, `tle-mission-recon.md`)

Never run. On a ladder mission: the tactical layer is alive (cursor speaks, HUD attaches, the `score`
stop reads score and challenge countdown); the scoring dialog before turn 1 (`grep -P '  '` for
`m_ScoreLabels[]`); the first kill reads the banner label and points then the total, not in a replay;
after the mission the upgrade pick, squad review, medal and end screen attach in turn; a challenge
loss header and the offline-hidden leaderboard button. Left out on purpose: the leaderboards, the
online daily squad select, the timer colours, the never-pushed medal descriptions.

### NS-090 The Lost have no go-there spots
`fixed-unverified` · `P2` · `X2AccessObjectScanner` (`IsRingEnemy`, `AddEnemies`, `BuildGoOptions`)

Built 2026-11-05 (branch go-there-far): each visible Lost is its own Enemies entry like an ADVENT one
(`IsRingEnemy` admits `eTeam_TheLost`), the swarm summary and its vocab are gone, LT+B on a Lost runs
`BuildShootingSpots` (the advisor already counted the Lost). Unheard: no Lost were in view on any
surviving save (the Campaign 8 Mission 4 autosaves are gone from the list). Needs a mission with Lost
in view: hear individual Lost entries with health and cover, no swarm line, then LT+B on one.

### NS-091 Go-there toward any out-of-range target
`fixed-unverified` · `P2` · `X2AccessObjectScanner` (`BuildGoOptions`, `OutOfReach`, `AppendObjectiveSpots`, `AddSquad`)

Heard 2026-11-05 (Supply Raid, controller mode): a far squadmate ("Lucy Quinn, 19 tiles south-east, Out of
range, 1 of 6" then five cover spots) and a far exit (1 of 6 likewise) both walked to a spot. Unheard: an
enemy with no shooting spot gets the refusal, the tile beside it, then spots toward it (every enemy on
the saves tried had a shot); the spots on a far loot, hazard or civilian entry (a fire 8 tiles away was
in range: LT+B planted on its tile, which cannot be stood on). Heard 2026-11-05: an unconscious squadmate
sorts first ("Squad. Lisa Hughes, 2 actions, Unconscious, ..., 1 of 7"); "2 actions" on an unconscious
soldier is fixed in NS-106.

### NS-108 Round 19 batch HA small tactical fixes
`fixed-unverified` · `P3` · `X2AccessTacticalReader.FreeAimStep`, `X2AccessTileReader.DescribeSight`

Heard 2026-11-06 (round 19, controller, Campaign 11 Turn 2): RB/LB with one soldier able to act say "Only
Mulder can act", with four it switches with no extra line, silent in the enemy turn; Exit to Main Menu
accepted goes straight to "Main menu" with no pause row; concealed tile cursor says "In sight of 2" /
"In sight of 1". Still unheard:
- Keyboard free aim: the first arrow after picking the grenade steps one tile and speaks the new tile
  (no separate "Aiming. On your own tile" press).
- Mouse mode: Escape closing the pause menu re-reads the selected soldier.
- Unconcealed units still say "Seen by".
- Level connectors and Exits list the same ladders and ramps on purpose (`surfaces/tactical.md`,
  world.exits); say if the second stop is still not worth its presses. Heard 2026-11-06 (sweep, Campaign 11
  Gatecrasher): the two stops read the SAME nine ladders ("Ladder, 9 tiles north-west, Dash, 1 of 9" on both) and
  no door appeared in Exits, so on this map the second stop is nine redundant presses; the user decides.

### NS-106 Small tactical fixes from the 2026-11-05 reports (batch GB)
`fixed-unverified` · `P3` · `X2AccessTransientReader`, `X2AccessObjectScanner`, `X2AccessTacticalReader`, `X2AccessPositionAdvisor`, `X2AccessMissionPoll`

Heard 2026-11-06 (round 18, Campaign 11 Turn 2 autosave): pad grenade first A "Free aim: Throw Frag
Grenade, 4 of 4, 1 charge. Free aim, no target. A to aim"; dash spot "2 in sight"; two enemy turns, each
ending "Your Turn", "3 enemies in view", then exactly ONE soldier line (no double). Heard 2026-11-06 (sweep): five more turns each ending "Your Turn", the brief, ONE soldier line; "Promotion Earned. Rookie Hugo
Torres. Unlocked Rank: Squaddie" joins as sentences; the target preview on the Plant X4 button reads "Plant X4, 3 of 5,
objective. Objective: Plant X4". Built, still unheard:
- Banner toasts (Supply Crates, Promotion Earned, Skill Event) join title, soldier and body as
  sentences (`PollEventNotices`, `AppendPart`): "Supply Crates. ADVENT forces recovered a supply crate."
  (the run's toasts were "Alien activity" and kill lines only).
- The squad ring drops the action count on a bleeding-out or unconscious soldier ("Lisa Hughes,
  Unconscious, ..."), the cut the soldier readout and the brief already make (`DownWords`); no
  downed soldier appeared (two were killed outright).
- Target preview on an objective target the game gives no name (Destroy Alien Relay) says the mission's
  objective text, as the markers ring does, instead of "Objective: Object"; with no text at all the
  clause is dropped.

### NS-125 Engineering build items on the pad
`fixed-unverified` · `P2` · `recipe_avenger.cpp` (commodity recipe), `menu_navigator.cpp` (claims), `gamepad.cpp`, `input-map.md`

Heard 2026-11-06 (round 28, pad, Save 27, Engineering): RB / LB switch Items / Weapons / Armor with the tab name
then the first row, clamped at both ends (silent), the list really changes, right stick Down / Up reads cost, red
shortfall ("6 Advent Trooper Corpses, not enough"), time, requirements ("Engineers: 2") and the description by
sentence, restarting at the first line after a switch, keyboard Tab still steps stops. Done: closed.

Still unheard: an empty category (all three tabs had items on Save 27): it should speak the tab name and the
empty-list line.

### NS-030 Round 12 Geoscape and strategy fixes
`fixed-unverified` · `P1` · `X2AccessGeoScanner`, Geoscape tray recipe, `X2AccessCovertActionReader`, `X2AccessPopupReader`, `CleanText` (merged 5723f4a, a99332e + 3d9a458)

Heard 2026-11-04 to 2026-11-06 in controller mode: landing ("Avenger arrived" leads, no stray "Geoscape"); pad Y on
the tray reads the pin tooltip ("The Resistance has detected activity of interest here..."; region pins read the
row); the tray leads with the kind ("Scan site, ...", "Mission, ...", "Mission locked! ..."); rumor INVESTIGATE flight;
covert launch; A on another covert row ("selected, Staff and cost slots cleared"); a scan interrupted by picking
another site ("Avenger departing for Western U.S." after the dialog's Accept, 2026-11-06 round 23). Still unheard,
controller mode then mouse mode:
- Covert actions and the rumor flight in mouse mode.
- Chosen knowledge warning: ACCEPT closes it (calls `OnPopupButton`, Enter as fallback). The Chosen Retribution alert
  (not the warning) was heard 2026-11-06: opens on its title with ten text rows and NO button node ("Chosen
  retribution, 1 of 10" ... "Lightbutcher, 10 of 10"); A closed it.
- Alerts: research report and notification alerts read clean on 2026-11-04 (no hex, no icon tokens); a recycled cache index is still unseen.
- A line break inside game text is a phrase boundary, not a bare space.

### NS-095 Focus lands on the first section after a sub-screen returns
`fixed-unverified` · `P2` · `menu_navigator.cpp` (`SpeakStateAfterChange`, `ParkFocus`), `recipe_strategy.cpp` (squad cards), `surfaces/strategy.md`

Covert slots verified (round 19). Squad select heard 2026-11-06 (round 21, pad): a weapon or armor swap
in a card's loadout returns to the card left; a soldier picked into an EMPTY slot returns to that slot's card (round 22).
Remove heard 2026-11-06 (round 25, pad): A on REMOVE on card 2 lands on "Select Soldier, 2 of 5". Mouse mode unheard.

### NS-031 Round 10 strategy residual
`fixed-unverified` · `P2` · `X2AccessCovertActionReader`, `X2AccessSquadReader`, `recipe_strategy.cpp` (`surfaces/strategy.md`, "Round 10")

GOps, Switch Research, Resistance Orders, "Assigned: X", covert rows, costs paid and refunded and clearing are
verified. Still unheard: the covert report's Down from the faction line reaches the results cards (none pending in
Save 27). Y on squad select is Build Items (NS-110), so "Y re-reads the soldier" is no longer a check. Mouse mode:
all of round 10.

### NS-032 Round 8 strategy residual
`fixed-unverified` · `P2` · popup and alert recipes, `recipe_strategy.cpp` (`surfaces/strategy.md`, "Round 8 batch X")

Still unheard: Soldier Compatibility and SITREP intro alerts close on A and Enter;
After Action, promotion cinematic card and photobooth speak a title once, no doubled screen name;
Resistance Faction Located reads its orders and covert actions; buying a promotion ability makes the
row say learned; the GOps blade offers IGNORE and a SITREP does not repeat its name; research rows
read cost and duration; difficulty, narrative and main-menu arrivals speak once, title first. Mouse
mode: all of these but the pad wording.

### NS-033 Geoscape clock, kinds and locks in mouse mode
`fixed-unverified` · `P2` · `X2AccessGeoScanner.DescribeClock`, tray recipe (`surfaces/strategy.md`, the geoscape tray and "The clock")

Pad half heard 2026-11-06 (controller, Save 27): the tray leads with the kind ("Scan site, Eastern U.S. button,
Making contact: 7 Days Remaining", "Mission, Guerrilla ops, button, Guerrilla ops: New Mexico", "Mission, Advent blacksite,
button, Western U.S.", "Mission locked! Alien facility, button, East Asia"); the parked site reads "Scan site, Avenger
here, scanning, Eastern U.S. ..." while it scans; picking another site mid-scan raises the dialog (Down and Up reach
Cancel and Accept) and Accept speaks "Avenger departing for Western U.S."; A on a locked mission opens its blade
("Mission locked! We must make contact..."). Still owed, mouse mode:
1. Space stops ("Scan stopped"); the log's clock baseline reads 60 at rest and 43200 scanning; a refused Space speaks
   NO SCAN AVAILABLE once.
2. Tab to the actions stop: "Scan Site" / "Stop Time", Enter starts and stops, `m_strScanDisabled` where not allowed.
3. The kinds and the interruption dialog by keyboard.

### NS-034 UFO and covert action ring entries
`open` · `P3` · `X2AccessGeoScanner` (audit item 16)

Both pins are bare meshes (`GetUIPinLabel` empty, the covert pin's `UpdateFlyoverText` empty), so a
category needs mod-owned nouns and a parity decision on naming a covert action the globe does not name.

### NS-035 Dark Events board residual
`fixed-unverified` · `P2` · dark events recipe, `X2AccessDarkEventReader` (`surfaces/strategy.md`, dark events board)

Card reading on the pad is verified. Pad X and Y heard 2026-11-06 (round 25, Save 27): X on the pending board revealed the first hidden card ("Stiletto Rounds, Status, Preparing, ..."), a second X said "no hidden events to reveal"; Y flipped to the active board ("Dark Events, These are the Aliens' Dark Events currently in effect.") and back. Not heard: the "cannot reveal, not enough resources" refusal and "no active dark events". Heard 2026-11-05 (controller, Save 27): three cards spoken against
three drawn (screenshot); the hidden card reads "Hidden Event, 20 Intel", never its name; A on that card's
REVEAL (Down from the card) revealed it (`OnRevealClicked`, Stiletto Rounds on screen); A on Show Active
Dark Events flips both ways; B closes the board. Found: after the reveal focus jumped to the High Alert
card and nothing named what was revealed (NS-103, fixed in NS-107). Still owed: Y in keyboard mode reaching `FlipScreenMode`; what a
physical Escape does; in the report chain Continue lands on Resistance Orders; mouse mode. Unverified: `m_strReveal`, `m_strUnlockButton`,
`m_strShowActiveButton` are populated on the instance; `DifferenceInDays` over
`STRATEGYRULES.GameTime` works from the companion.

### NS-037 Strategy chains unexercised branches
`fixed-unverified` · `P3` · popup, report, research and mission blade recipes

Main paths heard; these branches are not. (Heard 2026-11-05 on the pad: after action KIA Memorialize,
"PHOTOBOOTH. B leaves", B, the leave dialog, back to the report; the bond button into
`UISoldierBondScreen` with the soldier node as plain text.)
- Monthly report Chosen page: first knowledge gain (warning stop leads, ACCEPT dismisses, Continue
  after); level-up popups first, columns still read.
- Mission bookends: the CIVILIANS RESCUED label on a Terror or retaliation; photobooth node on a
  win, absent after a wipe; the Chosen summary's three outcomes (plain encounter silent, knowledge
  extraction, kidnap) and the reward branch; no asset path in the ring.
- Rewards recap: GLOBAL EFFECTS context and a failed mission.
- Research report from the Shadow Chamber (`research-report-recon.md` §7); research available with
  a deck of 2+, a shadow-project card, and the tutorial-objective close into `UIRewardsRecap`
  (uncovered, `research-unlocked-recon.md` §5).
- Region actions: install a radio relay (`geoscape-recon.md` §16).
- Resistance orders: the read-only visit (`PolicyReadOnly`, `UICantChangeOrders`), a direct swap of
  two slotted cards, Backspace cancelling a hold, `PolicyCantPick` / `PolicyCantMove`.
- Objectives readout (`Ctrl+X`): the Avenger / dark event branch and the counter-row branch.
- Mission blade: GOps with 2+ missions switching by the selector, the ambush blade (Chosen strip
  silent), Shadow Chamber and sitrep sections in the positive direction.
- Covert result: a risk that fired is the last value on its soldier's node.
- Popups: an image path pushed mid-list (`dropped asset-looking operand`), a confirm label matched
  out of prose, `eAlert_StaffInfo` with BOTH facility rows (a reassigned engineer; heard 2026-11-05 with
  one: "STAFF ASSIGNED", "RESISTANCE RING", name, bonus, sentence, in screen order), the
  covert confirmation and Retribution after the positional-operand fix, the `UpdateFacilityList`
  deferral; grep `not an Update*/Set* push` and `skipped structural batch`.
- Doom meter ("Avatar project, 10 out of 12" heard 2026-11-06): leaving and returning with doom pending gives one ordinary edge; the fortress
  title-as-message fold ("up 1, 6 out of 12"); a facility entry reads region, difficulty and doom
  without a font tag.
- Not reached 2026-11-06 (Save 27 has one GOps, no Shadow Chamber, no sitrep, no faction met, no second Chosen): GOps with
  2+ missions, Resistance Orders, the Chosen summary outcomes. `LT+L3` on the Geoscape tray opened the Chosen database
  after speaking the last tray row ("New Arctic, contact available ... 7 of 7"); the objectives readout (World) was not
  reached. Fixed as NS-113 (the raw L3 leaked under LT); recheck the readout on the Geoscape.

### NS-038 Mission blade punts
`fixed-unverified` · `P3` · `X2AccessMissionReader`, mission blade recipe (`AddIntelOptionsStop`), `game_ui_popup.cpp`

Round 23 (offline): `UIMission_GPIntelOptions` now has an `intel` stop between the briefing and the buttons.
Rows are read natively from the screen's `List` (visible checkbox child; disabled = already bought); A/Enter
runs `SetListIndex` then Enter to the LIST (never the screen: a declined key would reach `UIMission`'s launch),
and the press speaks "<option: cost>, checked/unchecked[, disabled], <available label> N, <total label> M" from
the screen's own labels and `GetAvailableIntel` / `GetTotalIntelCost`. The companion no longer pushes the option
lines or totals (stale after one press). The Launch button stays in the buttons stop.
Verify: a Golden Path mission with intel options (unknown which save has one; a late-campaign Forge/Shadow
Chamber blade), toggle a row with Enter and with the pad A, confirm the total on screen, launch.

Round 23: not reachable in Save 27 (the Advent Blacksite blade, the only Golden Path mission, has no intel stop: "Reward, 125
Supplies", "Warlock ...", "Warning, Controls region, A presses, Launch mission").

Tail, open: the sitrep panel's mouse-only info button has no node (low value: each sitrep is read inline).

### NS-039 Strategy panels still unread
`open` · `P3` · `UIAvengerHUD` (`surfaces/avenger.md`)

Left: the crew status indicators (`UIAvengerHUD_SoldierStatusIndicatorContainer`: a bond icon over a soldier
pawn when two soldiers may bond, a trait icon when `AlertTraits` is set; shown only on top-level facility
screens and the ant farm). Judged offline 2026-11-06 (batch JA) and NOT built: the container holds only
pawn pointers and icon panels, never the unit, so the fact (`XComHQ.Crew`, `HasSoldierBondAvailable`,
`AlertTraits`, `HasBondSoldiersProjectForUnit`) would be a history query, which the read-from-the-screen
rule ranks last, and it needs a new companion function the offline agent cannot compile, a per-soldier
status vocabulary and a room-readout hook. The bond half is already the bonds screen's
"Create bond" cell; the trait half has no other surface. A verifier with the game could build it as a
labelled aid ("Soldiers present: <name>, bond available / has a trait"); an aid may state only what the
icons draw, so it must not list soldiers with no icon.

### NS-111 Confirmation popups land on their buttons
`fixed-unverified` · `P2` · popup recipe (`BuildPopup`), `skyranger arrives` recipe (`recipe_strategy.cpp`), `surfaces/strategy.md`

Lead decision 2026-11-06 (NS-096 note): a popup with text rows and a button stop opens ON its default
button, the first one drawn, with its title and text said once as the buttons' context. Covers every
`BuildPopup` screen (UIAlert's 118 variants including the covert "Confirm covert action", the faction,
bond, Chosen, UFO and sitrep popups) and the Skyranger-arrived prompt. Not landed: the generic
Continue/Dismiss fallback pair, `UIProgressDialogue`, a popup whose text came back empty (the no-text
line stays the landing), the dark events board, the bond confirm screen (a structured screen of soldiers
and benefits, still reading first) and the mission blade (a briefing; Enter on a label already points at
its buttons). `UIDialogueBox` already landed on its buttons with the question as context. Heard 2026-11-06 (round 22, pad, Save 27): covert confirm X opens "Confirm covert action. Templars. Void psions.
Find the Templars. Reward: Faction Hero. Katerina Thanos. Jia Li Pan, Begin action, button, 1 of 2"; LB reads
"Confirm covert action" alone, Down reads the lines one by one ("Templars", "Void psions"), RB returns to the
button, B backs out without starting. One-button alerts (new item, proving ground project): text once, then
"Accept, button". No alert landed on a dangerous button. Note the Research report screen (UIResearchReport, not a
BuildPopup) still opens on its text line ("Plated armor") with Continue one Tab away, and A on the text moved to
Continue before a second A dismissed it. Round 23: the Chosen Retribution alert opens on its title and has no button node (A closes it); the resource cache and rumor alerts landed on their first button
("Ok, button, 1 of 2", "Investigate, button, 1 of 2"; Right reaches the second). Unheard: the Skyranger arrival, mouse mode.

### NS-109 Small strategy fixes from the NS-088 reports
`fixed-unverified` · `P3` · `recipe_avenger.cpp` (room status stop), `recipe_strategy.cpp` (new-staff alerts), `X2AccessFacilityReader`

Heard 2026-11-06 (round 19, controller): after choosing The Lost Autopsy the lab room reads "Current
research, The Lost Autopsy, 2 Days, 2 of 5" (and "No active research" before). Unheard: the new-staff alert
as one line (no crew arrival appeared; a Gatecrasher new game or any recruit hits it). Mouse mode.

### NS-107 Small strategy fixes from the NS-103 reports
`fixed-unverified` · `P3` · `recipe_strategy.cpp` (dark events, weapon upgrades, bonds), `avenger.cpp` (build mode), `recipe_avenger.cpp` (staff picker), `text_input.cpp`, `X2AccessEndGameReader`, `X2AccessAvengerReader`

Heard 2026-11-06 (round 18, Save 27, controller): Reveal on a dark event lands on "Stiletto Rounds,
Status, Preparing, Some Advent soldiers are equipped with rounds..."; build mode entry "Build facilities,
Alien Machinery. row 2, column 2. Clear Alien Machinery..." and B "Build mode closed" then the room row;
weapon upgrade A "Select upgrade, Advanced Stock, button, Missed Shots Do Damage, x1" (slot to picker);
bonds: a soldier switch (LT+RB) speaks "Rookie Mathis Jacobs" and the first row once, ranks once and in
full; a locked room reads "Alien Machinery. row 3, column 1. Locked" with no brackets. Still unheard:
- Pad X on Dark Events: FAILED, see NS-035.
- Memorial: heard 2026-11-06 (rounds 19 and 23, controller): the epitaph action reads "Add epitaph, button, 1 of 3", the box says "Soldier epitaph, edit box",
  bare Enter echoes "New line", Ctrl+Enter saves and the action then reads "Change epitaph, button, 1 of 3". Still unheard: it saving through pad X (the
  virtual pad X is Backspace with no claim; needs the physical pad). RUS line unverified by rule.
- Engineer staff slot (round 23, Resistance Ring, one engineer): A on the filled slot speaks "choose who to assign, Empty, button" and A on that row unstaffs
  (the room re-reads "Open: Engineer required, Decreases Covert Action Duration. button, 1 of 4"; the room node then reads "engineer slots free: 1"); A on the open slot
  speaks "choose who to assign, Mike Martin, Available, button". A one-row list says no "N of M"; still unheard with 2+ engineers.

### NS-113 LT chords leak their button on the Geoscape
`fixed-unverified` · `P2` · `gamepad.cpp` (`BuildHideMasks`, `PublishSets`), `input-map.md` (the LT rule)

Found 2026-11-06 (NS-037 sweep): LT + L3 on the Geoscape opened the Chosen database. Cause: LT + L3 was mapped only
in World, so in Menu (the Geoscape's layer) no chord took L3 and the raw L3 passed, firing
`UIStrategyMap.OnUnrealCommand`'s `FXS_BUTTON_L3`. Fix: LT + L3 is now Ctrl+X in Menu, Hud and World (the
objectives claim is gated on a HUD list on the stack, which the Geoscape's UIAvengerHUD has), and in every layer that
taps LT every button with no chord is hidden while LT is held (`ltSwallow`), the press taken until its release. Only
LT + LB / RB in Targeting and FreeAim pass through. Heard 2026-11-06 (rounds 25 and 26, pad): Geoscape LT + L3 speaks the objectives and opens nothing; LT + B / R3 / Start open nothing and move no tray focus (a bare LT tap still pages it, 7 of 7 to 6 of 7); bare L3 opens the Chosen database; in free aim LT + A re-announces the throw and does not confirm it; LT + LB / RB cycle targets in targeting (1 of 2, 2 of 2, 1 of 2). Still to verify: releasing LT before L3 does not fire L3 (the virtual pad cannot stagger a release; needs the physical pad).

## Avenger and Armory

### NS-040 Round 12 Avenger and Armory fixes
`fixed-unverified` · `P1` · `X2AccessArmoryReader`, `X2AccessPromotionReader`, `X2AccessAvengerReader`, `gamepad.cpp` (merged 5520080, 7b7c1f4 + 1faf299; `surfaces/avenger.md`, `input-map.md`)

Heard 2026-11-04 in controller mode: Build Facilities (log `ant farm active`, every move speaks a
room, A on an excavation slot opens its dialog, B leaves), recruit ("Recruited: <name>", list one
shorter), promotion class rows (Grenadier Squaddie "Launch Grenade, learned", Sharpshooter Squaddie
"Squadsight, learned"), B from the Geoscape back to the Avenger speaks "Bridge. top middle". Open:
1. Soldier switch: heard on the pad and on a real keyboard E / Q (round 13), and RB / LB change one
   section per press on armory, research, options and room screens. Unheard: mouse mode.
2. Heard 2026-11-05 (new Gatecrasher-era campaign): A on an EMPTY slot and the grid's own X both open
   build mode, and A there opens "BUILD FACILITY, CHOOSE FACILITY" with the rows (build mode itself
   enters and leaves silently, NS-103, fixed in NS-107). Unheard: recruit with too few supplies (only the game's dialog
   speaks).
3. Promotion class row for a Psi Operative (first earned ability or the locked placeholder).

### NS-041 Photobooth review is unread
`fixed-unverified` · `P3` · `recipe_avenger.cpp` (photo review)

Heard 2026-11-04 on the pad: "Photo 7 of 7, 1 of 6", the six nodes, A on NEXT wraps ("Photo 1 of 7"),
DELETE raises "DELETE PHOTO?" with YES first and B cancels, B leaves. The recipe's mapping matches the
game's hints (A open, X favorite, Y delete, LB previous, RB next). Still open:
- Heard 2026-11-06 (round 25, pad): LB / RB speak "Photo 6 of 7" / "Photo 7 of 7" and wrap, X says "Favorite", Y raises "Delete Photo? ... Yes", B declines and lands on the photo.
- OPEN, FAVORITE and a confirmed delete (of the last photo especially); keyboard.
### NS-042 Staffing built facilities and the upgrade screen
`fixed-unverified` · `P2` · `X2AccessStaffSlots`, room recipe (`surfaces/avenger.md`, "Inside a room", "Facility upgrades")

Round 23 (Save 27, no Power Relay or GTS built, so those parts are not reachable): the Ring's UPGRADE opens "Upgrade Resistance Ring, Choose upgrade" with one row "Digital Network, button"; no `MISSING DISPLAY INFO` in the ring. Heard 2026-11-05 (Resistance Ring, controller): the engineer slot's picker is an in-place dropdown (A on
the filled slot lists "EMPTY", A unstaffs; A on the empty slot lists "Mike Martin, AVAILABLE", A assigns
and raises STAFF ASSIGNED), the slot re-reads without leaving; UPGRADE opens `UIChooseUpgrade` whose
details read "100 Supplies", "POWER: -2", upkeep and description; no `MISSING DISPLAY INFO` in the log.
Still owed below. Power Relay: Down from "ENGINEERS: N" lands on the first slot, Enter opens the picker ("choose who to
assign"), Enter assigns and the slot re-reads without leaving. GTS: empty slot → rookies → train
dialog → `UIChooseClass`; a filled slot raises the stop-training confirmation. A padlocked slot says
"locked" plus the unlock tooltip and opens `UIChooseUpgrade`, whose rows read "unavailable" where
greyed, COMPLETED only when installed, signed power. A debris room still clears. Grep the ring for
`MISSING DISPLAY INFO` (a staff slot kind the words never covered).


### NS-043 Avenger HUD and ant farm residual
`fixed-unverified` · `P3` · Avenger HUD recipe, `avenger.cpp`, resource strip, `recipe_avenger.cpp` (`surfaces/avenger.md`)

- Avenger HUD (heard 2026-11-05 on the pad: the ENGINEERING shortcut opens the room, the promotion
  to-do opens the promotion, the date node reads "February 28, 2035, 3:00 PM", one event and no expand
  button): the to-do strip refreshes after visiting a room. Heard 2026-11-06: with 2+ events the queue reads "Expand event queue, button, 4 of 4" and A says
"Shrink event queue"; the strip reads "Unstaffed engineers, 10 of 10" and a value "Contacts, 3/3, critical".
- Resource strip (log `9 resource(s)` on the ant farm heard 2026-11-05): per-screen subsets (Power Generator power
  only, `UIChooseResearch` five, no supplies); some value reads `critical` in a run; silent before
  `T0_M4_ReturnToAvenger` and in flight.
- Room shortcut bar: first tutorial visit to Commander's Quarters (Right reaches Research, Enter
  starts the introduction); a staff picker removes the bar; debris rooms keep it absent.
- Commodity card shortfall: a red row adds a line naming only the short items with "not enough"; a
  green row never (`grep -c "not enough"` equals red rows arrowed).
- Ant farm countdown path and its `Delete` re-announce; the Resistance Ring's covert status line with
  an action running and with none.

### NS-044 Armory and soldier screens first passes
`fixed-unverified` · `P3` · armory, weapon upgrades, implants, soldier sheet, customize, pool recipes (`armory-recon.md`, `customize-recon.md`)

Heard 2026-11-05 (controller, Save 27): the upgrade picker opens ("SELECT UPGRADE, Advanced Stock,
button, ...", the slot reads "current slots") and B backs out, but A does not move focus into it or
speak (NS-103, fixed in NS-107); the pattern picker lands on the current pattern ("None, 1 of 23") and B reverts;
recruit rows read "name, country" and the details stop the bio; pad X (Backspace) previews a voice
without closing `UICustomize_Voice`; roster rows read name and nickname with no rank and no trailing
separator; `_PromotionHero` keeps a locked rank's ability names unspoken. Heard 2026-11-06 (round 23): the Voice picker ("Voice, American English 10, button, Preview: X, 10 of 56", "Uk English 1 ... 11 of 56", B returns
to "Voice, button, 7 of 8"); promotion rows for a Grenadier ("Sergeant, button, promotion available, Demolition, available, Suppression, available, 3 of 7"); the colour
grid ("Main Armor Color, colour, button, 1, 2 of 7", then "colour, button, 10, 4 of 7": a number and a column, NO hue, so a blind player cannot tell chips apart); the weapon picker had one upgrade only. Still owed:
- Weapon upgrades: arrowing a picker of 2+ upgrades re-reads stats and description with no `Accessed
  None`. The colour row's `UIColorSelector` has no reader.
- PCS picker: a red row says "cannot equip"; the card ends in the right stat line; Enter on an
  eligible PCS reaches the install dialog; refused and reuse paths keep the game's rules.
- Recruits: after the short-supplies dialog focus lands back on the list.
- Soldier sheet EFFECTS stop: PASSIVES / BONUSES / PENALTIES and one node per effect.
- Voice preview: the trait picker; Enter accepts, Escape reverts (the Voice row does not speak its
  value, so a revert cannot be heard there).
- Customize and pool: the pool from the main menu (rows as checkboxes, Backspace into the editor,
  IMPORT then Escape back to the file list); the colour grid (Enter lands on the highlighted chip,
  arrows by row and column with the pawn previewing, Enter commits, Escape reverts; fallback is the
  chip's `OnReceiveFocus`); a picker attaching as "Options" means the opener walk failed; ALLOW
  checkboxes toggle; TIME ADDED reads unavailable. Grep `0x` and `'  '`; hues must not collapse.
- Promotion screens: `_PromotionHero` (buy with AP, the refusal when short; our layer is the only
  keyboard route) and `_PromotionPsiOp`.

### NS-045 Chosen dossier and bond screens
`fixed-unverified` · `P3` · `X2AccessChosenReader`, `X2AccessBondReader` (`chosen-bond-recon.md` §8)

Heard 2026-11-05 (controller): bonds from the armory, Left/Right cycle soldiers (each switch speaks
twice, NS-103, fixed in NS-107) and A on a no-bond row switches soldier; from after action (`bSquadOnly`) the soldier
node is plain text; the cohesion column reads "LOW (4.7), 23 percent". Heard 2026-11-06 (Save 27): the cohesion column does not collapse ("Very high (8.7), 100 percent", "Very low (2.3), 0 percent"), ranks in the roster. Still owed: dossier, Enter on
the second Chosen's tab re-reads for that Chosen (`CurrentChosenIndex` discriminator; Save 27 knows one Chosen, the other tabs read "Unknown chosen, tab, unavailable"); CREATE BOND +
Enter reaches the confirm (Save 27's Thanos and Pan sit at 100% yet the screen shows "No bondmate" and no Create bond cell, A switches soldier). `UIChosenEncountered` / `UISoldierCaptured` offer one button, no `<XGParam`. Cohesion
column must not collapse. The confirm's Cancel empties Training Center bond slots (vanilla); try
Escape there once.

### NS-046 Black market
`fixed-unverified` · `P3` · `X2AccessBlackMarketReader` (`surfaces/avenger.md`, "Black market")

Entry menu reads the welcome, interests sentence, BUY / SELL with greyed reasons; BUY lands in the
commodity recipe. Trading post: check the heading-to-column pairing first (`just dev-shot` beside
`just dev-speech`: QTY, COST, SELL, TOTAL were read off push order, never the layout); `+` says
"SELL 1, TOTAL §N", `-` to zero "SELL 0"; CONFIRM loses unavailable once something is marked; Enter
sells and stays on a row; Escape closes both screens.

### NS-047 Campaign endings and the memorial
`fixed-unverified` · `P3` · `X2AccessEndGameReader`, memorial recipes, text-entry reader

On a win and a loss: result, difficulty, date, Avatar progress, five stat pages, both columns when
world data exists, Back, Continue, credits. Memorial heard 2026-11-05 (controller): the card (identity,
last day of service, missions, kills, the stats column with "LOST TO, Warlock", the epitaph); Ctrl+Enter
saves the epitaph while bare Enter inserts a line (it speaks an empty line, NS-103, fixed in NS-107); single-line save
naming; add to the character pool ("Added to character pool. This soldier has been added to your character pool.", 2026-11-06). Still owed: the crash report's two
fields.

## Shell and menus

### NS-051 Legacy listeners join with a bare full stop
`fixed-unverified` · `P3` · `UIScreenListener_Difficulty`, `_NarrativeContent`, `_KeyBindings`, `X2AccessGeoScanner`

They build `Label $ ". " $ Value` instead of `X2AccessHelper.AppendPart`, so a label ending in a colon
voices a doubled terminator. Fix each listener when it is retired for a recipe; `X2AccessGeoScanner`
has no recipe queued, so fix it on its own.

Built (257c7ee): all four join with `AppendPart`; Difficulty's English " selected" is the `Selected`
word. Heard 2026-11-04: the geoscape category step and the Change Difficulty screen read clean.
Still unheard: narrative content and key bindings (Options > Interface > Edit keyboard bindings is
`unavailable` in controller mode, so mouse mode only).

### NS-053 Pause menu mod rows
`fixed-unverified` · `P3` · `ActivatePauseMenuItem`

With Remove Missing Mods Redux enabled, Enter on its row (6 of 8, tactical pause) raises its confirm dialog.

### NS-054 Mod Config Menu
`fixed-unverified` · `P3` · `recipe_mods.cpp`, `game_ui_mods.cpp` (`mod-config-menu-recon.md` §5)

The first run stopped at the button (Settings never clears its focus bit; fixed with a topmost probe,
unrun). Checklist is recon §5. Test set: AllSoldiersGainXP, EvacAll_WotC, WOTCIridarAutoReload.

### NS-055 Tactical Legacy Pack shell half
`fixed-unverified` · `P3` · TLE recipes (`surfaces/shell.md`, `tle-skirmish-recon.md`, `tle-challenge-recon.md`)

Hub heard (Enter on a card and `selected` unheard). Never run: Legacy Operations (rows by archive,
details stop absent on "[+] generate", squad stop, CONTINUE/BEGIN/ABANDON/DELETE as drawn), ladder
difficulty (Ironman unavailable with reason, the screen's own title), soldier loadout, Skirmish
(`tle-skirmish-recon.md` §6), Challenge Archives (all 107 rows, five sort headers, cursor kept across
a sort). For all: `grep -P '  '` and distribution audits.

### NS-056 My2K legal documents
`blocked` · `P3` · `game_ui_my2k.cpp`, `recipe_my2k.cpp` (`surfaces/shell.md`)

Blocked on a tester with a fresh 2K account (the prompt shows only until the documents are
accepted). Check: title and message; one "Read: …" row per document; Enter opens the RIGHT document
and reads to the end; OK returns to its row; accept all and decline all; the declined-documents
dialog from Challenge Mode; the account-link form. The date-of-birth dropdowns are not read.

## Input and pad

### NS-057 Mouse-mode run past the shell
`open` · `P2` · whole mod (`input-map.md`, `dev-harness.md`)

Heard in mouse mode 2026-11-05 (keyboard via the harness, Gatecrasher and the "verify a" Avenger):
- Enter on a load row stays quiet about the main menu during the load.
- No pad layer past the shell ("layer none"), and `KeyboardGate` logged no `controller mode` after
  the switch.
- Tab enters the HUD once ("HUD", "ABILITIES, FIRE WEAPON, key 1, 1 of 5"). The Commands stop reads
  "END TURN, button, key End, 1 of 6".
- Enter on a Targets head raises the right shot. E/Q cycle targets in the shot HUD, and Delete re-reads.
- Enter fires and the shot narration follows. A number key picks the grenade ("Arrows to aim"), the
  scanner and `/` work in free aim, one Escape speaks "Map", and End ends the turn. Enemy-turn
  narration plays.
- E/Q switch soldiers in world mode, and `'` with Backspace moves.
- Avenger arrows, Tab to the Avenger HUD, Escape back to "Rooms", Enter on a room, and the key-1
  Bridge shortcut to the Geoscape.

Still owed:
- A mouse-click load (the quiet window on UILoadGame.ReadSaveGameComplete).
- Grenade Enter (the throw).
- `Shift+B/./,/J/V` walk back without cycling. Ctrl+Tab does nothing.
- E/Q on the Armory, Customize and Bonds re-read the name. Check what Q does in Squad Select.
- Controls shows E/Q and Ctrl+Q/E.
- The keyboard's first aim arrow says "On your own tile" instead of stepping (fixed, see NS-108).

Switch the profile per the agreement and switch it back afterwards. At the main menu the pad's Menu
layer still works in mouse mode, so the switch back needs no keyboard.

### NS-121 Right stick reads the research details
`fixed-unverified` · `P2` · `recipe_avenger.cpp` (commodity recipe, `BuildCommodityCard`), `menu_navigator.cpp` (claims), `input-map.md`

User request 2026-11-06 (from NS-097 / audit 5.1): on the Labs research list (`UIChooseResearch`), the
left stick / D-pad stays on the list while the RIGHT stick steps through the selected project's
details card line by line, instead of RB moving focus into the details stop. Research only, as a
trial; other commodity lists follow only if the user likes it. The game does nothing with the right
stick there, so nothing of the game's is displaced (a mod extra, not parity).

Built 2026-11-06 (offline, unheard): on the Labs research list and the Shadow Chamber's, with the pad
in controller mode, right stick Down / Up (the Menu layer's synthetic Ctrl+PageDown / Ctrl+PageUp) step
the selected project's card without moving focus. UIResearchArchives is deliberately excluded (its
card is a bare write-up). Right / Left, the triggers and RB are untouched; no other commodity screen
is touched. Lines, read live, title skipped: cost, the red shortfall, time, requirements, then the
description one sentence per step. The cursor restarts when the list selection changes and on detach.
The ends are silent and do not wrap (the list's own edge). The pad help (LT + Back) names it.

Heard 2026-11-06 (pad, Labs, Save 27): the time line, description a sentence per step, cost line for
autopsies, Up / Down ends silent without wrap, list move restarts at the first line, focus never
moves, hold repeats without pile-up, LT + Back page, RB / LB / B, Build Items right stick silent.
The user tried it the same day and likes it; extending it to other lists is the user's call (NS-097).
The stop layout it leaves behind is NS-124.

Still unheard (nothing on Save 27's list had them):
- A project short of its cost: the red shortfall line ("... short") between cost and time.
- A project with requirements: the requirements line after the time.
- Optional: the Shadow Chamber list, and the Proving Ground right stick staying silent.
(Round 28: the Labs list was re-walked, 10 projects, none short and none with requirements; the same lines were heard on Build Items, NS-125.)

### NS-138 Enemy extraction point is never located
`fixed-unverified` · `P1` · `X2AccessEnemyEvac.uc`, turn-start brief, scanner markers ring

User 2026-11-07 (live mission, "Kill the Advent Field Commander"): the turn-start brief and objectives said
"Enemy Transport Inbound. Turns until arrival N" each turn, and the user heard a flare, but nothing said where
the transport lands or where the general was heading; at 13:12:47 "Advent General evacuated." The game marks
the pickup point with a flare (and presumably a map marker). Find what is drawn (marker, objective pin, flare
actor), then say it: an objectives / scanner entry with bearing and distance, the flare's appearance as a
line ("Enemy extraction flare, N tiles <bearing>"), and go-there toward it.

Built; compiles clean 2026-11-07, unheard (no saved mission has the trigger). What the
game draws (SrcOrig): the pickup is an `XComGameState_EvacZone` whose `Team` is `eTeam_Alien`. Kismet places it
with `SeqAct_SpawnEvacZone` (Alien input link, :`ModifyKismetGameState`), the general leaves through the `Evac`
ability whose `X2Condition_UnitInEvacZone` asks `GetEvacZone` for the UNIT's own team
(`X2Ability_DefaultAbilitySet.AddEvacAbility`), and `X2Actor_EvacZone` builds the same `BP_Evac_Zone` blueprint
for any team (the flare and a 3 by 3 ground footprint) with no look-at camera. The countdown the brief already
read is the mission timer (`SeqAct_DisplayUISpecialMissionTimer`), which carries no location. The map's Kismet
package could not be decompiled, so "Kismet places an Alien-team zone on Neutralize Field Commander" is inferred
from those classes plus the package's own "Get evac ref location" note, not read off the sequence. Every
existing reader asks `GetEvacZone(eTeam_XCom)`, so an enemy zone was never mistaken for ours. Words
(`X2AccessEnemyEvac.uc`, vocab `EnemyExtraction`):
- appearance (mission poll, once per placement, the frame the player has been shown): "Enemy extraction point, 12
  tiles north-west" from the selected soldier, else the first live soldier;
- the squad brief (turn start and the I key), right after the counters: "Enemy Transport Inbound. Turns until
  arrival 2. Enemy extraction point, 12 tiles north-west." (a separate sentence);
- scanner markers ring (beside our own evac zone): "Enemy extraction point, <distance and bearing>", nearest
  tile of the footprint, go-there as for any destination;
- the tile cursor names a tile inside the footprint "Enemy extraction point".
The entry ends when the zone's actor is destroyed. Not fog gated (the game's placement shows no fog check and the
user asked for it); the general walking toward it is covered by the sighting lines.
To hear: a Neutralize Field Commander (also any mission whose Kismet places an Alien-team evac zone): the appearance
line when the transport timer starts, the sentence in every turn brief, `B` markers ring, go-there toward it, the
cursor on the footprint. If nothing is ever said, the zone is not an Alien-team `XComGameState_EvacZone` and
the log needs the zone class dumped.

### NS-139 The mind controller is not identified when targeting
`fixed-unverified` · `P1` · `X2AccessHelper.SourceLinkWords` / `HeldLinkWords`, Targets stop, scanner Enemies and Squad rings

User 2026-11-07 13:44:54 (live mission): a Sectoid's Mindspin mind controlled a soldier, and with several enemies in the
target list nothing said which one held the control. What the game draws: Mind Control (and the Grenadier's
Suppression) call both SetDisplayInfo and SetSourceDisplayInfo, so the HOLDER carries a Bonus effect ("Mind
Controller") on its unit flag buff icon, the enemy strip's bonus marker and the buffs tooltip, and the HELD unit the
penalty ("Mind Controlled"). The game draws no tether and names the partner nowhere. Built: the holder's Targets-stop
line and Enemies/Squad ring entry say "<source word>: <held unit's name>"; a held unit's lines say the penalty word.
Viper Bind, Zombie sire links, Chosen and Codex holds draw no source half, so they are not covered.

Hear: Sectoid mind controls a soldier, then Tab through the Fire Weapon targets with another soldier: the Sectoid reads
"... Mind Controller: James Thompson ..." and James reads "... Mind Controlled ..." after health. Same two on the scanner
enemy ring. Soldier with Suppression: the suppressed enemy reads the penalty word and the suppressor's squad entry
"Suppression: <enemy>". Compiles clean 2026-11-07, unheard (no saved mission has the trigger). User decision
2026-11-08: keep the held soldier's name in the line ("Mind Controller: James Thompson").

### NS-145 Evac go-there lands outside the zone, and no evac spot finder
`fixed-unverified` · `P1` · `X2AccessHelper.EvacStandTile`, `X2AccessObjectScanner.AddEvac` / `BuildGoOptions`, `X2AccessTacticalReader.FreeAimEvacSpot`, `free_aim.cpp`, `gamepad.cpp`

User 2026-11-08 (live, zone at 71,18,1): White and the Spark took the scanner's go-there to the evac zone and
heard "Not inside EVAC zone". The nearest zone tile was taken, so the generic nearest-standable search moved
one column outside (69,19,1; the tile line had no "Evac zone"). Built: the evac entry and its go-there pick a
free tile that passes `IsUnitInEvacZone`'s own tests, or say "No free tile inside the evac zone". User-approved
aid the same day: `]` / `Shift+]` (pad LT + X / LT + B) while Call Skyranger is aimed jumps to the nearest
tile the game accepts the zone on, then the next spot out or back ("Evac spot N of M" plus the step line).

Hear: with one soldier already in the zone, another's `B` evac entry and LT + X walk end inside (tile line says
"Evac zone", the Evac ability is available); a zone partly under a roof sends nobody onto a roofed tile; a
full zone says the refusal. Call Skyranger from inside a building: `]` lands on a "Valid" tile outdoors,
again steps to a different spot, Shift goes back, and A places it; on a grenade `]` says it is for the Skyranger
only; the log's `evac spots N` line and no visible hitch on the press.

### NS-146 Go-there toward a far enemy offers no dash and barely closes in
`fixed-unverified` · `P1` · `X2AccessPositionAdvisor.BuildCore` / `PriceCheap`, `X2AccessObjectScanner.GoThere`

User 2026-11-09 (Sabotage Alien Facility, Klein with 2 actions, Andromedon 38 tiles west, no shot this turn):
LT+B said only "No spot with a shot on Andromedon this turn"; LT+X offered "High Cover, out of sight of visible
enemies, 4 tiles south". One top-five cut over both move sets, with a dash ranked 25 under, filled all five with
one-move spots, and the dash set's refusal blocked the one-move fallback. Built: in target and objective mode
each set gets its own five and a dash costs nothing in their rank; an empty dash set behind the refusal falls
back to the one-move set. Checked live (Turn 18 autosave, Klein, a ladder 15 tiles west): LT+B gave "High
Cover, out of sight of visible enemies, Dash, 13 tiles west" among four dash spots.

Hear: the far-enemy case itself, LT+B walks well toward the enemy in cover.

### NS-147 Dash spots toward an enemy are dropped when they leave no shot
`fixed-unverified` · `P1` · `X2AccessPositionAdvisor.BuildCore` / `PriceFull` / `CanShootAfterMove`, `X2AccessObjectScanner.BuildGoOptions`

User 2026-11-09 (Captain Lucy Quinn, Run and Gun used, 3 actions): LT+B offered only open one-move shots; the
list dropped every spot with no action left to fire. User decision the same day: keep such spots (a hurt
soldier may rather dash to cover and shoot next turn) and say there is no shot. Built: target mode keeps every
tile with the line on the enemy; one with no action left to fire reads "No action left to shoot after moving,
<cover>, ..., N in sight" and gets no shot credit in the rank. A move spends one point and a dash two, 'move'
points first, so Run and Gun dash spots keep "Shot on <enemy>". The one-action branch (NS-140) is gone: those
moves come with the same words.

Checked live 2026-11-09 against a dropped test trooper (Quinn, 2 actions): LT+B gave five "No action left to
shoot after moving, High Cover, ..., 1 in sight, Dash" spots and LT+X the one-move "Shot on Advent Trooper"
spots; after Run and Gun the dash spots read "Shot on Advent Trooper, ..., Dash". Hear in real play: a soldier
with one action, and Fire Weapon still available after a Run and Gun dash.

### NS-148 X on a far enemy or evac zone offers no short move
`fixed-unverified` · `P1` · `X2AccessObjectScanner.BuildGoOptions` / `AppendTowardIfShort` / `AppendObjectiveSpots`

User 2026-11-09 (Protect Device, Archon 26 tiles away): LT+X said "No one-move spot for Archon". The shooting
spots were all dash spots, and the ground toward the enemy was only added when no tile had a shot and the tile
beside the enemy was out of reach. Built: when the shooting spots leave either move set empty, the spots toward
the enemy are appended; with no shooting spot at all they are appended always. Spots within 2 tiles of an
option already listed are skipped. Same gap on the evac zone and the Avenger ramp (user 2026-11-10, zone 60
tiles west): their go-there held only the zone tile, so LT+B repeated "Evac zone, 60 tiles west, Out of range"
and LT+X had nothing; they now get the ground toward the zone by the same rule (`AppendTowardIfShort`).

Checked live 2026-11-10 (stronghold save, Romero 37 tiles from an Elite Lancer and 36 from the platform): LT+X
and LT+B each gave cover spots toward them. Hear: an enemy beyond one move with a dash shot: LT+X gives a short move toward it, LT+B the dash shots first;
an enemy behind a wall in reach: the refusal and then moves toward it on both keys; a far evac zone: LT+X a short
move toward it, LT+B the zone entry then dash spots toward it.

### NS-149 A won hack is announced as missed
`fixed-unverified` · `P1` · `X2AccessHackingReader.DescribeResult` / `HackRoll`

User 2026-11-09 (Protect Device, Romero hacks a Security Tower, slot 0 "Jammed", Distraction 82 percent): the
reveal said "Nothing unlocked. Missed: Distraction. On Fail: Feedback Effect. Feedback: Jammed", yet Karlsen's
spent actions came back. A bad-thing slot 0 does not light on a win, so `m_rewardsTaken` ran one short. Built:
the result comes from the game's own roll in the history (`StatContestResult < GetHackChance(selected)`), the
lights only as the tutorial fallback, and the line leads with the game's banner title (success or failed).

Hear: a Security Tower or robot hack won reads the success title and "Unlocked: <card>"; a miss reads the failed
title, "Missed: <card>" and the feedback; the tutorial door still reads right.

### NS-152 Go-there toward a far marker circles instead of closing in
`fixed-unverified` · `P1` · `X2AccessPositionAdvisor.BuildRoute` / `DistanceToGo` / `PriceCheap`

User 2026-11-10 (Chosen Stronghold): LT+B on the Ascension Gate turn after turn looked like circling. The log
confirms it: every dash went 7 to 10 tiles north or south into high cover, and the gate stayed 27 to 34 tiles
away for ten minutes. Progress was the max-axis distance, so a move across the long axis gained nothing. Now
measured along the game's own route (`X2PathSolver.BuildPath`). Probed live the same day: every soldier's
dash spots pointed one way along the route and the squad reached contact; the user then got to the platform.
Second report, at the platform: two soldiers on, the rest shuffled 1 to 4 tiles. Two causes: the out-of-range
marker was option 1 of the dash set, and A on it took the game's clamped step ("Nearest 3 tiles south", then
"2 tiles north"); and an objective's route aimed at the object's own tile (the gate), where the game finds no
path. Now the unreachable destination is the LAST dash option (`MoveUnreachableLast`) and the spots aim at the
go-there destination tile. Third pass, probed live on the turn 17 autosave with a route log: the platform's
way up is on its far side, so the routes loop, and tiles beside the route's END (a straight hop through the
wall) claimed progress. Now a tile claims progress only from route tiles within 3 of it and no further along
than its own walking cost, and objective mode drops moves that lose ground. Heard in the probe: Thompson
"No dash spot, in one move. High Cover, 6 tiles north" (his route), Traksa dashes north along hers, the
platform last.

Hear: the squad reaches the platform in play; "N of 7 on the platform" counts a soldier the game counts
(the user thought two were on while the ring read 0 of 7; the Templar Ghost is in the 7).

Hear: on the stronghold, repeated LT+B on the gate brings the readout down every turn; a gate behind a wall is
approached around it; the log shows no "found no route" line while the platform is reachable.

### NS-151 A ranked recruit reads no choice at every rank but the newest
`fixed-unverified` · `P1` · `X2AccessPromotionReader.CellState` / `FirstPickRank`, `recipe_strategy.cpp` (`PromotionStateWord`)

User 2026-11-10: a reward Colonel Specialist read "no choice left at this rank" at every rank except Colonel, though
the choices are there. The game offers the free pick at the lowest unassigned rank and disables the ranks above it
until it is taken; the reader offered it only at the newest. Now mirrors `PopulateData`; the waiting ranks read
"choose at an earlier rank first". Not compiled yet.

Hear: on a soldier who arrived ranked, Corporal reads available with the promote banner, the ranks above read
"choose at an earlier rank first", and after each pick the next rank up becomes available.

### NS-150 The Ascension Gate platform is not located
`fixed-unverified` · `P1` · `X2AccessBoardingZone.uc`, `X2AccessObjectScanner.AddBoardingZone`, `X2AccessTileReader.DescribeTile`

User 2026-11-10 (Chosen Stronghold): the squad must stand on the Ascension Gate platform when the gate is
activated, units off it return to the Avenger, and which tiles were the platform was not clear. Built, on the
Avenger ramp's code (renamed `X2AccessBoardingZone`): the volume tagged `AscensionVolume` is a markers entry
"Ascension Gate platform, N of M on the platform" (names who is off once anyone is on), a go-there to a free
platform tile, and a word in the tile line. Checked live on the 12:39 AM stronghold save with a cheat teleport:
the word lands on the raised tiles beside the gate and nowhere around them, the count went 0 to 1 of 6.

Hear: in real play, everyone on reads "6 of 6" and Activate Ascension Gate takes the whole squad; one soldier
off is named and stays behind.

### NS-133 Last known enemy positions in the scanner
`fixed-unverified` · `P2` · `X2AccessLastSeen.uc`, `X2AccessObjectScanner.uc`, go-there (`surfaces/tactical.md`)

User-approved parity exception (2026-11-07): an enemy that left squad sight stays in the Enemies ring as
"<name>, last seen", the tile captured while it was visible, nothing live read. Heard 2026-11-07 (Campaign 13):
the entry after the live ones, go-there and walking there, seen-again replaces it, not counted in "N enemies
in squad view", and the fog-leak fix (the cursor line and Delete no longer name an unseen unit on a seen tile;
visible enemies and allies still named). Still unheard:
- Expiry by kill or evac of an enemy that has a last-seen entry.
- Expiry when the stored tile goes out of sight and is later seen empty.
- `/` on a selected live enemy that drops out of sight re-reads it as last seen.
Caveat: snapshots are taken only while the visualizer is idle, so an enemy that walks off during its own turn
is stored where it stood before that move.

### NS-124 Build Items resources stop unreachable by pad
`open` · `P3` · `recipe_avenger.cpp` (commodity recipe stops)

The research list half (pad RB / LB skip the details stop) was heard 2026-11-07 and removed. Remaining: on Build
Items (NS-125) RB / LB switch the category tabs, so the pad cannot reach the Resources stop (the keyboard does with
Tab). Needs a button the screen leaves free; ask the user when it comes up.

### NS-097 Controller-native menu input
`open` · `P2` · `gamepad.cpp` (Menu / Hud layers), every menu recipe (`src/recipes/`), `input-map.md` (the controller)

User request 2026-11-05: make the pad drive menus more like the game's own controller scheme. The
audit is done (`controller-menu-audit.md`, 98 classes: lost, conflicting and hidden pad meanings per
screen, with fix shapes in its section 4).

User decision 2026-11-06: NO general rule. The Menu layer keeps translating the pad into keys (A
Enter, Y Space, X Backspace, RB / LB Tab / Shift+Tab, triggers and right stick PageUp / PageDown) as
the default everywhere; each screen is changed case by case, only when the user asks for that screen,
from the audit's per-screen table. Built so far on that basis: squad select X / Y / LT / RT (NS-110),
covert actions (NS-096), Dark Events (NS-035), photo review (NS-041), save / load delete.

Parked by the user: the Settings screen's pad scheme (RB / LB tabs, X = Save and Exit, audit 5.2),
the user wants to try it first. Taken up as its own item: the right stick reading the research list's
details (NS-121); other lists only after the user has tried it there.

Help pages, `input-map.md` and the per-screen hints follow every change (`input-map.md`, "Help
pages: a claim is not finished until ? says it").

### NS-058 Context help on question mark
`fixed-unverified` · `P2` · `help_pages.cpp` (`input-map.md`, context help)

Pad help is verified. Heard 2026-11-06 (sweep, controller mode, keyboard `?`): the tactical world, HUD layer, targeting ("Targeting. L B and R B
change target. A fires and B cancels...") and free aim ("Free aim. The left stick aims ...") pages, each in pad words. Heard 2026-11-06 (controller mode, keyboard `?`): the Avenger page in pad words (a second `?` repeats the one page), the Geoscape
"Globe." page (pad words, tail "Press left trigger plus Back again for more."), the menu page. Keyboard: walk every context (text entry, hacking, tutorial, Geoscape, Avenger grid, menus, an unread screen saying "No navigation help
available.") and press `?`; paging within 8 s and the "Press question mark for more." tail on the
first page only; every key a page names works (unproven: E/Q and F1-F8 while targeting, Ctrl+X on the
HUD layer and tutorial, E/Q dead in the tutorial, Escape/Enter in free aim, the Geoscape's R, Tab,
Home, the Avenger's Escape, the multiline page). Shape-count for double spaces. Delete the three legacy `NavHelpData` writes when those screens migrate.

### NS-060 Physical pad on the DirectInput path
`needs-pad` · `P2` · `gamepad.cpp` (`input-map.md`, the controller)

The "hide a mapped press" guarantee rests on the engine reading `XInputGetState`; in some launches it
reads a DirectInput device instead, and the filter sees only XInput. If it leaks, World-layer A
double-fires (the mod's move AND the game's right-mouse path) and the D-pad yaws the camera or changes
the floor. Measure with a real press in the shell and the World layer and a Frida hook on the device's
`GetDeviceState`; if it leaks, that vtable slot is the place to filter.

Heard 2026-11-05 on an XInput launch (engine filter calls rising, virtual 0): every physical D-pad press
in the main menu moved one row, and in the World layer A gave one preview-and-move, with no camera yaw
(screenshots before and after). A DirectInput launch has not been seen on this rig, so the leak itself is
still unmeasured.

### NS-094 Audio tone glossary
`fixed-unverified` · `P2` · `help_pages.cpp`, `X2AccessSoundGlossary`, `X2AccessWallTones.Preview`, `X2AccessVocab`

Built: the help's last page in the tactical world, HUD layer and tutorial is "Sound glossary". Pressing the
help key again steps 13 entries, each naming and describing its tone; Enter (pad A) plays the entry just named.
Heard 2026-11-06 (round 18 and the tactical sweep, pad, Campaign 11): LT+Back reaches "Sound glossary", steps
all 13 in order ending "Flanked. A harsh two-note buzz that falls in pitch ...", A is silent on each (the
"Unavailable" word never spoke), and `/call` of `PlayEntry` 0 to 12 left `NativeResult` "1" for every entry
including 12, so every cue resolves. NOT provable from the harness: that a tone sounds (no log line, NS-117);
the user's ears are the evidence. Still unheard: keyboard `?` reaching the glossary, wall tones holding about
1.2 s then fading, the page absent from menu, Geoscape and Avenger help, the glossary ending after 8 s idle.
Rule: every new earcon adds its entry.

### NS-062 Camera bindings and the GOG tutorial
`open` · `P3` · `mods/X2AccessCompanion/Config/XComInput.ini` (`input-map.md`, "Tutorial-completion crash")

The Steam tutorial completion passed. Still owed: tactical `Bindings` on the CDO and the live input
object (Ctrl+Q/E primary, soldier commands ignore Ctrl), on a fresh profile and one that saved old
bindings; Ctrl+Q/E rotate without cycling a soldier in either release order; Controls shows the
chords and survives Save and restart; finish the GOG tutorial into strategy and audit `Launch.log`.

## Narration and localization

### NS-063 Vocab resolution checks
`fixed-unverified` · `P2` · `localization.md`

Round 23 checked offline against the logs on disk (`X2Access.log` and `.1/.2/.3.log`, four
sessions 2026-11-06 01:01 to 02:35) and the code. Every `Vocab: game label ... not yet available`
gets a later `resolved`, and emergency speech is only "Screen", "Section" or "button"; the
missing-companion warning resolves through `Object.Localize` even when the script package fails.
A Russian hearing pass is not wanted (user 2026-11-05).

- (a) The four logs hold 0 `not yet available` lines and 9 `resolved` lines (UIControllerMap.m_sGeoscape
  x3, XLocalizedData.TacticalTextAbilitiesHeader x2, UIUtilities_Text.m_strGenericContinue x2,
  m_strGenericBack, UIStrategyMap.m_strScanSite, UIBuildFacilities.BuildFacilitiesTitle). Nothing
  unresolved, but only 9 of the 43 distinct class/key pairs were reached. All 43 (plus the five
  UIPhotoboothReview keys) exist in the installed `XComGame.int` under their class section, so none
  is a wrong class or key; the CDO is `Default__<Class>` read by `ReadGameDefaultString`.
- (b) No TTS line is a bare "Screen", "Section" or "button". Code: two emergency words were not those
  three. Fixed `StopDarkEventsFallback` (was `StopEvents`, "Events") to `SectionUnnamed`. Still
  open as a judgement call: `RefusalText` in `geo_scanner.cpp` falls back to `GeoScanUnavailable`
  ("No scan available here"), a sentence, because "Section" is not a refusal; change it only if
  the rule is meant to be that strict.
- (c) Confirmed by reading: `menu_navigator.cpp` (first main-menu attach) calls
  `GameUI::LocalizeString("X2AccessVocab", "CompanionNotLoaded", "X2AccessCompanion")`, which calls
  the static native `Object.Localize` (core class, found by `FindClassRaw("Object")`); nothing in
  the path needs a companion class. `CompanionNotLoaded` is in the INT and RUS files. The failure
  path was never live (all four sessions loaded the package: "Vocab: loaded 388/389 native words").

A live run must still show: a session with a screen reaching each label that logs `not yet
available` followed by `resolved` (TLE, mission and Avenger screens are the on-demand ones), and a
session with the companion removed from ActiveMods speaking the localized warning once at the main
menu. Delete this item when both are seen.

## Tooling, process and distribution

### NS-077 Worktree deploy inputs
`open` · `process` · `tools/worktree-setup.ps1`

Round 13 batch DD deployed from a worktree and had to copy the main tree's `.env`,
`deps/X2ModBuildCommon`, `deps/X2WOTCCommunityHighlander` and the shader cache by hand
(`dev-harness.md`). The setup script should offer a `-Deploy` switch that does the same.

### NS-066 Tactical regress scenario
`blocked` · `process` · `tools/regress.ps1`

From the 2026-11-03 retrospective. Load a fixed save into a mission, step the Positions ring, press
move once, and check the preview names the spoken spot (the flow that shipped broken on 2026-11-03).
Blocked on a dedicated test save (NS-067).

### NS-067 Curated save library
`open` · `process` · project-owned saves, never the user's

From the 2026-11-03 retrospective. A curated save library for targeted verification, owned by the
project and never the user's own saves: a mission start (concealed), mid-combat with enemies in view,
a month-end report, a covert action available with eligible soldiers, Resistance Orders open, a
progress dialog, Build Facilities with an empty slot, a promotion pending. Lets a verifier reach each
screen in minutes instead of playing the campaign to it.

Saved so far: "sweep base 1" (2026-11-06, round 25): Campaign 13 Gatecrasher (Rookie, tutorial off, subtitles on), Turn 1, squad concealed at the drop. Four rookies; Braun carries the Frag Grenade. The nearest pod is about 25 tiles north-west; concealment breaks on the first move.

### NS-069 Dev server resets connections
`open` · `process` · `dev_server.cpp` (`dev-harness.md`, `/exec`)

Connections are intermittently reset mid-serve while the request still executes (the operating rule
is in `dev-harness.md`). Ruled out: curl/just/pwsh quoting, close-with-unread-data, our `gClient`
handling, connection lifetime. Best theory: something in the game process closes a socket handle it
no longer owns and sometimes hits ours. Round 23 added diagnostics only (dev builds): the log now carries `Dev server: accepted socket N`,
`closed socket N (closesocket rc, WSAGetLastError e)`, and `recv(header|body)` / `send failed on socket N:
result, WSAGetLastError, bytes so far`. In the next live session that sees a reset, look for: WSAENOTSOCK
(10038) on our send with no `closed socket` line before it (someone else closed the handle), a `socket N
was already released before our close` warning, an accept of a handle value the previous request already
closed (reuse), versus WSAECONNRESET (10054) / WSAECONNABORTED (10053) on a handle we still owned (the peer
or the stack). Heard 2026-11-06 (tactical sweep, about 800 requests over 70 minutes): 411 `closed socket` lines in the retained log
window, every one `closesocket 0, error 0`, no `send failed` or `recv` line, no curl failure: the reset did not
reproduce, so the theory stands untested. Still next: Frida-hook `ws2_32!closesocket` logging caller module and handle.

### NS-070 SDK dump under the Highlander beta
`open` · `process` · `just sdk-generate` / `sdk-adopt`, `sdk_layout_checks.cpp` (`build.md`, dependencies)

The machine runs the Highlander beta but the generated SDK is the stable's dump, so the layout asserts
move with it and prove nothing. Launch with the beta, regenerate and adopt, rebuild native; any assert
that fires is a real moved transcription. Separately, `ReadMe.txt`, `tools/release.ps1:389` and the
`.XComMod` description still point players at workshop 1134256495 (the stable); correct only while the
companion uses no beta-only API. Re-check before the next release.

### NS-071 Dev harness tile and tactical endpoints
`open` · `process` · `dev_server.cpp`

`/tile` (the tile reader's state as structured data) and `/tactical` (mode, gate reasons, last
narration lines). `just dev-speech` covers most of the second.

### NS-072 Distribution to the Workshop
`open` · `P3` · `build.md` (Release), companion, `tools/release.ps1`

In order: a version handshake (a version constant on the companion CDO read at init, a spoken
mismatch line — Workshop auto-updates the script half, so skew is certain and fails silently); bundle
the ASI loader (MIT) in the archive and name the host DLL once; then a HIDDEN workshop item, public
after external installs. Workshop carries only the companion; the listing says so in its first line.

### NS-073 Third-party mod support
`open` · `P3` · `FindStackScreenRaw`, `IsInstanceRaw`, `ObjectClassNamedRaw` (`lwotc-recon.md`)

Tolerant matching is merged and proved inert on vanilla; never run against a mod that renames a
screen. Owed before each screen is tolerated: `UISquadSelect` (robojumper's own `SquadList`, else the
recipe takes the arrows and reads an empty squad), `UIAfterAction` (`m_kSlotList2/3/4` in the LW
version), `UIOptionsPCScreen` (tab names from the tab list), `UIPauseMenu` (ordered probe against
`UIShellStrategy`; settle the claim in `game_ui_shell.h`). The companion switches on exact class names
(`X2AccessPopupReader.uc:66`, `X2AccessMissionReader.uc:65`/`:399`/`:420`), so `UIAdventOperations_LW`
falls to the default branch; needs ordered cast chains. `UIArmory_Loadout_MP` and
`UIMPShell_UnitEditor` became claimable and are unrun. The steady-state scan cost on a real subclass
is unmeasured. The LW recipes themselves (12-18, native-only) are `lwotc-recon.md` §3 and §9; settle
§8 (no LW classes in the SDK, so no `static_assert` net) before the first LW offset.

### NS-074 GOG build on a GOG machine
`blocked` · `P3` · `src/game_build.cpp`

Blocked on a GOG tester. The GOG RVAs are derived and cross-checked, never run. Their `X2Access.log`
settles it: `Game build: GOG (timestamp 0x5B9A17C4, image 0x20CA000)` (UNKNOWN BUILD means a third exe
for `tools/derive_offsets.py`); `SDK: GNames validated` (two early failures are normal); a four-figure
patched-vtable count; a cutscene logging `MovieSubtitles: movie player ... validated (GOG build)`.
A surface wrong on GOG and right on Steam may be a class layout difference, not a recipe bug.

### NS-075 Install check on non-Steam copies
`blocked` · `P3` · `tools/dist/X2Access-Check.ps1`

Blocked on a GOG or Epic install. Proven against fixtures only: game discovery through the GOG
registry and Epic manifests, a hand-unzipped Highlander, the one-folder-too-deep report. A real copy
settles whether `Binaries\Win64\XCom2.exe` and the config path are where the script looks. Also unseen:
a real install that owns Alien Hunters and lacks the plugin.
