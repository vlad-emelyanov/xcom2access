#include "geo_scanner.h"
#include "Graph/GraphAnnouncer.hpp"
#include "game_ui.h"
#include "input_arbiter.h"
#include "narrator.h"
#include "ue3_reflection.h"
#include "vocab.h"
#include "log.h"
#include "wire_record.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace GeoScanner {

namespace {

constexpr const char* kScannerClass = "X2AccessGeoScanner";

// One outbound call to the companion, then speak whatever it wrote to NativeResult. Runs from the
// arbiter's tick drain — the game thread — which is what outbound ProcessEvent requires. An empty
// result is a deliberate "nothing to say", not an error.
//
// Aid, through the Narrator rather than TTS directly. Every line here is an on-demand read the
// player pressed a key for; it queues in order with the commlink and toast lines TransientReader
// produces on the geoscape, so an answer never jumps ahead of the burst it arrived with, and it
// lands in the scrollback ring, which a review key will need.
void Call(const char* funcName, void* params)
{
    // The missing-companion case is checked FIRST so a pressed key is never silent — the shared
    // helper would log it, but the player deserves the spoken line.
    if (!GameUI::FindCompanionCDO(kScannerClass)) {
        Narrator::Say(Narrator::Channel::Aid, Vocab::SurfaceUnavailable(Vocab::SurfaceGeoscapeScanner));
        return;
    }
    std::string result;
    if (!GameUI::CallCompanion(kScannerClass, funcName, params, &result))
        return;
    // A companion payload is a GAME string: the mission difficulty label arrives as
    // `<font color='#fdce2b'>Сложно</font>`, and the first facilities-ring hearing voiced the tag.
    if (!result.empty())
        Narrator::Say(Narrator::Channel::Aid, GameUI::CleanText(result));
}

// Set by every ring key, cleared only when the tray's focus moves (or the layer detaches). Acting
// on the selection does NOT clear it: an A the ring consumed must never leave the next A to the
// tray, which flew the Avenger to the tray's pin after a continent A.
// Game-thread state: the claims' handlers run from the arbiter's tick drain.
bool gRingArmed = false;

void StepCall(const char* funcName, int32_t delta)
{
    gRingArmed = true;
    struct {
        int32_t delta;
    } params{delta};
    Call(funcName, &params);
}

// A no-parameter companion function still gets a zeroed buffer — ProcessEvent copies ParmsSize
// bytes out of whatever it is handed.
void SimpleCall(const char* funcName)
{
    int64_t zeros[2] = {};
    Call(funcName, zeros);
}

// Once per press, no auto-repeat: a held cycle key would race through a short ring faster than the
// reader can speak any of it. Same discipline as the tactical scanner.
std::function<void(const InputArbiter::KeyEvent&)> OnPress(std::function<void()> fn)
{
    return [fn = std::move(fn)](const InputArbiter::KeyEvent& e) {
        if (e.down && !e.repeat)
            fn();
    };
}

// ---- the clock watch (docs/surfaces/strategy.md, "The clock") ----
//
// Starting a scan, stopping it and leaving for another site all change the one thing a sighted
// player watches the globe for -- whether time is moving -- and none of them said a word. The
// clock is `XGGeoscape.m_fTimeScale`, which no widget retains, so it is polled from OUTSIDE the
// recipe (a flight detaches the tray recipe, exactly as it does for the doom meter), and a line is
// spoken only on an EDGE of what was last seen: one line per transition, never repeating.

using X2Access::Wire::ParseRecords;
using X2Access::Wire::RecField;
using X2Access::Wire::WireRecord;

constexpr uint64_t kClockPollMs = 100;

// Set by the observer INSIDE the window procedure, which may only record; the tick acts on it.
std::atomic<bool> gSpacePressed{false};

// Comparison tokens and last-seen values, never dereferenced across frames.
void* gClockMap = nullptr;  // the map instance the values below belong to
bool gClockScanning = false;
bool gClockFlight = false;
bool gClockHeld = false;    // a screen covered the map since the last poll that saw it

// ⛔ `m_eUIState == eSMS_Flight` is NOT "the Avenger is flying". The game also sets it to hide the
// map UI for a camera pan it drives itself: DoomCameraPan, NonPanClearDoom, the covert action
// completed sequence and the faction reveal all call SetUIState(eSMS_Flight) with no airship
// moving, and keying the departure on the UI state alone said "Avenger departing for <the site it
// is parked at>" on every doom pan. So a UI flight edge is only a departure once the companion
// confirms an airship is in flight (`XComGameState_Airship.IsCurrentlyInFlight`, which FlyTo
// submits BEFORE OnTakeOff sets the UI state, so it is already true at the edge).
//
// Kept across map instances, cleared by a valid poll that sees the map out of flight or by the map
// leaving the stack: the game spawns a fresh UIStrategyMap around a flight start (an alert or
// blade closing, a return from the Bridge), and a new instance that comes up already in flight is
// a departure nobody has spoken yet unless this - or a departure line spoken in the last few
// seconds, for a replacement with a poll's gap in it - says one was.
bool gRealFlight = false;
uint64_t gDepartureMs = 0;      // when the last departure was confirmed, 0 for never
// When a valid poll first saw the map out of flight after that departure. The 10 s memory counts
// only for a departure NEWER than this: depart, land inside 10 s, and a new flight from a blade
// on a fresh map already in flight was otherwise taken as the old one and never spoken (with the
// navigator then dropping the Geoscape title too). Kept separate from gDepartureMs, which the
// navigator's one-second title window reads and a landing must not erase.
uint64_t gLandedMs = 0;
uint64_t gPanCheckMs = 0;       // last re-check of a UI flight the companion called a pan
constexpr uint64_t kPanRecheckMs = 500;
constexpr uint64_t kDepartureMemoryMs = 10000;

// A valid poll saw the map out of flight: whatever was flying has landed (or was a pan).
void NoteOutOfFlight(uint64_t now)
{
    gRealFlight = false;
    if (gDepartureMs && gDepartureMs >= gLandedMs)
        gLandedMs = now;
}

void ClockReset()
{
    gClockMap = nullptr;
    gClockScanning = false;
    gClockFlight = false;
    gClockHeld = false;
    gSpacePressed.store(false, std::memory_order_relaxed);
}

// What the clock line needs from the game state. One outbound call, made only at a transition.
struct ClockFacts {
    bool ok = false;
    bool allowed = false;   // UIStrategyMap would run ToggleScan from here
    std::string here;       // the scan site the Avenger is at
    std::string dest;       // the pending destination
    int hereId = 0;         // XComHQ.CurrentLocation's ObjectID, 0 in flight or from an older build
    /// An airship (the Avenger or the Skyranger) is actually in flight. True when the companion
    /// does not send the field (an older build): the departure line is then spoken on the UI
    /// edge alone, as it always was.
    bool flying = true;
};

ClockFacts FetchClockFacts()
{
    ClockFacts facts;
    std::string raw;
    if (!GameUI::CallCompanion(kScannerClass, "DescribeClock", nullptr, &raw))
        return facts;
    for (const WireRecord& rec : ParseRecords(raw, GameUI::CleanText)) {
        if (RecField(rec, "kind") != "clock")
            continue;
        facts.ok = true;
        facts.allowed = RecField(rec, "allowed") == "1";
        facts.here = RecField(rec, "here");
        facts.dest = RecField(rec, "dest");
        facts.hereId = atoi(RecField(rec, "hereid").c_str());
        const std::string fly = RecField(rec, "fly");
        if (!fly.empty())
            facts.flying = fly == "1";
        break;
    }
    return facts;
}

void ClockSpeak(const std::string& line)
{
    if (line.empty())
        return;
    // Alert: the game changed what the player is up against, and the line queues in order behind
    // whatever a burst is already saying rather than cutting it.
    Narrator::Say(Narrator::Channel::Alert, line);
}

// The game's refusal text has a line break between its headline and its instruction; CleanText
// would fuse them into one run-on, so each line is cleaned alone and joined as phrases.
std::string RefusalText()
{
    const std::string raw = Vocab::GameString("UIStrategyMap", "m_strScanDisabled",
        Vocab::GeoScanUnavailable);
    std::string out;
    size_t start = 0;
    while (start <= raw.size()) {
        size_t end = raw.find('\n', start);
        if (end == std::string::npos)
            end = raw.size();
        X2Access::Graph::AppendPhrase(out, GameUI::CleanText(raw.substr(start, end - start)), ". ");
        start = end + 1;
    }
    return out;
}

} // namespace

void OnTick()
{
    static uint64_t sLastMs = 0;
    const uint64_t now = GetTickCount64();
    if (now - sLastMs < kClockPollMs)
        return;
    sLastMs = now;

    const GameUI::GeoscapeGate gate = GameUI::ReadGeoscapeGate();
    if (!gate.stackRead)
        return; // the stack goes blank for a poll while a popup is pushed: hold, decide nothing
    if (!gate.mapOnStack) {
        // Always drop the geoscape lookup on leaving: a new map can reuse the old one's address.
        GameUI::ResetGeoClock();
        if (gClockMap)
            ClockReset();
        // No map, no flight: a flag left set by a landing that a popup covered must not outlive
        // the map and read as "under way" on the next one.
        gRealFlight = false;
        gSpacePressed.store(false, std::memory_order_relaxed);
        return;
    }
    if (!gate.map) {
        // A screen is over the map (a dialog, an alert). The state is held and compared on return;
        // a press made under it was the popup's, not the map's.
        gClockHeld = true;
        gSpacePressed.store(false, std::memory_order_relaxed);
        return;
    }

    // Consumed before any early return: a press made during an invalid read is forgotten, not
    // held for a later poll to judge.
    const bool spacePressed = gSpacePressed.exchange(false, std::memory_order_relaxed);

    // A mouse click on the map is a tray input in mouse mode: A goes back to the tray. A mouse
    // MOVE is not counted, since resting a hand on the mouse would disarm the ring at random.
    static uint32_t sLastClicks = InputArbiter::MouseButtonDownCount();
    const uint32_t clicks = InputArbiter::MouseButtonDownCount();
    if (clicks != sLastClicks) {
        sLastClicks = clicks;
        gRingArmed = false;
    }

    const GameUI::GeoClock clock = GameUI::ReadGeoClock(gate.map);
    if (!clock.valid)
        return;

    if (gate.map != gClockMap) {
        // A new map instance: take its state as the baseline and say nothing - unless it came up
        // already in a flight no line has announced. That is the Black Market INVESTIGATE raised
        // just after arriving from the Bridge: the alert covered the new map before any poll saw
        // it, and the first poll that did found it in flight, which the baseline swallowed. Such
        // an instance falls through to the edge test below with its flight not yet counted.
        const bool announced = gRealFlight
            || (gDepartureMs && gDepartureMs > gLandedMs
                && now - gDepartureMs < kDepartureMemoryMs);
        gClockMap = gate.map;
        gClockScanning = clock.scanning;
        gClockFlight = clock.flight && announced;
        gClockHeld = false;
        LOG_INFO("GeoScanner: clock watch baseline, scale %.0f, scanning %d, flight %d, "
                 "announced flight %d",
            clock.timeScale, clock.scanning ? 1 : 0, clock.flight ? 1 : 0, announced ? 1 : 0);
        if (!clock.flight) {
            NoteOutOfFlight(now);
            return;
        }
        if (announced) {
            gRealFlight = true;
            return;
        }
    }

    if (!clock.flight)
        NoteOutOfFlight(now);

    // A UI flight the companion called a camera pan: the game takes no input during it, but an
    // airship could still lift off before the UI leaves flight, so it is re-asked at a slow pace.
    if (clock.flight && gClockFlight && !gRealFlight && now - gPanCheckMs >= kPanRecheckMs) {
        gPanCheckMs = now;
        const ClockFacts facts = FetchClockFacts();
        if (facts.ok && facts.flying) {
            gRealFlight = true;
            gDepartureMs = now;
            ClockSpeak(facts.dest.empty() ? std::string(Vocab::ClockDeparting)
                                          : Vocab::Format(Vocab::ClockDepartingTo, facts.dest));
            LOG_INFO("GeoScanner: clock: departing (lifted off during a camera pan)");
            return;
        }
    }

    const bool departed = clock.flight && !gClockFlight;
    const bool scanChanged = !clock.flight && !gClockFlight && clock.scanning != gClockScanning;
    // A scan edge seen only after the map was covered happened under a popup the popup already
    // explained (a completed scan, an alert), and saying "scan stopped" after its close is stale.
    // A departure is different: the flight begins AFTER the dialog that asked for it closes.
    const bool speakScan = scanChanged && !gClockHeld;
    gClockHeld = false;
    gClockScanning = clock.scanning;
    gClockFlight = clock.flight;

    if (departed) {
        const ClockFacts facts = FetchClockFacts();
        if (facts.ok && !facts.flying) {
            // The game hid the map UI for its own camera pan (a doom or facility event, a covert
            // action, a faction reveal); nothing is flying, so nothing departs.
            gPanCheckMs = now;
            LOG_INFO("GeoScanner: clock: flight UI with no airship in flight - a camera pan, "
                     "not a departure");
            return;
        }
        gRealFlight = true;
        gDepartureMs = now;
        ClockSpeak(facts.dest.empty() ? std::string(Vocab::ClockDeparting)
                                      : Vocab::Format(Vocab::ClockDepartingTo, facts.dest));
        LOG_INFO("GeoScanner: clock: departing");
        return;
    }
    if (speakScan) {
        if (clock.scanning) {
            const ClockFacts facts = FetchClockFacts();
            ClockSpeak(facts.here.empty() ? std::string()
                                          : Vocab::Format(Vocab::ClockScanStarted, facts.here));
        } else {
            ClockSpeak(Vocab::ClockScanStopped);
        }
        LOG_INFO("GeoScanner: clock: scanning %d", clock.scanning ? 1 : 0);
        return;
    }

    // Space with no edge behind it: the game only runs ToggleScan where scanning is allowed at the
    // Avenger's location, and says nothing when it is not. The game's own reason, once per press.
    if (spacePressed && !clock.flight && !clock.scanning) {
        const ClockFacts facts = FetchClockFacts();
        if (facts.ok && !facts.allowed)
            ClockSpeak(RefusalText());
    }
}

void ToggleScan()
{
    // The geoscape map, current and on top: the same gate the clock watch uses, so a press made
    // under a popup is nothing.
    const GameUI::GeoscapeGate gate = GameUI::ReadGeoscapeGate();
    if (!gate.map)
        return;
    const GameUI::GeoClock clock = GameUI::ReadGeoClock(gate.map);
    if (clock.valid && clock.flight) {
        // The game takes no input in flight; a pressed key still answers, in its own words.
        ClockSpeak(RefusalText());
        return;
    }
    if (!GameUI::FindCompanionCDO(kScannerClass)) {
        Narrator::Say(Narrator::Channel::Aid, Vocab::SurfaceUnavailable(Vocab::SurfaceGeoscapeScanner));
        return;
    }
    // The game's own gate, which its key handler tests one frame above ToggleScan.
    const ClockFacts facts = FetchClockFacts();
    if (!facts.ok) {
        LOG_WARN("GeoScanner: scan node: the companion did not answer, nothing toggled");
        return;
    }
    if (!facts.allowed) {
        ClockSpeak(RefusalText());
        return;
    }
    // Nothing spoken here on success: the clock watch speaks the edge it makes ("Scanning at ..."
    // or "stopped"), and a time-sensitive warning is a popup the popup recipe reads.
    GameUI::ToggleGeoScan(gate.map);
    LOG_INFO("GeoScanner: scan node: ToggleScan called");
}

bool FlightUnderway()
{
    return gRealFlight;
}

uint64_t LastDepartureMs()
{
    return gDepartureMs;
}

AvengerSite AvengerLocation()
{
    AvengerSite site;
    const ClockFacts facts = FetchClockFacts();
    if (!facts.ok)
        return site;
    site.ok = true;
    site.id = facts.hereId;
    site.name = facts.here;
    return site;
}

bool RingArmed()
{
    return gRingArmed;
}

void DisarmRing()
{
    gRingArmed = false;
}

void ActivateRingSelection()
{
    const GameUI::GeoscapeGate gate = GameUI::ReadGeoscapeGate();
    if (!gate.map)
        return;
    const GameUI::GeoClock clock = GameUI::ReadGeoClock(gate.map);
    if (clock.valid && clock.flight) {
        ClockSpeak(RefusalText());
        return;
    }
    // Any words the companion has (nothing to open, the Avenger is already there) are spoken by
    // Call; a success is an alert, a prompt or a flight, each of which speaks for itself.
    if (!GameUI::FindCompanionCDO(kScannerClass)) {
        Narrator::Say(Narrator::Channel::Aid, Vocab::SurfaceUnavailable(Vocab::SurfaceGeoscapeScanner));
        return;
    }
    int64_t zeros[2] = {};
    std::string result;
    if (!GameUI::CallCompanion(kScannerClass, "ActivateRingSelection", zeros, &result))
        return;
    // The ring stays armed whether a verb ran or was refused: disarming after a verb left the
    // next A to the tray's focus, and a continent (whose pin does nothing) turned that into a
    // wrong-target flight on the second press. Only a tray move hands A back to the tray.
    if (result.find("kind=acted") != std::string::npos)
        LOG_INFO("GeoScanner: ring selection activated");
    else if (!result.empty())
        Narrator::Say(Narrator::Channel::Aid, GameUI::CleanText(result));
}

bool IsActive()
{
    return GameUI::ReadGeoscapeGate().Active();
}

void RepeatRingSelection()
{
    StepCall("ScanCurrent", 0); // what O does
}

void Init()
{
    using namespace InputArbiter;

    auto active = [] { return IsActive(); };

    // ---- the ring ----
    //
    // PageUp/PageDown carry no Bindings= entry in ANY input section, so both the bare pair and the
    // Ctrl pair are free here — and the Ctrl pair cannot double-fire off UE3's lenient modifier
    // matching, because there is no bare binding for it to also match. Same keys as the tactical
    // scanner's ring, deliberately: one instrument, two layers.
    //
    // ⚠ The menu navigator claims PageUp/PageDown too, but only while the SETTINGS screen is
    // attached (its tab shortcut), so the two claims can never both be live.
    RegisterClaim({VK_NEXT, ModNone, active, OnPress([] { StepCall("ScanCurrent", 1); }),
        "geo ring: next in category"});
    RegisterClaim({VK_PRIOR, ModNone, active, OnPress([] { StepCall("ScanCurrent", -1); }),
        "geo ring: previous in category"});
    RegisterClaim({VK_NEXT, ModCtrl, active, OnPress([] { StepCall("StepCategory", 1); }),
        "geo ring: next category"});
    RegisterClaim({VK_PRIOR, ModCtrl, active, OnPress([] { StepCall("StepCategory", -1); }),
        "geo ring: previous category"});

    // Re-announce whatever was last said, wherever the ring cursor happens to be. Same key and
    // same meaning as the tactical scanner's.
    RegisterClaim({'O', ModNone, active, OnPress([] { StepCall("ScanCurrent", 0); }),
        "geo ring: re-announce selection"});

    // ---- the sort origin, which is this layer's whole answer to "where am I" ----
    //
    // ⛔ Home displaces the menu navigator's edge jump on this screen (see menu_navigator.cpp).
    // That is the intended trade: jump-to-first on a five-icon strip is a convenience, while the
    // origin is the only cursor the geoscape has.
    RegisterClaim({VK_HOME, ModNone, active, OnPress([] { SimpleCall("SetOriginToSelection"); }),
        "geo ring: sort from selection"});

    // C, the same recenter verb and the same key as the tile cursor's — and the game's own
    // LookAtAvenger, which vanilla binds only to the controller's right stick. It carries no
    // Bindings= entry in the strategy input sections, so it displaces nothing.
    RegisterClaim({'C', ModNone, active, OnPress([] { SimpleCall("ResetOrigin"); }),
        "geo ring: sort from the Avenger"});

    // Slash takes the CAMERA to the selection without moving the origin — looking at something is
    // not the same as deciding to measure everything from it. Shift+slash stays the global
    // navigation-help key; the bare key is unbound in every input section.
    RegisterClaim({VK_OEM_2, ModNone, active, OnPress([] { SimpleCall("LookAtSelection"); }),
        "geo ring: camera to selection"});

    // Space starts and stops the scan in the game's own handler, so it must reach the game: an
    // OBSERVER, which records and changes nothing, and the tick above decides whether the press
    // was refused.
    RegisterObserver(Observer{
        [](const KeyEvent& e) {
            if (e.vk == VK_SPACE && e.mods == ModNone && e.down && !e.repeat)
                gSpacePressed.store(true, std::memory_order_relaxed);
        },
        nullptr, "geo clock: scan refusal"});

    LOG_INFO("GeoScanner: claims registered");
}

} // namespace GeoScanner
