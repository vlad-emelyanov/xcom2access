#include "speech_normalise_loader.h"

#include "game_ui_core.h"
#include "log.h"
#include "script_call.h"
#include "speech_normalise.h"
#include "vocab.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>
#include <vector>

namespace SpeechNormalise {

namespace {

constexpr const char* kRanksClass = "X2AccessRanks";
constexpr const char* kRanksFunction = "DescribeRanks";
// Must match X2AccessRanks.REC_SEP and FLD_SEP.
constexpr const char* kRecSep = "~|~";
constexpr const char* kFldSep = "~:~";

constexpr uint64_t kRetryMs = 2000;
constexpr int kGiveUpAfter = 40; // ~80 s without templates: say so once, keep trying slowly

uint64_t sLastTryMs = 0;
int sRankTries = 0;
bool sGaveUpLogged = false;

std::vector<RankPair> ParseRanks(const std::string& wire)
{
    std::vector<RankPair> pairs;
    const size_t recLen = std::char_traits<char>::length(kRecSep);
    const size_t fldLen = std::char_traits<char>::length(kFldSep);
    size_t pos = 0;
    while (pos <= wire.size()) {
        size_t next = wire.find(kRecSep, pos);
        const std::string record = wire.substr(pos, next == std::string::npos ? next : next - pos);
        const size_t mid = record.find(kFldSep);
        if (mid != std::string::npos)
            pairs.push_back({record.substr(0, mid), record.substr(mid + fldLen)});
        if (next == std::string::npos)
            break;
        pos = next + recLen;
    }
    return pairs;
}

void LoadWords()
{
    const std::string acronyms = Vocab::Lookup("SpeechAcronyms");
    const std::string xcom = Vocab::Lookup("SpeechXcomWord");
    if (acronyms.empty() && xcom.empty())
        return; // vocabulary not loaded yet (Lookup is empty until it is)
    if (acronyms.empty())
        LOG_ERROR("SpeechNormalise: SpeechAcronyms is empty, all-caps words will not be normalised");
    if (xcom.empty())
        LOG_ERROR("SpeechNormalise: SpeechXcomWord is empty, XCOM will be left as written");
    if (acronyms.empty())
        return;
    SetWords(SplitWords(acronyms), xcom);
    LOG_INFO("SpeechNormalise: keep-list \"%s\", XCOM spoken as \"%s\"", acronyms.c_str(),
        xcom.c_str());
}

void LoadRanks()
{
    std::string wire;
    if (!GameUI::CallCompanion(kRanksClass, kRanksFunction, nullptr, &wire))
        return; // companion object not there yet; CallCompanion logged why
    ++sRankTries;
    if (wire.empty()) {
        if (sRankTries >= kGiveUpAfter && !sGaveUpLogged) {
            sGaveUpLogged = true;
            LOG_ERROR("SpeechNormalise: no soldier-class ranks after %d tries; short ranks will "
                      "be spoken as the game prints them", sRankTries);
        }
        return;
    }

    std::vector<RankPair> pairs = ParseRanks(wire);
    RankTable table = BuildRankTable(pairs);
    for (const std::string& s : table.ambiguous)
        LOG_ERROR("SpeechNormalise: short rank \"%s\" is a different full rank in different "
                  "classes; it is NOT expanded", s.c_str());
    for (const std::string& s : table.skipped)
        LOG_INFO("SpeechNormalise: short rank \"%s\" has no abbreviation mark, not expanded",
            s.c_str());
    std::string listing;
    for (const auto& e : table.expand)
        listing += (listing.empty() ? "" : ", ") + e.first + " -> " + e.second;
    LOG_INFO("SpeechNormalise: %zu rank pairs read, %zu short ranks expanded: %s", pairs.size(),
        table.expand.size(), listing.c_str());
    SetRanks(std::move(table));
}

} // namespace

void Pump()
{
    if (RanksLoaded() && WordsLoaded())
        return;
    const uint64_t now = GetTickCount64();
    if (now - sLastTryMs < (sGaveUpLogged ? kRetryMs * 5 : kRetryMs))
        return;
    sLastTryMs = now;

    if (!WordsLoaded())
        LoadWords();
    // Localizes: never while a movie plays (the movie thread walks the same unlocked config cache).
    if (!RanksLoaded() && !GameUI::MoviePlaying())
        LoadRanks();
}

} // namespace SpeechNormalise
