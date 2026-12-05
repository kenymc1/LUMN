#pragma once
// LUMN - every parameter, its range, default and the plain-language tooltip shown when you hover it.
// One table drives the plugin, the screen, presets and DICE.
#include <array>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace lumn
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

// ---- 0.3.0
constexpr int kNumLfos = 2, kNumMods = 6, kNumMacros = 4, kMacroSlots = 8;
enum PlayMode { kCloud = 0, kPlay, kLoop, kBounce };
inline const std::vector<std::string>& playModes() { static const std::vector<std::string> t { "Cloud", "Play", "Loop", "Bounce" }; return t; }
inline const std::vector<std::string>& filterTypes() { static const std::vector<std::string> t { "Off", "Low", "Band", "High" }; return t; }
inline const std::vector<std::string>& lfoShapes() { static const std::vector<std::string> t { "Sine", "Triangle", "Saw", "Square", "Random" }; return t; }
inline const std::vector<std::string>& lfoSyncs() { static const std::vector<std::string> t { "Off", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/16" }; return t; }
/** One LFO cycle in quarter notes for a SYNC choice (0 when it runs free). */
inline double lfoSyncQuarters (int i) { static const double q[] = { 0, 16, 8, 4, 2, 1, 0.5, 0.25 }; return q[std::clamp (i, 0, 7)]; }
enum ModSource { kSrcOff = 0, kSrcLfo1, kSrcLfo2, kSrcEnv, kSrcVel, kSrcWheel, kSrcPressure, kSrcSlide, kNumModSources };
inline const std::vector<std::string>& modSources()
{ static const std::vector<std::string> t { "Off", "LFO 1", "LFO 2", "Envelope", "Velocity", "Mod Wheel", "Pressure", "Slide" }; return t; }
enum ModTarget { kDstOff = 0, kDstSize, kDstDensity, kDstSpray, kDstPosition, kDstPitch, kDstDrift, kDstReverse, kDstCutoff,
                 kDstResonance, kDstTone, kDstBloom, kDstWidth, kDstMix, kDstSpeed, kDstLevel, kNumModTargets };
inline const std::vector<std::string>& modTargets()
{
    static const std::vector<std::string> t { "Off", "Size", "Density", "Spray", "Position", "Pitch", "Drift", "Reverse", "Cutoff",
                                              "Resonance", "Tone", "Bloom", "Width", "Mix", "Speed", "Level" };
    return t;
}
/** The parameter a MOD target moves (empty for Pitch and Level, which the engine moves itself). */
inline const char* modTargetParam (int dst)
{
    static const char* k[] = { "", "grain_size", "density", "spray", "position", "", "drift", "reverse", "cutoff",
                               "resonance", "tone", "bloom", "width", "mix", "speed", "" };
    return k[std::clamp (dst, 0, (int) kNumModTargets - 1)];
}
// The MOD rows start with a few useful routings at 0, so the sound is unchanged until you turn one up.
inline int defaultModSource (int slot) { static const int k[] = { kSrcLfo1, kSrcLfo2, kSrcEnv, kSrcWheel, kSrcOff, kSrcOff }; return k[std::clamp (slot, 0, 5)]; }
inline int defaultModTarget (int slot) { static const int k[] = { kDstPosition, kDstCutoff, kDstSize, kDstSpray, kDstOff, kDstOff }; return k[std::clamp (slot, 0, 5)]; }
inline float bendRangeSemis (int i) { static const float k[] = { 2.0f, 7.0f, 12.0f, 24.0f }; return k[std::clamp (i, 0, 3)]; }
inline bool isMacroId (const std::string& id) { return id.size() == 6 && id.compare (0, 5, "macro") == 0; }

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

        // ---- 0.3.0: play modes, envelope, filter, motion, MPE and macros. Kept last, and every default
        // leaves the sound exactly as 0.2.2 made it, so older sets and presets play as they did.
        C ("play_mode", "Play Mode", playModes(), 0,
           "PLAY: how the grains move through the sound. CLOUD hovers at POSITION. PLAY runs through it like a tape. LOOP repeats a part of it. BOUNCE goes back and forth.");
        F ("speed", "Speed", -200, 200, 100, "%", "SPEED: how fast PLAY, LOOP and BOUNCE move through the sound. 100% is real time, below zero runs backwards. It doesn't change the pitch.");
        F ("loop_len", "Loop Length", 2, 100, 25, "%", "LENGTH: how much of the sound LOOP and BOUNCE use, starting at POSITION.");
        F ("attack", "Attack", 0.001f, 10, 0.008f, "s", "ATTACK: in KEYS mode, how long a note takes to fade in.", 0.5f);
        F ("decay", "Decay", 0.001f, 10, 0.5f, "s", "DECAY: in KEYS mode, how long a note takes to fall to SUSTAIN after the attack.", 0.5f);
        F ("sustain", "Sustain", 0, 100, 100, "%", "SUSTAIN: in KEYS mode, the level a held note stays at. At 100% DECAY does nothing.");
        C ("filter_type", "Filter", filterTypes(), 0,
           "FILTER: shapes the cloud. LOW keeps the lows, BAND keeps a slice, HIGH keeps the highs. OFF leaves it as it is.");
        F ("cutoff", "Cutoff", 20, 20000, 1200, "Hz", "CUTOFF: where the filter starts to cut.", 1000);
        F ("resonance", "Resonance", 0, 100, 20, "%", "RESONANCE: a peak at the cutoff. More gives the filter a voice.");
        for (int n = 1; n <= kNumLfos; ++n)
        {
            const auto k = std::to_string (n);
            C ("lfo" + k + "_shape", "LFO " + k + " Shape", lfoShapes(), 0,
               "LFO " + k + " SHAPE: the wave that moves what the MOD rows send it to. RANDOM picks a new level each cycle.");
            F ("lfo" + k + "_rate", "LFO " + k + " Rate", 0.02f, 20, n == 1 ? 1.0f : 0.25f, "Hz",
               "LFO " + k + " RATE: how fast it moves, when SYNC is off.", 1);
            C ("lfo" + k + "_sync", "LFO " + k + " Sync", lfoSyncs(), 0,
               "LFO " + k + " SYNC: locks it to your tempo, from one cycle every 4 bars to one every 1/16. OFF uses RATE.");
        }
        for (int n = 1; n <= kNumMods; ++n)
        {
            const auto k = std::to_string (n);
            C ("mod" + k + "_src", "Mod " + k + " Source", modSources(), defaultModSource (n - 1),
               "MOD " + k + " FROM: what moves it. LFOs, the note's envelope (the input's level with KEYS off), velocity, the mod wheel, pressure or slide.");
            C ("mod" + k + "_dst", "Mod " + k + " Target", modTargets(), defaultModTarget (n - 1),
               "MOD " + k + " TO: the setting it moves.");
            F ("mod" + k + "_amt", "Mod " + k + " Amount", -100, 100, 0, "%",
               "MOD " + k + " AMOUNT: how far it moves the setting, either way. At 0 it does nothing.");
        }
        B ("mpe", "MPE", false,
           "MPE: each note gets its own bend, pressure and slide from an MPE controller. Pressure and slide can then be sent anywhere from the MOD rows.");
        C ("bend_range", "Bend Range", { "2 st", "7 st", "12 st", "24 st" }, 0,
           "BEND: how far the pitch wheel bends, in semitones. With MPE on, each note's own bend covers 48.");
        for (int n = 1; n <= kNumMacros; ++n)
            F ("macro" + std::to_string (n), "Macro " + std::to_string (n), 0, 100, 0, "%",
               "MACRO " + std::to_string (n) + ": one knob that turns every knob you give it, each by its own amount. Right-click any knob to give it to a macro. At 0 it changes nothing.");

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
    static const std::unordered_map<std::string, int> index = []
    {
        std::unordered_map<std::string, int> m;
        const auto& d = paramDefs();
        for (size_t i = 0; i < d.size(); ++i) m[d[i].id] = (int) i;
        return m;
    }();
    const auto it = index.find (id);
    return it == index.end() ? -1 : it->second;
}

inline const ParamDef* findDef (const std::string& id)
{
    for (auto& p : paramDefs()) if (p.id == id) return &p;
    return nullptr;
}

/** A knob's position (0..1) for a plain value, the same way the host's knob maps it (skewed knobs included). */
inline float toNorm (const ParamDef& d, float v)
{
    const float x = std::clamp ((v - d.min) / (d.max - d.min), 0.0f, 1.0f);
    if (d.kind != ParamDef::Float || d.centre <= 0.0f) return x;
    const float skew = std::log (0.5f) / std::log ((d.centre - d.min) / (d.max - d.min));
    return x <= 0.0f ? 0.0f : std::pow (x, skew);
}
inline float fromNorm (const ParamDef& d, float n)
{
    n = std::clamp (n, 0.0f, 1.0f);
    if (d.kind == ParamDef::Float && d.centre > 0.0f && n > 0.0f)
    {
        const float skew = std::log (0.5f) / std::log ((d.centre - d.min) / (d.max - d.min));
        n = std::exp (std::log (n) / skew);
    }
    return d.min + (d.max - d.min) * n;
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
} // namespace lumn
