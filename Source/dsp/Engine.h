#pragma once
// LUMN - the grain engine. No JUCE GUI code here, so the sound tests can run it on its own.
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
    int source = 0;               // 0 live, 1 sample
    bool freeze = false;
    float sizeMs = 180, density = 24, sprayMs = 400, position = 0.7f;   // position 0..1
    int shape = 1, scan = 0;
    float pitchSt = 0, driftCt = 8, reverse = 0;   // reverse 0..1
    std::array<bool, kNumLayers> layers {};
    int snap = 0;
    float mix = 0.7f, tone = 0, bloom = 0.35f, width = 1.2f;   // tone -1..1, width 0..2
    float inDb = 0, outDb = 0;
    int riseBarsIndex = 2;
    bool go = false;
    bool keys = false;            // KEYS: MIDI notes play the cloud, each at its own pitch
    float releaseS = 1.5f;        // how long a note fades after you let go
    bool stop = false;            // STOP: the cloud fades out and stays quiet until PLAY
    bool follow = false;          // FOLLOW: with KEYS off, the cloud plays only while the host is playing

    // ---- 0.3.0. Every default here plays exactly as 0.2.2 did.
    int playMode = kCloud;        // CLOUD, PLAY, LOOP or BOUNCE
    float speed = 1.0f;           // -2..2, how fast PLAY, LOOP and BOUNCE move (1 is real time)
    float loopLen = 0.25f;        // 0.02..1 of the sound
    float attackS = 0.008f, decayS = 0.5f, sustain = 1.0f;   // the KEYS envelope (sustain 0..1)
    int filterType = 0;           // 0 off, 1 low, 2 band, 3 high
    float cutoffHz = 1200.0f, resonance = 0.2f;              // resonance 0..1
    struct Lfo { int shape = 0; float rateHz = 1.0f; int sync = 0; };
    std::array<Lfo, kNumLfos> lfo {};
    struct Mod { int src = 0, dst = 0; float amt = 0.0f; };   // amt -1..1
    std::array<Mod, kNumMods> mod {};
    bool mpe = false;
    float bendRange = 2.0f;       // the pitch wheel's reach, in semitones
};

struct Transport
{
    bool hasHost = false, playing = false;
    double bpm = 120.0, ppq = 0.0;
    int numerator = 4, denominator = 4;
};

/** A sound file loaded for SAMPLE mode, at its own sample rate (the engine allows for it). */
struct SampleData
{
    juce::AudioBuffer<float> audio;   // 2 channels
    double sampleRate = 48000.0;
    juce::String name;
    std::vector<float> overview;      // peak per bin, kOverviewBins long
};

class Engine
{
public:
    static constexpr int kMaxGrains = 160;
    static constexpr int kMaxVoices = 8;      // notes held at once in KEYS mode
    static constexpr int kRootNote = 60;      // C3 in Ableton (middle C) plays the cloud at its own pitch
    static constexpr double kLiveSeconds = 8.0;
    static constexpr int kOverviewBins = 480;
    static constexpr int kShownGrains = 64;

    Engine();
    void prepare (double sampleRate, int maxBlock);
    void reset();
    /** Processes audio in place: the buffer holds the input and gets the output. MIDI is read in KEYS mode. */
    void process (juce::AudioBuffer<float>& buffer, const EngineParams& p, const Transport& t, const juce::MidiBuffer* midi = nullptr);

    /** SAMPLE mode's sound. The engine only reads it; the caller keeps the old one alive until it is safe to free. */
    void setSample (std::shared_ptr<const SampleData> s) { const juce::SpinLock::ScopedLockType l (sampleLock); sample = std::move (s); }
    std::shared_ptr<const SampleData> getSample() const { const juce::SpinLock::ScopedLockType l (sampleLock); return sample; }
    double getSampleRate() const { return sr; }

    // ---- read by the screen
    struct ShownGrain { std::atomic<float> pos { 0 }, amp { 0 }, semis { 0 }, size { 0 }; std::atomic<bool> rev { false }; };
    std::array<ShownGrain, kShownGrains> shown;
    std::atomic<int> numShown { 0 };
    std::atomic<float> shownPosition { 0.7f }, shownSpread { 0.0f };   // the read window: position 0..1 of what is recorded, spread 0..1 of the picture
    std::atomic<float> shownCentre { 0.7f };   // the read window's centre on the picture, 0..1
    /** Copies the source's overview (oldest on the left) into out; returns the seconds it spans. */
    float copyOverview (std::vector<float>& out) const;
    std::atomic<float> filledSeconds { 0.0f };
    std::atomic<float> inLevel { 0 }, outLevel { 0 };
    std::atomic<float> bpm { 120.0f };
    std::atomic<bool> hostSync { false };
    std::atomic<bool> shownSourceSample { false };   // the overview shows the loaded sample, not the live buffer
    std::array<std::atomic<int>, kMaxVoices> shownNotes;   // notes held in KEYS mode, -1 for none
    std::atomic<int> notesSeen { 0 };       // note-ons received since the plugin opened
    std::atomic<int> riseState { 0 };       // 0 idle, 1 waiting for the bar, 2 rising
    std::atomic<float> riseProgress { 0 };  // 0..1 while rising
    std::atomic<bool> running { true };     // false while STOP or FOLLOW holds the cloud quiet
    std::atomic<bool> heldByHost { false }; // FOLLOW is holding it because the host is stopped
    std::array<std::atomic<float>, kNumLfos> shownLfo;   // each LFO's level now, -1..1
    std::array<std::atomic<float>, kNumMods> shownMod;   // what each MOD row adds now, -1..1
    std::atomic<float> shownEnv { 0 };      // the loudest note's envelope (KEYS) or the input's level, 0..1
    std::atomic<int> lastNoteOn { -1 };     // for the drag-out: the newest note-on, counted in samples since prepare
    juce::int64 getSamplesProcessed() const { return samplesDone; }

    /** Whether the cloud should be playing now. */
    static bool shouldRun (const EngineParams& p, const Transport& t) { return ! p.stop && ! (p.follow && ! p.keys && t.hasHost && ! t.playing); }
    static constexpr float kStopFadeS = 0.08f;   // how long STOP takes to fade the cloud out
    static constexpr float kSwapFadeS = 0.03f;   // how long a cleared or replaced sound takes to fade out
    /** Output samples for the spectrum, mono. */
    juce::AbstractFifo specFifo { 8192 };
    std::vector<float> specData = std::vector<float> (8192);

    /** The pitch, in semitones, after SNAP. Exposed for the tests. */
    static float snapSemis (float st, int scale);
    /** One grain's fade at t (0..1) for a SHAPE. */
    static float window (int shape, float t);

private:
    struct Grain
    {
        bool active = false, rev = false, fromSample = false;
        double pos = 0, step = 1;        // read index into the source, in samples
        int age = 0, length = 1;
        float gainL = 1, gainR = 1, semis = 0;
        int shape = 1;
        int voice = -1;                  // the KEYS note it belongs to, or -1
        bool fromOld = false;            // reads the sound that was just cleared or replaced, fading out
        float shownPos = 0;
    };

    struct Voice
    {
        bool active = false, held = false, sustained = false;
        int note = 60;
        float vel = 1.0f, env = 0.0f;
        bool decaying = false;           // past the attack, falling to SUSTAIN
        double untilNext = 0;
        double head = -1.0;              // PLAY, LOOP and BOUNCE: where this note reads, 0..1 (-1 until it starts)
        int dir = 1;                     // BOUNCE's direction
        int channel = 1;                 // MPE: the note's own channel
        juce::uint32 order = 0;          // when it started, for taking over the oldest note
    };

    void startGrain (const EngineParams& p, float riseK, const SampleData* smp, double centreFrac, float noteSemis = 0.0f, int voice = -1);
    void handleMidi (const juce::MidiMessage& m);
    void noteOn (int note, float vel, int channel);
    void noteOff (int note, int channel);
    /** The MOD rows and LFOs for the next few samples: pm is p with every routing added. Returns the LEVEL gain. */
    float applyMods (const EngineParams& p, EngineParams& pm, const Transport& t, int offset, int count);
    void advanceHead (double& head, int& dir, double step, int mode, double lo, double hi, double startAt, bool& ended) const;
    void releaseAll (bool sustainOnly);
    float readLive (int ch, double idx) const;
    float readSample (const SampleData& s, int ch, double idx) const;
    void updateRise (const EngineParams& p, const Transport& t, int numSamples);

    double sr = 48000.0;
    int liveCap = 1, writePos = 0, filled = 0;
    juce::AudioBuffer<float> live;
    std::array<float, kOverviewBins> liveOverview {};
    int binSize = 1;
    std::array<Grain, kMaxGrains> grains;
    double untilNext = 0;
    std::array<Voice, kMaxVoices> voices;
    juce::uint32 voiceCounter = 0;
    bool sustainPedal = false, lastKeys = false;
    float bendSemis = 0.0f;
    bool curMpe = false;
    float curBendRange = 2.0f;
    float modWheel = 0.0f, chanPressure = 0.0f, chanSlide = 0.0f, lastVel = 0.0f;
    std::array<float, 16> chBend {}, chPress {}, chSlide {};   // MPE: each channel's bend (semitones), pressure and slide
    int midiOffset = 0;                  // the sample in this block the message being handled lands on
    float inFollow = 0.0f, followAtt = 0.0f, followRel = 0.0f;

    // 0.3.0 play modes, filter and motion
    double headG = 0.0;                  // with KEYS off, where PLAY, LOOP and BOUNCE read, 0..1
    int dirG = 1, lastMode = 0;
    float lastPosition = -1.0f;
    juce::dsp::StateVariableTPTFilter<float> svf;
    int lastFilterType = 0;
    std::array<double, kNumLfos> lfoPhase {};
    std::array<float, kNumLfos> lfoHeld {}, lfoNow {};
    juce::Random lfoRng { 0x51f7 };      // its own dice, so RANDOM never changes the grains
    juce::int64 samplesDone = 0;
    juce::Random rng { 0x1a2b3c };
    std::shared_ptr<const SampleData> sample;
    mutable juce::SpinLock sampleLock;
    std::shared_ptr<const SampleData> lastSample, oldSample;   // the sound playing last block, and one fading out
    int oldFadeLeft = 0, oldFadeLen = 1;
    float runGain = 1.0f;                // fades the whole cloud, bloom included, for STOP
    bool wasRunning = true;

    // master section
    juce::Reverb reverb;
    float toneLpL = 0, toneLpR = 0, toneCoef = 0;
    juce::SmoothedValue<float> mixS, inS, outS, toneS, widthS, bloomS;
    juce::AudioBuffer<float> wet, dry;
    double scanPhaseFree = 0;

    // rise
    bool lastGo = false, riseOnHost = false;
    double riseStartPpq = 0, riseLenQ = 16, lastPpq = -1, riseSeconds = 0, riseElapsed = 0;
    float riseK = 0;   // smoothed progress the sound uses
};
} // namespace lumn
