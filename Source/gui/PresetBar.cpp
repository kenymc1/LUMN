#include "PresetBar.h"
#include "../PluginProcessor.h"

namespace lumn::ui
{
PresetBar::PresetBar (LumnAudioProcessor& p) : proc (p)
{
    for (auto* b : std::initializer_list<juce::TextButton*> { &prev, &next, &saveButton, &dice, &copy, &undo, &redo, &midi })
    {
        styleChip (*b, 10.0f, false);
        addAndMakeVisible (b);
    }
    prev.onClick = [this] { proc.stepPreset (-1); refresh(); };
    next.onClick = [this] { proc.stepPreset (1); refresh(); };
    saveButton.onClick = [this] { save(); };
    dice.getProperties().set ("iconPad", 24);
    undo.getProperties().set ("iconPad", 20);
    redo.getProperties().set ("iconPad", 20);
    dice.onClick = [this] { proc.dicePreset(); refresh(); };
    copy.onClick = [this] { copyMenu(); };
    undo.onClick = [this] { proc.undo(); refresh(); };
    redo.onClick = [this] { proc.redo(); refresh(); };
    midi.setClickingTogglesState (false);
    midi.onClick = [this] { proc.setLearning (! proc.isLearning()); refresh(); };
    midi.setTooltip ("MIDI LEARN: press MIDI, touch a control, then turn a knob, fader or button on your keyboard. Press MIDI again when you're done. Right-click MIDI to forget them all, or right-click any control for its own menu.");
    midi.onMenu = [this] { midiMenu(); };
    prev.setTooltip ("Previous preset.");
    next.setTooltip ("Next preset.");
    saveButton.setTooltip ("Save these settings as your own preset.");
    dice.setTooltip ("DICE: a new idea, from a random preset with its grain knobs nudged. Press again for another, or UNDO to go back.");
    copy.setTooltip ("Copy this snapshot to another letter.");
    undo.setTooltip ("Undo the last change.");
    redo.setTooltip ("Redo what you undid.");
    name.setTooltip ("Click to pick a preset.");
    addAndMakeVisible (name);

    const char* letters[] = { "A", "B", "C", "D" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = snaps[(size_t) i];
        b.setButtonText (letters[i]);
        b.setClickingTogglesState (false);
        styleChip (b, 11.0f, false);
        b.setTooltip ("Snapshot " + juce::String (letters[i]) + ": four sets of settings to flip between. Changes are kept in the one you are on.");
        b.onClick = [this, i] { proc.selectSnapshot (i); refresh(); };
        addAndMakeVisible (b);
    }
    refresh();
}

void PresetBar::resized()
{
    prev.setBounds (0, 0, 22, 26);
    name.setBounds (28, 0, 274, 26);
    next.setBounds (308, 0, 22, 26);
    saveButton.setBounds (338, 0, 50, 26);
    dice.setBounds (394, 0, 72, 26);
    for (int i = 0; i < 4; ++i) snaps[(size_t) i].setBounds (600 + i * 34, 0, 28, 26);
    copy.setBounds (738, 0, 46, 26);
    midi.setBounds (800, 0, 50, 26);
    undo.setBounds (864, 0, 48, 26);
    redo.setBounds (918, 0, 50, 26);
}

void PresetBar::refresh()
{
    const auto n = proc.getPresetName(), t = proc.getPresetTag();
    const int pi = proc.getPresetIndex();
    const auto cat = pi >= 0 ? (proc.getPresets()[(size_t) pi].factoryIndex >= 0 ? proc.getPresets()[(size_t) pi].category : juce::String ("YOURS"))
                             : juce::String();
    if (n != shownName || t != shownTag || cat != shownCat) { shownName = n; shownTag = t; shownCat = cat; name.repaint(); }
    int data = 0;
    for (int i = 0; i < 4; ++i) if (proc.snapshotHasData (i)) data |= 1 << i;
    const int a = proc.getActiveSnapshot();
    if (a != shownSnap || data != shownData)
    {
        shownSnap = a; shownData = data;
        for (int i = 0; i < 4; ++i)
        {
            snaps[(size_t) i].setToggleState (i == a, juce::dontSendNotification);
            snaps[(size_t) i].setAlpha ((data >> i) & 1 || i == a ? 1.0f : 0.6f);
        }
    }
    undo.setEnabled (proc.canUndo());
    redo.setEnabled (proc.canRedo());
    if (midi.getToggleState() != proc.isLearning()) midi.setToggleState (proc.isLearning(), juce::dontSendNotification);
}

void PresetBar::midiMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("MIDI LEARN");
    m.addItem (1, proc.isLearning() ? "Stop learning" : "Start learning");
    m.addItem (2, "Forget every knob", proc.hasMidiMap());
    juce::Component::SafePointer<PresetBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&midi), [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->proc.setLearning (! safe->proc.isLearning());
        else if (r == 2) safe->proc.clearMidiMap();
        safe->refresh();
    });
}

void PresetBar::paint (juce::Graphics& g)
{
    text (g, 590.0f, 8.5f, "SNAPSHOTS", col::muted, 7.5f, W::bold, 1, 2.2f);
}

void PresetBar::paintOverChildren (juce::Graphics& g)
{
    // a dot on each snapshot letter that holds settings
    for (int i = 0; i < 4; ++i)
        if (i != shownSnap && ((shownData >> i) & 1))
        {
            const auto b = snaps[(size_t) i].getBounds().toFloat();
            g.setColour (col::acc);
            g.fillEllipse (b.getRight() - 7.0f, b.getY() + 4.0f, 3.5f, 3.5f);
        }
    for (int i = 0; i < 2; ++i)
    {
        const auto b = (i == 0 ? prev : next).getBounds().toFloat();
        const float cx = b.getCentreX(), cy = b.getCentreY(), k = i == 0 ? -1.0f : 1.0f;
        juce::Path chev;
        chev.startNewSubPath (cx - k * 2.0f, cy - 4.0f);
        chev.lineTo (cx + k * 2.0f, cy);
        chev.lineTo (cx - k * 2.0f, cy + 4.0f);
        g.setColour (col::ink);
        g.strokePath (chev, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // a little die on DICE and the arrows on UNDO and REDO
    const auto rb = dice.getBounds().toFloat();
    const juce::Rectangle<float> die (rb.getX() + 9.0f, rb.getCentreY() - 6.5f, 13.0f, 13.0f);
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (die, 3.0f);
    g.setColour (col::ink.withAlpha (0.55f));
    g.drawRoundedRectangle (die, 3.0f, 1.0f);
    g.setColour (col::ink);
    for (auto d : { -3.2f, 0.0f, 3.2f }) g.fillEllipse (die.getCentreX() + d - 1.2f, die.getCentreY() + d - 1.2f, 2.4f, 2.4f);
    for (int i = 0; i < 2; ++i)
    {
        const auto& btn = i == 0 ? undo : redo;
        const auto ub = btn.getBounds().toFloat();
        const float ax = ub.getX() + 10.0f, cy = ub.getCentreY();
        juce::Path arc;
        arc.addCentredArc (ax, cy + 1.0f, 4.5f, 4.5f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.setColour (col::ink.withAlpha (btn.isEnabled() ? 1.0f : 0.35f));
        g.strokePath (arc, juce::PathStrokeType (1.4f));
        const float ex = i == 0 ? ax - 4.5f : ax + 4.5f;
        juce::Path head; head.addTriangle (ex - 3.0f, cy + 0.2f, ex + 3.0f, cy + 0.2f, ex, cy + 4.0f);
        g.fillPath (head);
    }
}

void PresetBar::NameBox::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (isMouseOver() ? col::hi : col::edge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    text (g, 10.0f, 6.0f, bar.shownName, col::ink, 11.5f, W::bold);
    // the category as a pill, and the preset's own line when you hover
    const auto pill = bar.shownCat.isNotEmpty() ? bar.shownCat : bar.shownTag;
    if (pill.isNotEmpty())
    {
        const auto f = LnF::inter (W::bold, 7.5f, 1.6f);
        const float pw = juce::GlyphArrangement::getStringWidth (f, pill) + 18.0f;
        const juce::Rectangle<float> pr (r.getRight() - 24.0f - pw, 5.0f, pw, r.getHeight() - 10.0f);
        g.setColour (col::soft);
        g.fillRoundedRectangle (pr, pr.getHeight() * 0.5f);
        text (g, pr.getCentreX(), pr.getY() + 3.0f, pill, col::loText, 7.5f, W::bold, 0, 1.6f);
    }
    juce::Path arrow; arrow.addTriangle (r.getRight() - 16.0f, 11.0f, r.getRight() - 9.0f, 11.0f, r.getRight() - 12.5f, 15.5f);
    g.setColour (col::muted); g.fillPath (arrow);
}

void PresetBar::showMenu()
{
    proc.refreshUserPresets();
    const auto& list = proc.getPresets();
    juce::PopupMenu m;
    juce::String section;
    const int current = proc.getPresetIndex();
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const auto& pr = list[(size_t) i];
        const auto cat = pr.factoryIndex >= 0 ? pr.category : juce::String ("YOUR PRESETS");
        if (cat != section) { section = cat; m.addSectionHeader (section); }
        m.addItem (i + 1, pr.name + (pr.tag.isNotEmpty() ? "   " + pr.tag : juce::String()), true, i == current);
    }
    m.addSeparator();
    m.addItem (10000, "Show preset folder");
    juce::Component::SafePointer<PresetBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&name), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 10000) { auto f = LumnAudioProcessor::presetFolder(); f.createDirectory(); f.revealToUser(); return; }
        safe->proc.loadPreset (r - 1);
        safe->refresh();
    });
}

void PresetBar::save()
{
    saveWindow = std::make_unique<juce::AlertWindow> ("Save preset", "Give your preset a name.", juce::MessageBoxIconType::NoIcon, this);
    saveWindow->addTextEditor ("name", proc.getPresetName().startsWith ("DICE from ") ? juce::String() : proc.getPresetName());
    saveWindow->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveWindow->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBar> safe (this);
    saveWindow->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1 && safe->saveWindow != nullptr)
        {
            const auto n = safe->saveWindow->getTextEditorContents ("name").trim();
            if (n.isNotEmpty())
            {
                const auto err = safe->proc.saveUserPreset (n);
                if (err.isNotEmpty())
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Could not save", err);
            }
        }
        safe->saveWindow.reset();
        safe->refresh();
    }), false);
}

void PresetBar::copyMenu()
{
    const int a = proc.getActiveSnapshot();
    const char* letters[] = { "A", "B", "C", "D" };
    juce::PopupMenu m;
    m.addSectionHeader ("Copy snapshot " + juce::String (letters[a]) + " to");
    for (int i = 0; i < 4; ++i) if (i != a) m.addItem (i + 1, letters[i]);
    juce::Component::SafePointer<PresetBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&copy), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->proc.copySnapshotTo (r - 1); safe->refresh(); }
    });
}
} // namespace lumn::ui
