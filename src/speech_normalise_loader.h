#pragma once

// Feeds the speech normaliser (speech_normalise.h) its game-derived tables: the rank pairs from the
// companion's X2AccessRanks (the game's own localisation) and the mod's keep-list and XCOM word
// from X2AccessVocab. Game thread only: it makes an outbound ProcessEvent, and the rank read
// localizes, so it never runs while a full-screen movie plays (CLAUDE.md, the Bink rule).

namespace SpeechNormalise {

/// Narrator::OnTick calls this every frame. Cheap once loaded; before that it retries on a
/// throttle until the vocabulary and the soldier-class templates exist. Loud when a table is
/// ambiguous or never arrives.
void Pump();

} // namespace SpeechNormalise
