#include "Shaping.h"
#include "Display.h"
#include "../PluginProcessor.h"

namespace lumn::ui
{
namespace
{
    float norm (LumnAudioProcessor& p, const std::string& id)
    {
        if (auto* d = findDef (id)) return toNorm (*d, p.getPlain (id));
        return 0.0f;
    }

    /** One cycle of an LFO shape, t in 0..1, out -1..1. Random draws as steps. */
    float shapeAt (int shape, float t)
    {
        switch (shape)
        {
            case 1: return t < 0.5f ? 4.0f * t - 1.0f : 3.0f - 4.0f * t;
            case 2: return 2.0f * t - 1.0f;
            case 3: return t < 0.5f ? 1.0f : -1.0f;
            case 4: { static const float st[] = { 0.3f, -0.7f, 0.8f, -0.2f, 0.5f, -0.9f }; return st[std::min (5, (int) (t * 6.0f))]; }
            default: return std::sin (t * juce::MathConstants<float>::twoPi);
        }
    }

    void label (juce::Graphics& g, float x, float y, const juce::String& t) { text (g, x, y, t, col::muted, 7.5f, W::bold, -1, 2.2f); }
}

// ============================================================================ EnvShape
EnvShape::EnvShape (LumnAudioProcessor& p) : proc (p)
{
    setTooltip ("ENVELOPE: how each note you play swells in, falls to its held level and fades after you let go. "
                "The bar on the right shows the loudest note now.");
    setInterceptsMouseClicks (false, false);
}

void EnvShape::update()
{
    const float na = norm (proc, "attack"), nd = norm (proc, "decay"), ns = proc.getPlain ("sustain") / 100.0f, nr = norm (proc, "release");
    const float e = proc.getEngine().shownEnv.load();
    const bool k = proc.keysOn();
    if (na != a || nd != d || ns != s || nr != r || k != keys || std::abs (e - env) > 0.01f)
    {
        a = na; d = nd; s = ns; r = nr; keys = k; env = e;
        repaint();
    }
}

void EnvShape::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::soft.withAlpha (0.5f));
    g.fillRoundedRectangle (b, 6.0f);
    auto area = b.reduced (8.0f, 6.0f);
    auto meter = area.removeFromRight (5.0f);
    area.removeFromRight (6.0f);

    // each stage's width follows its knob; the held part is a fixed stretch so SUSTAIN is always visible
    const float wa = 0.06f + a, wd = s < 0.999f ? 0.06f + d : 0.0f, wh = 0.45f, wr = 0.06f + r;
    const float k = area.getWidth() / (wa + wd + wh + wr);
    const float x0 = area.getX(), top = area.getY(), bot = area.getBottom(), hgt = area.getHeight();
    const float ys = bot - s * hgt;
    juce::Path p;
    p.startNewSubPath (x0, bot);
    p.lineTo (x0 + wa * k, top);
    if (wd > 0.0f) p.quadraticTo (x0 + (wa + wd * 0.25f) * k, ys, x0 + (wa + wd) * k, ys);
    p.lineTo (x0 + (wa + wd + wh) * k, ys);
    p.quadraticTo (x0 + (wa + wd + wh + wr * 0.25f) * k, bot, x0 + (wa + wd + wh + wr) * k, bot);
    juce::Path fill (p);
    fill.lineTo (x0, bot);
    fill.closeSubPath();
    const float alpha = keys ? 1.0f : 0.4f;
    g.setGradientFill (col::opal (area, 0.25f * alpha));
    g.fillPath (fill);
    g.setGradientFill (col::opal (area, alpha));
    g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (col::track);
    g.fillRoundedRectangle (meter, 2.0f);
    if (env > 0.002f)
    {
        g.setColour (col::pink);
        g.fillRoundedRectangle (meter.withTrimmedTop (meter.getHeight() * (1.0f - juce::jlimit (0.0f, 1.0f, env))), 2.0f);
    }
    if (! keys) text (g, area.getCentreX(), area.getCentreY() - 5.0f, "turn KEYS on to use it", col::muted, 7.5f, W::bold, 0, 0.5f);
}

// ============================================================================ LfoScope
LfoScope::LfoScope (LumnAudioProcessor& p, int l) : proc (p), lfo (l)
{
    setInterceptsMouseClicks (false, false);
}

void LfoScope::update()
{
    const int sh = (int) proc.getPlain ("lfo" + std::to_string (lfo + 1) + "_shape");
    const float lv = proc.getEngine().shownLfo[(size_t) lfo].load();
    if (sh != shape || std::abs (lv - level) > 0.01f) { shape = sh; level = lv; repaint(); }
}

void LfoScope::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::soft.withAlpha (0.5f));
    g.fillRoundedRectangle (b, 6.0f);
    auto area = b.reduced (8.0f, 6.0f);
    auto meter = area.removeFromRight (8.0f);
    area.removeFromRight (4.0f);
    g.setColour (col::edge);
    g.fillRect (area.getX(), area.getCentreY(), area.getWidth(), 1.0f);
    juce::Path p;
    const int n = 96;
    for (int i = 0; i <= n; ++i)
    {
        const float t = (float) i / (float) n;
        const float v = shapeAt (shape, std::min (t, 0.9999f));
        const float x = area.getX() + t * area.getWidth(), y = area.getCentreY() - v * area.getHeight() * 0.5f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setGradientFill (col::opal (area));
    g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    // where it is now, on the right
    const float y = area.getCentreY() - juce::jlimit (-1.0f, 1.0f, level) * area.getHeight() * 0.5f;
    g.setColour (col::pink);
    g.fillEllipse (meter.getCentreX() - 3.0f, y - 3.0f, 6.0f, 6.0f);
}

// ============================================================================ ModAmount
ModAmount::ModAmount (LumnAudioProcessor& p, int r) : proc (p), row (r), id ("mod" + std::to_string (r + 1) + "_amt")
{
    attach = std::make_unique<juce::ParameterAttachment> (*p.apvts.getParameter (id), [this] (float v) { value = v; repaint(); });
    attach->sendInitialUpdate();
    setTooltip (def (id).tip);
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    markLearnable (*this, id);
}

void ModAmount::update()
{
    const float l = proc.getEngine().shownMod[(size_t) row].load();
    if (std::abs (l - live) > 0.005f) { live = l; repaint(); }
}

void ModAmount::mouseDown (const juce::MouseEvent& e)
{
    menuClick = isMenuClick (e);
    if (menuClick) { showMidiMenu (*this, id); return; }
    dragging = true;
    startValue = value;
    attach->beginGesture();
}

void ModAmount::mouseDrag (const juce::MouseEvent& e)
{
    if (menuClick || ! dragging) return;
    const float per = e.mods.isShiftDown() ? 50.0f : 200.0f;
    const float v = juce::jlimit (-100.0f, 100.0f, startValue + (float) e.getDistanceFromDragStartX() * per / (float) std::max (1, getWidth()));
    attach->setValueAsPartOfGesture (std::round (v));
}

void ModAmount::mouseUp (const juce::MouseEvent&)
{
    if (menuClick) { menuClick = false; return; }
    if (dragging) attach->endGesture();
    dragging = false;
}

void ModAmount::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! isMenuClick (e)) attach->setValueAsCompleteGesture (0.0f);
}

void ModAmount::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (isMouseOver() ? col::soft.interpolatedWith (juce::Colours::white, 0.5f) : col::panel);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (isMouseOver() ? col::hi : col::edge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    const auto in = r.reduced (3.0f);
    const float cx = in.getCentreX(), half = in.getWidth() * 0.5f;
    if (std::abs (value) > 0.5f)
    {
        const float w = half * std::abs (value) / 100.0f;
        const juce::Rectangle<float> bar (value > 0 ? cx : cx - w, in.getY(), w, in.getHeight());
        g.setGradientFill (col::opal (in, 0.55f));
        g.fillRoundedRectangle (bar, 3.0f);
    }
    g.setColour (col::edge);
    g.fillRect (cx - 0.5f, in.getY(), 1.0f, in.getHeight());
    if (std::abs (live) > 0.003f)
    {
        g.setColour (col::pink);
        g.fillRect (cx + juce::jlimit (-1.0f, 1.0f, live) * half - 1.0f, r.getY() + 1.0f, 2.0f, r.getHeight() - 2.0f);
    }
    const auto t = (value > 0.5f ? "+" : "") + juce::String (juce::roundToInt (value)) + "%";
    text (g, r.getCentreX(), r.getCentreY() - 5.5f, t, std::abs (value) > 0.5f ? col::ink : col::muted, 8.5f, W::bold, 0);
}

// ============================================================================ MotionPanel
MotionPanel::MotionPanel (LumnAudioProcessor& p) : proc (p)
{
    for (auto* b : { &lfoTab, &modTab })
    {
        styleChip (*b, 8.5f);
        b->setClickingTogglesState (false);
        addAndMakeVisible (b);
    }
    lfoTab.onClick = [this] { setTab (0); };
    modTab.onClick = [this] { setTab (1); };
    lfoTab.setTooltip ("LFOS: two slow waves that can move any knob. Pick what they move on the MOD page.");
    modTab.setTooltip ("MOD: six rows. Each takes a source (an LFO, the note's envelope, velocity, the mod wheel, pressure or slide) "
                       "and moves a knob by the amount you drag in.");

    for (int i = 0; i < kNumLfos; ++i)
    {
        const auto k = "lfo" + std::to_string (i + 1);
        rate[(size_t) i] = std::make_unique<Knob> (p.apvts, k + "_rate", "RATE");
        auto& kn = *rate[(size_t) i];
        kn.titleSize = 7.5f; kn.valueSize = 9.0f; kn.titleH = 12; kn.valueH = 14; kn.brightValue = true;
        kn.format = [] (float v) { return v < 1.0f ? juce::String (v, 2) + " Hz" : juce::String (v, v < 10.0f ? 1 : 0) + " Hz"; };
        shape[(size_t) i] = std::make_unique<ChoiceBox> (p.apvts, k + "_shape");
        sync[(size_t) i] = std::make_unique<ChoiceBox> (p.apvts, k + "_sync");
        sync[(size_t) i]->format = [] (int s) { return s == 0 ? juce::String ("Free (Hz)") : juce::String ("Sync ") + lfoSyncs()[(size_t) s]; };
        scope[(size_t) i] = std::make_unique<LfoScope> (p, i);
        for (juce::Component* c : std::initializer_list<juce::Component*> { &kn, shape[(size_t) i].get(), sync[(size_t) i].get(), scope[(size_t) i].get() })
            addChildComponent (c);
    }
    for (int i = 0; i < kNumMods; ++i)
    {
        const auto k = "mod" + std::to_string (i + 1);
        src[(size_t) i] = std::make_unique<ChoiceBox> (p.apvts, k + "_src");
        dst[(size_t) i] = std::make_unique<ChoiceBox> (p.apvts, k + "_dst");
        amt[(size_t) i] = std::make_unique<ModAmount> (p, i);
        for (juce::Component* c : std::initializer_list<juce::Component*> { src[(size_t) i].get(), dst[(size_t) i].get(), amt[(size_t) i].get() })
            addChildComponent (c);
    }
    setTab (p.getMotionTab());
}

void MotionPanel::setTab (int t)
{
    tab = juce::jlimit (0, 1, t);
    if (proc.getMotionTab() != tab) proc.setMotionTab (tab);
    lfoTab.setToggleState (tab == 0, juce::dontSendNotification);
    modTab.setToggleState (tab == 1, juce::dontSendNotification);
    for (int i = 0; i < kNumLfos; ++i)
        for (juce::Component* c : std::initializer_list<juce::Component*> { rate[(size_t) i].get(), shape[(size_t) i].get(), sync[(size_t) i].get(), scope[(size_t) i].get() })
            c->setVisible (tab == 0);
    for (int i = 0; i < kNumMods; ++i)
        for (juce::Component* c : std::initializer_list<juce::Component*> { src[(size_t) i].get(), dst[(size_t) i].get(), amt[(size_t) i].get() })
            c->setVisible (tab == 1);
    repaint();
}

void MotionPanel::resized()
{
    // local space: the panel is 320 x 180
    lfoTab.setBounds (210, 11, 46, 18);
    modTab.setBounds (260, 11, 46, 18);
    for (int i = 0; i < kNumLfos; ++i)
    {
        const int x = 14 + i * 152;
        scope[(size_t) i]->setBounds (x, 52, 140, 40);
        rate[(size_t) i]->setBounds (x - 4, 98, 58, 74);
        shape[(size_t) i]->setBounds (x + 58, 110, 82, 18);
        sync[(size_t) i]->setBounds (x + 58, 144, 82, 18);
    }
    for (int i = 0; i < kNumMods; ++i)
    {
        const int y = 38 + i * 23;
        src[(size_t) i]->setBounds (14, y, 86, 19);
        dst[(size_t) i]->setBounds (116, y, 92, 19);
        amt[(size_t) i]->setBounds (214, y, 92, 19);
    }
}

void MotionPanel::update()
{
    for (int i = 0; i < kNumLfos; ++i)
    {
        scope[(size_t) i]->update();
        const int s = (int) proc.getPlain ("lfo" + std::to_string (i + 1) + "_sync");
        if (s != shownSync[(size_t) i]) { shownSync[(size_t) i] = s; rate[(size_t) i]->setAlpha (s > 0 ? 0.45f : 1.0f); }
    }
    for (auto& a : amt) a->update();
}

void MotionPanel::paint (juce::Graphics& g)
{
    text (g, 14.0f, 14.0f, "MOTION", col::ink, 10.0f, W::extraBold, -1, 2.0f);
    if (tab == 0)
    {
        for (int i = 0; i < kNumLfos; ++i)
        {
            const float x = 14.0f + (float) i * 152.0f;
            label (g, x, 38.0f, "LFO " + juce::String (i + 1));
            label (g, x + 58.0f, 100.0f, "SHAPE");
            label (g, x + 58.0f, 134.0f, "SYNC");
        }
        g.setColour (col::edge);
        g.fillRect (160.0f, 40.0f, 1.0f, 128.0f);
    }
    else
    {
        for (int i = 0; i < kNumMods; ++i)
        {
            const float y = 38.0f + (float) i * 23.0f + 9.5f;
            juce::Path arrow;
            arrow.startNewSubPath (103.0f, y);
            arrow.lineTo (112.0f, y);
            g.setColour (col::muted);
            g.strokePath (arrow, juce::PathStrokeType (1.2f));
            arrow.clear();
            arrow.addTriangle (109.0f, y - 3.0f, 113.0f, y, 109.0f, y + 3.0f);
            g.fillPath (arrow);
        }
    }
}

// ============================================================================ MacroPanel
MacroPanel::MacroPanel (LumnAudioProcessor& p) : proc (p)
{
    for (int i = 0; i < kNumMacros; ++i)
    {
        knobs[(size_t) i] = std::make_unique<Knob> (p.apvts, "macro" + std::to_string (i + 1), "MACRO " + juce::String (i + 1));
        auto& k = *knobs[(size_t) i];
        k.titleSize = 7.0f; k.valueSize = 8.5f; k.titleH = 11; k.valueH = 12; k.brightValue = true;
        addAndMakeVisible (k);
    }
}

void MacroPanel::resized()
{
    for (int i = 0; i < kNumMacros; ++i) knobs[(size_t) i]->setBounds (88 + i * 40, 6, 40, 76);
}

void MacroPanel::update()
{
    if (proc.macroSerial() == serial) return;
    serial = proc.macroSerial();
    for (int i = 0; i < kNumMacros; ++i)
    {
        const auto t = proc.macroTargets (i);
        counts[(size_t) i] = (int) t.size();
        juce::String tip = "MACRO " + juce::String (i + 1) + ": one knob that turns ";
        if (t.empty()) tip << "nothing yet.";
        else
        {
            juce::StringArray names;
            for (auto& m : t) names.add (juce::String (def (m.id).name).toUpperCase() + " (" + (m.depth > 0 ? "+" : "") + juce::String (juce::roundToInt (m.depth * 100.0f)) + "%)");
            tip << names.joinIntoString (", ") << ".";
        }
        tip << " Right-click any knob and pick Assign to Macro to add it. Right-click this one to change how far each goes.";
        knobs[(size_t) i]->setTooltip (tip);
        knobs[(size_t) i]->slider.setTooltip (tip);
    }
    repaint();
}

void MacroPanel::paint (juce::Graphics& g)
{
    text (g, 14.0f, 14.0f, "MACROS", col::ink, 10.0f, W::extraBold, -1, 2.0f);
    text (g, 14.0f, 32.0f, "right-click", col::muted, 8.0f, W::regular);
    text (g, 14.0f, 43.0f, "a knob to", col::muted, 8.0f, W::regular);
    text (g, 14.0f, 54.0f, "add it here", col::muted, 8.0f, W::regular);
    for (int i = 0; i < kNumMacros; ++i)
        if (counts[(size_t) i] == 0)
            text (g, 108.0f + (float) i * 40.0f, 80.0f, "empty", col::muted.withAlpha (0.7f), 6.5f, W::bold, 0, 0.4f);
}

// ============================================================================ SoundsPanel
SoundsPanel::SoundsPanel (LumnAudioProcessor& p, Display& d) : proc (p), display (d)
{
    for (int i = 0; i < kNumBuiltins; ++i)
    {
        auto* b = builtins.add (new juce::TextButton (juce::String (builtinName (i)).toUpperCase()));
        styleChip (*b, 9.0f);
        b->setTooltip (juce::String (builtinName (i)).toUpperCase() + ": " + builtinLine (i) + ". One of LUMN's built-in sounds, pitched on C.");
        b->onClick = [this, i] { proc.selectBuiltin (i); };
        addAndMakeVisible (b);
    }
    styleChip (fileBtn, 8.5f);
    fileBtn.setTooltip ("YOUR OWN FILE: play a WAV, AIFF, FLAC or MP3 of your own. You can also drop one onto the cloud.");
    fileBtn.onClick = [this] { display.chooseFile(); };
    addAndMakeVisible (fileBtn);
}

void SoundsPanel::resized()
{
    for (int i = 0; i < builtins.size(); ++i) builtins[i]->setBounds (14 + (i % 2) * 64, 40 + (i / 2) * 30, 60, 26);
    fileBtn.setBounds (14, 136, 124, 24);
}

void SoundsPanel::update()
{
    const int b = proc.getBuiltin();
    const auto n = b < 0 ? proc.getSampleName() : juce::String();
    if (b == shown && n == shownName) return;
    shown = b; shownName = n;
    for (int i = 0; i < builtins.size(); ++i) builtins[i]->setToggleState (i == b, juce::dontSendNotification);
    fileBtn.setToggleState (b < 0 && n.isNotEmpty(), juce::dontSendNotification);
    repaint();
}

void SoundsPanel::paint (juce::Graphics& g)
{
    text (g, 14.0f, 14.0f, "SOUNDS", col::ink, 10.0f, W::extraBold, -1, 2.0f);
    const auto line = shown >= 0 ? juce::String (builtinLine (shown)) : (shownName.isNotEmpty() ? shownName : juce::String ("no sound loaded"));
    g.setColour (col::muted);
    g.setFont (LnF::inter (W::regular, 8.5f));
    g.drawFittedText (line, juce::Rectangle<int> (14, 166, getWidth() - 28, 30), juce::Justification::topLeft, 2, 0.8f);
}

// ============================================================================ KeyboardPanel
KeyboardPanel::KeyboardPanel (LumnAudioProcessor& p) : keys (p.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    keys.setOctaveForMiddleC (3);   // LUMN calls middle C "C3", as Live does
    keys.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colours::white);
    keys.setColour (juce::MidiKeyboardComponent::blackNoteColourId, col::ink);
    keys.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, col::edge);
    keys.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::acc.withAlpha (0.18f));
    keys.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::pink.withAlpha (0.75f));
    keys.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keys.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, col::soft);
    keys.setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, col::lo);
    keys.setColour (juce::MidiKeyboardComponent::textLabelColourId, col::muted);
    keys.setVelocity (0.8f, true);
    keys.setWantsKeyboardFocus (false);
    addAndMakeVisible (keys);
}

void KeyboardPanel::resized()
{
    keys.setBounds (getLocalBounds().reduced (8, 8));
    keys.setKeyWidth ((float) keys.getWidth() / 35.0f);   // five octaves at once
    keys.setLowestVisibleKey (36);
}

void KeyboardPanel::paint (juce::Graphics&) {}
} // namespace lumn::ui
