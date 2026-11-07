// NS-126: when an Avenger room's shared shortcut list is the room's own (src/room_ready.h).

#include "TestHarness.hpp"
#include "room_ready.h"

using namespace RoomReady;
using Strs = std::vector<std::string>;

TEST(RoomReady_ExpectedCategoryIsTheGamesFind)
{
    CHECK_EQ(1, ExpectedCategory({10, 20, 30}, 20));
    CHECK_EQ(0, ExpectedCategory({20, 20}, 20)); // first hit, like Array.Find
    CHECK_EQ(-1, ExpectedCategory({10, 20}, 99)); // Living Quarters, the Bar
    CHECK_EQ(-1, ExpectedCategory({}, 5));
}

TEST(RoomReady_StaleCategoryIsNotReady)
{
    // Labs' category still current while the Armory screen is up.
    CHECK_EQ(false, ListIsRoomsOwn(0, 2, Strs{"View Scientists"}, Strs{"x"}, false));
}

TEST(RoomReady_StaleRowsUnderRightCategoryAreNotReady)
{
    // CurrentCategory is already the Armory's; the respawn is still queued behind the camera.
    Strs armory{"View Photos", "Memorial", "Recruit", "View Soldiers"};
    CHECK_EQ(false, ListIsRoomsOwn(2, 2, Strs{"View Scientists", "New Research"}, armory, false));
    CHECK_EQ(false, ListIsRoomsOwn(2, 2, Strs{}, armory, false)); // cleared, not yet filled
}

TEST(RoomReady_MatchingRowsAreReady)
{
    Strs armory{"View Photos", "Memorial", "Recruit", "View Soldiers"};
    CHECK_EQ(true, ListIsRoomsOwn(2, 2, armory, armory, false));
}

TEST(RoomReady_SameCountDifferentRowsAreNotReady)
{
    CHECK_EQ(false, ListIsRoomsOwn(1, 1, Strs{"A", "B", "C"}, Strs{"A", "B", "D"}, false));
    CHECK_EQ(false, ListIsRoomsOwn(1, 1, Strs{"A", "C", "B"}, Strs{"A", "B", "C"}, false));
}

TEST(RoomReady_EmptyMessageLabelsAreSkippedLikeTheRows)
{
    CHECK_EQ(true, ListIsRoomsOwn(0, 0, Strs{"A", "B"}, Strs{"A", "", "B"}, false));
}

TEST(RoomReady_RoomOutsideTheBarNeedsAnEmptyList)
{
    CHECK_EQ(true, ListIsRoomsOwn(-1, -1, Strs{}, Strs{}, false));
    CHECK_EQ(false, ListIsRoomsOwn(-1, -1, Strs{"View Scientists"}, Strs{}, false));
    CHECK_EQ(false, ListIsRoomsOwn(0, -1, Strs{}, Strs{}, false)); // CurrentCategory not cleared
}

TEST(RoomReady_DisabledCategorySpawnsNoRows)
{
    CHECK_EQ(true, ListIsRoomsOwn(4, 4, Strs{}, Strs{"Shadow Project"}, true));
    CHECK_EQ(false, ListIsRoomsOwn(4, 4, Strs{"stale"}, Strs{"Shadow Project"}, true));
}

TEST(RoomReadyGate_HoldsUntilReadyThenAdmits)
{
    Gate g(2500);
    int s = 0;
    CHECK(g.Admit(&s, 7, false, 1000) == Gate::Verdict::Hold);
    CHECK(g.Admit(&s, 7, false, 1100) == Gate::Verdict::Hold);
    CHECK_EQ(200u, static_cast<unsigned>(g.WaitedMs(1200)));
    CHECK(g.Admit(&s, 7, true, 1200) == Gate::Verdict::AdmitAfterWait);
}

TEST(RoomReadyGate_ReadyOnFirstSightIsNoWait)
{
    Gate g;
    int s = 0;
    CHECK(g.Admit(&s, 7, true, 50) == Gate::Verdict::Admit);
}

TEST(RoomReadyGate_TimeoutAdmitsSoARoomIsNeverSilentForever)
{
    Gate g(2500);
    int s = 0;
    CHECK(g.Admit(&s, 7, false, 1000) == Gate::Verdict::Hold);
    CHECK(g.Admit(&s, 7, false, 3499) == Gate::Verdict::Hold);
    CHECK(g.Admit(&s, 7, false, 3500) == Gate::Verdict::AdmitTimedOut);
}

TEST(RoomReadyGate_AdmittedRoomStaysAdmittedWhenTheListRespawns)
{
    Gate g;
    int s = 0;
    CHECK(g.Admit(&s, 7, true, 0) == Gate::Verdict::Admit);
    CHECK(g.Admit(&s, 7, false, 10) == Gate::Verdict::Admit); // a later refill must not detach
}

TEST(RoomReadyGate_NullScreenResets)
{
    Gate g;
    int s = 0;
    CHECK(g.Admit(&s, 7, true, 0) == Gate::Verdict::Admit);
    CHECK(g.Admit(nullptr, 0, false, 5) == Gate::Verdict::Hold);
    CHECK(g.Admit(&s, 7, false, 6) == Gate::Verdict::Hold); // re-entry is checked afresh
}

TEST(RoomReadyGate_ReusedAddressForAnotherRoomIsNotAdmitted)
{
    Gate g;
    int s = 0;
    CHECK(g.Admit(&s, 7, true, 0) == Gate::Verdict::Admit);
    CHECK(g.Admit(&s, 8, false, 5) == Gate::Verdict::Hold);
}

TEST(RoomReadyGate_TimeoutRestartsForANewRoom)
{
    Gate g(2500);
    int a = 0, b = 0;
    CHECK(g.Admit(&a, 7, false, 0) == Gate::Verdict::Hold);
    CHECK(g.Admit(&b, 8, false, 2000) == Gate::Verdict::Hold); // new room, new clock
    CHECK(g.Admit(&b, 8, false, 4400) == Gate::Verdict::Hold);
    CHECK(g.Admit(&b, 8, false, 4500) == Gate::Verdict::AdmitTimedOut);
}
