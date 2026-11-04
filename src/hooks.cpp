#include "hooks.h"
#include "sdk_globals.h"
#include "dev_server.h"
#include "event_dispatch.h"
#include "input_arbiter.h"
#include "gamepad.h"
#include "keyboard_gate.h"
#include "menu_navigator.h"
#include "game_ui.h"
#include "tile_reader.h"
#include "avenger.h"
#include "resource_strip.h"
#include "doom_meter.h"
#include "geo_scanner.h"
#include "dropship.h"
#include "text_input.h"
#include "tactical_hud.h"
#include "unit_info.h"
#include "objective_reader.h"
#include "hacking_screen.h"
#include "transient_reader.h"
#include "movie_subtitles.h"
#include "tutorial_reader.h"
#include "narrator.h"
#include "process_event_hook.h"
#include "flash_shadow.h"
#include "ue3_reflection.h"
#include "tts.h"
#include "vocab.h"
#include "log.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// SDK types for event handler lambdas
#include "GameDefines.hpp"
#include "SDK_HEADERS/Core_structs.hpp"
#include "SDK_HEADERS/Core_classes.hpp"

namespace Hooks {

// A cold boot (first launch after a mod deploy recompiles/loads script packages) can take
// well over 30 s before GNames crosses the validation threshold — verified live 2026-08-19:
// a run that timed out at 30 attempts had a fully-populated table shortly after. Two minutes
// of patience costs nothing (background init thread); giving up early kills the whole mod.
static constexpr int SDK_INIT_MAX_ATTEMPTS = 120;
static constexpr int SDK_INIT_RETRY_MS = 1000;

// Cached pointer to the X2AccessCompanion UIScreenListener instance.
// Set when X2Access_Speak fires; used by Input for on-demand reads.
static UObject* sActiveListener = nullptr;

// SEH-safe helper to log an object name (no C++ destructors in SEH scope)
static void SafeLogObjectName(const char* prefix, UObject* obj) {
    char buf[512] = {};
    __try {
        // Read object name through FName — just the short name, no std::string
        FName& fname = obj->Name;
        if (fname.IsValid()) {
            FNameEntry* entry = FName::Names()->at(fname.GetDisplayIndex());
            if (entry) {
                _snprintf_s(buf, sizeof(buf) - 1, "%s %s", prefix, entry->GetAnsiName());
                LOG_INFO("%s", buf);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        // Silently skip
    }
}

// Register initial event handlers for discovery and accessibility.
static void RegisterEventHandlers() {
    // The per-frame pump rides ProcessEvent traffic (a handler named "Tick" only fires if some
    // script actor implements Tick — the main menu has none). Runs on the game thread, where
    // UI reads and ProcessEvent calls are legal.
    EventDispatch::SetFramePump([]() {
        static uint64_t sLastMs = 0;
        uint64_t now = GetTickCount64();
        if (now - sLastMs < 16) // once per frame-ish; ProcessEvent fires thousands of times/s
            return;
        sLastMs = now;
        try {
            // First: the dev harness's queued jobs. Ahead of everything else so /status still
            // answers on a frame where a subsystem below is misbehaving — the harness is most
            // useful precisely when the thing it is observing is broken.
            DevServer::Pump();
            // The Flash command-queue capture installs itself the first frame UIMovie
            // resolves, then costs one bool. It has to be early and unconditional: a panel's
            // words go past exactly once, on the frame it paints, which for a popup is well
            // before any recipe attaches to read them.
            FlashShadow::OnTick();
            // Deferred FName resolution scans GNames — once a second is plenty, and hammering
            // it every pump while GNames is still growing during load is asking for faults.
            static uint64_t sLastRetryMs = 0;
            if (now - sLastRetryMs >= 1000) {
                sLastRetryMs = now;
                EventDispatch::RetryPending();
            }
            // Install the window subclass once the game window exists, then drain claimed
            // key events.
            InputArbiter::OnTick();
            // The controller feeds the same claims, so its presses drain on the next pass.
            Gamepad::OnTick();
            // Controller mode drops the keyboard in the engine; keep it alive.
            KeyboardGate::OnTick();
            // After input (so this frame's key operations have spoken), the navigator's
            // attach/detach poll and frame differ.
            MenuNavigator::OnTick();
            // The tile cursor's active-gate refresh (reads only; throttled internally).
            TileReader::OnTick();
            // The shot HUD's targeting poll. After the tile reader, whose gate it mirrors:
            // exactly one of the two is claiming keys at any moment.
            TacticalHUD::OnTick();
            // The selected unit's change poll — who Tab just moved you to. Immediately after
            // TacticalHUD, whose two gates it reads: this must see THIS frame's answer, not
            // last frame's, or the first poll of a mission runs against a stale mission flag.
            UnitInfo::OnTick();
            // The objectives key's gate. Reads only (a stack walk and one pointer), and it is
            // the whole cost this surface pays when nobody presses the key.
            ObjectiveReader::OnTick();
            // The hacking overlay's announce-once poll. Same family, same gate: while the pad
            // is up the tile cursor's gate reports it as the blocker, so this is the one
            // surface claiming keys.
            HackingScreen::OnTick();
            // The tutorial's text surfaces (modal, world messages, HUD blade) and its silent
            // on-rails rejections. Only the tutorial mission has an XComTutorialMgr, so every
            // other mission pays one cached pointer check here.
            TutorialReader::OnTick();
            // The transient surfaces: the narrative commlink subtitle, the toast stack and the
            // strategy help blade. Deliberately LAST of the readers and on the slowest interval
            // (250 ms) — nothing here answers a keypress, and its lines queue on the Combat
            // channel behind whatever the surfaces above have already said. Runs in every layer,
            // shell included, because story dialogue plays in all of them.
            TransientReader::OnTick();
            // The OTHER subtitle system: what the engine draws over a full-screen .bk2. Next to
            // TransientReader because the two divide the game's dialogue between them — the
            // commlink for in-engine scenes, this for pre-rendered cinematics — and they can
            // never both be showing, so their lines cannot collide. Costs a pointer read and one
            // uncontended lock whenever no movie is up, which is nearly always.
            MovieSubtitles::OnTick();
            // The Avenger's ant farm. Its gate is a plain "is UIFacilityGrid the current
            // screen", so outside the strategy layer this is one stack walk and no more.
            Avenger::OnTick();
            // The resource strip's hotkey gate. Right after the ant farm because it is that
            // screen's only route to the strip, and because both are cheap outside the strategy
            // layer — this is one stack walk and a pointer read whenever no HUD is up.
            ResourceStrip::OnTick();
            // The Avatar meter's change watch. Outside the recipe because a doom sequence runs
            // in flight mode, where the tray recipe stands down; off the geoscape it is one
            // stack walk.
            DoomMeter::OnTick();
            // The geoscape clock's edges (scan started or stopped, the Avenger departing) and the
            // game's reason when Space cannot start a scan. Outside the recipe for the same reason
            // as the doom watch: a flight detaches the tray recipe.
            GeoScanner::OnTick();
            // The Skyranger load screen. Deliberately AFTER TransientReader: the dropship's own
            // narrative moment starts within a beat of the briefing appearing, and the arrival
            // block queues behind Central rather than over him. Off the transition map this is
            // two stack walks and nothing else.
            Dropship::OnTick();
            // The text-entry dialog (naming a save). Narrate-only and claims one key, so it
            // never contends with the navigator — which has no recipe for this screen precisely
            // because a recipe's claims would eat the keys the player is typing with.
            TextInput::OnTick();
            // Last: drain the companion's queued combat narration and flush the speech queue.
            // After every producer above, so a line queued this frame goes out this frame rather
            // than waiting a tick behind the event that caused it.
            Narrator::OnTick();
        } catch (...) {
            // Never leak a throw into the game's frame (spec §7.9); subsystems log their own.
        }
    });

    EventDispatch::Register("OnInit", [](UObject* obj, UFunction*, void*) {
        // Skip Default__ objects (Class Default Objects) — they spam on load
        char buf[256] = {};
        __try {
            FName& fname = obj->Name;
            if (fname.IsValid()) {
                FNameEntry* entry = FName::Names()->at(fname.GetDisplayIndex());
                if (entry) {
                    const char* name = entry->GetAnsiName();
                    if (name && name[0] == 'D' && name[1] == 'e' && name[2] == 'f'
                        && name[3] == 'a' && name[4] == 'u' && name[5] == 'l'
                        && name[6] == 't' && name[7] == '_' && name[8] == '_')
                        return; // Skip Default__ objects
                    _snprintf_s(buf, sizeof(buf) - 1, "Hooks: OnInit on %s", name);
                    LOG_INFO("%s", buf);
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    });

    // The load list's completion delegate. The engine's native LoadGame calls it (a native to
    // script dispatch, so the hook sees it), whichever input started the load — the mouse click
    // included, which the recipe's own press hook cannot see. Handlers run before the function
    // body, so the quiet window opens before the list pops and uncovers the shell menu.
    // A failed read (bWasSuccessful false) loads nothing: the list stays up with the game's error
    // dialog, so no quiet window opens, or backing out to the main menu inside it would be silent.
    EventDispatch::Register("ReadSaveGameComplete", [](UObject* obj, UFunction*, void* params) {
        if (!params || !GameUI::IsScreenKindOf(obj, "UILoadGame"))
            return;
        // bWasSuccessful is bit 0 of the block's first word (pinned in sdk_layout_checks.cpp).
        if ((*static_cast<const uint32_t*>(params) & 1u) == 0)
            return;
        MenuNavigator::NoteLoadCompleting();
    });

    // X2Access_Speak — fired by the X2AccessCompanion UnrealScript mod
    // when it has text ready for TTS (focus change, screen open, etc.)
    EventDispatch::Register("X2Access_Speak", [](UObject* obj, UFunction*, void*) {
        // Cache the listener for on-demand reads (e.g., ? key nav help)
        sActiveListener = obj;

        // The legacy ownership gate (spec §10.5): while a graph screen owns the surface, the
        // UnrealScript narration stands down — one keypress, one voice. OwnsInput, not
        // IsAttached: the ambient tactical recipe is attached for a whole mission while
        // claiming nothing, and muting every legacy listener for that long would be a
        // regression the split never asked for.
        if (MenuNavigator::OwnsInput())
            return;

        // ⛔ The four shell listeners whose screens a recipe now covers speak BEFORE that recipe
        // can attach (a listener's OnInit fires the frame the screen opens, the navigator settles
        // two polls later), so every shell arrival came out as the listener's line, then its
        // focus poll's stray row ("Veteran selected", then "Rookie" on the difficulty screen; the
        // narrative screen's row description ahead of its title; "Main menu. NEW GAME" ahead of
        // the recipe's own "Main menu"), and then the recipe's title and landing as well. The
        // recipe is the one voice for these screens. The listener still runs for its side effects.
        // The main-menu listener is muted outright (NS-048): it is bound to UIFinalShell, which the
        // recipe covers, and the old "only while the shell is findable" test leaked — OnReceiveFocus
        // fires inside the stack's own Pop, when the walk can read blank, so coming back from Load
        // Game said "Main menu. NEW GAME" and then the recipe's "Main menu" and "NEW GAME, button".
        // The recipe is the only source of the arrival line, at boot as on every return.
        static const char* const kRecipeCovered[]
            = {"UIScreenListener_Difficulty", "UIScreenListener_NarrativeContent",
                "UIScreenListener_SoundtrackPicker", "UIScreenListener_MainMenu"};
        for (const char* covered : kRecipeCovered) {
            if (GameUI::IsScreenKindOf(obj, covered))
                return;
        }

        std::string text = UE3Reflect::ReadStringProperty(obj, "AccessibilityData");
        if (!text.empty()) {
            LOG_INFO("Hooks: X2Access_Speak -> \"%s\"", text.c_str());
            // Focus, through the Narrator rather than TTS directly: a legacy listener fires on a
            // screen or selection change, and going through the queue keeps it in order with
            // whatever else this frame produced (speaking straight to the backend jumped it
            // ahead). It also puts these lines in the scrollback ring.
            Narrator::Say(Narrator::Channel::Focus, text);
        } else {
            LOG_WARN("Hooks: X2Access_Speak fired but AccessibilityData was empty");
        }
    });
}

std::string ReadListenerProperty(const char* propName) {
    if (!sActiveListener)
        return "";
    return UE3Reflect::ReadStringProperty(sActiveListener, propName);
}

// ⚠ The three boot lines below are the deliberate exception to "all speech goes through the
// Narrator", and the only one left in this file. Two reasons, and the second is the durable one.
// This runs on the background INIT thread (the SDK retry loop sleeps in it for up to two
// minutes), and Narrator::Say declares itself game-thread only. And they report the MOD's own
// state before any producer can have queued a thing — so the queue has nothing to order them
// against, and the scrollback ring, which answers "what happened in the game", is not where they
// belong. X2Access_Speak above is the opposite case and does go through the Narrator: it fires
// from the ProcessEvent hook, on the game thread, about the game.
void Init() {
    LOG_INFO("Hooks: Starting SDK initialization (up to %d attempts)...", SDK_INIT_MAX_ATTEMPTS);

    bool sdkReady = false;
    for (int attempt = 1; attempt <= SDK_INIT_MAX_ATTEMPTS; attempt++) {
        if (SDK::Init()) {
            sdkReady = true;
            LOG_INFO("Hooks: SDK initialized on attempt %d", attempt);
            break;
        }

        if (attempt < SDK_INIT_MAX_ATTEMPTS) {
            LOG_DEBUG("Hooks: SDK init attempt %d/%d failed, retrying in %dms...",
                      attempt, SDK_INIT_MAX_ATTEMPTS, SDK_INIT_RETRY_MS);
            Sleep(SDK_INIT_RETRY_MS);
        }
    }

    if (!sdkReady) {
        LOG_ERROR("Hooks: SDK initialization failed after %d attempts — game hooks disabled",
                  SDK_INIT_MAX_ATTEMPTS);
        return;
    }

    // Initialize event dispatch and register handlers
    EventDispatch::Init();
    RegisterEventHandlers();

    // Install the ProcessEvent vtable hook
    if (ProcessEventHook::Install()) {
        LOG_INFO("Hooks: ProcessEvent hook active — intercepting game events");
    } else {
        LOG_ERROR("Hooks: ProcessEvent hook installation failed");
    }
}

void Shutdown() {
    ProcessEventHook::Remove();
    EventDispatch::Shutdown();
    SDK::Shutdown();
}

} // namespace Hooks
