#include "avenger.h"
#include "game_ui.h"
#include "input_arbiter.h"
#include "menu_navigator.h"
#include "narrator.h"
#include "ue3_reflection.h"
#include "vocab.h"
#include "log.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdint>
#include <string>

namespace Avenger {

namespace {

constexpr const char* kReaderClass = "X2AccessAvengerReader";

// Poll cadence. The same 150 ms the shot HUD and the tile cursor use — fast enough that a room
// stepped onto is spoken before the next arrow, cheap enough to leave running for a whole
// strategy session. It only runs while the ant farm is the current screen, so the geoscape, the
// shell and every other screen pay one stack walk here and no outbound call at all.
constexpr uint64_t kPollIntervalMs = 150;
constexpr int kFirstPollSettle = 2; // polls skipped after the grid becomes current (see OnTick)

// The claim's active predicate result, recomputed on the tick. The arbiter evaluates activeWhen
// inside the window procedure, so it must stay a flag read — the screen-stack walk behind it
// belongs on the tick, the same discipline as every other surface in this project.
bool gActive = false;

// The grid is the current, interactive screen — BEFORE the question of who owns the keys. Two
// consumers, two answers: the navigator's layer-toggle claims want this (the layer must be
// enterable whether or not it is already focused), while the poll and the Delete key above want
// this AND the layer not owning input, which is gActive.
bool gGridCurrent = false;

// One outbound call to the companion reader, then speak whatever it wrote to NativeResult.
// An empty result is a deliberate "nothing to say": the poll uses it on every tick where the
// selection has not moved.
//
// Focus channel, like the shot HUD's selection readout: this is the answer to a key the player
// just pressed, and the scrollback ring should show it as a selection change.
void Call(const char* funcName, Narrator::Channel channel)
{
    // The shared helper logs both a missing companion and a failed call. Stay silent on the
    // poll path either way; the key handler below is the one that owes the player an answer.
    std::string result;
    if (!GameUI::CallCompanion(kReaderClass, funcName, nullptr, &result))
        return;

    // Strip markup. The strategy layer's own text is COLOURED — GetQueueMessage hands the
    // Armory's crew line back as "Солдаты: <font color='#53b45e'>Доступно: 11, </font>…" and
    // UpdateLockedRoom runs m_strLockedLabel through GetColoredText — so every one of those
    // tags reached speech verbatim on the first live run. The colours carry no information the
    // words do not (the counts are already labelled), which is why this is a strip rather than
    // the translation the tutorial reader's <img> markup needs.
    result = GameUI::CleanText(result);
    if (!result.empty())
        Narrator::Say(channel, result);
}

// A pressed key must never be silent, so the on-demand handler says so when the companion is
// missing entirely — the one case Call() swallows.
void OnAnnounce(const InputArbiter::KeyEvent& e)
{
    if (!e.down || e.repeat) // a held key would only stutter the same line over itself
        return;
    if (!GameUI::FindCompanionCDO(kReaderClass)) {
        Narrator::Say(Narrator::Channel::Aid, Vocab::SurfaceUnavailable(Vocab::SurfaceAvengerReader));
        return;
    }
    Call("AnnounceRoom", Narrator::Channel::Aid);
}

// ---- the pad's soldier cycle (LT + RB / LT + LB on the armory family) ----
//
// The game cycles the soldier on the bumpers (and Tab / LeftShift, E / Q under our config), but
// in the Menu layer the bumpers are our section change, so a pad player had no way to switch
// soldiers at all (live 2026-11-03). The gamepad maps LT + RB / LT + LB to F14 / F13, keys no
// physical keyboard path uses here, and this claim hands the top screen the game's OWN bumper
// command, so every gate it applies stays the game's. The keyboard keeps E / Q, untouched.
constexpr uint8_t kSoldierNextVk = VK_F14;
constexpr uint8_t kSoldierPrevVk = VK_F13;
constexpr const char* kArmoryReaderClass = "X2AccessArmoryReader";

bool gSoldierCycleScreen = false; // published from the tick for the claim's activeWhen

// One poll of the companion's cycle watch, called every tick while an armory-family screen is
// on top. The companion answers with the new soldier's line only when the soldier changed since
// its last poll, so this is the ONE place the cycle is spoken, whichever input made it: the pad's
// LT + RB / LT + LB, a keyboard E / Q, or a mouse click. (The pad's send used to read the screen
// right after the command and compare; the game switched the soldier, but a keyboard E, which
// never passed through here, stayed silent.)
void PollSoldierCycle(bool onScreen)
{
    // Polls with no armory-family screen anywhere on the stack before the baseline is dropped.
    // Not one: the stack walk goes blank for a poll or two while a screen re-pushes itself, and
    // the promotion screen does exactly that on a cycle, so a reset on the first blank poll
    // forgot the soldier it had just left and the cycle was never said (live 2026-11-04).
    constexpr int kResetAfterPolls = 10;
    static int sOffStackPolls = 0;
    const bool onStack = onScreen || GameUI::SoldierCycleScreenOnStack();
    if (onScreen) {
        std::string who;
        if (GameUI::CallCompanion(kArmoryReaderClass, "DescribeCycledSoldier", nullptr, &who)) {
            who = GameUI::CleanText(who);
            if (!who.empty()) {
                LOG_INFO("Avenger: soldier cycle seen, speaking '%s'", who.c_str());
                Narrator::Say(Narrator::Channel::Focus, who);
            }
        }
    }
    if (onStack) {
        sOffStackPolls = 0;
    } else if (sOffStackPolls < kResetAfterPolls && ++sOffStackPolls == kResetAfterPolls) {
        // Every armory-family screen is gone, not just covered by a popup: the next visit starts
        // from its own baseline instead of announcing the soldier it opens on.
        LOG_INFO("Avenger: no armory screen on the stack for %d polls, cycle baseline dropped",
            kResetAfterPolls);
        GameUI::CallCompanion(kArmoryReaderClass, "ResetCycledSoldier", nullptr, nullptr);
    }
}

void OnSoldierCycle(const InputArbiter::KeyEvent& e)
{
    if (!e.down || e.repeat)
        return;
    void* screen = GameUI::FindSoldierCycleScreen();
    if (!screen)
        return;
    const int direction = e.vk == kSoldierNextVk ? 1 : -1;
    // The game's own bumper command, so every gate it applies stays the game's: one soldier, the
    // tutorial or an after-action promotion refuse with their own sound and nothing changes. The
    // switch is spoken by PollSoldierCycle on the next tick, which sees the new soldier.
    if (!GameUI::SendSoldierCycle(screen, direction))
        LOG_INFO("Avenger: soldier cycle command did not go through");
    else
        LOG_INFO("Avenger: soldier cycle %d sent", direction);
}

} // namespace

void Init()
{
    using namespace InputArbiter;

    // Delete: re-announce the selected room. The same verb the tile cursor and the shot HUD put
    // on this key, and it never contends with either — those gate on tactical, this on a
    // strategy screen. What it displaces is DefaultInput.ini's [Engine.PlayerInput] binding of
    // Delete to Toggledebugcamera, which is a debug command a player has no reason to reach and
    // which stays available at Ctrl+Delete anyway (UE3 matches modifiers leniently).
    RegisterClaim({VK_DELETE, ModNone, [] { return gActive; }, OnAnnounce,
        "Avenger grid: re-announce room"});

    RegisterClaim({kSoldierNextVk, ModNone, [] { return gSoldierCycleScreen; }, OnSoldierCycle,
        "Armory: next soldier (pad LT + RB)"});
    RegisterClaim({kSoldierPrevVk, ModNone, [] { return gSoldierCycleScreen; }, OnSoldierCycle,
        "Armory: previous soldier (pad LT + LB)"});

    LOG_INFO("Avenger: claims registered");
}

void OnTick()
{
    static uint64_t sLastMs = 0;
    uint64_t now = GetTickCount64();
    if (now - sLastMs < kPollIntervalMs)
        return;
    sLastMs = now;

    gSoldierCycleScreen = GameUI::FindSoldierCycleScreen() != nullptr;
    PollSoldierCycle(gSoldierCycleScreen);

    // ⛔ OwnsInput(), not IsAttached() — the gating rule CLAUDE.md states for the tile cursor,
    // now needed here for the same reason: the ant farm's AMBIENT recipe (recipe_avenger.cpp)
    // is attached for as long as the grid is up, and gating on attachment would silence this
    // poll for the whole of it. A recipe that has FOCUS — the dialog recipe over the grid, or
    // the ambient layer after Tab — owns the surface and this stands down; an attached-but-
    // unfocused layer is the normal state, and the rooms keep speaking under it.
    GameUI::AvengerGate gate = GameUI::ReadAvengerGate();
    GameUI::StackState stack = GameUI::ReadStackState();
    gGridCurrent = gate.Active() && (!stack.valid || stack.Interactive());
    bool active = gGridCurrent && !MenuNavigator::OwnsInput();

    if (active != gActive) {
        gActive = active;
        if (active)
            LOG_INFO("Avenger: ant farm active");
        else
            LOG_INFO("Avenger: ant farm inactive (grid on stack %d, current %d, build %d, "
                     "blocker '%s')",
                gate.gridOnStack ? 1 : 0, gate.current ? 1 : 0, gate.buildMode ? 1 : 0,
                gate.blocker);
    }

    // Build mode is a screen over the grid (UIBuildFacilities) that draws its own overlay and title
    // at once; neither entering it (A on an empty slot, the grid's own X, Engineering's button) nor
    // leaving it (B) spoke anything. The entry word is the overlay's own title, the game's
    // localized BuildFacilitiesTitle; the game draws nothing on the way out, so that line is ours.
    // Debounced over two polls because the stack walk goes blank for a poll while screens re-push,
    // and a flicker must not say "closed". Not gated on who owns input: the state is the game's.
    {
        static bool sBuildMode = false;
        static int sBuildFlip = 0;
        const bool inBuild = gate.gridOnStack && gate.buildOnStack;
        if (inBuild == sBuildMode) {
            sBuildFlip = 0;
        } else if (++sBuildFlip >= 2) {
            sBuildFlip = 0;
            sBuildMode = inBuild;
            // Leaving with the grid gone too is the player leaving the Avenger, not build mode.
            if (inBuild)
                Narrator::Say(Narrator::Channel::Focus, Vocab::BuildModeTitle());
            else if (gate.gridOnStack)
                Narrator::Say(Narrator::Channel::Focus, Vocab::BuildModeLeft);
        }
    }

    // The poll runs only while the grid is the current screen — the geoscape and every other
    // strategy screen cost nothing. The falling edge gets ONE more call: the companion resets
    // its change detection when its own lookup returns none, and without that call it would
    // never see the screen go, so coming back to the same selected room would be silent.
    //
    // ⛔ The FIRST poll of a visit waits kFirstPollSettle polls. The companion's first sighting
    // speaks the selected overlay as it stands, and coming back from the geoscape the overlay's
    // title is not drawn again until the game has refreshed it: the first poll spoke the position
    // alone ("top middle") with no room name. A short wait lets that refresh land before the
    // one-shot read. It did not always land (live: back from the after-action, "top middle"), so
    // X2AccessAvengerReader.DescribeSelection also falls back to the facility's own DisplayName,
    // the title the overlay draws once focused.
    static bool sWasActive = false;
    static int sActivePolls = 0;
    sActivePolls = active ? sActivePolls + 1 : 0;
    if ((active && sActivePolls > kFirstPollSettle) || (!active && sWasActive))
        Call("PollGrid", Narrator::Channel::Focus);
    sWasActive = active;
}

bool IsGridActive()
{
    return gGridCurrent;
}

} // namespace Avenger
