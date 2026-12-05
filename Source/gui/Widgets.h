#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "LumnLookAndFeel.h"

namespace lumn::ui
{
using APVTS = juce::AudioProcessorValueTreeState;
const ParamDef& def (const std::string& id);

/** The right-click menu every control shares: MIDI Learn, Forget MIDI, Cancel, Assign to Macro. */
void showMidiMenu (juce::Component& from, const std::string& paramId);
/** True for a right-click (or ctrl-click on a Mac), which opens the MIDI menu instead of moving the control. */
inline bool isMenuClick (const juce::MouseEvent& e) { return e.mods.isPopupMenu(); }
/** Marks a component as the on-screen home of a parameter, so MIDI learn can outline it. */
inline void markLearnable (juce::Component& c, const std::string& paramId) { c.getProperties().set ("learnId", juce::String (paramId)); }

/** A slider whose right-click opens the MIDI menu. */
class LearnSlider : public juce::Slider
{
public:
    std::string learnId;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (! menuClick) juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override;
private:
    bool menuClick = false;
};

/** A button whose right-click opens the MIDI menu for its parameter. */
class LearnButton : public juce::TextButton
{
public:
    LearnButton (const juce::String& label, std::string paramId) : juce::TextButton (label), learnId (std::move (paramId)) {}
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (! menuClick) juce::TextButton::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override;
    const std::string learnId;
private:
    bool menuClick = false;
};

/** A rotary knob bound to one parameter: title above, value below. */
class Knob : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    Knob (APVTS& s, const std::string& paramId, juce::String title = {});
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    /** Text under the knob; defaults to the parameter's own text. */
    std::function<juce::String (float plain)> format;
    float titleSize = 8.0f, valueSize = 9.5f;
    int titleH = 12, valueH = 14;
    bool showTitle = true, showValue = true, brightValue = false;
    juce::Colour titleColour = col::label;
    LearnSlider slider;
    const std::string id;
private:
    juce::String title;
    juce::RangedAudioParameter* param;
    APVTS& state;
    std::unique_ptr<APVTS::SliderAttachment> attach;
    void timerCallback() override;
    int shownMacro = -1;
    float shownMod = -1.0f;
};

/** A switch bound to an on/off parameter. */
class ParamToggle final : public LearnButton
{
public:
    ParamToggle (APVTS& s, const std::string& paramId, juce::String text);
    const std::string id;
private:
    std::unique_ptr<APVTS::ButtonAttachment> attach;
};

/** A row of chips that picks one of a parameter's choices. */
class ChoiceChips final : public juce::Component
{
public:
    ChoiceChips (APVTS& s, const std::string& paramId, juce::StringArray labels = {}, bool vertical = false);
    void resized() override;
    int gap = 4;
    bool vertical = false;
    void setFontSize (float f) { for (auto* b : buttons) b->getProperties().set ("fontSize", f); }
    juce::OwnedArray<juce::TextButton> buttons;
private:
    void update (float v);
    std::unique_ptr<juce::ParameterAttachment> attach;
};

/** A drop-down box: shows the current choice and opens a menu of all of them. */
class ChoiceBox final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceBox (APVTS& s, const std::string& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    std::function<juce::String (int)> format;
    int value() const { return current; }
    float fontSize = 8.5f;
    const std::string id;
private:
    int current = 0;
    std::unique_ptr<juce::ParameterAttachment> attach;
};

/** Makes a TextButton look like a chip in the LUMN style. */
void styleChip (juce::Button& b, float fontSize = 0.0f, bool dark = true);
} // namespace lumn::ui
