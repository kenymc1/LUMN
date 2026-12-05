#pragma once
// LUMN - the built-in sounds. Every one is made here, in code, when you pick it, so they are LUMN's own
// and need no files. 36 sounds in six groups (PADS, KEYS, LEADS, BASSES, VOCALS, PULSES), each 4 seconds
// and each changing over its length, so POSITION and SCAN find a different colour along it.
#include "Engine.h"

namespace lumn
{
constexpr int kNumBuiltins = 36;
constexpr int kBuiltinsPerGroup = 6;

inline const char* builtinName (int i)
{
    static const char* k[] = {
        "Warm Strings", "Glass Choir", "Analog Haze", "Bowed Air", "Organ Bloom", "Dusk Wash",
        "Electric Tines", "Felt Piano", "Bell Mallet", "Pluck Wood", "Toy Box", "Clav Bite",
        "Saw Stack", "Reed Lead", "Square Glow", "Whistle", "Brass Bright", "Sync Scream",
        "Round Sub", "Growl Saw", "FM Bass", "Reese Grit", "Wood Bass", "Acid Squelch",
        "Sung Ah", "Sung Ooh", "Whisper Ee", "Chant Oh", "Talk Box", "Breath Choir",
        "Gated Chord", "Rhythm Noise", "Arp Glass", "Tick Bells", "Stutter Saw", "Heart Pulse" };
    return k[juce::jlimit (0, kNumBuiltins - 1, i)];
}

inline const char* builtinLine (int i)
{
    static const char* k[] = {
        "a string section that opens up", "glass and voices together", "two old synths, drifting", "breath through tuned pipes", "an organ that grows", "a dark wash that brightens",
        "electric piano tines", "soft felt piano", "struck bars that ring", "a plucked wooden string", "a little music box", "a funky clav",
        "three saws, bright", "a woody reed", "a soft square lead", "a breathy whistle", "brass that swells", "a sync lead that screams",
        "deep round low end", "a saw bass that growls", "a punchy FM bass", "two saws beating", "a plucked upright", "a squelchy acid line",
        "a sung ah", "a sung ooh", "a whispered ee", "a low chant", "vowels that talk", "a breathy choir",
        "a chord chopped in eighths", "pitched noise in sixteenths", "a glass arpeggio", "bells on the eighths", "a chopped saw", "a heartbeat thump" };
    return k[juce::jlimit (0, kNumBuiltins - 1, i)];
}

/** The group a built-in belongs to (0 PADS .. 5 PULSES). */
inline int builtinGroup (int i) { return juce::jlimit (0, kNumBuiltins - 1, i) / kBuiltinsPerGroup; }

/** The note each built-in sounds as when read back unchanged (C3 = 60). */
inline float builtinRoot (int i)
{
    const int g = builtinGroup (i);
    if (g == 3) return 48.0f;                       // BASSES sit on C2
    if (i == 27 || i == 35) return 48.0f;           // Chant Oh and Heart Pulse are low too
    if (i == 10 || i == 15) return 72.0f;           // Toy Box and Whistle sit on C4
    return 60.0f;
}

/** Makes built-in sound i at the given sample rate (48 kHz is plenty). Takes a moment, so call it off the audio thread. */
std::shared_ptr<SampleData> makeBuiltin (int i, double sampleRate = 48000.0);

/** Fills a sound's overview (the picture on the cloud) and evens its level, the same way a loaded file is. */
void finishSample (SampleData& s);

/** Guesses the note a loaded sound plays (for PAD), from its loudest steady part. Returns -1 if it can't tell. */
float detectRootNote (const SampleData& s);
} // namespace lumn
