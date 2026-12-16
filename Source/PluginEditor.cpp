#include "PluginEditor.h"

using namespace lumn;
using namespace lumn::ui;

AboutInfo LumnAudioProcessorEditor::makeAboutInfo()
{
    AboutInfo i;
    i.name = "LUMN";
    i.tagline = "Granular instrument";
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
        { "Knobs that follow the plugin.", "Many keyboards and controllers put a plugin's first eight controls on their knobs. In LUMN those are the eight FX knobs: CUTOFF, RESONANCE, DRIVE, CHORUS, DELAY, REVERB, SHIMMER and WIDTH." },
        { "MIDI learn.", "Press MIDI LEARN, touch a control, then turn a knob, fader or button on your controller. Or right-click any control and pick MIDI Learn." },
        { "Your own sounds.", "Drop a WAV, AIFF, FLAC or MP3 onto the cloud. LUMN finds its note, so every key plays in tune. If it guesses wrong, nudge ROOT in FULL." },
        { "In Ableton Live.", "LUMN is an instrument: put it on a MIDI track and play." },
    };
    return i;
}

namespace
{
    void sizeKnob (Knob& k, float title, float value, int th, int vh)
    {
        k.titleSize = title; k.valueSize = value; k.titleH = th; k.valueH = vh; k.brightValue = true;
    }
    juce::String seconds (float v) { return v < 1.0f ? juce::String (juce::roundToInt (v * 1000.0f)) + " ms" : juce::String (v, v < 10.0f ? 1 : 0) + " s"; }
    juce::String percent (float v) { return juce::String (juce::roundToInt (v)) + "%"; }
    juce::String hz (float v) { return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v / 1000.0f, v < 10000.0f ? 2 : 1) + " kHz"; }
}

LumnAudioProcessorEditor::LumnAudioProcessorEditor (LumnAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      engine (p.apvts, "engine", { "TONE", "PAD" }),
      voices (p.apvts, "voices", "VOICES"), output (p.apvts, "out_gain", "OUTPUT"),
      presetBar (p), display (p), sounds (p, display),
      simple (p),
      sAttack (p.apvts, "attack", "ATTACK"), sRelease (p.apvts, "release", "RELEASE"), sGlide (p.apvts, "glide", "GLIDE"),
      sKeys (p.apvts, "keys_mode"),
      soundBox (p, display), root (p),
      position (p.apvts, "position", "POSITION"), scan (p.apvts, "scan", "SCAN"), formant (p.apvts, "formant", "FORMANT"),
      grain (p.apvts, "grain", "GRAIN"), padSpeed (p.apvts, "pad_speed", "SPEED"), padSize (p.apvts, "pad_size", "SIZE"),
      padJitter (p.apvts, "pad_jitter", "JITTER"), layersAmt (p.apvts, "layers", "LAYERS"),
      scanRate (p.apvts, "scan_rate"),
      unison (p.apvts, "unison", "UNISON"), detune (p.apvts, "detune", "DETUNE"), drift (p.apvts, "drift", "DRIFT"), glide (p.apvts, "glide", "GLIDE"),
      keysMode (p.apvts, "keys_mode"),
      fm (p.apvts, "fm", "FM"), chaos (p.apvts, "chaos", "CHAOS"), noise (p.apvts, "noise", "NOISE"),
      fmRatio (p.apvts, "fm_ratio"),
      envShape (p),
      attack (p.apvts, "attack", "ATTACK"), decay (p.apvts, "decay", "DECAY"), sustain (p.apvts, "sustain", "SUSTAIN"), release (p.apvts, "release", "RELEASE"),
      mpe (p.apvts, "mpe", "MPE"), bendRange (p.apvts, "bend_range"),
      filterType (p.apvts, "filter_type"), fCutoff (p.apvts, "cutoff", "CUTOFF"), fRes (p.apvts, "resonance", "RES"), fEnv (p.apvts, "filter_env", "ENV"),
      motion (p), macros (p),
      delayTime (p.apvts, "delay_time"),
      dragOut (p), keyboard (p),
      about (makeAboutInfo())
{
    setLookAndFeel (&lnf);
    board.setLookAndFeel (&lnf);
    addAndMakeVisible (board);
    page = p.getPage();

    for (int i = 0; i < 8; ++i)
    {
        fx[(size_t) i] = std::make_unique<Knob> (p.apvts, fxRowId (i));
        sizeKnob (*fx[(size_t) i], 8.0f, 10.0f, 15, 17);
    }
    for (int i = 0; i < kNumOctaves; ++i)
    {
        octaves[(size_t) i] = std::make_unique<ParamToggle> (p.apvts, octaveId (i), octaveLabel (i));
        octaves[(size_t) i]->getProperties().set ("fontSize", 8.5f);
    }

    simpleOnly = { &simple, &sAttack, &sRelease, &sGlide, &sKeys };
    fullOnly = { &soundBox, &ownFile, &root, &position, &scan, &formant, &grain, &padSpeed, &padSize, &padJitter, &layersAmt, &scanRate,
                 &unison, &detune, &drift, &glide, &keysMode, &fm, &chaos, &noise, &fmRatio,
                 &envShape, &attack, &decay, &sustain, &release, &mpe, &bendRange, &filterType, &fCutoff, &fRes, &fEnv, &motion, &macros };
    for (auto& o : octaves) fullOnly.push_back (o.get());
    toneOnly = { &scan, &formant, &grain, &scanRate };
    padOnly = { &padSpeed, &padSize, &padJitter };

    for (juce::Component* c : std::initializer_list<juce::Component*> { &engine, &voices, &output, &presetBar, &display, &simpleBtn, &fullBtn, &sounds,
                                                                         &delayTime, &learnBtn, &dragOut, &keyboardBtn })
        board.addAndMakeVisible (c);
    for (auto& k : fx) board.addAndMakeVisible (*k);
    for (auto* c : simpleOnly) board.addChildComponent (c);
    for (auto* c : fullOnly) board.addChildComponent (c);
    board.addChildComponent (keyboard);
    board.addAndMakeVisible (themePicker);
    seenThemeChanges = col::themeChanges();
    board.addAndMakeVisible (overlay);   // over everything but the About splash
    logoHotspot.setTooltip ("About LUMN: the version, and how to use LUMN with a MIDI controller.");
    logoHotspot.onClick = [this] { about.show(); };
    board.addAndMakeVisible (logoHotspot);
    board.addChildComponent (about);
    seenLearn = p.learnCount();

    // ---- looks
    engine.gap = 4; engine.setFontSize (13.0f);
    for (auto* b : engine.buttons) b->getProperties().set ("radius", 8.0);
    sizeKnob (voices, 7.5f, 8.5f, 12, 13);
    sizeKnob (output, 7.5f, 8.5f, 12, 13);
    voices.format = [] (float v) { return juce::String (juce::roundToInt (v)) + (v < 1.5f ? " NOTE" : " POLY"); };
    for (auto* b : { &simpleBtn, &fullBtn })
    {
        styleChip (*b, 11.0f);
        b->getProperties().set ("radius", 8.0);
        b->setClickingTogglesState (false);
    }
    simpleBtn.setTooltip ("SIMPLE: five big knobs, each moving several controls at once.");
    fullBtn.setTooltip ("FULL: every control. Nothing you set in SIMPLE is lost.");
    simpleBtn.onClick = [this] { setPage (0); };
    fullBtn.onClick = [this] { setPage (1); };

    for (auto* k : { &sAttack, &sRelease }) sizeKnob (*k, 8.0f, 10.5f, 15, 18);
    sizeKnob (sGlide, 7.5f, 9.0f, 12, 14);
    for (auto* k : { &position, &scan, &formant, &grain, &padSpeed, &padSize, &padJitter, &layersAmt, &unison, &detune, &drift, &glide,
                     &fm, &chaos, &noise, &fCutoff, &fRes, &fEnv })
        sizeKnob (*k, 7.5f, 9.5f, 14, 16);
    for (auto* k : { &attack, &decay, &sustain, &release }) sizeKnob (*k, 7.0f, 8.5f, 12, 14);
    for (auto* k : { &sAttack, &sRelease, &attack, &decay, &release, &sGlide, &glide })
        k->format = [k] (float v) { return k->id == "glide" && v < 1.0f ? juce::String ("Off") : seconds (k->id == "glide" ? v / 1000.0f : v); };
    sustain.format = percent;
    for (int i = 0; i < 8; ++i)
    {
        auto& k = *fx[(size_t) i];
        const auto id = k.id;
        if (id == "cutoff") k.format = hz;
        else k.format = percent;
    }
    fCutoff.format = hz;
    fRes.format = percent;
    fEnv.format = [] (float v) { const int i = juce::roundToInt (v); return (i > 0 ? "+" : "") + juce::String (i) + "%"; };
    position.format = percent;
    scan.format = [] (float v) { return v < 0.5f ? juce::String ("hold") : percent (v); };
    formant.format = [] (float v) { const int i = juce::roundToInt (v); return (i > 0 ? "+" : "") + juce::String (i) + " st"; };
    grain.format = [] (float v) { return juce::String (v, 1) + " cycles"; };
    padSpeed.format = percent;
    padSize.format = [] (float v) { return juce::String (juce::roundToInt (v)) + " ms"; };
    padJitter.format = percent;
    layersAmt.format = percent;
    unison.format = [] (float v) { return juce::String (juce::roundToInt (v)); };
    detune.format = [] (float v) { return juce::String (juce::roundToInt (v)) + " ct"; };
    drift.format = percent;
    fm.format = percent; chaos.format = percent; noise.format = percent;

    for (auto* c : { &sKeys, &keysMode, &scanRate, &filterType }) { c->setFontSize (8.5f); c->gap = 4; }
    fmRatio.setFontSize (7.5f); fmRatio.gap = 2;
    mpe.getProperties().set ("fontSize", 8.5f);
    bendRange.format = [] (int i) { return "Bend " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + juce::String (bendRangeSemis (i)) + " st"; };
    bendRange.fontSize = 8.0f;
    delayTime.format = [] (int i) { return "Echo " + juce::String (delayTimes()[(size_t) i]); };
    delayTime.fontSize = 8.0f;
    styleChip (ownFile, 8.5f);
    ownFile.setTooltip ("YOUR OWN FILE: play a WAV, AIFF, FLAC or MP3 of your own. LUMN finds its note. You can also drop one onto the cloud.");
    ownFile.onClick = [this] { display.chooseFile(); };
    styleChip (learnBtn, 9.0f);
    learnBtn.setClickingTogglesState (false);
    learnBtn.setTooltip ("MIDI LEARN: touch a control, then turn a knob on your controller. Press again when you're done.");
    learnBtn.onClick = [this] { proc.setLearning (! proc.isLearning()); };
    styleChip (keyboardBtn, 9.0f);
    keyboardBtn.setClickingTogglesState (false);
    keyboardBtn.setTooltip ("KEYBOARD: opens a keyboard under LUMN, so you can play it with the mouse.");
    keyboardBtn.onClick = [this] { setKeyboardOpen (! proc.getKeyboardOpen()); };

    // ---- the fixed parts
    engine.setBounds (474, 26, 212, 28);
    voices.setBounds (862, 4, 56, 66);
    output.setBounds (930, 4, 56, 66);
    presetBar.setBounds (16, 80, 968, 26);
    display.setBounds (16, 116, 968, 140);
    simpleBtn.setBounds (16, 268, 88, 28);
    fullBtn.setBounds (110, 268, 88, 28);
    sounds.setBounds (482, 268, 502, 28);

    // SIMPLE
    simple.setBounds (16, 308, 760, 264);
    sAttack.setBounds (802, 340, 80, 94);
    sRelease.setBounds (890, 340, 80, 94);
    sKeys.setBounds (800, 460, 170, 22);
    sGlide.setBounds (800, 494, 64, 70);

    // FULL row 1
    soundBox.setBounds (30, 350, 162, 28);
    ownFile.setBounds (30, 404, 162, 22);
    root.setBounds (30, 448, 162, 22);
    {
        int x = 228;
        for (auto* k : { &position, &scan, &formant, &grain, &layersAmt }) { k->setBounds (x, 344, 68, 86); x += 68; }
        x = 228 + 68;
        for (auto* k : { &padSpeed, &padSize, &padJitter }) { k->setBounds (x, 344, 68, 86); x += 68; }
    }
    scanRate.setBounds (230, 450, 156, 20);
    unison.setBounds (596, 344, 48, 86);
    detune.setBounds (644, 344, 48, 86);
    drift.setBounds (692, 344, 48, 86);
    glide.setBounds (740, 344, 48, 86);
    keysMode.setBounds (600, 450, 182, 20);
    fm.setBounds (814, 344, 54, 86);
    chaos.setBounds (868, 344, 54, 86);
    noise.setBounds (922, 344, 54, 86);
    fmRatio.setBounds (818, 450, 156, 20);
    // FULL row 2
    envShape.setBounds (30, 528, 246, 40);
    {
        int x = 30;
        for (auto* k : { &attack, &decay, &sustain, &release }) { k->setBounds (x, 574, 62, 70); x += 62; }
    }
    mpe.setBounds (30, 648, 44, 16);
    bendRange.setBounds (80, 648, 100, 16);
    filterType.setBounds (314, 528, 182, 20);
    fCutoff.setBounds (312, 560, 62, 86);
    fRes.setBounds (374, 560, 62, 86);
    fEnv.setBounds (436, 560, 62, 86);
    motion.setBounds (520, 490, 320, 180);
    macros.setBounds (850, 490, 134, 180);

    setResizable (true, true);
    layout();
    fitWindow (false);
    startTimerHz (30);
}

LumnAudioProcessorEditor::~LumnAudioProcessorEditor()
{
    stopTimer();
    board.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void LumnAudioProcessorEditor::setPage (int p)
{
    p = juce::jlimit (0, 1, p);
    if (proc.getPage() != p) proc.setPage (p);
    if (p == page && getWidth() > 0) return;
    page = p;
    layout();
    fitWindow (true);
}

/** Shows the page's controls and puts the FX row, info bar and keyboard under it. */
void LumnAudioProcessorEditor::layout()
{
    simpleBtn.setToggleState (page == 0, juce::dontSendNotification);
    fullBtn.setToggleState (page == 1, juce::dontSendNotification);
    for (auto* c : simpleOnly) c->setVisible (page == 0);
    for (auto* c : fullOnly) c->setVisible (page == 1);
    shownEngine = -1;   // the next tick sorts out TONE and PAD

    const int t = fxTop();
    for (int i = 0; i < 8; ++i) fx[(size_t) i]->setBounds (36 + i * 118, t + 46, 84, 82);
    delayTime.setBounds (740, t + 12, 110, 20);
    learnBtn.setBounds (860, t + 11, 110, 22);
    const int ib = t + 148;
    dragOut.setBounds (700, ib, 170, 26);
    keyboardBtn.setBounds (878, ib, 106, 26);
    keyboard.setBounds (16, pageH() + 4, 968, keyboardH - 16);
    themePicker.setBounds (16, pageH() - 34, 120, 24);
    board.repaint();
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
    getConstrainer()->setFixedAspectRatio (0.0);
    setResizeLimits (designW / 2, h / 2, designW * 2, h * 2);
    getConstrainer()->setFixedAspectRatio ((double) designW / h);
    int w = keepWidth && getWidth() > 0 ? getWidth() : designW;
    // keep the whole board on a short screen
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const int room = juce::roundToInt (d->userArea.getHeight() * 0.9);
        if (juce::roundToInt ((double) w * h / designW) > room) w = std::max (designW / 2, room * designW / h);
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
    about.setBounds (0, 0, designW, pageH());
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
    if (col::themeChanges() != seenThemeChanges) applyThemeChange();
    if (proc.getPage() != page) setPage (proc.getPage());
    presetBar.refresh();
    display.update();
    sounds.update();
    if (page == 0) simple.update();
    else
    {
        soundBox.update();
        root.update();
        envShape.update();
        motion.update();
        macros.update();
    }
    dragOut.update();
    learnBtn.setToggleState (proc.isLearning(), juce::dontSendNotification);

    // TONE and PAD show their own controls
    if (const int em = proc.getEngineMode(); em != shownEngine)
    {
        shownEngine = em;
        for (auto* c : toneOnly) c->setVisible (page == 1 && em == kTone);
        for (auto* c : padOnly) c->setVisible (page == 1 && em == kPad);
        for (juce::Component* c : std::initializer_list<juce::Component*> { &fm, &fmRatio }) c->setAlpha (em == kPad ? 0.45f : 1.0f);
        // the octave layers sit under the knobs, after SCAN RATE in TONE
        const int x0 = em == kTone ? 394 : 230;
        for (int i = 0; i < kNumOctaves; ++i) octaves[(size_t) i]->setBounds (x0 + i * 34, 450, 30, 20);
        board.repaint();
    }
    if (const int f = (int) proc.getPlain ("filter_type"); f != shownFilter)
    {
        shownFilter = f;
        fRes.setAlpha (f == kVowel ? 0.45f : 1.0f);
    }

    auto& e = proc.getEngine();
    const juce::String t1 = juce::String (e.bpm.load(), 1);
    const bool sync = e.hostSync.load();
    auto i = hoverText();
    const auto now = juce::Time::getMillisecondCounter();
    if (proc.learnCount() != seenLearn) { seenLearn = proc.learnCount(); learnedUntil = now + 4000; }
    const auto waiting = proc.learningParam();
    if (! waiting.empty())
        i = "MIDI LEARN: turn a knob, fader or button on your keyboard to take over " + juce::String (def (waiting).name).toUpperCase()
            + ". Right-click it to cancel.";
    else if (now < learnedUntil && ! proc.lastLearned().empty())
        i = juce::String (def (proc.lastLearned()).name).toUpperCase() + " now follows your keyboard's " + proc.midiLabel (proc.lastLearned()) + "."
            + (proc.isLearning() ? " Touch another control, or press MIDI LEARN when you're done." : "");
    else if (i.isEmpty() && proc.isLearning())
        i = "MIDI LEARN is on: touch a control, then turn a knob on your keyboard. Press MIDI LEARN again when you're done.";
    if (i.isEmpty() && ! proc.hasSample())
        i = "No sound loaded: pick one under SOUNDS, or drop a WAV, AIFF or MP3 onto the cloud.";
    if (i.isEmpty() && e.notesSeen.load() == 0)
        i = "Play a note on your keys, or press KEYBOARD to play with the mouse. Hover over anything to learn what it does.";
    if (i.isEmpty())
        i = page == 0 ? "SIMPLE: turn a big knob to move several controls at once. Tap FULL to fine tune."
                      : "FULL: every control. The 8 FX knobs stay the same in both views.";
    if (t1 != tempoText || sync != tempoSync || i != info)
    {
        tempoText = t1; tempoSync = sync; info = i;
        board.repaint (juce::Rectangle<int> (700, 4, 150, 60));
        board.repaint (juce::Rectangle<int> (16, fxTop() + 146, 680, 30));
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

//============================================================================== colour themes
/** Another window (or this one) picked a new theme: repaint everything in it. */
void LumnAudioProcessorEditor::applyThemeChange()
{
    seenThemeChanges = col::themeChanges();
    lnf.refreshColours();
    keyboard.refreshColours();
    board.sendLookAndFeelChange();
    repaint();
    board.repaint();
}

int LumnAudioProcessorEditor::ThemePicker::hit (juce::Point<float> p) const
{
    for (int i = 0; i < col::numThemes; ++i)
    {
        const juce::Point<float> c (swatchX0 + (float) i * swatchStep, (float) getHeight() * 0.5f);
        if (p.getDistanceFrom (c) <= swatchR + 3.0f) return i;
    }
    return -1;
}

void LumnAudioProcessorEditor::ThemePicker::paint (juce::Graphics& g)
{
    const float cy = (float) getHeight() * 0.5f;
    text (g, 2.0f, cy - 4.5f, "COLOR", col::muted, 7.0f, W::bold, -1, 1.6f);
    const int cur = col::currentTheme();
    for (int i = 0; i < col::numThemes; ++i)
    {
        const auto& t = col::theme (i);
        const juce::Point<float> c (swatchX0 + (float) i * swatchStep, cy);
        const auto r = juce::Rectangle<float> (swatchR * 2.0f, swatchR * 2.0f).withCentre (c);
        // the theme's background, with its panel colour as the top half
        g.setColour (t.bg);
        g.fillEllipse (r);
        juce::Path top;
        top.addPieSegment (r, juce::MathConstants<float>::pi * 1.5f, juce::MathConstants<float>::pi * 2.5f, 0.0f);
        g.setColour (t.panel);
        g.fillPath (top);
        if (i == cur)
        {
            g.setGradientFill (col::opal (r.expanded (2.5f)));
            g.drawEllipse (r.expanded (2.0f), 2.0f);
        }
        else
        {
            g.setColour (i == hover ? col::acc : col::ink.withAlpha (0.35f));
            g.drawEllipse (r, 1.0f);
        }
    }
}

void LumnAudioProcessorEditor::ThemePicker::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    if (const int h = hit (e.position); h >= 0) col::chooseTheme (h);
}

void LumnAudioProcessorEditor::ThemePicker::mouseMove (const juce::MouseEvent& e)
{
    if (const int h = hit (e.position); h != hover) { hover = h; repaint(); }
}

juce::String LumnAudioProcessorEditor::ThemePicker::getTooltip()
{
    const int h = hover >= 0 ? hover : col::currentTheme();
    return juce::String ("COLOR: ") + col::theme (h).name + ". Click a swatch to change LUMN's colors. Every LUMN window changes, and LUMN remembers your pick.";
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
    auto label = [&] (float x, float y, const juce::String& t) { text (g, x, y, t, col::muted, 7.5f, W::bold, -1, 2.2f); };

    // tagline
    text (g, 250.0f, 20.0f, "GRANULAR INSTRUMENT", col::ink, 10.0f, W::extraBold, -1, 1.7f);
    g.setGradientFill (col::opal ({ 250.0f, 38.0f, 94.0f, 2.0f }));
    g.fillRoundedRectangle (250.0f, 38.0f, 94.0f, 2.0f, 1.0f);
    text (g, 250.0f, 46.0f, "any sound, played like a synth", col::muted, 9.0f, W::regular);

    // engine
    label (470.0f, 9.0f, "ENGINE");
    drawPanel (g, { 470.0f, 22.0f, 220.0f, 36.0f }, col::panel, col::edge, 9.0f);
    text (g, 580.0f, 62.0f, juce::CharPointer_UTF8 ("TONE plays it as a synth \xc2\xb7 PAD holds it smooth"), col::muted, 7.0f, W::regular, 0);

    // tempo
    label (712.0f, 9.0f, "TEMPO");
    drawPanel (g, { 712.0f, 22.0f, 124.0f, 36.0f }, col::panel, col::edge, 9.0f);
    g.setColour (tempoSync ? col::acc : col::muted.withAlpha (0.6f));
    g.fillEllipse (722.0f, 30.0f, 6.0f, 6.0f);
    const float bx = text (g, 733.0f, 25.0f, tempoText, col::ink, 12.0f, W::bold);
    text (g, bx + 4.0f, 27.5f, "BPM", col::ink, 9.0f, W::bold);
    text (g, 722.0f, 44.0f, tempoSync ? "SYNCED TO HOST" : "INTERNAL CLOCK", col::muted, 6.5f, W::bold, -1, 1.6f);

    // the cloud's panel, and the row under it
    drawPanel (g, { 16.0f, 116.0f, 968.0f, 140.0f });
    g.setColour (col::muted);
    g.setFont (LnF::inter (W::regular, 8.5f));
    g.drawFittedText (page == 0 ? "Five big knobs, each moves several controls." : "Every control. Nothing you set in SIMPLE is lost.",
                      { 210, 268, 210, 28 }, juce::Justification::centredLeft, 2, 0.85f);
    label (432.0f, 278.0f, "SOUNDS");

    const bool pad = proc.getEngineMode() == kPad;
    if (page == 0)
    {
        drawPanel (g, { 16.0f, 308.0f, 760.0f, 264.0f });
        drawPanel (g, { 786.0f, 308.0f, 198.0f, 264.0f }, col::soft, col::hi.withAlpha (0.6f));
        panelTitle (g, 800.0f, 322.0f, "PLAY");
        text (g, 970.0f, 324.0f, "how notes start and end", col::muted, 7.5f, W::regular, 1);
        label (800.0f, 448.0f, "KEYS");
        text (g, 874.0f, 518.0f, "slides between", col::muted, 8.0f, W::regular);
        text (g, 874.0f, 530.0f, "the notes you play", col::muted, 8.0f, W::regular);
    }
    else
    {
        drawPanel (g, { 16.0f, 308.0f, 190.0f, 172.0f });
        panelTitle (g, 30.0f, 322.0f, "SOUND", "what the grains read");
        text (g, 30.0f, 388.0f, "36 built-in sounds in six groups", col::muted, 7.5f, W::regular);
        label (30.0f, 436.0f, "ROOT");

        drawPanel (g, { 216.0f, 308.0f, 360.0f, 172.0f });
        panelTitle (g, 230.0f, 322.0f, pad ? "PAD" : "TONE", pad ? "the sound itself, held smooth and tuned" : "a thin slice of the sound, played at your note");
        if (! pad) label (230.0f, 438.0f, "SCAN RATE");
        label (pad ? 230.0f : 394.0f, 438.0f, "OCTAVE LAYERS");

        drawPanel (g, { 586.0f, 308.0f, 210.0f, 172.0f });
        panelTitle (g, 600.0f, 322.0f, "VOICES", "stack it, spread it, glide it");
        label (600.0f, 438.0f, "KEYS");

        drawPanel (g, { 806.0f, 308.0f, 178.0f, 172.0f });
        panelTitle (g, 820.0f, 322.0f, "GRIT", pad ? "FM works in TONE" : "growl it, FM it");
        label (820.0f, 438.0f, "FM RATIO");

        drawPanel (g, { 16.0f, 490.0f, 274.0f, 180.0f });
        panelTitle (g, 30.0f, 504.0f, "ENVELOPE", "each note's swell and fade");
        drawPanel (g, { 300.0f, 490.0f, 210.0f, 180.0f });
        panelTitle (g, 314.0f, 504.0f, "FILTER", "shape the tone");
        drawPanel (g, { 520.0f, 490.0f, 320.0f, 180.0f });
        drawPanel (g, { 850.0f, 490.0f, 134.0f, 180.0f }, col::soft, col::hi.withAlpha (0.6f));
    }

    // FX: the eight knobs your controller lands on
    const float t = (float) fxTop();
    drawPanel (g, { 16.0f, t, 968.0f, 136.0f });
    panelTitle (g, 30.0f, t + 14.0f, "FX", "on everything LUMN plays, and the 8 knobs on your keyboard land here");
    for (int i = 0; i < 8; ++i)
    {
        const auto kb = fx[(size_t) i]->getBounds().toFloat();
        const juce::Rectangle<float> badge (kb.getX() - 2.0f, kb.getBottom() - 15.0f, 13.0f, 13.0f);
        g.setGradientFill (col::opal (badge));
        g.fillRoundedRectangle (badge, 3.0f);
        text (g, badge.getCentreX(), badge.getY() + 2.0f, juce::String (i + 1), juce::Colours::white, 8.0f, W::extraBold, 0);
    }

    // info bar
    {
        const juce::Rectangle<float> r (16.0f, t + 148.0f, 676.0f, 26.0f);
        drawPanel (g, r, col::panel, col::edge, 7.0f, false);
        g.setColour (col::acc);
        g.fillEllipse (28.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (col::ink);
        g.setFont (LnF::inter (W::regular, 9.0f));
        g.drawFittedText (info, r.withTrimmedLeft (26.0f).withTrimmedRight (12.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }

    // the drop-down keyboard
    if (proc.getKeyboardOpen()) drawPanel (g, { 16.0f, (float) pageH(), 968.0f, (float) keyboardH - 12.0f });

    // footer: the company, bottom centre
    const float fy = (float) pageH() - 30.0f;
    drawCompanyLogo (g, 500.0f, fy, 9.0f);
    text (g, 984.0f, fy + 10.0f, "v" JucePlugin_VersionString, col::muted, 7.0f, W::bold, 1, 1.6f);
}
