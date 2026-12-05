// LUMN 0.4 - sound tests for the instrument engine and its built-in sounds. Run: ./LumnDspTests  (exit code 0 = all passed)
#include "dsp/Engine.h"
#include "dsp/Builtins.h"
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
    start = juce::jlimit (0, b.getNumSamples(), start);
    len = juce::jlimit (0, b.getNumSamples() - start, len);
    if (len <= 0) return 0.0f;
    double s = 0.0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = start; i < start + len; ++i) s += (double) b.getSample (c, i) * b.getSample (c, i);
    return (float) std::sqrt (s / (double) (len * b.getNumChannels()));
}
static float rmsAt (const juce::AudioBuffer<float>& b, double from, double len) { return rms (b, (int) (from * kSr), (int) (len * kSr)); }
static float maxStep (const juce::AudioBuffer<float>& b, int start, int len)
{
    float m = 0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = std::max (1, start); i < std::min (b.getNumSamples(), start + len); ++i)
            m = std::max (m, std::abs (b.getSample (c, i) - b.getSample (c, i - 1)));
    return m;
}

struct NoteEv { int note; double on, off; float vel = 0.8f; };

/** Plays notes through an engine block by block. onBlock may change the params before each block. */
static juce::AudioBuffer<float> play (Engine& e, EngineParams p, double seconds, std::vector<NoteEv> notes,
                                      std::function<void (int pos, EngineParams&, Transport&)> onBlock = {}, Transport t = {})
{
    const int total = (int) (kSr * seconds);
    juce::AudioBuffer<float> out (2, total), buf (2, kBlock);
    out.clear();
    for (int pos = 0; pos < total; pos += kBlock)
    {
        const int len = std::min (kBlock, total - pos);
        if (onBlock) onBlock (pos, p, t);
        juce::MidiBuffer mb;
        for (auto& n : notes)
        {
            const int on = (int) (n.on * kSr), off = (int) (n.off * kSr);
            if (on >= pos && on < pos + len) mb.addEvent (juce::MidiMessage::noteOn (1, n.note, n.vel), on - pos);
            if (off >= pos && off < pos + len) mb.addEvent (juce::MidiMessage::noteOff (1, n.note), off - pos);
        }
        buf.setSize (2, len, false, false, true);
        e.process (buf, p, t, &mb);
        if (t.playing) t.ppq += len / kSr * t.bpm / 60.0;
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, len);
    }
    return out;
}

/** The note an output plays, read the same way LUMN reads a loaded file. */
static float pitchOf (const juce::AudioBuffer<float>& b, double from, double len)
{
    SampleData s;
    s.sampleRate = kSr;
    const int n = (int) (len * kSr);
    s.audio.setSize (2, n);
    for (int c = 0; c < 2; ++c) s.audio.copyFrom (c, 0, b, c, (int) (from * kSr), n);
    return detectRootNote (s);
}

/** How well an output repeats at a note's period (0 = perfectly) and at half of it (an octave up). A note that
    plays true repeats at its period and clearly less well at half of it. */
struct NoteFit { double atNote = 1, atHalf = 1; bool good() const { return atNote < 0.3 && atHalf > atNote + 0.1; } };
static NoteFit fitNote (const juce::AudioBuffer<float>& b, double from, double len, int note)
{
    const int s0 = (int) (from * kSr), W = (int) (len * kSr);
    const double period = kSr / (440.0 * std::pow (2.0, (note - 69) / 12.0));
    std::vector<float> x ((size_t) (W + (int) period * 2 + 4));
    for (size_t i = 0; i < x.size(); ++i) x[i] = 0.5f * (b.getSample (0, s0 + (int) i) + b.getSample (1, s0 + (int) i));
    auto cmnd = [&] (double tau)
    {
        // the difference at tau (read between samples) against the average difference at shorter lags
        auto diff = [&] (double t)
        {
            const int ti = (int) t; const double fr = t - ti; double d = 0;
            for (int j = 0; j < W; ++j) { const double y = x[(size_t) (j + ti)] * (1 - fr) + x[(size_t) (j + ti + 1)] * fr; d += (x[(size_t) j] - y) * (x[(size_t) j] - y); }
            return d;
        };
        double mean = 0; int n = 0;
        for (double t = 1; t <= tau; t += std::max (1.0, tau / 40.0)) { mean += diff (t); ++n; }
        mean /= std::max (1, n);
        return mean > 0 ? diff (tau) / mean : 1.0;
    };
    // allow for a little detune: take the best lag within 15 cents
    NoteFit f;
    for (double c = -15; c <= 15; c += 5) f.atNote = std::min (f.atNote, cmnd (period * std::pow (2.0, c / 1200.0)));
    for (double c = -15; c <= 15; c += 5) f.atHalf = std::min (f.atHalf, cmnd (period * 0.5 * std::pow (2.0, c / 1200.0)));
    return f;
}

static std::shared_ptr<SampleData> builtin (int i) { return makeBuiltin (i, kSr); }

static Engine& fresh (std::shared_ptr<SampleData> s)
{
    static std::unique_ptr<Engine> e;
    e = std::make_unique<Engine>();
    e->prepare (kSr, kBlock);
    e->setSample (s);
    return *e;
}

static void testBuiltins()
{
    std::printf ("Built-in sounds\n");
    int tuned = 0, pitched = 0;
    for (int i = 0; i < kNumBuiltins; ++i)
    {
        auto s = builtin (i);
        const int len = s->audio.getNumSamples();
        bool ok = len == (int) (4 * kSr) && finite (s->audio);
        const float peak = s->audio.getMagnitude (0, len);
        float quietest = 1.0f;
        for (int q = 0; q < 4; ++q) quietest = std::min (quietest, rms (s->audio, q * len / 4 + 2400, len / 4 - 4800));
        CHECK (ok && std::abs (peak - 0.4f) < 0.01f && quietest > 0.004f, "%-14s %-7s peak %.2f, quietest quarter %.3f", builtinName (i), groupName (builtinGroup (i)), peak, quietest);
        const bool noisy = i == 3 || i == 26 || i == 31;   // breath and noise, no single pitch to find
        if (! noisy)
        {
            ++pitched;
            const float found = detectRootNote (*s);
            const float d = std::abs (found - builtinRoot (i));
            if (found >= 0 && (d < 0.5f || std::abs (d - 12.0f) < 0.5f || std::abs (d - 19.0f) < 0.5f)) ++tuned;
            else std::printf ("    (%s: found %.0f, root %.0f)\n", builtinName (i), found, builtinRoot (i));
        }
    }
    CHECK (tuned >= pitched - 4, "%d of %d pitched built-ins read as their root note (or an octave of it)", tuned, pitched);
    CHECK (builtinGroup (0) == 0 && builtinGroup (35) == 5 && builtinRoot (18) == 48.0f, "groups and roots line up");
}

static void testDetect()
{
    std::printf ("Finding the note of a loaded sound\n");
    for (float note : { 45.0f, 57.0f, 69.0f, 76.0f })
    {
        SampleData s; s.sampleRate = 44100.0;
        s.audio.setSize (2, 44100);
        const double hz = 440.0 * std::pow (2.0, (note - 69.0) / 12.0);
        for (int i = 0; i < 44100; ++i) { const float v = 0.3f * (float) (std::sin (2 * juce::MathConstants<double>::pi * hz * i / 44100.0) + 0.3 * std::sin (4 * juce::MathConstants<double>::pi * hz * i / 44100.0)); s.audio.setSample (0, i, v); s.audio.setSample (1, i, v); }
        CHECK (detectRootNote (s) == note, "a tone on note %.0f reads as %.0f", note, detectRootNote (s));
    }
    SampleData silent; silent.audio.setSize (2, 48000); silent.audio.clear();
    CHECK (detectRootNote (silent) < 0, "silence has no note");
}

static void testToneEngine()
{
    std::printf ("TONE engine\n");
    for (int b : { 0, 12, 24, 6, 18, 28 })
    {
        auto& e = fresh (builtin (b));
        EngineParams p; p.engine = kTone; p.reverb = 0; p.position = 0.15f;
        for (int note : { 48, 60, 69 })
        {
            e.reset();
            auto out = play (e, p, 1.2, { { note, 0.0, 1.0 } });
            const auto fit = fitNote (out, 0.3, 0.3, note);
            const float lvl = rmsAt (out, 0.3, 0.5);
            CHECK (finite (out) && fit.good() && lvl > 0.02f && out.getMagnitude (0, out.getNumSamples()) <= 1.0f,
                   "%-14s note %d plays true (repeats %.2f, an octave up %.2f), level %.3f", builtinName (b), note, fit.atNote, fit.atHalf, lvl);
        }
    }
    // a chord: three voices at once
    auto& e = fresh (builtin (0));
    EngineParams p; p.engine = kTone; p.reverb = 0;
    auto out = play (e, p, 1.0, { { 60, 0.0, 0.9 }, { 64, 0.0, 0.9 }, { 67, 0.0, 0.9 } });
    int sounding = 0;
    for (auto& v : e.shownVoices) if (v.note.load() >= 0) ++sounding;
    CHECK (finite (out) && rmsAt (out, 0.3, 0.4) > 0.03f, "a chord sounds (level %.3f, %d voices shown at the end)", rmsAt (out, 0.3, 0.4), sounding);
    // FORMANT and GRAIN change the colour, not the pitch
    for (float fmt : { -12.0f, 12.0f })
    {
        auto& e2 = fresh (builtin (24));
        EngineParams q; q.engine = kTone; q.reverb = 0; q.formantSt = fmt;
        auto o = play (e2, q, 1.0, { { 60, 0.0, 1.0 } });
        const auto fit = fitNote (o, 0.3, 0.3, 60);
        CHECK (fit.good(), "FORMANT %+.0f keeps the note (repeats %.2f, an octave up %.2f)", fmt, fit.atNote, fit.atHalf);
    }
}

static void testPadEngine()
{
    std::printf ("PAD engine\n");
    for (int b : { 0, 18, 24, 27 })
    {
        auto& e = fresh (builtin (b));
        EngineParams p; p.engine = kPad; p.reverb = 0; p.padJitter = 0.05f;
        for (int note : { 55, 64 })
        {
            e.reset();
            auto out = play (e, p, 1.5, { { note, 0.0, 1.3 } });
            const auto fit = fitNote (out, 0.5, 0.3, note);
            const float lvl = rmsAt (out, 0.5, 0.6);
            CHECK (finite (out) && fit.atNote < 0.35 && lvl > 0.02f, "%-14s note %d plays true (repeats %.2f), level %.3f", builtinName (b), note, fit.atNote, lvl);
        }
    }
    // octave layers and SPEED in both directions stay clean
    auto& e = fresh (builtin (5));
    EngineParams p; p.engine = kPad; p.oct[0] = p.oct[3] = p.oct[4] = true; p.layers = 1.0f; p.shimmer = 0.6f;
    for (float sp : { -1.0f, 0.0f, 1.0f })
    {
        e.reset(); p.padSpeed = sp;
        auto out = play (e, p, 1.5, { { 60, 0.0, 1.3 }, { 67, 0.2, 1.3 } });
        CHECK (finite (out) && out.getMagnitude (0, out.getNumSamples()) <= 1.0f && rmsAt (out, 0.5, 0.5) > 0.02f, "PAD with layers at SPEED %+.0f: level %.3f", sp, rmsAt (out, 0.5, 0.5));
    }
}

static void testEnvelopeAndRelease()
{
    std::printf ("Envelope\n");
    auto& e = fresh (builtin (0));
    EngineParams p; p.engine = kTone; p.reverb = 0; p.attackS = 0.3f; p.releaseS = 0.2f;
    auto out = play (e, p, 1.5, { { 60, 0.0, 0.6 } });
    CHECK (rmsAt (out, 0.0, 0.05) < rmsAt (out, 0.35, 0.1) * 0.5f, "a slow ATTACK swells in (%.3f then %.3f)", rmsAt (out, 0.0, 0.05), rmsAt (out, 0.35, 0.1));
    CHECK (rmsAt (out, 1.2, 0.2) < 0.001f, "the note is gone after RELEASE (%.5f)", rmsAt (out, 1.2, 0.2));
    CHECK (! e.anyVoiceActive(), "no voice is left playing");
    CHECK (maxStep (out, 0, out.getNumSamples()) < 0.2f, "no clicks (biggest step %.3f)", maxStep (out, 0, out.getNumSamples()));
}

static void testKeysModes()
{
    std::printf ("POLY, MONO and LEGATO\n");
    for (int mode : { kMono, kLegato })
    {
        auto& e = fresh (builtin (12));
        EngineParams p; p.engine = kTone; p.reverb = 0; p.keysMode = mode;
        int most = 0;
        auto out = play (e, p, 1.2, { { 60, 0.0, 1.0 }, { 67, 0.3, 0.7 } }, [&] (int, EngineParams&, Transport&)
        {
            int n = 0; for (auto& v : e.shownVoices) if (v.note.load() >= 0) ++n;
            most = std::max (most, n);
        });
        const float during = pitchOf (out, 0.4, 0.25), after = pitchOf (out, 0.8, 0.15);
        CHECK (finite (out) && std::abs (during - 67) < 0.5f && std::abs (after - 60) < 0.5f && most <= 1,
               "%s: plays 67 over 60 (%.0f), back to 60 on release (%.0f), one voice", mode == kMono ? "MONO" : "LEGATO", during, after);
    }
    auto& e = fresh (builtin (0));
    EngineParams p; p.engine = kTone; p.voices = 2;
    int most = 0;
    play (e, p, 0.8, { { 60, 0.0, 0.7 }, { 64, 0.1, 0.7 }, { 67, 0.2, 0.7 }, { 71, 0.3, 0.7 } }, [&] (int pos, EngineParams&, Transport&)
    {
        if (pos < (int) (0.35 * kSr)) return;
        int n = 0; for (auto& v : e.shownVoices) if (v.note.load() >= 0 && v.level.load() > 0.05f) ++n;
        most = std::max (most, n);
    });
    CHECK (most <= 3, "VOICES 2 keeps to two held notes (%d shown, a stolen one fading)", most);
}

static void testGlide()
{
    std::printf ("GLIDE\n");
    auto& e = fresh (builtin (13));
    EngineParams p; p.engine = kTone; p.reverb = 0; p.keysMode = kLegato; p.glideMs = 600.0f;
    auto out = play (e, p, 1.6, { { 48, 0.0, 1.5 }, { 60, 0.5, 1.5 } });
    const float mid = pitchOf (out, 0.6, 0.1), end = pitchOf (out, 1.3, 0.15);
    CHECK (mid > 48.5f && mid < 59.5f && std::abs (end - 60) < 0.5f, "slides from 48 to 60 (%.0f on the way, %.0f at the end)", mid, end);
}

static void testFilterAndFx()
{
    std::printf ("Filter and effects\n");
    auto& e = fresh (builtin (12));
    EngineParams p; p.engine = kTone; p.reverb = 0;
    auto open = play (e, p, 0.8, { { 60, 0.0, 0.7 } });
    e.reset(); p.cutoffHz = 300.0f;
    auto shut = play (e, p, 0.8, { { 60, 0.0, 0.7 } });
    CHECK (rmsAt (shut, 0.3, 0.3) < rmsAt (open, 0.3, 0.3) * 0.7f, "CUTOFF at 300 Hz darkens it (%.3f vs %.3f)", rmsAt (shut, 0.3, 0.3), rmsAt (open, 0.3, 0.3));

    for (int ft : { kBand, kHigh, kVowel })
    {
        e.reset(); p.cutoffHz = 1200.0f; p.filterType = ft; p.resonance = 0.9f;
        auto o = play (e, p, 0.8, { { 60, 0.0, 0.7 } });
        CHECK (finite (o) && o.getMagnitude (0, o.getNumSamples()) <= 1.0f && rmsAt (o, 0.3, 0.3) > 0.005f, "filter type %d at full resonance is safe (%.3f)", ft, rmsAt (o, 0.3, 0.3));
    }

    EngineParams dry; dry.engine = kTone; dry.reverb = 0;
    EngineParams wet = dry; wet.reverb = 1.0f; wet.delay = 0.6f; wet.shimmer = 0.7f; wet.chorus = 0.8f; wet.drive = 0.8f; wet.width = 2.0f;
    auto& e2 = fresh (builtin (0));
    auto a = play (e2, dry, 2.5, { { 60, 0.0, 0.5 } });
    e2.reset();
    auto b = play (e2, wet, 2.5, { { 60, 0.0, 0.5 } });
    CHECK (rmsAt (b, 1.5, 0.5) > 0.002f && rmsAt (a, 1.5, 0.5) < 0.0005f, "REVERB and DELAY ring on after the note (%.4f vs %.5f dry)", rmsAt (b, 1.5, 0.5), rmsAt (a, 1.5, 0.5));
    CHECK (finite (b) && b.getMagnitude (0, b.getNumSamples()) <= 1.0f, "all effects at once never clip past full scale (peak %.2f)", b.getMagnitude (0, b.getNumSamples()));
}

static void testModsAndSync()
{
    std::printf ("Motion and tempo\n");
    auto& e = fresh (builtin (0));
    EngineParams p; p.engine = kTone; p.reverb = 0;
    p.lfo[0].rateHz = 3.0f;
    p.mod[0] = { kSrcLfo1, kDstPosition, 1.0f };
    p.mod[1] = { kSrcLfo2, kDstCutoff, 1.0f };
    p.mod[2] = { kSrcEnv, kDstPitch, 0.5f };
    auto out = play (e, p, 1.0, { { 60, 0.0, 0.9 } });
    CHECK (finite (out) && rmsAt (out, 0.3, 0.4) > 0.01f, "mods on POSITION, CUTOFF and PITCH play safely");
    float lmin = 1, lmax = -1;
    play (e, p, 0.8, {}, [&] (int, EngineParams&, Transport&) { lmin = std::min (lmin, e.shownLfo[0].load()); lmax = std::max (lmax, e.shownLfo[0].load()); });
    CHECK (lmax - lmin > 1.0f, "LFO 1 swings (%.2f to %.2f)", lmin, lmax);

    Transport t; t.hasHost = true; t.playing = true; t.bpm = 140.0;
    EngineParams q; q.engine = kTone; q.scan = 0.8f; q.scanRate = 2;
    auto o = play (e, q, 1.0, { { 60, 0.0, 0.9 } }, {}, t);
    CHECK (finite (o) && e.hostSync.load() && std::abs (e.bpm.load() - 140.0f) < 0.1f, "follows the host's tempo (%.0f bpm)", e.bpm.load());
}

static void testSampleSwap()
{
    std::printf ("Changing the sound while playing\n");
    auto& e = fresh (builtin (0));
    EngineParams p; p.engine = kTone; p.reverb = 0;
    for (int eng : { kTone, kPad })
    {
        e.reset(); p.engine = eng;
        auto out = play (e, p, 1.2, { { 60, 0.0, 1.1 } }, [&] (int pos, EngineParams&, Transport&)
        {
            if (pos == 25 * kBlock) e.setSample (builtin (24));
            if (pos == 50 * kBlock) e.setSample (builtin (18));
        });
        CHECK (finite (out) && maxStep (out, 24 * kBlock, 30 * kBlock) < 0.25f, "%s: swaps the sound mid-note without a click (step %.3f)", eng == kTone ? "TONE" : "PAD", maxStep (out, 24 * kBlock, 30 * kBlock));
    }
    // no sound at all: silence, no crash
    auto& e2 = fresh (nullptr);
    auto out = play (e2, p, 0.3, { { 60, 0.0, 0.2 } });
    CHECK (finite (out) && out.getMagnitude (0, out.getNumSamples()) < 1.0e-6f, "with no sound loaded it stays silent");
}

static void testExtremes()
{
    std::printf ("Everything at its limits\n");
    juce::Random r (7);
    bool allOk = true;
    float worst = 0.0f;
    for (int run = 0; run < 24; ++run)
    {
        auto& e = fresh (builtin (r.nextInt (kNumBuiltins)));
        EngineParams p;
        p.engine = r.nextInt (2);
        p.voices = 1 + r.nextInt (16);
        p.position = r.nextFloat(); p.scan = r.nextFloat(); p.scanRate = r.nextInt ((int) scanRates().size());
        p.formantSt = r.nextFloat() * 24 - 12; p.grainCycles = 1 + r.nextFloat() * 5;
        p.padSpeed = r.nextFloat() * 2 - 1; p.padSizeMs = 20 + r.nextFloat() * 980; p.padJitter = r.nextFloat();
        for (auto& o : p.oct) o = r.nextBool();
        p.layers = r.nextFloat();
        p.unison = 1 + r.nextInt (7); p.detuneCt = r.nextFloat() * 50; p.drift = r.nextFloat(); p.glideMs = r.nextFloat() * 2000;
        p.keysMode = r.nextInt (3);
        p.fm = r.nextFloat(); p.fmRatio = (float) fmRatioValue (r.nextInt ((int) fmRatios().size())); p.chaos = r.nextFloat(); p.noise = r.nextFloat();
        p.attackS = 0.001f + r.nextFloat(); p.decayS = 0.01f + r.nextFloat(); p.sustain = r.nextFloat(); p.releaseS = 0.005f + r.nextFloat();
        p.filterType = r.nextInt ((int) filterTypes().size()); p.cutoffHz = 20 + r.nextFloat() * 19980; p.resonance = r.nextFloat(); p.filterEnv = r.nextFloat() * 2 - 1;
        p.drive = r.nextFloat(); p.chorus = r.nextFloat(); p.delay = r.nextFloat(); p.reverb = r.nextFloat(); p.shimmer = r.nextFloat(); p.width = r.nextFloat() * 2;
        p.delayTime = r.nextInt ((int) delayTimes().size());
        for (auto& m : p.mod) { m.src = r.nextInt (kNumModSources); m.dst = r.nextInt (kNumModTargets); m.amt = r.nextFloat() * 2 - 1; }
        for (auto& l : p.lfo) { l.shape = r.nextInt ((int) lfoShapes().size()); l.rateHz = 0.05f + r.nextFloat() * 20; }
        std::vector<NoteEv> notes;
        for (int k = 0; k < 6; ++k) { const double on = r.nextFloat() * 1.0; notes.push_back ({ 24 + r.nextInt (84), on, on + 0.1 + r.nextFloat() }); }
        auto out = play (e, p, 2.0, notes);
        const float pk = out.getMagnitude (0, out.getNumSamples());
        worst = std::max (worst, pk);
        if (! finite (out) || pk > 1.0f) allOk = false;
    }
    CHECK (allOk, "24 random settings with random notes: no NaN, never past full scale (loudest %.2f)", worst);
}

static void testSpeed()
{
    std::printf ("Speed\n");
    auto& e = fresh (builtin (0));
    EngineParams p; p.engine = kTone; p.unison = 7; p.oct[0] = p.oct[3] = true; p.reverb = 0.6f; p.chorus = 0.5f; p.delay = 0.4f;
    std::vector<NoteEv> chord;
    for (int k = 0; k < 8; ++k) chord.push_back ({ 48 + k * 4, 0.0, 9.0 });
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    play (e, p, 4.0, chord);
    const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
    CHECK (ms < 4000.0, "8 notes x 7 unison with octaves: 4 s of sound in %.0f ms (%.0f%% of real time)", ms, ms / 40.0);
}

int main()
{
    testDetect();
    testBuiltins();
    testToneEngine();
    testPadEngine();
    testEnvelopeAndRelease();
    testKeysModes();
    testGlide();
    testFilterAndFx();
    testModsAndSync();
    testSampleSwap();
    testExtremes();
    testSpeed();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
