#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "ParamDefs.h"

namespace lumn::ui
{
/** The Opal look: neutral panels, with a pink, teal and blue gradient for anything that is on.
    The neutrals come from the colour theme you pick (LIGHT, SLATE or SILVER); the opal accents never change. */
namespace col
{
    // the theme's neutrals: set by applyTheme(), read at paint time, so a change shows everywhere at once
    inline juce::Colour bg      { 244, 243, 248 };
    inline juce::Colour panel   { 255, 255, 255 };
    inline juce::Colour edge    { 224, 222, 234 };
    inline juce::Colour soft    { 232, 234, 252 };   // the MASTER panel and quiet fills
    inline juce::Colour loText  { 92, 104, 214 };    // lo, deep enough to read as small text on the panels
    inline juce::Colour label   { 88, 94, 108 };
    inline juce::Colour muted   { 128, 134, 148 };
    inline juce::Colour track   { 226, 228, 234 };
    inline juce::Colour knobTop { 255, 255, 255 };
    inline juce::Colour knobBot { 236, 237, 244 };
    inline juce::Colour wave    { 214, 216, 224 };
    inline juce::Colour logoSub { 92, 96, 108 };     // "Audio" in the company logo
    inline float titleShadow = 0.0f;                 // under the GRAIN CLOUD title, on the grey themes

    // the opal accents, the same in every theme
    const juce::Colour acc    { 118, 132, 236 };
    const juce::Colour hi     { 196, 206, 255 };
    const juce::Colour lo     { 92, 104, 214 };
    const juce::Colour pink   { 255, 158, 196 };
    const juce::Colour teal   { 92, 196, 180 };
    const juce::Colour blue   { 130, 150, 250 };
    const juce::Colour ink    { 34, 38, 48 };

    struct Theme
    {
        const char* name;
        juce::Colour bg, panel, edge, soft, loText, label, muted, track, knobTop, knobBot, wave, logoSub;
        float titleShadow;
    };
    constexpr int numThemes = 3;
    /** 0 LIGHT (the default), 1 SLATE, 2 SILVER. */
    const Theme& theme (int i);
    /** The theme every LUMN window is showing. */
    int currentTheme();
    /** Shows theme i in every LUMN window and remembers it on this computer for next time. */
    void chooseTheme (int i);
    /** Goes up by one each time the theme changes, so open windows know to repaint. */
    int themeChanges();

    /** The opal gradient across a rectangle, left to right. */
    juce::ColourGradient opal (juce::Rectangle<float> r, float alpha = 1.0f);
    /** The opal gradient's colour at t (0..1). */
    juce::Colour opalAt (float t);
}

class LumnLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LumnLookAndFeel();
    /** Picks up the current theme's colours for JUCE's own parts (menus, tooltips, text boxes). */
    void refreshColours();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> pos, juce::Rectangle<int> parent) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;

    enum class Weight { light, regular, medium, bold, extraBold, displayBlack };
    /** Inter (embedded) at a given point height, with optional letter spacing in points. */
    static juce::Font inter (Weight w, float size, float tracking = 0.0f);
    static juce::Typeface::Ptr typeface (Weight w);
};

using W = LumnLookAndFeel::Weight;
using LnF = LumnLookAndFeel;
/** Draws text whose top sits at y. align: -1 left of x, 0 centred on x, 1 right of x. Returns the right edge. */
float text (juce::Graphics& g, float x, float y, const juce::String& t, juce::Colour c, float size, W w, int align = -1, float tracking = 0.0f);
/** A rounded panel with a soft shadow under it. */
void drawPanel (juce::Graphics&, juce::Rectangle<float> r, juce::Colour fill = col::panel, juce::Colour edge = col::edge, float radius = 10.0f, bool shadow = true);
/** A panel's heading and its one-line explanation. */
void panelTitle (juce::Graphics&, float x, float y, const juce::String& title, const juce::String& line = {});
/** The McEastlandAudio name with its level bars, centred on cx, in one colour (logo style C). */
void drawCompanyLogo (juce::Graphics&, float cx, float cy, float height);
} // namespace lumn::ui
