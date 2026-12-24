#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <cmath>
#include <limits>
#include "dsp/ExposureTracker.h"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

TEST_CASE("NIOSH: these exposures are each exactly 100 % dose", "[exposure]")
{
    struct Case { float levelDba; double hours; };

    for (const auto& c : { Case{ 85.0f, 8.0 }, Case{ 88.0f, 4.0 }, Case{ 91.0f, 2.0 }, Case{ 94.0f, 1.0 },
                           Case{ 97.0f, 0.5 }, Case{ 100.0f, 0.25 } })
    {
        INFO(c.levelDba << " dBA for " << c.hours << " h");

        // In one-second steps, the way a meter accumulates.
        ExposureTracker stepped;
        for (int i = 0; i < static_cast<int>(c.hours * 3600.0); ++i)
            stepped.update(c.levelDba, 1.0);
        CHECK_THAT(static_cast<double>(stepped.getDosePercent()), WithinAbs(100.0, 0.001));

        // And in a single interval.
        ExposureTracker single;
        single.update(c.levelDba, c.hours * 3600.0);
        CHECK_THAT(static_cast<double>(single.getDosePercent()), WithinAbs(100.0, 0.001));
    }
}

TEST_CASE("NIOSH: allowed time is 8 h at 85 dBA and halves for every 3 dB", "[exposure]")
{
    CHECK_THAT(ExposureTracker::allowedDuration(85.0f), WithinRel(8.0 * 3600.0, 1e-12));

    for (float level = 80.0f; level <= 127.0f; level += 0.5f)
    {
        INFO("level " << level);
        CHECK_THAT(ExposureTracker::allowedDuration(level + 3.0f),
                   WithinRel(ExposureTracker::allowedDuration(level) / 2.0, 1e-9));
    }
}

TEST_CASE("NIOSH: nothing below the 80 dBA threshold adds dose", "[exposure]")
{
    ExposureTracker below;
    below.update(79.9f, 8.0 * 3600.0);
    CHECK(below.getDosePercent() == 0.0f);

    // At the threshold: 8 h at 80 dBA is 100 % * 2^(-5/3) = 31.50 %.
    ExposureTracker at;
    at.update(80.0f, 8.0 * 3600.0);
    CHECK_THAT(static_cast<double>(at.getDosePercent()), WithinAbs(31.498, 0.001));
}

TEST_CASE("Dose adds across intervals at different levels", "[exposure]")
{
    // 4 h at 85 (50 %) + 1 h at 88 (25 %) + 30 min at 91 (25 %) + 2 h at 70 (0 %).
    ExposureTracker tracker;
    tracker.update(85.0f, 4.0 * 3600.0);
    tracker.update(88.0f, 1.0 * 3600.0);
    tracker.update(91.0f, 0.5 * 3600.0);
    tracker.update(70.0f, 2.0 * 3600.0);

    CHECK_THAT(static_cast<double>(tracker.getDosePercent()), WithinAbs(100.0, 0.001));
    CHECK_THAT(tracker.getElapsedTime(), WithinRel(7.5 * 3600.0, 1e-12));
}

TEST_CASE("Leq is the energy average, including sound below the threshold", "[exposure]")
{
    ExposureTracker constant;
    for (int i = 0; i < 1000; ++i)
        constant.update(90.0f, 1.0);
    CHECK_THAT(static_cast<double>(constant.getLeq()), WithinAbs(90.0, 0.001));

    // 1 h at 90 and 1 h at 70: 10 log10((1e9 + 1e7) / 2) = 87.03 dB.
    ExposureTracker mixed;
    mixed.update(90.0f, 3600.0);
    mixed.update(70.0f, 3600.0);
    CHECK_THAT(static_cast<double>(mixed.getLeq()), WithinAbs(87.033, 0.001));

    ExposureTracker empty;
    CHECK(empty.getLeq() == 0.0f);
}

TEST_CASE("Remaining time follows from the dose left and the level", "[exposure]")
{
    ExposureTracker tracker;
    CHECK_THAT(tracker.getRemainingTimeAtLevel(85.0f), WithinRel(8.0 * 3600.0, 1e-9));

    tracker.update(85.0f, 4.0 * 3600.0);   // half the dose used
    CHECK_THAT(tracker.getRemainingTimeAtLevel(85.0f), WithinRel(4.0 * 3600.0, 1e-9));
    CHECK_THAT(tracker.getRemainingTimeAtLevel(88.0f), WithinRel(2.0 * 3600.0, 1e-9));
    CHECK(tracker.getRemainingTimeAtLevel(79.0f) == ExposureTracker::kNoLimitSeconds);

    tracker.update(85.0f, 5.0 * 3600.0);   // over the limit
    CHECK(tracker.getRemainingTimeAtLevel(85.0f) == 0.0);
}

TEST_CASE("Bad input is ignored", "[exposure]")
{
    ExposureTracker tracker;
    tracker.update(100.0f, 0.0);
    tracker.update(100.0f, -5.0);
    tracker.update(100.0f, std::numeric_limits<double>::quiet_NaN());
    tracker.update(std::numeric_limits<float>::quiet_NaN(), 10.0);
    tracker.update(std::numeric_limits<float>::infinity(), 10.0);

    CHECK(tracker.getDosePercent() == 0.0f);
    CHECK(tracker.getElapsedTime() == 0.0);
    CHECK(tracker.getTotals().isValid());
}

TEST_CASE("Session reset clears everything", "[exposure]")
{
    ExposureTracker tracker;
    tracker.update(100.0f, 60.0);
    REQUIRE(tracker.getDosePercent() > 0.0f);

    tracker.resetSession();
    CHECK(tracker.getDosePercent() == 0.0f);
    CHECK(tracker.getElapsedTime() == 0.0);
    CHECK(tracker.getLeq() == 0.0f);
}

TEST_CASE("Totals can be saved, restored and merged", "[exposure]")
{
    ExposureTracker tracker;
    tracker.update(95.0f, 100.0);
    tracker.update(88.0f, 200.0);

    ExposureTracker restored;
    REQUIRE(restored.setTotals(tracker.getTotals()));
    CHECK(restored.getDosePercent() == tracker.getDosePercent());
    CHECK(restored.getLeq() == tracker.getLeq());
    CHECK(restored.getElapsedTime() == tracker.getElapsedTime());

    // Two halves merged equal the whole.
    ExposureTracker first, second, merged;
    first.update(95.0f, 100.0);
    second.update(88.0f, 200.0);
    merged.add(first.getTotals());
    merged.add(second.getTotals());
    CHECK_THAT(static_cast<double>(merged.getDosePercent()), WithinRel(static_cast<double>(tracker.getDosePercent()), 1e-6));
    CHECK_THAT(merged.getElapsedTime(), WithinRel(300.0, 1e-12));
}

TEST_CASE("Invalid totals are rejected", "[exposure]")
{
    ExposureTracker tracker;
    tracker.update(90.0f, 3600.0);
    const auto before = tracker.getTotals();

    ExposureTracker::Totals bad;
    bad.dose = std::numeric_limits<double>::quiet_NaN();
    CHECK_FALSE(tracker.setTotals(bad));

    bad = {};
    bad.seconds = -1.0;
    CHECK_FALSE(tracker.setTotals(bad));

    bad = {};
    bad.energy = std::numeric_limits<double>::infinity();
    CHECK_FALSE(tracker.setTotals(bad));
    tracker.add(bad);

    CHECK(tracker.getTotals().dose == before.dose);
    CHECK(tracker.getTotals().energy == before.energy);
    CHECK(tracker.getTotals().seconds == before.seconds);
}
