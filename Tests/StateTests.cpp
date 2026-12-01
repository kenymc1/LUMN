// LUMN - tests on LUMN's own processor (not through a host): loading and clearing a sound for SAMPLE mode,
// UNDO and REDO of both, how a cleared sound saves with the set, MIDI learn, and the About splash.
// Run: ./LumnStateTests (LUMN_SHOTS=/some/dir also saves pictures of the window there)
#include "PluginProcessor.h"
#include "PluginEditor.h"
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

#if JUCE_LINUX
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }

static void waitMs (int ms)
{
    // runs the message loop for a while, so timers and fades can happen (the plugin build has no modal loops)
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (juce::Time::getMillisecondCounter() < end)
        if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
            juce::Thread::sleep (2);
}

template <typename T> static T* findChild (juce::Component& c)
{
    if (auto* t = dynamic_cast<T*> (&c)) return t;
    for (auto* k : c.getChildren()) if (auto* t = findChild<T> (*k)) return t;
    return nullptr;
}

/** With LUMN_SHOTS=/some/dir set, saves a picture of the window there. */
static void shot (juce::Component& c, const char* name)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("LUMN_SHOTS", {});
    if (dir.isEmpty()) return;
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    auto f = juce::File (dir).getChildFile (name);
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
}
#endif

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

    std::printf ("MIDI LEARN\n");
    {
        auto sendCc = [&p] (int ch, int cc, int value)
        {
            juce::AudioBuffer<float> buf (2, 512);
            buf.clear();
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::controllerEvent (ch, cc, value), 0);
            p.processBlock (buf, m);
        };
        const auto& defs = lumn::paramDefs();
        const char* first[] = { "grain_size", "density", "spray", "position", "pitch", "tone", "bloom", "mix" };
        bool order = defs.size() > 8;
        for (int i = 0; i < 8 && order; ++i) order = defs[(size_t) i].id == first[i];
        CHECK (order, "the first eight controls are SIZE, DENSITY, SPRAY, POSITION, PITCH, TONE, BLOOM and MIX");

        sendCc (1, 21, 127);
        CHECK (p.getPlain ("spray") != p.apvts.getParameter ("spray")->convertFrom0to1 (1.0f) && p.midiLabel ("spray").isEmpty(), "a CC does nothing until it is learned");
        p.learnFor ("spray");
        CHECK (p.learningParam() == "spray", "right-click MIDI Learn waits for a knob");
        sendCc (1, 21, 127);
        CHECK (p.learningParam().empty() && p.midiLabel ("spray") == "CC 21", "turning a knob takes it over (%s)", p.midiLabel ("spray").toRawUTF8());
        CHECK (std::abs (p.apvts.getParameter ("spray")->getValue() - 1.0f) < 1.0e-3f, "and moves SPRAY with it");
        sendCc (1, 21, 0);
        CHECK (p.apvts.getParameter ("spray")->getValue() < 1.0e-3f, "all the way down too");
        p.learnFor ("mix");
        sendCc (1, 21, 64);
        CHECK (p.midiLabel ("mix") == "CC 21" && p.midiLabel ("spray").isEmpty(), "learning the same knob for MIX moves it off SPRAY");
        p.learnFor ("freeze");
        sendCc (2, 64, 127);
        CHECK (p.midiLabel ("freeze") == "CC 64, channel 2" && p.getPlain ("freeze") > 0.5f, "a button on channel 2 can hold FREEZE");
        sendCc (2, 64, 0);
        p.learnFor ("stop");
        sendCc (1, 123, 0);
        CHECK (p.midiLabel ("stop").isEmpty() && p.learningParam() == "stop", "all-notes-off is never learned");
        p.cancelLearn();

        p.setLearning (true);
        p.apvts.getParameter ("bloom")->beginChangeGesture();
        p.apvts.getParameter ("bloom")->endChangeGesture();
        CHECK (p.learningParam() == "bloom", "with MIDI on, touching a control picks it");
        sendCc (1, 22, 10);
        CHECK (p.midiLabel ("bloom") == "CC 22" && p.isLearning(), "and MIDI stays on for the next one");
        p.setLearning (false);

        juce::MemoryBlock mapped;
        p.getStateInformation (mapped);
        p.clearMidiMap();
        CHECK (! p.hasMidiMap(), "forget all clears every knob");
        p.setStateInformation (mapped.getData(), (int) mapped.getSize());
        CHECK (p.midiLabel ("mix") == "CC 21" && p.midiLabel ("bloom") == "CC 22" && p.midiLabel ("freeze") == "CC 64, channel 2",
               "the knobs are saved with the set and come back");
        p.forgetMidi ("mix");
        sendCc (1, 21, 0);
        CHECK (p.midiLabel ("mix").isEmpty() && p.getPlain ("mix") > 1.0f, "Forget MIDI lets go of one control");
        p.clearMidiMap();
    }

   #if JUCE_LINUX   // the window checks run on Linux, where CI runs the tests
    std::printf ("ABOUT and the MIDI view\n");
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1000, 700);
        auto* logo = findChild<lumn::ui::LogoHotspot> (*ed);
        auto* about = findChild<lumn::ui::AboutSplash> (*ed);
        CHECK (logo != nullptr && about != nullptr && ! about->isVisible(), "the window has a logo button and a hidden About splash");
        CHECK (logo != nullptr && logo->getBounds().contains (100, 40), "the button sits over the LUMN logo, not the McEastlandAudio name");
        if (logo != nullptr && about != nullptr)
        {
            logo->onClick();
            waitMs (600);
            CHECK (about->isVisible() && about->getAlpha() > 0.99f, "clicking the logo opens About");
            shot (*ed, "lumn-about.png");
            about->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
            waitMs (400);
            CHECK (! about->isVisible(), "Esc closes it");
            logo->onClick();
            waitMs (600);
            about->mouseUp (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 1.0f, 0, 0, 0, 0,
                                              about, about, juce::Time::getCurrentTime(), {}, juce::Time::getCurrentTime(), 1, false));
            waitMs (400);
            CHECK (! about->isVisible(), "a click anywhere closes it too");
        }
        p.setParamPlain ("mix", 100.0f);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::controllerEvent (1, 21, 64), 0);
        p.learnFor ("mix");
        p.processBlock (buf, m);
        p.setLearning (true);
        p.learnFor ("density");
        waitMs (500);
        CHECK (p.isLearning() && p.learningParam() == "density" && p.midiLabel ("mix") == "CC 21", "the MIDI view has something to show");
        shot (*ed, "lumn-midi-learn.png");
        p.setLearning (false);
        p.clearMidiMap();
        waitMs (300);
        shot (*ed, "lumn-main.png");
    }
   #endif

    a.deleteFile(); b.deleteFile();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
