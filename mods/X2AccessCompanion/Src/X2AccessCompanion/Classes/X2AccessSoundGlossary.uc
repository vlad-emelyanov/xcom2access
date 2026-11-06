// X2AccessSoundGlossary
// The sound glossary's PLAY half (NS-094). The help (src/help_pages.cpp) names each of the mod's
// tones and, on Enter or the pad's A, asks this class to play it once. Same contract as
// X2AccessSaveReader: C++ calls PlayEntry on this class's default object via ProcessEvent (game
// thread, from the arbiter's tick drain) and reads NativeResult back right after the call returns.
// Nothing here runs on its own.
//
// Every tone goes through the path the game uses for it: the knocks, the line-of-sight tones and
// the flanked tone through the game's sound manager (PlaySoundEvent over the Highlander's cue
// table), the wall tones through X2AccessWallTones (a short preview of one voice, then back to
// silence). A looping cue is NEVER given to PlaySoundEvent.
//
// A cue counts as available only when the CURRENT sound manager's table holds it. Cues are
// registered per sound manager (Config/XComGameData.ini), and only the tactical one lists ours,
// so on the shell and the strategy layer the answer is 0 and native says the vocabulary word
// for unavailable instead of playing nothing in silence.
//
// The entry numbers are the glossary's order and MUST match kSoundEntries in help_pages.cpp.
//
// GC rule: this object is a CDO - value-typed state only, NEVER object references.

class X2AccessSoundGlossary extends Object;

// 1 when the tone was started, 0 when it could not be (no sound manager or cue not registered).
var string NativeResult;

const ENTRY_SIGHT_GAINED = 0;
const ENTRY_SIGHT_LOST = 1;
const ENTRY_HIGH_WEST = 2;
const ENTRY_HIGH_MID = 3;
const ENTRY_HIGH_EAST = 4;
const ENTRY_LOW_WEST = 5;
const ENTRY_LOW_MID = 6;
const ENTRY_LOW_EAST = 7;
const ENTRY_WALL_NORTH = 8;
const ENTRY_WALL_SOUTH = 9;
const ENTRY_WALL_EAST = 10;
const ENTRY_WALL_WEST = 11;
const ENTRY_FLANKED = 12;

// Whether the manager's cue table holds Key.
static function bool HasCue(XComSoundManager SoundMgr, string Key)
{
	local int Index;

	if (SoundMgr == none || Key == "")
		return false;
	Index = SoundMgr.SoundCues.Find('strKey', Key);
	return Index != INDEX_NONE && SoundMgr.SoundCues[Index].Cue != none;
}

// The cue key of an entry, or "" for a number outside the glossary.
static function string KeyOf(int Entry)
{
	switch (Entry)
	{
	case ENTRY_SIGHT_GAINED: return class'X2AccessTileReader'.const.CUE_SIGHT_GAINED;
	case ENTRY_SIGHT_LOST:   return class'X2AccessTileReader'.const.CUE_SIGHT_LOST;
	case ENTRY_HIGH_WEST:    return class'X2AccessCoverCues'.static.CueKey(false, class'X2AccessTileReader'.const.DIR_WEST);
	case ENTRY_HIGH_MID:     return class'X2AccessCoverCues'.static.CueKey(false, class'X2AccessTileReader'.const.DIR_NORTH);
	case ENTRY_HIGH_EAST:    return class'X2AccessCoverCues'.static.CueKey(false, class'X2AccessTileReader'.const.DIR_EAST);
	case ENTRY_LOW_WEST:     return class'X2AccessCoverCues'.static.CueKey(true, class'X2AccessTileReader'.const.DIR_WEST);
	case ENTRY_LOW_MID:      return class'X2AccessCoverCues'.static.CueKey(true, class'X2AccessTileReader'.const.DIR_NORTH);
	case ENTRY_LOW_EAST:     return class'X2AccessCoverCues'.static.CueKey(true, class'X2AccessTileReader'.const.DIR_EAST);
	case ENTRY_WALL_NORTH:   return class'X2AccessWallTones'.const.CUE_NORTH;
	case ENTRY_WALL_SOUTH:   return class'X2AccessWallTones'.const.CUE_SOUTH;
	case ENTRY_WALL_EAST:    return class'X2AccessWallTones'.const.CUE_EAST;
	case ENTRY_WALL_WEST:    return class'X2AccessWallTones'.const.CUE_WEST;
	case ENTRY_FLANKED:      return class'X2AccessCoverCues'.const.CUE_FLANKED;
	}
	return "";
}

// Play Entry once. NativeResult is "1" when it started, "0" otherwise.
function PlayEntry(int Entry)
{
	local XComSoundManager SoundMgr;
	local string Key;
	local int Played;

	Played = 0;
	SoundMgr = `SOUNDMGR;
	Key = KeyOf(Entry);
	if (HasCue(SoundMgr, Key))
	{
		if (Entry >= ENTRY_WALL_NORTH && Entry <= ENTRY_WALL_WEST)
			Played = class'X2AccessWallTones'.static.Preview(Entry - ENTRY_WALL_NORTH);
		else
		{
			SoundMgr.PlaySoundEvent(Key);
			`log("X2Access: earcon played" @ Key @ "glossary entry" @ Entry, , 'X2Access');
			Played = 1;
		}
	}
	NativeResult = string(Played);
}
