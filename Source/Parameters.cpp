#include "Parameters.h"

namespace ummph
{
namespace
{
    using Range = juce::NormalisableRange<float>;
    using Attr  = juce::AudioParameterFloatAttributes;

    // Bump only if a parameter is ever added; never change an existing one.
    constexpr int versionHint = 1;

    // Low Cut: the bottom 4% of the knob's travel is Off (stored as 0),
    // the rest runs 20 to 300 Hz on a log scale.
    constexpr float lowCutOffZone = 0.04f;
    constexpr float lowCutMin = 20.0f, lowCutMax = 300.0f;

    Range makeLowCutRange()
    {
        return Range (0.0f, lowCutMax,
            [] (float, float, float p)
            {
                if (p < lowCutOffZone)
                    return 0.0f;

                const auto t = (p - lowCutOffZone) / (1.0f - lowCutOffZone);
                return juce::jlimit (lowCutMin, lowCutMax, lowCutMin * std::pow (lowCutMax / lowCutMin, t));
            },
            [] (float, float, float v)
            {
                if (v < lowCutMin)
                    return 0.0f;

                const auto t = std::log (juce::jmin (v, lowCutMax) / lowCutMin) / std::log (lowCutMax / lowCutMin);
                return juce::jlimit (0.0f, 1.0f, lowCutOffZone + (1.0f - lowCutOffZone) * t);
            },
            [] (float, float, float v)
            {
                if (v < lowCutMin * 0.5f)
                    return 0.0f;

                return juce::jlimit (lowCutMin, lowCutMax, v);
            });
    }

    Range makeBreatheRange()
    {
        Range r (50.0f, 1100.0f);
        r.setSkewForCentre (250.0f);
        return r;
    }

    juce::String signedDb (float v)
    {
        if (std::abs (v) < 0.05f)
            return "0.0 dB";

        return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
    }

    std::unique_ptr<juce::AudioParameterFloat> makeFloat (const char* id, const juce::String& name,
                                                          Range range, float defaultValue, Attr attr)
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, versionHint },
                                                            name, range, defaultValue, attr);
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (makeFloat (ID::crush, "Crush", Range (0.0f, 10.0f), 6.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); })));

    layout.add (makeFloat (ID::drive, "Drive", Range (0.0f, 100.0f), 35.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })));

    layout.add (makeFloat (ID::tone, "Tone", Range (-6.0f, 6.0f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return signedDb (v); })));

    layout.add (makeFloat (ID::mix, "Mix", Range (0.0f, 100.0f), 100.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })));

    layout.add (makeFloat (ID::breathe, "Breathe", makeBreatheRange(), 120.0f,
        Attr().withStringFromValueFunction ([] (float v, int)
              {
                  return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " ms"
                                     : juce::String (v / 1000.0f, 2) + " s";
              })
              .withValueFromStringFunction ([] (const juce::String& text)
              {
                  const auto t = text.trim().toLowerCase();
                  const auto v = t.getFloatValue();
                  return (t.endsWith ("s") && ! t.endsWith ("ms")) ? v * 1000.0f : v;
              })));

    layout.add (makeFloat (ID::lowcut, "Low Cut", makeLowCutRange(), 60.0f,
        Attr().withStringFromValueFunction ([] (float v, int)
              {
                  return v < lowCutMin ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " Hz";
              })
              .withValueFromStringFunction ([] (const juce::String& text)
              {
                  return text.trim().toLowerCase().startsWith ("off") ? 0.0f : text.getFloatValue();
              })));

    layout.add (makeFloat (ID::output, "Output", Range (-24.0f, 12.0f), 0.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return signedDb (v); })));

    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ID::smash, versionHint },
                                                            "Smash", true));

    return layout;
}
}
