#pragma once
#include <string>

namespace TTS {

bool Init();
void Shutdown();

// Core speech. There is deliberately NO interrupt flag anywhere in this API: every line is handed
// to the backend as queued text, and the SCREEN READER decides whether it cuts in — the player's
// own reader settings govern that, not us. The Narrator orders lines; it never cuts them.
//
// Every line is run through SpeechNormalise (src/speech_normalise.h) first: full rank names for
// short ones, sentence case for ALL-CAPS words. That filter is the ONE place such rules live.
void Speak(const std::string& text);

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
