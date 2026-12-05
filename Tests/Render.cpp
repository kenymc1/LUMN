// LUMN - renders short demos of factory presets to WAV, playing a phrase that suits each group.
// Run: ./LumnRender /out/dir   (not shipped; for listening before installing)
#include "PluginProcessor.h"
#include "Presets.h"
#include <cstdio>

struct Ev { double beat, len; int note; float vel; };

static std::vector<Ev> phrase (const juce::String& group)
{
    std::vector<Ev> v;
    const int am7[] = { 57, 60, 64, 67 }, fmaj7[] = { 53, 57, 60, 64 }, cmaj[] = { 48, 55, 60, 64 }, g6[] = { 55, 59, 62, 64 };
    const int* chords[] = { am7, fmaj7, cmaj, g6 };
    if (group == "PADS" || group == "VOCALS")
        for (int c = 0; c < 4; ++c) for (int k = 0; k < 4; ++k) v.push_back ({ c * 4.0, 3.8, chords[c][k], 0.75f });
    else if (group == "KEYS")
        for (int c = 0; c < 4; ++c)
        {
            for (int k = 0; k < 4; ++k) v.push_back ({ c * 4.0, 1.4, chords[c][k], 0.8f });
            for (int k = 0; k < 4; ++k) v.push_back ({ c * 4.0 + 1.5 + k * 0.5, 0.45, chords[c][k] + 12, 0.6f });
        }
    else if (group == "LEADS")
    {
        const int mel[] = { 69, 72, 74, 76, 74, 72, 69, 67, 69, 72, 76, 79, 76, 74, 72, 74 };
        const double len[] = { 1, .5, .5, 1.5, .5, .5, .5, 1, 1, .5, .5, 1.5, .5, .5, .5, 1 };
        double b = 0;
        for (int i = 0; i < 16; ++i) { v.push_back ({ b, len[i] * 0.95, mel[i], 0.85f }); b += len[i]; }
    }
    else if (group == "BASSES")
    {
        const int roots[] = { 33, 29, 36, 31 };
        for (int c = 0; c < 4; ++c)
        {
            v.push_back ({ c * 4.0, 1.4, roots[c], 0.9f });
            v.push_back ({ c * 4.0 + 1.5, 0.4, roots[c], 0.7f });
            v.push_back ({ c * 4.0 + 2.0, 1.4, roots[c] + 12, 0.8f });
            v.push_back ({ c * 4.0 + 3.5, 0.4, roots[c] + 7, 0.7f });
        }
    }
    else   // PULSES: held chords, the rhythm comes from the sound
        for (int c = 0; c < 4; ++c) for (int k = 0; k < 3; ++k) v.push_back ({ c * 4.0, 3.9, chords[c][k], 0.75f });
    return v;
}

/** Plays each note from 36 to 84 on its own and prints how loud it is, to find notes that come out quieter than others. */
static int scale (const juce::String& name)
{
    const double sr = 48000.0;
    LumnAudioProcessor p;
    p.setPlayConfigDetails (0, 2, sr, 256);
    p.prepareToPlay (sr, 256);
    const auto& ps = p.getPresets();
    for (int i = 0; i < (int) ps.size(); ++i) if (ps[(size_t) i].name == name) p.loadPreset (i);
    p.setParamPlain ("reverb", 0); p.setParamPlain ("delay", 0); p.setParamPlain ("chorus", 0);
    juce::AudioBuffer<float> buf (2, 256);
    for (int note = 36; note <= 84; note += 1)
    {
        double sum = 0; int cnt = 0;
        for (int k = 0; k < 120; ++k)
        {
            juce::MidiBuffer m;
            if (k == 0) m.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
            if (k == 80) m.addEvent (juce::MidiMessage::noteOff (1, note), 0);
            buf.clear();
            p.processBlock (buf, m);
            if (k >= 30 && k < 80) for (int i = 0; i < 256; ++i) { const float x = buf.getSample (0, i); sum += x * x; ++cnt; }
        }
        for (int k = 0; k < 150; ++k) { buf.clear(); juce::MidiBuffer m; p.processBlock (buf, m); }
        std::printf ("%d %.1f\n", note, 10.0 * std::log10 (sum / cnt + 1e-12));
    }
    return 0;
}

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("usage: LumnRender outdir \"Preset A,Preset B\" [name]\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI gui;
    if (juce::String (argv[2]).startsWith ("SCALE:")) return scale (juce::String (argv[2]).fromFirstOccurrenceOf (":", false, false));
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    out.createDirectory();
    const double sr = 48000.0, bpm = 100.0;
    const int block = 256;
    auto names = juce::StringArray::fromTokens (argv[2], ",", "");
    if (juce::String (argv[2]) == "ALL") { names.clear(); for (auto& fp : lumn::factoryPresets()) names.add (fp.name); }
    juce::AudioBuffer<float> all (2, 0);
    int total = 0;
    for (auto name : names)
    {
        name = name.trim();
        LumnAudioProcessor p;
        p.setPlayConfigDetails (0, 2, sr, block);
        p.prepareToPlay (sr, block);
        int idx = -1;
        const auto& ps = p.getPresets();
        for (int i = 0; i < (int) ps.size(); ++i) if (ps[(size_t) i].name == name) idx = i;
        if (idx < 0) { std::printf ("no preset %s\n", name.toRawUTF8()); return 1; }
        p.loadPreset (idx);
        const auto ev = phrase (ps[(size_t) idx].category);
        const double spb = 60.0 / bpm * sr;
        const int len = (int) (16 * spb + 2.5 * sr);
        juce::AudioBuffer<float> take (2, len);
        take.clear();
        juce::AudioBuffer<float> buf (2, block);
        for (int pos = 0; pos < len; pos += block)
        {
            juce::MidiBuffer m;
            for (auto& e : ev)
            {
                const int on = (int) (e.beat * spb), off = (int) ((e.beat + e.len) * spb);
                if (on >= pos && on < pos + block) m.addEvent (juce::MidiMessage::noteOn (1, e.note, e.vel), on - pos);
                if (off >= pos && off < pos + block) m.addEvent (juce::MidiMessage::noteOff (1, e.note), off - pos);
            }
            buf.clear();
            p.processBlock (buf, m);
            const int n = std::min (block, len - pos);
            for (int c = 0; c < 2; ++c) take.copyFrom (c, pos, buf, c, 0, n);
        }
        const float pk = take.getMagnitude (0, len);
        const float rms = 0.5f * (take.getRMSLevel (0, 0, (int) (16 * spb)) + take.getRMSLevel (1, 0, (int) (16 * spb)));
        std::printf ("%-18s peak %6.1f dB  rms %6.1f dB\n", name.toRawUTF8(), (double) juce::Decibels::gainToDecibels (pk), (double) juce::Decibels::gainToDecibels (rms));
        all.setSize (2, total + len, true, true);
        for (int c = 0; c < 2; ++c) all.copyFrom (c, total, take, c, 0, len);
        total += len;
    }
    const auto f = out.getChildFile (juce::String (argc > 3 ? argv[3] : "demo") + ".wav");
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)))
        w->writeFromAudioSampleBuffer (all, 0, total);
    std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
    return 0;
}
