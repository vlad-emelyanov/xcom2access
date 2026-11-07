// NS-132: the JAWS coalesce/pace rules (src/speech_pacer.h).

#include "TestHarness.hpp"
#include "speech_pacer.h"

using namespace SpeechPacer;

TEST(Pacer_JoinKeepsPunctuationAndNeverBareComma)
{
    CHECK_EQ(std::string("A."), Join({"A."}));
    CHECK_EQ(std::string("No stop"), Join({"No stop"}));
    CHECK_EQ(std::string("Your Turn. 2 enemies in squad view. Ready: Ann, Bob."),
        Join({"Your Turn", "2 enemies in squad view.", "Ready: Ann, Bob,"}));
    CHECK_EQ(std::string("Boom! Who? Done."), Join({"Boom!", "Who?", "Done:"}));
    CHECK_EQ(std::string("Wait\xE2\x80\xA6 Go."), Join({"Wait\xE2\x80\xA6", "Go"}));
}

TEST(Pacer_PacedLineWaitsForCompany)
{
    Pacer p;
    p.Push("Your Turn", Kind::Paced, 1000);
    CHECK_EQ(false, p.Due(1100));
    p.Push("Explosive object exploded.", Kind::Paced, 1150);
    CHECK_EQ(false, p.Due(1199));
    CHECK_EQ(true, p.Due(1200));
    CHECK_EQ(std::string("Your Turn. Explosive object exploded."), p.Take(1200));
    CHECK_EQ(true, p.Empty());
}

TEST(Pacer_SecondBurstWaitsForSpeakingTime)
{
    Pacer p;
    p.Push("Explosive object exploded.", Kind::Paced, 0); // 26 chars, ~1857 ms at 14 cps
    CHECK_EQ(std::string("Explosive object exploded."), p.Take(200));
    p.Push("Central: We need to get our people back on their feet, Commander!", Kind::Paced, 620);
    CHECK_EQ(false, p.Due(900));
    CHECK_EQ(false, p.Due(2000));
    CHECK_EQ(true, p.Due(2057));
}

TEST(Pacer_NoPacedLineWaitsPastMaxHold)
{
    Pacer p;
    // A long line keeps the reader busy for many seconds.
    p.Push(std::string(200, 'x'), Kind::Paced, 0);
    (void)p.Take(200);
    p.Push("Next.", Kind::Paced, 300);
    CHECK_EQ(false, p.Due(2799));
    CHECK_EQ(true, p.Due(2800)); // 300 + 2500
}

TEST(Pacer_IsolatedFocusLeavesAtOnce)
{
    Pacer p;
    p.Push("Fire Weapon, 1 of 4", Kind::Immediate, 5000);
    CHECK_EQ(true, p.Due(5000));
    CHECK_EQ(std::string("Fire Weapon, 1 of 4"), p.Take(5000));
}

TEST(Pacer_FocusFlushesPendingAndJoinsBehindIt)
{
    Pacer p;
    p.Push("Sectoid, 6 damage.", Kind::Paced, 100);
    p.Push("Rifle, 2 of 3", Kind::Immediate, 130);
    CHECK_EQ(true, p.Due(130));
    CHECK_EQ(std::string("Sectoid, 6 damage. Rifle, 2 of 3."), p.Take(130));
}

TEST(Pacer_FocusAfterAGapIsImmediateEvenWhileBusyEstimate)
{
    Pacer p;
    p.Push(std::string(100, 'x'), Kind::Paced, 0);
    (void)p.Take(200);
    // The player pressed a key 400 ms later: no waiting for the estimate.
    p.Push("Next item", Kind::Immediate, 600);
    CHECK_EQ(true, p.Due(600));
}

TEST(Pacer_RapidFocusPairIsPacedWithShorterCeiling)
{
    Pacer p;
    p.Push("2 enemies in squad view.", Kind::Immediate, 0);
    CHECK_EQ(std::string("2 enemies in squad view."), p.Take(0));
    p.Push("Corporal Ann, Ranger. 2 actions.", Kind::Immediate, 90);
    CHECK_EQ(false, p.Due(500));
    CHECK_EQ(false, p.Due(1289));
    CHECK_EQ(true, p.Due(1290)); // busy estimate would end at 1714; ceiling 90 + 1200
}

TEST(Pacer_ResetDropsPendingAndBusy)
{
    Pacer p;
    p.Push("A.", Kind::Paced, 0);
    (void)p.Take(200);
    p.Push("B.", Kind::Paced, 250);
    p.Reset();
    CHECK_EQ(true, p.Empty());
    p.Push("C", Kind::Immediate, 260);
    CHECK_EQ(true, p.Due(260)); // not rapid: the send history is gone
}

TEST(Pacer_FocusRightAfterAPressIsNeverPaced)
{
    Pacer p;
    p.Push("Item one", Kind::Immediate, 0);
    CHECK_EQ(std::string("Item one"), p.Take(0));
    p.NotePress(60);
    p.Push("Item two", Kind::Immediate, 90); // rapid, but the player caused it
    CHECK_EQ(true, p.Due(90));
    CHECK_EQ(std::string("Item two"), p.Take(90));
    p.NotePress(100);
    p.Push("Item three", Kind::Immediate, 100 + 399);
    CHECK_EQ(true, p.Due(499));
}

TEST(Pacer_SystemFocusWithoutRecentPressKeepsPacing)
{
    Pacer p;
    p.NotePress(0);
    p.Push("2 enemies in squad view.", Kind::Immediate, 5000);
    CHECK_EQ(std::string("2 enemies in squad view."), p.Take(5000));
    p.Push("Corporal Ann, Ranger.", Kind::Immediate, 5090); // press was 5 s ago
    CHECK_EQ(false, p.Due(5500));
    CHECK_EQ(true, p.Due(6290));
}
