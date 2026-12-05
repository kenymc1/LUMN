#include "PluginEditor.h"

using namespace lumn;
using namespace lumn::ui;

AboutInfo LumnAudioProcessorEditor::makeAboutInfo()
{
    AboutInfo i;
    i.name = "LUMN";
    i.tagline = "Granular texture engine";
    i.version = JucePlugin_VersionString;
    i.drawLogo = [] (juce::Graphics& g, juce::Rectangle<float> box)
    {
        // measure first (drawn off-screen), then centre it in the box
        juce::Image scratch (juce::Image::ARGB, 1, 1, true);
        juce::Graphics sg (scratch);
        const float w = drawWordmark (sg, 0.0f, 0.0f);
        drawWordmark (g, box.getCentreX() - w * 0.5f, box.getY() + 6.0f);
    };
    i.tips = {
        { "Knobs that follow the plugin.", "Many keyboards and controllers put a plugin's first eight controls on their knobs. In LUMN those are SIZE, DENSITY, SPRAY, POSITION, PITCH, TONE, BLOOM and MIX." },
        { "MIDI learn.", "Press MIDI at the top, touch a control, then turn a knob, fader or button on your controller. Or right-click any control and pick MIDI Learn." },
        { "Saved with your set.", "Your knobs come back when you open the set. Right-click a control to forget its knob, or right-click MIDI to forget them all." },
        { "In Ableton Live.", "Set a MIDI track's MIDI To to LUMN's track and its Monitor to In, so the controller reaches LUMN." },
    };
    return i;
}

LumnAudioProcessorEditor::LumnAudioProcessorEditor (LumnAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      source (p.apvts, "source", { "LIVE IN", "SAMPLE" }),
      input (p.apvts, "in_gain", "INPUT"), output (p.apvts, "out_gain", "OUTPUT"),
      presetBar (p), display (p),
      size (p.apvts, "grain_size", "SIZE"), density (p.apvts, "density", "DENSITY"),
      spray (p.apvts, "spray", "SPRAY"), position (p.apvts, "position", "POSITION"),
      shape (p.apvts, "shape"), scan (p.apvts, "scan"),
      pitch (p.apvts, "pitch", "PITCH"), drift (p.apvts, "drift", "DRIFT"), reverse (p.apvts, "reverse", "REVERSE"),
      snap (p.apvts, "snap"), keys (p.apvts, "keys", "KEYS"),
      freeze (p),
      mix (p.apvts, "mix", "MIX"), tone (p.apvts, "tone", "TONE"), bloom (p.apvts, "bloom", "BLOOM"), width (p.apvts, "width", "WIDTH"),
      moods (p),
      playMode (p.apvts, "play_mode"), speed (p.apvts, "speed", "SPEED"), loopLen (p.apvts, "loop_len", "LENGTH"),
      envShape (p),
      attack (p.apvts, "attack", "ATTACK"), decay (p.apvts, "decay", "DECAY"), sustain (p.apvts, "sustain", "SUSTAIN"),
      release (p.apvts, "release", "RELEASE"),
      mpe (p.apvts, "mpe", "MPE"), bendRange (p.apvts, "bend_range"),
      filterType (p.apvts, "filter_type"), cutoff (p.apvts, "cutoff", "CUTOFF"), resonance (p.apvts, "resonance", "RESONANCE"),
      motion (p), macros (p), dragOut (p), keyboard (p),
      about (makeAboutInfo())
{
    setLookAndFeel (&lnf);
    board.setLookAndFeel (&lnf);
    addAndMakeVisible (board);

    for (int i = 0; i < kNumLayers; ++i)
    {
        layers[(size_t) i] = std::make_unique<ParamToggle> (p.apvts, layerId (i), layerLabel (i));
        layers[(size_t) i]->getProperties().set ("fontSize", 10.0f);
        board.addAndMakeVisible (*layers[(size_t) i]);
    }
    for (juce::Component* c : std::initializer_list<juce::Component*> { &source, &input, &output, &presetBar, &display,
                                                                         &size, &density, &spray, &position, &shape, &scan,
                                                                         &pitch, &drift, &reverse, &snap, &keys, &freeze,
                                                                         &mix, &tone, &bloom, &width, &moods,
                                                                         &playMode, &speed, &loopLen, &envShape, &attack, &decay, &sustain, &release,
                                                                         &mpe, &bendRange, &filterType, &cutoff, &resonance, &motion, &macros,
                                                                         &dragOut, &keyboardBtn })
        board.addAndMakeVisible (c);
    board.addChildComponent (keyboard);
    if (LumnAudioProcessor::isInstrument())
    {
        // the instrument plays its own sound from your notes: no input, no source switch, no KEYS switch, no FREEZE
        for (juce::Component* c : std::initializer_list<juce::Component*> { &source, &input, &keys, &freeze }) c->setVisible (false);
        sounds = std::make_unique<SoundsPanel> (p, display);
        board.addAndMakeVisible (*sounds);
    }
    board.addAndMakeVisible (overlay);   // over everything but the About splash
    logoHotspot.setTooltip ("About LUMN: the version, and how to use LUMN with a MIDI controller.");
    logoHotspot.onClick = [this] { about.show(); };
    board.addAndMakeVisible (logoHotspot);
    board.addChildComponent (about);
    seenLearn = p.learnCount();

    source.gap = 4; source.setFontSize (12.0f);
    for (auto* b : source.buttons) b->getProperties().set ("radius", 7.0);
    shape.setFontSize (9.0f); scan.setFontSize (9.0f);

    for (auto* k : { &input, &output })
    {
        k->titleSize = 7.5f; k->valueSize = 8.5f; k->titleH = 12; k->valueH = 13;
    }
    for (auto* k : { &size, &density, &spray, &position, &pitch, &drift, &reverse, &tone, &bloom, &width, &speed, &loopLen, &cutoff, &resonance })
    {
        k->titleSize = 8.0f; k->valueSize = 10.0f; k->titleH = 15; k->valueH = 17; k->brightValue = true;
    }
    for (auto* k : { &attack, &decay, &sustain, &release })
    {
        k->titleSize = 7.0f; k->valueSize = 8.5f; k->titleH = 12; k->valueH = 14; k->brightValue = true;
    }
    mix.titleSize = 9.0f; mix.valueSize = 12.0f; mix.titleH = 16; mix.valueH = 18; mix.brightValue = true;
    tone.format = [] (float v)
    {
        if (std::abs (v) < 5.0f) return juce::String ("Even");
        return juce::String (v < 0.0f ? "Dark " : "Bright ") + juce::String (juce::roundToInt (std::abs (v))) + "%";
    };
    density.format = [] (float v) { return juce::String (v, v < 10.0f ? 1 : 0) + " / s"; };
    drift.format = [] (float v) { return juce::String (juce::roundToInt (v)) + " ct"; };
    const auto seconds = [] (float v) { return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, v < 10.0f ? 1 : 0) + " s"; };
    release.format = seconds; attack.format = seconds; decay.format = seconds;
    sustain.format = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    speed.format = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    loopLen.format = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    resonance.format = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    cutoff.format = [] (float v) { return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v / 1000.0f, v < 10000.0f ? 2 : 1) + " kHz"; };
    playMode.setFontSize (8.5f); playMode.gap = 3;
    filterType.setFontSize (8.5f); filterType.gap = 3;
    mpe.getProperties().set ("fontSize", 8.5f);
    bendRange.format = [] (int i) { return "Bend " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + juce::String (bendRangeSemis (i)) + " st"; };
    bendRange.fontSize = 8.0f;
    styleChip (keyboardBtn, 9.0f);
    keyboardBtn.setClickingTogglesState (false);
    keyboardBtn.setTooltip ("KEYBOARD: opens a keyboard under LUMN, so you can play it with the mouse. Its notes play LUMN just like your MIDI keys.");
    keyboardBtn.onClick = [this] { setKeyboardOpen (! proc.getKeyboardOpen()); };
    keys.getProperties().set ("fontSize", 10.0f);
    snap.format = [] (int i)
    {
        static const char* t[] = { "Off: any pitch", "Major steps", "Minor steps", "Pentatonic steps", "Octaves only" };
        return juce::String (t[juce::jlimit (0, 4, i)]);
    };
    snap.fontSize = 9.0f;

    source.setBounds (474, 26, 212, 28);
    input.setBounds (862, 4, 56, 66);
    output.setBounds (930, 4, 56, 66);
    presetBar.setBounds (16, 80, 968, 26);
    display.setBounds (16, 116, 968, 166);

    {
        int x = 30;
        for (auto* k : { &size, &density, &spray, &position }) { k->setBounds (x, 334, 72, 88); x += 72; }
    }
    shape.setBounds (30, 441, 286, 20);
    scan.setBounds (30, 481, 286, 19);
    {
        int x = 354;
        for (auto* k : { &pitch, &drift, &reverse }) { k->setBounds (x, 334, 72, 88); x += 72; }
    }
    for (int i = 0; i < kNumLayers; ++i) layers[(size_t) i]->setBounds (354 + i * 56, 441, 52, 20);
    snap.setBounds (354, 481, 140, 19);
    keys.setBounds (500, 481, 76, 19);
    freeze.setBounds (600, 296, 152, 210);
    if (sounds != nullptr) sounds->setBounds (600, 296, 152, 210);
    mix.setBounds (828, 306, 90, 110);
    {
        int x = 772;
        for (auto* k : { &tone, &bloom, &width }) { k->setBounds (x, 418, 68, 86); x += 68; }
    }

    // row 2: PLAY, ENVELOPE, FILTER, MOTION
    playMode.setBounds (30, 562, 186, 20);
    speed.setBounds (38, 592, 72, 92);
    loopLen.setBounds (126, 592, 72, 92);
    envShape.setBounds (254, 554, 204, 40);
    {
        int x = 254;
        for (auto* k : { &attack, &decay, &sustain, &release }) { k->setBounds (x, 598, 51, 72); x += 51; }
    }
    mpe.setBounds (254, 674, 44, 16);
    bendRange.setBounds (304, 674, 98, 16);
    filterType.setBounds (496, 562, 144, 20);
    cutoff.setBounds (496, 592, 72, 92);
    resonance.setBounds (568, 592, 72, 92);
    motion.setBounds (664, 516, 320, 180);

    // row 3: MOOD and MACROS, then the info bar, DRAG and KEYBOARD
    moods.setBounds (16, 706, 708, 88);
    macros.setBounds (734, 706, 250, 88);
    dragOut.setBounds (700, 804, 170, 26);
    keyboardBtn.setBounds (878, 804, 106, 26);
    keyboard.setBounds (16, designH + 4, 968, keyboardH - 16);

    setResizable (true, true);
    fitWindow (false);
    startTimerHz (30);
}

LumnAudioProcessorEditor::~LumnAudioProcessorEditor()
{
    stopTimer();
    board.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void LumnAudioProcessorEditor::setKeyboardOpen (bool b)
{
    if (proc.getKeyboardOpen() != b) proc.setKeyboardOpen (b);
    fitWindow (true);
}

void LumnAudioProcessorEditor::fitWindow (bool keepWidth)
{
    const int h = boardH();
    keyboard.setVisible (proc.getKeyboardOpen());
    keyboardBtn.setToggleState (proc.getKeyboardOpen(), juce::dontSendNotification);
    setResizeLimits (designW / 2, h / 2, designW * 2, h * 2);
    getConstrainer()->setFixedAspectRatio ((double) designW / h);
    int w = keepWidth && getWidth() > 0 ? getWidth() : designW;
    if (! keepWidth)
    {
        // start smaller on a short screen, so the whole board fits
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const int room = juce::roundToInt (d->userArea.getHeight() * 0.9);
            if (h > room) w = std::max (designW / 2, room * designW / h);
        }
    }
    setSize (w, juce::roundToInt ((double) w * h / designW));
    resized();
}

void LumnAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / designW;
    const int h = boardH();
    board.setBounds (0, 0, designW, h);
    board.setTransform (juce::AffineTransform::scale (s));
    overlay.setBounds (0, 0, designW, h);
    logoHotspot.setBounds (16, 8, 210, 64);
    about.setBounds (0, 0, designW, designH);
}

void LumnAudioProcessorEditor::paint (juce::Graphics& g) { g.fillAll (col::bg); }

juce::String LumnAudioProcessorEditor::hoverText() const
{
    auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    if (c == nullptr || ! board.isParentOf (c)) return {};
    for (; c != nullptr && c != &board && c != this; c = c->getParentComponent())
        if (auto* t = dynamic_cast<juce::TooltipClient*> (c))
        {
            auto s = t->getTooltip();
            if (s.isNotEmpty()) return s;
        }
    return {};
}

void LumnAudioProcessorEditor::timerCallback()
{
    presetBar.refresh();
    display.update();
    freeze.update();
    moods.update();
    envShape.update();
    motion.update();
    macros.update();
    dragOut.update();
    if (sounds != nullptr) sounds->update();

    auto& e = proc.getEngine();
    const juce::String t1 = juce::String (e.bpm.load(), 1);
    const bool sync = e.hostSync.load();
    const bool smp = proc.inSampleMode();
    const bool kys = proc.keysOn();
    if (kys != inKeys)
    {
        inKeys = kys;
        for (auto* k : { &attack, &decay, &sustain, &release }) k->setAlpha (kys ? 1.0f : 0.45f);
    }
    if (const int m = (int) proc.getPlain ("play_mode"); m != shownMode)
    {
        shownMode = m;
        speed.setAlpha (m == kCloud ? 0.45f : 1.0f);
        loopLen.setAlpha (m == kLoop || m == kBounce ? 1.0f : 0.45f);
        scan.setAlpha (m == kCloud ? 1.0f : 0.45f);
    }
    if (const int f = (int) proc.getPlain ("filter_type"); f != shownFilter)
    {
        shownFilter = f;
        cutoff.setAlpha (f > 0 ? 1.0f : 0.45f);
        resonance.setAlpha (f > 0 ? 1.0f : 0.45f);
    }
    auto i = hoverText();
    const auto now = juce::Time::getMillisecondCounter();
    if (proc.learnCount() != seenLearn) { seenLearn = proc.learnCount(); learnedUntil = now + 4000; }
    const auto waiting = proc.learningParam();
    if (! waiting.empty())
        i = "MIDI LEARN: turn a knob, fader or button on your keyboard to take over " + juce::String (def (waiting).name).toUpperCase()
            + ". Right-click it to cancel.";
    else if (now < learnedUntil && ! proc.lastLearned().empty())
        i = juce::String (def (proc.lastLearned()).name).toUpperCase() + " now follows your keyboard's " + proc.midiLabel (proc.lastLearned()) + "."
            + (proc.isLearning() ? " Touch another control, or press MIDI when you're done." : "");
    else if (i.isEmpty() && proc.isLearning())
        i = "MIDI LEARN is on: touch a control, then turn a knob on your keyboard. Press MIDI again when you're done.";
    if (i.isEmpty() && proc.getPlain ("stop") > 0.5f)
        i = "STOPPED: the cloud is quiet and your sound stays loaded. Press PLAY at the top of the cloud to start it again.";
    else if (i.isEmpty() && e.heldByHost.load())
        i = "FOLLOW: the cloud waits for your DAW to play and fades out when you stop it there. Turn FOLLOW off to keep it going while stopped.";
    if (i.isEmpty() && kys)
        i = e.notesSeen.load() == 0
              ? juce::String ("KEYS: no notes yet. In Ableton, set a MIDI track's MIDI To to this track and LUMN, and its Monitor to In. In the app, pick your keyboard in the audio settings.")
              : juce::String ("KEYS: each note plays the cloud at its pitch, C3 as it is. The ENVELOPE sets how each note swells in and fades after you let go.");
    if (i.isEmpty() && LumnAudioProcessor::isInstrument())
        i = "LUMN INSTRUMENT: pick a sound under SOUNDS or drop in your own, then play it from your keys or the KEYBOARD button. Hover over anything to learn what it does.";
    if (i.isEmpty())
        i = smp ? "SAMPLE: pick a built-in sound or drop a file onto the cloud, then turn SIZE, SPRAY and POSITION. Hover over anything to learn what it does."
                : "Put LUMN on any track and play: it grains the last 8 seconds. HOLD keeps a moment ringing. Hover over anything to learn what it does.";
    if (t1 != tempoText || sync != tempoSync || i != info || smp != inSample)
    {
        tempoText = t1; tempoSync = sync; info = i; inSample = smp;
        board.repaint (juce::Rectangle<int> (700, 4, 150, 60));
        board.repaint (juce::Rectangle<int> (16, 802, 680, 30));
    }

    // MIDI learn marks
    juce::String map;
    if (proc.isLearning() || ! waiting.empty())
        for (const auto& d : paramDefs()) if (auto l = proc.midiLabel (d.id); l.isNotEmpty()) map << d.id << "=" << l << ";";
    if (proc.isLearning() != learning || waiting != learnTarget || map != shownMap)
    {
        learning = proc.isLearning(); learnTarget = waiting; shownMap = map;
        overlay.repaint();
    }
}

void LumnAudioProcessorEditor::LearnOverlay::paint (juce::Graphics& g)
{
    if (! ed.learning && ed.learnTarget.empty()) return;
    std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
    {
        for (auto* ch : c.getChildren())
        {
            if (ch == this || ! ch->isVisible()) continue;
            const auto id = ch->getProperties()["learnId"].toString().toStdString();
            if (id.empty()) { visit (*ch); continue; }
            const bool isTarget = id == ed.learnTarget;
            if (! ed.learning && ! isTarget) continue;
            const auto r = getLocalArea (ch, ch->getLocalBounds()).toFloat().expanded (2.0f);
            g.setColour (col::acc.withAlpha (isTarget ? 0.22f : 0.05f));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (col::acc.withAlpha (isTarget ? 1.0f : 0.5f));
            g.drawRoundedRectangle (r, 6.0f, isTarget ? 1.6f : 1.0f);
            const auto cc = ed.proc.midiLabel (id).upToFirstOccurrenceOf (",", false, false);
            const juce::String tag = isTarget ? juce::String ("TURN A KNOB") : cc;
            if (tag.isNotEmpty())
            {
                const auto f = LnF::inter (W::bold, 6.5f, 0.6f);
                const float tw = juce::GlyphArrangement::getStringWidth (f, tag) + 8.0f;
                const juce::Rectangle<float> tr (r.getRight() - tw, r.getY() - 5.0f, tw, 11.0f);
                g.setColour (col::lo);
                g.fillRoundedRectangle (tr, 3.0f);
                text (g, tr.getCentreX(), tr.getY() + 1.5f, tag, juce::Colours::white, 6.5f, W::bold, 0, 0.6f);
            }
        }
    };
    visit (ed.board);
}

//==============================================================================
void LumnAudioProcessorEditor::paintLogo (juce::Graphics& g) { drawWordmark (g, 24.0f, 16.0f); }

/** The LUMN wordmark with its top-left at (left, top). Returns its width, grains included. */
float LumnAudioProcessorEditor::drawWordmark (juce::Graphics& g, float left, float top)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (LnF::inter (W::displayBlack, 50.0f, 0.5f), "LUMN", 0.0f, 0.0f);
    juce::Path t;
    ga.createPath (t);
    const auto b = t.getBounds();
    t.applyTransform (juce::AffineTransform::translation (left - b.getX(), top - b.getY()));
    const auto tb = t.getBounds();
    // a soft shadow, then the opal gradient
    g.setColour (col::acc.withAlpha (0.10f));
    g.fillPath (t, juce::AffineTransform::translation (0.0f, 2.5f));
    g.setGradientFill (col::opal (tb));
    g.fillPath (t);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.fillRect (tb.getX(), tb.getY() + tb.getHeight() * 0.48f, tb.getWidth(), 1.0f);

    // grains flying off the N, up and to the right, getting smaller
    const float x0 = tb.getRight() + 4.0f, y0 = tb.getBottom() - 12.0f;
    for (int i = 0; i < 9; ++i)
    {
        const float k = (float) i / 8.0f;
        const float x = x0 + k * 40.0f + (i % 2 == 0 ? 0.0f : 3.0f);
        const float y = y0 - k * 26.0f - (i % 3 == 1 ? 4.0f : 0.0f);
        const float r = 4.6f * (1.0f - k * 0.75f);
        g.setColour (col::opalAt (0.2f + k * 0.8f).withAlpha (1.0f - k * 0.45f));
        g.fillEllipse (x - r, y - r, r * 2.0f, r * 2.0f);
    }
    return tb.getWidth() + 4.0f + 46.0f;
}

void LumnAudioProcessorEditor::paintBoard (juce::Graphics& g)
{
    g.fillAll (col::bg);
    paintLogo (g);

    // tagline
    text (g, 250.0f, 20.0f, "GRANULAR TEXTURE ENGINE", col::ink, 10.0f, W::extraBold, -1, 1.7f);
    g.setGradientFill (col::opal ({ 250.0f, 38.0f, 94.0f, 2.0f }));
    g.fillRoundedRectangle (250.0f, 38.0f, 94.0f, 2.0f, 1.0f);
    text (g, 250.0f, 46.0f, juce::CharPointer_UTF8 ("pads \xc2\xb7 risers \xc2\xb7 atmospheres"), col::muted, 9.0f, W::regular);

    // source switch, or the instrument's badge
    if (LumnAudioProcessor::isInstrument())
    {
        text (g, 470.0f, 9.0f, "MODE", col::muted, 7.5f, W::bold, -1, 2.2f);
        drawPanel (g, { 470.0f, 22.0f, 220.0f, 36.0f }, col::panel, col::edge, 9.0f);
        g.setGradientFill (col::opal ({ 478.0f, 28.0f, 204.0f, 24.0f }));
        g.fillRoundedRectangle (478.0f, 28.0f, 204.0f, 24.0f, 7.0f);
        text (g, 580.0f, 33.5f, "INSTRUMENT", juce::Colours::white, 12.0f, W::extraBold, 0, 2.0f);
    }
    else
    {
        text (g, 470.0f, 9.0f, "SOURCE", col::muted, 7.5f, W::bold, -1, 2.2f);
        drawPanel (g, { 470.0f, 22.0f, 220.0f, 36.0f }, col::panel, col::edge, 9.0f);
    }

    // tempo
    text (g, 712.0f, 9.0f, "TEMPO", col::muted, 7.5f, W::bold, -1, 2.2f);
    drawPanel (g, { 712.0f, 22.0f, 124.0f, 36.0f }, col::panel, col::edge, 9.0f);
    g.setColour (tempoSync ? col::acc : col::muted.withAlpha (0.6f));
    g.fillEllipse (722.0f, 30.0f, 6.0f, 6.0f);
    const float bx = text (g, 733.0f, 25.0f, tempoText, col::ink, 12.0f, W::bold);
    text (g, bx + 4.0f, 27.5f, "BPM", col::ink, 9.0f, W::bold);
    text (g, 722.0f, 44.0f, tempoSync ? "SYNCED TO HOST" : "INTERNAL CLOCK", col::muted, 6.5f, W::bold, -1, 1.6f);

    // panels
    drawPanel (g, { 16.0f, 116.0f, 968.0f, 166.0f });
    drawPanel (g, { 16.0f, 296.0f, 314.0f, 210.0f });
    panelTitle (g, 30.0f, 310.0f, "GRAIN", "the size, number and spread of the pieces");
    text (g, 30.0f, 429.0f, "SHAPE", col::muted, 7.5f, W::bold, -1, 2.2f);
    text (g, 30.0f, 469.0f, "SCAN", col::muted, 7.5f, W::bold, -1, 2.2f);

    drawPanel (g, { 340.0f, 296.0f, 250.0f, 210.0f });
    panelTitle (g, 354.0f, 310.0f, "PITCH", "tune it, stack it, or play it from your keys");
    text (g, 354.0f, 429.0f, "LAYERS", col::muted, 7.5f, W::bold, -1, 2.2f);
    text (g, 354.0f, 469.0f, "SNAP", col::muted, 7.5f, W::bold, -1, 2.2f);
    if (! LumnAudioProcessor::isInstrument()) text (g, 500.0f, 469.0f, "PLAY FROM", col::muted, 7.5f, W::bold, -1, 2.2f);

    drawPanel (g, { 600.0f, 296.0f, 152.0f, 210.0f });
    if (! LumnAudioProcessor::isInstrument()) panelTitle (g, 614.0f, 310.0f, "FREEZE");

    drawPanel (g, { 762.0f, 296.0f, 222.0f, 210.0f }, col::soft, col::hi.withAlpha (0.6f));
    panelTitle (g, 776.0f, 310.0f, "MASTER");

    // row 2
    drawPanel (g, { 16.0f, 516.0f, 214.0f, 180.0f });
    panelTitle (g, 30.0f, 530.0f, "PLAY", "how LUMN reads the sound");
    drawPanel (g, { 240.0f, 516.0f, 232.0f, 180.0f });
    panelTitle (g, 254.0f, 530.0f, "ENVELOPE", "each note's swell and fade");
    drawPanel (g, { 482.0f, 516.0f, 172.0f, 180.0f });
    panelTitle (g, 496.0f, 530.0f, "FILTER", "colour the grains");
    drawPanel (g, { 664.0f, 516.0f, 320.0f, 180.0f });

    // row 3
    drawPanel (g, { 16.0f, 706.0f, 708.0f, 88.0f });
    drawPanel (g, { 734.0f, 706.0f, 250.0f, 88.0f }, col::soft, col::hi.withAlpha (0.6f));

    // info bar
    {
        const juce::Rectangle<float> r (16.0f, 804.0f, 676.0f, 26.0f);
        drawPanel (g, r, col::panel, col::edge, 7.0f, false);
        g.setColour (col::acc);
        g.fillEllipse (28.0f, 814.0f, 6.0f, 6.0f);
        g.setColour (col::ink);
        g.setFont (LnF::inter (W::regular, 9.0f));
        g.drawFittedText (info, r.withTrimmedLeft (26.0f).withTrimmedRight (12.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }

    // the drop-down keyboard
    if (proc.getKeyboardOpen()) drawPanel (g, { 16.0f, (float) designH, 968.0f, (float) keyboardH - 12.0f });

    // footer: the company, bottom centre
    drawCompanyLogo (g, 500.0f, 852.0f, 9.0f);
    text (g, 984.0f, 862.0f, "v" JucePlugin_VersionString, col::muted, 7.0f, W::bold, 1, 1.6f);
}
