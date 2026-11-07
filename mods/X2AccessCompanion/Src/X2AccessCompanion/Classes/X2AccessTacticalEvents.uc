// X2AccessTacticalEvents
// Combat narration: the spoken replacement for the flyovers, notices and banners a blind player
// cannot read.
//
// WHY THIS IS SCRIPT AND NOT C++ (verified live 2026-08-19, "T1"): the ASI's ProcessEvent hook
// sees only NATIVE->script dispatch, and UIWorldMessageMgr.Message / UIEventNotices.Notify /
// UITacticalHUDMessageBanner.SetBanner are all reached script->script, through CallFunction, which
// never touches the vtable slot we patch. A full HUD refresh mid-mission produced not one UI
// script function in the hook. So the cheap tap does not exist and the game's own event bus is the
// path: these listeners resolve out of XCOMHISTORY, which is script-natural work anyway.
//
// DEFERRAL is a deliberate per-event choice, not a default:
//   ELD_OnVisualizationBlockStarted for the ACTION the player watches begin (the ability line) —
//   an event listener otherwise fires at state-submission time, which can be several seconds ahead
//   of the animation, and narration that runs ahead of the picture reads as a bug.
//   ELD_OnVisualizationBlockCompleted for that action's OUTCOME (damage, death), which is when the
//   flyover and the ragdoll appear. Splitting the two windows is also the only thing that gets
//   cause spoken before consequence — see the block at AddCHEvent below for why.
//   ELD_OnStateSubmitted for structural facts (turn handover, concealment, evac). These are not
//   tied to one animation, and a state that never builds a visualization block would drop either
//   visualization-window listener on the floor entirely.
//
// PARITY: every line here corresponds to something a sighted player is shown. Events about units
// XCOM cannot see are dropped (IsNarratable) so narration never leaks position or composition —
// with one deliberate exception, documented at OnUnitDied: a kill YOU caused is always announced,
// because the game shows it too.
//
// All output goes through X2AccessNarrator, which owns channel and queueing.

// `config(Game)` is not a preference, it is the only route to per-class storage: a static function
// has nowhere else to remember anything, and the compiler rejects `default.X = ...` outright unless
// X is a config property ("Can't change default values of non-config properties") — the same reason
// X2AccessNarrator carries the specifier. No XComGame.ini section is shipped for this class, so the
// values below start at their declared defaults every launch and nothing is ever written back
// (SaveConfig is never called).
//
// GC rule: this class's default object holds VALUE-TYPED state only. The damage memo is an int and
// a string of ints precisely so it never has to hold a unit or a game state.
class X2AccessTacticalEvents extends X2EventListener config(Game);

// The damage and death memo: "frame:unit|" per (game state, unit) already spoken for, after one
// leading pipe, the frame being the HistoryIndex (unique per game state and assigned long before
// visualization runs); a death is claimed under the NEGATED unit id so it cannot meet the unit's
// damage claim. A SET, bounded by DAMAGE_MEMO_MAX and dropping the oldest, because the same state
// is now delivered in TWO windows (block start and block complete) with other states' events in
// between, which a one-slot memo would forget and so speak twice. Read only through
// ClaimDamageNarration.
//
// config for the reason CLAUDE.md records (default.X = ... does not compile otherwise), which
// also forbids an initialiser: it starts empty each launch, and an empty set claims the first key.
var config string NarratedDamageUnits;

// The notice texts the transient poll has spoken lately: "stamp~:~text" entries joined by "~|~",
// newest last, bounded by NOTICE_MEMO_MAX. A toast lives only about five seconds, while a melee or
// cinematic block runs 10 to 14, so by block complete the toast is gone from the screen and only
// this memo still says it was spoken (see NarrateDeath).
var config string RecentNotices;

// The spawn memo: ObjectIDs (pipe-wrapped like the damage set) of units the REINFORCEMENT line has
// already named, so the reveal that follows the drop does not name them a second time. Cleared on
// every turn handover — the drop and its reveal are one event chain inside one turn, and a memo
// that outlived the turn would silence a Chosen's real reveal turns later. Read only through
// ClaimSpawnNarration / WasSpawnNarrated, where the reasoning lives.
var config string NarratedSpawnUnits;

// The sightings memo: "|id@x,y,z|" per enemy the squad could see at the last evaluation, at the
// tile it stood on. Shared pipes, so the whole memo is "|a|b|c|". It is the identity the sighting
// lines claim on: a unit absent from it has just come into view, a unit present at another tile
// has moved, a unit present that can no longer be seen has left. Cleared when a mission session
// ends (ResetSightings); the orientation line baselines it, so a load recites nothing.
var config string SightingMemo;

// "|id|" per unit a pod reveal named THIS TURN. The reveal line and the scamper that follows it
// own those units; the sighting lines stand down for them. Cleared on every turn handover
// (ResetSpawnNarration), like the spawn memo, for the same err-on-the-short-side reason.
var config string NarratedRevealUnits;

// "|id@root|" per player move whose arrival line has been spoken: the unit and the history index of the
// move's ROOT state (the state that was interrupted, for a move resumed after an overwatch shot, else
// the move's own state). An identity, not a text: two soldiers can arrive in words that read alike,
// and one move must not speak twice if the game reports its end twice. Cleared with the sightings.
var config string ArrivedMemo;

// An arrival line held back for the pod reveal its move triggered (see HoldArrivalForReveal): the
// text, the history frame of the reveal it waits for, and the real time it was held at. Empty text
// means nothing is held. Value-typed, like every memo here.
var config string HeldArrival;
var config int HeldArrivalReveal;
var config float HeldArrivalTime;
// The game time the line was first held at; HeldArrivalTime restarts while the visualizer is busy.
var config float HeldArrivalStart;
// The held arrival's cover earcon flags (X2AccessCoverCues.Play), played when the line is released.
var config int HeldArrivalCover;

// The noise indicator being shown, by its action's object name, once its line is spoken; cleared
// on the first poll that finds no indicator playing (PollNoiseIndicator). Value-typed.
var config string NoiseSpokenName;
// The indicator first seen playing, and the game time it was first seen at: the arrow is drawn a
// fixed sleep after the action starts, and the line waits for it.
var config string NoiseSeenName;
var config float NoiseSeenTime;

// The enemy-turn moved-line budget. MovedSpoken counts the "moved" lines spoken in full since the
// last turn handover; past MOVED_SPOKEN_CAP a plain move speaks nothing and bumps MovedSuppressed,
// and the next XCom turn-begin says one summary line (FlushMovedSummary) and zeroes it. Both are
// value-typed. Came into view, left view, the Chosen and any unit a reveal named are never counted.
var config int MovedSpoken;
var config int MovedSuppressed;

// The turn-banner memo: which banner the game last drew, as one of the BANNER_ kinds. The game
// draws a banner only when the kind CHANGES (XComPresentationLayer.UIEndTurn compares against
// m_lastTurnOverlay, which starts at "local"), so this is the same one-int memo and 0 is the
// game's own starting value — which is why a config var with no initialiser is right here. Cleared
// when a mission session ends (X2AccessMissionPoll.EndSession) and set to local on every XCom turn.
var config int LastTurnBanner;

// The ability memo: "|root|" per ability whose action line has been spoken, so the block-start pass,
// the block-complete fallback and the damage and death handlers (which each may be the first to
// reach an ability) say it exactly once. A set and not one slot, because visualization blocks can
// overlap and a late pass for an earlier ability must still find its claim. The root is the state
// that OWNS the visualization block (see AbilityRoot). Bounded (ClaimAbilityNarration drops the
// oldest) and cleared with the sightings when a mission session ends.
var config string NarratedAbilityRoots;

// Highest current history index seen by NarrateAbilityOnce; a lower one means a load rewound it.
var config int MaxSeenHistoryIndex;

// The cover every unit had when an ability that damages the world began its visualization block:
// "|<history index>|<unit id>=<cover flags>;...". One slot, written at block start and consumed
// (cleared) at block complete, because blocks run one after another. The cover is world data and
// the history keeps no copy, so the only way to know a unit LOST cover is to read it twice.
var config string CoverBefore;

const MULTI_NAMES_MAX = 3;         // victims named on an area attack line before "and N more"
const BESIDE_TILES = 2;            // a new enemy this close to a soldier is said to be beside them
const FIRE_NEAR_TILES = 2;         // a unit this close to the middle of a new fire is named as where it is
const FIRE_CLAIM_UNIT = -7;        // the unit slot of the fire line in the damage claim set (never a real id)
const NOTICE_MEMO_MAX = 8;         // spoken notice texts remembered
const NOTICE_ECHO_SECONDS = 20.0;  // how long a spoken notice still counts as said

const DAMAGE_MEMO_MAX = 480; // longest damage memo kept, in characters

const BANNER_LOCAL = 0;       // the XCom turn: the game draws NO banner for it
const BANNER_ALIEN = 1;
const BANNER_LOST = 2;
const BANNER_CHOSEN = 3;
const BANNER_RESISTANCE = 4;

// How many history frames past a move to search for the pod reveal it triggered.
const REVEAL_LOOKAHEAD = 64;

// Moved lines spoken in full per enemy turn phase; each one past this is counted, not spoken.
const MOVED_SPOKEN_CAP = 3;

// Longest an arrival line waits for its pod reveal before it is spoken anyway, in game seconds.
// The reveal's block starts right behind the move's, so this only bounds a reveal that never builds
// one: the line is late, never lost.
const HELD_ARRIVAL_LIMIT = 6.0;

// The 6 s above counts only once the visualizer is idle, because a reveal can sit behind a Kismet
// camera and VO (live 2026-11-03). This caps the whole hold, busy time included, in game seconds:
// past it the line is DROPPED, not spoken, since by then other narration has played and a stale
// arrival would describe a moment long gone.
const HELD_ARRIVAL_BUSY_CAP = 10.0;

// How many history frames past a move's root the arrival hold searches. Wider than
// REVEAL_LOOKAHEAD: a Kismet sequence and the scamper's own states sit between the two.
const ARRIVAL_REVEAL_LOOKAHEAD = 128;

// X2Action_NoiseIndicator sleeps this long (game seconds, before its delay modifier) between the
// alien callout and drawing the arrow.
const NOISE_ARROW_DELAY = 1.5;

static function array<X2DataTemplate> CreateTemplates()
{
	local array<X2DataTemplate> Templates;

	Templates.AddItem(CreateTacticalNarrationListener());

	return Templates;
}

static function CHEventListenerTemplate CreateTacticalNarrationListener()
{
	local CHEventListenerTemplate Template;

	`CREATE_X2TEMPLATE(class'CHEventListenerTemplate', Template, 'X2Access_TacticalNarration');
	Template.RegisterInTactical = true;
	Template.RegisterInStrategy = false;

	// Watched-and-visualized, and SPLIT ACROSS THE TWO VISUALIZATION WINDOWS — which is what puts
	// cause before consequence.
	//
	// ⛔ Priority orders listeners for the SAME event only. Between different events the order is
	// the order the GAME triggers them, and that order is the reverse of the one a player needs:
	// XComGameState_Unit triggers 'UnitTakeEffectDamage' (:5874) and 'UnitDied' (:6022) while the
	// ability's effects are being applied, and XComGameStateContext_Ability only reaches
	// 'AbilityActivated' afterwards, under its own "Trigger post-activation events" comment (:191).
	// Registering all three on one window therefore spoke the outcome before the attack, verified
	// live 2026-08-21 on Gatecrasher — "ADVENT Soldier killed." then "Jane Kelly: Slash at ADVENT
	// Soldier, hit.", and worse for damage: you learned you had been shot before you learned by
	// whom. All three landed in the same 100 ms drain, so the narrator could not reorder what it
	// could not tell apart.
	//
	// The fix is the engine's own two-phase model rather than a queue of ours: the ability line is
	// the action, so it belongs at block START (where a sighted player sees the shooter raise the
	// weapon); damage and death are its OUTCOME, so they belong at block COMPLETE (where the
	// flyover and the ragdoll are). Blocks run sequentially, so this also keeps two abilities
	// resolving in one burst from interleaving. It is what the game's own HUD does — UIUnitFlagManager
	// (:55) and UITacticalHUD_Enemies (:68) both take 'AbilityActivated' and 'UnitDied' on Completed.
	Template.AddCHEvent('AbilityActivated', OnAbilityActivated, ELD_OnVisualizationBlockStarted, 60);
	// The same event once more at block COMPLETE, as a fallback behind NarratedAbilityRoot. A state
	// the visualization manager folds into another block (a reaction shot inside the move it
	// interrupted) may never get its own block-start window, and the shot then went unspoken while
	// its damage line was heard. The memo makes the second pass silent whenever the first one spoke.
	Template.AddCHEvent('AbilityActivated', OnAbilityActivatedLate, ELD_OnVisualizationBlockCompleted, 60);
	// Damage rides BOTH windows. The block can run 10+ seconds on a melee or cinematic shot (the
	// camera waits for the swing), and the Completed window alone spoke the number long after the
	// attack and after the game's own kill toast, so a Slash read as having done nothing and a
	// kill read before its damage. The Started pass speaks it right behind the action line (the
	// handler names the ability first when it has not been, so cause still precedes consequence);
	// the Completed pass is the fallback for a state that never gets a start window, and the
	// (state, unit) claim makes the second pass silent whenever the first one spoke.
	Template.AddCHEvent('UnitTakeEffectDamage', OnUnitTakeEffectDamage, ELD_OnVisualizationBlockStarted, 55);
	Template.AddCHEvent('UnitTakeEffectDamage', OnUnitTakeEffectDamage, ELD_OnVisualizationBlockCompleted, 55);
	Template.AddCHEvent('UnitDied', OnUnitDied, ELD_OnVisualizationBlockCompleted, 50);
	// Destroyed cover is the last outcome of an action: the world is rebuilt while the block plays
	// (the terrain action fires on 'Visualizer_WorldDamage'), so the unit's cover is read once at
	// block START (OnAbilityActivated) and again here at block COMPLETE. The game triggers damage
	// and death before 'AbilityActivated', so on this window the line lands after them.
	Template.AddCHEvent('AbilityActivated', OnAbilityCoverCheck, ELD_OnVisualizationBlockCompleted, 10);
	// The fire an ability left on the ground (NS-128): drawn when the block has played, so it rides the
	// same window, after the damage and the cover lines.
	Template.AddCHEvent('AbilityActivated', OnAbilityFireCheck, ELD_OnVisualizationBlockCompleted, 5);

	// Sightings. Both cutscenes are visualization actions on a state that carries exactly what the
	// camera shows, and both are watched at block START so the line lands as the camera pans, not at
	// submission seconds earlier. 'ScamperBegin' is fired by XComGameStateContext_RevealAI
	// .ContextBuildGameState (:121) with the reveal state, whose block is X2Action_RevealAIBegin —
	// the pod reveal. 'SpawnReinforcementsComplete' is fired by XComGameState_AIReinforcementSpawner
	// .SpawnReinforcements (:268) with the spawn state, whose block is the transport / psi gate /
	// drop-in matinee (BuildVisualizationForUnitSpawning). The game's own enemy strip takes
	// 'ScamperBegin' on Completed (UITacticalHUD_Enemies:67), which is why the heads appear only
	// after the cutscene; the words belong during it.
	Template.AddCHEvent('ScamperBegin', OnScamperBegin, ELD_OnVisualizationBlockStarted, 60);
	Template.AddCHEvent('SpawnReinforcementsComplete', OnSpawnReinforcementsComplete, ELD_OnVisualizationBlockStarted, 60);

	// Enemies coming into view, moving in view and leaving view. 'UnitMoveFinished' is fired by
	// X2Ability_DefaultAbilitySet.MoveAbility_BuildGameState (:286) only for a move's FINAL build
	// state, never for an interrupt step, and by the special movers (Archon, Cyberus, teleports)
	// by hand. Watched at block COMPLETED, the one window for this: the walk IS the block, so
	// completion is the instant the unit has arrived and a sighted player has seen where it stands,
	// and a line at block START would name a position the picture has not reached. It is also
	// after the move's own reveal chain has been submitted, which is what lets the line check
	// whether a pod reveal is about to claim the unit (BuildSightingLine).
	Template.AddCHEvent('UnitMoveFinished', OnUnitMoveFinished, ELD_OnVisualizationBlockCompleted, 40);

	// Structural.
	Template.AddCHEvent('PlayerTurnBegun', OnPlayerTurnBegun, ELD_OnStateSubmitted, 50);
	// The turn BANNER is a per-group decision (XGPlayer.OnBeginTurnVisualized), so it rides the
	// group event, not the player's. Fired from X2TacticalGameRuleset.SetupUnitActionsForGroupTurnBegin
	// only for a group whose summoning sickness is cleared, which is half of the banner's own test.
	Template.AddCHEvent('UnitGroupTurnBegun', OnUnitGroupTurnBegun, ELD_OnStateSubmitted, 50);
	Template.AddCHEvent('SquadConcealmentBroken', OnSquadConcealmentBroken, ELD_OnStateSubmitted, 50);
	Template.AddCHEvent('UnitConcealmentBroken', OnUnitConcealmentBroken, ELD_OnStateSubmitted, 45);
	// The ENTERED pair. A squad entering fires the squad event once AND the unit event once per
	// soldier (XComGameState_Player.SetSquadConcealmentNewGameState calls SetIndividualConcealment on
	// each), so the unit handler stands down inside a squad change, the way the game's own
	// BuildVisualizationForConcealmentChanged gives the squad ONE instigator flyover.
	Template.AddCHEvent('SquadConcealmentEntered', OnSquadConcealmentEntered, ELD_OnStateSubmitted, 50);
	Template.AddCHEvent('UnitConcealmentEntered', OnUnitConcealmentEntered, ELD_OnStateSubmitted, 45);
	// 'UnitPanicked' is deliberately NOT listened to: X2Effect_Panicked draws a flyover and a toast
	// (the unit is panicked) that PollEventNotices already speaks, so a line of ours was a second voice
	// for the same fact. The old line also used XComPresentationLayer.m_strUnitPanicked, which only the
	// legacy XGUnit panicking state shows.
	// The shield breaking is an OUTCOME of the shot, so it rides the same window as the damage line:
	// XComGameState_Unit.TakeDamage triggers 'UnitTakeEffectDamage' (:5874) and then 'ShieldsExpended'
	// (:5884) in one state, and the deferred queue keeps that order. On state submit it was spoken
	// before the shot's own action line.
	Template.AddCHEvent('ShieldsExpended', OnShieldsExpended, ELD_OnVisualizationBlockCompleted, 40);
	Template.AddCHEvent('UnitEvacuated', OnUnitEvacuated, ELD_OnStateSubmitted, 40);

	// The reinforcement flare. The spawner announces itself from OnBeginTacticalPlay, and the spawner's
	// own handler (default priority 50, same window) selects the pod and submits the state that draws
	// the flare, so this one runs AFTER it at priority 10 and reads the latest version of the spawner.
	Template.AddCHEvent('ReinforcementSpawnerCreated', OnReinforcementSpawnerCreated, ELD_OnStateSubmitted, 10);

	// Registration is the one failure mode with no symptom other than silence: an X2EventListener
	// that the template manager never discovers looks exactly like a mission where nothing
	// happened. This line in Launch.log is the difference between the two.
	`log("X2Access: tactical narration listener created", , 'X2Access');

	return Template;
}

// ---------------------------------------------------------------------------
// Turn handover
// ---------------------------------------------------------------------------

static function EventListenerReturn OnPlayerTurnBegun(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local XComGameState_Player PlayerState;

	PlayerState = XComGameState_Player(EventData);
	if (PlayerState == none)
		return ELR_NoInterrupt;

	// Every handover, every team — the memo's lifetime is "this turn", not "this banner".
	ResetSpawnNarration();
	// A held arrival belongs to the turn that just ended.
	DropHeldArrival("the turn ended");

	// Only the XCom turn is spoken here. The game draws NO banner for it
	// (XComPresentationLayer.UIEndTurn, eTurnOverlay_Local: "do not show any banner for the start
	// of the XCom turn"), so this line is an AID, not parity: the HUD coming back is what a sighted
	// player sees, and the turn counter's "Your Turn" is the nearest word the game owns. The enemy
	// side is not spoken here at all, because its banners are decided per initiative GROUP, not per
	// player — OnUnitGroupTurnBegun mirrors that.
	if (PlayerState.GetTeam() == eTeam_XCom)
	{
		// What the enemy turn withheld is owed before the turn line.
		FlushMovedSummary();

		// The game's memo returns to "local" with this turn, which re-arms the next alien banner.
		default.LastTurnBanner = BANNER_LOCAL;
		class'X2AccessNarrator'.static.Alert(class'UISpecialMissionHUD_TurnCounter'.default.m_strPlayerTurnLabel);

		// The line that follows it: how many enemies are in view and which soldiers start the
		// turn unable to act. NOT built here: the only place the rules deal turn-start points is
		// SetupUnitActionsForGroupTurnBegin, a separate step from the PlayerTurnBegun submission,
		// and which comes first for the XCom side was not measured, so the poll speaks it once
		// the points exist. A replay never arms it.
		class'X2AccessMissionPoll'.static.ArmTurnBrief(PlayerState.ObjectID);
		// The turn line is always followed by the selected soldier's line, once, even where no
		// brief is armed (the first turn, before the orientation line) or the selection did not
		// change. A replay fires no PlayerTurnBegun, so the tutorial is untouched.
		class'X2AccessMissionPoll'.static.OweSelectionLine();
	}

	return ELR_NoInterrupt;
}

// The enemy turn banners. The game DOES draw one for the Lost, the Chosen and the Resistance as
// well as the aliens — XGPlayer.OnBeginTurnVisualized (:866-889) picks eTurnOverlay_Alien, _Chosen,
// _TheLost or _Resistance and calls UIEndTurn, which shows it. (This file used to say the game
// draws nothing for the Lost. It does.)
//
// WHEN it fires, mirrored: OnBeginTurnVisualized runs for each initiative group's turn begin and
// acts only on "the first initiative group with valid members" — bSummoningSicknessCleared and
// GetLivingMembers — and UIEndTurn then draws only when the KIND differs from the last one drawn,
// which ClaimTurnBanner holds. The group event is submitted only for a group with its sickness
// cleared; the living-members test is repeated here. An engaged Chosen as the group's lead is the
// game's own special case and gets the Chosen banner.
static function EventListenerReturn OnUnitGroupTurnBegun(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local string Word;

	Word = ClaimTurnBanner(GroupBannerKind(XComGameState_AIGroup(EventData), false));
	if (Word != "")
		class'X2AccessNarrator'.static.Alert(Word);

	return ELR_NoInterrupt;
}

// Which banner this group's turn would draw, or -1 when the game decides nothing for it. The
// replay narrator passes bReplay because XGPlayer skips the validity test inside the tutorial.
static function int GroupBannerKind(XComGameState_AIGroup GroupState, bool bReplay)
{
	local array<int> LivingIDs;
	local XComGameState_Unit Lead;

	if (GroupState == none)
		return -1;
	if (!bReplay && (!GroupState.bSummoningSicknessCleared || !GroupState.GetLivingMembers(LivingIDs)))
		return -1;

	switch (GroupState.TeamName)
	{
	case eTeam_Alien:
		if (GroupState.m_arrMembers.Length > 0)
			Lead = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(GroupState.m_arrMembers[0].ObjectID));
		if (Lead != none && Lead.IsChosen() && Lead.IsAlive() && !Lead.IsIncapacitated() && !Lead.bRemovedFromPlay)
			return BANNER_CHOSEN;
		return BANNER_ALIEN;
	case eTeam_TheLost:
		return BANNER_LOST;
	case eTeam_Resistance:
		return BANNER_RESISTANCE;
	}

	return BANNER_LOCAL;
}

// The banner kind for a whole player's turn, for the replay narrator, which sees the player's
// turn-begin frame and has no group event.
static function int TeamBannerKind(ETeam Team)
{
	switch (Team)
	{
	case eTeam_Alien:
		return BANNER_ALIEN;
	case eTeam_TheLost:
		return BANNER_LOST;
	case eTeam_Resistance:
		return BANNER_RESISTANCE;
	}

	return BANNER_LOCAL;
}

// UIEndTurn's own gate: a banner is drawn only when its kind differs from the last one. Returns the
// banner's text — UITurnOverlay's own strings, which the running game populates — or "" when
// nothing is drawn (the same kind again, no decision, or the local turn, which has no banner).
static function string ClaimTurnBanner(int Kind)
{
	if (Kind < 0 || Kind == default.LastTurnBanner)
		return "";

	default.LastTurnBanner = Kind;

	switch (Kind)
	{
	case BANNER_ALIEN:
		return class'UITurnOverlay'.default.m_sAlienTurn;
	case BANNER_LOST:
		return class'UITurnOverlay'.default.m_sTheLostTurn;
	case BANNER_CHOSEN:
		return class'UITurnOverlay'.default.m_sChosenTurn;
	case BANNER_RESISTANCE:
		return class'UITurnOverlay'.default.m_sXComTurn;
	}

	return "";
}

static function ResetTurnBanner()
{
	default.LastTurnBanner = BANNER_LOCAL;
}

// ---------------------------------------------------------------------------
// Shots
// ---------------------------------------------------------------------------

static function EventListenerReturn OnAbilityActivated(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	NarrateAbilityOnce(GameState, XComGameState_Ability(EventData));
	TakeCoverSnapshot(GameState);

	return ELR_NoInterrupt;
}

static function EventListenerReturn OnAbilityActivatedLate(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	NarrateAbilityOnce(GameState, XComGameState_Ability(EventData));

	return ELR_NoInterrupt;
}

// The root of the ability chain a game state belongs to: the history index of the state that OWNS
// the chain's visualization block. XComGameStateContext_Ability.BuildVisualization builds a tree
// only for a context whose InterruptionHistoryIndex is -1, the first state of an interrupt chain,
// and visualizes the LAST state of the chain through it; a Resume state (InterruptionHistoryIndex
// set) owns no block at all. So an interrupted ability is one root, however many states it has.
//
// InterruptionHistoryIndex names the state a Resume state resumes, which after a double
// interruption is itself a later link, not the chain's first. So the walk goes back until the index
// is -1, the same loop the game uses (X2Action_Move), with a hop bound against a malformed chain.
static function int AbilityRoot(XComGameState GameState, XComGameStateContext_Ability AbilityContext)
{
	local XComGameState Link;
	local int Root, Hops;

	Root = GameState.HistoryIndex;
	while (AbilityContext != none && AbilityContext.InterruptionHistoryIndex >= 0 && Hops < 16)
	{
		Root = AbilityContext.InterruptionHistoryIndex;
		Link = `XCOMHISTORY.GetGameStateFromHistory(Root);
		if (Link == none)
			break;
		AbilityContext = XComGameStateContext_Ability(Link.GetContext());
		Hops++;
	}

	return Root;
}

// Speak the action line of the ability this state belongs to, unless it has been spoken already.
// Called by every handler that may reach an ability first: the block-start pass, the block-complete
// fallback, and the damage and death outcome handlers, which put the cause ahead of the consequence
// even when no block-start window was ever delivered. The claim is the chain ROOT, an identity,
// never the text.
//
// The answer says why a caller that needs a cause on the air did or did not get one:
//   0 = not an ability state (fire, poison, environment: nothing to name)
//   1 = spoken by this call
//   2 = this root was already claimed (spoken earlier in this timeline)
//   3 = the ability exists but the line builder declined it (filter, no name, nothing narratable)
// Existing callers ignore it.
static function int NarrateAbilityOnce(XComGameState GameState, XComGameState_Ability AbilityState)
{
	local XComGameStateContext_Ability AbilityContext;
	local string Line;
	local int Root;

	if (GameState == none)
		return 0;

	AbilityContext = XComGameStateContext_Ability(GameState.GetContext());
	if (AbilityContext == none)
		return 0;

	// A mid-mission load restores the history WITH the save while this memo lives on the CDO for the
	// whole process, so the claims of the abandoned future would read as already narrated.
	DetectHistoryRewind();

	Root = AbilityRoot(GameState, AbilityContext);
	if (WasAbilityNarrated(Root))
		return 2;

	if (AbilityState == none)
		AbilityState = XComGameState_Ability(`XCOMHISTORY.GetGameStateForObjectID(AbilityContext.InputContext.AbilityRef.ObjectID));

	Line = BuildAbilityLine(AbilityState, AbilityContext, true);
	if (Line == "")
		return 3;

	ClaimAbilityNarration(Root);
	class'X2AccessNarrator'.static.Combat(Line);
	return 1;
}

// The history only ever grows within one timeline, so a CURRENT index below the highest one seen
// means it was rewound (a save was loaded): the memo belongs to the abandoned timeline, so it is
// cleared whole. Never compared against the handled state's own index: visualization legitimately
// handles an earlier state after a later one was claimed.
static function DetectHistoryRewind()
{
	local int Current;

	Current = `XCOMHISTORY.GetCurrentHistoryIndex();
	if (Current < default.MaxSeenHistoryIndex)
	{
		`log("X2Access: history rewound from" @ default.MaxSeenHistoryIndex @ "to" @ Current
			@ "- clearing narrated ability roots" @ default.NarratedAbilityRoots, , 'X2Access');
		default.NarratedAbilityRoots = "";
		default.NarratedDamageUnits = "";
		default.MaxSeenHistoryIndex = Current;
	}
	else
		default.MaxSeenHistoryIndex = Current;
}

// The damage handler found its cause declined by the line builder. Say the minimum the game itself
// shows: who acted and the ability name from the template, nothing derived. Silent when the ability
// has no localized name (the game names it to no one). Logs loudly either way.
static function SpeakRelaxedCause(XComGameState GameState)
{
	local XComGameStateContext_Ability AbilityContext;
	local XComGameState_Ability AbilityState;
	local XComGameState_Unit SourceUnit;
	local X2AbilityTemplate AbilityTemplate;
	local string Line, AbilityName, TemplateName;
	local int Root;
	local string HostilityText, PassiveText, InputText;
	local byte StatusByte;

	AbilityContext = XComGameStateContext_Ability(GameState.GetContext());
	if (AbilityContext == none)
		return;

	AbilityState = XComGameState_Ability(`XCOMHISTORY.GetGameStateForObjectID(AbilityContext.InputContext.AbilityRef.ObjectID));
	if (AbilityState != none)
		AbilityTemplate = AbilityState.GetMyTemplate();
	if (AbilityTemplate != none)
		TemplateName = string(AbilityTemplate.DataName);

	Root = AbilityRoot(GameState, AbilityContext);

	StatusByte = AbilityContext.InterruptionStatus;
	HostilityText = "none";
	PassiveText = "no";
	InputText = "no";
	if (AbilityTemplate != none)
	{
		HostilityText = string(int(AbilityTemplate.Hostility));
		if (AbilityTemplate.bIsPassive)
			PassiveText = "yes";
	}
	if (AbilityState != none && AbilityState.IsAbilityInputTriggered())
		InputText = "yes";

	`log("X2Access: damage with no action line; ability" @ TemplateName @ "root" @ Root
		@ "state" @ GameState.HistoryIndex @ "interruptionIndex" @ AbilityContext.InterruptionHistoryIndex
		@ "interruptionStatus" @ StatusByte
		@ "hostility" @ HostilityText
		@ "passive" @ PassiveText
		@ "input" @ InputText
		@ "why: BuildAbilityLine declined (filter; no localized name; interrupt not resolved; or no narratable unit)", , 'X2Access');

	// Passive abilities are logged above and never spoken.
	if (AbilityTemplate == none || AbilityTemplate.bIsPassive)
		return;

	AbilityName = AbilityTemplate.LocFriendlyName;
	if (AbilityName == "")
		return;

	SourceUnit = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(AbilityContext.InputContext.SourceObject.ObjectID));
	// Fog parity: an attacker the squad cannot see is not named to a sighted player either.
	if (!IsNarratable(SourceUnit))
		return;

	class'X2AccessHelper'.static.AppendJoined(Line, UnitName(SourceUnit), ": ");
	class'X2AccessHelper'.static.AppendJoined(Line, AbilityName, ": ");

	ClaimAbilityNarration(Root);
	class'X2AccessNarrator'.static.Combat(Line $ ".");
}

// Forget every claim: the lines they stand for were discarded (X2AccessNarrator.ClearNarration).
static function ForgetAbilityRoots()
{
	default.NarratedAbilityRoots = "";
}

static function bool WasAbilityNarrated(int Root)
{
	return InStr(default.NarratedAbilityRoots, "|" $ string(Root) $ "|") != INDEX_NONE;
}

// Pipes on both sides of every id, for the reason ClaimDamageNarration gives. The oldest claim is
// dropped past a few dozen so the memo stays small over a long mission.
static function ClaimAbilityNarration(int Root)
{
	local int At;

	if (default.NarratedAbilityRoots == "")
		default.NarratedAbilityRoots = "|";
	default.NarratedAbilityRoots = default.NarratedAbilityRoots $ string(Root) $ "|";

	if (Len(default.NarratedAbilityRoots) > 240)
	{
		At = InStr(Mid(default.NarratedAbilityRoots, 1), "|");
		default.NarratedAbilityRoots = Mid(default.NarratedAbilityRoots, At + 2);
		if (Left(default.NarratedAbilityRoots, 1) != "|")
			default.NarratedAbilityRoots = "|" $ default.NarratedAbilityRoots;
	}
}

// The spoken form of one ability activation, or "" when it is not worth a line. Shared with the
// REPLAY narrator (X2AccessReplayNarration), which has no event to hand it and must reach the same
// words from a history frame — so everything here is derived from the context and the history,
// never from the event's payload.
//
// bLive is true on the event path and false on the replay path. They differ in exactly one thing,
// the Interrupt pass. A replay walks every frame and meets the Resume state of an interrupted
// ability, which carries the result, so it skips the Interrupt frame. A live listener meets the
// Interrupt state FIRST, and that is the state that owns the visualization block; the Resume state
// owns none and its block-start window never comes (read from the visualization builder, not yet
// confirmed by a live run). So live, the Interrupt pass of a chain's first state speaks, and takes
// its hit result from the last state of the chain.
static function string BuildAbilityLine(XComGameState_Ability AbilityState, XComGameStateContext_Ability AbilityContext,
	optional bool bLive)
{
	local XComGameState_Unit SourceUnit, TargetUnit, MultiUnit;
	local X2AbilityTemplate AbilityTemplate;
	local XComGameStateContext_Ability Resolved;
	local XComGameState ChainEnd;
	local string Line, AbilityName, Targets;
	local bool bRolls, bAnyNarratable, bDetonated;
	local int i;

	if (AbilityState == none || AbilityContext == none)
		return "";

	Resolved = AbilityContext;
	if (AbilityContext.InterruptionStatus == eInterruptionStatus_Interrupt)
	{
		if (!bLive || AbilityContext.InterruptionHistoryIndex != -1)
			return "";

		ChainEnd = AbilityContext.GetLastStateInInterruptChain();
		if (ChainEnd != none)
			Resolved = XComGameStateContext_Ability(ChainEnd.GetContext());

		// The chain has not resolved (no state after the interruption): the hit result would be the
		// context's empty default, which reads as a hit. Say nothing rather than the wrong thing.
		if (Resolved == none || Resolved.InterruptionStatus == eInterruptionStatus_Interrupt)
			return "";
	}

	AbilityTemplate = AbilityState.GetMyTemplate();
	if (AbilityTemplate == none || AbilityTemplate.bIsPassive)
		return "";

	// Movement belongs to the tile cursor, which already speaks the destination.
	if (AbilityTemplate.Hostility == eHostility_Movement)
		return "";

	// The rest of the ability system fires constantly for bookkeeping the player is shown nothing
	// about. An ability is worth a line when it is an attack, or when the player pressed a key to
	// use it.
	if (AbilityTemplate.Hostility != eHostility_Offensive && !AbilityState.IsAbilityInputTriggered())
		return "";

	SourceUnit = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(AbilityContext.InputContext.SourceObject.ObjectID));
	if (SourceUnit == none)
		return "";

	TargetUnit = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(AbilityContext.InputContext.PrimaryTarget.ObjectID));

	// A burst (flamethrower, grenade, cone) has no primary target: its victims are the multi targets.
	bAnyNarratable = IsNarratable(SourceUnit) || IsNarratable(TargetUnit);
	for (i = 0; i < AbilityContext.InputContext.MultiTargets.Length && !bAnyNarratable; i++)
	{
		MultiUnit = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(AbilityContext.InputContext.MultiTargets[i].ObjectID));
		bAnyNarratable = IsNarratable(MultiUnit);
	}
	// A Chosen's cast is framed by the game's own camera even when the Chosen stands in the fog, so
	// the player is shown it; the squad-visibility test alone dropped the Warlock's Spectral Army.
	if (!bAnyNarratable && FramesHiddenSource(SourceUnit, AbilityTemplate))
		bAnyNarratable = true;
	if (!bAnyNarratable)
		return "";

	// An ability with no localized name is one the game never names to anyone — the Chosen's
	// ChosenActivation / ChosenEngaged fire as "offensive" on every reveal — so it gets no line.
	// Its template name would be an internal identifier read aloud, in English, to every player.
	// The death explosions (generic, the spectral zombie's, the Purifier's) are the exception: the game draws the blast and its damage numbers
	// over everyone it hits, so they are named by the vocab word for what is drawn.
	AbilityName = AbilityTemplate.LocFriendlyName;
	if (AbilityName == "" && (AbilityTemplate.DataName == 'DeathExplosion' || AbilityTemplate.DataName == 'PsiDeathExplosion'
		|| AbilityTemplate.DataName == 'PurifierDeathExplosion'))
		AbilityName = class'X2AccessVocab'.default.AbilityExplosion;
	// The second stage of a two-turn attack has no name of its own: it takes its first stage's, and the
	// line says it went off (NS-137).
	if (AbilityName == "")
	{
		AbilityName = class'X2AccessPendingBlast'.static.StageOneName(SourceUnit, AbilityTemplate);
		bDetonated = AbilityName != "";
	}
	if (AbilityName == "")
		return "";

	bRolls = RollsToHit(AbilityTemplate);

	// First stage of a two-turn attack that leaves a warning zone (the self-destruct triggers have no
	// delayed effect and keep their own lines; the Wrath Cannon draws no zone and keeps the plain line).
	if (AbilityTemplate.TwoTurnAttackAbility != '' && AbilityTemplate.TwoTurnAttackAbility != 'TriggerSelfDestruct'
		&& AbilityTemplate.TwoTurnAttackAbility != 'TriggerPsiSelfDestruct'
		&& AbilityContext.InputContext.TargetLocations.Length > 0
		&& AbilityTemplate.DataName != 'WrathCannonStage1')
		return BuildPendingLine(SourceUnit, AbilityName, AbilityContext, Resolved);

	Line = UnitName(SourceUnit) $ ": " $ AbilityName;
	if (bDetonated)
		Line @= class'X2AccessVocab'.default.PendingBlastDone;

	if (TargetUnit != none && TargetUnit.ObjectID != SourceUnit.ObjectID)
		Line = Line @ class'X2AccessVocab'.static.FillS(
			class'X2AccessVocab'.default.AbilityAtTarget, UnitName(TargetUnit));

	// Only abilities that actually roll get a result word. Grenades, heals and overwatch use the
	// DeadEye calc and always "hit"; saying so would be noise a sighted player is not shown either.
	// A burst has no primary roll (its result would be the empty default, which reads as a hit),
	// so its words are spoken per victim.
	if (bRolls && TargetUnit != none && TargetUnit.ObjectID != SourceUnit.ObjectID)
		class'X2AccessHelper'.static.AppendComma(Line, HitResultWord(Resolved.ResultContext.HitResult));

	// One "at" clause: a primary target already made it, so victims are appended only for a burst.
	// A self-targeted burst (the death explosions: SelfTarget style, blast centred on the body) has
	// the caster as its primary target, so that is not "a primary target" for this purpose either.
	if (TargetUnit == none || TargetUnit.ObjectID == SourceUnit.ObjectID)
		Targets = MultiTargetNames(AbilityContext, Resolved, SourceUnit, bRolls);
	if (Targets != "")
		Line = Line @ class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.AbilityAtTarget, Targets);

	if (!class'X2AccessHelper'.static.EndsPhrase(Line))
		Line $= ".";
	return Line;
}

// The cast line of a two-turn attack's first stage (NS-137): the area is marked, not yet hit.
// "Codex: Psionic Bomb will detonate. Sergeant Karlsen, Sergeant Thompson in the zone." The game draws
// a warning on the ground and no turn count, so none is spoken. Victims are the stage-one multi
// targets, named by the burst rules.
static function string BuildPendingLine(XComGameState_Unit SourceUnit, string AbilityName,
	XComGameStateContext_Ability AbilityContext, XComGameStateContext_Ability Resolved)
{
	local string Line, Targets;

	Line = UnitName(SourceUnit) $ ": " $ AbilityName @ class'X2AccessVocab'.default.PendingBlast;
	if (!class'X2AccessHelper'.static.EndsPhrase(Line))
		Line $= ".";
	Targets = MultiTargetNames(AbilityContext, Resolved, SourceUnit, false);
	if (Targets != "")
	{
		Line @= class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.PendingBlastHolds, Targets);
		if (!class'X2AccessHelper'.static.EndsPhrase(Line))
			Line $= ".";
	}
	return Line;
}

// True when the game frames this cast with its camera although the caster is not visible to the
// squad: the template says so (bFrameEvenWhenUnitIsHidden: the self-destruct trigger and its
// explosion), or the caster is a Chosen with a cinescript camera for the ability (Spectral Army).
static function bool FramesHiddenSource(XComGameState_Unit SourceUnit, X2AbilityTemplate AbilityTemplate)
{
	if (SourceUnit == none || AbilityTemplate == none)
		return false;
	if (AbilityTemplate.bFrameEvenWhenUnitIsHidden)
		return true;

	return SourceUnit.IsChosen() && AbilityTemplate.CinescriptCameraType != "";
}

// The victims of a burst, each under the name the other lines use, and each with its own result word
// when the ability rolls. Fog parity: a unit the squad cannot see is left out, unless the squad's
// own unit caused it, because the game shows the player what their own attack did. The source unit
// is never its own victim.
static function string MultiTargetNames(XComGameStateContext_Ability InputOwner, XComGameStateContext_Ability ResultOwner,
	XComGameState_Unit SourceUnit, bool bRolls)
{
	local XComGameState_Unit Victim;
	local string Result, Part;
	local bool bOurs;
	local int i, Named, Skipped;

	bOurs = SourceUnit.IsFriendlyToLocalPlayer();

	for (i = 0; i < InputOwner.InputContext.MultiTargets.Length; i++)
	{
		Victim = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(InputOwner.InputContext.MultiTargets[i].ObjectID));
		if (Victim == none || Victim.ObjectID == SourceUnit.ObjectID)
			continue;
		// A victim the blast killed is no longer visible NOW, which is why a death explosion dropped
		// the civilians and zombies it killed. The damage narrator's own test decides instead: whoever
		// it speaks a damage line for is named here too (NS-136).
		if (!bOurs && !IsNarratable(Victim) && BuildDamageLine(Victim, ResultOwner, true) == "")
			continue;

		Part = UnitName(Victim);
		if (Part == "")
			continue;

		// A long list is cut after the first few: the damage lines after it name everyone, this one
		// only says who the blast was meant for, and says how many more it left out.
		Named++;
		if (Named > MULTI_NAMES_MAX)
		{
			Skipped++;
			continue;
		}
		// The result word is a clause of its own ("ADVENT Purifier, Hit"), and with result words the
		// victims are separated by semicolons so a list of several still reads victim by victim.
		if (bRolls && i < ResultOwner.ResultContext.MultiTargetHitResults.Length)
		{
			class'X2AccessHelper'.static.AppendComma(Part,
				HitResultWord(ResultOwner.ResultContext.MultiTargetHitResults[i]));
			class'X2AccessHelper'.static.AppendJoined(Result, Part, "; ");
		}
		else
			class'X2AccessHelper'.static.AppendComma(Result, Part);
	}

	if (Skipped > 0)
		class'X2AccessHelper'.static.AppendJoined(Result,
			class'X2AccessVocab'.static.Fill1(class'X2AccessVocab'.default.AndMoreTargets, Skipped),
			bRolls ? "; " : ", ");

	return Result;
}

// ---------------------------------------------------------------------------
// Damage
// ---------------------------------------------------------------------------

static function EventListenerReturn OnUnitTakeEffectDamage(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	if (GameState == none)
		return ELR_NoInterrupt;

	NarrateDamageOnce(XComGameState_Unit(EventData), GameState);

	return ELR_NoInterrupt;
}

// ONE damage line per (unit, game state), and only REMEMBERED state can enforce that, which is the
// whole reason the memo exists. XComGameState_Unit.TakeDamage appends exactly one DamageResults
// entry and fires exactly one 'UnitTakeEffectDamage' (:5844, :5874), so a grenade that lands as
// three entries against one unit delivers three events, and every window we listen in delivers the
// whole set again. Every argument this function receives is identical on all of those passes, so
// BuildDamageLine, a pure function of (unit, context), would re-sum the same totals into the same
// sentence each time. Nothing stateless can pick one of N indistinguishable calls: in particular a
// "was I handed the LAST entry?" test is true on all of them and so selects none.
//
// Claiming BEFORE building is deliberate. The answer cannot differ between the passes, so a claim
// means "this pair is decided" whether that decision turned out to be a line or silence.
//
// Shared by the damage event and the death event: a death that is delivered first must still speak
// the damage that caused it ahead of the kill, and the claim keeps the later delivery silent.
//
// ⛔ The unit the event hands us is NOT the unit as this state left it. A deferred event holds its
// state object by ObjectID and resolves it to the MOST CURRENT version whenever it is used
// (X2EventManager.EventObjectRef), and visualization runs behind submission. Two overwatch shots on
// one moving Faceless are two states submitted back to back, so by the first shot's block the event
// already hands over the version both shots had hit: its last DamageResults entry was the SECOND
// shot, and the line for the first shot was the second shot's number with the dead unit's tail
// (live 2026-11-03: "Faceless, 5 damage." twice, one hit lost). So the unit is re-read as of the
// delivered state (FrameVersion), the hit is found by its own context anywhere in the array
// (FindDamageGroup), and the claim names the HIT: the delivered state and the index of the hit's
// last entry. That still dedupes the block-start and block-complete deliveries of one hit,
// because both find the same entries.
static function NarrateDamageOnce(XComGameState_Unit Unit, XComGameState GameState)
{
	local XComGameState_Unit Frame;
	local XComGameStateContext Context;
	local string Line;
	local int First, Last;

	if (Unit == none || GameState == none)
		return;
	Context = GameState.GetContext();
	if (Context == none)
		return;

	Frame = FrameVersion(Unit, GameState);
	if (!FindDamageGroup(Frame, Context, First, Last))
	{
		// The frame version can predate the entry only if the state never wrote the unit, which
		// a damaging state always does; the current version is the last place to look.
		if (Frame == Unit || !FindDamageGroup(Unit, Context, First, Last))
			return;
		Frame = Unit;
	}

	// The delivered state IS the hit's state (its context is the one the entries were found by), so
	// its frame is the hit's frame.
	DetectHistoryRewind();
	if (!ClaimDamageNarration(GameState.HistoryIndex, Unit.ObjectID, Last))
		return;

	Line = BuildDamageLine(Frame, Context, true);
	if (Line != "")
	{
		// Cause before consequence even when the action's own window never arrived.
		if (NarrateAbilityOnce(GameState, none) == 3)
			SpeakRelaxedCause(GameState);
		// A blast of an explosive object that a shot (or anything but the fuse) destroyed: say it
		// exploded once, ahead of its first victim's damage line (NS-135).
		class'X2AccessExplosives'.static.SpeakBlastOfState(GameState);
		class'X2AccessNarrator'.static.Combat(Line);
	}
}

// True the first time this unit is claimed within this game state, false on every later pass.
//
// ⛔ The key is (state, unit) and never the TEXT, which is exactly what makes it safe where a text
// dedup is not: two different ADVENT Troopers produce byte-identical lines and BOTH must be spoken,
// and they are told apart here because their ObjectIDs differ. The same unit hit again later in the
// mission is a different game state and claims afresh.
//
// A SET rather than one last-claimed slot, because nothing promises the deferred queue hands a
// state's events to us grouped by unit or by window. A delivery order of A, B, A (or the same state
// arriving at block start and again at block complete with other states between) is enough to defeat
// a single slot: B evicts A's claim, and A's second event then reads as a first one and speaks the
// duplicate this function exists to stop. The set is bounded (DAMAGE_MEMO_MAX, oldest dropped).
//
// Pipes on BOTH sides of every key, so the accumulated set cannot answer a search for a key it only
// contains part of: each key both opens and closes with the delimiter.
//
// A mid-mission load restores HistoryIndex WITH the save while this memo lives on the CDO for the
// whole process, so a reloaded action would meet its own old claim and lose its damage line; the
// rewind check (DetectHistoryRewind, which clears this set too) runs ahead of every claim for that.
//
// HitIndex, when given, is the index of the hit's last DamageResults entry (NarrateDamageOnce): the
// identity of one hit on one unit, which two shots in one burst of reaction fire never share. A
// death claim passes none and its key carries no index, so the two key shapes never meet.
static function bool ClaimDamageNarration(int HistoryIndex, int UnitID, optional int HitIndex = -1)
{
	local string Key;
	local int At;

	// Pipes on both sides of every key, so the accumulated set cannot answer a search for a key it
	// only contains part of; consecutive keys share the pipe between them.
	Key = "|" $ string(HistoryIndex) $ ":" $ string(UnitID);
	if (HitIndex >= 0)
		Key = Key $ "#" $ string(HitIndex);
	Key = Key $ "|";
	if (InStr(default.NarratedDamageUnits, Key) != INDEX_NONE)
		return false;

	if (default.NarratedDamageUnits == "")
		default.NarratedDamageUnits = "|";
	default.NarratedDamageUnits = default.NarratedDamageUnits $ Mid(Key, 1);

	if (Len(default.NarratedDamageUnits) > DAMAGE_MEMO_MAX)
	{
		At = InStr(Mid(default.NarratedDamageUnits, 1), "|");
		Key = Left(default.NarratedDamageUnits, At + 2);
		`log("X2Access: damage memo full - evicting oldest claim" @ Key, , 'X2Access');
		default.NarratedDamageUnits = Mid(default.NarratedDamageUnits, At + 2);
		if (Left(default.NarratedDamageUnits, 1) != "|")
			default.NarratedDamageUnits = "|" $ default.NarratedDamageUnits;
	}

	return true;
}

// The unit as the given state left it: its own version when the state wrote the unit, else the
// history's version at that frame, else the version we were handed.
static function XComGameState_Unit FrameVersion(XComGameState_Unit Unit, XComGameState GameState)
{
	local XComGameState_Unit Frame;

	if (Unit == none || GameState == none)
		return Unit;

	Frame = XComGameState_Unit(GameState.GetGameStateForObjectID(Unit.ObjectID));
	if (Frame == none && GameState.HistoryIndex >= 0)
		Frame = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(Unit.ObjectID, eReturnType_Reference, GameState.HistoryIndex));
	if (Frame == none)
		Frame = Unit;

	return Frame;
}

// The run of DamageResults entries the given context wrote: First and Last are its indices, true
// when there is one. Searched from the end, but not only AT the end: the unit can carry a later
// hit behind this one when the version is newer than the hit. One context writes one contiguous
// run (one TakeDamage call per entry, all inside that state), so the first match from the end is
// that run's last entry.
static function bool FindDamageGroup(XComGameState_Unit Unit, XComGameStateContext Context, out int First, out int Last)
{
	local int i;

	First = -1;
	Last = -1;
	if (Unit == none || Context == none)
		return false;

	for (i = Unit.DamageResults.Length - 1; i >= 0; i--)
	{
		if (Unit.DamageResults[i].Context == Context)
		{
			if (Last < 0)
				Last = i;
			First = i;
		}
		else if (Last >= 0)
			break;
	}

	return Last >= 0;
}

// True when the unit is dead in the CURRENT history and the last damage it took there (the blow
// that killed it) came from an ability one of the squad's units fired.
static function bool FatalBlowBySquad(XComGameState_Unit Unit)
{
	local XComGameState_Unit Now;

	if (Unit == none)
		return false;

	Now = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(Unit.ObjectID));
	if (Now == none || !Now.IsDead() || Now.DamageResults.Length == 0)
		return false;

	return KilledBySquad(Now, Now.DamageResults[Now.DamageResults.Length - 1].Context);
}

// True when a unit of the XCom squad could see this unit as of the frame of the given context's
// state: the game's own squad-sight test (X2TacticalVisibilityHelpers.CanSquadSeeTarget) asked of
// that history frame rather than of the present.
static function bool SquadSawAtFrame(int UnitID, XComGameStateContext Context)
{
	local XComGameStateHistory History;
	local array<StateObjectReference> Viewers;
	local StateObjectReference Viewer, XComPlayer;
	local array<X2Condition> Conditions;
	local XComGameState_Unit ViewerUnit;
	local int Frame;

	if (Context == none || Context.AssociatedState == none)
		return false;
	Frame = Context.AssociatedState.HistoryIndex;
	if (Frame < 0)
		return false;

	History = `XCOMHISTORY;
	XComPlayer = class'X2TacticalVisibilityHelpers'.static.GetPlayerFromTeamEnum(eTeam_XCom);
	Conditions.AddItem(class'X2TacticalVisibilityHelpers'.default.GameplayVisibilityCondition);

	class'X2TacticalVisibilityHelpers'.static.GetVisibilityMgr().GetAllViewersOfTarget(
		UnitID, Viewers, class'XComGameState_Unit', Frame, Conditions);

	foreach Viewers(Viewer)
	{
		ViewerUnit = XComGameState_Unit(History.GetGameStateForObjectID(Viewer.ObjectID, , Frame));
		if (ViewerUnit != none && ViewerUnit.ControllingPlayer.ObjectID == XComPlayer.ObjectID)
			return true;
	}
	return false;
}

// What one unit took from ONE game state, or "" when that state did nothing to it. Shared with the
// replay narrator, which passes the unit version carried by the frame it is describing. The live
// path passes the version as of the hit (FrameVersion) and bJudgeNow, because the visibility test
// is a NOW test: a unit alive at the first of two shots and killed by the second is out of sight by
// the time the first shot's block runs, and its first hit must still be spoken.
static function string BuildDamageLine(XComGameState_Unit Unit, XComGameStateContext Context, optional bool bJudgeNow)
{
	local int i, First, Last, Damage, Blocked, Shielded;
	local string Line;

	if (Unit == none || Context == none)
		return "";
	// A unit stops being visible the moment it dies, so IsNarratable is false for exactly the hit
	// that killed it and the damage line vanished from every killing shot. The same parity rule as
	// NarrateDeath: what the squad's own attack did is shown to the player whatever is still in sight.
	//
	// Live (bJudgeNow) the visibility test is a NOW test on a hit that may be seconds old, so an
	// unseen unit passes on two other grounds only: the squad saw it at THIS hit's frame, or this hit
	// is the squad's and the blow that has killed it since is the squad's too. A squad grenade
	// splashing a fogged unit that something else then kills says nothing.
	if (bJudgeNow)
	{
		if (!IsNarratable(Unit)
			&& !SquadSawAtFrame(Unit.ObjectID, Context)
			&& !(KilledBySquad(Unit, Context) && FatalBlowBySquad(Unit)))
			return "";
	}
	else if (!IsNarratable(Unit) && !(Unit.IsDead() && KilledBySquad(Unit, Context)))
		return "";

	// DamageResults accumulates across the whole mission, so "the last entry" is not necessarily
	// this hit. The game stamps every entry with the context that caused it (XComGameState_Unit
	// .TakeEffectDamage), which is what makes summing this state's entries exact — and summing
	// matters: one grenade can land as several entries against the same unit.
	//
	// ⚠ Summing fixes what a line SAYS, never how many times it is said. Those same several entries
	// are several events, and each of them re-sums this identical total; the COUNT is a separate
	// bug with a separate fix, and it lives in OnUnitTakeEffectDamage's ClaimDamageNarration. The
	// replay narrator needs no such guard — it visits each unit of a frame once by construction.
	// The run is found by its context, not assumed to be the tail (FindDamageGroup): the live path
	// can hold a version that carries a later hit behind this one.
	if (!FindDamageGroup(Unit, Context, First, Last))
		return "";
	for (i = First; i <= Last; i++)
	{
		Damage += Unit.DamageResults[i].DamageAmount;
		Blocked += Unit.DamageResults[i].MitigationAmount;
		Shielded += Unit.DamageResults[i].ShieldHP;
	}

	if (Damage == 0 && Blocked == 0 && Shielded == 0)
		return "";

	Line = UnitName(Unit);

	if (Damage > 0)
		class'X2AccessHelper'.static.AppendComma(Line, class'X2AccessVocab'.static.Fill1(
			class'X2AccessVocab'.default.DamageDealt, Damage));
	if (Shielded > 0)
		class'X2AccessHelper'.static.AppendComma(Line, class'X2AccessVocab'.static.Fill1(
			class'X2AccessVocab'.default.ShieldAbsorbs, Shielded));
	if (Blocked > 0)
		class'X2AccessHelper'.static.AppendComma(Line, class'X2AccessVocab'.static.Fill1(
			class'X2AccessVocab'.default.ArmorBlocks, Blocked));

	// The health tail is what the unit flag shows a sighted player, and it is the number that
	// decides the next move — without it "5 damage" says nothing about whether the target is dead.
	if (Unit.IsAlive())
	{
		class'X2AccessHelper'.static.AppendComma(Line, class'X2AccessVocab'.static.Fill2(
			class'X2AccessVocab'.default.TargetHealth,
			int(Unit.GetCurrentStat(eStat_HP)), int(Unit.GetMaxStat(eStat_HP))));
	}

	if (!class'X2AccessHelper'.static.EndsPhrase(Line))
		Line $= ".";
	return Line;
}

static function EventListenerReturn OnShieldsExpended(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local XComGameState_Unit Unit;

	Unit = XComGameState_Unit(EventData);
	if (!IsNarratable(Unit))
		return ELR_NoInterrupt;

	// Cause before consequence, as the damage handler does it: the action line first if it has not
	// been spoken yet.
	if (GameState != none && NarrateAbilityOnce(GameState, none) == 3)
		SpeakRelaxedCause(GameState);

	class'X2AccessNarrator'.static.Combat(class'X2AccessVocab'.static.FillS(
		class'X2AccessVocab'.default.NoShieldLeft, UnitName(Unit)));

	return ELR_NoInterrupt;
}

// ---------------------------------------------------------------------------
// Destroyed cover
// ---------------------------------------------------------------------------

// A frame that carries environment damage (XComGameState_EnvironmentDamage is added by
// X2Effect_ApplyWeaponDamage for every shot and blast that touches the world).
static function bool FrameDamagesWorld(XComGameState GameState)
{
	local XComGameState_EnvironmentDamage Damage;

	if (GameState == none)
		return false;
	foreach GameState.IterateByClassType(class'XComGameState_EnvironmentDamage', Damage)
	{
		if (Damage.DamageAmount > 0)
			return true;
	}
	return false;
}

// The cover flags of one tile, 0 for none.
static function int TileCoverFlags(TTile Tile)
{
	local vector TilePos;
	local int Flags;

	TilePos = `XWORLD.GetPositionFromTileCoordinates(Tile);
	class'X2AccessTileReader'.static.DescribeCoverEdges(TilePos, false, Flags);
	return Flags;
}

// A unit's cover as the cover flags of its own tile, 0 for none.
static function int UnitCoverFlags(XComGameState_Unit Unit)
{
	return TileCoverFlags(Unit.TileLocation);
}

// Block START: remember every standing unit's cover AND its tile, and the cover of every tile the
// world damage names, only for a state that damages the world. The tile is kept because the
// history can run ahead of the visualization: a unit that WALKED between the snapshot and the
// check stands on other ground, and that unit's new cover is not destroyed cover (the 2026-11-06
// sweep named an ADVENT Trooper after enemy shots, each time one that had just moved).
static function TakeCoverSnapshot(XComGameState GameState)
{
	local XComGameState_Unit Unit;
	local XComGameState_EnvironmentDamage Damage;
	local string Entries;
	local int i, Tiles, Destroyed;

	if (!FrameDamagesWorld(GameState))
		return;

	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Unit', Unit)
	{
		if (Unit.IsDead() || Unit.bRemovedFromPlay)
			continue;
		Entries $= string(Unit.ObjectID) $ "=" $ string(UnitCoverFlags(Unit)) $ "~" $ string(Unit.TileLocation.X)
			$ "~" $ string(Unit.TileLocation.Y) $ "~" $ string(Unit.TileLocation.Z) $ ";";
	}

	// The tiles the blast or shot names (empty for a plain weapon hit, which damages by location).
	// A dead unit's own tile is among them, which is how a grenade that kills a trooper on low cover
	// still reports the cover it took.
	foreach GameState.IterateByClassType(class'XComGameState_EnvironmentDamage', Damage)
	{
		Destroyed += Damage.DestroyedActors.Length;
		for (i = 0; i < Damage.DamageTiles.Length && Tiles < 80; i++)
		{
			Entries $= "t~" $ string(Damage.DamageTiles[i].X) $ "~" $ string(Damage.DamageTiles[i].Y) $ "~"
				$ string(Damage.DamageTiles[i].Z) $ "=" $ string(TileCoverFlags(Damage.DamageTiles[i])) $ ";";
			Tiles++;
		}
	}
	Entries $= "d~" $ string(Destroyed) $ "=0;";
	default.CoverBefore = "|" $ string(GameState.HistoryIndex) $ "|" $ Entries;
	`log("X2Access: cover snapshot frame" @ GameState.HistoryIndex @ "damage tiles" @ Tiles
		@ "destroyed actors" @ Destroyed, , 'X2Access');
}

// The ONE wording, for the live path and the replay: "Cover destroyed near Sgt. Hughes, ADVENT
// Trooper." Names is already joined; "" says nothing.
static function string BuildCoverLossLine(string Names)
{
	if (Names == "")
		return "";
	return class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.CoverDestroyed, Names);
}

// Reads the snapshot against the world NOW: the names of the standing units that stayed on their
// tile and lost cover (limited to what the player can see), plus the counts the callers log and
// decide on. TilesCovered is how many damaged tiles had cover at the snapshot, StateDestroyed how
// many destructible actors the damage state listed as destroyed. Pure read, safe to repeat.
static function string EvaluateCover(string Before, out int TilesLost, out int TilesCovered, out int StateDestroyed, out int Skipped)
{
	local XComGameState_Unit Unit;
	local array<string> Parts, Pair, Vals;
	local string Names;
	local int i, Old, Now;
	local TTile Tile;

	TilesLost = 0;
	TilesCovered = 0;
	StateDestroyed = 0;
	Skipped = 0;
	ParseStringIntoArray(Before, Parts, ";", true);
	for (i = 0; i < Parts.Length; i++)
	{
		ParseStringIntoArray(Parts[i], Pair, "=", true);
		if (Pair.Length != 2)
			continue;

		if (Left(Pair[0], 2) == "d~")
		{
			StateDestroyed = int(Mid(Pair[0], 2));
			continue;
		}
		if (Left(Pair[0], 2) == "t~")
		{
			ParseStringIntoArray(Pair[0], Vals, "~", true);
			if (Vals.Length != 4)
				continue;
			Tile.X = int(Vals[1]);
			Tile.Y = int(Vals[2]);
			Tile.Z = int(Vals[3]);
			Old = int(Pair[1]);
			if (Old != 0)
				TilesCovered++;
			Now = TileCoverFlags(Tile);
			if ((Old & ~Now) != 0)
				TilesLost++;
			continue;
		}

		ParseStringIntoArray(Pair[1], Vals, "~", true);
		if (Vals.Length != 4)
			continue;
		Unit = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(int(Pair[0])));
		if (Unit == none || Unit.IsDead() || Unit.bRemovedFromPlay || !IsNarratable(Unit))
			continue;
		if (Unit.TileLocation.X != int(Vals[1]) || Unit.TileLocation.Y != int(Vals[2])
			|| Unit.TileLocation.Z != int(Vals[3]))
		{
			Skipped++;
			continue;
		}
		Old = int(Vals[0]);
		Now = UnitCoverFlags(Unit);
		if ((Old & ~Now) == 0)
			continue;
		`log("X2Access: cover lost by unit" @ Unit.ObjectID @ "flags" @ Old @ "to" @ Now, , 'X2Access');
		class'X2AccessHelper'.static.AppendJoined(Names, UnitName(Unit), ", ");
	}
	return Names;
}

// The line for an evaluation: unit names when a standing unit lost cover, else the nameless line
// when a damaged tile did (the unit on it died, or nobody stood there), else nothing.
static function string CoverLineFor(string Names, int TilesLost)
{
	local string Line;

	Line = BuildCoverLossLine(Names);
	if (Line == "" && TilesLost > 0)
		Line = class'X2AccessVocab'.default.CoverDestroyedHere;
	return Line;
}

// Block COMPLETE: evaluate the snapshot once, at most one line per action. The snapshot is claimed
// (cleared) whether or not anything changed. The 2026-11-06 grenade read 0 tiles lost at this
// moment although the damage named 36 tiles, so when the tile flags show nothing yet but the
// damage state lists destroyed actors beside a tile that had cover, the verdict is handed to
// X2AccessCoverWatch, which re-reads the tiles for up to 2 s and then falls back to the state.
static function CoverCheckOnce(XComGameState GameState)
{
	local string Prefix, Before, Names, Line;
	local int TilesLost, TilesCovered, StateDestroyed, Skipped;

	if (GameState == none || default.CoverBefore == "")
		return;
	Prefix = "|" $ string(GameState.HistoryIndex) $ "|";
	if (Left(default.CoverBefore, Len(Prefix)) != Prefix)
		return;
	Before = Mid(default.CoverBefore, Len(Prefix));
	default.CoverBefore = "";

	Names = EvaluateCover(Before, TilesLost, TilesCovered, StateDestroyed, Skipped);
	`log("X2Access: cover check frame" @ GameState.HistoryIndex @ "unit names" @ Len(Names)
		@ "moved and skipped" @ Skipped @ "tiles that lost cover" @ TilesLost
		@ "covered tiles" @ TilesCovered @ "destroyed actors" @ StateDestroyed, , 'X2Access');

	Line = CoverLineFor(Names, TilesLost);
	if (Line != "")
	{
		class'X2AccessNarrator'.static.Combat(Line);
		return;
	}
	if (StateDestroyed > 0 && TilesCovered > 0)
		class'X2AccessCoverWatch'.static.Arm(Before, GameState.HistoryIndex);
}

// One poll of the watcher: 1 when it is finished (spoke, or gave up at the last poll), else 0. On
// the last poll the state decides: destructibles were destroyed beside a tile that had cover, so
// cover is reported destroyed even though the tile flags never changed.
static function int CoverRecheck(string Before, int Frame, int Poll, bool bLast)
{
	local string Names, Line;
	local int TilesLost, TilesCovered, StateDestroyed, Skipped;

	Names = EvaluateCover(Before, TilesLost, TilesCovered, StateDestroyed, Skipped);
	Line = CoverLineFor(Names, TilesLost);
	`log("X2Access: cover recheck frame" @ Frame @ "poll" @ Poll @ "unit names" @ Len(Names)
		@ "tiles that lost cover" @ TilesLost, , 'X2Access');
	if (Line == "" && bLast)
	{
		Line = class'X2AccessVocab'.default.CoverDestroyedHere;
		`log("X2Access: cover line from damage state frame" @ Frame @ "destroyed actors" @ StateDestroyed
			@ "covered tiles" @ TilesCovered, , 'X2Access');
	}
	if (Line == "")
		return 0;
	class'X2AccessNarrator'.static.Combat(Line);
	return 1;
}

static function EventListenerReturn OnAbilityCoverCheck(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	CoverCheckOnce(GameState);

	return ELR_NoInterrupt;
}

// ---------------------------------------------------------------------------
// Fire left on the ground
// ---------------------------------------------------------------------------

static function EventListenerReturn OnAbilityFireCheck(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	FireLineOnce(GameState);

	return ELR_NoInterrupt;
}

// One line per ability that started a fire: "Fire on 6 tiles, around Sergeant Tatyana Smirnova", the
// fire the map now draws. The source of truth is the world-effect tile data the ability's own state
// CREATED (X2Effect_ApplyFireToWorld.SharedApplyFireToTiles calls CreateNewStateObject for the new
// fire), the same objects the object scanner's hazards ring reads, so a miss that still lit the
// ground (the Purifier's flamethrower) counts. A state object that has an earlier version is an
// UPDATE of fire already burning (a spread or a tick) and is skipped, so only what this ability lit is
// counted. Fog parity: a tile the squad does not see now is not drawn, so it is not counted.
// Where: a unit standing within FIRE_NEAR_TILES of the middle of the fire, else the offset from the
// selected soldier, the same words every other place line uses.
static function FireLineOnce(XComGameState GameState)
{
	local XComGameStateContext_Ability AbilityContext;
	local XComGameState_WorldEffectTileData Data;
	local XComGameState_Unit Unit, Nearest, Active;
	local XComWorldData WorldData;
	local FOWTileStatus FOW;
	local byte GameplayFlags;
	local TTile T, FireMid;
	local string Line, Where;
	local int i, NTiles, SumX, SumY, DX, DY, DZ, Dist, Best;

	if (GameState == none)
		return;
	AbilityContext = XComGameStateContext_Ability(GameState.GetContext());
	if (AbilityContext == none)
		return;

	WorldData = `XWORLD;
	foreach GameState.IterateByClassType(class'XComGameState_WorldEffectTileData', Data)
	{
		if (Data.WorldEffectClassName != 'X2Effect_ApplyFireToWorld')
			continue;
		if (`XCOMHISTORY.GetPreviousGameStateForObject(Data) != none)
			continue;

		for (i = 0; i < Data.StoredTileData.Length; i++)
		{
			if (Data.StoredTileData[i].Data.NumTurns <= 0)
				continue;
			T = Data.StoredTileData[i].Tile;
			WorldData.GetTileFOWValue(T, FOW, GameplayFlags);
			if (FOW != eFOWTileStatus_Seen)
				continue;

			if (NTiles == 0)
				FireMid = T;
			SumX += T.X;
			SumY += T.Y;
			NTiles++;
		}
	}

	if (NTiles == 0)
		return;

	DetectHistoryRewind();
	if (!ClaimDamageNarration(GameState.HistoryIndex, FIRE_CLAIM_UNIT))
		return;

	FireMid.X = SumX / NTiles;
	FireMid.Y = SumY / NTiles;

	Best = FIRE_NEAR_TILES + 1;
	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Unit', Unit)
	{
		if (Unit.IsDead() || Unit.bRemovedFromPlay || !IsNarratable(Unit))
			continue;
		DX = Abs(Unit.TileLocation.X - FireMid.X);
		DY = Abs(Unit.TileLocation.Y - FireMid.Y);
		DZ = Abs(Unit.TileLocation.Z - FireMid.Z);
		if (DZ > 1)
			continue;
		Dist = Max(DX, DY);
		if (Dist < Best)
		{
			Best = Dist;
			Nearest = Unit;
		}
	}

	if (Nearest != none)
		Where = class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.FireAround, UnitName(Nearest));
	else
	{
		Active = class'X2AccessTileReader'.static.ActiveUnitState();
		if (Active != none)
			Where = class'X2AccessTileReader'.static.OffsetWords(Active.TileLocation, FireMid);
	}

	Line = class'X2AccessVocab'.static.Count(NTiles, class'X2AccessVocab'.default.FireTiles_One,
		class'X2AccessVocab'.default.FireTiles_Few, class'X2AccessVocab'.default.FireTiles_Many);
	class'X2AccessHelper'.static.AppendComma(Line, Where);
	if (!class'X2AccessHelper'.static.EndsPhrase(Line))
		Line $= ".";
	class'X2AccessNarrator'.static.Combat(Line);
}

// The replay's version: world data is not in the frame, so there is no before and after. A frame
// that destroyed something (the damage state lists the destroyed actors) names the standing units
// within one tile of the damage, through the same builder and wording.
static function string CoverLossNamesAtFrame(XComGameState GameState, int Frame)
{
	local XComGameStateHistory History;
	local XComGameState_EnvironmentDamage Damage;
	local XComGameState_Unit Unit, Then;
	local string Names;
	local int i;
	local bool bNear;

	History = `XCOMHISTORY;
	foreach GameState.IterateByClassType(class'XComGameState_EnvironmentDamage', Damage)
	{
		if (Damage.DestroyedActors.Length == 0)
			continue;
		foreach History.IterateByClassType(class'XComGameState_Unit', Unit)
		{
			Then = XComGameState_Unit(History.GetGameStateForObjectID(Unit.ObjectID, , Frame));
			if (Then == none || Then.IsDead() || Then.bRemovedFromPlay || !IsNarratable(Then))
				continue;
			bNear = false;
			for (i = 0; i < Damage.DamageTiles.Length && !bNear; i++)
			{
				bNear = Abs(Damage.DamageTiles[i].X - Then.TileLocation.X) <= 1
					&& Abs(Damage.DamageTiles[i].Y - Then.TileLocation.Y) <= 1
					&& Abs(Damage.DamageTiles[i].Z - Then.TileLocation.Z) <= 1;
			}
			if (bNear)
				class'X2AccessHelper'.static.AppendJoined(Names, UnitName(Then), ", ");
		}
	}
	return Names;
}

// ---------------------------------------------------------------------------
// Deaths
// ---------------------------------------------------------------------------

static function EventListenerReturn OnUnitDied(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local XComGameState_Unit Unit;

	if (GameState == none)
		return ELR_NoInterrupt;

	Unit = XComGameState_Unit(EventData);
	if (Unit == none)
		return ELR_NoInterrupt;

	// One obituary per (state, unit), however many windows or deliveries bring the event. The death
	// is claimed under the negated id, which can never meet the same unit's damage claim.
	DetectHistoryRewind();
	if (!ClaimDamageNarration(GameState.HistoryIndex, -Unit.ObjectID))
		return ELR_NoInterrupt;

	// Damage first: the order is action, damage, killed, and a death delivered ahead of its damage
	// event must not reverse it. The damage claim makes the later delivery of the damage event silent.
	NarrateDamageOnce(Unit, GameState);

	// Cause before consequence: the third net for the action line, behind the block-start and
	// block-complete passes. A kill whose action line was declined says the minimum instead of
	// going straight to the obituary (SpeakRelaxedCause logs the reason loudly).
	if (NarrateAbilityOnce(GameState, none) == 3)
		SpeakRelaxedCause(GameState);
	NarrateDeath(Unit, GameState.GetContext(), GameState, true);

	return ELR_NoInterrupt;
}

// True when the ability that produced this context was fired by one of the squad's own units.
// The shared half of the kill-parity rule: a dead unit is no longer visible, so IsNarratable
// cannot be the test for what the squad's own shot did to it.
static function bool KilledBySquad(XComGameState_Unit Unit, XComGameStateContext Context)
{
	local XComGameStateContext_Ability AbilityContext;
	local XComGameState_Unit Killer;

	AbilityContext = XComGameStateContext_Ability(Context);
	if (AbilityContext == none)
		return false;

	Killer = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(AbilityContext.InputContext.SourceObject.ObjectID));
	return Killer != none && Killer.IsFriendlyToLocalPlayer();
}

// Announce one death on the channel it belongs on, or say nothing. Unlike the two builders above
// this one owns its push: the channel IS the decision here, and UnrealScript forbids `out bool`,
// so handing the answer back to the caller would mean an int flag pretending to be a boolean.
// Shared with the replay narrator.
static function NarrateDeath(XComGameState_Unit Unit, XComGameStateContext Context,
	XComGameState GameState, bool bCheckCurrentLoot)
{
	local bool bAnnounce;
	local string DeathText, FullNameText;

	if (Unit == none)
		return;

	bAnnounce = IsNarratable(Unit);

	// A unit stops being visible the moment it dies, which would silence the single most useful
	// line in the game. So a kill the squad CAUSED is always announced — that is parity, not a
	// leak: the game shows the player their own kill regardless of what is still in sight.
	if (!bAnnounce)
		bAnnounce = KilledBySquad(Unit, Context);

	if (!bAnnounce)
		return;

	DeathText = class'X2AccessVocab'.static.FillS(
		class'XComPresentationLayer'.default.m_strUnitDied, UnitName(Unit));

	// The game puts these very words on screen itself: a toast for an enemy (UnitDeathVisualizationWorldMessage
	// calls Presentation.Notify) and a banner for one of ours. A toast already up when the block
	// completes is spoken by the transient poll within a quarter second, so saying it here as well is
	// the doubled "Sectopod was killed!". Only the LIVE path asks: a replay shows no toast to wait for.
	// The game expands the text with the full name, which carries no rank, so both spellings are tried.
	// A toast that has not appeared yet cannot be seen; then this line speaks, and the kill is never
	// lost to the wait.
	if (bCheckCurrentLoot)
	{
		FullNameText = class'X2AccessVocab'.static.FillS(
			class'XComPresentationLayer'.default.m_strUnitDied, Unit.GetFullName());
		if (NoticeShowing(DeathText) || NoticeShowing(FullNameText)
			|| NoticeRecentlySpoken(DeathText) || NoticeRecentlySpoken(FullNameText))
		{
			`log("X2Access: death line left to the game notice for unit" @ Unit.ObjectID, , 'X2Access');
			if (!Unit.IsFriendlyToLocalPlayer())
				NarrateLootAvailable(Unit, GameState, bCheckCurrentLoot);
			return;
		}
	}

	// Losing one of your own changes what you can do next, so it is an Alert; an enemy kill is
	// Combat. Both queue in order behind the damage line that explains them.
	if (Unit.IsFriendlyToLocalPlayer())
		class'X2AccessNarrator'.static.Alert(DeathText);
	else
	{
		class'X2AccessNarrator'.static.Combat(DeathText);
		NarrateLootAvailable(Unit, GameState, bCheckCurrentLoot);
	}
}

// The transient poll calls this for every notice text it speaks. Newest last, oldest dropped.
static function RecordNoticeSpoken(string Text)
{
	local array<string> Entries;
	local string Rebuilt;
	local int i;

	if (Text == "")
		return;

	ParseStringIntoArray(default.RecentNotices, Entries, "~|~", true);
	Entries.AddItem(string(class'WorldInfo'.static.GetWorldInfo().RealTimeSeconds) $ "~:~" $ Text);
	while (Entries.Length > NOTICE_MEMO_MAX)
		Entries.Remove(0, 1);

	for (i = 0; i < Entries.Length; i++)
	{
		if (Rebuilt != "")
			Rebuilt = Rebuilt $ "~|~";
		Rebuilt = Rebuilt $ Entries[i];
	}
	default.RecentNotices = Rebuilt;
}

// Was exactly this text spoken from a game notice within NOTICE_ECHO_SECONDS? A stamp from the
// future belongs to an earlier level (real time restarts with each one) and counts for nothing.
static function bool NoticeRecentlySpoken(string Text)
{
	local array<string> Entries;
	local float Now, Stamp;
	local int i, At;

	if (Text == "" || default.RecentNotices == "")
		return false;

	Now = class'WorldInfo'.static.GetWorldInfo().RealTimeSeconds;
	ParseStringIntoArray(default.RecentNotices, Entries, "~|~", true);
	for (i = 0; i < Entries.Length; i++)
	{
		At = InStr(Entries[i], "~:~");
		if (At < 0)
			continue;
		Stamp = float(Left(Entries[i], At));
		if (Now >= Stamp && Now - Stamp <= NOTICE_ECHO_SECONDS && Mid(Entries[i], At + 3) == Text)
			return true;
	}
	return false;
}

// Is the game itself showing exactly this text as a toast or banner right now? UIEventNotices retains
// every notice it is displaying (the transient poll reads the same array): a toast keeps its words in
// DisplayString, a banner in Value.
static function bool NoticeShowing(string Text)
{
	local UIEventNotices Notices;
	local int i;

	if (Text == "")
		return false;

	Notices = UIEventNotices(`SCREENSTACK.GetFirstInstanceOf(class'UIEventNotices'));
	if (Notices == none)
		return false;

	for (i = 0; i < Notices.Notices.Length; i++)
	{
		if (Notices.Notices[i].DisplayString == Text || Notices.Notices[i].Value == Text)
			return true;
	}
	return false;
}

// The death state contains the drop only when the game created collectible items. Match the
// source ID rather than assuming every killed enemy drops loot. In live play a nearby soldier may
// collect it immediately, so check the current version before promising a pickup; a replay must
// use its visualized frame instead, since the history already contains the replay's future.
static function NarrateLootAvailable(XComGameState_Unit Unit, XComGameState GameState,
	bool bCheckCurrentLoot)
{
	local XComGameState_LootDrop Drop, CurrentDrop;

	if (GameState == none)
		return;

	foreach GameState.IterateByClassType(class'XComGameState_LootDrop', Drop)
	{
		if (Drop.LootSourceID != Unit.ObjectID || Drop.LootExpirationTurnsRemaining <= 0
			|| !Drop.HasAvailableLoot())
			continue;

		if (bCheckCurrentLoot)
		{
			CurrentDrop = XComGameState_LootDrop(`XCOMHISTORY.GetGameStateForObjectID(Drop.ObjectID));
			if (CurrentDrop == none || CurrentDrop.LootExpirationTurnsRemaining <= 0
				|| !CurrentDrop.HasAvailableLoot())
				continue;
		}

		// The countdown is the number the loot marker draws over the drop, so it rides along: the
		// line that tells a pickup from the auto-loot toast also says how long it waits.
		if (!bCheckCurrentLoot)
			CurrentDrop = Drop;
		class'X2AccessNarrator'.static.Combat(class'X2AccessVocab'.static.FillS(
			class'X2AccessVocab'.default.LootAvailableExpires,
			class'X2AccessObjectScanner'.static.TurnWords(CurrentDrop.LootExpirationTurnsRemaining)));
		return;
	}
}

// ---------------------------------------------------------------------------
// Concealment, panic, evac
// ---------------------------------------------------------------------------

static function EventListenerReturn OnSquadConcealmentBroken(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local XComGameState_Player PlayerState;

	PlayerState = XComGameState_Player(EventData);
	if (PlayerState == none || PlayerState.GetTeam() != eTeam_XCom)
		return ELR_NoInterrupt;

	class'X2AccessNarrator'.static.Alert(class'X2AccessVocab'.default.SquadConcealmentBroken);

	return ELR_NoInterrupt;
}

static function EventListenerReturn OnUnitConcealmentBroken(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local XComGameState_Unit Unit;
	local int FocusID;

	Unit = XComGameState_Unit(EventData);
	if (Unit == none || !Unit.IsFriendlyToLocalPlayer())
		return ELR_NoInterrupt;

	// A breaking squad changes EVERY unit the player controls, a GREMLIN included, and each one
	// fires this event (XComGameState_Unit.BreakConcealmentNewGameState). The game draws no flyover
	// for a cosmetic unit (BuildVisualizationForConcealmentChanged skips bIsCosmetic) and gives a
	// squad event one instigator flyover, so: no cosmetic unit, and inside a squad change only the
	// instigator. An empty name is silence too, never a line with a hole in it.
	if (!IsPlayerSoldierUnit(Unit) || UnitName(Unit) == "")
		return ELR_NoInterrupt;
	// A focus of 0 means no unit's flag flipped to name an instigator: mute nobody then.
	FocusID = ConcealmentFocusUnitID(GameState);
	if (IsSquadConcealmentChange(GameState) && FocusID != 0 && FocusID != Unit.ObjectID)
		return ELR_NoInterrupt;

	class'X2AccessNarrator'.static.Alert(class'X2AccessVocab'.static.FillS(
		class'X2AccessVocab'.default.UnitRevealed, UnitName(Unit)));

	return ELR_NoInterrupt;
}

// Not a cosmetic unit (a GREMLIN): the units the game draws a flag and a flyover for.
static function bool IsPlayerSoldierUnit(XComGameState_Unit Unit)
{
	local X2CharacterTemplate Template;

	if (Unit == none)
		return false;

	Template = Unit.GetMyTemplate();
	return Template == none || !Template.bIsCosmetic;
}

// The instigator of a concealment change, chosen the way BuildVisualizationForConcealmentChanged
// chooses it: of the units whose individual concealment flipped in this state, the first, replaced
// by any that carries a concealment-breaker reference. Cosmetic units are never the instigator.
// Returns 0 when no unit flipped.
static function int ConcealmentFocusUnitID(XComGameState GameState)
{
	local XComGameState_Unit Changed, PrevUnit;
	local int FocusID;

	if (GameState == none)
		return 0;

	foreach GameState.IterateByClassType(class'XComGameState_Unit', Changed)
	{
		if (!IsPlayerSoldierUnit(Changed))
			continue;
		PrevUnit = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(Changed.ObjectID, eReturnType_Reference, GameState.HistoryIndex - 1));
		if (PrevUnit == none || Changed.IsIndividuallyConcealed() == PrevUnit.IsIndividuallyConcealed())
			continue;

		if (FocusID == 0 || Changed.ConcealmentBrokenByUnitRef.ObjectID > 0)
			FocusID = Changed.ObjectID;
	}

	return FocusID;
}

// Concealment ENTERED. Two facts the game draws and the broken pair never covered: the HUD banner
// for the selected soldier (UITacticalHUD.RealizeConcealmentStatus: "SQUAD CONCEALED" or
// "CONCEALED"), and the "Concealed" flyover over the instigator
// (XComGameState_Unit.BuildVisualizationForConcealmentChanged).
//
// ⛔ Silent until the orientation line has been given. A mission that BEGINS concealed enters
// concealment during setup, before the HUD exists, and the orientation line already says it
// (X2AccessMissionPoll.Brief); a loaded save fires nothing at all, so the line is its only voice.
static function EventListenerReturn OnSquadConcealmentEntered(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local XComGameState_Player PlayerState;

	PlayerState = XComGameState_Player(EventData);
	if (PlayerState == none || PlayerState.GetTeam() != eTeam_XCom)
		return ELR_NoInterrupt;
	if (!class'X2AccessMissionPoll'.static.IsBriefed())
		return ELR_NoInterrupt;

	class'X2AccessNarrator'.static.Alert(SquadConcealedWord());

	return ELR_NoInterrupt;
}

static function EventListenerReturn OnUnitConcealmentEntered(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local XComGameState_Unit Unit;

	Unit = XComGameState_Unit(EventData);
	if (Unit == none || !Unit.IsFriendlyToLocalPlayer())
		return ELR_NoInterrupt;
	if (!class'X2AccessMissionPoll'.static.IsBriefed())
		return ELR_NoInterrupt;

	// A squad entering is the squad event's line. The game's own test for it
	// (BuildVisualizationForConcealmentChanged): the player's squad flag differs from its previous
	// version in this very state.
	if (IsSquadConcealmentChange(GameState))
		return ELR_NoInterrupt;

	class'X2AccessNarrator'.static.Alert(UnitConcealedLine(Unit));

	return ELR_NoInterrupt;
}

// True when this game state flips a player's squad-concealed flag either way.
static function bool IsSquadConcealmentChange(XComGameState GameState)
{
	local XComGameState_Player PlayerState, PrevPlayer;

	if (GameState == none)
		return false;

	foreach GameState.IterateByClassType(class'XComGameState_Player', PlayerState)
	{
		PrevPlayer = XComGameState_Player(`XCOMHISTORY.GetGameStateForObjectID(PlayerState.ObjectID, eReturnType_Reference, GameState.HistoryIndex - 1));
		if (PrevPlayer != none && PrevPlayer.bSquadIsConcealed != PlayerState.bSquadIsConcealed)
			return true;
	}

	return false;
}

// The HUD banner's own word. Shared with the replay narrator.
static function string SquadConcealedWord()
{
	return class'UITacticalHUD'.default.m_strSquadConcealed;
}

// The flyover word over one soldier, under the name the other lines use.
static function string UnitConcealedLine(XComGameState_Unit Unit)
{
	if (Unit == none || class'X2StatusEffects'.default.ConcealedFriendlyName == "")
		return "";

	return UnitName(Unit) $ ":" @ class'X2StatusEffects'.default.ConcealedFriendlyName $ ".";
}

static function EventListenerReturn OnUnitEvacuated(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local XComGameState_Unit Unit, Latest;
	local string Who;

	Unit = XComGameState_Unit(EventData);
	if (Unit == none)
		return ELR_NoInterrupt;

	// The event hands over the unit as it stood before the evac state, which can be a unit with no
	// personal name (a VIP or a template-named unit). Measured: the line once spoke as
	// "SR>  evacuated." with an empty name. Ask the player-facing name first, then the latest state
	// in history, then the character template word the game's own unit flag falls back to.
	Who = UnitName(Unit);
	if (Who == "")
	{
		Latest = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(Unit.ObjectID));
		if (Latest != none)
			Who = UnitName(Latest);
	}
	if (Who == "" && Unit.GetMyTemplate() != none)
		Who = Unit.GetMyTemplate().strCharacterName;
	if (Who == "")
	{
		`log("X2Access: evacuated unit has no name; line skipped for unit" @ Unit.ObjectID, , 'X2Access');
		return ELR_NoInterrupt;
	}

	class'X2AccessNarrator'.static.Combat(class'X2AccessVocab'.static.FillS(
		class'X2AccessVocab'.default.UnitEvacuated, Who));

	return ELR_NoInterrupt;
}

// ---------------------------------------------------------------------------
// Sightings: the pod reveal and the reinforcement drop
// ---------------------------------------------------------------------------
//
// Neither cutscene draws a word. The reveal is a camera pan, a matinee on one unit and voice; the
// drop is the transport matinee with the units in its slots. What the player SEES is the pod's
// count and composition, and the state driving the picture holds exactly that list —
// XComGameStateContext_RevealAI.RevealedUnitObjectIDs for the reveal (the units
// X2Action_RevealAIBegin pans to and force-shows), the units created in the spawn state for the
// drop (the loop X2Action_ATT.AddUnitsToMatinee runs to fill its slots). Reading those lists is
// the read-the-screen rule applied to a screen with no widgets. The two texts NEAR the cutscene
// are covered elsewhere: the first-sighting Central line is the commlink subtitle the transient
// reader speaks, and the "surprised" flyover is a world message the tutorial reader polls.
//
// ⛔ A drop is BOTH events. OnSpawnReinforcementsComplete ends in AlertAndScamperUnits, which
// reaches OnScamperBegin and a reveal context for the units that just landed, so without a guard
// the same three troopers are named twice a few seconds apart. The guard is the spawn memo: the
// drop line claims each unit it names, and the reveal line skips claimed units. Claiming by
// IDENTITY and never by text is what makes a second, different ADVENT pod revealed the same turn
// still speak. It is a memo and not a chain-index test because the chain is the wrong question —
// what matters is whether the SPAWN was shown: a Lost swarm is a reinforcement spawner too
// ('TheLostSwarm', SeqAct_CallLostReinforcements) but its spawn builds no camera and no
// ShowSpawnedUnit, so the player first sees a swarm at its reveal, and that is where it must be
// spoken. SpawnLabel is the table of which spawn kinds the player watches.
//
// Same units are collapsed ("2 ADVENT Trooper, ADVENT Officer") by their spoken name — the name a
// sighted player tells them apart by — with the count only when it is more than one, because the
// game has no plural strings and inventing them would break the moment the player is not English.
//
// Both lines are Combat, not Alert. The reveal often lands seconds after 'SquadConcealmentBroken'
// (an Alert at submission) for the same move, and the drop lands after "Enemy turn."; an Alert
// here would cut those short. The cutscene runs for seconds, so a queued line has the time.

// The flare the game draws where a reinforcement group will land, and pans the camera to
// (BuildVisualizationForSpawnerCreation: effect at SpawnInfo.SpawnLocation, CenterCameraOnEffectDuration).
// The HUD countdown ("Reinforcements incoming, 3 turns") is spoken by X2AccessMissionPoll and carries
// the WHEN; this line carries the WHERE, as the offset from the selected soldier, so the two never say
// the same fact. Only a group that has a countdown and a kind that builds the flare (the drop itself
// is the drop line), and only once the mission has been briefed: the event also replays on a load,
// where the orientation line is the first voice.
static function EventListenerReturn OnReinforcementSpawnerCreated(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local XComGameState_AIReinforcementSpawner Spawner, Latest;
	local XComGameState_Unit Active;
	local TTile FlareTile;
	local vector FlarePos;
	local string Bearing;

	Spawner = XComGameState_AIReinforcementSpawner(EventData);
	if (Spawner == none)
		return ELR_NoInterrupt;
	if (!class'X2AccessMissionPoll'.static.IsBriefed())
		return ELR_NoInterrupt;

	Latest = XComGameState_AIReinforcementSpawner(`XCOMHISTORY.GetGameStateForObjectID(Spawner.ObjectID));
	if (Latest == none)
		Latest = Spawner;
	if (Latest.Countdown <= 0 || !SpawnKindDrawsFlare(Latest.SpawnVisualizationType))
		return ELR_NoInterrupt;

	Active = class'X2AccessTileReader'.static.ActiveUnitState();
	if (Active == none)
		return ELR_NoInterrupt;

	// Via a local: GetTileCoordinatesFromPosition takes its vector as const out.
	FlarePos = Latest.SpawnInfo.SpawnLocation;
	FlareTile = `XWORLD.GetTileCoordinatesFromPosition(FlarePos);
	Bearing = class'X2AccessTileReader'.static.OffsetWords(Active.TileLocation, FlareTile);
	if (Bearing == "")
		return ELR_NoInterrupt;

	class'X2AccessNarrator'.static.Combat(class'X2AccessVocab'.static.FillS(
		class'X2AccessVocab'.default.ReinforcementFlare, Bearing));

	return ELR_NoInterrupt;
}

// The spawn kinds whose spawner-creation state builds the flare, mirroring
// XComGameState_AIReinforcementSpawner.OnReinforcementSpawnerCreated (the object scanner holds the
// same test privately).
static function bool SpawnKindDrawsFlare(name SpawnVisualizationType)
{
	return SpawnVisualizationType != ''
		&& SpawnVisualizationType != 'TheLostSwarm'
		&& SpawnVisualizationType != 'ChosenSpecialNoReveal'
		&& SpawnVisualizationType != 'ChosenSpecialTopDownReveal';
}

static function EventListenerReturn OnScamperBegin(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local string Line;

	if (GameState == none)
		return ELR_NoInterrupt;

	Line = BuildRevealLine(XComGameStateContext_RevealAI(GameState.GetContext()), GameState.HistoryIndex);
	if (Line != "")
		class'X2AccessNarrator'.static.Combat(Line);

	// The arrival of the move that triggered this reveal, held so the reveal came first.
	if (default.HeldArrival != "" && GameState.HistoryIndex >= default.HeldArrivalReveal)
		FlushHeldArrival();

	return ELR_NoInterrupt;
}

static function EventListenerReturn OnSpawnReinforcementsComplete(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local string Line;

	if (GameState == none)
		return ELR_NoInterrupt;

	Line = BuildReinforcementLine(GameState);
	if (Line != "")
		class'X2AccessNarrator'.static.Combat(Line);

	return ELR_NoInterrupt;
}

// The spoken form of one pod reveal, or "" when every revealed unit was already named by the drop
// it followed. HistoryIndex is the reveal state's frame, so the replay narrator can hand it the
// frame it is describing and read the same unit versions the live path does. Shared with the
// replay narrator.
static function string BuildRevealLine(XComGameStateContext_RevealAI RevealContext, int HistoryIndex)
{
	local XComGameStateHistory History;
	local XComGameState_Unit Unit;
	local X2CharacterTemplate FirstSeen;
	local array<string> Names, SurprisedNames;
	local array<int> Counts, SurprisedCounts;
	local string Line, Roster, SurprisedRoster, SurprisedWord;
	local int i;

	if (RevealContext == none || RevealContext.RevealAIEvent != eRevealAIEvent_Begin)
		return "";

	History = `XCOMHISTORY;

	// The pod is claimed for the sighting lines first, named or not: the scamper that follows the
	// reveal is part of the cutscene, and "in view" or "moved" lines may not interleave with it.
	for (i = 0; i < RevealContext.RevealedUnitObjectIDs.Length; i++)
		ClaimRevealed(RevealContext.RevealedUnitObjectIDs[i]);

	for (i = 0; i < RevealContext.RevealedUnitObjectIDs.Length; i++)
	{
		Unit = XComGameState_Unit(History.GetGameStateForObjectID(RevealContext.RevealedUnitObjectIDs[i], , HistoryIndex));
		if (Unit == none || !Unit.IsAlive())
			continue;
		if (WasSpawnNarrated(Unit.ObjectID))
			continue;

		CountName(UnitName(Unit), Names, Counts);
	}

	Roster = JoinRoster(Names, Counts);

	// The "Surprised" flyover X2Action_RevealAIBegin.ShowSurprisedFlyover draws over each surprised
	// scamperer once the matinee ends, under its own test: alive and not incapacitated at this frame.
	// The word is the game's (the action's localized SurprisedText). It is said even when the drop
	// already named the pod, because the game draws it then too.
	SurprisedWord = class'X2Action_RevealAIBegin'.default.SurprisedText;
	if (SurprisedWord != "")
	{
		for (i = 0; i < RevealContext.SurprisedScamperUnitIDs.Length; i++)
		{
			Unit = XComGameState_Unit(History.GetGameStateForObjectID(RevealContext.SurprisedScamperUnitIDs[i], , HistoryIndex));
			if (Unit == none || !Unit.IsAlive() || Unit.IsIncapacitated())
				continue;

			CountName(UnitName(Unit), SurprisedNames, SurprisedCounts);
		}
		SurprisedRoster = JoinRoster(SurprisedNames, SurprisedCounts);
	}

	if (Roster == "" && SurprisedRoster == "")
		return "";

	if (Roster != "")
		Line = class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.EnemySighted, Roster);

	// The game marks the reveal that is this campaign's first look at a type and plays the matinee
	// on that unit; Central's line follows through the commlink. The template is what the context
	// stores, so read it there rather than re-asking the HQ, which has already been updated.
	FirstSeen = RevealContext.FirstEncounterCharacterTemplate;
	if (Roster != "" && FirstSeen != none && FirstSeen.strCharacterName != "")
		class'X2AccessHelper'.static.AppendPart(Line, class'X2AccessVocab'.static.FillS(
			class'X2AccessVocab'.default.NewEnemyType, FirstSeen.strCharacterName));

	if (SurprisedRoster != "")
		class'X2AccessHelper'.static.AppendPart(Line, SurprisedWord $ ":" @ SurprisedRoster $ ".");

	return Line;
}

// The spoken form of one reinforcement drop — the units CREATED in the spawn state, under the
// label of how they arrived — or "" when this kind of spawn shows the player nothing. Claims every
// unit it names in the spawn memo. Shared with the replay narrator, which passes the frame's own
// game state; the live path passes the event's, which is the same state.
static function string BuildReinforcementLine(XComGameState SpawnState)
{
	local XComGameStateHistory History;
	local XComGameState_AIReinforcementSpawner Spawner;
	local XComGameState_Unit Unit;
	local array<string> Names;
	local array<int> Counts;
	local string Label, Roster;

	if (SpawnState == none)
		return "";

	// SpawnReinforcements modifies the spawner into the same state it spawns the units in (:250),
	// so the state carries its own kind; the event's EventData is the same object, and using the
	// state's copy is what lets a history frame answer identically.
	foreach SpawnState.IterateByClassType(class'XComGameState_AIReinforcementSpawner', Spawner)
		break;
	if (Spawner == none)
		return "";

	Label = SpawnLabel(Spawner.SpawnVisualizationType);
	if (Label == "")
		return "";

	History = `XCOMHISTORY;

	foreach SpawnState.IterateByClassType(class'XComGameState_Unit', Unit)
	{
		if (Unit.IsFriendlyToLocalPlayer() || !Unit.IsAlive())
			continue;
		// A unit with a version before this state was not dropped by it. The spawn state should
		// hold nothing else, but the matinee slots are the only thing that assumes so.
		if (History.GetPreviousGameStateForObject(Unit) != none)
			continue;

		ClaimSpawnNarration(Unit.ObjectID);
		CountName(UnitName(Unit), Names, Counts);
	}

	Roster = JoinRoster(Names, Counts);
	if (Roster == "")
		return "";

	return Label @ Roster $ ".";
}

// How the player watched this spawn arrive, or "" for a spawn kind the player is not shown.
// Mirrors XComGameState_AIReinforcementSpawner.BuildVisualizationForUnitSpawning: every kind but
// 'TheLostSwarm' gets a look-at camera (:446), the ATT its transport matinee (:456), Dropdown its
// warning effect plus ShowSpawnedUnit (:530-545), PsiGate and the Chosen kinds ShowSpawnedUnit
// with their effect (:501-570). The blank kind gets the camera but NO ShowSpawnedUnit (:501), so
// its units stay under the fog rule, and a swarm gets nothing — both are left to the reveal.
static function string SpawnLabel(name SpawnVisualizationType)
{
	switch (SpawnVisualizationType)
	{
	case 'ATT':
		return class'X2AccessVocab'.default.ReinforcementsTransport;
	case 'PsiGate':
		return class'X2AccessVocab'.default.ReinforcementsPsiGate;
	case 'Dropdown':
		return class'X2AccessVocab'.default.ReinforcementsDrop;
	case 'ChosenSpecialNoReveal':
	case 'ChosenSpecialTopDownReveal':
		return class'X2AccessVocab'.default.ChosenArrives;
	}

	return "";
}

// Tally one spoken name. Parallel arrays because UnrealScript has no map; a pod is a handful.
static function CountName(string UnitLabel, out array<string> Names, out array<int> Counts)
{
	local int Index;

	if (UnitLabel == "")
		return;

	Index = Names.Find(UnitLabel);
	if (Index == INDEX_NONE)
	{
		Names.AddItem(UnitLabel);
		Counts.AddItem(1);
	}
	else
	{
		Counts[Index] = Counts[Index] + 1;
	}
}

// "ADVENT Trooper, 2, ADVENT Officer" — the count only where it says something. The game has one
// name per template and no plural form, so the count follows the name instead of pluralising it.
static function string JoinRoster(array<string> Names, array<int> Counts)
{
	local string Roster, Part;
	local int i;

	for (i = 0; i < Names.Length; i++)
	{
		Part = Names[i];
		if (Counts[i] > 1)
			Part = class'X2AccessVocab'.static.FillS2(class'X2AccessVocab'.default.CountedName, Part, string(Counts[i]));

		class'X2AccessHelper'.static.AppendComma(Roster, Part);
	}

	return Roster;
}

// The spawn memo. Pipes on both sides of every id, for the reason ClaimDamageNarration gives.
static function ClaimSpawnNarration(int UnitID)
{
	local string Key;

	Key = "|" $ string(UnitID) $ "|";
	if (InStr(default.NarratedSpawnUnits, Key) == INDEX_NONE)
		default.NarratedSpawnUnits = default.NarratedSpawnUnits $ Key;
}

static function bool WasSpawnNarrated(int UnitID)
{
	return InStr(default.NarratedSpawnUnits, "|" $ string(UnitID) $ "|") != INDEX_NONE;
}

// Called on every turn handover by both narration paths. The failure mode of clearing too EARLY
// is a duplicate line, which is audible; the failure mode of clearing too late is a reveal that
// never speaks, which is not — so this errs on the side of the memo being short-lived.
static function ResetSpawnNarration()
{
	default.NarratedSpawnUnits = "";
	default.NarratedRevealUnits = "";
	default.MovedSpoken = 0;
}

// Says the one summary line for the moved lines the enemy turn withheld, then zeroes the count.
// Both narration paths call it at the XCom turn-begin, before the turn line.
static function FlushMovedSummary()
{
	local int N;

	N = default.MovedSuppressed;
	default.MovedSuppressed = 0;
	if (N <= 0)
		return;

	class'X2AccessNarrator'.static.Combat(class'X2AccessVocab'.static.Count(N,
		class'X2AccessVocab'.default.EnemiesMoved_One, class'X2AccessVocab'.default.EnemiesMoved_Few,
		class'X2AccessVocab'.default.EnemiesMoved_Many) $ ".");
}

// ---------------------------------------------------------------------------
// Sightings: enemies coming into view, moving in view, leaving view
// ---------------------------------------------------------------------------
//
// What a sighted player is shown: the enemy's unit flag appears over a unit the squad can see
// (UIUnitFlagManager), the enemy strip gains a head (UITacticalHUD_Enemies.RealizeTargets, on block
// complete), and the camera or the player's eye follows a visible unit walking. Nothing is shown
// for a unit the squad cannot see, so every line here is gated on the squad's own gameplay
// visibility (GameRulesCache_VisibilityInfo.bVisibleGameplay, the flag the game's own
// SeqEvent_UnitSawObject keys "became visible" on) read AT THE FRAME the move belongs to, and the
// left-view line carries only the name the player already had, never a position.
//
// TUTORIAL AND REPLAY: no event fires there, so X2AccessReplayNarration walks the move frames it
// has been shown and calls the same NarrateSightings with bReplay set. In a replay the history
// holds the whole script, so the "latest state" fallback is refused and a reveal check looks only
// at frames the replay itself will narrate (up to the shown index, never the script's end).

static function EventListenerReturn OnUnitMoveFinished(Object EventData, Object EventSource, XComGameState GameState, Name Event, Object CallbackData)
{
	local XComGameState_Unit Mover;

	Mover = XComGameState_Unit(EventData);
	if (Mover == none || GameState == none)
		return ELR_NoInterrupt;

	NarrateSightings(Mover.ObjectID, GameState.HistoryIndex, false, false);

	// After the sightings, so the "in view" lines this move produced come first and the arrival
	// closes the move. A pod reveal the move triggered is spoken later still, at its own block.
	NarrateArrival(Mover, GameState);

	return ELR_NoInterrupt;
}

// One line for the soldier whose move just finished: where it stands, what it has left, and the two
// facts the soldier's own cover shield and the enemy flags show for that tile. Every clause is the
// tile cursor's or the flag's own words: the cover edges and the sight clause are
// X2AccessTileReader's (the move key speaks the same two for its destination), the pips are the
// squad ring's. Cover is spoken verbosely, so a soldier left in the open hears it said.
//
// Only a unit the PLAYER commands: team XCom and not AI-controlled. A panicked soldier moves by the
// game's hand, not the player's, and is silent here (the panic line is the panic event's). A unit
// that is dead, down, evacuated or cosmetic has no flag to speak for. The unit is re-fetched at the
// present: the event hands over the state the move was written into, and the action points and tile
// the player cares about are the ones standing after the block.
//
// ARRIVAL IDENTITY. UnitMoveFinished fires from the move's final build state only, never from an
// interrupt step, so a move cut short by overwatch fires once, from its resume state. The memo keys
// on the unit and the ROOT of the chain (InterruptionHistoryIndex for a resume), so a chain that
// reports twice still speaks once, and no text is compared.
static function NarrateArrival(XComGameState_Unit EventUnit, XComGameState GameState)
{
	local XComGameStateHistory History;
	local XComGameState_Unit Mover;
	local XComGameStateContext Context;
	local X2CharacterTemplate Template;
	local XComWorldData WorldData;
	local vector TilePos;
	local string Key, Line;
	local int RootIndex, CueFlags, bFlanked;

	if (EventUnit == none || GameState == none || !class'X2AccessMissionPoll'.static.IsBriefed())
		return;

	History = `XCOMHISTORY;
	Mover = XComGameState_Unit(History.GetGameStateForObjectID(EventUnit.ObjectID));
	if (Mover == none || Mover.GetTeam() != eTeam_XCom || Mover.ControllingPlayerIsAI())
		return;
	if (!Mover.IsAlive() || Mover.IsIncapacitated() || Mover.IsPanicked() || Mover.bRemovedFromPlay)
		return;
	Template = Mover.GetMyTemplate();
	if (Template != none && Template.bIsCosmetic)
		return;

	RootIndex = GameState.HistoryIndex;
	Context = GameState.GetContext();
	if (Context != none && Context.InterruptionStatus == eInterruptionStatus_Resume
		&& Context.InterruptionHistoryIndex >= 0)
		RootIndex = Context.InterruptionHistoryIndex;
	Key = "|" $ string(Mover.ObjectID) $ "@" $ string(RootIndex) $ "|";
	if (InStr(default.ArrivedMemo, Key) != INDEX_NONE)
		return;
	default.ArrivedMemo = default.ArrivedMemo $ Key;

	WorldData = `XWORLD;
	TilePos = WorldData.GetPositionFromTileCoordinates(Mover.TileLocation);

	Line = class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.Arrived,
		class'X2AccessHelper'.static.ShortName(Mover));
	class'X2AccessHelper'.static.AppendComma(Line, class'X2AccessHelper'.static.ActionPointWords(Mover));
	class'X2AccessHelper'.static.AppendComma(Line,
			class'X2AccessTileReader'.static.DescribeCoverEdges(TilePos, true, CueFlags));
	class'X2AccessHelper'.static.AppendComma(Line,
		class'X2AccessTileReader'.static.DescribeSight(Mover.TileLocation, TilePos, Mover, bFlanked));
	// Flanked is the tone, not a word: the flag rides CueFlags to whichever Play speaks the line.
	if (bFlanked != 0)
		CueFlags = CueFlags | class'X2AccessCoverCues'.const.FLANKED_FLAG;

	// The terminator only where the line does not already end in one (a game word may).
	if (!class'X2AccessHelper'.static.EndsPhrase(Line))
		Line $= ".";

	// An older held line is owed before this one, whatever became of its reveal.
	FlushHeldArrival();
	if (HoldArrivalForReveal(Line, Mover.ObjectID, RootIndex, CueFlags))
		return;
	// The knocks start with the line; a held line plays them when it is released.
	class'X2AccessCoverCues'.static.Play(CueFlags);
	class'X2AccessNarrator'.static.Combat(Line);
}

// ORDER: a pod reveal the move triggered is spoken BEFORE the move's arrival line. Submission runs
// ahead of visualization, and the reveal's own block (where OnScamperBegin speaks) starts only
// after the move's block has completed, which is where the arrival is built: so the arrival was
// spoken first, and "Seen by 2, flanked" came ahead of the "Enemy sighted" that explained it (live
// 2026-11-03). A sighted player sees the camera cut to the pod straight off the move. So when a
// reveal is recorded after the move's root and has not been spoken yet, the line is held, and
// OnScamperBegin says it right behind the reveal line. Nothing reorders inside the narrator: the
// queue keeps arrival order, and this only changes WHEN the line arrives.
//
// "Not spoken yet" is the reveal memo: BuildRevealLine claims every unit of a reveal it reaches,
// so a reveal whose block already ran (one shown mid-move) has its units claimed and holds nothing.
// A reveal that never reaches its block is bounded by HELD_ARRIVAL_LIMIT (PollHeldArrival).
//
// WHICH reveal. Until another soldier acts, any reveal recorded after the move's root is this
// move's, whatever its CausedRevealUnit_ObjectID says: the instigator is whoever the POD saw, which
// is a squad mate when the move broke squad concealment, and the unit itself when a Kismet
// SeqAct_RedAlert fired it (live 2026-11-03: a Viper and MEC pod revealed off Shen's move, no hold).
// Once another XCom unit's ability is recorded (a player may order the next soldier while this
// move still plays), only a reveal THIS mover instigated still counts. The scan stops at the first
// turn-end rule state: a reveal past it belongs to another turn.
//
// PENDING. The begin context is submitted only when the first scamperer's behaviour tree has run
// (XGAIPlayer.OnBTRunCompletePreExecute), on 0.1 s timers after the move's end, so at the move's
// block completion it is often not in the history yet. What IS there is the group the move alerted:
// ProcessReflexMoveActivate submits it with bPendingScamper set, and the begin context clears it. A
// group still pending at the present, recorded after the root, holds the line too.
static function bool HoldArrivalForReveal(string Line, int MoverID, int RootIndex, int CueFlags)
{
	local XComGameStateHistory History;
	local XComGameState FrameState;
	local XComGameStateContext_RevealAI RevealContext;
	local XComGameStateContext_TacticalGameRule RuleContext;
	local XComGameStateContext_Ability AbilityContext;
	local XComGameState_AIGroup FrameGroup, Group;
	local XComGameState_Unit Actor;
	local int i, j, LastFrame;
	local bool bOtherActed;

	History = `XCOMHISTORY;
	LastFrame = Min(History.GetCurrentHistoryIndex(), RootIndex + ARRIVAL_REVEAL_LOOKAHEAD);

	for (i = RootIndex + 1; i <= LastFrame; i++)
	{
		FrameState = History.GetGameStateFromHistory(i);
		if (FrameState == none)
			continue;
		RuleContext = XComGameStateContext_TacticalGameRule(FrameState.GetContext());
		if (RuleContext != none && RuleContext.GameRuleType == eGameRule_PlayerTurnEnd)
			break;

		AbilityContext = XComGameStateContext_Ability(FrameState.GetContext());
		if (AbilityContext != none && AbilityContext.InputContext.SourceObject.ObjectID != MoverID)
		{
			Actor = XComGameState_Unit(History.GetGameStateForObjectID(AbilityContext.InputContext.SourceObject.ObjectID));
			if (Actor != none && Actor.GetTeam() == eTeam_XCom)
				bOtherActed = true;
		}

		RevealContext = XComGameStateContext_RevealAI(FrameState.GetContext());
		if (RevealContext != none && RevealContext.RevealAIEvent == eRevealAIEvent_Begin
			&& (!bOtherActed || RevealContext.CausedRevealUnit_ObjectID == MoverID))
		{
			for (j = 0; j < RevealContext.RevealedUnitObjectIDs.Length; j++)
			{
				if (!WasRevealedThisTurn(RevealContext.RevealedUnitObjectIDs[j]))
				{
					HoldArrival(Line, i, "the pod reveal at frame", CueFlags);
					return true;
				}
			}
			continue;
		}

		foreach FrameState.IterateByClassType(class'XComGameState_AIGroup', FrameGroup)
		{
			if (!FrameGroup.bPendingScamper)
				continue;
			if (bOtherActed && FrameGroup.RevealInstigatorUnitObjectID != MoverID)
				continue;
			// Still pending NOW: the begin context is yet to come. One already begun is found by
			// its own frame above, or was shown before this move ended.
			Group = XComGameState_AIGroup(History.GetGameStateForObjectID(FrameGroup.ObjectID));
			if (Group == none || !Group.bPendingScamper)
				continue;
			for (j = 0; j < Group.m_arrMembers.Length; j++)
			{
				if (!WasRevealedThisTurn(Group.m_arrMembers[j].ObjectID))
				{
					HoldArrival(Line, i, "the pending scamper at frame", CueFlags);
					return true;
				}
			}
		}
	}

	return false;
}

// Record one held arrival line. RevealFrame bounds the reveal that releases it: OnScamperBegin
// flushes it at any reveal block recorded at or after that frame.
static function HoldArrival(string Line, int RevealFrame, string Why, int CueFlags)
{
	local WorldInfo WI;

	WI = class'WorldInfo'.static.GetWorldInfo();
	default.HeldArrival = Line;
	default.HeldArrivalCover = CueFlags;
	default.HeldArrivalReveal = RevealFrame;
	default.HeldArrivalTime = (WI != none) ? WI.TimeSeconds : 0.0;
	default.HeldArrivalStart = default.HeldArrivalTime;
	`log("X2Access: arrival held for" @ Why @ RevealFrame, , 'X2Access');
}

// Speak the held arrival line, if any.
static function FlushHeldArrival()
{
	local string Line;
	local int CueFlags;

	if (default.HeldArrival == "")
		return;

	Line = default.HeldArrival;
	CueFlags = default.HeldArrivalCover;
	default.HeldArrival = "";
	default.HeldArrivalCover = 0;
	default.HeldArrivalReveal = 0;
	default.HeldArrivalTime = 0;
	default.HeldArrivalStart = 0;
	class'X2AccessCoverCues'.static.Play(CueFlags);
	class'X2AccessNarrator'.static.Combat(Line);
}

// Forget the held line without speaking it, loudly in the log.
static function DropHeldArrival(string Why)
{
	if (default.HeldArrival == "")
		return;
	`log("X2Access: held arrival dropped:" @ Why @ "|" @ default.HeldArrival, , 'X2Access');
	default.HeldArrival = "";
	default.HeldArrivalCover = 0;
	default.HeldArrivalReveal = 0;
	default.HeldArrivalTime = 0;
	default.HeldArrivalStart = 0;
}

// The bound on a held line, from the mission poll's heartbeat: a reveal that never reaches its
// block (or a world whose clock ran backwards) speaks the arrival late rather than never. GAME
// time (WorldInfo.TimeSeconds), which stands still while the game is paused, so a held line is
// never spoken over the pause menu.
static function PollHeldArrival()
{
	local WorldInfo WI;

	if (default.HeldArrival == "")
		return;

	WI = class'WorldInfo'.static.GetWorldInfo();
	if (WI != none && WI.TimeSeconds >= default.HeldArrivalStart
		&& WI.TimeSeconds - default.HeldArrivalStart > HELD_ARRIVAL_BUSY_CAP)
	{
		DropHeldArrival("the hold cap passed");
		return;
	}
	if (WI != none && WI.TimeSeconds >= default.HeldArrivalStart
		&& class'XComGameStateVisualizationMgr'.static.VisualizerBusy())
	{
		// Still playing what comes before the reveal: the idle clock starts over.
		default.HeldArrivalTime = WI.TimeSeconds;
		return;
	}
	if (WI == none || WI.TimeSeconds < default.HeldArrivalTime
		|| WI.TimeSeconds - default.HeldArrivalTime > HELD_ARRIVAL_LIMIT)
	{
		`log("X2Access: held arrival spoken without its reveal", , 'X2Access');
		FlushHeldArrival();
	}
}

// THE NOISE INDICATOR. While nothing hostile is in view, X2Action_HiddenMovement (turn start, from
// XComGameStateContext_TacticalGameRule) and Kismet's SeqAct_ShowNoiseIndicator centre the camera
// on the soldier nearest the noise, play the alien callout, wait a dramatic 1.5 s, then draw an
// arrow from that soldier toward TargetLocation (a pod's average position) and play the
// soldier's own callout. The arrow is ALL a sighted player gets: which soldier it stands on, a
// direction, and a length that grows with the distance up to MaxNoiseIndicatorSizeInTiles and no
// further. So the line names the soldier, the direction, and the distance only while it is under
// that cap; never the enemy's kind, which nothing on screen shows. The action is an Actor with no
// event of its own, so the mission poll looks for one playing, notes when it first saw it, and
// speaks once the arrow is up (NOISE_ARROW_DELAY after that, the action's own Sleep).
static function PollNoiseIndicator()
{
	local WorldInfo WI;
	local XComWorldData WorldData;
	local X2Action_NoiseIndicator Noise, Playing;
	local XComGameState_Unit Hearer;
	local vector FromPos, ToPos;
	local TTile FromTile, ToTile;
	local string Line, Direction, Who;
	local float Tiles;
	local int Rounded;

	WI = class'WorldInfo'.static.GetWorldInfo();
	if (WI == none)
		return;

	foreach WI.DynamicActors(class'X2Action_NoiseIndicator', Noise)
	{
		if (Noise.IsInState('Executing') && Noise.Unit != none)
		{
			Playing = Noise;
			break;
		}
	}

	if (Playing == none)
	{
		default.NoiseSpokenName = "";
		default.NoiseSeenName = "";
		return;
	}
	if (default.NoiseSpokenName == string(Playing.Name))
		return;

	// First sight of this indicator: the arrow is not drawn yet, so wait for it.
	if (default.NoiseSeenName != string(Playing.Name) || WI.TimeSeconds < default.NoiseSeenTime)
	{
		default.NoiseSeenName = string(Playing.Name);
		default.NoiseSeenTime = WI.TimeSeconds;
		return;
	}
	if (WI.TimeSeconds - default.NoiseSeenTime < NOISE_ARROW_DELAY)
		return;
	default.NoiseSpokenName = string(Playing.Name);

	WorldData = `XWORLD;
	if (WorldData == none)
		return;
	FromPos = Playing.Unit.Location;
	ToPos = Playing.TargetLocation;
	FromTile = WorldData.GetTileCoordinatesFromPosition(FromPos);
	ToTile = WorldData.GetTileCoordinatesFromPosition(ToPos);
	Direction = NoiseDirectionWords(FromTile, ToTile);
	if (Direction == "")
		return;

	Hearer = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(Playing.Unit.ObjectID));
	Who = (Hearer != none) ? class'X2AccessHelper'.static.ShortName(Hearer) : "";
	if (Who != "")
		Line = class'X2AccessVocab'.static.FillS2(class'X2AccessVocab'.default.NoiseHeardNear, Who, Direction);
	else
		Line = class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.NoiseHeard, Direction);

	FromPos.Z = 0;
	ToPos.Z = 0;
	Tiles = VSize(ToPos - FromPos) / class'XComWorldData'.const.WORLD_StepSize;
	if (Tiles < class'X2Action_NoiseIndicator'.default.MaxNoiseIndicatorSizeInTiles)
	{
		Rounded = Max(1, Round(Tiles));
		class'X2AccessHelper'.static.AppendComma(Line, class'X2AccessVocab'.static.Count(Rounded,
			class'X2AccessVocab'.default.NoiseTiles_One, class'X2AccessVocab'.default.NoiseTiles_Few,
			class'X2AccessVocab'.default.NoiseTiles_Many));
	}
	if (!class'X2AccessHelper'.static.EndsPhrase(Line))
		Line $= ".";
	`log("X2Access: noise indicator spoken", , 'X2Access');
	class'X2AccessNarrator'.static.Combat(Line);
}

// The direction the noise arrow points, in the noise line's own eight words (a language may need
// a FROM form there, which the plain compass words are not). Tactical calibration (the tile
// reader's CardinalDelta); "" for the same column. The minor axis is named only when it is a real
// component, as the Geoscape bearing does.
static function string NoiseDirectionWords(TTile FromTile, TTile ToTile)
{
	local int DX, DY, NDX, NDY, EDX, EDY, NorthAmt, EastAmt, AbsN, AbsE;

	DX = ToTile.X - FromTile.X;
	DY = ToTile.Y - FromTile.Y;
	if (DX == 0 && DY == 0)
		return "";
	if (!class'X2AccessTileReader'.static.CardinalDelta(class'X2AccessTileReader'.const.DIR_NORTH, NDX, NDY)
		|| !class'X2AccessTileReader'.static.CardinalDelta(class'X2AccessTileReader'.const.DIR_EAST, EDX, EDY))
		return "";
	NorthAmt = DX * NDX + DY * NDY;
	EastAmt = DX * EDX + DY * EDY;
	AbsN = int(Abs(float(NorthAmt)));
	AbsE = int(Abs(float(EastAmt)));

	if (AbsN * 5 < AbsE * 2)
		return EastAmt > 0 ? class'X2AccessVocab'.default.NoiseFromEast : class'X2AccessVocab'.default.NoiseFromWest;
	if (AbsE * 5 < AbsN * 2)
		return NorthAmt > 0 ? class'X2AccessVocab'.default.NoiseFromNorth : class'X2AccessVocab'.default.NoiseFromSouth;
	if (NorthAmt > 0)
		return EastAmt > 0 ? class'X2AccessVocab'.default.NoiseFromNortheast : class'X2AccessVocab'.default.NoiseFromNorthwest;
	return EastAmt > 0 ? class'X2AccessVocab'.default.NoiseFromSoutheast : class'X2AccessVocab'.default.NoiseFromSouthwest;
}

// Re-evaluate who the squad can see after one move. An ENEMY mover changes the picture for itself
// only, so only it is examined (a big enemy turn costs one unit per move, not the roster); a
// friendly mover can reveal or hide anyone, so every enemy is. bSilent records without speaking,
// which is how the orientation line baselines the memo. Frame is the history frame of the move, or
// -1 for "now" (only the baseline passes that).
static function NarrateSightings(int MoverID, int Frame, bool bReplay, bool bSilent)
{
	local XComGameStateHistory History;
	local XComGameState_Unit Mover, Unit;

	if (!class'X2AccessMissionPoll'.static.IsBriefed() && !bSilent)
		return;

	History = `XCOMHISTORY;

	Mover = XComGameState_Unit(History.GetGameStateForObjectID(MoverID, , Frame));
	if (Mover != none && IsSightingEnemy(Mover))
	{
		EvaluateSighting(Mover.ObjectID, Frame, MoverID, bReplay, bSilent);
		return;
	}

	// Silent baseline (MoverID -1) and friendly movers examine everyone; any other mover (a
	// civilian, a unit the squad does not fight) changes nothing the squad sees.
	if (!bSilent && (Mover == none || !Mover.IsFriendlyToLocalPlayer()))
		return;

	foreach History.IterateByClassType(class'XComGameState_Unit', Unit)
	{
		if (IsSightingEnemy(Unit))
			EvaluateSighting(Unit.ObjectID, Frame, MoverID, bReplay, bSilent);
	}
}

// Hostile and drawn: the enemy strip's population (aliens and the Lost), no cosmetic gremlins.
static function bool IsSightingEnemy(XComGameState_Unit Unit)
{
	local X2CharacterTemplate Template;

	if (Unit == none || Unit.IsFriendlyToLocalPlayer())
		return false;
	if (Unit.GetTeam() != eTeam_Alien && Unit.GetTeam() != eTeam_TheLost)
		return false;

	Template = Unit.GetMyTemplate();
	return Template != none && !Template.bIsCosmetic;
}

// One enemy against the memo. The unit is re-fetched by ObjectID at the frame being described,
// never taken from the event payload or an earlier loop, so it is the version the picture shows.
static function EvaluateSighting(int UnitID, int Frame, int MoverID, bool bReplay, bool bSilent)
{
	local XComGameState_Unit Cur;
	local string Old, Tile;
	local bool bVisible;

	Cur = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(UnitID, , Frame));
	if (Cur == none)
		return;

	Old = SightingMemoEntry(UnitID);

	// A live line is judged against the unit as it stands NOW as well as at the move's frame: a move
	// block can complete after the unit was killed (the kill is submitted ahead of its picture), and
	// "moved" or "left view" spoken after "killed" reads as a second unit. The death line owns it.
	// A replay holds the script's future, so it cannot ask.
	if (!bReplay && IsGoneNow(UnitID))
	{
		SetSightingMemo(UnitID, "");
		return;
	}

	bVisible = Cur.IsAlive() && !Cur.bRemovedFromPlay && EnemyVisibleAtFrame(UnitID, Frame, bReplay);
	if (!bVisible)
	{
		if (Old == "")
			return;
		SetSightingMemo(UnitID, "");
		// A death is the death line's; only a unit that is still there and merely unseen is
		// spoken, and the line carries no position.
		if (!bSilent && Cur.IsAlive() && !Cur.bRemovedFromPlay && !WasRevealedThisTurn(UnitID))
			SpeakSighting(class'X2AccessVocab'.default.SightedLeft, Cur, false);
		return;
	}

	Tile = string(UnitID) $ "@" $ string(Cur.TileLocation.X) $ "," $ string(Cur.TileLocation.Y)
		$ "," $ string(Cur.TileLocation.Z);
	if (Old == Tile)
		return;

	SetSightingMemo(UnitID, Tile);
	if (bSilent || WasRevealedThisTurn(UnitID))
		return;

	if (Old == "")
	{
		// Seen for the first time: the pod reveal and the reinforcement drop each speak their own
		// units, so stand down for a unit either has named, or whose reveal is already in the
		// history ahead of this move and will be spoken as the camera pans.
		if (WasSpawnNarrated(UnitID) || IsRevealPending(UnitID, Frame, bReplay))
			return;
		SpeakSighting(class'X2AccessVocab'.default.SightedInView, Cur, true);
	}
	else if (UnitID == MoverID)
	{
		// It was visible before and is visible now at another tile, and it is the unit whose move
		// just finished. A tile change with any other cause is recorded and not spoken. Only the
		// first MOVED_SPOKEN_CAP of these per enemy turn speak in full; the Chosen never counts.
		if (!Cur.IsChosen())
		{
			if (default.MovedSpoken >= MOVED_SPOKEN_CAP)
			{
				default.MovedSuppressed = default.MovedSuppressed + 1;
				return;
			}
			default.MovedSpoken = default.MovedSpoken + 1;
		}
		SpeakSighting(class'X2AccessVocab'.default.SightedMoved, Cur, true);
	}
}

// True when the unit's present state is dead or out of play.
static function bool IsGoneNow(int UnitID)
{
	local XComGameState_Unit Present;

	Present = XComGameState_Unit(`XCOMHISTORY.GetGameStateForObjectID(UnitID));
	return Present == none || !Present.IsAlive() || Present.bRemovedFromPlay;
}

// "Muton in view, 8 tiles north-east, 2 floors up" — the object scanner's enemy words (name, then
// the distance and compass offset in one clause), measured from the selected soldier. Short on purpose: a big enemy turn queues
// one of these per visible move and every one is spoken.
static function SpeakSighting(string Template, XComGameState_Unit Unit, bool bWithPlace)
{
	local XComGameState_Unit Active;
	local string Line;

	Line = class'X2AccessVocab'.static.FillS(Template, Unit.GetName(eNameType_Full));

	Active = class'X2AccessTileReader'.static.ActiveUnitState();
	if (bWithPlace && Active != none)
		class'X2AccessHelper'.static.AppendComma(Line,
			class'X2AccessTileReader'.static.OffsetWords(Active.TileLocation, Unit.TileLocation));

	// The offset is measured from the selected soldier, who can be on the far side of the map from
	// a unit that appeared right beside someone else. The game draws that unit next to the soldier,
	// so the soldier it stands beside is said too.
	if (bWithPlace)
		class'X2AccessHelper'.static.AppendComma(Line, BesideWords(Unit));

	class'X2AccessNarrator'.static.Combat(Line $ ".");
}

// "beside Corporal Matthew White" when a living squad soldier stands within BESIDE_TILES of the
// unit on the same floor level, else "". The nearest one is named.
static function string BesideWords(XComGameState_Unit Unit)
{
	if (Unit == none)
		return "";
	return BesideTileWords(Unit.TileLocation, Unit.ObjectID);
}

// The same words for a bare tile (a burning prop has no unit): the nearest living squad soldier
// within BESIDE_TILES of the tile on the same floor level, never the unit whose id is passed.
static function string BesideTileWords(TTile Tile, int ExcludeID)
{
	local XComGameState_Unit Soldier, Nearest;
	local int Dist, Best, DX, DY, DZ;

	Best = BESIDE_TILES + 1;
	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Unit', Soldier)
	{
		if (Soldier.ObjectID == ExcludeID || !Soldier.IsFriendlyToLocalPlayer() || !Soldier.IsSoldier()
			|| !Soldier.IsAlive() || Soldier.bRemovedFromPlay)
			continue;
		DX = Abs(Soldier.TileLocation.X - Tile.X);
		DY = Abs(Soldier.TileLocation.Y - Tile.Y);
		DZ = Abs(Soldier.TileLocation.Z - Tile.Z);
		if (DZ > 1)
			continue;
		Dist = Max(DX, DY);
		if (Dist < Best)
		{
			Best = Dist;
			Nearest = Soldier;
		}
	}

	if (Nearest == none)
		return "";
	return class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.BesideUnit, UnitName(Nearest));
}

// Can any soldier see the enemy at this history frame? The game's own per-pair visibility, asked
// for the frame, so a move that finished a few seconds behind the history is judged on what the
// picture showed then. When the manager holds no record for any pair (a frame it never cached) a
// live read falls back to the present, which is the answer every other line here is gated on; a
// replay answers "no", since its present is the script's future.
static function bool EnemyVisibleAtFrame(int EnemyID, int Frame, bool bReplay)
{
	local XComGameStateHistory History;
	local X2GameRulesetVisibilityManager VisMgr;
	local XComGameState_Unit Viewer, ShownViewer;
	local X2CharacterTemplate Template;
	local GameRulesCache_VisibilityInfo Info;
	local bool bFound;

	History = `XCOMHISTORY;
	VisMgr = `TACTICALRULES.VisibilityMgr;

	if (VisMgr != none)
	{
		foreach History.IterateByClassType(class'XComGameState_Unit', Viewer)
		{
			if (Viewer.GetTeam() != eTeam_XCom)
				continue;
			ShownViewer = XComGameState_Unit(History.GetGameStateForObjectID(Viewer.ObjectID, , Frame));
			if (ShownViewer == none || !ShownViewer.IsAlive() || ShownViewer.bRemovedFromPlay)
				continue;
			Template = ShownViewer.GetMyTemplate();
			if (Template != none && Template.bIsCosmetic)
				continue;

			if (VisMgr.GetVisibilityInfo(ShownViewer.ObjectID, EnemyID, Info, Frame))
			{
				bFound = true;
				if (Info.bVisibleGameplay)
					return true;
			}
		}
	}

	if (!bFound && !bReplay)
		return class'X2TacticalVisibilityHelpers'.static.CanXComSquadSeeTarget(EnemyID);

	return false;
}

// True when a pod reveal naming this unit sits in the history AFTER the move's frame. Submission
// runs ahead of visualization, so the reveal a move triggers is already recorded when the move's
// block completes, and the reveal line (spoken at the pan) will name the unit.
static function bool IsRevealPending(int UnitID, int Frame, bool bReplay)
{
	local XComGameStateHistory History;
	local XComGameState FrameState;
	local XComGameStateContext_RevealAI RevealContext;
	local int i, LastFrame;

	History = `XCOMHISTORY;
	LastFrame = History.GetCurrentHistoryIndex();
	// A replay holds the whole script: stop at the frame it has shown, never at the script's end.
	if (bReplay)
		LastFrame = Min(LastFrame, class'X2AccessMissionPoll'.static.ShownIndex());
	LastFrame = Min(LastFrame, Frame + REVEAL_LOOKAHEAD);

	for (i = Frame + 1; i <= LastFrame; i++)
	{
		FrameState = History.GetGameStateFromHistory(i);
		if (FrameState == none)
			continue;
		RevealContext = XComGameStateContext_RevealAI(FrameState.GetContext());
		if (RevealContext != none && RevealContext.RevealAIEvent == eRevealAIEvent_Begin
			&& RevealContext.RevealedUnitObjectIDs.Find(UnitID) != INDEX_NONE)
			return true;
	}

	return false;
}

// Record who is visible right now without speaking, so the first move of a session (a load, the
// tutorial) recites nothing the player already knew. Called by the orientation line.
static function BaselineSightings(int Frame, bool bReplay)
{
	NarrateSightings(-1, Frame, bReplay, true);
}

static function ResetSightings()
{
	default.SightingMemo = "";
	default.NarratedAbilityRoots = "";
	default.NarratedDamageUnits = "";
	default.MaxSeenHistoryIndex = 0;
	default.ArrivedMemo = "";
	// A line held across the end of a session belongs to a world that is gone: drop it, loudly.
	if (default.HeldArrival != "")
		`log("X2Access: session ended - dropping held arrival line" @ default.HeldArrival, , 'X2Access');
	default.HeldArrival = "";
	default.HeldArrivalCover = 0;
	default.HeldArrivalReveal = 0;
	default.HeldArrivalTime = 0;
	default.HeldArrivalStart = 0;
	default.NarratedRevealUnits = "";
	default.MovedSpoken = 0;
	default.MovedSuppressed = 0;
}

// The memo entry "id@x,y,z" for one unit, or "".
static function string SightingMemoEntry(int UnitID)
{
	local string Rest;
	local int At, EndAt;

	At = InStr(default.SightingMemo, "|" $ string(UnitID) $ "@");
	if (At == INDEX_NONE)
		return "";

	Rest = Mid(default.SightingMemo, At + 1);
	EndAt = InStr(Rest, "|");
	if (EndAt == INDEX_NONE)
		return "";

	return Left(Rest, EndAt);
}

// Replace (or, with "", remove) one unit's entry. Entries share their pipes: "|a|b|".
static function SetSightingMemo(int UnitID, string Entry)
{
	local string Old;

	Old = SightingMemoEntry(UnitID);
	if (Old != "")
		default.SightingMemo = Repl(default.SightingMemo, "|" $ Old $ "|", "|");

	if (Entry == "")
		return;

	if (default.SightingMemo == "")
		default.SightingMemo = "|";
	default.SightingMemo = default.SightingMemo $ Entry $ "|";
}

static function ClaimRevealed(int UnitID)
{
	if (!WasRevealedThisTurn(UnitID))
		default.NarratedRevealUnits = default.NarratedRevealUnits $ "|" $ string(UnitID) $ "|";
}

static function bool WasRevealedThisTurn(int UnitID)
{
	return InStr(default.NarratedRevealUnits, "|" $ string(UnitID) $ "|") != INDEX_NONE;
}

// ---------------------------------------------------------------------------
// Shared helpers
// ---------------------------------------------------------------------------

// Fog parity. Our own units are always narratable — the player commands them and the game never
// hides their state. Anyone else has to be visible to the squad, the same test the game uses
// before it draws a unit flag or a flyover over them.
static function bool IsNarratable(XComGameState_Unit Unit)
{
	if (Unit == none)
		return false;
	if (Unit.IsFriendlyToLocalPlayer())
		return true;

	return class'X2TacticalVisibilityHelpers'.static.CanXComSquadSeeTarget(Unit.ObjectID);
}

// The same name the game's own combat log uses, so a spoken line and a logged line agree.
static function string UnitName(XComGameState_Unit Unit)
{
	if (Unit == none)
		return "";

	return Unit.GetName(eNameType_RankFull);
}

static function bool RollsToHit(X2AbilityTemplate AbilityTemplate)
{
	if (AbilityTemplate.AbilityToHitCalc == none)
		return false;

	// A hack always writes eHit_Success into its result (X2AbilityToHitCalc_Hacking.RollForAbilityHit);
	// the real roll is the hacking pad's, which the hacking reader speaks when the meter stops. A
	// result word here read "Hit" over a hack that then failed.
	if (X2AbilityToHitCalc_Hacking(AbilityTemplate.AbilityToHitCalc) != none)
		return false;

	return X2AbilityToHitCalc_DeadEye(AbilityTemplate.AbilityToHitCalc) == none;
}

// The game's own localized flyover wording ("MISSED", "GRAZED", "LIGHTNING REFLEXES"), so the
// spoken result matches what a sighted player reads and stays translated.
static function string HitResultWord(EAbilityHitResult Result)
{
	local string Word;

	Word = class'X2TacticalGameRulesetDataStructures'.default.m_aAbilityHitResultStrings[Result];
	if (Word != "")
		return Word;

	return string(Result);
}
