#include "narrator.h"
#include "script_call.h"
#include "tts.h"
#include "ue3_reflection.h"
#include "log.h"
#include "flyover_match.h"
#include "speech_normalise_loader.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>

namespace Narrator {

namespace {

constexpr const char* kNarratorClass = "X2AccessNarrator";

// The tutorial's stand-in for the event bus. In a replay no game state is ever submitted, so not
// one X2EventListener fires — see X2AccessReplayNarration.uc for the chain that proves it. That
// class walks the visualized history instead and pushes into the same queue, so it is a producer
// like any other and needs only a nudge on the drain tick. It answers instantly when no replay is
// running, which is every normal mission.
constexpr const char* kReplayClass = "X2AccessReplayNarration";

// Must match X2AccessNarrator.ENTRY_SEP and its CHANNEL_ constants.
constexpr const char* kEntrySep = "~|~";
constexpr char kChannelAlert = 'A';

// How often we ask the companion whether anything happened. One outbound ProcessEvent per drain,
// and the answer is empty on almost all of them — but the call is cheap next to the thousands of
// ProcessEvents a running mission makes per second, and 100 ms is under the threshold at which a
// spoken reaction stops feeling attached to the event that caused it.
constexpr uint64_t kDrainIntervalMs = 100;

// Queue ceiling. Reaching it means one frame produced two dozen narratable events; speaking them
// all would run far past the moment they describe. The drop is LOGGED, never silent — the script
// side reports its own overflow on the alert channel for the same reason.
constexpr size_t kMaxPending = 24;

// Scrollback depth. Sized for "what happened this turn", which is what a review key needs.
constexpr size_t kHistoryDepth = 128;

struct Queued {
    Channel channel;
    Source source;
    std::string text;
    bool consumed = false; // a flyover already matched to one state line
    bool verbatim = false; // text-entry echo: bypasses the speech normaliser
};

// How long a flyover keeps the floor. World messages linger on screen about five seconds, and the
// state frame behind one arrives well inside that — measured live 2026-08-20, the flyover for an
// Overwatch landed one poll (~150 ms) ahead of the replay narrator's line for the same activation.
constexpr uint64_t kFlyoverEchoMs = 5000;

std::mutex sMutex;
std::deque<Queued> sPending;
std::deque<Line> sHistory;

// Caller holds sMutex.
void Record(const Queued& entry)
{
    sHistory.push_back({GetTickCount64(), entry.channel, entry.source, entry.text, entry.consumed});
    while (sHistory.size() > kHistoryDepth)
        sHistory.pop_front();
}

// Did the game already put these exact words on screen itself? Caller holds sMutex. Checks the
// pending queue as well as the ring: a flyover queued this frame has not been recorded yet.
//
// A flyover covers ONE state line: the first match is marked consumed, so two units with the same
// name dying close together still speak both deaths (the first state line is the flyover's echo,
// the second is a different event).
bool FlyoverAlreadySaid(const std::string& text, uint64_t now)
{
    const std::string key = WithoutTrailingPunctuation(text);
    if (key.empty())
        return false;

    for (Queued& entry : sPending) {
        if (entry.source == Source::Flyover && !entry.consumed && FlyoverCovers(entry.text, key)) {
            entry.consumed = true;
            return true;
        }
    }
    for (auto it = sHistory.rbegin(); it != sHistory.rend(); ++it) {
        if (now - it->ms > kFlyoverEchoMs)
            break; // the ring is in time order, so everything older is older still
        if (it->source == Source::Flyover && !it->consumed && FlyoverCovers(it->text, key)) {
            it->consumed = true;
            return true;
        }
    }
    return false;
}

// Hand the queue to the backend, in order. Every line rides the screen reader's own queue, which
// is what keeps a burst coherent.
void Flush()
{
    std::deque<Queued> batch;
    {
        std::lock_guard<std::mutex> lock(sMutex);
        if (sPending.empty())
            return;
        batch.swap(sPending);
    }

    for (const Queued& entry : batch) {
        {
            std::lock_guard<std::mutex> lock(sMutex);
            Record(entry);
        }
        if (entry.verbatim)
            TTS::SpeakVerbatim(entry.text);
        else
            TTS::Speak(entry.text, (entry.channel == Channel::Focus || entry.channel == Channel::Aid)
                                        ? TTS::Pace::Immediate
                                        : TTS::Pace::Queued);
    }
}

// Let the replay narrator catch up to what the player has been shown. Runs BEFORE the drain, so a
// line it produces goes out on this tick rather than waiting 100 ms for the next one.
void PumpReplayNarration()
{
    // No result read: PollReplay produces through Combat()/Alert(), which the drain picks up.
    GameUI::CallCompanion(kReplayClass, "PollReplay", nullptr, nullptr);
}

// One outbound call per drain, whatever the burst size — the payload is a single delimited string
// precisely so a twelve-event frame does not become twelve ProcessEvents.
void DrainCompanion()
{
    std::string payload;
    if (!GameUI::CallCompanion(kNarratorClass, "DrainNarration", nullptr, &payload))
        return; // the shared helper logs both a missing companion and a failed call
    if (payload.empty())
        return;

    const size_t sepLen = strlen(kEntrySep);
    size_t pos = 0;
    while (true) {
        size_t next = payload.find(kEntrySep, pos);
        std::string entry = (next == std::string::npos) ? payload.substr(pos)
                                                        : payload.substr(pos, next - pos);
        if (!entry.empty()) {
            Channel channel = (entry[0] == kChannelAlert) ? Channel::Alert : Channel::Combat;
            Say(channel, entry.substr(1));
        }
        if (next == std::string::npos)
            break;
        pos = next + sepLen;
    }
}

} // namespace

const char* ChannelName(Channel channel)
{
    switch (channel) {
    case Channel::Focus: return "focus";
    case Channel::Aid: return "aid";
    case Channel::Alert: return "alert";
    case Channel::Combat: return "combat";
    }
    return "?";
}

void Say(Channel channel, const std::string& text, Source source, bool verbatim)
{
    if (text.empty())
        return;

    // Every channel queues, in arrival order, and nothing a channel does drops or cuts another
    // line: a Focus read lands behind the combat lines already pending this frame, and whether
    // it then cuts off what the screen reader is reading is the reader's decision under the
    // player's own settings. The channel is what the scrollback ring shows the line as.
    std::lock_guard<std::mutex> lock(sMutex);

    // ⛔ There is deliberately NO dedup on text alone, however adjacent and however identical.
    // Two ADVENT Troopers really are both called "ADVENT Trooper", so one grenade killing both
    // pushes "ADVENT Trooper killed." twice inside a single visualization block — adjacent, in
    // one drain — and swallowing the second loses a kill the player has no other way to learn
    // about. The flyover side has the same shape: the game queues a world message PER UNIT, so a
    // whole squad going concealed publishes the identical word once per soldier
    // (docs/surfaces/tactical.md). Note which way the failure modes point: a line said twice is
    // audible and shows up in the speech ring's shape count, while a line dropped is
    // indistinguishable from nothing having happened, and is therefore never reported.
    //
    // A genuinely DOUBLED DELIVERY of one event is the producer's job, because only the producer
    // can see the ObjectID that tells two identical lines apart — the very fact whose absence here
    // makes the double-kill case legitimate. Both cases this used to stand in for are guarded
    // there, in X2AccessTacticalEvents: BuildAbilityLine skips the interrupt pass (AbilityActivated
    // re-triggers per interrupt step), and OnUnitTakeEffectDamage claims (game state, unit) through
    // ClaimDamageNarration before it speaks, because one grenade landing as several DamageResults
    // entries fires the event once per entry. ⚠ BuildDamageLine's summing does NOT cover that: it
    // makes each line's CONTENT right and leaves every one of those deliveries re-computing it.
    //
    // The one suppression that survives is DIRECTED, which is exactly what makes it safe: the
    // game already put these words on screen itself. See Source in narrator.h for why it runs
    // one way only, and never State against State.
    if (source == Source::State && FlyoverAlreadySaid(text, GetTickCount64())) {
        LOG_DEBUG("Narrator: \"%s\" already shown as a flyover, not restating it", text.c_str());
        return;
    }

    if (sPending.size() >= kMaxPending) {
        LOG_WARN("Narrator: queue full (%zu), dropping \"%s\"", kMaxPending, text.c_str());
        return;
    }

    sPending.push_back({channel, source, text, false, verbatim});
}

void OnTick()
{
    static uint64_t sLastDrainMs = 0;
    // The normaliser's game-derived tables load here, on the game thread, before any line needs them.
    SpeechNormalise::Pump();
    uint64_t now = GetTickCount64();
    if (now - sLastDrainMs >= kDrainIntervalMs) {
        sLastDrainMs = now;
        PumpReplayNarration();
        DrainCompanion();
    }
    // Outside the drain throttle too: a line queued by native code this frame (the tactical HUD,
    // a future recipe) should not wait on the companion's cadence.
    Flush();
    // After the flush, so everything one frame produced leaves as one utterance under JAWS.
    TTS::Pump();
}

void DropPending(const char* why)
{
    // Loud by rule: a discarded line reads to a blind player as "nothing happened". Count what is
    // thrown away on BOTH sides of the bridge and name the first line, so a lost action line shows
    // up in the log with its text. The companion hands back what it was holding.
    size_t dropped = 0;
    std::string first;
    {
        std::lock_guard<std::mutex> lock(sMutex);
        // Only the finished fight's own STATE-derived combat lines go. An Alert (a final kill, the
        // victory), a Focus or Aid read (a recipe's first line on the summary) and anything the
        // game itself displayed (a flyover) stay queued and are spoken.
        for (auto it = sPending.begin(); it != sPending.end();) {
            if (it->channel == Channel::Combat && it->source == Source::State) {
                if (first.empty())
                    first = it->text;
                ++dropped;
                it = sPending.erase(it);
            } else
                ++it;
        }
    }

    std::string held;
    (void)GameUI::CallCompanion(kNarratorClass, "ClearNarration", nullptr, &held);
    if (!held.empty()) {
        const size_t sepLen = strlen(kEntrySep);
        size_t pos = 0;
        while (true) {
            size_t next = held.find(kEntrySep, pos);
            std::string entry = (next == std::string::npos) ? held.substr(pos)
                                                            : held.substr(pos, next - pos);
            if (entry.size() > 1 && entry[0] == 'D') {
                // The companion's overflow count (lines it had already refused): counted, no text.
                dropped += static_cast<size_t>(atoi(entry.c_str() + 1));
            } else if (!entry.empty()) {
                if (first.empty())
                    first = entry.substr(1); // past the channel marker
                ++dropped;
            }
            if (next == std::string::npos)
                break;
            pos = next + sepLen;
        }
    }

    if (dropped)
        LOG_WARN("Narrator: dropped %zu unspoken line(s) on %s, first \"%s\"", dropped,
            why ? why : "a context change", first.c_str());
    else
        LOG_INFO("Narrator: nothing pending to drop on %s", why ? why : "a context change");
}

std::vector<Line> History(size_t maxLines)
{
    std::lock_guard<std::mutex> lock(sMutex);
    size_t count = sHistory.size();
    if (maxLines && maxLines < count)
        count = maxLines;
    return std::vector<Line>(sHistory.end() - static_cast<ptrdiff_t>(count), sHistory.end());
}

} // namespace Narrator
