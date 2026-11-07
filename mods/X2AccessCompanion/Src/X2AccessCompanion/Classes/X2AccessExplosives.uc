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
// "|id|" per explosive object whose explosion has been spoken, by either route (the fuse poll or the
// blast's own damage state), so one explosion is never spoken twice. Cleared by Reset.
var config string Exploded;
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
	default.Exploded = "";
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
	local string Names;
	local int i, j, Named, Skipped;

	// The blast route may already have spoken this object (a state-level cause).
	if (!ClaimExploded(Prop.ObjectID))
		return;

	for (i = 0; i < Prop.DestroyedEvents.Length; i++)
	{
		Radial = XComDestructibleActor_Action_RadialDamage(Prop.DestroyedEvents[i].Action);
		if (Radial == none || Radial.UnitDamage <= 0)
			continue;
		for (j = 0; j < Radial.CachedUnits.Length; j++)
			AddBlastVictim(XComGameState_Unit(History.GetGameStateForObjectID(Radial.CachedUnits[j].ObjectID)),
				Names, Named, Skipped);
	}
	SpeakBlast(Prop, History, Names, Skipped);
}

// True the first time this object's explosion is claimed, false on every later pass.
static function bool ClaimExploded(int ObjectID)
{
	local string Key;

	Key = "|" $ string(ObjectID) $ "|";
	if (InStr(default.Exploded, Key) != INDEX_NONE)
		return false;
	if (default.Exploded == "")
		default.Exploded = "|";
	default.Exploded $= Mid(Key, 1);
	return true;
}

// Adds one victim's name to a blast line's list: a squad unit always, any other only while the
// squad sees it, at most MULTI_NAMES_MAX names (Count tallies every nameable victim, Skipped the
// ones past the cap).
static function AddBlastVictim(XComGameState_Unit Victim, out string Names, out int Count, out int Skipped,
	optional XComGameStateContext Context)
{
	local string Part;

	if (Victim == none)
		return;
	// With a context (the blast state) the damage narrator's own test decides, so every victim whose
	// damage line is spoken is named, a unit the blast killed included (it is out of sight by now).
	// Without one (the fuse route) the squad must see the unit now.
	if (!Victim.IsFriendlyToLocalPlayer() && !class'X2AccessTacticalEvents'.static.IsNarratable(Victim))
	{
		if (Context == none || class'X2AccessTacticalEvents'.static.BuildDamageLine(Victim, Context, true) == "")
			return;
	}
	Part = class'X2AccessTacticalEvents'.static.UnitName(Victim);
	if (Part == "")
		return;
	Count++;
	if (Count > class'X2AccessTacticalEvents'.const.MULTI_NAMES_MAX)
	{
		Skipped++;
		return;
	}
	class'X2AccessHelper'.static.AppendComma(Names, Part);
}

// The blast route (NS-135): a shot, or any cause other than the fuse, destroyed a radial-damage prop
// and the blast arrives as its own XComGameStateContext_AreaDamage state, whose environment damage
// names the prop as DamageSource. Called by the damage narrator ahead of a victim's damage line, so
// the order is shot, explosion, victims. Each prop speaks once, however many of its victims ask,
// and each chained prop is its own state and so its own clause. The victims are the units this
// state damaged: the actor's cached list is only filled when the destruction begins, which may be
// after this state's window opens.
static function SpeakBlastOfState(XComGameState GameState)
{
	local XComGameStateHistory History;
	local XComGameState_EnvironmentDamage Damage;
	local XComGameState_Unit Victim;
	local XComGameStateContext Context;
	local XComDestructibleActor Prop;
	local string Names;
	local int First, Last, Named, Skipped;

	if (GameState == none)
		return;
	Context = GameState.GetContext();
	if (XComGameStateContext_AreaDamage(Context) == none)
		return;

	History = `XCOMHISTORY;
	foreach GameState.IterateByClassType(class'XComGameState_EnvironmentDamage', Damage)
	{
		Prop = XComDestructibleActor(History.GetVisualizer(Damage.DamageSource.ObjectID));
		if (Prop == none || !Prop.HasRadialDamage())
			continue;
		if (!ClaimExploded(Prop.ObjectID))
			continue;

		Names = "";
		Named = 0;
		Skipped = 0;
		foreach GameState.IterateByClassType(class'XComGameState_Unit', Victim)
		{
			if (class'X2AccessTacticalEvents'.static.FindDamageGroup(Victim, Context, First, Last))
				AddBlastVictim(Victim, Names, Named, Skipped, Context);
		}
		SpeakBlast(Prop, History, Names, Skipped);
	}
}

// The sentence, shared by both routes: "Explosive object exploded at Sergeant Kelly, ADVENT Trooper."
// Names is already joined. Spoken only when the squad saw the object's tile or a unit is named.
static function SpeakBlast(XComDestructibleActor Prop, XComGameStateHistory History, string Names, int Skipped)
{
	local XComGameState_Destructible DestState;
	local string Line;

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
