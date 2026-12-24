#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const juce::Identifier kStateVersionId { "stateVersion" };
    const juce::Identifier kProfileId { "calibrationProfile" };
    const juce::Identifier kLegacyExposureId { "exposureData" };
    const juce::Identifier kExposureId { "Exposure" };
    const juce::Identifier kDoseId { "dose" };
    const juce::Identifier kEnergyId { "energy" };
    const juce::Identifier kSecondsId { "seconds" };
    const juce::Identifier kSavedAtId { "savedAtMs" };

    constexpr int kMinScratchSamples = 512;
}

static_assert(std::atomic<float>::is_always_lock_free, "level handoff must be lock free");
static_assert(std::atomic<double>::is_always_lock_free, "level handoff must be lock free");

EarbudProcessor::EarbudProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    autoMuteEnabledParam = apvts.getRawParameterValue("autoMuteEnabled");
    autoMuteThresholdParam = apvts.getRawParameterValue("autoMuteThreshold");
    aWeightingEnabledParam = apvts.getRawParameterValue("aWeightingEnabled");
    integrationTimeParam = apvts.getRawParameterValue("integrationTime");
}

EarbudProcessor::~EarbudProcessor() {}

juce::AudioProcessorValueTreeState::ParameterLayout EarbudProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"autoMuteEnabled", 1}, "Auto-Mute Enabled", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"autoMuteThreshold", 1}, "Auto-Mute Threshold",
        juce::NormalisableRange<float>(85.0f, 130.0f, 0.5f), 110.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"warningThreshold", 1}, "Warning Threshold",
        juce::NormalisableRange<float>(70.0f, 110.0f, 0.5f), 85.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"aWeightingEnabled", 1}, "A-Weighting", true));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"integrationTime", 1}, "Integration Time",
        juce::StringArray{"Fast (125ms)", "Slow (1s)"}, 0));

    return {params.begin(), params.end()};
}

void EarbudProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    aWeighting.prepareToPlay(sampleRate, samplesPerBlock);
    weightedEstimator.prepareToPlay(sampleRate, samplesPerBlock);
    unweightedEstimator.prepareToPlay(sampleRate, samplesPerBlock);
    autoMute.prepareToPlay(sampleRate, samplesPerBlock);
    calibrationManager.prepareToPlay(sampleRate);

    // Blocks larger than this are processed in pieces, so processBlock never allocates.
    scratchBuffer.setSize(SplEstimator::kMaxChannels, juce::jmax(samplesPerBlock, kMinScratchSamples));
}

void EarbudProcessor::releaseResources()
{
    reset();
}

void EarbudProcessor::reset()
{
    aWeighting.reset();
    weightedEstimator.reset();
    unweightedEstimator.reset();
    autoMute.reset();
}

bool EarbudProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void EarbudProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int maxChunk = scratchBuffer.getNumSamples();

    if (numSamples == 0 || maxChunk == 0)
        return;

    // The calibration tone replaces the programme. Nothing is measured while it plays.
    if (calibrationManager.processBlock(buffer))
        return;

    // An offline render is not heard. It must not add dose and must not be muted.
    if (isNonRealtime())
        return;

    const bool useAWeighting = aWeightingEnabledParam->load() > 0.5f;
    const bool useFastIntegration = integrationTimeParam->load() < 0.5f;
    const float integrationMs = useFastIntegration ? 125.0f : 1000.0f;
    const float offsetDb = calibrationOffsetDb.load();
    const bool isCalibratedNow = calibrated.load();

    weightedEstimator.setIntegrationTimeMs(integrationMs);
    unweightedEstimator.setIntegrationTimeMs(integrationMs);
    weightedEstimator.setCalibrationOffset(offsetDb);
    unweightedEstimator.setCalibrationOffset(offsetDb);
    autoMute.setEnabled(isCalibratedNow && autoMuteEnabledParam->load() > 0.5f);
    autoMute.setThresholdSpl(autoMuteThresholdParam->load());

    for (int start = 0; start < numSamples; start += maxChunk)
    {
        juce::AudioBuffer<float> chunk(buffer.getArrayOfWritePointers(), buffer.getNumChannels(),
                                       start, juce::jmin(maxChunk, numSamples - start));
        processChunk(chunk, isCalibratedNow);
    }

    const auto& displayed = useAWeighting ? weightedEstimator : unweightedEstimator;
    currentSpl.store(displayed.getCurrentSpl());
    currentRmsDbfs.store(displayed.getCurrentRmsDbfs());
    currentPeakSpl.store(unweightedEstimator.getCurrentPeakSpl());
    lastWeightedSpl.store(weightedEstimator.getCurrentSpl());
    isMuted.store(autoMute.isMuted());

    // Fold this block's exposure into the shared totals. If another thread
    // holds the lock, the block stays in pendingExposure until the next call.
    const juce::SpinLock::ScopedTryLockType lock(exposureLock);

    if (lock.isLocked())
    {
        exposureTracker.add(pendingExposure.getTotals());
        pendingExposure.resetSession();
        publishExposure();
    }
}

void EarbudProcessor::processChunk(juce::AudioBuffer<float>& chunk, bool isCalibratedNow)
{
    const int numSamples = chunk.getNumSamples();
    const int numChannels = juce::jmin(chunk.getNumChannels(), scratchBuffer.getNumChannels());

    // Unweighted path: sample peak and the dBZ readout.
    unweightedEstimator.processBlock(chunk);

    // A-weighted path on a copy, so the audio itself is not filtered.
    for (int ch = 0; ch < numChannels; ++ch)
        scratchBuffer.copyFrom(ch, 0, chunk, ch, 0, numSamples);

    juce::AudioBuffer<float> weighted(scratchBuffer.getArrayOfWritePointers(), numChannels, numSamples);
    aWeighting.processBlock(weighted);
    weightedEstimator.processBlock(weighted);

    // Dose uses the equivalent level of the block, always A-weighted. It does
    // not depend on the Fast/Slow setting or on the readout weighting.
    if (isCalibratedNow)
        pendingExposure.update(weightedEstimator.getBlockLeqSpl(),
                               static_cast<double>(numSamples) / currentSampleRate);

    autoMute.processMute(chunk, unweightedEstimator.getCurrentPeakSpl());
}

void EarbudProcessor::publishExposure()
{
    currentDosePercent.store(exposureTracker.getDosePercent());
    currentLeq.store(exposureTracker.getLeq());
    sessionSeconds.store(exposureTracker.getElapsedTime());
    remainingSeconds.store(exposureTracker.getRemainingTimeAtLevel(lastWeightedSpl.load()));
}

//==============================================================================
CalibrationProfile EarbudProcessor::getActiveProfile() const
{
    const juce::ScopedLock lock(profileLock);
    return activeProfile;
}

void EarbudProcessor::setCalibrationProfile(const CalibrationProfile& profile)
{
    {
        const juce::ScopedLock lock(profileLock);
        activeProfile = profile;
    }

    calibrationOffsetDb.store(profile.offsetDb);
    calibrated.store(profile.calibrated);
}

void EarbudProcessor::resetExposureSession()
{
    const juce::SpinLock::ScopedLockType lock(exposureLock);
    exposureTracker.resetSession();
    publishExposure();
}

ExposureTracker::Totals EarbudProcessor::getExposureTotals() const
{
    const juce::SpinLock::ScopedLockType lock(exposureLock);
    return exposureTracker.getTotals();
}

bool EarbudProcessor::isSameLocalDay(juce::int64 a, juce::int64 b)
{
    const juce::Time ta(a), tb(b);
    return ta.getYear() == tb.getYear() && ta.getDayOfYear() == tb.getDayOfYear();
}

//==============================================================================
void EarbudProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    state.setProperty(kStateVersionId, kStateVersion, nullptr);
    state.setProperty(kProfileId, juce::JSON::toString(getActiveProfile().toVar()), nullptr);

    // The dose is stamped with the wall-clock time so that a session opened on
    // a later day does not bring an old dose back.
    const auto totals = getExposureTotals();
    juce::ValueTree exposure(kExposureId);
    exposure.setProperty(kDoseId, totals.dose, nullptr);
    exposure.setProperty(kEnergyId, totals.energy, nullptr);
    exposure.setProperty(kSecondsId, totals.seconds, nullptr);
    exposure.setProperty(kSavedAtId, juce::Time::currentTimeMillis(), nullptr);
    state.removeChild(state.getChildWithName(kExposureId), nullptr);
    state.appendChild(exposure, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void EarbudProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary(data, sizeInBytes);

    if (xml == nullptr)
        return;

    auto state = juce::ValueTree::fromXml(*xml);

    if (! state.isValid() || ! state.hasType(apvts.state.getType()))
        return;

    const int version = state.getProperty(kStateVersionId, 0);

    const auto profileJson = state.getProperty(kProfileId).toString();

    if (profileJson.isNotEmpty())
    {
        auto profile = CalibrationProfile::fromVar(juce::JSON::parse(profileJson));

        // Version 0 computed the offset from the peak level of the calibration
        // tone, but the meter reads RMS, so it read 3.01 dB low. Correct it.
        if (version == 0 && profile.calibrated)
            profile.offsetDb += CalibrationManager::kSineCrestFactorDb;

        setCalibrationProfile(profile);
    }

    // Version 0 exposure data was accumulated with the under-reading meter and
    // carries no date, so it is dropped. Later versions are restored only if
    // they were saved today. Otherwise the current totals are left alone.
    const auto exposure = state.getChildWithName(kExposureId);

    if (version >= 1 && exposure.isValid())
    {
        ExposureTracker::Totals totals;
        totals.dose = exposure.getProperty(kDoseId, 0.0);
        totals.energy = exposure.getProperty(kEnergyId, 0.0);
        totals.seconds = exposure.getProperty(kSecondsId, 0.0);
        const juce::int64 savedAt = exposure.getProperty(kSavedAtId, 0);

        if (isSameLocalDay(savedAt, juce::Time::currentTimeMillis()))
        {
            const juce::SpinLock::ScopedLockType lock(exposureLock);

            if (exposureTracker.setTotals(totals))
                publishExposure();
        }
    }

    // Only the parameters go back into the APVTS.
    state.removeProperty(kStateVersionId, nullptr);
    state.removeProperty(kProfileId, nullptr);
    state.removeProperty(kLegacyExposureId, nullptr);
    state.removeChild(exposure, nullptr);
    apvts.replaceState(state);
}

juce::AudioProcessorEditor* EarbudProcessor::createEditor()
{
    return new EarbudEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EarbudProcessor();
}
