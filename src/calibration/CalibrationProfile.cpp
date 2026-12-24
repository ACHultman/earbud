#include "CalibrationProfile.h"
#include <cmath>

juce::var CalibrationProfile::toVar() const
{
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("name", name);
    obj->setProperty("offsetDb", offsetDb);
    obj->setProperty("calibrationFrequencyHz", calibrationFrequencyHz);
    obj->setProperty("calibrationLevelDbfs", calibrationLevelDbfs);
    obj->setProperty("measuredSplDb", measuredSplDb);
    obj->setProperty("notes", notes);
    obj->setProperty("calibrated", calibrated);
    return juce::var(obj.release());
}

CalibrationProfile CalibrationProfile::fromVar(const juce::var& v)
{
    CalibrationProfile p;
    if (auto* obj = v.getDynamicObject())
    {
        p.name = obj->getProperty("name").toString();
        p.offsetDb = static_cast<float>(obj->getProperty("offsetDb"));
        p.calibrationFrequencyHz = static_cast<float>(obj->getProperty("calibrationFrequencyHz"));
        p.calibrationLevelDbfs = static_cast<float>(obj->getProperty("calibrationLevelDbfs"));
        p.measuredSplDb = static_cast<float>(obj->getProperty("measuredSplDb"));
        p.notes = obj->getProperty("notes").toString();

        // Profiles written before the flag existed used a non-zero offset to mean "calibrated".
        p.calibrated = obj->hasProperty("calibrated") ? static_cast<bool>(obj->getProperty("calibrated"))
                                                      : ! juce::exactlyEqual(p.offsetDb, 0.0f);

        if (! std::isfinite(p.offsetDb))
        {
            p.offsetDb = 0.0f;
            p.calibrated = false;
        }
    }
    return p;
}
