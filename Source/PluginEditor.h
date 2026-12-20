#pragma once

#include "PluginProcessor.h"

// Ummph's window (spec: UI and presets, Image assets). 720 x 420 points.
// The stitched-pad faceplate is the background; the knob caps and the Smash switch
// are images; pointers, arcs, ticks, labels and meters are drawn by code on top.
namespace ummph
{
namespace layout
{
    constexpr int windowWidth = 720, windowHeight = 420;

    // Stitched pads, inside the stitching, in points. Measured from the stitching in
    // ummph-faceplate-pads@2x.png (milestone 7 check). They match the spec's table except
    // that the Fine-tune and Meters pads end at y 393, not 404.
    inline const juce::Rectangle<float> crushPad    { 40.0f,  133.0f, 129.0f, 144.5f };
    inline const juce::Rectangle<float> drivePad    { 210.0f, 133.0f, 129.0f, 144.5f };
    inline const juce::Rectangle<float> tonePad     { 380.0f, 133.0f, 129.0f, 144.5f };
    inline const juce::Rectangle<float> mixPad      { 551.0f, 133.0f, 128.0f, 144.5f };
    inline const juce::Rectangle<float> fineTunePad { 40.0f,  309.0f, 300.0f, 84.0f };
    inline const juce::Rectangle<float> smashPad    { 373.0f, 325.0f, 81.0f,  51.0f };
    inline const juce::Rectangle<float> metersPad   { 479.0f, 309.0f, 220.0f, 84.0f };

    // Big knobs: the 100 pt knob image, knob centre at y 192, label at y 252 to 270.
    constexpr float bigKnobImage = 100.0f, bigKnobCentreY = 192.0f;
    constexpr float bigLabelTop = 252.0f, bigLabelHeight = 18.0f, bigLabelFont = 13.5f;

    // Small knobs, centred at x 80, 190 and 300. The spec asks for 64 pt with labels at
    // y 388 to 404, but the pad ends at y 393, so they are 52 pt with the label inside the pad.
    constexpr float smallKnobImage = 52.0f, smallKnobCentreY = 343.0f;
    constexpr float smallKnobCentresX[] = { 80.0f, 190.0f, 300.0f };
    constexpr float smallLabelTop = 373.0f, smallLabelHeight = 14.0f, smallLabelFont = 10.5f;

    // Smash: the 44 pt (88 px at 2x) switch image centred in its pad. The pad is only
    // 51 pt tall, so the label sits just under it.
    constexpr float switchImage = 44.0f;
    constexpr float smashLabelTop = 380.0f, smashLabelHeight = 14.0f;
}

// The knob image's own centre and radius, as fractions of the image (measured from
// ummph-knob.png: the soft shadow under the knob pushes the knob up inside the image).
namespace knobArt
{
    constexpr float centreY = 0.465f;
    constexpr float radius  = 0.457f;
}

inline const juce::Colour cream { 0xffe2d6bc };   // matched to the stitching

//==============================================================================
class UmmphLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    UmmphLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    static juce::Font labelFont (float height);

    // A slider's bounds are this much bigger than its knob image, to leave room for the ticks.
    static constexpr float sliderToImage = 1.16f;

private:
    const juce::Image& knobAtSize (int pixels);

    juce::Image knobSource, switchOn, switchOff;
    juce::Image knobBig, knobSmall;   // the source scaled down once, with high-quality resampling
};

//==============================================================================
// One knob with its label. While the knob is being dragged the label shows the value.
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const char* paramID, const juce::String& labelText,
          float imageSize, float fontHeight, bool bipolar);

    // Both rectangles are in the parent's coordinates.
    void place (juce::Point<float> knobCentre, juce::Rectangle<float> labelArea);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider;

private:
    juce::String label;
    float imageSize, fontHeight;
    juce::Rectangle<float> sliderArea, labelArea;
    bool showingValue = false;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

//==============================================================================
// Gain reduction (0 to 30 dB) and output level (-24 to +6 dBFS) bars.
class Meters final : public juce::Component, private juce::Timer
{
public:
    explicit Meters (Engine&);

    void paint (juce::Graphics&) override;
    void refreshNow()    { timerCallback(); }

    static constexpr float outFloorDb = -24.0f, outCeilingDb = 6.0f;

private:
    void timerCallback() override;

    Engine& engine;
    float reductionDb = 0.0f;
    float outDb = -100.0f;
};
}

//==============================================================================
class UmmphAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit UmmphAudioProcessorEditor (UmmphAudioProcessor&);
    ~UmmphAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void refreshMetersNow()    { meters.refreshNow(); }

private:
    ummph::UmmphLookAndFeel lookAndFeel;

    juce::Image faceplate, faceplate2x;

    ummph::Knob crush, drive, tone, mix, breathe, lowCut, output;
    juce::ToggleButton smash;
    juce::AudioProcessorValueTreeState::ButtonAttachment smashAttachment;
    ummph::Meters meters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UmmphAudioProcessorEditor)
};
