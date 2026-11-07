#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Pure timing and joining rules for speech under a screen reader that drops a line when the next
// one arrives (JAWS: Prism calls SayString(text, flush=false) and JAWS cuts the first string
// anyway; NS-132). STL-only so tests/ can compile it standalone; src/tts.cpp owns the clock, the
// mutex and the backend.
//
// Two mechanisms, one buffer:
//   COALESCE  lines that arrive close together leave as ONE utterance, each keeping its own end
//             punctuation, so the reader has nothing to cut.
//   PACE      a line is held until the previous utterance has had roughly its speaking time
//             (estimated from its length at a deliberately slow rate), but never longer than
//             maxHoldMs from the line's arrival.
// A line that answers a key press (Immediate) skips both and leaves at once, joined behind
// whatever is already pending. The exception is an Immediate line right on the heels of another
// send (the turn-start pairs measured 50-110 ms apart) is paced with a shorter ceiling UNLESS a key
// or pad press was seen within pressWindowMs: a line the player caused always leaves at once.
namespace SpeechPacer {

enum class Kind {
    Paced,     // an event narration line (combat, alert): coalesced and paced
    Immediate, // the answer to a key press (focus, an on-demand read): leaves at once
};

struct Config {
    uint64_t coalesceMs = 200;    // a paced line waits this long for company
    uint64_t rapidMs = 150;       // an Immediate line within this of the last send counts as a burst
    uint64_t rapidHoldMs = 1200;  // ...and waits at most this long
    uint64_t pressWindowMs = 400; // an Immediate line this soon after a key/pad press is never paced
    uint64_t maxHoldMs = 2500;    // no paced line waits longer than this, whatever is speaking
    double charsPerSecond = 14.0; // slower than any reader's default, so the estimate errs long
    uint64_t minSpeakMs = 300;
    uint64_t maxSpeakMs = 8000;
};

/// Sentence-joins `lines` with single spaces. A line that does not already end in . ! ? or an
/// ellipsis loses trailing , ; : and spaces and gains a '.', so the join never reads ", " or
/// runs two sentences together. A single line is returned untouched.
std::string Join(const std::vector<std::string>& lines);

/// Estimated time the reader needs for `chars` characters.
uint64_t SpeakingMs(size_t chars, const Config& config);

class Pacer {
public:
    explicit Pacer(const Config& config = Config{}) : mConfig(config) {}

    /// A key or pad press was seen at `ms`. A line the player caused goes out at once.
    void NotePress(uint64_t ms);

    void Push(const std::string& text, Kind kind, uint64_t nowMs);

    /// Is there text that should be sent now?
    bool Due(uint64_t nowMs) const;

    /// Joined pending text, or empty when nothing is due. Starts the busy estimate.
    std::string Take(uint64_t nowMs);

    /// Drop everything pending and forget the busy estimate (a stop was sent).
    void Reset();

    bool Empty() const { return mLines.empty(); }
    size_t Pending() const { return mLines.size(); }

private:
    Config mConfig;
    std::vector<std::string> mLines;
    uint64_t mFirstMs = 0;
    uint64_t mForcedAtMs = 0;
    bool mImmediate = false;
    bool mHasSent = false;
    bool mHasPress = false;
    uint64_t mLastPressMs = 0;
    uint64_t mLastSendMs = 0;
    uint64_t mBusyUntilMs = 0;
};

} // namespace SpeechPacer
