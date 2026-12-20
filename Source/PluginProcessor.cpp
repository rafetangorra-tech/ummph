#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

UmmphAudioProcessor::UmmphAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "UmmphState", ummph::createParameterLayout())
{
    crush   = apvts.getRawParameterValue (ummph::ID::crush);
    drive   = apvts.getRawParameterValue (ummph::ID::drive);
    tone    = apvts.getRawParameterValue (ummph::ID::tone);
    mix     = apvts.getRawParameterValue (ummph::ID::mix);
    breathe = apvts.getRawParameterValue (ummph::ID::breathe);
    lowcut  = apvts.getRawParameterValue (ummph::ID::lowcut);
    output  = apvts.getRawParameterValue (ummph::ID::output);
    smash   = apvts.getRawParameterValue (ummph::ID::smash);

    // Once the host is listening, tell it which factory preset is current (a new
    // instance starts on Stairwell). Without this an Audio Unit reports "no preset".
    triggerAsyncUpdate();
}

UmmphAudioProcessor::~UmmphAudioProcessor()
{
    cancelPendingUpdate();
}

void UmmphAudioProcessor::handleAsyncUpdate()
{
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void UmmphAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock, getTotalNumInputChannels());
    setLatencySamples (engine.getLatencySamples());
}

void UmmphAudioProcessor::releaseResources()
{
    engine.reset();
}

ummph::EngineParams UmmphAudioProcessor::readParams() const noexcept
{
    ummph::EngineParams p;
    p.crush     = crush->load (std::memory_order_relaxed);
    p.drive     = drive->load (std::memory_order_relaxed) * 0.01f;
    p.toneDb    = tone->load (std::memory_order_relaxed);
    p.mix       = mix->load (std::memory_order_relaxed) * 0.01f;
    p.breatheMs = breathe->load (std::memory_order_relaxed);
    p.lowCutHz  = lowcut->load (std::memory_order_relaxed);
    p.outputDb  = output->load (std::memory_order_relaxed);

    // 0 dB can't be stored exactly on a -24 to +12 scale; treat the rounding error as 0.
    if (std::abs (p.outputDb) < 1.0e-4f)
        p.outputDb = 0.0f;

    p.smash     = smash->load (std::memory_order_relaxed) >= 0.5f;
    return p;
}

// Mono in -> mono out and stereo in -> stereo out only (spec: signal chain, step 1).
bool UmmphAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void UmmphAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    engine.process (buffer, readParams());
}

void UmmphAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    engine.processBypassed (buffer);
}

juce::AudioProcessorEditor* UmmphAudioProcessor::createEditor()
{
    return new UmmphAudioProcessorEditor (*this);
}

//==============================================================================
// Factory presets

int UmmphAudioProcessor::getNumPrograms()       { return ummph::numFactoryPresets; }
int UmmphAudioProcessor::getCurrentProgram()    { return currentProgram; }

const juce::String UmmphAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, ummph::numFactoryPresets) ? juce::String (ummph::factoryPresets[index].name)
                                                                      : juce::String();
}

void UmmphAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, ummph::numFactoryPresets))
        return;

    currentProgram = index;
    const auto& preset = ummph::factoryPresets[index];

    const auto set = [this] (const char* id, float value)
    {
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };

    set (ummph::ID::crush,   preset.crush);
    set (ummph::ID::breathe, preset.breatheMs);
    set (ummph::ID::drive,   preset.drive);
    set (ummph::ID::tone,    preset.toneDb);
    set (ummph::ID::lowcut,  preset.lowCutHz);
    set (ummph::ID::mix,     preset.mix);
    set (ummph::ID::smash,   preset.smash ? 1.0f : 0.0f);
    set (ummph::ID::output,  0.0f);
}

//==============================================================================
// State: every parameter plus the chosen preset.

void UmmphAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentProgram, nullptr);

    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void UmmphAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (const auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            const auto state = juce::ValueTree::fromXml (*xml);
            currentProgram = juce::jlimit (0, ummph::numFactoryPresets - 1, (int) state.getProperty ("preset", 0));
            apvts.replaceState (state);
            triggerAsyncUpdate();   // the host shows the restored preset
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new UmmphAudioProcessor();
}
