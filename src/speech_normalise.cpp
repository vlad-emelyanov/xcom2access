#include "speech_normalise.h"

#include <algorithm>
#include <mutex>

namespace SpeechNormalise {

namespace {

using U32 = std::u32string;

// ---- UTF-8 <-> code points (no Windows API: this TU is compiled by the test target) ----

bool Decode(const std::string& in, U32& out)
{
    out.clear();
    const size_t n = in.size();
    for (size_t i = 0; i < n;) {
        const unsigned char c = static_cast<unsigned char>(in[i]);
        char32_t cp;
        size_t len;
        if (c < 0x80) { cp = c; len = 1; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; len = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; len = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; len = 4; }
        else return false;
        if (i + len > n) return false;
        for (size_t k = 1; k < len; ++k) {
            const unsigned char cc = static_cast<unsigned char>(in[i + k]);
            if ((cc & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (cc & 0x3F);
        }
        out.push_back(cp);
        i += len;
    }
    return true;
}

std::string Encode(const U32& in)
{
    std::string out;
    out.reserve(in.size());
    for (char32_t cp : in) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }
    return out;
}

// ---- case: ASCII, Latin-1, Latin Extended-A, Cyrillic. Our own table, never the C runtime's:
// towlower in the "C" locale is not guaranteed past ASCII, and speech must not depend on it. ----

bool ExtAOddUpper(char32_t c) { return (c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E); }

char32_t Lower(char32_t c)
{
    if (c >= 'A' && c <= 'Z') return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    if (c >= 0x100 && c <= 0x17F) {
        if (c == 0x130 || c == 0x131 || c == 0x138 || c == 0x149 || c == 0x17F) return c;
        if (c == 0x178) return 0xFF;
        const bool isUpper = ExtAOddUpper(c) ? (c & 1) != 0 : (c & 1) == 0;
        return isUpper ? c + 1 : c;
    }
    if (c >= 0x410 && c <= 0x42F) return c + 32;
    if (c >= 0x400 && c <= 0x40F) return c + 80;
    return c;
}

char32_t Upper(char32_t c)
{
    if (c >= 'a' && c <= 'z') return c - 32;
    if (c >= 0xE0 && c <= 0xFE && c != 0xF7) return c - 32;
    if (c == 0xFF) return 0x178;
    if (c >= 0x100 && c <= 0x17F) {
        if (c == 0x130 || c == 0x131 || c == 0x138 || c == 0x149 || c == 0x17F || c == 0x178)
            return c;
        const bool isLower = ExtAOddUpper(c) ? (c & 1) == 0 : (c & 1) != 0;
        return isLower ? c - 1 : c;
    }
    if (c >= 0x430 && c <= 0x44F) return c - 32;
    if (c >= 0x450 && c <= 0x45F) return c - 80;
    return c;
}

bool IsUpper(char32_t c) { return Lower(c) != c; }
bool IsLower(char32_t c) { return Upper(c) != c || c == 0xDF; }
bool IsLetter(char32_t c) { return IsUpper(c) || IsLower(c); }
bool IsDigit(char32_t c) { return c >= '0' && c <= '9'; }
bool IsWordChar(char32_t c) { return IsLetter(c) || IsDigit(c); }
bool IsApostrophe(char32_t c) { return c == '\'' || c == 0x2019; }

U32 Widen(const std::string& s)
{
    U32 out;
    if (!Decode(s, out))
        out.clear();
    return out;
}

U32 UpperAll(U32 s)
{
    for (char32_t& c : s)
        c = Upper(c);
    return s;
}

bool MatchAt(const U32& text, size_t pos, const U32& token)
{
    if (pos + token.size() > text.size())
        return false;
    return std::equal(token.begin(), token.end(), text.begin() + static_cast<std::ptrdiff_t>(pos));
}

bool IsSep(char32_t c) { return c == ' ' || c == ',' || c == ';' || c == '\t'; }

// ---- rank expansion ----

struct WideRank {
    U32 shortName;
    U32 fullName;
};

bool EndsWithWord(const U32& text, const U32& word)
{
    size_t end = text.size();
    while (end > 0 && IsSep(text[end - 1]))
        --end;
    if (end < word.size())
        return false;
    const size_t start = end - word.size();
    if (!MatchAt(text, start, word))
        return false;
    return start == 0 || !IsWordChar(text[start - 1]);
}

bool StartsWithWord(const U32& text, size_t pos, const U32& word)
{
    while (pos < text.size() && IsSep(text[pos]))
        ++pos;
    if (!MatchAt(text, pos, word))
        return false;
    const size_t after = pos + word.size();
    return after >= text.size() || !IsWordChar(text[after]);
}

U32 ExpandRanks(const U32& text, const std::vector<WideRank>& ranks)
{
    if (ranks.empty())
        return text;
    U32 out;
    out.reserve(text.size() + 16);
    const size_t n = text.size();
    size_t i = 0;
    while (i < n) {
        const bool boundary = i == 0 || !IsWordChar(text[i - 1]);
        const WideRank* hit = nullptr;
        if (boundary && IsLetter(text[i])) {
            for (const WideRank& r : ranks) { // longest short first
                if (!MatchAt(text, i, r.shortName))
                    continue;
                const size_t after = i + r.shortName.size();
                if (after < n && IsWordChar(text[after]))
                    continue; // "Rk.Fiona" is not the token
                hit = &r;
                break;
            }
        }
        if (!hit) {
            out.push_back(text[i++]);
            continue;
        }
        const size_t after = i + hit->shortName.size();
        const bool dupBefore = EndsWithWord(out, hit->fullName);
        const bool dupAfter = !dupBefore && StartsWithWord(text, after, hit->fullName);
        if (!dupBefore && !dupAfter) {
            out += hit->fullName; // the abbreviation dot goes with the token...
            i = after;
            // ...except at the very end of the line: the producer's AppendPhrase saw that dot as a
            // terminator and joined the next phrase with a space, so keep one.
            if (i >= n && hit->shortName.back() == U'.')
                out.push_back(U'.');
            continue;
        }
        // The rank is already said right beside it: drop the abbreviation and the separator after it.
        i = after;
        while (i < n && IsSep(text[i]))
            ++i;
        if (i >= n) {
            while (!out.empty() && IsSep(out.back()))
                out.pop_back();
        }
    }
    return out;
}

// ---- all-caps words ----

struct Span {
    size_t begin;
    size_t end;
    bool capsEligible; // letters only, 2+ letters, all upper
    bool isXcom;       // the word XCOM in any case
};

std::vector<Span> FindWords(const U32& t)
{
    static const U32 kXcom = U"XCOM";
    std::vector<Span> words;
    const size_t n = t.size();
    size_t i = 0;
    while (i < n) {
        if (!IsWordChar(t[i])) {
            ++i;
            continue;
        }
        size_t j = i;
        while (j < n) {
            if (IsWordChar(t[j])) {
                ++j;
                continue;
            }
            // An apostrophe between two letters belongs to the word: "ADVENT'S" is one word.
            if (IsApostrophe(t[j]) && j + 1 < n && IsLetter(t[j + 1]) && IsLetter(t[j - 1])) {
                ++j;
                continue;
            }
            break;
        }
        Span w{i, j, true, false};
        size_t letters = 0;
        bool digits = false;
        for (size_t k = i; k < j; ++k) {
            if (IsApostrophe(t[k]))
                continue;
            if (IsDigit(t[k]))
                digits = true;
            if (!IsLetter(t[k]) || !IsUpper(t[k]))
                w.capsEligible = false;
            if (IsLetter(t[k]))
                ++letters;
        }
        if (letters < 2 || digits)
            w.capsEligible = false;
        // XCOM, alone or as the stem of a possessive ("XCOM's").
        w.isXcom = !digits && j - i >= 4 && UpperAll(t.substr(i, 4)) == kXcom
            && (j - i == 4 || IsApostrophe(t[i + 4]));
        words.push_back(w);
        i = j;
    }
    return words;
}

U32 FixCaps(const U32& text, bool capsEnabled, const std::vector<U32>& keep, const U32& xcom)
{
    const std::vector<Span> words = FindWords(text);
    U32 out;
    out.reserve(text.size() + 8);
    size_t cursor = 0;
    for (const Span& w : words) {
        out.append(text, cursor, w.begin - cursor);
        cursor = w.end;
        const U32 word = text.substr(w.begin, w.end - w.begin);
        const bool member = capsEnabled && w.capsEligible;
        if (w.isXcom && !xcom.empty()) {
            out += xcom; // the replacement is written as the vocabulary has it
            for (size_t k = 4; k < word.size(); ++k)
                out.push_back(Lower(word[k])); // the possessive tail: "'s"
            continue;
        }
        if (!member) {
            out += word;
            continue;
        }
        size_t stemLen = word.size();
        for (size_t k = 0; k < word.size(); ++k) {
            if (IsApostrophe(word[k])) {
                stemLen = k;
                break;
            }
        }
        const bool kept
            = std::find(keep.begin(), keep.end(), word.substr(0, stemLen)) != keep.end();
        if (kept) {
            out += word.substr(0, stemLen);
            for (size_t k = stemLen; k < word.size(); ++k)
                out.push_back(Lower(word[k])); // the possessive tail: "HP's"
            continue;
        }
        for (size_t k = 0; k < word.size(); ++k)
            out.push_back(k == 0 ? word[k] : Lower(word[k])); // title case: every word
    }
    out.append(text, cursor, U32::npos);
    return out;
}

// ---- a dotted abbreviation ("U.S.", "U.K.") followed by a lower-case word ----
// AppendPhrase saw the abbreviation's final dot as a terminator and joined the next phrase with a
// space only, so "Eastern U.S." + "button" reads as one run-on phrase. Put the separator back.

U32 FixDottedAbbreviations(const U32& t)
{
    U32 out;
    out.reserve(t.size() + 4);
    const size_t n = t.size();
    size_t i = 0;
    while (i < n) {
        const bool boundary = i == 0 || !IsWordChar(t[i - 1]);
        if (boundary && IsUpper(t[i]) && i + 3 < n && t[i + 1] == '.') {
            // two or more single capital letters, each followed by a dot
            size_t j = i;
            size_t pairs = 0;
            while (j + 1 < n && IsUpper(t[j]) && t[j + 1] == '.') {
                j += 2;
                ++pairs;
            }
            if (pairs >= 2 && j + 1 < n && t[j] == ' ' && IsLower(t[j + 1])) {
                out.append(t, i, j - i);
                out += U", ";
                i = j + 1;
                continue;
            }
        }
        out.push_back(t[i++]);
    }
    return out;
}

// ---- process-wide state ----

std::mutex sMutex;
Config sConfig;
bool sRanksLoaded = false;
bool sWordsLoaded = false;

} // namespace

std::vector<std::string> SplitWords(const std::string& list)
{
    std::vector<std::string> out;
    std::string cur;
    for (char c : list) {
        if (c == ' ' || c == ',' || c == ';' || c == '\t' || c == '\r' || c == '\n') {
            if (!cur.empty())
                out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty())
        out.push_back(cur);
    return out;
}

RankTable BuildRankTable(const std::vector<RankPair>& pairs)
{
    RankTable table;
    std::vector<std::pair<std::string, std::string>> seen; // short -> full, first sighting
    auto addUnique = [](std::vector<std::string>& v, const std::string& s) {
        if (std::find(v.begin(), v.end(), s) == v.end())
            v.push_back(s);
    };
    for (const RankPair& p : pairs) {
        if (p.fullName.empty())
            continue;
        addUnique(table.fulls, p.fullName);
        if (p.shortName.empty() || p.shortName == p.fullName)
            continue;
        const bool abbreviationShape
            = p.shortName.find('.') != std::string::npos || p.shortName.find('-') != std::string::npos;
        if (!abbreviationShape) {
            addUnique(table.skipped, p.shortName);
            continue;
        }
        auto it = std::find_if(seen.begin(), seen.end(),
            [&](const std::pair<std::string, std::string>& e) { return e.first == p.shortName; });
        if (it == seen.end())
            seen.emplace_back(p.shortName, p.fullName);
        else if (it->second != p.fullName)
            addUnique(table.ambiguous, p.shortName);
    }
    for (const auto& e : seen)
        if (std::find(table.ambiguous.begin(), table.ambiguous.end(), e.first) == table.ambiguous.end())
            table.expand.push_back(e);
    return table;
}

std::string Normalise(const std::string& utf8, const Config& config)
{
    if (utf8.empty())
        return utf8;
    U32 text;
    if (!Decode(utf8, text))
        return utf8;

    std::vector<WideRank> ranks;
    for (const auto& e : config.ranks.expand) {
        WideRank r{Widen(e.first), Widen(e.second)};
        if (!r.shortName.empty() && !r.fullName.empty())
            ranks.push_back(std::move(r));
    }
    std::stable_sort(ranks.begin(), ranks.end(),
        [](const WideRank& a, const WideRank& b) { return a.shortName.size() > b.shortName.size(); });
    text = ExpandRanks(text, ranks);

    std::vector<U32> keep;
    for (const std::string& k : config.keepAcronyms)
        keep.push_back(UpperAll(Widen(k)));
    text = FixCaps(text, config.capsEnabled, keep, Widen(config.xcomWord));
    text = FixDottedAbbreviations(text);
    return Encode(text);
}

void SetRanks(RankTable table)
{
    std::lock_guard<std::mutex> lock(sMutex);
    sConfig.ranks = std::move(table);
    sRanksLoaded = true;
}

void SetWords(const std::vector<std::string>& keepAcronyms, const std::string& xcomWord)
{
    std::lock_guard<std::mutex> lock(sMutex);
    sConfig.keepAcronyms = keepAcronyms;
    sConfig.xcomWord = xcomWord;
    sConfig.capsEnabled = true;
    sWordsLoaded = true;
}

bool RanksLoaded()
{
    std::lock_guard<std::mutex> lock(sMutex);
    return sRanksLoaded;
}

bool WordsLoaded()
{
    std::lock_guard<std::mutex> lock(sMutex);
    return sWordsLoaded;
}

std::string Normalise(const std::string& utf8)
{
    Config copy;
    {
        std::lock_guard<std::mutex> lock(sMutex);
        if (!sRanksLoaded && !sWordsLoaded)
            return utf8;
        copy = sConfig;
    }
    return Normalise(utf8, copy);
}

} // namespace SpeechNormalise
