#pragma once
#include "PluginProcessor.h"
#include "gui/LumnLookAndFeel.h"
#include "gui/Widgets.h"
#include "gui/Display.h"
#include "gui/Panels.h"
#include "gui/PresetBar.h"

/** LUMN's window. Everything sits on a 1000 x 700 board that scales with the window. */
class LumnAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LumnAudioProcessorEditor (LumnAudioProcessor&);
    ~LumnAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designW = 1000, designH = 700;

    /** For the preview tool. */
    void setView (int v) { display.setView (v); }

private:
    class Board final : public juce::Component
    {
    public:
        explicit Board (LumnAudioProcessorEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintBoard (g); }
        LumnAudioProcessorEditor& ed;
    };

    void paintBoard (juce::Graphics&);
    void paintLogo (juce::Graphics&);
    void timerCallback() override;
    juce::String hoverText() const;

    LumnAudioProcessor& proc;
    lumn::ui::LumnLookAndFeel lnf;
    Board board { *this };
    lumn::ui::ChoiceChips source;
    lumn::ui::Knob input, output;
    lumn::ui::PresetBar presetBar;
    lumn::ui::Display display;
    // GRAIN
    lumn::ui::Knob size, density, spray, position;
    lumn::ui::ChoiceChips shape, scan;
    // PITCH
    lumn::ui::Knob pitch, drift, reverse, release;
    std::array<std::unique_ptr<lumn::ui::ParamToggle>, lumn::kNumLayers> layers;
    lumn::ui::ChoiceBox snap;
    lumn::ui::ParamToggle keys;
    // FREEZE and MASTER
    lumn::ui::FreezePad freeze;
    lumn::ui::Knob mix, tone, bloom, width;
    lumn::ui::MoodRow moods;

    juce::String info, tempoText;
    bool tempoSync = false, inSample = false, inKeys = true;   // inKeys starts true so the first tick dims RELEASE
    float inLevel = 0.0f, outLevel = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumnAudioProcessorEditor)
};
