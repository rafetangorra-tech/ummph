#include "UmmphEngine.h"

namespace ummph
{
namespace
{
    constexpr float lowCutFloorHz = 20.0f;
    constexpr int   controlChunk  = 32;   // filters are re-tuned at most every 32 samples

    inline float dbToGain (float db) noexcept        { return std::exp (db * 0.11512925464970229f); }
    inline float gainToDb (float gain) noexcept      { return 8.685889638065035f * std::log (gain); }

    inline float onePoleCoeff (float seconds, double sampleRate) noexcept
    {
        return (float) std::exp (-1.0 / ((double) seconds * sampleRate));
    }
}

// Gain computer: ratio 20 with a soft knee, plus the Smash plateau term that keeps
// pulling the output down once the input is more than 8 dB over the threshold.
float Engine::staticGainReductionDb (float inputDb, float threshold, float kneeDb, float plateauPerDb) noexcept
{
    constexpr float slope = 1.0f - 1.0f / ratio;
    const auto over = inputDb - threshold;

    float reduction = 0.0f;

    if (2.0f * over >= kneeDb)
        reduction = slope * over;
    else if (2.0f * over > -kneeDb)
        reduction = slope * juce::square (over + 0.5f * kneeDb) / (2.0f * kneeDb);

    reduction += plateauPerDb * juce::jmax (0.0f, over - plateauStartDb);

    return juce::jmin (reduction, maxGainReductionDb);
}

void Engine::prepare (double sampleRate, int maxBlockSize, int numChannels)
{
    fs = sampleRate;
    maxBlock = juce::jmax (1, maxBlockSize);

    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, (juce::uint32) juce::jmax (1, numChannels) };

    lowCut.prepare (spec);
    lowCut.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    lowCut.setResonance (juce::MathConstants<float>::sqrt2 * 0.5f);   // Butterworth
    lowCutHzSmoothed.reset (sampleRate, 0.05);
    lowCutBlend.reset (sampleRate, 0.01);

    thresholdDb.reset (sampleRate, smoothingSeconds);
    smashAmount.reset (sampleRate, smoothingSeconds);

    attackCoeffOff = onePoleCoeff (attackSmashOffMs * 0.001f, sampleRate);
    attackCoeffOn  = onePoleCoeff (attackSmashOnMs  * 0.001f, sampleRate);

    // Saturator: 2 stages of 2x = 4x, polyphase IIR half-band filters. The oversampler
    // pads its own delay up to a whole number of samples, so the dry copy can match it exactly.
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        (size_t) spec.numChannels, (size_t) 2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
        true,    // maximum quality
        true);   // integer latency
    oversampler->initProcessing ((size_t) maxBlock);
    latencySamples = juce::roundToInt (oversampler->getLatencyInSamples());

    dryDelay.setMaximumDelayInSamples (latencySamples + 1);
    dryDelay.prepare (spec);
    dryDelay.setDelay ((float) latencySamples);
    dryBuffer.setSize ((int) spec.numChannels, maxBlock, false, true, false);

    driveGainScratch.assign ((size_t) maxBlock, 1.0f);
    postGainScratch.assign ((size_t) maxBlock, 1.0f);

    dcCoeff = (float) std::exp (-juce::MathConstants<double>::twoPi * dcBlockerHz / sampleRate);

    lowShelfCoeffs  = juce::dsp::IIR::Coefficients<float>::makeLowShelf  (sampleRate, toneHz, toneQ, 1.0f);
    highShelfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf (sampleRate, toneHz, toneQ, 1.0f);

    for (auto& f : lowShelf)   { f.coefficients = lowShelfCoeffs;  f.prepare (spec); }
    for (auto& f : highShelf)  { f.coefficients = highShelfCoeffs; f.prepare (spec); }

    toneDbSmoothed.reset (sampleRate, 0.05);
    driveDb.reset (sampleRate, smoothingSeconds);
    makeupDb.reset (sampleRate, smoothingSeconds);
    mix.reset (sampleRate, smoothingSeconds);
    outputDb.reset (sampleRate, smoothingSeconds);

    reset();
}

void Engine::reset() noexcept
{
    clearState();
    dryDelay.reset();
    firstBlock = true;
    gainReductionDb.store (0.0f);
    outputPeak.store (0.0f);
}

// Clears everything with memory in the wet path.
void Engine::clearState() noexcept
{
    lowCut.reset();
    gainReductionState = 0.0f;

    if (oversampler != nullptr)
        oversampler->reset();

    for (auto& v : dcIn)       v = 0.0f;
    for (auto& v : dcOut)      v = 0.0f;
    for (auto& f : lowShelf)   f.reset();
    for (auto& f : highShelf)  f.reset();
}

void Engine::updateTone (float toneDb, int numSamples) noexcept
{
    toneDbSmoothed.setTargetValue (toneDb);
    const auto db = toneDbSmoothed.skip (numSamples);

    if (juce::exactlyEqual (db, toneDbInUse))
        return;

    // Low shelf gets -Tone/2 dB, high shelf +Tone/2 dB. These write into the
    // coefficient objects made in prepare(), so nothing is allocated here.
    using Array = juce::dsp::IIR::ArrayCoefficients<float>;
    *lowShelfCoeffs  = Array::makeLowShelf  (fs, toneHz, toneQ, dbToGain (-0.5f * db));
    *highShelfCoeffs = Array::makeHighShelf (fs, toneHz, toneQ, dbToGain ( 0.5f * db));
    toneDbInUse = db;
}

void Engine::processBypassed (juce::AudioBuffer<float>& buffer) noexcept
{
    const auto numChannels = juce::jmin (buffer.getNumChannels(), 2, dryBuffer.getNumChannels());

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* data = buffer.getWritePointer (ch);

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            dryDelay.pushSample (ch, data[i]);
            data[i] = dryDelay.popSample (ch);
        }
    }
}

void Engine::updateLowCut (float lowCutHz, int numSamples) noexcept
{
    const auto wantOn = lowCutHz >= lowCutFloorHz;

    if (wantOn && ! lowCutActive)
    {
        // Coming back from Off: start from a clean filter and fade it in.
        lowCut.reset();
        lowCutHzSmoothed.setCurrentAndTargetValue (lowCutHz);
        lowCutBlend.setCurrentAndTargetValue (0.0f);
        lowCutHzInUse = 0.0f;
        lowCutActive = true;
    }

    // Off fades the filter out over a few milliseconds, then bypasses it,
    // so switching it never clicks.
    lowCutBlend.setTargetValue (wantOn ? 1.0f : 0.0f);

    if (! lowCutActive)
        return;

    if (! wantOn && ! lowCutBlend.isSmoothing())
    {
        lowCutActive = false;
        return;
    }

    if (wantOn)
        lowCutHzSmoothed.setTargetValue (lowCutHz);

    const auto hz = lowCutHzSmoothed.skip (numSamples);

    if (! juce::exactlyEqual (hz, lowCutHzInUse))
    {
        lowCut.setCutoffFrequency (juce::jmin (hz, (float) (fs * 0.45)));
        lowCutHzInUse = hz;
    }
}

void Engine::process (juce::AudioBuffer<float>& buffer, const EngineParams& params) noexcept
{
    const auto numChannels = buffer.getNumChannels();
    const auto numSamples  = buffer.getNumSamples();

    if (numChannels == 0 || numSamples == 0)
        return;

    const auto threshold = thresholdDbPerCrush * juce::jlimit (0.0f, 10.0f, params.crush);

    thresholdDb.setTargetValue (threshold);
    smashAmount.setTargetValue (params.smash ? 1.0f : 0.0f);
    driveDb.setTargetValue (driveDbAtFull * juce::jlimit (0.0f, 1.0f, params.drive));
    makeupDb.setTargetValue (makeupPerThreshold * std::abs (threshold));
    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, params.mix));
    outputDb.setTargetValue (juce::jlimit (-24.0f, 12.0f, params.outputDb));

    if (firstBlock)
    {
        // Start on the current settings instead of gliding to them.
        thresholdDb.setCurrentAndTargetValue (thresholdDb.getTargetValue());
        smashAmount.setCurrentAndTargetValue (smashAmount.getTargetValue());
        driveDb.setCurrentAndTargetValue (driveDb.getTargetValue());
        makeupDb.setCurrentAndTargetValue (makeupDb.getTargetValue());
        mix.setCurrentAndTargetValue (mix.getTargetValue());
        outputDb.setCurrentAndTargetValue (outputDb.getTargetValue());
        toneDbSmoothed.setCurrentAndTargetValue (juce::jlimit (-6.0f, 6.0f, params.toneDb));
        toneDbInUse = 1000.0f;   // forces the shelves to be set on the first chunk
        lastDriveGain = dbToGain (driveDb.getTargetValue());

        lowCutActive = params.lowCutHz >= lowCutFloorHz;
        lowCutHzSmoothed.setCurrentAndTargetValue (lowCutActive ? params.lowCutHz : lowCutFloorHz);
        lowCutBlend.setCurrentAndTargetValue (lowCutActive ? 1.0f : 0.0f);
        lowCutHzInUse = 0.0f;
        firstBlock = false;
    }

    float* channels[2] = { buffer.getWritePointer (0),
                           numChannels > 1 ? buffer.getWritePointer (1) : nullptr };
    const auto usedChannels = juce::jmin (numChannels, 2, dryBuffer.getNumChannels());

    // Some hosts send blocks longer than they promised; never run past what was prepared.
    for (int start = 0; start < numSamples; start += maxBlock)
    {
        float* chunk[2] = { channels[0] + start, channels[1] != nullptr ? channels[1] + start : nullptr };
        processChunk (chunk, usedChannels, juce::jmin (maxBlock, numSamples - start), params);
    }
}

void Engine::processChunk (float* const* channels, int numChannels, int numSamples, const EngineParams& params) noexcept
{
    // 1. Dry tap: the raw input, delayed by the reported latency so Mix never combs.
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* dry = dryBuffer.getWritePointer (ch);

        for (int i = 0; i < numSamples; ++i)
        {
            dryDelay.pushSample (ch, channels[ch][i]);
            dry[i] = dryDelay.popSample (ch);
        }
    }

    // 2 to 6. Low Cut, detector, gain computer, ballistics, gain.
    const auto releaseCoeff = onePoleCoeff (juce::jlimit (50.0f, 1100.0f, params.breatheMs) * 0.001f, fs);

    auto peakReduction = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        if ((i % controlChunk) == 0)
            updateLowCut (params.lowCutHz, juce::jmin (controlChunk, numSamples - i));

        // Low Cut (audio and detector both see the filtered signal), then the
        // stereo-linked peak detector.
        const auto lowCutMix = lowCutActive ? lowCutBlend.getNextValue() : 0.0f;
        auto peak = 0.0f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto x = channels[ch][i];

            if (lowCutActive)
                x += lowCutMix * (lowCut.processSample (ch, x) - x);

            channels[ch][i] = x;
            peak = juce::jmax (peak, std::abs (x));
        }

        const auto inputDb = gainToDb (juce::jmax (peak, 1.0e-9f));

        // Gain computer.
        const auto smash   = smashAmount.getNextValue();
        const auto kneeDb  = kneeSmashOffDb + smash * (kneeSmashOnDb - kneeSmashOffDb);
        const auto target  = staticGainReductionDb (inputDb, thresholdDb.getNextValue(), kneeDb, smash * plateauDbPerDb);

        // Ballistics: branching one-pole on the gain reduction, in dB.
        const auto attackCoeff = smash >= 0.5f ? attackCoeffOn : attackCoeffOff;
        const auto coeff = target > gainReductionState ? attackCoeff : releaseCoeff;
        gainReductionState = coeff * gainReductionState + (1.0f - coeff) * target;

        peakReduction = juce::jmax (peakReduction, gainReductionState);

        // Apply gain.
        const auto gain = dbToGain (-gainReductionState);

        for (int ch = 0; ch < numChannels; ++ch)
            channels[ch][i] *= gain;

        // Drive for this sample: 24 x Drive dB, plus (Smash) 0.2 dB per dB of gain
        // reduction, up to +6 dB, so the grit rises as it clamps.
        const auto preDb   = driveDb.getNextValue();
        const auto extraDb = smash * juce::jmin (smashDriveMaxDb, smashDriveDbPerDb * gainReductionState);

        driveGainScratch[(size_t) i] = dbToGain (preDb + extraDb);
        postGainScratch[(size_t) i]  = dbToGain (postGainPerPreGain * preDb);
    }

    if (peakReduction > gainReductionDb.load (std::memory_order_relaxed))
        gainReductionDb.store (peakReduction, std::memory_order_relaxed);

    // 7. Saturator at 4x: y = tanh (g (x + b)) - tanh (g b).
    {
        juce::dsp::AudioBlock<float> block (channels, (size_t) numChannels, (size_t) numSamples);
        auto up = oversampler->processSamplesUp (block);

        float* upData[2] = { up.getChannelPointer (0), numChannels > 1 ? up.getChannelPointer (1) : nullptr };
        auto previous = lastDriveGain;

        for (int i = 0; i < numSamples; ++i)
        {
            const auto current = driveGainScratch[(size_t) i];

            for (int j = 0; j < 4; ++j)
            {
                // Glide the drive between base-rate samples.
                const auto g = previous + (current - previous) * (0.25f * (float) (j + 1));
                const auto offset = std::tanh (g * saturatorBias);
                const auto index = (size_t) (4 * i + j);

                for (int ch = 0; ch < numChannels; ++ch)
                    upData[ch][index] = std::tanh (g * (upData[ch][index] + saturatorBias)) - offset;
            }

            previous = current;
        }

        lastDriveGain = previous;
        oversampler->processSamplesDown (block);
    }

    // Post-gain, DC blocker, 8. tone tilt, 9. make-up, 10. Mix, 11. Output and meters.
    auto peakOut = 0.0f;
    auto runaway = false;

    for (int i = 0; i < numSamples; ++i)
    {
        if ((i % controlChunk) == 0)
            updateTone (juce::jlimit (-6.0f, 6.0f, params.toneDb), juce::jmin (controlChunk, numSamples - i));

        const auto postGain   = postGainScratch[(size_t) i];
        const auto makeupGain = dbToGain (makeupDb.getNextValue());
        const auto wetAmount  = mix.getNextValue();
        const auto outGain    = dbToGain (outputDb.getNextValue());

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto x = channels[ch][i] * postGain;

            // 1-pole DC blocker at 10 Hz (the bias in the saturator leaves a small offset).
            const auto blocked = x - dcIn[ch] + dcCoeff * dcOut[ch];
            dcIn[ch] = x;
            dcOut[ch] = blocked;

            auto wet = highShelf[ch].processSample (lowShelf[ch].processSample (blocked));
            wet *= makeupGain;

            // Linear blend, because wet and dry are correlated.
            const auto y = (wet * wetAmount + dryBuffer.getReadPointer (ch)[i] * (1.0f - wetAmount)) * outGain;

            channels[ch][i] = y;

            const auto magnitude = std::abs (y);
            peakOut = juce::jmax (peakOut, magnitude);

            if (! (magnitude < 1.0e4f))   // also catches NaN
                runaway = true;
        }
    }

    if (runaway)
    {
        // Something went non-finite or exploded (for example a NaN from the host).
        // Output silence for this chunk and start again from a clean state.
        for (int ch = 0; ch < numChannels; ++ch)
            juce::FloatVectorOperations::clear (channels[ch], numSamples);

        clearState();
        dryDelay.reset();
        peakOut = 0.0f;
    }

    if (peakOut > outputPeak.load (std::memory_order_relaxed))
        outputPeak.store (peakOut, std::memory_order_relaxed);
}
}
