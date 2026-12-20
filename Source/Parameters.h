#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Ummph's eight parameters (spec: Controls).
// The IDs below must stay the same forever, or saved Logic projects break.
namespace ummph
{
namespace ID
{
    inline constexpr const char* crush   = "crush";    // 0 to 10
    inline constexpr const char* drive   = "drive";    // 0 to 100 %
    inline constexpr const char* tone    = "tone";     // -6 (dark) to +6 dB (bright)
    inline constexpr const char* mix     = "mix";      // 0 to 100 %
    inline constexpr const char* breathe = "breathe";  // release, 50 to 1100 ms
    inline constexpr const char* lowcut  = "lowcut";   // 0 = Off, else 20 to 300 Hz
    inline constexpr const char* output  = "output";   // -24 to +12 dB
    inline constexpr const char* smash   = "smash";    // off / on
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
}
