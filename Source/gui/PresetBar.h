#pragma once
#include "Widgets.h"

class LumnAudioProcessor;

namespace lumn::ui
{
/** The preset bar: step through presets, pick one from the list, SAVE, DICE, snapshots A to D, COPY, UNDO and REDO. */
class PresetBar final : public juce::Component
{
public:
    explicit PresetBar (LumnAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    void refresh();
private:
    class NameBox final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit NameBox (PresetBar& b) : bar (b) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override { bar.showMenu(); }
        PresetBar& bar;
    };
    void showMenu();
    void save();
    void copyMenu();
    void midiMenu();

    LumnAudioProcessor& proc;
    juce::TextButton prev, next,
                     saveButton { "SAVE" }, dice { "DICE" }, copy { "COPY" }, undo { "UNDO" }, redo { "REDO" };
    /** MIDI: a click turns MIDI learn on and off, a right-click opens its menu. */
    struct MidiButton final : juce::TextButton
    {
        MidiButton() : juce::TextButton ("MIDI") {}
        std::function<void()> onMenu;
        void mouseDown (const juce::MouseEvent& e) override { menu = isMenuClick (e); if (menu) { if (onMenu) onMenu(); return; } juce::TextButton::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! menu) juce::TextButton::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (menu) { menu = false; return; } juce::TextButton::mouseUp (e); }
        bool menu = false;
    } midi;
    std::array<juce::TextButton, 4> snaps;
    NameBox name { *this };
    juce::String shownName, shownTag, shownCat;
    int shownSnap = -1, shownData = -1;
    std::unique_ptr<juce::AlertWindow> saveWindow;
};
} // namespace lumn::ui
