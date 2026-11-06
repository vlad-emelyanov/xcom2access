// X2AccessRanks
// The game's own rank names, paired short with full, for the speech normaliser
// (src/speech_normalise.cpp). Screen readers mangle the abbreviations the game prints ("Sq." is
// read as "square"), so native speaks the full name instead, and this class is where that table
// comes FROM: the localized RankNames and ShortNames of X2ExperienceConfig (the default table)
// and of every soldier class template, paired at the same rank index. Never an English table, so
// every language gets its own words.
//
// Same contract as X2AccessSaveReader: native calls DescribeRanks() on this class's default
// object via ProcessEvent (game thread, never while a movie plays, because it localizes) and
// reads NativeResult back right after the call returns. Nothing here runs on its own.
//
// Wire format: records joined by REC_SEP, each record SHORT FLD_SEP FULL. Native dedups, and it
// decides what is ambiguous (one short name for two full names across classes is not expanded).
//
// GC rule: this object is a CDO — value-typed state only, NEVER object references.

class X2AccessRanks extends Object;

// Written by every entry point; read by native immediately after the ProcessEvent returns.
var string NativeResult;

const REC_SEP = "~|~";
const FLD_SEP = "~:~";

function AddPair(string ShortName, string FullName)
{
	if (ShortName == "" || FullName == "")
		return;
	if (NativeResult != "")
		NativeResult $= REC_SEP;
	NativeResult $= ShortName $ FLD_SEP $ FullName;
}

// Empty until the template manager holds soldier classes; native retries.
function DescribeRanks()
{
	local X2SoldierClassTemplateManager Manager;
	local array<X2SoldierClassTemplate> Templates;
	local X2SoldierClassTemplate Template;
	local int Rank, Index, Count;

	NativeResult = "";

	Manager = class'X2SoldierClassTemplateManager'.static.GetSoldierClassTemplateManager();
	if (Manager == none)
		return;
	Templates = Manager.GetAllSoldierClassTemplates(false);
	if (Templates.Length == 0)
		return;

	// The default table: a rank name for a class with no table of its own.
	for (Rank = 0; Rank < class'X2ExperienceConfig'.static.GetMaxRank(); Rank++)
	{
		AddPair(class'X2ExperienceConfig'.static.GetShortRankName(Rank, ''),
			class'X2ExperienceConfig'.static.GetRankName(Rank, ''));
	}

	for (Index = 0; Index < Templates.Length; Index++)
	{
		Template = Templates[Index];
		if (Template == none)
			continue;
		Count = Min(Template.RankNames.Length, Template.ShortNames.Length);
		for (Rank = 0; Rank < Count; Rank++)
			AddPair(Template.ShortNames[Rank], Template.RankNames[Rank]);
	}
}
