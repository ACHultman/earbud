#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "calibration/CalibrationProfile.h"

using Catch::Matchers::WithinAbs;

TEST_CASE("CalibrationProfile serialization round-trip", "[calibration]")
{
    CalibrationProfile original;
    original.name = "HD600";
    original.offsetDb = 94.0f;
    original.calibrationFrequencyHz = 1000.0f;
    original.calibrationLevelDbfs = -20.0f;
    original.measuredSplDb = 74.0f;
    original.notes = "Test profile";

    auto var = original.toVar();
    auto restored = CalibrationProfile::fromVar(var);

    REQUIRE(restored.name == "HD600");
    REQUIRE_THAT(static_cast<double>(restored.offsetDb), WithinAbs(94.0, 0.01));
    REQUIRE_THAT(static_cast<double>(restored.calibrationFrequencyHz), WithinAbs(1000.0, 0.01));
    REQUIRE_THAT(static_cast<double>(restored.calibrationLevelDbfs), WithinAbs(-20.0, 0.01));
    REQUIRE_THAT(static_cast<double>(restored.measuredSplDb), WithinAbs(74.0, 0.01));
    REQUIRE(restored.notes == "Test profile");
}

TEST_CASE("CalibrationProfile default values", "[calibration]")
{
    CalibrationProfile p;
    REQUIRE(p.offsetDb == 0.0f);
    REQUIRE(p.calibrationFrequencyHz == 1000.0f);
    REQUIRE(p.calibrationLevelDbfs == -20.0f);
    REQUIRE(p.name.isEmpty());
}
