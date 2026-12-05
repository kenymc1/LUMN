// LUMN - loads the built LUMN.vst3 the way a DAW does and plays audio through it.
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

/** A test input: a chord of three tones that pulses, so the cloud has something to chew on. */
static void fillInput (juce::AudioBuffer<float>& b, double sr, long long start, bool on)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = (double) (start + i) / sr;
        float x = 0.0f;
        if (on)
        {
            const double env = 0.5 + 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 0.5 * t);
            x = (float) (0.18 * env * (std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * t)
                                       + std::sin (2.0 * juce::MathConstants<double>::pi * 277.2 * t)
                                       + std::sin (2.0 * juce::MathConstants<double>::pi * 329.6 * t)));
        }
        for (int c = 0; c < b.getNumChannels(); ++c) b.setSample (c, i, x);
    }
}

static juce::AudioProcessorParameter* find (juce::AudioPluginInstance& inst, const char* name)
{
    for (auto* p : inst.getParameters()) if (p->getName (64) == name) return p;
    return nullptr;
}

/** Plays audio through for a while and returns the loudest sample from `from` seconds on. */
static float play (juce::AudioPluginInstance& inst, double sr, int block, double seconds, bool withInput, bool* ok = nullptr, double from = 0.0)
{
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    float peak = 0.0f;
    for (int k = 0; k < (int) (sr * seconds) / block; ++k)
    {
        fillInput (buf, sr, (long long) k * block, withInput);
        inst.processBlock (buf, midi);
        if (ok != nullptr) *ok = *ok && finite (buf);
        if ((double) k * block / sr >= from) peak = std::max (peak, buf.getMagnitude (0, block));
    }
    return peak;
}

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

/** LUMN Instrument: a synth on a MIDI track. Notes in, stereo out, the built-in sound ready to play. */
static int instrumentHostTest (juce::AudioPluginFormatManager& fm, const juce::PluginDescription& d)
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        juce::String err;
        auto inst = fm.createPluginInstance (d, sr, 512, err);
        CHECK (inst != nullptr, "instrument instantiated at %.0f Hz %s", sr, err.toRawUTF8());
        if (! inst) return 1;
        if (sr == 44100.0)
        {
            CHECK (inst->getName() == "LUMN Instrument", "name is LUMN Instrument");
            CHECK (inst->acceptsMidi() && inst->getTotalNumInputChannels() == 0 && inst->getTotalNumOutputChannels() == 2,
                   "takes MIDI, no audio in, stereo out (%d in, %d out)", inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels());
        }
        inst->setPlayConfigDetails (0, 2, sr, 512);
        inst->prepareToPlay (sr, 512);
        juce::AudioBuffer<float> buf (2, 512);
        float quiet = 0.0f, loud = 0.0f;
        bool ok = true;
        const int blocks = (int) (sr * 3.0) / 512;
        for (int k = 0; k < blocks; ++k)
        {
            buf.clear();
            juce::MidiBuffer m;
            if (k == blocks / 3) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 10);
            if (k == blocks / 3 + 4) m.addEvent (juce::MidiMessage::noteOn (1, 67, 0.6f), 100);
            if (k == blocks * 2 / 3) { m.addEvent (juce::MidiMessage::noteOff (1, 60), 0); m.addEvent (juce::MidiMessage::noteOff (1, 67), 0); }
            inst->processBlock (buf, m);
            ok = ok && finite (buf);
            if (k < blocks / 3) quiet = std::max (quiet, buf.getMagnitude (0, 512));
            else if (k < blocks * 2 / 3) loud = std::max (loud, buf.getMagnitude (0, 512));
            pump (1);
        }
        CHECK (ok && quiet < 1.0e-5f, "%.0f Hz: quiet until a note comes (peak %g)", sr, quiet);
        CHECK (ok && loud > 0.01f && loud <= 2.0f, "%.0f Hz: a note plays the built-in sound (peak %.3f)", sr, loud);

        if (sr == 48000.0)
        {
            juce::MemoryBlock st;
            inst->getStateInformation (st);
            inst->setStateInformation (st.getData(), (int) st.getSize());
            pump (50);
            CHECK (st.getSize() > 100, "its state saves and loads");
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
            CHECK (ed != nullptr && ed->getWidth() > 0 && std::abs (ed->getHeight() * 1000 - ed->getWidth() * 880) < 1500,
                   "its window opens in the board's shape (%d x %d)", ed ? ed->getWidth() : 0, ed ? ed->getHeight() : 0);
            pump (200);
            ed.reset();
        }
        inst->releaseResources();
        inst.reset();
        pump (20);
    }
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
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
    const bool instrument = juce::String (argv[1]).contains ("Instrument");
    CHECK (types[0]->isInstrument == instrument, "shows up as an effect or an instrument, as its name says (%s)", instrument ? "instrument" : "effect");
    CHECK (types[0]->manufacturerName == "McEastlandAudio", "made by McEastlandAudio");
    if (instrument) return instrumentHostTest (fm, *types[0]);

    // a short sound file to load for SAMPLE mode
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
            CHECK (params.size() >= 60 && params.size() < 120, "%d LUMN parameters exposed to the host", params.size());
            CHECK (inst->getName() == "LUMN", "name is LUMN");
            CHECK (inst->acceptsMidi() && ! inst->isMidiEffect(), "takes MIDI for KEYS and stays an audio effect");
            CHECK (find (*inst, "Keys") != nullptr && find (*inst, "Release") != nullptr, "KEYS and RELEASE can be automated");
            CHECK (inst->getTotalNumInputChannels() == 2 && inst->getTotalNumOutputChannels() == 2, "stereo in, stereo out (%d in, %d out)",
                   inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels());
            CHECK (find (*inst, "Rise Go") != nullptr && find (*inst, "Freeze") != nullptr, "FREEZE and GO can be automated");
        }

        inst->setPlayConfigDetails (2, 2, sr, 512);
        inst->prepareToPlay (sr, 512);
        {
            bool ok = true;
            const float silent = play (*inst, sr, 512, 0.5, false, &ok);
            CHECK (ok && silent < 1.0e-5f, "%.0f Hz: silent with silence going in (peak %g)", sr, silent);
            const float peak = play (*inst, sr, 512, 3.0, true, &ok, 1.0);
            CHECK (ok && peak > 0.05f && peak <= 1.0f, "%.0f Hz: audio going in makes a cloud (peak %.3f)", sr, peak);
        }
        inst->releaseResources();

        for (int block : { 32, 441, 1024 })
        {
            inst->setPlayConfigDetails (2, 2, sr, block);
            inst->prepareToPlay (sr, block);
            juce::AudioBuffer<float> buf (2, block);
            juce::MidiBuffer midi;
            float peak = 0.0f; bool ok = true;
            std::mt19937 rng ((unsigned) block);
            for (auto* q : params) q->setValue (q->getDefaultValue());   // each run starts from LUMN's defaults
            for (int k = 0; k < (int) (sr * 3) / block; ++k)
            {
                if (k % 7 == 0)   // host-style automation of a random parameter, levels left alone
                {
                    auto* p = params[(int) (rng() % (unsigned) params.size())];
                    const auto nm = p->getName (64);
                    if (p->isAutomatable() && nm != "Output" && nm != "Input" && nm != "Bypass" && nm != "Source"
                        && nm != "Keys" && nm != "Stop")   // KEYS and STOP silence it on purpose until a note or PLAY
                        p->setValue (std::uniform_real_distribution<float> (0, 1) (rng));
                }
                fillInput (buf, sr, (long long) k * block, true);
                inst->processBlock (buf, midi);
                ok = ok && finite (buf);
                peak = std::max (peak, buf.getMagnitude (0, block));
            }
            CHECK (ok && peak > 0.001f && peak <= 1.0f, "%.0f Hz / %d-sample blocks with automation: finite, peak %.3f", sr, block, peak);
            inst->releaseResources();
        }

        // a mono track, from LUMN's defaults
        for (auto* q : params) q->setValue (q->getDefaultValue());
        inst->setPlayConfigDetails (1, 1, sr, 512);
        {
            juce::AudioProcessor::BusesLayout mono;
            mono.inputBuses.add (juce::AudioChannelSet::mono());
            mono.outputBuses.add (juce::AudioChannelSet::mono());
            const bool took = inst->setBusesLayout (mono);
            CHECK (took, "%.0f Hz: takes a mono track", sr);
            if (took)
            {
                inst->prepareToPlay (sr, 512);
                juce::AudioBuffer<float> b (1, 512); juce::MidiBuffer m; bool ok = true; float pk = 0.0f;
                for (int k = 0; k < (int) sr * 2 / 512; ++k) { fillInput (b, sr, (long long) k * 512, true); inst->processBlock (b, m); ok = ok && finite (b); pk = std::max (pk, b.getMagnitude (0, 512)); }
                CHECK (ok && pk > 0.05f && pk <= 1.0f, "%.0f Hz: a mono track makes a cloud too (peak %.3f)", sr, pk);
                inst->releaseResources();
            }
            juce::AudioProcessor::BusesLayout stereo;
            stereo.inputBuses.add (juce::AudioChannelSet::stereo());
            stereo.outputBuses.add (juce::AudioChannelSet::stereo());
            inst->setBusesLayout (stereo);
        }

        if (sr == 48000.0)
        {
            for (auto* p : params) p->setValueNotifyingHost (p->getDefaultValue());
            inst->setPlayConfigDetails (2, 2, sr, 512);
            inst->prepareToPlay (sr, 512);

            // FREEZE holds the cloud after the sound stops
            {
                auto* fz = find (*inst, "Freeze");
                find (*inst, "Follow")->setValueNotifyingHost (0.0f);   // this test host's transport stays stopped
                pump (10);
                play (*inst, sr, 512, 3.0, true);
                fz->setValueNotifyingHost (1.0f);
                pump (10);
                bool ok = true;
                const float held = play (*inst, sr, 512, 4.0, false, &ok, 2.0);
                CHECK (ok && held > 0.05f, "FREEZE keeps the cloud ringing with nothing going in (peak %.3f)", held);
                fz->setValueNotifyingHost (0.0f);
                pump (10);
                play (*inst, sr, 512, 9.0, false);
                const float gone = play (*inst, sr, 512, 1.0, false);
                CHECK (gone < 0.02f, "let go of FREEZE and the cloud fades away (peak %.4f)", gone);
            }

            // GO in a playing host starts a rise on the next bar
            {
                struct Head final : juce::AudioPlayHead
                {
                    double ppq = 0.0;
                    juce::Optional<PositionInfo> getPosition() const override
                    {
                        PositionInfo i; i.setIsPlaying (true); i.setBpm (140.0); i.setPpqPosition (ppq);
                        i.setTimeSignature (TimeSignature { 4, 4 }); return i;
                    }
                } head;
                inst->setPlayHead (&head);
                auto* go = find (*inst, "Rise Go");
                auto* bars = find (*inst, "Rise Bars");
                bars->setValueNotifyingHost (0.0f);   // 1 bar
                juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer m;
                bool ok = true; float peak = 0.0f;
                for (int k = 0; k < (int) (sr * 5) / 512; ++k)
                {
                    if (k == 40) go->setValueNotifyingHost (1.0f);
                    if (k == 46) go->setValueNotifyingHost (0.0f);
                    fillInput (buf, sr, (long long) k * 512, true);
                    inst->processBlock (buf, m);
                    ok = ok && finite (buf); peak = std::max (peak, buf.getMagnitude (0, 512));
                    head.ppq += 512.0 / sr * (140.0 / 60.0);
                }
                CHECK (ok && peak <= 1.0f, "an automated GO in a playing host rises and drops cleanly (peak %.3f)", peak);
                inst->setPlayHead (nullptr);
            }

            // every factory preset plays: loaded the way a saved set would bring it back
            {
                int good = 0, total = 0; juce::String bad;
                for (const auto& fp : lumn::factoryPresets())
                {
                    ++total;
                    applyState (*inst, fp.values);
                    bool ok = true;
                    const float pk = play (*inst, sr, 512, 2.5, true, &ok, 1.0);
                    if (ok && pk > 0.02f && pk <= 1.0f) ++good;
                    else bad << fp.name << " (" << juce::String (pk, 3) << ") ";
                }
                CHECK (total >= 20 && good == total, "all %d factory presets make a cloud, finite and under 0 dB %s", total, bad.toRawUTF8());
                for (auto* p : params) p->setValueNotifyingHost (p->getDefaultValue());
                pump (50);
            }

            // SAMPLE: a sound file named in the session comes back and plays with nothing going in
            {
                applyState (*inst, { { "source", 1.0f }, { "mix", 100.0f } }, [&wav] (juce::XmlElement& x) { x.setAttribute ("samplePath", wav.getFullPathName()); });
                bool ok = true;
                const float quiet = play (*inst, sr, 512, 1.0, false, &ok, 0.3);
                CHECK (ok && quiet < 1.0e-4f, "FOLLOW: with the host stopped the SAMPLE cloud waits (peak %.5f)", quiet);
                struct PlayingHead final : juce::AudioPlayHead
                {
                    juce::Optional<PositionInfo> getPosition() const override
                    {
                        PositionInfo i; i.setIsPlaying (true); i.setBpm (120.0); i.setPpqPosition (0.0); return i;
                    }
                } playingHead;
                inst->setPlayHead (&playingHead);
                const float pk = play (*inst, sr, 512, 3.0, false, &ok, 1.0);
                CHECK (ok && pk > 0.05f && pk <= 1.0f, "a saved sample reloads and plays in SAMPLE mode with the host playing (peak %.3f)", pk);
                auto* stop = find (*inst, "Stop");
                CHECK (stop != nullptr && stop->isAutomatable(), "STOP can be automated");
                stop->setValueNotifyingHost (1.0f);
                pump (10);
                const float stopped = play (*inst, sr, 512, 1.0, false, &ok, 0.3);
                CHECK (ok && stopped < 1.0e-5f, "STOP silences it (peak %.6f)", stopped);
                stop->setValueNotifyingHost (0.0f);
                pump (10);
                inst->setPlayHead (nullptr);
                applyState (*inst, {}, [] (juce::XmlElement& x) { x.removeAttribute ("samplePath"); });
            }

            // KEYS: notes from a MIDI track play the sample at their pitch, silence otherwise
            {
                applyState (*inst, { { "source", 1.0f }, { "mix", 100.0f }, { "keys", 1.0f }, { "release", 0.3f }, { "bloom", 0.0f } },
                            [&wav] (juce::XmlElement& x) { x.setAttribute ("samplePath", wav.getFullPathName()); });
                auto playNotes = [&] (double seconds, std::function<void (int k, juce::MidiBuffer&)> notes, bool& ok)
                {
                    juce::AudioBuffer<float> buf (2, 512);
                    float pk = 0.0f;
                    for (int k = 0; k < (int) (sr * seconds) / 512; ++k)
                    {
                        juce::MidiBuffer m;
                        if (notes) notes (k, m);
                        buf.clear();
                        inst->processBlock (buf, m);
                        ok = ok && finite (buf);
                        if (k > (int) (sr * seconds) / 512 / 2) pk = std::max (pk, buf.getMagnitude (0, 512));
                    }
                    return pk;
                };
                bool ok = true;
                const float none = playNotes (2.0, {}, ok);
                CHECK (ok && none < 1.0e-4f, "KEYS with a sample loaded waits for a note (peak %.5f)", none);
                const float held = playNotes (2.0, [] (int k, juce::MidiBuffer& m) { if (k == 0) m.addEvent (juce::MidiMessage::noteOn (1, 67, 0.9f), 100); }, ok);
                CHECK (ok && held > 0.05f && held <= 1.0f, "a MIDI note plays the cloud (peak %.3f)", held);
                const float gone = playNotes (2.0, [] (int k, juce::MidiBuffer& m) { if (k == 0) m.addEvent (juce::MidiMessage::noteOff (1, 67), 0); }, ok);
                CHECK (ok && gone < 1.0e-3f, "letting go fades it out (peak %.5f)", gone);

                applyState (*inst, {}, [] (juce::XmlElement& x) { x.removeAttribute ("samplePath"); });
            }

            // state round trip (what Live saves in a set or preset)
            for (auto* p : params)
            {
                const auto nm = p->getName (64);
                if (p->isAutomatable() && nm != "Freeze" && nm != "Rise Go")
                    p->setValueNotifyingHost ((p->isBoolean() || p->getNumSteps() == 2) ? 1.0f : 0.37f);
            }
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

            // FREEZE is a moment: a session saved while frozen opens listening
            {
                find (*inst, "Freeze")->setValueNotifyingHost (1.0f);
                pump (50);
                juce::MemoryBlock s; inst->getStateInformation (s);
                inst->setStateInformation (s.getData(), (int) s.getSize());
                pump (50);
                CHECK (find (*inst, "Freeze")->getValue() < 0.5f, "a session saved while frozen opens listening");
            }

            for (auto* p : params) p->setValueNotifyingHost (p->getDefaultValue());
            pump (100);
            {
                juce::MemoryBlock s0; inst->getStateInformation (s0);
                auto ws = unwrap (s0);
                auto* xml = ws.plugin.get();
                CHECK (xml != nullptr && xml->hasTagName ("LUMN"), "LUMN's own state is readable XML inside the VST3 state");
                if (xml != nullptr)
                {
                    xml->setAttribute ("uiView", 1);
                    xml->setAttribute ("uiLatch", 0);
                    auto s1 = rewrap (ws);
                    inst->setStateInformation (s1.getData(), (int) s1.getSize());
                    pump (100);
                    juce::MemoryBlock s2; inst->getStateInformation (s2);
                    auto wb = unwrap (s2);
                    CHECK (wb.plugin != nullptr && wb.plugin->getIntAttribute ("uiView") == 1 && wb.plugin->getIntAttribute ("uiLatch", 1) == 0,
                           "the screen's view and LATCH are saved with the session");
                    wb.plugin->setAttribute ("uiView", 0);
                    auto s3 = rewrap (wb);
                    inst->setStateInformation (s3.getData(), (int) s3.getSize());
                    pump (50);
                }
            }

            // editor opens, resizes and closes while audio runs
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
            CHECK (ed != nullptr && ed->getWidth() >= 500 && std::abs (ed->getHeight() * 1000 - ed->getWidth() * 880) < 1500,
                   "editor opens in the board's shape, 1000 x 880 or smaller on a short screen (%d x %d)", ed ? ed->getWidth() : 0, ed ? ed->getHeight() : 0);
            if (ed)
            {
                juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer m;
                for (int k = 0; k < 60; ++k)
                {
                    fillInput (buf, sr, (long long) k * 512, true);
                    inst->processBlock (buf, m);
                    pump (10);
                }
                ed->setSize (800, 704); pump (200);
                CHECK (ed->getHeight() == 704, "editor scales down and keeps its shape (%d x %d)", ed->getWidth(), ed->getHeight());
                ed->setSize (1500, 1320); pump (200);
                ed.reset();
            }
            inst->releaseResources();
        }
        inst.reset();
        pump (50);
    }
    wav.deleteFile();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
