// The enemy extraction point (NS-138): where the ADVENT transport lands to pick an enemy unit up, as on
// Neutralize Field Commander.
//
// SrcOrig facts this rests on:
//   - An evac zone is an XComGameState_EvacZone with a Team. SeqAct_SpawnEvacZone has an Alien input
//     link that places the zone for eTeam_Alien (PlaceEvacZone with that team), and the Evac ability's
//     X2Condition_UnitInEvacZone asks GetEvacZone for the UNIT'S OWN team, so an ADVENT unit standing in
//     an alien zone can evacuate. The mission's Kismet package carries the evac location lookup next to
//     the ATT fly-in and the mission timer (the timer text is the HUD counter the brief already reads).
//   - The visualizer is the same X2Actor_EvacZone for every team: it builds the evac zone blueprint
//     (the flare and the ground footprint) at the zone's centre tile, the zone being a 3 by 3 footprint.
//     SeqAct_SpawnEvacZone.BuildVisualization syncs it with no look-at camera, so the game gives no
//     other announcement of where it is.
//   - Every other class names the XCOM zone by asking GetEvacZone for eTeam_XCom, so an enemy zone is
//     never mistaken for ours by the scanner, the tile cursor or the Evac button. This class is the
//     only reader of the other teams' zones.
//   - The zone state stays in the history for the whole mission; the visualizer actor is destroyed when
//     the zone is invalidated (X2Actor_EvacZone.OnTileDataChanged), which is what ends it here.
//
// Everything here only reads game state and returns words; the mission poll speaks the appearance
// line on the game thread, and the brief and the scanner call the word builders.
class X2AccessEnemyEvac extends Object config(Game);

// "|id@x,y,z|" per enemy zone whose appearance line has been spoken (a re-placed zone has a new tile,
// so it is spoken again). Cleared when the mission session ends (Reset).
var config string Spoken;

// The first zone that belongs to a team other than XCOM and is still drawn, as the frame the player has
// been shown (AtIndex, or -1 for the present), or none.
static function XComGameState_EvacZone FindZone(int AtIndex)
{
	local XComGameStateHistory History;
	local XComGameState_EvacZone Zone, Shown;
	local Actor Vis;

	History = `XCOMHISTORY;
	foreach History.IterateByClassType(class'XComGameState_EvacZone', Zone)
	{
		if (Zone.Team == eTeam_XCom)
			continue;

		Shown = Zone;
		if (AtIndex >= 0)
			Shown = XComGameState_EvacZone(History.GetGameStateForObjectID(Zone.ObjectID, , AtIndex));
		if (Shown == none || Shown.Team == eTeam_XCom)
			continue;

		Vis = History.GetVisualizer(Shown.ObjectID);
		if (Vis != none && Vis.bDeleteMe)
			continue;
		return Shown;
	}
	return none;
}

// The soldier the bearing is measured from: the selected one, else the first live soldier.
static function XComGameState_Unit ViewerUnit()
{
	local XComGameState_Unit UnitState;

	UnitState = class'X2AccessTileReader'.static.ActiveUnitState();
	if (UnitState != none)
		return UnitState;

	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Unit', UnitState)
	{
		if (UnitState.GetTeam() == eTeam_XCom && UnitState.IsSoldier() && UnitState.IsAlive()
			&& !UnitState.bRemovedFromPlay)
			return UnitState;
	}
	return none;
}

// The nearest tile of the zone's footprint to Start, the origin clamped into the bounds: the distance is
// the walk that matters and the bearing points at the edge you would enter by (the same rule as our own
// zone in the scanner).
static function TTile NearestTile(XComGameState_EvacZone Zone, TTile Start)
{
	local TTile MinT, MaxT, Edge;

	class'XComGameState_EvacZone'.static.GetEvacMinMax2D(Zone.CenterLocation, MinT, MaxT);
	Edge = Zone.CenterLocation;
	Edge.X = Clamp(Start.X, MinT.X, MaxT.X);
	Edge.Y = Clamp(Start.Y, MinT.Y, MaxT.Y);
	return Edge;
}

// "Enemy extraction point, 12 tiles north-west", without a final period.
static function string PointLine(XComGameState_EvacZone Zone)
{
	local XComGameState_Unit Viewer;
	local string Line;

	Line = class'X2AccessVocab'.default.EnemyExtraction;
	Viewer = ViewerUnit();
	if (Viewer != none)
		class'X2AccessHelper'.static.AppendComma(Line, class'X2AccessTileReader'.static.OffsetWords(
			Viewer.TileLocation, NearestTile(Zone, Viewer.TileLocation)));
	return Line;
}

// The turn-start brief's sentence, or "" while no enemy zone is drawn.
static function string BriefLine()
{
	local XComGameState_EvacZone Zone;

	Zone = FindZone(-1);
	if (Zone == none)
		return "";
	return PointLine(Zone);
}

// The tile cursor's word for a tile inside an enemy zone's footprint (the same box the game tests for
// an evac), or "".
static function string ZoneWords(TTile Tile)
{
	local XComGameState_EvacZone Zone;
	local TTile MinT, MaxT;

	Zone = FindZone(-1);
	if (Zone == none)
		return "";

	class'XComGameState_EvacZone'.static.GetEvacMinMax(Zone.CenterLocation, MinT, MaxT);
	if (Tile.X < MinT.X || Tile.X > MaxT.X || Tile.Y < MinT.Y || Tile.Y > MaxT.Y
		|| Tile.Z < MinT.Z || Tile.Z > MaxT.Z)
		return "";
	return class'X2AccessVocab'.default.EnemyExtraction;
}

// The mission poll's call: speak the zone's appearance once per placement.
static function Poll(int ShownAt)
{
	local XComGameState_EvacZone Zone;
	local string Key, Line;

	Zone = FindZone(ShownAt);
	if (Zone == none)
		return;

	Key = "|" $ string(Zone.ObjectID) $ "@" $ string(Zone.CenterLocation.X) $ "," $ string(Zone.CenterLocation.Y)
		$ "," $ string(Zone.CenterLocation.Z) $ "|";
	if (InStr(default.Spoken, Key) != INDEX_NONE)
		return;
	default.Spoken $= Key;

	Line = PointLine(Zone);
	if (Line != "")
		class'X2AccessNarrator'.static.Combat(Line $ ".");
}

static function Reset()
{
	default.Spoken = "";
}
