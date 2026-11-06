#pragma once

// The speech normaliser: the ONE filter every line passes through on its way to the screen reader
// (TTS::Speak). It exists because readers mangle two things the game prints — short rank
// abbreviations ("Sq." read as "square") and ALL-CAPS words (spelled letter by letter) — and
// because fixing that per producer would be a hundred edits that miss the next screen. Later
// "how a reader mishandles our text" rules go HERE, in Normalise(), nowhere else.
//
// STL-only and pure on purpose: tests/ compiles this TU standalone. Nothing here calls into the
// engine and nothing here localizes anything — the game-derived tables arrive through the Set*
// functions, loaded on the game thread by speech_normalise_loader.cpp.
//
// It changes letter case and replaces tokens, never punctuation, so it cannot break the
// AppendPhrase terminator rules (docs/graph-kernel.md): the only punctuation it removes is the
// abbreviation dot that is part of a short rank token itself.

#include <string>
#include <utility>
#include <vector>

namespace SpeechNormalise {

struct RankPair {
    std::string shortName; // as the game prints it, e.g. "Rk."
    std::string fullName;  // the same rank index's full name, e.g. "Rookie"
};

struct RankTable {
    std::vector<std::pair<std::string, std::string>> expand; // short -> full, safe to expand
    std::vector<std::string> fulls;       // every distinct full rank name
    std::vector<std::string> ambiguous;   // shorts that map to different full names: NOT expanded
    std::vector<std::string> skipped;     // shorts whose shape is an ordinary word: NOT expanded
};

/// Table from per-class (short, full) rank pairs. A short is expanded only if it is the same
/// token for one full name everywhere, and it carries a '.' or '-' (an abbreviation's shape: a bare
/// word is also a common word and is never rewritten).
RankTable BuildRankTable(const std::vector<RankPair>& pairs);

struct Config {
    RankTable ranks;
    std::vector<std::string> keepAcronyms; // words that stay in capitals (compared in upper case)
    std::string xcomWord;                  // replaces the word XCOM in any case; empty = leave
    bool capsEnabled = false;              // false until the keep list is loaded: no list, no change
};

/// Pure: the normalised text. Invalid UTF-8 comes back unchanged.
std::string Normalise(const std::string& utf8, const Config& config);

/// Split a whitespace-, comma- or semicolon-separated word list.
std::vector<std::string> SplitWords(const std::string& list);

// ---- process-wide state used by TTS::Speak ----

/// Game thread, once the data is available. Thread-safe against Normalise().
void SetRanks(RankTable table);
void SetWords(const std::vector<std::string>& keepAcronyms, const std::string& xcomWord);
bool RanksLoaded();
bool WordsLoaded();

/// Normalise with the process-wide state. Any thread. Never calls into the engine.
std::string Normalise(const std::string& utf8);

} // namespace SpeechNormalise
