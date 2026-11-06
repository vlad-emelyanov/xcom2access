// X2AccessCoverCues
// The cover EARCONS (design: docs/cover-earcons-design.md): a short struck-block knock per covered
// edge of a tile, in place of the spoken "high cover" / "low cover". The knock carries the height
// (full is lower, longer and louder than half) and its pan is baked into the cue: east hard right,
// west hard left, north and south centred, the same compass as the wall tones. A compass word
// (CoverSide*) names the side so north and south stay distinct.
//
// Sighted parity: the game draws a cover shield on every covered edge of the destination tile, full
// or half, on its side. One knock per edge is the same mark.
//
// Why an ACTOR: the knocks of one tile are SEQUENCED on a timer, and a timer needs an instance. It
// holds no object references (the callers are CDOs, the GC rule): one instance is spawned on the
// first use of a mission, dies with the map, and is found again by iteration (Get). The pending
// edges are plain ints.
//
// Every landing calls Play, covered or not, so a new landing cancels whatever is still queued from
// the last one and nothing trails into the next step. Play(0) is that cancel.
//
// THE FLANKED TONE (NS-100) rides the same queue: a line that reports a flanked state from the shared
// flank test (X2AccessTileReader.FlankersAtTile) says no word for it and passes bFlanked to Play, and
// the tone sounds after the knocks of that landing (or after Delay when there are none). Mode 0 keeps
// the spoken word (FlankedWord), so words-only play loses nothing.
//
// Played through the game's sound manager like the line-of-sight earcons (PlaySoundEvent over the
// Highlander's SoundCue mapping), so the player's SFX slider applies. The level is set in the
// generator (tools/make_cover_earcons.py), not at runtime.

class X2AccessCoverCues extends Actor config(Game);

// The cue keys, as registered under +SoundCuePaths (Config/XComGameData.ini). A key per height and
// pan slot: north and south share the centred Mid slot.
const CUE_HIGH_MID = "X2Access_CoverHigh_Mid";
const CUE_HIGH_EAST = "X2Access_CoverHigh_East";
const CUE_HIGH_WEST = "X2Access_CoverHigh_West";
const CUE_LOW_MID = "X2Access_CoverLow_Mid";
const CUE_LOW_EAST = "X2Access_CoverLow_East";
const CUE_LOW_WEST = "X2Access_CoverLow_West";
const CUE_FLANKED = "X2Access_Flanked";
// Bit 8 of the flags int, above the engine's cover bits (low 8): the line is flanked.
const FLANKED_FLAG = 0x100;

// 0 words only (today's speech, no knocks), 1 knocks plus the compass words (default), 2 knocks plus
// the full words (High cover north), for learning.
var config int Mode;
// Seconds from one knock's onset to the next within one tile.
var config float EdgeSpacing;
// Extra delay when the line-of-sight tone fired on the same landing, so the onsets do not fuse.
var config float SightOffset;
// Delay on a soldier switch that has a visible enemy, so the game's own alert sound goes first.
var config float SelectDelay;

// The queued edges: the engine's cover flags (low 8 bits) and the next direction to knock.
var int Pending;
var int NextDir;
// The flanked tone is owed once the queued knocks are done.
var bool bFlankPending;

// The one instance in the current world, spawned on demand. Iteration, not a cached reference.
static function X2AccessCoverCues Get(bool bCreate)
{
	local WorldInfo WI;
	local X2AccessCoverCues Cues;

	WI = class'WorldInfo'.static.GetWorldInfo();
	if (WI == none)
		return none;
	foreach WI.DynamicActors(class'X2AccessCoverCues', Cues)
		return Cues;
	if (!bCreate)
		return none;
	Cues = WI.Spawn(class'X2AccessCoverCues');
	if (Cues == none)
		`log("X2Access: cover cues actor failed to spawn", , 'X2Access');
	return Cues;
}

// The word a line speaks for a flanked state: the tone replaces it, so empty, except in Mode 0
// (words only), where there is no tone and the word stays.
static function string FlankedWord()
{
	if (default.Mode == 0)
		return class'X2AccessVocab'.default.Flanked;
	return "";
}

// Queue the knocks for Flags (the cover point's flags: direction bits 0-3, low bits 4-7), after
// Delay seconds when positive, then the flanked tone when bFlanked. Flags of 0, or any new call,
// cancels what was pending. Nothing is spawned for an empty request, and nothing at all in Mode 0.
static function Play(int Flags, optional float Delay, optional bool bFlanked)
{
	local X2AccessCoverCues Cues;

	if (default.Mode == 0)
		return;
	// A held line carries its flanked state in the flags (FLANKED_FLAG), as an int is all it keeps.
	if ((Flags & FLANKED_FLAG) != 0)
		bFlanked = true;
	Cues = Get((Flags & 0x0F) != 0 || bFlanked);
	if (Cues == none)
		return;
	Cues.QueueKnocks(Flags, Delay, bFlanked);
}

function QueueKnocks(int Flags, float Delay, bool bFlanked)
{
	ClearTimer(nameof(NextKnock));
	ClearTimer(nameof(FlankedNow));
	bFlankPending = bFlanked;
	Pending = Flags & 0xFF;
	NextDir = 0;
	if ((Pending & 0x0F) == 0)
	{
		// No knocks: the tone goes straight out, after Delay when there is one.
		if (bFlankPending)
		{
			if (Delay > 0.0)
				SetTimer(Delay, false, nameof(FlankedNow));
			else
				FlankedNow();
		}
		return;
	}
	if (Delay > 0.0)
		SetTimer(Delay, false, nameof(NextKnock));
	else
		NextKnock();
}

// One knock for the next covered edge in N, S, E, W order (the order the words use), then re-arm
// for the following edge, if any.
function NextKnock()
{
	local XComSoundManager SoundMgr;
	local bool bLow;
	local int Dir;

	while (NextDir < 4 && (Pending & (class'XComWorldData'.const.COVER_North << NextDir)) == 0)
		NextDir++;
	if (NextDir >= 4)
	{
		Pending = 0;
		FlankedAfterKnocks();
		return;
	}
	Dir = NextDir;
	NextDir++;
	bLow = (Pending & (class'XComWorldData'.const.COVER_NLow << Dir)) != 0;

	SoundMgr = `SOUNDMGR;
	if (SoundMgr != none)
	{
		SoundMgr.PlaySoundEvent(CueKey(bLow, Dir));
		`log("X2Access: earcon played" @ CueKey(bLow, Dir), , 'X2Access');
	}
	else
		`log("X2Access: cover cue skipped - no sound manager", , 'X2Access');

	while (NextDir < 4 && (Pending & (class'XComWorldData'.const.COVER_North << NextDir)) == 0)
		NextDir++;
	if (NextDir < 4)
		SetTimer(FMax(EdgeSpacing, 0.05), false, nameof(NextKnock));
	else
	{
		Pending = 0;
		FlankedAfterKnocks();
	}
}

// The tone one knock-spacing after the last knock, so the two onsets do not fuse.
function FlankedAfterKnocks()
{
	if (bFlankPending)
		SetTimer(FMax(EdgeSpacing, 0.05) + 0.06, false, nameof(FlankedNow));
}

function FlankedNow()
{
	local XComSoundManager SoundMgr;

	if (!bFlankPending)
		return;
	bFlankPending = false;
	SoundMgr = `SOUNDMGR;
	if (SoundMgr != none)
	{
		SoundMgr.PlaySoundEvent(CUE_FLANKED);
		`log("X2Access: earcon played" @ CUE_FLANKED, , 'X2Access');
	}
	else
		`log("X2Access: flanked cue skipped - no sound manager", , 'X2Access');
}

// Direction is X2AccessTileReader's DIR_* order, which is the flag order: 0 north, 1 south,
// 2 east, 3 west.
static function string CueKey(bool bLow, int Dir)
{
	if (Dir == 2)
		return bLow ? CUE_LOW_EAST : CUE_HIGH_EAST;
	if (Dir == 3)
		return bLow ? CUE_LOW_WEST : CUE_HIGH_WEST;
	return bLow ? CUE_LOW_MID : CUE_HIGH_MID;
}

defaultproperties
{
	Mode=1
	EdgeSpacing=0.14
	SightOffset=0.12
	SelectDelay=0.45

	bHidden=true
	bCollideActors=false
	bBlockActors=false
	bCollideWorld=false
	RemoteRole=ROLE_None
}
