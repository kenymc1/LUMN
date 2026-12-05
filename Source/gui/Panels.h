#pragma once
// LUMN 0.4 - the instrument's own panels: the SIMPLE knobs, the sound chips, the SOUND panel and the ENGINE switch.
#include "Widgets.h"

class LumnAudioProcessor;

namespace lumn::ui
{
class Display;

/** Each SIMPLE knob's own colour. */
juce::Colour simpleColour (int knob);
/** Each sound group's colour. */
juce::Colour groupColour (int group);

/** A big SIMPLE knob: its name in colour, what it does, the value, and the controls it DRIVES in this engine. */
class SimpleKnob final : public juce::Component
{
public:
    SimpleKnob (LumnAudioProcessor& p, int knob);
    void paint (juce::Graphics&) override;
    void resized() override;
    void update();
private:
    LumnAudioProcessor& proc;
    const int index;
    Knob knob;
    int shownEngine = -1;
    juce::StringArray drives;
};

/** The SIMPLE page: five big knobs side by side. */
class SimplePanel final : public juce::Component
{
public:
    explicit SimplePanel (LumnAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void update();
private:
    std::array<std::unique_ptr<SimpleKnob>, kNumSimple> knobs;
};

/** SOUNDS: the six groups, each a chip that opens its sounds and presets, and YOUR OWN for a file of your own. */
class SoundChips final : public juce::Component
{
public:
    SoundChips (LumnAudioProcessor& p, Display& d);
    void resized() override;
    void update();
private:
    void showGroup (int g);
    LumnAudioProcessor& proc;
    Display& display;
    juce::OwnedArray<juce::TextButton> groups;
    juce::TextButton own { "+  YOUR OWN" };
    int shownGroup = -2;
    bool shownOwn = false;
};

/** A sound picker: shows the sound playing and opens every built-in, grouped, or your own file. */
class SoundBox final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SoundBox (LumnAudioProcessor& p, Display& d);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void update();
private:
    LumnAudioProcessor& proc;
    Display& display;
    juce::String shown;
    int group = -1;
};

/** ROOT: the note the sound is in. AUTO finds it from the sound; the arrows move it a semitone if it guessed wrong. */
class RootPicker final : public juce::Component
{
public:
    explicit RootPicker (LumnAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void update();
private:
    LumnAudioProcessor& proc;
    juce::TextButton autoBtn { "AUTO" }, down { "<" }, up { ">" };
    juce::String shown;
};
} // namespace lumn::ui
