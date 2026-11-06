// Bounded re-check of destroyed cover. The block-complete check reads the tile cover flags the
// moment the action's visualization finishes, and on 2026-11-06 a grenade that named 36 damage
// tiles read 0 tiles that lost cover (Launch log, cover check frame 344). When the damage state
// lists destroyed actors beside a tile that had cover but the flags show nothing yet, this actor
// polls the stored tiles every PollSeconds for up to MaxPolls polls (2 s), speaks the line once
// as soon as the world data shows the loss, and on the last poll falls back to the damage state.
//
// An Actor because a static function cannot hold a timer, and spawned on demand with iteration
// rather than a cached reference, the same pattern as X2AccessCoverCues. It holds value types
// only (a string and ints), never an object reference.
class X2AccessCoverWatch extends Actor;

const POLL_SECONDS = 0.25;
const MAX_POLLS = 8;

// The snapshot of the action being watched, its history frame, and the polls spent so far.
var string Before;
var int Frame;
var int Polls;
var int bArmed;

static function X2AccessCoverWatch Get()
{
	local WorldInfo WI;
	local X2AccessCoverWatch Watch;

	WI = class'WorldInfo'.static.GetWorldInfo();
	if (WI == none)
		return none;
	foreach WI.DynamicActors(class'X2AccessCoverWatch', Watch)
		return Watch;
	Watch = WI.Spawn(class'X2AccessCoverWatch');
	if (Watch == none)
		`log("X2Access: cover watch actor failed to spawn", , 'X2Access');
	return Watch;
}

// Start watching an action's snapshot. A watch still running for an earlier action is settled
// first (its last-poll verdict is spoken now), so each action speaks at most once and in order.
static function Arm(string SnapshotBefore, int SnapshotFrame)
{
	local X2AccessCoverWatch Watch;

	Watch = Get();
	if (Watch == none)
		return;
	if (Watch.bArmed != 0)
		Watch.Finish();
	Watch.Before = SnapshotBefore;
	Watch.Frame = SnapshotFrame;
	Watch.Polls = 0;
	Watch.bArmed = 1;
	`log("X2Access: cover watch armed frame" @ SnapshotFrame, , 'X2Access');
	Watch.SetTimer(POLL_SECONDS, false, nameof(Poll));
}

function Poll()
{
	local int bDone;

	if (bArmed == 0)
		return;
	Polls++;
	bDone = class'X2AccessTacticalEvents'.static.CoverRecheck(Before, Frame, Polls, Polls >= MAX_POLLS);
	if (bDone != 0)
	{
		bArmed = 0;
		Before = "";
		return;
	}
	SetTimer(POLL_SECONDS, false, nameof(Poll));
}

// Settle now: one last read with the state fallback, then stop.
function Finish()
{
	ClearTimer(nameof(Poll));
	if (bArmed != 0)
		class'X2AccessTacticalEvents'.static.CoverRecheck(Before, Frame, Polls + 1, true);
	bArmed = 0;
	Before = "";
}

defaultproperties
{
	bHidden=true
}
