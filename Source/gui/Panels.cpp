#include "Panels.h"
#include "../PluginProcessor.h"

namespace lumn::ui
{
namespace
{
const juce::Point<float> padCentre (76.0f, 98.0f);
constexpr float padR = 46.0f;
}

// ============================================================================ FreezePad
FreezePad::FreezePad (LumnAudioProcessor& p) : proc (p)
{
    attach = std::make_unique<juce::ParameterAttachment> (*p.apvts.getParameter ("freeze"), [this] (float v) { on = v > 0.5f; repaint(); });
    attach->sendInitialUpdate();
    setTooltip (def ("freeze").tip + " With LATCH off, it holds only while you press.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    styleChip (latch, 9.0f, false);
    latch.setClickingTogglesState (false);
    latch.setTooltip ("LATCH: on, a tap on HOLD freezes and the next tap lets go. Off, HOLD freezes only while you press it.");
    latch.onClick = [this] { proc.setLatch (! proc.getLatch()); update(); };
    addAndMakeVisible (latch);
    markLearnable (*this, "freeze");
    update();
}

void FreezePad::resized() { latch.setBounds (26, 186, 100, 18); }

bool FreezePad::hitTest (int x, int y)
{
    return latch.getBounds().contains (x, y) || padCentre.getDistanceFrom ({ (float) x, (float) y }) < padR + 6.0f;
}

void FreezePad::set (bool v)
{
    // a touch the host can record: it stays open while HOLD is on, so the whole hold is written as automation
    proc.touchParam ("freeze", v ? 1.0f : 0.0f);
}

void FreezePad::mouseDown (const juce::MouseEvent& e)
{
    if (isMenuClick (e)) { showMidiMenu (*this, "freeze"); return; }
    if (proc.getLatch()) set (! on);
    else { holding = true; set (true); }
}

void FreezePad::mouseUp (const juce::MouseEvent&)
{
    if (holding) { holding = false; set (false); }
}

void FreezePad::update()
{
    const bool l = proc.getLatch();
    if (l != shownLatch || latch.getToggleState() != l)
    {
        shownLatch = l;
        latch.setToggleState (l, juce::dontSendNotification);
    }
}

void FreezePad::paint (juce::Graphics& g)
{
    const auto c = padCentre;
    // soft rings around the pad
    for (int i = 3; i >= 1; --i)
    {
        const float rr = padR + (float) i * 4.0f;
        g.setColour ((on ? col::acc : col::muted).withAlpha (on ? 0.07f : 0.035f));
        g.fillEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f);
    }
    const auto disc = juce::Rectangle<float> (c.x - padR, c.y - padR, padR * 2.0f, padR * 2.0f);
    if (on)
    {
        juce::ColourGradient gr (col::pink, c.x, disc.getY(), col::blue, c.x, disc.getBottom(), false);
        gr.addColour (0.5, col::teal);
        g.setGradientFill (gr);
    }
    else
    {
        juce::ColourGradient gr (juce::Colours::white, c.x, disc.getY(), juce::Colour (234, 236, 246), c.x, disc.getBottom(), false);
        g.setGradientFill (gr);
    }
    g.fillEllipse (disc);
    g.setColour (on ? juce::Colours::white.withAlpha (0.6f) : (isMouseOver() ? col::hi : col::edge));
    g.drawEllipse (disc.reduced (0.5f), 1.2f);

    // a snowflake-like star
    const auto ink = on ? juce::Colours::white : col::lo;
    juce::Path star;
    for (int k = 0; k < 3; ++k)
    {
        const float a = juce::MathConstants<float>::pi * (float) k / 3.0f + juce::MathConstants<float>::halfPi;
        star.startNewSubPath (c.x + std::cos (a) * 15.0f, c.y - 8.0f + std::sin (a) * 15.0f);
        star.lineTo (c.x - std::cos (a) * 15.0f, c.y - 8.0f - std::sin (a) * 15.0f);
    }
    g.setColour (ink);
    g.strokePath (star, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    text (g, c.x, c.y + 14.0f, on ? "HOLDING" : "HOLD", ink, 9.5f, W::extraBold, 0, 2.4f);

    g.setColour (col::muted);
    g.setFont (LnF::inter (W::regular, 8.0f));
    g.drawFittedText ("Catches what is playing\nand keeps it ringing.", juce::Rectangle<int> (0, 152, getWidth(), 28), juce::Justification::centred, 2);
}

// ============================================================================ MoodCard
MoodCard::MoodCard (LumnAudioProcessor& p, int m) : proc (p), mood (m)
{
    static const char* tips[] = {
        "PAD: long, soft grains held in a warm space, with an octave underneath.",
        "RISE: shorter grains that scan with your tempo and climb an octave. Press GO for the build.",
        "ATMOS: wide, scattered grains, some backwards, drifting through a big space.",
        "SHIMMER: octaves and fifths on top, bright and blooming." };
    setTooltip (juce::String ("MOOD ") + tips[m] + " One tap sets the cloud, the rest of your settings stay.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void MoodCard::mouseUp (const juce::MouseEvent& e)
{
    if (contains (e.getPosition())) proc.applyMood (mood);
}

void MoodCard::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    if (active)
    {
        g.setColour (col::acc.withAlpha (0.14f));
        g.fillRoundedRectangle (r.translated (0.0f, 2.0f).expanded (1.5f), 9.0f);
        g.setGradientFill (col::opal (r));
        g.fillRoundedRectangle (r, 8.0f);
    }
    else
    {
        g.setColour (isMouseOver() ? col::soft.interpolatedWith (juce::Colours::white, 0.5f) : col::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (isMouseOver() ? col::hi : col::edge);
        g.drawRoundedRectangle (r, 8.0f, 1.0f);
    }
    text (g, 10.0f, 14.0f, moodName (mood), active ? juce::Colours::white : col::ink, 12.0f, W::extraBold, -1, 2.0f);
    g.setColour (active ? juce::Colours::white.withAlpha (0.9f) : col::muted);
    g.setFont (LnF::inter (W::regular, 8.0f));
    g.drawFittedText (moodLine (mood), juce::Rectangle<int> (10, 34, getWidth() - 16, 22), juce::Justification::topLeft, 2, 0.9f);
}

// ============================================================================ GoButton
GoButton::GoButton (LumnAudioProcessor& p) : proc (p)
{
    setTooltip (def ("rise_go").tip);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    markLearnable (*this, "rise_go");
}

GoButton::~GoButton() { stopTimer(); if (down || waitingToRelease) release(); }

bool GoButton::hitTest (int x, int y)
{
    return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) < (float) getWidth() * 0.5f;
}

void GoButton::mouseDown (const juce::MouseEvent& e)
{
    if (isMenuClick (e)) { showMidiMenu (*this, "rise_go"); return; }
    if (waitingToRelease) { stopTimer(); release(); }
    // GO is a press: up while you hold it, so the engine sees one start (or one stop) per press
    if (auto* prm = proc.apvts.getParameter ("rise_go"))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (1.0f);
    }
    down = true;
    pressedAt = juce::Time::getMillisecondCounterHiRes();
    repaint();
}

void GoButton::mouseUp (const juce::MouseEvent&)
{
    if (! down) return;
    down = false;
    // keep it pressed long enough for the audio to see it
    const double held = juce::Time::getMillisecondCounterHiRes() - pressedAt;
    if (held < 120.0) { waitingToRelease = true; startTimer (juce::jmax (10, (int) (120.0 - held))); }
    else release();
    repaint();
}

void GoButton::timerCallback() { stopTimer(); release(); }

void GoButton::release()
{
    waitingToRelease = false;
    if (auto* prm = proc.apvts.getParameter ("rise_go"))
    {
        prm->setValueNotifyingHost (0.0f);
        prm->endChangeGesture();
    }
}

void GoButton::update (int s, float pr)
{
    pulse = std::fmod (pulse + 0.06f, 1.0f);
    if (s != state || std::abs (pr - progress) > 0.002f || s == 1) { state = s; progress = pr; repaint(); }
}

void GoButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const auto c = r.getCentre();
    if (state == 1)   // waiting for the bar
    {
        const float k = 0.5f + 0.5f * std::sin (pulse * juce::MathConstants<float>::twoPi);
        g.setColour (col::acc.withAlpha (0.12f + 0.12f * k));
        g.fillEllipse (r.expanded (3.0f));
    }
    g.setColour (col::acc.withAlpha (0.12f));
    g.fillEllipse (r.translated (0.0f, 2.0f));
    juce::ColourGradient gr (col::pink, r.getX(), r.getY(), col::blue, r.getRight(), r.getBottom(), false);
    gr.addColour (0.5, col::teal);
    g.setGradientFill (gr);
    g.fillEllipse (r);
    if (down || isMouseOver())
    {
        g.setColour (juce::Colours::white.withAlpha (down ? 0.25f : 0.12f));
        g.fillEllipse (r);
    }
    if (state == 2)   // the rise's progress as a ring
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r.getWidth() * 0.5f - 3.0f, r.getWidth() * 0.5f - 3.0f, 0.0f, 0.0f,
                           juce::MathConstants<float>::twoPi * std::max (0.01f, progress), true);
        g.setColour (juce::Colours::white);
        g.strokePath (arc, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    const juce::String label = state == 0 ? "GO" : (state == 1 ? "READY" : "STOP");
    text (g, c.x, c.y - (state == 0 ? 9.0f : 6.0f), label, juce::Colours::white, state == 0 ? 15.0f : 9.5f, W::extraBold, 0, state == 0 ? 1.0f : 1.6f);
}

// ============================================================================ RiseCurve
void RiseCurve::update (int s, float pr)
{
    if (s != state || std::abs (pr - progress) > 0.002f) { state = s; progress = pr; repaint(); }
}

void RiseCurve::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f, 3.0f).withTrimmedRight (34.0f);
    auto at = [&r] (float t) { return juce::Point<float> (r.getX() + r.getWidth() * t, r.getBottom() - r.getHeight() * t * t); };
    juce::Path p;
    for (int i = 0; i <= 40; ++i)
    {
        const auto pt = at ((float) i / 40.0f);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    juce::ColourGradient gr (col::hi, r.getX(), 0.0f, col::lo, r.getRight(), 0.0f, false);
    g.setGradientFill (gr);
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    text (g, r.getRight() + 4.0f, r.getY() - 2.0f, "DROP", col::lo, 7.5f, W::extraBold, -1, 1.6f);
    if (state == 2)
    {
        const auto pt = at (progress);
        g.setColour (col::lo);
        g.fillEllipse (pt.x - 4.0f, pt.y - 4.0f, 8.0f, 8.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (pt.x - 1.8f, pt.y - 1.8f, 3.6f, 3.6f);
    }
}

// ============================================================================ MoodRow
MoodRow::MoodRow (LumnAudioProcessor& p)
    : proc (p), riseBars (p.apvts, "rise_bars"), go (p)
{
    for (int m = 0; m < kNumMoods; ++m)
    {
        cards[(size_t) m] = std::make_unique<MoodCard> (p, m);
        addAndMakeVisible (*cards[(size_t) m]);
    }
    riseBars.gap = 4;
    riseBars.setFontSize (9.0f);
    addAndMakeVisible (riseBars);
    addAndMakeVisible (curve);
    addAndMakeVisible (go);
}

void MoodRow::resized()
{
    for (int m = 0; m < kNumMoods; ++m) cards[(size_t) m]->setBounds (118 + m * 104, 13, 98, 62);
    riseBars.setBounds (552, 27, 84, 19);
    curve.setBounds (550, 50, 88, 30);
    go.setBounds (646, 16, 56, 56);
}

void MoodRow::update()
{
    const int active = proc.getActiveMood();
    for (int m = 0; m < kNumMoods; ++m) cards[(size_t) m]->setActive (m == active);
    auto& e = proc.getEngine();
    const int s = e.riseState.load();
    const float pr = e.riseProgress.load();
    curve.update (s, pr);
    go.update (s, pr);
}

void MoodRow::paint (juce::Graphics& g)
{
    panelTitle (g, 14.0f, 14.0f, "MOOD", "one tap sets it all");
    g.setColour (col::edge);
    g.fillRect (542.0f, 12.0f, 1.0f, (float) getHeight() - 24.0f);
    text (g, 552.0f, 13.0f, "RISE OVER BARS", col::muted, 7.0f, W::bold, -1, 1.6f);
}
} // namespace lumn::ui
