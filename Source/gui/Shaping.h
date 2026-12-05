#pragma once
// LUMN 0.3 - the panels that shape the sound: the envelope picture, the LFOs and MOD matrix, the macros,
// the instrument's built-in sounds and the drop-down keyboard.
#include "Widgets.h"
#include <juce_audio_utils/juce_audio_utils.h>

class LumnAudioProcessor;

namespace lumn::ui
{
class Display;

/** A picture of ATTACK, DECAY, SUSTAIN and RELEASE, with the loudest note's level beside it. */
class EnvShape final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit EnvShape (LumnAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void update();
private:
    LumnAudioProcessor& proc;
    float a = 0, d = 0, s = 1, r = 0, env = 0;
    bool keys = true;
};

/** One LFO's shape over a cycle, with a dot showing where it is now. */
class LfoScope final : public juce::Component
{
public:
    LfoScope (LumnAudioProcessor& p, int lfo);
    void paint (juce::Graphics&) override;
    void update();
private:
    LumnAudioProcessor& proc;
    const int lfo;
    int shape = 0;
    float level = 0.0f;
};

/** A MOD row's amount: drag left or right from the middle. The pink line shows what the row adds right now. */
class ModAmount final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModAmount (LumnAudioProcessor& p, int row);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void update();
private:
    LumnAudioProcessor& proc;
    const int row;
    const std::string id;
    std::unique_ptr<juce::ParameterAttachment> attach;
    float value = 0.0f, live = 0.0f, startValue = 0.0f;
    bool dragging = false, menuClick = false;
};

/** MOTION: two LFOs and six MOD rows (a source, what it moves, and how much). */
class MotionPanel final : public juce::Component
{
public:
    explicit MotionPanel (LumnAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void update();
    void setTab (int t);
private:
    LumnAudioProcessor& proc;
    juce::TextButton lfoTab { "LFOS" }, modTab { "MOD" };
    int tab = 0;
    std::array<std::unique_ptr<Knob>, kNumLfos> rate;
    std::array<std::unique_ptr<ChoiceBox>, kNumLfos> shape, sync;
    std::array<std::unique_ptr<LfoScope>, kNumLfos> scope;
    std::array<std::unique_ptr<ChoiceBox>, kNumMods> src, dst;
    std::array<std::unique_ptr<ModAmount>, kNumMods> amt;
    std::array<int, kNumLfos> shownSync {};
};

/** MACROS: four knobs, each turning up to eight knobs. Right-click a knob anywhere to put it on a macro. */
class MacroPanel final : public juce::Component
{
public:
    explicit MacroPanel (LumnAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void update();
private:
    LumnAudioProcessor& proc;
    std::array<std::unique_ptr<Knob>, kNumMacros> knobs;
    std::array<int, kNumMacros> counts {};
    int serial = -1;
};

/** The instrument's SOUNDS: the built-in sounds, or a file of your own. Sits where FREEZE sits in the effect. */
class SoundsPanel final : public juce::Component
{
public:
    SoundsPanel (LumnAudioProcessor& p, Display& d);
    void paint (juce::Graphics&) override;
    void resized() override;
    void update();
private:
    LumnAudioProcessor& proc;
    Display& display;
    juce::OwnedArray<juce::TextButton> builtins;
    juce::TextButton fileBtn { "YOUR OWN FILE..." };
    int shown = -2;
    juce::String shownName;
};

/** The drop-down keyboard: click or drag across it to play LUMN without a controller. */
class KeyboardPanel final : public juce::Component
{
public:
    explicit KeyboardPanel (LumnAudioProcessor& p);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    juce::MidiKeyboardComponent keys;
};
} // namespace lumn::ui
