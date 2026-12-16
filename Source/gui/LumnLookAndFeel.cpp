#include "LumnLookAndFeel.h"
#include "BinaryData.h"

namespace lumn::ui
{
juce::Colour col::opalAt (float t)
{
    t = juce::jlimit (0.0f, 1.0f, t);
    return t < 0.5f ? pink.interpolatedWith (teal, t * 2.0f) : teal.interpolatedWith (blue, (t - 0.5f) * 2.0f);
}

juce::ColourGradient col::opal (juce::Rectangle<float> r, float alpha)
{
    juce::ColourGradient g (pink.withMultipliedAlpha (alpha), r.getX(), r.getY(), blue.withMultipliedAlpha (alpha), r.getRight(), r.getBottom(), false);
    g.addColour (0.5, teal.withMultipliedAlpha (alpha));
    return g;
}

// ============================================================================ colour themes
namespace
{
    using C = juce::Colour;
    const col::Theme themes[col::numThemes] = {
        // LIGHT: the original near-white look
        { "LIGHT",  C (244, 243, 248), C (255, 255, 255), C (224, 222, 234), C (232, 234, 252), C (92, 104, 214),
                    C (88, 94, 108), C (128, 134, 148), C (226, 228, 234), C (255, 255, 255), C (236, 237, 244), C (214, 216, 224), C (92, 96, 108), 0.0f },
        // SLATE: mid grey, with lighter raised panels
        { "SLATE",  C (117, 120, 127), C (171, 174, 181), C (110, 113, 121), C (157, 163, 187), C (40, 48, 132),
                    C (36, 39, 46), C (57, 61, 70), C (141, 144, 152), C (189, 192, 198), C (157, 160, 168), C (151, 154, 162), C (52, 55, 64), 0.55f },
        // SILVER: a lighter grey
        { "SILVER", C (167, 169, 176), C (206, 208, 214), C (150, 152, 160), C (190, 195, 216), C (44, 54, 150),
                    C (36, 39, 46), C (62, 66, 76), C (182, 184, 191), C (226, 228, 233), C (198, 200, 207), C (188, 190, 197), C (60, 63, 72), 0.35f },
    };

    int shownTheme = -1, changeCount = 0;

    /** One small file per computer, so every LUMN opens in the colours you last picked (by name; LIGHT if none). */
    std::unique_ptr<juce::PropertiesFile> openSettings()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "LUMN";
        o.folderName = "McEastlandAudio";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        return std::make_unique<juce::PropertiesFile> (o);
    }

    void apply (int i)
    {
        const auto& t = themes[i];
        col::bg = t.bg; col::panel = t.panel; col::edge = t.edge; col::soft = t.soft; col::loText = t.loText;
        col::label = t.label; col::muted = t.muted; col::track = t.track; col::knobTop = t.knobTop; col::knobBot = t.knobBot;
        col::wave = t.wave; col::logoSub = t.logoSub; col::titleShadow = t.titleShadow;
        shownTheme = i;
        ++changeCount;
    }

    /** The first time anything asks, show the theme this computer last used. */
    void loadOnce()
    {
        if (shownTheme >= 0) return;
        int saved = 0;
        if (auto f = openSettings())
        {
            const auto name = f->getValue ("theme");
            for (int i = 0; i < col::numThemes; ++i)
                if (name == themes[i].name) saved = i;
        }
        apply (saved);
    }
}

const col::Theme& col::theme (int i) { return themes[juce::jlimit (0, numThemes - 1, i)]; }
int col::currentTheme() { loadOnce(); return shownTheme; }
int col::themeChanges() { loadOnce(); return changeCount; }

void col::chooseTheme (int i)
{
    loadOnce();
    i = juce::jlimit (0, numThemes - 1, i);
    if (i == shownTheme) return;
    apply (i);
    if (auto f = openSettings()) { f->setValue ("theme", juce::String (themes[i].name)); f->saveIfNeeded(); }
}

LumnLookAndFeel::LumnLookAndFeel()
{
    if (auto tf = typeface (Weight::regular)) setDefaultSansSerifTypeface (tf);
    refreshColours();
}

void LumnLookAndFeel::refreshColours()
{
    loadOnce();
    setColour (juce::ResizableWindow::backgroundColourId, col::bg);
    setColour (juce::Label::textColourId, col::ink);
    setColour (juce::TextButton::buttonColourId, col::panel);
    setColour (juce::TextButton::buttonOnColourId, col::acc);
    setColour (juce::TextButton::textColourOffId, col::ink);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, col::panel);
    setColour (juce::TooltipWindow::textColourId, col::ink);
    setColour (juce::PopupMenu::backgroundColourId, col::panel);
    setColour (juce::PopupMenu::textColourId, col::ink);
    setColour (juce::PopupMenu::headerTextColourId, col::lo);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::soft);
    setColour (juce::PopupMenu::highlightedTextColourId, col::ink);
    setColour (juce::AlertWindow::backgroundColourId, col::panel);
    setColour (juce::AlertWindow::textColourId, col::ink);
    setColour (juce::AlertWindow::outlineColourId, col::acc);
    setColour (juce::TextEditor::backgroundColourId, col::bg);
    setColour (juce::TextEditor::textColourId, col::ink);
    setColour (juce::TextEditor::highlightColourId, col::hi);
    setColour (juce::TextEditor::outlineColourId, col::edge);
    setColour (juce::TextEditor::focusedOutlineColourId, col::acc);
    setColour (juce::CaretComponent::caretColourId, col::lo);
    setColour (juce::ScrollBar::thumbColourId, col::edge);
}

juce::Typeface::Ptr LumnLookAndFeel::typeface (Weight w)
{
    static juce::Typeface::Ptr faces[6];
    auto& f = faces[(int) w];
    if (f == nullptr)
    {
        switch (w)
        {
            case Weight::light:        f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterLight_otf, BinaryData::InterLight_otfSize); break;
            case Weight::regular:      f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_otf, BinaryData::InterRegular_otfSize); break;
            case Weight::medium:       f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf, BinaryData::InterMedium_otfSize); break;
            case Weight::bold:         f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_otf, BinaryData::InterBold_otfSize); break;
            case Weight::extraBold:    f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterExtraBold_otf, BinaryData::InterExtraBold_otfSize); break;
            case Weight::displayBlack: f = juce::Typeface::createSystemTypefaceFor (BinaryData::InterDisplayBlack_otf, BinaryData::InterDisplayBlack_otfSize); break;
        }
    }
    return f;
}

juce::Font LumnLookAndFeel::inter (Weight w, float size, float tracking)
{
    auto tf = typeface (w);
    auto o = tf != nullptr ? juce::FontOptions (tf) : juce::FontOptions();
    o = o.withPointHeight (size);
    if (std::abs (tracking) > 0.0f) o = o.withKerningFactor (tracking / size);
    return juce::Font (o);
}

float text (juce::Graphics& g, float x, float y, const juce::String& t, juce::Colour c, float size, W w, int align, float tracking)
{
    const auto f = LumnLookAndFeel::inter (w, size, tracking);
    const float tw = juce::GlyphArrangement::getStringWidth (f, t);
    const float left = align < 0 ? x : (align == 0 ? x - tw * 0.5f : x - tw);
    g.setColour (c);
    g.setFont (f);
    g.drawSingleLineText (t, juce::roundToInt (left), juce::roundToInt (y + f.getAscent()));
    return left + tw;
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge, float radius, bool shadow)
{
    if (shadow)
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (juce::Colour (90, 96, 140).withAlpha (0.025f));
            g.fillRoundedRectangle (r.translated (0.0f, 1.5f).expanded ((float) i * 1.4f), radius + (float) i);
        }
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

void panelTitle (juce::Graphics& g, float x, float y, const juce::String& title, const juce::String& line)
{
    text (g, x, y, title, col::ink, 10.5f, W::extraBold, -1, 3.0f);
    if (line.isNotEmpty()) text (g, x, y + 16.0f, line, col::muted, 8.5f, W::regular);
}

void drawCompanyLogo (juce::Graphics& g, float cx, float cy, float h)
{
    // McEastland bold + Audio light, one word, with level bars on each side that shrink outward
    const auto fb = LnF::inter (W::extraBold, h * 1.38f), fl = LnF::inter (W::light, h * 1.38f);
    const float w1 = juce::GlyphArrangement::getStringWidth (fb, "McEastland");
    const float w2 = juce::GlyphArrangement::getStringWidth (fl, "Audio");
    const float tw = w1 + w2, x = cx - tw * 0.5f;
    const float base = cy + fb.getAscent() * 0.36f;
    g.setFont (fb); g.setColour (juce::Colour (24, 26, 32));
    g.drawSingleLineText ("McEastland", juce::roundToInt (x), juce::roundToInt (base));
    g.setFont (fl); g.setColour (col::logoSub);
    g.drawSingleLineText ("Audio", juce::roundToInt (x + w1), juce::roundToInt (base));

    static const float heights[] = { 1.0f, 0.8f, 0.66f, 0.92f, 0.55f, 0.7f, 0.42f };   // nearest the word first
    const float bw = h * 0.22f, gap = h * 0.2f, pad = h * 0.55f, mh = h * 1.15f;
    const juce::Colour c0 (40, 44, 52), c1 (150, 154, 166);
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < 7; ++i)
        {
            const float hh = heights[i] * mh * (1.0f - 0.06f * (float) i);
            const float xc = side < 0 ? cx - tw * 0.5f - pad - (float) i * (bw + gap) - bw * 0.5f
                                      : cx + tw * 0.5f + pad + (float) i * (bw + gap) + bw * 0.5f;
            const float fade = 0.09f * (float) i;
            juce::ColourGradient gr (c1.interpolatedWith (c0, 1.0f - fade), xc, cy - mh * 0.5f, c1.interpolatedWith (c0, 1.0f - fade), xc, cy + mh * 0.5f, false);
            gr.addColour (0.5, c0.interpolatedWith (c1, fade));
            g.setGradientFill (gr);
            g.fillRect (xc - bw * 0.5f, cy - hh * 0.5f, bw, hh);
        }
}

//==============================================================================
void LumnLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (1.0f);
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float trackW = std::max (2.5f, r * 0.1f);
    const float angle = a0 + pos * (a1 - a0);
    const float ar = r - trackW * 0.5f;

    juce::Path bgArc;
    bgArc.addCentredArc (c.x, c.y, ar, ar, 0.0f, a0, a1, true);
    g.setColour (col::track);
    g.strokePath (bgArc, juce::PathStrokeType (trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0 && std::abs (s.getMinimum() + s.getMaximum()) < 1.0e-3;
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, ar, ar, 0.0f, std::min (from, angle), std::max (from, angle), true);
        // the arc runs pink at the bottom left through teal to blue at the bottom right
        if (s.getProperties().contains ("arc"))
        {
            // a knob with its own colour (the SIMPLE knobs): light at the start, full colour at the end
            const auto ac = juce::Colour ((juce::uint32) (juce::int64) s.getProperties()["arc"]);
            g.setGradientFill (juce::ColourGradient (ac.withMultipliedSaturation (0.6f).brighter (0.35f), c.x - r, c.y + r, ac, c.x + r, c.y - r, false));
        }
        else
        {
            juce::ColourGradient gr (col::pink, c.x - r, c.y + r, col::blue, c.x + r, c.y + r, false);
            gr.addColour (0.5, col::teal);
            g.setGradientFill (gr);
        }
        g.strokePath (val, juce::PathStrokeType (trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // a white knob with a soft shadow
    const float br = r - trackW - std::max (2.5f, r * 0.12f);
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (juce::Colour (80, 86, 130).withAlpha (0.05f));
        g.fillEllipse (c.x - br - (float) i, c.y - br - (float) i + 2.0f, (br + (float) i) * 2.0f, (br + (float) i) * 2.0f);
    }
    juce::ColourGradient body (col::knobTop, c.x, c.y - br, col::knobBot, c.x, c.y + br, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
    g.setColour (col::edge);
    g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);

    juce::Path ptr;
    ptr.startNewSubPath (0.0f, -br * 0.38f);
    ptr.lineTo (0.0f, -br * 0.78f);
    g.setColour (s.isMouseOverOrDragging() ? col::lo : col::ink);
    g.strokePath (ptr, juce::PathStrokeType (std::max (1.8f, br * 0.1f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                  juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void LumnLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float radius = (float) b.getProperties().getWithDefault ("radius", 5.0);
    if (b.getToggleState() && b.getProperties().contains ("solid"))
    {
        g.setColour (juce::Colour ((juce::uint32) (juce::int64) b.getProperties()["solid"]));
        g.fillRoundedRectangle (r, radius);
        return;
    }
    if (b.getToggleState())
    {
        g.setColour (col::acc.withAlpha (0.12f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.5f).expanded (1.0f), radius + 1.0f);
        g.setGradientFill (col::opal (r));
        g.fillRoundedRectangle (r, radius);
        return;
    }
    auto fill = col::panel;
    if (over && b.isEnabled()) fill = col::soft.interpolatedWith (juce::Colours::white, 0.5f);
    if (down) fill = col::soft;
    g.setColour (fill);
    g.fillRoundedRectangle (r, radius);
    g.setColour (over && b.isEnabled() ? col::hi : col::edge);
    g.drawRoundedRectangle (r, radius, 1.0f);
}

void LumnLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    const auto c = b.getToggleState() ? juce::Colours::white : col::ink;
    g.setColour (c.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.35f));
    auto area = b.getLocalBounds().reduced (3, 1);
    if (const int pad = (int) b.getProperties().getWithDefault ("iconPad", 0); pad > 0) area.removeFromLeft (pad - 3);
    if (b.getProperties().contains ("dot"))
    {
        // a coloured dot before the words (the sound groups)
        const auto f = getTextButtonFont (b, b.getHeight());
        const float tw = juce::GlyphArrangement::getStringWidth (f, b.getButtonText());
        const float x = (float) area.getCentreX() - (tw + 10.0f) * 0.5f;
        const auto dc = juce::Colour ((juce::uint32) (juce::int64) b.getProperties()["dot"]);
        g.setColour (b.getToggleState() ? juce::Colours::white : dc);
        g.fillEllipse (x, (float) area.getCentreY() - 2.5f, 5.0f, 5.0f);
        g.setColour (c.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.35f));
        g.drawText (b.getButtonText(), juce::Rectangle<float> (x + 10.0f, (float) area.getY(), tw + 2.0f, (float) area.getHeight()), juce::Justification::centredLeft, false);
        return;
    }
    g.drawFittedText (b.getButtonText(), area, juce::Justification::centred, 1, 0.8f);
}

juce::Font LumnLookAndFeel::getTextButtonFont (juce::TextButton& b, int h)
{
    const float sz = (float) b.getProperties().getWithDefault ("fontSize", 0.0);
    return inter (b.getToggleState() ? Weight::bold : Weight::medium, sz > 0.0f ? sz : std::min (11.0f, (float) h * 0.45f));
}

juce::Font LumnLookAndFeel::getPopupMenuFont() { return inter (Weight::medium, 11.0f); }
juce::Font LumnLookAndFeel::getAlertWindowTitleFont() { return inter (Weight::bold, 14.0f); }
juce::Font LumnLookAndFeel::getAlertWindowMessageFont() { return inter (Weight::regular, 12.0f); }
juce::Font LumnLookAndFeel::getAlertWindowFont() { return inter (Weight::regular, 12.0f); }

void LumnLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (col::panel);
    g.setColour (col::edge);
    g.drawRect (0, 0, w, h, 1);
}

juce::Rectangle<int> LumnLookAndFeel::getTooltipBounds (const juce::String& t, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    juce::AttributedString s; s.append (t, inter (Weight::regular, 10.5f), col::ink);
    juce::TextLayout tl; tl.createLayoutWithBalancedLineLengths (s, 280.0f);
    const int w = (int) tl.getWidth() + 20, h = (int) tl.getHeight() + 14;
    return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                                 pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 18, w, h).constrainedWithin (parent);
}

void LumnLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
    g.setColour (col::panel); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::hi); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    juce::AttributedString s; s.append (t, inter (Weight::regular, 10.5f), col::ink);
    juce::TextLayout tl; tl.createLayoutWithBalancedLineLengths (s, 280.0f);
    tl.draw (g, r.reduced (10.0f, 7.0f));
}
} // namespace lumn::ui
