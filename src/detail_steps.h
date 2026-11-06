#pragma once

// The right-stick detail steps (NS-121): a details card read one short step at a time. Pure and
// STL-only on purpose, so tests/ compiles this TU standalone. Nothing here knows the game, a
// screen or the speech layer: the recipe hands in the card's own lines and gets back what to say.

#include <string>
#include <vector>

namespace DetailSteps {

/// Splits game text into sentences, each keeping its own terminator, so a paragraph can be read a
/// sentence per press. A boundary is . ! ? or an ellipsis, optionally followed by a closing quote
/// or bracket, then whitespace, then something that is NOT a lowercase letter (so "e.g. the" and
/// "approx. five" stay whole, in English and Russian alike). A line break is always a boundary.
/// Nothing is dropped or reworded: joined with single spaces the pieces are the input, trimmed.
std::vector<std::string> SplitSentences(const std::string& text);

/// NS-125: which commodity screens take the pad's right stick: a research list, or Engineering's
/// Build Items. Every other screen of the family (proving ground, black market, PCS) answers false.
inline bool PadDetailsScreen(bool researchList, bool buildItems) { return researchList || buildItems; }

/// NS-125: the tab Build Items lands on after a bumper, the way the game's own handler decides it
/// (UIInventory_BuildItems.OnUnrealCommand): LB steps down while above tab 0, RB steps up while
/// below the last tab (Armor, index 2). Clamped, never wrapped, so at an end it returns `selected`.
/// The caller sends the game's own bumper code only when this differs, and the game applies it.
inline int NextTab(int selected, bool next)
{
    constexpr int kLastTab = 2; // EUIItemType: Misc (shown first) = 0, Weapon = 1, Armor = 2
    if (selected < 0 || selected > kLastTab)
        return selected;
    if (next)
        return selected < kLastTab ? selected + 1 : selected;
    return selected > 0 ? selected - 1 : selected;
}

/// Where a step landed.
struct StepResult {
    bool moved = false; // false: the cursor is already at that end, and stays there
    int index = -1;     // the line to speak when moved
};

/// A cursor over a list of lines, keyed on what the lines belong to. Moving to a different key
/// (another list selection, another screen) puts it back before the first line, so the next step
/// down gives line 0 again. Never wraps: at an end it reports not-moved and keeps its place.
class Cursor {
public:
    void Reset() { m_key = 0; m_pos = -1; m_have = false; }

    /// `key` identifies the subject (any value that changes when the subject does), `count` is the
    /// number of lines it has right now, `delta` is +1 for the next line and -1 for the previous.
    StepResult Step(unsigned long long key, int count, int delta);

private:
    unsigned long long m_key = 0;
    int m_pos = -1;
    bool m_have = false;
};

} // namespace DetailSteps
