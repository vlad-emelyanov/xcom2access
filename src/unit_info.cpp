#include "unit_info.h"
#include "script_call.h"
#include "input_arbiter.h"
#include "narrator.h"
#include "tactical_hud.h"
#include "tutorial_reader.h"
#include "ue3_reflection.h"
#include "vocab.h"
#include "keyboard_gate.h"
#include "log.h"
#include "menu_navigator.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <string>

namespace UnitInfo {

namespace {

constexpr const char* kReaderClass = "X2AccessUnitReader";

// The same 150 ms every other tactical poll uses: fast enough that a soldier cycled with Tab is
// spoken before the player presses again, cheap enough to leave running for a whole mission.
constexpr uint64_t kPollIntervalMs = 150;

// One outbound call to the companion reader; the result is whatever it wrote to NativeResult.
// Runs from the frame pump or the arbiter's tick drain — both the game thread, which is what
// outbound ProcessEvent requires. Returns false only when the call could not be MADE; an empty
// result is a deliberate "nothing to say" and the poll relies on it every tick.
bool Call(const char* funcName, std::string* out)
{
    void* cdo = GameUI::FindCompanionCDO(kReaderClass);
    if (!cdo)
        return false; // FindCompanionCDO already logs the miss (companion mod not loaded)
    // No-parameter functions still get a zeroed buffer — ProcessEvent copies ParmsSize bytes
    // out of whatever it is handed.
    int64_t zeros[2] = {};
    if (!GameUI::CallScriptFunction(cdo, funcName, zeros)) {
        LOG_WARN("UnitInfo: outbound call %s failed", funcName);
        return false;
    }
    if (out)
        *out = UE3Reflect::ReadStringProperty(reinterpret_cast<UObject*>(cdo), "NativeResult");
    return true;
}

// A pressed key must never be silent, so this says so when the companion is missing entirely —
// the one case the poll path swallows. funcName is the companion function that answers the key.
void Announce(const char* funcName)
{
    std::string line;
    if (!Call(funcName, &line)) {
        Narrator::Say(Narrator::Channel::Aid, Vocab::SurfaceUnavailable(Vocab::SurfaceUnitReader));
        return;
    }
    if (!line.empty())
        Narrator::Say(Narrator::Channel::Aid, line);
}

// A soldier-cycle press (pad bumper in the World layer, or E / Q): when it was seen, 0 when answered
// or none. RECORDED by an observer inside the window procedure and by the gamepad tick; acted on only
// from OnTick. The cycle itself stays the game's (never claimed): the poll narrates a switch, and
// this only answers the press the poll had nothing to say about (NS-087).
std::atomic<uint64_t> gSwitchPressMs{0};

// Past this with no selection line spoken since the press, the companion is asked whether the game
// had nobody else to switch to. Longer than the poll interval plus the visualizer's own settle.
constexpr uint64_t kNoSwitchWindowMs = 600;
constexpr uint64_t kSwitchGiveUpMs = 3000;

} // namespace

void NoteSwitchPress()
{
    gSwitchPressMs.store(GetTickCount64(), std::memory_order_relaxed);
}

void Init()
{
    using namespace InputArbiter;

    // Active across the whole tactical HUD window rather than world mode alone: "how many
    // actions do I have left" and "am I still concealed" are questions the player asks WHILE
    // deciding a shot, and the shot HUD's own two keys are both about the target rather than
    // about the shooter. Shared with TacticalHUD rather than recomputed, for the reason the
    // scanner shares TileReader::IsActive() — surfaces that answer the same question separately
    // eventually answer it differently.
    auto active = [] { return TacticalHUD::IsUsable(); };

    // Semicolon. Unbound in every input section of DefaultInput.ini: the only two lines in that
    // file mentioning it at all are WidgetInputAliases character lists for the editor's edit
    // boxes, which bind no command. So this displaces nothing — not even a Ctrl chord, and it
    // needs no leniency argument of the kind the bare letters do.
    //
    // Auto-repeat off, matching every other re-read key in the layer: a held key would only
    // stutter the same line over itself.
    RegisterClaim({VK_OEM_1, ModNone, active,
        [](const InputArbiter::KeyEvent& e) {
            if (e.down && !e.repeat)
                Announce("AnnounceUnit");
        },
        "unit info: selected unit"});

    // I — the squad brief: how many enemies are in view, who can still act and who is done, and the
    // reinforcement and mission timers when the HUD draws them. One of the two free bare letters; the
    // other claim on it is the tutorial reader's re-read, so the two gates are EXCLUSIVE by
    // construction: this one requires the tutorial reader to hold neither the key (a modal box is up,
    // or the tutorial HUD is) nor the mission, and never fires while the shot HUD is raised, where
    // the game owns the arrows, Tab and F1-F8 and a brief would only talk over the target. Every
    // term is a flag read, which is all a claim's activeWhen may do (it runs in the window
    // procedure). Bare I is unbound in every input section (docs/input-map.md), so it displaces
    // nothing and needs no leniency argument.
    RegisterClaim({'I', ModNone,
        [] {
            return TacticalHUD::IsUsable() && !TacticalHUD::IsTargeting()
                && !TutorialReader::OwnsRereadKey() && !TutorialReader::InTutorialMission();
        },
        [](const InputArbiter::KeyEvent& e) {
            if (e.down && !e.repeat)
                Announce("AnnounceSquad");
        },
        "unit info: squad brief"});

    // E and Q are the game's own next and previous soldier here (the companion's config moved the
    // commands onto them), so they are OBSERVED, never claimed: the observer records the press and
    // changes nothing, and the tick decides whether it needs an answer. Same gate as the claims
    // above, minus targeting, where the same keys cycle targets and the shot HUD answers them.
    RegisterObserver(Observer{
        [](const KeyEvent& e) {
            if (e.down && !e.repeat && e.mods == ModNone && (e.vk == 'E' || e.vk == 'Q')
                && TacticalHUD::IsUsable() && !TacticalHUD::IsTargeting())
                NoteSwitchPress();
        },
        nullptr, "unit info: soldier cycle press"});

    LOG_INFO("UnitInfo: claims registered");
}

void OnTick()
{
    static uint64_t sLastMs = 0;
    static bool sInMission = false;

    // ⛔ The reset edge is the MISSION, not usability. IsUsable() drops on every pause menu,
    // every confirmation dialogue and every cinematic pod reveal — resetting there would
    // re-announce the same soldier each time one of those closed, which on a reveal-heavy map
    // is most of them. IsMissionActive() rises once when the mission starts, and that is when
    // last mission's selection has to be forgotten: object IDs live in the campaign's history
    // and a soldier keeps hers across missions, so without this the first selection of the next
    // mission can match the last of the previous one and never be spoken.
    bool inMission = TacticalHUD::IsMissionActive();
    if (inMission != sInMission) {
        sInMission = inMission;
        if (inMission)
            Call("ResetSelection", nullptr);
    }

    // The pause menu closing over a running mission: the HUD comes back and a sighted player sees the
    // soldier panel again. The controller path has its own answer for that return, so this is mouse
    // mode's. Forgetting the selection makes the poll below read the soldier out once (NS-104).
    static bool sWasUsable = false;
    const bool usable = TacticalHUD::IsUsable();
    if (usable && !sWasUsable && inMission && !KeyboardGate::ControllerMode()) {
        const uint64_t paused = MenuNavigator::PauseDetachedMs();
        if (paused && GetTickCount64() - paused < 3000) {
            LOG_INFO("UnitInfo: mission HUD back after the pause menu - re-reading the selection");
            Call("ResetSelection", nullptr);
        }
    }
    sWasUsable = usable;

    if (!usable) {
        gSwitchPressMs.store(0, std::memory_order_relaxed);
        return;
    }

    uint64_t now = GetTickCount64();
    if (now - sLastMs < kPollIntervalMs)
        return;
    sLastMs = now;

    // The press a poll line answered, or one that is stale, is dropped; one with no line after the
    // window is asked about (the companion says it only when no other soldier could act).
    static uint64_t sLastLineMs = 0;
    std::string line;
    if (Call("PollSelection", &line) && !line.empty()) {
        // Focus, not Combat: the player pressed Tab, and the scrollback ring should show this as a
        // selection change rather than an event. Routing is the same either way.
        Narrator::Say(Narrator::Channel::Focus, line);
        sLastLineMs = now;
    }

    uint64_t pressed = gSwitchPressMs.load(std::memory_order_relaxed);
    if (pressed) {
        // The press may have been recorded after this tick read `now`: never let the difference wrap.
        const uint64_t age = pressed > now ? 0 : now - pressed;
        if (sLastLineMs >= pressed || age > kSwitchGiveUpMs) {
            gSwitchPressMs.compare_exchange_strong(pressed, 0);
        } else if (age >= kNoSwitchWindowMs) {
            if (gSwitchPressMs.compare_exchange_strong(pressed, 0)) {
                std::string reply;
                if (Call("AnnounceNoSwitch", &reply) && !reply.empty())
                    Narrator::Say(Narrator::Channel::Focus, reply);
            }
        }
    }
}

} // namespace UnitInfo
