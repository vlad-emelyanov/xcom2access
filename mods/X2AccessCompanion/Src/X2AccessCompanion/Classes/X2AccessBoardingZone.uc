// The places a mission takes the squad from only if they stand inside a level volume: the Avenger's
// loading ramp on Avenger Defense (NS-144, Lift Off Avenger, or be captured) and the Ascension Gate
// platform in a Chosen Stronghold (NS-150, Activate Ascension Gate, or return to the Avenger).
//
// THE RAMP. SrcOrig facts this rests on:
//   - The ramp is not a game state and not an evac zone. It is a level Volume whose Tag is
//     X2TargetingMethod_LiftOffAvenger.DropzoneTag (GameCore: "AvengerRampVolume"), found by that
//     class's own FindDropzoneVolume.
//   - LiftOffAvengerAbility_BuildGameState evacuates every live XCOM unit whose tile CENTRE
//     (GetPositionFromTileCoordinates of TileLocation) the volume EncompassesPoint, and leaves the rest
//     to be captured. The targeting method's warning ("Units in Danger!") asks the same question, with a
//     carried unit standing where its carrier stands. This class asks exactly those questions.
//   - The objective names the place ("Return all XCOM soldiers to Avenger's ramp"), and the ramp is
//     level geometry a sighted player sees, so naming its tiles and pointing at it is parity.
//
// THE ASCENSION PLATFORM. The gate ability (Interact_ActivateAscensionGate) is an ordinary interact,
// and the "only units on the platform" warning is raised for it unconditionally
// (X2TargetingMethod_TopDown sets bSeriousConsequencesForAction), so script says nothing about the
// platform itself: the map's Kismet does the teleport. The stronghold map carries one level volume
// tagged 'AscensionVolume' (measured live 2026-11-10, the only tagged volume beside the garrison
// zones), and Kismet counts units in a tagged volume with SeqAct_GetUnitCounts, whose test is this
// class's test (tile centre, a carried unit at its carrier). The platform is level geometry a sighted
// player sees and the game's own warning names it, so naming it is parity.
//
// No object reference is ever kept: the volume is looked up per call (static functions only).
class X2AccessBoardingZone extends Object;

// The zones, by index.
const ZONE_RAMP = 0;
const ZONE_ASCENSION = 1;
const ZONE_COUNT = 2;

// How far past the volume's bounding box no search goes, in tiles, should the box come back empty.
const RAMP_FALLBACK_RADIUS = 12;

// A zone's volume, or none on any map without one.
static function Volume FindZone(int Zone)
{
	local Volume CheckVolume;

	if (Zone == ZONE_RAMP)
		return class'X2TargetingMethod_LiftOffAvenger'.static.FindDropzoneVolume();
	if (Zone == ZONE_ASCENSION)
	{
		foreach class'WorldInfo'.static.GetWorldInfo().AllActors(class'Volume', CheckVolume)
		{
			if (CheckVolume.Tag == 'AscensionVolume')
				return CheckVolume;
		}
	}
	return none;
}

// The zone's name, its "N of M on it" count, its "not on it" names and its no-free-tile refusal.
static function string ZoneName(int Zone)
{
	return (Zone == ZONE_ASCENSION) ? class'X2AccessVocab'.default.AscensionPlatform
		: class'X2AccessVocab'.default.AvengerRamp;
}

static function string ZoneCountText(int Zone)
{
	return (Zone == ZONE_ASCENSION) ? class'X2AccessVocab'.default.PlatformOnCount
		: class'X2AccessVocab'.default.RampOnCount;
}

static function string ZoneNotOnText(int Zone)
{
	return (Zone == ZONE_ASCENSION) ? class'X2AccessVocab'.default.PlatformNotOn
		: class'X2AccessVocab'.default.RampNotOn;
}

static function string ZoneNoFreeTileText(int Zone)
{
	return (Zone == ZONE_ASCENSION) ? class'X2AccessVocab'.default.PlatformNoFreeTile
		: class'X2AccessVocab'.default.RampNoFreeTile;
}

// True when a unit standing on Tile would go with the zone's ability.
static function bool TileOnRamp(Volume Ramp, TTile Tile)
{
	if (Ramp == none)
		return false;
	return Ramp.EncompassesPoint(`XWORLD.GetPositionFromTileCoordinates(Tile));
}

// The same test for a unit, a carried unit counting where its carrier stands (the warning's rule).
static function bool UnitOnRamp(Volume Ramp, XComGameState_Unit UnitState)
{
	local XComGameState_Effect Carried;
	local XComGameState_Unit Carrier;
	local TTile Tile;

	if (Ramp == none || UnitState == none)
		return false;
	Tile = UnitState.TileLocation;
	Carried = UnitState.GetUnitAffectedByEffectState(
		class'X2AbilityTemplateManager'.default.BeingCarriedEffectName);
	if (Carried != none)
	{
		Carrier = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(
			Carried.ApplyEffectParameters.SourceStateObjectRef.ObjectID));
		if (Carrier != none)
			Tile = Carrier.TileLocation;
	}
	return TileOnRamp(Ramp, Tile);
}

// How many of the units the lift-off takes or leaves are on the ramp: the warning's set (live XCOM units
// still in play, turrets excluded), less the cosmetic ones (a Gremlin, a BIT), which the player never
// commands and the squad ring leaves out the same way (live 2026-11-09: "10 of 13" for a squad of nine).
// OffNames lists who is still off it, by full name, joined by the shared comma rule.
static function CountOnRamp(Volume Ramp, out int OnRamp, out int Total, out string OffNames)
{
	local XComGameState_Unit UnitState;
	local X2CharacterTemplate Template;

	OnRamp = 0;
	Total = 0;
	OffNames = "";
	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Unit', UnitState)
	{
		if (UnitState.GetTeam() != eTeam_XCom || UnitState.IsDead() || UnitState.bRemovedFromPlay
			|| UnitState.IsTurret())
			continue;
		Template = UnitState.GetMyTemplate();
		if (Template != none && Template.bIsCosmetic)
			continue;
		Total++;
		if (UnitOnRamp(Ramp, UnitState))
			OnRamp++;
		else
			class'X2AccessHelper'.static.AppendComma(OffNames, UnitState.GetName(eNameType_Full));
	}
}

// The tile line's word: the zone's name on one of its tiles, else nothing.
static function string ZoneWords(TTile Tile)
{
	local int Zone;

	for (Zone = 0; Zone < ZONE_COUNT; Zone++)
	{
		if (TileOnRamp(FindZone(Zone), Tile))
			return ZoneName(Zone);
	}
	return "";
}

// The tile box to search: the volume's bounding box in tiles, or a square round the volume's own
// location when the box comes back empty.
static function RampTileBounds(Volume Ramp, out TTile MinT, out TTile MaxT)
{
	local XComWorldData WorldData;
	local Box Bounds;
	local vector Corner;
	local TTile Center;

	WorldData = `XWORLD;
	Ramp.GetComponentsBoundingBox(Bounds);
	if (Bounds.IsValid != 0 && VSize(Bounds.Max - Bounds.Min) > 1.0)
	{
		Corner = Bounds.Min;
		MinT = WorldData.GetTileCoordinatesFromPosition(Corner);
		Corner = Bounds.Max;
		MaxT = WorldData.GetTileCoordinatesFromPosition(Corner);
	}
	else
	{
		Corner = Ramp.Location;
		Center = WorldData.GetTileCoordinatesFromPosition(Corner);
		MinT = Center;
		MaxT = Center;
		MinT.X -= RAMP_FALLBACK_RADIUS;
		MinT.Y -= RAMP_FALLBACK_RADIUS;
		MinT.Z -= RAMP_FALLBACK_RADIUS;
		MaxT.X += RAMP_FALLBACK_RADIUS;
		MaxT.Y += RAMP_FALLBACK_RADIUS;
		MaxT.Z += RAMP_FALLBACK_RADIUS;
	}
	MinT.X = Clamp(Min(MinT.X, MaxT.X), 0, WorldData.NumX - 1);
	MinT.Y = Clamp(Min(MinT.Y, MaxT.Y), 0, WorldData.NumY - 1);
	MinT.Z = Clamp(Min(MinT.Z, MaxT.Z), 0, WorldData.NumZ - 1);
	MaxT.X = Clamp(Max(MaxT.X, MinT.X), 0, WorldData.NumX - 1);
	MaxT.Y = Clamp(Max(MaxT.Y, MinT.Y), 0, WorldData.NumY - 1);
	MaxT.Z = Clamp(Max(MaxT.Z, MinT.Z), 0, WorldData.NumZ - 1);
}

// The tile a soldier walks to in order to lift off: free and standable by the game's own pair of tests
// and inside the volume, nearest to From (Chebyshev plus height), a tile the soldier can reach this turn
// ahead of a nearer one it cannot when Unit is given. The soldier's own tile when it is already on the
// ramp. bFound is 0, and From comes back, when no tile qualifies.
static function TTile StandTile(Volume Ramp, XComGameState_Unit UnitState, XGUnit Unit, TTile From,
	out int bFound)
{
	local XComWorldData WorldData;
	local TTile MinT, MaxT, T, Best;
	local int X, Y, Z, DX, DY, DZ, D, BestD;

	Best = From;
	bFound = 0;
	WorldData = `XWORLD;
	if (Ramp == none || WorldData == none)
		return Best;
	if (UnitState != none && TileOnRamp(Ramp, UnitState.TileLocation))
	{
		bFound = 1;
		return UnitState.TileLocation;
	}

	RampTileBounds(Ramp, MinT, MaxT);
	BestD = MaxInt;
	for (X = MinT.X; X <= MaxT.X; X++)
	{
		for (Y = MinT.Y; Y <= MaxT.Y; Y++)
		{
			for (Z = MinT.Z; Z <= MaxT.Z; Z++)
			{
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
				if (!TileOnRamp(Ramp, T))
					continue;
				Best = T;
				BestD = D;
				bFound = 1;
			}
		}
	}
	return Best;
}
