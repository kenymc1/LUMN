#include "Display.h"
#include "../PluginProcessor.h"

namespace lumn::ui
{
namespace
{
float hash01 (float x)
{
    const float s = std::sin (x * 12.9898f + 78.233f) * 43758.5453f;
    return s - std::floor (s);
}
const juce::Rectangle<float> waveArea (14.0f, 36.0f, 940.0f, 118.0f);
}

Display::Display (LumnAudioProcessor& p)
    : proc (p), stopBtn (p.apvts, "stop", "STOP"), followBtn (p.apvts, "follow", "FOLLOW")
{
    for (auto* b : { &stopBtn, &followBtn })
    {
        styleChip (*b, 8.5f, false);
        b->getProperties().set ("radius", 10.0);
        addAndMakeVisible (b);
    }
    for (auto* b : { &cloudBtn, &specBtn, &loadBtn, &clearBtn })
    {
        styleChip (*b, 8.5f, false);
        b->getProperties().set ("radius", 10.0);
        addAndMakeVisible (b);
    }
    cloudBtn.onClick = [this] { setView (0); };
    specBtn.onClick = [this] { setView (1); };
    loadBtn.onClick = [this] { showLoadMenu (false); };
    clearBtn.onClick = [this] { clearSound(); };
    clearBtn.setTooltip ("CLEAR: unloads the sound, so SAMPLE goes quiet until you load another. UNDO brings it back.");
    cloudBtn.setTooltip ("CLOUD: the sound LUMN reads from, the window it reads, and every grain as a dot.");
    specBtn.setTooltip ("SPECTRUM: what comes out of LUMN, low notes on the left, high on the right.");
    loadBtn.setTooltip ("LOAD SOUND: pick one of LUMN's built-in sounds, or a WAV, AIFF, FLAC or MP3 of your own. You can also drop a file onto the cloud.");
    followBtn.setVisible (! LumnAudioProcessor::isInstrument());
    setTooltip ("GRAIN CLOUD: each dot is a grain. Higher dots are tuned higher, bigger dots last longer, hollow dots play backwards. Drop a sound file here to grain it, or right-click to load or clear one.");
    setView (p.getView());
}

void Display::resized()
{
    // STOP and FOLLOW sit next to CLEAR and LOAD SOUND, or take their place in LIVE IN
    const int x = sample ? 430 : 588;
    stopBtn.setBounds (x, 9, 56, 20);
    followBtn.setBounds (x + 60, 9, 62, 20);
    clearBtn.setBounds (566, 9, 54, 20);
    loadBtn.setBounds (624, 9, 90, 20);
    cloudBtn.setBounds (720, 9, 64, 20);
    specBtn.setBounds (790, 9, 84, 20);
}

void Display::setView (int v)
{
    view = juce::jlimit (0, 1, v);
    if (proc.getView() != view) proc.setView (view);
    cloudBtn.setToggleState (view == 0, juce::dontSendNotification);
    specBtn.setToggleState (view == 1, juce::dontSendNotification);
    repaint();
}

bool Display::sampleMode() const { return proc.inSampleMode(); }

void Display::update()
{
    if (proc.getView() != view) setView (proc.getView());
    auto& e = proc.getEngine();
    if (const bool sm = sampleMode(); sm != sample) { sample = sm; resized(); }
    loadBtn.setVisible (sample);
    clearBtn.setVisible (sample && proc.hasSample());
    frozen = proc.getPlain ("freeze") > 0.5f;
    sampleName = proc.getSampleName();
    stopped = proc.getPlain ("stop") > 0.5f;
    running = e.running.load();
    waitingForHost = e.heldByHost.load();
    stopBtn.setButtonText (stopped ? "PLAY" : "STOP");
    stopBtn.setTooltip (stopped ? "PLAY: starts the cloud again."
                                : "STOP: fades the cloud and its tail out and keeps it quiet, sound still loaded. Press again to PLAY. Your dry sound still passes.");
    keysText = {};
    if (proc.keysOn())
    {
        juce::StringArray held;
        for (auto& sn : e.shownNotes)
            if (const int nn = sn.load(); nn >= 0) held.addIfNotAlreadyThere (juce::MidiMessage::getMidiNoteName (nn, true, true, 3));
        keysText = held.isEmpty() ? juce::String ("KEYS  PLAY A NOTE") : "KEYS  " + held.joinIntoString (" ");
    }
    filled = e.filledSeconds.load();
    centre = e.shownCentre.load();
    spread = e.shownSpread.load();
    overviewSeconds = e.copyOverview (overview);

    dots.clear();
    const int n = e.numShown.load();
    for (int i = 0; i < n; ++i)
    {
        const auto& s = e.shown[(size_t) i];
        const float pos = s.pos.load();
        const float semis = s.semis.load();
        const float jitter = hash01 (pos * 977.0f + semis) * 2.0f - 1.0f;
        const float y = 0.5f - juce::jlimit (-0.42f, 0.42f, semis / 60.0f + jitter * 0.22f);
        const float r = juce::jlimit (2.0f, 9.0f, 2.0f + std::sqrt (s.size.load()) * 9.0f);
        dots.push_back ({ pos, y, r, s.amp.load(), s.rev.load() });
    }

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
        g.setGradientFill (col::opal (p.getBounds()));
        g.fillPath (p);
        juce::String line;
        if (stopped) line = "stopped. Press PLAY to start it again";
        else if (waitingForHost) line = "waiting for your DAW to play (FOLLOW is on)";
        else if (view == 1) line = "what comes out of LUMN, low to high";
        else if (sample) line = sampleName.isNotEmpty() ? sampleName + ", every grain shown live" : "pick a built-in sound, drop a file here, or press LOAD SOUND";
        else line = "the last 8 seconds it heard, every grain shown live";
        // keep it clear of the buttons on the right
        const float x0 = p.getBounds().getRight() + 16.0f, room = (float) stopBtn.getX() - 12.0f - x0;
        const auto lf = LnF::inter (W::regular, 8.5f);
        if (juce::GlyphArrangement::getStringWidth (lf, line) > room)
        {
            while (line.length() > 4 && juce::GlyphArrangement::getStringWidth (lf, line + "...") > room) line = line.dropLastCharacters (1);
            line = line.trimEnd() + "...";
        }
        text (g, x0, 15.0f, line, stopped || waitingForHost ? col::lo : col::muted, 8.5f, stopped || waitingForHost ? W::bold : W::regular);
        // a thin line between play controls and the sound controls
        if (sample)
        {
            g.setColour (col::edge);
            g.fillRect ((float) followBtn.getRight() + 7.0f, 12.0f, 1.0f, 14.0f);
        }
    }
    if (view == 1) paintSpectrum (g, waveArea);
    else paintCloud (g, waveArea);

    if ((stopped || waitingForHost) && ! running)
    {
        const juce::String msg = stopped ? "STOPPED" : "WAITING FOR YOUR DAW";
        const auto f = LnF::inter (W::extraBold, 9.0f, 2.0f);
        const float w = juce::GlyphArrangement::getStringWidth (f, msg) + 36.0f;
        const juce::Rectangle<float> pill (waveArea.getCentreX() - w * 0.5f, waveArea.getCentreY() - 13.0f, w, 26.0f);
        g.setColour (col::panel.withAlpha (0.92f));
        g.fillRoundedRectangle (pill, 13.0f);
        g.setColour (col::edge);
        g.drawRoundedRectangle (pill, 13.0f, 1.0f);
        text (g, pill.getCentreX(), pill.getY() + 7.5f, msg, col::lo, 9.0f, W::extraBold, 0, 2.0f);
    }

    if (dragOver)
    {
        g.setColour (col::soft.withAlpha (0.85f));
        g.fillRoundedRectangle (r.reduced (4.0f), 8.0f);
        g.setColour (col::acc);
        g.drawRoundedRectangle (r.reduced (5.0f), 8.0f, 1.5f);
        text (g, r.getCentreX(), r.getCentreY() - 8.0f, "Drop to grain this sound", col::lo, 13.0f, W::bold, 0);
    }
}

void Display::paintCloud (juce::Graphics& g, juce::Rectangle<float> a)
{
    const float midY = a.getCentreY();
    const int n = (int) overview.size();
    const bool empty = sample ? sampleName.isEmpty() : filled < 0.05f;
    if (n > 0 && ! empty)
    {
        juce::Path wave;
        const float half = a.getHeight() * 0.46f;
        wave.startNewSubPath (a.getX(), midY);
        for (int i = 0; i < n; ++i)
            wave.lineTo (a.getX() + a.getWidth() * (float) i / (float) (n - 1), midY - half * std::pow (std::min (1.0f, overview[(size_t) i]), 0.6f));
        for (int i = n - 1; i >= 0; --i)
            wave.lineTo (a.getX() + a.getWidth() * (float) i / (float) (n - 1), midY + half * std::pow (std::min (1.0f, overview[(size_t) i]), 0.6f));
        wave.closeSubPath();
        g.setColour (col::wave);
        g.fillPath (wave);
    }
    else
    {
        g.setColour (col::track);
        g.fillRect (a.getX(), midY - 0.5f, a.getWidth(), 1.0f);
        text (g, a.getCentreX(), midY - 22.0f,
              sample ? "Drop a sound file here, or press LOAD SOUND" : "Play something into LUMN and the cloud fills up",
              col::muted, 11.0f, W::medium, 0);
    }

    // the read window
    const float cx = a.getX() + a.getWidth() * centre;
    const float hw = std::max (6.0f, a.getWidth() * spread);
    auto win = juce::Rectangle<float> (cx - hw, a.getY() - 4.0f, hw * 2.0f, a.getHeight() + 8.0f).getIntersection (a.expanded (0.0f, 4.0f));
    g.setColour (col::acc.withAlpha (0.10f));
    g.fillRoundedRectangle (win, 6.0f);
    g.setColour (col::acc.withAlpha (0.35f));
    g.drawRoundedRectangle (win, 6.0f, 1.0f);
    g.setColour (col::lo);
    g.fillRect (cx - 0.75f, a.getY() - 4.0f, 1.5f, a.getHeight() + 8.0f);
    juce::Path mark; mark.addTriangle (cx - 5.0f, a.getY() - 6.0f, cx + 5.0f, a.getY() - 6.0f, cx, a.getY() + 1.0f);
    g.fillPath (mark);
    if (win.getWidth() > 90.0f)
    {
        text (g, win.getX() + 6.0f, win.getBottom() - 13.0f, "SPRAY", col::lo, 7.0f, W::bold, -1, 1.4f);
        text (g, win.getRight() - 6.0f, win.getBottom() - 13.0f,
              juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + juce::String (proc.getPlain ("spray") / 1000.0f, 2) + " s", col::lo, 7.0f, W::bold, 1);
    }

    // the grains
    for (const auto& d : dots)
    {
        const float x = a.getX() + a.getWidth() * d.x, y = a.getY() + a.getHeight() * d.y;
        const auto c = col::opalAt (d.y < 0.5f ? (0.5f - d.y) * 2.0f * 0.5f : 0.5f + (d.y - 0.5f) * 2.0f * 0.5f)
                           .withAlpha (0.35f + 0.6f * d.a);
        const float rr = d.r * (0.6f + 0.4f * d.a);
        if (d.rev)
        {
            g.setColour (c);
            g.drawEllipse (x - rr, y - rr, rr * 2.0f, rr * 2.0f, 1.4f);
        }
        else
        {
            g.setColour (c);
            g.fillEllipse (x - rr, y - rr, rr * 2.0f, rr * 2.0f);
        }
    }

    // badges
    const juce::Rectangle<float> badge (a.getX(), a.getBottom() - 4.0f, 0.0f, 18.0f);
    juce::String b;
    if (frozen) b = "FROZEN  " + juce::String (sample ? overviewSeconds : std::min (filled, 8.0f), 1) + " s";
    else if (keysText.isNotEmpty()) b = keysText;
    else if (sample) b = sampleName.isNotEmpty() ? "SAMPLE  " + juce::String (overviewSeconds, 1) + " s" : juce::String();
    else b = "LISTENING";
    if (b.isNotEmpty())
    {
        const auto f = LnF::inter (W::bold, 7.5f, 1.6f);
        const float w = juce::GlyphArrangement::getStringWidth (f, b) + 22.0f;
        auto br = badge.withWidth (w);
        const bool lit = frozen || keysText.isNotEmpty();
        g.setColour (lit ? col::soft : col::bg);
        g.fillRoundedRectangle (br, 9.0f);
        text (g, br.getCentreX(), br.getY() + 4.5f, b, lit ? col::lo : col::muted, 7.5f, W::bold, 0, 1.6f);
    }
    text (g, a.getRight(), a.getBottom() + 1.0f, "hollow = backwards grain", col::muted, 7.5f, W::regular, 1);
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
    if (sample && sampleName.isEmpty() && view == 0 && waveArea.contains (e.position)) showLoadMenu (true);
}

void Display::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    juce::PopupMenu m;
    m.addItem (1, "Load sound...");
    juce::PopupMenu built;
    for (int i = 0; i < kNumBuiltins; ++i) built.addItem (100 + i, juce::String (builtinName (i)) + "   " + builtinLine (i), true, proc.getBuiltin() == i);
    m.addSubMenu ("Built-in sounds", built);
    m.addItem (2, "Clear sound", proc.hasSample());
    juce::Component::SafePointer<Display> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->chooseFile();
        if (r == 2) safe->clearSound();
        if (r >= 100 && r < 100 + kNumBuiltins) safe->proc.selectBuiltin (r - 100);
    });
}

void Display::clearSound()
{
    proc.clearSample();
    update();
}

void Display::showLoadMenu (bool atMouse)
{
    juce::PopupMenu m;
    m.addSectionHeader ("BUILT-IN SOUNDS");
    for (int i = 0; i < kNumBuiltins; ++i) m.addItem (100 + i, juce::String (builtinName (i)) + "   " + builtinLine (i), true, proc.getBuiltin() == i);
    m.addSeparator();
    m.addItem (1, "Your own sound file...");
    juce::Component::SafePointer<Display> safe (this);
    auto opts = atMouse ? juce::PopupMenu::Options().withMousePosition() : juce::PopupMenu::Options().withTargetComponent (&loadBtn);
    m.showMenuAsync (opts, [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->chooseFile();
        else if (r >= 100 && r < 100 + kNumBuiltins) safe->proc.selectBuiltin (r - 100);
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
