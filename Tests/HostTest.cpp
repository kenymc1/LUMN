// LUMN 0.4 - loads the built LUMN.vst3 the way a DAW does and plays notes through it.
// Usage: LumnHostTest /path/to/LUMN.vst3
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>
#include <random>
#include <functional>
#include "Presets.h"

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } else { std::printf ("  ok: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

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

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

static juce::AudioProcessorParameter* find (juce::AudioPluginInstance& inst, const char* name)
{
    for (auto* p : inst.getParameters()) if (p->getName (64) == name) return p;
    return nullptr;
}

/** Plays notes for a while and returns the loudest sample from `from` seconds on. notes(k, midi) adds MIDI for block k. */
static float play (juce::AudioPluginInstance& inst, double sr, int block, double seconds, std::function<void (int, juce::MidiBuffer&)> notes,
                   bool* ok = nullptr, double from = 0.0, int channels = 2)
{
    juce::AudioBuffer<float> buf (channels, block);
    float peak = 0.0f;
    for (int k = 0; k < (int) (sr * seconds) / block; ++k)
    {
        juce::MidiBuffer midi;
        if (notes) notes (k, midi);
        buf.clear();
        inst.processBlock (buf, midi);
        if (ok != nullptr) *ok = *ok && finite (buf);
        if ((double) k * block / sr >= from) peak = std::max (peak, buf.getMagnitude (0, block));
    }
    return peak;
}

static std::function<void (int, juce::MidiBuffer&)> holdNote (int note) { return [note] (int k, juce::MidiBuffer& m) { if (k == 0) m.addEvent (juce::MidiMessage::noteOn (1, note, 0.85f), 10); }; }
static std::function<void (int, juce::MidiBuffer&)> allOff() { return [] (int k, juce::MidiBuffer& m) { if (k == 0) for (int n = 0; n < 128; ++n) m.addEvent (juce::MidiMessage::noteOff (1, n), 0); }; }

/** Sets LUMN's parameters inside its saved state and loads it back, the way a set or preset would. */
static void applyState (juce::AudioPluginInstance& inst, const std::vector<std::pair<std::string, float>>& values,
                        std::function<void (juce::XmlElement&)> extra = {})
{
    juce::MemoryBlock s0; inst.getStateInformation (s0);
    auto ws = unwrap (s0);
    if (ws.plugin == nullptr) return;
    for (auto* e : ws.plugin->getChildIterator())
        if (e->hasTagName ("PARAM"))
            if (auto* d = lumn::findDef (e->getStringAttribute ("id").toStdString()))
            {
                float v = d->def;
                for (auto& kv : values) if (kv.first == d->id) v = kv.second;
                e->setAttribute ("value", v);
            }
    if (extra) extra (*ws.plugin);
    auto s1 = rewrap (ws);
    inst.setStateInformation (s1.getData(), (int) s1.getSize());
    pump (20);
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: LumnHostTest LUMN.vst3\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());

    juce::OwnedArray<juce::PluginDescription> types;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (types, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    CHECK (types.size() == 1, "VST3 bundle scanned (%d plugin found)", types.size());
    if (types.isEmpty()) return 1;
    std::printf ("  plugin: %s by %s, category %s\n", types[0]->name.toRawUTF8(), types[0]->manufacturerName.toRawUTF8(), types[0]->category.toRawUTF8());
    CHECK (types[0]->isInstrument, "shows up as an instrument");
    CHECK (types[0]->manufacturerName == "McEastlandAudio", "made by McEastlandAudio");

    // your own sound file, saved in a set by its path
    const auto wav = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lumn-host-test.wav");
    {
        wav.deleteFile();
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::OutputStream> os (wav.createOutputStream());
        std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (44100.0).withNumChannels (1).withBitsPerSample (16)));
        if (w != nullptr)
        {
            juce::AudioBuffer<float> b (1, 44100);
            for (int i = 0; i < 44100; ++i) b.setSample (0, i, 0.5f * (float) std::sin (2.0 * 3.14159265 * 196.0 * i / 44100.0));
            w->writeFromAudioSampleBuffer (b, 0, 44100);
        }
    }

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        juce::String err;
        auto inst = fm.createPluginInstance (*types[0], sr, 512, err);
        CHECK (inst != nullptr, "instantiated at %.0f Hz %s", sr, err.toRawUTF8());
        if (! inst) return 1;
        juce::Array<juce::AudioProcessorParameter*> params;
        for (auto* p : inst->getParameters()) if (! p->getName (64).startsWith ("MIDI CC")) params.add (p);
        if (sr == 44100.0)
        {
            CHECK (params.size() >= 60 && params.size() < 140, "%d LUMN parameters exposed to the host", params.size());
            CHECK (inst->getName() == "LUMN", "name is LUMN");
            CHECK (inst->acceptsMidi() && inst->getTotalNumInputChannels() == 0 && inst->getTotalNumOutputChannels() == 2,
                   "takes MIDI, no audio in, stereo out (%d in, %d out)", inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels());
            CHECK (find (*inst, "Cutoff") != nullptr && params[0] == find (*inst, "Cutoff"), "the FX row comes first, starting with CUTOFF");
        }

        inst->setPlayConfigDetails (0, 2, sr, 512);
        inst->prepareToPlay (sr, 512);
        {
            bool ok = true;
            const float quiet = play (*inst, sr, 512, 0.5, {}, &ok);
            CHECK (ok && quiet < 1.0e-5f, "%.0f Hz: quiet until a note comes (peak %g)", sr, quiet);
            const float loud = play (*inst, sr, 512, 1.5, holdNote (60), &ok, 0.3);
            CHECK (ok && loud > 0.01f && loud <= 1.5f, "%.0f Hz: a note plays the built-in sound (peak %.3f)", sr, loud);
            play (*inst, sr, 512, 3.0, allOff());
            const float gone = play (*inst, sr, 512, 0.5, {}, &ok);
            CHECK (ok && gone < 0.02f, "%.0f Hz: letting go fades it out (peak %.4f)", sr, gone);
        }
        inst->releaseResources();

        for (int block : { 32, 441, 1024 })
        {
            inst->setPlayConfigDetails (0, 2, sr, block);
            inst->prepareToPlay (sr, block);
            float peak = 0.0f; bool ok = true;
            std::mt19937 rng ((unsigned) block);
            for (auto* q : params) q->setValue (q->getDefaultValue());
            juce::AudioBuffer<float> buf (2, block);
            for (int k = 0; k < (int) (sr * 3) / block; ++k)
            {
                juce::MidiBuffer midi;
                if (k % 7 == 0)   // host-style automation of a random parameter, OUTPUT left alone
                {
                    auto* p = params[(int) (rng() % (unsigned) params.size())];
                    if (p->isAutomatable() && p->getName (64) != "Output")
                        p->setValue (std::uniform_real_distribution<float> (0, 1) (rng));
                }
                if (k % 40 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 48 + (int) (rng() % 24), 0.8f), 0);
                if (k % 40 == 30) midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
                buf.clear();
                inst->processBlock (buf, midi);
                ok = ok && finite (buf);
                peak = std::max (peak, buf.getMagnitude (0, block));
            }
            CHECK (ok && peak > 0.001f && peak <= 2.0f, "%.0f Hz / %d-sample blocks with automation and notes: finite, peak %.3f", sr, block, peak);
            inst->releaseResources();
        }

        // a mono track
        for (auto* q : params) q->setValue (q->getDefaultValue());
        {
            juce::AudioProcessor::BusesLayout mono;
            mono.outputBuses.add (juce::AudioChannelSet::mono());
            const bool took = inst->setBusesLayout (mono);
            CHECK (took, "%.0f Hz: plays on a mono track", sr);
            if (took)
            {
                inst->setPlayConfigDetails (0, 1, sr, 512);
                inst->prepareToPlay (sr, 512);
                bool ok = true;
                const float pk = play (*inst, sr, 512, 1.5, holdNote (60), &ok, 0.3, 1);
                CHECK (ok && pk > 0.01f && pk <= 1.5f, "%.0f Hz: a mono track plays it too (peak %.3f)", sr, pk);
                play (*inst, sr, 512, 0.2, allOff(), nullptr, 0.0, 1);
                inst->releaseResources();
            }
            juce::AudioProcessor::BusesLayout stereo;
            stereo.outputBuses.add (juce::AudioChannelSet::stereo());
            inst->setBusesLayout (stereo);
        }

        if (sr == 48000.0)
        {
            for (auto* p : params) p->setValueNotifyingHost (p->getDefaultValue());
            inst->setPlayConfigDetails (0, 2, sr, 512);
            inst->prepareToPlay (sr, 512);

            // every factory preset plays: its sound and settings loaded the way a saved set brings them back
            {
                int good = 0, total = 0; juce::String bad;
                for (const auto& fp : lumn::factoryPresets())
                {
                    ++total;
                    const int sound = fp.sound;
                    applyState (*inst, fp.values, [sound] (juce::XmlElement& x) { x.setAttribute ("builtin", sound); x.removeAttribute ("samplePath"); });
                    bool ok = true;
                    const bool bass = juce::String (fp.category) == "BASSES";
                    const float pk = play (*inst, sr, 512, 1.5, holdNote (bass ? 36 : 60), &ok, 0.2);
                    play (*inst, sr, 512, 0.1, allOff());
                    if (ok && pk > 0.01f && pk <= 1.5f) ++good;
                    else bad << fp.name << " (" << juce::String (pk, 3) << ") ";
                }
                CHECK (total == 96 && good == total, "all %d factory presets play, finite and in range %s", total, bad.toRawUTF8());
                for (auto* p : params) p->setValueNotifyingHost (p->getDefaultValue());
                pump (50);
            }

            // your own sound file comes back with the set and plays at the keys
            {
                applyState (*inst, {}, [&wav] (juce::XmlElement& x) { x.setAttribute ("samplePath", wav.getFullPathName()); x.removeAttribute ("builtin"); });
                bool ok = true;
                const float pk = play (*inst, sr, 512, 1.5, holdNote (67), &ok, 0.3);
                play (*inst, sr, 512, 2.0, allOff());
                CHECK (ok && pk > 0.01f && pk <= 1.5f, "a sound file saved in the set reloads and plays (peak %.3f)", pk);
                applyState (*inst, {}, [] (juce::XmlElement& x) { x.removeAttribute ("samplePath"); x.setAttribute ("builtin", 0); });
            }

            // state round trip (what Live saves in a set or preset)
            for (auto* p : params)
                if (p->isAutomatable())
                    p->setValueNotifyingHost ((p->isBoolean() || p->getNumSteps() == 2) ? 1.0f : 0.37f);
            pump (200);
            { juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m; inst->processBlock (b, m); }
            juce::MemoryBlock state; inst->getStateInformation (state);
            inst->setStateInformation (state.getData(), (int) state.getSize());
            pump (200);
            std::vector<float> saved; for (auto* p : params) saved.push_back (p->getValue());
            for (auto* p : params) if (p->isAutomatable()) p->setValueNotifyingHost ((p->isBoolean() || p->getNumSteps() == 2) ? 0.0f : 0.9f);
            pump (200);
            inst->setStateInformation (state.getData(), (int) state.getSize());
            pump (200);
            float maxDiff = 0; int checked = 0;
            for (int i = 0; i < params.size(); ++i)
            {
                const float d = std::abs (params[i]->getValue() - saved[(size_t) i]);
                if (d > 1.0e-3f) std::printf ("    differs: %s (%g vs %g)\n", params[i]->getName (64).toRawUTF8(), params[i]->getValue(), saved[(size_t) i]);
                maxDiff = std::max (maxDiff, d);
                if (std::abs (saved[(size_t) i] - 0.9f) > 1.0e-3f) ++checked;
            }
            CHECK (maxDiff < 1.0e-3f && checked >= 20, "save and reload restores every parameter (max diff %g, %d checked, %zu bytes)", maxDiff, checked, state.getSize());

            for (auto* p : params) p->setValueNotifyingHost (p->getDefaultValue());
            pump (100);
            {
                juce::MemoryBlock s0; inst->getStateInformation (s0);
                auto ws = unwrap (s0);
                CHECK (ws.plugin != nullptr && ws.plugin->hasTagName ("LUMN4"), "LUMN's own state is readable XML inside the VST3 state");
                if (ws.plugin != nullptr)
                {
                    ws.plugin->setAttribute ("uiPage", 1);
                    ws.plugin->setAttribute ("uiView", 1);
                    auto s1 = rewrap (ws);
                    inst->setStateInformation (s1.getData(), (int) s1.getSize());
                    pump (100);
                    juce::MemoryBlock s2; inst->getStateInformation (s2);
                    auto wb = unwrap (s2);
                    CHECK (wb.plugin != nullptr && wb.plugin->getIntAttribute ("uiPage") == 1 && wb.plugin->getIntAttribute ("uiView") == 1,
                           "SIMPLE or FULL and the screen's view are saved with the session");
                }
            }

            // the editor opens in FULL (saved above), resizes and closes while notes play
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
            CHECK (ed != nullptr && ed->getWidth() >= 500 && std::abs (ed->getHeight() * 1000 - ed->getWidth() * 922) < 1500,
                   "editor opens in FULL's shape, 1000 x 922 or smaller on a short screen (%d x %d)", ed ? ed->getWidth() : 0, ed ? ed->getHeight() : 0);
            if (ed)
            {
                play (*inst, sr, 512, 1.0, [] (int k, juce::MidiBuffer& m) { if (k == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0); pump (5); });
                ed->setSize (800, 800 * 922 / 1000); pump (200);
                CHECK (ed->getWidth() == 800, "editor scales down and keeps its shape (%d x %d)", ed->getWidth(), ed->getHeight());
                ed->setSize (1500, 1500 * 922 / 1000); pump (200);
                ed.reset();
            }
            play (*inst, sr, 512, 0.1, allOff());
            inst->releaseResources();
        }
        inst.reset();
        pump (50);
    }
    wav.deleteFile();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
