// Offline checks for Ummph. Each milestone adds its own.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Presets.h"
#include <iostream>

namespace
{
int failures = 0;
struct Setting { const char* id; float value; };

void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

void setParam (UmmphAudioProcessor& p, const char* id, float realValue)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (realValue));
}

float getParam (UmmphAudioProcessor& p, const char* id)
{
    return p.apvts.getRawParameterValue (id)->load();
}

void testParameters()
{
    std::cout << "Parameters: IDs, ranges, defaults" << std::endl;
    UmmphAudioProcessor p;

    struct Expect { const char* id; float lo, hi, def; };
    const Expect expected[] = {
        { ummph::ID::crush,   0.0f,   10.0f,   6.0f },
        { ummph::ID::drive,   0.0f,   100.0f,  35.0f },
        { ummph::ID::tone,    -6.0f,  6.0f,    0.0f },
        { ummph::ID::mix,     0.0f,   100.0f,  100.0f },
        { ummph::ID::breathe, 50.0f,  1100.0f, 120.0f },
        { ummph::ID::lowcut,  0.0f,   300.0f,  60.0f },
        { ummph::ID::output,  -24.0f, 12.0f,   0.0f },
        { ummph::ID::smash,   0.0f,   1.0f,    1.0f },
    };

    for (const auto& e : expected)
    {
        auto* param = p.apvts.getParameter (e.id);
        check (param != nullptr, juce::String (e.id) + " exists");
        if (param == nullptr) continue;

        const auto range = p.apvts.getParameterRange (e.id);
        check (juce::approximatelyEqual (range.start, e.lo) && juce::approximatelyEqual (range.end, e.hi),
               juce::String (e.id) + " range " + juce::String (range.start) + " to " + juce::String (range.end));
        check (std::abs (getParam (p, e.id) - e.def) < 1.0e-3f,
               juce::String (e.id) + " default " + juce::String (getParam (p, e.id))
                   + " shown as \"" + param->getCurrentValueAsText() + "\"");
    }

    setParam (p, ummph::ID::lowcut, 0.0f);
    check (juce::exactlyEqual (getParam (p, ummph::ID::lowcut), 0.0f)
               && p.apvts.getParameter (ummph::ID::lowcut)->getCurrentValueAsText() == "Off",
           "lowcut stores 0 for Off and shows \"Off\"");
    setParam (p, ummph::ID::lowcut, 20.0f);
    check (std::abs (getParam (p, ummph::ID::lowcut) - 20.0f) < 0.01f, "lowcut lowest setting is 20 Hz");
    setParam (p, ummph::ID::lowcut, 300.0f);
    check (std::abs (getParam (p, ummph::ID::lowcut) - 300.0f) < 0.01f, "lowcut highest setting is 300 Hz");
}

void testStateRoundTrip()
{
    std::cout << "State: save, then restore into a fresh instance" << std::endl;

    const Setting settings[] = {
        { ummph::ID::crush, 8.3f },   { ummph::ID::drive, 71.0f },  { ummph::ID::tone, -2.5f },
        { ummph::ID::mix, 30.0f },    { ummph::ID::breathe, 640.0f }, { ummph::ID::lowcut, 0.0f },
        { ummph::ID::output, -7.5f }, { ummph::ID::smash, 0.0f },
    };

    juce::MemoryBlock saved;
    {
        UmmphAudioProcessor a;
        for (const auto& s : settings) setParam (a, s.id, s.value);
        a.getStateInformation (saved);
    }

    UmmphAudioProcessor b;
    b.setStateInformation (saved.getData(), (int) saved.getSize());

    for (const auto& s : settings)
        check (std::abs (getParam (b, s.id) - s.value) < 1.0e-2f,
               juce::String (s.id) + " restored as " + juce::String (getParam (b, s.id)));

    UmmphAudioProcessor c;
    c.setStateInformation ("garbage", 7);
    check (std::abs (getParam (c, ummph::ID::crush) - 6.0f) < 1.0e-3f, "bad state data is ignored");
}
//==============================================================================
// Audio helpers

float rmsDb (const juce::AudioBuffer<float>& b, int start, int length, int channel = 0)
{
    start = juce::jlimit (0, b.getNumSamples(), start);
    length = juce::jlimit (0, b.getNumSamples() - start, length);
    return juce::Decibels::gainToDecibels (b.getRMSLevel (channel, start, length), -200.0f);
}

float peakDb (const juce::AudioBuffer<float>& b, int start, int length)
{
    start = juce::jlimit (0, b.getNumSamples(), start);
    length = juce::jlimit (0, b.getNumSamples() - start, length);
    return juce::Decibels::gainToDecibels (b.getMagnitude (start, length), -200.0f);
}

// A two-bar "room mic" loop: kick on the beat, snare on the backbeat, a noisy room
// tail under everything. Hits land every half second and peak at peakGain.
juce::AudioBuffer<float> makeDrumLoop (double fs, int channels, double seconds, float peakGain)
{
    const auto n = (int) (fs * seconds);
    juce::AudioBuffer<float> b (channels, n);
    b.clear();
    juce::Random rng (1234);

    const auto hitSpacing = (int) (fs * 0.5);
    auto roomLevel = 0.0f;
    auto roomState = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const auto pos = i % hitSpacing;
        const auto hit = i / hitSpacing;
        const auto t = (float) (pos / fs);
        auto x = 0.0f;

        if (hit % 2 == 0)   // kick: pitch drops from 120 to 50 Hz
        {
            const auto freq = 50.0f + 70.0f * std::exp (-t * 30.0f);
            x = std::sin (juce::MathConstants<float>::twoPi * freq * t) * std::exp (-t * 14.0f);
            x += (rng.nextFloat() * 2.0f - 1.0f) * 0.5f * std::exp (-t * 400.0f);
        }
        else                // snare: noise plus a 190 Hz body
        {
            x = (rng.nextFloat() * 2.0f - 1.0f) * 0.8f * std::exp (-t * 22.0f);
            x += 0.5f * std::sin (juce::MathConstants<float>::twoPi * 190.0f * t) * std::exp (-t * 18.0f);
        }

        // Room: low-passed noise that jumps on each hit and decays over about 0.4 s.
        if (pos == 0) roomLevel = 0.12f;
        roomLevel *= (float) std::exp (-1.0 / (0.4 * fs));
        roomState += 0.15f * ((rng.nextFloat() * 2.0f - 1.0f) - roomState);
        x += roomLevel * roomState * 4.0f;

        for (int ch = 0; ch < channels; ++ch)
            b.setSample (ch, i, x * (ch == 0 ? 1.0f : 0.9f));
    }

    b.applyGain (peakGain / b.getMagnitude (0, n));
    return b;
}

juce::AudioBuffer<float> makeSine (double fs, int channels, double seconds, float freq, float gain)
{
    const auto n = (int) (fs * seconds);
    juce::AudioBuffer<float> b (channels, n);
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < n; ++i)
            b.setSample (ch, i, gain * (float) std::sin (juce::MathConstants<double>::twoPi * freq * i / fs));
    return b;
}

struct Render
{
    juce::AudioBuffer<float> audio;
    float maxGainReductionDb = 0.0f;
    int latency = 0;
};

// Runs the input through a fresh instance of the plugin, block by block.
Render render (const juce::AudioBuffer<float>& input, double fs, int blockSize,
               std::initializer_list<Setting> settings)
{
    UmmphAudioProcessor p;
    const auto set = input.getNumChannels() == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (set);
    layout.outputBuses.add (set);
    const auto layoutOk = p.setBusesLayout (layout);
    jassertquiet (layoutOk);

    for (const auto& s : settings) setParam (p, s.id, s.value);

    p.setRateAndBufferSizeDetails (fs, blockSize);
    p.prepareToPlay (fs, blockSize);

    Render r;
    r.audio.makeCopyOf (input);
    r.latency = p.getLatencySamples();
    juce::MidiBuffer midi;

    for (int start = 0; start < input.getNumSamples(); start += blockSize)
    {
        const auto len = juce::jmin (blockSize, input.getNumSamples() - start);
        juce::AudioBuffer<float> block (r.audio.getArrayOfWritePointers(), r.audio.getNumChannels(), start, len);
        p.processBlock (block, midi);
        r.maxGainReductionDb = juce::jmax (r.maxGainReductionDb, p.engine.gainReductionDb.exchange (0.0f));
    }

    p.releaseResources();
    return r;
}

bool allFinite (const juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (ch, i)))
                return false;
    return true;
}

//==============================================================================
void testGainComputer()
{
    std::cout << "Gain computer: threshold, ratio 20, knee, Smash plateau, 30 dB cap" << std::endl;
    using E = ummph::Engine;

    // Crush 6 puts the threshold at -24 dB.
    const auto off = E::staticGainReductionDb (0.0f, -24.0f, E::kneeSmashOffDb, 0.0f);
    const auto on  = E::staticGainReductionDb (0.0f, -24.0f, E::kneeSmashOnDb, E::plateauDbPerDb);
    check (std::abs (off - 22.8f) < 0.01f, "Smash off, 0 dB in, T -24: reduction " + juce::String (off, 2) + " dB (20:1 gives 22.80)");
    check (std::abs (on - 25.2f) < 0.01f,  "Smash on adds the plateau: " + juce::String (on, 2) + " dB (22.80 + 0.15 x 16)");
    check (juce::exactlyEqual (E::staticGainReductionDb (-40.0f, -24.0f, E::kneeSmashOffDb, 0.0f), 0.0f), "below the knee: no reduction");
    check (std::abs (E::staticGainReductionDb (-24.0f, -24.0f, 6.0f, 0.0f) - 0.95f * 9.0f / 12.0f) < 1.0e-4f, "at the threshold: half-knee value");
    check (juce::exactlyEqual (E::staticGainReductionDb (20.0f, -40.0f, E::kneeSmashOnDb, E::plateauDbPerDb), 30.0f), "reduction is capped at 30 dB");
}

void testCompressor()
{
    std::cout << "Compressor on a drum loop (48 kHz, stereo, hits at 0 dBFS)" << std::endl;
    const auto fs = 48000.0;
    const auto loop = makeDrumLoop (fs, 2, 4.0, 1.0f);
    const auto hit = (int) (fs * 0.5);
    using namespace ummph;

    // Crush
    const auto c0  = render (loop, fs, 256, { { ID::crush, 0.0f },  { ID::drive, 0.0f }, { ID::smash, 0.0f } });
    const auto c10 = render (loop, fs, 256, { { ID::crush, 10.0f }, { ID::drive, 0.0f }, { ID::smash, 0.0f } });
    check (c0.maxGainReductionDb < 3.0f,   "Crush 0: gain reduction peaks at " + juce::String (c0.maxGainReductionDb, 1) + " dB");
    check (c10.maxGainReductionDb > 25.0f, "Crush 10: gain reduction peaks at " + juce::String (c10.maxGainReductionDb, 1) + " dB");
    check (allFinite (c10.audio), "Crush 10: output is finite (no NaN or infinity)");

    // Breathe: how far the room tail comes back up between hits (250 to 450 ms after a hit).
    auto tailDb = [&] (const Render& r) { return rmsDb (r.audio, 4 * hit + (int) (fs * 0.25), (int) (fs * 0.2)); };
    const auto fast = render (loop, fs, 256, { { ID::crush, 8.0f }, { ID::drive, 0.0f }, { ID::breathe, 50.0f } });
    const auto slow = render (loop, fs, 256, { { ID::crush, 8.0f }, { ID::drive, 0.0f }, { ID::breathe, 1100.0f } });
    check (tailDb (fast) - tailDb (slow) > 3.0f,
           "Breathe 50 ms lifts the room tail " + juce::String (tailDb (fast) - tailDb (slow), 1) + " dB more than 1.1 s");

    // Smash: slower attack lets more of the transient through, and the plateau clamps harder.
    auto biteDb = [&] (const Render& r) { return peakDb (r.audio, 4 * hit, (int) (fs * 0.003)); };
    const auto sOff = render (loop, fs, 256, { { ID::crush, 8.0f }, { ID::drive, 0.0f }, { ID::smash, 0.0f } });
    const auto sOn  = render (loop, fs, 256, { { ID::crush, 8.0f }, { ID::drive, 0.0f }, { ID::smash, 1.0f } });
    check (biteDb (sOn) - biteDb (sOff) > 1.0f,
           "Smash on: transient bite is " + juce::String (biteDb (sOn) - biteDb (sOff), 1) + " dB louder than off");
    // Depth: on short hits the slower Smash attack never reaches full depth, so measure
    // on a held 1 kHz tone at 0 dBFS, at Crush 5 (at Crush 8 both modes hit the 30 dB cap).
    const auto held = makeSine (fs, 2, 1.0, 1000.0f, 1.0f);
    const auto dOff = render (held, fs, 256, { { ID::crush, 5.0f }, { ID::drive, 0.0f }, { ID::smash, 0.0f } });
    const auto dOn  = render (held, fs, 256, { { ID::crush, 5.0f }, { ID::drive, 0.0f }, { ID::smash, 1.0f } });
    check (dOn.maxGainReductionDb - dOff.maxGainReductionDb > 1.0f,
           "Smash on: a held tone is clamped " + juce::String (dOn.maxGainReductionDb - dOff.maxGainReductionDb, 1)
               + " dB deeper than off (" + juce::String (dOn.maxGainReductionDb, 1) + " vs " + juce::String (dOff.maxGainReductionDb, 1) + ")");
}

void testLowCut()
{
    std::cout << "Low Cut: 40 Hz tone at -20 dBFS, no compression" << std::endl;
    const auto fs = 48000.0;
    const auto tone = makeSine (fs, 1, 2.0, 40.0f, 0.1f);
    const auto half = (int) fs;
    using namespace ummph;

    const auto inDb = rmsDb (tone, half, half);
    const auto off  = render (tone, fs, 128, { { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::lowcut, 0.0f } });
    const auto hi   = render (tone, fs, 128, { { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::lowcut, 300.0f } });
    const auto at40 = render (tone, fs, 128, { { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::lowcut, 40.0f } });

    check (std::abs (rmsDb (off.audio, half, half) - inDb) < 0.5f,
           "Off: level change " + juce::String (rmsDb (off.audio, half, half) - inDb, 2) + " dB");
    check (rmsDb (hi.audio, half, half) - inDb < -30.0f,
           "300 Hz: 40 Hz is cut by " + juce::String (inDb - rmsDb (hi.audio, half, half), 1) + " dB (12 dB/oct)");
    check (std::abs (rmsDb (at40.audio, half, half) - inDb + 3.0f) < 0.6f,
           "40 Hz: the cutoff itself is " + juce::String (rmsDb (at40.audio, half, half) - inDb, 2) + " dB (Butterworth -3)");
}
//==============================================================================
// Level of one frequency in a buffer, in dB (Goertzel).
float toneLevelDb (const juce::AudioBuffer<float>& b, double fs, double freq, int start, int length)
{
    const auto w = juce::MathConstants<double>::twoPi * freq / fs;
    const auto c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    const auto* d = b.getReadPointer (0);

    for (int i = 0; i < length; ++i)
    {
        const auto window = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / (length - 1));
        const auto s0 = window * d[start + i] + c * s1 - s2;
        s2 = s1; s1 = s0;
    }

    const auto power = s1 * s1 + s2 * s2 - c * s1 * s2;
    return (float) (10.0 * std::log10 (juce::jmax (1.0e-30, power)) - 20.0 * std::log10 (length / 4.0));
}

// Residual of (output - input delayed by the latency), relative to the input, in dB.
float nullResidualDb (const juce::AudioBuffer<float>& input, const Render& r)
{
    double err = 0.0, ref = 0.0;

    for (int ch = 0; ch < input.getNumChannels(); ++ch)
        for (int i = r.latency; i < input.getNumSamples(); ++i)
        {
            const auto in = (double) input.getSample (ch, i - r.latency);
            err += juce::square ((double) r.audio.getSample (ch, i) - in);
            ref += in * in;
        }

    return (float) (10.0 * std::log10 (juce::jmax (1.0e-30, err) / juce::jmax (1.0e-30, ref)));
}

void testNullAndLatency()
{
    std::cout << "Null test: Mix 0% against the input delayed by the reported latency" << std::endl;
    using namespace ummph;

    for (auto fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (auto channels : { 1, 2 })
        {
            const auto loop = makeDrumLoop (fs, channels, 2.0, 1.0f);
            const auto r = render (loop, fs, 256, { { ID::mix, 0.0f }, { ID::crush, 10.0f }, { ID::drive, 100.0f } });
            const auto residual = nullResidualDb (loop, r);
            check (residual < -90.0f && r.latency > 0,
                   juce::String (fs / 1000.0, 1) + " kHz " + (channels == 1 ? "mono" : "stereo") + ": latency "
                       + juce::String (r.latency) + " samples, residual "
                       + (residual < -250.0f ? juce::String ("none (bit-exact)") : juce::String (residual, 1) + " dB"));
        }

    // Wet path alignment: a quiet 2 kHz tone stays in the saturator's linear range, so the
    // wet signal should also line up with the delayed input. (One sample of slip would
    // leave a residual of about -12 dB at 2 kHz.)
    const auto fs = 48000.0;
    const auto quiet = makeSine (fs, 1, 1.0, 2000.0f, 0.01f);
    const auto wet = render (quiet, fs, 256, { { ID::mix, 100.0f }, { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::lowcut, 0.0f } });
    check (nullResidualDb (quiet, wet) < -30.0f,
           "wet path lines up with the dry path: residual " + juce::String (nullResidualDb (quiet, wet), 1) + " dB on a quiet 2 kHz tone");
}

void testBypass()
{
    std::cout << "Bypass" << std::endl;
    const auto fs = 48000.0;
    const auto loop = makeDrumLoop (fs, 2, 1.0, 1.0f);

    UmmphAudioProcessor p;
    p.setRateAndBufferSizeDetails (fs, 256);
    p.prepareToPlay (fs, 256);
    Render r;
    r.audio.makeCopyOf (loop);
    r.latency = p.getLatencySamples();
    juce::MidiBuffer midi;

    for (int start = 0; start < loop.getNumSamples(); start += 256)
    {
        juce::AudioBuffer<float> block (r.audio.getArrayOfWritePointers(), 2, start, juce::jmin (256, loop.getNumSamples() - start));
        p.processBlockBypassed (block, midi);
    }

    check (nullResidualDb (loop, r) < -250.0f, "bypassed audio is the input, delayed by the latency, bit-exact");
}

void testToneOutputDrive()
{
    std::cout << "Tone, Output and Drive" << std::endl;
    using namespace ummph;
    const auto fs = 48000.0;
    const auto n = (int) fs;
    const auto half = n / 2;

    auto level = [&] (float freq, std::initializer_list<Setting> settings)
    {
        const auto in = makeSine (fs, 1, 1.0, freq, 0.01f);
        const auto r = render (in, fs, 256, settings);
        return toneLevelDb (r.audio, fs, freq, half, half);
    };

    const std::initializer_list<Setting> flat   = { { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::lowcut, 0.0f }, { ID::tone, 0.0f } };
    const std::initializer_list<Setting> bright = { { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::lowcut, 0.0f }, { ID::tone, 6.0f } };
    const std::initializer_list<Setting> dark   = { { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::lowcut, 0.0f }, { ID::tone, -6.0f } };

    const auto hiBright = level (8000.0f, bright) - level (8000.0f, flat);
    const auto loBright = level (100.0f, bright)  - level (100.0f, flat);
    const auto hiDark   = level (8000.0f, dark)   - level (8000.0f, flat);
    const auto loDark   = level (100.0f, dark)    - level (100.0f, flat);
    const auto pivot    = level (800.0f, bright)  - level (800.0f, flat);

    check (std::abs (hiBright - 3.0f) < 0.5f && std::abs (loBright + 3.0f) < 0.5f,
           "Tone +6 (bright): 8 kHz " + juce::String (hiBright, 2) + " dB, 100 Hz " + juce::String (loBright, 2) + " dB");
    check (std::abs (hiDark + 3.0f) < 0.5f && std::abs (loDark - 3.0f) < 0.5f,
           "Tone -6 (dark): 8 kHz " + juce::String (hiDark, 2) + " dB, 100 Hz " + juce::String (loDark, 2) + " dB");
    check (std::abs (pivot) < 0.3f, "Tone pivots at 800 Hz: change there is " + juce::String (pivot, 2) + " dB");

    const auto outDown = level (1000.0f, { { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::output, -24.0f } })
                       - level (1000.0f, { { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::output, 0.0f } });
    const auto outUp   = level (1000.0f, { { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::output, 12.0f } })
                       - level (1000.0f, { { ID::crush, 0.0f }, { ID::drive, 0.0f }, { ID::output, 0.0f } });
    check (std::abs (outDown + 24.0f) < 0.05f && std::abs (outUp - 12.0f) < 0.05f,
           "Output: -24 gives " + juce::String (outDown, 2) + " dB, +12 gives " + juce::String (outUp, 2) + " dB");

    // Drive: harmonics of a 1 kHz tone at -12 dBFS, compression out of the way.
    auto harmonics = [&] (float drivePercent)
    {
        const auto in = makeSine (fs, 1, 1.0, 1000.0f, 0.25f);
        const auto r = render (in, fs, 256, { { ID::crush, 0.0f }, { ID::drive, drivePercent }, { ID::smash, 0.0f }, { ID::lowcut, 0.0f } });
        const auto h1 = toneLevelDb (r.audio, fs, 1000.0, half, half);
        return std::pair<float, float> { toneLevelDb (r.audio, fs, 2000.0, half, half) - h1,
                                         toneLevelDb (r.audio, fs, 3000.0, half, half) - h1 };
    };

    const auto clean = harmonics (0.0f);
    const auto mid   = harmonics (35.0f);
    const auto dirty = harmonics (100.0f);
    check (mid.second > clean.second + 6.0f && dirty.second > mid.second,
           "Drive adds grit: 3rd harmonic " + juce::String (clean.second, 1) + " dB at 0%, "
               + juce::String (mid.second, 1) + " dB at 35%, " + juce::String (dirty.second, 1) + " dB at 100%");
    check (mid.first > -40.0f,
           "the bias adds even harmonics: 2nd harmonic " + juce::String (mid.first, 1) + " dB at 35%, "
               + juce::String (dirty.first, 1) + " dB at 100%");

    // Aliasing check: a 15 kHz tone driven hard. Its 3rd harmonic (45 kHz) would fold to 3 kHz without oversampling.
    {
        const auto in = makeSine (fs, 1, 1.0, 15000.0f, 0.5f);
        const auto r = render (in, fs, 256, { { ID::crush, 0.0f }, { ID::drive, 60.0f }, { ID::smash, 0.0f }, { ID::lowcut, 0.0f } });
        const auto alias = toneLevelDb (r.audio, fs, 3000.0, half, half) - toneLevelDb (r.audio, fs, 15000.0, half, half);
        check (alias < -50.0f, "4x oversampling: folded 3rd harmonic of a hot 15 kHz tone is " + juce::String (alias, 1) + " dB");
    }
}

void testRatesAndBuffers()
{
    std::cout << "Sample rates 44.1 to 192 kHz, buffers 32 to 1024, mono and stereo, hits at 0 dBFS" << std::endl;
    using namespace ummph;

    for (auto fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        auto ok = true;
        auto worstPeak = -200.0f;
        auto worstBlockDiff = -300.0f;
        auto worstRateDiff = -300.0f;

        for (auto channels : { 1, 2 })
        {
            const auto loop = makeDrumLoop (fs, channels, 2.0, 1.0f);
            Render reference;

            for (auto block : { 32, 64, 128, 256, 512, 1024 })
            {
                const auto r = render (loop, fs, block, {});
                ok = ok && allFinite (r.audio);
                worstPeak = juce::jmax (worstPeak, peakDb (r.audio, 0, r.audio.getNumSamples()));

                if (block == 32)
                {
                    reference = r;
                    continue;
                }

                // Same audio whatever the buffer size (this is what makes a bounce match playback).
                double err = 0.0, ref = 0.0;
                for (int i = 0; i < loop.getNumSamples(); ++i)
                {
                    err += juce::square ((double) r.audio.getSample (0, i) - reference.audio.getSample (0, i));
                    ref += juce::square ((double) reference.audio.getSample (0, i));
                }
                worstBlockDiff = juce::jmax (worstBlockDiff, (float) (10.0 * std::log10 (juce::jmax (1.0e-30, err) / ref)));
            }
        }

        juce::ignoreUnused (worstRateDiff);
        check (ok && worstPeak < 12.0f && worstBlockDiff < -100.0f,
               juce::String (fs / 1000.0, 1) + " kHz: finite, peak " + juce::String (worstPeak, 1)
                   + " dBFS, buffer sizes differ by "
                   + (worstBlockDiff < -250.0f ? juce::String ("nothing") : juce::String (worstBlockDiff, 1) + " dB"));
    }
}

void testExtremes()
{
    std::cout << "Extremes: full-scale input, everything at maximum, then silence" << std::endl;
    using namespace ummph;
    const auto fs = 48000.0;
    const auto n = (int) (fs * 4.0);

    // Two seconds of full-scale square wave and noise, then two seconds of digital silence.
    juce::AudioBuffer<float> in (2, n);
    in.clear();
    juce::Random rng (7);
    for (int i = 0; i < n / 2; ++i)
    {
        const auto v = (i / 240) % 2 == 0 ? 1.0f : -1.0f;
        in.setSample (0, i, i < n / 4 ? v : rng.nextFloat() * 2.0f - 1.0f);
        in.setSample (1, i, i < n / 4 ? v : rng.nextFloat() * 2.0f - 1.0f);
    }

    const auto r = render (in, fs, 128, { { ID::crush, 10.0f }, { ID::drive, 100.0f }, { ID::tone, 6.0f }, { ID::breathe, 50.0f },
                                          { ID::lowcut, 0.0f }, { ID::output, 12.0f }, { ID::smash, 1.0f } });
    const auto loud = peakDb (r.audio, 0, n / 2);
    const auto tail = peakDb (r.audio, n - (int) fs, (int) fs);
    check (allFinite (r.audio), "output stays finite");
    check (loud < 30.0f, "no runaway: peak " + juce::String (loud, 1) + " dBFS with Output at +12 dB");
    check (tail < -120.0f, "silence in gives silence out: last second peaks at "
                               + (tail < -190.0f ? juce::String ("digital zero") : juce::String (tail, 1) + " dBFS"));

    // A NaN from the host must not poison the plugin for good.
    auto bad = makeDrumLoop (fs, 2, 2.0, 1.0f);
    bad.setSample (0, 1000, std::numeric_limits<float>::quiet_NaN());
    auto recovered = render (bad, fs, 128, {});
    juce::AudioBuffer<float> lastSecond (recovered.audio.getArrayOfWritePointers(), 2, (int) fs, (int) fs);
    check (allFinite (lastSecond) && peakDb (lastSecond, 0, (int) fs) > -40.0f,
           "recovers after a NaN sample from the host (audio is back and finite a second later)");
}

void testAutomationClicks()
{
    std::cout << "Automation: each control jumped across its whole range mid-playback (100 Hz tone)" << std::endl;
    using namespace ummph;
    const auto fs = 48000.0;
    const auto blockSize = 256;
    const auto in = makeSine (fs, 1, 2.0, 100.0f, 0.25f);
    const auto jumpAt = ((int) fs / blockSize) * blockSize;   // a block boundary near 1 s

    struct Jump { const char* id; float from, to; };
    const Jump jumps[] = {
        { ID::crush, 0.0f, 10.0f },    { ID::crush, 10.0f, 0.0f },
        { ID::drive, 0.0f, 100.0f },   { ID::drive, 100.0f, 0.0f },
        { ID::tone, -6.0f, 6.0f },     { ID::mix, 100.0f, 0.0f },     { ID::mix, 0.0f, 100.0f },
        { ID::breathe, 50.0f, 1100.0f }, { ID::lowcut, 0.0f, 300.0f }, { ID::lowcut, 300.0f, 0.0f },
        { ID::output, -24.0f, 12.0f }, { ID::output, 12.0f, -24.0f },
        { ID::smash, 0.0f, 1.0f },     { ID::smash, 1.0f, 0.0f },
    };

    for (const auto& j : jumps)
    {
        UmmphAudioProcessor p;
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::mono());
        layout.outputBuses.add (juce::AudioChannelSet::mono());
        p.setBusesLayout (layout);
        setParam (p, j.id, j.from);
        p.setRateAndBufferSizeDetails (fs, blockSize);
        p.prepareToPlay (fs, blockSize);

        juce::AudioBuffer<float> out;
        out.makeCopyOf (in);
        juce::MidiBuffer midi;

        for (int start = 0; start + blockSize <= in.getNumSamples(); start += blockSize)
        {
            if (start == jumpAt) setParam (p, j.id, j.to);
            juce::AudioBuffer<float> block (out.getArrayOfWritePointers(), 1, start, blockSize);
            p.processBlock (block, midi);
        }

        // A click is a sample-to-sample step far bigger than the signal ever makes on its own.
        auto maxStep = [&] (int start, int length)
        {
            auto m = 0.0f;
            for (int i = start + 1; i < start + length; ++i)
                m = juce::jmax (m, std::abs (out.getSample (0, i) - out.getSample (0, i - 1)));
            return m;
        };

        const auto settled = juce::jmax (maxStep (jumpAt - 9600, 9600), maxStep (jumpAt + 24000, 9600));
        const auto during  = maxStep (jumpAt - 1, 4800);
        const auto ratio = during / juce::jmax (1.0e-9f, settled);
        check (ratio < 4.0f, juce::String (j.id) + " " + juce::String (j.from) + " -> " + juce::String (j.to)
                                 + ": largest step is " + juce::String (ratio, 2) + "x the settled signal's");
    }
}

void reportLevelsAndCpu()
{
    using namespace ummph;
    const auto fs = 48000.0;

    std::cout << "For information (not pass/fail): levels on a room-mic style loop, peaks at 0 dBFS, RMS "
              << juce::String (rmsDb (makeDrumLoop (fs, 2, 8.0, 1.0f), 0, (int) (fs * 8.0)), 1) << " dBFS" << std::endl;

    struct Preset { const char* name; float crush, breathe, drive, tone, lowcut, mix, smash; };
    const Preset presets[] = {
        { "Stairwell (default)", 6, 120, 35, 0, 60, 100, 1 },
        { "Levee Lean",          8, 80,  45, -2, 60, 100, 1 },
        { "Parallel Smash",      8, 100, 50, 1, 80, 30, 1 },
        { "Gentle Room",         3, 400, 15, 0, 60, 100, 0 },
        { "Full Frudge",         10, 60, 80, -3, 40, 100, 1 },
        { "Crush 0, rest default", 0, 120, 35, 0, 60, 100, 1 },
    };

    const auto loop = makeDrumLoop (fs, 2, 8.0, 1.0f);
    const auto n = loop.getNumSamples();

    for (const auto& ps : presets)
    {
        const auto r = render (loop, fs, 256, { { ID::crush, ps.crush }, { ID::breathe, ps.breathe }, { ID::drive, ps.drive },
                                                { ID::tone, ps.tone }, { ID::lowcut, ps.lowcut }, { ID::mix, ps.mix }, { ID::smash, ps.smash } });
        std::cout << "  " << juce::String (ps.name).paddedRight (' ', 24)
                  << "out peak " << juce::String (peakDb (r.audio, n / 2, n / 2), 1).paddedLeft (' ', 6) << " dBFS, RMS "
                  << juce::String (rmsDb (r.audio, n / 2, n / 2), 1).paddedLeft (' ', 6) << " dBFS, max reduction "
                  << juce::String (r.maxGainReductionDb, 1) << " dB" << std::endl;
    }

    // What Drive does to the level, everything else at its default.
    for (auto drive : { 0.0f, 25.0f, 50.0f, 75.0f, 100.0f })
    {
        const auto r = render (loop, fs, 256, { { ID::drive, drive } });
        std::cout << "  " << ("Drive " + juce::String ((int) drive) + " %").paddedRight (' ', 24)
                  << "out peak " << juce::String (peakDb (r.audio, n / 2, n / 2), 1).paddedLeft (' ', 6) << " dBFS, RMS "
                  << juce::String (rmsDb (r.audio, n / 2, n / 2), 1).paddedLeft (' ', 6) << " dBFS" << std::endl;
    }

    // What a quieter recording does to the squash, at the default settings.
    for (auto peak : { 0.0f, -6.0f, -12.0f, -18.0f, -24.0f })
    {
        const auto quiet = makeDrumLoop (fs, 2, 8.0, juce::Decibels::decibelsToGain (peak));
        const auto r = render (quiet, fs, 256, {});
        std::cout << "  " << ("Input peaks " + juce::String ((int) peak) + " dBFS").paddedRight (' ', 24)
                  << "max reduction " << juce::String (r.maxGainReductionDb, 1) << " dB" << std::endl;
    }

    // CPU: one stereo instance, 20 s of audio, 128-sample buffers.
    for (auto rate : { 48000.0, 96000.0 })
    {
        const auto longLoop = makeDrumLoop (rate, 2, 20.0, 1.0f);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto r = render (longLoop, rate, 128, {});
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::cout << "  CPU, one stereo instance at " << rate / 1000.0 << " kHz: " << juce::String (ms / 20000.0 * 100.0, 2)
                  << "% of one core (" << juce::String (20000.0 / ms, 0) << "x faster than real time)" << std::endl;
        juce::ignoreUnused (r);
    }
}
void testPresets()
{
    std::cout << "Factory presets" << std::endl;
    using namespace ummph;
    UmmphAudioProcessor p;

    check (p.getNumPrograms() == 5, "five factory presets");

    const char* names[] = { "Stairwell", "Levee Lean", "Parallel Smash", "Gentle Room", "Full Frudge" };
    for (int i = 0; i < 5; ++i)
        check (p.getProgramName (i) == names[i], "preset " + juce::String (i + 1) + " is \"" + p.getProgramName (i) + "\"");

    // The first preset is the plugin's default settings.
    UmmphAudioProcessor fresh;
    p.setCurrentProgram (0);
    auto same = true;
    for (auto* id : { ID::crush, ID::drive, ID::tone, ID::mix, ID::breathe, ID::lowcut, ID::output, ID::smash })
        same = same && std::abs (getParam (p, id) - getParam (fresh, id)) < 1.0e-3f;
    check (same, "Stairwell matches the default settings");

    p.setCurrentProgram (2);
    check (std::abs (getParam (p, ID::crush) - 8.0f) < 1.0e-3f && std::abs (getParam (p, ID::breathe) - 100.0f) < 0.01f
               && std::abs (getParam (p, ID::drive) - 50.0f) < 1.0e-3f && std::abs (getParam (p, ID::tone) - 1.0f) < 1.0e-3f
               && std::abs (getParam (p, ID::lowcut) - 80.0f) < 0.01f && std::abs (getParam (p, ID::mix) - 30.0f) < 1.0e-3f
               && getParam (p, ID::smash) > 0.5f,
           "Parallel Smash loads Crush 8, Breathe 100 ms, Drive 50%, Tone +1, Low Cut 80 Hz, Mix 30%, Smash on");

    p.setCurrentProgram (3);
    check (getParam (p, ID::smash) < 0.5f && std::abs (getParam (p, ID::breathe) - 400.0f) < 0.01f, "Gentle Room loads Smash off, Breathe 400 ms");

    // The chosen preset survives save and reopen.
    p.setCurrentProgram (4);
    juce::MemoryBlock saved;
    p.getStateInformation (saved);
    UmmphAudioProcessor q;
    q.setStateInformation (saved.getData(), (int) saved.getSize());
    check (q.getCurrentProgram() == 4 && std::abs (getParam (q, ID::crush) - 10.0f) < 1.0e-3f,
           "the chosen preset (Full Frudge) and its settings come back after save and restore");
}

// Draws the plugin window to a PNG at 2x, without needing a screen.
int writeSnapshot (const juce::File& file, const juce::StringArray& args)
{
    UmmphAudioProcessor p;

    for (const auto& a : args)
        if (a.contains ("="))
            if (auto* param = p.apvts.getParameter (a.upToFirstOccurrenceOf ("=", false, false)))
                param->setValueNotifyingHost (param->convertTo0to1 (a.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));

    // Play a drum loop through it so the meters have something to show.
    const auto fs = 48000.0;
    auto loop = makeDrumLoop (fs, 2, 1.02, 0.9f);
    p.setRateAndBufferSizeDetails (fs, 512);
    p.prepareToPlay (fs, 512);
    juce::MidiBuffer midi;

    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());

    for (int start = 0; start + 512 <= loop.getNumSamples(); start += 512)
    {
        juce::AudioBuffer<float> block (loop.getArrayOfWritePointers(), 2, start, 512);
        p.processBlock (block, midi);
    }

    if (auto* e = dynamic_cast<UmmphAudioProcessorEditor*> (editor.get()))
        e->refreshMetersNow();

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), false, 2.0f);
    file.deleteFile();
    juce::FileOutputStream out (file);
    const auto ok = out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out);
    std::cout << (ok ? "wrote " : "could not write ") << file.getFullPathName()
              << " (" << image.getWidth() << " x " << image.getHeight() << ")" << std::endl;
    return ok ? 0 : 1;
}
}

int main (int argc, char* argv[])

{
    juce::ScopedJuceInitialiser_GUI gui;

    const juce::StringArray args (argv + 1, argc - 1);

    if (args.size() >= 2 && args[0] == "--snapshot")
        return writeSnapshot (juce::File::getCurrentWorkingDirectory().getChildFile (args[1]), args);

    testParameters();
    testStateRoundTrip();
    testPresets();
    testGainComputer();
    testCompressor();
    testLowCut();
    testNullAndLatency();
    testBypass();
    testToneOutputDrive();
    testRatesAndBuffers();
    testExtremes();
    testAutomationClicks();
    reportLevelsAndCpu();

    std::cout << (failures == 0 ? "ALL CHECKS PASSED" : "CHECKS FAILED: " + juce::String (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
