#pragma once
#include <array>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "dsp/Engine.h"
#include "ParamDefs.h"

class LumnAudioProcessor final : public juce::AudioProcessor,
                                 private juce::AudioProcessorParameter::Listener
{
public:
    LumnAudioProcessor();
    ~LumnAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    lumn::Engine& getEngine() { return engine; }

    float getPlain (const std::string& id) const { return paramMap.at (id)->load(); }
    /** Sets a parameter as one complete move (the host sees it, undo records it). */
    void setParamPlain (const juce::String& id, float plain);

    // ---- presets
    struct PresetInfo { juce::String name, category, tag; int factoryIndex = -1; juce::File file; };
    const std::vector<PresetInfo>& getPresets() const { return presets; }
    void refreshUserPresets();
    void loadPreset (int index);
    void stepPreset (int delta);
    /** Saves the current settings as your own preset. Returns an empty string, or what went wrong. */
    juce::String saveUserPreset (const juce::String& name);
    void dicePreset();
    juce::String getPresetName() const { return apvts.state.getProperty ("presetName", "Init").toString(); }
    juce::String getPresetTag() const;
    int getPresetIndex() const;
    static juce::File presetFolder();

    // ---- moods: one tap sets the cloud for a job, as one undo step
    void applyMood (int m);
    /** The mood whose settings match what you have now, or -1. */
    int getActiveMood() const;

    // ---- snapshots A to D
    int getActiveSnapshot() const { return juce::jlimit (0, 3, (int) apvts.state.getProperty ("snapshot", 0)); }
    bool snapshotHasData (int i) const;
    void selectSnapshot (int i);
    void copySnapshotTo (int i);

    // ---- undo and redo
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    void undo();
    void redo();

    // ---- SAMPLE mode
    /** Loads a sound file for SAMPLE mode and switches to it. Returns an empty string, or what went wrong. */
    juce::String loadSample (const juce::File& file, bool switchToSample = true);
    /** Unloads SAMPLE mode's sound, so SAMPLE goes quiet. One undo step; the set saves it cleared. */
    void clearSample();
    bool hasSample() const { return engine.getSample() != nullptr; }
    juce::String getSampleName() const { auto s = engine.getSample(); return s ? s->name : juce::String(); }
    juce::AudioFormatManager& getFormats() { return formats; }

    // ---- screen settings, saved with the session but never automated
    bool getLatch() const { return (bool) apvts.state.getProperty ("uiLatch", true); }
    void setLatch (bool b) { apvts.state.setProperty ("uiLatch", b, nullptr); }
    int getView() const { return juce::jlimit (0, 1, (int) apvts.state.getProperty ("uiView", 0)); }
    void setView (int v) { apvts.state.setProperty ("uiView", juce::jlimit (0, 1, v), nullptr); }

    lumn::EngineParams readParams() const;

    // ---- MIDI learn: press MIDI and touch a control, or right-click one, then move a knob, fader or button on your controller
    void setLearning (bool on);
    bool isLearning() const { return learning.load(); }
    /** Arms one control for MIDI learn (from its right-click menu). */
    void learnFor (const std::string& id);
    void cancelLearn() { learnParam.store (-1); }
    void forgetMidi (const std::string& id);
    void clearMidiMap();
    /** The parameter waiting for a CC, or empty. */
    std::string learningParam() const;
    /** "CC 21" (with the channel when it isn't 1), or empty when nothing drives it. */
    juce::String midiLabel (const std::string& id) const;
    /** Goes up by one each time a CC is learned, so the screen can say so. */
    int learnCount() const { return learnSerial.load(); }
    std::string lastLearned() const;
    bool hasMidiMap() const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    using Values = std::vector<float>;   // every parameter's plain value, in paramDefs() order
    using Pairs = std::vector<std::pair<std::string, float>>;
    Values captureValues() const;
    void applyValues (const Values& v, bool keepSession);
    void applyPresetValues (const Pairs& v);
    void pushUndo (Values before, juce::String beforeName = {});
    juce::ValueTree snapshotTree (int i, bool create);
    void setSample (std::shared_ptr<const lumn::SampleData> s);

    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int index, bool starting) override;

    lumn::Engine engine;
    juce::AudioFormatManager formats;
    std::unordered_map<std::string, std::atomic<float>*> paramMap;
    std::atomic<float>* p (const std::string& id) const { return paramMap.at (id); }

    std::vector<PresetInfo> presets;
    struct UndoEntry
    {
        Values values; juce::String name;
        bool withSample = false;                         // a step that loaded or cleared a sound brings that sound back too
        std::shared_ptr<const lumn::SampleData> sample;
        juce::String samplePath;
    };
    void restore (const UndoEntry& e);
    UndoEntry currentEntry (bool withSample) const;
    void pushSampleUndo();
    std::vector<UndoEntry> undoStack, redoStack;
    Values gestureStart;
    int gestureDepth = 0;
    bool applyingBulk = false;
    juce::Random random;
    std::shared_ptr<const lumn::SampleData> keepAlive[2];   // so a replaced sample is never freed on the audio thread

    void handleMidiLearn (const juce::MidiBuffer&);
    juce::ValueTree midiMapTree() const;
    void loadMidiMap (const juce::ValueTree&);
    std::vector<juce::RangedAudioParameter*> rangedParams;   // in paramDefs() order
    static constexpr int numCcSlots = 16 * 128;               // channel x controller, holding a parameter index or -1
    std::array<std::atomic<int>, numCcSlots> ccMap;
    std::atomic<int> learnParam { -1 }, lastLearnedParam { -1 }, learnSerial { 0 };
    std::atomic<bool> learning { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumnAudioProcessor)
};
