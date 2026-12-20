#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Parameters.h"
#include "UmmphEngine.h"

// Ummph by Joe2Pro: crushed room compression for drum room mics.
class UmmphAudioProcessor final : public juce::AudioProcessor,
                                  private juce::AsyncUpdater
{
public:
    UmmphAudioProcessor();
    ~UmmphAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }

    const juce::String getName() const override            { return "Ummph"; }
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 0.0; }

    // The five factory presets (spec: UI and presets).
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    ummph::Engine engine;

private:
    ummph::EngineParams readParams() const noexcept;
    void handleAsyncUpdate() override;

    // Cached pointers to the live parameter values (safe to read on the audio thread).
    std::atomic<float>* crush   = nullptr;
    std::atomic<float>* drive   = nullptr;
    std::atomic<float>* tone    = nullptr;
    std::atomic<float>* mix     = nullptr;
    std::atomic<float>* breathe = nullptr;
    std::atomic<float>* lowcut  = nullptr;
    std::atomic<float>* output  = nullptr;
    std::atomic<float>* smash   = nullptr;

    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UmmphAudioProcessor)
};
