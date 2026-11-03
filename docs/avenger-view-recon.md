# The Avenger — recon

Status: **recon only, nothing built.** Script recon against
`SDK/Development/SrcOrig/XComGame/Classes/`, live recon 2026-08-20 against a
running campaign through the dev harness (`/status`, `/gui`, `/props`,
`/input`, `/screenshot`).

⚠ The live session used for this pass is **very early**: the campaign is at the
`T0_M1_WelcomeToLabs` step (right after Gatecrasher). Three consequences the
reader must keep in mind — everything marked *[not seen live]* below is hidden
by tutorial gates in that save, not missing from the game:

- the resource strip is hidden entirely (`ShowResources` requires
  `T0_M4_ReturnToAvenger` completed),
- the event queue and the objectives list had nothing to show,
- `Escape` out of the Commander's Quarters is a **deliberate no-op**
  (`UIFacility_CIC.OnCancel` returns without calling super until
  `T0_M1_WelcomeToLabs` is complete) — measured live, see §6.

A second recon pass on a mid-campaign save is needed before building; §9 lists
exactly what it has to answer.

---

## 1. What it is

The Avenger is the strategy layer's home. It is **not one screen** — it is a
persistent HUD with two nested views under it, and the player moves between
them constantly:

| Layer | Class | What it is |
|---|---|---|
| persistent HUD | `UIAvengerHUD` | never leaves; resources, shortcuts, to-do, events, objectives, nav help |
| zoomed-out | `UIFacilityGrid` | the "ant farm" cutaway — 19 room slots seen side-on |
| zoomed-in | `UIFacility` + 22 subclasses | one room's interior, with its staff slots and actions |

Live screen stack, top first (2026-08-20, standing in the Commander's Quarters):

```
0 UIFacility_CIC    0x279 inited focused visible
1 UIFacilityGrid    0x019 inited
2 UIAvengerHUD      0x239 inited visible
3 UIEventNotices    0x219 inited
```

`UIFacility_CIC` declares `InputState = eInputState_Evaluate`, so unhandled
input falls **down** the stack to the grid and then to the HUD. That is why the
HUD's `1`–`6` shortcuts still work while the player is inside a room, and it is
the mechanism any layer of ours has to coexist with.

`UIFacilityGrid` stays on the stack, inited but **not visible**, while a room is
open. It is not re-created per visit.

---

## 2. The persistent HUD — `UIAvengerHUD`

46 panels live. Ten children, and the readability story differs for each. The
short version: **the two most information-dense widgets on this screen — the
shortcut bar and the to-do strip — retain everything in script properties**,
which is the opposite of what tactical taught us to expect.

### 2.1 Screen header — `UIX2ScreenHeader` ✅ retained

`LocationField` / `RoomField`, live `"МСТИТЕЛЬ"` / `"Каюта шефа"`. Set through
`SetText`, which stores before piping to Flash. Shown top-left. Inside a room it
carries the facility's `DisplayName`; on `UIFacilitySummary` it carries that
screen's title instead.

### 2.2 Resource strip — `UIX2ResourceHeader` ⛔ write-only — ✅ BUILT

Built 2026-09-03 off the Flash capture; the rules it earned are
`surfaces/avenger.md` §Resource strip. What follows is the measurement.

`AddResource(label, data)` is `MC.BeginFunctionOp("addResource")` and retains
**nothing** — the tactical-HUD pattern exactly, and `bIsNavigable = false` on
top, so the widget tree has neither the words nor a way in. A grep over all of
`SrcOrig` finds `UIX2ResourceHeader` named in exactly **two files**
(`UIAvengerHUD.uc` and its own), so this is ONE widget with ONE owner: there is
no second resource strip anywhere in the game, and the geoscape reuses this one.

The values are re-derivable in script — every one comes from
`UIUtilities_Strategy.GetResource` or `XComGameState_HeadquartersXCom` — but
re-deriving them also means mirroring the per-screen switch below, so the build
took the capture instead.

What makes this one interesting is that **the strip's contents are
context-dependent** — `UpdateResources()` switches on
`ScreenStack.GetCurrentScreen().Class`. A sighted player does not see a fixed
resource bar; they see the subset relevant to where they are.

⚠ **CORRECTED 2026-09-03: this table was missing seven of the twenty classes.**
The earlier pass listed only the branches it expected; the switch is
`UIAvengerHUD.uc:118-241` and these are all of it:

| Screen | Shown |
|---|---|
| `UIFacilityGrid` (the default) | monthly income, supplies, intel, elerium, alloys, scientists, engineers, contacts, power — plus unstaffed-engineer icons |
| `UIStrategyMap` | same minus power, minus staff icons |
| `UIBlackMarket_Buy` | income, supplies, intel, elerium, alloys, sci, eng |
| `UIBlackMarket_Sell` | income, supplies |
| `UIResistanceGoods` | income, supplies, sci, eng |
| `UIAdventOperations` | income, supplies, intel |
| `UIChooseProject` | income, supplies, cores, elerium, alloys, eng |
| `UIOfficerTrainingSchool` / `UIRecruitSoldiers` | income, supplies |
| `UIBuildFacilities` / `UIChooseFacility` | income, supplies, **power** |
| `UIFacilityUpgrade` / `UIChooseUpgrade` | income, supplies, elerium, alloys, power |
| `UIInventory_BuildItems` | income, supplies, elerium, alloys, eng |
| `UIChooseResearch` | intel, elerium, alloys, sci, eng |
| `UIFacility_Labs` | scientists only |
| `UIFacility_PowerGenerator` | power only |
| `UIFacility_ResistanceComms` | contacts only |
| `UIAlert` with `eAlertName == eAlert_Contact` | intel |
| `UIAlert` with `eAlertName == eAlert_Outpost` | supplies |
| `UICovertActions` | supplies, intel, alloys, elerium |
| everything else | **hidden** |

⚠ Note what the corrected table does to the COMMODITY family: the commodity
recipe covers nineteen classes, and only six of them draw a strip. The other
thirteen — `UIResearchArchives`, `UIViewObjectives`, `UIChooseClass` and the
rest — fall to `default:` and hide it. "Commodity screens get resources" would
have been wrong.

**Two gates sit on top of the switch**, and both hide the strip regardless of
which branch ran: `ShowResources()` no-ops until `T0_M4_ReturnToAvenger` is
complete (which is why the 2026-08-20 pass never saw the strip at all), and
`UIStrategyMap.UpdateResourceBar()` hides it while `m_eUIState == eSMS_Flight`.
The observable result of both is `ResourceContainer.bIsVisible`.

**Who repaints it**: `UIStrategyScreenListener.RealizeResourceHeader()` on
EVERY strategy screen's `OnInit` and `OnReceiveFocus`, plus about twenty ad-hoc
call sites that refresh after a transaction (buying, staffing, contacting a
region, covert-action costs). It is therefore never painted on a timer — a
screen the player sits on keeps the strip it was drawn with.

Colour carries meaning and is lost to us as colour: supplies/income go
`eUIState_Bad` when negative, contacts go Warning at ≤2 free and Bad at 0 free,
power goes Green/Yellow/Red off `XComHQ.PowerState`. Those are the states a
readout has to say in words.

⚠ `UpdateScientistScore` and `UpdateEngineerScore` compute
`bBonusActive = (NumSci > XComHQ.GetNumberOfScientists())` — a value against
itself — so it is always false and sci/eng never take the Good tint. A Firaxis
bug, affecting colour only; do not go looking for the state that produces it.

Two exact forms worth copying rather than reinventing: monthly income prints as
a signed parenthesised value (`(+§40)`), and contacts and power both print as
`current/total`.

### 2.3 Room shortcut bar — `UIAvengerShortcuts` ✅ fully retained — ✅ BUILT

Built 2026-09-03 as a stop of the ant farm's ambient recipe (`surfaces/avenger.md` §Avenger HUD
layer): the CATEGORY buttons plus the nav help's hologlobe, activated through `SelectCategory`
and `HotlinkToGeoscape`. The messages under each category are the room's submenu and belong to
the room recipe.

The row of buttons along the bottom. This is the game's own primary navigation
and **all of it is readable**. Live:

```
Categories[0] ИССЛЕДОВАТЕЛЬСКИЙ ОТСЕК  bAlert=true   HotLinkRef=404
    "Показать ученых"     — Показать список ученых
    "Новое исследование"  — Выбрать новое научное исследование
Categories[1] ИНЖЕНЕРНЫЙ ОТСЕК         bAlert=false  HotLinkRef=408   (0 messages)
Categories[2] ОРУЖЕЙНАЯ                bAlert=true   HotLinkRef=405
    "Мемориал" / "Вербовать" / "Бойцы"
Categories[3] ШТАБ                     bAlert=false  HotLinkRef=402
    "Архивы проекта XCOM"
Categories[4] ЗАЛ ТЕНЕЙ                bAlert=false  HotLinkRef=0     (hidden — not built)
CurrentCategory = 3
```

Each `UIAvengerShortcutMessage` carries `Label`, `Description` (the tooltip
text), `Urgency` (Low/Medium/High → plain / Warning / Bad colouring on the list
item), `bDisabled` and `HotLinkRef`. Each category carries `bAlert`, which is
`FacilityState.NeedsAttention()` — that is the "!" badge a sighted player sees
on the button.

`CurrentCategory` is which room the player is physically in (−1 = none, e.g. on
the geoscape). `InRoomCurrentShortcutTabHighlightIndex` is which tab is
highlighted; the two differ only on controller.

The Shadow Chamber button is hidden until the facility exists
(`ShouldShowCurrentCategory`), which is why it read `inited` but not `visible`.

### 2.4 To-do strip — `UIToDoWidget` ✅ fully retained — ✅ BUILT

Built 2026-09-03 as a stop of the ant farm's ambient recipe: one context per drawn icon, one
button per message, the description on Space, the hotlink on Enter through the game's own
hover-then-click (`OnCategoryMouseEvent` + `OnListItemCallback`). The staleness gate below is
moot for that recipe, which lives exactly where `UpdateCategories` runs.

The small icon row. This is the closest thing the game has to a
"what should I do next" list, and it is **the single highest-value surface on
this screen for a blind player** — because it is already the answer to the
question, pre-computed by the game.

Ten category labels ship, nine are wired:

```
0 Исследовательский отсек   5 Персонал
1 Инженерный отсек          6 Зона испытаний
2 Энергия                   7 Состояние солдата
3 Сопротивление             8 Взаимосвязь солдат
4 Доход                     (9 Секретные задания — label only, no Categories entry)
```

Live, exactly two categories were non-empty:

```
[0] Research  { Label="НЕТ АКТИВНОГО ИССЛЕДОВАНИЯ",
                Description="В настоящее время исследование не проводится…",
                Urgency=2 (High), OnItemClicked=ChooseResearchHotlink }
[7] SoldierStatus { Label="ПОВЫШЕНИЕ: Нов. Jane Kelly",
                Description="Нов. Jane Kelly может получить повышение…",
                Urgency=0 (Low),  OnItemClicked=PromoteSoldierHotlink }
```

A sighted player sees this as two coloured glyphs (red = High) and must hover
each to read the list. Every message carries a working hotlink delegate, so it
is also an **action** surface, not just a report.

⚠ One gate that will bite: `UpdateCategories()` runs only through
`ShouldUpdateCategories`, which fires **when `UIFacilityGrid` is the current
screen and visible**. Inside a room the data is whatever it was when the player
last stood on the grid. Anything of ours that speaks the to-do list either has
to accept that staleness (which matches what the sighted player's icons show —
they are stale too) or call `UpdateCategories()` itself.

### 2.5 Event queue — `UIEventQueue` ✅ RETAINED after all (corrected 2026-08-21) — ✅ BUILT

Built 2026-09-03 as a stop of the ant farm's ambient recipe: the rows the list holds (which
is the collapsed one-or-two unless expanded), the expand/collapse button when drawn, and the
date/time — the one Flash push on this HUD (`RefreshDateTime`), read off the queue's cache
index by name.

⚠️ **This section said "not retained on the widget" and was wrong.** Measured
live 2026-08-21 with `/gui depth=4 screen=UIAvengerHUD`, the row widget carries
its words directly:

```
UIEventQueue_ListItem  Title="ТЕХНОЛОГИЯ: Гибридные материалы"
                       daysLabel="дн."  DaysValue="3"
                       ImagePath="img:///UILibrary_Common.UIEvent_science"
```

So the ship's queue — what is being researched, built or trained and how long is
left — is a plain widget read, not a `GetEvents()` re-query. The paragraph below
describes the SOURCE of that data and still holds; only the retention claim was
wrong.

The timeline of pending projects, bottom-right. Fed
`array<HQEvent>` by `UIAvengerHUD.ShowEventQueue()` →
`XGMissionControlUI.UpdateEvents()` → `XComHQ.GetEvents()`. The widget keeps
only `bIsExpanded`; the data is not stored. But `GetEvents` is a plain script
call any companion function can repeat, and `HQEvent` is a good struct:

```
Data, Hours, Title, DayLabel, DayValue, ImagePath,
FacilityHotLinkRef, ActionRef, bActionEvent
```

sorted soonest-first. Eleven contributors: orders, soldiers, research, proving
ground, items, facilities, room clearing, facility upgrades, psi training,
resistance, covert actions.

Two visibility rules matter for parity: **the queue is hidden entirely inside a
room** (`UIFacility.InitScreen` calls `HideEventQueue()`), and when collapsed it
shows only **one** event (two if a covert action is pending) — the expand button
is the only way a sighted player sees the rest, and it is mouse-only.

### 2.6 Objectives — `UIObjectiveList` *[not seen live]* — ✅ BUILT

Read natively by `objective_reader.cpp` (Ctrl+X) since the tactical work, and since 2026-09-03
also a stop of the ant farm's ambient recipe — dark events under their own heading — through
the same composers, so the key and the stop cannot disagree.

Same class the tactical HUD uses; per CLAUDE.md its `UIObjectiveListItem.Data`
(`ObjectiveDisplayInfo.DisplayLabel`) is readable. Sourced from
`XComGameState_ObjectivesList`. The full screen behind it is `UIViewObjectives`,
reachable from the Commander's Quarters shortcut submenu, which lists main and
sub objectives with in-progress/completed state.

### 2.7 Nav help — `UINavigationHelp`

The hint strip. Live labels: `m_strBackButtonLabel="НАЗАД"`,
`m_strGeoscapeLabel="МОСТИК"`. On mouse+keyboard the geoscape entry renders as
an **icon button only** (`AddGeoscapeButton` takes the `Movie.IsMouseActive()`
branch and pushes `eButtonIconPC_Hologlobe`); the word "МОСТИК" is the
controller-branch label. Its tooltip resolves the real binding through
`FindAbilityKey(..., eABC_Geoscape, ..., eKC_Avenger)` — i.e. `%KEY:ONE%`.

### 2.8 Unstaffed-staff icons — `UIAvengerHUD.StaffIcons`

A list of `UIStaffIcon`s under the resource strip, one per **unstaffed
engineer** (`XComHQ.GetUnstaffedEngineers()`). The scientist loop is present but
commented out in shipped source, so scientists never appear here. Clicking one
opens the engineer personnel list.

### 2.9 Crew status indicators — `UIAvengerHUD_SoldierStatusIndicatorContainer`

Floating icons anchored to crew **pawns walking around the ship**: a bond icon
when two soldiers may bond, a trait icon when a soldier has an
`AlertTraits` entry. Anchored in 3D, so they move and can be off-camera —
structurally the same problem as tactical world messages. Source is
`XComHQ.Crew` + `Unit.HasSoldierBondAvailable`, fully script-readable; the
widget itself holds only pawn pointers.

### 2.10 `UIAvengerLinks` — dead code

Spawned, `LabelBridgeButton="МОСТИК"`, and **the entire body is commented out**
("Commenting this out per Jake on 4/16/2015"). It draws nothing and does
nothing. Ignore it.

---

## 3. The ant farm — `UIFacilityGrid`

134 panels: 19 `UIFacilityGrid_FacilityOverlay`s, each with an Upgrade /
Remove / Cancel button and a staff-icon list.

### 3.1 The layout is fixed and hardcoded

`InitializeNavigationGrid()` spells out the whole adjacency graph. Seven fixed
rooms around a 3×4 buildable core:

```
        [0] Commander's Quarters   [15] CIC        [2] Armory
        [16] Living Quarters
  [1] Power Core     ┌ 3  4  5 ┐                   [18] Memorial
                     │ 6  7  8 │
                     │ 9 10 11 │                   [17] Engineering
                     └12 13 14 ┘
```

(indices are into `FacilityOverlays`, sorted by `RoomMapIndex`). The graph
includes diagonals — `AddNavTargetDiagUpRight` and friends — so the game itself
already models this as a spatial map with eight directions, not a list.

The game state carries the same thing independently:
`XComGameState_HeadquartersRoom` has `MapIndex`, `GridRow` and
`AdjacentRooms`. **Two independent sources for the same adjacency** — worth
knowing before we invent a third.

### 3.2 What each room tile shows a sighted player

`UpdateData()` dispatches on the room's condition, and each branch fills a
`TUIRoomData`:

| Condition | Title | Status line | Other |
|---|---|---|---|
| tutorial-locked | — | — | greyed, locked |
| under construction | facility name | **time remaining**, or "PAUSED" in red | orange border, construction flag |
| core facility | facility name *(hover only)* | queue message *(hover only)* | staff icons |
| built facility | facility name *(hover only)* | queue message *(hover only)* | staff icons; **orange border + highlight when `NeedsAttention()`** |
| clearing | — | time remaining | |
| locked (needs excavation) | — | "РАСЧИСТИТЕ СОСЕДНИЙ ОТСЕК, ЧТОБЫ РАЗБЛОКИРОВАТЬ" | |
| special feature | feature name (alien machinery, reinforced bulkhead, exposed/shielded power cell, alien debris) | | |
| empty | "ПУСТО" *(hover only)*, "ПОСТРОИТЬ ОТСЕК" in build mode | | green border |

⚠ **The room's name is drawn only while the mouse is over it.** `kData.strTitle`
is set inside `if( bIsFocused )` in every non-construction branch. What is
*always* drawn is the border colour, the staff icons, and — for a room under
construction or being cleared — the countdown.

So the at-a-glance information a sighted player gets from the ant farm is:
**which rooms need attention (orange), which have empty staff slots (icons),
what is building and how long is left.** Names require hovering, one room at a
time. That is a lower bar than it first appears, and it is the bar parity is
measured against.

### 3.3 Readability

`Label`, `Status`, `Queue`, `bUnderConstruction`, `m_bClearing`, `bLocked` are
**retained script vars** on the overlay, written by `SetLabel`/`SetStatus` under
a dirty check before the Flash op — so the retained value is exactly what Flash
was last told. Live, `Label` and `Status` both read `""`, which is correct and
informative: this session had never hovered that room while the grid was up.

That is the trap. The widget holds **the words the game actually showed**, which
is normally what our rules want — but here "showed" means "showed on hover", so
for 18 of 19 rooms it holds nothing. The words themselves are one script hop
away (`Room.GetFacility().GetMyTemplate().DisplayName`,
`Facility.GetQueueMessage()`, `Facility.GetStatusMessage()`,
`FacilityProject.GetCurrentNumHoursRemaining()`), so the companion supplies
them and the widget supplies structure and selection — the same division
tactical settled on.

### 3.4 Staff icons per room

`GetStaffIconData(Facility)` walks `Facility.StaffSlots` and emits an
`EUIStaffIconType` per slot — filled slots get the occupant's type
(soldier / engineer / scientist / …), empty slots get an "empty" variant. This
is the always-visible signal, and it is the one that answers "where can I put
this engineer".

---

## 4. Inside a room — `UIFacility` and its 22 subclasses

`RealizeFacility()` sets the header and builds the staff container; subclasses
add their own controls.

- **Staff slots** — `UIFacilityStaffContainer` → `UIStaffSlot` per slot. The
  widget's `Update()` is a pure Flash pipe, but every string comes from
  `XComGameState_StaffSlot`: `GetNameDisplayString()`,
  `GetBonusDisplayString()`, `GetUnitTypeImage()`, `IsUnitAvailableForThisSlot()`,
  `IsLocked()`. The slot's `StaffSlotRef` is on the widget, so this reads
  *the screen's own* state object — no re-lookup.
- **Room function buttons** — `UIRoomContainer`, one per facility that has extra
  verbs. Only six facilities have any: Academy ("View Unlocks"), Bar/Memorial
  ("Obituaries"), Covert Actions ("View Actions"), Living Quarters
  ("Personnel"), Proving Ground ("Start Project"), Training Center
  ("Train Abilities").
- **Upgrade button** — bottom-right, shown when `CanUpgrade()` or
  `HasBeenUpgraded()`.
- **Research progress bar** (`UIFacility_ResearchProgress`), **covert ops
  status** (`UIFacility_CovertOpsStatus`) on the facilities that have them.

The Commander's Quarters (`UIFacility_CIC`) has **no staff slots and no room
buttons** — live it was 2 panels total. Its content is reached entirely through
the shortcut submenu (Objectives, Avenger Report, XCOM Archives, Daily
Challenge, Resistance Orders).

**`UIFacilitySummary`** — the "Avenger Report" (`m_strFacilitySummary`,
`Состояние "Мстителя"`) — is the one screen that presents everything at once: a
sortable table over all facilities with columns **name (+ upkeep cost) / staff
slot 1 / staff slot 2 / power / construction date / status / queue**, sortable
by name, staff, power, construction date or status. For a blind player this is
almost certainly a better entry point into the ship than the ant farm is, and it
already exists.

---

## 5. The vanilla keyboard map

Measured from source; the `eKC_Avenger` binding context makes 1–6 rebindable
through the Controls screen.

| Key | Action | Where handled |
|---|---|---|
| `1` | jump to the geoscape (bridge) | `UIAvengerShortcuts.OnUnrealCommand` → `NavHelp.HotlinkToGeoscape()` |
| `2` | Research | `SelectCategory(0)` |
| `3` | Engineering | `SelectCategory(1)` |
| `4` | Barracks / Armory | `SelectCategory(2)` |
| `5` | Commander's Quarters | `SelectCategory(3)` |
| `6` | Shadow Chamber | `SelectCategory(4)` |
| `Escape` | leave the room to the grid | `UIFacility.OnUnrealCommand` → `OnCancel` |
| `F2`–`F4` | activate staff slot 0–2 | `UIFacilityStaffContainer.OnUnrealCommand` |
| `Enter` / `Space` | enter the focused room | `UIFacilityGrid_FacilityOverlay.OnUnrealCommand` |
| right mouse | pause menu (on the grid) / back (in a room) | |

On mouse+keyboard `SelectCategory` fires **immediately** — the two-step
"highlight, then confirm" is the `ISCONTROLLERACTIVE` branch only.

---

## 6. Where the keyboard dead-ends

Six gaps, and they are the shape of the problem. The first two turn out to be
**one** gap with **one** fix — see §6.1.

1. **The ant farm has no keyboard spatial navigation.**
   `UIFacilityGrid.InitScreen` calls `InitializeNavigationGrid()` and sets
   `Navigator.OnlyUsesNavTargets = true` **only** `if( ISCONTROLLERACTIVE )`.
   The whole eight-direction adjacency graph in §3.1 is dead code on
   mouse+keyboard.
2. **Room names are mouse-only.** `strTitle` is set under `bIsFocused`, and on
   mouse+keyboard focus arrives only from `FXS_L_MOUSE_IN`.
3. **A facility screen with no staff slots and no room buttons has an empty
   navigator**, so arrows inside it do nothing at all. `UIFacility.InitScreen`
   spawns the staff container, then `RealizeStaffSlots()` calls
   `Navigator.RemoveControl(m_kStaffSlotContainer)` when it has no children.
   The Commander's Quarters is exactly this case — live it was **2 panels** —
   and it is the room the early tutorial parks the player in. Confirmed by the
   user pressing arrows there: nothing happens, correctly.
4. **The to-do submenus are mouse-only.** `UIToDoWidget.ShowList` is driven from
   `OnCategoryMouseEvent`. The full-screen `UINotificationMenu` is opened from
   `UIAvengerHUD.OnUnrealCommand` on **`FXS_BUTTON_L3` — a controller stick
   click, with no keyboard equivalent at all.**
   ⛔ **And unlike the grid, this one is a DOUBLE gate — `/call` cannot ungate
   it** (measured 2026-08-20). `UIToDoWidget.OpenScreen` takes no parameters, so
   the endpoint invokes it happily and it returns normally — pushing nothing,
   because its body is wrapped in `if(HelpIcon != None && HelpIcon.bIsVisible)`
   and `HelpIcon` is spawned inside `if( ISCONTROLLERACTIVE )` in
   `InitToDoWidget` (`:178`). Live it reads **null**. So the notification screen
   is unreachable on mouse+keyboard by any zero-argument route; reaching it
   means pushing `UINotificationMenu` ourselves, and
   `InitNotificationMenu(Self, PC, Movie)` takes three parameters — a real
   outbound `CallScriptFunction` with a hand-rolled param struct, not `/call`.
   **The lesson generalises: a controller gate is only one call away when the
   gated code has no controller-only DEPENDENCY.** `InitializeNavigationGrid`
   had none; this has one.
5. **The shortcut submenu is reachable but awkward.** `List.OnUnrealCommand` is
   forwarded only while `List.bIsVisible && InRoomCurrentShortcutTabHighlightIndex
   == CurrentCategory`, and on mouse+keyboard `InRoomCurrentShortcutTabHighlightIndex`
   is maintained only in the controller path.
6. **The event queue's expand button is mouse-only**, so collapsed it shows one
   event of however many.

### Two live results, and what they do NOT establish

Both keys were injected and the arbiter logged them delivered
(`InputArbiter: passed vk 0x09` / `0x1B`), and neither changed the screen stack.
What each *means* is still open, and the log shows why: the user was pressing
arrows in the same window in the same seconds (`vk 0x27`, `0x25`, `0x25` at
19:24:45–46, straddling an injected Tab). **Two drivers on one session — the
shared-harness rule applied to a human.** Neither result is clean evidence.

- **`Escape` in the Commander's Quarters did nothing** — ✅ **RESOLVED
  2026-08-20 (second pass): the input half was never involved.** Invoking the
  screen's own `OnCancel()` through `/call`, with no keyboard in the loop at
  all, left the stack byte-identical. So `Escape` was reaching the game, the
  handler was running, and the handler refuses. The gate is
  `UIFacility_CIC.OnCancel`'s `IsObjectiveCompleted('T0_M1_WelcomeToLabs')`.
  ⚠ My earlier doubt about that was **bad reasoning, not bad data**:
  `GetResearchMessages` fires on `!= eObjectiveState_InProgress`, which
  **NotStarted** satisfies just as well as Completed, while `IsObjectiveCompleted`
  demands Completed — the two readings never conflicted. `CloseScreen`'s
  `CAMIsBusy()` is ruled out separately: the refusal reproduced minutes apart
  with the camera long idle, and the screen reads `bIsInited`.
  **Consequence for design: at this tutorial step the ant farm is not a
  destination at all.** The player is held in the room until the objective
  advances, and the only sanctioned move is the shortcut bar. A layer of ours
  must not offer a "back" the game refuses — it should say where the game wants
  the player to go instead.
- **`Tab` in the Commander's Quarters did nothing.** `UIAvengerHUD` declares
  `FXS_KEY_TAB` / `FXS_KEY_P` → personnel list, inside
  `` `if(`notdefined(FINAL_RELEASE)) ``. Retail is otherwise not FINAL_RELEASE
  (the cheat manager exists — CLAUDE.md), so the block should be compiled in;
  the likelier explanation is that something upstream ate it. Either way: **not
  a shortcut we can rely on** without a clean retest on the grid.

---

## 6.1 Ungating the grid — one call, no mouse-mode change

`ISCONTROLLERACTIVE` is **not a hardware check**. `Core/Globals.uci:207`:

```
`define ISCONTROLLERACTIVE (... && `PRESBASE.Get2DMovie().IsMouseActive() == false)
```

It is the 2D movie's mouse-active flag — the same flag CLAUDE.md already
discusses under `UIMovie.DeactivateMouse()`. ⛔ **Do not flip it.** Turning the
mouse off globally changes which HUD the game builds (proven in tactical:
`UITacticalHUD.OnInit` spawns a different button set per branch), and here it
would actively make the keyboard *worse* — `UIAvengerShortcuts.OnUnrealCommand`
routes the `2`–`6` keys through `SelectCategoryButtonOnly` (highlight, then
confirm) in the controller branch instead of jumping straight to the room.

The surgical ungate is to call the gated function ourselves:

**`UIFacilityGrid.InitializeNavigationGrid()` — `simulated function`, no params,
no return value, declared at class scope.** That is exactly the shape
`GameUI::CallScriptFunction` already handles, and `FindScriptFunction`'s
class-chain walk reaches it (unlike the state-scoped free-aim functions in
`docs/free-aim-recon.md` §4.2). One outbound call, on the game thread, when the
grid becomes the current screen.

Why that is sufficient — four facts, all from source:

1. **Arrows already reach the navigator on mouse+keyboard.** The m+kb branch of
   `UIFacilityGrid.OnUnrealCommand` handles only right-mouse and then ends with
   `return bHandled || super.OnUnrealCommand(cmd, arg)`. `UIPanel`/`UIScreen`
   route that into `Navigator.OnUnrealCommand`.
2. **The nav targets live on the overlays, not on the screen.**
   `UINavigator.OnUnrealCommand` calls `SendToNavigationTargets` *first*, and
   that delegates to `GetSelected().Navigator.SendToNavigationTargets(...)`.
   So the graph works **independently of the screen navigator's
   `OnlyUsesNavTargets`**. Setting that flag only suppresses the linear
   Prev/Next fallback at graph edges — worth doing for clean behaviour, not
   required for the graph to function.
3. **`Enter` / `Space` are not gated at all.**
   `UIFacilityGrid_FacilityOverlay.OnUnrealCommand` handles `FXS_KEY_ENTER` and
   `FXS_KEY_SPACEBAR` unconditionally (guarded only by `HQPRES.m_bCanPause`, and
   in the tutorial by `bLocked`). Entering a room by keyboard works the moment
   something is selected.
4. **The camera follows for free.** `Navigator.OnSelectedIndexChanged =
   OnSelectedRoomChanged` is assigned in `OnInit` **unconditionally**, and it
   calls `LookAtSelectedRoom()` plus the shortcut-bar highlight sync.

### The bonus: gap 2 closes itself

`strTitle` is set under `if( bIsFocused )`, and `bIsFocused` is set by
`UIFacilityGrid_FacilityOverlay.OnReceiveFocus` — which the **navigator** calls
on keyboard selection exactly as the mouse does. `OnReceiveFocus` then calls
`UpdateData()`, which runs `SetLabel`/`SetStatus` and populates the retained
`Label` / `Status` / `Queue`. So keyboard-navigating the grid makes the room's
name and status appear *and* readable, through the game's own code path. That is
sighted parity produced by the game itself, not an aid we invented — and it
means §3.3's "retained but only for hovered rooms" stops being a problem for the
room the player is actually on.

### Measured live 2026-08-20 (second pass, `/call`)

The call lands and does exactly what §6.1 predicted. `UIFacilityGrid_FacilityOverlay_0`'s
own `UINavigator`, before and after
`just dev-call InitializeNavigationGrid "screen=UIFacilityGrid"`:

```
              NavigationTargets   OnlyUsesNavTargets
  before              0                 false
  after              13                 true
```

The screen's own navigator, unchanged by the call and worth recording because it
is the **baseline** the ungate improves on:

```
  SelectedIndex        0        (an overlay IS selected on mouse+keyboard)
  NavigableControls   19        (all rooms registered)
  NavigationTargets    0
  OnlyUsesNavTargets   false    <- the flag InitScreen sets only under the gate
  OnSelectedIndexChanged = UIFacilityGrid.OnSelectedRoomChanged   <- hooked, unconditionally
```

So unmodified, on mouse+keyboard, arrows fall to `UINavigator`'s linear
Prev/Next: `HorizontalNavigation` is false, so **Up/Down step through the 19
rooms in map order and Left/Right do nothing** — with the camera swooping on
each step, since the delegate is hooked either way. That is the fallback the
graph replaces.

### ✅ CONFIRMED LIVE 2026-08-20 — arrows drive the ant farm

With the graph installed and `UIFacilityGrid` finally the top screen (which took
completing `T0_M1_WelcomeToLabs` — see §6), injected arrows moved the selection
along the hardcoded graph, exactly:

| key | `Navigator.SelectedIndex` | what the source declares |
|---|---|---|
| Right | 1 → **9** | `PowerCore.AddNavTargetRight(FacilityOverlays[9])` |
| Right | 9 → **10** | slot 9 `Right` → 10 |
| Down | 10 → **13** | slot 10 `Down` → 13 |
| Left | 13 → **12** | slot 13 `Left` → 12 |
| Up | 12 → **9** | slot 12 `Up` → 9 |
| Left | 9 → **1** | slot 9 `Left` → PowerCore |

Every step matched. Two facts fall out of the numbers themselves:
`Navigator.SelectedIndex` indexes `NavigableControls` and those values are
`FacilityOverlays` indices, so **the two arrays are in the same order** — an
overlay's selection index IS its `FacilityOverlays` index, which is what makes
the §3.1 layout map directly usable at runtime. And **Left/Right move at all**,
which is the clearest proof the graph is doing the work: the linear fallback has
`HorizontalNavigation = false`, so before the ungate they did nothing.

Screenshot confirms the visible half: the selected room is drawn with its
highlight box, following the keyboard.

### ⚠ The room-name bonus is real in mechanism but invisible in the tutorial

§6.1 predicted keyboard focus would populate `Label`/`Status` through
`OnReceiveFocus` → `UpdateData()`. The focus delivery is confirmed —
`UINavigator.SetSelected` calls `NavigableControls[Index].OnReceiveFocus()`
directly, and the overlays do read `FOCUSED` after each arrow. But every room
measured, including the **Power Core** (a real facility, not an empty slot),
came back:

```
  Label = ""   Status = ""   Queue = ""   bLocked = true
```

The branch is `UpdateTutorialLocked()`, which is reached whenever
`Facility.bTutorialLocked` — and it is the **one** update branch that sets no
title in any case, focused or not. During the tutorial the whole ship is locked
this way.

⛔ **This is parity, not a gap, and must not be "fixed".** The screenshot shows
the selected Power Core with its highlight box and **no name text** — a sighted
player selecting that room right now is told nothing either. Speaking a room's
name here would hand a blind player information the game is deliberately
withholding from everyone, which is exactly what the sighted-parity rule
forbids. The name-on-focus behaviour should light up on its own once the
tutorial unlocks the ship; that is the thing to re-measure then, not to force
now.

### ⚠ A locked room refuses in SILENCE — and this one IS a parity gap

Measured 2026-08-20: `Enter` on the tutorial-locked Power Core changed nothing.
`UIFacilityGrid_FacilityOverlay.OnConfirm` opens with a bare
`if( bLocked ) return;` — no sound, no popup, no feedback of any kind.

Unlike the missing room names, **this one must be covered.** A sighted player is
not told anything either, but they can SEE the room is dimmed: `UpdateTutorialLocked`
sets `eBorderColor = eUIState_Disabled` and `iAlpha = 0`, so the room is visibly
inert and nobody sighted presses it twice. A blind player gets pure silence and
no way to tell "locked" from "our layer is broken". Speaking *locked* is
therefore parity with the greyed-out treatment, not an aid — the same reasoning
as the object scanner's tower gate naming its own gate rather than claiming the
map is empty.

### ⚠ Diagonal links are controller-only, and it does not matter

`AddNavTargetLeft/Right/Up/Down` each register **six** entries — `FXS_ARROW_*`,
`FXS_DPAD_*` and `FXS_VIRTUAL_LSTICK_*`, once for `FXS_ACTION_PRESS` and once for
`FXS_ACTION_POSTHOLD_REPEAT`. The four `AddNavTargetDiag*` helpers register
**one** entry each, and it is `FXS_VIRTUAL_LSTICK_DIAG_*` only. There is no
keyboard chord for a diagonal at all.

(That is the arithmetic behind the 13: the Commander's Quarters declares
Right + Down + DiagDownRight = 6 + 6 + 1.)

Parsing all **152** `AddNavTarget*` calls out of `InitializeNavigationGrid` and
keeping only the cardinal ones gives the keyboard's view of the ship:

- **Every room has at least one keyboard exit.** No diagonal-only room exists.
- **The cardinal-only graph is fully strongly connected: from any of the 19
  rooms, arrows alone reach all 19.** Checked in both directions — no room is a
  one-way trip, and every room can get back to the Commander's Quarters.

So the 51 diagonal links are pure convenience for a stick, and losing them costs
a blind player reachability of nothing. **The ungate needs no diagonal
substitute.**

### Risks to measure, not assume

- **Does the mouse steal the selection back?** Unlike
  `Mouse_CheckForPathing` in tactical, nothing here re-pushes per frame — an
  overlay takes focus on `FXS_L_MOUSE_IN` only. Expected to be fine; a stationary
  mouse resting over a room at the moment we navigate is the case to try.
- **Idempotence.** `InitializeNavigationGrid` starts by clearing all nav targets
  on all 19 overlays, so calling it twice is safe. It hardcodes `i < 19` and
  indexes `FacilityOverlays[0..18]`; a mod that changes the room count would
  break the game's own function, not ours, but the call should still be guarded
  on `FacilityOverlays.Length == 19`.
- **When to call.** The grid is created once and kept; `InitScreen` runs once. So
  one call per `UIFacilityGrid` instance, on first sighting, is enough — but it
  must be re-armed if the screen is ever re-created (map transitions).

---

## 7. What a blind player gets today

Nothing. No screen in this layer has a companion listener or a native recipe.
The player cannot learn what room they are in, what the ship needs, what is
building, who is unassigned, or how much of anything they have — and cannot
reach the ant farm's rooms without the mouse at all.

The one mercy is that `1`–`6` work, so the five main rooms are reachable
blind — but with no readout, entering one is silent.

---

## 8. Data inventory — where each fact actually lives

| Fact | Source | Kind |
|---|---|---|
| location / room name | `UIX2ScreenHeader.LocationField` / `.RoomField` | ✅ widget, retained |
| shortcut categories, labels, alerts, submenu items | `UIAvengerShortcuts.Categories[]` | ✅ widget, retained |
| current room | `UIAvengerShortcuts.CurrentCategory` | ✅ widget, retained |
| to-do items per category | `UIToDoWidget.Categories[].Messages[]` | ✅ widget, retained (refreshed only on the grid) |
| room title / status / queue | `UIFacilityGrid_FacilityOverlay.Label` / `.Status` / `.Queue` | ⚠ retained but only for hovered rooms |
| room condition flags | overlay `bUnderConstruction` / `m_bClearing` / `bLocked` | ✅ retained |
| room adjacency | `XComGameState_HeadquartersRoom.AdjacentRooms` / `GridRow`, and `UIFacilityGrid.InitializeNavigationGrid` | ✅ state + hardcoded graph |
| facility name, upkeep, power | `X2FacilityTemplate.DisplayName`, `Facility.UpkeepCost`, `GetPowerOutput()` | script |
| facility status / queue / attention | `Facility.GetStatusMessage()` / `GetQueueMessage()` / `NeedsAttention()` | script |
| construction time left | `Room.GetBuildFacilityProject().GetCurrentNumHoursRemaining()` | script |
| staff slot occupant + bonus | `XComGameState_StaffSlot` via the widget's `StaffSlotRef` | script, off the screen's own ref |
| resources | `UIUtilities_Strategy.GetResource(...)`, `XComHQ.GetNumberOf*`, `GetCurrentResContacts` / `GetPossibleResContacts`, `GetPowerConsumed` / `GetPowerProduced`, `PowerState` | script |
| event queue | `XComHQ.GetEvents(out array<HQEvent>)` | script |
| objectives | `XComGameState_ObjectivesList` / `UIObjectiveListItem.Data` | ✅ widget + state |
| crew alerts (bonds, traits) | `XComHQ.Crew` + `Unit.HasSoldierBondAvailable` / `AlertTraits` | script |
| the whole ship at once | `UIFacilitySummary` (name/staff/power/date/status/queue, sortable) | screen |

The pattern that falls out: **this layer is the inverse of tactical.** There the
widget tree held structure and no words. Here two of the richest widgets hold
complete, localized, urgency-tagged text — and the rest is one plain script hop
from the state objects the screens themselves reference. Nothing here needs a
new hand-transcribed offset the way the shell recipes did; it needs the
companion to read what the screens read.

---

## 9. What the next live pass must answer

**Target state: the earliest Avenger tutorial step, not a mid-campaign save**
(decided 2026-08-20). That step is where a new blind player actually arrives, so
it is what has to work first; the campaign-save questions below are deferred, not
dropped. Everything in §2.2, §2.5 and §2.6 stays *[not seen live]* until later,
and features built now must degrade gracefully when those surfaces are hidden —
which is the tutorial-shaped special case CLAUDE.md's "read the screen" rule
exists to avoid, so prefer readouts that are simply empty there.

⚠ **One driver at a time.** The 2026-08-20 pass had injected keys and the user's
own keypresses interleaved in the same window within the same second, which cost
two inconclusive results (§6). Agree who is driving before the next pass.

✅ **Questions 1–3 were answered live on 2026-08-20** — see §6 (the `Escape`
gate) and §6.1 (the baseline, the ungate, and the arrow test). They are kept
below for the record; 4–6 remain open.

Recon-blocking, in order:

1. ✅ **ANSWERED — no, not until `T0_M1_WelcomeToLabs` completes.** The tutorial
   holds the player in the Commander's Quarters; picking the first research
   releases it, and the ant farm becomes reachable by `Escape` immediately.
   **Can the ant farm be reached at all from the early tutorial step?** `Escape`
   out of the Commander's Quarters did nothing (§6) and the reason is
   unresolved. If the grid is unreachable there, ungating it is still right but
   is not the *first* thing this step needs. Establish the reachable surface set
   before designing.
2. **Does `InitializeNavigationGrid()` actually ungate it?** The §6.1 argument is
   source-derived and untested. Test: on the grid, read
   `/props?screen=UIFacilityGrid` and one overlay's Navigator before and after
   the call; press Left/Right/Up/Down; watch which overlay carries `FOCUSED` in
   `/gui?screen=UIFacilityGrid`, whether the camera moves, and whether that
   overlay's `Label`/`Status` become non-empty (the §6.1 bonus).
   The harness can do this now: **`just dev-call InitializeNavigationGrid
   "screen=UIFacilityGrid"`** (`/call`, built 2026-08-20 for exactly this
   question — see CLAUDE.md's harness section). It refuses functions that take
   parameters; this one takes none.
3. **Baseline first:** before ungating, press the arrows on the grid *unmodified*
   and record what the linear fallback does. Without that baseline the ungate has
   nothing to be measured against.
4. **Retest `Tab` and `P` on the grid**, with nobody else touching the keyboard —
   does `UIPersonnel` appear on the stack?
5. **Is the shortcut submenu keyboard-navigable inside a room?**
   `SelectCategoryForFacilityScreen` sets
   `InRoomCurrentShortcutTabHighlightIndex = CurrentCategory` and calls
   `ShowList`, which should satisfy the forwarding condition in gap 5 — yet live
   the list read `inited nav sel=-2` and **not visible**. Resolve: is
   `HQPRES.ShowAvengerShortcutList` deferred, or is the list genuinely never
   shown on mouse+keyboard?
6. **Hover one room with the mouse, then read that overlay's `Label`/`Status`**
   to confirm the retained-on-hover model end to end.

Deferred to a mid-campaign save: a populated resource strip (to confirm nothing
of it is retained anywhere), a multi-event queue, an objectives list with
entries, rooms under construction and rooms with empty staff slots, and whether
`UIToDoWidget` refreshes anywhere but the grid.

---

## 10. Open design questions (for the UI discussion, not decided here)

- The ship is a **spatial map with a hardcoded eight-way adjacency graph** and
  also a **flat sortable table** (`UIFacilitySummary`). Which is the primary
  navigation model for a blind player, and is the other an aid?
- The to-do widget is the game's own prioritised action list, with working
  hotlinks. Does it become a first-class surface (its own key), or does it fold
  into a general "status" readout?
- The `1`–`6` shortcuts already work and already move the camera. How much of
  our navigation should just *be* those keys plus narration?
- Sighted parity here is unusually **low**: room names need hovering, the event
  queue shows one line collapsed, the to-do lists need hovering. A readout that
  speaks a room's full state on arrival is arguably *more* than parity. Where is
  the line, and what gets labelled as an aid?

---

## 11. Phase 1 as built (2026-08-21) — the ant farm reader

Built, compiled, **not yet run live.** Three files:

- `src/avenger.cpp` / `.h` — the gate, one key, the poll.
- `mods/X2AccessCompanion/.../X2AccessAvengerReader.uc` — the ungate and every word.
- `GameUI::ReadAvengerGate()` in `src/game_ui.cpp` — the stack test.

### It claims no arrow keys, and that is the whole design

Every other navigable surface in this project needed a Graph recipe or a cursor
because the game had **no** keyboard path. The ant farm is the opposite case:
the game ships the complete eight-way graph and merely never installs it on
mouse+keyboard. So the layer installs it and then only narrates — the game's own
`UINavigator` does the moving, and brings the camera swoop, the focus delivery
(`OnReceiveFocus` → `UpdateData()`, which is what makes `Label` appear at all)
and the highlight box with it. Claiming the arrows would displace all three and
buy nothing.

One key is claimed: **`Delete` re-announces the selected room**, the same verb
the tile cursor and the shot HUD put on it, and it never contends with either —
those gate on tactical, this on a strategy screen. What it displaces is
`[Engine.PlayerInput]`'s binding of `Delete` to `Toggledebugcamera`, which stays
reachable at `Ctrl+Delete` for free under UE3's lenient modifier matching.

### The gate is the game's own test

`ReadAvengerGate()` walks `UIScreenStack.Screens` and asks whether
`UIFacilityGrid` is the **first** entry — matching `GetCurrentScreen()`'s own
definition (first non-none, no state-bit filter), because that is exactly what
`UIFacilityGrid.OnUnrealCommand` tests before handling anything on
mouse+keyboard. A gate that disagreed with that test would narrate a screen the
arrows do not reach. The companion re-checks the same thing from script and
additionally honours the grid's own `bIsVisible` — the documented exception to
"never gate readiness on `bIsVisible`", because here the *game* gates on it.

### The ungate is re-armed from the graph's own emptiness

`EnsureNavigationGrid` calls `InitializeNavigationGrid()` when
`FacilityOverlays[0].Navigator.NavigationTargets.Length == 0`, which is:

- **idempotent** — the game's function clears every overlay's targets first;
- **self-healing** — a grid re-created by a map transition comes back empty and
  is re-armed on the next tick, with no screen identity tracked (a CDO must not
  hold a `UIScreen` reference at all);
- **a no-op on a controller**, where the game already installed it.

It also sets the screen navigator's `OnlyUsesNavTargets`, mirroring the
controller branch of `InitScreen`: without it an arrow with no target in that
direction falls through to `UINavigator`'s linear Prev/Next and jumps to an
unrelated room in map order.

### Every word comes off the overlay, none from the game state

`UIFacilityGrid_FacilityOverlay` retains `Label` / `Status` / `Queue` /
`bLocked` / `bUnderConstruction` / `m_bClearing` / `IconTypes` / `BGColor`, each
written by a setter under a dirty check immediately before the matching Flash
op. So the retained value **is** what Flash was last told, and there is not one
`XCOMHISTORY` access in the class. That is CLAUDE.md's "read it FROM that
screen" rule in its easiest form, and it buys the §6.1 parity determination for
free: the name is set under `if( bIsFocused )`, so it appears exactly when the
game shows it and is empty exactly when the game does not.

The line, in order: **name** (when the game gives one) · **position** ·
**condition** · **status** · **queue** · **staff**.

- **Position** is spoken always, because the highlight box's place in the ship
  is the part of the selection a sighted player can see even when no title is
  drawn — and during the tutorial it is the *only* thing distinguishing one
  arrow press from the next. Core slots read `row R, column C` (indices 3–14,
  row-major, 3 wide × 4 tall); the seven fixed rooms get a spatial phrase.
  ⚠ These are POSITIONS, never facility names — see §6.1's parity ruling.
- **`locked`** is the one word here that closes a gap rather than mirroring
  text (§6.1: `OnConfirm` refuses in complete silence, while a sighted player
  sees the room dimmed).
- **`needs attention`** is the orange border, which on a built or core facility
  means exactly `Facility.NeedsAttention()` and is drawn whether or not the room
  is focused — so it is part of the at-a-glance read without hovering anything.
- **Staff** counts empties per KIND (`2 engineer slots free`), because an empty
  engineer slot and an empty scientist slot are different jobs but two empty
  engineer slots are one job twice. `eUIFG_Upgrade` is counted apart — it is not
  a staff slot at all.

> Correction (batch A): "a selection index IS a FacilityOverlays index" was wrong in general.
> `Navigator.SelectedIndex` indexes `NavigableControls` (spawn order); the position table indexes
> `FacilityOverlays` (map-index order). They agree only on saves where the history iterates in map
> order. The reader now looks the selected object up by reference (`SelectedSlot`).

### The position table, and where it came from

Derived from the **cardinal** half of `InitializeNavigationGrid`'s graph (the 51
diagonal links are `FXS_VIRTUAL_LSTICK_DIAG_*` only — no keyboard chord exists
for them, §6.1):

```
              [0]  top left
        [16] upper left   [15] top right
  [1]   ┌  3   4   5 ┐    [2]  right side, upper
  far   │  6   7   8 │    [18] right side, middle
  left  │  9  10  11 │    [17] right side, lower
        └ 12  13  14 ┘
```

⚠ The seven fixed rooms' phrases are the graph's relations put into words, not
a reading of the rendered ship. **Re-check them against a screenshot once the
tutorial unlocks the Avenger** — the buildable core's row/column is exact, the
outer ring's wording is the part that could be improved.

### What phase 1 deliberately does not do

- **No `Enter` claim.** The overlay's `OnUnrealCommand` handles `FXS_KEY_ENTER`
  and `FXS_KEY_SPACEBAR` unconditionally already, so entering a room works; the
  silent refusal on a locked room is covered by speaking *locked* on arrival
  rather than by intercepting the key.
- **No edge cue.** An arrow with no target in that direction is silent, which is
  parity (the box does not move) but would be friendlier with a bump sound.
- **Nothing inside a room.** `UIFacility` and its 22 subclasses are §4 and a
  later phase — as are the resource strip, the to-do widget and the event queue.

### First live run must check

1. **Does the announcement fire at all**, and does `just dev-log` carry
   `Avenger: ant farm active` plus `Avenger navigation grid installed`?
2. **Does a resting mouse steal the selection back?** (§6.1 "Risks to measure":
   nothing re-pushes per frame here the way `Mouse_CheckForPathing` does in
   tactical, but a stationary pointer over a room at the moment we navigate is
   the case to try.)
3. **`/props?screen=UIFacilityGrid&filter=Selected`** next to what was spoken —
   the same read-back-the-write check that settled the Second Wave checkboxes.
4. **Leaving and re-entering the grid re-announces** (the falling-edge poll).
5. Post-tutorial: does `Label` populate on keyboard focus as §6.1 predicts?

---

## 12. ✅ FIRST LIVE RUN (2026-08-21) — it works, and what it taught

Session 12:29–12:41, early campaign (post-tutorial, ship partly unlocked).
82 arrow presses, 66 spoken lines, no crash, no script warning.

### Confirmed

- **The ungate lands, once.** `Launch.log`:
  `Avenger navigation grid installed; overlay 0 targets=13 selected=15` — both
  numbers exactly as §6.1 predicted from source (13 = Right + Down +
  DiagDownRight; 15 = the CIC), emitted immediately after the loading movie
  ended and never repeated.
- **Arrows walk the graph.** Every traced move matched the hardcoded adjacency,
  including `Left`/`Right`, which the pre-ungate linear fallback cannot do
  (`HorizontalNavigation = false`).
- **Edge silence works.** Left from the Living Quarters, Right from the Armory,
  Up from the Commander's Quarters — all correctly produced nothing.
- **§6.1's room-name prediction is TRUE**, it was only invisible in the
  tutorial: Мостик, Жилой отсек, Оружейная, Бар/Мемориал, Инженерный отсек,
  Каюта шефа, Исследовательский отсек all read on keyboard focus.
- **`needs attention` is real and correct** — it fired on the Armory, whose
  queue line explains it (11 available, 1 wounded).
- **The falling-edge poll works**: entering the Commander's Quarters logged
  `blocker 'UIFacility_CIC'`, and coming back re-announced the room.
- **No `Accessed None` spam** from `OnSelectedRoomChanged` across ~100 moves
  over empty rooms — the risk §6.1 flagged is a non-issue. **No mouse steal**
  either.

### ⛔ The source's room names are wrong; the overlay's are right

`InitializeNavigationGrid` calls slot 1 `PowerCore`, slot 2 `Hangar` and slot 17
`Storage`. Live, those three rooms read **Исследовательский отсек**,
**Оружейная** and **Инженерный отсек**. Firaxis' own `shortcutRoomIndices`
comments in the same function (`1 //Research`, `17 //Engineering`, `2 //Armory`)
agree with the player, not with their own variable names.

**A name table built from the source would have been wrong for three of seven
fixed rooms.** This is the strongest possible vindication of taking every name
from the overlay's own `Label` — and the reason a future session must not
"simplify" it into a lookup.

### Three bugs found and fixed the same day

1. **HTML markup reached speech.** The Armory spoke
   `"…Солдаты: <font color='#53b45e'>Доступно: 11, </font>…"` —
   `GetQueueMessage` returns colour-tagged text, and `UpdateLockedRoom` runs
   `m_strLockedLabel` through `GetColoredText` too. Fixed by running
   `NativeResult` through `GameUI::CleanText` in `avenger.cpp`. A **strip**, not
   the translation the tutorial reader's `<img>` markup needs: the colours carry
   nothing the labelled numbers do not.
2. **Half-translated output** — *"Мостик. top right"*, *"row 3, column 3.
   locked"* to a player whose game is Russian. Two of the three condition words
   were ours when the widget already owned them:
   `m_strLocked` = "[НЕДОСТУПНО]" and `m_strUnderConstruction` =
   "ИДЕТ СТРОИТЕЛЬСТВО". `m_strLocked` is not merely a translation — it is
   literally what the game prints in the status line once a room is
   un-excavated rather than tutorial-locked, so on that room our gloss becomes
   the screen's own text. Clearing now emits **no** word at all: its
   `strTitle` is set unconditionally to `Room.GetClearingInProgressLabel()`, so
   `Label` already says it.
   That created a duplication risk (the same word from the widget twice, once
   as our condition and once in `Status`), so `DescribeSelection` now drops
   `Status` when it contains the condition — `InStr`, not equality, because the
   build-mode branch wraps it in markup.
   ⚠ Still English and unavoidably so: **`needs attention`** (a gloss of a
   border colour; the overlay's whole localization block has no such string),
   the position phrases and the staff phrasing. Those are what a companion-side
   vocabulary would own — a decision, not a fix.
3. **A position phrase contradicted the graph.** Slot 15 read "top right" while
   slot 2 read "right side, upper", but the graph has 15 → Right → 2, so 15
   cannot be the rightmost thing on the top row. The top row now reads
   left / middle / right across 0, 15, 2 and the right column reads
   top / middle / bottom down 2, 18, 17.

### Instrumented, not guessed: room geometry

The seven fixed rooms' phrases remain the one part of this that is judgement
rather than measurement. `LogRoomGeometry` now dumps every overlay's own
`m_RoomLocation` (plus `RoomMapIndex`) once per grid install, so **the next live
run hands over the real coordinates for free.** The Left/Right links say which
direction each world axis runs, which is enough to replace all seven phrases
with measured ones — and `RoomMapIndex` rides along because the whole index
scheme rests on `FacilityOverlays` being sorted into MapIndex order, and that
assumption has never actually been checked.

### Still untested / still missing

- **`Delete` was never pressed** (no `vk 0x2E` in the log). Re-announce
  unexercised.
- **`Status` was empty every single time.** Construction countdowns, "PAUSED",
  clearing — nothing on the ship was building. The whole countdown path is
  unexercised.
- **Inside a room: total silence.** After entering the Commander's Quarters,
  Down ×7 and Up ×4 produced nothing — recon gap 3, `UIFacility`'s navigator is
  empty when the room has no staff slots. **This is now the biggest hole in the
  layer:** a player can navigate *to* a room and go blind on arrival.

---

## 13. Inside a room — measured, and phase 2 as built (2026-08-21)

§4 above described the room screen. This section replaces its *conclusion*: the
room screen is not where a room's content is, and a reader built around its
staff strip would be silent on every room a new player can reach.

### 13.1 The finding that reshaped it — no fixed room has staff slots

Counting `StaffSlotDefs.AddItem` per template in
`X2StrategyElement_DefaultFacilities.uc`:

| Facility | Slots | | Facility | Slots |
|---|---|---|---|---|
| CommandersQuarters | **0** | | Laboratory | 2 |
| CIC | **0** | | Workshop | 2 |
| PowerCore *(Research)* | **0** | | ProvingGround | 1 |
| Hangar *(Armory)* | **0** | | PowerRelay | 2 |
| LivingQuarters | **0** | | AdvancedWarfareCenter | 2 |
| BarMemorial | **0** | | ShadowChamber | 2 |
| Storage *(Engineering)* | **0** | | OfficerTrainingSchool | 1 |
| | | | UFODefense | 1 |
| | | | ResistanceComms | 2 |
| | | | PsiChamber | 3 |

Every non-zero count is a **buildable** facility. The seven fixed rooms have
none, so `RealizeStaffSlots()` calls `Navigator.RemoveControl(...)` and
`UIFacility`'s navigator is empty — which is exactly the Commander's-Quarters
silence §12 recorded, generalised to every room on a new ship.

Confirmed live 2026-08-21 on an ordinary early campaign: `/gui` on
`UIFacility_Powercore` printed **3 panels** (screen, hidden staff container,
research bar), and all twelve buildable overlays on the grid read
`BGColor="0x828282"` — unexcavated. **There was no staffed room in the campaign
at all.** The staff-strip-versus-submenu arrow contention §4 worried about
cannot arise until the player builds something, and never in their first hours.

### 13.2 Where the content actually is

`UIFacility.OnUnrealCommand` returns false when it has nothing;
`UIScreenStack.OnInput` walks LIFO; so the keys fall through to `UIAvengerHUD` →
`Shortcuts.OnUnrealCommand` → `List`. Entering a room auto-opens that submenu
for the room's own category (`SelectCategoryForFacilityScreen` → `ShowList` →
`ListContainer.SetSelectedNavigation` + `List.SetSelectedNavigation`).

Measured live, in the Research lab:

```
stack (top first)  UIFacility_Powercore / UIFacilityGrid / UIAvengerHUD / UIEventNotices
CurrentCategory    0            CategoryLabels[0] = "ИССЛЕДОВАТЕЛЬСКИЙ ОТСЕК"
List.ItemCount     4            (3 rows + the DoShowList padding row)
List.SelectedIndex 2  →Down,Down→  1  →Down→  2
```

2 → 0 → 1 then 1 → 2 is **Next with wrap**, padding skipped. So the arrows do
drive the submenu, and the room's verbs were reachable by keyboard all along —
just unspoken.

### 13.3 Recipe, not narrate-only — and the test that decides

Graph recipes are the **rule**; game-native narrate-only is the **exception**,
and each exception needs a justification. The test:

> Narrate-only is justified only when taking the arrows would destroy
> information we cannot reproduce.

The ant farm (§11) passes, and the live pass proved it rather than argued it:
of nineteen `UIFacilityGrid_FacilityOverlay`s, **exactly one carried a `Label`**
— the focused one — because `UpdateData` sets the room name inside
`if( bIsFocused )`. Our own focus model would leave every room nameless. Add the
camera swoop and the highlight box and it clears the bar comfortably.

Inside a room nothing is destroyed, and a recipe buys three things:

1. **A stop on the crew line.** `UIStaffContainer` keeps `Title` and `Skill`
   even while hidden — live, `"УЧЕНЫЕ"` / `"0"`. It is drawn in the room,
   focusable by no keyboard in the game, and it is the number that decides
   whether the room's verbs will do anything, so it reads *before* the actions.
2. **The row's urgency.** `bIsBad`/`bIsWarning` colour a row red or amber; that
   channel is lost to speech by default.
3. **Focus tracking on a screen where the game's own is invisible.**
   `UIStaffSlot.OnReceiveFocus` sends its highlight op only under
   `` `ISCONTROLLERACTIVE ``.

### 13.4 What was built

`GameUI::FindRoomScreen` / `ReadRoom` / `SetRoomActionSelection` /
`ActivateRoomAction` in `game_ui.cpp`, and the `avenger room` recipe in
`menu_navigator.cpp`. Fifteen new `static_assert`s pin every offset (proved
enforced by deliberately breaking one). Notes worth keeping:

- **The view spans two screens on purpose.** The room screen is on top; its menu
  belongs to `UIAvengerHUD` underneath. That is the game's own arrangement.
- **`FindRoomScreen` matches the class CHAIN**, not the name — the screen is one
  of 22 subclasses, so an exact compare would miss all of them. It also demands
  the facility be the **topmost** entry, which is what stops the recipe
  attaching over `UIChooseResearch` or `UIFacilitySummary`.
- **The name comes from `FacilityHeader.RoomField`, never a template name.**
  `PowerCore` is the Research lab, `Hangar` is the Armory, `Storage` is
  Engineering — the §12 naming trap again, this time in shipped data rather than
  in one function's locals.
- **Padding rows are skipped, not renumbered.** `DoShowList` appends a
  navigation-disabled `UIPanel` with no text; dropping it by its emptiness keeps
  every remaining index equal to the game's, which is what `SetSelectedIndex`
  and `OnItemClicked` are expressed in.
- **Activation is select-then-Enter on the LIST.** `UIList.OnUnrealCommand`
  fires `OnItemClicked(self, SelectedIndex)` and ignores the row handed to it —
  the same trap `UISaveGame.OnAccept` sets, so the same guard. Rows are re-read
  at activation because a category change respawns all of them.
- **An empty list is legitimate.** Living Quarters and the Bar carry no shortcut
  category (`CurrentCategory` = -1), so the game shows no submenu either; the
  node says so and names the way out.

### 13.5 First live run must check

- Entering each of the seven fixed rooms speaks the room name, then the crew
  line, then the actions — and Escape still leaves.
- Activating *New Research* from the Lab opens `UIChooseResearch` **and the
  recipe detaches** (the probe should stop matching the instant that screen
  pushes).
- The Armory's three actions read, and the one carrying the "!" badge speaks its
  urgency word.
- A room with no category (Living Quarters) says *Nothing to do here* rather
  than going silent.
- The ant farm still owns the grid: `avenger room` must never appear in
  `AttachedRecipeName()` while `UIFacilityGrid` is current.
- Shape-count the speech ring afterwards
  (`grep -oP 'TTS!?: "\K[^"]*' | sed 's/[0-9]\+/N/g' | sort | uniq -c | sort -rn`)
  — the rule that caught the tile cursor's two-month cover bug.

### 13.6 Still open

- **A staffed room has never been exercised** (none exists to test on). When one
  is built: does the staff strip eat Up/Down before the submenu sees them? Only
  Engineering (`UIFacility_Storage`) hand-wrote a crossing between the two
  (`SelectStaffing`/`DeselectStaffing`); no other facility did.
- **The room's own status panels are still Flash-only** — the research bar and
  the covert-ops status pipe their text out and retain nothing. They need the
  companion (their strings come from helpers on the screen itself:
  `GetResearchString`, `GetProgressString`), and they are the natural phase 3.
- **`UIFacilityStaffContainer.InitStaffContainer` has dead code**: a
  `Navigator.HorizontalNavigation = true` after its `return`. Once a recipe owns
  the arrows it stops mattering, which is why it was not "fixed".

### 13.7 ✅ FIRST LIVE RUN (2026-08-21) — the room was cleared by keyboard alone

An engineer was assigned and a debris room set clearing, end to end, with no
mouse. From the speech ring:

```
78  ТРЕБУЕТСЯ ИНЖЕНЕР!. НАЗНАЧЬТЕ ИНЖЕНЕРОВ ДЛЯ РАСЧИСТКИ. НАГРАДА:. Материалы x39
80  РАСЧИСТИТЬ, button, unavailable, ТРЕБУЕТСЯ ИНЖЕНЕР!
85  Rafiya Buthelezi. НЕ РАБОТАЕТ, button          <- the picker
86  ВСЕ ГОТОВО ДЛЯ РАСЧИСТКИ. ОЖИДАЕМОЕ ВРЕМЯ ДО ЗАВЕРШЕНИЯ: 5 дн.. НАГРАДА:. …
88  РАСЧИСТИТЬ, button                             <- now enabled
92  Расчистка инопланетных обломков. row 1, column 2. 5 дн.
```

Both shapes worked, the status panel's state machine flipped correctly on
assignment, and the grid came back naming the room as clearing. Build mode
narrated too, so the `UIBuildFacilities` gate change was right.

**Three defects, all found by auditing the ring rather than by the run failing.**

1. **The room announced the wrong name** — *"РЕЗУЛЬТАТЫ ЗАДАНИЯ"* (MISSION
   RESULTS), left over from the post-mission screen, because `UIRoom` never
   writes `UIAvengerHUD.FacilityHeader`; only `UIFacility.RealizeFacility` does.
   Now named off the room state via the grid overlay's own three branches.
2. **Doubled punctuation, 14 occurrences** — `ТРЕБУЕТСЯ ИНЖЕНЕР!.`, `5 дн..`,
   `расчистку.,`, and on other screens `СОХР.,` and `игру?,`. Fixed in the
   KERNEL (`AppendPhrase`), so every recipe inherits it; four tests pin it.
3. **The shot HUD spoke one number twice** — `Сектоид,  60 percent,  60 percent`
   was hit AND crit with their captions missing. `/props?cdo=` showed **every**
   localized string on `UITacticalHUD_InfoPanel` empty at runtime: the loc file
   ships those keys under `[UITacticalHUD_ShotHUD]` only, and both classes
   declare them. Now read from the class that has them. **The tell was a double
   space**, since `label @ value` still inserts its separator when the label is
   empty — worth adding to the post-run audit.

Still open: the ant farm's `1 of 1 staff slots filled` is English inside a
localized readout (the known staff-vocabulary gap), and a staffed FACILITY room
has still never been exercised.

---

## 14. The commodity list — measured, and phase 3 as built (2026-08-21)

**Status: BUILT, not yet run live.** `FindCommodityScreen` / `ReadCommodity` in
`src/game_ui.cpp`, the `commodity list` recipe in `src/menu_navigator.cpp`,
companion `X2AccessCommodityReader.uc`.

This is the screen the architectural correction of this session named directly:
*"main research lab UI is a research list with research's name, cost, and the
description."* It is also the widest single recipe in the project.

## 14.1 One screen, thirteen faces

`UIInventory extends UIScreen` is the base, and everything below it is the same
layout — a `UIList` of `UIInventory_ListItem`s on the left, a `UIItemCard` on
the right:

| Screen | Parent | What the player is doing |
|---|---|---|
| `UIChooseResearch` | `UISimpleCommodityScreen` | **picking a tech** |
| `UIResearchArchives` | `UIChooseResearch` | reading finished tech |
| `UIChooseProject` | `UISimpleCommodityScreen` | Shadow Chamber projects |
| `UIChoosePsiAbility` | `UISimpleCommodityScreen` | psi training |
| `UIViewObjectives` | `UISimpleCommodityScreen` | the objective list |
| `UIChooseClass` | `UISimpleCommodityScreen` | training a rookie |
| `UIOfficerTrainingSchool` | `UISimpleCommodityScreen` | GTS perks |
| `UIResistanceGoods` / `UIResistanceOps` | `UISimpleCommodityScreen` | the resistance ring |
| `UIBlackMarket_Buy` | `UISimpleCommodityScreen` | buying |
| `UIInventory_BuildItems` | `UIInventory` | engineering, **three tabs** |
| `UIInventory_Storage` | `UIInventory` | what you own |
| `UIInventory_Implants` | `UIInventory` | PCS chips |
| `UIInventory_XComDatabase` | `UIInventory` | the encyclopedia |
| `UIInventory_LootRecovered` | `UIInventory` | post-mission loot |

`UIBlackMarket_Sell` is **not** in the family (`extends UIScreen`) despite the
name; it has its own list and its own card call.

## 14.2 Both halves are Flash-only

This screen fails a blind player twice, and the second failure is the one that
matters:

* **`UIItemCard` retains NOTHING.** `PopulateData`, `PopulateCostData`,
  `PopulateResearchCostData` and `PopulateSimpleCommodityCostData` all resolve
  the title, description, cost, duration and requirements into LOCALS and push
  them through `MC.BeginFunctionOp`. The class's only retained vars are a
  `Texture2D` and two flags. It is also **in no navigator** — never added to
  one — so no keyboard in the game has ever been able to focus it. For a tech,
  every fact that decides whether to research it is unreachable twice over.
* **`UIInventory_ListItem.PopulateData` bypasses `UIListItemString.SetText`**,
  writing the name straight through `MC.BeginFunctionOp("populateData")`. So the
  retained `Text` is EMPTY on a row that is visibly showing a name — the same
  trap the debris room's personnel picker sets.

What the rows DO retain is the data they were built from: `ItemComodity` (the
whole `Commodity` struct, 0x144 bytes), `ItemTemplate`, `ItemRef`, `Quantity`,
`XComDatabaseEntry`. So the companion re-derives every string from that,
mirroring `UIItemCard` populator for populator.

## 14.3 What native owns: one offset

`AUIInventory::List` at **0x498**, and nothing else. The tab strip's labels are
localized strings the companion reads by name, the card is asked about through
the companion, and every activation is a function call rather than a poke
(`SwitchTab`, `SetSelectedIndex`, the screen's `OnUnrealCommand`). That makes
this the cheapest screen in the layer to keep working across a Highlander bump.

What native DOES read is the part it should: the row **colour bits** at 0x414
(`bDisabled` / `bIsBad` / `bIsGood` / `bIsWarning`), which are the whole
affordability channel — `RealizeBadState` sets `bIsBad` from `CanAffordItem` and
`RealizeDisabledState` sets `bDisabled` from `MeetsItemReqs`/`IsItemPurchased`,
both refreshed on every `PopulateData`. Speech loses a colour for free.

The list holds things that are not rows: `UIInventory_LootRecovered` interleaves
`UIInventory_HeaderListItem` section dividers, which are plain `UIPanel`s with no
such bitfield. Native skips them **by class** while keeping `i` as the index, so
every remaining number still equals the game's own.

## 14.4 Enter goes to the SCREEN, not to the row

The obvious activation — hand the row an Enter, since
`UIInventory_ListItem.OnUnrealCommand` answers `FXS_KEY_ENTER` with
`OnClickedConfirmButton` — is wrong, and the counter-example is
`UIInventory_LootRecovered`: it overrides `OnUnrealCommand` to **close** on
Enter, and its rows buy nothing. A row-targeted Enter would leave a blind player
stuck on the post-mission loot screen with no continue key.

`UISimpleCommodityScreen` uses the same window to re-sync `iSelectedItem` off
the list — the number its own purchase branch and its nav help read.

Every other screen falls through `UIScreen.OnUnrealCommand` -> `Navigator` ->
`ListContainer` -> `List`, and `UIList.OnUnrealCommand` answers Enter by calling
the **selected** row's `OnUnrealCommand` first (`UIList.uc:515`) before its own
`OnItemDoubleClicked`/`OnItemClicked` fallbacks. So the row still gets it, by the
game's own path — which is why selecting first is the argument, not a courtesy.

## 14.5 Three stops

In the screen's own top-to-bottom order:

1. **The category strip** (`UIInventory_BuildItems` only). The clearest small
   case of *reachable but unspeakable* in the strategy layer: Left/Right already
   switch these tabs for a sighted keyboard player (the screen handles
   `FXS_ARROW_LEFT`/`_RIGHT` itself), but `CreateTabButton` calls
   `DisableNavigation()` on every button so none can be focused, and the new
   category's NAME goes into Flash through `SetCategory`, which retains nothing.
   A blind player could switch tabs all day and never learn which one they were
   on. Activation calls the screen's own `SwitchTab`.
2. **The list.** One node per row: name, the quantity column where the row draws
   one, and the colour bits as *unavailable* / *cannot afford* / *attention*.
3. **The card**, as its own stop with **one node per LINE** — title, cost, time,
   requirements, description. A separate stop because a research list is fifteen
   entries long and a card is a paragraph: folding one into the other would make
   every arrow press a paragraph. One node per line because speech is serial and
   *what does it cost* should not require sitting through the write-up.

The card's nodes read at **announce** time, not build time, falling back to the
build-time text. The card is repopulated by the game the instant our write-back
moves the list selection (`List.OnSelectionChanged = SelectedItemChanged`),
whereas the graph is up to one poll old — so a Tab pressed hard on the heels of
an arrow would otherwise describe the row the player just left.

## 14.6 Card branches, mirrored

`UIInventory.SelectedItemChanged` picks the populator and the companion follows
it exactly:

| Row holds | Card | Cost block |
|---|---|---|
| `XComDatabaseEntry` | `PopulateXComDatabaseCard` | none |
| `ItemTemplate` | `PopulateItemCard` | `PopulateCostData`, **BuildItems only** |
| `ItemComodity`, `bUseSimpleCard` | `PopulateSimpleCommodityCard` | `PopulateSimpleCommodityCostData` |
| `ItemComodity`, otherwise | `PopulateResearchCard` | `PopulateResearchCostData`, **except in `UIResearchArchives`** |

Three details that only the source gives up:

* `OrderHours == 0` means **"instant"** on the research card and **"no time row
  at all"** on the simple commodity card. The same field, read two ways.
* A finished, non-repeatable tech shows **no time at all** — the card blanks both
  the label and the value — so a researched tech must not keep advertising a
  duration.
* `bTech` picks a *different* requirement formatter, not a different wording:
  `GetTechReqString` folds the cost's own science and engineering scores into the
  sentence, which `GetStrategyReqString` never sees.

## 14.7 What the first live run must answer

1. **The Research lab, end to end.** Does each tech read name + *cannot afford*
   where the game greys it, and does Tab reach a card with cost, days and the
   write-up? Does Enter start the research?
2. **The card's staleness guard.** Arrow to a tech and Tab immediately — the
   card must describe the tech just selected, never the previous one.
3. **`m_strCostLabel` and `m_strTimeToBuildLabel` must not be empty.** They are
   read off the LIVE `UIItemCard`, but the localized-var trap of §13.7 says to
   check: `just dev-props "cdo=UIItemCard"`, and audit the speech ring for the
   **double space** that an empty caption leaves behind.
4. **Build Items' tab strip** — three names, the selected one marked, an empty
   category marked unavailable, and Enter switching.
5. **The post-mission loot screen still closes on Enter.** §14.4 is a reasoned
   fix, not a measured one.
6. Shape-count the ring afterwards
   (`grep -oP 'TTS!?: "\K[^"]*' X2Access.log | sed 's/[0-9]\+/N/g' | sort |
   uniq -c | sort -rn`): a healthy run has one line per arrow press and a
   *cannot afford* clause that actually appears.

## 14.8 Known gaps

* `UIInventory_LootRecovered`'s section dividers ("ARTIFACTS RECOVERED") are
  `UIInventory_HeaderListItem`, a pure Flash pipe retaining nothing. The
  companion could rebuild them from the screen's own localized strings, but the
  section boundaries would have to be re-derived; not built.
* `UIInventory.SetCategory`/`SetBuiltLabel` are Flash-only on the non-tabbed
  screens too — the "ITEMS" / total-built captions are unread. Low value beside
  the header, which IS retained (`UIX2PanelHeader.title`/`.label`, kept under a
  dirty check right before the Flash op).
* `CommodityOwned` ("owned") is an English word inside a localized readout, the
  same class of gap as the ant farm's `1 of 1 staff slots filled`.

---

## 14.9 ✅ FIRST LIVE RUN (2026-08-21) — and the bug that was not in this layer

The Research lab read. Engineering's **storage** read end to end and is the
clearest evidence the design works: eleven items, each `name, N owned, button`,
and Tab reaching a two-node card — *"Ядро элерия, 1 of 2"* then the full
description as *"2 of 2"*. Build Items read its rows, its quantities and its
card. Three defects, and the first one was not a commodity-list bug at all.

### The 2048-character cap — a silent truncation in the bridge

**Symptom:** the XCOM Archives read all 39 journal entries and Tab found no card
stop, so the entry TEXT — the whole point of that screen — was unreachable.

Everything `AppendCard` guards on was measured live on Build Items (the same
symptom, same cause) and all three passed: `ItemCard != none`,
`ItemCard.bIsVisible = true`, `List.SelectedIndex = 0`, `ItemCount = 1`. The
game's own `Launch.log` carried no `Accessed None` and no script warning. So the
companion was emitting the record and native was not seeing it.

**`UE3Reflect::ReadStringProperty` read every companion payload into a fixed
`wchar_t[2048]`** and clipped anything longer without a word. Reconstructing the
archives payload from the 39 titles the speech ring had already captured gives
**2051 characters** against the 2047 that fit. Four characters over — and the
card record is emitted LAST, so it was the part that fell off.

Three things make this worth writing down rather than just fixing:

* **It is one choke point for the entire project.** Every `NativeResult` read
  goes through that function — the tile cursor, the shot HUD, the object
  scanner, the hacking pad, every recipe's wire records, and
  `X2AccessNarrator`'s 24-line combat drain, which in a busy turn would have
  been dropping the tail of the narration for months.
* **The failure mode is invisible by construction.** Truncating the tail of a
  screen reads to a blind player as *the screen has nothing more*, which is
  indistinguishable from the truth and so never gets reported as a bug. It
  surfaced here only because the archives happened to be four characters over.
* **Our own layer looked like the culprit.** The bug presented as "the recipe
  never built that stop", and the whole first round of hypotheses — `bIsVisible`,
  `SelectedIndex`, a script error in the companion — was about this file. Each
  was cleared by `/props` against the live screen, which is what left the bridge
  as the only remaining candidate. The dev harness is what made that possible;
  without it this would have been a guess-and-rebuild loop.

Fixed by reading the length first (`FStringLengthRaw`), sizing the buffer to it,
and refusing an implausible count with a LOG line rather than a silent trim.

### The tab strip read one category off

`EUIItemType` declares **`Misc=0, Weapon=1, Armor=2`** while `BuildScreen`
*calls* `CreateTabButton` in weapon, armor, misc order and *indexes* `TabButtons`
by the enum. So Flash slot 0 is Utility, and the strip draws
*ПРЕДМЕТЫ · ОРУЖИЕ · БРОНЯ* left to right — confirmed by screenshot. §14.5 was
built on the call order and got every caption and every greyed-flag one out.

The speech ring shows exactly what that cost:
`ОРУЖИЕ, tab, unavailable, selected, 1 of 3` was announced while slot 0 was the
Utility tab with three items in it, and Enter switched to a different category
from the one just spoken. The INDEX leads; the label follows it.

### A bare "selected"

The tab's post-activation line captured its state at build time, so it said a
contextless *"selected"* when the player pressed the tab they were already on
and nothing at all when they actually switched. It now re-asks and names the
category landed in. `SwitchTab` respawns every row, so the cache key has already
changed by the time it runs and the re-ask is genuinely fresh.

### Still unexercised

The card's staleness guard (arrow then Tab within one poll), the post-mission
loot screen's Enter-still-closes behaviour, and every `UISimpleCommodityScreen`
that is not the Research lab.

## 15. The personnel roster — and the room button that had no voice (2026-08-21)

Two findings that turned out to be one thread: the Bar announced *"Nothing to do
here"* at a screen with a visible button on it, that button is *Obituaries*, and
what it opens is the memorial roster — the first `UIPersonnel` a new commander
sees. Fixing the first is what makes the second reachable by keyboard at all.

## 15.1 A room's verbs live in THREE places

§13 built the room reader around two of them — the staff strip and
`UIAvengerHUD.Shortcuts` — and treated "neither has anything" as an empty room.
It is not. `UIFacility` also owns:

| Where | Class | Who has one |
|---|---|---|
| `m_kStaffSlotContainer` | `UIFacilityStaffContainer` | buildable facilities only (§13.2) |
| **`m_kRoomContainer`** | `UIRoomContainer` -> `UIFacility_RoomFunc` | **six facilities, two of them FIXED** |
| **`UpgradeButton`** | `UILargeButton` | any facility that can be or has been upgraded |
| `UIAvengerHUD.Shortcuts` | `UIAvengerShortcuts` -> `UIList` | rooms in the shortcut bar (§13.4) |

The bottom bar is added by the subclass's `CreateFacilityButtons()`, and there
are exactly six overrides in the shipped source, each making exactly ONE
`AddFacilityButton` call:

| Screen | Localized label | Opens |
|---|---|---|
| `UIFacility_BarMemorial` | `m_strObituaries` — *БОЕВЫЕ ПОТЕРИ* | `UIPersonnel_BarMemorial` |
| `UIFacility_LivingQuarters` | `m_strPersonnel` — *ПЕРСОНАЛ* | `UIPersonnel_LivingQuarters` |
| `UIFacility_Academy` | `m_strViewUnlocks` — *НОВЫЕ ТАКТИКИ* | `UIOfficerTrainingSchool` |
| `UIFacility_ProvingGround` | `m_strStartProject` — *ВЫБЕРИТЕ ИССЛЕДОВАНИЕ* | the project list |
| `UIFacility_TrainingCenter` | `m_strTrainAbilities` — *ОБУЧЕНИЕ СПОСОБНОСТЯМ* | ability training |
| `UIFacility_CovertActions` | `m_strViewActions` — *СЕКРЕТНЫЕ ЗАДАНИЯ* | `UICovertActions` |

All six values are present in `XComGame.<loc>` under their own class sections
(checked, against the §13.7 declared-but-never-populated trap).

The two that matter most are the two FIXED rooms — the Bar and the Living
Quarters. Those have no staff slots (§13.2) **and** no shortcut category
(`UIAvengerShortcuts.CurrentCategory` reads -1), so the bottom bar is the only
content the screen has. Missing it did not degrade those rooms; it emptied them.

## 15.2 The label is a parameter, not a property

    simulated function UIFacility_RoomFunc InitRoomFunc(string label, delegate<...> del)
    {
        InitPanel();
        onRoomFunctionDelegate = del;
        MC.FunctionString("update", label);   // <- straight into Flash, retained nowhere
        ProcessMouseEvents(OnClickRoomFunc);
        return self;
    }

`AUIFacility_RoomFunc` has exactly one declared property, the delegate. So the
words come off the SCREEN's own `localized` var, matched by class — a switch
that ROUTES and never supplies a word of its own (`X2AccessFacilityReader`).

⛔ Reading the delegate's `FName` instead — the one other thing the widget keeps
— would say *"OnShowObituaries"* to a Russian player.

The upgrade button needs none of this: `ShowUpgradeButton` goes through
`UIButton.SetText`, so its `Text` is retained and already carries which of
*Upgrade* / *Review upgrade* / *Review upgrades* the facility is in.

## 15.3 Reading order comes from the game's own input routing

    UIFacility.OnUnrealCommand
      -> m_kStaffSlotContainer.OnUnrealCommand      (first refusal point)
      -> super.OnUnrealCommand -> Navigator -> m_kRoomContainer
      -> returns false only if the room handled nothing
          -> UIScreenStack.OnInput walks LIFO down to UIAvengerHUD.Shortcuts

So a room WITH a bottom bar consumes the arrows itself and never reaches the
shortcut list. The stops are ordered to match: crew, then the room's own bar and
upgrade button, then the submenu.

## 15.4 Activation is FXS_BUTTON_A, not Enter

    simulated function bool OnUnrealCommand(int cmd, int arg)
    {
        if (!CheckInputIsReleaseOrDirectionRepeat(cmd, arg)) return false;
        if (cmd == class'UIUtilities_Input'.const.FXS_BUTTON_A)
        { onRoomFunctionDelegate(); return true; }
        return super.OnUnrealCommand(cmd, arg);
    }

One constant, and it is a controller one — which is exactly why this bar is
mouse-or-gamepad in vanilla. `FXS_BUTTON_A` is safe to send even under the
Korean advance/back swap: the widget tests the literal, not
`GetAdvanceButtonInputCode()`.

## 15.5 UIPersonnel — one screen, ten doors

`UIPersonnel extends UIScreen` is the crew list wherever the game asks *which
person?*:

`UIPersonnel_Armory` · `_BarMemorial` · `_BoostSoldier` · `_BuildFacility` ·
`_ChooseResearch` · `_CovertAction` · `_LivingQuarters` · `_SpecialFeature` ·
`_SquadSelect` · `_TrainingCenter`

⚠ `UIPersonnel_DropDown` is **not** in the family — it `extends UIPanel` and is
the staff picker the debris-room recipe already drives.

The subclasses change which array `UpdateData` fills and which tabs
`m_arrNeededTabs` asks for. Layout, rows and input path are all the base
class's, so **one offset** covers the family: `AUIPersonnel::m_kList` at 0x45C.

## 15.6 The rows retain only a UnitRef

    class UIPersonnel_ListItem extends UIButton;
    var StateObjectReference UnitRef;          // the only data it keeps

    simulated function UpdateData()
    {
        ...
        AS_UpdateData(Caps(Unit.GetName(eNameType_Full)), "0",
                      class'UIUtilities_Strategy'.static.GetPersonnelStatus(Unit), ...);
    }

`AS_UpdateData` is `MC.BeginFunctionOp("UpdateData")` — it bypasses
`UIButton.SetText`, so the retained `Text` is EMPTY on a row visibly showing a
name. Third instance of the same trap (the debris-room picker, the commodity
rows, these). The companion re-derives, one branch per row class:

| Row class | Columns |
|---|---|
| `UIPersonnel_SoldierListItem` | rank, name, class, status(+time), location, mental state, promote |
| `UIPersonnel_DeceasedListItem` | name, kills, missions, last operation, date of death |
| `UIPersonnel_ListItem` | name, status, location (scientists and engineers) |

Two rulings on wording. ⛔ **No `Caps()`** — every row caps the name before
handing it to Flash, which is a visual style, not information, and a reader that
spells out all-caps words turns every soldier into an acronym. And the
memorial's four numeric columns borrow the SORT HEADER's own localized caption
(`m_strButtonLabels[]`), because a bare *"3"* under a heading no keyboard
reaches is not information. The soldier row's `"0"` skill column is a hardcoded
literal in the shipped source, so nothing is said about it.

## 15.7 What the keyboard already does, and the one verb it cannot

`UIPersonnel.OnUnrealCommand`, on mouse+keyboard:

| Key | Effect |
|---|---|
| Up / Down | `default:` -> `super` -> `m_kList.Navigator` — the list walks ✅ |
| Left / Right | `SwitchTab` (note: Right DECREMENTS — the game's own quirk) ✅ |
| Enter / Space | `OnAccept` -> `OnButtonCallback` ✅ |
| Escape | `OnCancel` ✅ |
| **sort column** | `FXS_DPAD_LEFT`/`RIGHT` — controller only ⛔ |
| **flip sort** | `FXS_BUTTON_X` — controller only ⛔ |

So this is a READER, not a rescue — except for sorting, which on mouse+keyboard
is reachable only by CLICKING a `UIFlipSortButton`. On a roster of twenty
soldiers the sort column IS the reading order, which makes it the one verb worth
re-providing.

Unlike the rows, those headers retain everything worth speaking — `Label`,
`Value`, `bArrowVisible` (this is the sort column) and `bArrowFlipped` (its
direction), each under a dirty check before its Flash op. Only the two WORDS are
ours, because the game draws both facts as a single triangle.

⛔ Activation goes through the header's own `OnMouseEvent(FXS_L_MOUSE_UP)`, not
through `SetSortType`. That handler owns three things a direct poke drops: it
deselects every OTHER header, it FLIPS the direction when the column was already
selected (instead of resetting it), and it calls `RefreshData()`.

⛔ Tab switching likewise goes through the screen's own `SwitchTab`, which
re-points `m_kList.OnItemClicked` at the right selection delegate. Assigning
`m_eCurrentTab` directly would leave the PREVIOUS tab's delegate running against
the new tab's list.

## 15.8 Three stops, and a landing spot that is not the first of them

Stops follow the screen top to bottom: tab strip, sort header, list. The tab
strip is emitted only when `m_arrNeededTabs.Length > 1`, mirroring
`RefreshTitle`, which HIDES the whole strip and moves that tab's name into the
screen header when there is only one.

⛔ But focus **starts on the list**. `UpdateList` ends with
`Navigator.SetSelected(m_kList)`, so the roster is where the game itself puts a
sighted player. Reading order and landing spot are different questions;
`GraphBuilder::SetStart` answers the second without inverting the first.

Enter goes to the **SCREEN** after the selection lands — `OnButtonCallback`
reads `m_kList.selectedIndex` and ignores everything else, the same trap
`UISaveGame.OnAccept` sets. A disabled row is refused rather than tried, because
every `OnXSelected` delegate opens by testing `IsDisabled`: the Armory sets it
on soldiers away on covert actions, the tutorial on everyone but the one soldier
the script wants.

Words are cached on the row pointers, ⛔ **not** keyed on the selection unlike
the commodity list's. Nothing here is the selection's shadow — there is no card
— so keying on it would walk the whole roster through `XCOMHISTORY` once per
arrow press for no new words. The facility labels get the same treatment for a
sharper reason: the frame differ rebuilds ten times a second, and
`AddFacilityButton` runs once, in `InitScreen`.

## 15.9 What the first live pass must answer

1. The Bar reads its button by its localized name, and `FXS_BUTTON_A` presses it.
2. The memorial roster's rows carry name, kills, missions, operation and date,
   each number with its caption — not four bare integers.
3. Focus lands on the LIST, not on the sort header above it.
4. Pressing a sort column re-sorts and the re-announcement names the new
   direction (this is the path with the most moving parts).
5. Living Quarters -> Personnel reads soldiers with rank, class, status and
   location, and the tab strip names which of the three tabs is up.
6. Shape-count the ring afterwards. A roster of one status value across twenty
   soldiers would be this layer's version of the tile cursor's 260 "High cover".

## 15.10 The roster is a TABLE — GraphSheet (2026-08-21)

The first build flattened each row into one sentence. That is right for a LIST
and wrong for a table, and this screen is a table: four columns under headings
the game draws once, at the top, and never again.

Three problems speech has with that which a sighted reader does not:

- a cell read alone is a value with nothing to anchor it — *"3"* under a heading
  you cannot see;
- reading the whole row every time is the only alternative, and twenty soldiers
  by six facts is a paragraph per arrow press;
- focus snapping back to the first cell makes a COLUMN impossible to read down,
  which is the single most useful thing a table offers ("who is wounded?" should
  be twenty words, not twenty paragraphs).

`GraphSheet` (ported from WrathAccess into `src/Graph/`) answers all three with
graph primitives and no announcer changes:

| Framing rule | Graph mechanism |
|---|---|
| column header on column change | Left/Right **edge label** (the destination column's heading) |
| row name when off the primary | Up/Down **edge label** into a non-primary cell |
| whole-row readout | the **primary's own extra announcement parts** |
| keeping your column | `NodeVtable::Column` + `KeyGraph::SlideToColumn` |
| never landing on a heading | `NodeVtable::LandGroup` |

So column 0 IS the flat list, and the cells to its right are the same facts made
addressable — one graph, two readings.

Two kernel additions were needed and are covered by 11 new conformance tests.
`Column` is consulted only on NON-directional jumps (a row vanishing under you);
an ordinary arrow move already went where the player pointed. `LandGroup` is the
general row-vanish rule: land on the nearest survivor of the same group, next
first then previous, never a header or a lead line.

⛔ Sparse rows are first-class. A null cell keeps its column NUMBER while being
unlandable, which is what lets Up/Down match columns across ragged rows (a
scientist has no rank) and fall to the primary where a row has no cell there.

**Columns come from the game, and that constrains what a column can be.** Every
heading is `m_strButtonLabels[]` — the same localized array the sort headers are
drawn from, all nine populated. There is no heading for a soldier's recovery
countdown (the only time heading is *ДАТА*, right for the memorial's date of
death and wrong here) and none at all for mental state, so both fold into the
STATUS cell — which is also where the row draws them, stacked. A column with a
blank heading is worse than no column.

## 16. UIChooseFacility — the screen that put a facility on the ship (2026-08-21)

Reported live: *"I selected empty room, and then mod became silent."* That is
`UIChooseFacility`, the list of facilities you can build in an excavated room —
the only route by which a facility ever gets onto the Avenger, and it said
nothing at all.

It LOOKS like a commodity screen: a `UIList` beside a panel of cost, power,
upkeep, build time, requirements and a description. It is not one. It
`extends UIScreen`, not `UIInventory`, so `FindCommodityScreen`'s class-chain
test never matched it and the thirteen-screen recipe never saw it.

## 16.1 The two halves fail in OPPOSITE directions

| Half | What it does | Who reads it |
|---|---|---|
| the list | `PopulateList` calls `UIListItemString.SetText`, `SetDisabled(!CanBuildFacility)`, `NeedsAttention(bPriority)` | **native** — names and both state bits are retained |
| the panel | `UpdateSelection` resolves everything into LOCALS and pushes them through `AS_SetDescription` / `AS_SetResources` | **companion** — nothing at all is retained |

That is the `UIItemCard` problem again, on the screen where it costs the most:
every number that decides whether to spend a month's supplies on this room is a
local on its way into Flash.

⛔ The rows being the GOOD case is worth noting for its own sake — it is the
first list in this layer whose text native can just read. `PopulateList` going
through `SetText` rather than around it is the exception, not the rule.

## 16.2 The panel, re-derived through the screen's own functions

Not reimplemented — asked again:

    GetStrategyCostString(Cost, FacilityBuildCostScalars, GetPendingFacilityDiscountPercent(...))
    GetPowerRequirement(Facility)      // knows a shielded coil doubles a generator, zeroes the rest
    GetStrategyReqString(Requirements)
    GetBuildTime(Facility)             // XComHQ.GetFacilityBuildEstimateString
    CanBuildFacility / HasEnoughPower  // the warning branch, in the game's own order

⛔ It reads `m_selectedFacility` rather than re-indexing `m_arrFacilities`: that
field IS what `UpdateSelection` set and what `OnAccept` will build. Re-deriving
the index would introduce a second opinion about which row is current.

⚠ POWER is drawn as an icon plus a bare number, with the SIGN carrying the
meaning — positive is produced, negative is consumed, and the panel shows the
absolute value either way. Speech has to supply the word the icon stood in for.

## 16.3 Vanilla's keyboard, and what the recipe adds

| Key | Effect |
|---|---|
| Up / Down | `default:` → `super` → Navigator → `m_List` ✅ |
| Enter / Space | `OnAccept` ✅ |
| Escape | `OnCancel` ✅ |
| Left / Right | deliberately swallowed (`bHandled = true`, no body) |

So the keyboard was never the problem — the silence was. Two stops: the list,
then the panel with one node per LINE, split for the same reason the commodity
card is (the description is a paragraph; *what does it cost* should not require
sitting through it).

⛔ Enter goes to the SCREEN after the selection lands. `OnAccept` reads the
SCREEN's own `SelectedIndex`, a field only `UpdateSelection` writes and only
`UIList::SetSelectedIndex` triggers — so committing without selecting first
would build a different facility from the one just spoken. A disabled row is
passed through rather than refused: `OnAccept` re-tests and plays its own
refusal, which keeps the refusal where the game can be right about why.

## 16.4 ✅ FIRST LIVE RUN (2026-08-21) — and the gate that was only half a gate

The choose-facility recipe worked on the first press:

    22:25:21  passed vk 0x0D to the game
    22:25:22  found UIChooseFacility instance
    22:25:22  TTS: "ПОСТРОИТЬ ОТСЕК, ВЫБЕРИТЕ ОТСЕК"
    22:25:22  TTS: "Центр подготовки, button, 1 of 6"
    22:25:22  MenuNavigator: attached to choose facility (6 focus targets)

Six facilities by name with *Мастерская* flagged unavailable, and Tab gave the
card line by line: *125 Материалы*, *ЭНЕРГИЯ: -3.0000*, *ВРЕМЯ СТРОИТЕЛЬСТВА,
12 дн.*, *ЕЖЕМЕСЯЧНАЯ СТОИМОСТЬ ОБСЛУЖИВАНИЯ: §30*, then the write-up.

⛔ `-3.0000` — UnrealScript's `Abs` is FLOAT, so `string()` on its result prints
four decimals. The game's own line wraps it in `int()`; dropping that cast was
the whole bug. Fixed the same day.

**But the same session found build mode silent**, and that one is the more
instructive failure. The gate for the ant farm exists in BOTH halves:
`ReadAvengerGate` in C++ had been taught (§13) to tolerate `UIBuildFacilities`
sitting above the grid, but the companion's own `GetGrid` had not:

    Grid = UIFacilityGrid(Stack.GetCurrentScreen());   // UIBuildFacilities in build mode -> none

So native said *go ahead* on every 150 ms poll while script said *not on the
grid*. Measured: ten arrow presses over four seconds, the gate logging ACTIVE
throughout, and not one word spoken — and because the `none` branch is the "left
the ant farm" branch, it cleared `bWasOnGrid` too, forgetting where the cursor
had been.

**A gate is only as good as its other half.** When a surface has a native gate
AND a script gate, changing one is changing half a rule.

The fix reads `` `HQPRES.m_kFacilityGrid ``, which is not a guess about layering
— it is the exact object `UIBuildFacilities.OnUnrealCommand` forwards its keys
to. After it, build mode reads the line the mode exists for:

    Инопланетные обломки. row 2, column 1. [НЕДОСТУПНО]. РАСЧИСТИТЕ СОСЕДНИЙ ОТСЕК, ЧТОБЫ РАЗБЛОКИРОВАТЬ
    Инопланетные обломки. row 1, column 1. Расчистить инопланетные обломки. НАГРАДА: Материалы x21
    Открытая энергокатушка. row 3, column 2. [НЕДОСТУПНО]

One wording defect the same ring gave up: *"5 дн.. 1 of 1 staff slots filled"* —
a doubled full stop. The ant farm is narrate-only, so it joins its own phrases
and never inherited the kernel's `AppendPhrase` rule. Any surface composing
speech outside a graph recipe owes the same check.

## 17. Staffing a room UNDER CONSTRUCTION — ✅ verified live (2026-08-22)

How a sighted player speeds up a facility being built, traced end to end, and
the answer is that it needs no new recipe at all.

`UIFacilityGrid_FacilityOverlay.OnConfirm`, outside build mode, sends a room
that is `ClearingRoom || UnderConstruction` through
`UIUtilities_Strategy.SelectRoom` → **`UIRoom`** — the same screen as a debris
room. So the `avenger debris room` recipe already covers it.

## 17.1 What differs, and who handles it

All three status accessors branch on `UnderConstruction` themselves, so the
whole column below came out right with no branch of ours:

| | Debris room | Under construction |
|---|---|---|
| `GetExcavationStatusString` | *ВЕДЕТСЯ РАСЧИСТКА* | *ИДЕТ СТРОИТЕЛЬСТВО* / *СТРОИТЕЛЬСТВО ПРИОСТАНОВЛЕНО* |
| `GetExcavationTimeEstimateString` | estimate to clear | remaining, or projected when paused |
| `GetExcavationRewardString` | the loot string | the facility's `DisplayName` |
| reward heading (`UpdateData`) | `m_strExcavationReward` | `m_strFacilityLabel` |
| staff slots | all of them | ⛔ **exactly one** (`if (Room.UnderConstruction) break;` in `UIRoomStaffContainer.Refresh`) |
| excavate button | shown | hidden — `RealizeNavHelp` calls `HideExcavateButton` for a room with no special feature left |

That last row needed nothing either: native already gates the excavate node on
the button's `bIsVisible`.

This is the payoff of the ask-the-screen's-own-functions rule stated in §13. A
reimplementation would have had to grow a construction branch in six places.

## 17.2 The one thing that WAS wrong

The room's NAME took `Room.m_strFacilityLabel` — which is not a name. It is the
string `"ОТСЕК"`, the column heading printed over the facility line. So a
construction site announced itself as the word **ROOM**, while the heading
appeared twice and the facility name once, in the wrong place.

Fixed to read the facility being built, the same way the grid overlay does one
screen up (`UpdateConstructionFacility`) and the same way this screen's own
`GetExcavationRewardString` does — one read, three surfaces that agree.

⛔ **A label is not a name**, and in this codebase both live in `m_str*`
variables next to each other. That is exactly why the mistake is easy.

## 17.3 The live run

    Партизанская школа. row 1, column 2. ИДЕТ СТРОИТЕЛЬСТВО. 13 дн. 1 engineer slot free
    Партизанская школа
    ИДЕТ СТРОИТЕЛЬСТВО, ОСТАЛОСЬ ВРЕМЕНИ: 13 ДН. ОТСЕК, ПАРТИЗАНСКАЯ ШКОЛА
    ВАКАНСИЯ: ТРЕБУЕТСЯ ИНЖЕНЕР, Уменьшает время строительства. button
    Rafiya Buthelezi, НЕ РАБОТАЕТ, button
    ...
    Rafiya Buthelezi, ВРЕМЯ СТРОИТЕЛЬСТВА: -50%, button
    ИДЕТ СТРОИТЕЛЬСТВО, ОСТАЛОСЬ ВРЕМЕНИ: 7 ДН. ОТСЕК, ПАРТИЗАНСКАЯ ШКОЛА
    Партизанская школа. row 1, column 2. ИДЕТ СТРОИТЕЛЬСТВО. 7 дн. 1 of 1 staff slots filled

Thirteen days to seven, by keyboard, on a screen vanilla gives no keyboard at
all.

The same ring gave up one redundancy: the ant-farm line read *"0 of 1 staff
slots filled. 1 engineer slot free"* — the same fact twice, and the second half
also names the kind. A room under construction has exactly one slot, so it hit
every time. The ratio is now spoken only when something IS staffed, which leaves
the two cases where it earns its place: fully staffed (no empties clause) and
partly staffed (where the split is the point).

## 17.4 Known gaps (Avenger layer)

- `UIFacility_Infirmary` spawns its own `PatientList` (`UIList`) — the only
  facility subclass that adds navigable content of its own. Unread.
- ⚠ Entering the Avenger from the geoscape, the first one or two grid
  announcements arrive with a POSITION and no room name (*"top middle"* twice,
  measured live) — the overlays are announced before the game has written their
  `Label`. It settles immediately after. A readiness gate on a non-empty label
  would fix it.
- A mod adding a SECOND bottom-bar button gets `Vocab::RoomFunctionFallback`
  ("Room action") rather than a wrong label; the widget retains nothing else.
- The soldier row's bond icon and its tooltip (`BondmateTooltip`, a real
  localized sentence naming the bondmate) are not spoken.
- `UIPersonnel_DropDown`, the staff picker, shares none of the roster's layout. It is read
  as the picker shape of both room recipes (§18).

## 18. Staffing a BUILT facility, and the upgrade screen (2026-09-03, built, unexercised)

Reported: *"I can't assign engineers to the Power Relay or soldiers to the Training Center."*
§13.6 had said it in advance — *a staffed room has never been exercised (none exists to test
on)* — and the reason was structural, not a missed test: `ReadRoom` took `StaffSlots.Length`
as a number and `BuildRoom` built nothing from it, while the debris room (§13.7, §17) had a
full slot-and-picker treatment of its own. So an engineer could clear a room by keyboard and
could not be assigned to the facility built in it.

## 18.1 One widget class, two readers — now one implementation

`UIFacility.m_kStaffSlotContainer` (`UIFacilityStaffContainer`) and `UIRoom`'s
(`UIRoomStaffContainer`) both extend `UIStaffContainer`; their children are `UIStaffSlot`s
(`UIFacility_StaffSlot` and its five subclasses, `UIRoom_StaffSlot`); the picker is one
`UIPersonnel_DropDown` spawned on the container at the same offset (0x428, already pinned).
The state object under both is `XComGameState_StaffSlot`, whose `GetNameDisplayString` /
`GetBonusDisplayString` are what `UIStaffSlot.UpdateData` pushed into Flash and dropped.

So the slot and candidate records moved out of `X2AccessRoomReader` into a static helper,
`X2AccessStaffSlots`, and both readers call it; native's `StaffSlotVtable` and
`BuildStaffPicker` build both rooms' nodes. Three facts the facility side added:

- **`HandleClick` is the branch point, and every state is activatable.** Locked → the upgrade
  screen; greyed → an empty picker; filled project slot → the subclass's `ShowDropDown`
  override raises the stop-training confirmation (`UIFacility_AcademySlot`,
  `_AdvancedWarfareCenterSlot`, `_PsiLabSlot`, `_InfirmarySlot`, `_BondSlot`). The vanilla
  keyboard reaches the same call on **F2/F3/F4** only.
- **Container index ≠ facility index.** `UIFacilityStaffContainer.Refresh` skips locked slots
  with no upgrade to buy and template-hidden ones, so the widget's own `StaffSlotRef` is the
  link and nothing indexes `Facility.StaffSlots` by position.
- **The hover tooltip is re-run, never read.** `RefreshTooltip` is a mouse delegate — the
  tooltip manager holds the class default until something hovers — so the companion re-runs
  its branches (locked / soldier / engineer / scientist × available) and the bond slot's
  override, in that precedence.

Cache: the facility's words now key on funcs + slot widgets + the picker pointer and re-ask on
every render while the picker is open (the debris room's rule, for the same in-place
`UpdateData` reason).

## 18.2 The upgrade screen is `UIChooseUpgrade`

`XComHQPresentationLayer.UIFacilityUpgrade()` (`:1994`) spawns `UIChooseUpgrade`. The
`UIFacilityUpgrade` class the census had filed as "natively readable" ships and is never
instantiated. `UIChooseUpgrade` is `UIChooseFacility` with the numbers changed: `m_List` at
0x418 (pinned on its own class), `UIListItemString` rows through `SetText`, `SelectedIndex`
written only by `UpdateSelection`, a panel of locals pushed through `AS_SetDescription` /
`AS_SetResources`. The two recipes share `BuildChoiceScreen`; `X2AccessUpgradeReader` mirrors
`UpdateSelection` through the screen's own `GetPowerRequirement` / `HasEnoughPower` /
`UpgradeAlreadyPerformed` / `CanBuildUpgrade`, and adds a COMPLETED line
(`UIFacilityUpgrade_ListItem.m_strCompleted`, populated in INT and RUS) for an installed
upgrade, since the panel otherwise cannot distinguish "already have" from "cannot afford" on a
greyed row.

## 18.3 First live pass must answer

The checklist is `next-steps.md` (live-run debt). The two things only a run can say: whether
`OnReceiveFocus` on a slot (our P11 write-back onto the widget) disturbs anything the game
does with `SelectedStaffSlot`, and whether the picker's rows are present on the FIRST render
after it opens — `PopulateListSequentially` adds them one per realized item, so an early
render may see an empty list and the candidate-only graph must be re-rendered by the differ
as they arrive.

## 19. The black market (2026-09-03, built from source, unexercised)

**Status: BUILT, not run.** `FindBlackMarketScreen` / `ReadBlackMarket` /
`FindBlackMarketSellScreen` / `ReadBlackMarketSell` in `src/game_ui_avenger.cpp`, the
`black market` and `black market sell` recipes in `src/recipes/recipe_avenger.cpp`, companion
`X2AccessBlackMarketReader.uc`. Rules: `surfaces/avenger.md` "Black market". Measured from
`SrcOrig` and the generated SDK only — no `/gui`, no `/props`, no screenshot yet.

## 19.1 Three screens, one already read

`XComHQPresentationLayer.UIBlackMarket()` spawns `UIBlackMarket` (the POI's
`UIStrategyMapItem_BlackMarket` opens it, and so does a finished scan); its two buttons call
`UIBlackMarketBuy()` → `UIBlackMarket_Buy extends UISimpleCommodityScreen` (§14's family,
already read) and `UIBlackMarketSell()` → `UIBlackMarket_Sell extends UIScreen`, which is NOT
in the family: its own `UIList` of `UIBlackMarket_SellItem extends UIPanel` rows and its own
`UpdateItemCard` push. The dead `UIStrategyMap_BlackMarket` (`ui-inventory.md`) is unrelated.

## 19.2 The entry menu — what a sighted player sees, what is retained

`BuildScreen` draws: a random welcome line (`m_strWelcome[Rand(7)]` → `SetMenuQuote`), the
interest block (`SetMenuInterest` with `m_strInterestTitle` and `GetInterestsString()`), BUY
(`Button1`, 0x558) and SELL INVENTORY (`Button2`, 0x560), a hidden `Button3`, the greeble
footer (SECURING LINE / RECEIVING TRANSMISSION / BLACK MARKET — decorative, not read), and the
HUD's Back nav help. `RefreshButtons` (also on every `OnReceiveFocus`) greys BUY with
`m_strEmptyThisMonth` and SELL with `m_strEmptyInventory` as `SetDisabled` tooltips.

| Fact | Retained where | Read by |
|---|---|---|
| button labels | `UIButton.Text` (InitButton → SetText) | native |
| greyed state | `UIButton.IsDisabled` | native |
| greyed reason | the tooltip manager (`SetDisabled(true, reason)`) | native `ReadPanelTooltip` |
| interest caption | `m_strInterestTitle` (0x520) | native |
| interest sentence | nowhere — `GetInterestsString()` is a game-state expansion | companion, re-run |
| welcome line | nowhere — the random index is not stored | Flash capture, best effort |

**Keyboard in vanilla: none.** `Navigator.Clear()` in `BuildScreen`; `OnUnrealCommand` accepts
`FXS_BUTTON_A` (buy) and `FXS_BUTTON_X` (sell) only, plus Escape to close. So the recipe's
activation is `UIButton.Click()` — the delegate path, with the screen's own guards.

## 19.3 The trading post — a table with the words in Flash

`UIBlackMarket_SellItem.PopulateData` pushes FIVE strings through `populateData`: the name,
`Item.Quantity - NumSelling`, `§Price`, `NumSelling` (or "-" when zero), and `§Price×NumSelling`
(or "" when zero). It retains `NumSelling` (0x400), `ItemRef` (0x404), `ItemTemplate`, `Price`
(0x410) and the `BlackMarketItemPrice`. `UpdateSellInfo` pushes the captions — INVENTORY, SELL,
TOTAL, CONFIRM, QTY — all localized vars on the screen (0x430-0x480); `UpdateSellTotal` pushes
the running total (`SaleAmount`, 0x410, retained); `UpdateItemCard` pushes image, title,
COST caption, price, VERY INTERESTED (or ""), an empty warning slot, and the brief summary.

**Keyboard in vanilla: complete but wordless.** `Navigator.SetSelected(List)`, Up/Down through
the list, the row's own `OnUnrealCommand` answers Left/Right with `ChangeQuantity(∓1)`, the
screen's `OnUnrealCommand` answers Enter/Space with `OnConfirmButtonClicked` (no confirmation
dialog — that exists only on the controller's `FXS_BUTTON_X`) and Escape with `CloseScreen`.

**Design calls, each to be confirmed live:**

1. A `GraphSheet` with four columns, headings QTY / COST / SELL / TOTAL in the row's push
   order. ⚠ Which caption sits over which column on the Flash side is NOT measured — the
   Flash layout is opaque from source — and `m_strInventoryLabel` is taken to be the list's
   heading rather than a column's. A screenshot settles it.
2. The quantity verb on `+`/`-` (the kernel's `TryAdjust`), because a sheet spends Left/Right.
3. Enter routed to the SCREEN from every node, as the screen itself does.
4. The name is `class'UIBlackMarket'.default.m_strSell`: `[UIBlackMarket_Sell]` ships an
   `m_strTitle` in the loc file, but the class declares no such var.

## 19.4 What the first live pass must answer

The checklist is `next-steps.md` (live-run debt). The three things only a run can say: the
heading pairing above; whether `SendRowCommand` with the arrow's PRESS action reaches
`ChangeQuantity` (the helper's convention, unexercised on a row of this class); and what the
player hears after a sale — the rows respawn, so the differ's landing is the feedback, and if
the freed addresses are reused the fallback is the row's own "SELL 0".
