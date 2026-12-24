#pragma once

/**
    Noise dose and Leq accumulator.

    Dose follows the NIOSH recommended exposure limit (NIOSH 98-126):
    criterion level 85 dBA for 8 hours, 3 dB exchange rate, 80 dBA threshold.

        allowed time at level L:  T(L) = 8 h / 2^((L - 85) / 3)
        dose:                     D = 100 % * sum(dt / T(L))

    The caller supplies A-weighted levels in dB SPL and the time each level
    lasted. Time is whatever the caller says it is. The tracker has no clock.

    Plain data, no JUCE, no allocation, not thread safe.
*/
class ExposureTracker
{
public:
    struct Totals
    {
        double dose = 0.0;      // fraction of the daily limit, 1.0 = 100 %
        double energy = 0.0;    // sum of 10^(L/10) * dt, for Leq
        double seconds = 0.0;   // measured time

        /** True if every field is finite and non-negative. */
        bool isValid() const;
    };

    /** Adds one interval at a constant A-weighted level. */
    void update(float levelDba, double deltaTimeSeconds);

    /** Adds totals accumulated elsewhere, for example on another thread. */
    void add(const Totals& other);

    float getDosePercent() const { return static_cast<float>(totals.dose * 100.0); }
    float getLeq() const;
    double getElapsedTime() const { return totals.seconds; }

    /** Seconds until the dose reaches 100 % if the level stays at levelDba. */
    double getRemainingTimeAtLevel(float levelDba) const;

    void resetSession() { totals = {}; }

    const Totals& getTotals() const { return totals; }

    /** Replaces the totals. Invalid totals are rejected and false is returned. */
    bool setTotals(const Totals& newTotals);

    /** Allowed daily duration in seconds at a level. */
    static double allowedDuration(float levelDba);

    static constexpr float kReferenceLevelDba = 85.0f;
    static constexpr float kReferenceDurationHours = 8.0f;
    static constexpr float kExchangeRateDb = 3.0f;
    static constexpr float kThresholdDba = 80.0f;   // below this, no dose accumulates
    static constexpr double kNoLimitSeconds = 1.0e9;

private:
    Totals totals;
};
