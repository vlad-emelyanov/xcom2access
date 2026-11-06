// Burning explosive objects (NS-130): a car or fuel tank the squad damaged catches fire, burns
// until a turn begins, and then blows up with its radial damage.
//
// SrcOrig facts this rests on:
//   - A destructible whose DamagedEvents carry XComDestructibleActor_Action_DamageOverTime gets an
//     X2Effect_DelayedDestruction persistent effect from that action's PreActivateResponse, with
//     iTurnsRemaining = NumTurns. The effect state targets the destructible's own object id and
//     is named by EffectRef.SourceTemplateName = 'X2Effect_DelayedDestruction'.
//   - While the effect lives the actor sits in state _Damaged, and its other DamagedEvents (the
//     effect cues) draw the flames. The turn count is held by the effect state and drawn nowhere,
//     so it is not spoken.
//   - At turn begin the effect ticks to zero, the object is destroyed (_DestructionStarted, then
//     _Destroyed) and its XComDestructibleActor_Action_RadialDamage fires. That action caches the
//     units inside the blast (CachedUnits) in PreActivate, before the explosion, and carries the
//     blast's tile radius, which GetRadialDamageTiles already turns into tiles.
//
// Parity: the flames and the explosion are drawn. The blast area is drawn only while the object is
// aimed at, so the blast-range warning is the one softer claim here: it names the tiles the game
// paints for that object when it is targeted, never a radius of ours.
//
// Everything runs from the mission poll on the game thread: Poll only reads game state and speaks.
class X2AccessExplosives extends Object config(Game);

// "|id|" per burning explosive object met (the destructible's object id), and per one whose
// burning line has been spoken. Value-typed, bounded by the handful of such props in a mission,
// cleared when the mission session ends (Reset).
var config string Registered;
var config string Voiced;
var config int PollTick;

const POLL_EVERY = 5;   // polls between scans of the effect list (the poll runs ten times a second)

// True while the object is in the burning state: damaged, and its damage events start the fuse.
static function bool IsBurning(XComDestructibleActor Prop)
{
	local int i;

	if (Prop == none || !Prop.IsInState('_Damaged'))
		return false;

	for (i = 0; i < Prop.DamagedEvents.Length; i++)
	{
		if (XComDestructibleActor_Action_DamageOverTime(Prop.DamagedEvents[i].Action) != none)
			return true;
	}
	return false;
}

// Burning and explosive: the only kind the lines speak of.
static function bool IsBurningExplosive(XComDestructibleActor Prop)
{
	return Prop != none && Prop.HasRadialDamage() && IsBurning(Prop);
}

// The label of an explosive prop: the plain one, or the burning one while it burns.
static function string ExplosiveLabel(XComDestructibleActor Prop)
{
	if (IsBurning(Prop))
		return class'X2AccessVocab'.default.ExplosiveObjectBurning;
	return class'X2AccessVocab'.default.ExplosiveObject;
}

// The destructible a fuse effect state belongs to, or none for any other effect.
static function XComDestructibleActor FuseActor(XComGameState_Effect Effect)
{
	if (Effect == none || Effect.bRemoved
		|| Effect.ApplyEffectParameters.EffectRef.SourceTemplateName != 'X2Effect_DelayedDestruction')
		return none;
	return XComDestructibleActor(`XCOMHISTORY.GetVisualizer(
		Effect.ApplyEffectParameters.TargetStateObjectRef.ObjectID));
}

static function bool SeenTile(TTile Tile)
{
	local FOWTileStatus FOW;
	local byte GameplayFlags;

	`XWORLD.GetTileFOWValue(Tile, FOW, GameplayFlags);
	return FOW == eFOWTileStatus_Seen;
}

// The mission poll's call, ten times a second. The effect list is scanned every POLL_EVERY polls;
// the registered objects are checked on every poll, which is cheap.
static function Poll()
{
	local XComGameStateHistory History;
	local XComGameState_Effect Effect;
	local XComDestructibleActor Prop;
	local XComGameState_Destructible DestState;
	local array<string> Ids;
	local string Key;
	local int i, Id;

	History = `XCOMHISTORY;

	default.PollTick = default.PollTick + 1;
	if (default.PollTick >= POLL_EVERY)
	{
		default.PollTick = 0;
		foreach History.IterateByClassType(class'XComGameState_Effect', Effect)
		{
			Prop = FuseActor(Effect);
			if (!IsBurningExplosive(Prop))
				continue;
			Key = "|" $ string(Prop.ObjectID) $ "|";
			if (InStr(default.Registered, Key) == INDEX_NONE)
			{
				if (default.Registered == "")
					default.Registered = "|";
				default.Registered $= Mid(Key, 1);
			}
			if (InStr(default.Voiced, Key) != INDEX_NONE)
				continue;
			DestState = XComGameState_Destructible(History.GetGameStateForObjectID(Prop.ObjectID));
			if (DestState == none || !SeenTile(DestState.TileLocation))
				continue;
			if (default.Voiced == "")
				default.Voiced = "|";
			default.Voiced $= Mid(Key, 1);
			SpeakBurning(DestState);
		}
	}

	if (default.Registered == "")
		return;

	ParseStringIntoArray(default.Registered, Ids, "|", true);
	for (i = 0; i < Ids.Length; i++)
	{
		Id = int(Ids[i]);
		Key = "|" $ Ids[i] $ "|";
		Prop = XComDestructibleActor(History.GetVisualizer(Id));
		if (Prop == none)
		{
			Forget(Key);
			continue;
		}
		if (IsBurning(Prop))
			continue;
		// Left the burning state: blown up when the destruction has begun, otherwise gone quiet
		// without a blast (it forgets, silently).
		// Dead too: a short TimeBeforeDeath can pass both destruction states between two polls.
		if (Prop.IsInState('_DestructionStarted') || Prop.IsInState('_Destroyed') || Prop.IsInState('Dead'))
			SpeakExploded(Prop, History);
		Forget(Key);
	}
}

static function Forget(string Key)
{
	default.Registered = Repl(default.Registered, Key, "|");
	default.Voiced = Repl(default.Voiced, Key, "|");
	if (default.Registered == "|")
		default.Registered = "";
	if (default.Voiced == "|")
		default.Voiced = "";
}

static function Reset()
{
	default.Registered = "";
	default.Voiced = "";
	default.PollTick = 0;
}

// "Explosive object burning, beside Sergeant Kelly." The place is the soldier standing beside it,
// else its offset from the selected soldier, the words every other place line uses.
static function SpeakBurning(XComGameState_Destructible DestState)
{
	local XComGameState_Unit Active;
	local string Line, Where;

	Line = class'X2AccessVocab'.default.ExplosiveBurning;
	Where = class'X2AccessTacticalEvents'.static.BesideTileWords(DestState.TileLocation, -1);
	if (Where == "")
	{
		Active = class'X2AccessTileReader'.static.ActiveUnitState();
		if (Active != none)
			Where = class'X2AccessTileReader'.static.OffsetWords(Active.TileLocation, DestState.TileLocation);
	}
	class'X2AccessHelper'.static.AppendComma(Line, Where);
	if (!class'X2AccessHelper'.static.EndsPhrase(Line))
		Line $= ".";
	class'X2AccessNarrator'.static.Combat(Line);
}

// "Explosive object exploded at Sergeant Kelly, ADVENT Trooper." The units are the ones the blast
// action cached before it fired, named by the area-attack rules (a squad unit always, any other
// only while the squad sees it); the damage lines name the numbers. A blast that deals no unit
// damage names nobody. Spoken only when the squad saw the object's tile or a named unit.
static function SpeakExploded(XComDestructibleActor Prop, XComGameStateHistory History)
{
	local XComDestructibleActor_Action_RadialDamage Radial;
	local XComGameState_Destructible DestState;
	local XComGameState_Unit Victim;
	local string Line, Names, Part;
	local int i, j, Named, Skipped;

	for (i = 0; i < Prop.DestroyedEvents.Length; i++)
	{
		Radial = XComDestructibleActor_Action_RadialDamage(Prop.DestroyedEvents[i].Action);
		if (Radial == none || Radial.UnitDamage <= 0)
			continue;
		for (j = 0; j < Radial.CachedUnits.Length; j++)
		{
			Victim = XComGameState_Unit(History.GetGameStateForObjectID(Radial.CachedUnits[j].ObjectID));
			if (Victim == none)
				continue;
			if (!Victim.IsFriendlyToLocalPlayer() && !class'X2AccessTacticalEvents'.static.IsNarratable(Victim))
				continue;
			Part = class'X2AccessTacticalEvents'.static.UnitName(Victim);
			if (Part == "")
				continue;
			Named++;
			if (Named > class'X2AccessTacticalEvents'.const.MULTI_NAMES_MAX)
			{
				Skipped++;
				continue;
			}
			class'X2AccessHelper'.static.AppendComma(Names, Part);
		}
	}
	if (Skipped > 0)
		class'X2AccessHelper'.static.AppendComma(Names,
			class'X2AccessVocab'.static.Fill1(class'X2AccessVocab'.default.AndMoreTargets, Skipped));

	DestState = XComGameState_Destructible(History.GetGameStateForObjectID(Prop.ObjectID));
	if (Names == "" && (DestState == none || !SeenTile(DestState.TileLocation)))
		return;

	Line = class'X2AccessVocab'.default.ExplosiveExploded;
	if (Names != "")
		Line @= class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.AbilityAtTarget, Names);
	if (!class'X2AccessHelper'.static.EndsPhrase(Line))
		Line $= ".";
	class'X2AccessNarrator'.static.Combat(Line);
}

// Every tile inside the blast of every burning explosive object (overlapping blasts may repeat a tile).
static function GetBlastTiles(out array<TTile> Tiles)
{
	local XComGameState_Effect Effect;
	local XComDestructibleActor Prop;

	Tiles.Length = 0;
	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Effect', Effect)
	{
		Prop = FuseActor(Effect);
		if (IsBurningExplosive(Prop))
			Prop.GetRadialDamageTiles(Tiles);
	}
}

static function bool TileInList(const out array<TTile> Tiles, TTile Tile)
{
	local int i;

	for (i = 0; i < Tiles.Length; i++)
	{
		if (Tiles[i].X == Tile.X && Tiles[i].Y == Tile.Y && Tiles[i].Z == Tile.Z)
			return true;
	}
	return false;
}

// "in blast range of a burning explosive object" for a soldier standing inside one's blast, else "".
static function string BlastWords(XComGameState_Unit Unit)
{
	local array<TTile> Tiles;

	if (Unit == none)
		return "";
	GetBlastTiles(Tiles);
	if (Tiles.Length > 0 && TileInList(Tiles, Unit.TileLocation))
		return class'X2AccessVocab'.default.InBlastRange;
	return "";
}

// The turn-start sentence: "Kelly, Smirnova in blast range of a burning explosive object", or "".
static function string BlastRangeLine()
{
	local array<TTile> Tiles;
	local XComGameState_Unit Soldier;
	local string Names;

	GetBlastTiles(Tiles);
	if (Tiles.Length == 0)
		return "";

	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Unit', Soldier)
	{
		if (!Soldier.IsFriendlyToLocalPlayer() || !Soldier.IsSoldier() || !Soldier.IsAlive()
			|| Soldier.bRemovedFromPlay)
			continue;
		if (TileInList(Tiles, Soldier.TileLocation))
			class'X2AccessHelper'.static.AppendComma(Names, class'X2AccessHelper'.static.ShortName(Soldier));
	}
	if (Names == "")
		return "";
	return class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.BlastRangeNamed, Names);
}
