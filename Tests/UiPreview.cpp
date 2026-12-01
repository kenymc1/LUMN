// LUMN - opens the built LUMN.vst3 in a window and plays a chord through it in real time, at 140 BPM,
// so the grain cloud, spectrum and controls can be checked (and screenshotted) without a DAW.
// Usage: LumnUiPreview /path/to/LUMN.vst3 [seconds] [width] [Param Name=0..1 ...] [view=0..1] [latch=0..1] [sample=/path/to.wav] [notes=1] [shot=out.png]
// notes=1 holds a C minor chord on the MIDI input, for KEYS mode.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>

struct Head final : juce::AudioPlayHead
{
    std::atomic<double> ppq { 0.0 };
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setIsPlaying (true); i.setBpm (140.0); i.setPpqPosition (ppq.load());
        i.setTimeSignature (TimeSignature { 4, 4 }); return i;
    }
};

/** A hosted VST3's state wraps the plugin's own: pull LUMN's XML out of it, keeping the rest so it can be put back. */
struct WrappedState
{
    std::unique_ptr<juce::XmlElement> host, plugin;
    juce::MemoryBlock trailer;
};
static WrappedState unwrap (const juce::MemoryBlock& state)
{
    WrappedState w;
    w.host = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    if (w.host == nullptr) return w;
    juce::MemoryBlock comp;
    if (auto* c = w.host->getChildByName ("IComponent"); c != nullptr && comp.fromBase64Encoding (c->getAllSubText()) && comp.getSize() > 8)
    {
        w.plugin = juce::AudioProcessor::getXmlFromBinary (comp.getData(), (int) comp.getSize());
        const auto len = (size_t) 8 + (size_t) juce::ByteOrder::littleEndianInt (static_cast<const char*> (comp.getData()) + 4);
        if (len < comp.getSize()) w.trailer.append (static_cast<const char*> (comp.getData()) + len, comp.getSize() - len);
    }
    return w;
}
static juce::MemoryBlock rewrap (WrappedState& w)
{
    juce::MemoryBlock comp;
    juce::AudioProcessor::copyXmlToBinary (*w.plugin, comp);
    comp.append (w.trailer.getData(), w.trailer.getSize());
    if (auto* c = w.host->getChildByName ("IComponent")) { c->deleteAllChildElements(); c->addTextElement (comp.toBase64Encoding()); }
    juce::MemoryBlock out;
    juce::AudioProcessor::copyXmlToBinary (*w.host, out);
    return out;
}

class Player final : public juce::Thread
{
public:
    Player (juce::AudioPluginInstance& p, double rate, Head& h) : juce::Thread ("player"), plug (p), sr (rate), head (h) {}
    void run() override
    {
        const int block = 512;
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        long long pos = 0;
        auto next = juce::Time::getMillisecondCounterHiRes();
        const double tau = juce::MathConstants<double>::twoPi;
        while (! threadShouldExit())
        {
            // a pulsing chord with a little melody on top, as a track to grain
            for (int i = 0; i < block; ++i)
            {
                const double t = (double) (pos + i) / sr;
                const double env = 0.55 + 0.45 * std::sin (tau * 0.4 * t);
                static const double mel[] = { 523.3, 659.3, 784.0, 659.3 };
                const double m = mel[(int) (t * 2.0) % 4];
                const double pl = std::exp (-std::fmod (t, 0.5) * 6.0);
                const float x = (float) (0.15 * env * (std::sin (tau * 220.0 * t) + std::sin (tau * 261.6 * t) + std::sin (tau * 329.6 * t))
                                         + 0.2 * pl * std::sin (tau * m * t));
                buf.setSample (0, i, x); buf.setSample (1, i, x);
            }
            midi.clear();
            if (pos == 0 && sendNotes)
                for (int nn : { 48, 63, 67 }) midi.addEvent (juce::MidiMessage::noteOn (1, nn, 0.8f), 0);
            plug.processBlock (buf, midi);
            pos += block;
            head.ppq = (double) pos / sr * (140.0 / 60.0);
            next += block * 1000.0 / sr;
            const auto wait = next - juce::Time::getMillisecondCounterHiRes();
            if (wait > 0) juce::Thread::sleep ((int) wait);
        }
    }
    bool sendNotes = false;
private:
    juce::AudioPluginInstance& plug;
    double sr;
    Head& head;
};

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: LumnUiPreview LUMN.vst3 [seconds] [width] [Param=value ...]\n"); return 2; }
    const int seconds = argc > 2 ? std::atoi (argv[2]) : 6, width = argc > 3 ? std::atoi (argv[3]) : 1000;
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());
    juce::OwnedArray<juce::PluginDescription> types;
    juce::VST3PluginFormat().findAllTypesForFile (types, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    if (types.isEmpty()) { std::printf ("could not load the plugin\n"); return 1; }
    const double sr = 48000.0;
    juce::String err;
    auto inst = fm.createPluginInstance (*types[0], sr, 512, err);
    if (! inst) { std::printf ("%s\n", err.toRawUTF8()); return 1; }
    inst->setPlayConfigDetails (2, 2, sr, 512);
    inst->prepareToPlay (sr, 512);

    juce::StringPairArray look;
    juce::String shotPath, samplePath;
    bool wantNotes = false;
    for (int a = 4; a < argc; ++a)
    {
        const auto kv = juce::String (argv[a]);
        const auto name = kv.upToFirstOccurrenceOf ("=", false, false), value = kv.fromFirstOccurrenceOf ("=", false, false);
        if (name == "view") { look.set ("uiView", value); continue; }
        if (name == "latch") { look.set ("uiLatch", value); continue; }
        if (name == "shot") { shotPath = value; continue; }
        if (name == "notes") { wantNotes = value.getIntValue() != 0; continue; }
        if (name == "sample") { samplePath = juce::File::getCurrentWorkingDirectory().getChildFile (value).getFullPathName(); continue; }
        bool found = false;
        for (auto* p : inst->getParameters())
            if (p->getName (64) == name) { p->setValueNotifyingHost (value.getFloatValue()); found = true; }
        if (! found) std::printf ("no parameter called %s\n", name.toRawUTF8());
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);

    {
        juce::MemoryBlock s0; inst->getStateInformation (s0);
        auto ws = unwrap (s0);
        if (auto* xml = ws.plugin.get())
        {
            for (auto& k : look.getAllKeys()) xml->setAttribute (k, look[k].getIntValue());
            if (samplePath.isNotEmpty()) xml->setAttribute ("samplePath", samplePath);
            auto s1 = rewrap (ws);
            inst->setStateInformation (s1.getData(), (int) s1.getSize());
        }
    }

    Head head;
    inst->setPlayHead (&head);
    Player player (*inst, sr, head);
    player.sendNotes = wantNotes;
    player.startThread();
    juce::DocumentWindow win ("LUMN", juce::Colours::black, 0, false);
    win.setUsingNativeTitleBar (false);
    auto* ed = inst->createEditorIfNeeded();
    if (width != ed->getWidth()) ed->setSize (width, width * ed->getHeight() / ed->getWidth());
    if (shotPath.isEmpty())
    {
        win.addToDesktop();
        win.setContentNonOwned (ed, true);
        win.setTopLeftPosition (0, 0);
        win.setVisible (true);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (seconds * 1000);
    if (shotPath.isNotEmpty())
    {
        ed->setVisible (true);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (shotPath));
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }
    std::printf ("READY\n"); std::fflush (stdout);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);
    player.stopThread (2000);
    inst->setPlayHead (nullptr);
    win.clearContentComponent();
    delete ed;
    return 0;
}
