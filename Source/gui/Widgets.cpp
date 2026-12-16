#include "Widgets.h"
#include "../PluginProcessor.h"

namespace lumn::ui
{
const ParamDef& def (const std::string& id)
{
    if (auto* d = findDef (id)) return *d;
    static ParamDef none;
    return none;
}

void styleChip (juce::Button& b, float fontSize, bool dark)
{
    if (fontSize > 0.0f) b.getProperties().set ("fontSize", fontSize);
    b.getProperties().set ("dark", dark);
}

// ============================================================================ MIDI learn
void showMidiMenu (juce::Component& from, const std::string& paramId)
{
    auto* ed = from.findParentComponentOfClass<juce::AudioProcessorEditor>();
    auto* proc = ed != nullptr ? dynamic_cast<LumnAudioProcessor*> (ed->getAudioProcessor()) : nullptr;
    if (proc == nullptr || findDef (paramId) == nullptr) return;

    const auto mapped = proc->midiLabel (paramId);
    const bool waiting = proc->learningParam() == paramId;
    juce::PopupMenu m;
    m.addSectionHeader (juce::String (def (paramId).name).toUpperCase());
    if (waiting) m.addItem (3, "Cancel MIDI learn");
    else         m.addItem (1, mapped.isEmpty() ? "MIDI Learn" : "MIDI Learn again");
    if (mapped.isNotEmpty()) m.addItem (2, "Forget MIDI (" + mapped + ")");
    if (LumnAudioProcessor::canAssignToMacro (paramId))
    {
        const int now = proc->macroOf (paramId);
        m.addSeparator();
        for (int k = 0; k < kNumMacros; ++k)
        {
            const bool full = (int) proc->macroTargets (k).size() >= kMacroSlots && now != k;
            m.addItem (10 + k, "Assign to Macro " + juce::String (k + 1) + (full ? " (full)" : ""), ! full, now == k);
        }
        if (now >= 0) m.addItem (20, "Remove from Macro " + juce::String (now + 1));
    }
    int macro = -1;
    std::vector<LumnAudioProcessor::MacroTarget> targets;
    if (isMacroId (paramId))
    {
        // a macro's own menu: what it turns, and how far each one goes
        macro = paramId.back() - '1';
        targets = proc->macroTargets (macro);
        m.addSeparator();
        if (targets.empty()) m.addItem (-1, "Turns nothing yet: right-click a knob and pick Assign to Macro", false, false);
        static const float depths[] = { -1.0f, -0.5f, -0.25f, 0.25f, 0.5f, 1.0f };
        for (size_t t = 0; t < targets.size(); ++t)
        {
            juce::PopupMenu sub;
            for (int j = 0; j < 6; ++j)
                sub.addItem (1000 + (int) t * 20 + j, juce::String (depths[j] > 0 ? "+" : "") + juce::String (juce::roundToInt (depths[j] * 100.0f)) + "%",
                             true, std::abs (targets[t].depth - depths[j]) < 0.01f);
            sub.addSeparator();
            sub.addItem (1000 + (int) t * 20 + 10, "Remove from this macro");
            m.addSubMenu (juce::String (def (targets[t].id).name).toUpperCase() + "  " + (targets[t].depth > 0 ? "+" : "")
                              + juce::String (juce::roundToInt (targets[t].depth * 100.0f)) + "%", sub);
        }
        m.addSeparator();
        m.addItem (900, "Put all four macros back to LUMN's own");
    }

    juce::Component::SafePointer<juce::AudioProcessorEditor> safe (ed);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&from), [safe, proc, paramId, macro, targets] (int r)
    {
        if (safe == nullptr) return;
        static const float depths[] = { -1.0f, -0.5f, -0.25f, 0.25f, 0.5f, 1.0f };
        if (r == 900) { proc->resetMacros(); return; }
        if (r >= 1000 && macro >= 0)
        {
            const int t = (r - 1000) / 20, j = (r - 1000) % 20;
            if (t >= (int) targets.size()) return;
            if (j == 10) proc->unassignMacro (targets[(size_t) t].id);
            else if (j < 6) proc->setMacroDepth (macro, targets[(size_t) t].slot, depths[j]);
            return;
        }
        if (r == 1) proc->learnFor (paramId);
        else if (r == 2) proc->forgetMidi (paramId);
        else if (r == 3) proc->cancelLearn();
        else if (r >= 10 && r < 10 + kNumMacros) proc->assignMacro (r - 10, paramId);
        else if (r == 20) proc->unassignMacro (paramId);
    });
}

void LearnSlider::mouseDown (const juce::MouseEvent& e)
{
    menuClick = isMenuClick (e);
    if (menuClick) { showMidiMenu (*this, learnId); return; }
    juce::Slider::mouseDown (e);
}
void LearnSlider::mouseUp (const juce::MouseEvent& e)
{
    if (menuClick) { menuClick = false; return; }
    juce::Slider::mouseUp (e);
}

void LearnButton::mouseDown (const juce::MouseEvent& e)
{
    menuClick = isMenuClick (e);
    if (menuClick) { showMidiMenu (*this, learnId); return; }
    juce::TextButton::mouseDown (e);
}
void LearnButton::mouseUp (const juce::MouseEvent& e)
{
    if (menuClick) { menuClick = false; return; }
    juce::TextButton::mouseUp (e);
}

// ============================================================================ Knob
Knob::Knob (APVTS& s, const std::string& paramId, juce::String t)
    : id (paramId), title (t.isNotEmpty() ? t : juce::String (def (paramId).name).toUpperCase()), param (s.getParameter (paramId)), state (s)
{
    if (LumnAudioProcessor::canAssignToMacro (paramId)) startTimerHz (20);
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    slider.setMouseDragSensitivity (220);
    slider.setVelocityBasedMode (false);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
    attach = std::make_unique<APVTS::SliderAttachment> (s, paramId, slider);
    slider.setDoubleClickReturnValue (true, def (paramId).def);
    setTooltip (def (paramId).tip);
    slider.setTooltip (def (paramId).tip);
    slider.learnId = paramId;
    markLearnable (*this, paramId);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    if (showTitle) r.removeFromTop (titleH);
    if (showValue) r.removeFromBottom (valueH);
    const int s = std::min (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (s, s));
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    if (showTitle)
    {
        g.setColour (titleColour);
        g.setFont (LnF::inter (W::bold, titleSize, 1.2f));
        g.drawText (title, r.removeFromTop ((float) titleH), juce::Justification::centred, false);
    }
    if (showValue)
    {
        const float v = param->convertFrom0to1 (param->getValue());
        g.setColour (brightValue ? col::ink : col::label);
        g.setFont (LnF::inter (brightValue ? W::bold : W::medium, valueSize));
        g.drawText (format ? format (v) : param->getCurrentValueAsText(), r.removeFromBottom ((float) valueH), juce::Justification::centred, false);
    }
}

void Knob::paintOverChildren (juce::Graphics& g)
{
    auto* proc = dynamic_cast<LumnAudioProcessor*> (&state.processor);
    if (proc == nullptr) return;
    const int m = proc->macroOf (id);
    if (m < 0) return;
    // a small tag says which macro turns this knob, and a dot on the ring shows where the macro has pushed it
    const auto sb = slider.getBounds().toFloat();
    g.setColour (col::loText);
    g.setFont (LnF::inter (W::extraBold, 7.0f, 0.4f));
    g.drawText ("M" + juce::String (m + 1), juce::Rectangle<float> (sb.getRight() - 6.0f, sb.getY() - 2.0f, 14.0f, 9.0f), juce::Justification::centredLeft, false);
    const float mod = param->convertTo0to1 (proc->modulatedPlain (id));
    if (std::abs (mod - param->getValue()) > 0.004f)
    {
        const float a = juce::degreesToRadians (225.0f) + mod * juce::degreesToRadians (270.0f);
        const float rad = sb.getWidth() * 0.5f - 1.5f;
        const auto c = sb.getCentre();
        g.setColour (col::pink);
        g.fillEllipse (c.x + rad * std::sin (a) - 2.5f, c.y - rad * std::cos (a) - 2.5f, 5.0f, 5.0f);
    }
}

void Knob::timerCallback()
{
    auto* proc = dynamic_cast<LumnAudioProcessor*> (&state.processor);
    if (proc == nullptr) return;
    const int m = proc->macroOf (id);
    const float mod = m >= 0 ? param->convertTo0to1 (proc->modulatedPlain (id)) : -1.0f;
    if (m != shownMacro || std::abs (mod - shownMod) > 0.002f) { shownMacro = m; shownMod = mod; repaint(); }
}

// ============================================================================ ParamToggle
ParamToggle::ParamToggle (APVTS& s, const std::string& paramId, juce::String t)
    : LearnButton (t, paramId), id (paramId)
{
    markLearnable (*this, paramId);
    setClickingTogglesState (true);
    attach = std::make_unique<APVTS::ButtonAttachment> (s, paramId, *this);
    setTooltip (def (paramId).tip);
    styleChip (*this);
}

// ============================================================================ ChoiceChips
ChoiceChips::ChoiceChips (APVTS& s, const std::string& paramId, juce::StringArray labels, bool vert) : vertical (vert)
{
    const auto& d = def (paramId);
    for (int i = 0; i < (int) d.choices.size(); ++i)
    {
        auto* b = buttons.add (new LearnButton (i < labels.size() ? labels[i] : juce::String (d.choices[(size_t) i]).toUpperCase(), paramId));
        b->setTooltip (d.tip);
        styleChip (*b);
        b->onClick = [this, i] { if (attach) attach->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    attach = std::make_unique<juce::ParameterAttachment> (*s.getParameter (paramId), [this] (float v) { update (v); });
    attach->sendInitialUpdate();
    markLearnable (*this, paramId);
}

void ChoiceChips::update (float v)
{
    for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == (int) std::lround (v), juce::dontSendNotification);
}

void ChoiceChips::resized()
{
    const int n = buttons.size();
    if (n == 0) return;
    if (vertical)
    {
        const float h = (getHeight() - gap * (n - 1)) / (float) n;
        for (int i = 0; i < n; ++i) buttons[i]->setBounds (0, juce::roundToInt (i * (h + gap)), getWidth(), juce::roundToInt (h));
        return;
    }
    const float w = (getWidth() - gap * (n - 1)) / (float) n;
    for (int i = 0; i < n; ++i) buttons[i]->setBounds (juce::roundToInt (i * (w + gap)), 0, juce::roundToInt (w), getHeight());
}

// ============================================================================ ChoiceBox
ChoiceBox::ChoiceBox (APVTS& s, const std::string& paramId) : id (paramId)
{
    attach = std::make_unique<juce::ParameterAttachment> (*s.getParameter (paramId), [this] (float v) { current = (int) std::lround (v); repaint(); });
    attach->sendInitialUpdate();
    setTooltip (def (paramId).tip);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    markLearnable (*this, paramId);
}

void ChoiceBox::mouseDown (const juce::MouseEvent& e)
{
    if (isMenuClick (e)) { showMidiMenu (*this, id); return; }
    const auto& d = def (id);
    juce::PopupMenu m;
    for (int i = 0; i < (int) d.choices.size(); ++i)
        m.addItem (i + 1, format ? format (i) : juce::String (d.choices[(size_t) i]), true, i == current);
    juce::Component::SafePointer<ChoiceBox> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe != nullptr && r > 0 && safe->attach) safe->attach->setValueAsCompleteGesture ((float) (r - 1));
    });
}

void ChoiceBox::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (isMouseOver() ? col::soft.interpolatedWith (juce::Colours::white, 0.5f) : col::panel);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (isMouseOver() ? col::hi : col::edge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    const auto& d = def (id);
    const auto t = format ? format (current) : juce::String (d.choices[(size_t) juce::jlimit (0, (int) d.choices.size() - 1, current)]);
    auto tr = r.reduced (7.0f, 0.0f);
    auto a = tr.removeFromRight (8.0f);
    juce::Path p; p.addTriangle (a.getX(), a.getCentreY() - 2.0f, a.getRight(), a.getCentreY() - 2.0f, a.getCentreX(), a.getCentreY() + 2.5f);
    g.setColour (col::muted); g.fillPath (p);
    g.setColour (col::ink);
    g.setFont (LnF::inter (W::medium, fontSize));
    g.drawFittedText (t, tr.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

} // namespace lumn::ui
