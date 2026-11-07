#include "speech_pacer.h"

#include <algorithm>

namespace SpeechPacer {

namespace {

bool EndsSentence(const std::string& s)
{
    if (s.empty())
        return false;
    const char c = s.back();
    if (c == '.' || c == '!' || c == '?')
        return true;
    // UTF-8 ellipsis U+2026
    return s.size() >= 3 && s.compare(s.size() - 3, 3, "\xE2\x80\xA6") == 0;
}

} // namespace

std::string Join(const std::vector<std::string>& lines)
{
    if (lines.size() == 1)
        return lines[0];

    std::string out;
    for (const std::string& line : lines) {
        std::string part = line;
        if (!EndsSentence(part)) {
            while (!part.empty() && (part.back() == ' ' || part.back() == ',' || part.back() == ';' ||
                                        part.back() == ':'))
                part.pop_back();
            if (part.empty())
                continue;
            part += '.';
        }
        if (!out.empty())
            out += ' ';
        out += part;
    }
    return out;
}

uint64_t SpeakingMs(size_t chars, const Config& config)
{
    const double ms = static_cast<double>(chars) * 1000.0 / config.charsPerSecond;
    const uint64_t estimate = static_cast<uint64_t>(ms);
    return std::clamp(estimate, config.minSpeakMs, config.maxSpeakMs);
}

void Pacer::NotePress(uint64_t ms)
{
    mHasPress = true;
    mLastPressMs = ms;
}

void Pacer::Push(const std::string& text, Kind kind, uint64_t nowMs)
{
    if (text.empty())
        return;

    if (mLines.empty()) {
        mFirstMs = nowMs;
        mForcedAtMs = nowMs + mConfig.maxHoldMs;
        mImmediate = false;
    }
    mLines.push_back(text);

    if (kind != Kind::Immediate)
        return;

    // Caused by a press (the press may be stamped a few ms after `nowMs` on another thread).
    const bool pressed = mHasPress && (nowMs < mLastPressMs || nowMs - mLastPressMs < mConfig.pressWindowMs);
    if (pressed) {
        mImmediate = true;
        return;
    }

    const bool rapid = mHasSent && nowMs >= mLastSendMs && nowMs - mLastSendMs < mConfig.rapidMs;
    if (!rapid)
        mImmediate = true;
    else
        mForcedAtMs = std::min(mForcedAtMs, nowMs + mConfig.rapidHoldMs);
}

bool Pacer::Due(uint64_t nowMs) const
{
    if (mLines.empty())
        return false;
    if (mImmediate || nowMs >= mForcedAtMs)
        return true;
    return nowMs >= std::max(mFirstMs + mConfig.coalesceMs, mBusyUntilMs);
}

std::string Pacer::Take(uint64_t nowMs)
{
    if (!Due(nowMs))
        return {};
    std::string out = Join(mLines);
    mLines.clear();
    mImmediate = false;
    mHasSent = true;
    mLastSendMs = nowMs;
    mBusyUntilMs = nowMs + SpeakingMs(out.size(), mConfig);
    return out;
}

void Pacer::Reset()
{
    mLines.clear();
    mImmediate = false;
    mHasSent = false;
    mBusyUntilMs = 0;
}

} // namespace SpeechPacer
