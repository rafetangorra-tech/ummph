# Ummph by Joe2Pro

A free plugin for drum room mics. Put it on your room track and it gives you the crushed, breathing room sound of early-70s rock records: every hit gets clamped hard, then the room swells back up before the next one, with some grit on top.

**[Download it and see how it works at rafetangorra-tech.github.io/ummph](https://rafetangorra-tech.github.io/ummph/)**

![The Ummph plugin window](docs/ummph.png)

Ummph is inspired by the sound of a far room mic run through a very fast, very hard limiter. It is not an emulation of any one piece of gear.

## What you need

- A Mac running macOS 12 or newer (Apple silicon or Intel).
- A DAW that loads Audio Units or VST3 plugins: Logic Pro, GarageBand, Ableton Live, Reaper, Studio One, Cubase, FL Studio, Bitwig and others.
- A drum recording with a room mic. Ummph squashes the room you recorded; it can't add one that isn't there.

Not supported yet: Windows, and Pro Tools (which needs a different plugin format).

## Install

1. Download `Ummph-1.0.0-macOS.pkg` from the [latest release](https://github.com/rafetangorra-tech/ummph/releases/latest).
2. Quit your DAW.
3. Double-click the download and follow the installer. It asks for your Mac password because plugins live in the system Library.
4. Open your DAW. Most DAWs find the plugin on their own the next time they start.

The installer puts three things on your Mac:

| What | Where |
|---|---|
| Audio Unit (Logic Pro, GarageBand, Ableton Live and others) | `/Library/Audio/Plug-Ins/Components/Ummph.component` |
| VST3 (Ableton Live, Reaper, Studio One, Cubase, FL Studio, Bitwig and others) | `/Library/Audio/Plug-Ins/VST3/Ummph.vst3` |
| Five presets for Logic Pro and GarageBand | `/Library/Audio/Presets/Joe2Pro/Ummph/` |

To remove Ummph, delete those three items.

## Find it in your DAW

Ummph is listed under the maker name **Joe2Pro**. It has been used and tuned by ear in Logic Pro. In other DAWs it passes the standard plugin validation tools (Apple's auval, and pluginval at strictness 5), but hasn't been tried by hand, so tell us if something looks off.

| DAW | Where to look |
|---|---|
| Logic Pro | On the channel strip, click an empty Audio FX slot, then Audio Units > Joe2Pro > Ummph |
| GarageBand | Turn on Audio Units in GarageBand > Settings > Audio/MIDI. Then select the track, open Smart Controls, click an empty slot under Plug-ins, and choose Audio Units > Joe2Pro > Ummph |
| Ableton Live | Browser > Plug-Ins, under Audio Units or VST3 > Joe2Pro. If it's missing, turn on Audio Units or VST3 in Settings > Plug-Ins and click Rescan |
| Reaper | Open the FX browser on a track and type "Ummph". If it's missing, rescan in Settings (Preferences) > Plug-ins > VST |
| Studio One, Cubase, Bitwig | Search the plugin browser for "Ummph" |
| FL Studio | Run "Find installed plugins" in the Plugin Manager, then search for "Ummph" |

If it doesn't show up, see [Troubleshooting](#troubleshooting).

## Quick start

1. Put Ummph on your room mic track (mono or stereo), as the first plugin.
2. Press play. It opens on the **Stairwell** preset, which already sounds crushed.
3. Turn **Crush** until the GR meter swings about 10 to 20 dB on each hit.
4. Set **Breathe** so the room swells back up just before the next hit.
5. Use **Output** to match the level with the plugin bypassed, then decide if you like it.

## The controls

Four big knobs do most of the work. Drag a knob up or down to turn it; its label shows the value while you drag. Double-click a knob to put it back to its default.

| Control | Range | Default | What it does |
|---|---|---|---|
| **Crush** | 0 to 10 | 6 | How hard it squashes. Higher lowers the threshold and adds make-up gain, so it gets squashier, not just louder |
| **Drive** | 0 to 100% | 35% | Grit after the squash. Low settings thicken; high settings get dirty |
| **Tone** | Dark to Bright (−6 to +6 dB) | 0 dB | A tilt around 800 Hz. Dark cuts highs and lifts lows; bright does the reverse |
| **Mix** | 0 to 100% | 100% | Blend of crushed and untouched signal |
| **Breathe** | 50 ms to 1.1 s | 120 ms | How fast the room comes back after a hit. Short pumps and breathes; long is smoother and steadier |
| **Low Cut** | Off, 20 to 300 Hz | 60 Hz | Removes boom before the squash, so the kick doesn't drive everything or turn to mud |
| **Output** | −24 to +12 dB | 0 dB | Final level |
| **Smash** | Off / On | On | On is the over-the-top mode: a harder clamp, a short bite of transient before it grabs, and more grit as it squashes. Off is a clean, fast limiter |

The two meters:

- **GR** shows how much the hits are being squashed, from 0 to 30 dB. Each tick is 6 dB.
- **OUT** shows the output level, from −24 to +6 dBFS. The fifth tick is 0 dBFS, and the bar turns amber above it.

## Presets

| Preset | Use it on | What it is |
|---|---|---|
| **Stairwell** | Room mic | The default: crushed and breathing |
| **Levee Lean** | Room mic | More squash, faster recovery, a bit darker. Maximum breathing |
| **Parallel Smash** | Drum bus | Heavy squash blended in at 30% under the close mics |
| **Gentle Room** | Room mic | Subtle: Smash off, slow recovery, light drive |
| **Full Frudge** | Room mic | Too far, on purpose |

In Logic Pro and GarageBand the five presets are in the preset menu at the top of the plugin window. In other DAWs, look in the DAW's own preset or program menu for the plugin. Save your own settings with your DAW's preset menu as you would for any plugin.

## Best practices

**Start with the recording.** Ummph exaggerates whatever the room mic heard. A mic placed well away from the kit, in a room with some life, gives it the most to work with. Tuning, touch and mic placement come first.

**Put it on the room mic, not on everything.** A room track at 100% Mix is what it was made for. On close mics or on the whole mix it mostly makes things smaller.

**Put it first in the chain.** EQ, reverb and delay go after it. A short tape-style echo after Ummph is a classic companion.

**Feed it a healthy level.** Crush works from your track's level, so a quiet recording gets squashed less at the same setting. At the default Crush, hits that peak around −6 dBFS or hotter get the full effect; hits that peak below about −18 dBFS are barely touched. If your room track is quiet, raise its gain before the plugin (clip gain or a gain plugin), or turn Crush up.

**Read the GR meter.** Around 10 to 20 dB on the hits is the crushed-room zone. If the meter sits pinned at 30 dB the whole time, back Crush off: there's nothing left to breathe.

**Set Breathe to the tempo.** The breathing happens when the room has time to swell back before the next hit. Watch the GR meter: it should fall most of the way back between hits. Faster songs want a shorter Breathe; slow, spacious grooves can take a longer one. If the cymbals pump too much, lengthen it.

**Watch the OUT meter.** With Smash on, the first instant of each hit gets through before the clamp, and those peaks can come out louder than they went in. If the OUT bar turns amber, turn Output down. Leave a little headroom before anything that clips.

**Compare at matched loudness.** Louder always sounds better at first. Use Output so the track is about as loud with Ummph on as with it bypassed, then judge.

**Use Low Cut to control the pumping.** If the kick makes the whole room duck too hard, raise Low Cut to 80 to 120 Hz. For the most explosive low end, lower it or turn it Off.

**Tame the cymbals with Tone.** Crushing a room brings the cymbal wash way up. If it gets harsh, turn Tone toward Dark or lower Mix.

**Go easy on Drive.** Up to about half, it adds grit and the level stays about the same. Past that it gets dirtier and also quieter: roughly 3 dB quieter at 75%, and about 11 dB quieter all the way up. Turn Output up to make up for it when you compare.

**For parallel squash, use Mix.** On a drum bus, set Mix to 20 to 40% so the crushed signal sits under the close mics. The dry signal is kept in time with the crushed one inside the plugin, so blending doesn't cause phasing. You can also put Ummph on a send at 100% Mix.

**Try Smash both ways.** On is the loud, biting, obvious effect. Off is tighter and cleaner, and often right for busier songs.

**It's light on your computer.** One instance uses about 1% of one processor core, so use as many as you like.

## Troubleshooting

**The plugin isn't in my DAW.** Quit and reopen the DAW. If it's still missing, rescan plugins in the DAW's plugin settings. In Logic Pro, open Logic Pro > Settings > Plug-in Manager, find Ummph under Joe2Pro, and choose Reset & Rescan Selection.

**The presets aren't in the menu in Logic.** Close and reopen the plugin window. They are read from `/Library/Audio/Presets/Joe2Pro/Ummph/`.

**It sounds like nothing is happening.** Check that Mix is up, the plugin isn't bypassed, and the GR meter moves. If the meter barely moves, turn Crush up or feed the plugin a louder signal.

**It's distorting badly.** Turn Drive down first, then Crush. Check the OUT meter isn't amber.

**Something else is wrong.** Open an issue on this page (the Issues tab) and say which DAW, which macOS version, and what happened.

## Build it yourself

You need Xcode, CMake and git.

```bash
git clone --recurse-submodules https://github.com/rafetangorra-tech/ummph.git
cd ummph
cmake -B build -G Xcode
cmake --build build --config Release
```

The build copies the Audio Unit and VST3 into your user Library plug-in folders. Check the Audio Unit with `auval -v aufx Ummp J2Pr`, and run the project's own checks with `build/UmmphTests_artefacts/Release/UmmphTests`.

## Licence

Ummph is free software under the [GNU Affero General Public License, version 3](LICENSE). It is built with the [JUCE](https://juce.com) framework, used under the same licence. It comes with no warranty.

The names Ummph and Joe2Pro, and the Joe2Pro logo, belong to Joe2Pro.

Made by [Joe2Pro](https://www.youtube.com/@Joe2ProDrums).
