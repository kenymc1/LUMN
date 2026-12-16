// LUMN 0.4 - tests on LUMN's own processor (not through a host): the built-in sounds, your own sound file and its ROOT,
// the 96 presets, SIMPLE knobs and macros, MIDI learn, DRAG, and the window in SIMPLE and FULL.
// Run: ./LumnStateTests (LUMN_SHOTS=/some/dir also saves pictures of the window there)
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"
#include <cstdio>
#include <set>

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } else { std::printf ("  ok: " __VA_ARGS__); std::printf ("\n"); } } while (0)

/** A two-second tone with a few harmonics, so ROOT AUTO has something real to find. */
static juce::File writeWav (const juce::String& name, double hz)
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    f.deleteFile();
    juce::AudioBuffer<float> b (2, 44100 * 2);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = 2.0 * juce::MathConstants<double>::pi * hz * i / 44100.0;
        const float x = (float) (0.4 * std::sin (t) + 0.15 * std::sin (2.0 * t) + 0.08 * std::sin (3.0 * t));
        b.setSample (0, i, x); b.setSample (1, i, x);
    }
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (44100.0).withNumChannels (2).withBitsPerSample (16)))
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

static void prepare (LumnAudioProcessor& p)
{
    p.setPlayConfigDetails (0, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
}

/** Plays (or doesn't) one note for a while and gives back the loudest sample. finite is false if anything blew up. */
static float noteRun (LumnAudioProcessor& p, double seconds, bool withNote, int note = 60, bool* finite = nullptr)
{
    juce::AudioBuffer<float> buf (2, 512);
    float pk = 0.0f;
    bool ok = true;
    const int blocks = (int) (48000.0 * seconds) / 512;
    for (int k = 0; k < blocks; ++k)
    {
        buf.clear();
        juce::MidiBuffer m;
        if (withNote && k == 0) m.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
        p.processBlock (buf, m);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
                if (! std::isfinite (buf.getSample (ch, i))) ok = false;
        if (ok) pk = std::max (pk, buf.getMagnitude (0, 512));
    }
    juce::AudioBuffer<float> b2 (2, 512); b2.clear();
    juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, note), 0);
    p.processBlock (b2, off);
    for (int k = 0; k < 200; ++k) { b2.clear(); juce::MidiBuffer none; p.processBlock (b2, none); }   // let the tail die
    if (finite != nullptr) *finite = ok;
    return pk;
}

static int presetIndexByName (LumnAudioProcessor& p, const juce::String& name)
{
    const auto& ps = p.getPresets();
    for (int i = 0; i < (int) ps.size(); ++i) if (ps[(size_t) i].name == name) return i;
    return -1;
}

#if JUCE_LINUX
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }

static void waitMs (int ms)
{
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

static void shot (juce::Component& c, const char* name)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("LUMN_SHOTS", {});
    if (dir.isEmpty()) return;
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    auto f = juce::File (dir).getChildFile (juce::String (name) + ".png");
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
}

struct GestureCounter final : juce::AudioProcessorListener
{
    int begins = 0, ends = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { ++begins; }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override { ++ends; }
};
#endif

//==============================================================================
static void testOpens()
{
    std::printf ("OPENING AND THE BUILT-IN SOUNDS\n");
    LumnAudioProcessor p;
    prepare (p);
    CHECK (p.getTotalNumInputChannels() == 0 && p.acceptsMidi(), "it's an instrument: MIDI in, no audio in");
    CHECK (p.getPresetName() == "Init" && p.getBuiltin() == 0 && p.hasSample(), "it opens on Init with the first built-in sound");
    CHECK (noteRun (p, 0.6, false) < 1.0e-4f, "quiet until you play");
    CHECK (noteRun (p, 1.0, true) > 0.02f, "a note plays it");

    p.selectBuiltin (17);
    juce::MemoryBlock st;
    p.getStateInformation (st);
    p.selectBuiltin (1);
    p.setStateInformation (st.getData(), (int) st.getSize());
    CHECK (p.getBuiltin() == 17 && p.getSoundGroup() == 2, "the built-in sound is saved with the set");
    {
        LumnAudioProcessor fresh;
        juce::MemoryBlock empty;
        fresh.getStateInformation (empty);
        fresh.setStateInformation (empty.getData(), (int) empty.getSize());
        CHECK (fresh.getBuiltin() == 0, "a new set reopens with the first built-in");
    }
    for (int e = 0; e < 2; ++e)
    {
        p.setParamPlain ("engine", (float) e);
        int good = 0;
        for (int i = 0; i < lumn::kNumBuiltins; ++i)
        {
            p.selectBuiltin (i);
            bool fin = true;
            const float pk = noteRun (p, 0.8, true, lumn::builtinGroup (i) == 3 ? 36 : 60, &fin);
            if (fin && pk > 0.01f && pk < 1.5f) ++good;
            else std::printf ("    %s in %s: peak %.3f%s\n", lumn::builtinName (i), e == 0 ? "TONE" : "PAD", (double) pk, fin ? "" : " (not finite)");
        }
        CHECK (good == lumn::kNumBuiltins, "all %d built-ins play in %s (%d good)", lumn::kNumBuiltins, e == 0 ? "TONE" : "PAD", good);
    }
    p.setParamPlain ("engine", 0.0f);
}

static void testYourOwn()
{
    std::printf ("\nYOUR OWN SOUND\n");
    auto a = writeWav ("lumn-test-a.wav", 220.0), b = writeWav ("lumn-test-b.wav", 329.63);
    LumnAudioProcessor p;
    prepare (p);
    CHECK (p.loadSample (a).isEmpty() && p.hasSample() && p.getBuiltin() == -1, "a WAV loads in place of the built-in");
    CHECK (p.isRootAuto() && std::abs (p.getRootNote() - 57.0f) < 0.6f, "ROOT AUTO finds A3 in it (%.1f)", (double) p.getRootNote());
    CHECK (noteRun (p, 1.0, true) > 0.02f, "and the keys play it");
    p.loadSample (b);
    CHECK (std::abs (p.getRootNote() - 64.0f) < 0.6f, "a second file finds E4 (%.1f)", (double) p.getRootNote());
    p.setRootNote (p.getRootNote() - 6.0f);
    CHECK (! p.isRootAuto() && std::abs (p.getRootNote() - 58.0f) < 0.01f, "nudging ROOT sets it by hand");

    p.selectBuiltin (6);
    CHECK (p.getBuiltin() == 6 && p.isRootAuto(), "picking a built-in sets ROOT back to AUTO");
    p.undo();
    CHECK (p.getSampleName().contains ("lumn-test-b") && p.getBuiltin() == -1 && std::abs (p.getRootNote() - 58.0f) < 0.01f,
           "UNDO brings your file back, with its ROOT");
    p.undo();
    CHECK (p.getSampleName().contains ("lumn-test-a"), "and the one before it");
    p.redo(); p.redo();
    CHECK (p.getBuiltin() == 6, "REDO goes forward again");

    p.loadSample (b);
    p.setRootNote (58.0f);
    juce::MemoryBlock st;
    p.getStateInformation (st);
    p.setRootNote (-1.0f);
    p.selectBuiltin (2);
    p.setStateInformation (st.getData(), (int) st.getSize());
    CHECK (! p.isRootAuto() && std::abs (p.getRootNote() - 58.0f) < 0.01f && p.getSampleName().contains ("lumn-test-b"), "the file and its ROOT are saved with the set");
    a.deleteFile(); b.deleteFile();
}

static void testPresets()
{
    std::printf ("\nPRESETS\n");
    const auto& f = lumn::factoryPresets();
    CHECK (f.size() == 96, "96 factory presets (%d)", (int) f.size());
    int perGroup[6] {};
    std::set<std::string> names;
    bool idsOk = true, soundsOk = true;
    for (auto& pr : f)
    {
        const int g = lumn::groupIndex (pr.category);
        if (g >= 0) ++perGroup[g];
        names.insert (pr.name);
        if (pr.sound < 0 || pr.sound >= lumn::kNumBuiltins) soundsOk = false;
        for (auto& v : pr.values)
            if (lumn::findDef (v.first) == nullptr) { idsOk = false; std::printf ("    %s: unknown %s\n", pr.name, v.first.c_str()); }
    }
    bool sixteen = true;
    for (int g = 0; g < 6; ++g) sixteen = sixteen && perGroup[g] == 16;
    CHECK (sixteen, "16 in each of the six groups");
    CHECK (names.size() == f.size() && idsOk && soundsOk, "unique names, real controls, real sounds");

    LumnAudioProcessor p;
    prepare (p);
    int good = 0;
    for (int i = 0; i < (int) f.size(); ++i)
    {
        p.loadPreset (i);
        bool fin = true;
        const bool bass = juce::String (f[(size_t) i].category) == "BASSES";
        const float pk = noteRun (p, 0.9, true, bass ? 36 : 60, &fin);
        const bool ok = fin && pk > 0.01f && pk < 1.5f && p.getBuiltin() == f[(size_t) i].sound && p.getPresetName() == f[(size_t) i].name;
        if (ok) ++good; else std::printf ("    %s: peak %.3f, sound %d%s\n", f[(size_t) i].name, (double) pk, p.getBuiltin(), fin ? "" : " (not finite)");
    }
    CHECK (good == (int) f.size(), "every preset loads its sound and plays (%d of %d)", good, (int) f.size());

    const int glass = presetIndexByName (p, "Glass Cathedral");
    p.loadPreset (0);
    p.setParamPlain ("reverb", 5.0f);
    p.loadPreset (glass);
    CHECK (p.getBuiltin() == 1 && p.getPlain ("reverb") > 60.0f, "a preset brings its sound and settings");
    p.undo();
    CHECK (p.getBuiltin() == 0 && std::abs (p.getPlain ("reverb") - 5.0f) < 0.01f, "one UNDO puts back both the sound and the settings");

    p.loadPreset (glass);
    bool sameGroup = true;
    for (int k = 0; k < 8; ++k)
    {
        p.dicePreset();
        sameGroup = sameGroup && p.getSoundGroup() == 0 && p.getBuiltin() == 1;
    }
    CHECK (sameGroup, "DICE stays with PADS and keeps the sound");

    p.selectBuiltin (25);
    p.setParamPlain ("reverb", 33.0f);
    const auto err = p.saveUserPreset ("LUMN Test Voice");
    CHECK (err.isEmpty(), "your own preset saves (%s)", err.toRawUTF8());
    const int mine = presetIndexByName (p, "LUMN Test Voice");
    CHECK (mine >= 0 && p.getPresets()[(size_t) mine].tag.endsWith ("VOCAL"), "it shows under VOCALS");
    p.loadPreset (0);
    if (mine >= 0) p.loadPreset (presetIndexByName (p, "LUMN Test Voice"));
    CHECK (p.getBuiltin() == 25 && std::abs (p.getPlain ("reverb") - 33.0f) < 0.01f, "loading it brings back its sound too");
    LumnAudioProcessor::presetFolder().getChildFile ("LUMN Test Voice.lumnpreset").deleteFile();
}

static void testSimpleAndMacros()
{
    std::printf ("\nSIMPLE KNOBS AND MACROS\n");
    LumnAudioProcessor p;
    prepare (p);
    p.loadPreset (0);
    auto base = p.readParams();
    p.setParamPlain ("simple_colour", -100.0f);
    auto r = p.readParams();
    CHECK (r.position < base.position && r.cutoffHz < base.cutoffHz, "COLOUR down moves POSITION and darkens the filter");
    p.setParamPlain ("simple_colour", 0.0f);
    p.setParamPlain ("simple_space", 100.0f);
    r = p.readParams();
    CHECK (r.reverb > base.reverb && r.chorus > base.chorus, "SPACE raises reverb and chorus");
    p.setParamPlain ("simple_space", 0.0f);
    r = p.readParams();
    CHECK (std::abs (r.reverb - base.reverb) < 1.0e-5f, "at 0 a SIMPLE knob leaves the sound as set");
    p.setParamPlain ("engine", 1.0f);
    base = p.readParams();
    p.setParamPlain ("simple_grit", 100.0f);
    r = p.readParams();
    CHECK (r.shimmer > base.shimmer && std::abs (r.fm - base.fm) < 1.0e-6f && juce::String (lumn::simpleTitle (3, 1)) == "AIR",
           "in PAD the fourth knob is AIR: shimmer up, no FM");
    p.setParamPlain ("simple_grit", 0.0f);
    p.setParamPlain ("engine", 0.0f);

    CHECK (! LumnAudioProcessor::canAssignToMacro ("simple_colour") && ! LumnAudioProcessor::canAssignToMacro ("out_gain"), "SIMPLE knobs and OUTPUT can't go on a macro");
    CHECK (p.assignMacro (1, "pad_jitter", 0.5f) && p.macroOf ("pad_jitter") == 1, "PAD's jitter can go on macro 2");
    p.resetMacros();
    CHECK (p.macroOf ("cutoff") == 0 && p.macroOf ("pad_jitter") < 0, "reset puts the standard set back, cutoff on macro 1");
    p.assignMacro (3, "detune", 0.7f);
    juce::MemoryBlock st;
    p.getStateInformation (st);
    p.resetMacros();
    p.setStateInformation (st.getData(), (int) st.getSize());
    CHECK (p.macroOf ("detune") == 3, "macros are saved with the set");
}

static void testMidi()
{
    std::printf ("\nMIDI LEARN AND DRAG\n");
    LumnAudioProcessor p;
    prepare (p);
    auto sendCc = [&p] (int ch, int cc, int value)
    {
        juce::AudioBuffer<float> buf (2, 512); buf.clear();
        juce::MidiBuffer m; m.addEvent (juce::MidiMessage::controllerEvent (ch, cc, value), 0);
        p.processBlock (buf, m);
    };
    const auto& defs = lumn::paramDefs();
    bool order = defs.size() > 8;
    for (int i = 0; i < 8 && order; ++i) order = defs[(size_t) i].id == lumn::fxRowId (i);
    CHECK (order, "the first eight controls are the FX row, so the S49 finds them on its own");

    p.learnFor ("reverb");
    sendCc (1, 21, 127);
    CHECK (p.midiLabel ("reverb") == "CC 21" && p.apvts.getParameter ("reverb")->getValue() > 0.99f, "learning a CC moves REVERB");
    p.learnFor ("oct_up12");
    sendCc (2, 64, 127);
    CHECK (p.midiLabel ("oct_up12") == "CC 64, channel 2" && p.getPlain ("oct_up12") > 0.5f, "a pedal on channel 2 holds +12");
    sendCc (2, 64, 0);
    juce::MemoryBlock st;
    p.getStateInformation (st);
    p.clearMidiMap();
    p.setStateInformation (st.getData(), (int) st.getSize());
    CHECK (p.midiLabel ("reverb") == "CC 21" && p.midiLabel ("oct_up12") == "CC 64, channel 2", "the MIDI map is saved with the set");
    p.clearMidiMap();

    juce::String err;
    LumnAudioProcessor q;
    prepare (q);
    CHECK (! q.writeTake (err).existsAsFile() && err.isNotEmpty(), "nothing to drag before anything plays");
    noteRun (q, 2.0, true);
    const auto f = q.writeTake (err);
    CHECK (f.existsAsFile() && f.getSize() > 10000, "what you played can be dragged out as a WAV (%s)", err.toRawUTF8());
    f.deleteFile();
}

#if JUCE_LINUX
static void holdChord (LumnAudioProcessor& p, std::initializer_list<int> notes, double seconds)
{
    juce::AudioBuffer<float> buf (2, 512);
    const int blocks = (int) (48000.0 * seconds) / 512;
    for (int k = 0; k < blocks; ++k)
    {
        buf.clear();
        juce::MidiBuffer m;
        if (k == 0) for (int n : notes) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);
        p.processBlock (buf, m);
        if (k % 4 == 0) waitMs (40);   // let the screen keep up, the way it would in a DAW
    }
}

static void testWindow()
{
    std::printf ("\nTHE WINDOW\n");
    LumnAudioProcessor p;
    prepare (p);
    p.loadPreset (presetIndexByName (p, "Haze Machine"));
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto* le = dynamic_cast<LumnAudioProcessorEditor*> (ed.get());
    CHECK (le != nullptr && ed->getWidth() == LumnAudioProcessorEditor::designW && ed->getHeight() == LumnAudioProcessorEditor::simpleH,
           "it opens in SIMPLE at %dx%d", ed->getWidth(), ed->getHeight());
    holdChord (p, { 57, 60, 64, 67 }, 1.0);
    waitMs (600);
    holdChord (p, {}, 0.2);
    waitMs (200);
    shot (*ed, "lumn-simple-tone");

    auto* logo = findChild<lumn::ui::LogoHotspot> (*ed);
    auto* about = findChild<lumn::ui::AboutSplash> (*ed);
    if (logo != nullptr && about != nullptr)
    {
        logo->onClick();
        waitMs (600);
        CHECK (about->isVisible(), "the logo opens About");
        shot (*ed, "lumn-about");
        about->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
        waitMs (400);
        CHECK (! about->isVisible(), "Esc closes it");
    }
    else CHECK (false, "the window has its logo button and About");
    if (le == nullptr) return;

    le->setPage (1);
    waitMs (400);
    CHECK (ed->getHeight() == LumnAudioProcessorEditor::fullH && p.getPage() == 1, "FULL grows the window to %d", ed->getHeight());
    shot (*ed, "lumn-full-tone");

    // COLOR: every theme, and the window follows a change
    {
        namespace col = lumn::ui::col;
        const int before = col::currentTheme();
        CHECK (col::numThemes == 3 && juce::String (col::theme (0).name) == "LIGHT" && juce::String (col::theme (1).name) == "SLATE",
               "three colour themes, LIGHT (white) first");
        CHECK (col::currentTheme() == 0, "a computer with no pick opens in LIGHT");
        CHECK (le->getThemePicker().isVisible() && le->getThemePicker().getBottom() <= LumnAudioProcessorEditor::fullH,
               "the COLOR swatches sit in the window");
        const char* names[] = { "lumn-full-tone-light", "lumn-full-tone-slate", "lumn-full-tone-silver" };
        for (int i = 0; i < col::numThemes; ++i)
        {
            col::chooseTheme (i);
            waitMs (300);
            CHECK (col::bg == col::theme (i).bg && col::panel == col::theme (i).panel, "%s paints with its own colours", col::theme (i).name);
            CHECK (ed->getLookAndFeel().findColour (juce::PopupMenu::backgroundColourId) == col::theme (i).panel,
                   "the menus follow %s too", col::theme (i).name);
            shot (*ed, names[i]);
        }
        juce::PropertiesFile::Options o;
        o.applicationName = "LUMN"; o.folderName = "McEastlandAudio"; o.filenameSuffix = ".settings"; o.osxLibrarySubFolder = "Application Support";
        CHECK (juce::PropertiesFile (o).getValue ("theme") == "SILVER", "the pick is remembered on this computer");
        col::chooseTheme (before);
        waitMs (200);
    }
    p.setParamPlain ("engine", 1.0f);
    { juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::allNotesOff (1), 0); p.processBlock (b, m); }
    holdChord (p, { 57, 60, 64, 67 }, 0.8);
    waitMs (500);
    shot (*ed, "lumn-full-pad");
    le->setKeyboardOpen (true);
    le->setMotionTab (1);
    p.assignMacro (0, "position", 0.6f);
    p.setParamPlain ("macro1", 60.0f);
    waitMs (400);
    CHECK (ed->getHeight() == LumnAudioProcessorEditor::fullH + LumnAudioProcessorEditor::keyboardH, "KEYBOARD adds the keys under the board (%dx%d)", ed->getWidth(), ed->getHeight());
    shot (*ed, "lumn-full-keyboard-mod");
    le->setKeyboardOpen (false);
    le->setMotionTab (0);
    le->setPage (0);
    waitMs (400);
    CHECK (ed->getHeight() == LumnAudioProcessorEditor::simpleH, "back to SIMPLE, back to its size (%dx%d)", ed->getWidth(), ed->getHeight());
    shot (*ed, "lumn-simple-pad");
    le->setView (1);
    waitMs (500);
    shot (*ed, "lumn-spectrum");
    le->setView (0);
    p.setLearning (true);
    p.learnFor ("chorus");
    waitMs (400);
    shot (*ed, "lumn-midi-learn");
    p.setLearning (false);
    holdChord (p, {}, 0.1);
    juce::MemoryBlock st;
    p.getStateInformation (st);
    LumnAudioProcessor q;
    q.setStateInformation (st.getData(), (int) st.getSize());
    CHECK (q.getPage() == 0, "the page is saved with the set");
}

static void testTouches()
{
    std::printf ("\nRECORDING MOVES FROM YOUR CONTROLLER\n");
    LumnAudioProcessor p;
    prepare (p);
    GestureCounter g;
    p.addListener (&g);
    auto sendCc = [&p] (int cc, int value)
    {
        juce::AudioBuffer<float> buf (2, 512); buf.clear();
        juce::MidiBuffer m; m.addEvent (juce::MidiMessage::controllerEvent (1, cc, value), 0);
        p.processBlock (buf, m);
    };
    p.learnFor ("chorus");
    sendCc (30, 10);
    waitMs (450);
    g.begins = g.ends = 0;
    const bool couldUndo = p.canUndo();
    for (int v = 20; v < 120; v += 10) { sendCc (30, v); waitMs (30); }
    waitMs (60);
    CHECK (g.begins == 1 && g.ends == 0, "turning a learned knob opens one touch, so the DAW records it (%d)", g.begins);
    waitMs (450);
    CHECK (g.ends == 1, "letting go closes it");
    CHECK (p.canUndo() == couldUndo, "and it doesn't fill UNDO");
    p.removeListener (&g);
}
#endif

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    testOpens();
    testYourOwn();
    testPresets();
    testSimpleAndMacros();
    testMidi();
   #if JUCE_LINUX
    testWindow();
    testTouches();
   #endif
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
