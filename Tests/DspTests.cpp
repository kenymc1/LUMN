// LUMN - sound tests for the grain engine. Run: ./LumnDspTests  (exit code 0 = all passed)
#include "dsp/Engine.h"
#include "dsp/Builtins.h"
#include "Presets.h"
#include "../Tests/legacy/Engine022.h"
#include <map>
#include <cstdio>
#include <functional>

JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wfloat-equal")

using namespace lumn;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("   [line %d]\n", __LINE__); } else { std::printf ("  ok: " __VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double kSr = 48000.0;
constexpr int kBlock = 512;

static bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

static float rms (const juce::AudioBuffer<float>& b, int start, int len)
{
    double s = 0.0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = start; i < start + len; ++i) s += (double) b.getSample (c, i) * b.getSample (c, i);
    return (float) std::sqrt (s / (double) (len * b.getNumChannels()));
}

/** A test input: a 220 Hz tone with a gentle pulse, or silence after `until` seconds. */
static float inputAt (int i, double until)
{
    const double t = (double) i / kSr;
    if (t >= until) return 0.0f;
    return 0.4f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t);
}

struct Run
{
    juce::AudioBuffer<float> out;
    float maxPeak = 0.0f;
    bool ok = true;
};

/** Feeds `seconds` of input through an engine block by block. onBlock may change the params and transport before each block. */
static Run run (Engine& e, EngineParams p, double seconds, double inputUntil,
                std::function<void (int pos, EngineParams&, Transport&)> onBlock = {}, Transport t = {},
                std::function<void (int pos, int len, juce::MidiBuffer&)> onMidi = {})
{
    const int total = (int) (kSr * seconds);
    Run r;
    r.out.setSize (2, total);
    for (int pos = 0; pos < total; pos += kBlock)
    {
        const int len = std::min (kBlock, total - pos);
        if (onBlock) onBlock (pos, p, t);
        juce::AudioBuffer<float> buf (2, len);
        for (int i = 0; i < len; ++i)
        {
            const float x = inputAt (pos + i, inputUntil);
            buf.setSample (0, i, x);
            buf.setSample (1, i, x);
        }
        juce::MidiBuffer midi;
        if (onMidi) onMidi (pos, len, midi);
        e.process (buf, p, t, &midi);
        r.ok = r.ok && finite (buf);
        r.maxPeak = std::max (r.maxPeak, buf.getMagnitude (0, len));
        for (int c = 0; c < 2; ++c) r.out.copyFrom (c, pos, buf, c, 0, len);
        if (t.playing) t.ppq += (double) len / kSr * t.bpm / 60.0;
    }
    return r;
}

static void testWindows()
{
    std::printf ("SHAPE windows\n");
    for (int s = 0; s < 4; ++s)
    {
        float peak = 0.0f;
        for (int i = 0; i <= 1000; ++i) peak = std::max (peak, Engine::window (s, (float) i / 1000.0f));
        const float ends = std::max (std::abs (Engine::window (s, 0.0f)), std::abs (Engine::window (s, 1.0f)));
        CHECK (ends < 0.02f && peak > 0.95f && peak <= 1.0001f, "shape %d starts and ends at silence and peaks at full (ends %.4f, peak %.3f)", s, ends, peak);
    }
}

static void testSnap()
{
    std::printf ("SNAP\n");
    CHECK (Engine::snapSemis (3.3f, 0) == 3.3f, "off leaves the pitch alone");
    CHECK (Engine::snapSemis (3.3f, 1) == 4.0f, "major: +3.3 goes to +4");
    CHECK (Engine::snapSemis (3.3f, 2) == 3.0f, "minor: +3.3 goes to +3");
    CHECK (Engine::snapSemis (-1.2f, 1) == -1.0f, "major: -1.2 goes to -1 (the seventh below)");
    CHECK (Engine::snapSemis (5.0f, 4) == 0.0f && Engine::snapSemis (7.0f, 4) == 12.0f, "octaves: +5 goes to 0, +7 goes to +12");
    CHECK (Engine::snapSemis (-14.0f, 3) == -15.0f || Engine::snapSemis (-14.0f, 3) == -12.0f, "pentatonic lands on a scale note an octave down (%.1f)", Engine::snapSemis (-14.0f, 3));
}

static void testLiveCloud()
{
    std::printf ("LIVE IN\n");
    Engine e; e.prepare (kSr, kBlock);
    EngineParams p;
    p.mix = 1.0f; p.position = 0.9f;
    auto r = run (e, p, 4.0, 10.0);
    const float late = rms (r.out, (int) (kSr * 2), (int) kSr);
    CHECK (r.ok && late > 0.02f, "a tone going in makes a cloud coming out (rms %.3f)", late);
    CHECK (r.maxPeak <= 1.0f, "never louder than full scale (peak %.3f)", r.maxPeak);
    CHECK (e.numShown.load() > 0, "the screen sees grains (%d)", e.numShown.load());
    CHECK (e.filledSeconds.load() > 3.9f, "LUMN keeps what it hears (%.2f s)", e.filledSeconds.load());

    // dry only
    Engine d; d.prepare (kSr, kBlock);
    EngineParams dry; dry.mix = 0.0f;
    auto rd = run (d, dry, 0.5, 10.0);
    float diff = 0.0f;
    for (int i = kBlock * 8; i < rd.out.getNumSamples(); ++i) diff = std::max (diff, std::abs (rd.out.getSample (0, i) - inputAt (i, 10.0)));
    CHECK (diff < 1.0e-3f, "MIX at 0 passes the input through untouched (largest difference %.5f)", diff);
}

static void testFreeze()
{
    std::printf ("FREEZE\n");
    Engine e; e.prepare (kSr, kBlock);
    EngineParams p; p.mix = 1.0f;
    // play 3 s, freeze at 2.5 s, input stops at 3 s, listen until 8 s
    auto r = run (e, p, 8.0, 3.0, [] (int pos, EngineParams& q, Transport&) { q.freeze = pos >= (int) (kSr * 2.5); });
    const float after = rms (r.out, (int) (kSr * 6.5), (int) kSr);
    CHECK (r.ok && after > 0.02f, "a frozen cloud keeps ringing long after the sound stops (rms %.3f at 6.5 s)", after);

    Engine n; n.prepare (kSr, kBlock);
    auto r2 = run (n, p, 15.0, 3.0);
    const float unfrozen = rms (r2.out, (int) (kSr * 13.0), (int) kSr);
    CHECK (unfrozen < after * 0.25f, "without FREEZE the cloud fades once the sound has gone (rms %.4f)", unfrozen);
}

static void testSample()
{
    std::printf ("SAMPLE\n");
    auto sd = std::make_shared<SampleData>();
    sd->sampleRate = 44100.0;
    sd->name = "test";
    sd->audio.setSize (2, 44100 * 2);
    for (int i = 0; i < sd->audio.getNumSamples(); ++i)
    {
        const float x = 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 330.0 * i / 44100.0);
        sd->audio.setSample (0, i, x); sd->audio.setSample (1, i, x);
    }
    sd->overview.assign ((size_t) Engine::kOverviewBins, 0.5f);

    Engine e; e.prepare (kSr, kBlock);
    EngineParams p; p.source = 1; p.mix = 1.0f;
    auto none = run (e, p, 1.0, 0.0);
    CHECK (none.ok && none.maxPeak < 1.0e-4f, "SAMPLE with nothing loaded stays quiet (peak %.5f)", none.maxPeak);
    e.setSample (sd);
    auto r = run (e, p, 3.0, 0.0);
    const float level = rms (r.out, (int) kSr, (int) kSr);
    CHECK (r.ok && level > 0.02f, "a loaded sample makes a cloud with no input (rms %.3f)", level);
    std::vector<float> ov;
    const float secs = e.copyOverview (ov);
    CHECK (std::abs (secs - 2.0f) < 0.01f, "the picture spans the sample's 2 seconds (%.2f)", secs);
    for (int i = 0; i < e.numShown.load(); ++i) if (e.shown[(size_t) i].pos.load() < 0.0f || e.shown[(size_t) i].pos.load() > 1.0f) { CHECK (false, "grain off the picture"); break; }
}

static void testPitchAndReverse()
{
    std::printf ("PITCH, LAYERS and REVERSE\n");
    Engine e; e.prepare (kSr, kBlock);
    EngineParams p; p.mix = 1.0f; p.reverse = 1.0f; p.layers = { true, true, true, true }; p.pitchSt = 5.0f; p.snap = 1; p.driftCt = 0.0f;
    auto r = run (e, p, 3.0, 10.0);
    CHECK (r.ok && r.maxPeak <= 1.0f && rms (r.out, (int) kSr, (int) kSr) > 0.01f, "all layers, backwards and snapped: sound, finite, in range");
    int rev = 0, n = e.numShown.load();
    bool onScale = true;
    for (int i = 0; i < n; ++i)
    {
        rev += e.shown[(size_t) i].rev.load() ? 1 : 0;
        const float s = e.shown[(size_t) i].semis.load();
        const float base = s - 5.0f;
        if (std::abs (base) > 0.01f && std::abs (base + 12) > 0.01f && std::abs (base - 7) > 0.01f && std::abs (base - 12) > 0.01f && std::abs (base - 19) > 0.01f) onScale = false;
    }
    CHECK (n > 0 && rev == n, "REVERSE at 100%% plays every grain backwards (%d of %d)", rev, n);
    CHECK (onScale, "with DRIFT at 0, each grain sits on PITCH plus one of the layers");
}

static void testExtremes()
{
    std::printf ("Extremes\n");
    for (auto [size, dens, spray] : { std::tuple { 10.0f, 100.0f, 2000.0f }, std::tuple { 1000.0f, 100.0f, 0.0f }, std::tuple { 10.0f, 1.0f, 0.0f },
                                      std::tuple { 1000.0f, 1.0f, 2000.0f } })
    {
        Engine e; e.prepare (kSr, kBlock);
        EngineParams p; p.sizeMs = size; p.density = dens; p.sprayMs = spray; p.mix = 1.0f; p.bloom = 1.0f; p.width = 2.0f; p.tone = 1.0f;
        p.inDb = 24.0f; p.outDb = 24.0f; p.pitchSt = 24.0f; p.layers = { false, false, false, true };
        auto r = run (e, p, 2.0, 10.0);
        CHECK (r.ok && r.maxPeak <= 1.0f, "size %.0f ms, density %.0f, spray %.0f ms, everything up: finite and never past full scale (peak %.3f)",
               size, dens, spray, r.maxPeak);
    }
    for (int block : { 1, 32, 4096 })
    {
        Engine e; e.prepare (kSr, block);
        EngineParams p; p.mix = 1.0f;
        juce::AudioBuffer<float> buf (2, block);
        bool ok = true;
        for (int pos = 0; pos < (int) kSr; pos += block)
        {
            for (int i = 0; i < block; ++i) { buf.setSample (0, i, inputAt (pos + i, 10)); buf.setSample (1, i, inputAt (pos + i, 10)); }
            e.process (buf, p, {});
            ok = ok && finite (buf);
        }
        CHECK (ok, "%d-sample blocks run cleanly", block);
    }
    {
        Engine e; e.prepare (kSr, kBlock);
        juce::AudioBuffer<float> mono (1, kBlock);
        EngineParams p; p.mix = 1.0f;
        bool ok = true;
        for (int k = 0; k < 100; ++k)
        {
            for (int i = 0; i < kBlock; ++i) mono.setSample (0, i, inputAt (k * kBlock + i, 10));
            e.process (mono, p, {});
            ok = ok && finite (mono);
        }
        CHECK (ok && mono.getMagnitude (0, kBlock) > 0.0f, "a mono track works too");
    }
}

static void testScan()
{
    std::printf ("SCAN\n");
    Engine e; e.prepare (kSr, kBlock);
    EngineParams p; p.scan = 2; p.position = 0.5f;
    Transport t; t.hasHost = true; t.playing = true; t.bpm = 120.0;
    float lo = 1.0f, hi = 0.0f;
    run (e, p, 2.5, 10.0, [&] (int, EngineParams&, Transport&) { lo = std::min (lo, e.shownPosition.load()); hi = std::max (hi, e.shownPosition.load()); }, t);
    CHECK (hi - lo > 0.25f, "SCAN at 1 bar sweeps POSITION back and forth (%.2f to %.2f)", lo, hi);
    Engine h; h.prepare (kSr, kBlock);
    p.scan = 0;
    lo = 1.0f; hi = 0.0f;
    run (h, p, 1.0, 10.0, [&] (int pos, EngineParams&, Transport&) { if (pos == 0) return; lo = std::min (lo, h.shownPosition.load()); hi = std::max (hi, h.shownPosition.load()); }, t);
    CHECK (hi - lo < 1.0e-4f, "HOLD keeps POSITION still");
}

static void testRise()
{
    std::printf ("RISE and GO\n");
    // no host clock: GO starts at once and runs the bars at the internal tempo
    {
        Engine e; e.prepare (kSr, kBlock);
        EngineParams p; p.riseBarsIndex = 0;   // 1 bar at 120 = 2 s
        int stateAt1 = -1, stateAt3 = -1; float progAt1 = 0.0f;
        Transport t; t.bpm = 120.0;
        run (e, p, 3.0, 10.0, [&] (int pos, EngineParams& q, Transport&)
        {
            q.go = pos >= (int) (kSr * 0.1) && pos < (int) (kSr * 0.3);
            if (pos >= (int) kSr && stateAt1 < 0) { stateAt1 = e.riseState.load(); progAt1 = e.riseProgress.load(); }
            if (pos >= (int) (kSr * 2.8) && stateAt3 < 0) stateAt3 = e.riseState.load();
        }, t);
        CHECK (stateAt1 == 2 && progAt1 > 0.35f && progAt1 < 0.6f, "GO with no host starts rising at once (halfway at 1 s: %.2f)", progAt1);
        CHECK (stateAt3 == 0, "after its bar the rise drops and stops");
    }
    // host playing: GO waits for the next bar
    {
        Engine e; e.prepare (kSr, kBlock);
        EngineParams p; p.riseBarsIndex = 1;   // 2 bars
        Transport t; t.hasHost = true; t.playing = true; t.bpm = 120.0; t.ppq = 1.0;   // a beat into the bar
        int waiting = -1, rising = -1;
        run (e, p, 3.0, 10.0, [&] (int pos, EngineParams& q, Transport& tt)
        {
            q.go = pos >= kBlock * 2 && pos < kBlock * 6;
            if (waiting < 0 && pos == kBlock * 8) waiting = e.riseState.load();
            if (rising < 0 && tt.ppq > 4.3) rising = e.riseState.load();
        }, t);
        CHECK (waiting == 1, "in a playing host GO waits for the next bar");
        CHECK (rising == 2, "and starts rising on it");
    }
    // pressing GO again stops it
    {
        Engine e; e.prepare (kSr, kBlock);
        EngineParams p; p.riseBarsIndex = 3;
        int after = -1;
        run (e, p, 2.0, 10.0, [&] (int pos, EngineParams& q, Transport&)
        {
            q.go = (pos >= kBlock * 2 && pos < kBlock * 4) || (pos >= (int) kSr && pos < (int) kSr + kBlock * 2);
            if (pos >= (int) (kSr * 1.5) && after < 0) after = e.riseState.load();
        });
        CHECK (after == 0, "pressing GO a second time stops the rise");
    }
    // stopping the host cancels a rise
    {
        Engine e; e.prepare (kSr, kBlock);
        EngineParams p; p.riseBarsIndex = 2;
        Transport t; t.hasHost = true; t.playing = true; t.bpm = 128.0; t.ppq = 0.0;
        int after = -1;
        run (e, p, 3.0, 10.0, [&] (int pos, EngineParams& q, Transport& tt)
        {
            q.go = pos >= kBlock && pos < kBlock * 3;
            if (pos >= (int) (kSr * 1.5)) tt.playing = false;
            if (pos >= (int) (kSr * 2.0) && after < 0) after = e.riseState.load();
        }, t);
        CHECK (after == 0, "stopping the transport cancels the rise");
    }
    // the rise gets brighter and denser
    {
        Engine e; e.prepare (kSr, kBlock);
        EngineParams p; p.mix = 1.0f; p.riseBarsIndex = 0;
        auto r = run (e, p, 4.0, 10.0, [&] (int pos, EngineParams& q, Transport&) { q.go = pos >= (int) (kSr * 1.9) && pos < (int) (kSr * 2.0); });
        CHECK (r.ok && r.maxPeak <= 1.0f, "a rise stays finite and in range (peak %.3f)", r.maxPeak);
    }
}

/** A note at `on` seconds, let go at `off` seconds, as it lands in the block that starts at pos. */
static void note (juce::MidiBuffer& m, int pos, int len, int nn, double on, double off, float vel = 0.8f)
{
    const int a = (int) (on * kSr), b = (int) (off * kSr);
    if (a >= pos && a < pos + len) m.addEvent (juce::MidiMessage::noteOn (1, nn, vel), a - pos);
    if (b >= pos && b < pos + len) m.addEvent (juce::MidiMessage::noteOff (1, nn), b - pos);
}

/** A 2-second 330 Hz tone at 44.1 kHz, like a loaded sound file. */
static std::shared_ptr<SampleData> makeTone (double hz = 330.0)
{
    auto sd = std::make_shared<SampleData>();
    sd->sampleRate = 44100.0;
    sd->name = "tone";
    sd->audio.setSize (2, 44100 * 2);
    for (int i = 0; i < sd->audio.getNumSamples(); ++i)
    {
        const float x = 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 44100.0);
        sd->audio.setSample (0, i, x); sd->audio.setSample (1, i, x);
    }
    sd->overview.assign ((size_t) Engine::kOverviewBins, 0.5f);
    return sd;
}

/** The biggest jump from one sample to the next: a cut shows up as a big one. */
static float maxStep (const juce::AudioBuffer<float>& b, int start, int len)
{
    float m = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = std::max (1, start); i < std::min (b.getNumSamples(), start + len); ++i)
            m = std::max (m, std::abs (b.getSample (c, i) - b.getSample (c, i - 1)));
    return m;
}

static void testStop()
{
    std::printf ("STOP, PLAY and FOLLOW\n");
    const int at = (int) (kSr * 2.0);
    {
        Engine e; e.prepare (kSr, kBlock); e.setSample (makeTone());
        EngineParams p; p.source = 1; p.mix = 1.0f;
        auto r = run (e, p, 4.0, 0.0, [&] (int pos, EngineParams& q, Transport&) { q.stop = pos >= at && pos < (int) (kSr * 3.0); });
        const float before = rms (r.out, (int) kSr, (int) kSr);
        const float after = rms (r.out, at + (int) (kSr * 0.15), (int) (kSr * 0.8));
        const float again = rms (r.out, (int) (kSr * 3.3), (int) (kSr * 0.6));
        CHECK (r.ok && before > 0.02f && after < 1.0e-5f, "STOP silences a playing SAMPLE cloud, bloom tail too, within 0.15 s (rms %.3f then %.7f)", before, after);
        const float steady = maxStep (r.out, (int) kSr, (int) kSr), fade = maxStep (r.out, at - 100, (int) (kSr * 0.15));
        CHECK (fade <= steady * 1.2f + 1.0e-4f, "it fades rather than clicks (step %.4f against %.4f playing)", fade, steady);
        CHECK (again > 0.5f * before, "PLAY brings the cloud straight back (rms %.3f)", again);
        CHECK (e.running.load(), "the screen sees it playing again");
    }
    {
        Engine e; e.prepare (kSr, kBlock); e.setSample (makeTone());
        EngineParams p; p.source = 1; p.mix = 1.0f; p.follow = true;
        Transport t; t.hasHost = true; t.playing = false; t.bpm = 120.0;
        auto r = run (e, p, 4.0, 0.0, [&] (int pos, EngineParams&, Transport& tt) { tt.playing = pos >= (int) kSr && pos < at; }, t);
        const float idle = rms (r.out, 0, (int) (kSr * 0.9));
        const float playing = rms (r.out, (int) (kSr * 1.3), (int) (kSr * 0.6));
        const float stopped = rms (r.out, at + (int) (kSr * 0.15), (int) (kSr * 1.5));
        CHECK (r.ok && idle < 1.0e-5f, "FOLLOW: quiet while the host is stopped (rms %.7f)", idle);
        CHECK (playing > 0.02f, "FOLLOW: plays when the host plays (rms %.3f)", playing);
        CHECK (stopped < 1.0e-5f && e.heldByHost.load(), "FOLLOW: fades out when the host stops (rms %.7f)", stopped);
    }
    {
        Engine e; e.prepare (kSr, kBlock); e.setSample (makeTone());
        EngineParams p; p.source = 1; p.mix = 1.0f; p.follow = true;
        Transport t; t.hasHost = true; t.playing = true;
        auto r = run (e, p, 2.0, 0.0, {}, t);
        CHECK (r.ok && rms (r.out, (int) kSr, (int) kSr / 2) > 0.02f, "FOLLOW with the host playing changes nothing");
        p.follow = false; t.playing = false;
        auto r2 = run (e, p, 1.0, 0.0, {}, t);
        CHECK (rms (r2.out, (int) kSr / 2, (int) kSr / 2) > 0.02f, "FOLLOW off: keeps playing with the host stopped");
    }
    {
        Engine e; e.prepare (kSr, kBlock); e.setSample (makeTone());
        EngineParams p; p.source = 1; p.mix = 1.0f; p.follow = true; p.keys = true;
        Transport t; t.hasHost = true; t.playing = false;
        auto r = run (e, p, 1.5, 0.0, {}, t, [&] (int pos, int len, juce::MidiBuffer& m)
        {
            if (pos <= 0 && 0 < pos + len) m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        });
        CHECK (r.ok && rms (r.out, (int) (kSr * 0.5), (int) (kSr * 0.5)) > 0.02f, "KEYS still plays with the host stopped: your notes decide");
    }
    {
        Engine e; e.prepare (kSr, kBlock); e.setSample (makeTone());
        EngineParams p; p.source = 1; p.mix = 1.0f; p.bloom = 0.0f;
        auto r = run (e, p, 3.0, 0.0, [&] (int pos, EngineParams&, Transport&) { if (pos >= at && e.getSample() != nullptr) e.setSample (nullptr); });
        const float steady = maxStep (r.out, (int) kSr, (int) kSr), cut = maxStep (r.out, at - 100, (int) (kSr * 0.1));
        CHECK (r.ok && cut <= steady * 1.2f + 1.0e-4f, "CLEAR fades the cloud out rather than cutting it (step %.4f against %.4f)", cut, steady);
        const float first = rms (r.out, at, 64), rest = rms (r.out, at + (int) (kSr * 0.05), (int) (kSr * 0.5));
        CHECK (first > 1.0e-3f && rest < 1.0e-5f, "and it is gone within 50 ms (rms %.4f then %.7f)", first, rest);
    }
}

static void testKeys()
{
    std::printf ("KEYS\n");
    EngineParams p; p.mix = 1.0f; p.keys = true; p.driftCt = 0.0f; p.bloom = 0.0f; p.releaseS = 0.5f;

    {
        Engine e; e.prepare (kSr, kBlock);
        auto r = run (e, p, 3.0, 10.0);
        const float level = rms (r.out, (int) kSr, (int) kSr);
        CHECK (r.ok && level < 1.0e-4f, "KEYS with no notes held makes no cloud (rms %.5f)", level);
    }
    {
        Engine e; e.prepare (kSr, kBlock);
        int lastShownNote = -1;
        bool sawUp12 = false, sawOther = false;
        auto r = run (e, p, 6.0, 10.0, [&] (int pos, EngineParams&, Transport&)
        {
            if (pos > (int) (kSr * 3.0) && pos < (int) (kSr * 3.5))
            {
                if (e.shownNotes[0].load() >= 0) lastShownNote = e.shownNotes[0].load();
                for (int i = 0; i < e.numShown.load(); ++i)
                {
                    const float st = e.shown[(size_t) i].semis.load();
                    if (std::abs (st - 12.0f) < 0.01f) sawUp12 = true; else sawOther = true;
                }
            }
        }, {}, [] (int pos, int len, juce::MidiBuffer& m) { note (m, pos, len, 72, 2.0, 4.0); });
        const float held = rms (r.out, (int) (kSr * 2.5), (int) (kSr * 1.0));
        const float after = rms (r.out, (int) (kSr * 5.0), (int) (kSr * 0.9));
        CHECK (r.ok && held > 0.02f, "a held note plays the cloud (rms %.3f)", held);
        CHECK (sawUp12 && ! sawOther, "C4 plays every grain an octave above C3");
        CHECK (lastShownNote == 72, "the screen sees the held note (%d)", lastShownNote);
        CHECK (after < held * 0.02f, "after letting go, the note fades out within RELEASE (rms %.5f)", after);
        CHECK (e.shownNotes[0].load() == -1, "and the screen no longer shows it");
    }
    {
        // RELEASE: a long release still rings a second after letting go, a short one does not
        auto tail = [&] (float rel)
        {
            Engine e; e.prepare (kSr, kBlock);
            auto q = p; q.releaseS = rel;
            auto r = run (e, q, 4.0, 10.0, {}, {}, [] (int pos, int len, juce::MidiBuffer& m) { note (m, pos, len, 60, 1.0, 2.5); });
            return rms (r.out, (int) (kSr * 3.0), (int) (kSr * 0.5)) / std::max (1.0e-6f, rms (r.out, (int) (kSr * 1.5), (int) kSr));
        };
        const float longT = tail (4.0f), shortT = tail (0.1f);
        CHECK (longT > 0.25f && shortT < 0.01f, "RELEASE sets how long the fade lasts (4 s keeps %.2f, 0.1 s keeps %.4f)", longT, shortT);
    }
    {
        // the sustain pedal holds notes you let go of until it comes up
        Engine e; e.prepare (kSr, kBlock);
        auto r = run (e, p, 5.0, 10.0, {}, {}, [] (int pos, int len, juce::MidiBuffer& m)
        {
            if (pos == 0) m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
            note (m, pos, len, 64, 1.0, 1.5);
            const int up = (int) (3.5 * kSr);
            if (up >= pos && up < pos + len) m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), up - pos);
        });
        const float pedal = rms (r.out, (int) (kSr * 2.5), (int) (kSr * 0.8));
        const float up = rms (r.out, (int) (kSr * 4.5), (int) (kSr * 0.4));
        CHECK (pedal > 0.02f && up < pedal * 0.05f, "SUSTAIN holds a note after you let go, until the pedal comes up (%.3f, then %.5f)", pedal, up);
    }
    {
        // more notes than voices, velocity 0 note-ons, and a sample source: never breaks
        Engine e; e.prepare (kSr, kBlock);
        auto q = p; q.density = 100.0f; q.sizeMs = 1000.0f; q.layers = { true, true, true, true };
        auto r = run (e, q, 4.0, 10.0, {}, {}, [] (int pos, int len, juce::MidiBuffer& m)
        {
            for (int k = 0; k < 12; ++k) note (m, pos, len, 36 + k * 7, 0.2 + 0.1 * k, 3.0, k == 5 ? 0.0f : 1.0f);
            if (pos == 0) m.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0);
        });
        CHECK (r.ok && r.maxPeak <= 1.0f, "12 notes on 8 voices with every layer: finite and in range (peak %.3f)", r.maxPeak);
        int heldNow = 0;
        for (auto& sn : e.shownNotes) heldNow += sn.load() >= 0 ? 1 : 0;
        CHECK (heldNow == 0, "all notes let go by the end (%d left)", heldNow);
    }
    {
        // turning KEYS off mid-note goes back to the free cloud
        Engine e; e.prepare (kSr, kBlock);
        auto r = run (e, p, 4.0, 10.0, [] (int pos, EngineParams& q, Transport&) { q.keys = pos < (int) (kSr * 2.0); }, {},
                      [] (int pos, int len, juce::MidiBuffer& m) { note (m, pos, len, 60, 0.5, 3.9); });
        CHECK (r.ok && rms (r.out, (int) (kSr * 3.0), (int) kSr) > 0.02f, "with KEYS turned off the cloud plays on by itself");
    }
}

// ============================================================================ 0.3.0
/** Fills the knobs 0.2.2 had, the way the plugin does, from a preset's values over the defaults. Works for both engines. */
template <typename P>
static P paramsFrom (const std::vector<std::pair<std::string, float>>& values, bool keys, int source)
{
    std::map<std::string, float> v;
    for (const auto& d : paramDefs()) v[d.id] = d.def;
    for (const auto& [id, x] : values) v[id] = x;
    P e;
    e.source = source; e.keys = keys; e.freeze = false;
    e.sizeMs = v["grain_size"]; e.density = v["density"]; e.sprayMs = v["spray"]; e.position = v["position"] * 0.01f;
    e.shape = (int) std::lround (v["shape"]); e.scan = (int) std::lround (v["scan"]);
    e.pitchSt = v["pitch"]; e.driftCt = v["drift"]; e.reverse = v["reverse"] * 0.01f;
    for (int k = 0; k < kNumLayers; ++k) e.layers[(size_t) k] = v[layerId (k)] > 0.5f;
    e.snap = (int) std::lround (v["snap"]);
    e.mix = v["mix"] * 0.01f; e.tone = v["tone"] * 0.01f; e.bloom = v["bloom"] * 0.01f; e.width = v["width"] * 0.01f;
    e.riseBarsIndex = (int) std::lround (v["rise_bars"]);
    e.releaseS = v["release"];
    e.follow = false;
    return e;
}

/** The new engine with 0.3's controls at their defaults, as the plugin hands them over (through the parameter's float). */
static EngineParams withNewDefaults (EngineParams e)
{
    auto d = [] (const char* id) { return findDef (id)->def; };
    e.playMode = (int) d ("play_mode"); e.speed = d ("speed") * 0.01f; e.loopLen = d ("loop_len") * 0.01f;
    e.attackS = d ("attack"); e.decayS = d ("decay"); e.sustain = d ("sustain") * 0.01f;
    e.filterType = (int) d ("filter_type"); e.cutoffHz = d ("cutoff"); e.resonance = d ("resonance") * 0.01f;
    for (int k = 0; k < kNumLfos; ++k)
    {
        const auto n = "lfo" + std::to_string (k + 1);
        e.lfo[(size_t) k] = { (int) findDef (n + "_shape")->def, findDef (n + "_rate")->def, (int) findDef (n + "_sync")->def };
    }
    for (int k = 0; k < kNumMods; ++k)
    {
        const auto n = "mod" + std::to_string (k + 1);
        e.mod[(size_t) k] = { (int) findDef (n + "_src")->def, (int) findDef (n + "_dst")->def, findDef (n + "_amt")->def * 0.01f };
    }
    e.mpe = false; e.bendRange = (float) bendRangeSemis (0);
    return e;
}

template <typename Eng, typename P, typename T>
static juce::AudioBuffer<float> render (Eng& e, const P& p, double seconds, bool withNotes)
{
    const int total = (int) (kSr * seconds);
    juce::AudioBuffer<float> out (2, total);
    T t; t.hasHost = true; t.playing = true; t.bpm = 124.0;
    for (int pos = 0; pos < total; pos += kBlock)
    {
        const int len = std::min (kBlock, total - pos);
        juce::AudioBuffer<float> buf (2, len);
        for (int i = 0; i < len; ++i) { const float x = inputAt (pos + i, 1.5); buf.setSample (0, i, x); buf.setSample (1, i, x); }
        juce::MidiBuffer midi;
        if (withNotes)
        {
            note (midi, pos, len, 60, 0.10, 0.90);
            note (midi, pos, len, 67, 0.40, 1.60, 0.5f);
            note (midi, pos, len, 48, 1.20, 2.20, 1.0f);
            const int pb = (int) (1.0 * kSr);
            if (pb >= pos && pb < pos + len) midi.addEvent (juce::MidiMessage::pitchWheel (1, 12000), pb - pos);
        }
        e.process (buf, p, t, &midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, len);
        t.ppq += (double) len / kSr * t.bpm / 60.0;
    }
    return out;
}

static void testSameAsBefore()
{
    std::printf ("\nOLD SETS SOUND THE SAME (0.2.2 engine against 0.3.0)\n");
    // a sound file both engines read
    auto tone = makeTone (262.0);
    auto oldTone = std::make_shared<lumn022::SampleData>();
    oldTone->audio.makeCopyOf (tone->audio); oldTone->sampleRate = tone->sampleRate; oldTone->name = tone->name; oldTone->overview = tone->overview;

    int presetsChecked = 0, identical = 0;
    float worst = 0.0f;
    juce::String worstName;
    for (const auto& fp : factoryPresets())
    {
        for (int mode = 0; mode < 3; ++mode)
        {
            const bool keys = mode == 2;
            const int source = mode == 0 ? 0 : 1;
            lumn022::Engine a; a.prepare (kSr, kBlock);
            Engine b; b.prepare (kSr, kBlock);
            if (source == 1) { a.setSample (oldTone); b.setSample (tone); }
            const auto pa = paramsFrom<lumn022::EngineParams> (fp.values, keys, source);
            const auto pb = withNewDefaults (paramsFrom<EngineParams> (fp.values, keys, source));
            const auto oa = render<lumn022::Engine, lumn022::EngineParams, lumn022::Transport> (a, pa, 2.5, keys);
            const auto ob = render<Engine, EngineParams, Transport> (b, pb, 2.5, keys);
            float diff = 0.0f;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < oa.getNumSamples(); ++i) diff = std::max (diff, std::abs (oa.getSample (c, i) - ob.getSample (c, i)));
            ++presetsChecked;
            if (diff == 0.0f) ++identical;
            if (diff > worst) { worst = diff; worstName = juce::String (fp.name) + (mode == 0 ? " (live)" : mode == 1 ? " (sample)" : " (keys)"); }
        }
    }
    CHECK (identical == presetsChecked, "%d of %d preset runs come out sample for sample the same (worst difference %.3g in %s)",
           identical, presetsChecked, (double) worst, worstName.toRawUTF8());
}

static float rmsAt (const juce::AudioBuffer<float>& b, double from, double len) { return rms (b, (int) (from * kSr), (int) (len * kSr)); }

static void testEnvelope()
{
    std::printf ("\nENVELOPE\n");
    auto tone = makeTone();
    auto play = [&] (std::function<void (EngineParams&)> set, double off)
    {
        Engine e; e.prepare (kSr, kBlock); e.setSample (tone);
        EngineParams p; p.source = 1; p.keys = true; p.mix = 1.0f; p.bloom = 0.0f; p.density = 60; p.sizeMs = 80; p.sprayMs = 0;
        set (p);
        return run (e, p, 3.0, 0.0, {}, {}, [off] (int pos, int len, juce::MidiBuffer& m) { note (m, pos, len, 60, 0.0, off); });
    };
    auto quick = play ([] (EngineParams&) {}, 2.5);
    auto slow = play ([] (EngineParams& p) { p.attackS = 1.0f; }, 2.5);
    CHECK (slow.ok && rmsAt (slow.out, 0.05, 0.1) < 0.3f * rmsAt (quick.out, 0.05, 0.1), "a 1 s ATTACK starts quiet");
    CHECK (rmsAt (slow.out, 1.2, 0.3) > 0.7f * rmsAt (quick.out, 1.2, 0.3), "and gets there by the end of it");
    auto low = play ([] (EngineParams& p) { p.decayS = 0.2f; p.sustain = 0.25f; }, 2.5);
    CHECK (low.ok && rmsAt (low.out, 1.0, 0.5) < 0.45f * rmsAt (quick.out, 1.0, 0.5) && rmsAt (low.out, 1.0, 0.5) > 0.1f * rmsAt (quick.out, 1.0, 0.5),
           "a held note falls to SUSTAIN after DECAY");
    auto rel = play ([] (EngineParams& p) { p.releaseS = 0.1f; }, 1.0);
    CHECK (rmsAt (rel.out, 1.6, 0.4) < 1.0e-3f, "a short RELEASE lets go quickly");
}

static void testFilter()
{
    std::printf ("\nFILTER\n");
    auto bright = makeTone (4000.0);
    auto level = [&] (int type, float cutoff, float res)
    {
        Engine e; e.prepare (kSr, kBlock); e.setSample (bright);
        EngineParams p; p.source = 1; p.mix = 1.0f; p.bloom = 0.0f; p.filterType = type; p.cutoffHz = cutoff; p.resonance = res;
        auto r = run (e, p, 2.0, 0.0);
        return std::make_pair (r.ok && r.maxPeak <= 1.0f, rmsAt (r.out, 1.0, 1.0));
    };
    const auto off = level (0, 1200, 0.2f), lowCut = level (1, 300, 0.2f), highCut = level (3, 300, 0.2f), loud = level (2, 4000, 1.0f);
    CHECK (lowCut.first && lowCut.second < 0.2f * off.second, "LOW at 300 Hz takes most of a 4 kHz sound away");
    CHECK (highCut.first && highCut.second > 0.6f * off.second, "HIGH at 300 Hz lets it through");
    CHECK (loud.first, "BAND at full RESONANCE on its own note stays in range");
}

static void testModulation()
{
    std::printf ("\nLFOS and MOD\n");
    auto tone = makeTone();
    Engine e; e.prepare (kSr, kBlock); e.setSample (tone);
    EngineParams p; p.source = 1; p.mix = 1.0f;
    p.lfo[0] = { 0, 2.0f, 0 };
    p.mod[0] = { kSrcLfo1, kDstPosition, 1.0f };
    float lo = 1.0f, hi = 0.0f, modLo = 1.0f, modHi = -1.0f;
    auto r = run (e, p, 2.0, 0.0, [&] (int pos, EngineParams&, Transport&)
    {
        if (pos > (int) kSr / 2)
        {
            lo = std::min (lo, e.shownPosition.load()); hi = std::max (hi, e.shownPosition.load());
            modLo = std::min (modLo, e.shownMod[0].load()); modHi = std::max (modHi, e.shownMod[0].load());
        }
    });
    CHECK (r.ok && hi - lo > 0.3f, "LFO 1 on POSITION sweeps the read window (%.2f to %.2f)", (double) lo, (double) hi);
    CHECK (modHi > 0.5f && modLo < -0.5f, "and the MOD row shows what it adds");
    for (int shape = 0; shape < 5; ++shape)
        for (int dst = 1; dst < kNumModTargets; ++dst)
        {
            Engine x; x.prepare (kSr, kBlock); x.setSample (tone);
            EngineParams q; q.source = 1; q.keys = true; q.filterType = 1;
            q.lfo[0] = { shape, 7.0f, 0 }; q.lfo[1] = { 4 - shape, 0.5f, 5 };
            q.mod[0] = { kSrcLfo1, dst, 1.0f }; q.mod[1] = { kSrcLfo2, dst, -1.0f }; q.mod[2] = { kSrcEnv, dst, 1.0f }; q.mod[3] = { kSrcVel, dst, -0.7f };
            Transport t; t.hasHost = true; t.playing = true;
            auto rr = run (x, q, 0.6, 0.0, {}, t, [] (int pos, int len, juce::MidiBuffer& m) { note (m, pos, len, 64, 0.05, 0.4); });
            if (! rr.ok || rr.maxPeak > 2.0f) { CHECK (false, "shape %d on target %d stays finite (peak %.2f)", shape, dst, (double) rr.maxPeak); return; }
        }
    CHECK (true, "every LFO shape on every target, synced and free, stays finite and in range");
}

static void testPlayModes()
{
    std::printf ("\nPLAY, LOOP and BOUNCE\n");
    auto tone = makeTone();   // 2 seconds long
    auto play = [&] (int mode, float speed, double off)
    {
        Engine e; e.prepare (kSr, kBlock); e.setSample (tone);
        EngineParams p; p.source = 1; p.keys = true; p.mix = 1.0f; p.bloom = 0.0f; p.playMode = mode; p.speed = speed;
        p.position = 0.0f; p.loopLen = 0.25f; p.releaseS = 0.1f;
        return run (e, p, 5.0, 0.0, {}, {}, [off] (int pos, int len, juce::MidiBuffer& m) { note (m, pos, len, 60, 0.0, off); });
    };
    const auto once = play (kPlay, 1.0f, 4.5);
    CHECK (once.ok && rmsAt (once.out, 0.5, 0.5) > 0.02f && rmsAt (once.out, 3.0, 1.0) < 1.0e-3f, "PLAY plays the sound once and the note ends with it");
    const auto twice = play (kPlay, 2.0f, 4.5);
    CHECK (twice.ok && rmsAt (twice.out, 1.6, 0.5) < 1.0e-3f, "at 200%% SPEED it's over in half the time");
    const auto loop = play (kLoop, 1.0f, 4.5);
    CHECK (loop.ok && rmsAt (loop.out, 3.5, 0.5) > 0.02f, "LOOP keeps going while the note is held");
    const auto bounce = play (kBounce, -1.5f, 4.5);
    CHECK (bounce.ok && rmsAt (bounce.out, 3.5, 0.5) > 0.02f, "BOUNCE backwards keeps going too");
    for (int mode : { kPlay, kLoop, kBounce })
    {
        Engine e; e.prepare (kSr, kBlock); e.setSample (tone);
        EngineParams p; p.source = 1; p.playMode = mode; p.speed = -2.0f; p.loopLen = 0.02f; p.position = 1.0f;
        auto r = run (e, p, 2.0, 0.0);
        CHECK (r.ok && r.maxPeak <= 1.0f && rmsAt (r.out, 1.0, 1.0) > 0.01f, "%s without KEYS plays on its own and stays in range", playModes()[(size_t) mode].c_str());
    }
}

static void testMpe()
{
    std::printf ("\nMPE\n");
    auto tone = makeTone();
    Engine e; e.prepare (kSr, kBlock); e.setSample (tone);
    EngineParams p; p.source = 1; p.keys = true; p.mpe = true; p.bendRange = 48; p.mod[0] = { kSrcPressure, kDstLevel, 1.0f };
    auto r = run (e, p, 2.0, 0.0, {}, {}, [] (int pos, int len, juce::MidiBuffer& m)
    {
        auto at = [&] (double t, juce::MidiMessage msg) { const int s = (int) (t * kSr); if (s >= pos && s < pos + len) m.addEvent (msg, s - pos); };
        at (0.1, juce::MidiMessage::noteOn (2, 60, 0.8f));
        at (0.2, juce::MidiMessage::noteOn (3, 64, 0.8f));
        at (0.5, juce::MidiMessage::pitchWheel (2, 16383));
        at (0.6, juce::MidiMessage::channelPressureChange (3, 120));
        at (0.7, juce::MidiMessage::controllerEvent (3, 74, 100));
        at (1.4, juce::MidiMessage::noteOff (2, 60));
        at (1.5, juce::MidiMessage::noteOff (3, 64));
    });
    CHECK (r.ok && r.maxPeak <= 2.0f && rmsAt (r.out, 0.8, 0.4) > 0.01f, "notes on their own channels play, bend and press without trouble");
}

static void testBuiltins()
{
    std::printf ("\nBUILT-IN SOUNDS\n");
    for (int i = 0; i < kNumBuiltins; ++i)
    {
        auto s = makeBuiltin (i, 48000.0);
        bool ok = s != nullptr && s->audio.getNumChannels() == 2 && s->audio.getNumSamples() > 48000 * 3 && finite (s->audio)
                  && (int) s->overview.size() == Engine::kOverviewBins;
        const float pk = ok ? s->audio.getMagnitude (0, s->audio.getNumSamples()) : 0.0f;
        CHECK (ok && pk > 0.3f && pk < 0.45f, "%s is made, finite and at a sensible level (peak %.2f)", builtinName (i), (double) pk);
    }
}

int main()
{
    testWindows();
    testSnap();
    testLiveCloud();
    testFreeze();
    testSample();
    testPitchAndReverse();
    testExtremes();
    testScan();
    testRise();
    testKeys();
    testStop();
    testSameAsBefore();
    testEnvelope();
    testFilter();
    testModulation();
    testPlayModes();
    testMpe();
    testBuiltins();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

JUCE_END_IGNORE_WARNINGS_GCC_LIKE
