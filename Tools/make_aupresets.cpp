// Writes Ummph's five factory presets as .aupreset files, so Logic lists them in the
// main preset menu of the plug-in window (it only shows preset files there).
//
// It loads the installed Audio Unit, selects each factory preset in turn, asks the
// Audio Unit for its saved state, and writes that to
//   ~/Library/Audio/Presets/Joe2Pro/Ummph/<preset name>.aupreset
// Then it loads every file back into a fresh instance and prints the settings it restored.
//
// Build and run (from the ummph folder, after building and installing the plugin):
//   clang++ -std=c++17 Tools/make_aupresets.cpp -framework AudioToolbox -framework CoreFoundation -o build/make_aupresets
//   build/make_aupresets

#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
std::string toString (CFStringRef s)
{
    if (s == nullptr) return {};
    char buffer[512] = {};
    CFStringGetCString (s, buffer, sizeof (buffer), kCFStringEncodingUTF8);
    return buffer;
}

AudioUnit openUmmph()
{
    AudioComponentDescription desc {};
    desc.componentType = kAudioUnitType_Effect;   // 'aufx'
    desc.componentSubType = 'Ummp';
    desc.componentManufacturer = 'J2Pr';

    auto component = AudioComponentFindNext (nullptr, &desc);
    if (component == nullptr) { std::fprintf (stderr, "Ummph is not installed as an Audio Unit\n"); return nullptr; }

    AudioUnit unit = nullptr;
    if (AudioComponentInstanceNew (component, &unit) != noErr || unit == nullptr)
    {
        std::fprintf (stderr, "Could not open Ummph\n");
        return nullptr;
    }

    return unit;
}

void close (AudioUnit unit)
{
    if (unit != nullptr) AudioComponentInstanceDispose (unit);
}

// "Crush 6.0, Drive 35 %, ..." as the plugin itself words each value.
std::string describeSettings (AudioUnit unit)
{
    UInt32 size = 0;
    if (AudioUnitGetPropertyInfo (unit, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, &size, nullptr) != noErr)
        return "(no parameters)";

    std::vector<AudioUnitParameterID> ids (size / sizeof (AudioUnitParameterID));
    AudioUnitGetProperty (unit, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, ids.data(), &size);

    std::string out;

    for (auto id : ids)
    {
        AudioUnitParameterInfo info {};
        UInt32 infoSize = sizeof (info);
        AudioUnitGetProperty (unit, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, id, &info, &infoSize);

        AudioUnitParameterValue value = 0;
        AudioUnitGetParameter (unit, id, kAudioUnitScope_Global, 0, &value);

        AudioUnitParameterStringFromValue text { id, &value, nullptr };
        UInt32 textSize = sizeof (text);
        std::string shown;

        if (AudioUnitGetProperty (unit, kAudioUnitProperty_ParameterStringFromValue, kAudioUnitScope_Global, 0, &text, &textSize) == noErr
            && text.outString != nullptr)
        {
            shown = toString (text.outString);
            CFRelease (text.outString);
        }
        else
        {
            shown = std::to_string (value);
        }

        if (! out.empty()) out += ", ";
        out += toString (info.cfNameString) + " " + shown;

        if ((info.flags & kAudioUnitParameterFlag_CFNameRelease) != 0 && info.cfNameString != nullptr)
            CFRelease (info.cfNameString);
    }

    return out;
}

CFURLRef urlFor (const std::string& path)
{
    return CFURLCreateFromFileSystemRepresentation (nullptr, (const UInt8*) path.c_str(), (CFIndex) path.size(), false);
}
}

int main()
{
    const std::string home = getenv ("HOME") != nullptr ? getenv ("HOME") : "";
    const std::string folder = home + "/Library/Audio/Presets/Joe2Pro/Ummph";
    const std::string makeFolder = "mkdir -p \"" + folder + "\"";

    if (home.empty() || std::system (makeFolder.c_str()) != 0)
    {
        std::fprintf (stderr, "Could not create %s\n", folder.c_str());
        return 1;
    }

    auto unit = openUmmph();
    if (unit == nullptr) return 1;

    CFArrayRef presets = nullptr;
    UInt32 size = sizeof (presets);

    if (AudioUnitGetProperty (unit, kAudioUnitProperty_FactoryPresets, kAudioUnitScope_Global, 0, &presets, &size) != noErr || presets == nullptr)
    {
        std::fprintf (stderr, "Ummph reported no factory presets\n");
        close (unit);
        return 1;
    }

    std::vector<std::string> written;
    auto failed = false;

    for (CFIndex i = 0; i < CFArrayGetCount (presets); ++i)
    {
        const auto* preset = (const AUPreset*) CFArrayGetValueAtIndex (presets, i);
        const auto name = toString (preset->presetName);

        // Select the factory preset, then ask the Audio Unit for its whole state.
        if (AudioUnitSetProperty (unit, kAudioUnitProperty_PresentPreset, kAudioUnitScope_Global, 0, preset, sizeof (AUPreset)) != noErr)
        {
            std::fprintf (stderr, "Could not select \"%s\"\n", name.c_str());
            failed = true;
            continue;
        }

        CFPropertyListRef state = nullptr;
        UInt32 stateSize = sizeof (state);

        if (AudioUnitGetProperty (unit, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &state, &stateSize) != noErr || state == nullptr)
        {
            std::fprintf (stderr, "Could not read the state for \"%s\"\n", name.c_str());
            failed = true;
            continue;
        }

        // The file carries the preset's own name.
        auto dict = CFDictionaryCreateMutableCopy (nullptr, 0, (CFDictionaryRef) state);
        CFDictionarySetValue (dict, CFSTR ("name"), preset->presetName);

        const auto path = folder + "/" + name + ".aupreset";
        auto data = CFPropertyListCreateData (nullptr, dict, kCFPropertyListXMLFormat_v1_0, 0, nullptr);
        auto url = urlFor (path);
        auto ok = false;

        if (data != nullptr && url != nullptr)
        {
            if (auto* file = std::fopen (path.c_str(), "wb"))
            {
                ok = std::fwrite (CFDataGetBytePtr (data), 1, (size_t) CFDataGetLength (data), file) == (size_t) CFDataGetLength (data);
                std::fclose (file);
            }
        }

        std::printf ("%s %s\n", ok ? "wrote" : "FAILED", path.c_str());
        if (ok) written.push_back (path); else failed = true;

        if (url != nullptr) CFRelease (url);
        if (data != nullptr) CFRelease (data);
        CFRelease (dict);
        CFRelease (state);
    }

    CFRelease (presets);
    close (unit);

    // Read each file back into a fresh instance, the way a host would.
    std::printf ("\nLoaded back into a fresh instance:\n");

    for (const auto& path : written)
    {
        auto fresh = openUmmph();
        if (fresh == nullptr) return 1;

        auto url = urlFor (path);
        auto stream = CFReadStreamCreateWithFile (nullptr, url);
        CFPropertyListRef plist = nullptr;

        if (stream != nullptr && CFReadStreamOpen (stream))
        {
            plist = CFPropertyListCreateWithStream (nullptr, stream, 0, kCFPropertyListImmutable, nullptr, nullptr);
            CFReadStreamClose (stream);
        }

        const auto loaded = plist != nullptr
            && AudioUnitSetProperty (fresh, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &plist, sizeof (plist)) == noErr;

        const auto file = path.substr (path.find_last_of ('/') + 1);
        std::printf ("  %-26s %s\n", file.c_str(), loaded ? describeSettings (fresh).c_str() : "FAILED TO LOAD");
        if (! loaded) failed = true;

        if (plist != nullptr) CFRelease (plist);
        if (stream != nullptr) CFRelease (stream);
        if (url != nullptr) CFRelease (url);
        close (fresh);
    }

    return failed ? 1 : 0;
}
