#include "Engine.h"

namespace lumn
{
namespace
{
constexpr float kPi = 3.14159265358979f;
inline float softClip (float x)
{
    const float a = std::abs (x);
    if (a <= 0.95f) return x;
    const float y = 0.95f + 0.05f * std::tanh ((a - 0.95f) / 0.05f);
    return x < 0.0f ? -y : y;
}
inline float reflect01 (float x)
{
    x = std::fmod (std::abs (x), 2.0f);
    return x > 1.0f ? 2.0f - x : x;
}
} // namespace

Engine::Engine()
{
    for (auto& g : grains) g.active = false;
    for (auto& n : shownNotes) n = -1;
    for (auto& l : shownLfo) l = 0.0f;
    for (auto& m : shownMod) m = 0.0f;
}

void Engine::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    maxBlock = std::max (32, maxBlock);
    liveCap = (int) std::ceil (kLiveSeconds * sr) + maxBlock + 64;
    live.setSize (2, liveCap, false, true, false);
    binSize = std::max (1, liveCap / kOverviewBins);
    wet.setSize (2, maxBlock, false, true, false);
    dry.setSize (2, maxBlock, false, true, false);
    reverb.setSampleRate (sr);
    for (auto* s : { &mixS, &inS, &outS, &toneS, &widthS, &bloomS }) s->reset (sr, 0.05);
    toneCoef = 1.0f - std::exp (-2.0f * kPi * 700.0f / (float) sr);
    svf.prepare ({ sr, (juce::uint32) maxBlock, 2 });
    followAtt = 1.0f - std::exp (-1.0f / (0.005f * (float) sr));
    followRel = 1.0f - std::exp (-1.0f / (0.15f * (float) sr));
    reset();
}

void Engine::reset()
{
    live.clear();
    writePos = 0;
    filled = 0;
    liveOverview.fill (0.0f);
    for (auto& g : grains) g.active = false;
    untilNext = 0;
    for (auto& v : voices) v = Voice();
    for (auto& sn : shownNotes) sn = -1;
    sustainPedal = false;
    bendSemis = 0.0f;
    reverb.reset();
    toneLpL = toneLpR = 0;
    lastGo = false;
    riseState = 0; riseProgress = 0; riseK = 0;
    lastPpq = -1;
    numShown = 0;
    filledSeconds = 0;
    oldSample.reset(); oldFadeLeft = 0;
    runGain = 1.0f; wasRunning = true;
    headG = 0.0; dirG = 1; lastMode = 0; lastPosition = -1.0f;
    svf.reset(); lastFilterType = 0;
    lfoPhase.fill (0.0); lfoHeld.fill (0.0f); lfoNow.fill (0.0f);
    modWheel = chanPressure = chanSlide = lastVel = 0.0f;
    chBend.fill (0.0f); chPress.fill (0.0f); chSlide.fill (0.0f);
    inFollow = 0.0f;
    samplesDone = 0;
}

float Engine::window (int shape, float t)
{
    t = juce::jlimit (0.0f, 1.0f, t);
    switch (shape)
    {
        case 0: return 0.5f - 0.5f * std::cos (2.0f * kPi * t);
        case 1:
        {
            constexpr float e0 = 0.0076f;   // the bell's value at its ends, taken off so it starts and ends at zero
            const float u = (t - 0.5f) / 0.16f;
            return std::max (0.0f, (std::exp (-0.5f * u * u) - e0) / (1.0f - e0));
        }
        case 2:
        {
            constexpr float a = 0.02f;
            return t < a ? t / a : std::pow (1.0f - (t - a) / (1.0f - a), 2.5f);
        }
        default: return window (2, 1.0f - t);
    }
}

float Engine::snapSemis (float st, int scale)
{
    if (scale <= 0) return st;
    static const std::vector<int> scales[] = {
        {}, { 0, 2, 4, 5, 7, 9, 11, 12 }, { 0, 2, 3, 5, 7, 8, 10, 12 }, { 0, 2, 4, 7, 9, 12 }, { 0, 12 } };
    const auto& s = scales[std::clamp (scale, 1, 4)];
    const float oct = std::floor (st / 12.0f);
    const float within = st - oct * 12.0f;
    float best = 0.0f, bestD = 1.0e9f;
    for (int n : s)
        if (const float d = std::abs (within - (float) n); d < bestD) { bestD = d; best = (float) n; }
    return oct * 12.0f + best;
}

float Engine::readLive (int ch, double idx) const
{
    const int i0 = (int) std::floor (idx);
    const float f = (float) (idx - i0);
    int a = i0 % liveCap; if (a < 0) a += liveCap;
    const int b = a + 1 < liveCap ? a + 1 : 0;
    const float* d = live.getReadPointer (ch);
    return d[a] + (d[b] - d[a]) * f;
}

float Engine::readSample (const SampleData& s, int ch, double idx) const
{
    const int n = s.audio.getNumSamples();
    const int i0 = juce::jlimit (0, n - 1, (int) std::floor (idx));
    const int i1 = std::min (n - 1, i0 + 1);
    const float f = (float) (idx - std::floor (idx));
    const float* d = s.audio.getReadPointer (std::min (ch, s.audio.getNumChannels() - 1));
    return d[i0] + (d[i1] - d[i0]) * f;
}

float Engine::copyOverview (std::vector<float>& out) const
{
    out.assign ((size_t) kOverviewBins, 0.0f);
    if (shownSourceSample.load())
    {
        if (auto s = getSample(); s != nullptr && (int) s->overview.size() == kOverviewBins)
        {
            out = s->overview;
            return (float) (s->audio.getNumSamples() / s->sampleRate);
        }
        return 0.0f;
    }
    const int wb = std::min (kOverviewBins - 1, writePos / binSize);
    for (int i = 0; i < kOverviewBins; ++i)
        out[(size_t) i] = liveOverview[(size_t) ((wb + 1 + i) % kOverviewBins)];
    return (float) kLiveSeconds;
}

void Engine::updateRise (const EngineParams& p, const Transport& t, int n)
{
    const bool edge = p.go && ! lastGo;
    lastGo = p.go;
    const double barQ = (double) t.numerator * 4.0 / (double) t.denominator;
    const double lenQ = (double) riseBars (p.riseBarsIndex) * barQ;
    const bool hostClock = t.hasHost && t.playing;
    const double bpmNow = t.bpm > 1.0 ? t.bpm : 120.0;
    int state = riseState.load();

    if (edge)
    {
        if (state != 0) state = 0;   // pressing GO again stops the rise
        else if (hostClock)
        {
            const double b = std::floor (t.ppq / barQ);
            const double since = t.ppq - b * barQ;
            riseStartPpq = since <= 0.25 ? b * barQ : (b + 1.0) * barQ;
            riseLenQ = lenQ;
            riseOnHost = true;
            state = 1;
        }
        else
        {
            riseSeconds = lenQ * 60.0 / bpmNow;
            riseElapsed = 0;
            riseOnHost = false;
            state = 2;
        }
    }

    float progress = 0.0f;
    if (state != 0)
    {
        if (riseOnHost)
        {
            const double expected = (double) n / sr * bpmNow / 60.0;
            const bool jumped = lastPpq >= 0.0 && std::abs (t.ppq - (lastPpq + expected)) > 0.25;
            if (! hostClock || jumped) state = 0;
            else
            {
                const double pr = (t.ppq - riseStartPpq) / std::max (1.0e-6, riseLenQ);
                state = pr < 0.0 ? 1 : 2;
                progress = (float) juce::jlimit (0.0, 1.0, pr);
                if (pr >= 1.0) state = 0;   // the drop
            }
        }
        else
        {
            riseElapsed += (double) n / sr;
            const double pr = riseElapsed / std::max (1.0e-6, riseSeconds);
            progress = (float) juce::jlimit (0.0, 1.0, pr);
            if (pr >= 1.0) state = 0;
        }
    }
    lastPpq = hostClock ? t.ppq : -1.0;
    riseState = state;
    riseProgress = state == 2 ? progress : 0.0f;
    if (state == 2) riseK = progress;
    else riseK = std::max (0.0f, riseK - (float) n / (float) (0.06 * sr));   // after the drop it falls back quickly
}

void Engine::noteOn (int note, float vel, int channel)
{
    ++notesSeen;
    lastVel = juce::jlimit (0.0f, 1.0f, vel);
    lastNoteOn = (int) ((samplesDone + midiOffset) & 0x7fffffff);
    Voice* v = nullptr;
    for (auto& c : voices) if (c.active && c.note == note && (! curMpe || c.channel == channel)) { v = &c; break; }     // the same key again
    if (v == nullptr) for (auto& c : voices) if (! c.active) { v = &c; break; }
    if (v == nullptr)
    {
        // all eight in use: take over a released note first, else the oldest
        for (auto& c : voices) if (! c.held && (v == nullptr || c.env < v->env)) v = &c;
        if (v == nullptr) for (auto& c : voices) if (v == nullptr || c.order < v->order) v = &c;
        const int idx = (int) (v - voices.data());
        for (auto& g : grains) if (g.active && g.voice == idx) g.active = false;
        v->env = 0.0f;
    }
    if (! v->active) { v->env = 0.0f; v->untilNext = 0.0; }
    v->active = true;
    v->held = true;
    v->sustained = false;
    v->note = note;
    v->vel = juce::jlimit (0.0f, 1.0f, vel);
    v->order = ++voiceCounter;
    v->decaying = false;
    v->head = -1.0;
    v->dir = 1;
    v->channel = channel;
}

void Engine::noteOff (int note, int channel)
{
    for (auto& v : voices)
        if (v.active && v.held && v.note == note && (! curMpe || v.channel == channel))
        {
            v.held = false;
            v.sustained = sustainPedal;
        }
}

void Engine::releaseAll (bool sustainOnly)
{
    for (auto& v : voices)
    {
        if (! v.active) continue;
        if (sustainOnly) v.sustained = false;
        else v.held = v.sustained = false;
    }
}

void Engine::handleMidi (const juce::MidiMessage& m)
{
    const int ch = juce::jlimit (1, 16, m.getChannel());
    const bool perNote = curMpe && ch != 1;   // MPE: channel 1 speaks for every note, the others for one note each
    if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity(), ch);
    else if (m.isNoteOff()) noteOff (m.getNoteNumber(), ch);
    else if (m.isSustainPedalOn()) sustainPedal = true;
    else if (m.isSustainPedalOff()) { sustainPedal = false; releaseAll (true); }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) { sustainPedal = false; releaseAll (false); }
    else if (m.isPitchWheel())
    {
        if (perNote) chBend[(size_t) ch - 1] = 48.0f * (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
        else bendSemis = curBendRange * (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    }
    else if (m.isChannelPressure())
    {
        const float v = (float) m.getChannelPressureValue() / 127.0f;
        if (perNote) chPress[(size_t) ch - 1] = v; else chanPressure = v;
    }
    else if (m.isAftertouch()) chanPressure = (float) m.getAfterTouchValue() / 127.0f;
    else if (m.isController())
    {
        const float v = (float) m.getControllerValue() / 127.0f;
        if (m.getControllerNumber() == 1) modWheel = v;
        else if (m.getControllerNumber() == 74) { if (perNote) chSlide[(size_t) ch - 1] = v; else chanSlide = v; }
    }
}

void Engine::advanceHead (double& h, int& dir, double step, int mode, double lo, double hi, double startAt, bool& ended) const
{
    h += step * (double) dir;
    const double w = std::max (1.0e-6, hi - lo);
    switch (mode)
    {
        case kPlay:
            if (h > 1.0 || h < 0.0) { ended = true; h = startAt; }
            break;
        case kLoop:
            if (h > hi) h = lo + std::fmod (h - lo, w);
            else if (h < lo) h = hi - std::fmod (lo - h, w);
            break;
        case kBounce:
            for (int k = 0; k < 4 && (h > hi || h < lo); ++k)
            {
                if (h > hi) { h = hi - (h - hi); dir = -dir; }
                if (h < lo) { h = lo + (lo - h); dir = -dir; }
            }
            h = juce::jlimit (lo, hi, h);
            break;
        default: break;
    }
}

float Engine::applyMods (const EngineParams& p, EngineParams& pm, const Transport& t, int offset, int count)
{
    // the LFOs move on, synced to the host's beat when SYNC is set
    const double bpmNow = t.bpm > 1.0 ? t.bpm : 120.0;
    for (int k = 0; k < kNumLfos; ++k)
    {
        const auto& l = p.lfo[(size_t) k];
        const double q = lfoSyncQuarters (l.sync);
        double ph = lfoPhase[(size_t) k];
        double next;
        if (q > 0.0 && t.hasHost && t.playing)
            next = std::fmod (std::max (0.0, t.ppq + (double) offset / sr * bpmNow / 60.0) / q, 1.0);
        else
        {
            const double hz = q > 0.0 ? bpmNow / 60.0 / q : (double) l.rateHz;
            next = std::fmod (ph + hz * (double) count / sr, 1.0);
        }
        if (next < ph) lfoHeld[(size_t) k] = lfoRng.nextFloat() * 2.0f - 1.0f;   // a new cycle: RANDOM picks again
        lfoPhase[(size_t) k] = next;
        const float x = (float) next;
        float v = 0.0f;
        switch (l.shape)
        {
            case 0: v = std::sin (2.0f * kPi * x); break;
            case 1: v = 1.0f - 4.0f * std::abs (x - 0.5f); break;          // starts low, peaks halfway
            case 2: v = 2.0f * x - 1.0f; break;
            case 3: v = x < 0.5f ? 1.0f : -1.0f; break;
            default: v = lfoHeld[(size_t) k]; break;
        }
        lfoNow[(size_t) k] = v;
    }

    pm = p;
    float level = 1.0f;
    bool any = false;
    for (const auto& md : p.mod) if (md.src != kSrcOff && md.dst != kDstOff && md.amt != 0.0f) { any = true; break; }
    if (! any)
    {
        for (auto& m : shownMod) m = 0.0f;
        return level;
    }

    // the sources, each -1..1 (LFOs) or 0..1
    float env = 0.0f, press = chanPressure, slide = chanSlide;
    if (p.keys)
    {
        for (auto& v : voices) if (v.active) env = std::max (env, v.env);
        if (curMpe)
        {
            press = slide = 0.0f;
            for (auto& v : voices)
                if (v.active && (v.held || v.sustained))
                {
                    press = std::max (press, chPress[(size_t) v.channel - 1]);
                    slide = std::max (slide, chSlide[(size_t) v.channel - 1]);
                }
        }
    }
    else env = std::min (1.0f, inFollow * 2.5f);
    const float src[kNumModSources] = { 0.0f, lfoNow[0], lfoNow[1], env, lastVel, modWheel, press, slide };

    static const std::array<const ParamDef*, kNumModTargets> targetDefs = []
    {
        std::array<const ParamDef*, kNumModTargets> d {};
        for (int k = 0; k < kNumModTargets; ++k) d[(size_t) k] = *modTargetParam (k) != 0 ? findDef (modTargetParam (k)) : nullptr;
        return d;
    }();
    for (size_t r = 0; r < p.mod.size(); ++r)
    {
        const auto& md = p.mod[r];
        shownMod[r] = 0.0f;
        if (md.src <= kSrcOff || md.src >= kNumModSources || md.dst <= kDstOff || md.dst >= kNumModTargets || md.amt == 0.0f) continue;
        const float a = md.amt * src[md.src];
        shownMod[r] = juce::jlimit (-1.0f, 1.0f, a);
        const auto* def = targetDefs[(size_t) md.dst];
        auto nudge = [&a, def] (float& field, const char*, float unitScale)
        {
            if (def != nullptr) field = fromNorm (*def, toNorm (*def, field / unitScale) + a) * unitScale;
        };
        switch (md.dst)
        {
            case kDstSize:      nudge (pm.sizeMs, "grain_size", 1.0f); break;
            case kDstDensity:   nudge (pm.density, "density", 1.0f); break;
            case kDstSpray:     nudge (pm.sprayMs, "spray", 1.0f); break;
            case kDstPosition:  nudge (pm.position, "position", 0.01f); break;
            case kDstPitch:     pm.pitchSt = juce::jlimit (-36.0f, 36.0f, pm.pitchSt + 12.0f * a); break;
            case kDstDrift:     nudge (pm.driftCt, "drift", 1.0f); break;
            case kDstReverse:   nudge (pm.reverse, "reverse", 0.01f); break;
            case kDstCutoff:    nudge (pm.cutoffHz, "cutoff", 1.0f); break;
            case kDstResonance: nudge (pm.resonance, "resonance", 0.01f); break;
            case kDstTone:      nudge (pm.tone, "tone", 0.01f); break;
            case kDstBloom:     nudge (pm.bloom, "bloom", 0.01f); break;
            case kDstWidth:     nudge (pm.width, "width", 0.01f); break;
            case kDstMix:       nudge (pm.mix, "mix", 0.01f); break;
            case kDstSpeed:     nudge (pm.speed, "speed", 0.01f); break;
            case kDstLevel:     level = juce::jlimit (0.0f, 2.0f, level * (1.0f + a)); break;
            default: break;
        }
    }
    return level;
}

void Engine::startGrain (const EngineParams& p, float rk, const SampleData* smp, double centreFrac, float noteSemis, int voice)
{
    const bool useSample = p.source == 1;
    if (useSample && smp == nullptr) return;
    int lenS = (int) (p.sizeMs * (1.0f - 0.5f * rk) * 0.001f * (float) sr);

    // pitch: the knob (snapped), a layer picked at random, then a little drift and the rise
    float semis = snapSemis (p.pitchSt, p.snap);
    float choices[kNumLayers + 1] = { 0.0f };
    int nc = 1;
    for (int i = 0; i < kNumLayers; ++i) if (p.layers[(size_t) i]) choices[nc++] = layerSemis (i);
    semis += choices[rng.nextInt (nc)];
    semis += p.driftCt * 0.01f * (rng.nextFloat() * 2.0f - 1.0f);
    semis += 12.0f * rk * rk;
    semis += noteSemis;
    const double rateK = useSample ? smp->sampleRate / sr : 1.0;
    const double step = std::pow (2.0, (double) semis / 12.0) * rateK;

    double L;
    if (useSample) L = (double) smp->audio.getNumSamples();
    else L = (double) std::min (filled, liveCap - 1 - 2 * std::max (lenS, 1) * 4 - wet.getNumSamples());
    if (L < sr * 0.05) return;
    lenS = juce::jlimit (16, std::max (16, (int) (L / 3.0 / std::max (1.0, step))), lenS);
    const double span = (double) lenS * step;
    if (L - span - 4.0 < 0.0) return;

    const double centre = centreFrac * L;   // CLOUD: the scanned position, set per block. PLAY, LOOP, BOUNCE: the head
    const double srcRate = useSample ? smp->sampleRate : sr;   // spray is counted in the source's own samples
    const double spray = (double) p.sprayMs * 0.001 * srcRate * (rng.nextDouble() * 2.0 - 1.0);
    const double start = juce::jlimit (0.0, L - span - 4.0, centre + spray - span * 0.5);

    Grain* g = nullptr;
    for (auto& c : grains) if (! c.active) { g = &c; break; }
    if (g == nullptr) return;

    g->active = true;
    g->fromSample = useSample;
    g->fromOld = false;
    g->rev = rng.nextFloat() < p.reverse;
    g->length = lenS;
    g->age = 0;
    g->shape = p.shape;
    g->semis = semis;
    g->voice = voice;
    const double base = useSample ? start : (double) writePos - L + start;   // live: a place in the ring
    g->pos = g->rev ? base + span : base;
    g->step = g->rev ? -step : step;
    const float spreadK = std::min (1.0f, p.width);
    const float pan = (rng.nextFloat() * 2.0f - 1.0f) * spreadK;
    const float overlap = std::max (1.0f, p.density * (1.0f + 2.0f * rk) * (float) lenS / (float) sr * 0.6f);
    const float norm = 1.0f / std::sqrt (overlap);
    g->gainL = std::min (1.0f, 1.0f - pan) * norm;
    g->gainR = std::min (1.0f, 1.0f + pan) * norm;
    // where the grain sits on the screen's picture of the source
    const double mid = start + span * 0.5;
    g->shownPos = useSample ? (float) (mid / L)
                            : (float) (1.0 - (L - mid) / (double) liveCap);
}

void Engine::process (juce::AudioBuffer<float>& buffer, const EngineParams& p, const Transport& t, const juce::MidiBuffer* midi)
{
    const int n = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();
    if (n <= 0 || nch <= 0) return;
    if (n > wet.getNumSamples()) { wet.setSize (2, n, false, false, true); dry.setSize (2, n, false, false, true); }

    bpm = (float) (t.bpm > 1.0 ? t.bpm : 120.0);
    hostSync = t.hasHost;
    inS.setTargetValue (juce::Decibels::decibelsToGain (p.inDb));
    outS.setTargetValue (juce::Decibels::decibelsToGain (p.outDb));
    curMpe = p.mpe;
    curBendRange = p.bendRange;

    // ---- input: keep the dry sound and record it into the last 8 seconds
    float inPk = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float g = inS.getNextValue();
        const float l = buffer.getSample (0, i) * g;
        const float r = (nch > 1 ? buffer.getSample (1, i) : buffer.getSample (0, i)) * g;
        dry.setSample (0, i, l);
        dry.setSample (1, i, r);
        const float a = std::max (std::abs (l), std::abs (r));
        inPk = std::max (inPk, a);
        inFollow += (a > inFollow ? followAtt : followRel) * (a - inFollow);   // the ENVELOPE source with KEYS off
    }
    if (! p.freeze)
    {
        for (int i = 0; i < n; ++i)
        {
            const float l = dry.getSample (0, i), r = dry.getSample (1, i);
            live.setSample (0, writePos, l);
            live.setSample (1, writePos, r);
            const int bin = std::min (kOverviewBins - 1, writePos / binSize);
            if (writePos % binSize == 0) liveOverview[(size_t) bin] = 0.0f;
            liveOverview[(size_t) bin] = std::max (liveOverview[(size_t) bin], std::max (std::abs (l), std::abs (r)));
            if (++writePos >= liveCap) writePos = 0;
            if (filled < liveCap - 1) ++filled;
        }
    }
    inLevel = std::max (inPk, inLevel.load() * 0.9f);
    filledSeconds = (float) (filled / sr);

    // ---- rise and scan
    updateRise (p, t, n);
    const float rk = riseK;
    const double bpmNow = t.bpm > 1.0 ? t.bpm : 120.0;
    float phase = 0.0f;
    if (p.scan == 4)
    {
        scanPhaseFree = std::fmod (scanPhaseFree + (double) n / sr / 8.0, 1.0);
        phase = (float) scanPhaseFree;
    }
    else if (p.scan > 0)
    {
        const double q = scanQuarters (p.scan);
        if (t.hasHost && t.playing) phase = (float) (std::fmod (std::max (0.0, t.ppq), q) / q);
        else
        {
            scanPhaseFree = std::fmod (scanPhaseFree + (double) n / sr * bpmNow / 60.0 / q, 1.0);
            phase = (float) scanPhaseFree;
        }
    }
    const float tri = p.scan == 0 ? 0.5f : 1.0f - std::abs (2.0f * phase - 1.0f);
    float cloudPos = reflect01 (p.position + 0.35f * (tri - 0.5f));
    shownPosition = cloudPos;

    auto smp = getSample();
    // a cleared or replaced sound: its grains fade out over a moment instead of stopping dead
    if (smp != lastSample)
    {
        bool any = false;
        for (auto& g : grains)
        {
            if (g.fromOld) g.active = false;   // a sound already fading goes now
            else if (g.active && g.fromSample) { g.fromOld = true; any = true; }
        }
        oldSample.reset();
        oldFadeLeft = 0;
        if (any)
        {
            oldSample = lastSample;
            oldFadeLen = oldFadeLeft = std::max (1, (int) (kSwapFadeS * sr));
        }
        lastSample = smp;
    }
    const bool useSample = p.source == 1;

    // ---- PLAY, LOOP and BOUNCE: a head that moves through the sound
    const int mode = juce::jlimit (0, 3, p.playMode);
    const double srcLen = useSample ? (smp ? (double) smp->audio.getNumSamples() : 1.0) : (double) std::max (1, filled);
    const double rateK = useSample && smp ? smp->sampleRate / sr : 1.0;
    auto windowFor = [mode] (const EngineParams& q, double& lo, double& hi, double& startAt)
    {
        const double len = juce::jlimit (0.02, 1.0, (double) q.loopLen);
        if (mode == kLoop || mode == kBounce)
        {
            lo = juce::jlimit (0.0, 1.0 - len, (double) q.position);
            hi = lo + len;
        }
        else { lo = 0.0; hi = 1.0; }
        startAt = mode == kPlay ? (double) juce::jlimit (0.0f, 1.0f, q.position) : (q.speed < 0.0f && mode == kLoop ? hi : lo);
    };
    if (mode != kCloud)
    {
        double lo, hi, st;
        windowFor (p, lo, hi, st);
        if (mode != lastMode || std::abs (p.position - lastPosition) > 1.0e-4f)
        {
            headG = st;   // a new mode, or POSITION moved: the head starts over from there
            dirG = 1;
        }
        double h = headG;
        if (p.keys)
        {
            const Voice* newest = nullptr;   // with KEYS on the screen follows the newest note
            for (auto& v : voices)
                if (v.active && v.head >= 0.0 && (newest == nullptr || v.order > newest->order)) newest = &v;
            h = newest != nullptr ? newest->head : st;
        }
        shownPosition = (float) juce::jlimit (0.0, 1.0, h);
    }
    lastMode = mode;
    lastPosition = p.position;

    shownSourceSample = useSample;
    const double Lshow = useSample ? (smp ? (double) smp->audio.getNumSamples() : 1.0) : (double) liveCap;
    if (useSample) shownCentre = shownPosition.load();
    else
    {
        const double Lnow = (double) std::max (1, filled);
        shownCentre = (float) juce::jlimit (0.0, 1.0, 1.0 - Lnow * (1.0 - (double) shownPosition.load()) / (double) liveCap);
    }
    const double showRate = useSample && smp ? smp->sampleRate : sr;
    shownSpread = (float) juce::jlimit (0.0, 1.0, (double) p.sprayMs * 0.001 * showRate / std::max (1.0, Lshow));

    // ---- grains
    wet.clear();
    auto* wl = wet.getWritePointer (0);
    auto* wr = wet.getWritePointer (1);
    // KEYS: turning it on or off lets every note go quietly
    if (p.keys != lastKeys)
    {
        if (! p.keys) for (auto& v : voices) v = Voice();
        for (auto& g : grains) if (g.voice >= 0) g.active = false;
        sustainPedal = false;
        lastKeys = p.keys;
    }
    // the KEYS envelope. At its defaults (attack 8 ms, sustain 100%) it is exactly 0.2.2's.
    const float atk = std::abs (p.attackS - 0.008f) < 1.0e-5f ? 0.008f : std::max (0.001f, p.attackS);
    const float attackCoef = 1.0f - std::exp (-1.0f / (atk * (float) sr));
    const float releaseCoef = std::exp (std::log (0.001f) / (std::max (0.02f, p.releaseS) * (float) sr));   // -60 dB after RELEASE
    const bool useDecay = p.sustain < 0.999f;
    const float sus = juce::jlimit (0.0f, 1.0f, p.sustain);
    const float decayCoef = std::exp (std::log (0.001f) / (std::max (0.001f, p.decayS) * (float) sr));
    static const juce::MidiBuffer noMidi;
    const auto& mb = midi != nullptr ? *midi : noMidi;
    auto midiIt = mb.cbegin();
    const auto midiEnd = mb.cend();
    if (! p.keys)
        for (const auto ev : mb)
        {
            // with KEYS off, notes only count (so the screen can say they arrive) and set VELOCITY; the wheel, pressure and slide still move the MOD rows
            const auto m = ev.getMessage();
            if (m.isNoteOn()) { ++notesSeen; lastVel = m.getFloatVelocity(); lastNoteOn = (int) ((samplesDone + ev.samplePosition) & 0x7fffffff); }
            else if (m.isController() || m.isChannelPressure() || m.isAftertouch() || m.isPitchWheel()) handleMidi (m);
        }
    const bool run = shouldRun (p, t);
    running = run;
    heldByHost = ! p.stop && ! run;
    if (run && ! wasRunning)
    {
        untilNext = 0.0;   // PLAY starts the cloud straight away
        for (auto& v : voices) v.untilNext = 0.0;
    }
    wasRunning = run;

    if (p.filterType != lastFilterType)
    {
        if (lastFilterType == 0) svf.reset();
        lastFilterType = p.filterType;
    }

    EngineParams pm = p;
    float level = 1.0f, dens = p.density * (1.0f + 2.0f * rk);
    double lo = 0.0, hi = 1.0, startAt = 0.0, headStep = 0.0;
    constexpr int kChunk = 32;
    for (int i = 0; i < n; ++i)
    {
        if ((i % kChunk) == 0)
        {
            // every 32 samples: the LFOs, the MOD rows, the filter and the head's speed catch up
            level = applyMods (p, pm, t, i, std::min (kChunk, n - i));
            dens = pm.density * (1.0f + 2.0f * rk);
            if (pm.filterType > 0)
            {
                using FT = juce::dsp::StateVariableTPTFilterType;
                svf.setType (pm.filterType == 1 ? FT::lowpass : pm.filterType == 2 ? FT::bandpass : FT::highpass);
                svf.setCutoffFrequency (juce::jlimit (20.0f, (float) (0.45 * sr), pm.cutoffHz));
                const float r = juce::jlimit (0.0f, 1.0f, pm.resonance);
                svf.setResonance (0.6f + 11.0f * r * r);
            }
            if (mode == kCloud && pm.position != p.position)
            {
                // a MOD row on POSITION moves the cloud, and the screen shows where it is
                cloudPos = reflect01 (pm.position + 0.35f * (tri - 0.5f));
                shownPosition = cloudPos;
                shownCentre = useSample ? cloudPos
                                        : (float) juce::jlimit (0.0, 1.0, 1.0 - (double) std::max (1, filled) * (1.0 - (double) cloudPos) / (double) liveCap);
            }
            if (mode != kCloud)
            {
                windowFor (pm, lo, hi, startAt);
                headStep = (double) pm.speed * rateK / srcLen;
            }
        }
        if (p.keys)
        {
            for (; midiIt != midiEnd && (*midiIt).samplePosition <= i; ++midiIt)
            {
                midiOffset = (*midiIt).samplePosition;
                handleMidi ((*midiIt).getMessage());
            }
            for (int vi = 0; vi < kMaxVoices; ++vi)
            {
                auto& v = voices[(size_t) vi];
                if (! v.active) continue;
                if (v.held || v.sustained)
                {
                    if (! v.decaying)
                    {
                        v.env += attackCoef * (1.0f - v.env);
                        if (useDecay && v.env >= 0.99f) v.decaying = true;
                    }
                    else v.env = sus + (v.env - sus) * decayCoef;
                }
                else if ((v.env *= releaseCoef) < 0.001f) { v.active = false; continue; }
                double centre = cloudPos;
                if (mode != kCloud)
                {
                    if (v.head < 0.0) { v.head = startAt; v.dir = 1; }
                    bool ended = false;
                    advanceHead (v.head, v.dir, headStep, mode, lo, hi, startAt, ended);
                    if (ended)
                    {
                        // PLAY reached the end of the sound: the note lets go and fades from there
                        v.head = headStep >= 0.0 ? 1.0 : 0.0;
                        v.held = v.sustained = false;
                    }
                    centre = v.head;
                }
                if (! run) continue;   // STOP: notes keep their place, but start no grains
                v.untilNext -= 1.0;
                if (v.untilNext <= 0.0)
                {
                    float ns = (float) (v.note - kRootNote) + bendSemis;
                    if (curMpe) ns += chBend[(size_t) v.channel - 1];
                    startGrain (pm, rk, smp.get(), centre, ns, vi);
                    v.untilNext += sr / std::max (0.5f, dens) * (0.7 + 0.6 * rng.nextDouble());
                }
            }
        }
        else if (run)
        {
            double centre = cloudPos;
            if (mode != kCloud)
            {
                bool ended = false;
                advanceHead (headG, dirG, headStep, mode, lo, hi, startAt, ended);
                centre = headG;
            }
            untilNext -= 1.0;
            if (untilNext <= 0.0)
            {
                startGrain (pm, rk, smp.get(), centre);
                untilNext += sr / std::max (0.5f, dens) * (0.7 + 0.6 * rng.nextDouble());
            }
        }
        for (auto& g : grains)
        {
            if (! g.active) continue;
            float w = window (g.shape, (float) g.age / (float) g.length);
            if (g.voice >= 0)
            {
                const auto& v = voices[(size_t) g.voice];
                if (! v.active) { g.active = false; continue; }
                w *= v.env * (0.35f + 0.65f * v.vel);
            }
            float l, r;
            if (g.fromOld)
            {
                if (oldSample == nullptr || oldFadeLeft <= 0) { g.active = false; continue; }
                w *= (float) oldFadeLeft / (float) oldFadeLen;
                l = readSample (*oldSample, 0, g.pos); r = readSample (*oldSample, 1, g.pos);
            }
            else if (g.fromSample)
            {
                if (smp == nullptr) { g.active = false; continue; }
                l = readSample (*smp, 0, g.pos); r = readSample (*smp, 1, g.pos);
            }
            else { l = readLive (0, g.pos); r = readLive (1, g.pos); }
            wl[i] += l * w * g.gainL;
            wr[i] += r * w * g.gainR;
            g.pos += g.step;
            if (++g.age >= g.length) g.active = false;
        }
        if (pm.filterType > 0)
        {
            wl[i] = svf.processSample (0, wl[i]);
            wr[i] = svf.processSample (1, wr[i]);
        }
        if (level != 1.0f) { wl[i] *= level; wr[i] *= level; }
        if (oldFadeLeft > 0) --oldFadeLeft;
    }
    if (oldFadeLeft <= 0 && oldSample != nullptr)
    {
        for (auto& g : grains) if (g.fromOld) g.active = false;
        oldSample.reset();
    }
    if (pm.filterType > 0) svf.snapToZero();
    {
        int k = 0;
        if (p.keys) for (; midiIt != midiEnd; ++midiIt) { midiOffset = n - 1; handleMidi ((*midiIt).getMessage()); }   // anything past the block's end
        for (auto& g : grains)
        {
            if (! g.active || k >= kShownGrains) continue;
            auto& s = shown[(size_t) k++];
            s.pos = g.shownPos;
            s.amp = window (g.shape, (float) g.age / (float) g.length);
            s.semis = g.semis;
            s.size = (float) g.length / (float) sr;
            s.rev = g.rev;
        }
        numShown = k;
        int h = 0;
        float envMax = 0.0f;
        if (p.keys)
            for (auto& v : voices)
            {
                if (v.active) envMax = std::max (envMax, v.env);
                if (v.active && (v.held || v.sustained)) shownNotes[(size_t) h++] = v.note;
            }
        for (; h < kMaxVoices; ++h) shownNotes[(size_t) h] = -1;
        shownEnv = p.keys ? envMax : std::min (1.0f, inFollow * 2.5f);
        for (int k2 = 0; k2 < kNumLfos; ++k2) shownLfo[(size_t) k2] = lfoNow[(size_t) k2];
    }

    // ---- tone, bloom and width on the cloud (the MOD rows' last values for this block)
    toneS.setTargetValue (juce::jlimit (-1.0f, 1.0f, pm.tone + 0.6f * rk));
    bloomS.setTargetValue (juce::jlimit (0.0f, 1.0f, pm.bloom + 0.3f * rk));
    widthS.setTargetValue (pm.width);
    mixS.setTargetValue (pm.mix + (1.0f - pm.mix) * 0.5f * rk);
    for (int i = 0; i < n; ++i)
    {
        const float tn = toneS.getNextValue();
        const float gLo = juce::Decibels::decibelsToGain (-8.0f * tn), gHi = juce::Decibels::decibelsToGain (8.0f * tn);
        toneLpL += toneCoef * (wl[i] - toneLpL);
        toneLpR += toneCoef * (wr[i] - toneLpR);
        wl[i] = toneLpL * gLo + (wl[i] - toneLpL) * gHi;
        wr[i] = toneLpR * gLo + (wr[i] - toneLpR) * gHi;
    }
    bloomS.skip (n - 1);
    const float b = bloomS.getNextValue();
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.55f + 0.43f * b;
    rp.damping = 0.35f;
    rp.wetLevel = 0.55f * b;
    rp.dryLevel = 1.0f - 0.3f * b;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);
    reverb.processStereo (wl, wr, n);

    // STOP (or FOLLOW with the host stopped): fade the whole cloud, bloom tail too, then rest
    {
        const float target = run ? 1.0f : 0.0f;
        const float step = 1.0f / std::max (1.0f, (run ? 0.02f : kStopFadeS) * (float) sr);
        if (runGain != target || target < 1.0f)
            for (int i = 0; i < n; ++i)
            {
                runGain = target > runGain ? std::min (target, runGain + step) : std::max (target, runGain - step);
                const float g = runGain * runGain;
                wl[i] *= g; wr[i] *= g;
            }
        if (! run && runGain <= 0.0f)
        {
            for (auto& g : grains) g.active = false;
            reverb.reset();   // so PLAY starts clean, without the old tail
        }
    }

    float outPk = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float w = widthS.getNextValue();
        const float m = (wl[i] + wr[i]) * 0.5f, s = (wl[i] - wr[i]) * 0.5f * w;
        const float mixV = mixS.getNextValue();
        const float dg = std::min (1.0f, 2.0f * (1.0f - mixV)), wg = std::min (1.0f, 2.0f * mixV);
        const float og = outS.getNextValue();
        const float l = softClip ((dry.getSample (0, i) * dg + (m + s) * wg) * og);
        const float r = softClip ((dry.getSample (1, i) * dg + (m - s) * wg) * og);
        if (nch > 1) { buffer.setSample (0, i, l); buffer.setSample (1, i, r); }
        else buffer.setSample (0, i, 0.5f * (l + r));
        outPk = std::max (outPk, std::max (std::abs (l), std::abs (r)));
        wl[i] = 0.5f * (l + r);
    }
    for (int c = 2; c < nch; ++c) buffer.clear (c, 0, n);
    outLevel = std::max (outPk, outLevel.load() * 0.9f);

    // the spectrum's feed
    int s1, n1, s2, n2;
    specFifo.prepareToWrite (n, s1, n1, s2, n2);
    if (n1 > 0) std::copy (wl, wl + n1, specData.begin() + s1);
    if (n2 > 0) std::copy (wl + n1, wl + n1 + n2, specData.begin() + s2);
    specFifo.finishedWrite (n1 + n2);
    samplesDone += n;
}
} // namespace lumn
