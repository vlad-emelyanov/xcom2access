#pragma once

// The navigator, v1 (spec §7): wires claimed keys to kernel operations and owns all speech for
// graph-driven screens. Hosts the screen recipes — the main menu (UIFinalShell) and the
// settings screen (UIOptionsPCScreen: tab strip, typed setting rows with Left/Right value
// adjust and a live value watch, bottom buttons) — probing for the topmost ready screen and
// attaching one recipe at a time.

#include <cstdint>

namespace MenuNavigator {

/// Register key claims and install the announcer's host hooks. Call during init, BEFORE the
/// game hooks go live (claims are registered into the arbiter).
void Init();

/// Game-tick pump: poll screen activity (attach/detach), run the frame differ. Throttled
/// internally — safe to call many times per frame.
void OnTick();

/// True while a recipe is attached — INCLUDING the ambient tactical recipe, which is attached
/// for a whole mission while claiming nothing. Callers that mean "may I read this surface" or
/// "is the graph taking the keys" want OwnsInput() or MenuAttached() below; this stays the raw
/// attach bit for diagnostics and for surfaces the ambient recipe can never share a screen with.
bool IsAttached();

/// A recipe is attached AND focused — the graph's claims are live and the arrows, Tab, Enter and
/// Space belong to it. For every menu recipe this equals IsAttached(); the ambient tactical
/// recipe attaches unfocused and only owns input after Tab. This is the gate the tile
/// cursor and the legacy X2Access_Speak mute key off: a graph that is not consuming keys and not
/// speaking is not "owning the surface", however long it stays attached.
bool OwnsInput();

/// The load list's delegate fired (UILoadGame.ReadSaveGameComplete, called by the engine's native
/// LoadGame): the list pops itself next and the shell menu under it must attach quietly. Same
/// window as a recipe's own load press, so it covers a mouse click, which reaches
/// UILoadGame.OnAccept script to script where nothing of ours can see it. Game thread only.
void NoteLoadCompleting();

/// A NON-AMBIENT recipe is attached — a menu or modal took the surface outright (pause menu,
/// dialog, hacking never comes here). The tactical layer's own producers (the targeting poll,
/// free aim) gate on this rather than IsAttached(), because the ambient tactical recipe being
/// attached is their NORMAL state, not a takeover.
bool MenuAttached();

/// The attached screen is the Labs research list, where the pad's right stick reads the details
/// (NS-121). A flag read; the menu help adds its sentence while this holds.
bool ResearchPadDetailsActive();

/// The attached screen is Engineering's Build Items, where the pad's bumpers change the category
/// and the right stick reads the details (NS-125). A flag read, for the menu help.
bool BuildItemsPadActive();

/// GetTickCount64 of the last time the pause menu recipe detached, 0 when it never has. Lets the
/// tactical layer tell that its HUD came back because the pause menu closed.
uint64_t PauseDetachedMs();

/// The attached recipe's log name ("main menu", "settings", …), or null when detached.
/// Diagnostics: IsAttached() alone cannot tell "the right recipe took the screen" from "a recipe
/// whose probe matched too eagerly did".
const char* AttachedRecipeName();

} // namespace MenuNavigator
