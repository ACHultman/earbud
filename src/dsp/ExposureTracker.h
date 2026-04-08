#pragma once

#include <string>
#include <cmath>

class ExposureTracker
{
public:
    // Call once per audio block with current SPL and block duration
    void update(float currentSplDba, float deltaTimeSeconds);

    float getDosePercent() const;
    float getLeq() const;
    double getElapsedTime() const { return totalTime; }
    double getRemainingTimeAtCurrentLevel() const;

    void resetSession();

    std::string serialize() const;
    void deserialize(const std::string& json);

    // NIOSH constants
    static constexpr float kReferenceLevelDba = 85.0f;
    static constexpr float kReferenceDurationHours = 8.0f;
    static constexpr float kExchangeRateDb = 3.0f;
    static constexpr float kThresholdDba = 80.0f;  // Below this, no dose accumulates

private:
    // Allowed duration at a given level (in seconds)
    static double allowedDuration(float levelDba);

    double cumulativeDose = 0.0;
    double energySum = 0.0;     // For Leq: sum of 10^(L/10) * dt
    double totalTime = 0.0;
    float lastSplDba = 0.0f;
};
