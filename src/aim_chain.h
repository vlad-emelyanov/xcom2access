#pragma once

// NS-131: the short follow-up that chains "raise the free aim" and "aim at the scanner's selection"
// behind one LT+RB press. Pure and STL-free on purpose, so tests/ compiles it standalone. It knows
// no game and no clock: the caller hands in the time and whether the aim is live yet, and gets back
// what to do this tick. Never a sleep: the caller polls it from the game tick.

#include <cstdint>

namespace AimChain {

enum class Step : uint8_t {
    Idle,   // nothing is chained
    Wait,   // the aim is not live yet, keep polling
    Fire,   // the aim is live: run the aim-at-selection, once
    GiveUp, // the window passed and the aim never came up
};

struct State {
    bool running = false;
    uint64_t deadlineMs = 0;
};

/// Start the window. Ignored while one is already running, so a second press cannot run it twice.
/// Returns true when this call started it.
inline bool Begin(State& s, uint64_t nowMs, uint64_t windowMs)
{
    if (s.running)
        return false;
    s.running = true;
    s.deadlineMs = nowMs + windowMs;
    return true;
}

/// One poll. Fire and GiveUp both end the window, so each is answered exactly once. A live aim wins
/// over an expired window, because the aim coming up on the last poll is still the aim.
inline Step Tick(State& s, uint64_t nowMs, bool aimLive)
{
    if (!s.running)
        return Step::Idle;
    if (aimLive) {
        s.running = false;
        return Step::Fire;
    }
    if (nowMs >= s.deadlineMs) {
        s.running = false;
        return Step::GiveUp;
    }
    return Step::Wait;
}

} // namespace AimChain
