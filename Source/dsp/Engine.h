#pragma once
// LUMN 0.4 - the instrument engine: TONE and PAD voices, then DRIVE, CHORUS, DELAY, REVERB with SHIMMER and WIDTH.
// No JUCE GUI code here, so the sound tests can run it on its own.
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "ParamDefs.h"

namespace lumn
{
/** Everything the engine needs from the parameters, in plain units. */
struct EngineParams
{
    int engine = kTone;
    int voices = 8;
    float outDb = 0.0f;
    // TONE
    float position = 0.3f, scan = 0.0f;        // 0..1
    int scanRate = 0;
    float formantSt = 0.0f, grainCycles = 2.0f;
    // PAD
    float padSpeed = 0.08f;                    // -1..1 of real time
    float padSizeMs = 140.0f, padJitter = 0.12f;
    std::array<bool, kNumOctaves> oct {};
    float layers = 0.5f;
    // VOICES
    int unison = 1;
    float detuneCt = 8.0f, drift = 0.0f, glideMs = 0.0f;
    int keysMode = kPoly;
    // GRIT
    float fm = 0.0f, fmRatio = 2.0f, chaos = 0.0f, noise = 0.0f;
    // ENVELOPE
    float attackS = 0.005f, decayS = 0.6f, sustain = 0.8f, releaseS = 0.4f;
    // FILTER
    int filterType = kLow;
    float cutoffHz = 16000.0f, resonance = 0.15f, filterEnv = 0.0f;
    // FX
    float drive = 0.0f, chorus = 0.0f, delay = 0.0f, reverb = 0.25f, shimmer = 0.0f, width = 1.0f;
    int delayTime = 2;
    // MOTION
    struct Lfo { int shape = 0; float rateHz = 1.0f; int sync = 0; };
    std::array<Lfo, kNumLfos> lfo {};
    struct Mod { int src = 0, dst = 0; float amt = 0.0f; };   // amt -1..1
    std::array<Mod, kNumMods> mod {};
    bool mpe = false;
    float bendRange = 2.0f;
    float rootNote = -1.0f;                    // the sound's root for PAD, or -1 for the sound's own
};

struct Transport
{
    bool hasHost = false, playing = false;
    double bpm = 120.0, ppq = 0.0;
    int numerator = 4, denominator = 4;
};

/** The sound LUMN reads, at its own sample rate (the engine allows for it). */
struct SampleData
{
    juce::AudioBuffer<float> audio;   // 2 channels
    double sampleRate = 48000.0;
    juce::String name;
    float rootNote = 60.0f;           // the note it sounds as when played back unchanged (PAD tunes from it)
    std::vector<float> overview;      // peak per bin, kOverviewBins long
};

class Engine
{
public:
    static constexpr int kMaxVoices = 16;
    static constexpr int kMaxStreams = 12;        // unison copies plus octave layers
    static constexpr int kMaxGrainsPerVoice = 128;
    static constexpr int kOverviewBins = 480;
    static constexpr int kShownGrains = 96;

    Engine();
    void prepare (double sampleRate, int maxBlock);
    void reset();
    /** Renders into buffer (cleared first) from the notes in midi. */
    void process (juce::AudioBuffer<float>& buffer, const EngineParams& p, const Transport& t, const juce::MidiBuffer* midi = nullptr);

    /** The sound to read. The engine only reads it; the caller keeps the old one alive until it is safe to free. */
    void setSample (std::shared_ptr<const SampleData> s) { const juce::SpinLock::ScopedLockType l (sampleLock); sample = std::move (s); }
    std::shared_ptr<const SampleData> getSample() const { const juce::SpinLock::ScopedLockType l (sampleLock); return sample; }
    double getSampleRate() const { return sr; }

    // ---- read by the screen
    struct ShownGrain { std::atomic<float> pos { 0 }, amp { 0 }, semis { 0 }, size { 0 }; };
    std::array<ShownGrain, kShownGrains> shown;
    std::atomic<int> numShown { 0 };
    struct ShownVoice { std::atomic<int> note { -1 }; std::atomic<float> level { 0 }, pos { 0 }; };
    std::array<ShownVoice, kMaxVoices> shownVoices;
    std::atomic<float> shownPosition { 0.3f };    // where the read sits with no notes, 0..1 of the sound
    std::atomic<float> shownSpread { 0.0f };      // the read window's half width, 0..1 of the sound
    /** Copies the sound's overview into out; returns the seconds it spans. */
    float copyOverview (std::vector<float>& out) const;
    std::atomic<float> outLevel { 0 };
    std::atomic<float> bpm { 120.0f };
    std::atomic<bool> hostSync { false };
    std::array<std::atomic<int>, kMaxVoices> shownNotes;   // notes held, -1 for none
    std::atomic<int> notesSeen { 0 };
    std::array<std::atomic<float>, kNumLfos> shownLfo;     // each LFO's level now, -1..1
    std::array<std::atomic<float>, kNumMods> shownMod;     // what each MOD row adds now, -1..1
    std::atomic<float> shownEnv { 0 };                    // the loudest note's envelope, 0..1
    std::atomic<int> lastNoteOn { -1 };                   // for the drag-out: the newest note-on, counted in samples since prepare
    juce::int64 getSamplesProcessed() const { return samplesDone; }
    /** Any note still sounding (held, or fading out). */
    bool anyVoiceActive() const { for (auto& v : voices) if (v.active) return true; return false; }

    /** Output samples for the spectrum, mono. */
    juce::AbstractFifo specFifo { 8192 };
    std::vector<float> specData = std::vector<float> (8192);

    static float hann (double x) { return x <= 0.0 || x >= 1.0 ? 0.0f : (float) (0.5 - 0.5 * std::cos (6.283185307179586 * x)); }

private:
    struct Grain
    {
        double src = 0, rate = 1, age = 0, len = 1;   // read index (source samples), step, age and length (output samples)
        double fmDepth = 0, fmStep = 0;               // TONE's FM: read wobble in source samples, and its phase step
        float gl = 1, gr = 1;
        int stream = 0;                               // TONE: the stream that fired it (for its pitch pulse)
        bool old = false;                             // reads the sound that was just replaced
    };
    struct Stream
    {
        double next = 0;                 // samples until the next grain
        float semis = 0, pan = 0.5f;
        float spread = 0.0f;             // unison copies: where it sits in the spread, -1..1
        bool layer = false;              // an octave layer (LAYERS sets its level)
        float driftNow = 0, driftTarget = 0; double driftLeft = 0;
        double amPh = 0, amStep = 0;     // TONE's pitch pulse: a gentle swell once per period, so the note always reads
    };
    struct Voice
    {
        bool active = false, held = false, sustained = false;
        int note = 60, channel = 1;
        float vel = 1.0f;
        juce::uint32 order = 0;
        double freq = 261.6, glideFrom = 0;      // glides from glideFrom toward the note
        double age = 0;                          // seconds since the note started
        int envStage = 0;                        // 0 attack, 1 decay/sustain, 2 release
        float env = 0.0f;
        std::array<Grain, kMaxGrainsPerVoice> grains;
        int nGrains = 0;
        std::array<Stream, kMaxStreams> streams;
        int nStreams = 0, builtUnison = -1, builtOct = -1;
        double padHead = -1.0;                   // PAD: where it reads, in source samples
        float readPos = 0.3f;                    // where it reads now, 0..1 (for the screen)
        std::array<float, 2> ic1 {}, ic2 {}, jc1 {}, jc2 {};   // two TPT state variable filters (the vowel's two formants)
        float dcxL = 0, dcxR = 0, dcyL = 0, dcyR = 0;
        juce::uint32 noiseSeed = 1;
        float level = 0.0f;
    };

    void handleMidi (const juce::MidiMessage& m, const EngineParams& p);
    void noteOn (int note, float vel, int channel, const EngineParams& p);
    void noteOff (int note, int channel, const EngineParams& p);
    void startVoice (Voice& v, int note, float vel, int channel, const EngineParams& p, bool retrigger);
    void releaseAll (bool sustainOnly);
    void updateLfos (const EngineParams& p, const Transport& t, int offset, int count);
    void renderVoice (Voice& v, const EngineParams& base, const std::array<float, kNumModTargets>& globalOff,
                      const SampleData* smp, const SampleData* old, float* L, float* R, int n, float scanTri);
    void buildStreams (Voice& v, const EngineParams& p) const;
    float voiceSource (const Voice& v, int src) const;
    double noteHz (const Voice& v, float extraSemis) const;

    double sr = 48000.0;
    int maxBlock = 512;
    std::array<Voice, kMaxVoices> voices;
    juce::uint32 voiceCounter = 0;
    std::vector<int> heldStack;              // MONO and LEGATO: the keys held, newest last
    bool sustainPedal = false;
    float bendSemis = 0.0f;
    bool curMpe = false;
    float curBendRange = 2.0f;
    float modWheel = 0.0f, chanPressure = 0.0f, chanSlide = 0.0f;
    std::array<float, 16> chBend {}, chPress {}, chSlide {};
    int midiOffset = 0;
    double lastHz = 0.0;                     // the last note played, for GLIDE in POLY
    std::array<double, kNumLfos> lfoPhase {};
    std::array<float, kNumLfos> lfoHeld {}, lfoNow {};
    juce::Random lfoRng { 0x51f7 };
    juce::Random rng { 0x1a2b3c };
    juce::int64 samplesDone = 0;
    double freePpq = 0.0;                    // a beat clock of our own when the host isn't playing
    std::shared_ptr<const SampleData> sample;
    mutable juce::SpinLock sampleLock;
    std::shared_ptr<const SampleData> lastSample, oldSample;
    int oldLeft = 0;

    // FX
    juce::AudioBuffer<float> mixBuf;
    juce::dsp::Chorus<float> chorusFx;
    struct Delay { std::vector<float> l, r; int w = 0; float lpL = 0, lpR = 0; float timeS = 0.375f; } dly;
    struct Hall
    {
        std::array<std::vector<float>, 8> d; std::array<int, 8> w {}; std::array<float, 8> lp {}; std::array<double, 8> ph {};
        std::vector<float> pre; int pw = 0; float decay = 0.9f, damp = 0.3f; double rate = 48000.0;
        void prepare (double sampleRate);
        void clear();
        void setTime (float seconds, float brightness);
        void process (float inL, float inR, float& outL, float& outR);
    } hall;
    struct Shifter   // an octave up, for SHIMMER: two read heads sweeping a short delay at twice speed, crossfaded
    {
        std::vector<float> buf; int w = 0; double ph = 0; int win = 2400;
        void prepare (double sampleRate) { win = (int) (0.06 * sampleRate); buf.assign ((size_t) win * 2 + 8, 0.0f); w = 0; ph = 0; }
        float process (float x);
    } shiftL, shiftR;
    float shimFbL = 0, shimFbR = 0;
    juce::SmoothedValue<float> driveS, chorusS, delayS, reverbS, shimmerS, widthS, outS;
};
} // namespace lumn
