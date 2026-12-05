# LUMN

A granular instrument by McEastlandAudio, in the same family as HITT, VRTX, TOXN, ELV8 and GLIS. Put it on a MIDI track and play it from your keys. It builds every note from tiny grains, so the same sound can be a clean key, a moving pad or a breathing choir.

![LUMN 0.4 in SIMPLE](docs/screenshots/lumn-simple-tone.png)

## Two engines

- **TONE:** plays the sound like a sampler built from grains. Every key is in tune and at the same level, and FORMANT, FM, UNISON and GRIT shape it into keys, leads and basses.
- **PAD:** the classic grain cloud. GRAIN SIZE, SPEED, JITTER and SHIMMER turn the same sound into pads, washes and textures.

## SIMPLE and FULL

- **SIMPLE:** five big knobs, each moving three controls at once from where the preset set them. The middle is the preset as it is, left takes them down, right takes them up.
  - **COLOUR:** which part of the sound plays, and how bright.
  - **MOTION:** how it drifts and breathes.
  - **THICK:** voices, detune and octave layers.
  - **GRIT** (TONE) or **AIR** (PAD): growl, drive and FM, or shimmer, sheen and breath.
  - **SPACE:** chorus, delay and reverb.
- **FULL:** every control: the engine, ENVELOPE, FILTER (low, band, high or vowel), two LFOs and six MOD rows, GLIDE with POLY, MONO or LEGATO, MPE, four MACROS and the FX.
- **FX row:** eight knobs along the bottom in both views: CUTOFF, RESONANCE, DRIVE, CHORUS, DELAY, REVERB, SHIMMER and WIDTH. They are LUMN's first eight controls, so a Native Instruments S49 (or any controller that follows the plugin) puts them on its eight knobs with no setup.

![LUMN 0.4 in FULL](docs/screenshots/lumn-full-tone.png)

## Sounds

36 built-in sounds, all made by LUMN itself, six in each group:

- **PADS:** Warm Strings, Glass Choir, Analog Haze, Bowed Air, Organ Bloom, Dusk Wash
- **KEYS:** Electric Tines, Felt Piano, Bell Mallet, Pluck Wood, Toy Box, Clav Bite
- **LEADS:** Saw Stack, Reed Lead, Square Glow, Whistle, Brass Bright, Sync Scream
- **BASSES:** Round Sub, Growl Saw, FM Bass, Reese Grit, Wood Bass, Acid Squelch
- **VOCALS:** Sung Ah, Sung Ooh, Whisper Ee, Chant Oh, Talk Box, Breath Choir
- **PULSES:** Gated Chord, Rhythm Noise, Arp Glass, Tick Bells, Stutter Saw, Heart Pulse

**YOUR OWN:** press it or drop a WAV, AIFF, FLAC or MP3 onto the GRAIN CLOUD. LUMN finds the sound's note for you (ROOT AUTO), or set ROOT yourself. The file is saved with your set.

## Presets

96 factory presets, 16 in each group: PADS, KEYS, LEADS, BASSES, VOCALS and PULSES. Each one is levelled so you can flick through them without jumping in volume. Save your own with SAVE, press **DICE** for a fresh take inside the same group, use four snapshots A to D, and UNDO and REDO.

## Playing it

- **KEYS:** up to 16 notes, the ENVELOPE, sustain pedal, pitch bend up to 24 semitones, and **MPE** for controllers like a Seaboard or a Push 3. C3 plays the sound at its own pitch.
- **KEYBOARD:** drops down a five-octave keyboard to play with the mouse.
- **GRAIN CLOUD:** shows the sound and every grain as it plays. SPECTRUM shows what comes out instead.
- **MACROS:** four knobs that each turn up to eight others. Right-click any knob and pick **Assign to Macro**.
- **MIDI learn:** press **MIDI** at the top, touch a control, then turn a knob, fader or button. Or right-click any control and pick **MIDI Learn**.
- **DRAG:** drag what LUMN just played into your DAW as a WAV.
- **Recording moves:** knobs you turn on LUMN or your controller are written as automation while you record.
- **About:** click the LUMN logo for the version and quick tips.

![The keyboard and the MOD rows](docs/screenshots/lumn-full-keyboard-mod.png)

VST3 and standalone on Mac and Windows, Audio Unit on Mac. LUMN 0.4 is an instrument only. Sets made with the LUMN effect or LUMN Instrument from 0.3 open with that plugin missing.

## Building

Needs CMake 3.22+ and a C++20 compiler. JUCE 8.0.10 is downloaded automatically (or pass `-DJUCE_SOURCE_DIR=/path/to/JUCE`).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Tests:

- `LumnDspTests`: the TONE and PAD engines, the built-in sounds, every note in tune and at an even level, the envelope, filter, LFOs and MOD rows, glide, MPE and every block size.
- `LumnStateTests`: the processor and its screen: every built-in in both engines, your own sound with ROOT AUTO, all 96 presets and DICE, SIMPLE knobs and macros, MIDI learn, DRAG, moves recorded from a controller and the window in both views.
- `LumnHostTest path/to/LUMN.vst3`: loads the VST3 the way a DAW does, plays notes through it at several block sizes, automates it, plays every preset and a sound file, saves and reloads it, and opens the screen.
- `LumnRender outdir "Preset A,Preset B" name`: renders a short phrase per group to a 24-bit WAV and prints its level. `ALL` renders every preset; `SCALE:<preset>` prints the level of each note.

Installers are built on GitHub Actions: every push runs the Linux build and tests; press **Run workflow** on the Actions tab for the Mac .pkg and Windows .exe. See INSTALL.md for installing.
