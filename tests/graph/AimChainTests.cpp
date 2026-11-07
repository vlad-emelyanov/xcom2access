// The LT+RB aim chain (src/aim_chain.h): wait for the live aim, fire once, or give up. Pure.

#include "TestHarness.hpp"
#include "aim_chain.h"

using namespace AimChain;

TEST(AimChain_IdleUntilBegun)
{
    State s;
    CHECK(Tick(s, 1000, true) == Step::Idle);
    CHECK(Tick(s, 1000, false) == Step::Idle);
}

TEST(AimChain_WaitsThenFiresOnceWhenTheAimComesUp)
{
    State s;
    CHECK(Begin(s, 1000, 1500));
    CHECK(Tick(s, 1100, false) == Step::Wait);
    CHECK(Tick(s, 1400, false) == Step::Wait);
    CHECK(Tick(s, 1500, true) == Step::Fire);
    CHECK(Tick(s, 1600, true) == Step::Idle); // once
}

TEST(AimChain_GivesUpOnceAtTheDeadline)
{
    State s;
    CHECK(Begin(s, 1000, 1500));
    CHECK(Tick(s, 2499, false) == Step::Wait);
    CHECK(Tick(s, 2500, false) == Step::GiveUp);
    CHECK(Tick(s, 2600, false) == Step::Idle);
}

TEST(AimChain_LiveAimBeatsAnExpiredWindow)
{
    State s;
    Begin(s, 0, 100);
    CHECK(Tick(s, 5000, true) == Step::Fire);
}

TEST(AimChain_SecondBeginWhileRunningIsIgnored)
{
    State s;
    CHECK(Begin(s, 0, 1500));
    CHECK(!Begin(s, 1000, 1500));
    CHECK(Tick(s, 1500, false) == Step::GiveUp); // the deadline did not move
    CHECK(Begin(s, 2000, 1500));                 // free again once finished
}
