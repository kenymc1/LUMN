#include "Builtins.h"
#include <functional>

namespace lumn
{
namespace
{
constexpr double kTwoPi = 6.283185307179586;
constexpr double kPi = 3.141592653589793;
constexpr double kC = 261.6255653005986;   // C3 in Ableton (middle C)

struct Buf { float* L; float* R; int len; double sr; };

/** A slow fade in and out, so a sound never clicks at its ends. */
float edges (int i, int len, double sr, double in, double out)
{
    const double t = i / sr, left = (len - 1 - i) / sr;
    double g = 1.0;
    if (t < in) g *= 0.5 - 0.5 * std::cos (kPi * t / in);
    if (left < out) g *= 0.5 - 0.5 * std::cos (kPi * std::max (0.0, left) / out);
    return (float) g;
}
void applyEdges (Buf b, double in, double out)
{
    for (int i = 0; i < b.len; ++i) { const float g = edges (i, b.len, b.sr, in, out); b.L[i] *= g; b.R[i] *= g; }
}

/** A sawtooth with its corners smoothed (PolyBLEP), so it doesn't alias. t is the phase 0..1, dt the step. */
double blepSaw (double t, double dt)
{
    double v = 2.0 * t - 1.0;
    if (t < dt) { const double x = t / dt; v -= x + x - x * x - 1.0; }
    else if (t > 1.0 - dt) { const double x = (t - 1.0) / dt; v -= x * x + x + x + 1.0; }
    return v;
}
double blepPulse (double t, double dt, double width)
{
    double t2 = t + 1.0 - width;
    if (t2 >= 1.0) t2 -= 1.0;
    return 0.5 * (blepSaw (t, dt) - blepSaw (t2, dt));
}

struct OnePole
{
    double a = 0, z = 0;
    void set (double hz, double sr) { a = 1.0 - std::exp (-kTwoPi * hz / sr); }
    double run (double x) { z += a * (x - z); return z; }
};

/** A two-pole resonator, for breath and pitched noise. */
struct Reson
{
    double b1 = 0, b2 = 0, g = 0, y1 = 0, y2 = 0;
    void set (double hz, double q, double sr)
    {
        const double r = std::exp (-kPi * hz / (q * sr));
        b1 = 2.0 * r * std::cos (kTwoPi * hz / sr);
        b2 = -r * r;
        g = 1.0 - r;
    }
    double run (double x) { const double y = g * x + b1 * y1 + b2 * y2; y2 = y1; y1 = y; return y; }
};

/** A state variable filter (TPT) whose cutoff can move every sample. */
struct Svf
{
    double ic1 = 0, ic2 = 0, lpOut = 0, bpOut = 0;
    void run (double x, double hz, double res, double sr)
    {
        hz = juce::jlimit (20.0, 0.45 * sr, hz);
        const double g = std::tan (kPi * hz / sr), k = 2.0 - 2.0 * juce::jlimit (0.0, 0.97, res);
        const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
        lpOut = v2; bpOut = v1;
    }
};

double cents (double c) { return std::pow (2.0, c / 1200.0); }
void panGains (double pan, float& gl, float& gr) { gl = (float) (std::cos (pan * kPi * 0.5) * 1.4142); gr = (float) (std::sin (pan * kPi * 0.5) * 1.4142); }

/** Harmonic voices whose spectrum can change over time: amp (harmonic, its Hz, seconds) gives each harmonic's level. */
using AmpFn = std::function<double (int, double, double)>;
void additive (Buf b, double f0, int nVoices, double detuneCt, double vibHz, double vibDepth, double spread,
               juce::Random& rnd, const AmpFn& amp, double gain = 1.0, int maxH = 60)
{
    constexpr int kBlock = 32;
    std::vector<double> a ((size_t) maxH + 1);
    for (int v = 0; v < nVoices; ++v)
    {
        const double off = nVoices > 1 ? (v - (nVoices - 1) * 0.5) / ((nVoices - 1) * 0.5) : 0.0;
        const double f = f0 * cents (off * detuneCt);
        float gl, gr; panGains (0.5 + 0.5 * spread * off, gl, gr);
        const int nH = std::max (1, std::min (maxH, (int) (0.45 * b.sr / f)));
        const double vph = rnd.nextDouble() * kTwoPi, vhz = vibHz * (0.9 + 0.2 * rnd.nextDouble());
        double ph = rnd.nextDouble() * kTwoPi;
        const double g = gain / std::sqrt ((double) nVoices);
        for (int i0 = 0; i0 < b.len; i0 += kBlock)
        {
            const double t0 = i0 / b.sr;
            for (int h = 1; h <= nH; ++h) a[(size_t) h] = amp (h, h * f, t0);
            const int n = std::min (kBlock, b.len - i0);
            for (int j = 0; j < n; ++j)
            {
                const double t = (i0 + j) / b.sr;
                ph += kTwoPi * f * (1.0 + vibDepth * std::sin (kTwoPi * vhz * t + vph)) / b.sr;
                if (ph > kTwoPi) ph -= kTwoPi;
                const double s1 = std::sin (ph), twoC = 2.0 * std::cos (ph);
                double prev = 0.0, cur = s1, sum = a[1] * s1;
                for (int h = 2; h <= nH; ++h) { const double nx = twoC * cur - prev; prev = cur; cur = nx; sum += a[(size_t) h] * nx; }
                b.L[i0 + j] += (float) (sum * g) * gl;
                b.R[i0 + j] += (float) (sum * g) * gr;
            }
        }
    }
}

/** A vowel: the centre, level and width of its first four formants. */
struct Vowel { double f[4], a[4], w[4]; };
Vowel vowel (char c)
{
    switch (c)
    {
        case 'e': return { { 530, 1840, 2480, 3400 }, { 1.0, 0.45, 0.25, 0.08 }, { 80, 120, 160, 250 } };
        case 'i': return { { 290, 2290, 3010, 3600 }, { 1.0, 0.3, 0.3, 0.1 }, { 70, 130, 180, 250 } };
        case 'o': return { { 570, 840, 2410, 3400 }, { 1.0, 0.55, 0.12, 0.05 }, { 80, 100, 160, 250 } };
        case 'u': return { { 310, 870, 2240, 3300 }, { 1.0, 0.25, 0.06, 0.03 }, { 70, 100, 160, 250 } };
        default:  return { { 730, 1090, 2440, 3400 }, { 1.0, 0.5, 0.25, 0.1 }, { 90, 110, 160, 250 } };
    }
}
Vowel mixVowel (const Vowel& x, const Vowel& y, double m)
{
    Vowel v {};
    for (int k = 0; k < 4; ++k) { v.f[k] = x.f[k] + (y.f[k] - x.f[k]) * m; v.a[k] = x.a[k] + (y.a[k] - x.a[k]) * m; v.w[k] = x.w[k] + (y.w[k] - x.w[k]) * m; }
    return v;
}
/** Moves through the vowels in seq over the 4 seconds. */
Vowel vowelAt (const char* seq, double t, double total = 4.0)
{
    const int n = (int) std::strlen (seq);
    if (n == 1) return vowel (seq[0]);
    const double x = juce::jlimit (0.0, 0.9999, t / total) * (n - 1);
    const int k = (int) x;
    const double m = x - k, s = m * m * (3.0 - 2.0 * m);
    return mixVowel (vowel (seq[k]), vowel (seq[k + 1]), s);
}
double formantAmp (const Vowel& v, double hz, double h)
{
    double a = 0.015 / h;
    for (int k = 0; k < 4; ++k) { const double d = (hz - v.f[k]) / v.w[k]; a += v.a[k] * std::exp (-0.5 * d * d); }
    return a;
}

/** Breath shaped by a vowel (noise through its formants). level (t) shapes it over time. */
void breath (Buf b, const char* seq, juce::Random& rnd, double gain, const std::function<double (double)>& level)
{
    Reson rl[4], rr[4];
    for (int i = 0; i < b.len; ++i)
    {
        const double t = i / b.sr;
        if (i % 64 == 0)
        {
            const auto v = vowelAt (seq, t);
            for (int k = 0; k < 4; ++k) { rl[k].set (v.f[k], v.f[k] / v.w[k] * 1.5, b.sr); rr[k].set (v.f[k] * 1.01, v.f[k] / v.w[k] * 1.5, b.sr); }
        }
        const auto v = vowelAt (seq, t);
        const double nl = rnd.nextDouble() * 2.0 - 1.0, nr = rnd.nextDouble() * 2.0 - 1.0;
        double ol = 0, orr = 0;
        for (int k = 0; k < 4; ++k) { ol += v.a[k] * rl[k].run (nl); orr += v.a[k] * rr[k].run (nr); }
        const double g = gain * level (t);
        b.L[i] += (float) (ol * g);
        b.R[i] += (float) (orr * g);
    }
}

/** A stack of saws through a filter that moves: cutoff (t) in Hz. */
void sawStack (Buf b, double f0, int nVoices, double detuneCt, double spread, juce::Random& rnd,
               const std::function<double (double)>& cutoff, double res, double gain, double pulseWidth = 0.0)
{
    for (int v = 0; v < nVoices; ++v)
    {
        const double off = nVoices > 1 ? (v - (nVoices - 1) * 0.5) / ((nVoices - 1) * 0.5) : 0.0;
        const double f = f0 * cents (off * detuneCt), dt = f / b.sr;
        float gl, gr; panGains (0.5 + 0.5 * spread * off, gl, gr);
        double ph = rnd.nextDouble();
        Svf flt;
        const double g = gain / std::sqrt ((double) nVoices);
        for (int i = 0; i < b.len; ++i)
        {
            ph += dt; if (ph >= 1.0) ph -= 1.0;
            const double x = pulseWidth > 0.0 ? blepPulse (ph, dt, pulseWidth) : blepSaw (ph, dt);
            flt.run (x, cutoff (i / b.sr), res, b.sr);
            b.L[i] += (float) (flt.lpOut * g) * gl;
            b.R[i] += (float) (flt.lpOut * g) * gr;
        }
    }
}

/** A struck or plucked tone made of partials that each fade at their own speed, starting at onset. */
struct Partial { double ratio, amp, decay; };
void strike (Buf b, double onset, double f0, const std::vector<Partial>& ps, double gain, double pan = 0.5, double floor = 0.0, double widthCt = 3.0)
{
    float gl, gr; panGains (pan, gl, gr);
    const int i0 = std::max (0, (int) (onset * b.sr));
    for (size_t k = 0; k < ps.size(); ++k)
    {
        const auto& p = ps[k];
        const double f = f0 * p.ratio;
        if (f > 0.45 * b.sr) continue;
        const double fl = f * cents (-widthCt * 0.5), fr = f * cents (widthCt * 0.5);
        const int iEnd = std::min (b.len, i0 + (int) ((floor > 0.0 ? 100.0 : p.decay * 7.0) * b.sr));
        for (int i = i0; i < iEnd; ++i)
        {
            const double t = (i - i0) / b.sr;
            const double e = p.amp * (floor + (1.0 - floor) * std::exp (-t / p.decay)) * std::min (1.0, t / 0.0015);
            b.L[i] += (float) (gain * e * std::sin (kTwoPi * fl * t + k)) * gl;
            b.R[i] += (float) (gain * e * std::sin (kTwoPi * fr * t + k * 1.3)) * gr;
        }
    }
}

/** A plucked string (Karplus-Strong). bright 0..1 is the pluck's brightness, decay the seconds it rings. */
void pluck (Buf b, double onset, double f0, double bright, double decay, double gain, juce::Random& rnd, double pan = 0.5)
{
    const double period = b.sr / f0;
    const int N = std::max (2, (int) std::lround (period - 0.5));
    std::vector<double> d ((size_t) N + 1, 0.0);
    OnePole lp; lp.set (300.0 + 9000.0 * bright * bright, b.sr);
    for (int i = 0; i < N; ++i) d[(size_t) i] = lp.run (rnd.nextDouble() * 2.0 - 1.0);
    const double loss = std::pow (0.001, 1.0 / (decay * f0));   // -60 dB after decay seconds (before the loop's own damping)
    const double keep = 0.5 + 0.45 * bright;                     // how much of the newest sample the loop keeps: brighter rings longer
    float gl, gr; panGains (pan, gl, gr);
    int w = 0;
    double prev = 0.0;
    for (int i = std::max (0, (int) (onset * b.sr)); i < b.len; ++i)
    {
        const double y = d[(size_t) w];
        const double nx = loss * (keep * y + (1.0 - keep) * prev);
        prev = y;
        d[(size_t) w] = nx;
        w = (w + 1) % N;
        b.L[i] += (float) (y * gain) * gl;
        b.R[i] += (float) (y * gain) * gr;
    }
}

/** Two-operator FM. index (t) is the depth, env (t) the level. */
void fmTone (Buf b, double f0, double ratio, const std::function<double (double)>& index, const std::function<double (double)>& env,
             double gain, double widthCt = 4.0, double feedback = 0.0)
{
    for (int side = 0; side < 2; ++side)
    {
        const double f = f0 * cents ((side == 0 ? -0.5 : 0.5) * widthCt);
        auto* out = side == 0 ? b.L : b.R;
        double pc = 0, pm = 0, last = 0;
        for (int i = 0; i < b.len; ++i)
        {
            const double t = i / b.sr;
            pm += kTwoPi * f * ratio / b.sr;
            pc += kTwoPi * f / b.sr;
            const double m = std::sin (pm + feedback * last) * index (t);
            last = std::sin (pm + feedback * last);
            out[i] += (float) (gain * env (t) * std::sin (pc + m));
        }
    }
}

/** A gate that opens for duty of each step (seconds), with short smooth edges. */
double gate (double t, double step, double duty, double att = 0.004, double rel = 0.012)
{
    const double pos = std::fmod (t, step), on = duty * step;
    if (pos < att) return pos / att;
    if (pos < on) return 1.0;
    if (pos < on + rel) return 1.0 - (pos - on) / rel;
    return 0.0;
}
void multiply (Buf b, const std::function<double (double)>& g)
{
    for (int i = 0; i < b.len; ++i) { const float x = (float) g (i / b.sr); b.L[i] *= x; b.R[i] *= x; }
}
void softClip (Buf b, double drive)
{
    for (int i = 0; i < b.len; ++i) { b.L[i] = (float) std::tanh (drive * b.L[i]); b.R[i] = (float) std::tanh (drive * b.R[i]); }
}
double peakOf (Buf b) { double p = 0; for (int i = 0; i < b.len; ++i) p = std::max (p, (double) std::max (std::abs (b.L[i]), std::abs (b.R[i]))); return p; }
void normalise (Buf b, double to) { const double p = peakOf (b); if (p > 1.0e-9) for (int i = 0; i < b.len; ++i) { b.L[i] = (float) (b.L[i] * to / p); b.R[i] = (float) (b.R[i] * to / p); } }

double smooth01 (double x) { x = juce::jlimit (0.0, 1.0, x); return x * x * (3.0 - 2.0 * x); }
double sawAmp (int h) { return 1.0 / h; }
double squareAmp (int h) { return (h % 2 == 1) ? 1.0 / h : 0.0; }
double tilt (double hz, double brightHz) { return 1.0 / (1.0 + std::pow (hz / brightHz, 2.0)); }

const std::vector<Partial> kGlass { { 1, 1, 2.8 }, { 2, .55, 2.2 }, { 3.01, .35, 1.6 }, { 4.17, .28, 1.3 }, { 5.43, .2, 1.0 }, { 6.8, .12, .8 }, { 8.2, .08, .6 } };
const std::vector<Partial> kBar { { 1, 1, 1.6 }, { 3.93, .45, .5 }, { 9.2, .2, .18 }, { 2.0, .12, 1.0 } };
const std::vector<Partial> kBox { { 1, 1, 1.8 }, { 2, .35, 1.2 }, { 4.2, .3, .6 }, { 5.4, .2, .4 }, { 8.9, .12, .25 } };
const std::vector<Partial> kBell { { 0.5, .5, 2.5 }, { 1, 1, 2.0 }, { 1.19, .45, 1.6 }, { 1.5, .35, 1.2 }, { 2.0, .4, 1.0 }, { 2.74, .25, .7 }, { 3.76, .15, .5 }, { 5.4, .1, .35 } };

void makeSound (int which, Buf b, juce::Random& rnd)
{
    const double c3 = kC, c2 = kC * 0.5, c4 = kC * 2.0;
    switch (which)
    {
        // ---------------- PADS
        case 0:   // Warm Strings: seven saws, the filter opening across the sound
            sawStack (b, c3, 7, 14, 0.9, rnd, [] (double t) { return 700.0 * std::pow (2.0, t * 0.65); }, 0.15, 0.5);
            sawStack (b, c2, 2, 8, 0.4, rnd, [] (double t) { return 500.0 + 300.0 * t; }, 0.1, 0.25);
            applyEdges (b, 0.4, 0.4);
            break;
        case 1:   // Glass Choir: a sung "ah" that turns to "oo", glass ringing over it
            additive (b, c3, 4, 10, 4.8, 0.004, 0.7, rnd, [] (int h, double hz, double t) { return formantAmp (vowelAt ("ao", t), hz, h); }, 1.0, 30);
            strike (b, 0.0, c4, kGlass, 0.18, 0.5, 0.25);
            applyEdges (b, 0.3, 0.4);
            break;
        case 2:   // Analog Haze: two pulse waves drifting apart, width and filter moving
            for (int k = 0; k < 2; ++k)
            {
                const double f = c3 * cents (k == 0 ? -6.0 : 7.0), dt = f / b.sr;
                float gl, gr; panGains (k == 0 ? 0.2 : 0.8, gl, gr);
                double ph = rnd.nextDouble();
                Svf flt;
                for (int i = 0; i < b.len; ++i)
                {
                    const double t = i / b.sr;
                    ph += dt * (1.0 + 0.002 * std::sin (kTwoPi * (0.3 + 0.2 * k) * t)); if (ph >= 1.0) ph -= 1.0;
                    const double pw = 0.5 + 0.38 * std::sin (kTwoPi * 0.25 * t + k * 2.0);
                    flt.run (blepPulse (ph, dt, pw), 900.0 + 1800.0 * (0.5 + 0.5 * std::sin (kTwoPi * 0.18 * t)), 0.3, b.sr);
                    b.L[i] += (float) (flt.lpOut * 0.6) * gl; b.R[i] += (float) (flt.lpOut * 0.6) * gr;
                }
            }
            applyEdges (b, 0.3, 0.4);
            break;
        case 3:   // Bowed Air: breath through pipes tuned to C, a soft tone underneath that grows
        {
            Reson rl[5], rr[5];
            for (int k = 0; k < 5; ++k) { rl[k].set (c3 * (k + 1), 90.0, b.sr); rr[k].set (c3 * (k + 1) * 1.002, 90.0, b.sr); }
            OnePole hl, hr; hl.set (4000.0, b.sr); hr.set (4000.0, b.sr);
            for (int i = 0; i < b.len; ++i)
            {
                const double t = i / b.sr;
                const double nl = rnd.nextDouble() * 2.0 - 1.0, nr = rnd.nextDouble() * 2.0 - 1.0;
                double vl = 0, vr = 0;
                for (int k = 0; k < 5; ++k) { vl += rl[k].run (nl) / (k + 1); vr += rr[k].run (nr) / (k + 1); }
                const double gust = 0.65 + 0.35 * std::sin (kTwoPi * 0.31 * t) * std::sin (kTwoPi * 0.13 * t + 1.0);
                b.L[i] += (float) ((vl * 3.5 + 0.04 * hl.run (nl)) * gust);
                b.R[i] += (float) ((vr * 3.5 + 0.04 * hr.run (nr)) * gust);
            }
            additive (b, c3, 2, 4, 0.2, 0.002, 0.5, rnd, [] (int h, double, double t) { return (0.1 + 0.25 * t / 4.0) / (h * h); }, 1.0, 6);
            applyEdges (b, 0.3, 0.4);
            break;
        }
        case 4:   // Organ Bloom: drawbars that pull out one by one
            additive (b, c3, 3, 6, 5.5, 0.0015, 0.6, rnd, [] (int h, double, double t)
            {
                static const int bars[] = { 1, 2, 3, 4, 6, 8, 10, 12, 16 };
                for (int k = 0; k < 9; ++k)
                    if (bars[k] == h) return (k == 0 ? 1.0 : 0.8 / std::sqrt ((double) k)) * smooth01 (t * 2.2 - k * 0.45 + 0.4);
                return 0.0;
            }, 1.0, 16);
            additive (b, c2, 1, 0, 0, 0, 0, rnd, [] (int h, double, double) { return h == 1 ? 0.5 : 0.0; }, 1.0, 1);
            applyEdges (b, 0.2, 0.4);
            break;
        case 5:   // Dusk Wash: dark and wide, brightening as it goes, odd harmonics fading in
            additive (b, c3, 5, 18, 0.25, 0.003, 1.0, rnd, [] (int h, double hz, double t)
            {
                const double bright = 300.0 * std::pow (2.0, t * 0.9);
                return sawAmp (h) * tilt (hz, bright) * (h % 2 == 1 ? 1.0 : 0.4 + 0.15 * t);
            }, 1.0, 48);
            applyEdges (b, 0.5, 0.4);
            break;

        // ---------------- KEYS
        case 6:   // Electric Tines: a soft electric piano, the tine ringing, a gentle tremolo
            for (int side = 0; side < 2; ++side)
            {
                const double f = c3 * (side == 0 ? 1.0 : 1.0012);
                auto* out = side == 0 ? b.L : b.R;
                for (int i = 0; i < b.len; ++i)
                {
                    const double t = i / b.sr;
                    const double index = 0.2 + 1.8 * std::exp (-t / 0.35);
                    const double m = std::sin (kTwoPi * f * t) * index;
                    const double body = std::sin (kTwoPi * f * t + m);
                    const double tine = 0.25 * std::sin (kTwoPi * f * 7.0 * t) * std::exp (-t / 0.09);
                    const double env = 0.3 + 0.7 * std::exp (-t / 1.6);
                    const double trem = 1.0 + 0.12 * std::sin (kTwoPi * 4.2 * t + side * kPi);
                    out[i] += (float) ((body + tine) * env * trem);
                }
            }
            applyEdges (b, 0.002, 0.3);
            break;
        case 7:   // Felt Piano: soft hammers, strings a little stretched, a muffled thump
        {
            std::vector<Partial> ps;
            const double B = 0.0004;
            for (int h = 1; h <= 16; ++h) ps.push_back ({ h * std::sqrt (1.0 + B * h * h), std::exp (-0.35 * h) * 1.4, 3.0 / (1.0 + 0.35 * h) });
            strike (b, 0.0, c3, ps, 0.5, 0.45, 0.04, 2.0);
            strike (b, 0.0, c3 * cents (3), ps, 0.35, 0.6, 0.04, 2.0);
            OnePole th; th.set (180.0, b.sr);
            for (int i = 0; i < (int) (0.06 * b.sr); ++i) { const double v = th.run (rnd.nextDouble() * 2 - 1) * std::exp (-i / (0.015 * b.sr)) * 3.0; b.L[i] += (float) v; b.R[i] += (float) v; }
            applyEdges (b, 0.001, 0.3);
            break;
        }
        case 8:   // Bell Mallet: struck bars, the overtones dying first
            strike (b, 0.0, c3, kBar, 0.6, 0.5, 0.0, 4.0);
            strike (b, 0.0, c4, kBar, 0.15, 0.5, 0.0, 6.0);
            applyEdges (b, 0.001, 0.3);
            break;
        case 9:   // Pluck Wood: a plucked string with a little body
            pluck (b, 0.0, c3, 0.7, 9.0, 0.9, rnd, 0.42);
            pluck (b, 0.0, c3 * cents (4), 0.6, 8.0, 0.7, rnd, 0.58);
            {
                Reson body; body.set (220.0, 4.0, b.sr);
                for (int i = 0; i < b.len; ++i) { const double v = body.run (0.5 * (b.L[i] + b.R[i])) * 0.4; b.L[i] += (float) v; b.R[i] += (float) v; }
            }
            applyEdges (b, 0.001, 0.3);
            break;
        case 10:   // Toy Box: a little music box comb, two notes apart in time
            strike (b, 0.0, c4, kBox, 0.5, 0.4, 0.0, 6.0);
            strike (b, 0.02, c4 * 2.0, kBox, 0.18, 0.65, 0.0, 6.0);
            applyEdges (b, 0.001, 0.3);
            break;
        case 11:   // Clav Bite: a narrow pulse, the filter snapping shut
        {
            const double dt = c3 / b.sr;
            double ph = 0;
            Svf fl, fr;
            for (int i = 0; i < b.len; ++i)
            {
                const double t = i / b.sr;
                ph += dt; if (ph >= 1.0) ph -= 1.0;
                const double x = blepPulse (ph, dt, 0.22) * (0.25 + 0.75 * std::exp (-t / 1.2));
                const double cut = 500.0 + 6000.0 * std::exp (-t / 0.25);
                fl.run (x, cut, 0.55, b.sr); fr.run (x, cut * 1.04, 0.55, b.sr);
                b.L[i] += (float) (fl.lpOut + 0.3 * fl.bpOut); b.R[i] += (float) (fr.lpOut + 0.3 * fr.bpOut);
            }
            applyEdges (b, 0.001, 0.3);
            break;
        }

        // ---------------- LEADS
        case 12:   // Saw Stack: three saws, the filter breathing
            sawStack (b, c3, 3, 12, 0.7, rnd, [] (double t) { return 3200.0 + 2200.0 * std::sin (kTwoPi * 0.4 * t); }, 0.25, 0.7);
            applyEdges (b, 0.005, 0.3);
            break;
        case 13:   // Reed Lead: hollow and woody, vibrato coming in late
            additive (b, c3, 1, 0, 5.2, 0.0, 0.0, rnd, [] (int h, double hz, double t)
            {
                const double odd = h % 2 == 1 ? 1.0 : 0.08 + 0.1 * t / 4.0;
                const double res = 1.0 + 1.5 * std::exp (-0.5 * std::pow ((hz - 1500.0) / 400.0, 2.0));
                return odd * res / h * tilt (hz, 2500.0 + 600.0 * t);
            }, 1.0, 40);
            for (int i = 0; i < b.len; ++i)   // vibrato as a level wobble that grows (keeps the pitch true for TONE)
            {
                const double t = i / b.sr, w = 1.0 + 0.08 * smooth01 ((t - 1.0) / 1.5) * std::sin (kTwoPi * 5.3 * t);
                b.L[i] *= (float) w; b.R[i] *= (float) (w * 0.98);
            }
            applyEdges (b, 0.02, 0.3);
            break;
        case 14:   // Square Glow: a soft square, a slow filter and a touch of chorus
            sawStack (b, c3, 2, 6, 0.6, rnd, [] (double t) { return 1400.0 + 1600.0 * smooth01 (t / 3.0); }, 0.2, 0.8, 0.5);
            applyEdges (b, 0.01, 0.3);
            break;
        case 15:   // Whistle: a pure tone with breath around it
        {
            additive (b, c4, 1, 0, 5.0, 0.004, 0.0, rnd, [] (int h, double, double) { return h == 1 ? 1.0 : (h == 2 ? 0.06 : 0.02); }, 1.0, 3);
            Reson rl, rr; rl.set (c4, 25.0, b.sr); rr.set (c4 * 2.0, 18.0, b.sr);
            for (int i = 0; i < b.len; ++i)
            {
                const double t = i / b.sr, n = rnd.nextDouble() * 2 - 1;
                const double air = (0.6 * rl.run (n) + 0.3 * rr.run (n)) * (0.6 + 0.4 * std::sin (kTwoPi * 0.5 * t));
                b.L[i] += (float) (air * 2.0); b.R[i] += (float) (air * 1.8);
            }
            applyEdges (b, 0.05, 0.3);
            break;
        }
        case 16:   // Brass Bright: a horn section swelling, brighter as it gets louder
            additive (b, c3, 3, 8, 5.0, 0.0025, 0.6, rnd, [] (int h, double hz, double t)
            {
                const double swell = smooth01 (t / 1.6);
                return sawAmp (h) * tilt (hz, 500.0 + 3500.0 * swell) * (0.4 + 0.6 * swell);
            }, 1.0, 48);
            applyEdges (b, 0.03, 0.3);
            break;
        case 17:   // Sync Scream: a saw synced to a faster one that sweeps up
        {
            for (int side = 0; side < 2; ++side)
            {
                const double f = c3 * cents (side == 0 ? -4.0 : 4.0), dt = f / b.sr;
                auto* out = side == 0 ? b.L : b.R;
                double pm = 0, ps = 0;
                for (int i = 0; i < b.len; ++i)
                {
                    const double t = i / b.sr;
                    const double ratio = 1.0 + 3.5 * (0.5 - 0.5 * std::cos (kPi * t / 4.0)) + 0.3 * std::sin (kTwoPi * 0.7 * t);
                    pm += dt;
                    ps += dt * ratio;
                    if (pm >= 1.0) { pm -= 1.0; ps = pm * ratio; }
                    if (ps >= 1.0) ps -= std::floor (ps);
                    out[i] += (float) (blepSaw (ps, dt * ratio) * 0.5);
                }
            }
            softClip (b, 1.3);
            applyEdges (b, 0.005, 0.3);
            break;
        }

        // ---------------- BASSES (C2)
        case 18:   // Round Sub: a round low C, a little warmth on top that fades
            for (int i = 0; i < b.len; ++i)
            {
                const double t = i / b.sr, ph = kTwoPi * c2 * t;
                const double v = std::sin (ph) + (0.25 * std::exp (-t / 1.2) + 0.06) * std::sin (2.0 * ph) + 0.05 * std::sin (3.0 * ph);
                b.L[i] += (float) std::tanh (1.3 * v); b.R[i] += (float) std::tanh (1.3 * v);
            }
            applyEdges (b, 0.005, 0.3);
            break;
        case 19:   // Growl Saw: a saw bass, its filter wobbling and its drive pushing
            sawStack (b, c2, 2, 6, 0.3, rnd, [] (double t) { return 300.0 + 1500.0 * (0.5 + 0.5 * std::sin (kTwoPi * (1.0 + t * 0.75) * t)); }, 0.6, 1.0);
            softClip (b, 2.4);
            applyEdges (b, 0.005, 0.3);
            break;
        case 20:   // FM Bass: a punchy FM bass, the bite fading to a round tone
            fmTone (b, c2, 1.0, [] (double t) { return 0.6 + 3.2 * std::exp (-t / 0.5); }, [] (double) { return 1.0; }, 0.8, 2.0, 0.25);
            additive (b, c2, 1, 0, 0, 0, 0, rnd, [] (int h, double, double) { return h == 1 ? 0.6 : 0.0; }, 1.0, 1);
            applyEdges (b, 0.003, 0.3);
            break;
        case 21:   // Reese Grit: two saws a little apart, beating, darkened and driven
            sawStack (b, c2, 2, 28, 0.6, rnd, [] (double t) { return 900.0 + 400.0 * std::sin (kTwoPi * 0.3 * t); }, 0.35, 1.0);
            sawStack (b, c2 * 0.5, 1, 0, 0, rnd, [] (double) { return 200.0; }, 0.0, 0.5);
            softClip (b, 1.8);
            applyEdges (b, 0.005, 0.3);
            break;
        case 22:   // Wood Bass: a plucked upright, thumb on the string
            pluck (b, 0.0, c2, 0.55, 10.0, 1.0, rnd, 0.5);
            {
                Reson body; body.set (110.0, 3.0, b.sr);
                for (int i = 0; i < b.len; ++i) { const double v = body.run (0.5 * (b.L[i] + b.R[i])) * 0.5; b.L[i] += (float) v; b.R[i] += (float) v; }
            }
            applyEdges (b, 0.002, 0.3);
            break;
        case 23:   // Acid Squelch: a resonant filter squelching in eighths, each one different
        {
            const double dt = c2 / b.sr;
            double ph = 0;
            Svf flt;
            for (int i = 0; i < b.len; ++i)
            {
                const double t = i / b.sr;
                ph += dt; if (ph >= 1.0) ph -= 1.0;
                const double step = std::fmod (t, 0.25);
                const int n = (int) (t / 0.25);
                const double accent = (n % 3 == 0) ? 1.0 : 0.55;
                const double cut = 180.0 + (600.0 + 2600.0 * accent * (0.4 + 0.6 * t / 4.0)) * std::exp (-step / 0.09);
                flt.run (blepSaw (ph, dt), cut, 0.88, b.sr);
                const double v = std::tanh (2.0 * flt.lpOut);
                b.L[i] += (float) v; b.R[i] += (float) v;
            }
            applyEdges (b, 0.003, 0.3);
            break;
        }

        // ---------------- VOCALS
        case 24:   // Sung Ah
            additive (b, c3, 2, 6, 5.0, 0.005, 0.4, rnd, [] (int h, double hz, double) { return formantAmp (vowel ('a'), hz, h); }, 1.0, 30);
            breath (b, "a", rnd, 0.6, [] (double) { return 0.25; });
            applyEdges (b, 0.12, 0.4);
            break;
        case 25:   // Sung Ooh
            additive (b, c3, 2, 6, 4.8, 0.005, 0.4, rnd, [] (int h, double hz, double) { return formantAmp (vowel ('u'), hz, h); }, 1.0, 30);
            breath (b, "u", rnd, 0.5, [] (double) { return 0.2; });
            applyEdges (b, 0.15, 0.4);
            break;
        case 26:   // Whisper Ee: breath shaped to "ee", a faint tone inside
            breath (b, "ie", rnd, 2.2, [] (double t) { return 0.7 + 0.3 * std::sin (kTwoPi * 0.4 * t); });
            additive (b, c3, 1, 0, 4.5, 0.004, 0, rnd, [] (int h, double hz, double) { return 0.25 * formantAmp (vowel ('i'), hz, h); }, 1.0, 30);
            applyEdges (b, 0.15, 0.4);
            break;
        case 27:   // Chant Oh: low voices, steady, a slow swell
            additive (b, c2, 5, 8, 4.0, 0.002, 0.8, rnd, [] (int h, double hz, double t) { return formantAmp (vowelAt ("oa", t), hz, h) * (0.7 + 0.3 * smooth01 (t / 2.5)); }, 1.0, 50);
            applyEdges (b, 0.25, 0.4);
            break;
        case 28:   // Talk Box: a saw speaking a-e-i-o-u
            additive (b, c3, 1, 0, 0, 0, 0, rnd, [] (int h, double hz, double t) { return formantAmp (vowelAt ("aeiou", t), hz, h) * 1.5 + 0.03 / h; }, 1.0, 40);
            softClip (b, 1.5);
            applyEdges (b, 0.01, 0.3);
            break;
        case 29:   // Breath Choir: six voices and their breath, wide
            additive (b, c3, 6, 14, 4.6, 0.005, 1.0, rnd, [] (int h, double hz, double t) { return formantAmp (vowelAt ("aeo", t), hz, h); }, 1.0, 30);
            breath (b, "aeo", rnd, 1.2, [] (double t) { return 0.5 + 0.2 * std::sin (kTwoPi * 0.25 * t); });
            applyEdges (b, 0.3, 0.4);
            break;

        // ---------------- PULSES (120 bpm: an eighth is 0.25 s, a sixteenth 0.125 s)
        case 30:   // Gated Chord: C E G B in saws, chopped in eighths
            for (double ratio : { 1.0, 1.259921, 1.498307, 1.887749 })
                sawStack (b, c3 * ratio, 2, 10, 0.8, rnd, [] (double t) { return 1200.0 + 1800.0 * smooth01 (t / 4.0); }, 0.2, 0.45);
            multiply (b, [] (double t) { return gate (t, 0.25, 0.55); });
            applyEdges (b, 0.003, 0.05);
            break;
        case 31:   // Rhythm Noise: noise hits tuned to C in sixteenths, accents moving
        {
            static const double acc[16] = { 1, .3, .5, .3, .8, .3, .5, .6, 1, .3, .4, .3, .8, .5, .4, .7 };
            Reson rl[3], rr[3];
            for (int k = 0; k < 3; ++k) { rl[k].set (c3 * (k + 1), 30.0, b.sr); rr[k].set (c3 * (k + 1) * 1.003, 30.0, b.sr); }
            for (int i = 0; i < b.len; ++i)
            {
                const double t = i / b.sr, st = std::fmod (t, 0.125);
                const int n = (int) (t / 0.125) % 16;
                const double e = acc[n] * std::exp (-st / (0.02 + 0.03 * acc[n]));
                const double nl = (rnd.nextDouble() * 2 - 1) * e, nr = (rnd.nextDouble() * 2 - 1) * e;
                double ol = 0.15 * nl, orr = 0.15 * nr;
                for (int k = 0; k < 3; ++k) { ol += rl[k].run (nl) * 4.0 / (k + 1); orr += rr[k].run (nr) * 4.0 / (k + 1); }
                b.L[i] += (float) ol; b.R[i] += (float) orr;
            }
            break;
        }
        case 32:   // Arp Glass: glass tones climbing in sixteenths
        {
            static const double notes[8] = { 0, 4, 7, 11, 12, 11, 7, 4 };
            for (int n = 0; n < 32; ++n)
                strike (b, n * 0.125, c3 * std::pow (2.0, notes[n % 8] / 12.0), kGlass, 0.35, n % 2 == 0 ? 0.35 : 0.65, 0.0, 3.0);
            break;
        }
        case 33:   // Tick Bells: bells on the eighths, low and high taking turns
            for (int n = 0; n < 16; ++n)
                strike (b, n * 0.25, n % 2 == 0 ? c3 : c3 * (n % 4 == 1 ? 1.498307 : 2.0), kBell, n % 2 == 0 ? 0.45 : 0.25, n % 2 == 0 ? 0.4 : 0.6, 0.0, 4.0);
            break;
        case 34:   // Stutter Saw: a saw chopped in a broken sixteenth pattern
        {
            static const int pat[16] = { 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 0 };
            sawStack (b, c3, 3, 10, 0.8, rnd, [] (double t) { return 2500.0 + 1500.0 * std::sin (kTwoPi * 0.5 * t); }, 0.3, 0.8);
            multiply (b, [] (double t) { const int n = (int) (t / 0.125) % 16; return pat[n] ? gate (t, 0.125, 0.8, 0.002, 0.008) : 0.0; });
            break;
        }
        default:   // Heart Pulse: a lub-dub thump on every beat, a low hum under it
        {
            for (int beat = 0; beat < 8; ++beat)
                for (int k = 0; k < 2; ++k)
                {
                    const int i0 = (int) ((beat * 0.5 + k * 0.17) * b.sr);
                    const double lvl = k == 0 ? 1.0 : 0.6;
                    double ph = 0;
                    for (int i = i0; i < std::min (b.len, i0 + (int) (0.35 * b.sr)); ++i)
                    {
                        const double t = (i - i0) / b.sr;
                        ph += kTwoPi * c2 * (1.0 + 1.0 * std::exp (-t / 0.02)) / b.sr;
                        const double v = lvl * std::sin (ph) * std::exp (-t / 0.09) * std::min (1.0, t / 0.002);
                        b.L[i] += (float) v; b.R[i] += (float) v;
                    }
                }
            for (int i = 0; i < b.len; ++i) { const double v = 0.12 * std::sin (kTwoPi * c2 * i / b.sr); b.L[i] += (float) v; b.R[i] += (float) v; }
            softClip (b, 1.2);
            applyEdges (b, 0.002, 0.1);
            break;
        }
    }
}
} // namespace

void finishSample (SampleData& s)
{
    const int len = s.audio.getNumSamples();
    const float peak = s.audio.getMagnitude (0, len);
    if (peak > 1.0e-4f && peak < 0.4f) s.audio.applyGain (0.4f / peak);
    s.overview.assign ((size_t) Engine::kOverviewBins, 0.0f);
    const int per = std::max (1, len / Engine::kOverviewBins);
    for (int b = 0; b < Engine::kOverviewBins; ++b)
    {
        const int s0 = b * per;
        if (s0 >= len) break;
        const int n = std::min (per, len - s0);
        float m = s.audio.getMagnitude (0, s0, n);
        if (s.audio.getNumChannels() > 1) m = std::max (m, s.audio.getMagnitude (1, s0, n));
        s.overview[(size_t) b] = m;
    }
}

std::shared_ptr<SampleData> makeBuiltin (int which, double sr)
{
    which = juce::jlimit (0, kNumBuiltins - 1, which);
    auto sd = std::make_shared<SampleData>();
    sd->sampleRate = sr;
    sd->name = builtinName (which);
    sd->rootNote = builtinRoot (which);
    const int len = (int) (4.0 * sr);
    sd->audio.setSize (2, len);
    sd->audio.clear();
    juce::Random rnd (0x10 + which);   // the same sound every time
    Buf b { sd->audio.getWritePointer (0), sd->audio.getWritePointer (1), len, sr };
    makeSound (which, b, rnd);
    for (int i = 0; i < len; ++i)   // nothing that isn't a number
    {
        if (! std::isfinite (b.L[i])) b.L[i] = 0.0f;
        if (! std::isfinite (b.R[i])) b.R[i] = 0.0f;
    }
    normalise (b, 0.4);   // every built-in peaks the same, like a loaded file
    finishSample (*sd);
    return sd;
}

float detectRootNote (const SampleData& s)
{
    const int len = s.audio.getNumSamples();
    const double sr = s.sampleRate;
    const int W = 2048;
    const int tauMin = std::max (2, (int) (sr / 1000.0)), tauMax = (int) (sr / 40.0);
    if (len < W + tauMax + 1 || s.audio.getNumChannels() < 1) return -1.0f;

    std::vector<float> mono ((size_t) len);
    for (int i = 0; i < len; ++i)
    {
        float v = s.audio.getSample (0, i);
        if (s.audio.getNumChannels() > 1) v = 0.5f * (v + s.audio.getSample (1, i));
        mono[(size_t) i] = v;
    }
    // the loudest stretch, past the first 50 ms of attack
    const int hop = 1024;
    int best = std::min (len - W - tauMax - 1, (int) (0.05 * sr));
    double bestE = -1.0;
    for (int st = std::min ((int) (0.05 * sr), len - W - tauMax - 1); st + W + tauMax < len; st += hop)
    {
        double e = 0;
        for (int j = 0; j < W; ++j) e += mono[(size_t) (st + j)] * mono[(size_t) (st + j)];
        if (e > bestE) { bestE = e; best = st; }
    }
    if (bestE < 1.0e-6) return -1.0f;

    // YIN: the cumulative mean normalised difference
    std::vector<double> d ((size_t) tauMax + 2, 0.0);
    const float* x = mono.data() + best;
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        double sum = 0;
        for (int j = 0; j < W; ++j) { const double df = x[j] - x[j + tau]; sum += df * df; }
        d[(size_t) tau] = sum;
    }
    std::vector<double> cm ((size_t) tauMax + 2, 1.0);
    double run = 0;
    for (int tau = 1; tau <= tauMax; ++tau) { run += d[(size_t) tau]; cm[(size_t) tau] = run > 0 ? d[(size_t) tau] * tau / run : 1.0; }
    int found = -1;
    for (int tau = tauMin; tau < tauMax; ++tau)
        if (cm[(size_t) tau] < 0.2)
        {
            while (tau + 1 < tauMax && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau;
            found = tau;
            break;
        }
    if (found < 0) return -1.0f;
    double t = found;
    if (found > 1 && found < tauMax)
    {
        const double a = cm[(size_t) found - 1], b = cm[(size_t) found], c = cm[(size_t) found + 1];
        const double den = a - 2.0 * b + c;
        if (std::abs (den) > 1.0e-12) t += 0.5 * (a - c) / den;
    }
    const double hz = sr / t;
    const double midi = 69.0 + 12.0 * std::log2 (hz / 440.0) - 0.0;   // Ableton: C3 = 60, A3 = 69 at 440 Hz
    return (float) std::round (midi);
}
} // namespace lumn
