#include "ExposureTracker.h"
#include <sstream>
#include <iomanip>

void ExposureTracker::update(float currentSplDba, float deltaTimeSeconds)
{
    if (deltaTimeSeconds <= 0.0f)
        return;

    lastSplDba = currentSplDba;
    totalTime += deltaTimeSeconds;

    // Leq energy accumulation (always, regardless of threshold)
    if (currentSplDba > -100.0f)
        energySum += std::pow(10.0, static_cast<double>(currentSplDba) / 10.0) * deltaTimeSeconds;

    // NIOSH dose only accumulates above threshold
    if (currentSplDba >= kThresholdDba)
    {
        double allowed = allowedDuration(currentSplDba);
        if (allowed > 0.0)
            cumulativeDose += static_cast<double>(deltaTimeSeconds) / allowed;
    }
}

float ExposureTracker::getDosePercent() const
{
    return static_cast<float>(cumulativeDose * 100.0);
}

float ExposureTracker::getLeq() const
{
    if (totalTime <= 0.0)
        return 0.0f;

    double avgEnergy = energySum / totalTime;
    if (avgEnergy <= 0.0)
        return 0.0f;

    return static_cast<float>(10.0 * std::log10(avgEnergy));
}

double ExposureTracker::getRemainingTimeAtCurrentLevel() const
{
    if (lastSplDba < kThresholdDba)
        return 1e9;  // Essentially infinite

    double allowed = allowedDuration(lastSplDba);
    double remainingDose = 1.0 - cumulativeDose;
    if (remainingDose <= 0.0)
        return 0.0;

    return remainingDose * allowed;
}

void ExposureTracker::resetSession()
{
    cumulativeDose = 0.0;
    energySum = 0.0;
    totalTime = 0.0;
    lastSplDba = 0.0f;
}

double ExposureTracker::allowedDuration(float levelDba)
{
    // NIOSH: T = 8 * 2^((85 - L) / 3) hours, converted to seconds
    double hours = static_cast<double>(kReferenceDurationHours)
                   * std::pow(2.0, (static_cast<double>(kReferenceLevelDba) - static_cast<double>(levelDba))
                                    / static_cast<double>(kExchangeRateDb));
    return hours * 3600.0;
}

std::string ExposureTracker::serialize() const
{
    std::ostringstream ss;
    ss << std::setprecision(15)
       << "{\"dose\":" << cumulativeDose
       << ",\"energy\":" << energySum
       << ",\"time\":" << totalTime
       << ",\"lastSpl\":" << lastSplDba << "}";
    return ss.str();
}

void ExposureTracker::deserialize(const std::string& json)
{
    // Simple manual parse for our known format
    auto extractDouble = [&](const std::string& key) -> double {
        auto pos = json.find("\"" + key + "\":");
        if (pos == std::string::npos) return 0.0;
        pos = json.find(':', pos) + 1;
        return std::stod(json.substr(pos));
    };

    cumulativeDose = extractDouble("dose");
    energySum = extractDouble("energy");
    totalTime = extractDouble("time");
    lastSplDba = static_cast<float>(extractDouble("lastSpl"));
}
