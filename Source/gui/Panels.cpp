#include "Panels.h"
#include "Display.h"
#include "../PluginProcessor.h"

namespace lumn::ui
{
juce::Colour simpleColour (int knob)
{
    static const juce::Colour c[] = { { 240, 104, 150 }, { 40, 168, 150 }, { 96, 112, 232 }, { 240, 120, 72 }, { 60, 150, 230 } };
    return c[juce::jlimit (0, kNumSimple - 1, knob)];
}

juce::Colour groupColour (int group)
{
    static const juce::Colour c[] = { { 118, 132, 236 }, { 92, 196, 180 }, { 244, 140, 92 }, { 228, 84, 108 }, { 240, 120, 170 }, { 240, 172, 60 } };
    return c[juce::jlimit (0, kNumGroups - 1, group)];
}

namespace
{
    juce::String noteName (float n) { return juce::MidiMessage::getMidiNoteName (juce::roundToInt (n), true, true, 3); }
}

// ============================================================================ SimpleKnob
SimpleKnob::SimpleKnob (LumnAudioProcessor& p, int k) : proc (p), index (k), knob (p.apvts, simpleId (k), {})
{
    knob.showTitle = false;
    knob.valueSize = 13.0f; knob.valueH = 22; knob.brightValue = true;
    knob.format = [] (float v)
    {
        const int i = juce::roundToInt (v);
        return i == 0 ? juce::String ("as set") : (i > 0 ? "+" : "") + juce::String (i) + "%";
    };
    knob.slider.getProperties().set ("arc", (juce::int64) simpleColour (k).getARGB());
    knob.slider.setMouseDragSensitivity (300);
    addAndMakeVisible (knob);
    update();
}

void SimpleKnob::resized() { knob.setBounds (14, 48, getWidth() - 28, 128); }

void SimpleKnob::update()
{
    const int e = proc.getEngineMode();
    if (e == shownEngine) return;
    shownEngine = e;
    drives.clear();
    for (auto& r : simpleRoutes (index, e)) drives.add (r.label);
    const auto tip = juce::String (simpleTitle (index, e)) + ": " + simpleLine (index, e) + ". Turns " + drives.joinIntoString (", ")
                     + " together, from where they are set. Left takes them down, right takes them up. Double-click to go back to the middle.";
    knob.setTooltip (tip);
    knob.slider.setTooltip (tip);
    repaint();
}

void SimpleKnob::paint (juce::Graphics& g)
{
    const float cx = (float) getWidth() * 0.5f;
    const auto c = simpleColour (index);
    const int e = shownEngine < 0 ? 0 : shownEngine;
    text (g, cx, 8.0f, simpleTitle (index, e), c, 16.0f, W::extraBold, 0, 0.6f);
    text (g, cx, 30.0f, simpleLine (index, e), col::muted, 8.5f, W::regular, 0);
    text (g, cx, 186.0f, "DRIVES", col::muted, 7.0f, W::bold, 0, 2.2f);

    // the controls this knob moves, as small outlined chips: two on the first line, one under them
    const auto f = LnF::inter (W::bold, 7.0f, 0.8f);
    auto chip = [&] (const juce::String& s, float x, float y, bool centre)
    {
        const float w = juce::GlyphArrangement::getStringWidth (f, s) + 20.0f;
        const float left = centre ? x - w * 0.5f : x;
        const juce::Rectangle<float> r (left, y, w, 15.0f);
        g.setColour (juce::Colours::white);
        g.fillRoundedRectangle (r, 7.5f);
        g.setColour (c.withAlpha (0.7f));
        g.drawRoundedRectangle (r.reduced (0.5f), 7.5f, 1.0f);
        g.fillEllipse (r.getX() + 6.0f, r.getCentreY() - 2.0f, 4.0f, 4.0f);
        text (g, r.getX() + 13.0f, r.getY() + 3.5f, s, col::ink, 7.0f, W::bold, -1, 0.8f);
        return w;
    };
    if (drives.size() >= 2)
    {
        const float w0 = juce::GlyphArrangement::getStringWidth (f, drives[0]) + 20.0f;
        const float w1 = juce::GlyphArrangement::getStringWidth (f, drives[1]) + 20.0f;
        const float x0 = cx - (w0 + w1 + 4.0f) * 0.5f;
        chip (drives[0], x0, 202.0f, false);
        chip (drives[1], x0 + w0 + 4.0f, 202.0f, false);
    }
    if (drives.size() >= 3) chip (drives[2], cx, 221.0f, true);
}

// ============================================================================ SimplePanel
SimplePanel::SimplePanel (LumnAudioProcessor& p)
{
    for (int k = 0; k < kNumSimple; ++k)
    {
        knobs[(size_t) k] = std::make_unique<SimpleKnob> (p, k);
        addAndMakeVisible (*knobs[(size_t) k]);
    }
}

void SimplePanel::resized()
{
    const float w = (float) (getWidth() - 20) / kNumSimple;
    for (int k = 0; k < kNumSimple; ++k)
        knobs[(size_t) k]->setBounds (juce::roundToInt (10.0f + (float) k * w), 12, juce::roundToInt (w), getHeight() - 24);
}

void SimplePanel::update() { for (auto& k : knobs) k->update(); }

void SimplePanel::paint (juce::Graphics& g)
{
    const float w = (float) (getWidth() - 20) / kNumSimple;
    g.setColour (col::edge);
    for (int k = 1; k < kNumSimple; ++k) g.fillRect (10.0f + (float) k * w, 20.0f, 1.0f, (float) getHeight() - 40.0f);
}

// ============================================================================ SoundChips
SoundChips::SoundChips (LumnAudioProcessor& p, Display& d) : proc (p), display (d)
{
    for (int g = 0; g < kNumGroups; ++g)
    {
        auto* b = groups.add (new juce::TextButton (groupName (g)));
        styleChip (*b, 9.0f);
        b->getProperties().set ("radius", 12.0);
        b->getProperties().set ("dot", (juce::int64) groupColour (g).getARGB());
        b->getProperties().set ("solid", (juce::int64) groupColour (g).getARGB());
        b->setTooltip (juce::String (groupName (g)) + ": LUMN's " + juce::String (groupName (g)).toLowerCase()
                       + ". Pick a preset, or just one of its built-in sounds to keep your settings.");
        b->onClick = [this, g] { showGroup (g); };
        addAndMakeVisible (b);
    }
    styleChip (own, 9.0f);
    own.getProperties().set ("radius", 12.0);
    own.setTooltip ("YOUR OWN: play a WAV, AIFF, FLAC or MP3 of your own. LUMN finds its note for you. You can also drop a file onto the cloud.");
    own.onClick = [this] { display.chooseFile(); };
    addAndMakeVisible (own);
}

void SoundChips::resized()
{
    int x = 0;
    for (auto* b : groups)
    {
        const int w = juce::String (b->getButtonText()).length() * 6 + 30;
        b->setBounds (x, 0, w, getHeight());
        x += w + 5;
    }
    own.setBounds (x + 4, 0, getWidth() - x - 4, getHeight());
}

void SoundChips::update()
{
    // the group lit is the one the preset (or the sound) comes from
    int g = proc.getSoundGroup();
    if (const int pi = proc.getPresetIndex(); pi >= 0)
        if (const int pg = groupIndex (proc.getPresets()[(size_t) pi].category.toStdString()); pg >= 0) g = pg;
    const bool o = proc.getBuiltin() < 0 && proc.hasSample();
    if (g == shownGroup && o == shownOwn) return;
    shownGroup = g; shownOwn = o;
    for (int i = 0; i < groups.size(); ++i) groups[i]->setToggleState (! o && i == g, juce::dontSendNotification);
    own.setToggleState (o, juce::dontSendNotification);
}

void SoundChips::showGroup (int g)
{
    juce::PopupMenu m;
    m.addSectionHeader (juce::String (groupName (g)) + " PRESETS");
    const auto& list = proc.getPresets();
    const int current = proc.getPresetIndex();
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].factoryIndex >= 0 && list[(size_t) i].category == groupName (g))
            m.addItem (1 + i, list[(size_t) i].name + "   " + list[(size_t) i].tag, true, i == current);
    juce::PopupMenu yours;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].factoryIndex < 0 && list[(size_t) i].tag.endsWith (groupName (g)))
            yours.addItem (1 + i, list[(size_t) i].name, true, i == current);
    if (yours.getNumItems() > 0) m.addSubMenu ("Your " + juce::String (groupName (g)).toLowerCase(), yours);
    m.addSeparator();
    m.addSectionHeader ("JUST THE SOUND (keeps your settings)");
    for (int b = g * kBuiltinsPerGroup; b < (g + 1) * kBuiltinsPerGroup; ++b)
        m.addItem (5000 + b, juce::String (builtinName (b)) + "   " + builtinLine (b), true, proc.getBuiltin() == b);
    juce::Component::SafePointer<SoundChips> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (groups[g]), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r >= 5000) safe->proc.selectBuiltin (r - 5000);
        else safe->proc.loadPreset (r - 1);
        safe->update();
    });
}

// ============================================================================ SoundBox
SoundBox::SoundBox (LumnAudioProcessor& p, Display& d) : proc (p), display (d)
{
    setTooltip ("SOUND: what the grains read. Pick any of LUMN's built-in sounds, or a file of your own. Your settings stay as they are.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SoundBox::update()
{
    const int b = proc.getBuiltin();
    const auto n = b >= 0 ? juce::String (builtinName (b)) : (proc.hasSample() ? proc.getSampleName() : juce::String ("No sound"));
    const int g = b >= 0 ? builtinGroup (b) : -1;
    if (n != shown || g != group) { shown = n; group = g; repaint(); }
}

void SoundBox::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (isMouseOver() ? col::soft.interpolatedWith (juce::Colours::white, 0.5f) : col::panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (isMouseOver() ? col::hi : col::edge);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    g.setColour (group >= 0 ? groupColour (group) : col::acc);
    g.fillEllipse (r.getX() + 10.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f);
    g.setColour (col::ink);
    g.setFont (LnF::inter (W::bold, 11.0f));
    g.drawFittedText (shown, r.withTrimmedLeft (24.0f).withTrimmedRight (24.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    text (g, r.getRight() - 12.0f, r.getCentreY() - 5.5f, "v", col::muted, 9.0f, W::bold, 0);
}

void SoundBox::mouseDown (const juce::MouseEvent&)
{
    juce::PopupMenu m;
    for (int g = 0; g < kNumGroups; ++g)
    {
        juce::PopupMenu sub;
        for (int b = g * kBuiltinsPerGroup; b < (g + 1) * kBuiltinsPerGroup; ++b)
            sub.addItem (100 + b, juce::String (builtinName (b)) + "   " + builtinLine (b), true, proc.getBuiltin() == b);
        m.addSubMenu (groupName (g), sub, true, nullptr, group == g);
    }
    m.addSeparator();
    m.addItem (1, "Your own sound file...");
    juce::Component::SafePointer<SoundBox> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->display.chooseFile();
        else if (r >= 100 && r < 100 + kNumBuiltins) safe->proc.selectBuiltin (r - 100);
        safe->update();
    });
}

// ============================================================================ RootPicker
RootPicker::RootPicker (LumnAudioProcessor& p) : proc (p)
{
    for (auto* b : { &autoBtn, &down, &up })
    {
        styleChip (*b, 8.5f);
        addAndMakeVisible (b);
    }
    autoBtn.setClickingTogglesState (false);
    autoBtn.setTooltip ("ROOT AUTO: LUMN listens to the sound and finds its note, so every key plays in tune.");
    down.setTooltip ("ROOT: the sound is a semitone lower than LUMN thinks. Your notes go up to match.");
    up.setTooltip ("ROOT: the sound is a semitone higher than LUMN thinks. Your notes go down to match.");
    autoBtn.onClick = [this] { proc.setRootNote (-1.0f); update(); };
    down.onClick = [this] { proc.setRootNote (proc.getRootNote() - 1.0f); update(); };
    up.onClick = [this] { proc.setRootNote (proc.getRootNote() + 1.0f); update(); };
}

void RootPicker::resized()
{
    autoBtn.setBounds (0, 0, 64, getHeight());
    down.setBounds (72, 0, 22, getHeight());
    up.setBounds (getWidth() - 22, 0, 22, getHeight());
}

void RootPicker::update()
{
    const auto s = noteName (proc.getRootNote()) + (proc.isRootAuto() ? "" : "*");
    autoBtn.setToggleState (proc.isRootAuto(), juce::dontSendNotification);
    if (s != shown) { shown = s; repaint(); }
}

void RootPicker::paint (juce::Graphics& g)
{
    const juce::Rectangle<float> r ((float) down.getRight() + 4.0f, 0.0f, (float) up.getX() - (float) down.getRight() - 8.0f, (float) getHeight());
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    text (g, r.getCentreX(), r.getCentreY() - 6.0f, shown.trimCharactersAtEnd ("*"), col::ink, 10.0f, W::bold, 0);
}
} // namespace lumn::ui
