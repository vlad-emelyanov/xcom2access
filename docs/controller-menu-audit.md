# Controller menu audit (NS-097, step 1)

Offline, docs-only audit of what the pad does on every screen a menu recipe reads, against what the
game itself does on a pad there. Source read, nothing run: every game claim below is from SrcOrig
(`XComGame/Classes/*.uc`), every mod claim from this repo at `db1eae2`. None of it is live-verified.
Design (NS-097 step 2) is not decided here; the fix shapes in section 4 are suggestions.

Citations: `UIFoo.uc:N` is the `{` line of that class's `OnUnrealCommand` (the nav help is the
class's `UpdateNavHelp`, or the `NavHelp.Add*` calls in `OnInit`/`InitScreen`, unless a line is
given). Mod citations are `file:line`.

## 1. Method

**Layers audited.** The pad's `Menu` layer (`gamepad.cpp:137-165`, active when a non-ambient recipe
holds input, `gamepad.cpp:800-803`; in mouse mode it exists under `UIFinalShell` only) and, for the
Avenger HUD recipe, the `Hud` layer (same table plus B = Escape, `gamepad.cpp:158`). The tactical
layers (World, Targeting, FreeAim, AntFarm, Hack) leave the pad the game's and are out of scope,
except that the AntFarm row of the Avenger grid is listed once because it is the entry to the build
flow. The tactical HUD, targeting and hacking screens are not menu recipes.

**What the Menu layer does** (all of it, `gamepad.cpp` kMap and `HideMask`):

| Pad | Menu layer sends | Hidden from the game | Notes |
|---|---|---|---|
| D-pad, left stick | arrows (repeat) `:141-148` | yes | graph moves; focus write-back drives the game's selection |
| Right stick | PageDown / PageUp / Ctrl+PageDown / Ctrl+PageUp `:149-152` | yes | claimed only by Settings tab paging (`menu_navigator.cpp:1558-1561`) and the Geoscape scanner (`geo_scanner.cpp:471-477`); on every other menu the keys are unclaimed |
| A | Enter `:153` | yes | `menu: activate` claim, `menu_navigator.cpp:1518` |
| Y | Space `:154` | yes | `menu: tooltip` claim `:1538` (Geoscape: `geoscape: pad details` `:1544`) |
| X | Backspace `:155` | yes | claimed ONLY where the focused node has `OnSecondary` (`:1531`); elsewhere X does nothing |
| LB / RB | Shift+Tab / Tab `:162-163` | yes | `menu: previous/next stop` `:1516-1517` |
| LT + LB / RB | F13 / F14 `:164-165` | yes | claimed only on the armory family, customize and bond screens (`avenger.cpp`) |
| LT (tap, on release) | PageUp `:137` | yes | same claims as the right stick |
| RT | PageDown `:138` | yes | same claims as the right stick |
| B, Start, Back, L3, R3 | nothing | **no, the game's** | LT + Back is help `:207-209` |

The mask is built from every mapped input of the layer, claimed or not (`gamepad.cpp:269-312`,
read in the filter at `:526-566`), so a button the layer maps is gone from the game on every Menu
screen, even where no claim uses it. Left and right sticks are zeroed whenever either is mapped.

**Verdict vocabulary.**

- **LOST**: the game answers that pad code on this screen, the Menu layer hides the button, and nothing
  forwards it. Qualified as **LOST > node** when the recipe re-provides the verb as a focusable node
  (a button in an "actions" stop, an `OnSecondary`, a tooltip-slot hack): the press is gone but the
  verb is reachable with more presses.
- **DUPLICATED**: the layer and the game both act on one press. By construction the layer hides what
  it maps, so this needs a leak (the `sPassed*` half-press guard, `gamepad.cpp:318-325`) or an
  unclaimed key the game also binds. None found; the only game binding of PageUp/PageDown in a menu
  recipe screen is `UIOptionsPCScreen.uc:1372-1382`, and that is claimed (`menu_navigator.cpp:1558`).
  Section 3 lists none.
- **CONFLICTING**: the game's help bar advertises the button for verb X and the layer makes it do Y
  (or nothing). This is the worst class for a pad player who reads the screen from a sighted guide.
- **ok**: the game does nothing with the button there, or it is not hidden (B, Start, Back, L3, R3), or
  our meaning equals the game's.

Where the game answers `FXS_BUTTON_A` and `B` the layer is faithful (A = Enter, B passes), so A and B
are listed only when a screen is unusual. Direction codes are ours everywhere (arrows); the only
D-pad meaning that differs from "move focus" is called out.

Right stick: XComInputBase turns it into `FXS_VIRTUAL_RSTICK_*` (`XComInputBase.uc:1025-1050`). The
only SrcOrig class that answers those codes is `UIMouseGuard_RotatePawn.uc:107-127` (soldier turntable
in the armory family). No menu `OnUnrealCommand` handles the right stick, so that column is
"rotate pawn" or empty throughout.

## 2. The base classes that carry the pad codes

Followed up the `super.OnUnrealCommand` chain. `UIPanel.uc:693` and `UIScreen.uc:108` answer no pad
code themselves (the screen forwards direction codes to its `Navigator`, `UINavigator.uc:119-176`:
D-pad, arrows and left stick move selection, then A/other codes go to the selected child). So the
codes below come from the named class, not its parents, unless noted.

| Base | Answers | Advertises |
|---|---|---|
| `UIInventory` `UIInventory.uc:187` (parent of every commodity/choose screen) | B, Escape, R-mouse, Start (pause) | Back (`CloseScreen`), Select (A) |
| `UISimpleCommodityScreen` `:252` | A (buy, gated on affordability) | same |
| `UIInventory_BuildItems` `:504` | D-pad L/R + arrows: change tab; **LB / RB: change tab** (clamped) | Back, Select, centre "tabs" with the LB/RB glyph (`:99`, `m_strTabNavHelp`) |
| `UIChooseResearch` `:604` | X: pause the shadow project (Shadow Chamber only) | Back, Select, left X "pause research" (Shadow Chamber) |
| `UIFacility` `:311` (all 18 room screens) | B; RB / LB (focus the in-room shortcut tabs); A; **X: Upgrade facility** | Back, Select |
| `UIArmory` `UIArmory.uc:422` | **RB / LB: next / previous soldier**; A (accept); B | Back, Select, centre soldier-switch, centre tab help with the LB/RB glyph, centre **right-stick "rotate"** (`:190`) |
| `UIPersonnel` `:728` | A, B; arrows L/R: tabs; **LB / RB: personnel tabs** (all-staff list only); **X: flip sort**; D-pad L/R: change sort column | Back, left X "toggle sort", left D-pad "change column" |
| `UIShell` `UIShell.uc:392` | LB / RB (press): `Navigator.Prev/Next` | Select |
| `UITLEScreen` | none itself | |
| `UIMission` `:812` | A (confirm button, else Button1), B (back out), **L3: sitrep info** | on-screen buttons carry the A and B glyphs (`UIMission.uc:136-147`) |

## 3. Per-screen table

Columns: the screen class and where its `OnUnrealCommand` is; what the game answers (pad codes) and what
its nav help advertises; what our Menu layer does there (and any recipe re-provision with a pointer);
the verdict by button. Buttons not mentioned in a row are "game does nothing there, ours is the
baseline". LB / RB baseline "ours" is the stop change; X baseline is nothing; Y baseline is the
tooltip; LT / RT / right stick baseline is nothing (they only page Settings and the Geoscape).

### 3.1 Shell and options

| Screen | Game answers / help bar advertises | Ours | Verdict |
|---|---|---|---|
| `UIFinalShell` (main menu) over `UIShell` `UIShell.uc:392` | LB / RB prev/next row; A select | RB = Tab, D-pad = arrows | LB/RB: ok (same effect) |
| `UIOptionsPCScreen` `:1327` (Settings; tabs, rows) | **X: Save and Exit** (`:1387`), **Y: reset to defaults** (`:1393`, only if `ResetToDefaultsButton`, which is console-only, so a no-op on PC), Back (Select): restore graphics (`:1422`), L3: credits (`:1409`), R3: GPU detect (Graphics tab, `:1415`), PageUp/PageDn: tab (`:1372-1382`), B: back a level. **No bumper case at all** (`BUMPER` is absent from the file). Pad tab route is D-pad Up/Down while attention is on the category column (`OnUDPadUp/Down`, `:3002-3036`, `COAT_CATEGORIES`), A enters the details (`OnAdvanceButtonPressed :2967`). Help: Back; in details Adjust (D-pad glyph) / Toggle (A glyph); in categories Select; the X, Select, L3, R3 buttons are drawn as hotlinks with their glyphs (`:1194,1214,1233,1251`) | X hidden, Backspace unclaimed: nothing. Y hidden. LT / RT = PageUp / PageDown claimed = the game's own tab keys (works because the screen sets `bAllowAllInput`). Tab / Shift+Tab = section change. L3, R3, Back: the game's | X: LOST (the game advertises SAVE AND EXIT on the X glyph and the pad cannot press it; the recipe's Save node is the route; deliberate per the "dangerous unclaimed" note, `gamepad.cpp:312-314`). Y: ok (no-op on PC). LB/RB: ok, the game has none. LT/RT: ok, = the game's keyboard tab keys (our claim). |
| `UIShellDifficulty` `:279` | **X: continue / start** (`UIIronMan(m_StartButton)`, controller only, not in Second Wave), Start the same, A on Second Wave | X = Backspace; the rows carry a secondary (`recipe_shell.cpp:368`) | X: ok where a row is focused; Start passes |
| `UIChooseIronMan` `:80` | X: advanced options (shell only), B | secondary where present | ok |
| `UIShellNarrativeContent` `:408`, `UIShellSoundtrackPicker` `:186` | **X and Start: confirm** | X no secondary; Start passes | X: LOST > node (Start still works, and is the game's) |
| `UILoadGame` `:226`, `UISaveGame` `:193` | **X: delete** (`OnDelete`), A accept | X = Backspace secondary on a row, which calls the screen's own X (`recipe_shell.cpp:975-1000`, `SendScreenCommand(kCmdButtonX)`); the raw `Delete/BackSpace` listener (`UILoadGame.uc:278`, set at `:83`) never sees a synthetic key | X: ok (this is the model forwarding) |
| `UIPauseMenu` `:168` | A, B / Start | | ok |
| `UIDialogueBox` (dialog recipe) `:286` | A, B | | ok |
| `UICharacterPool` `:418` | **X: edit / deselect**, **Y: create or delete selection**, **RB: update usage** (`IncrementCharacterPoolUsage`), **RT: export selection** (non-console), L3: import. Help lists all of them with glyphs | X = Backspace secondary = edit (`recipe_shell.cpp:1078`); Y = Space (tooltip) | X: ok. Y: CONFLICT (game advertises create/delete). RB: CONFLICT (usage vs. stop change). RT: LOST. L3: ok |
| `UICharacterPool_ListPools` `:293` | **Y: delete** (file row), A | row secondary calls the screen's Y (`game_ui_shell.cpp:1092`, `kCmdButtonY`) via X (`recipe_shell.cpp:1224`) | Y: CONFLICT (X does what the game puts on Y; glyph is Y) |
| `UITLEHub` `:115` | **LB / RB** and D-pad / L-stick Left/Right: previous / next card (`Navigator`) | RB = Tab; arrows = graph | LB/RB: CONFLICT (advertised centre help uses the LB/RB glyphs, `m_strHelpPrev/Next`) |
| `UIFiraxisLiveLogin` `:1356` (My2K) | A on the EULA, B, L-stick scroll | | ok (EULA scroll on L-stick is hidden; the recipe reads the text) |

### 3.2 Squad select, after action, armory family

| Screen | Game answers / help bar advertises | Ours | Verdict |
|---|---|---|---|
| `UISquadSelect` `:1667` | **X: launch the mission, or next squad** (`:1746-1754`), **Y: Build Items** (after the engineering objective, `:1728-1731`), **LT: Manage Equipment**, **RT: Boost Soldier**, **R3: Sim Combat** (non-final builds), **Back/Select: Clear Squad**, B, Start. Help: Back, Select, centre Clear Squad (Back glyph), Build Items (Y glyph), Boost (RT glyph), Manage Equipment (LT glyph), Strip Weapons (R3), Strip Items (LT), Strip Gear (RT), Sim Combat (R3) | the recipe re-provides launch and the verbs as nodes of an `actions` stop (`recipe_strategy.cpp:601-632`, `squad/launch`, `squad/verb/*`); X, Y, LT, RT hidden and unused; Back and R3 pass | X: LOST > node. Y: CONFLICT > node (Y = Space tooltip). LT, RT: LOST > node. R3, Back: ok. Cards carry no secondary, so X on a card does nothing. |
| `UIAfterAction` `:468` | **X: continue** (after the HUD event), A on a slot, Start; help: Continue with the X glyph | Enter on the continue node | X: LOST > node |
| `UIArmory` family: `UIArmory_MainMenu` `:432` (+ `UIArmory` `:422`) | **RB / LB: next / previous soldier** (`UIArmory.uc:422`), **X: toggle abilities / traits list** (`UIArmory_MainMenu.uc:432`, advertised right help `m_strToggleAbilities/Traits`), A, B; centre help: tab/LBRB glyph, **right-stick rotate** | RB = Tab. **LT + RB / LT + LB** = the game's soldier cycle through F14 / F13 claims (`avenger.cpp`, `game_ui_strategy.cpp:1914-1930`). The toggle is reached through the armory recipe (`X2AccessArmoryReader.uc:285,475`), not X | LB/RB: CONFLICT, mitigated by the LT chord (undiscoverable from the game's help). X: LOST > node. Right stick: LOST (rotation only, cosmetic). |
| `UIArmory_Loadout` `:243` | **LT: strip items, RT: strip gear, R3: strip weapons** (`bItemsStripped` etc.), LT also `OnManageEquipmentPressed` (squad context), **X: make available** (clear item), RB/LB soldier, right-stick rotate. Help advertises them all | the `actions` stop (`recipe_strategy.cpp:1042-1075`) re-provides strip and "make available"; LB/RB via chord | LT, RT: LOST > node. X: CONFLICT > node. R3: ok (passes). Right stick: LOST. |
| `UIArmory_Promotion` `:745`, `_PromotionHero` `:623`, `_PromotionPsiOp` | **X: make poster** (advertised, `MakePosterButton`), **L3: ability info**, **Select: hotlink to the Recovery Center**, RB / LB soldier, D-pad L/R (Hero: columns), right-stick rotate | no node for the poster (searched `src/` and the companion: none). L3 and Back pass | X: **LOST** (no node, no forward). L3, Back: ok. LB/RB: CONFLICT (chord). Right stick: LOST. |
| `UIArmory_WeaponUpgrade` `:946` / `_WeaponTrait` | D-pad L/R: customize list, soldier cycle, right-stick rotate; help: tab glyph, rotate glyph | | LB/RB: CONFLICT (chord). Right stick: LOST |
| `UIInventory_Implants` (PCS picker) `:400` | B, Start (inherits `UIInventory`) | not on the armory chord list (`input-map.md`, F13 / F14 note) | ok, but no soldier switch on a pad (the game has none either) |
| `UIManageEquipmentMenu` `:87` | B | | ok |
| `UIPhotoboothReview` `:120` | **A open, X favourite, Y delete, LB / RB previous / next photo** (all advertised with glyphs) | recipe forwards every one (`game_ui_avenger.cpp:1810-1814`) | ok (model forwarding for four buttons; the pad must reach it by nodes, not by raw X / Y) |
| `UICustomize` `:404` + `_Menu` `:257`, `_Trait` `:98`, `_Voice` `:31` | RB / LB soldier (armory only), **X: preview voice** (`UICustomize_Voice`, advertised) | LT + bumper chord; voice preview is the row's secondary (`recipe_strategy.cpp:1986-1990`, `game_ui_strategy.cpp:2329`) | LB/RB: CONFLICT (chord). X: ok on voice |

### 3.3 Avenger: rooms, research, build, lists

| Screen | Game answers / help bar advertises | Ours | Verdict |
|---|---|---|---|
| `UIFacilityGrid` `:744` (ant farm, build entry) | **X: Build Facilities** (advertised X glyph), RB / LB (tutorial only here; shortcut rooms) | AntFarm layer: nothing hidden except LT tap = Tab; the pad is the game's | ok (not a Menu screen) |
| `UIAvengerHUD` `:572` + `UIAvengerShortcuts` `:1415` (Hud layer) | **L3: to-do**, RB / LB: shortcut category, A, number keys | Hud layer maps D-pad, sticks, A, Y, X, RB / LB (Tab), B (Escape), LT, RT; L3 passes | RB/LB: CONFLICT (shortcut tabs vs. HUD stop change); the stop list carries the shortcuts instead. L3: ok |
| `UIBuildFacilities` `:220` (place a facility on the grid) | **A: confirm** (`FacilityOverlay.OnConfirm`), **X: cancel construction or remove** (advertised, X glyph), B | `choose facility` recipe covers the list; the grid overlay has no recipe of its own | X: LOST (the placement mode is not a recipe; only the game's pad works, and the Menu layer is not attached there) |
| `UIChooseFacility` `:360` | A select, B, **D-pad / L-stick Left and Right swallowed** (`bHandled = true`); help: Back, Select (only when buildable) | arrows = graph | ok; note the game swallows L/R, ours moves graph columns if any |
| `UIChooseUpgrade` `:398`, `UIFacilityUpgrade` `:317` | A, B | | ok |
| `UIFacility` family (`:311`) + `UIRoom` `:467` | **X: Upgrade facility** (UIFacility), **X: Excavate** (UIRoom, `UIRoom.uc:467`), RB / LB (shortcut tabs), D-pad L/R: staff slots (`m_kStaffSlotContainer`), A: room function (via `FXS_BUTTON_A` only; recipe sends it, `game_ui_avenger.cpp:833-838`) | the room recipe offers Upgrade (`X2AccessUpgradeReader.uc:9`) and Excavate (`X2AccessRoomReader.uc:141-158`) as nodes; A is forwarded | X: LOST > node. LB/RB: CONFLICT |
| `UIFacility_ProvingGround` `:395` + `UIEventQueue` `:238` (build queue) | **X: enter the queue editor / remove item**, **LT: move item down**, **RT: move item up** (advertised with glyphs, `UIFacility_ProvingGround.uc:85-91`), R3: expand queue | no node; the Avenger HUD recipe only reads the queue | X, LT, RT: **LOST** (no node, mouse-only on the keyboard too) |
| `UIInventory_BuildItems` (Engineering "build items") `:504` | **D-pad L/R and LB / RB: switch category tab**, A buy; help: centre tab glyph | arrows = graph (tab nodes), RB = Tab stop (not the tab) | LB/RB: **CONFLICT** (`m_strTabNavHelp` shows LB/RB for tabs; ours moves to the next stop and `SwitchCommodityTab` is only reachable from the tab node). D-pad L/R: ok |
| `UIChooseResearch` `:604` (Labs: choose research; also `UIResearchArchives`) | A choose, B, **X: pause the shadow project** (Shadow Chamber, advertised), D-pad: list | | X: LOST (rare). Nothing on the right stick (see 5.1) |
| `UIChooseProject` / `UIChooseClass` / `UIChoosePsiAbility` / `UIResistanceGoods` / `UIResistanceOps` / `UIOfficerTrainingSchool` / `UIViewObjectives` / `UIBlackMarket_Buy` (commodity list recipe) | A buy (gated on afford, `UISimpleCommodityScreen.uc:252`), B, Start | | ok |
| `UIInventory_LootRecovered` `:269` | A, B (continue), D-pad U/D swallowed | | ok |
| `UIPersonnel` family (`:728`; `_Armory`, `_BarMemorial`, `_CovertAction`, `_SquadSelect`, `_BoostSoldier`, `_TrainingCenter`) | **X: flip sort**, D-pad L/R: change sort column, **LB / RB: personnel tabs** (all-staff), A, B; help advertises X and the D-pad | sort stop (`recipe_avenger.cpp:1315-1343`), RB = Tab stop | X: LOST > node (sort headers). LB/RB: CONFLICT (tabs reached by the tab nodes). D-pad L/R: ours |
| `UIRecruitSoldiers` `:94` | A recruit, B | | ok |
| `UIBlackMarket` `:213` | **A: buy**, **X: sell** (`OnSellClicked`), B | entry menu offers both as nodes | X: LOST > node |
| `UIBlackMarket_Sell` `:339` | **X** (sell/confirm) and Enter, D-pad L/R: add / remove quantity; help: adjust glyph | adjust is +/- and arrows | X: LOST > node |
| `UIFacilitySummary` `:205` (Avenger report) | **X: flip sort**, D-pad L/R: column | header nodes | X: LOST > node |
| `UIResearchReport` `:200`, `UIResearchUnlocked` `:141`, `UIRewardsRecap` `:103` | A / B continue | | ok |
| `UIResistanceReport` `:200`, `_ChosenEvents` `:163`, `UICovertActionReport` `:262` | A continue, B (passes) | | ok |
| `UIEndGameStats` `:534`, `UIBarMemorial_Details` `:436` | **LB / RB and D-pad L/R: back / continue pages** (EndGame), memorial: X epitaph, Y pool (advertised, swallowed) | RB = Tab | LB/RB: CONFLICT (EndGame, `UIEndGameStats.uc:534`). Memorial X / Y: LOST > not offered |

### 3.4 Geoscape, alerts, missions, covert, councils

| Screen | Game answers / help bar advertises | Ours | Verdict |
|---|---|---|---|
| `UIStrategyMap` `:1613` (geoscape tray) | **Y: Dark Events** (`ShowDarkEventsButton`), **L3: Chosen info**, **Back: ResNet toggle**, **R3: look at Avenger**, LB / RB: `Navigator.Next/Prev`, A on the parked site (via `UIStrategyMap_MissionIcon.uc:230`), Enter / Space: scan. Help: Back, Look at Avenger (R3), Chosen info (L3), ResNet (Back) | Y = Space = `geoscape: pad details`. Dark Events / Chosen / ResNet are HUD-stop nodes (Tab). Both sticks zeroed (globe pan lost by design; the tray replaces it), R-stick = scanner. L3, R3, Back pass | Y: CONFLICT > node (documented in `input-map.md:228-229`). LB/RB: CONFLICT (they drive the game's HUD focus, ours is the stop change). L3, R3, Back: ok. Sticks: LOST by design. |
| `UIMission` blade `:812` (+14 subclasses; `_GPIntelOptions` `:373`, `_AlienFacility` `:205`, `_Council` `:99`) | **A: confirm** (ConfirmButton / Button1), B: back out, **L3: sitrep info**; `_GPIntelOptions` **X: take mission**; B on `_AlienFacility` clicks Button2 | blade recipe: buttons as nodes; L3 passes | X (GPIntelOptions): LOST > node. L3: ok |
| `UISkyrangerArrives` `:178` | A launch, B | | ok |
| `UIAlert` `:5587` (118 variants) | A (variant gates), B (ScanComplete etc.), **X: "tell me more" (`eAlert_Objective`) / confirm (promotion)** | button verbs carry `TellMeMore` / `OnConfirmClicked` (`recipe_strategy.cpp:3004-3057`) | X: LOST > node |
| `UIFactionPopup`, `UIChosenFragmentRecovered`, `UIChosenLevelUp`, `UIChosenEncountered`, `UISoldierCaptured`, `UIChosenReveal`, `UIAbilityPopup`, `UISoldierBondAlert`, `UIUFOAttack`, `UISitRepInformation`, `UICombatLose`, `UIProgressDialogue`, `UIReconnectController` | A, B (continue / cancel) | popup recipe | ok |
| `UIAdventOperations` `:441` (dark events) | **X: reveal**, **Y: flip pending / active** (advertised Y glyph), B | choices carry `kCmdButtonY` / `kCmdButtonB` (`recipe_strategy.cpp:2863-2877`) | X: LOST > node. Y: CONFLICT > node |
| `UICovertActions` `:1036` | **X: confirm action**, **Y: edit soldier loadout** (advertised Y glyph), A, B | X = Backspace secondary on every node, calls the screen's X (`recipe_strategy.cpp:3918-3945`, NS-096); Y: Space on a slot with an EDIT is the edit (`:3895-3906`) | X: ok. Y: CONFLICT, fixed by the slot hack (outside slots, Y is a tooltip) |
| `UIStrategyPolicy` `:1234` (resistance orders) | **X: remove card**, **Y: change faction filter** (advertised), A, D-pad | X = secondary (`recipe_strategy.cpp:4504-4512`); Y = Space | X: ok. Y: **CONFLICT** and LOST (no filter node) |
| `UIChosenInfo` `:337` | A / B continue, D-pad / L-stick U/D: previous / next Chosen | arrows = graph | ok |
| `UISoldierBondScreen` `:553`, `UISoldierBondConfirmScreen` `:250` | **X: switch soldier** (advertised), L3: flip sort, RB / LB soldier, D-pad L/R: column, right-stick rotate | X: OnAdjust cycle (`recipe_strategy.cpp:5498`); chord for bumpers | X: ok. LB/RB: CONFLICT (chord). L3: ok. Right stick: LOST |

### 3.5 TLE (Legacy Pack) screens

| Screen | Game answers / help bar advertises | Ours | Verdict |
|---|---|---|---|
| `UITLE_LadderModeMenu` `:226` | **X: delete save** (`HasLadderSave`), **Y: soldier info** (advertised), R3, A | X = secondary where set; Y = Space | Y: CONFLICT. X: check recipe (`recipe_tle.cpp`) |
| `UITLE_LadderDifficulty` `:99` | **X: confirm**, Start | | X: LOST > node (Start passes) |
| `UITLEUnitStats` `:463` | **LB / RB and D-pad / stick L/R: previous / next soldier** (advertised) | the recipe makes Left/Right step soldiers; RB = Tab | LB/RB: CONFLICT |
| `UITLE_SkirmishModeMenu` `:190`, `UITLE_ChallengeModeMenu` `:591` | A, B, D-pad U/D | | ok |
| `UILadderSoldierInfo` `:615` | **LB / RB**: back / continue, **Y: soldier info** (advertised), A | | LB/RB: CONFLICT. Y: CONFLICT |
| `UILadderUpgradeScreen` `:274`, `UITLELadderMedalProgressScreen` `:128`, `UITLELadderMedalScreen` `:156`, `UITLELadderEndScreen` `:113`, `UIChallengeModeEventNotify` `:316` | A, B | | ok (Y soldier info is advertised on medal and end screens, `UITLELadderMedalScreen`, `UITLELadderEndScreen`: Y CONFLICT) |
| `UIChallengePostScreen` `:301` | A continue, **X: leaderboard** (advertised; networked, not covered) | | X: LOST (out of scope) |

Count: 98 distinct `UI*` class names appear in section 3 (the `UIFacility` family is 18 subclasses,
`UIMission` 15 including the base, `UIPersonnel` 11, the commodity family about 20, and each is one row
where the pad behaviour is the same). Per-class OnUnrealCommand lines were extracted by script, so a
`case` written in an unusual form could hide a code; the rows above were re-checked by hand for the
journey screens only.

## 4. Top issues, ranked

Ranked by (how often a pad player hits the screen) x (what is lost). "Forward" below means the
secondary / node hands the screen its own pad code with the selection set first, as the covert actions
launch (`recipe_strategy.cpp:3918-3945`) and the save screen's delete (`recipe_shell.cpp:975-1000`) do,
through `GameUI::SendScreenCommand` and the `kCmd*` codes (`game_ui_core.h:176-203`, bumpers act on the
PRESS phase).

1. **(Built as NS-110.) Squad select: X, LT, RT are the game's launch, Manage Equipment and Boost, and they are dead
   keys on the screen the player uses every mission.** Game: `UISquadSelect.OnUnrealCommand`
   (`UISquadSelect.uc:1667`): X -> `OnNextSquad` or `OnLaunchMission` (`:1746-1754`), LT ->
   `OnManageEquipmentPressed` and RT -> `OnBoostSoldier` (`:1702-1706`), Y -> `OnBuildItems`
   (`:1728-1731`). Ours: the verbs are nodes of the `actions` stop (`recipe_strategy.cpp:601-632`), reached
   by Tab then A; X / LT / RT / Y do nothing (Y reads a tooltip on a card). Fix shape: card nodes get
   an `OnSecondary` that forwards `kCmdButtonX` (the game's own gate then picks launch or next
   squad, as covert actions do); LT / RT forward 332 / 333 once they are not hidden on this recipe
   (issue 2); Y forwards `kCmdButtonY` through a per-recipe override of "Y = tooltip" (the cards have
   no Y verb of ours, so nothing is displaced).
2. **The Menu layer hides LT, RT and the right stick on every menu although only Settings and the
   Geoscape use them.** Mask: `gamepad.cpp:137-138,149-152,269-312`. Game uses: LT / RT in squad select
   (`UISquadSelect.uc:1702-1706`), armory loadout strip (`UIArmory_Loadout.uc:254-272`), event queue reorder
   (`UIEventQueue.uc:253-260`, help `UIFacility_ProvingGround.uc:85-91`), character pool export (`UICharacterPool.uc:460`);
   right stick in the whole armory family (`UIMouseGuard_RotatePawn.uc:107-127`). Fix shape: build
   the hide mask per recipe, not per layer (a recipe declares which of LT / RT / right stick it
   claims; the rest stay the game's), and forward bumpers / triggers through `OnUnrealCommand` with
   the selection set first when a recipe opts in.
3. **LB / RB: the game's advertised tab or page change is replaced by our stop change** on
   Engineering's build items (`UIInventory_BuildItems.uc:504`, help `:99`), personnel
   (`UIPersonnel.uc:728`), armory family and customize (soldier cycle, only behind the LT chord),
   `UIEndGameStats.uc:534`, `UITLEHub.uc:115`, `UITLEUnitStats.uc:463`, `UILadderSoldierInfo.uc:615`.
   Fix shape: where a recipe has a tab strip (build items, personnel, end-game pages), RB / LB move
   the TAB (`SwitchCommodityTab`, `SwitchPersonnelTab` already exist) instead of stops, or forward
   `kCmdBumperLeft/Right` to the screen; keep Tab for stops. The armory chord stays but the help
   page should say it (the game's help bar shows bare LB/RB).
   **Update 2026-11-06 (NS-125): Engineering's build items now follow the game** - on the pad, RB / LB
   forward the game's own `kCmdBumperRight / Left` to the screen (its clamp, no wrap) and the focus
   lands on the new category's first row; the keyboard keeps Tab for stops. The other screens of this
   issue are unchanged.
4. **Y is a tooltip where the game advertises a verb on Y**: Resistance Orders filter
   (`UIStrategyPolicy.uc:1234`, no node at all), Character Pool create / delete
   (`UICharacterPool.uc:418`), TLE soldier info (`UITLE_LadderModeMenu.uc:226`, `UILadderSoldierInfo.uc:615`),
   Dark Events flip and mission summary poster (both have nodes). Fix shape: a per-recipe Y forward (the
   same hook as issue 1); the tooltip moves to a free button (Back is not free: it is the game's; L3 is
   the game's; so use LT + Y, free in the Menu layer).
5. **Settings and the options screen's own pad scheme.** The game advertises X = Save and Exit and has
   no bumper tab keys (`UIOptionsPCScreen.uc:1327-1470`; its pad tab route is D-pad Up / Down on the
   category column, `:3002-3036`). Ours: X hidden and unused; LT / RT = PageUp / PageDown claimed
   (`menu_navigator.cpp:1558-1561`). The user's wish (RB / LB switch tabs) is a mod design, not game
   parity. Fix shape: for the Settings recipe only, map RB / LB to PageUp / PageDown (the claims exist)
   and let X forward `kCmdButtonX` (`SaveAndExit`) behind a confirm, since X is the game's own
   advertised save.
6. **Verbs with no recipe node and no forward** (true LOST): Promotion "make poster"
   (`UIArmory_Promotion.uc:745`), Shadow Chamber "pause project" (`UIChooseResearch.uc:604`), the
   Proving Ground queue edit / reorder / remove (`UIFacility_ProvingGround.uc:395`,
   `UIEventQueue.uc:238`), facility placement mode (`UIBuildFacilities.uc:220`, no recipe, X cancels or
   removes), memorial epitaph / pool (`UIBarMemorial_Details.uc:436`). Fix shape: nodes via
   `InvokeScreenVerb` as the squad verbs do; the queue needs a small recipe.
7. **Sticks are zeroed on the Geoscape**: globe pan and zoom are lost by design (`input-map.md`, the tray
   replaces them); noted for completeness, not a fault.

Reference of what already works as the template: Save / Load delete (X forward), covert actions
launch (X forward, `LaunchCovertAction`), photo review (A / X / Y / LB / RB, `game_ui_avenger.cpp:1810-1814`),
bumper forwarding for the soldier cycle (`game_ui_strategy.cpp:1914-1930`).

## 5. Notes for the user's examples

### 5.1 Research and build lists, right stick

What the game does on a pad:

- **Right stick: nothing.** No `UIInventory`, `UISimpleCommodityScreen`, `UIChooseResearch`,
  `UIChooseFacility`, `UIBuildFacilities` or `UIItemCard` handler answers `FXS_VIRTUAL_RSTICK_*`
  (grep over `XComGame/Classes/UI*.uc` finds the code only in `UIMouseGuard_RotatePawn.uc:122-125`).
  The details card is Flash; `UIScreen.AnimateScroll` / `ClearScroll` (`UIScreen.uc`, the "Override
  the panel versions, to batch these" block) autoscroll overlong text with no input. So a right-stick
  scroll of the details would be a mod invention, not parity, and it conflicts with nothing in the
  game (the sticks are free on these screens), only with our own right-stick PageUp / PageDown
  mapping, which is unclaimed there.
- **Left stick / D-pad Up-Down: the list** (`UINavigator.uc:119-176`). A buys / chooses
  (`UISimpleCommodityScreen.uc:252`, `OnPurchaseClicked`), B backs out, Start pauses.
- **Build items (Engineering)**: D-pad Left / Right AND LB / RB switch the category tab
  (`UIInventory_BuildItems.uc:504`; bumpers are clamped at the ends, D-pad wraps); help bar centre
  line carries the LB/RB glyph (`:99`). This is the one list screen where the game's advertised
  bumpers conflict with our Tab.
- **Research (`UIChooseResearch`)**: no bumpers, no triggers; X only for the Shadow Chamber's active
  project.
- **Choose facility (`UIChooseFacility`)**: D-pad / left stick Left and Right are swallowed
  (`:360`, `bHandled = true`); the help bar shows Select only when the facility is buildable.
- **Facility placement (`UIBuildFacilities`)**: A confirms, X cancels or removes, D-pad moves the
  grid (`m_kFacilityGrid.Navigator`).

What ours does: the list is a vertical graph (arrows); A = Enter; RB = next stop (the card / details
stop is a stop, which is the "RB moves focus into a details section" the user wants to avoid). To get
right-stick scroll without touching the game: `GameUI` would read the card text through the companion
(already done for the commodity list, `X2AccessCommodityReader`) and the Menu layer's right-stick
PageUp / PageDown (`gamepad.cpp:149-152`) becomes a claim on the commodity recipe that pages the
card's words, with the stick left hidden only on those recipes.

### 5.2 Options tabs on RB / LB

What the game does on a pad: nothing with the bumpers. `UIOptionsPCScreen.OnUnrealCommand`
(`UIOptionsPCScreen.uc:1327-1470`) has no `BUMPER` case (the file contains none). The pad's tab
route is a two-level scheme: `AttentionType` is `COAT_CATEGORIES` or `COAT_DETAILS` (`:191-192`);
in categories D-pad Up / Down step the tab (`OnUDPadUp/Down` -> `SetSelectedTab`, `:3002-3036`),
A enters the list (`OnAdvanceButtonPressed`, `:2967`, which also sets the list index), B leaves a
level (`GoBack`, `:2935-2965`), and in details D-pad Left / Right adjust sliders and toggles (help
bar glyphs, `:1161-1171`). The keyboard has PageUp / PageDn on the tab (`:1372-1382`). The extras:
X save and exit (`:1387`), Back / Select restore graphics (`:1422`), R3 GPU auto-detect (Graphics tab,
`:1415`), L3 credits (`:1409`), Y reset (`:1393` (console builds only).

What ours does: LT / RT = PageUp / PageDown, claimed (`menu_navigator.cpp:1558-1561`, `OnTabPage`
`:1342`), which is the same call the game's own keyboard keys make, and the game never sees the
press. RB / LB = Tab / Shift+Tab (section change). So the pad can already change tabs, on the
triggers; RB / LB would be a mod mapping (Civ VI style) and needs a per-recipe override because the
layer table is static per layer (`gamepad.cpp:137-165`): the Settings recipe claims F-keys or
PageUp / PageDown, and `RB` / `LB` in the Menu layer must send those instead of Tab / Shift+Tab there.
The Settings screen sets `bAllowAllInput` (`UIOptionsPCScreen.uc:927`, cleared `:2919`), which is why keyboard keys
reach it in controller mode at all (`input-map.md`, "The game has two input modes").
