#pragma once

#include <cstdint>
#include <string>

// Geoscape ring — the strategy layer's object scanner, and the sibling of src/object_scanner.cpp.
// A PULL surface beside the tray recipe's push, exactly as the tactical scanner sits beside the
// tile cursor: the player asks "what is out there and where", rather than being told.
//
// ⚠ IT IS AN AID, NOT PARITY. The tray recipe reads the game's own list of what is actionable
// right now; this reads the whole globe, including the fourteen regions the tray never holds
// (CanBeScanned() keeps all but the two or three currently scannable out of it). That is
// information a sighted player has to go looking for by dragging the map around — so by the
// project's stop-list rule the ring must NOT be a Tab stop. It lives on its own keys and stays out
// of the recipe's stop cycle entirely.
//
// THE SORT ORIGIN IS THE GEOSCAPE'S CURSOR. The globe has none for a mouse+keyboard player at all
// (pin selection by proximity is per-frame and `ISCONTROLLERACTIVE-gated), so a flat list of sites
// would strip it of place — what exists, never where. The ring sorts by distance from a movable
// point: the Avenger by default, Home to move it onto whatever you just heard, C to put it back.
//
// Division of labor, same as every other scanner in this project: this module owns the keys and
// the speech; the whole model — enumerate, filter, sort, format — lives in the companion's
// X2AccessGeoScanner and is called outbound per keypress (game thread, from the tick drain) with
// the result read back from its NativeResult property. No offsets, no static_asserts.

namespace GeoScanner {

/// Register key claims. Call during init, BEFORE the game hooks go live.
void Init();

/// Game-tick pump: the clock watch. Speaks one line when the geoscape clock starts or stops a scan
/// or the Avenger departs, and the game's own reason when Space cannot start a scan. Throttled
/// internally; off the geoscape it is one stack walk. Game thread only.
void OnTick();

/// The pad's route to a scan, called by the tray recipe's scan node (the key route is Space, which
/// a pad press cannot reach: a synthetic key runs mod claims only). Asks the companion what the
/// game's own key handler asks, `IsScanningAllowedAtCurrentLocation`; when it is not allowed,
/// speaks the game's `m_strScanDisabled` text and does nothing; when it is, calls the screen's own
/// `ToggleScan`, whose edge the clock watch then speaks. Game thread only.
void ToggleScan();

/// Has the clock watch confirmed a real departure (an airship in flight, not a camera pan behind
/// the flight UI) that has not landed yet? Shared with the menu navigator, whose Geoscape arrival
/// title must give way to the departing line. Game thread only.
bool FlightUnderway();

/// GetTickCount64() of the last departure line, 0 for none. Game thread only.
uint64_t LastDepartureMs();

/// Where the Avenger is parked: XComHQ.CurrentLocation (the ObjectID a tray pin keys on, 0 while
/// in flight or from a companion too old to send it) and the site's name. `ok` is false when the
/// companion did not answer. One outbound call; game thread only.
struct AvengerSite {
    bool ok = false;
    int id = 0;
    std::string name;
};
AvengerSite AvengerLocation();

/// Has the player stepped the ring since they last moved the tray's focus? While it is, A (the
/// menu's activate) belongs to the ring's selection: the ring never moves the tray's focus, so
/// without this an A after "Western U.S." acted on whatever the tray was parked on (Reaper HQ).
/// Armed by every ring key, cleared by DisarmRing, which the menu navigator calls on any tray move.
bool RingArmed();
void DisarmRing();

/// A on the ring's selection: the companion does what the game does when A is pressed on that
/// place's pin (make contact, install a relay, or select it as the Avenger's destination) and
/// anything it says is spoken. Refused, in the game's own words, while the Avenger is in flight.
/// Game thread only.
void ActivateRingSelection();

/// Re-read the ring's selection, what O does. The pad's Y while the ring is armed, so Y reads
/// what A would act on. Game thread only.
void RepeatRingSelection();

/// Is the ring live — the geoscape up and nothing over it? Shared with the menu navigator so the
/// tray recipe and the ring stand down at the same instants rather than each deciding separately.
bool IsActive();

} // namespace GeoScanner
