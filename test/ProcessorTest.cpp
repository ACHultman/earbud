#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <atomic>
#include <thread>
#include "PluginProcessor.h"
#include "TestHelpers.h"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using namespace testhelpers;

namespace
{
    /** Drives the processor the way a host does. */
    struct Host
    {
        explicit Host(double sampleRateToUse = 48000.0, int blockSizeToUse = 512)
            : sampleRate(sampleRateToUse), blockSize(blockSizeToUse)
        {
            processor.setRateAndBufferSizeDetails(sampleRate, blockSize);
            processor.prepareToPlay(sampleRate, blockSize);
        }

        void setParameter(const juce::String& id, float realValue)
        {
            auto* parameter = processor.apvts.getParameter(id);
            REQUIRE(parameter != nullptr);
            parameter->setValueNotifyingHost(parameter->convertTo0to1(realValue));
        }

        float getParameter(const juce::String& id) { return processor.apvts.getRawParameterValue(id)->load(); }

        /** Calibrates so that 0 dBFS RMS on the meter is offsetDb dB SPL. */
        void calibrate(float offsetDb)
        {
            CalibrationProfile profile;
            profile.name = "test";
            profile.offsetDb = offsetDb;
            profile.calibrated = true;
            processor.setCalibrationProfile(profile);
        }

        /** Processes a stereo sine. Returns the last block as it left the plugin. */
        juce::AudioBuffer<float> runSine(double frequencyHz, double amplitude, double seconds,
                                         int customBlockSize = 0, int silentChannel = -1)
        {
            const int n = customBlockSize > 0 ? customBlockSize : blockSize;
            juce::AudioBuffer<float> buffer;
            const auto total = static_cast<juce::int64>(std::llround(seconds * sampleRate));

            for (juce::int64 done = 0; done < total; done += n)
            {
                buffer = makeSine(frequencyHz, amplitude, sampleRate,
                                  static_cast<int>(std::min<juce::int64>(n, total - done)), 2, position);
                if (silentChannel >= 0)
                    buffer.clear(silentChannel, 0, buffer.getNumSamples());
                processor.processBlock(buffer, midi);
                position += buffer.getNumSamples();
            }

            return buffer;
        }

        juce::MemoryBlock saveState()
        {
            juce::MemoryBlock block;
            processor.getStateInformation(block);
            return block;
        }

        void loadState(const juce::MemoryBlock& block)
        {
            processor.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        }

        EarbudProcessor processor;
        juce::MidiBuffer midi;
        double sampleRate;
        int blockSize;
        juce::int64 position = 0;
    };

    juce::MemoryBlock toBinary(const juce::XmlElement& xml)
    {
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(xml, block);
        return block;
    }

    std::unique_ptr<juce::XmlElement> toXml(const juce::MemoryBlock& block)
    {
        return juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
    }

    // Amplitude of a sine whose RMS level is `db` dBFS on the meter's scale.
    double sineAmplitudeForRmsDb(double db) { return std::sqrt(2.0) * std::pow(10.0, db / 20.0); }
}

TEST_CASE("Calibration end to end: the tone reads the SPL the user entered", "[processor][calibration]")
{
    for (double sampleRate : { 44100.0, 48000.0, 96000.0 })
    {
        INFO("sample rate " << sampleRate);
        Host host(sampleRate, 512);
        CHECK_FALSE(host.processor.isCalibrated());

        // Play the calibration tone and record what the plugin sends to the headphones.
        host.processor.getCalibrationManager().startCalibration();
        std::vector<juce::AudioBuffer<float>> played;

        for (int i = 0; i < 2000 && host.processor.getCalibrationManager().getState() != CalibrationState::Complete; ++i)
        {
            juce::AudioBuffer<float> block(2, 512);
            block.clear();
            host.processor.processBlock(block, host.midi);
            played.push_back(block);
        }

        REQUIRE(host.processor.getCalibrationManager().getState() == CalibrationState::Complete);
        played.pop_back();      // the last block is only partly tone

        // The user's meter read 94 dB SPL while that played.
        host.processor.setCalibrationProfile(CalibrationManager::makeProfile(94.0f));
        host.processor.getCalibrationManager().cancelCalibration();
        CHECK(host.processor.isCalibrated());

        // The same signal through the measurement path must now read 94 dBA.
        for (auto& block : played)
            host.processor.processBlock(block, host.midi);

        CHECK_THAT(static_cast<double>(host.processor.currentSpl.load()), WithinAbs(94.0, 0.02));
        CHECK_THAT(static_cast<double>(host.processor.currentPeakSpl.load()), WithinAbs(97.01, 0.05));
        CHECK_THAT(static_cast<double>(host.processor.currentLeq.load()), WithinAbs(94.0, 0.05));
    }
}

TEST_CASE("Nothing is measured while the calibration tone plays", "[processor][calibration]")
{
    Host host;
    host.calibrate(120.0f);
    host.processor.getCalibrationManager().startCalibration();
    host.runSine(1000.0, 0.5, 1.0);

    CHECK(host.processor.getCalibrationManager().getState() == CalibrationState::PlayingTone);
    CHECK(host.processor.currentDosePercent.load() == 0.0f);
    CHECK(host.processor.sessionSeconds.load() == 0.0);
}

TEST_CASE("The readout is per ear: a tone panned hard left reads the same as centred", "[processor]")
{
    Host centred, left;
    centred.calibrate(100.0f);
    left.calibrate(100.0f);

    centred.runSine(1000.0, sineAmplitudeForRmsDb(-20.0), 2.0);
    left.runSine(1000.0, sineAmplitudeForRmsDb(-20.0), 2.0, 0, 1);

    CHECK_THAT(static_cast<double>(centred.processor.currentSpl.load()), WithinAbs(80.0, 0.02));
    CHECK_THAT(static_cast<double>(left.processor.currentSpl.load()), WithinAbs(80.0, 0.02));
    CHECK_THAT(static_cast<double>(left.processor.currentDosePercent.load()),
               WithinRel(static_cast<double>(centred.processor.currentDosePercent.load()), 1e-4));
}

TEST_CASE("Dose end to end: 109 dBA for 112.5 s is 100 %", "[processor][exposure]")
{
    // 8 h / 2^((109 - 85) / 3) = 112.5 s.
    Host host;
    host.calibrate(120.0f);
    host.runSine(1000.0, sineAmplitudeForRmsDb(-11.0), 112.5);

    CHECK_THAT(static_cast<double>(host.processor.currentDosePercent.load()), WithinAbs(100.0, 0.1));
    CHECK_THAT(static_cast<double>(host.processor.currentLeq.load()), WithinAbs(109.0, 0.01));
    CHECK_THAT(host.processor.sessionSeconds.load(), WithinAbs(112.5, 0.02));
    CHECK(host.processor.remainingSeconds.load() < 0.2);

    // Three more decibels for the same time doubles it.
    Host louder;
    louder.calibrate(123.0f);
    louder.runSine(1000.0, sineAmplitudeForRmsDb(-11.0), 112.5);
    CHECK_THAT(static_cast<double>(louder.processor.currentDosePercent.load()), WithinAbs(200.0, 0.2));
}

TEST_CASE("Dose is A-weighted: 100 Hz counts 19.1 dB less than 1 kHz", "[processor][exposure]")
{
    Host reference, low;
    reference.calibrate(130.0f);
    low.calibrate(130.0f);

    reference.runSine(1000.0, sineAmplitudeForRmsDb(-20.0), 10.0);   // 110 dBA
    low.runSine(100.0, sineAmplitudeForRmsDb(-20.0), 10.0);          // 110 dBZ = 90.86 dBA

    const double ratio = static_cast<double>(low.processor.currentDosePercent.load())
                         / static_cast<double>(reference.processor.currentDosePercent.load());
    // The filter starts from rest, so the first few hundred milliseconds differ slightly.
    CHECK_THAT(ratio, WithinRel(std::pow(2.0, -19.14 / 3.0), 0.02));
}

TEST_CASE("Dose does not depend on block size, Fast/Slow or the readout weighting", "[processor][exposure]")
{
    auto doseFor = [](int blockSize, int preparedBlockSize, float integrationChoice, float aWeighting)
    {
        Host host(48000.0, preparedBlockSize);
        host.calibrate(125.0f);
        host.setParameter("integrationTime", integrationChoice);
        host.setParameter("aWeightingEnabled", aWeighting);

        // Half a second of tone, half a second of near silence, six times over.
        for (int i = 0; i < 6; ++i)
        {
            host.runSine(1000.0, sineAmplitudeForRmsDb(-15.0), 0.5, blockSize);
            host.runSine(1000.0, 1e-4, 0.5, blockSize);
        }

        return static_cast<double>(host.processor.currentDosePercent.load());
    };

    // 3 s at 110 dBA: 100 % * 3 / (28800 / 2^(25/3)) = 3.3598 %.
    const double expected = 100.0 * 3.0 / (28800.0 / std::pow(2.0, 25.0 / 3.0));
    const double reference = doseFor(512, 512, 0.0f, 1.0f);
    CHECK_THAT(reference, WithinRel(expected, 0.005));

    CHECK_THAT(doseFor(32, 32, 0.0f, 1.0f), WithinRel(reference, 0.002));
    CHECK_THAT(doseFor(4096, 4096, 0.0f, 1.0f), WithinRel(reference, 0.002));
    CHECK_THAT(doseFor(6000, 512, 0.0f, 1.0f), WithinRel(reference, 0.002));   // host exceeds the prepared size
    CHECK_THAT(doseFor(512, 512, 1.0f, 1.0f), WithinRel(reference, 1e-6));     // Slow
    CHECK_THAT(doseFor(512, 512, 0.0f, 0.0f), WithinRel(reference, 1e-6));     // readout in dBZ
}

TEST_CASE("The readout follows the weighting and time-weighting parameters", "[processor]")
{
    Host host;
    host.calibrate(120.0f);

    host.runSine(100.0, sineAmplitudeForRmsDb(-20.0), 3.0);
    CHECK_THAT(static_cast<double>(host.processor.currentSpl.load()), WithinAbs(100.0 - 19.14, 0.1));

    host.setParameter("aWeightingEnabled", 0.0f);
    host.runSine(100.0, sineAmplitudeForRmsDb(-20.0), 0.1);
    CHECK_THAT(static_cast<double>(host.processor.currentSpl.load()), WithinAbs(100.0, 0.05));
    CHECK_THAT(static_cast<double>(host.processor.currentRmsDbfs.load()), WithinAbs(-20.0, 0.05));

    // Slow: one second after the signal stops, the reading has fallen 4.34 dB. Fast would be 34.7 dB down.
    host.setParameter("integrationTime", 1.0f);
    host.runSine(100.0, sineAmplitudeForRmsDb(-20.0), 10.0);
    host.runSine(100.0, 0.0, 1.0, 480);
    CHECK_THAT(static_cast<double>(host.processor.currentSpl.load()), WithinAbs(100.0 - 4.343, 0.1));
}

TEST_CASE("An uncalibrated plugin accumulates nothing and never mutes", "[processor]")
{
    Host host;
    host.setParameter("autoMuteEnabled", 1.0f);
    host.setParameter("autoMuteThreshold", 85.0f);
    const auto out = host.runSine(1000.0, 1.0, 2.0);

    CHECK(host.processor.currentDosePercent.load() == 0.0f);
    CHECK(host.processor.sessionSeconds.load() == 0.0);
    CHECK_FALSE(host.processor.isMuted.load());
    CHECK(out.getMagnitude(0, out.getNumSamples()) > 0.9f);
    CHECK_THAT(static_cast<double>(host.processor.currentRmsDbfs.load()), WithinAbs(-3.01, 0.02));
}

TEST_CASE("An offline render adds no dose and is never muted", "[processor]")
{
    Host host;
    host.calibrate(130.0f);
    host.setParameter("autoMuteEnabled", 1.0f);
    host.setParameter("autoMuteThreshold", 100.0f);
    host.processor.setNonRealtime(true);

    const auto expected = makeSine(1000.0, 0.9, 48000.0, 512, 2, 0);
    auto block = expected;
    host.processor.processBlock(block, host.midi);
    host.runSine(1000.0, 0.9, 5.0);

    CHECK(std::equal(block.getReadPointer(0), block.getReadPointer(0) + 512, expected.getReadPointer(0)));
    CHECK(host.processor.currentDosePercent.load() == 0.0f);
    CHECK_FALSE(host.processor.isMuted.load());

    host.processor.setNonRealtime(false);
    host.runSine(1000.0, 0.9, 1.0);
    CHECK(host.processor.currentDosePercent.load() > 0.0f);
    CHECK(host.processor.isMuted.load());
}

TEST_CASE("The audio passes through bit-exact when nothing is muted", "[processor]")
{
    Host host;
    host.calibrate(100.0f);
    host.setParameter("autoMuteEnabled", 1.0f);
    host.setParameter("autoMuteThreshold", 110.0f);

    const auto expected = makeSine(440.0, 0.8, 48000.0, 512, 2, 0);
    auto block = expected;
    host.processor.processBlock(block, host.midi);

    for (int ch = 0; ch < 2; ++ch)
        CHECK(std::equal(block.getReadPointer(ch), block.getReadPointer(ch) + 512, expected.getReadPointer(ch)));
}

TEST_CASE("Auto-mute acts on the unweighted peak", "[processor][automute]")
{
    // 50 Hz at 110 dB peak. A-weighted this is about 77 dB, so a detector fed
    // from the A-weighted path would let it through.
    Host host;
    host.calibrate(120.0f);
    host.setParameter("autoMuteEnabled", 1.0f);
    host.setParameter("autoMuteThreshold", 105.0f);

    const auto out = host.runSine(50.0, std::pow(10.0, -10.0 / 20.0), 0.5);
    CHECK(host.processor.isMuted.load());
    CHECK(out.getMagnitude(0, out.getNumSamples()) == 0.0f);
    CHECK_THAT(static_cast<double>(host.processor.currentPeakSpl.load()), WithinAbs(110.0, 0.05));

    // Quiet again: the mute holds for 2 s after the held peak has decayed below the threshold.
    host.runSine(50.0, 1e-3, 1.0);
    CHECK(host.processor.isMuted.load());
    const auto later = host.runSine(50.0, 1e-3, 3.0);
    CHECK_FALSE(host.processor.isMuted.load());
    CHECK(later.getMagnitude(0, later.getNumSamples()) > 0.0f);

    // Switched off, the same signal passes.
    host.setParameter("autoMuteEnabled", 0.0f);
    const auto passed = host.runSine(50.0, std::pow(10.0, -10.0 / 20.0), 0.5);
    CHECK_FALSE(host.processor.isMuted.load());
    CHECK(passed.getMagnitude(0, passed.getNumSamples()) > 0.3f);
}

TEST_CASE("A sample-rate change gives the same readings", "[processor]")
{
    Host host(48000.0, 512);
    host.calibrate(100.0f);
    host.runSine(4000.0, sineAmplitudeForRmsDb(-20.0), 2.0);
    const float at48k = host.processor.currentSpl.load();

    host.processor.releaseResources();
    host.sampleRate = 96000.0;
    host.blockSize = 256;
    host.position = 0;
    host.processor.setRateAndBufferSizeDetails(96000.0, 256);
    host.processor.prepareToPlay(96000.0, 256);
    host.runSine(4000.0, sineAmplitudeForRmsDb(-20.0), 2.0);
    const float at96k = host.processor.currentSpl.load();

    // A(4 kHz) = +0.96 dB. The bilinear transform adds up to 0.3 dB at 48 kHz.
    CHECK_THAT(static_cast<double>(at96k), WithinAbs(80.96, 0.1));
    CHECK_THAT(static_cast<double>(at48k), WithinAbs(80.96, 0.35));
}

TEST_CASE("reset clears the meter but keeps the dose", "[processor]")
{
    Host host;
    host.calibrate(120.0f);
    host.runSine(1000.0, 0.5, 2.0);
    const float dose = host.processor.currentDosePercent.load();
    REQUIRE(dose > 0.0f);

    host.processor.reset();
    juce::AudioBuffer<float> silence(2, 512);
    silence.clear();
    host.processor.processBlock(silence, host.midi);

    CHECK(host.processor.currentRmsDbfs.load() == SplEstimator::kSilenceDbfs);
    CHECK(host.processor.currentDosePercent.load() == dose);

    host.processor.resetExposureSession();
    CHECK(host.processor.currentDosePercent.load() == 0.0f);
    CHECK(host.processor.sessionSeconds.load() == 0.0);
}

TEST_CASE("Only stereo in, stereo out is supported, and there is no sidechain", "[processor]")
{
    EarbudProcessor processor;
    CHECK(processor.getBusCount(true) == 1);
    CHECK(processor.getBusCount(false) == 1);

    juce::AudioProcessor::BusesLayout stereo, mono, mixed;
    stereo.inputBuses.add(juce::AudioChannelSet::stereo());
    stereo.outputBuses.add(juce::AudioChannelSet::stereo());
    mono.inputBuses.add(juce::AudioChannelSet::mono());
    mono.outputBuses.add(juce::AudioChannelSet::mono());
    mixed.inputBuses.add(juce::AudioChannelSet::mono());
    mixed.outputBuses.add(juce::AudioChannelSet::stereo());

    CHECK(processor.isBusesLayoutSupported(stereo));
    CHECK_FALSE(processor.isBusesLayoutSupported(mono));
    CHECK_FALSE(processor.isBusesLayoutSupported(mixed));
}

//==============================================================================
TEST_CASE("State round trip: parameters, calibration and today's dose", "[processor][state]")
{
    Host original;
    original.setParameter("autoMuteEnabled", 1.0f);
    original.setParameter("autoMuteThreshold", 95.5f);
    original.setParameter("warningThreshold", 90.0f);
    original.setParameter("aWeightingEnabled", 0.0f);
    original.setParameter("integrationTime", 1.0f);

    auto profile = CalibrationManager::makeProfile(94.0f);
    profile.name = "HD600 \"studio\" <A&B>";
    profile.notes = "interface at 12 o'clock";
    original.processor.setCalibrationProfile(profile);
    original.runSine(1000.0, 0.5, 3.0);

    const auto totals = original.processor.getExposureTotals();
    REQUIRE(totals.dose > 0.0);

    Host restored;
    restored.loadState(original.saveState());

    CHECK(restored.getParameter("autoMuteEnabled") == 1.0f);
    CHECK(restored.getParameter("autoMuteThreshold") == 95.5f);
    CHECK(restored.getParameter("warningThreshold") == 90.0f);
    CHECK(restored.getParameter("aWeightingEnabled") == 0.0f);
    CHECK(restored.getParameter("integrationTime") == 1.0f);

    const auto restoredProfile = restored.processor.getActiveProfile();
    CHECK(restored.processor.isCalibrated());
    CHECK(restoredProfile.name == profile.name);
    CHECK(restoredProfile.notes == profile.notes);
    CHECK_THAT(static_cast<double>(restoredProfile.offsetDb), WithinAbs(117.0103, 0.001));
    CHECK_THAT(static_cast<double>(restoredProfile.measuredSplDb), WithinAbs(94.0, 0.001));

    const auto restoredTotals = restored.processor.getExposureTotals();
    CHECK_THAT(restoredTotals.dose, WithinRel(totals.dose, 1e-12));
    CHECK_THAT(restoredTotals.energy, WithinRel(totals.energy, 1e-12));
    CHECK_THAT(restoredTotals.seconds, WithinRel(totals.seconds, 1e-12));
    CHECK(restored.processor.currentDosePercent.load() == original.processor.currentDosePercent.load());

    // Saving again gives the same state back: nothing leaks into the parameter tree.
    Host third;
    third.loadState(restored.saveState());
    CHECK_THAT(third.processor.getExposureTotals().dose, WithinRel(totals.dose, 1e-12));
    const auto xml = toXml(third.saveState());
    REQUIRE(xml != nullptr);
    CHECK(xml->getIntAttribute("stateVersion") == EarbudProcessor::kStateVersion);
    int exposureChildren = 0;
    for (auto* child : xml->getChildIterator())
        exposureChildren += child->hasTagName("Exposure") ? 1 : 0;
    CHECK(exposureChildren == 1);
}

TEST_CASE("A dose saved on another day is not restored", "[processor][state]")
{
    Host original;
    original.calibrate(120.0f);
    original.runSine(1000.0, 0.5, 3.0);
    REQUIRE(original.processor.getExposureTotals().dose > 0.0);

    auto xml = toXml(original.saveState());
    REQUIRE(xml != nullptr);
    auto* exposure = xml->getChildByName("Exposure");
    REQUIRE(exposure != nullptr);

    const auto now = juce::Time::currentTimeMillis();
    const juce::int64 twoDays = 2 * 24 * 3600 * 1000;

    SECTION("saved two days ago: dropped, calibration kept")
    {
        exposure->setAttribute("savedAtMs", juce::String(now - twoDays));
        Host restored;
        restored.loadState(toBinary(*xml));
        CHECK(restored.processor.getExposureTotals().dose == 0.0);
        CHECK(restored.processor.isCalibrated());
    }

    SECTION("an instance that already has a dose today keeps it")
    {
        exposure->setAttribute("savedAtMs", juce::String(now - twoDays));
        Host restored;
        restored.calibrate(120.0f);
        restored.runSine(1000.0, 0.5, 1.0);
        const double today = restored.processor.getExposureTotals().dose;
        REQUIRE(today > 0.0);
        restored.loadState(toBinary(*xml));
        CHECK(restored.processor.getExposureTotals().dose == today);
    }

    SECTION("no timestamp: dropped")
    {
        exposure->removeAttribute("savedAtMs");
        Host restored;
        restored.loadState(toBinary(*xml));
        CHECK(restored.processor.getExposureTotals().dose == 0.0);
    }

    SECTION("corrupt totals: dropped")
    {
        exposure->setAttribute("dose", "nan");
        exposure->setAttribute("energy", "-1");
        Host restored;
        restored.loadState(toBinary(*xml));
        CHECK(restored.processor.getExposureTotals().dose == 0.0);
        CHECK(restored.processor.getExposureTotals().isValid());
    }
}

TEST_CASE("isSameLocalDay compares local calendar days", "[processor][state]")
{
    const juce::Time noon(2026, 5, 14, 12, 0, 0, 0, true);
    const auto ms = noon.toMilliseconds();
    const juce::int64 hour = 3600 * 1000;

    CHECK(EarbudProcessor::isSameLocalDay(ms, ms));
    CHECK(EarbudProcessor::isSameLocalDay(ms - 11 * hour, ms + 11 * hour));
    CHECK_FALSE(EarbudProcessor::isSameLocalDay(ms, ms + 13 * hour));
    CHECK_FALSE(EarbudProcessor::isSameLocalDay(ms, ms - 13 * hour));
    CHECK_FALSE(EarbudProcessor::isSameLocalDay(ms, ms + 365 * 24 * hour));
    CHECK_FALSE(EarbudProcessor::isSameLocalDay(0, ms));
}

TEST_CASE("Version 0 state: the calibration offset is corrected and the old dose is dropped", "[processor][state]")
{
    // What v0.1.0 wrote. The profile was made by measuring 94 dB SPL, and v0
    // stored offset = 94 - (-20) = 114, which read the tone as 90.99 dB.
    juce::XmlElement xml("Parameters");
    xml.setAttribute("calibrationProfile",
                     "{\"name\": \"HD600\", \"offsetDb\": 114.0, \"calibrationFrequencyHz\": 1000.0, "
                     "\"calibrationLevelDbfs\": -20.0, \"measuredSplDb\": 94.0, \"notes\": \"\"}");
    xml.setAttribute("exposureData", "{\"dose\":0.5,\"energy\":123456789,\"time\":3600,\"lastSpl\":88}");
    auto* param = xml.createNewChildElement("PARAM");
    param->setAttribute("id", "autoMuteThreshold");
    param->setAttribute("value", 95.0);

    Host host;
    host.loadState(toBinary(xml));

    CHECK(host.getParameter("autoMuteThreshold") == 95.0f);
    CHECK(host.processor.isCalibrated());
    CHECK(host.processor.getActiveProfile().name == "HD600");
    CHECK_THAT(static_cast<double>(host.processor.getActiveProfile().offsetDb), WithinAbs(117.0103, 0.001));
    CHECK(host.processor.getExposureTotals().dose == 0.0);

    // The calibration tone now reads the 94 dB SPL that was measured.
    host.runSine(1000.0, 0.1, 2.0);
    CHECK_THAT(static_cast<double>(host.processor.currentSpl.load()), WithinAbs(94.0, 0.02));

    // Saved again, it is a current-version state and is not corrected twice.
    Host again;
    again.loadState(host.saveState());
    CHECK_THAT(static_cast<double>(again.processor.getActiveProfile().offsetDb), WithinAbs(117.0103, 0.001));
}

TEST_CASE("Malformed state is ignored", "[processor][state]")
{
    Host host;
    host.calibrate(111.0f);
    host.setParameter("autoMuteThreshold", 99.0f);

    const char garbage[] = "this is not plugin state";
    host.processor.setStateInformation(garbage, static_cast<int>(sizeof(garbage)));
    host.processor.setStateInformation(nullptr, 0);

    juce::XmlElement wrongRoot("SomethingElse");
    wrongRoot.setAttribute("calibrationProfile", "{\"offsetDb\": 50.0}");
    host.loadState(toBinary(wrongRoot));

    juce::XmlElement badJson("Parameters");
    badJson.setAttribute("stateVersion", 1);
    badJson.setAttribute("calibrationProfile", "{\"offsetDb\": ");
    badJson.setAttribute("exposureData", "{\"dose\":oops");
    host.loadState(toBinary(badJson));

    CHECK(host.processor.getExposureTotals().isValid());
    CHECK(std::isfinite(host.processor.getActiveProfile().offsetDb));
}

//==============================================================================
TEST_CASE("The audio thread and the message thread can run at once", "[processor][threads]")
{
    // Meant for the ThreadSanitizer build. Without it, this still checks that nothing deadlocks.
    Host host;
    host.calibrate(120.0f);

    std::atomic<bool> stop { false };
    std::atomic<int> blocks { 0 };

    std::thread audio([&]
    {
        juce::MidiBuffer midi;
        juce::int64 position = 0;

        while (! stop.load())
        {
            auto buffer = makeSine(1000.0, 0.5, 48000.0, 256, 2, position);
            host.processor.processBlock(buffer, midi);
            position += 256;
            ++blocks;
        }
    });

    float sink = 0.0f;

    for (int i = 0; i < 300; ++i)
    {
        sink += host.processor.currentSpl.load() + host.processor.currentDosePercent.load()
              + static_cast<float>(host.processor.remainingSeconds.load());

        const auto state = host.saveState();
        host.loadState(state);
        host.processor.setCalibrationProfile(CalibrationManager::makeProfile(90.0f + static_cast<float>(i % 10)));
        sink += host.processor.getActiveProfile().offsetDb;

        if (i % 50 == 10)
            host.processor.resetExposureSession();
        if (i % 50 == 20)
            host.processor.getCalibrationManager().startCalibration();
        if (i % 50 == 25)
            host.processor.getCalibrationManager().cancelCalibration();

        host.setParameter("autoMuteThreshold", 90.0f + static_cast<float>(i % 30));
        host.setParameter("integrationTime", static_cast<float>(i % 2));
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }

    while (blocks.load() < 100)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));

    stop.store(true);
    audio.join();

    CHECK(std::isfinite(sink));
    CHECK(host.processor.getExposureTotals().isValid());
}
