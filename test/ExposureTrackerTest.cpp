#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "dsp/ExposureTracker.h"
#include <cmath>

using Catch::Matchers::WithinAbs;

TEST_CASE("85 dBA for 8 hours = 100% dose", "[exposure]")
{
    ExposureTracker tracker;

    // Simulate 8 hours in 1-second steps
    const float spl = 85.0f;
    const float dt = 1.0f;
    const int steps = 8 * 3600;

    for (int i = 0; i < steps; ++i)
        tracker.update(spl, dt);

    REQUIRE_THAT(static_cast<double>(tracker.getDosePercent()), WithinAbs(100.0, 1.0));
}

TEST_CASE("88 dBA for 4 hours = 100% dose (3 dB exchange rate)", "[exposure]")
{
    ExposureTracker tracker;

    const float spl = 88.0f;
    const float dt = 1.0f;
    const int steps = 4 * 3600;

    for (int i = 0; i < steps; ++i)
        tracker.update(spl, dt);

    REQUIRE_THAT(static_cast<double>(tracker.getDosePercent()), WithinAbs(100.0, 1.0));
}

TEST_CASE("91 dBA for 2 hours = 100% dose", "[exposure]")
{
    ExposureTracker tracker;

    const float spl = 91.0f;
    const float dt = 1.0f;
    const int steps = 2 * 3600;

    for (int i = 0; i < steps; ++i)
        tracker.update(spl, dt);

    REQUIRE_THAT(static_cast<double>(tracker.getDosePercent()), WithinAbs(100.0, 1.0));
}

TEST_CASE("Below threshold accumulates no dose", "[exposure]")
{
    ExposureTracker tracker;

    // 70 dBA is below the 80 dBA threshold
    for (int i = 0; i < 3600; ++i)
        tracker.update(70.0f, 1.0f);

    REQUIRE(tracker.getDosePercent() < 0.01f);
}

TEST_CASE("Leq calculation is correct for constant level", "[exposure]")
{
    ExposureTracker tracker;

    const float spl = 90.0f;
    for (int i = 0; i < 1000; ++i)
        tracker.update(spl, 1.0f);

    REQUIRE_THAT(static_cast<double>(tracker.getLeq()), WithinAbs(90.0, 0.1));
}

TEST_CASE("Session reset clears all data", "[exposure]")
{
    ExposureTracker tracker;

    tracker.update(100.0f, 60.0f);
    REQUIRE(tracker.getDosePercent() > 0.0f);

    tracker.resetSession();
    REQUIRE(tracker.getDosePercent() == 0.0f);
    REQUIRE(tracker.getElapsedTime() == 0.0);
}

TEST_CASE("Serialization round-trip preserves data", "[exposure]")
{
    ExposureTracker tracker;

    tracker.update(95.0f, 100.0f);
    tracker.update(88.0f, 200.0f);

    auto json = tracker.serialize();

    ExposureTracker restored;
    restored.deserialize(json);

    REQUIRE_THAT(static_cast<double>(restored.getDosePercent()),
                 WithinAbs(static_cast<double>(tracker.getDosePercent()), 0.001));
    REQUIRE_THAT(restored.getElapsedTime(), WithinAbs(tracker.getElapsedTime(), 0.001));
}
