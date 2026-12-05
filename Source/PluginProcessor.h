#pragma once
#include <array>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "dsp/Engine.h"
#include "dsp/Builtins.h"
#include "ParamDefs.h"
#include "TakeRecorder.h"

class LumnAudioProcessor final : public juce::AudioProcessor,
                                 private juce::AudioProcessorParameter::Listener,
                                 private juce::Timer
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
    int getEngineMode() const { return (int) std::lround (getPlain ("engine")); }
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

    // ---- the sound LUMN plays: a built-in or a file of your own
    /** Loads a sound file of your own. One undo step (unless asUndoStep is false). Returns an empty string, or what went wrong. */
    juce::String loadSample (const juce::File& file, bool asUndoStep = true);
    /** Unloads the sound, so LUMN goes quiet. One undo step; the set saves it cleared. */
    void clearSample();
    /** The note the sound plays as it is (PAD tunes from it): found by itself for a file, or set with the ROOT nudge. */
    float getRootNote() const;
    bool isRootAuto() const { return rootOverride.load() < 0.0f; }
    /** Sets the root by hand (rounded to a note), or back to AUTO with a negative value. */
    void setRootNote (float note);
    bool hasSample() const { return engine.getSample() != nullptr; }
    juce::String getSampleName() const { auto s = engine.getSample(); return s ? s->name : juce::String(); }
    juce::AudioFormatManager& getFormats() { return formats; }

    // ---- screen settings, saved with the session but never automated
    bool getLatch() const { return (bool) apvts.state.getProperty ("uiLatch", true); }
    void setLatch (bool b) { apvts.state.setProperty ("uiLatch", b, nullptr); }
    int getView() const { return juce::jlimit (0, 1, (int) apvts.state.getProperty ("uiView", 0)); }
    void setView (int v) { apvts.state.setProperty ("uiView", juce::jlimit (0, 1, v), nullptr); }
    /** SIMPLE (0) or FULL (1). */
    int getPage() const { return juce::jlimit (0, 1, (int) apvts.state.getProperty ("uiPage", 0)); }
    void setPage (int v) { apvts.state.setProperty ("uiPage", juce::jlimit (0, 1, v), nullptr); }
    bool getKeyboardOpen() const { return (bool) apvts.state.getProperty ("uiKeyboard", false); }
    void setKeyboardOpen (bool b) { apvts.state.setProperty ("uiKeyboard", b, nullptr); }
    int getMotionTab() const { return juce::jlimit (0, 1, (int) apvts.state.getProperty ("uiMotion", 0)); }
    void setMotionTab (int t) { apvts.state.setProperty ("uiMotion", juce::jlimit (0, 1, t), nullptr); }

    // ---- built-in sounds (made in code, see dsp/Builtins.h)
    /** Plays built-in sound i. One undo step, like loading a file. */
    void selectBuiltin (int i);
    /** The built-in that is loaded, or -1 for a file or nothing. */
    int getBuiltin() const { return apvts.state.hasProperty ("builtin") ? (int) apvts.state.getProperty ("builtin") : -1; }
    /** The group of the sound playing (0 PADS .. 5 PULSES), or -1 for your own file. */
    int getSoundGroup() const { const int b = getBuiltin(); return b >= 0 ? lumn::builtinGroup (b) : -1; }

    // ---- the drop-down keyboard: its notes reach LUMN as if they came from your MIDI keys
    juce::MidiKeyboardState& getKeyboardState() { return keyboardState; }

    // ---- DRAG: what you last played, as a WAV for the DAW
    lumn::TakeRecorder& getTakes() { return takes; }
    /** Writes the last take as a 24-bit WAV into the bounce folder and returns it (or an invalid File and the reason). */
    juce::File writeTake (juce::String& error);
    static juce::File bounceFolder();

    // ---- playing live, so the host records it as automation
    /** Moves a parameter the way a hand on a controller does: the host sees a touch (begin, move, end), so Live,
        Logic and Reason write it as automation while you record. Message thread only. */
    void touchParam (const std::string& id, float value01);
    /** Ends every open touch (the host stops writing). */
    void releaseTouches();

    // ---- MACROS: four knobs, each turning up to eight knobs by its own depth
    struct MacroTarget { std::string id; float depth; int slot; };
    static bool canAssignToMacro (const std::string& id);
    std::vector<MacroTarget> macroTargets (int macro) const;
    /** Which macro moves this knob, or -1. */
    int macroOf (const std::string& id) const;
    bool assignMacro (int macro, const std::string& id, float depth = 0.5f);
    void unassignMacro (const std::string& id);
    void setMacroDepth (int macro, int slot, float depth);
    void resetMacros();
    /** Goes up each time an assignment changes, so the screen redraws. */
    int macroSerial() const { return macroChanges.load(); }
    /** A knob's value with the macros added, as the sound hears it (plain units). */
    float modulatedPlain (const std::string& id) const;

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
    static BusesProperties makeBuses();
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
    void timerCallback() override;
    void beginTouch (int index);
    void endTouch (int index);
    void pushLiveMove (int index, float value);
    juce::ValueTree macroTree() const;
    void loadMacroTree (const juce::ValueTree&);
    void setBuiltinNow (int i);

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
        int builtin = -1;
        float root = -1.0f;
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

    // playing live: moves made from MIDI are replayed on the message thread as proper touches
    struct LiveMove { int index; float value; };
    juce::AbstractFifo liveFifo { 1024 };
    std::array<LiveMove, 1024> liveMoves {};
    std::vector<char> touchOpen;
    std::vector<juce::uint32> lastTouch;
    bool inLiveTouch = false;             // the touch comes from playing, so it doesn't fill undo

    // macros
    static constexpr int kMaxParams = 160;
    struct MacroSlot { std::atomic<int> param { -1 }; std::atomic<float> depth { 0.0f }; };
    std::array<std::array<MacroSlot, lumn::kMacroSlots>, lumn::kNumMacros> macros;
    std::array<int, lumn::kNumMacros> macroParamIndex {};
    std::atomic<int> macroChanges { 0 };
    std::atomic<float> rootOverride { -1.0f };   // -1: the sound's own root
    std::vector<std::atomic<float>*> rawByIndex;   // in paramDefs() order

    juce::MidiKeyboardState keyboardState;
    juce::AudioBuffer<float> monoScratch;
    lumn::TakeRecorder takes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumnAudioProcessor)
};
