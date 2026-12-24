#include "ExposureTracker.h"
#include <cmath>

bool ExposureTracker::Totals::isValid() const
{
    auto ok = [](double v) { return std::isfinite(v) && v >= 0.0; };
    return ok(dose) && ok(energy) && ok(seconds);
}

void ExposureTracker::update(float levelDba, double deltaTimeSeconds)
{
    if (! (deltaTimeSeconds > 0.0) || ! std::isfinite(levelDba))
        return;

    totals.seconds += deltaTimeSeconds;

    // Leq counts all sound, including sound below the dose threshold.
    totals.energy += std::pow(10.0, static_cast<double>(levelDba) / 10.0) * deltaTimeSeconds;

    if (levelDba >= kThresholdDba)
        totals.dose += deltaTimeSeconds / allowedDuration(levelDba);
}

void ExposureTracker::add(const Totals& other)
{
    if (! other.isValid())
        return;

    totals.dose += other.dose;
    totals.energy += other.energy;
    totals.seconds += other.seconds;
}

float ExposureTracker::getLeq() const
{
    if (totals.seconds <= 0.0 || totals.energy <= 0.0)
        return 0.0f;

    return static_cast<float>(10.0 * std::log10(totals.energy / totals.seconds));
}

double ExposureTracker::getRemainingTimeAtLevel(float levelDba) const
{
    if (! (levelDba >= kThresholdDba))
        return kNoLimitSeconds;

    const double remainingDose = 1.0 - totals.dose;
    return remainingDose > 0.0 ? remainingDose * allowedDuration(levelDba) : 0.0;
}

bool ExposureTracker::setTotals(const Totals& newTotals)
{
    if (! newTotals.isValid())
        return false;

    totals = newTotals;
    return true;
}

double ExposureTracker::allowedDuration(float levelDba)
{
    const double hours = static_cast<double>(kReferenceDurationHours)
                         * std::pow(2.0, (static_cast<double>(kReferenceLevelDba) - static_cast<double>(levelDba))
                                          / static_cast<double>(kExchangeRateDb));
    return hours * 3600.0;
}
