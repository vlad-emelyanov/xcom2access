// The narrator's flyover-coverage rule (src/flyover_match.h). Consumption (one flyover covers at
// most one state line) lives in narrator.cpp with the queue and needs the game build.

#include "TestHarness.hpp"
#include "flyover_match.h"

using Narrator::FlyoverCovers;

TEST(FlyoverMatch_ExactAndCaption)
{
    CHECK_EQ(true, FlyoverCovers("X was killed!", "X was killed"));
    CHECK_EQ(true, FlyoverCovers("KIA X was killed!", "X was killed"));
    CHECK_EQ(true, FlyoverCovers("\xD0\x9F\xD0\x9E\xD0\x93\xD0\x98\xD0\x91 X was killed!", "X was killed"));
}

TEST(FlyoverMatch_NotACaption)
{
    CHECK_EQ(false, FlyoverCovers("Osei: Overwatch", "Overwatch"));
    CHECK_EQ(false, FlyoverCovers("Kia X was killed!", "X was killed"));
    CHECK_EQ(false, FlyoverCovers("KIA Jr X was killed!", "X was killed"));
    CHECK_EQ(false, FlyoverCovers("KIA", ""));
}
