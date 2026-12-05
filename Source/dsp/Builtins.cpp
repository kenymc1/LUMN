#include "Builtins.h"

namespace lumn
{
namespace
{
constexpr double kTwoPi = 6.283185307179586;
constexpr double kC = 261.6255653005986;   // C3 in Ableton (middle C)

/** A slow fade in and out, so a sound never clicks at its ends. */
float edges (int i, int len, double sr, double in, double out)
{
    const double t = i / sr, left = (len - 1 - i) / sr;
    double g = 1.0;
    if (t < in) g *= 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * t / in);
    if (left < out) g *= 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * std::max (0.0, left) / out);
    return (float) g;
}

/** A sawtooth with its corners smoothed (PolyBLEP), so it doesn't alias. t is the phase 0..1, dt the step. */
double blepSaw (double t, double dt)
{
    double v = 2.0 * t - 1.0;
    if (t < dt) { const double x = t / dt; v -= x + x - x * x - 1.0; }
    else if (t > 1.0 - dt) { const double x = (t - 1.0) / dt; v -= x * x + x + x + 1.0; }
    return v;
}

struct OnePole
{
    double a = 0, z = 0;
    void set (double hz, double sr) { a = 1.0 - std::exp (-kTwoPi * hz / sr); }
    double run (double x) { z += a * (x - z); return z; }
};

/** A two-pole resonator for the AIR sound's whistles. */
struct Reson
{
    double b1 = 0, b2 = 0, g = 0, y1 = 0, y2 = 0;
    void set (double hz, double q, double sr)
    {
        const double r = std::exp (-juce::MathConstants<double>::pi * hz / (q * sr));
        b1 = 2.0 * r * std::cos (kTwoPi * hz / sr);
        b2 = -r * r;
        g = 1.0 - r;
    }
    double run (double x) { const double y = g * x + b1 * y1 + b2 * y2; y2 = y1; y1 = y; return y; }
};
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
        s.overview[(size_t) b] = std::max (s.audio.getMagnitude (0, s0, n), s.audio.getMagnitude (1, s0, n));
    }
}

std::shared_ptr<SampleData> makeBuiltin (int which, double sr)
{
    which = juce::jlimit (0, kNumBuiltins - 1, which);
    auto sd = std::make_shared<SampleData>();
    sd->sampleRate = sr;
    sd->name = builtinName (which);
    const int len = (int) (4.0 * sr);
    sd->audio.setSize (2, len);
    sd->audio.clear();
    auto* L = sd->audio.getWritePointer (0);
    auto* R = sd->audio.getWritePointer (1);
    juce::Random rnd (0x10 + which);   // the same sound every time

    switch (which)
    {
        case 0:   // GLASS: struck glass, partials that ring and shimmer, a little apart in each ear
        {
            const double ratios[] = { 1.0, 2.0, 3.01, 4.17, 5.43, 6.8, 8.2 };
            const double amps[]   = { 1.0, 0.55, 0.35, 0.28, 0.2, 0.12, 0.08 };
            const double decays[] = { 2.8, 2.2, 1.6, 1.3, 1.0, 0.8, 0.6 };
            for (int k = 0; k < 7; ++k)
            {
                const double f = kC * 2.0 * ratios[k];
                const double det = 1.0 + 0.0015 * (k % 2 == 0 ? 1 : -1);
                for (int i = 0; i < len; ++i)
                {
                    const double t = i / sr;
                    const double e = amps[k] * (0.35 + 0.65 * std::exp (-t / decays[k])) * (1.0 + 0.15 * std::sin (kTwoPi * (0.7 + 0.3 * k) * t));
                    L[i] += (float) (e * std::sin (kTwoPi * f * t));
                    R[i] += (float) (e * std::sin (kTwoPi * f * det * t + 0.3 * k));
                }
            }
            for (int i = 0; i < len; ++i) { const float g = edges (i, len, sr, 0.003, 0.3); L[i] *= g; R[i] *= g; }
            break;
        }
        case 1:   // CHOIR: a few voices singing "ah", each a little out of tune with its own vibrato
        {
            const double formants[][3] = { { 730, 1.0, 90 }, { 1090, 0.5, 110 }, { 2440, 0.25, 160 }, { 3400, 0.1, 250 } };
            for (int voice = 0; voice < 4; ++voice)
            {
                const double cents = (voice - 1.5) * 7.0;
                const double f0 = kC * std::pow (2.0, cents / 1200.0);
                const double vibHz = 4.6 + 0.35 * voice, vibPh = rnd.nextDouble() * kTwoPi;
                const float panL = (float) (0.5 + 0.15 * (1.5 - voice)), panR = 1.0f - panL;
                double ph = rnd.nextDouble() * kTwoPi;
                constexpr int kH = 24;   // harmonics up to about 6 kHz, plenty for an "ah"
                double amp[kH + 1] {};
                for (int h = 1; h <= kH; ++h)
                {
                    for (auto& fm : formants) { const double d = (h * f0 - fm[0]) / fm[2]; amp[h] += fm[1] * std::exp (-0.5 * d * d); }
                    amp[h] += 0.02 / h;
                }
                for (int i = 0; i < len; ++i)
                {
                    const double t = i / sr;
                    const double f = f0 * (1.0 + 0.004 * std::sin (kTwoPi * vibHz * t + vibPh));
                    ph += kTwoPi * f / sr;
                    double v = 0.0;
                    for (int h = 1; h <= kH && h * f0 < 0.45 * sr; ++h) v += amp[h] * std::sin (ph * h);
                    L[i] += (float) v * panL;
                    R[i] += (float) v * panR;
                }
            }
            for (int i = 0; i < len; ++i) { const float g = edges (i, len, sr, 0.25, 0.4); L[i] *= g; R[i] *= g; }
            break;
        }
        case 2:   // STRINGS: seven slightly detuned saws, darkened, slow to swell
        {
            for (int voice = 0; voice < 7; ++voice)
            {
                const double cents = (voice - 3) * 5.0;
                const double f = kC * std::pow (2.0, cents / 1200.0) * (voice == 6 ? 0.5 : 1.0);
                double ph = rnd.nextDouble();
                const double dt = f / sr;
                OnePole lp; lp.set (2600.0, sr);
                const bool left = voice % 2 == 0;
                for (int i = 0; i < len; ++i)
                {
                    ph += dt;
                    if (ph >= 1.0) ph -= 1.0;
                    const double v = lp.run (blepSaw (ph, dt)) * 0.35;
                    (left ? L : R)[i] += (float) v;
                    (left ? R : L)[i] += (float) (v * 0.45);
                }
            }
            for (int i = 0; i < len; ++i) { const float g = edges (i, len, sr, 0.35, 0.4); L[i] *= g; R[i] *= g; }
            break;
        }
        case 3:   // AIR: breath through resonators tuned to C, wind that moves
        {
            Reson rl[4], rr[4];
            const double harm[] = { 1, 2, 3, 4 };
            for (int k = 0; k < 4; ++k) { rl[k].set (kC * harm[k], 60.0, sr); rr[k].set (kC * harm[k] * 1.002, 60.0, sr); }
            OnePole hissL, hissR; hissL.set (5000.0, sr); hissR.set (5000.0, sr);
            for (int i = 0; i < len; ++i)
            {
                const double t = i / sr;
                const double nl = rnd.nextDouble() * 2.0 - 1.0, nr = rnd.nextDouble() * 2.0 - 1.0;
                double vl = 0.0, vr = 0.0;
                for (int k = 0; k < 4; ++k) { vl += rl[k].run (nl) / (k + 1); vr += rr[k].run (nr) / (k + 1); }
                const double gust = 0.7 + 0.3 * std::sin (kTwoPi * 0.31 * t) * std::sin (kTwoPi * 0.13 * t + 1.0);
                L[i] = (float) ((vl * 3.0 + 0.05 * hissL.run (nl)) * gust);
                R[i] = (float) ((vr * 3.0 + 0.05 * hissR.run (nr)) * gust);
            }
            for (int i = 0; i < len; ++i) { const float g = edges (i, len, sr, 0.3, 0.4); L[i] *= g; R[i] *= g; }
            break;
        }
        case 4:   // KEYS: a soft electric piano, a tine that rings and a gentle tremolo
        {
            for (int side = 0; side < 2; ++side)
            {
                const double f = kC * (side == 0 ? 1.0 : 1.0012);
                auto* out = side == 0 ? L : R;
                for (int i = 0; i < len; ++i)
                {
                    const double t = i / sr;
                    const double index = 0.2 + 1.8 * std::exp (-t / 0.35);
                    const double m = std::sin (kTwoPi * f * t) * index;
                    const double body = std::sin (kTwoPi * f * t + m);
                    const double tine = 0.25 * std::sin (kTwoPi * f * 7.0 * t) * std::exp (-t / 0.09);
                    const double env = 0.3 + 0.7 * std::exp (-t / 1.6);
                    const double trem = 1.0 + 0.12 * std::sin (kTwoPi * 4.2 * t + side * juce::MathConstants<double>::pi);
                    out[i] = (float) ((body + tine) * env * trem);
                }
            }
            for (int i = 0; i < len; ++i) { const float g = edges (i, len, sr, 0.002, 0.3); L[i] *= g; R[i] *= g; }
            break;
        }
        default:   // SUB: a round low C, two octaves down, with a touch of warmth on top
        {
            const double f = kC * 0.25;
            for (int i = 0; i < len; ++i)
            {
                const double t = i / sr;
                const double ph = kTwoPi * f * t;
                const double v = std::sin (ph) + 0.18 * std::sin (2.0 * ph) + 0.06 * std::sin (3.0 * ph);
                L[i] = R[i] = (float) std::tanh (1.2 * v);
            }
            for (int i = 0; i < len; ++i) { const float g = edges (i, len, sr, 0.01, 0.3); L[i] *= g; R[i] *= g; }
            break;
        }
    }

    // level: every built-in peaks the same, like a loaded file
    const float peak = sd->audio.getMagnitude (0, len);
    if (peak > 1.0e-6f) sd->audio.applyGain (0.4f / peak);
    finishSample (*sd);
    return sd;
}
} // namespace lumn
