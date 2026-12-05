#pragma once
// LUMN - the built-in sounds. Every one is made here, in code, when you pick it, so they are LUMN's own
// and need no files. Each is 4 seconds, pitched on C, so C3 on your keys plays it as it is.
#include "Engine.h"

namespace lumn
{
constexpr int kNumBuiltins = 6;
inline const char* builtinName (int i)
{
    static const char* k[] = { "Glass", "Choir", "Strings", "Air", "Keys", "Sub" };
    return k[juce::jlimit (0, kNumBuiltins - 1, i)];
}
inline const char* builtinLine (int i)
{
    static const char* k[] = { "bright bell tones", "soft sung ah", "warm string section", "breath and wind", "electric piano", "deep round low end" };
    return k[juce::jlimit (0, kNumBuiltins - 1, i)];
}

/** Makes built-in sound i at the given sample rate (48 kHz is plenty). Takes a moment, so call it off the audio thread. */
std::shared_ptr<SampleData> makeBuiltin (int i, double sampleRate = 48000.0);

/** Fills a sound's overview (the picture on the cloud) and evens its level, the same way a loaded file is. */
void finishSample (SampleData& s);
} // namespace lumn
