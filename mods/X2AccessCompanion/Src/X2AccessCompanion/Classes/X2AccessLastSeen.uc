// X2AccessLastSeen (NS-133)
// The last tile each enemy was seen on, kept so the scanner's Enemies ring can list an enemy that
// left sight as "<name>, last seen" and the go-there verb can walk toward the spot.
//
// PARITY EXCEPTION, approved by the user 2026-11-07. The game draws nothing for an enemy that left
// sight (UIUnitFlag hides the flag with the pawn; no last-known field exists anywhere), so this is a
// memory aid, not a screen fact. It is bounded to what the player was shown: the snapshot is the tile
// and the name of an enemy the squad could see, and NOTHING is read from the unit after sight is lost
// except the liveness tests that end an entry (dead, removed from play, changed team).
//
// WHEN A SNAPSHOT IS TAKEN. Only while the visualizer is idle, so the state the poll reads is the
// state the player has been shown. During an enemy's move the latest history frame already holds
// the destination, which may be unseen ground (the ObjectVisibilityChanged trap in the research), so
// a busy poll keeps what the last idle one stored. The cost is a snapshot that can be one move old,
// never one that leaks.
//
// HOW IT RUNS. X2AccessMissionPoll.Poll calls Poll about ten times a second; it does work only when
// the history has moved since the last idle poll. The scanner calls it too before it lists, so the
// ring never reads an older memo than a poll could have given. Replays and the tutorial take no
// snapshots (a replay's history holds the future).
//
// EXPIRY. An entry ends when the enemy is seen again (the snapshot is replaced), is dead, is removed
// from play, is no longer on a hostile team, and when the mission session ends (Reset). The tile
// check is two-step, because an enemy that walks out of sight leaves its tile IN sight: the entry
// records (a flag after z) that the tile has been observed out of the squad's sight at an idle poll
// after the enemy left, and only when the tile is in sight AGAIN with the enemy not in the ring is
// the entry dropped. Tile seen empty from the start of the departure never drops it.
//
// WHICH TILE. The idle snapshot, not a mid-move one: during a visualization the history holds the
// destination, and the visualizer's own tile is a live read of a unit whose sight is judged by the
// same future state, so no mid-move read is known not to leak. The stored tile can be one move old.
//
// Never in IsRingEnemy, IsVisibleHostile or an "enemies in view" count: those stay live-only.
//
// GC rule: value-typed state only. One config string, the same route X2AccessMissionPoll uses; no ini
// section is shipped and SaveConfig is never called.
class X2AccessLastSeen extends Object config(Game);

// "id~=~x~=~y~=~z~=~out~=~name" per enemy ever snapshotted this mission, entries joined by ENTRY_SEP.
// Live enemies are kept here too (their snapshot is what a later departure freezes); the scanner
// lists only those the squad does not see now.
var config string Memo;

// The history index of the last idle poll that did the work.
var config int LastIndex;

const ENTRY_SEP = "~|~";
const FIELD_SEP = "~=~";

// Forget everything: the mission session ended.
static function Reset()
{
	default.Memo = "";
	default.LastIndex = -1;
}

// Refresh the memo. Cheap when nothing changed.
static function Poll()
{
	local XComGameStateHistory History;
	local XComGameState_Unit UnitState;
	local XComWorldData WorldData;
	local XComTacticalGRI GRI;
	local FOWTileStatus FOW;
	local byte GameplayFlags;
	local array<string> Old, Fields;
	local TTile Tile;
	local string NewMemo, Live, Rec;
	local int i, HistIndex, ID;
	local bool bOut;

	GRI = XComTacticalGRI(class'WorldInfo'.static.GetWorldInfo().GRI);
	if (GRI == none || class'X2AccessMissionPoll'.static.ReplayRunning(GRI))
		return;
	if (class'XComGameStateVisualizationMgr'.static.VisualizerBusy())
		return;

	History = `XCOMHISTORY;
	HistIndex = History.GetCurrentHistoryIndex();
	if (HistIndex == default.LastIndex)
		return;
	default.LastIndex = HistIndex;

	// Everyone the squad sees now: their snapshot is current, and replaces any older one.
	Live = "|";
	foreach History.IterateByClassType(class'XComGameState_Unit', UnitState)
	{
		if (!class'X2AccessObjectScanner'.static.IsRingEnemy(UnitState))
			continue;
		Live $= string(UnitState.ObjectID) $ "|";
		Rec = string(UnitState.ObjectID) $ FIELD_SEP $ string(UnitState.TileLocation.X) $ FIELD_SEP
			$ string(UnitState.TileLocation.Y) $ FIELD_SEP $ string(UnitState.TileLocation.Z) $ FIELD_SEP
			$ "0" $ FIELD_SEP $ UnitState.GetName(eNameType_Full);
		if (NewMemo != "")
			NewMemo $= ENTRY_SEP;
		NewMemo $= Rec;
	}

	// Everyone remembered who is not in view: keep the snapshot unless the entry has expired.
	WorldData = `XWORLD;
	ParseStringIntoArray(default.Memo, Old, ENTRY_SEP, true);
	for (i = 0; i < Old.Length; i++)
	{
		ParseStringIntoArray(Old[i], Fields, FIELD_SEP, false);
		if (Fields.Length < 6)
			continue;
		ID = int(Fields[0]);
		if (InStr(Live, "|" $ string(ID) $ "|") != INDEX_NONE)
			continue;
		if (!StillHostile(ID))
			continue;
		Tile.X = int(Fields[1]);
		Tile.Y = int(Fields[2]);
		Tile.Z = int(Fields[3]);
		bOut = Fields[4] == "1";
		if (WorldData != none)
		{
			WorldData.GetTileFOWValue(Tile, FOW, GameplayFlags);
			if (FOW != eFOWTileStatus_Seen)
				bOut = true;
			else if (bOut)
				continue;   // out of sight earlier, in sight again, enemy not in the ring: nothing there
		}
		if (NewMemo != "")
			NewMemo $= ENTRY_SEP;
		NewMemo $= Fields[0] $ FIELD_SEP $ Fields[1] $ FIELD_SEP $ Fields[2] $ FIELD_SEP $ Fields[3]
			$ FIELD_SEP $ (bOut ? "1" : "0") $ FIELD_SEP $ Fields[5];
	}
	default.Memo = NewMemo;
}

// The enemies the squad does NOT see now, last snapshot each, for the scanner's list. Parallel
// arrays. Liveness is re-tested here as well, so an entry never outlives a kill between two polls.
static function GetStale(out array<int> IDs, out array<TTile> Tiles, out array<string> Labels)
{
	local XComGameState_Unit UnitState;
	local array<string> Old, Fields;
	local TTile Tile;
	local int i, ID;

	Poll();
	ParseStringIntoArray(default.Memo, Old, ENTRY_SEP, true);
	for (i = 0; i < Old.Length; i++)
	{
		ParseStringIntoArray(Old[i], Fields, FIELD_SEP, false);
		if (Fields.Length < 6)
			continue;
		ID = int(Fields[0]);
		if (!StillHostile(ID))
			continue;
		UnitState = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(ID));
		if (class'X2AccessObjectScanner'.static.IsRingEnemy(UnitState))
			continue;
		Tile.X = int(Fields[1]);
		Tile.Y = int(Fields[2]);
		Tile.Z = int(Fields[3]);
		IDs.AddItem(ID);
		Tiles.AddItem(Tile);
		Labels.AddItem(Fields[5]);
	}
}

// Dead, removed from play (evacuated, captured), gone from the history, or no longer on a hostile
// team (mind controlled): the entry has ended. Fetched by ObjectID, the present state (CLAUDE.md:
// a state reached any other way is that state's own version). Reads nothing else.
static function bool StillHostile(int ObjectID)
{
	local XComGameState_Unit UnitState;

	UnitState = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(ObjectID));
	if (UnitState == none || UnitState.IsDead() || UnitState.bRemovedFromPlay)
		return false;
	return UnitState.GetTeam() == eTeam_Alien || UnitState.GetTeam() == eTeam_TheLost;
}
