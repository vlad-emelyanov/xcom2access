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
// enemy with line of sight from the tile (the cover each leaves it is VisibilityInfo.TargetCover through X2AccessTileReader.FlankersAtTile), flanked when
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
// REINFORCEMENT DROPS (NS-141). The one other threat source is a pending drop the game DRAWS (the
// scanner's Reinforcements ring entries, through X2AccessObjectScanner.CollectDrawnDrops, the same
// guard). Its marker is a drawn fact and stays inside the approved exception, but the exact spawn
// tiles are not known, so the marker is a POINT threat: PointAdjust asks only whether the tile has
// cover on the edge facing that point, never names an enemy and never counts one. A live mission
// (2026-11-08) took the advisor to cover facing the wrong way while a drop was one turn out.
//
// LAST-SEEN ENEMIES (NS-142). The enemies in X2AccessLastSeen's memo (left sight, not expired) are
// point threats of a second kind, through the same PointAdjust: the game drew them where they were
// seen (the parity exception the user approved for the Positions ring), and tiles whose cover does
// not face that tile rank lower. Visible enemies are never in that list, so nobody counts twice.
//
// COST. Two stages, both bounded. Stage one prices every reachable tile cheaply (no traces) and
// keeps the best SCORE_MAX (80). Stage two runs the visibility queries and the concealment test on
// those alone. A reach list longer than REACH_MAX is cut and the cut is logged with its counts
// (NS-101 took the spoken clause out at the user's request).
//
// TARGET MODE (BuildShootingSpots, the go-there verb on an enemy selection). The same pipeline with
// ONE more hard filter: the tile must give the selected soldier the chosen enemy as a target. The
// test is the tile reader's reproduction of the game's UpdatePreviewTargets (DescribeTargetPreview:
// clear line, the preview panel's own visibility filter, ValidatePrimaryTargetOptionFromRemoteLocation),
// so a spot is offered exactly when the game would draw that enemy's target icon for a sighted player
// hovering the tile. The enemy must be one the squad sees now (the fog rule), so the mode can never
// name a unit the enemy ring would not. Its cost cap is SHOT_PROBE_MAX: only that many tiles get the
// per-tile has-a-shot query, chosen by the trace-free stage-one score plus a pull toward tiles within
// the soldier's sight radius of the enemy, and a cap that drops tiles goes to the log (NS-101).
//
// OBJECTIVE MODE (BuildObjectiveSpots, the go-there verb on a marker). The progress term applies
// with enemies in view as well, so the spots are the ones that gain ground toward that marker.
// The go-there verbs step a one-move set and a dash set apart, so in target and objective mode a
// dash costs nothing in the rank and each set gets its own TOP_N (live 2026-11-09: one cut over
// both, with a dash ranked 25 under, left a Ranger 38 tiles from an Andromedon nothing on LT+B).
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
	var int Progress;    // tiles the move takes off the way to the objective, when that term is on
	var bool bDash;
	var bool bOwnTile;
	var bool bLoot;
	var bool bHasCover;
	var bool bFlanked;   // a visible enemy goes around the cover: spoken as the flanked tone
	var int Edge;       // best cover on any edge: 0 none, 1 half, 2 full
	var int CoverFlags; // the cover point's flags when the tile has cover, else 0 (the drop test)
	var string Label;
	var string Detail;
};

const REACH_MAX = 4000;   // reachable tiles priced in stage one; past this the cut is spoken
const SCORE_MAX = 80;     // candidates that get the visibility queries in stage two
const TOP_N = 5;          // entries spoken
const DEDUP_MIN = 3;      // tiles; two entries nearer than this are one spot
const SQUAD_FAR = 10;     // tiles; further than this from every squadmate costs points
const ROUTE_NEAR = 30;    // tiles; the objective route is kept this far out from the soldier
const ROUTE_SLACK = 2;    // tiles; how far past its own walking cost a tile may claim route progress
const ROUTE_BAND = 3;     // tiles; how far off the route a tile may still claim progress along it
const SHOT_PROBE_MAX = 240; // target mode: tiles that get the per-tile has-a-shot query

// Reinforcement drop weights. A drop due in one turn (Countdown 1) lands before the soldier acts
// again, so an open tile costs about what one visible flanker costs (25, see PriceFull). Further
// out the drop is a smaller worry. Distance is kept simple: a drop further than DROP_RANGE tiles
// (max axis) from the candidate is ignored, because the group could not cover that ground and
// shoot in the turn it lands. Several open drops add up to DROP_PENALTY_MAX at most.
const DROP_RANGE = 24;
const DROP_OPEN_NEAR = 25;
const DROP_OPEN_FAR = 10;
const DROP_COVER_NEAR = 8;
const DROP_COVER_FAR = 4;
const DROP_PENALTY_MAX = 40;

// Last-seen enemy weights (NS-142). An enemy that left sight is a real unit that can move and
// shoot next turn, so an open tile costs nearly what a visible flanker does (-25 in PriceFull) and a
// little less than a one-turn drop, because its tile is a memory and it may have moved: -20. Cover
// toward it earns a small +6, under the near-drop +8 for the same reason. Several open memories add
// up to SEEN_PENALTY_MAX, and drops plus memories together never cost more than POINT_PENALTY_MAX,
// so a crowded map cannot sink a tile below every honest alternative. Range is the drop range.
const SEEN_OPEN = 20;
const SEEN_COVER = 6;
const SEEN_PENALTY_MAX = 40;
const POINT_PENALTY_MAX = 50;

// Kinds of point threat, parallel to PointTiles and PointTurns.
const POINT_DROP = 0;
const POINT_SEEN = 1;

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------

// Fills three parallel arrays, best first, at most TOP_N long. Empty when there is no selected
// soldier, no cache, or nowhere to go. bHaveObjective and ObjectiveTile are the nearest marker the
// scanner's markers ring names, used only while no enemy is visible.
static function BuildPositions(XComGameState_Unit UnitState, XGUnit Unit, bool bHaveObjective,
	TTile ObjectiveTile, out array<TTile> OutTiles, out array<string> OutLabels,
	out array<string> OutDetails, out array<int> OutFlanked)
{
	BuildCore(UnitState, Unit, bHaveObjective, ObjectiveTile, false, 0, OutTiles, OutLabels,
		OutDetails, OutFlanked);
}

// Target mode: spots from which UnitState would have the enemy TargetID as a visible target, best
// first. Empty when there is none, the enemy is not visible to the squad, or there is no cache; the
// caller then speaks its refusal. When the probe cap dropped tiles the counts go to the log only
// (NS-101: the player does not hear them).
static function BuildShootingSpots(XComGameState_Unit UnitState, XGUnit Unit, int TargetID,
	out array<TTile> OutTiles, out array<string> OutLabels, out array<string> OutDetails,
	out array<int> OutFlanked)
{
	local TTile NoTile;

	BuildCore(UnitState, Unit, false, NoTile, false, TargetID, OutTiles, OutLabels, OutDetails,
		OutFlanked);
}

// Objective mode: the spots ranked with the progress term toward ObjectiveTile on, enemies in view
// or not.
static function BuildObjectiveSpots(XComGameState_Unit UnitState, XGUnit Unit, TTile ObjectiveTile,
	out array<TTile> OutTiles, out array<string> OutLabels, out array<string> OutDetails,
	out array<int> OutFlanked)
{
	BuildCore(UnitState, Unit, true, ObjectiveTile, true, 0, OutTiles, OutLabels, OutDetails,
		OutFlanked);
}

private static function BuildCore(XComGameState_Unit UnitState, XGUnit Unit, bool bHaveObjective,
	TTile ObjectiveTile, bool bForceObjective, int TargetID, out array<TTile> OutTiles,
	out array<string> OutLabels, out array<string> OutDetails, out array<int> OutFlanked)
{
	local XComGameStateHistory History;
	local XComWorldData WorldData;
	local XComGameState_Unit Other;
	local XComGameState_LootDrop Drop;
	local X2CharacterTemplate Template;
	local XComPresentationLayer Pres;
	local UITacticalHUD HUD;
	local UITacticalHUD_EnemyPreview Preview;
	local array<TTile> AllTiles, EnemyTiles, SquadTiles, PointTiles, StaleTiles;
	local array<string> StaleLabels;
	local array<int> EnemyIDs, EnemyCanCover, EnemySquadsight, LootTurns, DropIDs, PointTurns, PointKinds, StaleIDs;
	local array<float> EnemySightSq;
	local array<vector> EnemyPos, LootPos;
	local array<PosCandidate> Pool, Ranked;
	local array<TTile> Route;
	local array<float> RouteLeft;
	local PosCandidate C;
	local TTile T, Origin, CacheOrigin, LootTile, TargetTile;
	local float MaxCost, Radius;
	local string TargetName;
	local int i, j, Total, Considered, Priced, PoolMax, Dropped, SightTiles, Probed;
	local int OneCount, DashCount;
	local bool bTruncated, bOwnInPool, bFar, bTargetSeen, bEvicted, bStopped, bDashKeepsShot, bPerSet;

	OutTiles.Length = 0;
	OutLabels.Length = 0;
	OutDetails.Length = 0;
	OutFlanked.Length = 0;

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
			if (Other.ObjectID == TargetID)
			{
				bTargetSeen = true;
				TargetTile = T;
				TargetName = Other.GetName(eNameType_Full);
			}
			continue;
		}
		if (Other.GetTeam() != eTeam_XCom || !Other.IsAlive() || Other.bRemovedFromPlay)
			continue;
		Template = Other.GetMyTemplate();
		if (Template != none && Template.bIsCosmetic)
			continue;
		SquadTiles.AddItem(Other.TileLocation);
	}

	// Target mode: only an enemy the squad sees now is a target, and the stage-one pool is the probe
	// cap. SightTiles is the soldier's sight radius in tiles, for the stage-one pull toward tiles from
	// which the enemy could be in view.
	PoolMax = SCORE_MAX;
	if (TargetID != 0)
	{
		if (!bTargetSeen)
			return;
		PoolMax = SHOT_PROBE_MAX;
		Radius = UnitState.GetVisibilityRadius();
		SightTiles = int(`METERSTOUNITS(Radius) / class'XComWorldData'.const.WORLD_StepSize);
		Pres = `PRES;
		if (Pres != none)
			HUD = Pres.GetTacticalHUD();
		if (HUD != none)
			Preview = UITacticalHUD_EnemyPreview(HUD.m_kEnemyPreview);
		if (Preview == none || Preview.StandardAbilityTarget == none)
			`log("X2Access: positions target mode without the preview panel", , 'X2Access');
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

	// The drawn reinforcement drops, once per build (NS-141).
	class'X2AccessObjectScanner'.static.CollectDrawnDrops(DropIDs, PointTiles, PointTurns);
	for (i = 0; i < PointTiles.Length; i++)
		PointKinds.AddItem(POINT_DROP);

	// The enemies that left sight, from the NS-133 memo (a static class, so no instance is needed;
	// the scanner reads it the same way). GetStale already leaves out everyone the squad sees now,
	// whose real cover test is the visible-enemy one. Each counts as a unit that can shoot next turn.
	class'X2AccessLastSeen'.static.GetStale(StaleIDs, StaleTiles, StaleLabels);
	for (i = 0; i < StaleTiles.Length; i++)
	{
		PointTiles.AddItem(StaleTiles[i]);
		PointTurns.AddItem(1);
		PointKinds.AddItem(POINT_SEEN);
	}

	// Asked once here, not per tile: whether a dash leaves a point to shoot with.
	bDashKeepsShot = CanShootAfterMove(UnitState, true, false);

	// The way to the objective, once per build, only when the progress term is on (PriceCheap).
	if (bHaveObjective && (EnemyPos.Length == 0 || bForceObjective))
		BuildRoute(UnitState, Origin, ObjectiveTile, Route, RouteLeft);

	// Stage one. The soldier's own tile is always a candidate: staying put can be the best answer,
	// and a list that never said so would push every soldier off good cover.
	if (PriceCheap(UnitState, Unit, Origin, Origin, true, bHaveObjective, bForceObjective,
		bDashKeepsShot, ObjectiveTile, Route, RouteLeft, TargetID != 0, TargetTile, SightTiles, EnemyPos, SquadTiles,
		LootPos, LootTurns, PointTiles, PointTurns, PointKinds, C))
	{
		Priced++;
		InsertBounded(Pool, C, PoolMax);
	}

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
		if (PriceCheap(UnitState, Unit, T, Origin, false, bHaveObjective, bForceObjective,
			bDashKeepsShot, ObjectiveTile, Route, RouteLeft, TargetID != 0, TargetTile, SightTiles, EnemyPos, SquadTiles,
			LootPos, LootTurns, PointTiles, PointTurns, PointKinds, C))
		{
			Priced++;
			InsertBounded(Pool, C, PoolMax);
		}
	}
	bEvicted = Priced > PoolMax;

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
		bForceObjective, bDashKeepsShot, ObjectiveTile, Route, RouteLeft, TargetID != 0, TargetTile, SightTiles, EnemyPos,
		SquadTiles, LootPos, LootTurns, PointTiles, PointTurns, PointKinds, C))
		Pool.AddItem(C);

	// Stage two, then best first. In target mode the has-a-shot test comes first and is a hard
	// filter: a tile without the shot is not an option however good its cover.
	for (i = 0; i < Pool.Length; i++)
	{
		C = Pool[i];
		if (TargetID != 0)
		{
			// Best first by the stage-one score, and enough is enough: stop probing once SCORE_MAX
			// tiles have the shot, so one key press never pays for the whole probe pool.
			// A tile with the line but no action left to fire once there (a dash, a move with one
			// action) stays: dashing to cover the enemy can be shot from next turn is the player's
			// call (user 2026-11-09), so its words say there is no shot this turn and the rank gives
			// it no shot credit, instead of the list leaving it out.
			if (Ranked.Length >= SCORE_MAX)
			{
				bStopped = true;
				break;
			}
			Probed++;
			if (!HasShotFrom(UnitState, C.Tile, TargetID, Preview))
			{
				Dropped++;
				continue;
			}
		}
		PriceFull(UnitState, C, EnemyIDs, EnemyTiles, EnemyPos, EnemyCanCover, EnemySightSq,
			EnemySquadsight, PointTiles, PointTurns, PointKinds, TargetName);
		InsertBounded(Ranked, C, Pool.Length + 1, true);
	}

	// Greedy pick with a spacing rule, so five entries are five places and not one cover line
	// read five times. The go-there verbs (target and objective mode) step a one-move set and a
	// dash set apart, so each set gets its own TOP_N: one cut over both let the one-move spots,
	// which a dash is ranked under, fill all five and leave LT+B nothing (live 2026-11-09). The
	// Positions ring keeps its single five.
	bPerSet = TargetID != 0 || bForceObjective;
	for (i = 0; i < Ranked.Length; i++)
	{
		if (bPerSet)
		{
			if (OneCount >= TOP_N && DashCount >= TOP_N)
				break;
			if ((Ranked[i].bDash ? DashCount : OneCount) >= TOP_N)
				continue;
		}
		else if (OutTiles.Length >= TOP_N)
			break;
		// Objective mode never offers a move that loses ground: the dash set was otherwise filled with the
		// best of the backward tiles when every dash left the route (Thompson above a ladder out of dash
		// range, live 2026-11-10, NS-152). An emptied set falls back to the other (GoThere).
		if (bForceObjective && Ranked[i].Progress < 0)
			continue;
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
		OutFlanked.AddItem(Ranked[i].bFlanked ? 1 : 0);
		if (Ranked[i].bDash)
			DashCount++;
		else
			OneCount++;
	}

	`log("X2Access: positions reach" @ string(Total) @ "priced" @ string(Considered)
		@ "scored" @ string(Pool.Length) @ "enemies" @ string(EnemyIDs.Length)
		@ "target" @ string(TargetID) @ "noshot" @ string(Dropped)
		@ "spoken" @ string(OutTiles.Length), , 'X2Access');

	// The cap is reported in the log only (NS-101: the spoken "checked N of M reachable tiles" clause
	// was removed at the user's request). The reach list cut at REACH_MAX always counts. In target
	// mode the probe cap counts too, because it drops tiles that might have had the shot; in
	// positions mode the score cut is a ranking cut and stays as it was.
	if (TargetID != 0 && (bTruncated || bEvicted || bStopped))
	{
		`log("X2Access: positions target probe stopped after" @ string(Probed) @ "of"
			@ string(Total) @ "reachable tiles", , 'X2Access');
	}
	else if (bTruncated)
	{
		`log("X2Access: positions reach list cut at" @ string(REACH_MAX) @ "of" @ string(Total)
			@ "reachable tiles", , 'X2Access');
	}
}

// Will the soldier have an action that can fire the weapon once there? Staying put spends nothing, a
// one-move spot spends one point and a dash two (NS-140: a soldier with one action was offered
// shooting spots and arrived with none). A move spends its points most specific type first
// (X2AbilityCost_ActionPoints.ApplyCost walks AllowedTypes from the end, and the move ability adds
// the 'move' type last), so 'move' points (Implacable and the like) go before any that could shoot.
// Run and Gun's extra point is one a shot may spend, so a dash with it still leaves the shot (live
// 2026-11-09: a Ranger with three points after Run and Gun was offered no dash spot with a shot).
// The shot's own cost decides what counts as enough: the soldier's standard shot ability is read for
// a free cost (nothing needed) or its point cost, and the points counted are the types a move or a
// shot may spend (X2AbilityCost_ActionPoints defaults). No shot ability found reads as the usual one
// point.
static function bool CanShootAfterMove(XComGameState_Unit UnitState, bool bDash, bool bOwn)
{
	local XComGameStateHistory History;
	local XComGameState_Ability Ability;
	local X2AbilityTemplate Tmpl;
	local X2AbilityCost_ActionPoints APCost;
	local int i, j, Need, ThisNeed, Have, Spent;
	local bool bFound;

	if (UnitState == none)
		return false;
	History = `XCOMHISTORY;
	Need = 1;
	for (i = 0; i < UnitState.Abilities.Length; i++)
	{
		Ability = XComGameState_Ability(History.GetGameStateForObjectID(UnitState.Abilities[i].ObjectID));
		if (Ability == none)
			continue;
		Tmpl = Ability.GetMyTemplate();
		if (Tmpl == none)
			continue;
		if (Tmpl.DataName != 'StandardShot' && Tmpl.DataName != 'PistolStandardShot'
			&& Tmpl.DataName != 'SniperStandardFire')
			continue;
		ThisNeed = 0;
		for (j = 0; j < Tmpl.AbilityCosts.Length; j++)
		{
			APCost = X2AbilityCost_ActionPoints(Tmpl.AbilityCosts[j]);
			if (APCost == none || APCost.bFreeCost)
				continue;
			ThisNeed = Max(ThisNeed, APCost.GetPointCost(Ability, UnitState));
		}
		if (!bFound || ThisNeed < Need)
			Need = ThisNeed;
		bFound = true;
	}

	Have = UnitState.NumActionPoints('standard') + UnitState.NumActionPoints('runandgun')
		+ UnitState.NumActionPoints('skirmisherinterrupt');
	if (!bOwn)
	{
		Spent = bDash ? 2 : 1;
		Spent -= UnitState.NumActionPoints(class'X2CharacterTemplateManager'.default.MoveActionPoint);
		Have -= Max(Spent, 0);
	}
	return Have >= Need;
}

// Target mode's has-a-shot test: the tile reader's DescribeTargetPreview clause for clause (itself the
// game's UITacticalHUD_EnemyPreview.UpdatePreviewTargets), for one target. A clear line from the tile,
// the preview panel's own visibility filter, and the panel's StandardAbilityTarget validating the
// target from that remote location. Without the panel (a HUD not yet up) the last test is skipped
// and said in the log.
private static function bool HasShotFrom(XComGameState_Unit UnitState, TTile T, int TargetID,
	UITacticalHUD_EnemyPreview Preview)
{
	local X2GameRulesetVisibilityManager VisibilityMgr;
	local GameRulesCache_VisibilityInfo Info, EmptyInfo;
	local XComGameState_BaseObject Target;

	VisibilityMgr = `TACTICALRULES.VisibilityMgr;
	if (VisibilityMgr == none)
		return false;
	Info = EmptyInfo;
	Info.SourceID = UnitState.ObjectID;
	Info.TargetID = TargetID;
	if (!VisibilityMgr.GetVisibilityInfoFromRemoteLocation(UnitState.ObjectID, T, TargetID, Info))
		return false;
	if (!Info.bClearLOS)
		return false;
	if (!VisibilityMgr.EvaluateConditions(Info, -1,
		class'UITacticalHUD_EnemyPreview'.default.LivingHostileGameplayVisibleFilter))
		return false;
	Target = `XCOMHISTORY.GetGameStateForObjectID(TargetID);
	if (Target == none)
		return false;
	if (Preview != none && Preview.StandardAbilityTarget != none
		&& !Preview.StandardAbilityTarget.ValidatePrimaryTargetOptionFromRemoteLocation(UnitState, T,
			Target))
		return false;
	return true;
}

// ---------------------------------------------------------------------------
// Stage one: no traces
// ---------------------------------------------------------------------------

// False when the tile is not a place to stand this turn. Otherwise C holds the tile, its cover
// point summary and its Base score, and C.Score is Base plus a trace-free cover proxy.
private static function bool PriceCheap(XComGameState_Unit UnitState, XGUnit Unit, TTile T,
	TTile Origin, bool bOwn, bool bHaveObjective, bool bForceObjective, bool bDashKeepsShot,
	TTile ObjectiveTile, out array<TTile> Route, out array<float> RouteLeft,
	bool bTarget, TTile TargetTile, int SightTiles, out array<vector> EnemyPos,
	out array<TTile> SquadTiles, out array<vector> LootPos, out array<int> LootTurns,
	out array<TTile> PointTiles, out array<int> PointTurns, out array<int> PointKinds,
	out PosCandidate C)
{
	local XComWorldData WorldData;
	local XComCoverPoint CP;
	local FOWTileStatus FOW;
	local byte GameplayFlags;
	local vector EPos;
	local int j, Nearest, D, Progress, DropState, SeenState, DropFacing;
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
	// A cover point with no cover edge is open ground (the shared flank test reads it the same way).
	C.bHasCover = C.Edge > 0;
	C.CoverFlags = C.bHasCover ? CP.Flags : 0;
	bEnemies = EnemyPos.Length > 0;

	// One move over a dash: a dash spends the turn, so with an enemy in view it also spends the shot,
	// unless a point that can shoot is left after it (Run and Gun). Positions ring only: the go-there
	// verbs (target and objective mode) keep a one-move set and a dash set apart and never weigh one
	// against the other, and there the penalty only pushed dash tiles out of the bounded pools.
	if (C.bDash && !bTarget && !bForceObjective)
		C.Base -= (bEnemies && !bDashKeepsShot) ? 25 : 15;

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

	// Nothing in view: height decides between equal covers.
	if (!bEnemies)
		C.Base += Clamp(T.Z - Origin.Z, 0, 4) * 2;

	// The way to the objective. With no enemy in view this is the main term, not a tie break:
	// progress is the tiles the move takes off the way still to go (DistanceToGo: along the game's own
	// route to the marker when it has one, NS-152), four points a tile, so ground gained
	// outweighs a cover step (10 a level) and a dash (15). With enemies in view it stays off, as it
	// always was, unless the caller asked for objective mode (a marker selected on the scanner).
	if (bHaveObjective && (!bEnemies || bForceObjective))
	{
		// The route starts on the soldier's tile, so its first entry is the soldier's way to go.
		Progress = Round((Route.Length > 0 ? RouteLeft[0]
			: StepDistance(Origin, ObjectiveTile)) - DistanceToGo(T, ObjectiveTile, Route, RouteLeft,
			C.Cost));
		C.Progress = Progress;
		C.Base += Clamp(Progress, -12, 20) * 4;
	}

	// The proxy for stage one: the tile's best edge, less a step when any visible enemy would flank
	// its cover point (DoesFlankCover, the AI's own test), with no line-of-sight traces.
	C.Score = C.Base + C.Edge * 10;
	// A drawn reinforcement drop shifts the proxy the same way it shifts the final score, so tiles
	// that turn their back on a near drop do not fill the stage-two pool (NS-141).
	C.Score += PointAdjust(C.CoverFlags, T, PointTiles, PointTurns, PointKinds, DropState, SeenState,
		DropFacing);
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
	// Target mode admission: a tile within the soldier's sight radius of the enemy is likelier to have
	// the shot than a far one, and the probe cap keeps only the best tiles by this score. Stage one
	// only: stage two starts from Base again, so the pull never reaches the final rank.
	if (bTarget && TileDistance(T, TargetTile) <= SightTiles)
		C.Score += 20;

	C.SortKey = C.Score;
	return true;
}

// ---------------------------------------------------------------------------
// Stage two: visibility from the tile, concealment, the words
// ---------------------------------------------------------------------------

private static function PriceFull(XComGameState_Unit UnitState, out PosCandidate C,
	out array<int> EnemyIDs, out array<TTile> EnemyTiles, out array<vector> EnemyPos,
	out array<int> EnemyCanCover, out array<float> EnemySightSq, out array<int> EnemySquadsight,
	out array<TTile> PointTiles, out array<int> PointTurns, out array<int> PointKinds,
	string TargetName)
{
	local X2GameRulesetVisibilityManager VisibilityMgr;
	local GameRulesCache_VisibilityInfo Info, EmptyInfo;
	local TTile T;
	local vector ShooterPos, TilePos;
	local float Angle;
	local int j, Threats, Seen, Flankers, Worst, CoverType, Shots, FlankShots, Kind;
	local int DropState, SeenState, DropFacing;
	local bool bEnemies, bSquadsight, bHigh, bBreaks, bCanShoot;
	local string Label, Detail;

	VisibilityMgr = `TACTICALRULES.VisibilityMgr;
	bEnemies = EnemyIDs.Length > 0;
	bSquadsight = UnitState.HasSquadsight();
	T = C.Tile;
	TilePos = C.Pos;
	Worst = CT_Standing;

	// Will the soldier still have an action to shoot with after getting there (CanShootAfterMove)?
	// The words still say what the game previews from the tile; the RANK stops crediting shots that
	// cannot be taken this turn, and in target mode the label says there is no shot this turn.
	bCanShoot = CanShootAfterMove(UnitState, C.bDash, C.bOwnTile);

	for (j = 0; j < EnemyIDs.Length && VisibilityMgr != none; j++)
	{
		Info = EmptyInfo;
		if (!VisibilityMgr.GetVisibilityInfoFromRemoteLocation(UnitState.ObjectID, T, EnemyIDs[j],
			Info))
			continue;
		if (!Info.bClearLOS)
			continue;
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

	// THE FLANK WORD is the shared test (X2AccessTileReader.FlankersAtTile), the same one the move
	// preview, the squad ring and the selection line ask, so the label cannot disagree with them.
	// An open tile has no cover to flank: the label says "No cover" there, and the score still
	// counts every threat against it, as it always did.
	// A THREAT is an enemy the game draws the eye for: line of sight inside its sight radius
	// (bVisibleBasic), which is what Seen counts, and Worst is the cover the tile gives against the
	// worst of them. (The old per-enemy GetCoverTypeForTarget call answered CT_None for every
	// enemy and tile, live 2026-11-04, so every spot read as flanked.)
	Flankers = class'X2AccessTileReader'.static.FlankersAtTile(T, TilePos, UnitState, Seen, Worst);
	Threats = Seen;
	if (!C.bHasCover)
		Flankers = Threats;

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

	// Reinforcement drops: cover on the edge facing a drawn drop point, or the lack of it (NS-141).
	C.Score += PointAdjust(C.CoverFlags, T, PointTiles, PointTurns, PointKinds, DropState, SeenState,
		DropFacing);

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
	else if (Threats == 0 && DropState != 2 && SeenState != 2 && (DropState == 1 || SeenState == 1))
		// No visible threat and every point threat in range (drops, last-seen enemies) is covered
		// against: name the cover the tile gives toward the most imminent one, the way Worst names
		// the cover against a visible enemy.
		Label = class'X2AccessTacticalReader'.static.CoverWords(ECoverType(DropFacing));
	else
		Label = class'X2AccessTacticalReader'.static.CoverWords(ECoverType(C.Edge));

	// Target mode names the enemy the spot is FOR in front of its cover word: "Shot on Trooper,
	// Full cover". A spot with no action left to fire says that instead of promising the shot.
	if (TargetName != "" && !bCanShoot)
	{
		Detail = class'X2AccessVocab'.default.NoShotAfterMove;
		class'X2AccessHelper'.static.AppendComma(Detail, Label);
		Label = Detail;
	}
	else if (TargetName != "")
	{
		Detail = class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.PosShotOn,
			TargetName);
		class'X2AccessHelper'.static.AppendComma(Detail, Label);
		Label = Detail;
	}

	Detail = "";
	if (Threats > 0)
	{
		if (Flankers == 0 && C.bHasCover)
			class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.PosNotFlanked);
		else if (C.bHasCover)
		{
			// The flanked TONE says it, played when the spot is announced (the scanner reads
			// OutFlanked); the word only in Mode 0.
			C.bFlanked = true;
			class'X2AccessHelper'.static.AppendComma(Detail,
				class'X2AccessCoverCues'.static.FlankedWord());
		}
		// (no cover: the label already says "No cover", and that is the whole word for it)
	}
	else if (bEnemies)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.PosOutOfSight);
	// A spot with no action left to fire (a dash, a move with one action, NS-140) promised a shot the
	// soldier cannot take with "2 shots": it counts the enemies in sight from the tile instead.
	if (Shots > 0 && !bCanShoot)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.static.Count(Shots,
			class'X2AccessVocab'.default.PosInSight_One, class'X2AccessVocab'.default.PosInSight_Few,
			class'X2AccessVocab'.default.PosInSight_Many));
	else if (Shots > 0)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.static.Count(Shots,
			class'X2AccessVocab'.default.PosShots_One, class'X2AccessVocab'.default.PosShots_Few,
			class'X2AccessVocab'.default.PosShots_Many));
	if (FlankShots > 0 && bCanShoot)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.static.Fill1(
			class'X2AccessVocab'.default.PosFlankShots, FlankShots));
	// After the flank and shot words. A spot with no cover already says "No cover" and needs no more.
	if (C.bHasCover && DropState == 1)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.PosDropCovered);
	else if (C.bHasCover && DropState == 2)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.PosDropOpen);
	if (C.bHasCover && SeenState == 1)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.PosSeenCovered);
	else if (C.bHasCover && SeenState == 2)
		class'X2AccessHelper'.static.AppendComma(Detail, class'X2AccessVocab'.default.PosSeenOpen);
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

// Score change for the point threats (drawn reinforcement drops and last-seen enemies), and the facts
// the words need. DropStateOut and SeenStateOut, one per kind: 0 when no point of that kind is within
// DROP_RANGE, 1 when the tile has cover facing every one in range, 2 when at least one faces open
// ground. FacingOut is the cover on the edge facing the most imminent point in range of either kind
// (0 none, 1 half, 2 full); a last-seen enemy ranks as one turn out, and the first of equals wins.
//
// The geometry is the cardinal-arc idea the game uses for flanking: an edge covers shooters in its
// quadrant. The point is turned into north and east components with the shared compass
// (X2AccessTileReader.CardinalDelta); the larger component picks the facing edge, and an exact
// diagonal counts as covered when either of the two edges has cover (the game calls the diagonal
// ambiguous too, and a false alarm there is worse than a quiet miss). The game exposes no query that
// takes a shooter POSITION and a cover point (DoesFlankCover is the AI geometry and disagreed with
// the game's draw live, see FlankersAtTile), so this reads the flag bits directly.
//
// Open tile: every point in range counts as open. A tile on the point itself is open. Any open point
// gives the penalty (drops capped at DROP_PENALTY_MAX, memories at SEEN_PENALTY_MAX, the sum at
// POINT_PENALTY_MAX); with none open, the best cover bonus applies.
private static function int PointAdjust(int Flags, TTile T, out array<TTile> PointTiles,
	out array<int> PointTurns, out array<int> PointKinds, out int DropStateOut,
	out int SeenStateOut, out int FacingOut)
{
	local int i, NDX, NDY, EDX, EDY, DX, DY, NorthAmt, EastAmt, AN, AE, Face, FaceNS, FaceEW;
	local int PenDrop, PenSeen, Bonus, OpenDrop, CoverDrop, OpenSeen, CoverSeen, BestTurns;
	local int DirNS, DirEW, Pen;
	local bool bNear, bSeen;

	DropStateOut = 0;
	SeenStateOut = 0;
	FacingOut = 0;
	if (PointTiles.Length == 0)
		return 0;
	if (!class'X2AccessTileReader'.static.CardinalDelta(class'X2AccessTileReader'.const.DIR_NORTH, NDX, NDY)
		|| !class'X2AccessTileReader'.static.CardinalDelta(class'X2AccessTileReader'.const.DIR_EAST, EDX, EDY))
		return 0;

	for (i = 0; i < PointTiles.Length; i++)
	{
		DX = PointTiles[i].X - T.X;
		DY = PointTiles[i].Y - T.Y;
		NorthAmt = DX * NDX + DY * NDY;
		EastAmt = DX * EDX + DY * EDY;
		AN = (NorthAmt < 0) ? -NorthAmt : NorthAmt;
		AE = (EastAmt < 0) ? -EastAmt : EastAmt;
		if (Max(AN, AE) > DROP_RANGE)
			continue;

		DirNS = (NorthAmt >= 0) ? class'X2AccessTileReader'.const.DIR_NORTH
			: class'X2AccessTileReader'.const.DIR_SOUTH;
		DirEW = (EastAmt >= 0) ? class'X2AccessTileReader'.const.DIR_EAST
			: class'X2AccessTileReader'.const.DIR_WEST;
		FaceNS = EdgeFacing(Flags, DirNS);
		FaceEW = EdgeFacing(Flags, DirEW);
		if (AN == 0 && AE == 0)
			Face = 0;
		else if (AN > AE)
			Face = FaceNS;
		else if (AE > AN)
			Face = FaceEW;
		else
			Face = Max(FaceNS, FaceEW);

		bSeen = PointKinds[i] == POINT_SEEN;
		bNear = PointTurns[i] <= 1;
		if (Face > 0)
		{
			if (bSeen)
			{
				CoverSeen++;
				Bonus = Max(Bonus, SEEN_COVER);
			}
			else
			{
				CoverDrop++;
				Bonus = Max(Bonus, bNear ? DROP_COVER_NEAR : DROP_COVER_FAR);
			}
		}
		else if (bSeen)
		{
			OpenSeen++;
			PenSeen += SEEN_OPEN;
		}
		else
		{
			OpenDrop++;
			PenDrop += bNear ? DROP_OPEN_NEAR : DROP_OPEN_FAR;
		}

		if (BestTurns == 0 || PointTurns[i] < BestTurns)
		{
			BestTurns = PointTurns[i];
			FacingOut = Face;
		}
	}

	if (OpenDrop > 0)
		DropStateOut = 2;
	else if (CoverDrop > 0)
		DropStateOut = 1;
	if (OpenSeen > 0)
		SeenStateOut = 2;
	else if (CoverSeen > 0)
		SeenStateOut = 1;

	if (OpenDrop > 0 || OpenSeen > 0)
	{
		Pen = Min(PenDrop, DROP_PENALTY_MAX) + Min(PenSeen, SEEN_PENALTY_MAX);
		return -Min(Pen, POINT_PENALTY_MAX);
	}
	if (CoverDrop > 0 || CoverSeen > 0)
		return Bonus;
	return 0;
}

// Cover on one edge of a cover point by the compass cardinal: 0 none, 1 half, 2 full.
private static function int EdgeFacing(int Flags, int Dir)
{
	if ((Flags & (class'XComWorldData'.const.COVER_North << Dir)) == 0)
		return 0;
	if ((Flags & (class'XComWorldData'.const.COVER_NLow << Dir)) == 0)
		return 2;
	return 1;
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

// The game's own path from the soldier to the objective (X2PathSolver.BuildPath, unlimited by the
// move range, the call the Archon's and the Gremlin's moves make), and for each route tile the
// distance still to walk from it. A straight line was what NS-152 broke on: with the larger axis as
// the measure, a dash across it (north or south, toward a gate 28 tiles west) took nothing off, so the
// squad picked high cover on either side turn after turn and circled. Only the stretch near the
// soldier is kept; tiles past ROUTE_NEAR are folded into the remaining figure. Empty when the game
// finds no path (the marker tile itself not standable), and DistanceToGo then measures straight.
private static function BuildRoute(XComGameState_Unit UnitState, TTile Origin, TTile ObjectiveTile,
	out array<TTile> Route, out array<float> RouteLeft)
{
	local array<TTile> Path;
	local float Left;
	local int i, Keep;

	Route.Length = 0;
	RouteLeft.Length = 0;
	if (!class'X2PathSolver'.static.BuildPath(UnitState, Origin, ObjectiveTile, Path, false)
		|| Path.Length < 2)
	{
		`log("X2Access: positions found no route to the objective so progress is measured straight", , 'X2Access');
		return;
	}
	// The distance-to-go of the soldier's own tile is read off the first entry (PriceCheap).
	if (!class'X2AccessTileReader'.static.SameTile(Path[0], Origin))
		Path.InsertItem(0, Origin);

	Keep = Path.Length;
	for (i = 0; i < Path.Length; i++)
	{
		if (TileDistance(Origin, Path[i]) > ROUTE_NEAR)
		{
			Keep = i + 1;
			break;
		}
	}

	RouteLeft.Length = Path.Length;
	Left = 0;
	RouteLeft[Path.Length - 1] = 0;
	for (i = Path.Length - 2; i >= 0; i--)
	{
		Left += StepDistance(Path[i], Path[i + 1]);
		RouteLeft[i] = Left;
	}
	RouteLeft.Length = Keep;
	for (i = 0; i < Keep; i++)
		Route.AddItem(Path[i]);
	`log("X2Access: positions route tiles" @ Path.Length @ "left" @ RouteLeft[0] @ "from" @ Origin.X @ Origin.Y @ Origin.Z
		@ "to" @ ObjectiveTile.X @ ObjectiveTile.Y @ ObjectiveTile.Z @ "via" @ Path[Min(8, Path.Length - 1)].X
		@ Path[Min(8, Path.Length - 1)].Y @ Path[Min(8, Path.Length - 1)].Z @ "then" @ Path[Min(16, Path.Length - 1)].X
		@ Path[Min(16, Path.Length - 1)].Y @ Path[Min(16, Path.Length - 1)].Z, , 'X2Access');
}

// How far a tile still is from the objective: through the nearest kept route tile when there is a
// route (the cheapest of "step over to route tile i, then walk the rest of the route"), else the
// straight StepDistance. ⛔ Only route tiles no further along than the tile's own walking cost
// (Cost, the reachable-tiles cache's) plus ROUTE_SLACK count: a route that loops round to a raised
// platform ends right beside where it starts, and a tile one floor up near the platform's edge, a
// straight step from the route's last tiles but fifty tiles of walking from them, read as almost
// there (live 2026-11-10, NS-152). ⛔ And only route tiles within ROUTE_BAND of the tile: a step
// over to a far route tile is a straight line through whatever stands between, and Thompson's best
// dash went to a tile beside Traksa, 5 tiles "along" his route through the platform's wall and 58
// walking tiles from the platform. A tile off the corridor is measured from the route's start, so
// leaving the route reads as losing ground.
private static function float DistanceToGo(TTile T, TTile ObjectiveTile, out array<TTile> Route,
	out array<float> RouteLeft, float Cost)
{
	local float Best, D;
	local int i;

	if (Route.Length == 0)
		return StepDistance(T, ObjectiveTile);
	Best = StepDistance(T, Route[0]) + RouteLeft[0];
	for (i = 1; i < Route.Length; i++)
	{
		if (RouteLeft[0] - RouteLeft[i] > Cost + ROUTE_SLACK)
			break;
		D = StepDistance(T, Route[i]);
		if (D > ROUTE_BAND)
			continue;
		D += RouteLeft[i];
		if (D < Best)
			Best = D;
	}
	return Best;
}

// A walking distance in tiles: a diagonal step counts one and a half, so closing in on BOTH axes is
// progress, unlike TileDistance, where only the larger axis counts. Height counts in full.
private static function float StepDistance(TTile A, TTile B)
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
	return float(Max(DX, DY)) + float(Min(DX, DY)) * 0.5 + float(DZ);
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
