#include "Engine.h"

namespace lumn
{
static constexpr double kPitchPulse = 0.6;
namespace
{
constexpr float kPi = 3.14159265358979f;
constexpr double kTwoPi = 6.283185307179586;
constexpr int kChunk = 32;   // the controls, envelopes and MOD rows move every 32 samples

/** Reads a channel at a fractional index with cubic interpolation; silence outside the sound. */
inline float readAt (const float* d, int n, double idx)
{
    if (idx < 0.0 || idx >= (double) (n - 1)) return 0.0f;
    const int i = (int) idx;
    const float f = (float) (idx - i);
    const float a = d[i > 0 ? i - 1 : 0], b = d[i], c = d[i + 1], e = d[i + 2 < n ? i + 2 : n - 1];
    return b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - e + f * (3.0f * (b - c) + e - a)));
}

inline float noise01 (juce::uint32& s)
{
    s = s * 1664525u + 1013904223u;
    return (float) (s >> 8) * (1.0f / 8388608.0f) * 2.0f - 1.0f;
}

/** The parameter behind each MOD target, so a move is made along that knob's own travel. */
const ParamDef* targetDef (int dst)
{
    static const std::array<const ParamDef*, kNumModTargets> defs = []
    {
        std::array<const ParamDef*, kNumModTargets> a {};
        for (int k = 0; k < kNumModTargets; ++k)
        {
            const std::string id = modTargetParam (k);
            a[(size_t) k] = id.empty() ? nullptr : findDef (id);
        }
        return a;
    }();
    return defs[(size_t) juce::jlimit (0, kNumModTargets - 1, dst)];
}

/** A plain value moved by off (in knob travel, -1..1) along its parameter. */
inline float moved (int dst, float plain, const std::array<float, kNumModTargets>& off)
{
    const float o = off[(size_t) dst];
    if (o == 0.0f) return plain;
    const auto* d = targetDef (dst);
    return d == nullptr ? plain : fromNorm (*d, toNorm (*d, plain) + o);
}

// The vowels VOWEL moves through as CUTOFF turns: oo, oh, ah, eh, ee (first and second formants, Hz).
constexpr float kVowelF1[] = { 320.0f, 460.0f, 760.0f, 480.0f, 300.0f };
constexpr float kVowelF2[] = { 800.0f, 860.0f, 1250.0f, 1850.0f, 2300.0f };
} // namespace

//==============================================================================
void Engine::Hall::prepare (double sampleRate)
{
    rate = sampleRate;
    const double k = sampleRate / 48000.0;
    const int lens[] = { 1931, 2213, 2591, 2953, 3307, 3671, 4021, 4447 };
    for (int i = 0; i < 8; ++i)
    {
        d[(size_t) i].assign ((size_t) (lens[i] * 1.4 * k + 64), 0.0f);
        ph[(size_t) i] = i * 0.7;
    }
    pre.assign ((size_t) std::max (1.0, 0.025 * sampleRate), 0.0f);
    clear();
}

void Engine::Hall::clear()
{
    for (auto& b : d) std::fill (b.begin(), b.end(), 0.0f);
    std::fill (pre.begin(), pre.end(), 0.0f);
    w.fill (0); lp.fill (0.0f); pw = 0;
}

void Engine::Hall::setTime (float seconds, float brightness)
{
    decay = std::pow (0.001f, (float) (3500.0 / 48000.0) / std::max (0.2f, seconds));
    damp = 1.0f - brightness;
}

void Engine::Hall::process (float inL, float inR, float& outL, float& outR)
{
    const float x = pre[(size_t) pw];
    pre[(size_t) pw] = 0.5f * (inL + inR);
    pw = (pw + 1) % (int) pre.size();
    const float side = 0.5f * (inL - inR);
    const double k = rate / 48000.0;
    static const int lens[] = { 1931, 2213, 2591, 2953, 3307, 3671, 4021, 4447 };
    std::array<float, 8> o;
    for (int i = 0; i < 8; ++i)
    {
        auto& buf = d[(size_t) i];
        const int size = (int) buf.size();
        ph[(size_t) i] += (0.13 + 0.05 * i) / rate;
        if (ph[(size_t) i] > 1.0) ph[(size_t) i] -= 1.0;
        const double delay = (lens[i] * 1.4 + 14.0 * std::sin (kTwoPi * ph[(size_t) i])) * k;
        double r = w[(size_t) i] - delay;
        while (r < 0) r += size;
        const int i0 = (int) r;
        const float fr = (float) (r - i0);
        const float s = buf[(size_t) i0] + fr * (buf[(size_t) ((i0 + 1) % size)] - buf[(size_t) i0]);
        lp[(size_t) i] += (1.0f - damp) * (s - lp[(size_t) i]);
        o[(size_t) i] = lp[(size_t) i];
    }
    float sum = 0.0f;
    for (float v : o) sum += v;
    sum *= 0.25f;
    for (int i = 0; i < 8; ++i)
    {
        auto& buf = d[(size_t) i];
        buf[(size_t) w[(size_t) i]] = (o[(size_t) i] - sum) * decay + (i % 2 ? x + side : x - side) * 0.35f;
        w[(size_t) i] = (w[(size_t) i] + 1) % (int) buf.size();
    }
    outL = 0.5f * (o[0] + o[2] + o[4] + o[6]);
    outR = 0.5f * (o[1] + o[3] + o[5] + o[7]);
}

float Engine::Shifter::process (float x)
{
    const int size = (int) buf.size();
    buf[(size_t) w] = x;
    // the delay shrinks from win to 0 at twice the speed of time, so the read runs an octave up
    ph += 1.0 / (double) win;
    if (ph >= 1.0) ph -= 1.0;
    float y = 0.0f;
    for (int h = 0; h < 2; ++h)
    {
        double p = ph + 0.5 * h;
        if (p >= 1.0) p -= 1.0;
        const double delay = (1.0 - p) * win + 2.0;
        double r = w - delay;
        while (r < 0) r += size;
        const int i0 = (int) r;
        const float fr = (float) (r - i0);
        const float s = buf[(size_t) i0] + fr * (buf[(size_t) ((i0 + 1) % size)] - buf[(size_t) i0]);
        y += s * std::sin (kPi * (float) p);   // each head fades in and out over its sweep
    }
    w = (w + 1) % size;
    return y * 0.7f;
}

//==============================================================================
Engine::Engine()
{
    for (auto& n : shownNotes) n = -1;
    for (auto& l : shownLfo) l = 0.0f;
    for (auto& m : shownMod) m = 0.0f;
    heldStack.reserve (128);
}

void Engine::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    maxBlock = std::max (32, maxBlockSize);
    mixBuf.setSize (2, maxBlock);
    chorusFx.prepare ({ sr, (juce::uint32) std::min (maxBlock, 512), 2 });
    chorusFx.setRate (0.33f);
    chorusFx.setCentreDelay (8.0f);
    chorusFx.setFeedback (0.0f);
    dly.l.assign ((size_t) (3.2 * sr), 0.0f);
    dly.r.assign ((size_t) (3.2 * sr), 0.0f);
    hall.prepare (sr);
    shiftL.prepare (sr);
    shiftR.prepare (sr);
    for (auto* s : { &driveS, &chorusS, &delayS, &reverbS, &shimmerS, &widthS, &outS }) s->reset (sr, 0.03);
    reset();
}

void Engine::reset()
{
    for (auto& v : voices) { v.active = false; v.nGrains = 0; v.env = 0.0f; v.level = 0.0f; }
    heldStack.clear();
    sustainPedal = false;
    bendSemis = 0.0f;
    modWheel = chanPressure = chanSlide = 0.0f;
    chBend.fill (0.0f); chPress.fill (0.0f); chSlide.fill (0.0f);
    chorusFx.reset();
    std::fill (dly.l.begin(), dly.l.end(), 0.0f);
    std::fill (dly.r.begin(), dly.r.end(), 0.0f);
    dly.w = 0; dly.lpL = dly.lpR = 0.0f;
    hall.clear();
    std::fill (shiftL.buf.begin(), shiftL.buf.end(), 0.0f);
    std::fill (shiftR.buf.begin(), shiftR.buf.end(), 0.0f);
    shimFbL = shimFbR = 0.0f;
    for (auto& n : shownNotes) n = -1;
    for (auto& sv : shownVoices) { sv.note = -1; sv.level = 0.0f; }
    numShown = 0;
}

float Engine::copyOverview (std::vector<float>& out) const
{
    out.assign ((size_t) kOverviewBins, 0.0f);
    if (auto s = getSample(); s != nullptr && (int) s->overview.size() == kOverviewBins)
    {
        out = s->overview;
        return (float) (s->audio.getNumSamples() / s->sampleRate);
    }
    return 0.0f;
}

//==============================================================================
double Engine::noteHz (const Voice& v, float extraSemis) const
{
    const float bend = curMpe && v.channel != 1 ? chBend[(size_t) v.channel - 1] + bendSemis : bendSemis;
    return 440.0 * std::pow (2.0, ((double) v.note + bend + extraSemis - 69.0) / 12.0);
}

void Engine::startVoice (Voice& v, int note, float vel, int channel, const EngineParams& p, bool retrigger)
{
    const bool was = v.active;
    v.active = true;
    v.held = true;
    v.sustained = false;
    v.note = note;
    v.vel = juce::jlimit (0.0f, 1.0f, vel);
    v.channel = channel;
    v.order = ++voiceCounter;
    const double target = noteHz (v, 0.0f);
    if (p.glideMs > 0.5f && (was || lastHz > 0.0)) v.glideFrom = was ? v.freq : lastHz;
    else { v.glideFrom = 0.0; v.freq = target; }
    if (v.glideFrom > 0.0) v.freq = v.glideFrom;
    lastHz = target;
    if (! was)
    {
        v.env = 0.0f;
        v.nGrains = 0;
        v.ic1.fill (0.0f); v.ic2.fill (0.0f); v.jc1.fill (0.0f); v.jc2.fill (0.0f);
        v.dcxL = v.dcxR = v.dcyL = v.dcyR = 0.0f;
        v.builtUnison = v.builtOct = -1;
        v.noiseSeed = 0x9e3779b9u * (juce::uint32) (note + 1) + voiceCounter;
    }
    if (retrigger || ! was)
    {
        v.envStage = 0;
        v.age = 0.0;
        v.padHead = -1.0;
        for (int k = 0; k < v.nStreams; ++k) v.streams[(size_t) k].next = 0.0;
    }
}

void Engine::noteOn (int note, float vel, int channel, const EngineParams& p)
{
    ++notesSeen;
    lastNoteOn = (int) ((samplesDone + midiOffset) & 0x7fffffff);
    if (p.keysMode != kPoly)
    {
        // MONO and LEGATO: one voice. LEGATO slides to the new key without starting the note again.
        heldStack.erase (std::remove (heldStack.begin(), heldStack.end(), note), heldStack.end());
        heldStack.push_back (note);
        Voice* v = nullptr;
        for (auto& c : voices) if (c.active && (v == nullptr || c.order > v->order)) v = &c;
        for (auto& c : voices) if (c.active && &c != v) c.held = c.sustained = false;   // anything else fades
        if (v == nullptr) v = &voices[0];
        const bool slide = p.keysMode == kLegato && v->active && (v->held || v->sustained);
        if (slide && p.glideMs <= 0.5f) { v->glideFrom = 0.0; }
        startVoice (*v, note, vel, channel, p, ! slide);
        if (slide && p.glideMs <= 0.5f) v->freq = noteHz (*v, 0.0f);
        return;
    }
    const int limit = juce::jlimit (1, kMaxVoices, p.voices);
    Voice* v = nullptr;
    for (int i = 0; i < limit; ++i)
    {
        auto& c = voices[(size_t) i];
        if (c.active && c.note == note && (! curMpe || c.channel == channel)) { v = &c; break; }   // the same key again
    }
    if (v == nullptr) for (int i = 0; i < limit; ++i) if (! voices[(size_t) i].active) { v = &voices[(size_t) i]; break; }
    if (v == nullptr)
    {
        // all in use: take over the quietest released note, else the oldest
        for (int i = 0; i < limit; ++i) { auto& c = voices[(size_t) i]; if (! c.held && ! c.sustained && (v == nullptr || c.env < v->env)) v = &c; }
        if (v == nullptr) for (int i = 0; i < limit; ++i) { auto& c = voices[(size_t) i]; if (v == nullptr || c.order < v->order) v = &c; }
    }
    startVoice (*v, note, vel, channel, p, true);
}

void Engine::noteOff (int note, int channel, const EngineParams& p)
{
    if (p.keysMode != kPoly)
    {
        heldStack.erase (std::remove (heldStack.begin(), heldStack.end(), note), heldStack.end());
        Voice* v = nullptr;
        for (auto& c : voices) if (c.active && (v == nullptr || c.order > v->order)) v = &c;
        if (v == nullptr || v->note != note) return;
        if (! heldStack.empty())
        {
            // back to the key still held, sliding there without starting again
            v->note = heldStack.back();
            const double target = noteHz (*v, 0.0f);
            if (p.glideMs > 0.5f) v->glideFrom = v->freq; else { v->glideFrom = 0.0; v->freq = target; }
            lastHz = target;
            return;
        }
        v->held = false;
        v->sustained = sustainPedal;
        return;
    }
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
    if (! sustainOnly) heldStack.clear();
}

void Engine::handleMidi (const juce::MidiMessage& m, const EngineParams& p)
{
    const int ch = juce::jlimit (1, 16, m.getChannel());
    const bool perNote = curMpe && ch != 1;   // MPE: channel 1 speaks for every note, the others for one note each
    if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity(), ch, p);
    else if (m.isNoteOff()) noteOff (m.getNoteNumber(), ch, p);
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

//==============================================================================
void Engine::updateLfos (const EngineParams& p, const Transport& t, int offset, int count)
{
    const double bpmNow = t.bpm > 1.0 ? t.bpm : 120.0;
    for (int k = 0; k < kNumLfos; ++k)
    {
        const auto& l = p.lfo[(size_t) k];
        const double q = lfoSyncQuarters (l.sync);
        const double ph = lfoPhase[(size_t) k];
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
            case 1: v = 1.0f - 4.0f * std::abs (x - 0.5f); break;
            case 2: v = 2.0f * x - 1.0f; break;
            case 3: v = x < 0.5f ? 1.0f : -1.0f; break;
            default: v = lfoHeld[(size_t) k]; break;
        }
        lfoNow[(size_t) k] = v;
    }
}

/** A MOD source as one note hears it: LFOs and the wheel are shared, the rest belong to the note. */
float Engine::voiceSource (const Voice& v, int src) const
{
    switch (src)
    {
        case kSrcLfo1: return lfoNow[0];
        case kSrcLfo2: return lfoNow[1];
        case kSrcEnv: return v.env;
        case kSrcVel: return v.vel;
        case kSrcWheel: return modWheel;
        case kSrcPressure: return curMpe && v.channel != 1 ? chPress[(size_t) v.channel - 1] : chanPressure;
        case kSrcSlide: return curMpe && v.channel != 1 ? chSlide[(size_t) v.channel - 1] : chanSlide;
        default: return 0.0f;
    }
}

void Engine::buildStreams (Voice& v, const EngineParams& p) const
{
    int octMask = 0;
    for (int k = 0; k < kNumOctaves; ++k) if (p.oct[(size_t) k]) octMask |= 1 << k;
    const int u = juce::jlimit (1, 7, p.unison);
    if (u == v.builtUnison && octMask == v.builtOct) return;
    const int oldCount = v.nStreams;
    int n = 0;
    for (int k = 0; k < u; ++k)
    {
        auto& s = v.streams[(size_t) n];
        s.semis = 0.0f;
        s.spread = u > 1 ? 2.0f * (float) k / (float) (u - 1) - 1.0f : 0.0f;
        s.pan = 0.5f + 0.5f * s.spread;
        s.layer = false;
        if (n >= oldCount) { s.next = (double) k * 7.0; s.driftNow = s.driftTarget = 0.0f; s.driftLeft = 0.0; }
        ++n;
    }
    for (int k = 0; k < kNumOctaves && n < kMaxStreams; ++k)
        if (octMask & (1 << k))
        {
            auto& s = v.streams[(size_t) n];
            s.semis = octaveSemis (k);
            s.spread = 0.0f;
            s.pan = k % 2 == 0 ? 0.38f : 0.62f;
            s.layer = true;
            if (n >= oldCount) { s.next = 3.0 + k * 5.0; s.driftNow = s.driftTarget = 0.0f; s.driftLeft = 0.0; }
            ++n;
        }
    v.nStreams = n;
    v.builtUnison = u;
    v.builtOct = octMask;
}

void Engine::renderVoice (Voice& v, const EngineParams& p, const std::array<float, kNumModTargets>& globalOff,
                          const SampleData* smp, const SampleData* old, float* outL, float* outR, int n, float scanTri)
{
    // ---- this note's MOD: the shared moves, plus its own envelope, velocity, pressure and slide
    auto off = globalOff;
    for (const auto& md : p.mod)
    {
        if (md.src == kSrcOff || md.dst == kDstOff || md.amt == 0.0f || isGlobalTarget (md.dst)) continue;
        if (md.src == kSrcLfo1 || md.src == kSrcLfo2 || md.src == kSrcWheel) continue;   // already in globalOff
        off[(size_t) md.dst] += md.amt * voiceSource (v, md.src);
    }
    const float position = juce::jlimit (0.0f, 1.0f, moved (kDstPosition, p.position * 100.0f, off) * 0.01f);
    const float scan = moved (kDstScan, p.scan * 100.0f, off) * 0.01f;
    const float formant = moved (kDstFormant, p.formantSt, off);
    const float cycles = juce::jlimit (1.0f, 6.0f, moved (kDstGrain, p.grainCycles, off));
    const float padSize = moved (kDstPadSize, p.padSizeMs, off);
    const float padSpeed = moved (kDstPadSpeed, p.padSpeed * 100.0f, off) * 0.01f;
    const float jitter = moved (kDstJitter, p.padJitter * 100.0f, off) * 0.01f;
    const float detune = moved (kDstDetune, p.detuneCt, off);
    const float cutoff = moved (kDstCutoff, p.cutoffHz, off);
    const float reso = moved (kDstResonance, p.resonance * 100.0f, off) * 0.01f;
    const float fm = moved (kDstFm, p.fm * 100.0f, off) * 0.01f;
    const float chaos = moved (kDstChaos, p.chaos * 100.0f, off) * 0.01f;
    const float noiseAmt = moved (kDstNoise, p.noise * 100.0f, off) * 0.01f;
    const float pitchSemis = off[(size_t) kDstPitch] * 24.0f;
    const float levelGain = std::max (0.0f, 1.0f + off[(size_t) kDstLevel]);
    const bool pad = p.engine == kPad;

    buildStreams (v, p);

    // ---- pitch and glide
    const double target = noteHz (v, pitchSemis);
    if (v.glideFrom > 0.0 && p.glideMs > 0.5f)
    {
        const double k = 1.0 - std::exp (-(double) n / (p.glideMs * 0.001 * sr * 0.35));
        v.freq *= std::pow (target / std::max (1.0, v.freq), k);
        if (std::abs (std::log (v.freq / target)) < 0.0005) { v.freq = target; v.glideFrom = 0.0; }
    }
    else v.freq = target;

    // ---- where it reads
    float readPos = position;
    if (! pad && scan > 0.0f)
    {
        const float travel = p.scanRate == 0 ? 1.0f - std::exp (-(float) v.age / 2.5f) : scanTri;
        readPos = position + scan * travel * (1.0f - position);
    }
    // TONE plays a tone, not a rhythm: a read point that lands in a gap of a chopped or rhythmic sound
    // moves to the nearest part that sounds, so a note never comes out silent (PAD keeps the rhythm)
    if (! pad && smp != nullptr && (int) smp->overview.size() == kOverviewBins)
    {
        const auto& ov = smp->overview;
        const float top = *std::max_element (ov.begin(), ov.end());
        const int bin = juce::jlimit (0, kOverviewBins - 1, (int) (readPos * kOverviewBins));
        if (top > 0.0f && ov[(size_t) bin] < 0.12f * top)
            for (int d = 1; d < kOverviewBins; ++d)
            {
                const int lo = bin - d, hi = bin + d;
                if (hi < kOverviewBins && ov[(size_t) hi] >= 0.3f * top) { readPos = ((float) hi + 0.5f) / (float) kOverviewBins; break; }
                if (lo >= 0 && ov[(size_t) lo] >= 0.3f * top) { readPos = ((float) lo + 0.5f) / (float) kOverviewBins; break; }
            }
    }
    v.readPos = readPos;

    // ---- envelope and filter for the chunk
    const float attackStep = 1.0f / std::max (1.0f, p.attackS * (float) sr);
    const float decayK = std::exp (-4.6f / std::max (1.0f, p.decayS * (float) sr));
    const float releaseK = std::exp (-6.9f / std::max (1.0f, p.releaseS * (float) sr));
    if (! v.held && ! v.sustained && v.envStage < 2) v.envStage = 2;

    const float envForFilter = v.env;
    const float nyq = (float) sr * 0.45f;
    float fc = cutoff * std::pow (2.0f, p.filterEnv * envForFilter * 5.0f);
    fc = juce::jlimit (20.0f, nyq, fc);
    std::array<float, 2> g {}, kq {};
    float vowelMix = 0.0f;
    if (p.filterType == kVowel)
    {
        // CUTOFF picks the vowel (its own knob travel, so the S49 sweeps oo to ee), ENV and MOD move it too
        const auto* cd = findDef ("cutoff");
        float x = toNorm (*cd, cutoff) + p.filterEnv * envForFilter * 0.5f;
        x = juce::jlimit (0.0f, 1.0f, x) * 4.0f;
        const int i0 = std::min (3, (int) x);
        const float fr = x - (float) i0;
        const float f1 = kVowelF1[i0] + fr * (kVowelF1[i0 + 1] - kVowelF1[i0]);
        const float f2 = kVowelF2[i0] + fr * (kVowelF2[i0 + 1] - kVowelF2[i0]);
        const float q = 3.0f + 14.0f * reso;
        g[0] = std::tan (kPi * std::min (f1, nyq) / (float) sr); kq[0] = 1.0f / q;
        g[1] = std::tan (kPi * std::min (f2, nyq) / (float) sr); kq[1] = 1.0f / q;
        vowelMix = 1.0f;
    }
    else
    {
        g[0] = std::tan (kPi * fc / (float) sr);
        kq[0] = 2.0f - 1.94f * juce::jlimit (0.0f, 1.0f, reso);
    }
    std::array<float, 2> a1 {}, a2 {}, a3 {};
    for (int b = 0; b < 2; ++b)
    {
        a1[(size_t) b] = 1.0f / (1.0f + g[(size_t) b] * (g[(size_t) b] + kq[(size_t) b]));
        a2[(size_t) b] = g[(size_t) b] * a1[(size_t) b];
        a3[(size_t) b] = g[(size_t) b] * a2[(size_t) b];
    }

    // ---- the sound
    const float* sL = nullptr; const float* sR = nullptr; int sn = 0; double srcRate = sr;
    if (smp != nullptr && smp->audio.getNumSamples() > 8)
    {
        sL = smp->audio.getReadPointer (0);
        sR = smp->audio.getReadPointer (std::min (1, smp->audio.getNumChannels() - 1));
        sn = smp->audio.getNumSamples();
        srcRate = smp->sampleRate;
    }
    const float* oL = nullptr; const float* oR = nullptr; int on = 0;
    if (old != nullptr && old->audio.getNumSamples() > 8)
    {
        oL = old->audio.getReadPointer (0);
        oR = old->audio.getReadPointer (std::min (1, old->audio.getNumChannels() - 1));
        on = old->audio.getNumSamples();
    }
    const double srcPerOut = srcRate / sr;
    const double formantRate = std::pow (2.0, formant / 12.0) * srcPerOut;
    const float root = p.rootNote >= 0.0f ? p.rootNote : (smp != nullptr ? smp->rootNote : 60.0f);

    // per-stream pitch for this chunk, with DRIFT wandering each one on its own
    const int nUnison = std::max (1, v.builtUnison);
    std::array<double, kMaxStreams> streamHz {};
    std::array<float, kMaxStreams> streamGain {};
    const float unisonNorm = 1.0f / std::sqrt ((float) nUnison);
    for (int s = 0; s < v.nStreams; ++s)
    {
        auto& st = v.streams[(size_t) s];
        if (p.drift > 0.0f)
        {
            st.driftLeft -= n;
            if (st.driftLeft <= 0.0) { st.driftTarget = rng.nextFloat() * 2.0f - 1.0f; st.driftLeft = sr * (0.3 + 0.6 * rng.nextDouble()); }
            st.driftNow += (st.driftTarget - st.driftNow) * (1.0f - std::exp (-(float) n / (0.25f * (float) sr)));
        }
        const float cents = st.spread * detune + st.driftNow * p.drift * 30.0f;
        streamHz[(size_t) s] = v.freq * std::pow (2.0, (st.semis + cents * 0.01f) / 12.0);
        streamGain[(size_t) s] = (st.layer ? p.layers * 0.85f : 1.0f) * unisonNorm;
    }

    // PAD's head: travels from POSITION at SPEED and loops back over the rest of the sound
    double padLenOut = padSize * 0.001 * sr;
    if (pad && sn > 0)
    {
        const double start = position * sn;
        const double room = std::max (1.0, (double) sn - start - padLenOut * srcPerOut * 2.0);
        if (v.padHead < 0.0) v.padHead = 0.0;
        v.padHead += (double) padSpeed * srcPerOut * n;
        if (v.padHead > room) v.padHead = std::fmod (v.padHead, room);
        if (v.padHead < 0.0) v.padHead = room + std::fmod (v.padHead, room);
        v.readPos = (float) ((start + v.padHead) / sn);
    }

    const double toneNorm = 1.0 / (cycles * 0.5);
    const float velAmp = 0.3f + 0.7f * v.vel;
    const float noiseLevel = noiseAmt * noiseAmt * 0.35f;
    // TONE keeps the sound's own offset out of the low end with a gentle high-pass well under the note
    const float dcK = std::exp (-kTwoPi * (pad ? 20.0f : (float) std::min (200.0, v.freq * 0.35)) / (float) sr);
    float peak = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        // new grains
        for (int s = 0; s < v.nStreams; ++s)
        {
            auto& st = v.streams[(size_t) s];
            st.next -= 1.0;
            if (st.next > 0.0) continue;
            const double late = -st.next;
            const double hz = std::max (8.0, streamHz[(size_t) s]);
            Grain gr;
            gr.age = late;
            if (! pad)
            {
                const double period = sr / hz;
                st.next += period * (1.0 + chaos * 0.35 * (rng.nextDouble() * 2.0 - 1.0));
                gr.len = cycles * period;
                // the slice follows your note like a sampler, so every grain lines up with the last and each key
                // plays as loud as the next; FORMANT moves the slice's own colour up or down from there
                gr.rate = formantRate * std::pow (2.0, (std::log2 (hz / 440.0) * 12.0 + 69.0 - root) / 12.0);
                const double srcLen = gr.len * gr.rate;
                gr.src = readPos * std::max (0.0, (double) sn - srcLen - 4.0) + (rng.nextDouble() * 2.0 - 1.0) * chaos * 0.004 * srcRate;
                gr.fmDepth = fm * 0.5 * (srcRate / hz);
                gr.fmStep = kTwoPi * hz * p.fmRatio / sr;
                const float gn = streamGain[(size_t) s] * (float) toneNorm * 2.4f;
                gr.stream = s;
                st.amStep = kTwoPi / period;
                st.amPh = late * st.amStep;
                gr.gl = std::sqrt (1.0f - st.pan) * gn * 1.414f * 0.5f;
                gr.gr = std::sqrt (st.pan) * gn * 1.414f * 0.5f;
            }
            else
            {
                const double ratio = std::pow (2.0, (std::log2 (hz / 440.0) * 12.0 + 69.0 - root) / 12.0);
                gr.len = padLenOut;
                gr.rate = ratio * srcPerOut;
                st.next += gr.len * 0.25 * (1.0 + (0.1 + 0.3 * chaos) * (rng.nextDouble() * 2.0 - 1.0));
                const double start = position * sn + v.padHead;
                gr.src = start + (rng.nextDouble() * 2.0 - 1.0) * jitter * jitter * 0.3 * srcRate;
                gr.src = juce::jlimit (0.0, std::max (0.0, (double) sn - gr.len * gr.rate - 4.0), gr.src);
                const float gn = streamGain[(size_t) s] * 0.75f;
                gr.gl = std::sqrt (1.0f - st.pan) * gn * 1.414f;
                gr.gr = std::sqrt (st.pan) * gn * 1.414f;
            }
            gr.old = false;
            if (v.nGrains < kMaxGrainsPerVoice) v.grains[(size_t) v.nGrains++] = gr;
        }

        // TONE's pitch pulse per stream. Grains overlapping by whole periods can line up with the sound's own pitch
        // (an octave under it, say) and lose the note; a swell once per period keeps the note there.
        std::array<float, kMaxStreams> am;
        am.fill (1.0f);
        if (! pad)
            for (int s = 0; s < v.nStreams; ++s)
            {
                auto& st = v.streams[(size_t) s];
                am[(size_t) s] = (float) (1.0 - kPitchPulse * std::cos (st.amPh));
                st.amPh += st.amStep;
            }

        // every grain this note is playing
        float l = 0.0f, r = 0.0f;
        for (int k = 0; k < v.nGrains;)
        {
            auto& gr = v.grains[(size_t) k];
            const float w = hann (gr.age / gr.len);
            const float* rl = gr.old ? oL : sL;
            const float* rr = gr.old ? oR : sR;
            const int rn = gr.old ? on : sn;
            if (rl != nullptr && w > 0.0f)
            {
                double idx = gr.src + gr.age * gr.rate;
                if (! pad)
                {
                    if (gr.fmDepth > 0.0) idx += gr.fmDepth * std::sin (gr.fmStep * gr.age);
                    const float x = 0.5f * (readAt (rl, rn, idx) + readAt (rr, rn, idx)) * w * am[(size_t) juce::jlimit (0, kMaxStreams - 1, gr.stream)];
                    l += x * gr.gl; r += x * gr.gr;
                }
                else
                {
                    l += readAt (rl, rn, idx) * w * gr.gl;
                    r += readAt (rr, rn, idx) * w * gr.gr;
                }
            }
            gr.age += 1.0;
            if (gr.age >= gr.len) v.grains[(size_t) k] = v.grains[(size_t) --v.nGrains];
            else ++k;
        }

        // the envelope
        switch (v.envStage)
        {
            case 0: v.env += attackStep; if (v.env >= 1.0f) { v.env = 1.0f; v.envStage = 1; } break;
            case 1: v.env = p.sustain + (v.env - p.sustain) * decayK; break;
            default: v.env *= releaseK; break;
        }

        if (noiseLevel > 0.0f)
        {
            l += noise01 (v.noiseSeed) * noiseLevel;
            r += noise01 (v.noiseSeed) * noiseLevel;
        }

        // DC blocker
        const float yl = l - v.dcxL + dcK * v.dcyL; v.dcxL = l; v.dcyL = yl;
        const float yr = r - v.dcxR + dcK * v.dcyR; v.dcxR = r; v.dcyR = yr;

        // the filter
        float fl, fr;
        if (vowelMix > 0.0f)
        {
            float outs[2] = { 0.0f, 0.0f };
            const float in[2] = { yl, yr };
            for (int c = 0; c < 2; ++c)
            {
                // two formants side by side
                {
                    const float v3 = in[c] - v.ic2[(size_t) c];
                    const float v1 = a1[0] * v.ic1[(size_t) c] + a2[0] * v3;
                    const float v2 = v.ic2[(size_t) c] + a2[0] * v.ic1[(size_t) c] + a3[0] * v3;
                    v.ic1[(size_t) c] = 2.0f * v1 - v.ic1[(size_t) c]; v.ic2[(size_t) c] = 2.0f * v2 - v.ic2[(size_t) c];
                    outs[c] += v1 * kq[0] * 1.6f;
                }
                {
                    const float v3 = in[c] - v.jc2[(size_t) c];
                    const float v1 = a1[1] * v.jc1[(size_t) c] + a2[1] * v3;
                    const float v2 = v.jc2[(size_t) c] + a2[1] * v.jc1[(size_t) c] + a3[1] * v3;
                    v.jc1[(size_t) c] = 2.0f * v1 - v.jc1[(size_t) c]; v.jc2[(size_t) c] = 2.0f * v2 - v.jc2[(size_t) c];
                    outs[c] += v1 * kq[1] * 1.2f;
                }
                outs[c] += in[c] * 0.08f;
            }
            fl = outs[0]; fr = outs[1];
        }
        else
        {
            float outs[2];
            const float in[2] = { yl, yr };
            for (int c = 0; c < 2; ++c)
            {
                const float v3 = in[c] - v.ic2[(size_t) c];
                const float v1 = a1[0] * v.ic1[(size_t) c] + a2[0] * v3;
                const float v2 = v.ic2[(size_t) c] + a2[0] * v.ic1[(size_t) c] + a3[0] * v3;
                v.ic1[(size_t) c] = 2.0f * v1 - v.ic1[(size_t) c]; v.ic2[(size_t) c] = 2.0f * v2 - v.ic2[(size_t) c];
                outs[c] = p.filterType == kBand ? v1 * kq[0] : p.filterType == kHigh ? in[c] - kq[0] * v1 - v2 : v2;
            }
            fl = outs[0]; fr = outs[1];
        }

        const float amp = v.env * velAmp * levelGain;
        const float ol = fl * amp, orr = fr * amp;
        outL[i] += ol;
        outR[i] += orr;
        peak = std::max (peak, std::max (std::abs (ol), std::abs (orr)));
    }
    v.age += (double) n / sr;
    v.level = std::max (peak, v.level * 0.9f);
    if (v.envStage == 2 && v.env < 1.0e-4f)
    {
        v.active = false;
        v.nGrains = 0;
    }
}

//==============================================================================
void Engine::process (juce::AudioBuffer<float>& buffer, const EngineParams& p, const Transport& t, const juce::MidiBuffer* midi)
{
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n <= 0) return;
    if (mixBuf.getNumSamples() < n) mixBuf.setSize (2, n, false, false, true);
    mixBuf.clear();
    curMpe = p.mpe;
    curBendRange = p.bendRange;
    bpm = (float) t.bpm;
    hostSync = t.hasHost;

    // the sound: one that was just replaced keeps playing in the grains already started, so nothing clicks
    auto s = getSample();
    if (s.get() != lastSample.get())
    {
        oldSample = lastSample;
        oldLeft = (int) (1.2 * sr);
        for (auto& v : voices) for (int k = 0; k < v.nGrains; ++k) v.grains[(size_t) k].old = true;
        lastSample = s;
    }
    if (oldLeft > 0 && (oldLeft -= n) <= 0) oldSample.reset();
    const SampleData* smp = s.get();
    const SampleData* old = oldSample.get();

    // a beat clock, the host's when it plays
    const double bpmNow = t.bpm > 1.0 ? t.bpm : 120.0;
    const bool hostClock = t.hasHost && t.playing;

    float* L = mixBuf.getWritePointer (0);
    float* R = mixBuf.getWritePointer (1);
    static const juce::MidiBuffer noMidi;
    const auto& mb = midi != nullptr ? *midi : noMidi;
    auto it = mb.begin();
    std::array<float, kNumModTargets> globalOff {};

    int pos = 0;
    while (pos < n)
    {
        // MIDI that lands here
        for (; it != mb.end(); ++it)
        {
            const auto meta = *it;
            if (meta.samplePosition > pos) break;
            midiOffset = meta.samplePosition;
            handleMidi (meta.getMessage(), p);
        }
        int count = std::min (kChunk, n - pos);
        if (it != mb.end()) count = std::min (count, std::max (1, (*it).samplePosition - pos));

        updateLfos (p, t, pos, count);

        // the MOD rows: LFOs and the wheel move every note alike; the per-note sources reach whole-sound targets through the loudest note
        globalOff.fill (0.0f);
        const Voice* loudest = nullptr;
        for (auto& v : voices) if (v.active && (loudest == nullptr || v.env > loudest->env)) loudest = &v;
        for (int k = 0; k < kNumMods; ++k)
        {
            const auto& md = p.mod[(size_t) k];
            float now = 0.0f;
            if (md.src != kSrcOff && md.dst != kDstOff && md.amt != 0.0f)
            {
                const bool shared = md.src == kSrcLfo1 || md.src == kSrcLfo2 || md.src == kSrcWheel;
                const float sv = shared ? (md.src == kSrcWheel ? modWheel : lfoNow[(size_t) (md.src - kSrcLfo1)])
                                        : (loudest != nullptr ? voiceSource (*loudest, md.src) : 0.0f);
                now = md.amt * sv;
                if (shared || isGlobalTarget (md.dst)) globalOff[(size_t) md.dst] += now;
            }
            shownMod[(size_t) k] = juce::jlimit (-1.0f, 1.0f, now);
        }

        double ppq = hostClock ? t.ppq + (double) pos / sr * bpmNow / 60.0 : freePpq;
        float scanTri = 0.0f;
        if (p.scanRate > 0)
        {
            const double q = scanQuarters (p.scanRate);
            const double x = std::fmod (std::max (0.0, ppq) / q, 1.0);
            scanTri = (float) (x < 0.5 ? 2.0 * x : 2.0 - 2.0 * x);
        }
        if (! hostClock) freePpq += (double) count / sr * bpmNow / 60.0;

        for (auto& v : voices)
            if (v.active) renderVoice (v, p, globalOff, smp, old, L + pos, R + pos, count, scanTri);
        pos += count;
    }
    for (; it != mb.end(); ++it) { midiOffset = (*it).samplePosition; handleMidi ((*it).getMessage(), p); }

    // ---- FX on everything
    driveS.setTargetValue (moved (kDstDrive, p.drive * 100.0f, globalOff) * 0.01f);
    chorusS.setTargetValue (moved (kDstChorus, p.chorus * 100.0f, globalOff) * 0.01f);
    delayS.setTargetValue (moved (kDstDelay, p.delay * 100.0f, globalOff) * 0.01f);
    reverbS.setTargetValue (moved (kDstReverb, p.reverb * 100.0f, globalOff) * 0.01f);
    shimmerS.setTargetValue (moved (kDstShimmer, p.shimmer * 100.0f, globalOff) * 0.01f);
    widthS.setTargetValue (moved (kDstWidth, p.width * 100.0f, globalOff) * 0.01f);
    outS.setTargetValue (juce::Decibels::decibelsToGain (p.outDb) * 0.9f);

    // DRIVE: from warm to biting, the level held roughly steady
    if (driveS.isSmoothing() || driveS.getTargetValue() > 0.0f)
        for (int i = 0; i < n; ++i)
        {
            const float d = driveS.getNextValue();
            const float a = std::min (1.0f, d * 3.0f), k = 1.0f + 10.0f * d;
            const float norm = 1.0f / std::pow (k, 0.6f);
            L[i] = (1.0f - a) * L[i] + a * std::tanh (k * L[i]) * norm;
            R[i] = (1.0f - a) * R[i] + a * std::tanh (k * R[i]) * norm;
        }

    // CHORUS
    {
        const float c = chorusS.getNextValue();
        chorusS.skip (n - 1);
        if (c > 0.001f)
        {
            chorusFx.setMix (c * 0.5f);
            chorusFx.setDepth (0.2f + 0.4f * c);
            juce::dsp::AudioBlock<float> blk (mixBuf);
            blk = blk.getSubBlock (0, (size_t) n);
            for (size_t st = 0; st < (size_t) n; st += 512)
            {
                auto sub = blk.getSubBlock (st, std::min ((size_t) 512, (size_t) n - st));
                chorusFx.process (juce::dsp::ProcessContextReplacing<float> (sub));
            }
        }
    }

    // DELAY: ping-pong echoes on the beat
    {
        const int size = (int) dly.l.size();
        const double want = delayQuarters (p.delayTime) * 60.0 / bpmNow;
        const int D = juce::jlimit (16, size - 2, (int) (want * sr));
        const float lpK = 1.0f - std::exp (-kTwoPi * 5500.0f / (float) sr);
        for (int i = 0; i < n; ++i)
        {
            const float d = delayS.getNextValue();
            int r = dly.w - D; if (r < 0) r += size;
            const float el = dly.l[(size_t) r], er = dly.r[(size_t) r];
            const float fb = 0.15f + 0.6f * d;
            dly.lpL += lpK * (er - dly.lpL);
            dly.lpR += lpK * (el - dly.lpR);
            const float in = d > 0.0f ? 0.5f * (L[i] + R[i]) : 0.0f;
            dly.l[(size_t) dly.w] = in + fb * dly.lpL;
            dly.r[(size_t) dly.w] = fb * dly.lpR;
            dly.w = (dly.w + 1) % size;
            const float mixAmt = 0.55f * std::sqrt (d);
            L[i] += el * mixAmt;
            R[i] += er * mixAmt;
        }
    }

    // REVERB, with SHIMMER growing an octave up inside it
    {
        const float rv = reverbS.getTargetValue();
        hall.setTime (1.0f + 7.0f * std::pow (rv, 1.3f) + 3.0f * shimmerS.getTargetValue(), 0.62f);
        for (int i = 0; i < n; ++i)
        {
            const float rvNow = reverbS.getNextValue();
            const float sh = shimmerS.getNextValue();
            const float send = std::max (rvNow, sh * 0.6f);
            float hl, hr;
            hall.process (L[i] * send + shimFbL, R[i] * send + shimFbR, hl, hr);
            float sl = 0.0f, srr = 0.0f;
            if (sh > 0.0005f) { sl = shiftL.process (hl); srr = shiftR.process (hr); }
            shimFbL = sl * sh * 0.5f;
            shimFbR = srr * sh * 0.5f;
            const float wet = std::min (1.0f, rvNow * 1.2f + sh * 0.5f);
            L[i] = L[i] * (1.0f - 0.3f * rvNow) + wet * (hl + sl * sh * 0.6f);
            R[i] = R[i] * (1.0f - 0.3f * rvNow) + wet * (hr + srr * sh * 0.6f);
        }
    }

    // WIDTH, OUTPUT and a soft ceiling
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float wdt = widthS.getNextValue();
        const float o = outS.getNextValue();
        const float m = 0.5f * (L[i] + R[i]), sd = 0.5f * (L[i] - R[i]) * wdt;
        float l = (m + sd) * o, r = (m - sd) * o;
        auto soft = [] (float x)
        {
            const float a = std::abs (x);
            return a < 0.9f ? x : std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f), x);
        };
        l = soft (l); r = soft (r);
        L[i] = l; R[i] = r;
        peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
    }
    outLevel = std::max (peak, outLevel.load() * 0.8f);

    // into the host's buffer
    const int outs = buffer.getNumChannels();
    if (outs == 1)
    {
        auto* o = buffer.getWritePointer (0);
        for (int i = 0; i < n; ++i) o[i] = 0.5f * (L[i] + R[i]);
    }
    else
    {
        buffer.copyFrom (0, 0, mixBuf, 0, 0, n);
        buffer.copyFrom (1, 0, mixBuf, 1, 0, n);
    }

    // ---- for the screen
    float env = 0.0f;
    int shownN = 0, sv = 0;
    for (auto& v : voices)
    {
        if (! v.active) continue;
        env = std::max (env, v.env);
        if (sv < kMaxVoices)
        {
            shownVoices[(size_t) sv].note = v.note;
            shownVoices[(size_t) sv].level = v.env * (0.3f + 0.7f * v.vel);
            shownVoices[(size_t) sv].pos = v.readPos;
            ++sv;
        }
        if (smp != nullptr && smp->audio.getNumSamples() > 0)
            for (int k = 0; k < v.nGrains && shownN < kShownGrains; k += std::max (1, v.nGrains / 8))
            {
                const auto& gr = v.grains[(size_t) k];
                if (gr.old) continue;
                auto& sg = shown[(size_t) shownN++];
                sg.pos = (float) ((gr.src + gr.age * gr.rate) / smp->audio.getNumSamples());
                sg.amp = hann (gr.age / gr.len) * v.env;
                sg.semis = (float) (v.note - 60);
                sg.size = (float) (gr.len / sr);
            }
    }
    for (int k = sv; k < kMaxVoices; ++k) shownVoices[(size_t) k].note = -1;
    numShown = shownN;
    shownEnv = env;
    for (int k = 0; k < kNumLfos; ++k) shownLfo[(size_t) k] = lfoNow[(size_t) k];
    {
        int k = 0;
        for (auto& v : voices) if (v.active && (v.held || v.sustained) && k < kMaxVoices) shownNotes[(size_t) k++] = v.note;
        for (; k < kMaxVoices; ++k) shownNotes[(size_t) k] = -1;
    }
    shownPosition = p.position;
    if (smp != nullptr && smp->audio.getNumSamples() > 0)
    {
        const double sn = smp->audio.getNumSamples();
        shownSpread = p.engine == kPad ? (float) ((p.padSizeMs * 0.001 * smp->sampleRate * 0.5 + p.padJitter * p.padJitter * 0.3 * smp->sampleRate) / sn)
                                       : (float) (p.grainCycles * smp->sampleRate / 261.6 * 0.5 / sn);
    }

    // the spectrum's feed
    {
        int s1, n1, s2, n2;
        specFifo.prepareToWrite (n, s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) specData[(size_t) (s1 + i)] = 0.5f * (L[i] + R[i]);
        for (int i = 0; i < n2; ++i) specData[(size_t) (s2 + i)] = 0.5f * (L[n1 + i] + R[n1 + i]);
        specFifo.finishedWrite (n1 + n2);
    }
    samplesDone += n;
}
} // namespace lumn
