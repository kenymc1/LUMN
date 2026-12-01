#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace lumn;

namespace
{
juce::String formatValue (const ParamDef& d, float v)
{
    if (d.unit == "%")  return juce::String (juce::roundToInt (v)) + "%";
    if (d.unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (d.unit == "ms") return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms";
    if (d.unit == "st") return (v > 0.05f ? "+" : "") + juce::String (v, std::abs (v - std::round (v)) < 0.05f ? 0 : 1) + " st";
    if (d.unit == "ct") return juce::String (juce::roundToInt (v)) + " ct";
    if (d.unit == "/s") return juce::String (v, v < 10.0f ? 1 : 0) + " /s";
    return juce::String (v, 2);
}

/** Parameters that are a press, not a setting: undo, presets and snapshots leave them alone. */
bool isAction (const std::string& id) { return id == "freeze" || id == "rise_go" || id == "stop"; }
/** Parameters that belong to the session rather than to a sound. */
bool isSession (const std::string& id) { return id == "source" || id == "in_gain" || id == "out_gain" || id == "keys" || id == "follow"; }

constexpr double kMaxSampleSeconds = 120.0;
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout LumnAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : paramDefs())
    {
        const juce::ParameterID id { d.id, 1 };
        switch (d.kind)
        {
            case ParamDef::Float:
            {
                juce::NormalisableRange<float> range (d.min, d.max);
                if (d.centre > 0.0f) range.setSkewForCentre (d.centre);
                auto def = d;
                layout.add (std::make_unique<juce::AudioParameterFloat> (id, d.name, range, d.def,
                    juce::AudioParameterFloatAttributes()
                        .withLabel (d.unit)
                        .withStringFromValueFunction ([def] (float v, int) { return formatValue (def, v); })));
                break;
            }
            case ParamDef::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5f));
                break;
            case ParamDef::Choice:
            {
                juce::StringArray items;
                for (auto& c : d.choices) items.add (c);
                layout.add (std::make_unique<juce::AudioParameterChoice> (id, d.name, items, (int) d.def));
                break;
            }
            case ParamDef::Int:
                layout.add (std::make_unique<juce::AudioParameterInt> (id, d.name, (int) d.min, (int) d.max, (int) d.def));
                break;
        }
    }
    return layout;
}

LumnAudioProcessor::LumnAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LUMN", createLayout())
{
    formats.registerBasicFormats();
    for (const auto& d : paramDefs())
    {
        paramMap[d.id] = apvts.getRawParameterValue (d.id);
        apvts.getParameter (d.id)->addListener (this);
        rangedParams.push_back (apvts.getParameter (d.id));
    }
    for (auto& a : ccMap) a.store (-1);
    refreshUserPresets();
}

LumnAudioProcessor::~LumnAudioProcessor()
{
    for (const auto& d : paramDefs()) apvts.getParameter (d.id)->removeListener (this);
}

bool LumnAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    return outOk && inOk && in.size() <= out.size();
}

void LumnAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, std::max (32, samplesPerBlock));
}

EngineParams LumnAudioProcessor::readParams() const
{
    auto v = [this] (const std::string& id) { return p (id)->load(); };
    auto b = [&v] (const std::string& id) { return v (id) > 0.5f; };
    auto i = [&v] (const std::string& id) { return (int) std::lround (v (id)); };
    EngineParams e;
    e.source = i ("source");
    e.freeze = b ("freeze");
    e.sizeMs = v ("grain_size"); e.density = v ("density"); e.sprayMs = v ("spray"); e.position = v ("position") * 0.01f;
    e.shape = i ("shape"); e.scan = i ("scan");
    e.pitchSt = v ("pitch"); e.driftCt = v ("drift"); e.reverse = v ("reverse") * 0.01f;
    for (int k = 0; k < kNumLayers; ++k) e.layers[(size_t) k] = b (layerId (k));
    e.snap = i ("snap");
    e.mix = v ("mix") * 0.01f; e.tone = v ("tone") * 0.01f; e.bloom = v ("bloom") * 0.01f; e.width = v ("width") * 0.01f;
    e.inDb = v ("in_gain"); e.outDb = v ("out_gain");
    e.riseBarsIndex = i ("rise_bars"); e.go = b ("rise_go");
    e.keys = b ("keys"); e.releaseS = v ("release");
    e.stop = b ("stop"); e.follow = b ("follow");
    return e;
}

void LumnAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int ins = getTotalNumInputChannels(), outs = getTotalNumOutputChannels();
    // a mono input into a stereo output: copy the left side across so the cloud hears both
    if (ins == 1 && outs > 1) buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
    for (int c = std::max (ins, ins == 1 && outs > 1 ? 2 : ins); c < outs; ++c) buffer.clear (c, 0, buffer.getNumSamples());

    Transport t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            t.hasHost = wrapperType != wrapperType_Standalone;
            t.playing = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (auto q = pos->getPpqPosition()) t.ppq = *q; else t.playing = false;
            if (auto sig = pos->getTimeSignature()) { t.numerator = std::max (1, sig->numerator); t.denominator = std::max (1, sig->denominator); }
        }
    handleMidiLearn (midi);
    engine.process (buffer, readParams(), t, &midi);
    midi.clear();
}

//==============================================================================
// MIDI learn. A learned CC moves its parameter like the host's own automation would. Notes still play the cloud.
void LumnAudioProcessor::handleMidiLearn (const juce::MidiBuffer& midi)
{
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isController()) continue;
        const int slot = (m.getChannel() - 1) * 128 + m.getControllerNumber();
        if (slot < 0 || slot >= numCcSlots) continue;
        if (const int target = learnParam.load(); target >= 0 && target < (int) rangedParams.size()
            && (m.getControllerNumber() < 120))   // channel-mode messages (all notes off and so on) never get learned
        {
            learnParam.store (-1);
            for (auto& a : ccMap) { int expected = target; a.compare_exchange_strong (expected, -1); }
            ccMap[(size_t) slot].store (target);
            lastLearnedParam.store (target);
            ++learnSerial;
        }
        const int idx = ccMap[(size_t) slot].load();
        if (idx >= 0 && idx < (int) rangedParams.size())
        {
            auto* prm = rangedParams[(size_t) idx];
            const float v = (float) m.getControllerValue() / 127.0f;
            if (std::abs (prm->getValue() - v) > 1.0e-4f) prm->setValueNotifyingHost (v);
        }
    }
}

void LumnAudioProcessor::setLearning (bool on)
{
    learning.store (on);
    learnParam.store (-1);
}

void LumnAudioProcessor::learnFor (const std::string& id)
{
    learnParam.store (paramIndex (id));
}

void LumnAudioProcessor::forgetMidi (const std::string& id)
{
    const int idx = paramIndex (id);
    if (idx < 0) return;
    for (auto& a : ccMap) { int expected = idx; a.compare_exchange_strong (expected, -1); }
    if (learnParam.load() == idx) learnParam.store (-1);
}

void LumnAudioProcessor::clearMidiMap()
{
    for (auto& a : ccMap) a.store (-1);
    learnParam.store (-1);
}

bool LumnAudioProcessor::hasMidiMap() const
{
    for (const auto& a : ccMap) if (a.load() >= 0) return true;
    return false;
}

juce::String LumnAudioProcessor::midiLabel (const std::string& id) const
{
    const int idx = paramIndex (id);
    if (idx < 0) return {};
    for (int s = 0; s < numCcSlots; ++s)
        if (ccMap[(size_t) s].load() == idx)
            return "CC " + juce::String (s % 128) + (s / 128 == 0 ? juce::String() : ", channel " + juce::String (s / 128 + 1));
    return {};
}

std::string LumnAudioProcessor::learningParam() const
{
    const int idx = learnParam.load();
    return idx >= 0 && idx < (int) paramDefs().size() ? paramDefs()[(size_t) idx].id : std::string();
}

std::string LumnAudioProcessor::lastLearned() const
{
    const int idx = lastLearnedParam.load();
    return idx >= 0 && idx < (int) paramDefs().size() ? paramDefs()[(size_t) idx].id : std::string();
}

juce::ValueTree LumnAudioProcessor::midiMapTree() const
{
    juce::ValueTree t ("MIDIMAP");
    for (int s = 0; s < numCcSlots; ++s)
    {
        const int idx = ccMap[(size_t) s].load();
        if (idx < 0 || idx >= (int) paramDefs().size()) continue;
        juce::ValueTree c ("CC");
        c.setProperty ("channel", s / 128 + 1, nullptr);
        c.setProperty ("cc", s % 128, nullptr);
        c.setProperty ("param", juce::String (paramDefs()[(size_t) idx].id), nullptr);
        t.appendChild (c, nullptr);
    }
    return t;
}

void LumnAudioProcessor::loadMidiMap (const juce::ValueTree& t)
{
    for (auto& a : ccMap) a.store (-1);
    learnParam.store (-1);
    if (! t.isValid()) return;
    for (const auto& c : t)
    {
        const int ch = (int) c.getProperty ("channel", 0), cc = (int) c.getProperty ("cc", -1);
        const int idx = paramIndex (c.getProperty ("param").toString().toStdString());
        if (ch >= 1 && ch <= 16 && cc >= 0 && cc < 128 && idx >= 0)
            ccMap[(size_t) ((ch - 1) * 128 + cc)].store (idx);
    }
}

//==============================================================================
void LumnAudioProcessor::setParamPlain (const juce::String& id, float plain)
{
    if (auto* param = apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (plain));
        param->endChangeGesture();
    }
}

//==============================================================================
// Undo and redo keep whole settings, so one step puts back a knob move, a preset, a mood, DICE or a snapshot.
LumnAudioProcessor::Values LumnAudioProcessor::captureValues() const
{
    Values v;
    v.reserve (paramDefs().size());
    for (const auto& d : paramDefs()) v.push_back (p (d.id)->load());
    return v;
}

void LumnAudioProcessor::applyValues (const Values& v, bool keepSession)
{
    const auto& defs = paramDefs();
    if (v.size() != defs.size()) return;
    applyingBulk = true;
    for (size_t i = 0; i < defs.size(); ++i)
    {
        const auto& d = defs[i];
        if (isAction (d.id) || (keepSession && isSession (d.id))) continue;
        if (std::abs (p (d.id)->load() - v[i]) > 1.0e-6f) setParamPlain (d.id, v[i]);
    }
    applyingBulk = false;
}

void LumnAudioProcessor::applyPresetValues (const Pairs& values)
{
    Values v;
    for (const auto& d : paramDefs())
    {
        float x = d.def;
        for (const auto& [id, val] : values) if (id == d.id) x = val;
        v.push_back (x);
    }
    applyValues (v, true);
}

void LumnAudioProcessor::pushUndo (Values before, juce::String beforeName)
{
    if (before == captureValues()) return;
    undoStack.push_back ({ std::move (before), beforeName.isNotEmpty() ? beforeName : getPresetName() });
    if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void LumnAudioProcessor::parameterGestureChanged (int index, bool starting)
{
    // with MIDI on, the control you touch is the one the next knob you turn takes over
    if (starting && learning.load() && ! applyingBulk && juce::MessageManager::existsAndIsCurrentThread()
        && index >= 0 && index < (int) paramDefs().size())
        learnParam.store (index);
    if (applyingBulk || ! juce::MessageManager::existsAndIsCurrentThread()) return;
    const auto& defs = paramDefs();
    if (index >= 0 && index < (int) defs.size() && isAction (defs[(size_t) index].id)) return;
    if (starting)
    {
        if (gestureDepth++ == 0) gestureStart = captureValues();
    }
    else if (gestureDepth > 0 && --gestureDepth == 0)
        pushUndo (std::move (gestureStart));
}

LumnAudioProcessor::UndoEntry LumnAudioProcessor::currentEntry (bool withSample) const
{
    UndoEntry e { captureValues(), getPresetName() };
    if (withSample)
    {
        e.withSample = true;
        e.sample = engine.getSample();
        e.samplePath = apvts.state.getProperty ("samplePath").toString();
    }
    return e;
}

void LumnAudioProcessor::restore (const UndoEntry& e)
{
    applyValues (e.values, false);
    apvts.state.setProperty ("presetName", e.name, nullptr);
    if (e.withSample)
    {
        if (e.sample != engine.getSample()) setSample (e.sample);
        if (e.samplePath.isEmpty()) apvts.state.removeProperty ("samplePath", nullptr);
        else apvts.state.setProperty ("samplePath", e.samplePath, nullptr);
    }
}

void LumnAudioProcessor::pushSampleUndo()
{
    undoStack.push_back (currentEntry (true));
    if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void LumnAudioProcessor::undo()
{
    if (undoStack.empty()) return;
    auto e = std::move (undoStack.back());
    undoStack.pop_back();
    redoStack.push_back (currentEntry (e.withSample));
    restore (e);
}

void LumnAudioProcessor::redo()
{
    if (redoStack.empty()) return;
    auto e = std::move (redoStack.back());
    redoStack.pop_back();
    undoStack.push_back (currentEntry (e.withSample));
    restore (e);
}

//==============================================================================
juce::File LumnAudioProcessor::presetFolder()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/McEastlandAudio/LUMN");
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("McEastlandAudio/LUMN/Presets");
   #endif
}

void LumnAudioProcessor::refreshUserPresets()
{
    presets.clear();
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        presets.push_back ({ f[(size_t) i].name, f[(size_t) i].category, f[(size_t) i].tag, i, {} });
    auto files = presetFolder().findChildFiles (juce::File::findFiles, false, "*.lumnpreset");
    files.sort();
    for (const auto& file : files)
        if (auto xml = juce::XmlDocument::parse (file))
            presets.push_back ({ xml->getStringAttribute ("name", file.getFileNameWithoutExtension()), "YOURS",
                                 xml->getStringAttribute ("tag", "YOUR PRESET"), -1, file });
}

int LumnAudioProcessor::getPresetIndex() const
{
    const auto name = getPresetName();
    for (int i = 0; i < (int) presets.size(); ++i) if (presets[(size_t) i].name == name) return i;
    return -1;
}

juce::String LumnAudioProcessor::getPresetTag() const
{
    const int i = getPresetIndex();
    if (i >= 0) return presets[(size_t) i].tag;
    return getPresetName().startsWith ("DICE") ? "ROLLED THE DICE" : "EDITED";
}

void LumnAudioProcessor::loadPreset (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    const auto& pr = presets[(size_t) index];
    const auto before = captureValues();
    const auto beforeName = getPresetName();
    if (pr.factoryIndex >= 0)
        applyPresetValues (factoryPresets()[(size_t) pr.factoryIndex].values);
    else if (auto xml = juce::XmlDocument::parse (pr.file))
    {
        Pairs vals;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            vals.emplace_back (e->getStringAttribute ("id").toStdString(), (float) e->getDoubleAttribute ("value"));
        applyPresetValues (vals);
    }
    apvts.state.setProperty ("presetName", pr.name, nullptr);
    pushUndo (before, beforeName);
}

void LumnAudioProcessor::stepPreset (int delta)
{
    if (presets.empty()) return;
    const int n = (int) presets.size();
    int i = getPresetIndex();
    i = i < 0 ? (delta > 0 ? 0 : n - 1) : ((i + delta) % n + n) % n;
    loadPreset (i);
}

juce::String LumnAudioProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = rawName.trim();
    if (name.isEmpty()) return "Give the preset a name first.";
    const auto folder = presetFolder();
    if (! folder.createDirectory()) return "Couldn't create the preset folder " + folder.getFullPathName();
    juce::XmlElement xml ("LumnPreset");
    xml.setAttribute ("name", name);
    const int mood = getActiveMood();
    xml.setAttribute ("tag", mood >= 0 ? "YOUR " + juce::String (moodName (mood)) : juce::String ("YOUR TEXTURE"));
    xml.setAttribute ("version", JucePlugin_VersionString);
    for (const auto& d : paramDefs())
    {
        if (isAction (d.id) || isSession (d.id)) continue;
        auto* e = xml.createNewChildElement ("PARAM");
        e->setAttribute ("id", juce::String (d.id));
        e->setAttribute ("value", (double) p (d.id)->load());
    }
    const auto file = folder.getChildFile (juce::File::createLegalFileName (name) + ".lumnpreset");
    if (! xml.writeTo (file)) return "Couldn't write " + file.getFullPathName();
    refreshUserPresets();
    apvts.state.setProperty ("presetName", name, nullptr);
    return {};
}

void LumnAudioProcessor::dicePreset()
{
    // a random factory preset as a starting point, then the grain knobs nudged and now and then a layer flipped
    const auto before = captureValues();
    const auto beforeName = getPresetName();
    const auto& f = factoryPresets();
    std::vector<int> pool;
    for (int i = 1; i < (int) f.size(); ++i)
        if (juce::String (f[(size_t) i].name) != getPresetName()) pool.push_back (i);
    if (pool.empty()) return;
    const int pick = pool[(size_t) random.nextInt ((int) pool.size())];
    applyPresetValues (f[(size_t) pick].values);
    applyingBulk = true;
    static const char* nudged[] = { "grain_size", "density", "spray", "position", "drift", "reverse", "bloom", "tone", "width" };
    for (auto* id : nudged)
    {
        const auto* d = findDef (id);
        auto* param = apvts.getParameter (id);
        // nudge in the knob's own scale, so a skewed knob moves evenly
        const float norm = juce::jlimit (0.0f, 1.0f, param->getValue() + 0.15f * (random.nextFloat() * 2.0f - 1.0f));
        setParamPlain (id, juce::jlimit (d->min, d->max, param->convertFrom0to1 (norm)));
    }
    if (random.nextFloat() < 0.5f)
    {
        const int k = random.nextInt (kNumLayers);
        setParamPlain (layerId (k), p (layerId (k))->load() > 0.5f ? 0.0f : 1.0f);
    }
    applyingBulk = false;
    apvts.state.setProperty ("presetName", juce::String ("DICE from ") + f[(size_t) pick].name, nullptr);
    pushUndo (before, beforeName);
}

//==============================================================================
void LumnAudioProcessor::applyMood (int m)
{
    const auto before = captureValues();
    const auto beforeName = getPresetName();
    applyingBulk = true;
    for (const auto& [id, val] : moodValues (m))
        if (std::abs (p (id)->load() - val) > 1.0e-6f) setParamPlain (id, val);
    applyingBulk = false;
    pushUndo (before, beforeName);
}

int LumnAudioProcessor::getActiveMood() const
{
    for (int m = 0; m < kNumMoods; ++m)
    {
        bool all = true;
        for (const auto& [id, val] : moodValues (m))
            if (std::abs (p (id)->load() - val) > 0.01f) { all = false; break; }
        if (all) return m;
    }
    return -1;
}

//==============================================================================
// Snapshots: four complete settings you can flip between. The active one follows your edits.
juce::ValueTree LumnAudioProcessor::snapshotTree (int i, bool create)
{
    auto snaps = apvts.state.getChildWithName ("SNAPSHOTS");
    if (! snaps.isValid())
    {
        if (! create) return {};
        snaps = juce::ValueTree ("SNAPSHOTS");
        apvts.state.appendChild (snaps, nullptr);
    }
    for (auto c : snaps) if ((int) c.getProperty ("slot", -1) == i) return c;
    if (! create) return {};
    juce::ValueTree c ("SNAP");
    c.setProperty ("slot", i, nullptr);
    snaps.appendChild (c, nullptr);
    return c;
}

bool LumnAudioProcessor::snapshotHasData (int i) const
{
    return const_cast<LumnAudioProcessor*> (this)->snapshotTree (i, false).isValid();
}

static void storeSnapshot (juce::ValueTree t, int slot, const std::vector<float>& v, const juce::String& presetName)
{
    t.removeAllProperties (nullptr);
    t.setProperty ("slot", slot, nullptr);
    const auto& defs = paramDefs();
    for (size_t i = 0; i < defs.size(); ++i) t.setProperty (juce::Identifier (defs[i].id), v[i], nullptr);
    t.setProperty ("presetName", presetName, nullptr);
}

void LumnAudioProcessor::selectSnapshot (int i)
{
    i = juce::jlimit (0, 3, i);
    const int cur = getActiveSnapshot();
    if (i == cur) return;
    const auto now = captureValues();
    const auto nowName = getPresetName();
    storeSnapshot (snapshotTree (cur, true), cur, now, nowName);
    auto t = snapshotTree (i, false);
    apvts.state.setProperty ("snapshot", i, nullptr);
    if (! t.isValid()) return;   // an empty snapshot starts as a copy of what you have now
    Values v = now;
    const auto& defs = paramDefs();
    for (size_t k = 0; k < defs.size(); ++k)
        if (t.hasProperty (juce::Identifier (defs[k].id))) v[k] = (float) t.getProperty (juce::Identifier (defs[k].id));
    applyValues (v, true);
    apvts.state.setProperty ("presetName", t.getProperty ("presetName", nowName), nullptr);
    pushUndo (now, nowName);
}

void LumnAudioProcessor::copySnapshotTo (int i)
{
    i = juce::jlimit (0, 3, i);
    storeSnapshot (snapshotTree (i, true), i, captureValues(), getPresetName());
}

//==============================================================================
void LumnAudioProcessor::setSample (std::shared_ptr<const SampleData> s)
{
    keepAlive[1] = keepAlive[0];
    keepAlive[0] = engine.getSample();
    engine.setSample (std::move (s));
}

juce::String LumnAudioProcessor::loadSample (const juce::File& file, bool switchToSample)
{
    if (! file.existsAsFile()) return "Couldn't find " + file.getFileName();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr) return "LUMN can't read " + file.getFileName() + ". Try a WAV, AIFF, FLAC or MP3.";
    if (reader->sampleRate <= 0.0 || reader->lengthInSamples < 64) return file.getFileName() + " is empty.";

    const auto len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (kMaxSampleSeconds * reader->sampleRate));
    auto sd = std::make_shared<SampleData>();
    sd->sampleRate = reader->sampleRate;
    sd->name = file.getFileNameWithoutExtension();
    sd->audio.setSize (2, len);
    reader->read (&sd->audio, 0, len, 0, true, true);
    if (reader->numChannels < 2) sd->audio.copyFrom (1, 0, sd->audio, 0, 0, len);

    // gentle level match, so a quiet file still makes a cloud
    const float peak = sd->audio.getMagnitude (0, len);
    if (peak > 1.0e-4f && peak < 0.4f) sd->audio.applyGain (0.4f / peak);

    sd->overview.assign ((size_t) Engine::kOverviewBins, 0.0f);
    const int per = std::max (1, len / Engine::kOverviewBins);
    for (int b = 0; b < Engine::kOverviewBins; ++b)
    {
        const int s0 = b * per;
        if (s0 >= len) break;
        const int n = std::min (per, len - s0);
        sd->overview[(size_t) b] = std::max (sd->audio.getMagnitude (0, s0, n), sd->audio.getMagnitude (1, s0, n));
    }

    if (switchToSample)
    {
        // loading from the screen is one undo step, sound and SOURCE together
        const auto before = currentEntry (true);
        setSample (sd);
        apvts.state.setProperty ("samplePath", file.getFullPathName(), nullptr);
        applyingBulk = true;
        if (p ("source")->load() < 0.5f) setParamPlain ("source", 1.0f);
        applyingBulk = false;
        undoStack.push_back (before);
        if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
        redoStack.clear();
    }
    else
    {
        setSample (sd);
        apvts.state.setProperty ("samplePath", file.getFullPathName(), nullptr);
    }
    return {};
}

void LumnAudioProcessor::clearSample()
{
    if (engine.getSample() == nullptr && ! apvts.state.hasProperty ("samplePath")) return;
    pushSampleUndo();
    setSample (nullptr);
    apvts.state.removeProperty ("samplePath", nullptr);
}

void LumnAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("pluginVersion", JucePlugin_VersionString, nullptr);
    // FREEZE and GO are moments, so a session opens listening and with no rise under way
    for (auto c : state)
        if (c.hasType ("PARAM") && (c.getProperty ("id").toString() == "freeze" || c.getProperty ("id").toString() == "rise_go"))
            c.setProperty ("value", 0.0f, nullptr);
    state.removeChild (state.getChildWithName ("MIDIMAP"), nullptr);
    state.appendChild (midiMapTree(), nullptr);   // your MIDI learn travels with the Live set
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void LumnAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto map = tree.getChildWithName ("MIDIMAP");
            loadMidiMap (map);
            if (map.isValid()) tree.removeChild (map, nullptr);
            apvts.replaceState (tree);
            undoStack.clear(); redoStack.clear();
            const juce::File f (apvts.state.getProperty ("samplePath").toString());
            if (f.existsAsFile()) loadSample (f, false);
            else setSample (nullptr);   // a set saved with no sound (or a cleared one) opens with none
        }
}

juce::AudioProcessorEditor* LumnAudioProcessor::createEditor() { return new LumnAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LumnAudioProcessor(); }
