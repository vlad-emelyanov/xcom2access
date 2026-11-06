#include "detail_steps.h"

namespace DetailSteps {

namespace {

bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// Lowercase for the sentence-start test: ASCII a-z, and the Cyrillic lowercase block U+0430 to
// U+044F plus yo (UTF-8 D0 B0..BF, D1 80..8F, D1 91). Anything else - an uppercase letter, a
// digit, a quote - starts a sentence.
bool StartsLowercase(const std::string& s, size_t i)
{
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c >= 'a' && c <= 'z')
        return true;
    if (i + 1 >= s.size())
        return false;
    const unsigned char d = static_cast<unsigned char>(s[i + 1]);
    if (c == 0xD0)
        return d >= 0xB0 && d <= 0xBF;
    if (c == 0xD1)
        return (d >= 0x80 && d <= 0x8F) || d == 0x91;
    return false;
}

bool IsTerminator(char c) { return c == '.' || c == '!' || c == '?'; }

void Push(std::vector<std::string>& out, const std::string& text, size_t from, size_t to)
{
    while (from < to && IsSpace(text[from]))
        from++;
    while (to > from && IsSpace(text[to - 1]))
        to--;
    if (to > from)
        out.push_back(text.substr(from, to - from));
}

} // namespace

std::vector<std::string> SplitSentences(const std::string& text)
{
    std::vector<std::string> out;
    size_t start = 0;
    size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (c == '\n') {
            Push(out, text, start, i);
            start = ++i;
            continue;
        }
        if (!IsTerminator(c)) {
            i++;
            continue;
        }
        // The run of terminators ("?!", "..."), then closing quotes / brackets that belong to it.
        size_t end = i + 1;
        while (end < text.size() && IsTerminator(text[end]))
            end++;
        while (end < text.size()
            && (text[end] == '"' || text[end] == '\'' || text[end] == ')' || text[end] == ']'))
            end++;
        if (end < text.size() && IsSpace(text[end])) {
            size_t next = end;
            while (next < text.size() && IsSpace(text[next]))
                next++;
            if (next >= text.size() || !StartsLowercase(text, next)) {
                Push(out, text, start, end);
                start = next;
                i = next;
                continue;
            }
        }
        i = end;
    }
    Push(out, text, start, text.size());
    return out;
}

StepResult Cursor::Step(unsigned long long key, int count, int delta)
{
    if (!m_have || key != m_key) {
        m_key = key;
        m_pos = -1;
        m_have = true;
    }
    if (m_pos >= count)
        m_pos = count - 1; // the card got shorter under the same subject
    const int next = m_pos + delta;
    if (count <= 0 || next < 0 || next >= count)
        return {};
    m_pos = next;
    return {true, next};
}

} // namespace DetailSteps
