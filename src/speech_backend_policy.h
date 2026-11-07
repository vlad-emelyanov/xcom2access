#pragma once

#include <cstdint>
#include <string>

// Pure policy for getting back to a better speech backend after a failure (NS-132 follow-up). STL
// only so tests/ can compile it standalone; src/tts.cpp owns the clock, the backends and the mutex.
//
// A backend that fails a send is retried once, and if it still fails the session re-binds to
// whatever Prism offers next. That used to be final: Prism's availability poll never reports a
// change while the screen reader stays up, so a single transient JAWS failure left the player on
// OneCore for the rest of the session. This remembers the backend that was given up on and says,
// rate-limited, when it is worth asking Prism for it again.
namespace SpeechBackendPolicy {

class Upgrade {
public:
    explicit Upgrade(uint64_t intervalMs = 5000) : mIntervalMs(intervalMs) {}

    /// `name` failed a send twice and was dropped for something else.
    void NoteDemoted(const std::string& name, uint64_t nowMs) {
        mPreferred = name;
        mLastProbeMs = nowMs; // do not probe in the same breath as the failure
    }

    /// Is it time to ask for the preferred backend again? True at most once per interval, and
    /// never while nothing was demoted or the held backend already is the preferred one.
    bool ProbeDue(const std::string& current, uint64_t nowMs) {
        if (mPreferred.empty() || current == mPreferred) return false;
        if (nowMs - mLastProbeMs < mIntervalMs) return false;
        mLastProbeMs = nowMs;
        return true;
    }

    /// A probe (or any bind) landed on `name`: if that is the preferred one, stop probing.
    void NoteBound(const std::string& name) {
        if (name == mPreferred) mPreferred.clear();
    }

    const std::string& Preferred() const { return mPreferred; }

private:
    uint64_t mIntervalMs;
    std::string mPreferred;
    uint64_t mLastProbeMs = 0;
};

} // namespace SpeechBackendPolicy
