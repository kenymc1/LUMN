#pragma once
// LUMN 0.4 - every parameter, its range, default and the plain-language tooltip shown when you hover it.
// One table drives the plugin, the screen, presets, snapshots, macros, MIDI learn and DICE.
#include <array>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace lumn
{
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

// ---- the two engines
enum EngineMode { kTone = 0, kPad = 1 };
inline const std::vector<std::string>& engineModes() { static const std::vector<std::string> t { "Tone", "Pad" }; return t; }

// ---- TONE's scan: how long one trip through the sound takes
inline const std::vector<std::string>& scanRates() { static const std::vector<std::string> t { "Note", "1/4", "1 Bar", "4 Bars" }; return t; }
/** One SCAN trip in quarter notes (NOTE runs once per note instead, see the engine). */
inline double scanQuarters (int i) { static const double q[] = { 0.0, 1.0, 4.0, 16.0 }; return q[std::clamp (i, 0, 3)]; }

// ---- octave layers, shared by both engines
constexpr int kNumOctaves = 5;
inline const char* octaveId (int i) { static const char* k[] = { "oct_dn12", "oct_dn7", "oct_up7", "oct_up12", "oct_up19" }; return k[i]; }
inline float octaveSemis (int i) { static const float k[] = { -12.0f, -7.0f, 7.0f, 12.0f, 19.0f }; return k[i]; }
inline const char* octaveLabel (int i) { static const char* k[] = { "-12", "-7", "+7", "+12", "+19" }; return k[i]; }

enum KeysMode { kPoly = 0, kMono, kLegato };
inline const std::vector<std::string>& keysModes() { static const std::vector<std::string> t { "Poly", "Mono", "Legato" }; return t; }
enum FilterType { kLow = 0, kBand, kHigh, kVowel };
inline const std::vector<std::string>& filterTypes() { static const std::vector<std::string> t { "Low", "Band", "High", "Vowel" }; return t; }
inline const std::vector<std::string>& fmRatios() { static const std::vector<std::string> t { "1:2", "1:1", "3:2", "2:1", "3:1", "4:1" }; return t; }
inline float fmRatioValue (int i) { static const float k[] = { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f }; return k[std::clamp (i, 0, 5)]; }
inline const std::vector<std::string>& delayTimes() { static const std::vector<std::string> t { "1/16", "1/8", "1/8 D", "1/4", "1/4 D" }; return t; }
inline double delayQuarters (int i) { static const double q[] = { 0.25, 0.5, 0.75, 1.0, 1.5 }; return q[std::clamp (i, 0, 4)]; }

constexpr int kNumLfos = 2, kNumMods = 6, kNumMacros = 4, kMacroSlots = 8;
inline const std::vector<std::string>& lfoShapes() { static const std::vector<std::string> t { "Sine", "Triangle", "Saw", "Square", "Random" }; return t; }
inline const std::vector<std::string>& lfoSyncs() { static const std::vector<std::string> t { "Off", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/16" }; return t; }
/** One LFO cycle in quarter notes for a SYNC choice (0 when it runs free). */
inline double lfoSyncQuarters (int i) { static const double q[] = { 0, 16, 8, 4, 2, 1, 0.5, 0.25 }; return q[std::clamp (i, 0, 7)]; }
enum ModSource { kSrcOff = 0, kSrcLfo1, kSrcLfo2, kSrcEnv, kSrcVel, kSrcWheel, kSrcPressure, kSrcSlide, kNumModSources };
inline const std::vector<std::string>& modSources()
{ static const std::vector<std::string> t { "Off", "LFO 1", "LFO 2", "Envelope", "Velocity", "Mod Wheel", "Pressure", "Slide" }; return t; }
enum ModTarget { kDstOff = 0, kDstPosition, kDstScan, kDstFormant, kDstGrain, kDstPadSize, kDstPadSpeed, kDstJitter, kDstPitch,
                 kDstDetune, kDstCutoff, kDstResonance, kDstFm, kDstDrive, kDstChaos, kDstNoise, kDstChorus, kDstDelay,
                 kDstReverb, kDstShimmer, kDstWidth, kDstLevel, kNumModTargets };
inline const std::vector<std::string>& modTargets()
{
    static const std::vector<std::string> t { "Off", "Position", "Scan", "Formant", "Grain", "Pad Size", "Pad Speed", "Jitter", "Pitch",
                                              "Detune", "Cutoff", "Resonance", "FM", "Drive", "Chaos", "Noise", "Chorus", "Delay",
                                              "Reverb", "Shimmer", "Width", "Level" };
    return t;
}
/** The parameter a MOD target moves (empty for Pitch and Level, which the engine moves itself). */
inline const char* modTargetParam (int dst)
{
    static const char* k[] = { "", "position", "scan", "formant", "grain", "pad_size", "pad_speed", "pad_jitter", "",
                               "detune", "cutoff", "resonance", "fm", "drive", "chaos", "noise", "chorus", "delay",
                               "reverb", "shimmer", "width", "" };
    return k[std::clamp (dst, 0, (int) kNumModTargets - 1)];
}
/** Targets that act on the whole sound after the notes are mixed, so per-note sources use the loudest note there. */
inline bool isGlobalTarget (int dst) { return dst == kDstDrive || dst == kDstChorus || dst == kDstDelay || dst == kDstReverb || dst == kDstShimmer || dst == kDstWidth; }
// The MOD rows start with useful routings at 0, so the sound is unchanged until you turn one up.
inline int defaultModSource (int slot) { static const int k[] = { kSrcLfo1, kSrcLfo2, kSrcEnv, kSrcWheel, kSrcVel, kSrcOff }; return k[std::clamp (slot, 0, 5)]; }
inline int defaultModTarget (int slot) { static const int k[] = { kDstPosition, kDstCutoff, kDstFormant, kDstFm, kDstCutoff, kDstOff }; return k[std::clamp (slot, 0, 5)]; }
inline float bendRangeSemis (int i) { static const float k[] = { 2.0f, 7.0f, 12.0f, 24.0f }; return k[std::clamp (i, 0, 3)]; }
inline bool isMacroId (const std::string& id) { return id.size() == 6 && id.compare (0, 5, "macro") == 0; }

// ---- SIMPLE: five big knobs. Each pushes several FULL controls from where they are set, either way.
constexpr int kNumSimple = 5;
inline const char* simpleId (int i) { static const char* k[] = { "simple_colour", "simple_motion", "simple_thick", "simple_grit", "simple_space" }; return k[i]; }
inline bool isSimpleId (const std::string& id) { return id.compare (0, 7, "simple_") == 0; }
/** What each SIMPLE knob moves in an engine: three controls and how far each goes at full turn (in knob travel). */
struct SimpleRoute { const char* param; float depth; const char* label; };
inline const std::array<SimpleRoute, 3>& simpleRoutes (int knob, int engine)
{
    static const std::array<SimpleRoute, 3> tone[kNumSimple] = {
        std::array<SimpleRoute, 3> { { { "position", 0.45f, "POSITION" }, { "formant", 0.30f, "FORMANT" }, { "cutoff", 0.30f, "FILTER" } } },
        std::array<SimpleRoute, 3> { { { "scan", 0.60f, "SCAN" }, { "mod1_amt", 0.35f, "LFO 1" }, { "drift", 0.60f, "DRIFT" } } },
        std::array<SimpleRoute, 3> { { { "unison", 0.70f, "UNISON" }, { "detune", 0.50f, "DETUNE" }, { "layers", 0.60f, "LAYERS" } } },
        std::array<SimpleRoute, 3> { { { "fm", 0.60f, "FM" }, { "drive", 0.55f, "DRIVE" }, { "chaos", 0.45f, "CHAOS" } } },
        std::array<SimpleRoute, 3> { { { "chorus", 0.55f, "CHORUS" }, { "delay", 0.45f, "DELAY" }, { "reverb", 0.55f, "REVERB" } } },
    };
    static const std::array<SimpleRoute, 3> pad[kNumSimple] = {
        std::array<SimpleRoute, 3> { { { "position", 0.45f, "POSITION" }, { "pad_size", 0.40f, "GRAIN SIZE" }, { "cutoff", 0.30f, "FILTER" } } },
        std::array<SimpleRoute, 3> { { { "pad_speed", 0.35f, "SPEED" }, { "mod1_amt", 0.35f, "LFO 1" }, { "pad_jitter", 0.55f, "JITTER" } } },
        std::array<SimpleRoute, 3> { { { "unison", 0.70f, "UNISON" }, { "detune", 0.50f, "DETUNE" }, { "layers", 0.60f, "LAYERS" } } },
        std::array<SimpleRoute, 3> { { { "shimmer", 0.55f, "SHIMMER" }, { "cutoff", 0.30f, "BRIGHT" }, { "noise", 0.40f, "NOISE" } } },
        std::array<SimpleRoute, 3> { { { "chorus", 0.55f, "CHORUS" }, { "delay", 0.45f, "DELAY" }, { "reverb", 0.55f, "REVERB" } } },
    };
    return engine == kPad ? pad[std::clamp (knob, 0, kNumSimple - 1)] : tone[std::clamp (knob, 0, kNumSimple - 1)];
}
inline const char* simpleTitle (int knob, int engine)
{
    static const char* t[] = { "COLOUR", "MOTION", "THICK", "GRIT", "SPACE" };
    return engine == kPad && knob == 3 ? "AIR" : t[std::clamp (knob, 0, kNumSimple - 1)];
}
inline const char* simpleLine (int knob, int engine)
{
    static const char* t[] = { "which part of the sound plays", "how it drifts and breathes", "voices, detune, octaves", "growl, drive and FM", "chorus, delay and bloom" };
    static const char* p[] = { "which part, how smooth", "how it moves and breathes", "voices, detune, octaves", "shimmer, sheen and breath", "chorus, delay and bloom" };
    return engine == kPad ? p[std::clamp (knob, 0, kNumSimple - 1)] : t[std::clamp (knob, 0, kNumSimple - 1)];
}

/** The eight FX knobs. They are the first eight parameters, so a controller that maps those by itself
    (like the Komplete Kontrol S49 in Ableton Live) puts them on its eight knobs. */
inline const char* fxRowId (int i) { static const char* k[] = { "cutoff", "resonance", "drive", "chorus", "delay", "reverb", "shimmer", "width" }; return k[i]; }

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
        auto I = [&] (std::string id, std::string name, int mn, int mx, int df, std::string tip)
        { P p; p.id = id; p.name = name; p.kind = P::Int; p.min = (float) mn; p.max = (float) mx; p.def = (float) df; p.tip = tip; d.push_back (p); };

        // ---- 1 to 8: the FX row
        F ("cutoff", "Cutoff", 20, 20000, 16000, "Hz", "CUTOFF: where the filter starts to cut. Turn it down to darken every note.", 1000);
        F ("resonance", "Resonance", 0, 100, 15, "%", "RESONANCE: a peak at the cutoff. More gives the filter a voice.");
        F ("drive", "Drive", 0, 100, 0, "%", "DRIVE: warms the sound up, then bites. Lifts quiet detail and adds grit.");
        F ("chorus", "Chorus", 0, 100, 0, "%", "CHORUS: a slow shimmering double that widens the sound.");
        F ("delay", "Delay", 0, 100, 0, "%", "DELAY: echoes locked to your tempo, bouncing left and right. More gives more echoes.");
        F ("reverb", "Reverb", 0, 100, 25, "%", "REVERB: a soft hall around every note. More gives a longer, bigger space.");
        F ("shimmer", "Shimmer", 0, 100, 0, "%", "SHIMMER: an octave-up glow that grows inside the reverb.");
        F ("width", "Width", 0, 200, 100, "%", "WIDTH: how wide the sound spreads across the speakers. 0% is mono.");

        // ---- header
        C ("engine", "Engine", engineModes(), 0,
           "ENGINE: TONE plays the sound as a synth, with your note setting the pitch and the sound giving the colour. PAD holds the sound itself, smooth and tuned to your keys.");
        I ("voices", "Voices", 1, 16, 8, "VOICES: how many notes play at once.");
        F ("out_gain", "Output", -24, 12, 0, "dB", "OUTPUT: level coming out of LUMN.");

        // ---- SIMPLE
        for (int k = 0; k < kNumSimple; ++k)
        {
            static const char* names[] = { "Colour", "Motion", "Thick", "Grit", "Space" };
            static const char* tips[] = {
                "COLOUR: which part of the sound plays and how bright. Left is earlier and darker, right is later and brighter. The middle leaves it as set.",
                "MOTION: how much the sound moves as it plays. Turn right for drift and sweep, left to hold it still. The middle leaves it as set.",
                "THICK: stacks more voices, spreads them, and adds the octave layers. The middle leaves it as set.",
                "GRIT in TONE: FM growl, drive and chaos. AIR in PAD: shimmer, sheen and breath. The middle leaves it as set.",
                "SPACE: chorus, delay and reverb together. The middle leaves it as set." };
            F (simpleId (k), std::string ("Simple ") + names[k], -100, 100, 0, "%", tips[k]);
        }

        // ---- TONE
        F ("position", "Position", 0, 100, 30, "%", "POSITION: which part of the sound the grains read. Move it to change the colour.");
        F ("scan", "Scan", 0, 100, 0, "%", "SCAN: how far the read moves through the sound while you play. 0 holds it still.");
        C ("scan_rate", "Scan Rate", scanRates(), 0,
           "SCAN RATE: NOTE moves once through each note. The others go back and forth in time with your song.");
        F ("formant", "Formant", -12, 12, 0, "st", "FORMANT: moves the sound's colour up or down without changing the note. Down is bigger and darker, up is smaller and brighter.");
        F ("grain", "Grain", 1, 6, 2, "cyc", "GRAIN: how long each grain is, in cycles of the note. Short is buzzy and bright, long is smoother and closer to the sound.");

        // ---- PAD
        F ("pad_speed", "Pad Speed", -100, 100, 8, "%", "SPEED: how fast PAD moves through the sound. 0 holds one moment forever, 100% plays it at its own speed, below 0 runs backwards.");
        F ("pad_size", "Pad Grain", 20, 1000, 140, "ms", "SIZE: how long each PAD grain is. Longer is smoother, shorter is more detailed.", 200);
        F ("pad_jitter", "Jitter", 0, 100, 12, "%", "JITTER: how far each PAD grain strays from the read. A little smooths it, a lot blurs it.");
        for (int k = 0; k < kNumOctaves; ++k)
            B (octaveId (k), std::string ("Octave ") + octaveLabel (k), false,
               std::string ("LAYER ") + octaveLabel (k) + ": adds the sound again " + octaveLabel (k) + " semitones away. LAYERS sets how loud.");
        F ("layers", "Layers", 0, 100, 50, "%", "LAYERS: how loud the octave layers are.");

        // ---- VOICES
        I ("unison", "Unison", 1, 7, 1, "UNISON: how many copies of each note play, spread across the speakers.");
        F ("detune", "Detune", 0, 50, 8, "ct", "DETUNE: how far the unison copies are pulled apart. A little is warm, a lot is wide and wild.");
        F ("drift", "Drift", 0, 100, 0, "%", "DRIFT: each voice wanders slowly in pitch, like an old analog synth.");
        F ("glide", "Glide", 0, 2000, 0, "ms", "GLIDE: notes slide into each other. 0 jumps straight to the note.", 200);
        C ("keys_mode", "Keys", keysModes(), 0,
           "KEYS: POLY plays chords. MONO plays one note at a time. LEGATO plays one note and slides between held notes without starting again.");

        // ---- GRIT
        F ("fm", "FM", 0, 100, 0, "%", "FM: shakes the read at a ratio of your note, for growls, bells and metal. Works in TONE.");
        C ("fm_ratio", "FM Ratio", fmRatios(), 3, "RATIO: how fast FM shakes, against your note. 1:1 and 2:1 growl, 3:2 and 3:1 ring like bells.");
        F ("chaos", "Chaos", 0, 100, 0, "%", "CHAOS: loosens each grain's timing, from a breathy rasp to broken and noisy.");
        F ("noise", "Noise", 0, 100, 0, "%", "NOISE: breath under each note, through the filter.");

        // ---- ENVELOPE
        F ("attack", "Attack", 0.001f, 10, 0.005f, "s", "ATTACK: how long a note takes to fade in.", 0.5f);
        F ("decay", "Decay", 0.001f, 10, 0.6f, "s", "DECAY: how long a note takes to fall to SUSTAIN.", 0.5f);
        F ("sustain", "Sustain", 0, 100, 80, "%", "SUSTAIN: the level a held note stays at.");
        F ("release", "Release", 0.005f, 12, 0.4f, "s", "RELEASE: how long a note fades after you let go.", 1.0f);

        // ---- FILTER
        C ("filter_type", "Filter", filterTypes(), 0,
           "FILTER: LOW keeps the lows, BAND keeps a slice, HIGH keeps the highs. VOWEL sings: turn CUTOFF to move from oo to ah to ee.");
        F ("filter_env", "Filter Env", -100, 100, 0, "%", "ENV: how far each note's envelope opens the filter. Below zero closes it.");

        // ---- MOTION
        for (int n = 1; n <= kNumLfos; ++n)
        {
            const auto k = std::to_string (n);
            C ("lfo" + k + "_shape", "LFO " + k + " Shape", lfoShapes(), 0,
               "LFO " + k + " SHAPE: the wave that moves what the MOD rows send it to. RANDOM picks a new level each cycle.");
            F ("lfo" + k + "_rate", "LFO " + k + " Rate", 0.02f, 20, n == 1 ? 0.5f : 0.2f, "Hz",
               "LFO " + k + " RATE: how fast it moves, when SYNC is off.", 1);
            C ("lfo" + k + "_sync", "LFO " + k + " Sync", lfoSyncs(), 0,
               "LFO " + k + " SYNC: locks it to your tempo, from one cycle every 4 bars to one every 1/16. OFF uses RATE.");
        }
        for (int n = 1; n <= kNumMods; ++n)
        {
            const auto k = std::to_string (n);
            C ("mod" + k + "_src", "Mod " + k + " Source", modSources(), defaultModSource (n - 1),
               "MOD " + k + " FROM: what moves it. The LFOs, each note's envelope, velocity, the mod wheel, pressure or slide.");
            C ("mod" + k + "_dst", "Mod " + k + " Target", modTargets(), defaultModTarget (n - 1),
               "MOD " + k + " TO: the setting it moves.");
            F ("mod" + k + "_amt", "Mod " + k + " Amount", -100, 100, 0, "%",
               "MOD " + k + " AMOUNT: how far it moves the setting, either way. At 0 it does nothing.");
        }
        B ("mpe", "MPE", false,
           "MPE: each note gets its own bend, pressure and slide from an MPE controller. Send pressure and slide anywhere from the MOD rows.");
        C ("bend_range", "Bend Range", { "2 st", "7 st", "12 st", "24 st" }, 0,
           "BEND: how far the pitch wheel bends, in semitones. With MPE on, each note's own bend covers 48.");
        for (int n = 1; n <= kNumMacros; ++n)
            F ("macro" + std::to_string (n), "Macro " + std::to_string (n), 0, 100, 0, "%",
               "MACRO " + std::to_string (n) + ": one knob that turns every knob you give it, each by its own amount. Right-click any knob to give it to a macro. At 0 it changes nothing.");
        C ("delay_time", "Delay Time", delayTimes(), 2, "DELAY TIME: how far apart the echoes are, in time with your song.");
        F ("level", "Preset Level", -24, 24, 0, "dB", "PRESET LEVEL: evens out how loud each preset plays. OUTPUT is yours, this belongs to the preset.");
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
    const int i = paramIndex (id);
    return i < 0 ? nullptr : &paramDefs()[(size_t) i];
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

// ---- the sound groups
constexpr int kNumGroups = 6;
inline const char* groupName (int g) { static const char* k[] = { "PADS", "KEYS", "LEADS", "BASSES", "VOCALS", "PULSES" }; return k[std::clamp (g, 0, 5)]; }
inline int groupIndex (const std::string& s)
{
    for (int g = 0; g < kNumGroups; ++g) if (s == groupName (g)) return g;
    return -1;
}
} // namespace lumn
