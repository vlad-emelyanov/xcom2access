# Strategy and transient surfaces

Implementation rules for the globe, the screens between missions, and everything that appears then vanishes. Each ⛔ was earned by a live bug; each ⚠ is a
known limit or an open decision. **Read the section for a surface before editing
it** — `CLAUDE.md`'s Surfaces table points here for exactly that reason.

Cross-cutting rules (buffer sizing, the screen-accept trap, the empty-field trap,
speech joining, parity) live in `CLAUDE.md`; only what is specific to these
screens is here.

## Geoscape tray

The globe's pins are not the ant farm's one-call ungate — selection is per-frame and
`ISCONTROLLERACTIVE`-gated — but the TRAY along the bottom already answers the arrows on
mouse+keyboard, and what the mouse-active guard withholds is only the visible half:
`MissionIcon.OnReceiveFocus` early-returns, so there are no brackets, no camera fly-to and no
tooltip refresh. The recipe supplies those three and the voice; every word but one is the game's
own hover tooltip.

- ⛔ **Hover is moved as a symmetric IN/OUT pair**, because IN saves the camera location and OUT
  restores it — an unmatched IN overwrites the saved location with a site the player never asked
  to return to.
- ⛔ **Focus write-back is THREE calls, not two, and the missing one cost the layer its only verb.**
  `UINavigator.SetSelected(Control)` does NOT fire `OnSelectedIndexChanged` (`UINavigator.uc:677` —
  it assigns `SelectedIndex`, calls `OnReceiveFocus()`, returns); `Next()`/`Prev()`/
  `SelectFirstAvailable*` do. So claiming Left/Right replaced the game's only route into
  `UIStrategyMap.OnNavigationChanged`, and `SelectedMapItem` froze on whatever `OnInit`'s one-shot
  `OnNavigationChanged(0)` had left there — tray icon 0, for the whole session. `Enter` acts on
  `SelectedMapItem` and not on the icon it is handed, so it flew nowhere; and when icon 0 happened
  to be the Haven the Avenger was parked on, the screen's Haven case answered `ToggleScan()` — the
  player pressed *fly here* and heard the scan start, indistinguishable from `Space`. The fix is
  `SetSelectedMapItem(pin, NavigationSelect: true)` called directly, NOT the delegate: the delegate
  drags in an icon-focus loop that is the game's other route into the camera save/restore pair the
  hover already owns, and it carries a `CanBeScanned()` filter that would leave the selection on
  the previous pin.
- ⛔ **Activation is the mouse's own click on the ICON — `OnMouseEvent(FXS_L_MOUSE_UP_DELAYED)`,
  400, never 391.** `OnClickedDelegate` was bound by `SetScanSite`/`SetMissionSite` to that icon's
  own site, so the target is decided by which icon gets the event and by nothing else. The
  screen-level `FXS_BUTTON_A` route is the one that reads `SelectedMapItem` and ignores what it is
  handed — the screen-accept trap in `CLAUDE.md` — and guarding that dependency is worse than not
  having it. ⚠ The icon's OWN `FXS_BUTTON_A` handler (`UIStrategyMap_MissionIcon.uc:228`) is a trap
  too: its else branch sends 391, which `UIIcon.OnMouseEvent` has no case for, so it would give you
  travel that works only on the site you are already parked on.
- Claiming the arrows costs nothing back (Ctrl+arrow still pans, by the leniency rule) and buys
  correctness: panning scrolls a pin off screen, `UpdateVisuals` gates on `bOnScreen`, and the
  reader would otherwise describe class defaults.
- Beside it a ring on its own keys — PageUp/Dn, Ctrl+them for the category, `O`, `Home`, `C`, `/`
  — an AID rather than parity, because it reads the fourteen regions the tray never holds.
- **A facility's doom count is on screen, on its pin**: `UIStrategyMapItem_AlienNetworkComponent`
  draws `MissionState.Doom` as the pin's level, so the ring's facility entry carries it, labelled
  with the meter's own title (`ПРОЕКТ "АВАТАР" 2`) — the word the game ties those blocks to, read
  off the HUD class default, which holds it. Not the tray: the tray's mission buttons draw no
  level. The first hearing added two rules: a mission entry names its REGION (four facilities read
  word-for-word alike without it, and the globe is under the pin), and the difficulty comes from
  `GetMissionDifficultyLabel(true)` — the coloured default voiced `<font color=…>` — while the
  scanner's native half now runs every companion payload through `CleanText`, the rule
  `script_call.h` already states for the other three bridge consumers.
- ⛔ **Every tray and ring entry LEADS with its kind, and the tooltip never says it.** A scan site
  and a mission read alike ("CONVOY AMBUSH" was a scan site); the player chose it expecting a
  mission, accepted the game's "We have not finished scanning at this location" dialog and the
  Avenger left. The map's own tooltip and pin text carry no kind word, so the lead is built from
  the words the screens around it use: `UISquadSelect.m_strMission` for a mission, OUR noun
  `GeoKindScanSite` for a scan site (`UIStrategyMap.m_strScanSite` is a nav-help verb, an imperative in
  Russian, and `m_ScanSiteLabel` is the HUD's MISSIONS header), and for a
  locked mission `UIMission.m_strLocked` ("MISSION LOCKED!"), which names both. A locked scan site
  adds `UIX2SimpleScreen.m_strResLocked`. `X2AccessGeoScanner.EntryLead` builds it for both the
  ring and the tray (`DescribeEntryLead`, asked at announce time with the pin's ObjectID), so the
  two cannot word it apart. The empty-word fallbacks are the mod keys `GeoKindScanSite`,
  `GeoLocked`.
- ⛔ **The padlock is Flash art computed in `UIStrategyMap_MissionIcon.SetMissionSite` /
  `SetScanSite`, so the lock is MIRRORED, branch for branch, never read.** Mission: never for
  Broadcast the Truth, `bNotAtThreshold` for a Chosen stronghold, else region not contacted and
  `bNotAtThreshold`. Scan site: black market locked when it NEEDS a scan, a haven never, else
  `!CanBeScanned()`. A change to either function in a mod is a change to ours. Hours to expiry stay
  refused (audit section 6), as does any secret text.
- **"Avenger here" and "scanning" are art the game draws without a word** (the landed Avenger, the
  scan button animated while `IsScanning() && IsAvengerLandedHere()`), so those two are ours.
- **Chosen territory is drawn on the REGION pin, under one gate** (`UIStrategyMapItem_Region`: the
  controlling Chosen has met XCOM, is not defeated, and the region is contacted), and the ring's
  region entry reads the game's own `GetChosenRegionText()` under exactly that gate.
- ⛔ **Clicking a scan site that cannot be scanned is a silent no-op by design**: the click path is
  `AttemptSelectionCheckInterruption`, whose first test is `CanInteract()`, which for a scan site is
  `CanBeScanned()`. The padlock and the lead are the only places the refusal is visible.

## The clock

The geoscape's clock is `XGGeoscape.m_fTimeScale`, and nothing on any widget retains it: Space starts and
stops a scan, picking another site stops one (the interruption dialog pauses it), a flight runs the
clock at the `InFlightTimeScale` config and the landing resets it to ONE_MINUTE. A blind player heard
nothing for any of it, the Avenger flying away included.

- **Polled in native, from outside the recipe** (`GeoScanner::OnTick`, the doom meter's shape): the scale
  is read at +0x274 of the `XGGeoscape` actor (pinned in `sdk_layout_checks.cpp`) and the flight state
  from the map's `m_eUIState`. `IsScanning()` is `m_fTimeScale == TWELVE_HOURS (43200)`, a flight is
  1800 or 3600, a landing 60, a pause 0 — so the scale alone tells a scan from a flight. A flight detaches
  the tray recipe, which is why the watch cannot be a node.
- ⛔ **One line per EDGE, never per poll**: scan started ("Scanning at <site>"), scan stopped, Avenger
  departing (with the destination when the companion has one). The names come from
  `X2AccessGeoScanner.DescribeClock`, asked only at a transition. A scan that starts or stops while a
  popup covers the map is NOT announced afterwards (the popup said it, and "scan stopped" after its close
  is stale); a DEPARTURE is, because the flight begins after the dialog that asked for it closes. A
  departure subsumes a stop that arrived in the same poll.
- ⛔ **`eSMS_Flight` is not a flight.** `DoomCameraPan`, `NonPanClearDoom`, the covert-action
  completed pan and the faction reveal all set it to hide the map UI with nothing moving, and the
  UI edge alone said "Avenger departing for <the site it is parked at>" on every doom pan. A UI
  edge is a departure only when `DescribeClock`'s `fly=1` (the Avenger or the Skyranger
  `IsCurrentlyInFlight`, which `FlyTo` submits before `OnTakeOff` switches the UI); a pan is
  re-asked every 500 ms while it lasts.
- ⛔ **A new map instance that comes up already in flight is a departure, not a baseline**, unless
  one was announced (still under way, or spoken in the last 10 s AND not landed since: a landing
  inside the 10 s would otherwise swallow the next flight). The game spawns a fresh
  `UIStrategyMap` around a flight start, and an alert raised just after the Bridge covers it before
  any poll sees it: Black Market INVESTIGATE flew silently.
- ⛔ **Every Geoscape arrival title waits out a grace** (1 s for a replaced instance, 600 ms for a
  fresh or returned one) and is dropped by a departure under way or spoken within a second before
  it (`WatchArrivals`, `GeoScanner::FlightUnderway`). Mission LAUNCH, Supply Drop INVESTIGATE and
  GOps CONFIRM start the flight on the same close the map comes back on, and both orders of
  "Geoscape" / "Avenger departing" were heard. A BLANK stack walk is no evidence that a screen left:
  the arrival watch and the parked-focus prune both hold on one.
- **The tray cursor survives map instances by structural key** (`gGeoFocusKey`, the pin's
  ObjectID, tray entity keys only): a non-resumed Geoscape attach suggests it, so an alert or a
  blade no longer lands the player on the first icon. Dropped on a load request, on any gate with
  the loading overlay up, and at the main menu: another save's ObjectIDs name other things.
- **The Geoscape title is said once per map INSTANCE** (`gGeoTitleSpokenMap`): an alert attaching
  between the watcher's title and the tray consumed the one-shot skip, and the tray's attach after
  the alert said "Geoscape" again. The per-instance park could not cover it: it is lost whenever the game
  spawns a new map, and (read from the code, not measured) a detach on a blank-walk poll refuses
  to park at all, since the map does not read as on the stack.
  ⛔ A title the arrival watch DROPS for a flight marks the instance too: the departing line stood
  in for it, and an alert up on arrival otherwise left the tray's attach to say "Geoscape" seven
  seconds after "Avenger departing".
- ⛔ **A landing overrides the focus memory** (`gGeoAvengerSite`, `XComHQ.CurrentLocation` via
  `DescribeClock`'s `hereid`): the location changes only by flying, so a Geoscape attach that finds
  it moved since the last attach is a landing — focus goes to the landing site's pin (parked cursor
  included) and "Avenger arrived" (or "... at <site>" when the tray holds no pin for it) leads it.
  Without it the tray came back on the site the player had left and never said the Avenger landed.
- **Pad Y on the tray reads the tooltip the MAP draws, not the row.** `UIStrategyMap.ShowTooltip` activates the
  `UITextTooltip` data row whose `Id` is the pin's `CachedTooltipId` (the Resistance HQ pin's scan tooltip lives
  under `ScannerTooltipId`); that row's `sTitle`/`sBody` are the text ("Scanning at this site provides a
  steady increase in Intel."), and `X2AccessGeoScanner.DescribePinTooltip` reads it. A pin with no such row
  (a mission) falls back to the row's own words; an unmet-faction slot, which the game gives no tooltip,
  re-speaks its label. Old line, still true: The keyboard's Space stays the game's scan
  toggle; the claim takes only the controller's synthetic Space (`InputArbiter::InjectingSynthetic`).
  While the ring is armed (A acts on the ring's selection) Y re-reads that selection instead, as O does.
- ⛔ **The geoscape object is found by class scan and dropped whenever the map instance changes.** A
  collected `XGGeoscape` from an earlier campaign is still a well-formed instance, the same corpse problem
  the screen finders have.
- **A refused Space is spoken with the game's own text.** `UIStrategyMap.OnUnrealCommand` runs `ToggleScan`
  only when `IsScanningAllowedAtCurrentLocation()` and says nothing otherwise; `m_strScanDisabled` ("NO SCAN
  AVAILABLE / Select a pin to fly to a scannable location") is declared on the screen and called by
  nothing, and is exactly this refusal. The press is seen by an arbiter OBSERVER (the key must reach the
  game), recorded, and judged on the tick: no edge followed, the clock is not scanning, and the companion
  says scanning is not allowed here. The two lines of the text are joined as phrases, since `CleanText`
  would fuse them.
- ⛔ **A pad press is a synthetic key, and a synthetic key reaches mod claims only.** In the Menu
  layer Y is `VK_SPACE`, which the tray does not claim (the geoscape keeps Space for the game), so Y
  did nothing; A is Enter, claimed by the tray, which sends the icon the mouse click and never reaches
  `ToggleScan`. Together that left a pad player no way to start a scan, so time could never pass. The
  game's own pad route is `FXS_BUTTON_A` on the parked site (the Haven case in
  `UIStrategyMap.OnUnrealCommand`), which our layer hides from the game. **The answer is a node, not a
  mapped button**: the first node of the tray's `actions` stop (`AddScanNode`) is labelled with the
  game's own nav-help verb (`m_strScanSite`, or `m_strStopTime` while the clock runs, read at announce
  time), exists in both input modes, and Enter on it calls `GeoScanner::ToggleScan`. That asks the
  companion what the game's key handler asks (`DescribeClock`, `IsScanningAllowedAtCurrentLocation`);
  when it says no, the game's own `m_strScanDisabled` is spoken and nothing is toggled; when yes the
  screen's own `ToggleScan` runs (`GameUI::ToggleGeoScan`, the optional parameter written, the block
  pinned) and the clock watch speaks the edge it makes. A node needs no new button and no layer
  special case: Y stays Space everywhere, which on this screen is a dead input, and the map-level
  alternative would have taken a button the Menu layer maps for every other screen. The stop also
  exists with an empty tray. Y is NOT Dark Events here: the Menu layer hides Y from the game, so the
  game's `FXS_BUTTON_Y` case never sees it; Dark Events is the HUD stop (RB / Tab from the tray).
  Unverified live.

## Region actions — make contact, install a radio relay

The geoscape's second Tab stop (`BuildRegionActions`, fed by
`X2AccessGeoScanner.DescribeRegionActions`). It lists every region whose pin is CURRENTLY drawing
one of its two hotlink buttons, and Enter fires that button's own handler.

⛔ **This is the whole resistance economy, and vanilla gives the keyboard no route to ANY of it.**
`UIStrategyMapItem_Region` spawns `ContactButton` (`'contactButtonMC'`, captioned
`m_strButtonMakeContact`) and `OutpostButton` (`'towerButtonMC'` — captioned by NOTHING:
`InitButton` is called with no label and the radio-tower ART is the whole caption). Four dead ends
leave them mouse-and-controller-only, and each had to be checked before building anything:

- the pin's own `OnUnrealCommand` answers `FXS_BUTTON_A` and nothing else (`:657`), a controller
  constant no key on a mouse+keyboard setup produces;
- the screen's `Enter`/`Space` go to `ToggleScan` (`UIStrategyMap:1663`) and never reach the pin;
- the screen-level pair that would have fixed it — `UIStrategyMap`'s own `OutpostButton` /
  `ContactButton`, wired to `OnBuildOutpostClicked` / `OnMakeContactClicked` — is **commented out**
  (`UIStrategyMap.uc:112-116`);
- `UIResistance`, the screen `DisplaySelectionPrompt` was once meant to open for this, is dead
  code: its only call site is commented out (`XComGameState_WorldRegion.uc:1313`).

⛔ **The TRAY does not cover this and cannot.** A region enters `GetAvailableScanningSites()` only
once `CanBeScanned()` is true, which for a region means `bCanScanForContact` / `bCanScanForOutpost`
— flags set by the very callback this stop exists to reach. The tray holds regions whose verb has
ALREADY been pressed and paid for.

- ⛔ **The gate is `ShowContactButton()` / `ShowOutpostButton()` mirrored exactly, and nothing is
  added to it.** Not affordability, not comms capacity, not "is the pin on screen". The game draws
  both buttons whatever you can pay and explains itself only inside the alert; refusing the stop
  would hand a blind player less than the globe shows AND hide the explanation with it. The two
  refusal reasons are ANNOUNCED (`cannot afford`, `no comms capacity` — the second is
  `UIAlert.CanMakeContact()`, `GetRemainingContactCapacity() > 0`) and the node stays activatable.
- ✅ **This is the one activation on this screen that does not touch `SelectedMapItem`.** Both
  entry points take the region as a PARAMETER (`OnContactClicked`/`OnOutpostClicked` are one line
  each, passing `GetRegion()`), so the screen-accept trap that cost the tray's `Enter` two sessions
  cannot arise here — there is no selection for our idea of the target to disagree with.
- ⛔ **The verb is re-checked at activation, by (region, verb).** The geoscape clock keeps running
  under this stop, so a contact scan can complete between the render that spoke a line and the
  `Enter` that acts on it — moving the region from `Unlocked` to `Contact` and turning *make
  contact* into *install a relay* under the player's finger. Re-testing makes that a silent no-op.
- **Caching a payload that is game STATE, not widgets**: `gGeoActions` keys on the screen plus the
  tray handles, which cannot see a resistance level change. It is still correct because every
  transition that changes the set pops a MODAL — `eAlert_ContactMade`, `eAlert_OutpostBuilt`,
  `UnlockPopup`, the `ResistanceRadio` tech alert, and our own confirm alert — and a modal detaches
  the recipe, which invalidates every wire cache. ⚠ A console command is the one case it misses.
- Words are the game's throughout: the caption (the relay button has none, so it borrows
  `UIAlert.m_strOutpostConfirm` — the words on the confirm the player meets one keypress later),
  the `Cost`/`Time` labels the alert uses, `GetStrategyCostString`, and the `+N supplies` figure
  `UpdateFlyoverText` puts beside the button as `HoverInfo`. ⚠ Day words come from
  `UIUtilities_Text.GetDaysString`, NOT the alert's own `m_strDays` — that one is declared on
  `UIX2SimpleScreen` and populated under `[UIX2SimpleScreen]`, so reading it off `UIAlert` is the
  localized-var trap in `CLAUDE.md`.

The ring's region readout gained the matching clause (`radio relay available`, and the game's own
`BUILDING RADIO RELAY: N Days remaining` while one is in progress), and the continents category
gained `regions contacted N of M, radio relays N of M` — `SetContinentLevel`'s own four numbers,
which are the only place the globe says how far a continent is from its bonus.

## Avatar project meter

The geoscape's third Tab stop (`BuildDoomStop`) and a change watch beside it (`doom_meter.cpp`).
Parity both: the meter is drawn top centre from the first doom onward, and a doom change is a
ten-second sequence nobody sighted can miss — screen tear, a camera pan to the site, the game's own
message written over the meter, the new pips blinking.

- **The panel retains one number.** `UIStrategyMap_HUD.CachedDoom` is what the pips were last
  drawn from, rewritten by every `UpdateData` after the push, so it is the count on screen — pending
  doom mid-animation excluded, exactly as the pips exclude it. The maximum is the loop bound of that
  push and is retained nowhere; the companion answers it (`GetMaxDoom`, which Second Wave scales).
  The countdown that replaces the pips at completion goes out as nine strings and is retained as
  one flag (`bDoomCounterVisible`); its label and four unit words are the panel's own localized
  strings, populated under `[UIStrategyMap_HUD]`, and the values come off `GetTimerDisplayValues`
  at announce time because the clock runs under the stop.
- ⛔ **The change is watched from OUTSIDE the recipe, by polling the pips.** The whole sequence
  runs in `eSMS_Flight`, where the tray recipe refuses to attach — correctly, nothing is navigable
  there — so an announcement on the node would never fire. And it polls `CachedDoom` rather than
  listening for `OnFacilityAddsDoom`: `ClearPendingDoom` fires the pending entry's event name only
  when it has one, and the covert action's sabotage, a destroyed facility's removal and the first
  facility's second pass queue their pending doom with none. The pips move for all of them.
- **The words are the game's push.** `SetDoomMessage` / `SetDoomMessageRemove` is an
  `MC.FunctionString` on the HUD, so the Flash capture holds it against the HUD's cache index one
  frame before the pips change: "Alien Facility in West Africa", "Avatar Project" for the hidden
  fortress, "Minor Breakthrough", "SABOTAGE". ⛔ Each recorded call carries a sequence stamp and the
  watch remembers the last one it spoke — the per-panel history keeps old pushes, and a stale
  "Alien Facility in X" read against a change from somewhere else would name the wrong place. An
  edge with no new message waits 400 ms, then speaks the numbers alone.
- **A message that IS the title gets the count alone.** The fortress's own progress pushes the
  meter's title as its message, in title case where the panel draws capitals (`Проект "Аватар"`
  over `ПРОЕКТ "АВАТАР"` on the 2026-09-14 run), and the line came out as the title twice. The
  compare is Windows' case fold (`CompareStringEx`, `NORM_IGNORECASE`), because a byte-wise or
  ASCII fold would call the two Russian strings different.
- The change line joins title and count the way the stop does (`title, N out of M`), so the two
  readings of the meter cannot drift apart.
- ⛔ **A blank stack is not "the map left" — hold, and compare on return.** The stack finder
  answers nothing for a poll or two while a popup is pushed over the map (the navigator logs it as
  `stack valid 0`), and the watch took that for leaving the geoscape, reset, and re-baselined on
  the popup's close — swallowing every edge that landed under it. The max-doom run is the case:
  `GiveResource Doom 5` submitted, the alien AI entered Lose mode on the same update and pushed
  its popup, and the first `UpdateData` after the popup drew the five pips AND the countdown at
  once; the watch said nothing and only the Tab stop read the timer. `GeoscapeGate.stackRead` is
  the distinction; a reset needs a stack that was READ and holds no map. And when the countdown
  flips in the same redraw as a doom edge, the edge's line carries the timer rather than the meter
  being read twice.
- The count of blocks that blinked is the one thing the game states without words (`up 2`,
  `down 1`); the total is `Vocab::Fraction`, the same words the monthly report reads this meter
  with. Nothing about the alien's next timer, which the game draws nowhere.
- The once-per-campaign `eAlert_Doom` popup ("Project Progress in <Region>") is the popup recipe's.
- **The game plays a queued doom change only from the alien HQ's update** — while the map is up,
  not in flight, and with time running — so a cheat fired under a popup waits until the player is
  back on the map. Levers through `just dev-exec`: `RemoveFortressDoom N`,
  `FastForwardFacilityDoomTimer` / `FastForwardFortressDoomTimer` (end the interval; the next update
  adds the doom), `GiveResource Doom N` (permanent pips; filling the meter puts the alien AI in Lose
  mode and brings the countdown; a negative N reverses it).

## Skyranger briefing

Not a movie and not a progress dialog but a real `UIScreen` on the transition map, where the
presentation layer is destroyed and rebuilt — which is why "did we find it" earns its own
`/status` line rather than being left to the stack dump. The one edge that matters, the map
finishing loading, is published by the screen's OWN 1 s timer, so the 250 ms poll resolves it four
times finer than the game does.

⛔ `gAnnounced` is a POINTER, not a bool: mission-start and mission-end briefings are different
objects, so a changed pointer is exactly "a new briefing to read".

## Mission blade

- ⛔ **A locked blade says so FIRST.** The game draws the locked pair (`m_strLocked` over the
  class's `m_strLockedHelp`, or the Avatar variant on the final Golden Path mission) after the
  mission info, so a walk from the top reached it last and the opening lines read like a mission
  that could be launched. `X2AccessMissionReader.LockedLine` tests the screen's own
  `CanTakeMission()` and `PushHeader` emits the sentence straight after the blade record, so it is
  the first line landed on. The classes that never drew a locked panel keep their old text.
- ⛔ **A briefing line has no Enter, and a blind player cannot see that a buttons stop exists.** A
  on a label used to be consumed silently. Now Enter moves to the first node with an activation,
  announced, never activated: see `docs/graph-kernel.md`, Enter on a label.

## Skyranger-arrived prompt

`UISkyrangerArrives`, pushed by `XComGameState_MissionSite.DestinationReached` the moment the
flight ends: a left blade (the Skyranger, "landing procedure initiated"), a right blade with the
operation name and "arrived, awaiting orders", and two buttons — begin the mission, return to the
Avenger. The `skyranger arrives` recipe (`recipes/recipe_strategy.cpp`) lays out two stops, the
mission text and the buttons; `X2AccessSkyrangerReader` supplies every word. Built from
`SrcOrig` on 2026-09-14, unexercised live.

- **Nothing on it retains text.** Both blades are `LibraryPanel.MC` function ops
  (`UpdateSkyrangerInfoBlade`, `UpdateSkyrangerButtonBlade`) and both buttons are `InitButton`'d
  with an empty caption, so the companion reads the class's localized defaults and calls the
  screen's own `GetOpName()` — the same field or function each Flash push was built from.
- ⛔ **The return button is emitted only while `Button2.bIsVisible`.** `BuildScreen` hides it on
  the tutorial's first mission and for every `bCannotBackOutSquadSelect` source, and
  `OnCancelClicked` repeats the same guard — so a recomputed test would either invent a button
  the game hid or hide one it shows. A child button's `bIsVisible` is the documented exception to
  the never-gate-on-`bIsVisible` rule.
- **Enter and Escape are the screen's own `OnUnrealCommand`.** It reads no selected button —
  `FXS_KEY_ENTER` is `OnLaunchClicked` outright, `FXS_KEY_ESCAPE` is `OnCancelClicked` — so the
  recipe sends the key through `SendScreenCommand`, never a `Click()`. After launch the screen
  deliberately stays up (a comment in the source: closing it would flash the facility grid before
  the load), so the recipe holds until the stack is torn down for the mission.
- ⛔ **The screen outlives its own words.** After `ConfirmMission` the screen stays up but is no
  longer the top of the stack, so the companion (which resolves `GetCurrentScreen`) answered
  nothing and the rebuild spoke "reader unavailable" between "Skyranger arrived" and the
  briefing. `FetchSkyrangerArrivesWords` keeps the last good words for the same screen pointer;
  the failure line is for a screen that never produced any.
- ⛔ **A slash-star inside a companion LINE comment silently disables every backtick macro after
  it.** The macro preprocessor runs before the lexer and tracks block comments on its own, so
  `*Title/*Subtitle` in this reader's header opened a block it never saw closed, and the
  `SCREENSTACK` line below failed with *"Bad or missing expression"* naming a token nowhere near
  the cause. A backtick in a comment is a macro invocation for the same reason. Two compiles were
  lost to it before the header was reread; the rule is now in `CLAUDE.md`.

## Modals, alerts, and the transient family

- ⛔ **The two-button `UIDialogueBox` is one ROW, and a pad's D-pad Down went nowhere.** The game gives the
  box no focus and no navigator: A and Enter take the accept label, B and Escape the cancel label, and the
  buttons carry no D-pad route at all. The recipe's row answered Left and Right only, so Down to the second
  button was silent. Up and Down now walk the same two buttons. The geoscape's "We have not finished
  scanning at this location" is this box (`DisplayInterruptionPopup`, accept and cancel labels), not a
  one-button popup.

One recipe for every modal notification in the game — `UIAlert`'s 118 variants, the bespoke
faction/bond/Chosen/UFO popups, the blocking progress dialog — which look nothing alike and share
exactly what a reader needs: topmost on the stack, Enter and Escape answered at SCREEN level. Two
stops, and the message is one node per LINE, because a Chosen reveal is several paragraphs and
speech is serial.

- ⛔ **A popup with real buttons opens ON its first button, text said once (NS-111).** The title
  and the lines are one context (outer title, inner lines joined by `AppendPhrase`) over BOTH stops,
  so the kernel's common-prefix rule voices them on the landing and stays silent on every move
  between lines and buttons; an Up or LB/RB to a line reads that line alone. Positions stay off the
  lines (`positions` false) and a multi-item row stamps the buttons "1 of 2" regardless. No landing
  change for the generic fallback pair, `UIProgressDialogue` or an empty read. The Skyranger prompt
  does the same with the operation and its body. Keep the context OUT of any new popup shape that
  lands on its text, or the first line is said twice.
- ⛔ **Activation is the screen's own `OnUnrealCommand` and never a button `Click`**: the buttons
  are spawned with empty labels and get their text through Flash, and several alert names branch
  before dispatching (`eAlert_Contact` refuses when contact is unaffordable,
  `eAlert_TrainingComplete` routes Enter to cancel), so sending the key keeps every branch a poke
  would lose.
- ⛔ **`UIAlert`'s WORDS come from the Flash command-queue capture** (`src/flash_shadow.cpp`), not
  from the screen and not from a Flash path read. All 106 `Build*Alert` functions push their text
  through `LibraryPanel.MC.BeginFunctionOp("Update…")` + `QueueString` and retain none of it, so
  the capture — which records that argument list in flight — is the only reading that is both
  complete and in display order. The two older paths remain as fallbacks in trustworthiness order:
  the screen's `m_str<Stem><Suffix>` localized vars (right for the 81 of 118 names that follow the
  convention, but blind to which suffixes the panel actually SHOWS, so it over-reads), then the
  per-symbol Flash field sweep (blind to any `XComScrollingTextField`, whose text sits behind an
  AS2 getter `GetVariableString` cannot run). `just dev-flashqueue` prints what was captured.
  - The captured argument list is NOT all speech: `BuildGOpsAlert` queues title, subtitle, body,
    **image path**, confirm, ignore. Two filters clean it, and both are exact rather than clever
    where they can be — **button labels are matched out by string equality** against the labels
    already read off `ButtonGroup.Button0/1` (which is why the buttons are read FIRST), and asset
    references are dropped by a deliberately narrow test (no whitespace at all, plus a URL scheme
    or a `Package.Asset` dot in the ASCII path alphabet — so a one-word title survives, and so does
    any title in a non-Latin script). **Every asset drop is logged**, so a live run enumerates what
    the filter rejected instead of a line going silently missing.
- ⛔ **A batch whose operands are NAMES is skipped by the op's name, never filtered by what the
  names look like.** Reading every batch on the alert's panel (the multi-batch fix) also read
  `UIPanel.LoadChild`'s `spawnChildPanel` — child MCName, child library id — and every popup of
  2026-09-04 opened with "ButtonGroup, 1 of N", "EmptyControl, 2 of N" ahead of its title, as the
  landing node. Neither string has a dot or a scheme, so the asset filter is the wrong tool; the
  op is structural by construction, so `IsStructuralBatch` names it. The child-addressed ops
  (`ChildSetString` and kin) carry their names in the capture's `child` field, not in the
  operands, and need no such rule. **The same afternoon the second of `UIPanel`'s three
  string-carrying ops leaked the same way**: `addTweenBetween` (`UIPanel.AnimateIn`) pushes
  `"_alpha"`, `"time"`, `"delay"` as strings, and `eAlert_FacilityComplete` opened on
  "_alpha, 1 of 8". The tween was recorded on the alert's index BEFORE its own `UpdateData`, and
  the alert's four panels have `bAnimateOnInit = false` — so it was a STALE batch from the index's
  previous owner, whose `CLEANUP_OP` the capture never saw: the one measured exception to
  `flash_shadow.cpp`'s "a recycled index is safe" argument. All three ops are now named; the
  reader logs every structural batch it skips (`skipped structural batch(es) … on cache index N`)
  and warns on any contributing batch that is not an `Update*`/`Set*` push, which is the shape
  every leak so far has had.
- ⛔ **A bare digit pushed as a string is a POSITION or a BADGE, and only the batch's push order
  says which operand it is.** `UpdateCovertSlot` leads with `string(Index)` — the Flash slot a
  soldier goes into, which nothing draws — and the covert-action confirmation read "0", "1", "2"
  between its soldiers' names (2026-09-04 12:16). `UpdateRetributionChosenPanel` pushes the
  Chosen's level second, the badge inside its icon, and the Retribution alert read "2" ahead of
  the Chosen's class and name. Both survive the type filter (strings) and the asset filter (no
  dot). `IsPositionalOperand` names the batch AND the position; the level badge is dropped
  rather than labelled because the report's Chosen page already drops the same badge
  (`X2AccessChosenReader.DescribeChosenEvents`), and two surfaces reading one fact must agree.
- ⛔ **A popup with NO Escape branch must send its own single button record.** The recipe's
  fallback pair (Continue / Dismiss on Enter / Escape) exists for a popup that answered nothing,
  and it assumes both keys do something. `UIChosenEncountered` and `UISoldierCaptured`
  (`chosen-bond-recon.md` §1.2-1.3) answer Enter and Space only, so a Dismiss there would be a
  node that does nothing when pressed — worse than no node. Their companion branches push one
  button, and the screen's own `OnContinue` is reached through its input path because that is
  where `UISoldierCaptured` fires its `SoldierCapturedClosed` event.
- The transient half is the unglamorous file with the highest value in it: `UINarrativeCommLink`
  is how essentially ALL story dialogue in XCOM 2 is delivered, and without it a blind player gets
  the voice acting and nothing else — nothing at all in a language whose VO they do not have.
  Toasts and the strategy help blade ride along. **No graph recipe**: a tab stop over a line about
  to vanish is worse than useless, and attaching would take the arrows from the screen the player
  is working on.
- ⛔ **Change detection is deliberately NOT in native** — all three surfaces re-render continuously
  (the commlink retypes its subtitle as the line scrolls), so "what is on screen" reads true for
  hundreds of consecutive polls and only the model can turn that level into an edge.
- ⛔ **The commlink obeys the game's SUBTITLE SETTING, because our speech IS the subtitle.** With
  `Interface → Show Subtitles` cleared, `UINarrativeCommLink.RefreshSubtitleVisibility` calls
  `AS_HideSubtitles` and the text block leaves the screen while the portrait and speaker name stay;
  reading the line anyway would make the one option in the game that means *stop showing me the
  words* the one option the mod ignores. `PollCommLink` tests the same flag the widget tests —
  `` `XENGINE.bSubtitlesEnabled ``, the ENGINE's copy, not `` `XPROFILESETTINGS.Data.m_bSubtitles ``
  where the checkbox writes: `XComOnlineProfileSettings.ApplyOptions` copies one to the other, so
  the profile value can be a toggle ahead of what is actually being drawn, and the drawn one is
  what parity is defined against. The last-spoken marker is cleared on the way out so re-enabling
  mid-conversation still announces the line in progress. ⚠ Two of the game's own paths already
  interact with this and neither replaces the gate: an `AkEvent` with `HideSpeaker` hides the whole
  commlink when subtitles are off (`UINarrativeMgr:1417` — caught by the existing `bIsVisible`
  test), and `EndCurrentConversation` is delayed 0.75-1.5 s only while subtitles are ON, so the
  widget vanishes a beat sooner with them off.
- **Tick order is load-bearing in one place**: `Dropship` runs after `TransientReader`, so the
  arrival block queues behind Central rather than over him.

## The dark events board (`UIAdventOperations`)

The page the player opens each month (`XComHQPresentationLayer.UIAdventOperations`, which the
geoscape button, the report chain and the Avenger HUD hotlink all spawn). It stays the popup
recipe's screen — `BuildPopup` hands over on the class name — so there is one reader per surface.
Built from source and never run (`next-steps.md`, dark events board).

- **Pad X and Y (NS-035, never run).** The Menu layer sends X as Backspace and Y as Space and hides the real
  buttons, so in controller mode every node's secondary sends the real X and its tooltip the real Y through
  `SendScreenCommand` (the screen's `OnUnrealCommand`; no selection exists on this board to set first). X reveals the
  first affordable hidden card and suggests its open face as the landing; with none affordable it says
  `AdventRevealRefused`, with none hidden `AdventNoHidden`. Y flips, or says `AdventNoActive`. Keyboard and mouse
  keep none of it.

- **Parity gate is the getter, not a flag.** A hidden event is drawn by `UpdateDarkEventCardLocked`:
  the concealed title, the reveal cost, and an unlock caption plus a button only when the reveal
  is affordable. `GetDisplayName` and `GetCost` answer the concealed words while `bSecretEvent`
  holds, so the reader never asks the template for anything and cannot leak a name; the summary
  and quote are not drawn on a locked card and are not read. No expiry hours or doom tick: the
  board draws neither, only the facility and retaliation countdowns in whole weeks.
- **Words are re-derived from what the screen retained.** Rows push straight into Flash, but
  `ChosenDarkEvents` / `ActiveDarkEvents` keep the references each card was built from and
  `TitleHelp` keeps the heading line, so the companion re-runs the screen's own getters over them
  (no Flash capture needed). The two lists and the resistance-report guard mirror `BuildScreen`
  exactly: pending cards are the first list, active cards the second, and the report shows no
  active cards.
- **Layout is cards, not a sheet.** The board draws no column headings: a heading stop, one stop
  per card in the screen's order, then an actions stop. Cards carry an empty-label context so a
  sentence is never stamped "2 of 4"; the mode is in every node id so a flip is heard as new nodes.
- ⛔ **A locked card is ONE line, because a stop speaks only the node it lands on.** The hidden
  card's concealed title, reveal cost and unlock caption were three nodes, so a landing said "Hidden
  Event" and the price sat a Down away, unannounced. They are now one label node
  (`JoinPhrases(JoinPhrases(title, cost), unlock)`), with the reveal verb its own button below it
  while the reveal is affordable. Open cards still read as separate lines (title, status, summary,
  quote). If a locked landing is still missing its cost, the companion's `cost` field was empty
  (`kind=card state=locked`), which the recipe cannot repair.
- ⛔ **A key must not depend on a mouse-only widget, and the two modes take different branches.**
  The screen's `OnUnrealCommand` handles `FXS_BUTTON_B` (close), `FXS_BUTTON_Y` (flip, only while
  an active event exists), `FXS_BUTTON_X` (reveal the FIRST affordable event) and Enter/A only in
  the resistance report; it has NO `FXS_KEY_ESCAPE` branch. On mouse and keyboard the back and flip
  buttons are NavHelp buttons reachable only by mouse, so a keyboard player has no key. The recipe
  therefore sends the controller commands the screen handles in either mode (B, Y, Enter in the
  report), which is also how the controller path runs.
- **Per-card reveal calls the click's handler.** `OnRevealClicked(idx)` is what a mouse click on a
  locked card ends in (`OnMouseEvent` parses the index from the Flash path) and what X reaches with
  -1. There is no selection on this screen (the cards are not focusable), so the usual
  set-selection-first rule has nothing to set; the index is the argument. The handler re-checks
  `bSecretEvent` and affordability itself. The one hand-rolled block is pinned in
  `sdk_layout_checks.cpp`.
- Not read: the Chosen-origin badge (`bIsChosen`, an icon with no word of the game's we know), the
  card image, and the `FavoredChosenDarkEvent` side effect `BuildDarkEventPanel` fires, which is
  the game's own and not ours to repeat.

## Movie subtitles (`src/movie_subtitles.cpp`)

The OTHER subtitle system, and nothing else in this project touches it: the text the engine draws
over a full-screen `.bk2`. That covers the WOTC movies (pre-intro, Chosen strongholds, XP autopsies,
final movie) AND the base game's story cinematics (`CIN_TP_*`, `CIN_Autopsy_*`), whose videos ship
in the BASE game's `XCOM 2/XComGame/Movies/`, not WOTC's. WOTC's `Movies/` holds only their `.txt`
cue tracks, and the engine opens the base-game video anyway (`CIN_TP_HumansAreObsolete` read 19 of
19 cues on 2026-09-25).

✅ **The draw hook, heard on Steam 2026-09-30** in a strategy save, every movie started through the
harness: `CIN_XP_Autopsy_Lost` 2/2 lines, `CIN_XP_05_LA_RendezvousAssassin` 13/13 (cue 5 *Рычит*),
`CIN_XP_16a_ElderRage_WarlockDead` 11/11, `CIN_XP_AvengerAssault_Warlock` 14/14, `CIN_XP_PreIntro`
35/35 — `closed — N line(s) spoken` equal to the opened cue count every time, no warnings, no
crash. Every one of the first four is from the tail of the loc file the cue table had lost. The GOG
row is derived and body-diffed but has not run in a game.

⚙ **Replaying a movie for a test**: `/call?cdo=XComEngine&fn=PlayMovie&arg=false&arg=<Name>.bk2&arg=&arg=0`
— the engine's own entry point, which also turns the cue track on. The empty third argument is
the Wwise event, so the film plays silent and the screen reader is the only voice. ⛔ Not the
`PlayBink` cheat: it `WaitForMovie`s on the GAME thread, which stops the tick that speaks.

- ⛔ **`Localize` is NEVER called while a movie plays — it crashed the game.** `PumpMovie` runs on
  the movie player's own worker thread and calls `Localize("Subtitles", key, "Subtitles")`
  (`FUN_1402336c0` → `FUN_140163d80`) on every pump while a cue is up. `Localize` walks GConfig,
  which has no lock. On 2026-09-30 our game-thread `Localize` of the first `CIN_XP_Stronghold_Warlock`
  cue came back empty, and the movie thread died in `tbbmalloc!scalable_realloc` under
  `FUN_140163d80` in the same second (minidump `XCom-…-2026.09.30-02.09.03`). The game froze on the
  Warlock's first line. The pre-intro reading cleanly on 09-04 was luck of timing, not safety.
- ⛔ **Catch the line the engine DRAWS; never look it up or cache it.** The first fix for the crash
  resolved every `[Subtitles]` key through `Localize` while no movie was open and served movies from
  that table. It stopped the crash and silently lost the last **128** cues of the file for the whole
  session: its first two 64-key batches ran before `Object.Localize` was resolvable, and the empty
  answers were stored as "no words" (the stored set cut off exactly at the file's key 582). The
  reader now owns no lookup at all — see the next bullet.
- **The hook.** `PumpMovie` hands the finished line to the frame draw, `FUN_1402432d0` (Steam RVA
  `0x2432D0`, GOG `0x2434F0`, its only caller), in **R8** — `RCX` the renderer (`player+0x104`),
  `RDX` the `BINKHANDLE`, `R9` the "movie is paused" caption, three more on the stack. The call is
  DIRECT, so no pointer swap reaches it, and it is the mod's one MinHook detour. The detour runs on
  the MOVIE thread and only copies the line into a locked slot when it changed (compared with the
  handle, so a new movie opening on the previous movie's last line still counts); `OnTick` speaks
  what changed. What it hears is exactly what is drawn — after the option gate, in the resolved
  language, through any mod that replaced a track — and it calls nothing, so the crash above
  cannot recur.
- ⛔ **The draw is validated by its BYTES before it is hooked**, because a wrong address patches
  the middle of someone else's function: the 25-byte prologue both builds share, AND a
  `lea r8,[rip+…]` at `+0x62` that must load L"RenderFMV" (the GPU-profiler label this function
  alone passes). Either failing logs `MovieSubtitles: DISABLED` and hooks nothing.
  `tools/derive_offsets.py` derives the address for a new build and confirms it by diffing the
  whole body (196 instructions in lockstep, zero differing displacements, Steam against GOG).
- ⛔ **A name on the movie player does not mean cues were loaded.** `PlayMovie` (`FUN_14023d7a0`)
  loads `Movies\<name>.txt` only while the global at `0x141E82224` is set, and otherwise hands the
  track an EMPTY path. `XComEngine.PlayMovie` (`FUN_140ba9880`) sets it when subtitles are on. The
  loading-movie path (`FUN_140ba9200`) can clear it. `SeqAct_ControlGameMovie`
  (`FUN_1409b9ee0`) plays straight through the player and never touches it. So a Kismet-started movie
  plays with whatever the last caller left. That is the measured candidate for `CIN_TP_OldGods_pt1`
  running 2m13s silent on 09-04: `movie '…' opened` logged, zero cues. The open line now prints the
  track (`cue track N cue(s) in group …` or `EMPTY (the engine loaded no cues for this movie)`), so
  the next such cinematic says which case it is. With an EMPTY track, `PumpMovie` draws nothing
  either — the hook hears an empty line — so silence is parity. **Do not "fix" it by parsing the `.txt` ourselves** until a
  screenshot shows the sighted player getting text there.
- ⚠ **The engine's standard UE3 subtitle manager is not a source here.** `FSubtitleManager`
  (singleton at `0x141E275D8`, `QueueSubtitles` `FUN_1406df480`, `DisplaySubtitles` `FUN_1406c8100`)
  is fed only by `SoundNodeWave`'s wave-instance path (`FUN_140419420`). Every voice line in this game
  is a Wwise `AkEvent`, whose text reaches the screen through `UINarrativeCommLink` instead. That is
  the transient reader's surface.

- **The pipeline**: `XComGame/Movies/<name>.txt` is a cue track (`startMs endMs CueKey`) that the
  Bink player loads beside the video; each cue resolves through `Localize("Subtitles", <CueKey>,
  "Subtitles")` ON THE MOVIE THREAD and is drawn by `PumpMovie`'s render call (`FUN_1402432d0`),
  then freed. The localized line is **retained nowhere**. **No `UIScreen`, no Flash, no
  script-visible property anywhere on it**, which is why the only way to read it is in flight.
- ⛔ **There are TWO `Subtitles` loc files and only one is the right one.**
  `Engine/Localization/<lang>/Subtitles.<lang>` is 72-76 bytes and holds `MovieIsPaused` alone; the
  cue text is in **`XComGame/Localization/<lang>/Subtitles.<lang>`**, 167 KB of `CueKey="line"`
  under `[Subtitles]`. Reading only the engine copy says the game ships no movie subtitles at all,
  which is wrong and was believed here for one session.
- ⛔ **Read what the game is SHOWING; do not rebuild it.** Both halves are plain files on disk and
  a private parser would have been half the code — and a second subtitle system agreeing with the
  game only by luck: it would keep talking after the player turned subtitles off, guess a language
  instead of using the one the engine resolved, drift the moment a mod replaced a track, and miss
  the loop counter that says which pass through a looping movie is running. The hook needs none of
  that: every one of those decisions has already been made when the line reaches the draw.
- **The option gate is the game's, applied before we see the line**: `PumpMovie` blanks the string
  it just fetched unless `UEngine.bSubtitlesEnabled` (engine `+0x46C` bit `0x10`) is set OR the
  movie carries flag `0x80` on `+0x60` (how a legal screen stays readable). So subtitles off means
  an empty line at the draw, and nothing of ours mirrors the gate.
- **The movie player object is diagnostics only.** `GFullScreenMovie` (RVA `0x1DB8900`; GOG
  `0x1DBB950`) is read for the `opened — cue track …` / `closed — N line(s) spoken` lines and
  validated by its vtable (`0x13E9B28`; GOG `0x13EA7B8`) first; a mismatch loses those lines, not
  speech. Provenance: `FUN_14024c630` the lazy creator, `FUN_1402073b0` the constructor (vtable,
  cue track into `+0x114`), `FUN_14023d7a0` `PlayMovie` (name `+0x40`, `BINKHANDLE` `+0x84`),
  `FUN_14023ed10` `PumpMovie`.
- **A missing localization is logged, not spoken.** The engine then draws the raw cue key or its
  `?LANG?…?` marker; we do not say "CIN_XP_PreIntro_01" out loud, because an internal name tells a
  blind player exactly as much as it tells a sighted one. The `LOG_WARN` naming it keeps a missing
  line from being indistinguishable from a silent one.
- **Angle brackets are characters, not markup.** The canvas draws `<Growl>` / `<Рычит>` literally,
  so the brackets are dropped and the word is spoken; stripping it as a tag silenced
  `CIN_XP_05_LA_RendezvousAssassin_05` entirely.
- Speech is on the **Combat** channel (subtitles are a sequence — a line that interrupted its
  predecessor would cut off the half not yet heard) with source **Flyover** (the game put it on
  screen). The "movie is paused" caption (`R9`) is not read yet.

## Squad select and armory loadout

- ⛔ **A field looked up in the wrong place answers `""`, and an empty answer is indistinguishable
  from "the game is not showing this"** — the ambiguity the drop-empties wire format is built on,
  and four of squad select's five first-run defects were that one bug in different clothes. The
  four screen-wide labels (edit, dismiss, promote, select-unit) are class defaults, identical for
  every card, so the companion sends them once on the MISSION record; asking the CARD for them
  yields `""`, the build skips an unlabelled node, and whole controls silently cease to exist.
- ⛔ **A repeating field must never be dropped when empty.** `util` is indexed by list position, so
  a locked slot in front of an occupied one makes the occupied one answer for the pocket in front
  of it and pushes the last slot off the end into the fallback.
- ⛔ **`UISquadSelect_ListItem.SlotIndex` IS NOT UNIQUE, so it cannot be the key that joins the two
  halves' records.** `UpdateData` returns at `if(bDisabled) return;` exactly one line before
  `SlotIndex = Index != -1 ? Index : SlotIndex`, so a locked "increase squad size" card is never
  given one and keeps the default **0**. Live 2026-08-23 a six-card strip read `0,1,0,2,3,0`: both
  locked cards collided with the genuine squad-slot-0 soldier, who matched the FIRST record and
  announced herself as *"увеличьте размер отряда в партизанской школе"* for the whole screen — and
  because the locked record carries no `weapon`/`util` fields, every one of her controls whose
  words come from the card record lost its label and was skipped, leaving her card three nodes
  deep instead of six. Both halves now key on the card's POSITION in `m_kSlotList`, the one index
  they walk in the same order. The generalisation outranks the "never by push order" rule it
  replaces: **a field both halves read off the same object is a key only if the game guarantees it
  is distinct — and a field the game sometimes never writes cannot be.** The list position is
  still the right choice over a running counter, because the companion's `Card == none` skip must
  leave a visible HOLE rather than shift every later card onto the wrong soldier.
- ⛔ **"Is this card empty" is a question only the unit ref can answer, never the widget tree.** An
  unmanned card keeps every widget it was built with — the `ВЫБРАТЬ БОЙЦА` card still owned a
  two-item `UtilitySlots` list under a hidden parent — so a `controls.empty()` test never fired,
  the card was built as an ordinary one, and the node the player landed on was **Edit**.
  `OnClickedEditUnitButton` guards its whole body with `if( XComHQ.Squad[...].ObjectID > 0 )`, so
  on an empty slot it fell through and did nothing: no picker, no negative sound, **no way to put
  a soldier on the mission**. The verb that opens `UIPersonnel_SquadSelect` is
  `OnClickedSelectUnitButton`, reachable in vanilla only from `selectUnitButtonMC` and from
  `HandleButtonSelect`'s own `if(ListItemIsEmpty())` branch — a special case we did not inherit,
  because activating through `HandleButtonSelect` is deliberately refused (it dispatches on the
  game's `m_eActiveButton` rather than ours). `SquadButton::SelectUnit` names it; it is **not** an
  `ESquadSelectButton` member and is blocked from reaching `SetSquadSelectButtonFocus`.
- **Join after cleaning, never before**: rank, name, nickname and class pre-joined in the companion
  left a separator behind when `CleanText` reduced a nickname to nothing. They are four fields,
  joined after each is cleaned. Header labels come from `UISquadSelectMissionInfo`'s own strings —
  English constants against localized values read as a mixed-language sentence.
- **An icon in its unlit state gets no words**: every card ended in the bond icon's title for the
  one state where `UpdateData` leaves it at `SetBondLevel(0)` with `AnimateCohesion(false)` —
  unlit, and passed straight over by a sighted eye.
- **Arrows follow the screen's geometry, not the builder's automatic single-item chain**, which ran
  Down out of the bottom of one card into the top of the next. Cards sit side by side and each
  stacks its controls vertically, so Up/Down walks one soldier's card and Left/Right steps to the
  soldier beside them at the same height. Every edge is wired explicitly, and a direction with
  nowhere to go points at ITSELF — `KeyGraph::Move` treats `dest == node` as a wall, which is how a
  card's top and bottom stop without wrapping. Cards are ragged (a Reaper has one utility slot
  where a Grenadier has three), so Left/Right clamps to the neighbour's last control.
- ⛔ **Position on a squad card is the SLOT's place in the squad.** The card context carries
  "N of M" (`Vocab::Position(slot, cards)`), and the controls under it stamp none: the default
  stamped each control's place among the card's own controls, so every soldier read "1 of 6" or
  "1 of 5". An empty or locked card's single node reuses the heading words so the announcer's
  duplicate rule folds them into one reading.
- ⚠ The soldier PICKER that Select Unit opens is the personnel sheet (`UIPersonnel_SquadSelect`),
  not a squad card: its status cell is the row's own status then mental state ("AVAILABLE Ready")
  and the next cell the location ("ARMORY"). Those are the game's two stacked texts and its
  location column, spoken in column order; no game string exists to reword them, so they stand.
- ⛔ **The loadout's two lists number their rows from 0, so the row key carries the list.** One key
  per index meant opening the locker (A) and closing it (B) never changed the focused identity and
  the swap went unspoken. Row ids are `loadout/row/eq/N` and `loadout/row/lk/N`, and a swap clears
  the cursor in `BuildArmoryLoadout` so the reconcile lands on the START node, the game's own
  selected row of the list now in play, read in full.
- The Engineering Bay with staff slots keeps the container's default STAFF title beside an engineer
  count that only an icon explains ("STAFF: 8"). `X2AccessFacilityReader` emits `kind=crewlabel`
  with `UIFacility_Storage.m_strEngineers`, the word the game uses for the same number when there
  are no slots, and the room's crew line uses it.
- The loadout screen exists for verbs a keyboard cannot reach at all: strip items, weapons and gear
  are dispatched from mouse handlers and controller trigger codes, and unequip is the row's X
  button.

## Armory hub

`UIArmory_MainMenu`, the `armory` recipe with `X2AccessArmoryReader`. Built 2026-09-03 from source
(`../armory-recon.md` §1); **not yet run live**.

- ⛔ **Written against the Highlander's rewrite of the class (Issue #47), on purpose.** The mod
  requires the Highlander; its `UIArmory_MainMenu` names every row (`ArmoryMainMenu_<X>Button`),
  keeps them as fields, lets mods insert rows through `OnArmoryMainMenuUpdate`, and respawns all
  of them on every `OnReceiveFocus`. So **a row is identified by MCName on both halves** — never
  by index (a mod may reorder) and never by pointer (they die on every focus return). A dump
  without the eight fields is a vanilla dump, which `just sdk-adopt` refuses.
- ✅ **The rows retain their words** (`InitListItem` → `SetText`), so the labels are native; the
  promote row's `<img>` prefix is `CleanText`'s. What they do not retain — the disabled REASON
  (`SetDisabled` parks it in the tooltip manager) and the description under the list (a Flash
  child written by `OnSelectionChanged`) — the companion re-derives from the same cascades and the
  same object-identity switch the screen uses.
- **Enter is select-then-screen-Enter**, as on the loadout: `OnAccept` reads the selection and, in
  the Highlander, re-sends Enter to the list so a mod-wrapped delegate runs. A greyed row keeps
  its node; `OnAccept` refuses it with the game's own sound.
- **The soldier cycle is re-provided as a spinner** on the soldier node, gated exactly as
  `UIArmory.OnUnrealCommand` gates Tab/LeftShift (the layer takes Tab; the game's own cycle lives
  on E / Q under the companion's `XComInput.ini` and runs natively under the graph — the word
  cache is keyed on the unit, so the readout follows either path), and the
  abilities/traits toggle — a nav-help button with no key — as a node under the summary. Both are
  the screen's own functions.
- **The header composers are shared with the loadout** (`X2AccessHelper.DescribeArmorySoldier` /
  `DescribeArmoryStats`), so the two screens cannot name a soldier differently — the
  two-surfaces-must-agree rule.

## Weapon upgrades

`UIArmory_WeaponUpgrade` and its pattern picker `UIArmory_WeaponTrait`, one `weapon upgrades`
recipe with `X2AccessWeaponUpgradeReader`. Built 2026-09-03 from source (`../armory-recon.md`
§2); **not yet run live**.

- ⛔ **The layout is the Highlander's** (`WeaponViewOffsets` heads the class, Issue #832): every
  screen offset is 0x10 past vanilla, and the pin on that field is what refuses a vanilla dump.
- ⛔ **One list is live, and the slots list is never moved under an open picker.** `ActiveList` is
  the mode bit, as on the loadout; `PreviewUpgrade` reads the SLOT from the slots list's selection
  whichever list the cursor is in, so a write-back there while the picker is open would preview
  the wrong slot. The slots become a read-only mirror titled `current slots`, with the frozen
  (`bIsLocked`) slot marked selected, and the picker is the landing stop.
- ✅ **The rows retain their words** (title, the effect line, Count, three bits); the greyed
  REASON is the one thing they lose — `disabledText` is never assigned and no tooltip gets it —
  so the companion re-runs the two tests the screen made.
- ⛔ **The stat block is a preview of a state that does not exist.** `UIArmory_WeaponUpgradeStats`
  has no members; the game feeds it from a throwaway change state with the selected upgrade
  applied. The companion reproduces that change state (never submitted) so the numbers spoken
  are the numbers drawn, and the stats read at announce time because the selection is what our
  write-back moves.
- **Enter is the screen's own** (`OnAccept` → `OnItemClicked` on the active list): the picker's
  open animation, the confirm dialog and the reuse-upgrades shortcut all live inside it. The
  customize rows — otherwise reached only through `OnAccept`'s no-selection forward, or the
  D-pad — activate through their own row handler. Escape is left to the game: it backs out of the
  picker, then the colour selector, then the screen.
- **The pattern picker** is the same recipe (a subclass, topmost when up): a plain list with the
  current pattern marked selected and landed on, Enter picks and closes, ⛔ Escape REVERTS to the
  starting pattern and closes — vanilla's own meaning, and the reason the current row says
  `selected`.
- The colour row opens `UIColorSelector`, which the customize recipe reads (below) — it is the
  same widget, and the topmost-of-the-family probe there does not cover this screen, so its
  grid is unread HERE until the weapon-upgrade recipe learns the same build. The row itself now
  names its swatch by hue. The name row opens the text-entry dialog, which the observer echoes.

## Manage equipment

`UIManageEquipmentMenu`, the `manage equipment` recipe, native only. Built 2026-09-04 from source
(`../customize-recon.md` §1); **not yet run live**.

- **The pause menu's shape, and the pause menu's activation** — select, then Enter to the LIST.
  It works here for the reason the rows are plain: a `UIListItemString` without a confirm button
  consumes nothing, so `UIList.OnUnrealCommand` reaches its own `OnItemClicked`. ⛔ That is a
  property of THIS row class; see the customize rules below for the row class where it fails.
- The opener is a nav-help button with no key (a gamepad's LT), which the loadout and
  squad-select recipes already expose as verbs of their own. Escape stays the game's.

## Soldier customization

The `UICustomize` family — the category menu, the category screens, the option picker, and the
colour selector inside any of them — one `customize` recipe with `X2AccessCustomizeReader`, probed
as the TOPMOST stack entry that `IsKindOf UICustomize`. Built 2026-09-04 from source
(`../customize-recon.md` §2); **not yet run live**.

- ⛔ **A `UIMechaListItem` CONSUMES Enter, so "send Enter to the list" does not reach the list's
  delegate on these rows.** `HandleClickableControls` answers any row with a `Desc` (every mecha
  row) by `Click()`ing its delegate and returning true, and `HandleCustomControls` answers a
  checkbox row through its box first — a `bReadOnly` box (the menu screen's three ALLOW rows)
  returns true WITHOUT toggling. So the activation is the SCREEN's own Enter (which is what
  reaches the row, and on the picker what picks-and-closes), and a checkbox row is toggled
  through the screen's `SimulateMouseClickOnCheckbox` on the selection — the game's own
  FXS_BUTTON_A body, minus a `bIsVisible` gate the game leaves false on screens it shows.
- ⛔ **The picker keeps no title** (`UpdateTrait` drops the string it is handed), and the screen
  beneath keeps its selection across the push. The picker is named by THAT row's label — the
  word a sighted player just read — found by walking the stack to the next screen of the
  family, past the mouse guard `bConsumeMouseEvents` pushes under every screen.
- **The rows are REUSED across a soldier cycle** (`GetListItem` spawns only past `ItemCount`),
  so the wire cache is keyed on the `Unit` POINTER as well as the rows, and discriminated on
  `UnitRef.ObjectID` — which is 0 for a character-pool unit, hence the pointer.
- **Escape stays the game's, and it REVERTS**: the picker re-fires its delegate with
  `StartingIndex`, the colour selector closes with `InitialSelection`. Both are marked `selected`
  and landed on, the pattern picker's rule.
- **The colour grid is an AID**, labelled as one in `Vocab::ColourName`: the game draws a swatch
  and a number, and the hue name is ours — coarse on purpose (eight hues, three lightnesses).
  Distribution audit: every soldier's hair reading the same hue is the collapsed-value failure.
- **Voice PREVIEW has two input paths** (both exposed on Backspace): mouse-active
  `UICustomize_Trait` has row buttons, while mouseless `UICustomize_Voice` removes those buttons
  and handles `FXS_BUTTON_X` on the screen. Read its retained `m_strPreviewLabel` for the latter;
  testing only the row widget loses preview on the keyboard path. Enter still picks and closes.
  Source evidence and live checks: `../customize-recon.md` §2.4, `../next-steps.md`.
- The soldier cycle is re-provided as a spinner exactly as the armory hub's, behind the same
  gate vanilla puts on Tab / LeftShift — E / Q under our config, and those run natively under the
  graph — (`bInArmory` and a soldier to cycle to); in the character pool's editor there is no
  cycle and no spinner.

## Covert actions

The WOTC core strategy loop (`docs/covert-actions-recon.md` is the survey). It fails in three
different ways at once, and each half of the mod owns one.

- ✅ **The action ROWS really are retained**, which puts this screen in the `UIChooseFacility`
  family rather than the `UIPersonnel_ListItem` one: `InitListItem` goes through
  `UIListItemString.SetText`, so `Text` and `bDisabled` are readable natively — and
  `Item.metadataInt = ActionState.ObjectID` (`UICovertActions.uc:368`) is written unconditionally
  for every action row, which gives the two halves a **real join key** instead of a position.
  Check which kind a row is before planning the read; this screen is the good kind.
- ⛔ **Everything else retains nothing, and the slots are not even widgets.**
  `UICovertActionSlot extends Object`, so the four slot cards never appear in the panel tree at
  all and `/gui` cannot see them. The detail card, faction panel and risk rows are ordinary
  `MC.BeginFunctionOp` pipes. What the screen DOES keep is `arrActions` — the state objects it
  populated Flash FROM — so the companion re-derives every word through the screen's own public
  accessors (`GetActionName`, `GetActionRisks`, `IsActionInfluenceMet`, …) with **not one
  `XCOMHISTORY` lookup for the card**. Tier 2 of the read-the-screen rule, verbatim.
- ⛔ **`CONFIRM ACTION` is MOUSE-ONLY in vanilla, and `EDIT` loadout is gamepad-only.**
  `LaunchButton.DisableNavigation()` (`:433`) takes the launch button out of the navigator and the
  only key path to `OnLaunchClicked` is `FXS_BUTTON_X` (`:1087`); `EditSoldierLoadout` is
  `FXS_BUTTON_Y`. Both constants come only from `XboxTypeS_X`/`_Y` in `DefaultInput.ini` — there is
  no keyboard binding in any input section, so a keyboard-only player cannot launch a covert action
  at all. Re-providing those two is most of what this surface is for. Launch goes through
  `UIButton::Click()`, which self-gates on `IsDisabled && bIsVisible`; the slot buttons go through
  the slot object's own `HandleClick("theButton"/"theButton2")`.
- ⛔ **The pad's X reaches the screen only through a Backspace secondary (NS-096).** The Menu layer
  maps X to Backspace and hides the real X, so `FXS_BUTTON_X` never arrived and X was dead while the
  game's own hint advertised it. In controller mode every node of the screen that has no secondary
  of its own carries `LaunchCovertAction(true)`, which hands the SCREEN `kCmdButtonX` (302) through
  `OnUnrealCommand` (`:1087`), the input path, as the save screen's delete does, from every node, a
  slot that offers EDIT included. EDIT is the game's Y, and in controller mode it is the slot's Y
  (Space, the tooltip key; a slot has no tooltip, so nothing is overridden). It does NOT hand the screen
  `FXS_BUTTON_Y`: `EditSoldierLoadout` (`:1020`) acts only while `bIsSelectingSlots`, the game's own
  slot mode that this recipe never enters, so the key would be silent. The slot's own
  `HandleClick("theButton2")` is called instead (the companion's `EditCovertActionLoadout`). The game
  answers X in every input mode (no `ISCONTROLLERACTIVE` test in that case), but keyboard and mouse
  mode get no secondary here: Backspace stays the game's, Enter on CONFIRM is the launch. A refused
  launch is spoken from what the screen exposes: the button's label with `Disabled` when
  `CanBeginAction` says no, the card's lock line when the button is hidden.
- ⛔ **Returning from a picker resumes the node the player pressed (NS-095).** The navigator parks the
  cursor of a screen that something covers, and the return resumes it (title skipped, the node
  spoken, so a filled slot reads as its new soldier). The park used to be refused on the very poll
  the picker was pushed: the stack walk goes blank until the pushed screen is inited, and `ParkFocus`
  read "not on the stack". A probe-failed detach now parks through a blank walk
  (`Detach(covered)`); the prune drops it if the screen really left.
  ⛔ That was not the whole fix: a slot press runs `SpeakStateAfterChange`, which found the probe
  failing the instant the picker covered the screen and called the STRICT `Detach()`, so the park was
  refused anyway (log: no "parked focus" line, "attached to covert actions" with no "resumed"). Every
  detach that follows an activation whose probe fails is a COVERED detach. A secondary verb that speaks
  its own answer sets `gSecondarySelfSpoke`, or the navigator follows it with the focused row's state text
  (the ops row's stray "selected" after a refused pad X).
  A control that EMPTIES its own node in place (squad select's Remove: `OnClickedDismissButton` rebuilds
  the card synchronously) suggests its own pressed key before the rebuild; the kernel's family fallback
  (`KeyGraph::Reconcile`) then lands on the slot's own "squad/card/N" node, not the neighbour card.
- ⛔ **Selecting a row is DESTRUCTIVE, so once a slot is filled the list stops selecting.**
  `SelectedItemChanged` (`:883`) calls `ClearSlots()` BEFORE switching `ActionRef`, submitting a
  game state that empties the OUTGOING action's staff and cost slots. For a sighted player that
  takes a deliberate click on another row; for us it was one stray arrow — and it was the arrow
  a player pressed first, because every return from the personnel picker used to land on the
  list (the navigator now resumes the slot instead; `menu_navigator.cpp`, parked focus). A
  warning on the row was tried first and is gone: it asked the player to hear and heed a
  sentence on every landing, where a key that cannot do the damage asks nothing. So while
  anyone is assigned the rows only BROWSE (no write-back), the committed action carries
  `Selected`, and Enter on another row is the switch. This is the decoupling the recipe used to
  refuse, and the reason it was refused — the confirm handler reads the screen's own
  `ActionRef`, the `UISaveGame.OnAccept` hazard — does not bite: browsing moves nothing the
  other stops describe, so the card, the risks, the slots and CONFIRM all still name the
  committed action, and the one row that says `Selected` is the one CONFIRM would launch.
- ⛔ **A slot's gate is its own `IsDisabled`, not a re-derived condition.**
  `UICovertActionStaffSlot.HandleClick` only tests `!GetAction().bStarted`, so with ANOTHER action
  in progress it would happily open the personnel picker for an action that cannot be run —
  vanilla is saved from that by `!bActionInProgress` in `OnUnrealCommand` and by
  `DisableMouseHit()`. `UpdateData` records the same decision on the slot as `IsDisabled`
  (`DisableAllSlots`/`EnableAllSlots`), so the verbs test that. One gate, the game's own.
- **The game's own slot mode is skipped.** Enter on a row calls `SelectStaffSlots()`, which rewires
  the screen's navigator into a 2×2 grid with its own Escape meaning. Our recipe owns the arrows,
  so the slots are ordinary nodes in one graph and the 2×2 is flattened to four rows — geometry is
  not information. While every slot is empty a row therefore has NO Enter: selecting IS the
  action, and Tab is the way on to the slots.
- **The risks are a LIST, not a `GraphSheet`.** Two facts per row, no column headings drawn
  anywhere, and "Soldier captured, moderate" is a complete sentence. ⚠ The bucket
  (`Low`/`Moderate`/`High`) is all a sighted player gets — `GetRiskLevel` thresholds
  `ChanceToOccur` and the raw number is never displayed, so speaking it would be the initiative-
  order leak again.
- ⚠ **We deliberately speak MORE risks than the screen draws.** `RefreshRisksPanel` bounds its loop
  by `arrActions.Length` where it means `Labels.Length` (`:524`) — the number of ACTIONS on offer,
  not of risks — so with fewer actions listed than the action has risks, the extras are blanked and
  hidden from sighted players too. The Highlander does not fix it. This goes the opposite way to
  the cheat-gated WOTC initiative order because the direction of the error is opposite: that
  overlay withholds on purpose, this is a typo losing information the design means to show.
  `covert-actions-recon.md` §6.1.
- ⚠ `XComGameState_CovertAction` is a **counter-example to "the Highlander appends"**:
  `AmbushMissionSource` (#485) and `RewardsNotGivenOnCompletion` (#810) are declared before the
  struct declarations, so `StaffSlots`/`CostSlots`/`Risks`/`NegatedRisks` all move against a
  vanilla dump. Nothing native reads them, but it is the concrete case `just sdk-adopt`'s vanilla
  refusal exists for.

## Covert action report

The loop's RESULT screen (`UICovertActionReport`), the `covert report` recipe with
`X2AccessCovertActionReader.DescribeCovertActionReport`. Built 2026-09-03 from source
(`../covert-actions-recon.md` §8b); **not yet run live**.

- ⛔ **Escape is Continue, and Continue deletes the action.** `OnUnrealCommand` answers A, Enter,
  Space and Escape with `OnContinueClicked`, which closes, raises the reward popups and
  `RemoveEntity`s the action's state object. There is no back and no abort; the recipe offers one
  button over the screen's own Enter, and the companion answers empty once `GetAction()` is none
  rather than dereferencing.
- ⛔ **The slot verbs are dead here and are not offered.** `HandleClick` gates on `!bStarted` /
  `!bCompleted`, both false forever on a completed action. The picker's `ClickCovertActionSlot` /
  `EditCovertActionLoadout` would be silent no-ops.
- ✅ **The per-soldier results are READ OFF THE SLOT OBJECTS, never recomputed.** `UpdateData`
  writes `PromoteLabel` / `Value1..Value4` onto `UICovertActionSlot` and the report branch of
  `Update()` hands exactly those to Flash — so the retained values ARE the card's argument list,
  and they are right under the Highlander's `RewardsNotGivenOnCompletion` (#810) for free. Only
  the label is a local, re-derived as the picker does (`GetNameDisplayString`, the cost string).
- **The reward line is the GRANTED values** (`GetRewardValuesString`), not the picker's preview;
  the screen's own `GetRewardString()` answers with the right one and is what is called.
- The widget tree is two nodes: `ActionSlotPanels` is empty on this screen, and `ContinueButton`'s
  `Text` is a real retained label (icon-injected on a controller, cleaned).

## Resistance orders

The card board (`UIStrategyPolicy` + `_Card` + `_DeckList`): three faction columns of order slots
plus a wild-card column, the hand of unplayed orders below, and Continue.

- ⛔ **Vanilla's keyboard has ONE verb here, and it is "leave".** `OnUnrealCommand` answers Escape
  and Enter with the same `OnClickedContinue()`; every other branch is a controller constant
  (`FXS_BUTTON_X` remove, `FXS_BUTTON_Y` filter, the DPAD navigation) or wrapped in
  `` `ISCONTROLLERACTIVE ``. Placing a card is **drag and drop** — `UIStrategyPolicy_Card.OnMouseEvent`
  is the only path into `SelectCard`. So this recipe is not narration over something that works;
  like the debris room, it is what makes the screen exist.
- ✅ **The cards retain their STRUCTURE and none of their words.** `CardRef`, `bLocked` and
  `bVital` are real fields, so native reads the board layout for itself;
  `SetCardData(Title, Desc, Quote, Image, …)` takes every word as a parameter, so the companion
  re-derives them from the `XComGameState_StrategyCard` the ref names.
- ⛔ **`ColumnIndex`/`ColumnSlot` are real fields and MUST NOT be read: the game assigns them only
  in `RealizeColumn`'s slot loop.** `CreateLockedCard` — the locked placeholder appended AFTER
  that loop on every met faction below Influential — leaves both at the default 0, so a column
  with a real slot 0 holds two cards answering (column, slot) identically. Live, that was a
  duplicate control id thrown from the build, and the navigator's throw-detach-reprobe loop made
  the whole screen silently dead at ~4 exceptions a second. The address both halves use is the
  LIST POSITION (column = the screen's `Columns[]` index, −1 the hand; slot = the item index in
  whichever list holds it) — the same index the companion's `ResolveCard` hands to `GetItem()`,
  which is what the "(column, slot)" in the rules above means.
- ⛔ **The cards are walked off the SCREEN'S OWN lists, never off the game state.**
  `Screen.Columns[i]` and `Screen.Hand` are what the screen built, in the order it built them, and
  both halves address a card by `(column, slot)` — column −1 being the hand. Re-deriving the layout
  from `ResHQ.GetHandCards()` / `FactionState.GetCardSlots()` would be a second opinion about which
  card is where, and the first time the two disagreed a verb would move the wrong card. Same
  family as the squad-select key.
- ⛔ **`SelectCard` is a two-step state machine, and reproducing the mouse gesture means
  reproducing BOTH of its gates — which are not the same gate.** Picking a card UP is
  `FXS_L_MOUSE_DOWN`, which requires the card's own `CanDragCard()`; putting one DOWN is
  `FXS_L_MOUSE_IN` under `if( bDragging )`, which tests **nothing** about the target. A blank slot
  is the normal drop target and `CanDragCard()` returns FALSE on one — so testing it on the drop
  makes every empty slot unfillable, which is the whole screen.
- ⛔ **`bEnableDragging` is the other gate and `SelectCard` does not check it** on the
  mouse+keyboard path (only the controller branch does). Outside the monthly report the card's own
  handler refuses and raises `UICantChangeOrders()`; calling `SelectCard` without that gate would
  let a player rearrange orders on a day the game forbids it. The refusal is reproduced whole —
  negative sound and the game's own popup — because that popup is the only statement anywhere of
  why, and the popup recipe already reads it. ⚠ The read-only state is said ONCE, on the screen
  name at attach (`Vocab::PolicyReadOnly`), not on each of a dozen cards: a sighted player finds
  out by clicking, which is cheap for them and costs a blind player a modal per attempt.
- **The board is its own geometry and menu mode already speaks it**: one ROW per column, its items
  the slots, all sharing a row key — so Left/Right walks one faction's slots and Up/Down steps
  between factions keeping the slot position, which is the comparison the board exists for. The
  faction's name and influence are a `PushContext` around each row, announced once on entry rather
  than repeated per card.
- ⛔ **The held card is said with a plain Value part, NOT `AnnouncementKinds::Selected`.** Selected
  also makes a node its stop's LANDING node, which would silently reroute Tab past every card
  declared before it — the hazard the kernel's own comment names.
- ⛔ **`SelectCard`'s refusal is SILENT — its final `else` plays a negative click and says
  nothing — and a blind player cannot tell that from a dead key.** Found live: a player held a
  Templar card over the Reapers empty slot pressing Enter into silence, with no way to even put
  the card down (the mouse abandons a drag by releasing over nothing; a two-step selection has no
  such gesture, and vanilla keyboard Escape LEAVES the screen). Three answers, all from the
  game's own controller build, which had already solved each: while a card is held, every legal
  drop slot says `Vocab::PolicyDropTarget` (the game highlights drop spots during a drag — this
  is parity); `X2AccessPolicyReader.DropMarker` predicts refusals by mirroring `SelectCard`
  branch for branch, and the recipe captions them (`PolicyCantPlace`, `PolicyCantPick`,
  `PolicyCantMove`) **while still sending the verb — the game stays the authority, the caption
  only covers its silence**; Enter on the held card puts it down (the `` `ISCONTROLLERACTIVE ``
  branch at `UIStrategyPolicy.uc:1612`) and Backspace while holding is `ClearInspector` on every
  node, replacing the remove verb for the duration (the controller's B/Escape at `:1253`).
- **An empty slot is NAMED, never skipped.** `RealizeColumn` hints only the wild-card column's
  blanks, so most empty slots carry no text at all; an unnamed node is a control that silently
  ceases to exist, on the one screen where the empty slots are what the player is aiming at.
  `Vocab::PolicyEmptySlot`.
- **No focus write-back through `Recipe::SetListIndex`**: the board is FIVE lists (four columns and
  the hand) and that hook takes one index against one screen. `FocusTarget::button` instead — the
  cards are navigable `UIPanel`s and the screen's navigator is live on mouse+keyboard
  (`DisableNavigation` is called only under `` `ISCONTROLLERACTIVE ``).
- The hand is NOT paginated on mouse+keyboard: `UIStrategyPolicy_DeckList.FilterCardsToDisplay`
  returns every card unless a controller is active, and the page arrows stay hidden. So the graph
  reads the whole hand and needs no paging verb.
- ⚠ `XComGameState_ResistanceFaction.GetColumnHint()` returns `""` unconditionally (a shipped
  `//TODO`), so the column-hint pipe carries nothing and is not read.

## Round 6 batch V: promotion alerts

`eAlert_TrainingComplete`, `eAlert_ClassEarned` and `eAlert_SoldierPromoted` route A/Enter/Space to
`OnCancelClicked` and swallow B/Escape while a button is hidden (`UIAlert.OnUnrealCommand`). Their
buttons now press the handler their own click delegate is bound to (Button0 `OnConfirmClicked`,
Button1 `OnCancelClicked`) through `InvokeScreenVerb`. A `Hide()`n button keeps its Flash caption
("View Soldier" when `UIArmory_Promotion` is stacked), so the companion's alert record carries
`hide0`/`hide1` from `UIButton.bIsVisible` and the recipe drops the hidden ones. Unverified live.

## Round 8 batch X: alerts, arrivals, research

- ⛔ **A single-button alert whose OK is Flash slot 1 cannot be closed by Escape.**
  `BuildSitrepIntroAlert` and `BuildSoldierCompatibilityIntroAlert` queue an empty Button 0 and
  `Button1.Hide()`, leaving the only button in `Button2` (bound to `OnCancelClicked` by
  `InitButton`, `UIAlert.uc:1101`). The pad layer sent that button Escape, and in controller mode
  `UIAlert.OnUnrealCommand` swallows Escape and B whenever either button is hidden
  (`UIAlert.uc:5604`). The recipe now presses slot 1 through `OnCancelClicked` for every alert, and
  slot 0 through the Enter route (which carries the Contact and Outpost affordability gates a
  direct `OnConfirmClicked` would skip). The one alert that binds differently is `eAlert_Objective`,
  whose builder rewires `Button2.OnClickedDelegate` to `TellMeMore` (`UIAlert.uc:1671`), so its
  slot 1 runs that. Unverified live.
- ⛔ **Resistance Faction Located is not a `UIAlert`.** It is `UIFactionPopup` (title
  `m_strFactionMetTitle`). The companion read only the faction name; it now mirrors `BuildScreen`:
  the header block, one row per unlock (`GetNewStrategyCardsListString`,
  `GetNowAvailableCovertActionListString`) and the leader quote. Unverified live.
- ⛔ **A hand-rolled word cache is invisible to `Detach()`.** The promotion recipe kept its own
  record vector, keyed on row pointers that `PopulateData` never changes (it reuses its list
  items), so the confirm dialog's detach and the purchase behind it left the old words standing
  ("promotion available, Blood Trail, available"). It is a `WireCache` now, with the row flags in
  `extra`, and the activation invalidates it.
- ⛔ **The Squaddie (class) row is not addressed by tree index.** `PopulateData` draws ONE ability
  there, always in the SECOND icon: tree entry 0 when it has a template, entry 1 otherwise. The
  reader emitted rank 0 by tree index, so the Grenadier's Launch Grenade (entry 0) sat on the
  hidden first icon and the row read empty (live 2026-11-03) while the Specialist's lined up by
  luck. `X2AccessPromotionReader.AppendTree` now mirrors the game's choice onto branch 1 on the
  classic screen. The PsiOp screen draws that icon from a DIFFERENT list — the unit's
  `GetEarnedSoldierAbilities()` entry 0, or the locked placeholder when it has no template — and
  the reader mirrors that separately. The hero screen keeps its columns. Unverified live.
- ⛔ **The classic screen's free pick is at the LOWEST unassigned rank, not the newest.**
  `PopulateData` marks `SetPromote(true)` on the first rank at or below the unit's own with no
  ability taken and draws every unassigned rank above it disabled. The reader offered the pick only
  at `GetRank() - 1`, so a reward Colonel read "no choice left at this rank" on Corporal through
  Major (user 2026-11-10). `FirstPickRank` mirrors the game; the ranks waiting above it are the
  `later` state ("choose at an earlier rank first"), never `spent`. NS-151.
- The mission blade's GOps IGNORE button (`UIMission_GOps.IgnoreButton`, a widget of its own, not
  `Button2`) was never offered; it is `BTN_IGNORE` now. A sitrep's description opens with its own
  name ("The Lost" over "The Lost are known..."), so `X2AccessHelper.JoinNameAndDescription` drops
  the name when the description already begins with it.
- Research rows carry the cost and the duration the card draws (`research=1` on the row record),
  and starting a project says "Research started" (`CommodityResearchStarted`); the game draws no
  word of its own for it, the picker just closes.
- ⛔ **Arrival titles** (`WatchArrivals` in `menu_navigator.cpp`): the After Action report, the
  Geoscape (new instance, or back from the Avenger), the class-intro cinematic card and the
  photobooth say their title once when they become the topmost screen, recipe or not. The recipe's
  own attach then skips its name for that screen. The cinematic card swallows every key
  (`UISoldierIntroCinematic.OnUnrealCommand`), so it says "Cinematic" with no skip hint.
- ⛔ **The four shell listeners a recipe covers are muted in `X2Access_Speak`** (difficulty, main
  menu, narrative content, soundtrack): they spoke before the recipe could attach, which made every
  shell arrival a stray row, a doubled title or a row description ahead of its title.

## Round 9 batch Z1: ring activation, research outcome, alerts

- ⛔ **A on the Geoscape ring acts on the RING, not the tray.** The ring (PageUp/Down, the right
  stick) never moves the tray's focus, so the menu's activate hit whatever the tray was parked on:
  after "Western U.S." an A flew the Avenger to Reaper HQ, and with the tray empty it did nothing.
  `GeoScanner` now holds a ring-armed flag (set by every ring step, cleared by any tray move through
  `SpeakMove`, by `Detach` and by the activation), and `Recipes::OnActivate` routes to
  `X2AccessGeoScanner.ActivateRingSelection` while it is set. The companion mirrors the pin's own A
  (`UIStrategyMapItem_Region.OnUnrealCommand`, FXS_BUTTON_A): contact button drawn, make contact;
  else relay button drawn, install it; else `AttemptSelectionCheckInterruption`, which is the
  region's `OnDefaultClicked` and every other pin's icon delegate. The target is the ObjectID the
  ring last spoke, re-fetched, never an index. Both modes (Enter and pad A). Unverified live.
- ⛔ **"Research started" is judged by the research state.** With a project running the press opens
  `UIChooseResearch.ConfirmSwitchResearchPopup`; the list stops being the focused screen, the row
  read as gone and the outcome was spoken before the player answered. `RememberCommodityRow` keeps
  the tech's ObjectID (`m_arrRefs`), `DescribeResearchStarted` finds a non-paused project on it, and
  `WatchPendingResearch` (navigator tick) speaks once the choose-research screen has left the stack
  and the project is running. A cancelled dialog never speaks.
- ⛔ **The alert text cache is keyed on the alert's own panel.** Symbol, path and name are shared by
  queued alerts of one family, so a replaced alert was served its predecessor's words under its own
  title. The key now carries the screen, the library panel, its Flash cache index and the newest
  batch's sequence number (`FlashShadow::LatestSeq`).
- **A new Geoscape instance with no gap is not an arrival** (`WatchArrivals`): the game spawns a
  fresh `UIStrategyMap` on a flight start too, and "Geoscape" was spoken between the contact
  confirm closing and "Avenger departing".
- **Pad wording** for hints spoken in controller mode: `CommodityLeaveHintPad`,
  `GeoscapeLeaveHintPad`, `KeyBackspacePad` (the voice preview verb, X on the pad). The save
  list's delete hint in the shell recipe still says Backspace.
- `CleanText` collapses exactly two stops in a row: the game's own strings end a sentence on a
  region name ("ADVENT control has risen in Eastern U.S..").

## Round 10: GOps launch, switch-research outcome, outcome lines

Built offline from `SrcOrig`, unverified live.

- ⛔ **`UIDialogueBox` IS a stack entry** (`AddDialog` pushes it onto `Movie.Stack`), so a
  top-of-stack finder answers null the instant a dialog opens over its screen. The research
  watcher read that null as "the Switch Research dialog was answered", asked the research state
  on the next tick while the dialog was still up, and dropped the line for good. A watcher that
  waits on a dialog remembers the SCREEN INSTANCE and waits for `IsScreenOnStack` to go false
  (`WatchPendingResearch`, `WatchPendingCovertLaunch`); each exit path logs.
- ⛔ **On the GOps blade A, Enter and Space all reach `ConfirmButton`** (`UIMission.OnUnrealCommand`
  tests it before Button1); Button1-3 only select the shown op. The companion emits CONFIRM first
  (with the selected site, "TARGET SITE, <region>") so the Enter jump from a briefing line lands on
  the launch, and the selectors go to their own `sites` stop under the panel's TARGET SITE(S)
  heading, the shown op `Selected`. Before, the jump landed on Button1 and A re-selected the op
  already shown: the blade could not be launched on the pad. A from a briefing line lands on
  CONFIRM and a second A launches (two presses, deliberately: the jump never activates). The
  sites stop comes AFTER the buttons although the screen draws it above them, because
  `MoveToFirstActivatable` takes the first activatable node of the following stops in order.
- **Outcome lines** where the game shows only a changed card: resistance orders pick-up / place
  (column label and slot) / return to hand / remove, decided on a LIVE read at the press rather
  than from the render's closure; covert actions cost paid / refunded, soldier cleared, soldier
  assigned (judged on the first build back from the picker), and "Covert action started" after the
  confirm alert is accepted.
- The covert action ROW carries its own reward and duration (per action, the same getters the
  card's are), so they are heard while choosing. The covert report's results cards follow the
  title, reward and faction in the SAME stop.
- Squad select: a short key hint (`SquadCardHint` / `SquadCardHintPad`) rides on the screen
  name, so it is said once per attach and not on a resumed return; it was first put on every
  card's top control, about 20 words per lateral step. Space on any card control re-reads the
  soldier (keyboard, and mouse mode); on a pad Y is not that any more (NS-110, below).
- ⛔ **Squad select, controller mode: X, Y, LT and RT are the GAME's buttons on every node
  (NS-110).** `UISquadSelect.OnUnrealCommand` (`UISquadSelect.uc:1700-1754`): X = launch the mission,
  or the next squad while `AllSquads.Length < SquadCount - 1`; Y = Build Items (only after
  `T0_M5_WelcomeToEngineering`); LT = Manage Equipment (`OnManageEquipmentPressed`, controller mode
  only); RT = Boost Soldier (`OnBoostSoldier`, a no-op without the Recovery Chamber). The recipe hands
  the screen the game's own `FXS_BUTTON_X / Y / LTRIGGER / RTRIGGER` through `OnUnrealCommand`
  (`SquadSelectPadButton`): X and Y ride every node's `OnSecondary` (Backspace) and `OnTooltip` (Space)
  as in NS-096; LT and RT arrive as the synthetic PageUp / PageDown, which the claims in
  `menu_navigator.cpp` (`squadPad`: this recipe, controller mode, synthetic key only) forward, so the
  triggers stay hidden from the game everywhere else. Heard 2026-11-06: LT on the RELEASE phase opens Manage Equipment (command 332) and Y opens Build Items (303), from a card and from the actions stop; RT (333) is a silent no-op without the Recovery Chamber; X on an empty squad says "Launch mission, unavailable, Not enough soldiers". None of the four handlers reads the focused
  slot. A launch refused by the game (`LaunchButton` disabled) is also SPOKEN: the button's label,
  "disabled", and its tooltip reason; the game itself only plays a sound. The `actions` stop still
  carries launch, Build Items, Boost and Manage Equipment as nodes. Moved: the card's Y re-read of the
  soldier is keyboard-only; stepping onto the card names it. Keyboard and mouse mode unchanged.
