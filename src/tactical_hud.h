#pragma once

// Shot-HUD narration — the tactical layer's targeting half (plan phase 1).
//
// While UITacticalHUD.m_isMenuRaised, the GAME owns the arrows, Tab, Shift and F1-F8: raising
// a shot is the one tactical mode where every steering key is already spoken for, and the layer
// claims nothing that steers. What it does instead is watch the selection the game maintains
// and say what changed — which ability, which target, at what odds — plus two on-demand keys
// that never move anything.
//
// Division of labor is the tile reader's, for the reason CLAUDE.md records: the tactical HUD
// retains no text (its panels are write-only pipes into Flash), so the widget tree supplies
// STRUCTURE and SELECTION while the companion CDO X2AccessTacticalReader supplies the WORDS,
// re-resolved from XCOMHISTORY. C++ owns the gate, the keys and the speech.
//
// Deliberately NOT a Graph recipe: nothing here is navigable. The navigable HUD is the ambient
// recipe (recipes/recipe_tactical.cpp), attached unfocused so the tile cursor keeps the arrows;
// this module keeps running under it — its gate is MenuNavigator::MenuAttached(), not
// IsAttached(), precisely so that recipe's permanent attachment does not stand it down.

namespace TacticalHUD {

/// Register key claims. Call during init, BEFORE the game hooks go live.
void Init();

/// Game-tick pump: refresh the targeting gate and run the change poll. Throttled internally —
/// safe to call many times per frame. Game thread only (it makes outbound ProcessEvent calls).
void OnTick();

/// Is the tactical HUD usable at all — mission running, nothing modal over it, no recipe
/// attached — whether or not the shot HUD is currently raised? Wider than the targeting gate the
/// claims above use, and shared rather than recomputed for the reason TileReader::IsActive() is:
/// two surfaces that answer this question separately will eventually answer it differently.
/// Reflects the last OnTick, so call it after this module's tick within a frame.
bool IsUsable();

/// Is a mission running at all — i.e. is UITacticalHUD on the screen stack? Unlike IsUsable()
/// this stays true under a pause menu, a dialogue box or an attached recipe, which is what makes
/// it the right edge for per-mission state: it rises once when the mission starts.
bool IsMissionActive();

/// Is the shot HUD raised (UITacticalHUD.m_isMenuRaised, on a usable HUD)? The targeting claims'
/// own gate, exported for the controller layer, which hands the game every steering button there.
/// Reflects the last OnTick.
bool IsTargeting();

/// A target-cycle press (a bumper in the targeting layer) the game handles itself. If the poll has
/// not answered it with a target line shortly after, the current target is read out, so the press
/// is never silent: the change went unseen, or a one-target ring had nowhere to move. Game thread.
void NoteTargetCycle();

/// NS-131: is the selected ability a free-aim one the pad has only SELECTED (controller mode, the
/// cursor targeting not raised yet, the "Free aim, no target. A to aim" state)? From the last poll.
bool IsFreeAimPending();

/// Say the current target / ability line again (the same read the unanswered-cycle fallback makes).
/// Game thread.
void AnnounceCurrent();

} // namespace TacticalHUD
