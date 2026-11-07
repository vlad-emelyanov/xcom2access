#pragma once
#include <string>

namespace TTS {

/// How urgently a line must reach the player. Under JAWS only (NS-132: JAWS cuts the line it is
/// reading when the next arrives) Queued lines are coalesced and paced; every other reader gets
/// every line at once whatever this says.
///   Queued    event narration: combat, alerts. May wait ~200 ms to be joined with its neighbours.
///   Immediate the answer to a key press (focus, an on-demand read): leaves at once, joined behind
///             anything already pending.
enum class Pace { Queued, Immediate };

bool Init();
void Shutdown();

// Core speech. There is deliberately NO interrupt flag anywhere in this API: every line is handed
// to the backend as queued text, and the SCREEN READER decides whether it cuts in — the player's
// own reader settings govern that, not us. The Narrator orders lines; it never cuts them.
//
// Every line is run through SpeechNormalise (src/speech_normalise.h) first: full rank names for
// short ones, title case for ALL-CAPS words. That filter is the ONE place such rules live.
void Speak(const std::string& text, Pace pace = Pace::Queued);

/// A key or pad press was seen (any thread, lock-free). Under JAWS a focus line right after one is the
/// player's own and is never paced (NS-132). Call from every press source.
void NotePress();

/// Game-tick pump: sends what the JAWS pacer says is due. A no-op for every other reader. Game thread.
void Pump();

// The same, minus the normaliser. For exactly one caller: the text-entry echo, whose words are
// what the player typed and must be read as typed (src/text_input.cpp).
void SpeakVerbatim(const std::string& text);

// Stop what the screen reader is saying. For one job: a controller press, which a reader cannot
// see as the keypress it would have cut itself off for (src/gamepad.cpp).
void Silence();

// Queued speech for multi-part announcements
void QueueSpeak(const std::string& text);
void FlushQueue();

// Toggle
void SetEnabled(bool enabled);
bool IsEnabled();

// Status
bool IsAvailable();
std::string GetEngineName();
std::string GetEngineInfo();

} // namespace TTS
