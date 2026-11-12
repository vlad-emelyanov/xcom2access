# The keyboard budget — what the game binds, what we claim

The measured record of XCOM 2's own key bindings and of every key X2Access takes, with the
reasoning behind each claim. `CLAUDE.md` keeps the RULES (leniency and what it obliges, the three
tactical input modes, the Shift swallow, Tab stays the game's); this file is the census they rest
on, and it is the file to update when a new hotkey is claimed.

⛔ Re-measure across EVERY input section of `DefaultInput.ini` before calling a key free —
`[Engine.PlayerInput]` binds keys the tactical block does not, and most letter bindings are generic
`X_Key_Press` forwarders that look empty and are not.

## The tactical layer: input ownership

Three modes, and the layer must always know which one it is in:

- **World mode** (default) — arrows drive the tile cursor.
- **HUD mode** — the tactical recipe is FOCUSED; arrows navigate it.
- **Targeting mode** (`UITacticalHUD.m_isMenuRaised`) — the GAME owns the arrows, Tab and F1-F8. We
  narrate and read there; we claim nothing that steers. ⚠ **Narrowed to targeting with a TARGET
  LIST.** In free aim the arrows steer nothing: the controller aiming branch is dead code on
  mouse+keyboard, so a bare arrow lands in `CycleAbilitySelection` and abandons the ability the player
  just chose. There the rule inverts and the arrows are ours — the principle was "do not take a key
  the game is using to steer", and here it is not.

The recipe is ATTACHED BUT UNFOCUSED while the cursor keeps the arrows — the navigator's focus
split (`Recipe::ambient` + `MenuNavigator::OwnsInput()`): the tile reader and the legacy-listener
mute gate on OWNS INPUT, the targeting poll on `MenuAttached()` (a non-ambient recipe took the
surface), and every navigator claim on attached-AND-focused. Gating the tile reader on mere
attachment is right for menus and was wrong here.

HUD mode's own keys: bare `Tab` enters the layer — claimed whenever a mission is active and
the layer is not already focused, not merely while attached, so that a press the layer cannot
honour is refused aloud ("HUD unavailable.") rather than dying silently. Tab is free to take
because the companion's `XComInput.ini` moves the game's next-unit command off it (§Soldier
switching below): there is no vanilla binding left under the claim. `Escape` while HUD-focused
exits to world mode ("Map") and is claimed only then — on every menu recipe Escape stays the
game's own close key. While focused the navigator's generic set applies (arrows, Tab/Shift+Tab
between stops, Enter, Space, Home/End). `E` / `Q` are NOT claimed in either mode: a soldier
switch made while the graph is focused is the game's own, and the selection poll narrates it.

**Space (pad Y, which arrives as Space in the Hud layer) is the details key, and two surfaces use
it for an ability's description.** On a HUD-layer ability node it speaks what the ability does, the
text the ability tooltip shows on hover (`X2AccessTacticalReader.DescribeBarAbilityHelp`:
`GetUISummary_Ability` description, expanded; War of the Chosen abilities take the same path). On
the promotion screen it speaks the description of the focused ability cell, or, on a rank row, the
descriptions of the unlocked abilities that row shows, each under its name; a locked rank's
placeholder is never read as a description. No new key: the existing Space claim
(`menu: tooltip`) already covers both, and the help pages (`HelpHud2`, `HelpPadHud2`,
`HelpMenu2`, `HelpPadMenu2`) now say so. An UNAVAILABLE ability's reason is spoken in its focus
readout, not behind Space.

**UE3 matches modifiers LENIENTLY.** A `KeyBind`'s `Control`/`Shift`/`Alt` are modifiers the chord
REQUIRES; modifiers the player merely happens to hold are NOT checked.
`bIgnoreCtrl`/`bIgnoreShift`/`bIgnoreAlt` are the opt-in SUPPRESSORS — `Input.uc`: *"if true, the bind
will not be activated if the corresponding key is held down"* — and the entire game config uses them
exactly twice: on `R`, so `Shift+R` reaches ErrorReport without also reloading, and on `F4`, so Alt+F4
does not also fire the game action. (Those exist to SUPPRESS a bare bind, which is only necessary
because matching is lenient.) So a bare binding fires under ANY modifier. **Every modifier chord we
advertise on a key that carries a vanilla bare binding MUST be claimed, or it double-fires.** (This
is why the HUD layer's entry key was `Ctrl+Tab` for as long as bare Tab carried the game's
next-unit binding — the chord had to be claimed mission-wide to keep leniency from firing the bare
binding under it. With that binding moved to `E` by config the chord is retired and bare Tab is
the entry key.)

**Multiline text entry:** `UIInputDialogue` uses bare Enter to insert a newline and ignores
Tab, leaving its visible Confirm action without a keyboard route. `text_input.cpp` claims
`Ctrl+Enter` only while a multiline dialog is active, then invokes the game's
`OnMouseAccept` handler. The claim swallows that chord so Flash cannot also insert a line;
single-line dialogs and all other editing keys keep their vanilla paths.

**The engine executes exactly ONE binding per key event.** `UPlayerInput::InputKey` asks
`GetBind` for a single command string and execs that; `GetBind` walks `Bindings` from the END and
returns the first match, so a later entry shadows an earlier one for the same key. Measured in the
exe (the key handler at `0x1407504a0` fetches one string through the vtable and hands it to the
exec parser at `0x140742b60`). Consequence for a config change: an appended `+Bindings` line for
a key already bound silently WINS; removing the old line is cosmetic (the Controls screen would
otherwise list the key twice), not functional.

**The accessibility verbs outrank the vanilla bindings**, and taking a bare letter costs **nothing: no
config snippet, no rebind at all**. Because matching is lenient, every vanilla bare-key action is
ALREADY reachable at `Ctrl+key`: the arbiter claims the bare key and swallows it, the Ctrl chord is
not claimed so it passes through, and the engine matches the vanilla binding with Ctrl held. Proven
live — bare `Left` drove the tile cursor with no camera movement, `Ctrl+Left` scrolled the camera. Of
RT's keymap only `, . / ' ; H I` are free in XCOM tactical (`V M N P L K O U X Y Z T G J B` all carry
vanilla actions), and all of those vacate onto Ctrl+letter for free. ⛔ Still do NOT poke
`PlayerInput.Bindings` at runtime: `UIKeybindingsPCScreen.ReadBindings()` reads the live array, so a
runtime edit shows up in the Controls screen and is baked into the player's profile permanently the
moment they press Save and Exit there.

**Four bare letters are taken on that argument**, all by the object scanner and all gated on
`TileReader::IsActive()`, so they stand down the moment world mode does: `B` next marker, `O`
re-announce the selection, `J` next cover position, `V` next exit (`Shift`+each for the previous
one). Each
displaces a generic `X_Key_Press | onrelease X_Key_Release` forwarder — push-to-talk, the Chosen
Info screen, and two of the ability hotkey slots — and each of those stays reachable at
`Ctrl`+the same letter, which is the whole leniency bargain above. ⚠ `J` is bound in **both**
`[Engine.PlayerInput]` (`:183`) and `[XComGame.XComTacticalInput]` (`:306`); a grep of one section
would have reported it half-free, which is the `U` trap below in a different disguise.

⛔ **`V` is the Interact ability's default hotkey** (`AddInteractAbility` sets `DefaultKeyBinding =
FXS_KEY_V`; `XComTacticalController:2628` routes `Key_V` → `ActivateAbilityByHotKey`), so it is
`J`'s case exactly and is taken on identical terms — Interact stays at `Ctrl+V` and is on the
ability bar besides, which the tactical recipe already reads. ⚠ `rooms-recon.md` §6 called `V`
"the first vanilla binding the mod DISPLACES"; that was wrong when written — `B`, `O` and `J`
preceded it on the same argument — and the recon is corrected in place. **Displacing an ability
hotkey has been the rule here since the cover ring, not an exception being made for exits.**

## The controller

⛔ **The game has two input modes, and the player's saved Input Device option picks one.**
`XComOnlineProfileSettingsDataBlob.m_bActivateMouse` seeds `UIMovie.MouseActive` (`UIMovie.uc:118`),
which is what `ISCONTROLLERACTIVE` reads. The mod does not flip it, because that rebuilds HUDs
(`avenger-view-recon.md` §6.1), and it must work in both modes. Measured 2026-10-30 in controller
mode by physical presses: the ant farm's arrows, Escape, `E` and `Q` reach the window, the arbiter
passes them on, and the game does nothing, while the stick, Start and the bumpers all work. Keys we
claim still work. So a route that rests on a key reaching the game exists in mouse mode only.

The gate is `XComInputBase.InputEvent` (`:483`), through `IsEventWithinInputTypeRange` (`:823`): with
the mouse inactive it drops every keyboard and mouse event before any screen sees it. The two
exceptions are `J` and, inside Options, Escape. So a key "passed to the game" in the arbiter's log
reached the engine and died in script. `bAllowAllInput` overrides the gate in both directions, and
`UIOptionsPCScreen` sets it on entry and clears it on exit (`:927`, `:2919`).
`UIMovie.ActivateMouse` changes `MouseActive` in memory only, so it writes no profile, but a new
movie seeds from the profile again and the HUD's mode branches have already run.

⛔ **The keyboard is kept on in controller mode by `src/keyboard_gate.cpp`** (measured live
2026-10-30: Escape, `E`, `Q` and Enter all work with the gate lifted, in the shell, the Avenger and
a mission). On the game tick, throttled to 300 ms, it resolves the input object (WorldInfo, local
controller, `PlayerController.PlayerInput`, +0x4C0; one per map, never held across frames), reads the
2D movie through `Get2DMovie` and sets `bAllowAllInput` (dword +0x20C, mask 0x80) while
`UIMovie.MouseActive` (dword +0x214, mask 0x04) is false. In mouse mode it WRITES NOTHING: the
gate already lets the keyboard through, and a bit it set itself is cleared only when mouse mode
arrives and `UIOptionsPCScreen` is not on the stack, because Options raises the bit on entry and
lowers it on exit and must not lose it (it is lowered on exit, and the next poll raises it again).
The first set per input object is logged (`KeyboardGate: controller mode`). The offsets are pinned in
`sdk_layout_checks.cpp`. Mouse events cross the gate too: a mouse range event reaches
`ScreenStack.OnInput`, while the 3D handling (`:531`) stays gated by `IsMouseActive`.

⛔ **Enter is not the grenade's advance button.** In controller mode a grenade, cone or line ability
starts its targeting on `GetAdvanceButtonInputCode` (A, `FXS_BUTTON_A`) and only a second press
confirms it (`UITacticalHUD_AbilityContainer.OnUnrealCommand`, `AbilityRequiresTargetingActivation`).
Enter is the accept key of the second step, so it reached the game with no targeting method to
accept and did nothing. `tactical_hud.cpp` therefore claims Enter while targeting is raised AND the
game is in controller mode, and sends the live input object `InputEvent(FXS_BUTTON_A)` as a press and
a release. Mouse mode has no such branch and Enter stays the game's.

`src/gamepad.cpp`. A pad acts as a second keyboard: each mapped input runs the existing claim for a
key, and every recipe works on a pad without knowing one exists. What an input means depends on the
LAYER the pad is in, computed each tick from the same gates the claims use:

| Layer | When | Gate |
|---|---|---|
| Menu | a non-ambient recipe holds input, anywhere (Geoscape included), 400 ms grace across a screen change | `OwnsInput() && MenuAttached()` |
| Hud | the ambient recipe (tactical HUD, Avenger HUD) holds input | `OwnsInput() && !MenuAttached()` |
| World | the tile cursor has the arrows | `TileReader::IsActive()` |
| Targeting | the shot HUD is raised with a target list | `TacticalHUD::IsTargeting() && !FreeAim::IsActive()` |
| FreeAim | the shot HUD is raised on a cursor-targeted ability (grenade, cone, line) | `TacticalHUD::IsTargeting() && FreeAim::IsActive()` |
| AntFarm | the Avenger grid is current and nothing is focused | `Avenger::IsGridActive()` |
| Hack | the hacking overlay is up and the hack is not yet committed (controller mode only) | `HackingScreen::IsActive()` |
| None | everything else: no recipe, cutscene, game not in front | nothing hidden, nothing acted on |

⛔ **The Hack layer maps four inputs and nothing else**: D-pad Left / Right and left stick Left / Right
are the arrow keys the hacking claims feed to the screen as its own D-pad command (`X2AccessHackingReader`),
Y is Delete (re-announce). A starts the hack and B cancels it in the game's own `UIHackingScreen.OnUnrealCommand`,
so both stay the game's; before this layer existed the D-pad worked natively and said nothing. The
opening line names the buttons in controller mode ("Left and right to choose, A to hack, B to cancel").

⛔ **Past the shell a layer exists only while `KeyboardGate::ControllerMode()` is true.** In mouse
mode the pad is the mod's under `UIFinalShell` (Menu) and nowhere else, so mouse mode cannot break.

| Pad | Menu | Hud | World | Targeting | FreeAim | AntFarm |
|---|---|---|---|---|---|---|
| D-pad, left stick | arrows (repeat) | arrows (repeat) | arrows: tile cursor (once per press) | the game's | the game's (left stick moves the aim point; D-pad turns the camera or cycles abilities) | the game's |
| Right stick | R: PageDown, L: PageUp, D: Ctrl+PageDown, U: Ctrl+PageUp (repeat) | same | same, once per press (object scanner) | the game's | R: PageDown, L: PageUp, D: Ctrl+PageDown, U: Ctrl+PageUp, once per press (object scanner) | the game's |
| A | Enter | Enter | Backspace: tile cursor move to (one press when the preview has no warning, two when it warns) | the game's (confirm) | Enter, claimed (`FreeAimConfirm`): the game's own confirm, and the game's reason spoken when it refuses | the game's |
| Y | Space | Space | the game's (overwatch) | the game's | the game's | the game's |
| X | Backspace | Backspace | the game's (reload) | the game's | the game's | the game's |
| RB / LB | Tab / Shift+Tab | Tab / Shift+Tab | the game's (soldier); LT held: see below | the game's (cycle target) | the game's (cycle target) | the game's |
| RT | PageDown | PageDown | the game's (ability menu); LT held: see below | the game's (cancel) | the game's (cancel) | the game's |
| LT | tap: PageUp (on release) | tap: PageUp (on release) | tap: Tab, enter the HUD layer | tap: Delete, re-announce shot | tap: Delete, re-announce shot | tap: Tab, enter the layer |
| B | the game's | Escape (leave the HUD layer) | the game's | the game's (cancel) | the game's (cancel) | the game's |
| LT + D-pad Up / Down | | | Ctrl+Period / Ctrl+Comma: floor up / down | | Up / Down arrow: aim one tile north / south | |
| LT + D-pad Left / Right | | | `C` recenter / `O` re-announce selection | | Left / Right arrow: aim one tile west / east | |
| LT + A / X / Y | | | Delete re-announce tile / `]` go there, ONE-MOVE set (object scanner, NS-098) / Left Alt target preview | LT + Y: `H` hit breakdown | LT + X: `]` next evac spot (Call Skyranger) or next throw spot (a grenade, NS-153) / LT + Y: `H` hit breakdown | |
| LT + L3 | Ctrl+X objectives, on the Geoscape and any Menu screen over a HUD with a list (NS-113) | same | Ctrl+X objectives (moved here from LT + X; L3 alone stays the game's Show Character Details) | hidden (NS-113) | hidden (NS-113) | hidden (NS-113) |
| LT + RB | F14: next soldier on the armory family (below) | | `'` go there: alias of LT + B, the DASH set (`object_scanner.cpp`) | the game's target cycle; on a free-aim ability only SELECTED ("Free aim, no target. A to aim") it raises the aim as the second A does, then aims at the scanner's selection (NS-131) | `/` aim at the scanner's selection | |
| LT + LB | F13: previous soldier on the armory family (below) | | `I` squad brief, or the tutorial message re-read | | the game's (LB cycles target) | |
| LT + RT | | | `;` selected-soldier readout | | the game's (RT cancels) | |
| LT + B | | | `'` go there, DASH set: next dash option for the scanner's selection (object scanner) | | Shift+`]` previous evac spot (Call Skyranger) or previous throw spot (a grenade) | |
| LT + Back | Shift+`/` (`?`, context help) | same | same | same | same | same |

⛔ **The pad's soldier switch is LT + RB / LT + LB in the Menu layer**, because the game's own
bumpers are our section change there. The chords send F13 / F14, keys only the pad produces here,
claimed in `avenger.cpp` while the TOP screen is a `UIArmory` descendant (main menu, loadout,
promotion, weapon upgrades), a `UICustomize` or a `UISoldierBondScreen`. The implant picker
(`UIInventory_Implants`) is not a `UIArmory`, and the chord does nothing there. The claim hands
that screen its own `FXS_BUTTON_RBUMPER` / `LBUMPER` (release), so the game's gates (tutorial,
after-action promotion, squad select, a lone soldier) stay the game's, then speaks the new soldier
(`X2AccessArmoryReader.DescribeCycledSoldier`) only if it changed. With LT up the bumpers stay Tab /
Shift+Tab; on any other menu the chord is unclaimed and does nothing. The keyboard keeps E / Q.

⛔ **LT is a chord modifier in every layer now.** In Menu and Hud LT was a plain PageUp press; it is a
tap (TapRelease) like the other layers, so PageUp fires on RELEASE unless a chord (LT + Back) fired while
it was held, or any other input the mod acted on while LT was down (a stick, the D-pad, A). A tap is also dropped if the layer changes while LT is held. Cost: PageUp lands on the release edge, not the press. LT never repeated in those layers
(`repeats` off), so nothing else changes. The Menu layer is live under `UIFinalShell` in mouse mode, so a pad held by a mouse-mode player gets
the PageUp-on-release and LT + Back help there, and that help is keyboard-worded because the mode is mouse. Free aim has its own layer (above) because the pad needs the keyboard's whole free-aim set there.
Entering free aim is still the game's (choosing a cursor-targeted ability); inside it:

- **Left stick** is the game's and is NOT hidden: it moves `XCom3DCursor` about 260 units per 600 ms. The
  mod says nothing while it moves. `gamepad.cpp` (`TickFreeAimSettle`) asks the companion
  (`X2AccessTacticalReader.FreeAimSettle`) every 100 ms while the stick is deflected and once more when
  it returns to centre; the companion reads the cursor tile and speaks the same line an arrow step
  speaks (`DescribeAim`) once the tile has held for three polls (about 300 ms), or at once on the
  return to centre. It never moves the point, says a tile once, and adopts it as the aim tile so a later
  step continues from there.
- **Right stick** is hidden (the game does nothing with it here) and drives the object scanner as in World.
- **LT + RB** is `/`: aim at the scanner's selection (`FreeAim::AimAtMarker`), with its existing result; on a living enemy with a grenade it aims at the best throw spot around it (NS-153).
  In **Targeting**, on a free-aim ability the pad has only SELECTED (the first A; the poll's NativeState
  `freeaimpending`), LT + RB does the whole thing in one press (NS-131): it sends the second A through the game's
  input path (`FXS_BUTTON_A`, as the Enter claim does) and `FreeAim::TickAimChain` waits up to 1.5 s on the
  game tick for the free aim to go live (`FreeAim::IsActive`), then runs the same aim-at-selection once
  (`ObjectScanner::AimAtSelection`: a refreshed reading first if the selection died, else the aim or
  "No marker selected"). If the aim never comes up it says the ability line again. RB still reaches the game
  there (no target list to cycle). An ability with a real target list keeps the bumper's target cycle.
- **LT + D-pad** is the arrows: one tile per press, each with the usual readout. Plain D-pad stays the
  game's (camera yaw, ability cycling). Floor changes stay on Ctrl+comma / Ctrl+period.
- **LT + X / LT + B** are `]` / `Shift+]`: on Call Skyranger, the next / previous evac spot (nearest the
  shooter first, each one a tile the game's own `ValidateEvacArea` accepts); on a grenade (a radius blast thrown
  on an arc), the next / previous throw spot, the aim tiles whose real landing hits the most enemies (around the
  scanner's selected enemy, else around every enemy in sight; NS-153). On any other ability they say "No spots
  for this ability".
- LT tap (Delete), LT + Y (`H`) and LT + Back (help) work as in Targeting.

⛔ **RT's hide mask is chord-aware.** A trigger used to be hidden from the game in a layer whenever any
entry mapped it. It is now split like the buttons: `rtNoLt` / `rtLt`. In World the only RT entry is the
LT + RT chord, so RT is hidden only while LT is held as a modifier (raw trigger plus not
`sPassedLeftTrigger`), and RT alone still opens the game's ability menu. RT pressed before LT was passed
to the game and stays the game's until released (`sPassedRightTrigger`), so it is no chord. In Menu and
Hud RT is PageDown in both states and is hidden always.

⛔ **Squad select is the game's own on X, Y, LT and RT in controller mode (NS-110).** The Menu layer
hides them and sends Backspace / Space / PageUp / PageDown; on this one recipe every node's Backspace
and Space, and claims on the synthetic PageUp / PageDown, hand the screen `FXS_BUTTON_X`, `_Y`,
`_LTRIGGER`, `_RTRIGGER` through `OnUnrealCommand`: launch or next squad, Build Items, Manage Equipment,
Boost Soldier (`UISquadSelect.uc:1700-1754`; `docs/surfaces/strategy.md`). The triggers stay hidden
elsewhere.

⛔ **The right stick reads the research details on the Labs research list (NS-121, a trial).** On the
choose-research list (`UIChooseResearch`, and the Shadow Chamber's `UIShadowChamberArchives`, which
extends it; NOT `UIResearchArchives`, whose card is a bare write-up) the claims on the synthetic
Ctrl+PageDown / Ctrl+PageUp (right stick Down / Up) step through the selected project's details:
cost, the red shortfall, time, requirements, then the description one sentence per step, with the
list focus unmoved (`CommodityResearchPadStep`, `recipe_avenger.cpp`; claims in `menu_navigator.cpp`).
Live at press time, title skipped, cursor reset when the list selection changes and on detach. At
either end nothing is spoken and the cursor stays (the same silent edge the list's arrows have;
never a wrap). Controller mode and synthetic keys only: the keyboard's Ctrl+PageDown / PageUp stay
unclaimed. Right / Left (bare PageDown / PageUp) and the triggers are unchanged. RB / LB go list <-> resources and skip the details
stop (NS-124): claims on the synthetic Tab / Shift+Tab, registered before the generic stop claims, call
`MoveStop(dir, wrap, "details")` (`NextStopIndex`): list, RB, resources, RB, list; LB the reverse. The
keyboard's Tab keeps list, details, resources, and a Tab onto the details stop still steps on normally
from there. Build Items' bumpers are untouched (NS-125). Every other commodity screen (build items, proving ground, black market) keeps the right
stick unclaimed until the user has tried it here. The pad help names it (`HelpPadResearch`).

⛔ **Engineering's Build Items follows the game's pad scheme (NS-125).** On `UIInventory_BuildItems`
(told by native's `CommodityView.tabbed`, the class-chain test; no other commodity screen) with the
pad in controller mode, two things on the synthetic keys. (1) The right stick Down / Up (Ctrl+PageDown /
Ctrl+PageUp) step the selected item's details exactly as on the research list (the same
`CommodityDetailSteps`, cursor and silent ends; the claims' gate is `CommodityPadDetailsActive`, research
OR build items). (2) RB / LB (synthetic Tab / Shift+Tab) change the category: the recipe hands the screen
the game's own `kCmdBumperRight / Left` through `OnUnrealCommand` (`UIInventory_BuildItems.uc:504`), so the
game keeps its clamp (LB down while above Items, RB up while below Armor, no wrap; the D-pad wraps) and
the claim only predicts it to stay silent at an end (`DetailSteps::NextTab`). It then says the new
category and the focused first row. The old RB stop change is gone on the pad here, so the resources
stop is unreachable by bumper (the user has not decided its button, NS-125 / NS-124). The keyboard keeps
Tab stops and Ctrl+PageDown. The pad help names both (`HelpPadBuildItems`).

⛔ **Y is not Dark Events on the Geoscape, and does nothing there.** The game's own
`UIStrategyMap.OnUnrealCommand` opens the board on `FXS_BUTTON_Y`, but the Menu layer hides Y from
the game and maps it to Space, a key the tray does not claim (a synthetic key reaches mod claims
only). Dark Events is the HUD stop's button, reached by RB (Tab) from the tray. A scan, which the
game starts with Enter or Space or A on the parked site, is the first node of the tray's `actions`
stop on a pad (`docs/surfaces/strategy.md`, the clock). In the tactical HUD layer D-pad Up/Down
retry as Left/Right when the move finds nothing (controller mode only; the stops are rows), and A
on End Turn leaves the layer (`docs/surfaces/tactical.md`). The same stop carries Evac (the game's
"CALL SKYRANGER" button, drawn with the R3 glyph) while the game shows it: R3 itself was always the
game's, the stop is what makes it discoverable, and A on it runs the same `Stick_R3` chain through the
companion.

Start, L3 and R3 are the game's in every layer while LT is up, and so is Back (LT + Back is help).

⛔ **The LT rule (NS-113): while LT is held as a modifier, a button the layer maps no chord for is HIDDEN
from the game, never passed through.** Before, only mapped chords were hidden, so LT + L3 on the
Geoscape (a Menu screen; no chord took L3 there) let the raw L3 through and
`UIStrategyMap.OnUnrealCommand` opened the Chosen database (`FXS_BUTTON_L3`). Now `BuildHideMasks`
adds every pad button the layer does not chord to `buttonsLt` (`ltSwallow`) in each layer that taps LT
(Menu, Hud, World, Targeting, FreeAim, AntFarm), and the tick TAKES such a press (`sSwallowed`, latched
until its own release) so it is never marked "passed" a tick later and never reaches the game even if LT
comes up first. Per layer, what newly hides under LT: Menu: B, Start, R3 (L3 became the Ctrl+X chord); Hud: Start, R3 (L3 likewise); World: Start, R3; Targeting: A, B, X, Start, L3, R3; FreeAim: A, B, X, Start, L3, R3; AntFarm: every button but Back, which is the help chord. **Recorded
pass-through: LT + LB / RB in Targeting and FreeAim stay the game's (they cycle targets).** The Hack
layer does not tap LT and is unchanged. LT + L3 itself is Ctrl+X in Menu, Hud and World: the objectives
readout is claimed wherever a HUD with an objectives list is on the stack (`ObjectiveReader`, not per
layer), which includes the Geoscape's UIAvengerHUD; with no list it says nothing.

⛔ **The photo review (NS-041)** hands the game its own pad codes: LB / RB (the synthetic Shift+Tab / Tab,
claimed in `menu_navigator.cpp` ahead of the stop keys while the recipe is attached, controller mode)
send `FXS_BUTTON_LBUMPER` / `_RBUMPER` and speak "Photo N of M"; X (the node's Backspace secondary)
sends `FXS_BUTTON_X` (favorite; the mark is Flash-only, so the game's FAVORITE word is spoken); Y (the
node's Space tooltip) sends `FXS_BUTTON_Y` (the game's delete confirmation); A runs the focused node's
verb. The screen is one stop, so our section keys have nothing to do there; the keyboard's Tab is
unchanged.
⚠ The filter judges "LT held" on the raw trigger at the engine's poll, the tick on its own read, so a
Back pressed while LT is still travelling up is hidden for a poll or two and then shown. That changes
what the engine sees under an UNCHANGED `dwPacketNumber`, and a reader that skips unchanged packets
would never see the press (end turn acts on Back's release; one was lost live). So the filter moves the
packet number whenever its own masking changes the output (`sOutPacketOffset`). **A speculative
guard:** it can matter only in a launch where the engine reads XInput at all (below: not every launch
does; the dev `/pad` readout's "engine filter calls" must be rising) AND only if its pad loop skips a
packet number it has seen, which is unmeasured. Confirm by pressing Back while releasing LT in such a
launch. The bump costs nothing if the engine compares states instead.

LT is hidden from the game in every layer but
None; a chord's button is hidden only while LT is held. An LT tap is a press and release with no
chord between: if a chord fired while LT was held, the release does nothing. ⛔ **One rule, every layer
(NS-118): ANY button pressed while LT is held as a modifier cancels the tap** — a chord, a hidden
no-chord button (LT + B / R3 / Start on the Geoscape used to move the tray focus by PageUp on the
release) and a button the game keeps (the Targeting bumpers) alike. `gamepad.cpp` sets `sChordFired`
on any rising button edge while `sLtTapHeld`, after the per-entry marking. A stick is zeroed
where the layer maps it, so the game never steers with a stick the mod also reads.

**A press stops speech, because a reader cannot see one.** JAWS cuts its own speech on a key going
down, and every line reaches it queued, so without this a player scrolling on the pad heard each
item in full, falling further behind with each press. `TTS::Silence` runs on every pad press in every
layer but None, including a press that passes to the game (RB, RT, X, Y, B), because the reader cannot
see those either, and on each repeat the layer sends. It stands in for the player's key.

⛔ **JAWS's COM `StopSpeech` reports success and stops nothing.** Measured on the jfw audio session
meter with a 7 s sentence: it played on for 6757 ms after `StopSpeech` against 6764 ms with no call.
`SayString(" ", true)` cut it, and `RunFunction("StopSpeech")` did too, but Prism cannot reach that
one and Prism is pinned. A line queued straight after the flush still played in full, so
`src/tts.cpp` sends the blank flush after every stop on JAWS. An empty string fails Prism's
conversion, which is why it is a blank. Meter a reader's session rather than trusting a stop call's
return.

**JAWS drops a line when the next one arrives (NS-132), so under JAWS only `src/tts.cpp` coalesces
and paces.** Prism's JAWS backend is `SayString(text, flush)` with our `interrupt = false` as `flush`,
and JAWS cuts the string it is reading anyway; NVDA's `speakText` queues. `src/speech_pacer.h` holds the
rules: narration lines within 200 ms are joined into one utterance (each keeps its end punctuation), the
next utterance waits for the previous one's estimated speaking time (14 chars/s) up to 2.5 s, and
Focus/Aid lines (key-press answers) go out at once behind whatever is pending; a focus line within 400 ms of a key or pad press (`TTS::NotePress`) is never paced, one with no recent press (system-driven) keeps the pacing. Nothing is dropped or
reordered; `Silence` clears the buffer. The speech ring and log still record every line individually
when it is handed over (`TTS: "..."`), the joined send is the DEBUG line `TTS out:`.

**The game must not see a mapped press as well.** `XCom2.exe` imports `XInputGetState` from
`XINPUT1_3.dll` by ordinal 2, and the filter is a swap of that one IAT slot, found by walking the
import table at runtime, so it needs no per-build address. While a layer is
live, EVERY input it maps is hidden, not only those with a live claim: an unclaimed X or Y on the
settings screen is save-and-exit or reset-to-defaults, and the engine can poll between a press and our
tick. The tick publishes the layer as one atomic that selects a row of masks built from the table, so
the filter (an engine thread, atomics only) never sees a layer and a mask that disagree. Two latches
keep the game from seeing half a press: a press we took stays hidden until its release even after the
layer changes, and a press the game saw on the way down stays the game's on the way up.

⚠ **The engine does not always poll the pad (measured 2026-10-30).** In one launch the filter ran four
times and never again, Frida saw no engine call to any `xinput1_4` export, and a DirectInput device
the engine owns failed `Acquire` (`E_ACCESSDENIED`) every frame, so a virtual press reached the mod
(`presses` rose) and the game did nothing, on the Avenger and in a mission. Another launch of the
same build called the filter about 35 times a second, `XInputSetState` from `XCom2.exe` every frame,
and acted on a virtual press. Its pad loop (`0x140aa95e0`) takes a slot from DirectInput when a
device exists and from `XInputGetState` only otherwise, and it asks XInput again only while the slot
last answered connected. So the "hide a mapped press from the game" guarantee holds only in a launch
where the engine reads XInput: there one `DDown` moved one row, not two, and a physical pad on the
DirectInput path would not be hidden at all. Unproven for a physical pad; owed in `next-steps.md`.
The dev harness cannot rely on the engine's pad, so it also delivers a virtual press at the script
level (below).

**Pad X is Backspace, so a game verb on `FXS_BUTTON_X` needs a secondary.** The covert actions recipe
gives every node without its own secondary `LaunchCovertAction`, which hands the screen
`FXS_BUTTON_X` in controller mode only (`surfaces/strategy.md`, NS-096). No new key is claimed:
the one Backspace claim already runs the focused node's secondary. On a covert slot that offers EDIT,
pad Y (Space, the tooltip claim) runs EDIT, since the slot has no tooltip of its own.

**Virtual pad past the shell.** `/pad` queues a press that the dev build plays three ways: merged into
`XInputGetState`, read by the mod's own layer, and, unless the mod's layer acts on that input itself,
delivered as `XComInputBase.InputEvent(cmd, FXS_ACTION_PRESS)` then `FXS_ACTION_RELEASE` on the live
input object, on the game tick. The command table is `UIUtilities_Input` (A 300, B 301, X 302, Y 303,
Start 321, Back 320, L3 311, R3 313, bumpers 330/331, triggers 332/333, D-pad 350/352/354/356, left
stick 370-373, right stick 374-376 and 378). A virtual press is delivered to the game exactly when the
CURRENT layer does not act on it (the same table the tick walks, chords included), so in the Menu layer
`A` goes through the mod's claims only and `B`, Start and Back go to the game only, and in the World
layer `A` is the mod's but `X` is the game's. Names joined with `+` are held together (`LT+DUp`). Where the engine does read
XInput, `PreProcessEventMatching` drops the second copy of the same press, which is why alternating
`/pad RB` and a real `E` stepped one soldier each time. `engine=0` on `/pad` plays the XInput half
alone, for measuring what the engine does by itself. The release-build pad is unchanged.

**Scope is the layer** (table above), and the layer is None anywhere no gate holds: a screen with no
recipe, a cutscene, the game window behind another, and every screen past the shell in mouse mode keep
the game's own pad handling untouched. Right-stick sources use the left stick's deadzones, press and
release thresholds and arming rule, each stick arming on its own.

⛔ **A sleeping wireless pad stays "connected" and reports frozen sticks** — measured at full up on
both sticks with the packet number standing still. A stick counts for nothing until it has been seen
near centre once, each stick separately. The press threshold sits at 16000, well above XInput's 7849
dead zone.

## Soldier switching: `E` / `Q`, moved there by config

⚠ This section is mouse mode. In controller mode the bumpers switch soldiers and `E` / `Q` do nothing.

**The one binding change the mod ships**, `mods/X2AccessCompanion/Config/XComInput.ini`, merged
over `DefaultInput.ini` when the companion loads. It removes the vanilla `Q`, `E`, `Tab` and
`LeftShift` lines from `[XComGame.XComTacticalInput]` and the `Tab` / `LeftShift` lines from
`[XComGame.XComHeadquartersInput]`, and adds `E` = the `Tab_Key_Press` command and `Q` = the
`Left_Shift_Key_Press` command in both. In tactical, the soldier bindings carry
`bIgnoreCtrl=True`, and the original camera commands remain reachable on `Ctrl+Q` / `Ctrl+E`
with `Control=True`. The previous mod's bare soldier entries are removed before adding their
Ctrl-excluding replacements, so merging over those saved entries does not retain a duplicate.
Why the commands and their bindings matter:

- **The game's Controls screen is a key-name-for-command swap over the same array.** The
  rebindable actions are fixed command strings in the exe: "NEXT UNIT / TARGET" is
  `Tab_Key_Press | onrelease Tab_Key_Release`, "PREVIOUS UNIT / TARGET" is
  `Left_Shift_Key_Press | onrelease Left_Shift_Key_Release` (both literal in `XCom2.exe` at
  `0x1417f1a40`/`0x1417f1ab0`). Every state's handler in `XComTacticalInput` and every screen's
  `OnUnrealCommand` keys on the COMMAND (the exec runs `InputEvent(FXS_KEY_TAB)`), never on the
  physical key. So a key bound to Tab's command IS Tab in every meaning: next soldier in world
  mode, next target while the shot HUD is raised (`UITacticalHUD.uc:459`), next soldier in the
  Armory / Customize / Bond screens (`UIArmory.uc:448`, `UICustomize.uc:425`,
  `UISoldierBondScreen.uc:576`), dead in the tutorial as Tab was. The game's own key hints follow,
  because `%NEXT_SOLDIER` / `%NEXT_TARGET` resolve from the live binding
  (`UIUtilities_Input.uc:373-383`).
- **`Q` / `E` were camera rotation and nothing else** — every tactical state's `Key_Q`/`Key_E`
  is a `YawCamera(±90)` (`XComTacticalInput.uc:636`, `:1243`, `:2373`; the secondary-targeting
  state forwards to the D-pad handlers, which also just yaw). The tile cursor is world-absolute
  (`X2AccessTileReader.uc`: Up is always north), so rotating the camera does not rotate the
  cursor's directions. The commands must still have real bindings: the tutorial looks them up
  even if the player never rotates the camera (the crash below). They now live on `Ctrl+Q` /
  `Ctrl+E`; in the headquarters section Q/E carried no vanilla binding at all.
- **`LeftShift` carried the previous-unit command as a key of its own**, and `Key_Left_Shift`'s
  RELEASE calls `PrevUnit()` UNCONDITIONALLY (`XComTacticalInput.uc:2147`, state
  `ActiveUnit_Moving`), so every `Shift+` chord cycled the soldier when the player let go. It
  never showed up in testing because the tutorial runs `InReplayPlayback`, whose copy of the same
  function (`:587`) is a bare `return false`. The arbiter used to SWALLOW the modifier itself
  (`{VK_LSHIFT, ModNone}`) and re-provide `Shift+Tab` by hand through
  `X2AccessObjectScanner.PrevSoldier`; the swallow also had to widen to the HUD graph's own
  `Shift+Tab`. **A command with no binding has no handler to reach**, so with the line removed the
  release fires nothing and Shift is an ordinary modifier again — in the Armory too, where the
  same release reached `UIArmory.OnUnrealCommand`'s prev-soldier case under the graph's
  `Shift+Tab` (`UIArmory.uc:468`, gated on release only). ⛔ A Shift chord that cycles the
  soldier again means the CONFIG did not merge; check `PlayerInput.Bindings` through
  `just dev-props` before touching the arbiter. ⛔ Neither the modifier swallow nor
  `object-scanner-recon.md` §4.6's mouse-gate thunk comes back: the thunk does not apply to
  `Key_Left_Shift`, which takes an `int ActionMask` and returns a bool, so `MouseGate`'s
  `EX_EndFunctionParms` assumption would leave the VM's `Code` pointer mid-expression.
- **Text entry is unaffected in the strategy layer.** `UIInputDialogue` and `UISaveGame` are
  `eInputState_Consume` and ignore Tab, so an `E` typed into a name never reaches the Armory
  underneath. The retail census of `FXS_KEY_TAB` handlers is the soldier-cycle screens above,
  the Photobooth (swallows both keys), and Squad Select's slot focus (`UIList_SquadEditor.uc:53`,
  Tab only — its previous-slot key is the left bumper, so `Q` may do nothing there); every other
  case is compiled out under `FINAL_RELEASE`.
- **The Controls screen bakes it.** Its Save writes the live array into the player's own
  `XComInput.ini`, so once they save there the bindings persist without the mod — and that
  screen is where to put them back. The headquarters pair is "BINDABLE in game but not in menus"
  (`DefaultInput.ini:467`), so config is the only way to move those two at all.
- ⛔ **A `-Bindings` removal matches the vanilla line TEXT exactly, tabs included.** The four
  tactical lines and the two headquarters lines in our file reproduce `DefaultInput.ini`'s
  spacing; reformatting them turns a removal into a no-op (harmless, per the one-binding rule
  above, but the Controls screen then lists the key twice).
- **Measured 2026-09-16, before the camera-binding fix**, at the main menu,
  `just dev-props "cdo=XComTacticalInput" Bindings`
  and the same for `XComHeadquartersInput`: all six removals took (no `Tab`, `LeftShift`,
  `Q_Key_Press` or `E_Key_Press` entry left in either array), the additions sit at the array
  tail (tactical `[98]`/`[99]` of 100, headquarters `[78]`/`[79]` of 80), and the player's own
  `Documents\...\XComInput.ini` — which carries a Controls-screen save from 2026-08-20 — was not
  rewritten. So the mod layer merges IN MEMORY over the player's saved file, not only over
  `Default*.ini`, and a config array is readable off the CDO before any input class is
  instanced, which is the cheap way to verify any future config change.

**Never re-provide the switch by claim.** It is narrated by POLLING the controller, which leaves
the binding untouched AND catches the mouse click, the turn start and the death-driven re-select
that a key claim never could. `E` / `Q` are unclaimed in every mode, HUD mode included.

`RightShift` is not claimed and carries no binding in the tactical section. `Ctrl` remains the
safe modifier for anything that does NOT want to displace a vanilla key: `Key_Left_Control`
merely toggles the pathing pawn's waypoint mode on press and untoggles it on release.

### Tutorial-completion crash: camera commands need bindings

Anton's GOG dump from 2026-09-23 pins the failure to an engine warning formatter, after
`CIN_SP_SkyrangerReturn` finished and `CIN_TP_CommanderAwakens` started. The warning's actual
format argument was `Failed to find key binding localized for mission narrative text:` followed
by the Russian camera hint containing literal `%KEY:Q%` and `%KEY:E%`. The engine passed the
warning itself as a format string to `__stdio_common_vsnwprintf_s`; the percent markup triggered
`SECURE CRT: Invalid parameter detected`. The GOG engine return RVA above the CRT was `0x1A73CF`.

`X2MissionNarrativeTemplate.GetObjectiveText` maps those tokens to `eTBC_CamRotateLeft` and
`eTBC_CamRotateRight`. `UIUtilities_Input.FindAbilityKey` tries primary and secondary bindings,
then the template queues this warning when neither exists. Our earlier config deleted both
camera commands. A shadowed bare Q/E entry would satisfy the lookup but advertise the wrong
action; the replacement is a reachable Ctrl chord. `XComKeybindingData.GetKeyString` includes
the localized modifier label, so the hint can name the chord without our own text substitution.

**Keep camera commands bound when moving their keys.** The shipped fix changes only the
companion input config, adds the two Ctrl camera chords, and excludes Ctrl from tactical soldier
switching. Headquarters bindings stay as before. Static merge checks do not prove Controls
serialization or key-release behavior: test both release orders and Save/restart, then finish
the tutorial on GOG before calling the crash fixed live (`next-steps.md`).

**Steam transition confirmed 2026-09-23.** The user reported the test working. The matching
Steam log (`0x621562FA`, image `0x20C7000`) records Skyranger Return finishing at engine time
1602.91, Commander Awakens at 1806.17, Avenger play, and the next mission loading at 2102.12.
There was no missing-binding warning or secure-CRT assertion. The native log records two
Ctrl+Q/E pass-through events; this alone does not establish both release orders or Controls
Save/restart behavior. Speech audit: 759 lines, 522 digit-normalized shapes, no double spaces
or unresolved `%KEY:` tokens, and no logged frame-pump faults. Anton's GOG retest is still owed.

**`LeftAlt` is claimed PASS-THROUGH in world mode** — `Claim::passThrough`, a third kind beside
swallow and observe: the handler runs from the tick like any claim's, and the game receives the key
as well. The tile cursor speaks the game's target preview on it (`surfaces/tactical.md`), and the
game still gets to raise its own strip (`Left_Alt_Key_Press`, bound at `DefaultInput.ini:396`, is
how `UITacticalHUD_EnemyPreview` hears the key). A swallow would have cost more than the strip:
`F4` is bound with `bIgnoreAlt=True` (`:380`) precisely so that Alt+F4 reaches `ALT_F4_QUIT` (`:390`)
instead of `F4_Key_Press`, and an engine that never saw Alt go down would fire the bare binding and
skip the quit. Presses only — a pass-through is never latched, so the release and the repeats are the
game's. Displaces nothing. `RightAlt` is left alone: the game's strip listens for the left key only.

**Bare `Tab` is the HUD layer's entry key** because the config above leaves the game nothing on
it — in world mode, and on the Avenger's ant farm, which never had a live Tab (see the strategy
table). Escape is the way back. One claim, one handler (`MenuNavigator::OnLayerEnter`), gated on
the mission or the grid being active and the layer NOT already focused; focused, Tab is the stop
cycle, and the two predicates are disjoint by construction.

**Exactly two letter keys are free: H and I.** (`Q` and `E` are not free either: the config above
spends them on the soldier switch.) Measured across every input section of
`DefaultInput.ini` — and it must be measured across ALL of them. Two traps. First, most letter
bindings are generic `X_Key_Press | onrelease X_Key_Release` forwarders into
`XComInputBase.InputEvent`: they look empty and are not (`Y` is Overwatch's default ability hotkey via
`Template.DefaultKeyBinding`, and `T`, `V`, `B`, `N` are live the same way). Second, **`U` is bound in
`[Engine.PlayerInput]`, not in the tactical block** (`ClearAllWaypoints`), so a tactical-section-only
grep reports it free and is wrong. Claimed: `H` = shot breakdown (targeting only), `I` = re-read the
tutorial message (tutorial only) AND the squad brief (tactical world mode and HUD layer, outside the
tutorial). The two `I` claims are exclusive by construction: the brief's `activeWhen`
(`src/unit_info.cpp`) requires `TacticalHUD::IsUsable()`, not `IsTargeting()`, and that the tutorial
reader holds neither the key (`TutorialReader::OwnsRereadKey`, a modal box or the tutorial HUD) nor the
mission (`InTutorialMission`); all four are flag reads, as a claim's gate must be. Not taken in
targeting, where the game owns the arrows, Tab and F1-F8. That is the whole supply of bare letters.

**Punctuation is where the budget actually is**, and it costs even less: `;` and `'` carry NO
`Bindings=` entry in any input section, so they displace nothing and need no leniency argument (the
only two lines in `DefaultInput.ini` mentioning `Semicolon` are `WidgetInputAliases` character lists
for the editor's edit boxes, which bind no command). `;` is the selected-unit readout; `'` (and
`Shift+'`) is the object scanner's **go-there** verb (`object_scanner.cpp`, `GoThere`; NS-003), and
since NS-098 the verb is TWO keys split by move cost. Both cycle the options for the CURRENT scanner
selection (shooting spots for an enemy, the marker and objective-ward spots for a marker or object,
the entry's own tile for anything else) and, with no selection or the Positions category selected,
the recommended places to stand, best first; the options are then divided by the game's own move-cost
test (the reachable-tiles cache's cost against the unit's mobility, the dash flag `ReachWords` and the
tile cursor use): the ONE-MOVE set (the blue move, the soldier keeps an action) and the DASH set (the
yellow move). `'` / `Shift+'` and pad `LT + B` (alias `LT + RB`) step the DASH set; `]` / `Shift+]`
and pad `LT + X` step the ONE-MOVE set. Each set has its own order (the list's), its own position and
its own "N of M"; an option out of reach this turn is in neither; an empty set says so ("No one-move
spot", "No dash spot", naming the selection) and never falls back to the other; a changed selection,
soldier tile or history state resets both. Modes: world mode (the tile cursor, mouse or keyboard
mode alike, since the keys read the scanner and not the pointer) has both keys; **free aim keeps
`'` as the plain Positions cycle with no plant, and gives `]` / `Shift+]` (pad LT + X / LT + B) to the
evac spots and throw spots: while Call Skyranger is aimed, the aim jumps to the nearest tile the game accepts the zone
on, then the next one out or back (`free_aim.cpp`, `X2AccessTacticalReader.FreeAimEvacSpot`); on a grenade the same
keys step the ranked throw spots (`BuildThrowSpots`, NS-153); on any other free-aim ability they say there are no
spots for it**. `]` (VK_OEM_6, `RightBracket`) is
free: no `Bindings=` entry names it in any section of the game's `DefaultInput.ini` (its only
mentions are the commented `XboxTypeS_RightShoulder=RightBracket` line and the
`[Engine.UIInputConfiguration]` key-list the controls screen draws, which bind nothing) or in the
companion's `XComInput.ini`; the Shift chord therefore has no bare binding to double-fire. The pad
reaches the DASH set as `LT + B` in World (B alone stays the game's), and **`LT + RB` is its alias**
in World (it was `/`, plant on the selection; the keyboard `/` is unchanged, and free aim keeps
LT + RB as `/`, aim at the selection). LT + X used to send Ctrl+X (the objectives readout), which
moved to **LT + L3** (still Ctrl+X). Each step plants the tile cursor silently on the option just
spoken, so the next Backspace (pad A) previews that move. Stepping the Positions ring (its own key, PageUp/PageDown or the right stick while it is the
current ring) also plants the tile cursor on the spot, so the next Backspace (pad A) previews that
move (a spot with no warning now moves on that one press, a warned one needs a second); no `/` in between (live 2026-11-03: without the plant, the move
press acted on the old cursor tile).

⛔ **A GLOBAL claim — no `activeWhen`, live on every screen in every layer — has to earn the WHOLE
keyboard, not just the screens it was tested on.** `src/input.cpp` holds exactly one (`?`,
context help). The retired F1-F4 / Ctrl+Shift+S scaffolding was never free: **F2/F3/F4 are live
game keys in the Avenger** (`UIFacilityStaffContainer.OnUnrealCommand` maps `FXS_KEY_F2..F4` to
"activate staff slot 0..2" with no `` `ISCONTROLLERACTIVE `` gate), and F1-F8 are the shot HUD's
target hotkeys (`UITacticalHUD.uc:432`). The dev harness answers what a key answered (`/health`,
`/speech`, `/log`).

## Help pages: a claim is not finished until `?` says it

`?` speaks context help from `src/help_pages.cpp`, one `Help*` page per press (words on `X2AccessVocab`, INT and RUS). ⛔ **A new tactical, Avenger or Geoscape claim, or a changed gate, must be added to its context's help page in the same change**, checked against this file: a key the help does not name is a key a blind player cannot learn from the game, and a page naming a key the context no longer has is worse than silence. Contexts, most specific first: multiline text entry, hacking, a non-ambient recipe (Geoscape or menu), free aim, targeting with a target list, a focused HUD layer, tactical world (the tutorial swaps one page), the Geoscape, the Avenger grid. A context is computed from the same published flags the claims gate on, never from engine memory. In controller mode (`KeyboardGate::ControllerMode()`, a published flag) each page is worded in pad inputs instead (`HelpPad*` words, one per keyboard page, same order and page count); mouse mode keeps the keyboard wording.

⛔ **The sound glossary (NS-094) takes Enter, and the pad's A, while it is open.** The last help page of the tactical HUD and tactical world (and tutorial) contexts is "Sound glossary"; pressing help again steps its 13 entries and Enter plays the entry just named. The claims are registered first (`HelpPages::Init`, from `Input::Init`) and live only while the glossary is open (8 s after the last help press or play, same context, and closed at once by any other keyboard key). Pad A is Enter in the Hud layer and Backspace in World, so Backspace is claimed too, in controller mode in the tactical world only. Offered only where the tones can play (the cues are registered under the tactical sound manager alone), so menus, the Geoscape, the Avenger, targeting, free aim, hacking and text entry never lose Enter to it.

Pad help pages, source of each game-native claim (SrcOrig `XComGame/Classes/`, read, not yet live-verified):
- `HelpPadText1` deliberately names keyboard keys: text entry needs a keyboard, and the keyboard stays on in controller mode.
- `HelpPadHack1`: D-pad / left stick left and right choose the card, `UIHackingScreen.OnUnrealCommand` (`FXS_DPAD_LEFT/RIGHT`, `FXS_VIRTUAL_LSTICK_LEFT/RIGHT`).
- `HelpPadAvenger1`: D-pad / left stick move between rooms, `UIFacilityGrid.OnUnrealCommand` (`FXS_DPAD_*`, `FXS_VIRTUAL_LSTICK_*`).
- `HelpPadFree1`: D-pad left / right turn the camera while a cursor-targeted ability is active, `UITacticalHUD_AbilityContainer.OnUnrealCommand` (`YawCamera`); A confirms and B cancels there too (`GetBackButtonInputCode` -> `TargetingMethod.Canceled`). The LEFT STICK moving the aim point is game-native and measured live (about 260 units per 600 ms; no SrcOrig handler found, it rides the 3D cursor in the controller's input); the mod speaks the point when the stick settles (`FreeAimSettle`). The pad page also names the right stick (scanner), LT + RB (aim at it), LT + D-pad (one-tile steps) and LT + Y (breakdown).

## The strategy layer

A different and much richer budget, because `[XComGame.XComHeadquartersInput]` binds almost
nothing: the geoscape recon measured **sixteen free bare letters** —
`C E F G H I K L O Q R T V X Y Z` (`geoscape-recon.md` §7) — against tactical's two. Two of
them are spent since: the companion's `XComInput.ini` binds `E` / `Q` to the barracks soldier
cycle in this section too (§Soldier switching above), and `C`, `O` and `R` are claimed in the table
below, so on the Geoscape **eleven** remain: `F G H I K L T V X Y Z`.

⛔ **The two layers' budgets are NOT interchangeable, and the tell is `R`.** In
`[XComGame.XComTacticalInput]` it carries a bare `R_Key_Press | onrelease R_Key_Release`
forwarder (line 354) — that is Reload, one of the generic forwarders the tactical section is full
of. In `[XComGame.XComHeadquartersInput]` it appears only as `Shift+R` (`ErrorReport`, which
`[Engine.PlayerInput]` also binds the same way), and UE3 REQUIRES a modifier a binding declares,
so a bare `R` there matches nothing at all. A key is free per LAYER, never per game.

Claimed here:

| Key | Verb | Gate | What it displaces |
|---|---|---|---|
| `PgUp` / `PgDn`, `Ctrl+` same | geo ring: step within / between categories | `UIStrategyMap` current | — |
| `O` | geo ring: re-announce selection | same | — |
| `Home` | geo ring: sort from selection | same | the navigator's edge jump, deliberately |
| `C` | geo ring: sort from the Avenger | same | — |
| `/` | geo ring: camera to selection | same | — |
| `Delete` | ant farm / dropship: re-announce | that screen | `Toggledebugcamera`, still at `Ctrl+Delete` |
| `R` | read the whole resource strip | **the strip is on screen** | nothing — no bare `R` in this layer |
| `Tab` | enter the Avenger HUD layer | the ant farm is current AND the layer is not focused (one claim shared with tactical's mission gate) | nothing — see below, and the config removes the section's Tab line anyway |
| `E` / `Q` | next / previous soldier on the Armory, Customize and Bond screens | — (not claimed: the game's own binding under our config) | the vanilla Tab / LeftShift cycle, moved rather than displaced |
| `Escape` | leave the layer | an ambient recipe is focused | the pause menu, for that one press |
| `Backspace` | the focused graph node's secondary action (including voice preview) | a focused recipe whose current node offers `OnSecondary` | the game's Backspace only on that node; elsewhere it passes through |
| `+` / `-` (also `Shift+=` and numpad `+`/`-`) | adjust the focused control — the kernel's `TryAdjust`; today the trading post's sell quantity | ANY menu recipe focused, in either layer | `=`/`-`: nothing, no binding in any input section; numpad `Add`/`Subtract`: tactical `SpeedUpGame`/`SlowDownGame`, only while a menu holds the keyboard mid-mission, still at `Ctrl+numpad` |

⚠ **`+`/`-` exist because a sheet spends the arrows.** Left/Right already adjust a focused
slider or spinner (`OnArrow` tries `TryAdjust` first), but inside a `GraphSheet` they are column
travel and cannot be both — and the trading post's sell quantity is a table row that adjusts,
whose vanilla keys are exactly the row's `FXS_ARROW_LEFT`/`_RIGHT`. The claim is general
(`OnAdjustKey`), not per screen: silent on a node with no `OnAdjust`, like every refusal here.

⚠ **Bare `Tab` on the ant farm was dead in retail even before the config change.** The
forwarder at line 468 reaches `FXS_KEY_TAB`, and every handler on that screen that could act on
it does not: `UIAvengerHUD.OnUnrealCommand`'s Tab case is compiled out under
`` `if(`notdefined(FINAL_RELEASE)) `` (`UIAvengerHUD.uc:588` — it opened the personnel list in
dev builds, beside `P`), `UIFacilityGrid` never handles Tab, and `UIAvengerShortcuts` cycles
categories on the bumpers only. Since the config moved the section's Tab command to `E`, no
strategy screen has a native Tab left; the menu recipes take it as the stop cycle while
attached, and the ant farm's claim is the layer entry.

⚠ **`R`'s gate is the strip's own visibility, and that is doing two jobs.** It keeps the claim out
of tactical, where `R` IS bound, without the module knowing anything about layers; and it keeps
the key off the save-name text field, since `UISaveGame` falls to `UpdateResources`' `default:`
and hides the strip. Both fall out of the GAME's answer rather than an exclusion list of ours —
which matters, because an exclusion list is a thing that goes stale. See
`surfaces/avenger.md` §Resource strip.
