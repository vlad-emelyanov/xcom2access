// The speech normaliser (src/speech_normalise.h): short ranks to full ranks, ALL-CAPS words to
// title case. Pure string logic, no engine. The target is built with /utf-8 for the Cyrillic literals.

#include "TestHarness.hpp"
#include "speech_normalise.h"

using namespace SpeechNormalise;

namespace
{

std::string Utf8(const std::u32string& s)
{
    std::string out;
    for (char32_t cp : s)
    {
        if (cp < 0x80)
            out += static_cast<char>(cp);
        else if (cp < 0x800)
        {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
        else
        {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }
    return out;
}

Config EnglishConfig()
{
    Config c;
    c.ranks = BuildRankTable({
        {"Rk.", "Rookie"}, {"Sq.", "Squaddie"}, {"Cpl.", "Corporal"}, {"Sgt.", "Sergeant"},
        {"Lt.", "Lieutenant"}, {"Cpt.", "Captain"}, {"Maj.", "Major"}, {"Col.", "Colonel"},
        {"Brig.", "Brigadier"},
        // The psi class: Rk. agrees, the others are its own.
        {"Rk.", "Rookie"}, {"Int.", "Initiate"}, {"War.", "Warlock"},
    });
    c.keepAcronyms = SplitWords("HP XP AP UFO AWC GTS PCS KIA MIA VIP MEC");
    c.xcomWord = "X-Com";
    c.capsEnabled = true;
    return c;
}

std::string N(const std::string& s) { return Normalise(s, EnglishConfig()); }

} // namespace

TEST(SpeechNormalise_ShortRanksBecomeFullRanks)
{
    CHECK_EQ(std::string("Rookie Fiona Duff"), N("Rk. Fiona Duff"));
    CHECK_EQ(std::string("Lieutenant Osei, Captain Vega"), N("Lt. Osei, Cpt. Vega"));
    CHECK_EQ(std::string("Rank: Squaddie."), N("Rank: Sq."));
    CHECK_EQ(std::string("Warlock Ito"), N("War. Ito"));
}

TEST(SpeechNormalise_RankNeedsWholeToken)
{
    CHECK_EQ(std::string("Rk.Fiona"), N("Rk.Fiona"));
    CHECK_EQ(std::string("PRk. x"), N("PRk. x")); // mid-word, and a lone capital P is not a run
    CHECK_EQ(std::string("Perk. Sq"), N("Perk. Sq")); // "rk." inside a word is not a rank
}

TEST(SpeechNormalise_AdjacentDuplicateRankCollapses)
{
    CHECK_EQ(std::string("Squaddie Emily Jones"), N("Squaddie Sq. Emily Jones"));
    CHECK_EQ(std::string("Squaddie Emily"), N("Sq. Squaddie Emily"));
    CHECK_EQ(std::string("Rookie, Fiona Duff"), N("Rookie, Rk. Fiona Duff"));
    CHECK_EQ(std::string("Soldier Bonds, Squaddie Emily Jones"),
        N("SOLDIER BONDS, Squaddie Sq. Emily Jones"));
    // A trailing duplicate leaves no dangling separator behind.
    CHECK_EQ(std::string("Patrice Fournier, button, Rookie"), N("Patrice Fournier, button, Rookie, Rk."));
    // A different rank next door is not a duplicate.
    CHECK_EQ(std::string("Rookie Squaddie"), N("Rk. Squaddie"));
}

TEST(SpeechNormalise_TerminatorsSurviveRankExpansion)
{
    // The abbreviation dot goes with the token; a real terminator after it stays.
    CHECK_EQ(std::string("Rookie, Fiona."), N("Rk., Fiona."));
    CHECK_EQ(std::string("Say Rookie!"), N("Say Rk.!"));
    CHECK_EQ(std::string("Done."), N("Done."));
}

TEST(SpeechNormalise_StatusAcronymsStayCaps)
{
    CHECK_EQ(std::string("KIA"), N("KIA"));
    CHECK_EQ(std::string("MIA Fiona Duff"), N("MIA FIONA DUFF"));
    CHECK_EQ(std::string("VIP Recovered"), N("VIP RECOVERED"));
}

TEST(SpeechNormalise_KeepListMatchesStemBeforeApostrophe)
{
    CHECK_EQ(std::string("HP's"), N("HP'S"));
    CHECK_EQ(std::string("Heal HP's Now"), N("HEAL HP'S NOW"));
}

TEST(SpeechNormalise_RankAtEndKeepsATerminator)
{
    // AppendPhrase saw the abbreviation dot and joined the next phrase with a space only.
    CHECK_EQ(std::string("Fiona Duff, Rookie."), N("Fiona Duff, Rk."));
}

TEST(SpeechNormalise_AmbiguousShortIsNotExpandedAndIsReported)
{
    const RankTable t = BuildRankTable({{"Cpl.", "Corporal"}, {"Cpl.", "Cadet"}, {"Sq.", "Squaddie"}});
    CHECK_EQ(size_t(1), t.ambiguous.size());
    CHECK_EQ(std::string("Cpl."), t.ambiguous[0]);
    CHECK_EQ(size_t(1), t.expand.size());
    Config c;
    c.ranks = t;
    CHECK_EQ(std::string("Cpl. Sq."), Normalise("Cpl. Sq.", Config{}));
    CHECK_EQ(std::string("Cpl. Squaddie."), Normalise("Cpl. Sq.", c));
}

TEST(SpeechNormalise_BareWordShortIsNeverExpanded)
{
    // A psi short rank with no abbreviation mark is an ordinary word elsewhere.
    const RankTable t = BuildRankTable({{"Voin", "Warlock"}, {"M-r", "Major"}, {"Same", "Same"}});
    CHECK_EQ(size_t(1), t.expand.size());
    CHECK_EQ(std::string("M-r"), t.expand[0].first);
    CHECK_EQ(size_t(1), t.skipped.size());
}

TEST(SpeechNormalise_AllCapsRunBecomesTitleCase)
{
    CHECK_EQ(std::string("+ Add Soldier"), N("+ ADD SOLDIER"));
    CHECK_EQ(std::string("Loot Recovery"), N("LOOT RECOVERY"));
    CHECK_EQ(std::string("Send the Advent Trooper home"), N("Send the ADVENT Trooper home"));
    CHECK_EQ(std::string("Mission: Loot Recovery, Go"), N("Mission: LOOT RECOVERY, Go"));
    // A run is broken by punctuation: every word starts with a capital.
    CHECK_EQ(std::string("Soldier Bonds, Tech Tree"), N("SOLDIER BONDS, TECH TREE"));
    CHECK_EQ(std::string("Advent's base"), N("ADVENT'S base"));
}

TEST(SpeechNormalise_TitleCaseExamples)
{
    CHECK_EQ(std::string("New Mexico"), N("NEW MEXICO"));
    Config c = EnglishConfig();
    c.keepAcronyms = SplitWords("UK");
    CHECK_EQ(std::string("UK English"), Normalise("UK ENGLISH", c));
}

TEST(SpeechNormalise_DottedAbbreviationKeepsItsSeparator)
{
    CHECK_EQ(std::string("Eastern U.S., button"), N("Eastern U.S. button"));
    CHECK_EQ(std::string("U.K., list"), N("U.K. list"));
    CHECK_EQ(std::string("Eastern U.S., button"), N("Eastern U.S., button")); // already separated
    CHECK_EQ(std::string("Eastern U.S. Button"), N("Eastern U.S. Button"));   // not lower-case
    CHECK_EQ(std::string("Rookie button"), N("Rk. button"));                  // a rank is not this
    CHECK_EQ(std::string("Take A. b"), N("Take A. b"));                       // one letter only
}

TEST(SpeechNormalise_KeepListNumbersAndLettersStay)
{
    CHECK_EQ(std::string("HP 5 of 7"), N("HP 5 of 7"));
    CHECK_EQ(std::string("Heal HP Now"), N("HEAL HP NOW")); // inside a run the keep-list word stays caps
    CHECK_EQ(std::string("Ufo defense"), N("Ufo defense"));
    CHECK_EQ(std::string("UFO Defense"), N("UFO DEFENSE"));
    CHECK_EQ(std::string("MK2 and A and 3D"), N("MK2 and A and 3D"));
    CHECK_EQ(std::string("Take A B"), N("Take A B"));
}

TEST(SpeechNormalise_XcomIsSpokenAsAWord)
{
    CHECK_EQ(std::string("X-Com Headquarters"), N("XCOM HEADQUARTERS"));
    CHECK_EQ(std::string("Welcome to X-Com"), N("Welcome to Xcom"));
    CHECK_EQ(std::string("X-Com's best"), N("XCOM's best"));
}

TEST(SpeechNormalise_CyrillicCaseFolds)
{
    Config c = EnglishConfig();
    c.keepAcronyms = SplitWords(Utf8(U"НЛО ОЗ"));
    c.xcomWord = "XCOM";
    const std::string soldier = Utf8(U"СОЛДАТ");
    const std::string soldierSentence = Utf8(U"Солдат");
    const std::string add = Utf8(U"ДОБАВИТЬ");
    const std::string addSentence = Utf8(U"Добавить");
    CHECK_EQ(addSentence + " " + soldierSentence.substr(0, 0) + Utf8(U"Солдата"),
        Normalise(add + " " + Utf8(U"СОЛДАТА"), c));
    // The keep-list is localized and case-folded the same way.
    const std::string hp = Utf8(U"ОЗ");
    CHECK_EQ(hp + " 5", Normalise(hp + " 5", c));
    CHECK_EQ(Utf8(U"Её") + " " + hp, Normalise(Utf8(U"ЕЁ") + " " + hp, c));
    (void)soldier;
}

TEST(SpeechNormalise_CyrillicRankTable)
{
    Config c;
    c.ranks = BuildRankTable({{Utf8(U"Нов."), Utf8(U"Новобранец")},
        {Utf8(U"Нов."), Utf8(U"Новобранец")}});
    CHECK_EQ(size_t(1), c.ranks.expand.size());
    CHECK_EQ(Utf8(U"Новобранец Иван"),
        Normalise(Utf8(U"Нов. Иван"), c));
}

TEST(SpeechNormalise_NoConfigAndBadUtf8AreUntouched)
{
    CHECK_EQ(std::string("ADD SOLDIER Rk. XCOM"), Normalise("ADD SOLDIER Rk. XCOM", Config{}));
    const std::string bad = "ADD \xFF SOLDIER";
    CHECK_EQ(bad, N(bad));
    CHECK_EQ(std::string(""), N(""));
}

TEST(SpeechNormalise_GlobalStateFeedsTheFilter)
{
    CHECK_EQ(false, RanksLoaded());
    CHECK_EQ(std::string("ADD SOLDIER"), Normalise(std::string("ADD SOLDIER")));
    SetRanks(BuildRankTable({{"Rk.", "Rookie"}}));
    SetWords(SplitWords("HP, XP"), "X-Com");
    CHECK_EQ(std::string("Rookie Add Soldier"), Normalise(std::string("Rk. ADD SOLDIER")));
}
