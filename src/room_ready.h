#pragma once

#include <cstdint>
#include <string>
#include <vector>

// NS-126: when is an Avenger room's submenu THIS room's? Pure rules, STL-only so tests/ compile
// it standalone; src/game_ui_avenger.cpp does the engine reads and owns the clock.
//
// A room's rows are not the room's own. They live in the HUD shortcut bar's single shared
// UIList, and the game refills it on ITS schedule: UIAvengerShortcuts.SelectCategoryForFacility-
// Screen sets CurrentCategory at once but hands the respawn (DoShowList: ClearItems, then one
// row per Categories[cur].Messages) to XComHQPresentationLayer.ShowAvengerShortcutList, which
// QUEUES it while the camera is in transit between rooms. For that window the new room's screen
// is on top and the list still holds the room just left.
namespace RoomReady {

/// The game's own match: Categories.Find('HotLinkRef', FacilityRef). First hit, -1 for a room the
/// shortcut bar does not carry (Living Quarters, the Bar).
inline int ExpectedCategory(const std::vector<int>& hotLinks, int facilityId)
{
    for (size_t i = 0; i < hotLinks.size(); i++) {
        if (hotLinks[i] == facilityId)
            return static_cast<int>(i);
    }
    return -1;
}

/// True when the shared list holds the rows of the room being entered.
///   current    UIAvengerShortcuts.CurrentCategory
///   expected   ExpectedCategory for the room screen's own FacilityRef
///   rows       the list's non-empty row labels, in order (padding already skipped)
///   messages   Categories[current].Messages labels, in order (empty when current is -1)
///   catDisabled  Categories[current].Button.IsDisabled - DoShowList returns after the clear and
///              spawns nothing, so no rows is the right answer
/// A room outside the bar must show NO rows: DoShowList(-1) clears and returns.
inline bool ListIsRoomsOwn(int current, int expected, const std::vector<std::string>& rows,
    const std::vector<std::string>& messages, bool catDisabled)
{
    if (current != expected)
        return false;
    if (expected < 0 || catDisabled)
        return rows.empty();
    std::vector<const std::string*> want;
    for (const std::string& m : messages) {
        if (!m.empty())
            want.push_back(&m);
    }
    if (want.size() != rows.size())
        return false;
    for (size_t i = 0; i < rows.size(); i++) {
        if (*want[i] != rows[i])
            return false;
    }
    return true;
}

/// Holds a room back from attaching until it is ready, and stops holding after `timeoutMs` so a
/// check that never passes (a mod that rewrites the rows, a layout drift) costs a delay, never
/// silence. Once a room is admitted it STAYS admitted (the probe also runs every tick while
/// attached, and a later respawn of the list must not detach a room the player is in); the
/// admission is keyed on the screen AND its facility, so a screen address the engine reuses for
/// another room cannot inherit it.
class Gate {
public:
    explicit Gate(uint64_t timeoutMs = 2500)
        : timeoutMs_(timeoutMs)
    {
    }

    enum class Verdict { Hold, Admit, AdmitAfterWait, AdmitTimedOut };

    Verdict Admit(const void* screen, int facilityId, bool ready, uint64_t nowMs)
    {
        if (!screen) {
            Reset();
            return Verdict::Hold;
        }
        if (screen == admitted_ && facilityId == admittedFacility_)
            return Verdict::Admit;
        if (ready) {
            bool waited = (screen == waiting_ && facilityId == waitingFacility_);
            Take(screen, facilityId);
            return waited ? Verdict::AdmitAfterWait : Verdict::Admit;
        }
        if (screen != waiting_ || facilityId != waitingFacility_) {
            waiting_ = screen;
            waitingFacility_ = facilityId;
            since_ = nowMs;
        }
        if (nowMs - since_ >= timeoutMs_) {
            Take(screen, facilityId);
            return Verdict::AdmitTimedOut;
        }
        return Verdict::Hold;
    }

    /// Milliseconds the current wait has lasted (0 when not waiting).
    uint64_t WaitedMs(uint64_t nowMs) const { return waiting_ ? nowMs - since_ : 0; }

    void Reset()
    {
        admitted_ = nullptr;
        waiting_ = nullptr;
    }

private:
    void Take(const void* screen, int facilityId)
    {
        admitted_ = screen;
        admittedFacility_ = facilityId;
        waiting_ = nullptr;
    }

    uint64_t timeoutMs_;
    const void* admitted_ = nullptr;
    int admittedFacility_ = 0;
    const void* waiting_ = nullptr;
    int waitingFacility_ = 0;
    uint64_t since_ = 0;
};

} // namespace RoomReady
