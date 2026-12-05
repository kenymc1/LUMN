#include "Engine022.h"

namespace lumn022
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

void Engine::noteOn (int note, float vel)
{
    ++notesSeen;
    Voice* v = nullptr;
    for (auto& c : voices) if (c.active && c.note == note) { v = &c; break; }     // the same key again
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
}

void Engine::noteOff (int note)
{
    for (auto& v : voices)
        if (v.active && v.held && v.note == note)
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
    if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) noteOff (m.getNoteNumber());
    else if (m.isSustainPedalOn()) sustainPedal = true;
    else if (m.isSustainPedalOff()) { sustainPedal = false; releaseAll (true); }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) { sustainPedal = false; releaseAll (false); }
    else if (m.isPitchWheel()) bendSemis = 2.0f * (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
}

void Engine::startGrain (const EngineParams& p, float rk, const SampleData* smp, float noteSemis, int voice)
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

    const double centre = (double) shownPosition.load() * L;   // shownPosition is the scanned position, set per block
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

    // ---- input: keep the dry sound and record it into the last 8 seconds
    float inPk = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float g = inS.getNextValue();
        const float l = buffer.getSample (0, i) * g;
        const float r = (nch > 1 ? buffer.getSample (1, i) : buffer.getSample (0, i)) * g;
        dry.setSample (0, i, l);
        dry.setSample (1, i, r);
        inPk = std::max (inPk, std::max (std::abs (l), std::abs (r)));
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
    shownPosition = reflect01 (p.position + 0.35f * (tri - 0.5f));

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
    const float dens = p.density * (1.0f + 2.0f * rk);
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
    const float attackCoef = 1.0f - std::exp (-1.0f / (0.008f * (float) sr));
    const float releaseCoef = std::exp (std::log (0.001f) / (std::max (0.02f, p.releaseS) * (float) sr));   // -60 dB after RELEASE
    static const juce::MidiBuffer noMidi;
    const auto& mb = midi != nullptr ? *midi : noMidi;
    auto midiIt = mb.cbegin();
    const auto midiEnd = mb.cend();
    if (! p.keys)
        for (const auto ev : mb) if (ev.getMessage().isNoteOn()) ++notesSeen;   // so the screen can say notes are arriving
    const bool run = shouldRun (p, t);
    running = run;
    heldByHost = ! p.stop && ! run;
    if (run && ! wasRunning)
    {
        untilNext = 0.0;   // PLAY starts the cloud straight away
        for (auto& v : voices) v.untilNext = 0.0;
    }
    wasRunning = run;
    for (int i = 0; i < n; ++i)
    {
        if (p.keys)
        {
            for (; midiIt != midiEnd && (*midiIt).samplePosition <= i; ++midiIt)
                handleMidi ((*midiIt).getMessage());
            for (int vi = 0; vi < kMaxVoices; ++vi)
            {
                auto& v = voices[(size_t) vi];
                if (! v.active) continue;
                if (v.held || v.sustained) v.env += attackCoef * (1.0f - v.env);
                else if ((v.env *= releaseCoef) < 0.001f) { v.active = false; continue; }
                if (! run) continue;   // STOP: notes keep their place, but start no grains
                v.untilNext -= 1.0;
                if (v.untilNext <= 0.0)
                {
                    startGrain (p, rk, smp.get(), (float) (v.note - kRootNote) + bendSemis, vi);
                    v.untilNext += sr / std::max (0.5f, dens) * (0.7 + 0.6 * rng.nextDouble());
                }
            }
        }
        else if (run)
        {
            untilNext -= 1.0;
            if (untilNext <= 0.0)
            {
                startGrain (p, rk, smp.get());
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
        if (oldFadeLeft > 0) --oldFadeLeft;
    }
    if (oldFadeLeft <= 0 && oldSample != nullptr)
    {
        for (auto& g : grains) if (g.fromOld) g.active = false;
        oldSample.reset();
    }
    {
        int k = 0;
        if (p.keys) for (; midiIt != midiEnd; ++midiIt) handleMidi ((*midiIt).getMessage());   // anything past the block's end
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
        if (p.keys)
            for (auto& v : voices)
                if (v.active && (v.held || v.sustained)) shownNotes[(size_t) h++] = v.note;
        for (; h < kMaxVoices; ++h) shownNotes[(size_t) h] = -1;
    }

    // ---- tone, bloom and width on the cloud
    toneS.setTargetValue (juce::jlimit (-1.0f, 1.0f, p.tone + 0.6f * rk));
    bloomS.setTargetValue (juce::jlimit (0.0f, 1.0f, p.bloom + 0.3f * rk));
    widthS.setTargetValue (p.width);
    mixS.setTargetValue (p.mix + (1.0f - p.mix) * 0.5f * rk);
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
}
} // namespace lumn022
