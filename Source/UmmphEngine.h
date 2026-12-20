#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>

// Ummph's signal chain (spec: Signal chain), all eleven steps:
//   dry tap -> Low Cut -> detector -> gain computer -> ballistics -> gain
//   -> 4x oversampled saturator -> DC blocker -> tone tilt -> make-up
//   -> Mix with the latency-matched dry copy -> Output -> meters.
// Nothing in process() allocates, locks, touches files or logs.
namespace ummph
{
struct EngineParams
{
    float crush     = 6.0f;    // 0 to 10
    float drive     = 0.35f;   // 0 to 1
    float toneDb    = 0.0f;    // -6 to +6
    float mix       = 1.0f;    // 0 to 1
    float breatheMs = 120.0f;  // 50 to 1100
    float lowCutHz  = 60.0f;   // below 20 means Off
    float outputDb  = 0.0f;    // -24 to +12
    bool  smash     = true;
};

class Engine
{
public:
    // Numbers from the spec. "Starting value" ones get tuned by ear in milestone 6.
    static constexpr float thresholdDbPerCrush = -4.0f;   // T = -4 x Crush dB
    static constexpr float ratio               = 20.0f;
    static constexpr float kneeSmashOffDb      = 6.0f;
    static constexpr float kneeSmashOnDb       = 2.0f;
    static constexpr float plateauStartDb      = 8.0f;    // starting value: plateau begins at T + 8 dB
    static constexpr float plateauDbPerDb      = 0.15f;   // starting value
    static constexpr float maxGainReductionDb  = 30.0f;
    static constexpr float attackSmashOffMs    = 0.2f;
    static constexpr float attackSmashOnMs     = 0.8f;    // the transient bite
    static constexpr float smoothingSeconds    = 0.02f;

    static constexpr float driveDbAtFull       = 24.0f;   // pre-gain = 24 x Drive dB
    static constexpr float smashDriveDbPerDb   = 0.2f;    // extra drive per dB of gain reduction
    static constexpr float smashDriveMaxDb     = 6.0f;
    static constexpr float saturatorBias       = 0.1f;    // even harmonics
    static constexpr float postGainPerPreGain  = -0.75f;  // starting value
    static constexpr float dcBlockerHz         = 10.0f;
    static constexpr float toneHz              = 800.0f;
    static constexpr float toneQ               = 0.5f;
    static constexpr float makeupPerThreshold  = 0.5f;    // starting value: make-up = 0.5 x |T| dB

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset() noexcept;
    void process (juce::AudioBuffer<float>& buffer, const EngineParams& params) noexcept;

    // Bypassed: the input, delayed by the reported latency, so nothing shifts in time.
    void processBypassed (juce::AudioBuffer<float>& buffer) noexcept;

    // The oversampler's latency in samples, rounded. The dry path is delayed by the same amount.
    int getLatencySamples() const noexcept    { return latencySamples; }

    // Meters: the audio thread raises these to each block's peak; the UI reads and clears them.
    std::atomic<float> gainReductionDb { 0.0f };   // 0 to 30, positive = reduction
    std::atomic<float> outputPeak { 0.0f };        // linear, 1.0 = 0 dBFS

    static float staticGainReductionDb (float inputDb, float thresholdDb, float kneeDb, float plateauPerDb) noexcept;

private:
    void processChunk (float* const* channels, int numChannels, int numSamples, const EngineParams& params) noexcept;
    void updateLowCut (float lowCutHz, int numSamples) noexcept;
    void updateTone (float toneDb, int numSamples) noexcept;
    void clearState() noexcept;

    double fs = 44100.0;
    int maxBlock = 0;
    bool firstBlock = true;

    // Low Cut: 2nd-order Butterworth high-pass, TPT state-variable filter.
    juce::dsp::StateVariableTPTFilter<float> lowCut;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> lowCutHzSmoothed;
    juce::SmoothedValue<float> lowCutBlend;   // 0 = bypassed, 1 = filtered
    float lowCutHzInUse = 0.0f;
    bool lowCutActive = false;

    // Compressor.
    juce::SmoothedValue<float> thresholdDb, smashAmount;
    float attackCoeffOff = 0.0f, attackCoeffOn = 0.0f;
    float gainReductionState = 0.0f;   // smoothed, in dB

    // Dry path, delayed to line up with the oversampled wet path.
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 64 };
    juce::AudioBuffer<float> dryBuffer;
    int latencySamples = 0;

    // Saturator: 4x oversampling (2 stages, polyphase IIR half-band filters).
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::SmoothedValue<float> driveDb;
    std::vector<float> driveGainScratch, postGainScratch;
    float lastDriveGain = 1.0f;

    // DC blocker (1-pole, 10 Hz).
    float dcCoeff = 0.0f;
    float dcIn[2] = {}, dcOut[2] = {};

    // Tone tilt: low and high shelf at 800 Hz, moving in opposite directions.
    juce::dsp::IIR::Coefficients<float>::Ptr lowShelfCoeffs, highShelfCoeffs;
    juce::dsp::IIR::Filter<float> lowShelf[2], highShelf[2];
    juce::SmoothedValue<float> toneDbSmoothed;
    float toneDbInUse = 0.0f;

    // Make-up, Mix, Output.
    juce::SmoothedValue<float> makeupDb, mix, outputDb;
};
}
