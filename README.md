# LUMN

A granular texture engine by McEastlandAudio, in the same family as HITT, CKT and TOXN. Put it on any track and it chops whatever you play into tiny grains, then turns them into pads, risers and atmospheres.

![LUMN](docs/screenshots/lumn-live.png)

- **SOURCE:** LIVE IN grains the last 8 seconds of the track it sits on. SAMPLE grains a sound file: drop a WAV, AIFF, FLAC or OGG onto the GRAIN CLOUD, or press LOAD SOUND. CLEAR (or a right-click on the cloud) unloads it, and UNDO brings it back.
- **STOP and FOLLOW:** at the top of the GRAIN CLOUD. STOP fades the cloud and its tail out and keeps it quiet until you press PLAY. FOLLOW (on by default) plays the cloud only while your DAW plays, so pressing stop in Live stops LUMN too. In KEYS mode your notes decide.
- **GRAIN CLOUD:** shows the sound and every grain as it plays. Hollow dots are grains playing backwards. SPECTRUM shows what comes out of LUMN instead.
- **GRAIN:** SIZE, DENSITY, SPRAY and POSITION, a SHAPE for each grain (soft, bell, sharp or swell) and SCAN, which holds still, walks through the sound in time with your track, or drifts freely.
- **PITCH:** PITCH, DRIFT and REVERSE, plus LAYERS that stack the cloud an octave down, a fifth up, an octave up and an octave and a fifth up. SNAP keeps grains on major, minor or pentatonic steps, or on octaves only.
- **FREEZE:** HOLD catches what is playing and keeps it ringing. With LATCH off it holds only while you press.
- **MASTER:** MIX, TONE (dark to bright), BLOOM (a soft wash behind the grains) and WIDTH.
- **KEYS:** play the cloud from a MIDI keyboard or clip. Each note plays it at its pitch (C3 as it is), up to 8 notes at once, with RELEASE, the sustain pedal and pitch bend.
- **MIDI:** MIDI learn for any keyboard or controller. Press **MIDI** at the top, touch a control, then turn a knob, fader or button on your controller; or right-click any control and pick **MIDI Learn**. The knobs are saved with your set. Controllers that follow the plugin land on the first eight controls: SIZE, DENSITY, SPRAY, POSITION, PITCH, TONE, BLOOM and MIX.
- **About:** click the LUMN logo for the version and quick tips on MIDI controllers. Click anywhere or press Esc to close it.
- **MOOD:** PAD, RISE, ATMOS and SHIMMER set the whole cloud in one tap. **GO** builds a riser over 1, 2, 4 or 8 bars, in time with your track, and lands on the drop.

![MIDI learn](docs/screenshots/lumn-midi-learn.png)

VST3 and standalone on Mac and Windows, Audio Unit on Mac. It's an audio effect, so it goes on audio tracks, returns or after a synth. For KEYS and MIDI learn, send it MIDI from a MIDI track (see INSTALL.md). Every control can be automated.

## Presets, snapshots, undo

24 factory presets in four banks:

- **PADS:** Init, Velvet Hold, Sub Choir, Glass Organ, Warm Blanket, Cathedral, Slow Bloom
- **RISERS:** Up And Over, Short Lift, Long Climb, Tension Swarm, Reverse Suck, Sky Ladder
- **ATMOSPHERES:** Fog Bank, Night Air, Shimmer Field, Underwater, Ghost Room, Weather
- **TEXTURES:** Glitter, Stutter Dust, Tape Smear, Grain Rain, Octave Blur

Save your own with SAVE, press **DICE** for a fresh take on the current sound, use four snapshots A to D, and UNDO and REDO. Presets keep your source, KEYS, input and output levels as they are.

## Building

Needs CMake 3.22+ and a C++20 compiler. JUCE 8.0.10 is downloaded automatically (or pass `-DJUCE_SOURCE_DIR=/path/to/JUCE`).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Tests:

- `LumnDspTests`: the grain engine (grain windows, snap, live and sample clouds, freeze, pitch and reverse, every block size, mono, scan, the riser, and KEYS with release, sustain and voice stealing).
- `LumnHostTest path/to/LUMN.vst3`: loads the VST3 the way a DAW does, plays audio through it at three sample rates, automates it, runs GO with a host clock, plays notes in KEYS mode, plays every preset, saves and reloads it with a sample, and opens the screen.
- `LumnUiPreview path/to/LUMN.vst3 [seconds] [width] ["Param Name=0..1" ...] [view=0..1] [latch=0..1] [sample=file.wav] [notes=1]`: opens the screen with music playing through it.

Installers are built on GitHub Actions: every push runs the Linux build and tests; press **Run workflow** on the Actions tab for the Mac .pkg and Windows .exe. See INSTALL.md for installing.
