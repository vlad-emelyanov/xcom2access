// X2AccessUnitReader
// The SELECTED unit — who the player is controlling right now, and what shape they are in.
// Same contract as X2AccessTileReader and X2AccessTacticalReader: the C++ layer owns the gate,
// the key and the speech, calls these functions on this class's default object via ProcessEvent
// (game thread, from the frame pump) and reads NativeResult back through reflection right after
// the call returns. Nothing here runs on its own — no listeners, no timers, no polling.
//
// TWO SURFACES, one subject. PollSelection is the automatic half: it says who you just switched
// to. AnnounceUnit is the on-demand half (semicolon): the whole stat block, whenever you ask.
//
// WHY THE SWITCH IS POLLED AND TAB IS NOT CLAIMED. Selecting a soldier submits no game state
// and triggers no event — it is a VISUALIZER change on XComTacticalController, so there is
// nothing for X2AccessTacticalEvents to listen to and X2AccessReplayNarration's frame walk
// never sees it either. Watching the controller instead of claiming Tab leaves the vanilla
// binding exactly where the player's config put it, and it catches every OTHER way the
// selection moves, which a Tab claim never could: clicking a soldier, the start of your turn,
// and the game re-selecting for you when the unit you were on is knocked out or falls.
//
// SIGHTED PARITY. Every value spoken here is drawn on screen and readable nowhere else, because
// both surfaces are write-only pipes into Flash:
//   name, class                -> UITacticalHUD_SoldierInfo.SetStats (the soldier panel)
//   health, shield, armour     -> UIUnitFlag.RealizeStats — literally the three values
//                                 X2AccessTacticalReader.DescribeTargetHealth already reads, so
//                                 a soldier of yours and an enemy in the reticle are worded the
//                                 same and the two surfaces cannot drift apart
//   action points              -> UIUnitFlag.RealizeMoves (the move pips)
//   overwatch held             -> UIUnitFlag.AS_SetOverwatchIcon
//   concealment                -> the flag's own concealment icon
//   enemies visible            -> UITacticalHUD_Enemies, the strip of enemy icons beside the
//                                 reticle, which is per-SOLDIER ("currently visible aliens to
//                                 the active soldier" is Firaxis' own header comment) and
//                                 therefore changes under the player on every Tab. Counted
//                                 rather than listed: the object scanner's enemy key is where
//                                 the individual enemies are read out, and repeating them here
//                                 would make every switch a paragraph
//   bonus / penalty effects    -> the soldier panel's buff arrows. SetStats shows only WHETHER
//                                 there are any; the names live in the tooltip a mouse player
//                                 opens by hovering — so naming them on a key is the same
//                                 on-demand parity the H shot breakdown is, not extra sight.
//
// ⛔ ACTION POINTS ARE A FRIENDLY-ONLY READOUT. UIUnitFlag.RealizeMoves draws the move pips
// inside a bIsFriendly branch — "Only show moves for friendly units" is Firaxis' own comment on
// it — so how many actions an ALIEN has left is a fact the game shows nobody. That is the whole
// reason this reader is scoped to the SELECTED unit rather than to whatever the object scanner
// or the tile cursor is pointing at: the selected unit is always one of yours, so the parity
// question never arises. Do NOT generalize these functions to take an arbitrary unit without
// splitting the action-point clause off first.
//
// GC rule: this object is a CDO — value-typed state only, NEVER object references.

class X2AccessUnitReader extends Object;

// Written by every entry point; read by native immediately after the ProcessEvent returns.
var string NativeResult;

// The wire format for BuildSoldierRecords: records joined by REC_SEP, fields within a record by
// FLD_SEP, each field key=value. PRINTABLE separators — UnrealScript string literals do not
// process escapes, so a "backslash n" would be those two literal characters and split on
// nothing. Same pair every X2Access*Reader declares; changing one is changing all.
const REC_SEP = "~|~";
const FLD_SEP = "~:~";

// Change detection for the automatic poll. An ObjectID only (a value type — CDO rule).
// 0 means "nothing announced yet", which is also the reset state.
var int LastSelectedID;

// How long a selection readout may wait behind an action still being shown, in real seconds, and
// when the current wait began (0 = not waiting). See HoldForNarration.
const SELECTION_HOLD_MAX = 4.0;
var float SelectionHoldStart;

// ---------------------------------------------------------------------------
// Entry points (called from native)
// ---------------------------------------------------------------------------

// Forget whoever was selected, so the next poll reads the selection out in full. Native calls
// this once per MISSION, when the tactical HUD reaches the screen stack — not every time the
// layer becomes usable again. Object IDs live in the campaign's history and a soldier keeps hers
// from one mission to the next, so without this the first selection of the next mission could
// match the last of the previous one and never be spoken; resetting on modals instead would
// re-announce the same soldier every time a dialogue box closed.
function ResetSelection()
{
	NativeResult = "";
	LastSelectedID = 0;
}

// The automatic half, called on the C++ tick while the tactical HUD is usable. Silent unless the
// selection actually MOVED — this runs several times a second, and a poll that talks about its
// own failures is unusable. AnnounceUnit is the one that always answers.
function PollSelection()
{
	local XComGameState_Unit UnitState;

	NativeResult = "";

	// The tile cursor's resolver, not one of ours: GetActiveUnit() returns the controller's
	// ControllingUnitVisualizer var, which lags or sits empty in stretches of a mission, and
	// ActiveUnitState() already falls back to the durable ControllingUnit reference for exactly
	// that reason. One resolver means the readout and the cursor can never name different units.
	UnitState = class'X2AccessTileReader'.static.ActiveUnitState();
	if (UnitState == none)
		return;

	// Whose soldier is this? The controller's selection is normally one of yours, and a
	// mind-controlled ADVENT unit joins eTeam_XCom and is legitimately announced. Anything else
	// reaching this var is the visualizer following a unit the player does not command, and
	// narrating that would hand out enemy turn order the game shows nobody.
	//
	// ⛔ Tested BEFORE the change check, and LastSelectedID is deliberately left alone here: a
	// unit that is not ours is not "the selection" as far as this reader is concerned. Recording
	// it would make every transient visualizer follow during the enemy turn look like a change
	// BACK to your own soldier the moment it ended, and re-announce them turn after turn.
	if (UnitState.GetTeam() != eTeam_XCom)
		return;

	// The first selection of a new turn carries the soldier's action points, and they are last
	// turn's until the group's turn-begin frame lands. Hold the line, recording nothing, while the
	// turn-start brief is owed: it is spoken after the brief, and by then the selected unit is the
	// one the game settled on. The pending state itself is capped by real time in PollTurnBrief, so it cannot stick.
	if (class'X2AccessMissionPoll'.static.TurnBriefPending())
		return;

	// A new turn re-reads the selected soldier even when it is the one the last turn ended on: the
	// check below speaks only a CHANGE, and the brief above has just been given without a name.
	if (class'X2AccessMissionPoll'.static.TakeReselect())
		LastSelectedID = 0;

	// The mission's first turn arms no brief, but its points are dealt after the opening selection
	// too: hold the readout until they exist (HoldFirstTurnSelection explains the gate and its cap).
	if (UnitState.ObjectID != LastSelectedID && class'X2AccessMissionPoll'.static.HoldFirstTurnSelection(UnitState))
		return;

	if (UnitState.ObjectID == LastSelectedID)
	{
		SelectionHoldStart = 0;
		return;
	}

	// The selection moves on as soon as a soldier's move leaves them nothing to do, while that move's
	// own arrival line is still on its way: it is queued when the move's visualization block
	// completes and spoken a drain later, behind whatever native has already queued this frame.
	// Waiting here puts the arrival first, which is the order a sighted player sees them in.
	if (HoldForNarration())
		return;
	SelectionHoldStart = 0;
	LastSelectedID = UnitState.ObjectID;

	NativeResult = DescribeSelection(UnitState);
}

// True while the new selection should wait for narration that belongs before it: lines the
// companion has queued and native has not drained yet, or an action the visualizer is still
// playing (the arrival of the move that ended the last soldier's turn is spoken when it completes).
// The visualizer half gives up after SELECTION_HOLD_MAX so a stuck visualization cannot silence a
// selection for good. Nothing is recorded while waiting, so the next poll asks again.
private function bool HoldForNarration()
{
	local float Now;

	if (class'X2AccessNarrator'.default.PendingCount <= 0
		&& !class'XComGameStateVisualizationMgr'.static.VisualizerBusy())
	{
		SelectionHoldStart = 0;
		return false;
	}
	// Either reason starts the same clock, and the cap is checked first for both, so a steady
	// stream of narrator lines cannot starve the readout any more than a stuck visualization can.
	Now = class'WorldInfo'.static.GetWorldInfo().RealTimeSeconds;
	if (SelectionHoldStart == 0)
		SelectionHoldStart = Now;
	if (Now - SelectionHoldStart >= SELECTION_HOLD_MAX)
	{
		`log("X2Access: selection hold capped, speaking now", , 'X2Access');
		return false;
	}
	return true;
}

// A soldier-cycle key (the pad bumper, E or Q) was pressed and the poll saw no switch. The game
// does nothing when no OTHER soldier can act (Visualizer_CycleToNextAvailableUnit finds nobody and
// returns false), and a sighted player sees nothing change, so this says why. Called by native a
// short while after the press, only when the poll spoke no selection line meanwhile.
//
// Says it only when it is TRUE: the selection has settled on the soldier the poll last announced,
// that soldier has actions, and no other living soldier does (the game's own UnitHasActionsAvailable,
// the test the cycle itself applies). The tutorial turns cycling off and a reflex action locks the
// selection, so in those cases the press did nothing for another reason and stays silent.
function AnnounceNoSwitch()
{
	local XComGameStateHistory History;
	local XComGameState_Unit UnitState, Other;
	local X2TacticalGameRuleset Rules;
	local X2CharacterTemplate Template;
	local XComGameState_Player ActionPlayer;
	local int Others;

	NativeResult = "";

	if (`TUTORIAL != none)
		return;
	UnitState = class'X2AccessTileReader'.static.ActiveUnitState();
	if (UnitState == none || UnitState.GetTeam() != eTeam_XCom
		|| UnitState.ObjectID != LastSelectedID
		|| UnitState.ReflexActionState == eReflexActionState_SelectAction)
		return;
	Rules = `TACTICALRULES;
	if (Rules == none || Rules.GetStateName() != 'TurnPhase_UnitActions')
		return;
	// Only on XCom's own turn: the same test the tile reader's PlayerControl makes. During the
	// enemy turn the cycle does nothing for a different reason and must not be explained as this.
	ActionPlayer = XComGameState_Player(`XCOMHISTORY.GetGameStateForObjectID(
		Rules.GetCachedUnitActionPlayerRef().ObjectID));
	if (ActionPlayer == none || ActionPlayer.GetTeam() != eTeam_XCom
		|| !Rules.AllowVisualizerSelection() || !Rules.UnitHasActionsAvailable(UnitState))
		return;

	History = `XCOMHISTORY;
	foreach History.IterateByClassType(class'XComGameState_Unit', Other)
	{
		if (Other.ObjectID == UnitState.ObjectID || Other.GetTeam() != eTeam_XCom
			|| Other.IsDead() || Other.bRemovedFromPlay)
			continue;
		Template = Other.GetMyTemplate();
		if (Template != none && Template.bIsCosmetic)
			continue;
		if (Rules.UnitHasActionsAvailable(Other))
			Others++;
	}
	if (Others > 0)
		return;

	NativeResult = class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.OnlyOneCanAct,
		class'X2AccessHelper'.static.ShortName(UnitState));
}

// The on-demand half (semicolon): the selected unit's whole stat block. Unlike the poll this
// ALWAYS says something — a pressed key must never be silent.
function AnnounceUnit()
{
	local XComGameState_Unit UnitState;

	NativeResult = "";

	UnitState = class'X2AccessTileReader'.static.ActiveUnitState();
	if (UnitState == none)
	{
		NativeResult = class'X2AccessVocab'.default.NoUnitSelected;
		return;
	}

	// Keep the poll quiet about what was just spoken, the same discipline
	// X2AccessTacticalReader.AnnounceShot follows.
	LastSelectedID = UnitState.ObjectID;

	NativeResult = DescribeUnit(UnitState);
}

// ---------------------------------------------------------------------------
// The squad brief
// ---------------------------------------------------------------------------

// The on-demand half of the brief (the I key): the whole picture in one breath, whenever asked. A
// pressed key must never be silent, and BuildSquadBrief always opens with the enemy count (or its
// zero), so this can only be empty when there is no history to read at all.
//
// Right after "Your Turn" the points are last turn's until the group's turn-begin frame lands, and
// the brief read then said everyone was Done. While that brief is still owed the key is not answered
// here: the wish is recorded and X2AccessMissionPoll.PollTurnBrief speaks the full brief the moment
// the points exist (a fraction of a second later), so the key is late and never wrong.
function AnnounceSquad()
{
	NativeResult = "";
	if (class'X2AccessMissionPoll'.static.DeferSquadBrief())
		return;

	NativeResult = BuildSquadBrief(false);
	if (NativeResult == "")
		NativeResult = class'X2AccessVocab'.default.NoUnitSelected;
}

// One builder for two callers: the I key (bTurnStart false, everything) and the turn-start line in
// X2AccessMissionPoll (bTurnStart true, the short form: enemies, then only the soldiers who start the
// turn unable to act, then reinforcements and the timer). Phrases, each omitted when empty:
//   enemies          the count of units the enemy key's ring lists, the Lost included
//                    (X2AccessObjectScanner.IsVisibleHostile, one test for both) and a spoken zero, because a key owes an answer and "nothing in
//                    view" is the answer a player listens for. Enemies out of sight are not here.
//   Ready: / Done:   squad order (the HQ squad list, then any other XCom-team unit). A soldier with
//                    action points is Ready, with the flag's pip count (ActionPointWords); one with
//                    none is Done, carrying the overwatch word if the flag draws the icon and the
//                    status words the squad ring speaks (StatusWords, concealment left out: it is
//                    not a reason to be unable to act). The short form lists only the Done group,
//                    under its own heading, since Done there means the turn began with no actions.
//   reinforcements   only while the HUD's countdown panel is visible (the same panel gate
//                    X2AccessMissionPoll.PollCountdown uses), the spawner's number, the HUD's words.
//   the timer        only the special-mission counters that are drawn (CounterWords, the same read
//                    the orientation line uses). No turn number: the standard HUD draws none.
// Every figure is something a sighted player reads off the screen: the unit flags' pips and icons,
// the strip, the countdown panel and the counter panels.
static function string BuildSquadBrief(bool bTurnStart)
{
	local XComGameStateHistory History;
	local XComGameState_HeadquartersXCom XComHQ;
	local XComGameState_Unit UnitState;
	local XComGameState_AIReinforcementSpawner Spawner;
	local UIScreenStack Stack;
	local UITacticalHUD HUD;
	local UISpecialMissionHUD Special;
	local X2CharacterTemplate Template;
	local array<int> Order;
	local string Result, Ready, Done, Reinforcements, Status, Entry, ShortName, Down;
	local int i, EnemyCount;

	History = `XCOMHISTORY;

	foreach History.IterateByClassType(class'XComGameState_Unit', UnitState)
	{
		if (class'X2AccessObjectScanner'.static.IsVisibleHostile(UnitState))
			EnemyCount++;
	}
	if (EnemyCount == 0)
		Result = class'X2AccessVocab'.default.BriefNoEnemies;
	else
		Result = class'X2AccessVocab'.static.Count(EnemyCount,
			class'X2AccessVocab'.default.BriefEnemies_One,
			class'X2AccessVocab'.default.BriefEnemies_Few,
			class'X2AccessVocab'.default.BriefEnemies_Many);

	XComHQ = XComGameState_HeadquartersXCom(
		History.GetSingleGameStateObjectForClass(class'XComGameState_HeadquartersXCom', true));
	if (XComHQ != none)
	{
		for (i = 0; i < XComHQ.Squad.Length; i++)
			Order.AddItem(XComHQ.Squad[i].ObjectID);
	}
	foreach History.IterateByClassType(class'XComGameState_Unit', UnitState)
	{
		if (UnitState.GetTeam() == eTeam_XCom && Order.Find(UnitState.ObjectID) == INDEX_NONE)
			Order.AddItem(UnitState.ObjectID);
	}

	for (i = 0; i < Order.Length; i++)
	{
		UnitState = XComGameState_Unit(History.GetGameStateForObjectID(Order[i]));
		// The squad ring's roster test, clause for clause: yours, alive, still on the map, and not a
		// GREMLIN, which has no flag and so nothing a sighted player reads.
		if (UnitState == none || UnitState.GetTeam() != eTeam_XCom || UnitState.IsDead()
			|| UnitState.bRemovedFromPlay)
			continue;
		Template = UnitState.GetMyTemplate();
		if (Template != none && Template.bIsCosmetic)
			continue;

		ShortName = class'X2AccessHelper'.static.ShortName(UnitState);
		Down = DownWords(UnitState);
		// A soldier who is down keeps the points the game dealt, so the count alone called a bleeding
		// out soldier Ready. Down is Done, and the status words below name why.
		if (UnitState.NumAllActionPoints() > 0 && Down == "")
		{
			if (!bTurnStart)
				class'X2AccessHelper'.static.AppendJoined(Ready, class'X2AccessVocab'.static.FillS2(
					class'X2AccessVocab'.default.BriefUnit, ShortName,
					class'X2AccessHelper'.static.ActionPointWords(UnitState)), "; ");
			continue;
		}

		Status = "";
		if (Down == "")
			class'X2AccessHelper'.static.AppendComma(Status,
				class'X2AccessTacticalReader'.static.DescribeTargetOverwatch(UnitState));
		class'X2AccessHelper'.static.AppendComma(Status,
			class'X2AccessObjectScanner'.static.StatusWords(UnitState, true));

		if (Status == "")
			Entry = ShortName;
		else
			Entry = class'X2AccessVocab'.static.FillS2(class'X2AccessVocab'.default.BriefUnit,
				ShortName, Status);
		// Entries of the Done list are separated by a semicolon: a soldier's own status words
		// carry commas, and AppendJoined leaves a game string that ends in a terminator alone.
		class'X2AccessHelper'.static.AppendJoined(Done, Entry, "; ");
	}

	if (Ready != "")
		class'X2AccessHelper'.static.AppendPart(Result,
			class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.BriefReady, Ready));
	if (Done != "")
		class'X2AccessHelper'.static.AppendPart(Result, class'X2AccessVocab'.static.FillS(
			bTurnStart ? class'X2AccessVocab'.default.BriefUnable : class'X2AccessVocab'.default.BriefDone,
			Done));

	// A soldier standing in the blast of a burning explosive object (NS-130), at turn start only.
	if (bTurnStart)
		class'X2AccessHelper'.static.AppendPart(Result, class'X2AccessExplosives'.static.BlastRangeLine());
	// Soldiers inside the zone of a pending two-turn attack (NS-137), at turn start only.
	if (bTurnStart)
		class'X2AccessHelper'.static.AppendPart(Result, class'X2AccessPendingBlast'.static.ZoneLine());

	Stack = `SCREENSTACK;
	if (Stack != none)
	{
		HUD = UITacticalHUD(Stack.GetFirstInstanceOf(class'UITacticalHUD'));
		if (HUD != none && HUD.m_kCountdown != none && HUD.m_kCountdown.bIsVisible)
		{
			foreach History.IterateByClassType(class'XComGameState_AIReinforcementSpawner', Spawner)
			{
				if (Spawner.Countdown <= 0)
					continue;
				Reinforcements = class'X2AccessObjectScanner'.static.ReinforcementsLabel();
				class'X2AccessHelper'.static.AppendComma(Reinforcements,
					class'X2AccessObjectScanner'.static.TurnWords(Spawner.Countdown));
				class'X2AccessHelper'.static.AppendPart(Result, Reinforcements);
			}
		}

		Special = UISpecialMissionHUD(Stack.GetScreen(class'UISpecialMissionHUD'));
		if (Special != none)
		{
			class'X2AccessHelper'.static.AppendPart(Result,
				class'X2AccessMissionPoll'.static.CounterWords(Special.m_kGenericTurnCounter));
			class'X2AccessHelper'.static.AppendPart(Result,
				class'X2AccessMissionPoll'.static.CounterWords(Special.m_kTurnCounter2));
		}
	}

	// Where the enemy transport lands (NS-138), right after the transport counter.
	class'X2AccessHelper'.static.AppendPart(Result, class'X2AccessEnemyEvac'.static.BriefLine());

	return Result;
}

// The HUD graph's Soldier stop: one wire record per FACT the tactical HUD shows about the
// selected soldier, in spoken order. Called by native once per graph rebuild (the plan's
// one-call-per-rebuild budget); the graph makes one label node of each record.
//
// SIGHTED PARITY, same audit as the header's table plus the two panels the `;` line does not
// cover: the WEAPON readout (UITacticalHUD_Inventory.Update — primary weapon name — and
// UITacticalHUD_Weapon.SetWeaponAndAmmo — Ammo of GetClipSize, hidden for infinite-ammo
// weapons), and the soldier panel's aim number, promotion arrow, focus meter, bond icon and
// hack-reward icons (UITacticalHUD_SoldierInfo.SetStats / UpdateFocusLevelVisibility /
// SetHackingInfo — each fact mirrored from the exact branch that draws it).
//
// Enemies-visible is deliberately NOT a record here: the switch line and `;` carry the count,
// and the individual enemies are the queued Enemies stop's business.
//
// Facts that overlap the `;` readout go through the SAME composers (DescribeTargetHealth,
// DescribeActions, effect names from GetUISummary_UnitEffectsByCategory), so the stop and the
// key can never disagree — the shared-oracle rule.
function BuildSoldierRecords()
{
	local XComGameState_Unit UnitState;
	local string Recs;

	NativeResult = "";

	UnitState = class'X2AccessTileReader'.static.ActiveUnitState();
	if (UnitState == none)
		return;
	// Same leak guard as PollSelection: a unit the player does not command is not "the
	// selection", and describing it would hand out enemy state the game shows nobody.
	if (UnitState.GetTeam() != eTeam_XCom)
		return;

	AddFactRecord(Recs, UnitState.ObjectID, "who", DescribeWho(UnitState));
	AddFactRecord(Recs, UnitState.ObjectID, "health",
		class'X2AccessTacticalReader'.static.DescribeTargetHealth(UnitState));
	AddFactRecord(Recs, UnitState.ObjectID, "actions", DescribeActions(UnitState));
	AddFactRecord(Recs, UnitState.ObjectID, "aim", DescribeAim(UnitState));
	AddFactRecord(Recs, UnitState.ObjectID, "promotion", DescribePromotion(UnitState));
	AddFactRecord(Recs, UnitState.ObjectID, "weapon", DescribeWeapon(UnitState));
	AddFactRecord(Recs, UnitState.ObjectID, "concealment", DescribeConcealment(UnitState));
	AddFactRecord(Recs, UnitState.ObjectID, "focus", DescribeFocus(UnitState));
	AddFactRecord(Recs, UnitState.ObjectID, "bond", DescribeBond(UnitState));
	AddHackRecords(Recs, UnitState);
	AddEffectRecords(Recs, UnitState);

	NativeResult = Recs;
}

// One fact record. An empty text is a fact that does not apply (no concealment, no bond) — the
// record is simply not emitted, which is safe here because nothing positional rides on record
// order: every record names its own kind, and the graph ids carry it.
private function AddFactRecord(out string Recs, int ObjectID, string Kind, string Text)
{
	if (Text == "")
		return;
	if (Recs != "")
		Recs $= REC_SEP;
	Recs $= "kind=" $ Kind $ FLD_SEP $ "text=" $ Text $ FLD_SEP $ "oid=" $ string(ObjectID);
}

// Name and class — the `;` line's own first two parts, through the same composers.
private function string DescribeWho(XComGameState_Unit UnitState)
{
	local string Result;

	Result = class'X2AccessTacticalEvents'.static.UnitName(UnitState);
	AppendPart(Result, DescribeType(UnitState));
	return Result;
}

// The aim number beside the class icon — SetStats queues it for soldiers only (aimPercent is -1
// for civilians and enemies, which hides it), so the same gate applies. The caption is the
// game's own localized stat label, confirmed populated on the live CDO 2026-08-31 ("Меткость").
private function string DescribeAim(XComGameState_Unit UnitState)
{
	if (!UnitState.IsSoldier())
		return "";
	return class'X2TacticalGameRulesetDataStructures'.default.m_aCharStatLabels[eStat_Offense]
		@ string(int(UnitState.GetCurrentStat(eStat_Offense)));
}

// The panel's level-up arrow (SetStats' isLeveledUp), in the exact localized word squad select's
// promote button uses — the same source X2AccessAfterActionReader ships.
private function string DescribePromotion(XComGameState_Unit UnitState)
{
	if (UnitState.CanRankUpSoldier())
		return class'UISquadSelect_ListItem'.default.m_strPromote;
	return "";
}

// The weapon readout: UITacticalHUD_Inventory.Update shows the PRIMARY weapon's localized name
// and UITacticalHUD_Weapon.SetWeaponAndAmmo its Ammo of GetClipSize — with the ammo pips
// suppressed for an infinite-ammo weapon, mirrored here by dropping the clause. The "ammo"
// lead-in is ours and English, same standing as the tactical reader's "damage"/"cooldown".
private function string DescribeWeapon(XComGameState_Unit UnitState)
{
	local XComGameState_Item Weapon;
	local string Result;

	Weapon = UnitState.GetPrimaryWeapon();
	if (Weapon == none || !Weapon.ShouldDisplayWeaponAndAmmo())
		return "";

	Result = Weapon.GetMyTemplate().GetItemFriendlyName(Weapon.ObjectID);
	if (!Weapon.HasInfiniteAmmo())
		class'X2AccessHelper'.static.AppendComma(Result,
			class'X2AccessVocab'.static.Fill2(class'X2AccessVocab'.default.AmmoOf,
				Weapon.Ammo, Weapon.GetClipSize()));
	// An empty weapon is the reason Fire has left the bar and RELOAD leads it: say so in words.
	if (class'X2AccessTacticalReader'.static.DescribeOutOfAmmo(UnitState) != "")
		class'X2AccessHelper'.static.AppendComma(Result, class'X2AccessVocab'.default.OutOfAmmo);
	return Result;
}

// The focus meter, through the SAME tuple the panel reads (CHHelpers.GetFocusTuple — Highlander
// #257), so a mod that overrides the focus UI overrides this line with it. Data[6] is the
// localized label ("FOCUS" for a Templar), Data[1]/Data[2] the level and its max.
private function string DescribeFocus(XComGameState_Unit UnitState)
{
	local XComLWTuple Tup;

	Tup = class'CHHelpers'.static.GetFocusTuple(UnitState);
	if (Tup == none || !Tup.Data[0].b)
		return "";
	return Tup.Data[6].s @ class'X2AccessVocab'.static.Fill2(
		class'X2AccessVocab'.default.PositionOf, Tup.Data[1].i, Tup.Data[2].i);
}

// The bond icon: level, and who with — the half a sighted player gets from the icon's tooltip.
// "Bond" is ours and English (the game localizes bond text as full sentences, none of them a
// caption), same open decision as the effect lead-ins.
private function string DescribeBond(XComGameState_Unit UnitState)
{
	local StateObjectReference BondmateRef;
	local SoldierBond BondInfo;
	local XComGameState_Unit Bondmate;
	local string Result;

	if (!UnitState.HasSoldierBond(BondmateRef, BondInfo))
		return "";

	Result = class'X2AccessVocab'.static.Fill1(class'X2AccessVocab'.default.BondLevel,
		BondInfo.BondLevel);
	Bondmate = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(BondmateRef.ObjectID));
	if (Bondmate != none)
		class'X2AccessHelper'.static.AppendComma(Result,
			class'X2AccessTacticalEvents'.static.UnitName(Bondmate));
	return Result;
}

// The hack-reward icons (SetHackingInfo): up to three, localized friendly names, present only
// while a hack bonus is actually active on this unit.
private function AddHackRecords(out string Recs, XComGameState_Unit UnitState)
{
	local X2HackRewardTemplateManager Mgr;
	local X2HackRewardTemplate Template;
	local int i;

	Mgr = class'X2HackRewardTemplateManager'.static.GetHackRewardTemplateManager();
	for (i = 0; i < UnitState.CurrentHackRewards.Length && i < 3; ++i)
	{
		Template = Mgr.FindHackRewardTemplate(UnitState.CurrentHackRewards[i]);
		if (Template != none)
			AddFactRecord(Recs, UnitState.ObjectID, "hack", Template.GetFriendlyName());
	}
}

// One record per buff arrow, category first — the panel keeps bonuses and penalties apart
// (green vs red arrow), so which of the two an effect is counts as something on screen. Same
// list, same filter as DescribeEffects (the `;` composer); only the granularity differs.
private function AddEffectRecords(out string Recs, XComGameState_Unit UnitState)
{
	local array<UISummary_UnitEffect> Effects;
	local int i;

	Effects = UnitState.GetUISummary_UnitEffectsByCategory(ePerkBuff_Bonus);
	for (i = 0; i < Effects.Length; i++)
		AddFactRecord(Recs, UnitState.ObjectID, "bonus",
			class'X2AccessVocab'.default.BonusLabel @ Effects[i].Name);

	Effects = UnitState.GetUISummary_UnitEffectsByCategory(ePerkBuff_Penalty);
	for (i = 0; i < Effects.Length; i++)
		AddFactRecord(Recs, UnitState.ObjectID, "penalty",
			class'X2AccessVocab'.default.PenaltyLabel @ Effects[i].Name);
}

// ---------------------------------------------------------------------------
// Wording
// ---------------------------------------------------------------------------

// What a switch is worth saying: who, in what shape, can they still act, and what can they see.
// Deliberately shorter than the full block — the player is usually cycling, and the next press
// supersedes this line anyway (native sends it on the Focus channel). The class rides the name; the
// conditions and the effect names wait for the key.
//
// The enemy count earns its place on the SHORT line because it is the one value here that
// changes with the switch rather than describing the soldier: health and actions are facts a
// player can ask for later, while "does this one see anything?" is the reason they pressed Tab.
// ⛔ But ZERO IS SILENT here — most switches on most missions happen with nothing in sight, so a
// spoken zero would be the clause heard most often and the least often wanted. The usual reason
// to speak an empty answer does not apply: this line always names the soldier, so the player
// still hears it fire. `;` passes bSpeakZero and gets the explicit "No enemies visible".
//
// COVER IS AN EARCON HERE AND NOTHING ELSE: the soldier's own tile knocks its cover (X2AccessCoverCues),
// and the line gains no words, so a switch is exactly as long as before. The knocks wait SelectDelay
// when the soldier sees an enemy, the game's own condition for its alert sound
// (UITacticalHUD_Enemies.OnActiveUnitChanged), so the two do not fuse. A re-read gives the words.
private function string DescribeSelection(XComGameState_Unit UnitState)
{
	local string Result, Enemies;
	local XComWorldData WorldData;
	local vector TilePos;
	local int CueFlags;
	local bool bFlanked;
	local X2TacticalGameRuleset Rules;

	Result = class'X2AccessTacticalEvents'.static.UnitName(UnitState);
	// The class rides the name as a clause of the same sentence ("Squaddie Matthew White, Ranger"):
	// the soldier panel draws the class icon (UITacticalHUD_SoldierInfo.UpdateSoldierInfo,
	// GetSoldierClassTemplate().IconImage), so the class is on screen; this is its localized name
	// (DescribeType, the same word the full readout uses). Empty for non-soldiers: nothing added.
	class'X2AccessHelper'.static.AppendComma(Result, DescribeType(UnitState));
	AppendPart(Result, class'X2AccessTacticalReader'.static.DescribeTargetHealth(UnitState));
	// Once the mission has ended the HUD is going away and "No actions left" is noise over the
	// hand-off (2026-11-06: said over the dropship cinematic). The action words wait for a live turn.
	Rules = `TACTICALRULES;
	if (Rules == none || !Rules.HasTacticalGameEnded())
		AppendPart(Result, DescribeActions(UnitState));
	Enemies = class'X2AccessTacticalReader'.static.DescribeVisibleEnemies(UnitState);
	AppendPart(Result, Enemies);
	// The red shield on the soldier's own unit flag (UIUnitFlag.RealizeCover calls UnitState.IsFlanked),
	// through the ONE shared flank test (X2AccessTileReader.FlankersAtTile): visible enemies only, per
	// enemy direction, and a soldier on open ground is "No cover", never flanked. The flag counts
	// every flanker, hidden ones included; the fog rule outranks it here. Said by the flanked tone,
	// after the knocks (the word only in Mode 0).
	bFlanked = class'X2AccessTileReader'.static.IsUnitFlanked(UnitState);
	AppendPart(Result, bFlanked ? class'X2AccessCoverCues'.static.FlankedWord() : "");
	// Standing inside the blast of a burning explosive object (NS-130): the area the game paints
	// when that object is aimed at. Soldiers in range only, one phrase.
	AppendPart(Result, class'X2AccessExplosives'.static.BlastWords(UnitState));
	// And inside the zone a Psi Bomb, Rift or Blazing Pinions has marked and will hit next turn (NS-137).
	AppendPart(Result, class'X2AccessPendingBlast'.static.ZoneWords(UnitState));

	WorldData = `XWORLD;
	TilePos = WorldData.GetPositionFromTileCoordinates(UnitState.TileLocation);
	class'X2AccessTileReader'.static.DescribeCoverEdges(TilePos, false, CueFlags);
	class'X2AccessCoverCues'.static.Play(CueFlags,
		Enemies != "" ? class'X2AccessCoverCues'.default.SelectDelay : 0.0, bFlanked);
	return Result;
}

// Everything the soldier panel and the unit flag show about this unit, in one line.
private function string DescribeUnit(XComGameState_Unit UnitState)
{
	local string Result;

	Result = class'X2AccessTacticalEvents'.static.UnitName(UnitState);
	AppendPart(Result, DescribeType(UnitState));
	AppendPart(Result, class'X2AccessTacticalReader'.static.DescribeTargetHealth(UnitState));
	AppendPart(Result, DescribeActions(UnitState));
	AppendPart(Result, DescribeConcealment(UnitState));
	// true: this one was ASKED for, so "No enemies visible" is the answer rather than a clause
	// the player did not want. The switch line takes the silent form — see DescribeSelection.
	AppendPart(Result,
		class'X2AccessTacticalReader'.static.DescribeVisibleEnemies(UnitState, true));
	AppendPart(Result, DescribeEffects(UnitState));
	return Result;
}

// What KIND of unit this is. For a soldier that is the class the panel draws an icon for, in the
// game's own localized word. For anything else it is already said: GetName(eNameType_RankFull)
// gives a non-soldier its CHARACTER TEMPLATE name — "Сектоид" is both the name and the type — so
// repeating it would only make the line longer.
private function string DescribeType(XComGameState_Unit UnitState)
{
	local X2SoldierClassTemplate ClassTemplate;

	if (!UnitState.IsSoldier())
		return "";

	ClassTemplate = UnitState.GetSoldierClassTemplate();
	if (ClassTemplate == none)
		return "";

	return ClassTemplate.DisplayName;
}

// The game's own status word for a soldier who cannot act at all: bleeding out first, then
// unconscious, the same two words and order StatusWords leads with. Empty for everyone else.
// Static and public so the squad brief and this reader cannot disagree about who is down.
static function string DownWords(XComGameState_Unit UnitState)
{
	if (UnitState == none)
		return "";
	if (UnitState.IsBleedingOut())
		return class'X2AccessHelper'.static.BleedOutWords(UnitState);
	if (UnitState.IsUnconscious())
		return class'X2StatusEffects'.default.UnconsciousFriendlyName;
	return "";
}

// The move pips, plus the overwatch icon beside them. NumAllActionPoints() is the count
// RealizeMoves feeds Flash, not a re-derivation: it counts every action point TYPE, which is why
// a Momentum or move-only point still reads as an action the player has.
private function string DescribeActions(XComGameState_Unit UnitState)
{
	local string Result;

	// A soldier who is down cannot act, whatever the points say: speak the game's status word, and
	// no actions and no overwatch (the flag draws the critical-wound counter, not a pip row).
	Result = DownWords(UnitState);
	if (Result != "")
		return Result;

	Result = class'X2AccessHelper'.static.ActionPointWords(UnitState);

	// The flag's own test (AS_SetOverwatchIcon), not a guess at what a reserve point means.
	if (UnitState.ReserveActionPoints.Find('Overwatch') > -1)
		class'X2AccessHelper'.static.AppendComma(Result, class'X2AccessHelper'.static.OverwatchWord());

	return Result;
}

private function string DescribeConcealment(XComGameState_Unit UnitState)
{
	if (UnitState.IsConcealed())
		return class'UITacticalHUD'.default.m_strConcealed;
	return "";
}

// The buff and debuff arrows, named. Both lists come from the unit's own UI summary, so an
// effect appears here exactly when the panel draws an arrow for it:
// GetUISummary_UnitEffectsByCategory filters on the persistent effect's bDisplayInUI and
// IsEffectCurrentlyRelevant, which is what keeps a dormant or spent effect out of the line.
//
// This is also where disorientation, burning, poison, bind and the rest get spoken without a
// hand-written English word for any of them — Name is the effect's own localized FriendlyName.
//
// ⛔ PANIC AND STUN ARE NOT AMONG THEM, and an earlier version of this comment said they were —
// which is how this readout went a whole campaign never once saying a soldier was stunned. The
// pair, the reason and the game's own words for them are X2AccessHelper.UnlistedPenaltyWords, led
// into the PENALTY category below; the fix went there rather than here because the object
// scanner's squad ring needs the same pair and the two must never answer differently about one
// soldier.
//
// The two categories stay APART rather than merging into one list, because the panel keeps them
// apart: a bonus draws a green arrow and a penalty a red one, so which of the two an effect is
// counts as something on screen. The two lead-in words are ours and English — the game ships no
// localized label for either (its only "Effects" string is the graphics option) — which is the
// same open decision the Avenger's position phrases are, not a defect.
private function string DescribeEffects(XComGameState_Unit UnitState)
{
	local string Result, Bonuses, Penalties;

	Bonuses = EffectNames(UnitState, ePerkBuff_Bonus);
	if (Bonuses != "")
		Result = class'X2AccessVocab'.default.BonusesLabel @ Bonuses;

	Penalties = EffectNames(UnitState, ePerkBuff_Penalty);
	if (Penalties != "")
		AppendPart(Result, class'X2AccessVocab'.default.PenaltiesLabel @ Penalties);

	return Result;
}

// Static and public: the HUD graph's Targets stop names an enemy's buffs and debuffs through this
// same composer, so a soldier's effect list and an enemy's read alike — and, since the unlisted
// pair leads the penalty category HERE rather than at either call site, a stunned ADVENT trooper
// on the Targets stop reads it too, which is the fact that decides whether to spend the shot.
//
// The pair goes FIRST because it outranks the arrows: "can this unit act at all" is answered
// before "what is it carrying".
static function string EffectNames(XComGameState_Unit UnitState, EPerkBuffCategory Category)
{
	local array<UISummary_UnitEffect> Effects;
	local string Result;
	local int i;

	if (UnitState == none)
		return "";

	if (Category == ePerkBuff_Penalty)
		class'X2AccessHelper'.static.AppendComma(Result,
			class'X2AccessHelper'.static.UnlistedPenaltyWords(UnitState));

	Effects = UnitState.GetUISummary_UnitEffectsByCategory(Category);
	for (i = 0; i < Effects.Length; i++)
	{
		// The bleed-out effect is drawn with its turns left, so it is spoken with them.
		if (Category == ePerkBuff_Penalty && UnitState.IsBleedingOut()
			&& Effects[i].Name == class'X2StatusEffects'.default.BleedingOutFriendlyName)
			class'X2AccessHelper'.static.AppendComma(Result, class'X2AccessHelper'.static.BleedOutWords(UnitState));
		else
			class'X2AccessHelper'.static.AppendComma(Result, Effects[i].Name);
	}

	return Result;
}

// ---------------------------------------------------------------------------
// Shared plumbing — X2AccessHelper owns the join rule; this is call-site sugar
// ---------------------------------------------------------------------------

private function AppendPart(out string Result, string Part)
{
	class'X2AccessHelper'.static.AppendPart(Result, Part);
}
