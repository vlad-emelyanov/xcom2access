// NS-132 follow-up: when to retry a backend a failed send demoted (src/speech_backend_policy.h).

#include "TestHarness.hpp"
#include "speech_backend_policy.h"

using SpeechBackendPolicy::Upgrade;

TEST(BackendPolicy_NothingDemotedNeverProbes)
{
    Upgrade u;
    CHECK_EQ(false, u.ProbeDue("OneCore", 100000));
}

TEST(BackendPolicy_ProbeIsRateLimited)
{
    Upgrade u(5000);
    u.NoteDemoted("JAWS", 1000);
    CHECK_EQ(false, u.ProbeDue("OneCore", 1000));
    CHECK_EQ(false, u.ProbeDue("OneCore", 5999));
    CHECK_EQ(true, u.ProbeDue("OneCore", 6000));
    CHECK_EQ(false, u.ProbeDue("OneCore", 6001)); // the probe restarts the interval
    CHECK_EQ(true, u.ProbeDue("OneCore", 11000));
}

TEST(BackendPolicy_StopsOnceThePreferredIsBack)
{
    Upgrade u(5000);
    u.NoteDemoted("JAWS", 0);
    CHECK_EQ(false, u.ProbeDue("JAWS", 99999)); // already held
    u.NoteBound("OneCore");
    CHECK_EQ(std::string("JAWS"), u.Preferred());
    u.NoteBound("JAWS");
    CHECK_EQ(true, u.Preferred().empty());
    CHECK_EQ(false, u.ProbeDue("OneCore", 99999));
}
