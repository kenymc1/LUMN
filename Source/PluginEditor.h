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

/** LUMN's window. Everything sits on a 1000-wide board that scales with the window:
    806 high in SIMPLE, 922 in FULL, and 96 more with the keyboard open. */
class LumnAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LumnAudioProcessorEditor (LumnAudioProcessor&);
    ~LumnAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designW = 1000, simpleH = 806, fullH = 922, keyboardH = 96;
    int pageH() const { return page == 0 ? simpleH : fullH; }
    int boardH() const { return pageH() + (proc.getKeyboardOpen() ? keyboardH : 0); }

    /** For the preview tool. */
    void setView (int v) { display.setView (v); }
    void setMotionTab (int t) { motion.setTab (t); }
    void setKeyboardOpen (bool b);
    void setPage (int p);
    /** For the tests: the COLOR swatches. */
    juce::Component& getThemePicker() { return themePicker; }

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

    /** COLOR: a swatch for each theme, bottom left. A click changes every LUMN window. */
    class ThemePicker final : public juce::Component, public juce::TooltipClient
    {
    public:
        ThemePicker() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        juce::String getTooltip() override;
        /** The swatch at p, or -1. */
        int hit (juce::Point<float> p) const;
        static constexpr float swatchX0 = 52.0f, swatchStep = 20.0f, swatchR = 7.0f;
    private:
        int hover = -1;
    };

    void paintBoard (juce::Graphics&);
    void applyThemeChange();
    void paintLogo (juce::Graphics&);
    static float drawWordmark (juce::Graphics&, float left, float top);
    static lumn::ui::AboutInfo makeAboutInfo();
    void timerCallback() override;
    juce::String hoverText() const;
    void fitWindow (bool keepWidth);
    void layout();
    int fxTop() const { return page == 0 ? 584 : 682; }

    LumnAudioProcessor& proc;
    lumn::ui::LumnLookAndFeel lnf;
    Board board { *this };
    int page = 0;

    // header
    lumn::ui::ChoiceChips engine;
    lumn::ui::Knob voices, output;
    lumn::ui::PresetBar presetBar;
    lumn::ui::Display display;
    juce::TextButton simpleBtn { "SIMPLE" }, fullBtn { "FULL" };
    lumn::ui::SoundChips sounds;

    // SIMPLE
    lumn::ui::SimplePanel simple;
    lumn::ui::Knob sAttack, sRelease, sGlide;
    lumn::ui::ChoiceChips sKeys;

    // FULL: SOUND
    lumn::ui::SoundBox soundBox;
    juce::TextButton ownFile { "YOUR OWN FILE..." };
    lumn::ui::RootPicker root;
    // TONE and PAD
    lumn::ui::Knob position, scan, formant, grain, padSpeed, padSize, padJitter, layersAmt;
    lumn::ui::ChoiceChips scanRate;
    std::array<std::unique_ptr<lumn::ui::ParamToggle>, lumn::kNumOctaves> octaves;
    // VOICES
    lumn::ui::Knob unison, detune, drift, glide;
    lumn::ui::ChoiceChips keysMode;
    // GRIT
    lumn::ui::Knob fm, chaos, noise;
    lumn::ui::ChoiceChips fmRatio;
    // ENVELOPE
    lumn::ui::EnvShape envShape;
    lumn::ui::Knob attack, decay, sustain, release;
    lumn::ui::ParamToggle mpe;
    lumn::ui::ChoiceBox bendRange;
    // FILTER
    lumn::ui::ChoiceChips filterType;
    lumn::ui::Knob fCutoff, fRes, fEnv;
    lumn::ui::MotionPanel motion;
    lumn::ui::MacroPanel macros;

    // FX, the same in both views
    std::array<std::unique_ptr<lumn::ui::Knob>, 8> fx;
    lumn::ui::ChoiceBox delayTime;
    juce::TextButton learnBtn { "MIDI LEARN" };

    lumn::ui::DragOut dragOut;
    juce::TextButton keyboardBtn { "KEYBOARD" };
    lumn::ui::KeyboardPanel keyboard;
    LearnOverlay overlay { *this };
    ThemePicker themePicker;
    int seenThemeChanges = 0;
    lumn::ui::LogoHotspot logoHotspot;
    lumn::ui::AboutSplash about;

    std::vector<juce::Component*> simpleOnly, fullOnly, toneOnly, padOnly;
    juce::String info, tempoText;
    bool tempoSync = false;
    int shownEngine = -1, shownFilter = -1;
    bool learning = false;
    std::string learnTarget;
    juce::String shownMap;
    int seenLearn = 0;
    juce::uint32 learnedUntil = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumnAudioProcessorEditor)
};
