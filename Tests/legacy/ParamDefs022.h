#pragma once
// LUMN - every parameter, its range, default and the plain-language tooltip shown when you hover it.
// One table drives the plugin, the screen, presets and DICE.
#include <array>
#include <string>
#include <vector>
#include <algorithm>

namespace lumn022
{
constexpr int kNumLayers = 4;   // -12, +7, +12, +19
inline const char* layerId (int i) { static const char* k[] = { "layer_dn12", "layer_up7", "layer_up12", "layer_up19" }; return k[i]; }
inline float layerSemis (int i) { static const float k[] = { -12.0f, 7.0f, 12.0f, 19.0f }; return k[i]; }
inline const char* layerLabel (int i) { static const char* k[] = { "-12", "+7", "+12", "+19" }; return k[i]; }

struct ParamDef
{
    enum Kind { Float, Bool, Choice, Int };
    std::string id, name;
    Kind kind = Float;
    float min = 0, max = 1, def = 0, centre = 0;   // centre != 0 gives a skewed knob
    std::string unit;
    std::vector<std::string> choices;
    std::string tip;
};

inline const std::vector<std::string>& scanRates()
{
    static const std::vector<std::string> t { "Hold", "1/4", "1 Bar", "4 Bars", "Free" };
    return t;
}
/** How long one SCAN sweep takes, in quarter notes (Free is in seconds, see the engine). */
inline double scanQuarters (int i)
{
    static const double q[] = { 0.0, 1.0, 4.0, 16.0, 0.0 };
    return q[std::clamp (i, 0, 4)];
}
inline const std::vector<std::string>& snapScales()
{
    static const std::vector<std::string> t { "Off", "Major", "Minor", "Pentatonic", "Octaves" };
    return t;
}
inline int riseBars (int i) { static const int b[] = { 1, 2, 4, 8 }; return b[std::clamp (i, 0, 3)]; }

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        using P = ParamDef;
        std::vector<P> d;
        auto F = [&] (std::string id, std::string name, float mn, float mx, float df, std::string unit, std::string tip, float centre = 0)
        { P p; p.id = id; p.name = name; p.min = mn; p.max = mx; p.def = df; p.unit = unit; p.tip = tip; p.centre = centre; d.push_back (p); };
        auto B = [&] (std::string id, std::string name, bool df, std::string tip)
        { P p; p.id = id; p.name = name; p.kind = P::Bool; p.max = 1; p.def = df ? 1.0f : 0.0f; p.tip = tip; d.push_back (p); };
        auto C = [&] (std::string id, std::string name, std::vector<std::string> ch, int df, std::string tip)
        { P p; p.id = id; p.name = name; p.kind = P::Choice; p.max = (float) ch.size() - 1; p.def = (float) df; p.choices = ch; p.tip = tip; d.push_back (p); };

        // ---- source
        C ("source", "Source", { "Live In", "Sample" }, 0,
           "SOURCE: LIVE IN keeps the last 8 seconds of the track LUMN sits on. SAMPLE plays a sound file you drop onto the cloud.");
        B ("freeze", "Freeze", false,
           "FREEZE: stops listening and keeps what LUMN has heard, so the cloud rings on after the sound stops.");

        // ---- grain
        F ("grain_size", "Size", 10, 1000, 180, "ms", "SIZE: how long each grain lasts. Short is glittery, long is smooth.", 150);
        F ("density", "Density", 1, 100, 24, "/s", "DENSITY: how many grains start each second. More grains make a thicker cloud.", 20);
        F ("spray", "Spray", 0, 2000, 400, "ms", "SPRAY: how far each grain can stray from POSITION. More spray blurs the sound.", 400);
        F ("position", "Position", 0, 100, 70, "%", "POSITION: where in the sound the grains come from. Right is the newest audio.");
        C ("shape", "Shape", { "Soft", "Bell", "Sharp", "Swell" }, 1,
           "SHAPE: how each grain fades. SOFT and BELL are smooth, SHARP plucks, SWELL breathes in.");
        C ("scan", "Scan", scanRates(), 0,
           "SCAN: moves POSITION back and forth through the sound, locked to your tempo. HOLD keeps it still.");

        // ---- pitch
        F ("pitch", "Pitch", -24, 24, 0, "st", "PITCH: tunes the whole cloud up or down in semitones.");
        F ("drift", "Drift", 0, 100, 8, "ct", "DRIFT: detunes each grain a little, for a wide, chorused cloud.");
        F ("reverse", "Reverse", 0, 100, 0, "%", "REVERSE: how many grains play backwards.");
        B ("layer_dn12", "Layer -12", false, "LAYER -12: some grains play an octave down.");
        B ("layer_up7", "Layer +7", false, "LAYER +7: some grains play a fifth up.");
        B ("layer_up12", "Layer +12", false, "LAYER +12: some grains play an octave up.");
        B ("layer_up19", "Layer +19", false, "LAYER +19: some grains play an octave and a fifth up, for sparkle.");
        C ("snap", "Snap", snapScales(), 0,
           "SNAP: keeps PITCH on the notes of a scale, counted from the sound's own note, so turning it stays musical. Notes you play in KEYS mode stay as you play them.");

        // ---- master
        F ("mix", "Mix", 0, 100, 70, "%", "MIX: the cloud against your dry sound.");
        F ("tone", "Tone", -100, 100, 0, "%", "TONE: tilts the cloud darker to the left, brighter to the right.");
        F ("bloom", "Bloom", 0, 100, 35, "%", "BLOOM: a soft space around the cloud. More bloom, longer tail.");
        F ("width", "Width", 0, 200, 120, "%", "WIDTH: how far the grains spread across the speakers.");
        F ("in_gain", "Input", -24, 24, 0, "dB", "INPUT: level going into LUMN.");
        F ("out_gain", "Output", -24, 24, 0, "dB", "OUTPUT: level coming out of LUMN.");

        // ---- rise
        C ("rise_bars", "Rise Bars", { "1", "2", "4", "8" }, 2,
           "RISE OVER: how many bars the rise takes before the drop.");
        B ("rise_go", "Rise Go", false,
           "GO: starts a rise on the next bar. Pitch, density and brightness climb until the drop. Press again to stop it. You can draw it in Ableton too.");

        // ---- keys (added in 0.2.0, kept last so older sessions load as they were)
        B ("keys", "Keys", false,
           "KEYS: your MIDI keys play the cloud. Each note plays it at that note's pitch, and C3 plays it as it is. With KEYS off the cloud plays on its own.");
        F ("release", "Release", 0.02f, 10, 1.5f, "s", "RELEASE: in KEYS mode, how long a note keeps fading after you let go.", 1.5f);

        // ---- play and stop (added in 0.2.1, kept last for the same reason)
        B ("stop", "Stop", false,
           "STOP: fades the cloud and its tail out and keeps it quiet. Press PLAY to start it again. Your dry sound still passes.");
        B ("follow", "Follow", true,
           "FOLLOW: the cloud plays while your DAW plays and fades out when you press stop there. Turn it off to keep the cloud going with the DAW stopped. In KEYS mode your notes decide.");

        // The eight that matter most come first, so a controller that maps the first eight parameters by itself
        // (like the Komplete Kontrol S49 in Ableton Live) puts them on its eight knobs. The order is only for hosts:
        // sessions, presets, snapshots and MIDI learn find every parameter by its name, so moving them breaks nothing.
        static const char* const firstEight[] = { "grain_size", "density", "spray", "position", "pitch", "tone", "bloom", "mix" };
        auto rank = [] (const P& p)
        {
            for (int i = 0; i < 8; ++i) if (p.id == firstEight[i]) return i;
            return 8;
        };
        std::stable_sort (d.begin(), d.end(), [&] (const P& a, const P& b) { return rank (a) < rank (b); });
        return d;
    }();
    return defs;
}

inline int paramIndex (const std::string& id)
{
    const auto& d = paramDefs();
    for (size_t i = 0; i < d.size(); ++i) if (d[i].id == id) return (int) i;
    return -1;
}

inline const ParamDef* findDef (const std::string& id)
{
    for (auto& p : paramDefs()) if (p.id == id) return &p;
    return nullptr;
}

/** The one-tap MOODS. Each sets the cloud for one job; the rest of the settings stay as they are. */
constexpr int kNumMoods = 4;
inline const char* moodName (int m) { static const char* k[] = { "PAD", "RISE", "ATMOS", "SHIMMER" }; return k[m]; }
inline const char* moodLine (int m) { static const char* k[] = { "long, soft, held", "builds to the drop", "wide and moving", "octaves that sparkle" }; return k[m]; }
inline const std::vector<std::pair<std::string, float>>& moodValues (int m)
{
    static const std::vector<std::pair<std::string, float>> v[kNumMoods] = {
        { { "grain_size", 420 }, { "density", 30 }, { "spray", 600 }, { "shape", 0 }, { "scan", 0 }, { "reverse", 15 }, { "drift", 10 },
          { "layer_dn12", 1 }, { "layer_up7", 0 }, { "layer_up12", 0 }, { "layer_up19", 0 }, { "bloom", 55 }, { "tone", -10 },
          { "width", 130 }, { "mix", 80 }, { "release", 3 } },
        { { "grain_size", 120 }, { "density", 40 }, { "spray", 250 }, { "shape", 1 }, { "scan", 1 }, { "reverse", 0 }, { "drift", 6 },
          { "layer_dn12", 0 }, { "layer_up7", 0 }, { "layer_up12", 1 }, { "layer_up19", 0 }, { "bloom", 45 }, { "tone", 20 },
          { "width", 140 }, { "mix", 75 }, { "release", 0.8f } },
        { { "grain_size", 260 }, { "density", 20 }, { "spray", 1500 }, { "shape", 0 }, { "scan", 3 }, { "reverse", 35 }, { "drift", 25 },
          { "layer_dn12", 0 }, { "layer_up7", 1 }, { "layer_up12", 0 }, { "layer_up19", 0 }, { "bloom", 65 }, { "tone", -20 },
          { "width", 180 }, { "mix", 85 }, { "release", 4 } },
        { { "grain_size", 220 }, { "density", 28 }, { "spray", 500 }, { "shape", 1 }, { "scan", 0 }, { "reverse", 10 }, { "drift", 6 },
          { "layer_dn12", 0 }, { "layer_up7", 0 }, { "layer_up12", 1 }, { "layer_up19", 1 }, { "bloom", 75 }, { "tone", 35 },
          { "width", 150 }, { "mix", 75 }, { "release", 3 } },
    };
    return v[std::clamp (m, 0, kNumMoods - 1)];
}
} // namespace lumn022
