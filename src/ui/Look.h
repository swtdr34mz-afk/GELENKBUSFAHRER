/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
/* TREEGONE's own look (from REEVES' parts): a deep black powder-coated panel with white legends and amber section
 * frames (the name set in the frame's top line), knobs and buttons rendered with their shadows (Render.h), white
 * scale ticks, small dark buttons that light red, small red LEDs, red seven-segment displays, end cheeks of dark
 * anodised aluminium. The fonts are embedded (Fira Sans, Anonymous Pro: SIL OFL, fonts/). */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>

namespace rvui
{
namespace col
{
/* TREEGONE's own look (themes: 0 graphite, 1 champagne, 2 midnight, 3 frontier, 4 skin); set by setTheme() before the panel is drawn */
inline juce::Colour panelTop{0xff19191b}, panelBottom{0xff111112}, frame{0xffe9e8e4}, legend{0xffdcdcea}, chassis{0xff2a2a3c},
    line{0xff6c6c88}, ink{0xff10101a}, accent{0xff00f040}, accentDeep{0xff00961e}, accentOff{0xff0a2410}, capTop{0xff8a8aa2},
    capBottom{0xff4a4a60}, skirt{0xff15151f}, dim{0xff9a9a96}, redLed{0xffff2d1c}, oledBg{0xff030406}, oled{0xffd8ecff},
    oledDim{0xff5b6b7a}, amber{0xffffa526}, plateTop{0xff2e4a39}, plateBottom{0xff20362a};
inline int theme = 0;   /* (the shipped look: 0, graphite; 4 the media-player skin) */
}
void setTheme(int t);

enum class Face { label, title, logo, mono };

/* the fonts and the tag: they live while an editor is open (a SharedResourcePointer in each) */
struct UiResources
{
    UiResources() = default;
    ~UiResources();
};
juce::Font font(Face f, float height);
float textWidth(const juce::Font &, const juce::String &);

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font &) override;
    juce::Font getPopupMenuFont() override { return font(Face::label, 15.0f); }
    void drawPopupMenuBackground(juce::Graphics &, int w, int h) override;
};

/* a knob in r (square): pos 0..1; bipolar: '-' and '+' at the ends of its scale */
void drawKnob(juce::Graphics &, juce::Rectangle<float> r, float pos, bool bipolar, bool endless = false, bool pointer = true);
/* the scale printed round a knob */
void drawKnobScale(juce::Graphics &, juce::Rectangle<float> r, bool bipolar);
/* its white line alone (a knob's body is drawn once and kept: only the line moves) */
void drawKnobPointer(juce::Graphics &, juce::Rectangle<float> r, float pos, bool endless);
/* a Rev2 button: dark with a fine grid, lit red when on */
void drawButton(juce::Graphics &, juce::Rectangle<float> r, bool on, bool down, bool over);
/* over a rendered cap: lit red, pressed, under the mouse */
void drawButtonLight(juce::Graphics &, juce::Rectangle<float> r, bool on, bool down, bool over);
/* a small square LED */
void drawLed(juce::Graphics &, juce::Point<float> c, float size, float level);
void drawSection(juce::Graphics &, juce::Rectangle<float> r, const juce::String &title, bool tabRight = false);
void drawLegend(juce::Graphics &, const juce::String &, juce::Rectangle<float>, float size = 12.0f,
                juce::Justification j = juce::Justification::centred);
/* the panel: black steel under a fine stippled powder coat (sc: the pixels a panel unit, for the coat's density) */
void drawPanelFace(juce::Graphics &, juce::Rectangle<float> r, float sc);
void drawPanelEdge(juce::Graphics &, juce::Rectangle<float> r);
/* a few years of use over the print (px: a screen pixel in panel units; played: the knobs worn round most) */
void drawWear(juce::Graphics &, juce::Rectangle<float> r, float px, const std::vector<juce::Point<float>> &played);
void drawScrew(juce::Graphics &, juce::Point<float> c, float r);
void drawWood(juce::Graphics &, juce::Rectangle<float> r, int seed);
/* an end cheek of dark anodised, brushed aluminium (right: the right one) */
void drawMetalCheek(juce::Graphics &, juce::Rectangle<float> r, bool right, int seed);
/* the Trigon's maple end cheeks: pale, a fine straight grain, lacquered */
void drawMaple(juce::Graphics &, juce::Rectangle<float> r, int seed);
/* a red seven-segment display of n characters (its dark glass, the unlit segments faintly there, a dot after a char
 * when the text has a '.') */
void drawSeg7(juce::Graphics &, juce::Rectangle<float> r, const juce::String &text, int n, float level = 1.0f);
void drawTag(juce::Graphics &, juce::Rectangle<float> r);
void drawTag(juce::Graphics &, juce::Rectangle<float> r, juce::Colour c, juce::RectanglePlacement place);   /* (in a colour, placed) */
/* a display's glass: the lamp's soft blur in it, lighter at the top, the bezel's shadow at the bottom */
void drawKnobWear(juce::Graphics &, juce::Rectangle<float> cap, int seed);     /* (each knob its own life) */
void drawButtonWear(juce::Graphics &, juce::Rectangle<float> face, int seed);
void drawAutograph(juce::Graphics &, juce::Rectangle<float> area, float angle, float sc);   /* "Error Kit", nearly rubbed off */
void drawGlass(juce::Graphics &, juce::Rectangle<float> r, float rad);
/* the skin's panel, made real: the lamp's broad soft sheen in the anodised metal, dust between the controls */
void drawSkinLight(juce::Graphics &, juce::Rectangle<float> r, const std::vector<juce::Rectangle<float>> &keepOut);
} // namespace rvui
