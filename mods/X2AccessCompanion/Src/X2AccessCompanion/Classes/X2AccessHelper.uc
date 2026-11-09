// X2AccessHelper
// Shared static utility functions for accessibility screen listeners.
// Provides common helpers for collecting nav help text, reading widget
// values from UIMechaListItem, etc.

class X2AccessHelper extends Object;

// Written by the native-callable functions at the bottom of this file and reflected out by the
// ASI right after the synchronous ProcessEvent returns — the same pattern X2AccessTileReader uses.
// CDO rule: value-typed state only, never object references.
var string NativeResult;

// Must match kVocabSep in src/tutorial_reader.cpp.
const VOCAB_SEP = "~|~";

// ---------------------------------------------------------------------------
// Joining spoken phrases — THE one implementation
// ---------------------------------------------------------------------------
//
// ⛔ NEVER join two spoken phrases with a bare separator. The GAME ends plenty of its own strings
// with '.', '!', '?', ':' or ';', and blindly adding ours voices a doubled terminator at the
// player — which most screen readers pause on twice and some read as an ellipsis. This is the
// same rule X2Access::Graph::AppendPhrase enforces natively (src/Graph/GraphAnnouncer.cpp, four
// kernel tests) with the SAME terminator set, so a string reads alike whichever layer composed
// it; CLAUDE.md states it for every surface that composes speech outside a recipe.
//
// It lives here, on the shared oracle, because it was rediscovered LIVE three times first —
// "5 дн.. 1 of 1 staff slots filled" on the ant farm (2026-08-21), "получает маскировку..
// Неудача" on the hacking pad (2026-08-20) and "ЗАДАЧА:," on the Skyranger briefing — and each
// time the fix went into one function while its siblings kept the naive body. Every companion
// copy now delegates here, so the next surface inherits the rule instead of rediscovering it.
//
// ⛔ The test is on the ACCUMULATED result's tail, never on the incoming part: the separator goes
// BETWEEN them, so it is the left-hand side that decides whether one is needed at all.
static function bool EndsPhrase(string Text)
{
	local string Last;

	if (Text == "")
		return false;

	Last = Right(Text, 1);
	return Last == "." || Last == "!" || Last == "?" || Last == ":" || Last == ";";
}

// A self-punctuated part takes a plain SPACE; everything else takes the separator. An empty part
// is dropped WITHOUT its separator — CLAUDE.md's "join after cleaning, never before": a nickname
// that CleanText reduces to nothing must not leave a comma standing behind it.
static function AppendJoined(out string Result, string Part, string Separator)
{
	if (Part == "")
		return;
	if (Result != "")
		Result $= EndsPhrase(Result) ? " " : Separator;
	Result $= Part;
}

// Sentence join — stacking independent facts into one readout ("Impassable. Full cover north").
static function AppendPart(out string Result, string Part)
{
	AppendJoined(Result, Part, ". ");
}

// Clause join — parts of ONE sentence ("Sectoid, 4 tiles, 2 north").
static function AppendComma(out string Result, string Part)
{
	AppendJoined(Result, Part, ", ");
}

// A sitrep is drawn as its name over its description, and the description usually opens with the
// same words ("The Lost" over "The Lost are known to..."), so reading both back to back said the
// name twice. When the description already begins with the name, the description is the whole
// line; otherwise the two are joined as sentences.
static function string JoinNameAndDescription(string Name, string Description)
{
	local string Result, Next;

	// The prefix must end on a word boundary: "The Lost" opens "The Lost are..." but not
	// "The Lostwithiel...".
	if (Name != "" && Len(Description) >= Len(Name) && Left(Description, Len(Name)) ~= Name)
	{
		Next = Mid(Description, Len(Name), 1);
		if (Next == "" || InStr(" .,:;!?-", Next) != INDEX_NONE)
			return Description;
	}

	Result = Name;
	AppendPart(Result, Description);
	return Result;
}

// True when Value already says the name in Label, so a banner that draws a name twice is spoken
// once. Deliberately narrow, because dropping a real alert is the worst failure here and a doubled
// name is only noise: it matches the FULL label, or the label with a leading rank token removed
// (a first word ending in a full stop, "Col."), the shape of a unit's rank-and-name over its plain
// full name ("Col. Juanita Marquez" over "Juanita Marquez is burning."). A label with no rank token
// is matched whole only, so "Reinforcements Incoming" is never cut by a value that says "Incoming".
// This is WITHIN one banner's fields, never between two events.
static function bool TextRepeatsName(string Value, string Label)
{
	local string Stripped, Haystack;
	local int At;

	if (Label == "" || Value == "")
		return false;

	Haystack = Caps(Value);
	if (InStr(Haystack, Caps(Label)) != INDEX_NONE)
		return true;

	At = InStr(Label, " ");
	if (At > 1 && Mid(Label, At - 1, 1) == ".")
	{
		Stripped = Mid(Label, At + 1);
		if (Len(Stripped) >= 3 && InStr(Haystack, Caps(Stripped)) != INDEX_NONE)
			return true;
	}

	return false;
}

// Collect all visible button labels from a UINavigationHelp bar.
// Returns a period-separated string of button text.
static function string CollectNavHelp(UINavigationHelp NavHelp)
{
	local string Result;

	if (NavHelp == none)
		return "";

	Result = CollectContainerButtons(NavHelp.LeftContainer);

	if (NavHelp.CenterContainer != none)
	{
		if (Result != "")
			Result $= ". ";
		Result $= CollectContainerButtons(NavHelp.CenterContainer);
	}

	if (NavHelp.RightContainer != none)
	{
		if (Result != "")
			Result $= ". ";
		Result $= CollectContainerButtons(NavHelp.RightContainer);
	}

	return Result;
}

// Collect text from all UIButton children in a container panel.
static function string CollectContainerButtons(UIPanel Container)
{
	local string Result;
	local int i;
	local UIButton Btn;

	if (Container == none)
		return "";

	for (i = 0; i < Container.ChildPanels.Length; i++)
	{
		Btn = UIButton(Container.ChildPanels[i]);
		if (Btn != none && Btn.Text != "")
		{
			if (Result != "")
				Result $= ". ";
			Result $= Btn.Text;
		}
	}

	return Result;
}

// Return "Checked" or "Unchecked" for a UIMechaListItem with a checkbox.
static function string GetCheckboxState(UIMechaListItem Item)
{
	if (Item != none && Item.Checkbox != none)
	{
		if (Item.Checkbox.bChecked)
			return class'X2AccessVocab'.default.Checked;
		return class'X2AccessVocab'.default.Unchecked;
	}
	return "";
}

// Return slider value as "X percent" string.
// UE3/Scaleform sliders store percent as 0-100 (not 0.0-1.0).
static function string GetSliderPercent(UIMechaListItem Item)
{
	if (Item != none && Item.Slider != none)
		return class'X2AccessVocab'.static.Fill1(class'X2AccessVocab'.default.PercentValue,
			int(Item.Slider.percent));
	return "";
}

// Return current spinner display value.
static function string GetSpinnerValue(UIMechaListItem Item)
{
	if (Item != none && Item.Spinner != none)
		return Item.Spinner.Value;
	return "";
}

// Return current dropdown selection text.
static function string GetDropdownValue(UIMechaListItem Item)
{
	if (Item != none && Item.Dropdown != none)
	{
		if (Item.Dropdown.SelectedItem >= 0 && Item.Dropdown.SelectedItem < Item.Dropdown.Items.Length)
			return Item.Dropdown.Items[Item.Dropdown.SelectedItem];
	}
	return "";
}

// Auto-detect widget type and return its current value as a TTS string.
static function string GetItemValueString(UIMechaListItem Item)
{
	if (Item == none)
		return "";

	// Check each sub-widget; only the active one is non-none after UpdateData*
	if (Item.Slider != none)
		return GetSliderPercent(Item);
	if (Item.Checkbox != none)
		return GetCheckboxState(Item);
	if (Item.Spinner != none)
		return GetSpinnerValue(Item);
	if (Item.Dropdown != none)
		return GetDropdownValue(Item);

	return "";
}

// ---------------------------------------------------------------------------
// The soldier identity block both mission bookends share
// ---------------------------------------------------------------------------
//
// Squad select and after action describe the same soldiers, and until this block existed the
// sameness was maintained by a COMMENT in each file promising to match the other. One
// implementation is the two-surfaces-must-agree rule (the cover-readout lesson) applied to
// people. Tactical health is deliberately NOT this: X2AccessTacticalReader words HP off
// GetMaxStat, a different source answering a different screen.

// The name line, falling back to the first name exactly as the cards' UpdateData does — an
// empty line here would cost the join its field.
static function string DescribeSoldierName(XComGameState_Unit Unit)
{
	local string NameStr;

	NameStr = Unit.GetName(eNameType_Last);
	if (NameStr == "")
		NameStr = Unit.GetName(eNameType_First);
	return NameStr;
}

// The short spoken name of a unit: surname, else first name, else the full name for a unit that has
// neither (a MEC, a template-named alien). The squad brief and the arrival line name soldiers this
// way so a six-soldier roster fits one breath; the rings keep the full name.
static function string ShortName(XComGameState_Unit Unit)
{
	local string NameStr;

	if (Unit == none)
		return "";
	NameStr = DescribeSoldierName(Unit);
	if (NameStr == "")
		NameStr = Unit.GetName(eNameType_Full);
	return NameStr;
}

// The word for the psi-gift markup. That icon has no caption anywhere, so the honest label is
// the game's own name for what it means — the Psi Operative class — rather than a coinage of
// ours.
static function string PsiWord()
{
	local X2SoldierClassTemplate Psi;

	Psi = class'X2SoldierClassTemplateManager'.static.GetSoldierClassTemplateManager()
		.FindSoldierClassTemplate('PsiOperative');
	return Psi != none ? Psi.DisplayName : "";
}

// The word for the overwatch icon on a unit flag (UIUnitFlag.AS_SetOverwatchIcon). The icon has no
// caption, so the word is the game's own name for what it means, the Overwatch ability, and only an
// ability template that has lost its name falls to ours.
static function string OverwatchWord()
{
	local X2AbilityTemplate Template;

	Template = class'X2AbilityTemplateManager'.static.GetAbilityTemplateManager().FindAbilityTemplate('Overwatch');
	if (Template != none && Template.LocFriendlyName != "")
		return Template.LocFriendlyName;

	return class'X2AccessVocab'.default.Overwatch;
}

// The move pips on a friendly unit flag, spoken: UIUnitFlag.RealizeMoves draws one pip per entry of
// ActionPoints (NumAllActionPoints, every action point TYPE, so a Momentum or move-only point counts)
// and pads the row to two empties when the unit has fewer. Zero pips is the game's own empty row, so
// it takes the existing no-actions word. The overwatch icon is a separate flag element and is NOT
// part of this phrase. Shared by the squad ring, the soldier readout, the squad brief and the
// arrival line so the four cannot count differently.
static function string ActionPointWords(XComGameState_Unit UnitState)
{
	local int Points;

	if (UnitState == none)
		return "";

	Points = UnitState.NumAllActionPoints();
	if (Points <= 0)
		return class'X2AccessVocab'.default.NoActionsLeft;
	return class'X2AccessVocab'.static.Count(Points,
		class'X2AccessVocab'.default.Actions_One,
		class'X2AccessVocab'.default.Actions_Few,
		class'X2AccessVocab'.default.Actions_Many);
}

// The health bar, in the same numbers UIUtilities_Strategy hands the bar itself.
static function string DescribeSoldierHealth(XComGameState_Unit Unit)
{
	local int Cur, Max;

	Cur = class'UIUtilities_Strategy'.static.GetUnitCurrentHealth(Unit);
	Max = class'UIUtilities_Strategy'.static.GetUnitMaxHealth(Unit);
	if (Max <= 0)
		return "";

	return class'X2AccessVocab'.static.Fill2(class'X2AccessVocab'.default.TargetHealth, Cur, Max);
}

// The will bar plus the mental-state label (the persistent form of the walk-up's tired/shaken
// flyover — AddWillStateFlyovers speaks GetMentalStateLabel for BelowReadyWillState).
// `bSkipDeadOrCaptured` is after action's reading, where a KIA or captured soldier's will bar
// means nothing; squad select never shows such a card and passes false.
static function string DescribeSoldierWill(XComGameState_Unit Unit, bool bSkipDeadOrCaptured)
{
	local string Result;

	if (!Unit.UsesWillSystem())
		return "";
	if (bSkipDeadOrCaptured && (!Unit.IsAlive() || Unit.bCaptured))
		return "";

	Result = string(class'UIUtilities_Strategy'.static.GetUnitWillPercent(Unit)) $ "% will";
	if (Unit.BelowReadyWillState())
		AppendComma(Result, Unit.GetMentalStateLabel());

	return Result;
}

// ---------------------------------------------------------------------------
// The armory header — shared by every UIArmory screen that reads it
// ---------------------------------------------------------------------------
//
// UISoldierHeader pushes its name line and its stat column into Flash and retains none of it,
// so each armory reader has to compose them. ONE implementation, so the loadout and the hub
// name a soldier identically (the two-surfaces-must-agree rule). Mirrors
// UISoldierHeader.PopulateData: the base stat plus what abilities give, then the inventory's
// contribution as the signed bonus the screen prints beside it; psi only for a psi operative,
// exactly as the header gates it.

// Full name with nickname, then the rank name and the class for anyone past rookie.
static function string DescribeArmorySoldier(XComGameState_Unit Unit)
{
	local string Result;

	Result = Unit.GetName(eNameType_FullNick);
	if (Unit.GetRank() > 0)
	{
		AppendComma(Result, class'X2ExperienceConfig'.static.GetRankName(Unit.GetRank(),
			Unit.GetSoldierClassTemplateName()));
		if (Unit.GetSoldierClassTemplate() != none)
			AppendComma(Result, Unit.GetSoldierClassTemplate().DisplayName);
	}
	return Result;
}

// The header's stat column, in its own order. CheckGameState is the screen's — the loadout
// previews an equip through it, the hub passes its own (usually none).
static function string DescribeArmoryStats(XComGameState_Unit Unit, XComGameState CheckGameState)
{
	local string Result;

	AppendComma(Result, ArmoryStatLine(class'UISoldierHeader'.default.m_strAimLabel, Unit, CheckGameState,
		eStat_Offense));
	AppendComma(Result, ArmoryStatLine(class'UISoldierHeader'.default.m_strHealthLabel, Unit, CheckGameState,
		eStat_HP));
	AppendComma(Result, ArmoryStatLine(class'UISoldierHeader'.default.m_strMobilityLabel, Unit,
		CheckGameState, eStat_Mobility));
	AppendComma(Result, ArmoryStatLine(class'UISoldierHeader'.default.m_strWillLabel, Unit, CheckGameState,
		eStat_Will));
	AppendComma(Result, ArmoryStatLine(class'UISoldierHeader'.default.m_strArmorLabel, Unit, CheckGameState,
		eStat_ArmorMitigation));
	AppendComma(Result, ArmoryStatLine(class'UISoldierHeader'.default.m_strDodgeLabel, Unit, CheckGameState,
		eStat_Dodge));
	AppendComma(Result, ArmoryStatLine(class'UISoldierHeader'.default.m_strTechLabel, Unit, CheckGameState,
		eStat_Hacking));
	if (Unit.IsPsiOperative())
		AppendComma(Result, ArmoryStatLine(class'UISoldierHeader'.default.m_strPsiLabel, Unit,
			CheckGameState, eStat_PsiOffense));

	return Result;
}

static function string ArmoryStatLine(string Label, XComGameState_Unit Unit, XComGameState CheckGameState,
	ECharStatType Stat)
{
	local int Base, Bonus;
	local string Result;

	Base = int(Unit.GetCurrentStat(Stat)) + Unit.GetUIStatFromAbilities(Stat);
	Bonus = Unit.GetUIStatFromInventory(Stat, CheckGameState);

	Result = Label @ string(Base);
	if (Bonus > 0)
		Result $= " +" $ string(Bonus);
	else if (Bonus < 0)
		Result $= " " $ string(Bonus);
	return Result;
}

// ---------------------------------------------------------------------------
// Tactical tile description helpers
// ---------------------------------------------------------------------------

// Return period-separated hazard names for a tile (e.g. "Fire. Poison."). The words are the
// object scanner's hazard ring's, from the shared vocabulary.
static function string DescribeHazards(XComWorldData WorldData, TTile Tile)
{
	local string Result;

	if (WorldData.TileContainsFire(Tile))
		AppendPart(Result, class'X2AccessVocab'.default.Fire);
	if (WorldData.TileContainsPoison(Tile))
		AppendPart(Result, class'X2AccessVocab'.default.Poison);
	if (WorldData.TileContainsSmoke(Tile))
		AppendPart(Result, class'X2AccessVocab'.default.Smoke);
	if (WorldData.TileContainsAcid(Tile))
		AppendPart(Result, class'X2AccessVocab'.default.Acid);
	AppendPart(Result, DescribePendingArea(Tile));

	return Result;
}

// The hazard kinds a path touches, "path crosses fire" for the tiles on the way and "ends in fire" for
// the tile it stops on, both from the mirrored test described at X2AccessTileReader.DescribePathHazards:
// a path tile past the unit's own holds fire, poison or acid (XComWorldData.TileContains*) and the
// moving unit is not immune to it (XComGameState_Unit.IsImmuneToWorldHazard). The game draws these as
// the hazard markers of the path preview (XComPathingPawn.HazardMarkers, filled by the native
// UpdateHazardMarkerInfo, so the condition is mirrored and not read). Tiles[0] is the unit's own tile
// and is skipped. Shared by the cursor's move preview and the melee move-attack targeting line.
static function string PathHazardWords(array<TTile> Tiles, XComGameState_Unit UnitState)
{
	local XComWorldData WorldData;
	local string Result, Crossed, Ends, Zone;
	local int i, Last;

	if (UnitState == none || Tiles.Length < 2)
		return "";

	WorldData = `XWORLD;
	Last = Tiles.Length - 1;
	for (i = 1; i <= Last; i++)
	{
		if (i < Last)
			AppendHazardKinds(WorldData, UnitState, Tiles[i], Crossed);
		else
			AppendHazardKinds(WorldData, UnitState, Tiles[i], Ends);
	}

	// The tile the path stops on may lie inside a pending two-turn attack's zone (NS-137).
	Zone = class'X2AccessPendingBlast'.static.ZoneKindsAtTile(Tiles[Last]);
	if (Zone != "")
		AppendComma(Ends, Zone);

	if (Crossed != "")
		AppendComma(Result, class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.PathHazards, Crossed));
	if (Ends != "")
		AppendComma(Result, class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.PathEndsIn, Ends));
	return Result;
}

// Add the fire, poison and acid words this tile holds to Kinds, each once, for a unit that is not
// immune to it.
static function AppendHazardKinds(XComWorldData WorldData, XComGameState_Unit UnitState, TTile Tile, out string Kinds)
{
	local string Word;

	Word = class'X2AccessVocab'.default.Fire;
	if (WorldData.TileContainsFire(Tile) && !UnitState.IsImmuneToWorldHazard('X2Effect_ApplyFireToWorld')
		&& InStr(Caps(Kinds), Caps(Word)) == INDEX_NONE)
		AppendComma(Kinds, Word);

	Word = class'X2AccessVocab'.default.Poison;
	if (WorldData.TileContainsPoison(Tile) && !UnitState.IsImmuneToWorldHazard('X2Effect_ApplyPoisonToWorld')
		&& InStr(Caps(Kinds), Caps(Word)) == INDEX_NONE)
		AppendComma(Kinds, Word);

	Word = class'X2AccessVocab'.default.Acid;
	if (WorldData.TileContainsAcid(Tile) && !UnitState.IsImmuneToWorldHazard('X2Effect_ApplyAcidToWorld')
		&& InStr(Caps(Kinds), Caps(Word)) == INDEX_NONE)
		AppendComma(Kinds, Word);
}

// A two-turn attack's warning area (NS-137): Codex Psi Bomb, Avatar Dimensional Rift, Archon and
// Archon King Blazing Pinions. Stage one leaves a delayed-activation effect on the caster that
// retains the stage-one input context (target locations) until the next turn begins, when it is
// removed and stage two fires; the blast tiles are stage two's own multi-target style around those
// locations, the same query the game's AI uses for its two-turn attack tiles. The Pinions keep the
// Archon's landing point in location 0 and the impact points after it. Not covered: the Sectopod
// Wrath Cannon (a line, aimed by the Sectopod's own pose, no zone is drawn) and the self-destruct
// triggers (no delayed effect; their blast is the existing explosion line).
static function bool GetPendingArea(XComGameState_Effect EffectState, out array<TTile> Tiles)
{
	local XComGameStateHistory History;
	local XComWorldData WorldData;
	local XComGameState_Unit SourceUnit;
	local XComGameState_Ability BlastAbility;
	local StateObjectReference AbilityRef;
	local X2AbilityTemplate BlastTemplate, FirstTemplate;
	local array<TTile> Part;
	local vector TargetLocation;
	local TTile Tile;
	local int i, First, j;

	if (EffectState == none || EffectState.bRemoved
		|| EffectState.ApplyEffectParameters.AbilityInputContext.TargetLocations.Length == 0)
		return false;
	FirstTemplate = class'XComGameState_Ability'.static.GetMyTemplateManager().FindAbilityTemplate(
		EffectState.ApplyEffectParameters.AbilityInputContext.AbilityTemplateName);
	if (FirstTemplate == none || FirstTemplate.TwoTurnAttackAbility == '')
		return false;
	if (X2Effect_DelayedAbilityActivation(EffectState.GetX2Effect()) == none)
		return false;
	History = `XCOMHISTORY;
	SourceUnit = XComGameState_Unit(History.GetGameStateForObjectID(
		EffectState.ApplyEffectParameters.SourceStateObjectRef.ObjectID));
	if (SourceUnit == none || !SourceUnit.IsAlive())
		return false;
	AbilityRef = SourceUnit.FindAbility(FirstTemplate.TwoTurnAttackAbility);
	BlastAbility = XComGameState_Ability(History.GetGameStateForObjectID(AbilityRef.ObjectID));
	if (BlastAbility == none)
		return false;
	BlastTemplate = BlastAbility.GetMyTemplate();
	if (BlastTemplate == none || BlastTemplate.AbilityMultiTargetStyle == none)
		return false;

	if (X2AbilityMultiTarget_BlazingPinions(FirstTemplate.AbilityMultiTargetStyle) != none)
		First = 1;
	WorldData = `XWORLD;
	Tiles.Length = 0;
	for (i = First; i < EffectState.ApplyEffectParameters.AbilityInputContext.TargetLocations.Length; i++)
	{
		// Stage two fires at the centre of the tile the location falls in.
		TargetLocation = EffectState.ApplyEffectParameters.AbilityInputContext.TargetLocations[i];
		Tile = WorldData.GetTileCoordinatesFromPosition(TargetLocation);
		TargetLocation = WorldData.GetPositionFromTileCoordinates(Tile);
		Part.Length = 0;
		BlastTemplate.AbilityMultiTargetStyle.GetValidTilesForLocation(BlastAbility, TargetLocation, Part);
		for (j = 0; j < Part.Length; j++)
		{
			Tile = Part[j];
			if (!class'X2AccessExplosives'.static.TileInList(Tiles, Tile))
				Tiles.AddItem(Tile);
		}
	}
	return Tiles.Length > 0;
}

static function string PendingAreaLabel(XComGameState_Effect EffectState)
{
	local XComGameState_Ability AbilityState;
	local X2AbilityTemplate AbilityTemplate;

	AbilityState = XComGameState_Ability(`XCOMHISTORY.GetGameStateForObjectID(
		EffectState.ApplyEffectParameters.AbilityStateObjectRef.ObjectID));
	if (AbilityState != none)
		AbilityTemplate = AbilityState.GetMyTemplate();
	if (AbilityTemplate == none)
		AbilityTemplate = class'XComGameState_Ability'.static.GetMyTemplateManager().FindAbilityTemplate(
			EffectState.ApplyEffectParameters.AbilityInputContext.AbilityTemplateName);
	if (AbilityTemplate == none)
		return "";
	return class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.AttackArea,
		AbilityTemplate.LocFriendlyName);
}

static function string DescribePendingArea(TTile Tile)
{
	local XComGameState_Effect EffectState;
	local array<TTile> Tiles;
	local int i;

	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Effect', EffectState)
	{
		Tiles.Length = 0;
		if (GetPendingArea(EffectState, Tiles))
		{
			for (i = 0; i < Tiles.Length; i++)
				if (Tiles[i].X == Tile.X && Tiles[i].Y == Tile.Y && Tiles[i].Z == Tile.Z)
					return PendingAreaLabel(EffectState);
		}
	}
	return "";
}

static function string DescribeCivilian(XComGameState_Unit UnitState)
{
	if (CivilianHasRescueRing(UnitState))
		return class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.RescueCivilian,
			UnitState.GetName(eNameType_Full));
	return class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.Civilian,
		UnitState.GetName(eNameType_Full));
}

static function bool CivilianHasRescueRing(XComGameState_Unit UnitState)
{
	local XComTacticalMissionManager MissionMgr;

	if (UnitState.GetTeam() != eTeam_Neutral)
		return false;
	if (UnitState.RescueRingRadius > 0)
		return true;

	// Terror draws the same CivilianRescueRing mesh through X2UnitRadiusManager instead of
	// writing RescueRingRadius. The manager is spawned only for this mission type and draws
	// a circle around each living, visible neutral civilian.
	MissionMgr = `TACTICALMISSIONMGR;
	return MissionMgr != none && MissionMgr.ActiveMission.sType == "Terror";
}

// Is this tile inside the XCom evac zone, and would standing here count? "" when there is no
// zone or the tile is outside it.
//
// The zone is a painted 3-by-3 footprint on the ground a sighted player cannot miss, and the
// tile cursor is the surface a blind player sweeps the ground with — so the zone belongs in the
// per-tile line, not only in the object scanner's ring. The scanner answers "where is it"; this
// answers "am I in it", which is the question you ask on the last turn while walking the squad in.
//
// ⛔ ONE BOX, asked of the game: GetEvacMinMax is the same extent XComGameState_EvacZone's own
// IsUnitInEvacZone tests, so this line and the scanner's "N of M inside" count can never drift
// into disagreeing about where the zone is (the two-surfaces-must-agree rule). Note the box is
// NOT the 2D one: GetEvacMinMax widens Z by one level in each direction, which is why a soldier
// on the step below the painted square still evacs.
//
// ValidateEvacTile is the second half of the game's own test — floor and vertical clearance —
// and it is a QUALIFIER here rather than a gate. The paint covers invalid tiles too, so a tile
// inside the footprint that said nothing would read as "the zone ends here", which is the
// truncation failure mode: indistinguishable from the truth and therefore never reported. The
// bMissionPlaced flag rides along because that is what IsUnitInEvacZone passes for
// IgnoreVerticalClearance — a mission-placed zone is exempt from the clearance rule.
static function string DescribeEvacZone(TTile Tile)
{
	local XComGameState_EvacZone Evac;
	local TTile MinT, MaxT;
	local int IsOnFloor;

	// Only the XCOM zone is ours; an enemy zone (NS-138) is named for what it is, never as ours.
	Evac = class'XComGameState_EvacZone'.static.GetEvacZone(eTeam_XCom);
	if (Evac == none)
		return class'X2AccessEnemyEvac'.static.ZoneWords(Tile);

	class'XComGameState_EvacZone'.static.GetEvacMinMax(Evac.CenterLocation, MinT, MaxT);

	if (Tile.X < MinT.X || Tile.X > MaxT.X)
		return class'X2AccessEnemyEvac'.static.ZoneWords(Tile);
	if (Tile.Y < MinT.Y || Tile.Y > MaxT.Y)
		return class'X2AccessEnemyEvac'.static.ZoneWords(Tile);
	if (Tile.Z < MinT.Z || Tile.Z > MaxT.Z)
		return class'X2AccessEnemyEvac'.static.ZoneWords(Tile);

	if (!class'X2TargetingMethod_EvacZone'.static.ValidateEvacTile(Tile, IsOnFloor,
		Evac.bMissionPlaced))
		return class'X2AccessVocab'.default.EvacZoneNoClearance;

	return class'X2AccessVocab'.default.EvacZone;
}

// The tile a soldier walks to in order to BE in the evac zone, asked of the same box and the same
// tile test as IsUnitInEvacZone, so a tile this returns is one the Evac ability accepts. Nearest to
// From (Chebyshev plus height, the scanner's distance), a tile the soldier can reach this turn ahead
// of a nearer one it cannot when Unit is given, free and standable by the game's own pair of tests.
// The soldier's own tile when it already counts as inside. bFound is 0, and From comes back, when no
// tile of the zone qualifies (every one taken, roofed or without footing).
//
// ⛔ Never a "nearest standable tile" near the zone: live 2026-11-08 the scanner's go-there sent two
// soldiers one column OUTSIDE the zone, because its tile was already taken and the generic search
// slid sideways, and "Not inside EVAC zone" was the first anyone heard of it. The footprint also
// counts tiles under a roof (the placement needs only half of them open), and those fail the test.
static function TTile EvacStandTile(XComGameState_Unit UnitState, XGUnit Unit, TTile From,
	out int bFound)
{
	local XComGameState_EvacZone Evac;
	local XComWorldData WorldData;
	local TTile MinT, MaxT, T, Best;
	local int X, Y, Z, DX, DY, DZ, D, BestD, IsOnFloor;

	Best = From;
	bFound = 0;
	Evac = class'XComGameState_EvacZone'.static.GetEvacZone(eTeam_XCom);
	WorldData = `XWORLD;
	if (Evac == none || WorldData == none)
		return Best;
	if (UnitState != none && Evac.IsUnitInEvacZone(UnitState))
	{
		bFound = 1;
		return UnitState.TileLocation;
	}

	class'XComGameState_EvacZone'.static.GetEvacMinMax(Evac.CenterLocation, MinT, MaxT);
	BestD = MaxInt;
	for (X = MinT.X; X <= MaxT.X; X++)
	{
		for (Y = MinT.Y; Y <= MaxT.Y; Y++)
		{
			for (Z = MinT.Z; Z <= MaxT.Z; Z++)
			{
				if (X < 0 || Y < 0 || X >= WorldData.NumX || Y >= WorldData.NumY)
					continue;
				T.X = X;
				T.Y = Y;
				T.Z = Z;
				DX = (X > From.X) ? X - From.X : From.X - X;
				DY = (Y > From.Y) ? Y - From.Y : From.Y - Y;
				DZ = (Z > From.Z) ? Z - From.Z : From.Z - Z;
				D = Max(DX, DY) + DZ;
				if (Unit != none && Unit.m_kReachableTilesCache != none
					&& Unit.m_kReachableTilesCache.GetPathCostToTile(T) < 0)
					D += 1000;
				if (D >= BestD)
					continue;
				if (!WorldData.IsFloorTileAndValidDestination(T, UnitState)
					|| !WorldData.CanUnitsEnterTile(T))
					continue;
				if (!class'X2TargetingMethod_EvacZone'.static.ValidateEvacTile(T, IsOnFloor,
					Evac.bMissionPlaced))
					continue;
				Best = T;
				BestD = D;
				bFound = 1;
			}
		}
	}
	return Best;
}

// ---------------------------------------------------------------------------
// The two conditions the unit effect summary CANNOT report
// ---------------------------------------------------------------------------
//
// ⛔ **`GetUISummary_UnitEffectsByCategory` does not carry stun or panic, and never has.** Neither
// `X2StatusEffects.CreateStunnedStatusEffect` nor any of the four `X2Effect_Panicked` constructors
// (Panicked, Berserk, Obsessed, Shattered) calls `SetDisplayInfo`, so both effects keep
// `bDisplayInUI` false and an EMPTY `FriendlyName` and can never land in either buff category. The
// game does not read them from there either: the unit flag draws its stun icon straight off
// `StunnedActionPoints` (`XComGameState_Unit.GetUISummary_UnitStatusIcons`). Everything else a
// flag shows IS in that summary, which is why this pair — and only this pair — is carried by hand.
//
// It lives HERE rather than in either caller because the two surfaces that answer "what is wrong
// with this unit" already disagreed once: the `,` squad ring said "Оглушение: 2" while the `;`
// soldier sheet, sourcing purely from the summary, said nothing about the same stunned soldier.
// Same family as the cover disagreement that made this class a shared oracle in the first place.
static function string UnlistedPenaltyWords(XComGameState_Unit UnitState)
{
	local string Result;

	if (UnitState == none)
		return "";

	AppendComma(Result, StunWords(UnitState));
	if (UnitState.IsPanicked())
		AppendComma(Result, class'UIEventNoticesTactical'.default.PanickedTitle);

	return Result;
}

// ---------------------------------------------------------------------------
// Sustained holds: who holds whom (NS-139)
// ---------------------------------------------------------------------------
//
// Two effect families draw BOTH ends of a link, because X2StatusEffects.CreateMindControlStatusEffect
// and the Grenadier's Suppression call SetSourceDisplayInfo as well as SetDisplayInfo. The SOURCE half
// lands in the holder's own Bonus list (XComGameState_Unit.GetUISummary_UnitEffectsByCategory walks
// AppliedEffects for bSourceDisplayInUI), so the holder's unit flag draws a buff icon, the enemy strip
// marks it as carrying a bonus, and the buffs tooltip names it ("Mind Controller"). The TARGET half is
// the ordinary penalty ("Mind Controlled"). What the game does NOT draw anywhere is WHICH unit sits on
// the other end: no tether, and neither effect description names the partner. So the holder's line
// says the drawn word and, because the player has no other way to pick the right target, the partner's
// name (the user asked for it, NS-139). The held unit's line says only the drawn penalty word.
// Viper Bind, Zombie sire links and the rest draw no source half, so they are not covered.

// "Mind Controller: James Thompson" for each source-displayed Bonus effect this unit applied that is
// still relevant, in the game's own source word. Empty for a unit that holds nothing.
static function string SourceLinkWords(XComGameState_Unit UnitState)
{
	local XComGameStateHistory History;
	local StateObjectReference EffectRef;
	local XComGameState_Effect EffectState;
	local X2Effect_Persistent Persist;
	local XComGameState_Unit HeldUnit;
	local string Result;

	if (UnitState == none)
		return "";

	History = `XCOMHISTORY;
	foreach UnitState.AppliedEffects(EffectRef)
	{
		EffectState = XComGameState_Effect(History.GetGameStateForObjectID(EffectRef.ObjectID));
		if (EffectState == none)
			continue;
		Persist = EffectState.GetX2Effect();
		if (Persist == none || !Persist.bSourceDisplayInUI || Persist.SourceFriendlyName == ""
			|| Persist.SourceBuffCategory != ePerkBuff_Bonus
			|| !Persist.IsEffectCurrentlyRelevant(EffectState, UnitState))
			continue;
		HeldUnit = XComGameState_Unit(History.GetGameStateForObjectID(
			EffectState.ApplyEffectParameters.TargetStateObjectRef.ObjectID));
		if (HeldUnit == none || HeldUnit.ObjectID == UnitState.ObjectID)
			continue;
		AppendComma(Result, class'X2AccessVocab'.static.FillS2(
			class'X2AccessVocab'.default.SustainLink, Persist.SourceFriendlyName,
			HeldUnit.GetName(eNameType_Full)));
	}
	return Result;
}

// "Mind Controlled" for each penalty on this unit that has a drawn source half, or is a mind control
// (the hacked-robot variant sets no source half but is the same hold). The game's own penalty word.
// These words are also in X2AccessObjectScanner.StatusWords, so a line that already says the status
// list must not call this; the enemy target line and the enemy ring entry say no status list.
static function string HeldLinkWords(XComGameState_Unit UnitState)
{
	local XComGameStateHistory History;
	local StateObjectReference EffectRef;
	local XComGameState_Effect EffectState;
	local X2Effect_Persistent Persist;
	local string Result;

	if (UnitState == none)
		return "";

	History = `XCOMHISTORY;
	foreach UnitState.AffectedByEffects(EffectRef)
	{
		EffectState = XComGameState_Effect(History.GetGameStateForObjectID(EffectRef.ObjectID));
		if (EffectState == none)
			continue;
		Persist = EffectState.GetX2Effect();
		if (Persist == none || !Persist.bDisplayInUI || Persist.FriendlyName == ""
			|| Persist.BuffCategory != ePerkBuff_Penalty
			|| !Persist.IsEffectCurrentlyRelevant(EffectState, UnitState))
			continue;
		if (!Persist.bSourceDisplayInUI && X2Effect_MindControl(Persist) == none)
			continue;
		if (InStr(Caps(Result), Caps(Persist.FriendlyName)) != INDEX_NONE)
			continue;
		AppendComma(Result, Persist.FriendlyName);
	}
	return Result;
}

// "Bleeding Out: 2" — the game's own status word and the turns the unit has left, which the unit flag
// draws as its critical-wound counter (UIUnitFlag.RealizeCriticallyWounded: m_nCriticallyWoundedTurns,
// set from GetBleedingOutTurnsRemaining, the bleed-out effect's iTurnsRemaining). Same shape as the
// stun count above. Empty for a unit that is not bleeding out; the bare word when the effect cannot
// be found, so the status is never lost to a missing count.
static function string BleedOutWords(XComGameState_Unit UnitState)
{
	local string Label;
	local int Turns;

	if (UnitState == none || !UnitState.IsBleedingOut())
		return "";

	Label = class'X2StatusEffects'.default.BleedingOutFriendlyName;
	Turns = UnitState.GetBleedingOutTurnsRemaining();
	if (Turns <= 0)
		return Label;

	return class'X2AccessVocab'.static.FillS2(class'X2AccessVocab'.default.BleedOutTurns, Label, string(Turns));
}

// "Stunned: 2" — the word AND how many actions the stun still owes, which is the half that decides
// whether this unit is worth walking to or shooting at.
//
// Copied clause for clause from `X2StatusEffects.GetStunnedFlyoverText`, robotic branch included:
// `<Ability:STUNNEDACTIONPOINTS>` expands against the unit (`X2AbilityTag.uc:347`, which sums
// `StunnedActionPoints` and `StunnedThisTurn`), and a SPARK or a hacked MEC reads "Shutdown"
// instead — the same word its own flyover used. Gated on `StunnedActionPoints > 0`, which is the
// flag's gate, so the tag's own zero-case fallback (a `GetPreviousGameStateForObject` deref) is
// never reached.
static function string StunWords(XComGameState_Unit UnitState)
{
	local X2AbilityTag AbilityTag;
	local string Result;

	if (UnitState == none || UnitState.StunnedActionPoints <= 0)
		return "";

	AbilityTag = X2AbilityTag(`XEXPANDCONTEXT.FindTag("Ability"));
	AbilityTag.ParseObj = UnitState;
	Result = `XEXPAND.ExpandString(UnitState.IsRobotic()
		? class'X2StatusEffects'.default.RoboticStunnedPerActionFriendlyName
		: class'X2StatusEffects'.default.StunnedPerActionFriendlyName);
	AbilityTag.ParseObj = none;

	return Result;
}

// ---------------------------------------------------------------------------
// Concealment detection — the red tile overlay, recomputed (docs/concealment-recon.md)
// ---------------------------------------------------------------------------

// Would moving ConcealedUnit onto Tile break its concealment? The spoken form of the game's red
// detection overlay, recomputed from the same rules OnUnitEnteredTile enforces
// (XComGameState_Unit.uc:8960-9058) because the native tile cache and the pathing pawn's marker
// arrays are both unreachable from script. OutKind: bit 1 = an enemy unit detects, bit 2 = an
// unhacked tower's radius. Kept as ONE oracle so the tile readout and the move preview can never
// disagree about which tiles are red.
//
// Sighted parity, not mechanics, picks the detector set: only enemies the SQUAD can see
// contribute (the same CanXComSquadSeeTarget gate as the object scanner's enemy ring) — walking
// into an unseen pod's range reveals you with no warning for a sighted player too. Which units
// count as detectors at all is the game's own UnitBreaksConcealment; the distance is the game's
// own GetConcealmentDetectionDistance (called on the CONCEALED unit, detector as argument — the
// orientation :9017 uses). The LOS trace runs LAST: it is the expensive term, and the cheap
// distance gate rejects most of the map first.
static function bool TileBreaksConcealment(XComGameState_Unit ConcealedUnit, TTile Tile,
	out int OutKind)
{
	local XComGameStateHistory History;
	local XComWorldData WorldData;
	local XComGameState_Unit Detector;
	local XComGameState_InteractiveObject Obj;
	local GameRulesCache_VisibilityInfo VisInfo;
	local FOWTileStatus FOW;
	local byte GameplayFlags;
	local vector TilePos, DetectorPos;
	local name RetainName;
	local bool bRetainVsInteractives;

	OutKind = 0;
	if (ConcealedUnit == none || !ConcealedUnit.IsConcealed())
		return false;

	History = `XCOMHISTORY;
	WorldData = `XWORLD;
	TilePos = WorldData.GetPositionFromTileCoordinates(Tile);

	foreach History.IterateByClassType(class'XComGameState_Unit', Detector)
	{
		if (Detector.ObjectID == ConcealedUnit.ObjectID)
			continue;
		if (!Detector.IsAlive() || Detector.bRemovedFromPlay)
			continue;
		if (!ConcealedUnit.UnitBreaksConcealment(Detector))
			continue;
		if (!class'X2TacticalVisibilityHelpers'.static.CanXComSquadSeeTarget(Detector.ObjectID))
			continue;

		if (!Detector.DoesUnitBreaksConcealmentIgnoringDistance())
		{
			DetectorPos = WorldData.GetPositionFromTileCoordinates(Detector.TileLocation);
			if (VSizeSq(TilePos - DetectorPos)
				> Square(ConcealedUnit.GetConcealmentDetectionDistance(Detector)))
				continue;
		}
		if (!WorldData.CanSeeTileToTile(Detector.TileLocation, Tile, VisInfo))
			continue;

		OutKind = OutKind | 1;
		break;
	}

	// Towers: pure radius, no LOS (XComGameState_Unit.uc:8983), void for a unit carrying an
	// AbilityRetainsConcealmentVsInteractives ability (:8963). FOW-latched like the scanner's
	// tower category: an unseen tower detects mechanically, but its ring is invisible to a
	// sighted player too, so speaking it would leak the map.
	foreach class'X2AbilityTemplateManager'.default.AbilityRetainsConcealmentVsInteractives(RetainName)
	{
		if (ConcealedUnit.HasSoldierAbility(RetainName))
		{
			bRetainVsInteractives = true;
			break;
		}
	}
	if (!bRetainVsInteractives)
	{
		foreach History.IterateByClassType(class'XComGameState_InteractiveObject', Obj)
		{
			if (Obj.bRemovedFromPlay || Obj.bHasBeenHacked || Obj.DetectionRange <= 0)
				continue;
			WorldData.GetTileFOWValue(Obj.TileLocation, FOW, GameplayFlags);
			if (FOW == eFOWTileStatus_NeverSeen)
				continue;
			DetectorPos = WorldData.GetPositionFromTileCoordinates(Obj.TileLocation);
			if (VSizeSq(TilePos - DetectorPos) <= Square(Obj.DetectionRange))
			{
				OutKind = OutKind | 2;
				break;
			}
		}
	}

	return OutKind != 0;
}

// The word form of TileBreaksConcealment — "" when nothing detects (or the unit is not
// concealed, matching the game hiding the overlay the moment concealment is gone). An enemy
// outranks a tower in the wording because the tower is the escapable half (hack it).
static function string DescribeDetection(XComGameState_Unit ConcealedUnit, TTile Tile)
{
	local int Kind;

	if (!TileBreaksConcealment(ConcealedUnit, Tile, Kind))
		return "";
	if ((Kind & 1) != 0)
		return class'X2AccessVocab'.default.DetectionZone;
	return class'X2AccessVocab'.default.TowerDetection;
}

// Return description of units on a tile (e.g. "Enemy: Sectoid" or "Ally: Sgt. Kelly").
static function string DescribeUnitsOnTile(TTile Tile)
{
	local XComWorldData WorldData;
	local array<StateObjectReference> UnitRefs;
	local XComGameState_Unit UnitState;
	local XComGameStateHistory History;
	local string Result;
	local int i;

	WorldData = `XWORLD;
	History = `XCOMHISTORY;
	UnitRefs = WorldData.GetUnitsOnTile(Tile);

	for (i = 0; i < UnitRefs.Length; i++)
	{
		UnitState = XComGameState_Unit(History.GetGameStateForObjectID(UnitRefs[i].ObjectID));
		if (UnitState == none)
			continue;
		if (!UnitState.IsAlive())
			continue;
		// Not drawn, not named: a non-friendly unit the squad cannot see (out of sight but standing
		// on a tile whose fog says seen) stays unspoken (NS-133 fog leak).
		if (!UnitState.IsFriendlyToLocalPlayer()
			&& !class'X2TacticalVisibilityHelpers'.static.CanXComSquadSeeTarget(UnitState.ObjectID))
			continue;

		if (UnitState.IsCivilian())
			AppendPart(Result, DescribeCivilian(UnitState));
		else
			AppendPart(Result, class'X2AccessVocab'.static.FillS(
				UnitState.IsFriendlyToLocalPlayer() ? class'X2AccessVocab'.default.Ally
					: class'X2AccessVocab'.default.Enemy,
				UnitState.GetName(eNameType_Full)));
	}

	return Result;
}

// ---------------------------------------------------------------------------
// Speech vocabulary — the game's OWN words, handed to native once per session
// ---------------------------------------------------------------------------
//
// Native writes text into the tutorial's markup ("<img src='rmb_icon'>", "%KEY:LMB%") and has to
// speak SOMETHING for it. Its built-in table is English, which is wrong the moment the game is not
// — a Russian instruction that says "Нажмите right mouse button" is our wording intruding on the
// game's. These two functions hand over the strings the game itself displays, so the spoken form
// and the printed form agree.
//
// Both are called on the CDO and answer in NativeResult, like the rest of the native-callable
// surface. NativeResult lives here rather than in a caller-specific class because both answers are
// plain localized lookups with no state behind them.


// key=value pairs, VOCAB_SEP-joined. Keys are the markup token native actually sees: an <img>
// tag's src for a glyph, or "KEY:NAME" for a %KEY:NAME% token. Keyed rather than positional so a
// missing entry degrades to native's built-in word instead of shifting the whole table.
//
// ⚠️ %KEY:LMB% is the one that MUST be here. X2MissionNarrativeTemplate.KeyBindingMarkups resolves
// only RMB, ENTER, TAB, Q, E and P; %KEY:LMB% is substituted solely by
// UIUtilities_Input.InsertPCIcons, which the blade path never calls — so it reaches speech RAW
// ("Нажмите [ENTER] или %KEY:LMB% на кнопке действия", observed live 2026-08-20).
function GetInputVocabulary()
{
	local string Result;

	Result = Pair("lmb_icon", eLKN_LeftMouseButton);
	Result $= VOCAB_SEP $ Pair("rmb_icon", eLKN_RightMouseButton);
	Result $= VOCAB_SEP $ Pair("PC_mouseWheelClick", eLKN_MiddleMouseButton);
	Result $= VOCAB_SEP $ Pair("PC_mouseLeft4", eLKN_ThumbMouseButton);
	Result $= VOCAB_SEP $ Pair("PC_mouseLeft5", eLKN_ThumbMouseButton2);
	Result $= VOCAB_SEP $ Pair("PC_arrowLEFT", eLKN_Left);
	Result $= VOCAB_SEP $ Pair("PC_arrowRIGHT", eLKN_Right);
	Result $= VOCAB_SEP $ Pair("PC_arrowUP", eLKN_Up);
	Result $= VOCAB_SEP $ Pair("PC_arrowDOWN", eLKN_Down);

	Result $= VOCAB_SEP $ Pair("KEY:LMB", eLKN_LeftMouseButton);
	Result $= VOCAB_SEP $ Pair("KEY:RMB", eLKN_RightMouseButton);
	Result $= VOCAB_SEP $ Pair("KEY:ENTER", eLKN_Enter);
	Result $= VOCAB_SEP $ Pair("KEY:TAB", eLKN_Tab);

	// PC_mouseWheelScroll has no single enum entry (the game names the two directions separately),
	// so it is deliberately absent and native keeps its own word for it.

	NativeResult = Result;
}

// KeyName is an index into XComKeybindingData's LocalizedKeyNames enum. Typed as int rather
// than the enum itself so this class needs no dependson on a UI class it otherwise ignores;
// the eLKN_* literals are visible package-wide, exactly as UIUtilities_Input uses them.
private function string Pair(string Token, int KeyName)
{
	return Token $ "=" $ class'XComKeybindingData'.default.m_arrLocalizedKeyNames[KeyName];
}

// The result words the game floats over a unit when an attack resolves, VOCAB_SEP-joined.
//
// Native suppresses a world flyover matching one of these while the replay narrator is running,
// because that narrator already says the result WITH attribution ("Osei: Fire at ADVENT Trooper,
// Missed.") where the flyover is a bare word floating over someone. Note a miss arrives as an
// ordinary world message, not a damage one: UIWorldMessageMgr.QueueWorldMessage only stamps
// eHUDMessage_Damage when m_iDamagePrimary > 0, and a miss carries zero.
function GetResultFlyovers()
{
	local string Result;
	local int i;

	Result = class'XLocalizedData'.default.MissedMessage;

	for (i = 0; i < ArrayCount(class'X2TacticalGameRulesetDataStructures'.default.m_aAbilityHitResultStrings); i++)
	{
		if (class'X2TacticalGameRulesetDataStructures'.default.m_aAbilityHitResultStrings[i] != "")
			Result $= VOCAB_SEP $ class'X2TacticalGameRulesetDataStructures'.default.m_aAbilityHitResultStrings[i];
	}

	NativeResult = Result;
}
