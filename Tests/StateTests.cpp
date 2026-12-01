// LUMN - tests on LUMN's own processor (not through a host): loading and clearing a sound for SAMPLE mode,
// UNDO and REDO of both, and how a cleared sound saves with the set. Run: ./LumnStateTests
#include "PluginProcessor.h"
#include <cstdio>

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } else { std::printf ("  ok: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static juce::File writeWav (const juce::String& name, double hz)
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    f.deleteFile();
    juce::AudioBuffer<float> b (2, 44100 * 2);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float x = 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 44100.0);
        b.setSample (0, i, x); b.setSample (1, i, x);
    }
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (44100.0).withNumChannels (2).withBitsPerSample (16)))
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

static float play (LumnAudioProcessor& p, double seconds)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer m;
    float pk = 0.0f;
    const int blocks = (int) (48000.0 * seconds) / 512;
    for (int k = 0; k < blocks; ++k)
    {
        buf.clear();
        p.processBlock (buf, m);
        if (k > blocks / 2) pk = std::max (pk, buf.getMagnitude (0, 512));
    }
    return pk;
}

static juce::String path (LumnAudioProcessor& p) { return p.apvts.state.getProperty ("samplePath").toString(); }

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto a = writeWav ("lumn-state-a.wav", 330.0), b = writeWav ("lumn-state-b.wav", 550.0);

    LumnAudioProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    p.setParamPlain ("mix", 100.0f);

    std::printf ("LOAD and CLEAR\n");
    CHECK (! p.hasSample() && play (p, 1.0) < 1.0e-4f, "starts with no sound and silence going in: quiet");
    CHECK (p.loadSample (a).isEmpty() && p.hasSample() && p.getPlain ("source") > 0.5f, "LOAD SOUND loads it and switches to SAMPLE");
    CHECK (play (p, 2.0) > 0.05f, "the sound makes a cloud");
    p.clearSample();
    CHECK (! p.hasSample() && path (p).isEmpty() && p.getSampleName().isEmpty(), "CLEAR unloads the sound and forgets the file");
    { const float q = play (p, 8.0); CHECK (q < 1.0e-3f, "SAMPLE goes quiet once cleared, after the bloom tail"); }
    CHECK (p.getPlain ("source") > 0.5f, "SOURCE stays on SAMPLE, ready for the next sound");

    std::printf ("UNDO and REDO\n");
    p.undo();
    CHECK (p.hasSample() && path (p) == a.getFullPathName() && p.getSampleName() == "lumn-state-a", "UNDO brings the cleared sound back");
    CHECK (play (p, 2.0) > 0.05f, "and it plays again");
    p.redo();
    CHECK (! p.hasSample() && path (p).isEmpty(), "REDO clears it again");
    p.undo();
    CHECK (p.loadSample (b).isEmpty() && p.getSampleName() == "lumn-state-b", "loading another sound replaces it");
    p.undo();
    CHECK (p.getSampleName() == "lumn-state-a" && path (p) == a.getFullPathName(), "UNDO after a load brings the earlier sound back");
    p.undo();
    CHECK (! p.hasSample() && p.getPlain ("source") < 0.5f, "UNDO of the first load goes back to no sound and LIVE IN");
    p.redo();
    CHECK (p.hasSample() && p.getPlain ("source") > 0.5f, "REDO loads it again");

    std::printf ("SAVED WITH THE SET\n");
    p.clearSample();
    juce::MemoryBlock cleared;
    p.getStateInformation (cleared);
    p.loadSample (b);
    p.setStateInformation (cleared.getData(), (int) cleared.getSize());
    CHECK (! p.hasSample() && path (p).isEmpty(), "a set saved after CLEAR opens with no sound, even over a loaded one");
    CHECK (play (p, 8.0) < 1.0e-3f, "and stays quiet in SAMPLE");
    p.loadSample (a);
    juce::MemoryBlock withSound;
    p.getStateInformation (withSound);
    p.clearSample();
    p.setStateInformation (withSound.getData(), (int) withSound.getSize());
    CHECK (p.hasSample() && p.getSampleName() == "lumn-state-a", "a set saved with a sound opens with it");
    CHECK (! p.canUndo(), "opening a set starts a fresh UNDO history");

    std::printf ("CLEAR with nothing loaded\n");
    p.clearSample();
    p.clearSample();
    p.undo();
    CHECK (p.hasSample(), "a second CLEAR adds no extra UNDO step");

    std::printf ("STOP and PLAY\n");
    p.loadSample (a);
    CHECK (play (p, 2.0) > 0.05f && p.getPlain ("follow") > 0.5f, "a loaded sound plays, with FOLLOW on by default");
    const bool undoBefore = p.canUndo();
    p.undo(); p.redo();
    p.setParamPlain ("stop", 1.0f);
    CHECK (play (p, 0.5) < 1.0e-5f, "STOP silences it, bloom tail and all");
    CHECK (p.hasSample() && p.canUndo() == undoBefore, "STOP keeps the sound loaded and adds no UNDO step");
    juce::MemoryBlock stopped;
    p.getStateInformation (stopped);
    p.setParamPlain ("stop", 0.0f);
    CHECK (play (p, 1.0) > 0.05f, "PLAY starts it again");
    p.setStateInformation (stopped.getData(), (int) stopped.getSize());
    CHECK (p.getPlain ("stop") > 0.5f && play (p, 1.0) < 1.0e-5f, "a set saved stopped opens stopped");
    p.setParamPlain ("stop", 0.0f);

    a.deleteFile(); b.deleteFile();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
