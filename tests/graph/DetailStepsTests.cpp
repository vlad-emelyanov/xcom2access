// The right-stick detail steps (src/detail_steps.h): the sentence split and the cursor. Pure.

#include "TestHarness.hpp"
#include "detail_steps.h"

using namespace DetailSteps;

TEST(DetailSteps_SplitsSentencesKeepingTerminators)
{
    const auto s = SplitSentences("Unlocks a new weapon. Costs power! Worth it? Yes.");
    CHECK_EQ(size_t(4), s.size());
    CHECK_EQ(std::string("Unlocks a new weapon."), s[0]);
    CHECK_EQ(std::string("Costs power!"), s[1]);
    CHECK_EQ(std::string("Worth it?"), s[2]);
    CHECK_EQ(std::string("Yes."), s[3]);
}

TEST(DetailSteps_DoesNotSplitInsideAbbreviationsOrNumbers)
{
    const auto s = SplitSentences("Gives +2.5 aim, e.g. against armor. Done.");
    CHECK_EQ(size_t(2), s.size());
    CHECK_EQ(std::string("Gives +2.5 aim, e.g. against armor."), s[0]);
}

TEST(DetailSteps_SplitsOnLineBreaksAndKeepsNoTextOut)
{
    const auto s = SplitSentences("First line\nSecond line. Third \"quoted.\" Fourth");
    CHECK_EQ(size_t(4), s.size());
    CHECK_EQ(std::string("First line"), s[0]);
    CHECK_EQ(std::string("Second line."), s[1]);
    CHECK_EQ(std::string("Third \"quoted.\""), s[2]);
    CHECK_EQ(std::string("Fourth"), s[3]);
    CHECK_EQ(size_t(0), SplitSentences("  \n ").size());
    CHECK_EQ(size_t(1), SplitSentences("No terminator").size());
}

TEST(DetailSteps_SplitsRussianAtUppercaseOnly)
{
    // "Первое предложение. Второе, т. е. целое." : the "т. е." is lowercase after the dot.
    const auto s = SplitSentences(
        "\xD0\x9F\xD0\xB5\xD1\x80\xD0\xB2\xD0\xBE\xD0\xB5. \xD0\x92\xD1\x82\xD0\xBE\xD1\x80\xD0\xBE\xD0\xB5, "
        "\xD1\x82. \xD0\xB5. \xD1\x86\xD0\xB5\xD0\xBB\xD0\xBE\xD0\xB5.");
    CHECK_EQ(size_t(2), s.size());
}

TEST(DetailSteps_CursorStepsDownFromBeforeTheFirstLine)
{
    Cursor c;
    StepResult r = c.Step(7, 3, +1);
    CHECK(r.moved);
    CHECK_EQ(0, r.index);
    CHECK_EQ(1, c.Step(7, 3, +1).index);
    CHECK_EQ(2, c.Step(7, 3, +1).index);
    CHECK(!c.Step(7, 3, +1).moved); // the end: no wrap
    CHECK_EQ(1, c.Step(7, 3, -1).index);
}

TEST(DetailSteps_CursorIsSilentAtTheTopAndResetsOnANewKey)
{
    Cursor c;
    CHECK(!c.Step(1, 3, -1).moved); // nothing read yet, nothing before it
    CHECK_EQ(0, c.Step(1, 3, +1).index);
    CHECK(!c.Step(1, 3, -1).moved); // at line 0, nothing above
    CHECK_EQ(1, c.Step(1, 3, +1).index);
    CHECK_EQ(0, c.Step(2, 3, +1).index); // another selection: back to the first line
    c.Step(2, 3, +1);
    c.Reset();
    CHECK_EQ(0, c.Step(2, 3, +1).index);
}

TEST(DetailSteps_CursorSurvivesACardThatGetsShorter)
{
    Cursor c;
    c.Step(1, 5, +1);
    c.Step(1, 5, +1);
    c.Step(1, 5, +1);
    c.Step(1, 5, +1); // at 3
    CHECK_EQ(0, c.Step(1, 2, -1).index); // clamped to the last line (1), then one up
    CHECK(!c.Step(1, 0, +1).moved);
}

TEST(DetailSteps_BumperTabClampsAtBothEnds)
{
    CHECK_EQ(1, NextTab(0, true));
    CHECK_EQ(2, NextTab(1, true));
    CHECK_EQ(2, NextTab(2, true));  // Armor is the last: no wrap to Items
    CHECK_EQ(1, NextTab(2, false));
    CHECK_EQ(0, NextTab(1, false));
    CHECK_EQ(0, NextTab(0, false)); // Items is the first: no wrap to Armor
    CHECK_EQ(-1, NextTab(-1, true)); // no selected tab known: nothing to predict
    CHECK_EQ(5, NextTab(5, false));
}

TEST(DetailSteps_PadDetailsScreenIsResearchOrBuildItemsOnly)
{
    CHECK(PadDetailsScreen(true, false));
    CHECK(PadDetailsScreen(false, true));
    CHECK(!PadDetailsScreen(false, false)); // proving ground, black market, PCS, archives
}
