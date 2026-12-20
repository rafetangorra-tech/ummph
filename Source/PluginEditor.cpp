#include "PluginEditor.h"
#include "BinaryData.h"

namespace ummph
{
namespace
{
    // 270 degree sweep from lower left to lower right (angles run clockwise from 12 o'clock).
    constexpr float sweepStart = juce::MathConstants<float>::pi * 1.25f;
    constexpr float sweepEnd   = juce::MathConstants<float>::pi * 2.75f;
    constexpr int   numTicks   = 11;

    juce::Point<float> onCircle (juce::Point<float> centre, float radius, float angle)
    {
        return { centre.x + radius * std::sin (angle), centre.y - radius * std::cos (angle) };
    }

    juce::Image loadImage (const char* data, int size)
    {
        return juce::ImageCache::getFromMemory (data, size);
    }
}

//==============================================================================
UmmphLookAndFeel::UmmphLookAndFeel()
{
    knobSource = loadImage (UmmphAssets::ummphknob_png,      UmmphAssets::ummphknob_pngSize);
    switchOn   = loadImage (UmmphAssets::ummphswitchon_png,  UmmphAssets::ummphswitchon_pngSize);
    switchOff  = loadImage (UmmphAssets::ummphswitchoff_png, UmmphAssets::ummphswitchoff_pngSize);

    // Scale the 1024 px knob down once, at 2x, with high-quality resampling.
    const auto bigPixels   = juce::roundToInt (layout::bigKnobImage * 2.0f);
    const auto smallPixels = juce::roundToInt (layout::smallKnobImage * 2.0f);
    knobBig   = knobSource.rescaled (bigPixels, bigPixels, juce::Graphics::highResamplingQuality);
    knobSmall = knobSource.rescaled (smallPixels, smallPixels, juce::Graphics::highResamplingQuality);
}

juce::Font UmmphLookAndFeel::labelFont (float height)
{
    juce::Font font (juce::FontOptions ("Helvetica Neue", height, juce::Font::bold));
    font.setExtraKerningFactor (0.04f);
    return font;
}

const juce::Image& UmmphLookAndFeel::knobAtSize (int pixels)
{
    return std::abs (pixels - knobBig.getWidth()) <= std::abs (pixels - knobSmall.getWidth()) ? knobBig : knobSmall;
}

void UmmphLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto image  = juce::jmin (bounds.getWidth(), bounds.getHeight()) / sliderToImage;
    const auto centre = bounds.getCentre();
    const auto radius = image * knobArt::radius;
    const auto big    = image > 70.0f;

    // The knob cap. It is never rotated, so its lighting stays put; its own centre
    // (not the image's) lands on the centre of the slider.
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (knobAtSize (juce::roundToInt (image * 2.0f)),
                 { centre.x - image * 0.5f, centre.y - image * knobArt::centreY, image, image });

    const auto angle       = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const auto arcRadius   = radius + (big ? 3.2f : 2.4f);
    const auto tickInner   = radius + (big ? 5.6f : 4.1f);
    const auto tickOuter   = radius + (big ? 8.6f : 6.4f);

    // Track, then the value arc on top. Tone is centre-zero, so its arc grows from 12 o'clock.
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (cream.withAlpha (0.28f));
    g.strokePath (track, juce::PathStrokeType (big ? 1.2f : 1.0f));

    const auto bipolar  = (bool) slider.getProperties().getWithDefault ("bipolar", false);
    const auto arcFrom  = bipolar ? (rotaryStartAngle + rotaryEndAngle) * 0.5f : rotaryStartAngle;

    if (std::abs (angle - arcFrom) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             juce::jmin (arcFrom, angle), juce::jmax (arcFrom, angle), true);
        g.setColour (cream);
        g.strokePath (value, juce::PathStrokeType (big ? 1.7f : 1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 11 tick marks outside the knob.
    g.setColour (cream.withAlpha (0.85f));

    for (int i = 0; i < numTicks; ++i)
    {
        const auto a = rotaryStartAngle + (rotaryEndAngle - rotaryStartAngle) * (float) i / (float) (numTicks - 1);
        g.drawLine ({ onCircle (centre, tickInner, a), onCircle (centre, tickOuter, a) }, big ? 1.0f : 0.9f);
    }

    // Pointer: a cream line from near the centre to just inside the knurled edge.
    const juce::Line<float> pointer (onCircle (centre, radius * 0.22f, angle), onCircle (centre, radius * 0.76f, angle));
    const auto thickness = big ? 2.0f : 1.7f;

    juce::Path pointerPath;
    pointerPath.addLineSegment (pointer, 0.0f);
    const juce::PathStrokeType stroke (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.strokePath (pointerPath, stroke, juce::AffineTransform::translation (0.0f, 0.8f));
    g.setColour (cream);
    g.strokePath (pointerPath, stroke);
}

void UmmphLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool, bool)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const auto side = juce::jmin (bounds.getWidth(), bounds.getHeight());

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (button.getToggleState() ? switchOn : switchOff, bounds.withSizeKeepingCentre (side, side));
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& state, const char* paramID, const juce::String& labelText,
            float imageSizeToUse, float fontHeightToUse, bool bipolar)
    : label (labelText), imageSize (imageSizeToUse), fontHeight (fontHeightToUse),
      attachment (state, paramID, slider)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (sweepStart, sweepEnd, true);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setMouseDragSensitivity (220);
    slider.setTitle (labelText);
    slider.getProperties().set ("bipolar", bipolar);

    // While dragging, the label shows the value.
    slider.onDragStart   = [this] { showingValue = true;  repaint(); };
    slider.onDragEnd     = [this] { showingValue = false; repaint(); };
    slider.onValueChange = [this] { if (showingValue) repaint(); };

    addAndMakeVisible (slider);
    setInterceptsMouseClicks (false, true);
}

void Knob::place (juce::Point<float> knobCentre, juce::Rectangle<float> labelAreaInParent)
{
    const auto side = imageSize * UmmphLookAndFeel::sliderToImage;
    const auto sliderInParent = juce::Rectangle<float> (side, side).withCentre (knobCentre);
    const auto bounds = sliderInParent.getUnion (labelAreaInParent).getSmallestIntegerContainer();

    sliderArea = sliderInParent.translated ((float) -bounds.getX(), (float) -bounds.getY());
    labelArea  = labelAreaInParent.translated ((float) -bounds.getX(), (float) -bounds.getY());

    setBounds (bounds);
    resized();
}

void Knob::resized()
{
    slider.setBounds (sliderArea.toNearestInt());
}

void Knob::paint (juce::Graphics& g)
{
    const auto text = showingValue ? slider.getTextFromValue (slider.getValue()) : label.toUpperCase();

    g.setFont (UmmphLookAndFeel::labelFont (fontHeight));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawText (text, labelArea.translated (0.0f, 0.8f), juce::Justification::centred, false);
    g.setColour (cream);
    g.drawText (text, labelArea, juce::Justification::centred, false);
}

//==============================================================================
Meters::Meters (Engine& e) : engine (e)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void Meters::timerCallback()
{
    // Read each meter's peak since the last look, and clear it.
    const auto reduction = engine.gainReductionDb.exchange (0.0f, std::memory_order_relaxed);
    const auto peakDb    = juce::Decibels::gainToDecibels (engine.outputPeak.exchange (0.0f, std::memory_order_relaxed), -100.0f);

    const auto newReduction = juce::jmax (reduction, reductionDb - 1.5f);   // falls back at 45 dB a second
    const auto newOut       = juce::jmax (peakDb, outDb - 1.0f);            // falls back at 30 dB a second

    if (std::abs (newReduction - reductionDb) > 0.01f || std::abs (newOut - outDb) > 0.01f)
    {
        reductionDb = juce::jmax (0.0f, newReduction);
        outDb = juce::jmax (-100.0f, newOut);
        repaint();
    }
}

void Meters::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const auto labelX = 10.0f, barX = 40.0f;
    const auto barW = area.getWidth() - barX - 12.0f;
    const auto barH = 8.0f;
    const auto midY = area.getCentreY();
    const auto grY = midY - 23.0f, outY = midY + 15.0f;

    const auto drawBar = [&] (float y, const juce::String& name, float amount, float amberFrom)
    {
        const juce::Rectangle<float> track (barX, y, barW, barH);

        g.setFont (UmmphLookAndFeel::labelFont (10.5f));
        g.setColour (cream);
        g.drawText (name, juce::Rectangle<float> (labelX, y - 3.0f, barX - labelX - 5.0f, barH + 6.0f),
                    juce::Justification::centredRight, false);

        // Thin dark track with a faint cream edge, then the cream bar.
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRect (track);
        g.setColour (cream.withAlpha (0.45f));
        g.drawRect (track, 0.75f);

        const auto inner = track.reduced (1.5f);
        const auto fill = inner.withWidth (inner.getWidth() * juce::jlimit (0.0f, 1.0f, amount));

        if (fill.getWidth() > 0.25f)
        {
            g.setColour (cream);
            g.fillRect (fill);

            // Output above 0 dBFS is shown in amber.
            const auto amberX = inner.getX() + inner.getWidth() * amberFrom;

            if (fill.getRight() > amberX)
            {
                g.setColour (juce::Colour (0xffd98a3c));
                g.fillRect (fill.withLeft (amberX));
            }
        }
    };

    drawBar (grY,  "GR",  reductionDb / Engine::maxGainReductionDb, 2.0f);
    drawBar (outY, "OUT", (outDb - outFloorDb) / (outCeilingDb - outFloorDb),
             (0.0f - outFloorDb) / (outCeilingDb - outFloorDb));

    // Scale between the bars: a tick every 6 dB (GR 0 to 30 dB; OUT -24 to +6 dBFS).
    g.setColour (cream.withAlpha (0.6f));
    const auto scaleY = midY - 5.0f;
    g.fillRect (juce::Rectangle<float> (barX, scaleY, barW, 0.75f));

    for (int i = 0; i <= 5; ++i)
    {
        const auto tx = barX + 1.5f + (barW - 3.0f) * (float) i / 5.0f;
        g.fillRect (juce::Rectangle<float> (tx - 0.4f, scaleY, 0.8f, 10.0f));
    }
}
}

//==============================================================================
UmmphAudioProcessorEditor::UmmphAudioProcessorEditor (UmmphAudioProcessor& p)
    : AudioProcessorEditor (p),
      crush   (p.apvts, ummph::ID::crush,   "Crush",   ummph::layout::bigKnobImage,   ummph::layout::bigLabelFont,   false),
      drive   (p.apvts, ummph::ID::drive,   "Drive",   ummph::layout::bigKnobImage,   ummph::layout::bigLabelFont,   false),
      tone    (p.apvts, ummph::ID::tone,    "Tone",    ummph::layout::bigKnobImage,   ummph::layout::bigLabelFont,   true),
      mix     (p.apvts, ummph::ID::mix,     "Mix",     ummph::layout::bigKnobImage,   ummph::layout::bigLabelFont,   false),
      breathe (p.apvts, ummph::ID::breathe, "Breathe", ummph::layout::smallKnobImage, ummph::layout::smallLabelFont, false),
      lowCut  (p.apvts, ummph::ID::lowcut,  "Low Cut", ummph::layout::smallKnobImage, ummph::layout::smallLabelFont, false),
      output  (p.apvts, ummph::ID::output,  "Output",  ummph::layout::smallKnobImage, ummph::layout::smallLabelFont, false),
      smashAttachment (p.apvts, ummph::ID::smash, smash),
      meters (p.engine)
{
    using namespace ummph;

    setLookAndFeel (&lookAndFeel);

    faceplate   = juce::ImageCache::getFromMemory (UmmphAssets::ummphfaceplatepads_png,   UmmphAssets::ummphfaceplatepads_pngSize);
    faceplate2x = juce::ImageCache::getFromMemory (UmmphAssets::ummphfaceplatepads2x_png, UmmphAssets::ummphfaceplatepads2x_pngSize);

    for (auto* knob : { &crush, &drive, &tone, &mix, &breathe, &lowCut, &output })
        addAndMakeVisible (knob);

    smash.setTitle ("Smash");
    smash.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (smash);
    addAndMakeVisible (meters);

    setOpaque (true);
    setResizable (false, false);
    setSize (layout::windowWidth, layout::windowHeight);
}

UmmphAudioProcessorEditor::~UmmphAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void UmmphAudioProcessorEditor::resized()
{
    using namespace ummph;
    using namespace ummph::layout;

    // Big knobs: centred across their pad, knob centre at y 192, label at y 252 to 270.
    const auto placeBig = [] (Knob& knob, juce::Rectangle<float> pad)
    {
        knob.place ({ pad.getCentreX(), bigKnobCentreY },
                    { pad.getX(), bigLabelTop, pad.getWidth(), bigLabelHeight });
    };

    placeBig (crush, crushPad);
    placeBig (drive, drivePad);
    placeBig (tone,  tonePad);
    placeBig (mix,   mixPad);

    // Small knobs in the Fine-tune pad.
    Knob* small[] = { &breathe, &lowCut, &output };

    for (int i = 0; i < 3; ++i)
        small[i]->place ({ smallKnobCentresX[i], smallKnobCentreY },
                         { smallKnobCentresX[i] - 45.0f, smallLabelTop, 90.0f, smallLabelHeight });

    smash.setBounds (juce::Rectangle<float> (switchImage, switchImage).withCentre (smashPad.getCentre()).toNearestInt());
    meters.setBounds (metersPad.toNearestInt());
}

void UmmphAudioProcessorEditor::paint (juce::Graphics& g)
{
    using namespace ummph;

    // The faceplate: the 1440 x 840 master on Retina screens, the 720 x 420 copy otherwise.
    const auto retina = g.getInternalContext().getPhysicalPixelScaleFactor() > 1.01f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (retina ? faceplate2x : faceplate, getLocalBounds().toFloat());

    // The Smash label, just under its pad.
    const juce::Rectangle<float> smashLabel (layout::smashPad.getX(), layout::smashLabelTop,
                                             layout::smashPad.getWidth(), layout::smashLabelHeight);
    g.setFont (UmmphLookAndFeel::labelFont (layout::smallLabelFont));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawText ("SMASH", smashLabel.translated (0.0f, 0.8f), juce::Justification::centred, false);
    g.setColour (cream);
    g.drawText ("SMASH", smashLabel, juce::Justification::centred, false);
}
