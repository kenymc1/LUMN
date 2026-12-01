#pragma once
#include "Widgets.h"

class LumnAudioProcessor;

namespace lumn::ui
{
/** The big round HOLD button. With LATCH on, a tap freezes and the next tap lets go; with LATCH off it holds only while pressed. */
class FreezePad final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit FreezePad (LumnAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    bool hitTest (int x, int y) override;
    void update();
private:
    void set (bool on);
    LumnAudioProcessor& proc;
    juce::TextButton latch { "LATCH" };
    std::unique_ptr<juce::ParameterAttachment> attach;
    bool on = false, holding = false, shownLatch = true;
};

/** A MOOD card: one tap sets the cloud for a job. */
class MoodCard final : public juce::Component, public juce::SettableTooltipClient
{
public:
    MoodCard (LumnAudioProcessor& p, int mood);
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void setActive (bool a) { if (a != active) { active = a; repaint(); } }
private:
    LumnAudioProcessor& proc;
    const int mood;
    bool active = false;
};

/** GO: starts a rise on the next bar. Pressing it again stops the rise. */
class GoButton final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit GoButton (LumnAudioProcessor& p);
    ~GoButton() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    bool hitTest (int x, int y) override;
    void update (int state, float progress);
private:
    void timerCallback() override;
    void release();
    LumnAudioProcessor& proc;
    int state = 0;
    float progress = 0.0f, pulse = 0.0f;
    bool down = false, waitingToRelease = false;
    double pressedAt = 0.0;
};

/** The rise's curve, with a dot riding it while a rise is under way. */
class RiseCurve final : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void update (int state, float progress);
private:
    int state = 0;
    float progress = 0.0f;
};

/** The MOOD row: four cards, how many bars the rise takes, its curve and GO. */
class MoodRow final : public juce::Component
{
public:
    explicit MoodRow (LumnAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void update();
private:
    LumnAudioProcessor& proc;
    std::array<std::unique_ptr<MoodCard>, kNumMoods> cards;
    ChoiceChips riseBars;
    RiseCurve curve;
    GoButton go;
};
} // namespace lumn::ui
