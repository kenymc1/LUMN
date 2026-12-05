#pragma once
#include "PluginProcessor.h"
#include "gui/LumnLookAndFeel.h"
#include "gui/Widgets.h"
#include "gui/Display.h"
#include "gui/Panels.h"
#include "gui/PresetBar.h"
#include "gui/AboutSplash.h"
#include "gui/Shaping.h"
#include "gui/DragOut.h"

/** LUMN's window. Everything sits on a 1000 x 880 board (976 with the keyboard open) that scales with the window. */
class LumnAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LumnAudioProcessorEditor (LumnAudioProcessor&);
    ~LumnAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designW = 1000, designH = 880, keyboardH = 96;
    int boardH() const { return designH + (proc.getKeyboardOpen() ? keyboardH : 0); }

    /** For the preview tool. */
    void setView (int v) { display.setView (v); }
    void setMotionTab (int t) { motion.setTab (t); }
    void setKeyboardOpen (bool b);

private:
    class Board final : public juce::Component
    {
    public:
        explicit Board (LumnAudioProcessorEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintBoard (g); }
        LumnAudioProcessorEditor& ed;
    };

    /** MIDI learn: outlines every control while MIDI is on, with its CC, and marks the one waiting for a knob. */
    class LearnOverlay final : public juce::Component
    {
    public:
        explicit LearnOverlay (LumnAudioProcessorEditor& e) : ed (e) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
        LumnAudioProcessorEditor& ed;
    };

    void paintBoard (juce::Graphics&);
    void paintLogo (juce::Graphics&);
    static float drawWordmark (juce::Graphics&, float left, float top);
    static lumn::ui::AboutInfo makeAboutInfo();
    void timerCallback() override;
    juce::String hoverText() const;
    void fitWindow (bool keepWidth);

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
    lumn::ui::Knob pitch, drift, reverse;
    std::array<std::unique_ptr<lumn::ui::ParamToggle>, lumn::kNumLayers> layers;
    lumn::ui::ChoiceBox snap;
    lumn::ui::ParamToggle keys;
    // FREEZE and MASTER
    lumn::ui::FreezePad freeze;
    lumn::ui::Knob mix, tone, bloom, width;
    lumn::ui::MoodRow moods;
    // PLAY, ENVELOPE, FILTER, MOTION and MACROS (0.3)
    lumn::ui::ChoiceChips playMode;
    lumn::ui::Knob speed, loopLen;
    lumn::ui::EnvShape envShape;
    lumn::ui::Knob attack, decay, sustain, release;
    lumn::ui::ParamToggle mpe;
    lumn::ui::ChoiceBox bendRange;
    lumn::ui::ChoiceChips filterType;
    lumn::ui::Knob cutoff, resonance;
    lumn::ui::MotionPanel motion;
    lumn::ui::MacroPanel macros;
    lumn::ui::DragOut dragOut;
    juce::TextButton keyboardBtn { "KEYBOARD" };
    lumn::ui::KeyboardPanel keyboard;
    std::unique_ptr<lumn::ui::SoundsPanel> sounds;   // the instrument only
    LearnOverlay overlay { *this };
    lumn::ui::LogoHotspot logoHotspot;
    lumn::ui::AboutSplash about;

    juce::String info, tempoText;
    bool tempoSync = false, inSample = false, inKeys = true;   // inKeys starts true so the first tick dims the envelope
    int shownMode = -1, shownFilter = -1;
    float inLevel = 0.0f, outLevel = 0.0f;
    bool learning = false;
    std::string learnTarget;
    juce::String shownMap;
    int seenLearn = 0;
    juce::uint32 learnedUntil = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumnAudioProcessorEditor)
};
