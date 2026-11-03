// X2AccessPositionAdvisor
// Position recommendations for the selected soldier: the scored model behind the object scanner's
// Positions category (X2AccessObjectScanner.AddPositions, the apostrophe key, LT + B on a pad).
// Pure static functions over the game state, no instance state, no listeners, no timers: the
// scanner calls BuildPositions on a keypress and caches the answer until the history moves.
//
// The candidate set is the game's own: the active unit's reachable-tiles cache (the same cache the
// blue and yellow move highlight and the tile cursor's reach words come from), so a recommended
// tile is exactly a tile the move flow will accept. Dash is the cache's cost above one move, the
// test X2AccessObjectScanner.ReachWords and the tile cursor make.
//
// The score mirrors XGAIBehavior.FillTileScoreData where the AI has a term (cover against each
// enemy with line of sight from the tile through XComWorldData.GetCoverTypeForTarget, flanked when
// that is CT_None, visible enemies from a remote tile through
// GetVisibilityInfoFromRemoteLocation, height through UnitHeightAdvantage, spread from allies) and
// adds the player-side terms the AI lacks (one move over a dash, loot in pickup range, concealment).
// The weights are ours and deliberately plain integers: a simple scorer that is easy to audit.
//
// FOG RULE. Only enemies the squad can see right now take part, through the scanner's own ring
// test (X2AccessObjectScanner.IsVisibleHostile), so no entry can reveal an enemy or a count the
// enemy ring would not. Never-seen tiles are not candidates (the cover ring's latch), and a hazard
// is only tested on a tile the squad sees now.
//
// COST. Two stages, both bounded. Stage one prices every reachable tile cheaply (no traces) and
// keeps the best SCORE_MAX (80). Stage two runs the visibility queries and the concealment test on
// those alone. A reach list longer than REACH_MAX is cut and the cut is SPOKEN on the first entry
// and logged (the loud-cap rule).
//
// GC rule: static functions only; nothing here holds an object across calls.

class X2AccessPositionAdvisor extends Object;

struct PosCandidate
{
	var TTile Tile;
	var vector Pos;
	var int Base;        // the terms that need no trace: dash, squad spread, loot, height, objective
	var int Score;       // stage one: Base plus the cover proxy; stage two: the final score
	var int SortKey;     // Score with the path cost as the tie break
	var float Cost;
	var bool bDash;
	var bool bOwnTile;
	var bool bLoot;
	var bool bHasCover;
	var int Edge;        // best cover on any edge: 0 none, 1 half, 2 full
	var string Label;
	var string Detail;
};

const REACH_MAX = 4000;   // reachable tiles priced in stage one; past this the cut is spoken
const SCORE_MAX = 80;     // candidates that get the visibility queries in stage two
const TOP_N = 5;          // entries spoken
const DEDUP_MIN = 3;      // tiles; two entries nearer than this are one spot
const SQUAD_FAR = 10;     // tiles; further than this from every squadmate costs points

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------

// Fills three parallel arrays, best first, at most TOP_N long. Empty when there is no selected
// soldier, no cache, or nowhere to go. bHaveObjective and ObjectiveTile are the nearest marker the
// scanner's markers ring names, used only while no enemy is visible.
static function BuildPositions(XComGameState_Unit UnitState, XGUnit Unit, bool bHaveObjective,
	TTile ObjectiveTile, out array<TTile> OutTiles, out array<string> OutLabels,
	out array<string> OutDetails)
{
	local XComGameStateHistory History;
	local XComWorldData WorldData;
	local XComGameState_Unit Other;
	local XComGameState_LootDrop Drop;
	local X2CharacterTemplate Template;
	local array<TTile> AllTiles, EnemyTiles, SquadTiles;
	local array<int> EnemyIDs, EnemyCanCover, EnemySquadsight, LootTurns;
	local array<float> EnemySightSq;
	local array<vector> EnemyPos, LootPos;
	local array<PosCandidate> Pool, Ranked;
	local PosCandidate C;
	local TTile T, Origin, CacheOrigin, LootTile;
	local float MaxCost, Radius;
	local string FirstDetail;
	local int i, j, Total, Considered;
	local bool bTruncated, bOwnInPool, bFar;

	OutTiles.Length = 0;
	OutLabels.Length = 0;
	OutDetails.Length = 0;

	if (UnitState == none || Unit == none || Unit.m_kReachableTilesCache == none)
		return;

	History = `XCOMHISTORY;
	WorldData = `XWORLD;
	if (WorldData == none)
		return;
	Origin = UnitState.TileLocation;

	// The cache updates itself lazily before any query; asking first is what XGUnit.GetBestDestination
	// does before it reads CoverDestinations, and it costs nothing when the cache is current.
	Unit.m_kReachableTilesCache.UpdateTileCacheIfNeeded();
	Unit.m_kReachableTilesCache.GetCacheOriginAndMaxCost(CacheOrigin, MaxCost);
	if (!class'X2AccessTileReader'.static.SameTile(CacheOrigin, Origin))
		`log("X2Access: positions cache origin differs from the unit tile", , 'X2Access');
	Unit.m_kReachableTilesCache.GetAllPathableTiles(AllTiles);
	Total = AllTiles.Length;
	if (Total == 0)
		return;

	// Who is on the board, as far as the squad knows.
	foreach History.IterateByClassType(class'XComGameState_Unit', Other)
	{
		if (Other.ObjectID == UnitState.ObjectID)
			continue;
		if (class'X2AccessObjectScanner'.static.IsVisibleHostile(Other))
		{
			T = Other.TileLocation;
			EnemyIDs.AddItem(Other.ObjectID);
			EnemyTiles.AddItem(T);
			EnemyPos.AddItem(WorldData.GetPositionFromTileCoordinates(T));
			EnemyCanCover.AddItem(Other.CanTakeCover() ? 1 : 0);
			// The enemy's own sight radius, in the units the AI squares it in (XGAIBehavior:7179,
			// without the AI's 3 m buffer): a threat must be able to SEE the tile, not merely
			// have a line to it. Squadsight lifts the radius, as it does for us.
			Radius = Other.GetVisibilityRadius();
			EnemySightSq.AddItem(Square(`METERSTOUNITS(Radius)));
			EnemySquadsight.AddItem(Other.HasSquadsight() ? 1 : 0);
			continue;
		}
		if (Other.GetTeam() != eTeam_XCom || !Other.IsAlive() || Other.bRemovedFromPlay)
			continue;
		Template = Other.GetMyTemplate();
		if (Template != none && Template.bIsCosmetic)
			continue;
		SquadTiles.AddItem(Other.TileLocation);
	}

	// Loot under the waypoint's own drawing rule (the scanner's AddLoot filter).
	foreach History.IterateByClassType(class'XComGameState_LootDrop', Drop)
	{
		if (Drop.LootExpirationTurnsRemaining <= 0 || !Drop.HasAvailableLoot())
			continue;
		LootTile = Drop.GetLootLocation();
		LootPos.AddItem(WorldData.GetPositionFromTileCoordinates(LootTile));
		LootTurns.AddItem(Drop.LootExpirationTurnsRemaining);
	}

	// Stage one. The soldier's own tile is always a candidate: staying put can be the best answer,
	// and a list that never said so would push every soldier off good cover.
	if (PriceCheap(UnitState, Unit, Origin, Origin, true, bHaveObjective, ObjectiveTile,
		EnemyPos, SquadTiles, LootPos, LootTurns, C))
		InsertBounded(Pool, C, SCORE_MAX);

	for (i = 0; i < AllTiles.Length; i++)
	{
		T = AllTiles[i];
		if (class'X2AccessTileReader'.static.SameTile(T, Origin))
			continue;
		if (Considered >= REACH_MAX)
		{
			bTruncated = true;
			break;
		}
		Considered++;
		if (PriceCheap(UnitState, Unit, T, Origin, false, bHaveObjective, ObjectiveTile,
			EnemyPos, SquadTiles, LootPos, LootTurns, C))
			InsertBounded(Pool, C, SCORE_MAX);
	}

	// The own tile must reach stage two even when the cut dropped it, for the reason above.
	for (i = 0; i < Pool.Length; i++)
	{
		if (Pool[i].bOwnTile)
		{
			bOwnInPool = true;
			break;
		}
	}
	if (!bOwnInPool && PriceCheap(UnitState, Unit, Origin, Origin, true, bHaveObjective,
		ObjectiveTile, EnemyPos, SquadTiles, LootPos, LootTurns, C))
		Pool.AddItem(C);

	// Stage two, then best first.
	for (i = 0; i < Pool.Length; i++)
	{
		C = Pool[i];
		PriceFull(UnitState, C, EnemyIDs, EnemyTiles, EnemyPos, EnemyCanCover, EnemySightSq,
			EnemySquadsight);
		InsertBounded(Ranked, C, Pool.Length + 1, true);
	}

	// Greedy pick with a spacing rule, so five entries are five places and not one cover line
	// read five times.
	for (i = 0; i < Ranked.Length && OutTiles.Length < TOP_N; i++)
	{
		bFar = true;
		for (j = 0; j < OutTiles.Length; j++)
		{
			if (TileDistance(Ranked[i].Tile, OutTiles[j]) < DEDUP_MIN)
			{
				bFar = false;
				break;
			}
		}
		if (!bFar)
			continue;
		OutTiles.AddItem(Ranked[i].Tile);
		OutLabels.AddItem(Ranked[i].Label);
		OutDetails.AddItem(Ranked[i].Detail);
	}

	`log("X2Access: positions reach" @ string(Total) @ "priced" @ string(Considered)
		@ "scored" @ string(Pool.Length) @ "enemies" @ string(EnemyIDs.Length)
		@ "spoken" @ string(OutTiles.Length), , 'X2Access');

	// The loud cap: a cut list must say it was cut, on the entry the player hears first.
	if (bTruncated && OutDetails.Length > 0)
	{
		`log("X2Access: positions reach list cut at" @ string(REACH_MAX), , 'X2Access');
		FirstDetail = OutDetails[0];
		class'X2AccessHelper'.static.AppendComma(FirstDetail, class'X2AccessVocab'.static.Fill2(
			class'X2AccessVocab'.default.PosCapped, REACH_MAX, Total));
		OutDetails[0] = FirstDetail;
	}
}

// ---------------------------------------------------------------------------
// Stage one: no traces
// ---------------------------------------------------------------------------

// False when the tile is not a place to stand this turn. Otherwise C holds the tile, its cover
// point summary and its Base score, and C.Score is Base plus a trace-free cover proxy.
private static function bool PriceCheap(XComGameState_Unit UnitState, XGUnit Unit, TTile T,
	TTile Origin, bool bOwn, bool bHaveObjective, TTile ObjectiveTile, out array<vector> EnemyPos,
	out array<TTile> SquadTiles, out array<vector> LootPos, out array<int> LootTurns,
	out PosCandidate C)
{
	local XComWorldData WorldData;
	local XComCoverPoint CP;
	local FOWTileStatus FOW;
	local byte GameplayFlags;
	local vector EPos;
	local int j, Nearest, D, Progress;
	local bool bEnemies, bFlankProxy;
	local PosCandidate Empty;

	C = Empty;
	WorldData = `XWORLD;

	// The cover ring's latch: a never-seen tile is read as nothing but unexplored anywhere in the
	// mod, so it cannot be recommended either.
	WorldData.GetTileFOWValue(T, FOW, GameplayFlags);
	if (FOW == eFOWTileStatus_NeverSeen)
		return false;

	// The AI's PassesTileCheck refusal, the soldier's own tile included: staying in fire or acid is
	// never the recommendation. Only on a tile the squad sees now: a fire burning in remembered fog
	// is not something the player can know about.
	if (FOW == eFOWTileStatus_Seen && class'XComPath'.static.TileContainsHazard(UnitState, T))
		return false;

	if (!bOwn)
	{
		// The game's own could-a-unit-stand-here pair (XGAIBehavior:3439), as the cover ring uses.
		if (!WorldData.IsFloorTileAndValidDestination(T, UnitState))
			return false;
		if (!WorldData.CanUnitsEnterTile(T))
			return false;
		// A squadmate's tile is never a place to stand, whatever the cache says about it.
		for (j = 0; j < SquadTiles.Length; j++)
		{
			if (class'X2AccessTileReader'.static.SameTile(SquadTiles[j], T))
				return false;
		}
		C.Cost = Unit.m_kReachableTilesCache.GetPathCostToTile(T);
		if (C.Cost < 0)
			return false;
		C.bDash = C.Cost > Unit.GetMobility();
	}

	C.Tile = T;
	C.bOwnTile = bOwn;
	C.Pos = WorldData.GetPositionFromTileCoordinates(T);
	C.bHasCover = WorldData.GetCoverPointAtFloor(C.Pos, CP);
	C.Edge = C.bHasCover ? EdgeCover(CP.Flags) : 0;
	bEnemies = EnemyPos.Length > 0;

	// One move over a dash: a dash spends the turn, so with an enemy in view it also spends the shot.
	if (C.bDash)
		C.Base -= bEnemies ? 25 : 15;

	// Spread, the AI's term in reverse: far from everyone is alone, on top of someone is one grenade.
	Nearest = MaxInt;
	for (j = 0; j < SquadTiles.Length; j++)
	{
		D = TileDistance(T, SquadTiles[j]);
		if (D < Nearest)
			Nearest = D;
	}
	if (Nearest != MaxInt)
	{
		if (Nearest > SQUAD_FAR)
			C.Base -= Min((Nearest - SQUAD_FAR) * 2, 20);
		else if (Nearest <= 1)
			C.Base -= 3;
	}

	// Loot the move would collect: the Loot ability fires at the end of a move within LOOT_RANGE
	// (X2Ability_DefaultAbilitySet, the UnitMoveFinished trigger). Weighted by how soon it expires.
	for (j = 0; j < LootPos.Length; j++)
	{
		if (VSizeSq(C.Pos - LootPos[j])
			< Square(class'X2Ability_DefaultAbilitySet'.default.LOOT_RANGE))
		{
			C.bLoot = true;
			C.Base += 10 + 20 / Max(1, LootTurns[j]);
		}
	}

	// Nothing in view: height and the way to the objective decide between equal covers.
	if (!bEnemies)
	{
		C.Base += Clamp(T.Z - Origin.Z, 0, 4) * 2;
		if (bHaveObjective)
		{
			Progress = TileDistance(Origin, ObjectiveTile) - TileDistance(T, ObjectiveTile);
			C.Base += Clamp(Progress, -10, 10) * 2;
		}
	}

	// The proxy for stage one: the tile's best edge, less a step when any visible enemy would flank
	// its cover point (DoesFlankCover, the AI's own test), with no line-of-sight traces.
	C.Score = C.Base + C.Edge * 10;
	if (bEnemies)
	{
		if (!C.bHasCover)
			bFlankProxy = true;
		else
		{
			for (j = 0; j < EnemyPos.Length; j++)
			{
				EPos = EnemyPos[j];
				if (class'XGUnitNativeBase'.static.DoesFlankCover(EPos, CP))
				{
					bFlankProxy = true;
					break;
				}
			}
		}
		if (bFlankProxy)
			C.Score -= 10;
	}
	C.SortKey = C.Score;
	return true;
}

// ---------------------------------------------------------------------------
// Stage two: visibility from the tile, concealment, the words
// ---------------------------------------------------------------------------

private static function PriceFull(XComGameState_Unit UnitState, out PosCandidate C,
	out array<int> EnemyIDs, out array<TTile> EnemyTiles, out array<vector> EnemyPos,
	out array<int> EnemyCanCover, out array<float> EnemySightSq, out array<int> EnemySquadsight)
{
	local X2GameRulesetVisibilityManager VisibilityMgr;
	local GameRulesCache_VisibilityInfo Info, EmptyInfo;
	local TTile T;
	local vector ShooterPos, TilePos;
	local float Angle;
	local int j, Threats, Flankers, Worst, CoverType, Shots, FlankShots, Kind, ActionPoints;
	local bool bEnemies, bSquadsight, bHigh, bBreaks, bCanShoot;
	local string Label, Detail;

	VisibilityMgr = `TACTICALRULES.VisibilityMgr;
	bEnemies = EnemyIDs.Length > 0;
	bSquadsight = UnitState.HasSquadsight();
	T = C.Tile;
	TilePos = C.Pos;
	Worst = CT_Standing;

	// Will the soldier still have an action to shoot with after getting there? Staying put needs
	// one action, a single move two, and a dash spends them all. The words still say what the game
	// previews from the tile; only the RANK stops crediting shots that cannot be taken this turn.
	ActionPoints = UnitState.NumActionPoints();
	if (C.bOwnTile)
		bCanShoot = ActionPoints >= 1;
	else
		bCanShoot = !C.bDash && ActionPoints >= 2;

	for (j = 0; j < EnemyIDs.Length && VisibilityMgr != none; j++)
	{
		Info = EmptyInfo;
		if (!VisibilityMgr.GetVisibilityInfoFromRemoteLocation(UnitState.ObjectID, T, EnemyIDs[j],
			Info))
			continue;
		if (!Info.bClearLOS)
			continue;
		// A THREAT is an enemy with that line AND the range to see the tile: inside its own sight
		// radius unless it has squadsight, the AI's test for an enemy that could see a tile
		// (XGAIBehavior.FillTileScoreData, :2213). Our own distance between the two tile centres,
		// so the meaning of DefaultTargetDist is not assumed. Our cover against a threat is what
		// the AI computes for a tile it is weighing (the same function, the remote branch).
		ShooterPos = EnemyPos[j];
		if (EnemySquadsight[j] != 0 || VSizeSq(TilePos - ShooterPos) <= EnemySightSq[j])
		{
			Threats++;
			CoverType = class'XComWorldData'.static.GetCoverTypeForTarget(ShooterPos, TilePos,
				Angle);
			if (CoverType < Worst)
				Worst = CoverType;
			if (CoverType == CT_None)
				Flankers++;
		}

		// A shot: inside the soldier's sight radius, or on a clear line through squadsight. The
		// same two flags the target preview reads off the same query.
		if (Info.bVisibleBasic || bSquadsight)
		{
			Shots++;
			if (EnemyCanCover[j] != 0 && Info.TargetCover == CT_None)
				FlankShots++;
			if (T.Z >= EnemyTiles[j].Z + class'X2TacticalGameRuleset'.default.UnitHeightAdvantage)
				bHigh = true;
		}
	}

	C.Score = C.Base;
	if (Threats > 0)
	{
		if (Flankers > 0)
			C.Score -= 25 + 5 * (Flankers - 1);
		else
			C.Score += (Worst == CT_Standing) ? 30 : 15;
	}
	else if (bEnemies)
		C.Score += 25 + C.Edge * 5;
	else
		C.Score += C.Edge * 10;

	if (bEnemies && bCanShoot)
		C.Score += 12 * Min(Shots, 3) + 8 * Min(FlankShots, 2) + (bHigh ? 10 : 0);

	// The red detection overlay, through the tile cursor's own oracle. Silent unless concealed.
	if (UnitState.IsConcealed()
		&& class'X2AccessHelper'.static.TileBreaksConcealment(UnitState, T, Kind))
	{
		bBreaks = true;
		C.Score -= 40;
	}

	C.SortKey = C.Score * 100 - int(FMin(C.Cost, 99.0));

	// The words, in the order the request asked for: cover, flank, shots, height, loot, the rest.
	if (Threats > 0 && Flankers == 0)
		Label = class'X2AccessTacticalReader'.static.CoverWords(ECoverType(Worst));
	else
		Label = class'X2AccessTacticalReader'.static.CoverWords(ECoverType(C.Edge));

	Detail = "";
	if (Threats > 0)
	{
		if (Flankers == 0)
			class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.PosNotFlanked);
		else if (C.bHasCover)
			class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.Flanked);
	}
	else if (bEnemies)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.PosOutOfSight);
	if (Shots > 0)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.static.Count(Shots,
			class'X2AccessVocab'.default.PosShots_One, class'X2AccessVocab'.default.PosShots_Few,
			class'X2AccessVocab'.default.PosShots_Many));
	if (FlankShots > 0)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.static.Fill1(
			class'X2AccessVocab'.default.PosFlankShots, FlankShots));
	if (bHigh)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.PosHighGround);
	if (C.bLoot)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.Loot);
	if (bBreaks)
		class'X2AccessHelper'.static.AppendComma(Detail,
			class'X2AccessVocab'.default.BreaksConcealment);
	if (C.bOwnTile)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.ReachYourTile);
	else if (C.bDash)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.ReachDash);

	C.Label = Label;
	C.Detail = Detail;
}

// ---------------------------------------------------------------------------
// Plumbing
// ---------------------------------------------------------------------------

// Best cover on any edge of a cover point, under the presence-first rule of
// X2AccessTileReader.CoverEdgeWords: an edge with cover and no low bit is full.
private static function int EdgeCover(int Flags)
{
	local int Dir, Best;

	Best = 0;
	for (Dir = 0; Dir < 4; Dir++)
	{
		if ((Flags & (class'XComWorldData'.const.COVER_North << Dir)) == 0)
			continue;
		if ((Flags & (class'XComWorldData'.const.COVER_NLow << Dir)) == 0)
			return 2;
		Best = 1;
	}
	return Best;
}

// Keep Pool sorted best first and at most MaxLen long. bBySortKey orders by the stage-two key
// (score, then the shorter walk); otherwise by the stage-one score. Equal keys keep arrival order.
private static function InsertBounded(out array<PosCandidate> Pool, PosCandidate C, int MaxLen,
	optional bool bBySortKey)
{
	local int i, Key, Last;

	Key = bBySortKey ? C.SortKey : C.Score;
	if (Pool.Length >= MaxLen)
	{
		Last = bBySortKey ? Pool[Pool.Length - 1].SortKey : Pool[Pool.Length - 1].Score;
		if (Key <= Last)
			return;
	}
	for (i = Pool.Length; i > 0; i--)
	{
		if ((bBySortKey ? Pool[i - 1].SortKey : Pool[i - 1].Score) >= Key)
			break;
	}
	Pool.Insert(i, 1);
	Pool[i] = C;
	if (Pool.Length > MaxLen)
		Pool.Remove(MaxLen, Pool.Length - MaxLen);
}

// The scanner's distance: max axis in the plane plus the height difference.
// Integer locals throughout: Abs is a float function, so the result is narrowed the way the
// scanner's own TileDistance narrows it.
private static function int TileDistance(TTile A, TTile B)
{
	local int DX, DY, DZ;

	DX = A.X - B.X;
	DY = A.Y - B.Y;
	DZ = A.Z - B.Z;
	if (DX < 0)
		DX = -DX;
	if (DY < 0)
		DY = -DY;
	if (DZ < 0)
		DZ = -DZ;
	return Max(DX, DY) + DZ;
}
