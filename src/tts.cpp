#include "tts.h"
#include "dev_server.h"
#include "log.h"
#include "speech_normalise.h"
#include "speech_backend_policy.h"
#include "speech_pacer.h"
#include "vocab.h"

#include <prism.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace TTS {

namespace {

// Prism's context owns the registry and the availability poll thread; the backend is ONE live
// screen reader or speech engine. Prism guarantees the registry is thread-safe but a BACKEND
// INSTANCE explicitly is not — X2Access speaks from the init thread (the load greeting) as well
// as the game thread (every arbiter/tick handler), so sMutex below is what serializes them. It
// is the same mutex SRAL was called under; nothing about the call sites changed.
PrismContext* sCtx = nullptr;
PrismBackend* sBackend = nullptr;

bool sAvailable = false;
bool sEnabled = true;
std::mutex sMutex;
std::vector<std::string> sQueue;

// NS-132. JAWS cuts the string it is reading when the next SayString arrives, even with flush =
// false (Prism's JAWS backend passes our interrupt flag straight through as that flush argument,
// and NVDA's speakText queues). So under JAWS ONLY, speech goes through this buffer: lines that
// arrive close together leave as one utterance and a later line waits for the previous one's
// estimated speaking time. Rules and numbers: src/speech_pacer.h. Guarded by sMutex, drained by
// Pump() on the game tick. sPaced is true while the bound backend is JAWS.
SpeechPacer::Pacer sPacer;
bool sPaced = false;

// ONE thread owns every backend call (create, speak, stop). Prism's JAWS backend holds a COM
// proxy made by CoCreateInstance on whichever thread bound it, and the init thread that used to do
// that exits seconds later, taking its apartment with it. The owner is the game thread: it is the
// first thread to call Pump(), which the frame pump calls every tick. Until then (0) nothing is
// bound and every line is parked in sDeferred; a line handed over from any other thread afterwards
// is parked the same way and sent by the next Pump(). Observers and the dev server therefore never
// touch a backend. The id is atomic so the gates can read it; everything else is under sMutex.
std::atomic<DWORD> sBackendThread{0};
struct Deferred {
    std::string text;
    SpeechPacer::Kind kind;
    bool bypassPacer;
};
std::vector<Deferred> sDeferred;

// The backend a failed send demoted, and when it is worth asking Prism for it again.
SpeechBackendPolicy::Upgrade sUpgrade;

bool OnBackendThread() {
    return sBackendThread.load(std::memory_order_relaxed) == GetCurrentThreadId();
}

// Prism's own prism_init takes an STA on the thread that calls it and tolerates a thread already
// in another mode. A backend created on a thread with NO COM at all fails its CoCreateInstance
// (JAWS' then falls through to the next backend, silently), so the owner thread gets the same
// treatment once, whatever the game did or did not do with COM.
void EnsureComOnThisThread() {
    thread_local bool done = false;
    if (done) return;
    done = true;
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_SPEED_OVER_MEMORY);
    LOG_INFO("COM on speech thread %lu: CoInitializeEx = 0x%08lX%s", GetCurrentThreadId(),
             static_cast<unsigned long>(hr),
             hr == RPC_E_CHANGED_MODE ? " (already initialised in another mode)" : "");
}

// What Prism's single "Internal backend error" hides: the JAWS backend maps every failed SayString
// (an HRESULT, or a FALSE result) to the same code and Prism logs nothing. These are the facts
// around it, which separate "wrong thread / no COM" from "JAWS said no".
void LogSendFailure(const std::string& what, PrismError err, size_t chars) {
    APTTYPE type = APTTYPE_CURRENT;
    APTTYPEQUALIFIER qual = APTTYPEQUALIFIER_NONE;
    const HRESULT apt = CoGetApartmentType(&type, &qual);
    LOG_WARN("%s: %s (%zu chars) on thread %lu (owner %lu), apartment hr=0x%08lX type=%d, "
             "JFWUI2 window %s",
        what.c_str(), prism_error_string(err), chars, GetCurrentThreadId(),
        sBackendThread.load(std::memory_order_relaxed), static_cast<unsigned long>(apt),
        static_cast<int>(type), FindWindowA("JFWUI2", nullptr) ? "present" : "absent");
}

// Time of the last key or pad press the mod saw (0 = none). Written from the window procedure and
// the pad poll, read under sMutex; atomic so neither has to take the mutex.
std::atomic<uint64_t> sLastPressMs{0};

uint64_t NowMs() {
    using namespace std::chrono;
    return static_cast<uint64_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

// Set from Prism's poll thread when a backend appears or disappears, consumed under sMutex on
// whichever thread speaks next. The callback must not touch sBackend itself — see above — so it
// raises this and lets the next Speak() do the work.
std::atomic<bool> sRebindRequested{false};

void PRISM_CALL OnPrismLog(void*, PrismLogLevel level, const char* source, const char* message) {
    // Prism's own logging drain thread. Log::Write is mutex-guarded, and the "handler must not
    // call any logging function" rule in Prism's manual is about PRISM's logging entry points,
    // which we never touch from here.
    const char* src = source ? source : "prism";
    const char* msg = message ? message : "";
    switch (level) {
        case PRISM_LOG_LEVEL_ERROR: LOG_ERROR("[%s] %s", src, msg); break;
        case PRISM_LOG_LEVEL_WARN:  LOG_WARN("[%s] %s", src, msg);  break;
        case PRISM_LOG_LEVEL_INFO:  LOG_INFO("[%s] %s", src, msg);  break;
        default:                    LOG_DEBUG("[%s] %s", src, msg); break;
    }
}

void PRISM_CALL OnBackendAvailability(void*, PrismBackendId, const char* name, bool available) {
    // Poll thread. Do the minimum and return — Prism cannot scan again until this returns, and
    // `name` dies with the call.
    LOG_INFO("Speech backend '%s' became %s", name ? name : "?",
             available ? "available" : "unavailable");
    sRebindRequested.store(true, std::memory_order_relaxed);
}

// Drop whatever backend we hold and take the highest-priority one that initializes now. This is
// how a screen reader that started, stopped, or restarted mid-session gets picked up: SRAL
// re-selected on EVERY call (a process-table walk per utterance); Prism moves that probe onto its
// own debounced thread and leaves the re-bind to us.
//
// Caller must hold sMutex. Returns true when a usable backend is held afterwards.
bool RebindBackend() {
    EnsureComOnThisThread();
    std::string previous = sBackend ? prism_backend_name(sBackend) : std::string{};

    if (sBackend) {
        (void)prism_backend_stop(sBackend);
        prism_backend_free(sBackend);
        sBackend = nullptr;
    }

    sBackend = prism_registry_create_best(sCtx);
    sPaced = sBackend && std::string(prism_backend_name(sBackend)) == "JAWS";
    if (!sBackend) {
        LOG_WARN("No speech backend available (was '%s')",
                 previous.empty() ? "none" : previous.c_str());
        return false;
    }

    const char* current = prism_backend_name(sBackend);
    sUpgrade.NoteBound(current);
    if (previous != current) {
        // Not spoken: the player hears the voice change anyway, and announcing it would be
        // speaking for them. The log is what a bug report needs.
        LOG_INFO("Speech backend now '%s' (was '%s')", current,
                 previous.empty() ? "none" : previous.c_str());
    }
    return true;
}

// One utterance, straight to the backend. Caller must hold sMutex and have gated on
// sAvailable/sEnabled; the /speech ring and the log line are the caller's job so that queued and
// direct speech both record exactly once.
// A better backend than the one held, if Prism will hand it over now. The held one is replaced
// only when the new one IS the backend a failed send demoted, so a probe that lands on the same
// lower-priority backend again costs one throwaway instance and changes nothing.
void TryUpgrade() {
    if (!sBackend || !sUpgrade.ProbeDue(prism_backend_name(sBackend), NowMs())) return;
    PrismBackend* better = prism_registry_create_best(sCtx);
    if (!better) return;
    if (sUpgrade.Preferred() != prism_backend_name(better)) {
        prism_backend_free(better);
        return;
    }
    const std::string previous = prism_backend_name(sBackend);
    (void)prism_backend_stop(sBackend);
    prism_backend_free(sBackend);
    sBackend = better;
    sPaced = std::string(prism_backend_name(sBackend)) == "JAWS";
    sUpgrade.NoteBound(prism_backend_name(sBackend));
    LOG_INFO("Speech backend back to '%s' (was '%s')", prism_backend_name(sBackend),
             previous.c_str());
}

// Caller must be on the backend thread (Pump guarantees it; SpeakLine parks anything else).
void SpeakRaw(const std::string& text) {
    // A screen reader that came or went since the last line: take the best backend now, BEFORE
    // this utterance rather than after it.
    if (sRebindRequested.exchange(false, std::memory_order_relaxed))
        RebindBackend();

    if (!sBackend) return;
    TryUpgrade();

    // interrupt = false, always. Whether a new line cuts off the one being read is the screen
    // reader's decision (its own queue and the player's settings), never the mod's.
    constexpr bool kInterrupt = false;
    PrismError err = prism_backend_speak(sBackend, text.c_str(), kInterrupt);
    if (err == PRISM_OK) return;

    // Two failures look alike: a backend that died under us (NVDA exited, its RPC endpoint is
    // gone, and Prism never reconnects an existing instance) and a transient one (JAWS answered
    // FALSE or a COM call hiccuped; NS-132's first in-game run). So the SAME backend gets one
    // more try before anything is dropped, and a dropped one is remembered so a later line asks
    // Prism for it again instead of staying on the fallback for good.
    const std::string failed = prism_backend_name(sBackend);
    LogSendFailure("Speech failed on '" + failed + "'", err, text.size());
    err = prism_backend_speak(sBackend, text.c_str(), kInterrupt);
    if (err == PRISM_OK) {
        LOG_INFO("Speech on '%s' recovered on the immediate retry", failed.c_str());
        return;
    }

    sUpgrade.NoteDemoted(failed, NowMs());
    if (!RebindBackend()) return; // keeps `failed` preferred unless the bind landed on it again

    err = prism_backend_speak(sBackend, text.c_str(), kInterrupt);
    if (err != PRISM_OK)
        LogSendFailure("Speech failed after re-bind", err, text.size());
}

// Caller must hold sMutex and have checked sBackend. ⛔ JAWS's COM StopSpeech reports success and
// stops nothing: its audio ran on for the full sentence, the same as with no call at all
// (docs/input-map.md). A blank line that flushes is the stop JAWS honours, and Prism leaves the
// blank alone; an empty one fails its conversion. A line queued right after still plays.
void StopBackend() {
    // Whatever was waiting to be said is stopped with what is being said.
    sPacer.Reset();
    (void)prism_backend_stop(sBackend);
    if (std::string(prism_backend_name(sBackend)) == "JAWS")
        (void)prism_backend_speak(sBackend, " ", /*interrupt*/ true);
}

} // namespace

bool Init() {
    std::lock_guard<std::mutex> lock(sMutex);
    if (sAvailable) return true;

    // Prism's diagnostics land in X2Access.log before anything else can fail, so a backend that
    // refuses to initialize explains itself instead of just going quiet.
    (void)prism_set_log_handler(PrismLogHandler{&OnPrismLog, nullptr});
    (void)prism_set_log_level(PRISM_LOG_LEVEL_INFO);

    PrismConfig cfg = prism_config_init();
    cfg.availability_callback = &OnBackendAvailability;
    // Two seconds, debounced twice, backing off to thirty while nothing moves: a screen reader
    // starting or stopping is a human-scale event, and this thread must never be a reason the
    // game loses frames.
    cfg.availability_poll_interval_ms = 2000;
    cfg.availability_debounce_samples = 2;
    cfg.availability_backoff_max_ms = 30000;
    cfg.availability_auto_power_manage = true;

    sCtx = prism_init(&cfg);
    if (!sCtx) {
        LOG_ERROR("prism_init failed");
        return false;
    }

    // A missing backend is NOT a failed init. The poll thread is running, so a screen reader
    // started after the game will raise the availability callback and the next line binds to it.
    // (SRAL had to be given up on here; with Prism there is nothing to give up on.)
    sAvailable = true;
    // The backend is NOT bound here. This is the init thread, which exits seconds from now and
    // takes its COM apartment (and a JAWS proxy made in it) with it: the first Pump() on the game
    // thread binds, and logs "Speech backend now ...".
    sRebindRequested.store(true, std::memory_order_relaxed);
    LOG_INFO("TTS initialized — the speech backend binds on the first game tick");

    return true;
}

void Shutdown() {
    std::lock_guard<std::mutex> lock(sMutex);
    if (!sAvailable) return;

    sAvailable = false;
    sQueue.clear();
    sPacer.Reset();

    // ⛔ Do NOT call prism_shutdown() / prism_log_shutdown() here. Our only caller is
    // ShutdownAll() from DllMain(DLL_PROCESS_DETACH), i.e. under the LOADER LOCK, and both of
    // those join a worker thread (BackendEnumerator's jthread, the logging drain) — while
    // prism_shutdown additionally calls CoUninitialize and a run of __FUnloadDelayLoadedDLL2,
    // which is FreeLibrary. Joining a thread and unloading a DLL are the two canonical loader-lock
    // deadlocks, and at process exit the threads being joined are already dead, so the wait never
    // returns. Same rule the dev server's bounded Stop() already follows. The context is therefore
    // leaked deliberately: the process is going away and the OS reclaims it.
    //
    // What IS safe here is un-hooking our own callbacks so nothing can re-enter this module after
    // Log::Shutdown runs (next line in ShutdownAll), and cutting off speech in progress — a player
    // quitting the game should not hear the rest of the sentence. JAWS ignores this stop.
    (void)prism_set_log_level(PRISM_LOG_LEVEL_NONE);
    (void)prism_set_log_handler(PrismLogHandler{nullptr, nullptr});
    if (sBackend)
        (void)prism_backend_stop(sBackend);

    LOG_INFO("TTS shut down");
}

namespace {

// Backend thread only, sMutex held. Takes a pending screen-reader change first so the routing
// knows the backend, then buffers (JAWS) or sends.
void RouteLine(const std::string& text, SpeechPacer::Kind kind, bool bypassPacer) {
    if (sRebindRequested.exchange(false, std::memory_order_relaxed))
        RebindBackend();
    if (sPaced && !bypassPacer) {
        const uint64_t now = NowMs();
        const uint64_t press = sLastPressMs.load(std::memory_order_relaxed);
        if (press) sPacer.NotePress(press);
        sPacer.Push(text, kind, now);
        return; // Pump() sends it
    }
    SpeakRaw(text);
}

// The one tail of Speak and SpeakVerbatim. `raw` is what the caller handed over, `text` what goes to
// the reader (the same line for the verbatim path).
void SpeakLine(const std::string& raw, const std::string& text, Pace pace, bool bypassPacer) {
    if (text.empty()) return;
    std::lock_guard<std::mutex> lock(sMutex);
    if (!sAvailable || !sEnabled) return;
    // The speech log: every spoken line, so a session can be reconstructed from X2Access.log
    // ("what did it actually say when I pressed Left?"). This line shows what Prism was HANDED, the
    // normalised text; the raw text rides a separate line only when the filter changed something,
    // and that line must never match the TTS: shape-count pattern in CLAUDE.md.
    LOG_INFO("TTS: \"%s\"", text.c_str());
    if (raw != text) LOG_DEBUG("TTS raw before normalise: \"%s\"", raw.c_str());
    // Dev harness /speech ring. Deliberately AFTER the availability/enabled gate, next to the
    // log line: the ring answers "what did the player hear", not "what did the mod consider
    // saying" — otherwise a muted session would read as a talkative one.
    DevServer::RecordSpeech(text);

    const SpeechPacer::Kind kind =
        pace == Pace::Immediate ? SpeechPacer::Kind::Immediate : SpeechPacer::Kind::Paced;
    // Not the backend thread (the init thread's greeting, the first lines before any tick):
    // park it; Pump() routes it on the owner thread, in arrival order.
    if (!OnBackendThread()) {
        sDeferred.push_back({text, kind, bypassPacer});
        return;
    }
    RouteLine(text, kind, bypassPacer);
}

} // namespace

void Speak(const std::string& text, Pace pace) {
    if (text.empty()) return;
    SpeakLine(text, SpeechNormalise::Normalise(text), pace, false);
}

void SpeakVerbatim(const std::string& text) {
    // A typed character's echo is the answer to a key press and must not wait for company.
    SpeakLine(text, text, Pace::Immediate, true);
}

void NotePress() {
    sLastPressMs.store(NowMs(), std::memory_order_relaxed);
}

void Pump() {
    std::lock_guard<std::mutex> lock(sMutex);
    // The first caller is the game thread (Narrator::OnTick) and from then on owns the backend.
    if (sBackendThread.load(std::memory_order_relaxed) == 0) {
        sBackendThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
        LOG_INFO("Speech backend thread is %lu (the game tick)", GetCurrentThreadId());
    }
    if (!OnBackendThread()) return;
    // Bind first, so lines parked before the first tick route with the backend known.
    if (sAvailable && sRebindRequested.exchange(false, std::memory_order_relaxed))
        RebindBackend();
    if (!sDeferred.empty()) {
        std::vector<Deferred> parked;
        parked.swap(sDeferred);
        if (sAvailable && sEnabled)
            for (const auto& d : parked)
                RouteLine(d.text, d.kind, d.bypassPacer);
    }
    if (sPacer.Empty()) return;
    if (!sAvailable || !sEnabled) {
        sPacer.Reset();
        return;
    }
    const std::string out = sPacer.Take(NowMs());
    if (out.empty()) return;
    LOG_DEBUG("TTS out: \"%s\"", out.c_str());
    SpeakRaw(out);
}

void Silence() {
    std::lock_guard<std::mutex> lock(sMutex);
    sPacer.Reset();
    sDeferred.clear();
    if (!sAvailable || !sBackend || !OnBackendThread()) return;
    StopBackend();
}

void QueueSpeak(const std::string& text) {
    // Normalised on the way in, like Speak: queued lines reach the reader without passing Speak.
    std::string normalised = SpeechNormalise::Normalise(text);
    std::lock_guard<std::mutex> lock(sMutex);
    sQueue.push_back(std::move(normalised));
}

void FlushQueue() {
    std::lock_guard<std::mutex> lock(sMutex);
    if (!sAvailable || !sEnabled) {
        sQueue.clear();
        return;
    }
    for (const auto& text : sQueue) {
        DevServer::RecordSpeech(text);
        if (OnBackendThread())
            SpeakRaw(text);
        else
            sDeferred.push_back({text, SpeechPacer::Kind::Immediate, true});
    }
    sQueue.clear();
}

void SetEnabled(bool enabled) {
    std::lock_guard<std::mutex> lock(sMutex);
    sEnabled = enabled;
    if (!enabled) {
        sPacer.Reset();
        sDeferred.clear();
        if (sBackend && OnBackendThread())
            StopBackend();
    }
    LOG_INFO("TTS %s", enabled ? "enabled" : "disabled");
}

bool IsEnabled() {
    return sEnabled;
}

bool IsAvailable() {
    return sAvailable;
}

std::string GetEngineName() {
    std::lock_guard<std::mutex> lock(sMutex);
    // Copied rather than handed out straight from Prism: the backend owns that string and a
    // re-bind frees it.
    if (!sAvailable || !sBackend) return Vocab::EngineNone;
    return prism_backend_name(sBackend);
}

std::string GetEngineInfo() {
    std::lock_guard<std::mutex> lock(sMutex);
    if (!sAvailable) return Vocab::EngineTtsUnavailable;
    if (!sBackend) return Vocab::EngineBackendUnavailable;

    std::string info = Vocab::EngineLabel;
    info += prism_backend_name(sBackend);
    info += std::string(Vocab::EngineFeatures);

    // Only the four SRAL used to report, in the same words — this string is SPOKEN (F-key engine
    // info), and Prism's other twenty-odd bits are voice-enumeration and PCM plumbing a player has
    // no use for.
    const uint64_t features = prism_backend_get_features(sBackend);
    if (features & PRISM_BACKEND_SUPPORTS_SPEAK)      info += std::string(Vocab::EngineSpeech);
    if (features & PRISM_BACKEND_SUPPORTS_BRAILLE)    info += std::string(Vocab::EngineBraille);
    if (features & PRISM_BACKEND_SUPPORTS_SET_RATE)   info += std::string(Vocab::EngineRate);
    if (features & PRISM_BACKEND_SUPPORTS_SET_VOLUME) info += std::string(Vocab::EngineVolume);

    return info;
}

} // namespace TTS
