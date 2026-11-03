#include "flyover_match.h"

namespace Narrator {

namespace {

// True for a word that has at least one letter and no lowercase one (ASCII and Cyrillic UTF-8).
bool IsCaptionWord(const std::string& word)
{
    bool anyUpper = false;
    for (size_t i = 0; i < word.size();) {
        const unsigned char c = static_cast<unsigned char>(word[i]);
        if (c < 0x80) {
            if (c >= 'a' && c <= 'z')
                return false;
            if (c >= 'A' && c <= 'Z')
                anyUpper = true;
            ++i;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < word.size()) {
            const unsigned cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(word[i + 1]) & 0x3Fu);
            if (cp >= 0x430 && cp <= 0x45F) // Cyrillic lowercase
                return false;
            if (cp >= 0x400 && cp <= 0x42F) // Cyrillic uppercase
                anyUpper = true;
            i += 2;
        } else {
            ++i; // other scripts: neither case known, neither disqualifies
        }
    }
    return anyUpper;
}

} // namespace

std::string WithoutTrailingPunctuation(const std::string& text)
{
    size_t end = text.size();
    while (end > 0) {
        const unsigned char c = static_cast<unsigned char>(text[end - 1]);
        if (c > ' ' && c != '.' && c != '!')
            break;
        --end;
    }
    return text.substr(0, end);
}

bool FlyoverCovers(const std::string& flyover, const std::string& key)
{
    const std::string said = WithoutTrailingPunctuation(flyover);
    if (said == key)
        return true;

    const size_t space = said.find(' ');
    if (space == std::string::npos || said.size() - space - 1 != key.size())
        return false;
    return said.compare(space + 1, std::string::npos, key) == 0
        && IsCaptionWord(said.substr(0, space));
}

} // namespace Narrator
