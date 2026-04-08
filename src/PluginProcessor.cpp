#include "PluginProcessor.h"
#include "PluginEditor.h"

EarbudProcessor::EarbudProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::mono(), false)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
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
    currentBlockSize = samplesPerBlock;

    aWeighting.prepareToPlay(sampleRate, samplesPerBlock);
    splEstimator.prepareToPlay(sampleRate, samplesPerBlock);
    autoMute.prepareToPlay(sampleRate, samplesPerBlock);

    scratchBuffer.setSize(2, samplesPerBlock);
}

void EarbudProcessor::releaseResources()
{
    aWeighting.reset();
}

bool EarbudProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainInput = layouts.getMainInputChannelSet();
    const auto& mainOutput = layouts.getMainOutputChannelSet();

    if (mainInput != juce::AudioChannelSet::stereo()
        || mainOutput != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void EarbudProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const float blockTimeSec = static_cast<float>(numSamples) / static_cast<float>(currentSampleRate);

    // Get sidechain buffer if available
    auto sidechainInput = getBusBuffer(buffer, true, 1);

    // Handle calibration mode
    if (calibrationManager.getState() != CalibrationState::Idle)
    {
        auto mainOutput = getBusBuffer(buffer, false, 0);
        calibrationManager.processCalibrationBlock(
            sidechainInput, mainOutput, numSamples, currentSampleRate);
        return;
    }

    // SPL measurement on scratch buffer (non-destructive)
    auto mainInput = getBusBuffer(buffer, true, 0);
    scratchBuffer.setSize(mainInput.getNumChannels(), numSamples, false, false, true);
    for (int ch = 0; ch < mainInput.getNumChannels(); ++ch)
        scratchBuffer.copyFrom(ch, 0, mainInput, ch, 0, numSamples);

    bool useAWeighting = apvts.getRawParameterValue("aWeightingEnabled")->load() > 0.5f;
    if (useAWeighting)
        aWeighting.processBlock(scratchBuffer);

    bool useFastIntegration = apvts.getRawParameterValue("integrationTime")->load() < 0.5f;
    splEstimator.setIntegrationTimeMs(useFastIntegration ? 125.0f : 1000.0f);
    splEstimator.setCalibrationOffset(activeProfile.offsetDb);
    splEstimator.processBlock(scratchBuffer);

    // Update exposure tracker
    float splDba = splEstimator.getCurrentSplDba();
    exposureTracker.update(splDba, blockTimeSec);

    // Auto-mute
    bool autoMuteOn = apvts.getRawParameterValue("autoMuteEnabled")->load() > 0.5f;
    float muteThreshold = apvts.getRawParameterValue("autoMuteThreshold")->load();
    autoMute.setEnabled(autoMuteOn);
    autoMute.setThresholdSpl(muteThreshold);

    auto mainOutput = getBusBuffer(buffer, false, 0);
    autoMute.processMute(mainOutput, splEstimator.getCurrentPeakSplDba());

    // Publish to GUI thread
    currentSplDba.store(splDba);
    currentPeakSplDba.store(splEstimator.getCurrentPeakSplDba());
    currentRmsDbfs.store(splEstimator.getCurrentRmsDbfs());
    currentDosePercent.store(exposureTracker.getDosePercent());
    currentLeq.store(exposureTracker.getLeq());
    isMuted.store(autoMute.isMuted());
}

void EarbudProcessor::setCalibrationProfile(const CalibrationProfile& profile)
{
    activeProfile = profile;
}

void EarbudProcessor::resetExposureSession()
{
    exposureTracker.resetSession();
}

void EarbudProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    // Save calibration profile
    auto profileState = activeProfile.toVar();
    state.setProperty("calibrationProfile", juce::JSON::toString(profileState), nullptr);

    // Save exposure data
    state.setProperty("exposureData", juce::String(exposureTracker.serialize()), nullptr);

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void EarbudProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr)
    {
        auto state = juce::ValueTree::fromXml(*xml);
        if (state.isValid())
        {
            // Restore calibration profile
            auto profileJson = state.getProperty("calibrationProfile").toString();
            if (profileJson.isNotEmpty())
            {
                auto profileVar = juce::JSON::parse(profileJson);
                activeProfile = CalibrationProfile::fromVar(profileVar);
            }

            // Restore exposure data
            auto exposureJson = state.getProperty("exposureData").toString();
            if (exposureJson.isNotEmpty())
                exposureTracker.deserialize(exposureJson.toStdString());

            // Remove custom properties before restoring APVTS
            state.removeProperty("calibrationProfile", nullptr);
            state.removeProperty("exposureData", nullptr);
            apvts.replaceState(state);
        }
    }
}

juce::AudioProcessorEditor* EarbudProcessor::createEditor()
{
    return new EarbudEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EarbudProcessor();
}
