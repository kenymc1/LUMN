#include "Display.h"
#include "../PluginProcessor.h"

namespace lumn::ui
{
namespace
{
const juce::Rectangle<float> waveArea (14.0f, 36.0f, 940.0f, 92.0f);
constexpr int kTrailFrames = 26;

/** A chord name for the notes held, or the notes themselves. */
juce::String chordName (std::vector<int> notes)
{
    if (notes.empty()) return {};
    std::sort (notes.begin(), notes.end());
    notes.erase (std::unique (notes.begin(), notes.end()), notes.end());
    if (notes.size() == 1) return juce::MidiMessage::getMidiNoteName (notes[0], true, true, 3);
    int mask = 0;
    for (int n : notes) mask |= 1 << ((n - notes[0]) % 12);
    struct Q { int mask; const char* name; };
    static const Q qs[] = { { 0x91, "" }, { 0x89, "m" }, { 0x491, "7" }, { 0x891, "maj7" }, { 0x489, "m7" }, { 0x85, "sus2" },
                            { 0xA1, "sus4" }, { 0x49, "dim" }, { 0x111, "aug" }, { 0x81, "5" } };
    // try each held note as the root
    for (int r : notes)
    {
        int m = 0;
        for (int n : notes) m |= 1 << (((n - r) % 12 + 12) % 12);
        for (auto& q : qs)
            if (m == q.mask) return juce::MidiMessage::getMidiNoteName (r, true, false, 3) + q.name;
    }
    juce::StringArray names;
    for (int n : notes) names.add (juce::MidiMessage::getMidiNoteName (n, true, true, 3));
    return names.joinIntoString (" ");
}
}

Display::Display (LumnAudioProcessor& p) : proc (p)
{
    for (auto* b : { &cloudBtn, &specBtn, &loadBtn })
    {
        styleChip (*b, 8.5f, false);
        b->getProperties().set ("radius", 10.0);
        addAndMakeVisible (b);
    }
    cloudBtn.onClick = [this] { setView (0); };
    specBtn.onClick = [this] { setView (1); };
    loadBtn.onClick = [this] { chooseFile(); };
    cloudBtn.setTooltip ("CLOUD: the sound LUMN reads, where it reads it, and every grain as a dot on its note.");
    specBtn.setTooltip ("SPECTRUM: what comes out of LUMN, low notes on the left, high on the right.");
    loadBtn.setTooltip ("LOAD YOUR OWN: play a WAV, AIFF, FLAC or MP3 of your own. LUMN finds its note. You can also drop a file onto the cloud.");
    setTooltip ("GRAIN CLOUD: the sound LUMN reads, and each grain as a dot. Every note you hold gets its own lane. "
                "Drop a sound file here to play it, or right-click to pick a built-in sound.");
    setView (p.getView());
}

void Display::resized()
{
    loadBtn.setBounds (650, 9, 100, 20);
    cloudBtn.setBounds (756, 9, 64, 20);
    specBtn.setBounds (826, 9, 84, 20);
}

void Display::setView (int v)
{
    view = juce::jlimit (0, 1, v);
    if (proc.getView() != view) proc.setView (view);
    cloudBtn.setToggleState (view == 0, juce::dontSendNotification);
    specBtn.setToggleState (view == 1, juce::dontSendNotification);
    repaint();
}

void Display::update()
{
    if (proc.getView() != view) setView (proc.getView());
    auto& e = proc.getEngine();
    sampleName = proc.hasSample() ? proc.getSampleName() : juce::String();
    engineMode = proc.getEngineMode();
    scan = proc.getPlain ("scan") / 100.0f;
    overviewSeconds = e.copyOverview (overview);
    spread = e.shownSpread.load();

    // where it reads: the newest note's read, or POSITION with no notes
    std::vector<int> held;
    for (auto& sn : e.shownNotes) if (const int nn = sn.load(); nn >= 0) held.push_back (nn);
    float readAt = -1.0f, loudest = 0.0f;
    for (auto& sv : e.shownVoices)
        if (sv.note.load() >= 0 && sv.level.load() > loudest) { loudest = sv.level.load(); readAt = sv.pos.load(); }
    centre = readAt >= 0.0f ? readAt : e.shownPosition.load();
    playingText = held.empty() ? juce::String() : "PLAYING  " + chordName (held);

    // this frame's grains go on the front of the trail
    std::vector<Dot> now;
    const int n = e.numShown.load();
    for (int i = 0; i < n; ++i)
    {
        const auto& s = e.shown[(size_t) i];
        now.push_back ({ s.pos.load(), 60 + juce::roundToInt (s.semis.load()), s.amp.load(), s.size.load() });
    }
    trail.insert (trail.begin(), std::move (now));
    if ((int) trail.size() > kTrailFrames) trail.resize ((size_t) kTrailFrames);

    // one lane per note shown, highest at the top
    std::vector<int> ln;
    for (auto& f : trail) for (auto& d : f) ln.push_back (d.note);
    for (int h : held) ln.push_back (h);
    std::sort (ln.begin(), ln.end(), std::greater<int>());
    ln.erase (std::unique (ln.begin(), ln.end()), ln.end());
    if (ln.size() > 6) ln.resize (6);
    lanes = ln;

    // the spectrum's feed
    int s1, n1, s2, n2;
    const int ready = e.specFifo.getNumReady();
    e.specFifo.prepareToRead (ready, s1, n1, s2, n2);
    auto push = [this] (const float* d, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            fifo[(size_t) fifoPos++] = d[i];
            if (fifoPos == fftSize) fifoPos = 0;
        }
    };
    if (n1 > 0) push (e.specData.data() + s1, n1);
    if (n2 > 0) push (e.specData.data() + s2, n2);
    e.specFifo.finishedRead (n1 + n2);
    if (view == 1)
    {
        for (int i = 0; i < fftSize; ++i) fftData[(size_t) i] = fifo[(size_t) ((fifoPos + i) % fftSize)];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        const double sr = e.getSampleRate();
        for (size_t b = 0; b < bands.size(); ++b)
        {
            const double f0 = 30.0 * std::pow (18000.0 / 30.0, (double) b / bands.size());
            const double f1 = 30.0 * std::pow (18000.0 / 30.0, (double) (b + 1) / bands.size());
            const int k0 = juce::jlimit (1, fftSize / 2 - 1, (int) (f0 / sr * fftSize));
            const int k1 = juce::jlimit (k0 + 1, fftSize / 2, (int) (f1 / sr * fftSize) + 1);
            float m = 0.0f;
            for (int k = k0; k < k1; ++k) m = std::max (m, fftData[(size_t) k]);
            const float db = juce::Decibels::gainToDecibels (m / (float) fftSize * 4.0f, -96.0f) + 4.5f * std::log2 ((float) (f0 / 1000.0) + 0.03f);
            const float v = juce::jlimit (0.0f, 1.0f, (db + 84.0f) / 78.0f);
            bands[b] = v > bands[b] ? v : bands[b] * 0.86f + v * 0.14f;
        }
    }
    repaint();
}

void Display::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    // the title runs in the opal colours
    {
        const auto f = LnF::inter (W::extraBold, 10.5f, 3.0f);
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, "GRAIN CLOUD", 14.0f, 14.0f + f.getAscent());
        juce::Path p; ga.createPath (p);
        g.setColour (col::ink.withAlpha (col::titleShadow));   // a soft shadow so the light title reads on grey
        g.fillPath (p, juce::AffineTransform::translation (0.8f, 0.9f));
        g.setGradientFill (col::opal (p.getBounds()));
        g.fillPath (p);
        juce::String line;
        if (view == 1) line = "what comes out of LUMN, low to high";
        else if (sampleName.isNotEmpty()) line = sampleName + ", every grain shown live";
        else line = "pick a sound under SOUNDS, or drop a file here";
        const float x0 = p.getBounds().getRight() + 16.0f, room = (float) loadBtn.getX() - 12.0f - x0;
        const auto lf = LnF::inter (W::regular, 8.5f);
        if (juce::GlyphArrangement::getStringWidth (lf, line) > room)
        {
            while (line.length() > 4 && juce::GlyphArrangement::getStringWidth (lf, line + "...") > room) line = line.dropLastCharacters (1);
            line = line.trimEnd() + "...";
        }
        text (g, x0, 15.0f, line, col::muted, 8.5f, W::regular);
    }
    if (view == 1) paintSpectrum (g, waveArea);
    else paintCloud (g, waveArea);

    if (dragOver)
    {
        g.setColour (col::soft.withAlpha (0.85f));
        g.fillRoundedRectangle (r.reduced (4.0f), 8.0f);
        g.setColour (col::acc);
        g.drawRoundedRectangle (r.reduced (5.0f), 8.0f, 1.5f);
        text (g, r.getCentreX(), r.getCentreY() - 8.0f, "Drop to play this sound", col::loText, 13.0f, W::bold, 0);
    }
}

void Display::paintCloud (juce::Graphics& g, juce::Rectangle<float> a)
{
    const float midY = a.getCentreY();
    const int n = (int) overview.size();
    if (n > 0 && sampleName.isNotEmpty())
    {
        juce::Path wave;
        const float half = a.getHeight() * 0.48f;
        wave.startNewSubPath (a.getX(), midY);
        for (int i = 0; i < n; ++i)
            wave.lineTo (a.getX() + a.getWidth() * (float) i / (float) (n - 1), midY - half * std::pow (std::min (1.0f, overview[(size_t) i] * 2.0f), 0.6f));
        for (int i = n - 1; i >= 0; --i)
            wave.lineTo (a.getX() + a.getWidth() * (float) i / (float) (n - 1), midY + half * std::pow (std::min (1.0f, overview[(size_t) i] * 2.0f), 0.6f));
        wave.closeSubPath();
        g.setColour (col::wave);
        g.fillPath (wave);
    }
    else
    {
        g.setColour (col::track);
        g.fillRect (a.getX(), midY - 0.5f, a.getWidth(), 1.0f);
        text (g, a.getCentreX(), midY - 22.0f, "Pick a sound under SOUNDS, or drop a file here", col::muted, 11.0f, W::medium, 0);
        return;
    }

    // the read window: thin in TONE, wider in PAD
    const float cx = a.getX() + a.getWidth() * centre;
    const float hw = std::max (engineMode == kPad ? 10.0f : 12.0f, a.getWidth() * spread);
    auto win = juce::Rectangle<float> (cx - hw, a.getY() - 4.0f, hw * 2.0f, a.getHeight() + 8.0f).getIntersection (a.expanded (0.0f, 4.0f));
    g.setColour (col::acc.withAlpha (0.10f));
    g.fillRoundedRectangle (win, 6.0f);
    g.setColour (col::acc.withAlpha (0.35f));
    g.drawRoundedRectangle (win, 6.0f, 1.0f);
    g.setColour (col::lo);
    g.fillRect (cx - 0.75f, a.getY() - 4.0f, 1.5f, a.getHeight() + 8.0f);
    juce::Path mark; mark.addTriangle (cx - 5.0f, a.getY() - 6.0f, cx + 5.0f, a.getY() - 6.0f, cx, a.getY() + 1.0f);
    g.fillPath (mark);
    if (engineMode == kTone && scan > 0.01f && cx < a.getRight() - 120.0f)
    {
        // SCAN moves the read along
        const float len = 24.0f + 60.0f * scan;
        g.drawArrow ({ cx + 8.0f, a.getY() + 6.0f, cx + 8.0f + len, a.getY() + 6.0f }, 1.2f, 7.0f, 6.0f);
        text (g, cx + 14.0f + len, a.getY() + 1.5f, "SCAN", col::loText, 7.0f, W::bold, -1, 1.6f);
    }
    else if (engineMode == kPad && win.getWidth() > 60.0f)
        text (g, win.getCentreX(), win.getBottom() - 12.0f, "PAD", col::loText, 7.0f, W::bold, 0, 1.6f);

    // one lane per note: the newest grains bold, older ones trailing off
    const float laneGap = lanes.size() > 1 ? std::min (22.0f, (a.getHeight() - 20.0f) / (float) (lanes.size() - 1)) : 0.0f;
    const float top = midY - laneGap * (float) (lanes.size() > 0 ? lanes.size() - 1 : 0) * 0.5f;
    auto laneOf = [&] (int note) -> int
    {
        for (size_t i = 0; i < lanes.size(); ++i) if (lanes[i] == note) return (int) i;
        return -1;
    };
    auto laneColour = [&] (int lane)
    {
        // highest blue, lowest pink, as the opal runs
        const float t = lanes.size() > 1 ? 1.0f - (float) lane / (float) (lanes.size() - 1) : 0.5f;
        return col::opalAt (t);
    };
    for (int f = (int) trail.size() - 1; f >= 0; --f)
    {
        const float age = (float) f / (float) kTrailFrames;
        for (const auto& d : trail[(size_t) f])
        {
            const int lane = laneOf (d.note);
            if (lane < 0) continue;
            const float x = a.getX() + a.getWidth() * juce::jlimit (0.0f, 1.0f, d.x);
            const float y = top + laneGap * (float) lane;
            const float rr = juce::jlimit (1.5f, 6.0f, 2.0f + std::sqrt (d.size) * 10.0f) * (1.0f - age * 0.6f);
            g.setColour (laneColour (lane).withAlpha ((0.25f + 0.7f * d.a) * (1.0f - age)));
            g.fillEllipse (x - rr, y - rr, rr * 2.0f, rr * 2.0f);
        }
    }
    // each lane's note on the right
    for (size_t i = 0; i < lanes.size(); ++i)
    {
        const float y = top + laneGap * (float) i;
        const auto nn = juce::MidiMessage::getMidiNoteName (lanes[i], true, true, 3);
        const juce::Rectangle<float> tag (a.getRight() - 26.0f, y - 7.0f, 24.0f, 14.0f);
        g.setColour (col::panel.withAlpha (0.9f));
        g.fillRoundedRectangle (tag, 5.0f);
        text (g, tag.getCentreX(), tag.getY() + 3.0f, nn, col::loText, 7.0f, W::bold, 0, 0.4f);
    }

    // what is playing, bottom left, and the drop hint, bottom right
    if (playingText.isNotEmpty())
    {
        const auto f = LnF::inter (W::bold, 7.5f, 1.6f);
        const float w = juce::GlyphArrangement::getStringWidth (f, playingText) + 24.0f;
        const juce::Rectangle<float> br (a.getX(), a.getBottom() - 4.0f, w, 16.0f);
        g.setColour (col::soft);
        g.fillRoundedRectangle (br, 8.0f);
        text (g, br.getCentreX(), br.getY() + 3.5f, playingText, col::loText, 7.5f, W::bold, 0, 1.6f);
    }
    text (g, a.getRight(), a.getBottom() + 1.0f, "drop any WAV, AIFF or MP3 here to play it", col::muted, 7.5f, W::regular, 1);
}

void Display::paintSpectrum (juce::Graphics& g, juce::Rectangle<float> a)
{
    const int n = (int) bands.size();
    juce::Path area;
    area.startNewSubPath (a.getX(), a.getBottom());
    for (int i = 0; i < n; ++i)
    {
        const float x = a.getX() + a.getWidth() * (float) i / (float) (n - 1);
        area.lineTo (x, a.getBottom() - a.getHeight() * bands[(size_t) i]);
    }
    area.lineTo (a.getRight(), a.getBottom());
    area.closeSubPath();
    g.setGradientFill (col::opal (a, 0.45f));
    g.fillPath (area);
    juce::Path top;
    for (int i = 0; i < n; ++i)
    {
        const float x = a.getX() + a.getWidth() * (float) i / (float) (n - 1);
        const float y = a.getBottom() - a.getHeight() * bands[(size_t) i];
        if (i == 0) top.startNewSubPath (x, y); else top.lineTo (x, y);
    }
    g.setGradientFill (col::opal (a));
    g.strokePath (top, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (auto [hz, label] : { std::pair { 100.0, "100" }, std::pair { 1000.0, "1k" }, std::pair { 10000.0, "10k" } })
    {
        const float x = a.getX() + a.getWidth() * (float) (std::log (hz / 30.0) / std::log (18000.0 / 30.0));
        g.setColour (col::track);
        g.fillRect (x, a.getY(), 1.0f, a.getHeight());
        text (g, x + 4.0f, a.getBottom() - 10.0f, label, col::muted, 7.0f, W::medium);
    }
}

//==============================================================================
bool Display::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (proc.getFormats().findFormatForFileExtension (juce::File (f).getFileExtension()) != nullptr) return true;
    return false;
}

void Display::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    for (auto& f : files)
    {
        const juce::File file (f);
        if (proc.getFormats().findFormatForFileExtension (file.getFileExtension()) == nullptr) continue;
        const auto err = proc.loadSample (file);
        if (err.isNotEmpty()) showError (err);
        if (view != 0) setView (0);
        break;
    }
    repaint();
}

void Display::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    if (sampleName.isEmpty() && view == 0 && waveArea.contains (e.position)) chooseFile();
}

void Display::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    juce::PopupMenu m;
    for (int g = 0; g < kNumGroups; ++g)
    {
        juce::PopupMenu sub;
        for (int b = g * kBuiltinsPerGroup; b < (g + 1) * kBuiltinsPerGroup; ++b)
            sub.addItem (100 + b, juce::String (builtinName (b)) + "   " + builtinLine (b), true, proc.getBuiltin() == b);
        m.addSubMenu (groupName (g), sub);
    }
    m.addSeparator();
    m.addItem (1, "Your own sound file...");
    juce::Component::SafePointer<Display> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->chooseFile();
        if (r >= 100 && r < 100 + kNumBuiltins) safe->proc.selectBuiltin (r - 100);
    });
}

void Display::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Pick a sound for LUMN", juce::File(), proc.getFormats().getWildcardForAllFormats());
    juce::Component::SafePointer<Display> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto f = fc.getResult();
        if (f.existsAsFile())
        {
            const auto err = safe->proc.loadSample (f);
            if (err.isNotEmpty()) safe->showError (err);
        }
    });
}

void Display::showError (const juce::String& message)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "LUMN couldn't load that sound", message);
}
} // namespace lumn::ui
