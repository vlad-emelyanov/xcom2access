// Pending two-turn attack zones (NS-137): the area a Codex Psi Bomb, an Avatar Dimensional Rift or
// an Archon (and Archon King) Blazing Pinions has marked and will hit when the next turn begins.
//
// SrcOrig facts this rests on:
//   - Stage one leaves an X2Effect_DelayedAbilityActivation on the caster. Its effect state keeps the
//     stage-one input context (target locations) and expires at the next turn begin of the caster's
//     player, when it fires stage two. The game draws a warning effect on the ground at each target
//     location until then. The turn count is held by the effect and drawn nowhere, so it is not spoken.
//   - The blast tiles come from X2AccessHelper.GetPendingArea, the query the tile cursor and the
//     scanner already use, so every surface agrees on the zone.
//   - Stage two removes the effect when it fires; a dead caster no longer counts (GetPendingArea).
//
// Everything here only reads game state and returns words; the callers speak.
class X2AccessPendingBlast extends Object;

// The localized name of the attack an effect state belongs to ("Psionic Bomb"), or "".
static function string AbilityNameOf(XComGameState_Effect EffectState)
{
	local X2AbilityTemplate AbilityTemplate;

	AbilityTemplate = class'XComGameState_Ability'.static.GetMyTemplateManager().FindAbilityTemplate(
		EffectState.ApplyEffectParameters.AbilityInputContext.AbilityTemplateName);
	if (AbilityTemplate == none)
		return "";
	return AbilityTemplate.LocFriendlyName;
}

// The name of the first stage that leads to this second-stage template, from the caster's own delayed
// effect (removed or not: stage two removes it as it fires), or "" for any other ability. Stage-two
// templates carry no localized name of their own, so the detonation line borrows this one.
static function string StageOneName(XComGameState_Unit SourceUnit, X2AbilityTemplate StageTwo)
{
	local XComGameState_Effect EffectState;
	local X2AbilityTemplate FirstTemplate;
	local string Result;

	if (SourceUnit == none || StageTwo == none)
		return "";
	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Effect', EffectState)
	{
		if (EffectState.ApplyEffectParameters.SourceStateObjectRef.ObjectID != SourceUnit.ObjectID)
			continue;
		FirstTemplate = class'XComGameState_Ability'.static.GetMyTemplateManager().FindAbilityTemplate(
			EffectState.ApplyEffectParameters.AbilityInputContext.AbilityTemplateName);
		if (FirstTemplate != none && FirstTemplate.TwoTurnAttackAbility == StageTwo.DataName)
			Result = FirstTemplate.LocFriendlyName;
	}
	return Result;
}

// The names of every pending attack whose zone holds this tile, joined as a clause list, or "".
static function string NamesAtTile(TTile Tile)
{
	local XComGameState_Effect EffectState;
	local array<TTile> Tiles;
	local string Result, Label;

	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Effect', EffectState)
	{
		Tiles.Length = 0;
		if (!class'X2AccessHelper'.static.GetPendingArea(EffectState, Tiles))
			continue;
		if (!class'X2AccessExplosives'.static.TileInList(Tiles, Tile))
			continue;
		Label = AbilityNameOf(EffectState);
		if (Label != "" && InStr(Caps(Result), Caps(Label)) == INDEX_NONE)
			class'X2AccessHelper'.static.AppendComma(Result, Label);
	}
	return Result;
}

// "in the blast zone of a pending Psionic Bomb" for a unit standing inside one, else "".
static function string ZoneWords(XComGameState_Unit Unit)
{
	local string Names;

	if (Unit == none)
		return "";
	Names = NamesAtTile(Unit.TileLocation);
	if (Names == "")
		return "";
	return class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.InPendingZone, Names);
}

// "Psionic Bomb zone" for the move preview's "ends in ..." clause, or "" when the tile is outside.
static function string ZoneKindsAtTile(TTile Tile)
{
	local string Names;

	Names = NamesAtTile(Tile);
	if (Names == "")
		return "";
	return class'X2AccessVocab'.static.FillS(class'X2AccessVocab'.default.PendingZoneKind, Names);
}

// The turn-start sentences: "Karlsen, Thompson in the blast zone of a pending Psionic Bomb", one per
// pending attack that holds a soldier, or "".
static function string ZoneLine()
{
	local XComGameState_Effect EffectState;
	local XComGameState_Unit Soldier;
	local array<TTile> Tiles;
	local string Result, Names, Label;

	foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Effect', EffectState)
	{
		Tiles.Length = 0;
		if (!class'X2AccessHelper'.static.GetPendingArea(EffectState, Tiles))
			continue;
		Label = AbilityNameOf(EffectState);
		if (Label == "")
			continue;

		Names = "";
		foreach `XCOMHISTORY.IterateByClassType(class'XComGameState_Unit', Soldier)
		{
			if (!Soldier.IsFriendlyToLocalPlayer() || !Soldier.IsSoldier() || !Soldier.IsAlive()
				|| Soldier.bRemovedFromPlay)
				continue;
			if (class'X2AccessExplosives'.static.TileInList(Tiles, Soldier.TileLocation))
				class'X2AccessHelper'.static.AppendComma(Names, class'X2AccessHelper'.static.ShortName(Soldier));
		}
		if (Names != "")
			class'X2AccessHelper'.static.AppendPart(Result, class'X2AccessVocab'.static.FillS2(
				class'X2AccessVocab'.default.PendingZoneNamed, Names, Label));
	}
	return Result;
}
