#pragma once

// Factory presets (spec: UI and presets). Starting values, tuned by ear in milestone 6.
// Keep preset names free of artist, band and song names.
namespace ummph
{
struct Preset
{
    const char* name;
    float crush;      // 0 to 10
    float breatheMs;  // 50 to 1100
    float drive;      // percent
    float toneDb;     // -6 to +6
    float lowCutHz;   // 0 = Off
    float mix;        // percent
    bool  smash;
};

inline constexpr Preset factoryPresets[] = {
    //  name               crush  breathe  drive  tone   lowcut  mix    smash
    { "Stairwell",         6.0f,  120.0f,  35.0f,  0.0f, 60.0f, 100.0f, true  },   // room mic, the default
    { "Levee Lean",        8.0f,   80.0f,  45.0f, -2.0f, 60.0f, 100.0f, true  },   // room mic, maximum breathing
    { "Parallel Smash",    8.0f,  100.0f,  50.0f,  1.0f, 80.0f,  30.0f, true  },   // drum bus, under the close mics
    { "Gentle Room",       3.0f,  400.0f,  15.0f,  0.0f, 60.0f, 100.0f, false },   // room mic, subtle
    { "Full Frudge",      10.0f,   60.0f,  80.0f, -3.0f, 40.0f, 100.0f, true  },   // over the top
};

inline constexpr int numFactoryPresets = (int) (sizeof (factoryPresets) / sizeof (factoryPresets[0]));
}
