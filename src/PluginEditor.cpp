/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
#include "PluginEditor.h"
#include "SwtdMidiLearn.h"
#include <cstdlib>
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "BinaryData.h"

using namespace rvui;
using namespace gb;
using Panel = GelenkbusfahrerPanel;

namespace
{
constexpr float PI = 3.14159265f;
constexpr float LG = 1.0f;                      /* (the legends' print factor: one place for all of them) */
/* the voice's frame (top) and the performance strip (bottom) */
constexpr float FX0 = 34, FX1 = 1734, FY0 = 112, FY1 = 496, SY0 = 526, SY1 = 774;
constexpr float TY = 206, BY = 396;                          /* (in the voice: the two lines of knobs) */
constexpr float DL = 84, DM = 58, DS = 54;                    /* the knobs' sizes: large, middle, small */
/* the voice's sections: their dividers */
constexpr float XD1 = 234, XD2 = 534, XD3 = 834, XD4 = 1134, XD5 = 1574;
/* the columns */
constexpr float XL1 = 86, XL2 = 182, XLM = 134;               /* LFO */
constexpr float XV1 = 286, XV2 = 384, XV3 = 482, XVP = 336, XVS = 450;   /* VCO */
constexpr float XS1 = 586, XS2 = 684, XS3 = 782;              /* SOURCE */
constexpr float XF1 = 934, XF2 = 1074, XB1 = 886, XB2 = 984, XB3 = 1082; /* VCF */
constexpr float XES = 1178, XE[4] = {1262, 1349, 1436, 1522}; /* ENV */
constexpr float XO = 1654;                                    /* OUT */
/* the performance strip */
constexpr float PY = 616, XP[5] = {92, 200, 310, 424, 538}, XC[3] = {616, 668, 720}, CY1 = 590, CY2 = 690, XG0 = 776;
inline float deg(float d) { return d * PI / 180.0f; }

/* the positions printed round the switch-knobs (degrees, 0 up, clockwise): even and symmetric round the top */
std::vector<float> spread(int n, float span)
{
    std::vector<float> a;
    for (int i = 0; i < n; i++) a.push_back(n < 2 ? 0.0f : -span + 2.0f * span * (float)i / (float)(n - 1));
    return a;
}
const std::vector<float> A_RANGE = spread(4, 45), A_LWAVE = spread(6, 90), A_MODE = spread(3, 50), A_ARP = spread(5, 80),
                         A_OCT = spread(3, 50), A_RATE = spread(6, 90);

/* NIGHT: the studio dark, one warm desk lamp up to the left of the synth. Its light falls on everything alike - steel,
 * print, knobs, switches, jacks - so they sit in one picture; what glows by itself (the LEDs, the program window) is
 * drawn after it, untouched. lum: how much of the lamp a point of the panel gets (0..1) */
bool nightLook = false;   /* (tried 11.12.2026, not wanted: the calm palette instead) */
inline float lampAt(float x, float y)
{
    const float cx = 600.0f, cy = 330.0f, R = 600.0f;                /* (the pool of light under the shade) */
    const float dx = (x - cx) / R, dy = (y - cy) / (R * 0.82f);
    return juce::jlimit(0.0f, 1.0f, 0.06f + 0.97f * std::exp(-(dx * dx + dy * dy)));
}
/* the bulb's colour (linear), what it does to everything it lights */
constexpr float BULB_R = 1.0f, BULB_G = 0.80f, BULB_B = 0.56f;
/* a part drawn under the bulb: painted, then each pixel multiplied by its warm light */
template <class F> void underBulb(juce::Component &c, juce::Graphics &g, F &&paintIt)
{
    if (!nightLook) { paintIt(g); return; }
    const float sc = juce::jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    juce::Image im(juce::Image::ARGB, juce::jmax(1, (int)std::ceil((float)c.getWidth() * sc)), juce::jmax(1, (int)std::ceil((float)c.getHeight() * sc)), true);
    {
        juce::Graphics ig(im);
        ig.addTransform(juce::AffineTransform::scale(sc));
        paintIt(ig);
    }
    juce::Image::BitmapData bd(im, juce::Image::BitmapData::readWrite);
    const float kr = std::pow(BULB_R, 1.0f / 2.2f), kg = std::pow(BULB_G, 1.0f / 2.2f), kb = std::pow(BULB_B, 1.0f / 2.2f);
    for (int y = 0; y < bd.height; y++)
        for (int x = 0; x < bd.width; x++) {
            auto *p = (juce::PixelARGB *)bd.getPixelPointer(x, y);
            p->setARGB(p->getAlpha(), (juce::uint8)(p->getRed() * kr), (juce::uint8)(p->getGreen() * kg), (juce::uint8)(p->getBlue() * kb));
        }
    g.drawImage(im, c.getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}

static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p != nullptr)
        swtd::MidiLearn::showMenuFor(c, p);   /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}

/* ------------------------------------------------------------------------------- a knob --- */
/* a star knob on a parameter: turned as a whole (the rendered knob at its angle); a switch-knob (angles: its printed
 * positions) clicks from one to the next */
class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &pn, int param, rvart::Tone t, float capD, std::vector<float> positions = {})
        : panel(pn), p(param), tone(t), d(capD), angles(std::move(positions))
    {
        bipolar = PARAMS[p].lo < 0;
    }
    static juce::Rectangle<float> boundsAt(float x, float y, float capD) { return juce::Rectangle<float>(capD * 1.62f, capD * 1.62f).withCentre({x, y}); }
    juce::Rectangle<float> cap() const { return getLocalBounds().toFloat().withSizeKeepingCentre(d, d); }
    float angleNow() const
    {
        const int v = panel.proc.value(p);
        if (!angles.empty()) return deg(angles[(size_t)juce::jlimit(0, (int)angles.size() - 1, v - PARAMS[p].lo)]);
        const float t = (float)(v - PARAMS[p].lo) / (float)(PARAMS[p].hi - PARAMS[p].lo);
        return deg(-150.0f + 300.0f * t);
    }
    void paint(juce::Graphics &g) override { rvart::starKnob(g, cap(), seed, tone, angleNow()); }
    void poll() override
    {
        int v = panel.proc.value(p);
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (hostMenu(*this, e, panel.proc.param(p)))
            return;
        startY = e.position.y;
        startV = panel.proc.value(p);
        panel.proc.param(p)->beginChangeGesture();
        panel.touch(p);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())
            return;
        float dy = startY - e.position.y;
        const int lo = PARAMS[p].lo, hi = PARAMS[p].hi, range = hi - lo;
        float px = juce::jlimit(0.22f, 22.0f, 240.0f / (float)juce::jmax(1, range)) * (e.mods.isShiftDown() ? 4.0f : 1.0f);
        rvart::setFastRender(true);
        set(juce::jlimit(lo, hi, startV + (int)std::lround(dy / px)));
        panel.touch(p);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) { rightClick = false; return; }
        panel.proc.param(p)->endChangeGesture();
        rvart::setFastRender(false);
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int dir = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (!dir) return;
        const int range = PARAMS[p].hi - PARAMS[p].lo;
        auto *q = panel.proc.param(p);
        q->beginChangeGesture();
        set(juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, panel.proc.value(p) + dir * (range > 100 ? 10 : 1)));
        q->endChangeGesture();
        panel.touch(p);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        auto *q = panel.proc.param(p);
        q->beginChangeGesture();
        q->setValueNotifyingHost(q->getDefaultValue());
        q->endChangeGesture();
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    bool isBipolar() const { return bipolar; }
    bool isSwitch() const { return !angles.empty(); }
    int seed = 1;
    const int p;

private:
    Panel &panel;
    rvart::Tone tone;
    float d;
    std::vector<float> angles;
    bool bipolar = false, rightClick = false;
    int shown = -99999, startV = 0;
    float startY = 0.0f;
    void set(int v)
    {
        auto *q = panel.proc.param(p);
        q->setValueNotifyingHost(q->convertTo0to1((float)v));
    }
};

/* --------------------------------------------------------------------------- a slide switch --- */
/* the chrome lever in its black slot (vertical: positions top to bottom; across: left to right), a value for each */
class Slide : public juce::Component, public Panel::Live
{
public:
    Slide(Panel &pn, int param, bool across, std::vector<int> values) : panel(pn), p(param), horiz(across), vals(std::move(values)) {}
    static constexpr float LEN = 62, WID = 22;
    static juce::Rectangle<float> boundsAt(float x, float y, bool across) { return across ? juce::Rectangle<float>(LEN + 34, WID + 44).withCentre({x, y}) : juce::Rectangle<float>(WID + 44, LEN + 34).withCentre({x, y}); }
    int index() const
    {
        int v = panel.proc.value(p);
        for (size_t i = 0; i < vals.size(); i++) if (vals[i] == v) return (int)i;
        return 0;
    }
    juce::Point<float> posOf(int i) const
    {
        auto c = getLocalBounds().toFloat().getCentre();
        float t = vals.size() < 2 ? 0.0f : ((float)i / (float)(vals.size() - 1) - 0.5f) * (LEN - WID);
        return horiz ? c.translated(t, 0.0f) : c.translated(0.0f, t);
    }
    void paint(juce::Graphics &g) override { underBulb(*this, g, [this](juce::Graphics &gg) { paintSlide(gg); }); }
    void paintSlide(juce::Graphics &g)
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        auto slot = horiz ? Rectangle<float>(LEN, WID).withCentre(c) : Rectangle<float>(WID, LEN).withCentre(c);
        /* the slot: a black hole in the steel, its far edge catching a hair of light */
        g.setColour(Colour(0xff050506));
        g.fillRoundedRectangle(slot, WID * 0.5f);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.8f), slot.getX(), slot.getY(), Colours::transparentBlack, slot.getX(), slot.getY() + 6.0f, false));
        g.fillRoundedRectangle(slot, WID * 0.5f);
        g.setColour(Colours::white.withAlpha(0.07f));
        g.drawRoundedRectangle(slot.expanded(0.6f), WID * 0.5f, 0.8f);
        /* the lever: rendered chrome, leaning to its position */
        auto tip = posOf(index());
        float off = horiz ? tip.x - c.x : tip.y - c.y;
        rvart::chromeLever(g, c, horiz, off, LEN, WID);
    }
    void poll() override
    {
        int i = index();
        if (i != shown) { shown = i; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, panel.proc.param(p)))
            return;
        pick(e.position);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) pick(e.position);
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    const int p;

private:
    Panel &panel;
    bool horiz;
    std::vector<int> vals;
    int shown = -1;
    void pick(juce::Point<float> at)
    {
        int best = 0;
        float bd = 1e9f;
        for (size_t i = 0; i < vals.size(); i++) {
            float dd = posOf((int)i).getDistanceFrom(at);
            if (dd < bd) { bd = dd; best = (int)i; }
        }
        if (vals[(size_t)best] != panel.proc.value(p)) {
            panel.proc.setValue(p, vals[(size_t)best]);
            panel.touch(p);
        }
    }
};

/* ---------------------------------------------------------------------------- a round key --- */
class Cap : public juce::Component, public Panel::Live
{
public:
    Cap(std::function<void(bool)> press, std::function<bool()> lit = {}) : onPress(std::move(press)), isLit(std::move(lit)) {}
    static constexpr float D = 26;
    void paint(juce::Graphics &g) override
    {
        rvart::roundCap(g, getLocalBounds().toFloat().withSizeKeepingCentre(D, D), seed, down);
    }
    void poll() override {}
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        down = true;
        repaint();
        if (onPress) onPress(true);
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!down) return;
        down = false;
        repaint();
        if (onPress && !e.mods.isPopupMenu()) onPress(false);
    }
    juce::String label;
    int seed = 3;
    swtd::Found tip() const { swtd::Found f; f.label = label; return f; }

private:
    std::function<void(bool)> onPress;
    std::function<bool()> isLit;
    bool down = false;
};

/* ------------------------------------------------------------------------------- an LED --- */
/* a round 3 mm lens: dark amber when off, lit from inside with its glow on the steel (inside its own square) */
class Led : public juce::Component, public Panel::Live
{
public:
    explicit Led(std::function<float()> lv) : level(std::move(lv)) { setInterceptsMouseClicks(false, false); }
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(30, 30).withCentre({x, y}); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        const float r = 4.2f, v = nightLook ? 0.0f : jlimit(0.0f, 1.0f, shown);
        const Colour a = col::accent;
        if (v > 0.02f) {
            ColourGradient glow(a.withAlpha(0.42f * v), c.x, c.y, a.withAlpha(0.0f), c.x + 14.0f, c.y, true);
            g.setGradientFill(glow);
            g.fillEllipse(Rectangle<float>(28.0f, 28.0f).withCentre(c));
        }
        g.setColour(Colours::black.withAlpha(0.7f));
        g.fillEllipse(Rectangle<float>(r * 2.6f, r * 2.6f).withCentre(c.translated(0.5f, 0.8f)));
        Colour off = col::accentOff.brighter(0.25f), on = a.interpolatedWith(Colours::white, 0.55f);
        ColourGradient lens(off.interpolatedWith(on, v), c.x - r * 0.3f, c.y - r * 0.3f, off.interpolatedWith(col::accentDeep, v), c.x + r, c.y + r, true);
        g.setGradientFill(lens);
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.55f + 0.3f * v));
        g.fillEllipse(Rectangle<float>(r * 0.7f, r * 0.55f).withCentre(c.translated(-r * 0.35f, -r * 0.4f)));
    }
    void poll() override
    {
        float v = level ? level() : 0.0f;
        if (std::abs(v - shown) > 0.03f) { shown = v; repaint(); }
    }
    /* its light, over the lamp's (the panel calls it at night) */
    void paintGlow(juce::Graphics &g, juce::Point<float> c) const
    {
        using namespace juce;
        const float r = 4.2f, v = jlimit(0.0f, 1.0f, shown);
        if (v < 0.02f) return;
        const Colour a = col::accent;
        ColourGradient glow(a.withAlpha(0.55f * v), c.x, c.y, a.withAlpha(0.0f), c.x + 15.0f, c.y, true);
        g.setGradientFill(glow);
        g.fillEllipse(Rectangle<float>(30.0f, 30.0f).withCentre(c));
        ColourGradient lens(a.interpolatedWith(Colours::white, 0.6f).withAlpha(v), c.x - r * 0.3f, c.y - r * 0.3f, col::accentDeep.withAlpha(v), c.x + r, c.y + r, true);
        g.setGradientFill(lens);
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.6f * v));
        g.fillEllipse(Rectangle<float>(r * 0.7f, r * 0.55f).withCentre(c.translated(-r * 0.35f, -r * 0.4f)));
    }

private:
    std::function<float()> level;
    float shown = -1.0f;
};

/* ------------------------------------------------------------------------------- a jack --- */
/* a 6.3 mm socket: the chrome hex nut on its black washer, the dark hole (the jacks are the plugin's: EXT IN is its
 * audio input, OUT the channel's own output, HEADPHONES the main one) */
class Jack : public juce::Component
{
public:
    explicit Jack(juce::String l) : label(std::move(l)) {}
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(52, 52).withCentre({x, y}); }
    void paint(juce::Graphics &g) override { underBulb(*this, g, [this](juce::Graphics &gg) { paintJack(gg); }); }
    void paintJack(juce::Graphics &g)
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        g.setColour(Colours::black.withAlpha(0.5f));
        g.fillEllipse(Rectangle<float>(44.0f, 44.0f).withCentre(c.translated(1.5f, 2.5f)));
        ColourGradient ring(Colour(0xff2a2a2c), c.x - 10.0f, c.y - 16.0f, Colour(0xff050505), c.x + 10.0f, c.y + 18.0f, false);
        g.setGradientFill(ring);
        g.fillEllipse(Rectangle<float>(42.0f, 42.0f).withCentre(c));
        /* the nut: six facets, each its own light */
        const float R = 16.5f;
        for (int k = 0; k < 6; k++) {
            float a0 = deg(30.0f + 60.0f * (float)k), a1 = deg(90.0f + 60.0f * (float)k), am = 0.5f * (a0 + a1);
            Path f;
            f.startNewSubPath(c);
            f.lineTo(c.x + R * std::sin(a0), c.y - R * std::cos(a0));
            f.lineTo(c.x + R * std::sin(a1), c.y - R * std::cos(a1));
            f.closeSubPath();
            float lit = 0.5f + 0.5f * std::cos(am - deg(-40.0f));
            Colour fc = Colour(0xff2e3034).interpolatedWith(Colour(0xfff2f4f6), std::pow(lit, 1.6f));
            g.setGradientFill(ColourGradient(fc.brighter(0.15f), c.x + R * 0.9f * std::sin(am), c.y - R * 0.9f * std::cos(am), fc.darker(0.25f), c.x, c.y, false));
            g.fillPath(f);
        }
        /* the threaded bush and the hole */
        ColourGradient bush(Colour(0xffd8dce0), c.x - 6.0f, c.y - 8.0f, Colour(0xff4a4d52), c.x + 7.0f, c.y + 8.0f, false);
        g.setGradientFill(bush);
        g.fillEllipse(Rectangle<float>(19.0f, 19.0f).withCentre(c));
        g.setColour(Colour(0xff030303));
        g.fillEllipse(Rectangle<float>(12.5f, 12.5f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.10f));
        g.drawEllipse(Rectangle<float>(12.5f, 12.5f).withCentre(c.translated(0.3f, 0.6f)), 0.8f);
    }
    swtd::Found tip() const { swtd::Found f; f.label = label; return f; }
    juce::String label;
};

/* ------------------------------------------------------------------------ the program window --- */
class Window : public juce::Component, public Panel::Live
{
public:
    explicit Window(Panel &pn) : panel(pn) {}
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(4.0f);
        g.setColour(Colours::black.withAlpha(0.6f));
        g.fillRoundedRectangle(r.translated(1.0f, 2.0f), 5.0f);
        g.setColour(Colour(0xff070605));
        g.fillRoundedRectangle(r, 5.0f);
        if (!nightLook) paintText(g, r);
        drawGlass(g, r, 5.0f);
        g.setColour(Colours::white.withAlpha(0.08f));
        g.drawRoundedRectangle(r.expanded(1.0f), 6.0f, 1.0f);
    }
    /* the letters and their glow (at night drawn by the panel, after the lamp's light) */
    void paintText(juce::Graphics &g, juce::Rectangle<float> r) const
    {
        using namespace juce;
        auto t = panel.windowText();
        g.setFont(font(Face::mono, 22.0f));
        auto tr = r.reduced(14.0f, 4.0f);
        g.setColour(col::accent.withAlpha(0.18f));
        for (auto o : {Point<float>(-0.8f, 0.0f), Point<float>(0.8f, 0.0f), Point<float>(0.0f, -0.8f), Point<float>(0.0f, 0.8f)})
            g.drawFittedText(t, tr.translated(o.x, o.y).toNearestInt(), Justification::centredLeft, 1, 0.8f);
        g.setColour(col::accent.interpolatedWith(Colours::white, 0.12f));
        g.drawFittedText(t, tr.toNearestInt(), Justification::centredLeft, 1, 0.8f);
    }
    void poll() override
    {
        auto t = panel.windowText();
        if (t != shown) { shown = t; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override { if (!e.mods.isPopupMenu()) panel.programMenu(getScreenBounds()); }
    swtd::Found tip() const { swtd::Found f; f.label = "PROGRAM"; return f; }

private:
    Panel &panel;
    juce::String shown;
};

/* ------------------------------------------------------------------------- small printed keys --- */
class TextKey : public juce::Component
{
public:
    TextKey(juce::String t, std::function<void()> f) : text(std::move(t)), onClick(std::move(f)) { setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics &g) override { underBulb(*this, g, [this](juce::Graphics &gg) { paintKey(gg); }); }
    void paintKey(juce::Graphics &g)
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(3.0f);
        g.setColour(Colours::black.withAlpha(0.5f));
        g.fillRoundedRectangle(r.translated(0.8f, 1.5f), 4.0f);
        g.setGradientFill(ColourGradient(Colour(0xff2c2c30), r.getX(), r.getY(), Colour(0xff151517), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(col::line.withAlpha(isMouseOver() ? 0.9f : 0.5f));
        g.drawRoundedRectangle(r, 4.0f, 1.0f);
        g.setColour(col::legend);
        g.setFont(font(Face::label, 13.0f * LG));
        g.drawText(text, r, Justification::centred);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && onClick) onClick();
    }
    juce::String text, tipLabel;
    std::function<void()> onClick;
    swtd::Found tip() const { swtd::Found f; f.label = tipLabel.isNotEmpty() ? tipLabel : text; return f; }
};

/* ============================================================================ the EDIT page === */
/* the settings that are not on the panel: the clock (internal or the host's, its tempo), the bender's range and its
 * way to the filter, the mod lever's vibrato, the LFO's clock sync, MASTER TUNE, VCM, FINISH */
class EditPage : public juce::Component, private juce::Timer
{
public:
    EditPage(GelenkbusfahrerProcessor &p, std::function<void()> close) : proc(p), onClose(std::move(close))
    {
        setWantsKeyboardFocus(true);
        startTimerHz(15);
    }
    static constexpr int W = 760, H = 330;
    static constexpr int N = 10;
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(Colours::black.withAlpha(0.55f));
        g.fillRoundedRectangle(r.translated(4.0f, 8.0f), 14.0f);
        g.setGradientFill(ColourGradient(Colour(0xff1d1e21), 0, 0, Colour(0xff111214), 0, r.getHeight(), false));
        g.fillRoundedRectangle(r, 14.0f);
        g.setColour(col::line.withAlpha(0.8f));
        g.drawRoundedRectangle(r.reduced(1.0f), 14.0f, 1.6f);
        g.setColour(col::legend);
        g.setFont(font(Face::title, 26.0f));
        g.drawText("EDIT", Rectangle<float>(30, 18, 500, 34), Justification::centredLeft);
        g.setFont(font(Face::label, 14.0f));
        g.setColour(col::legend.withAlpha(0.7f));
        g.drawText("Click the left or right half to step a value.", Rectangle<float>(30, 50, 500, 20), Justification::centredLeft);
        char t[40];
        auto val = [&](int p) { paramText(p, proc.value(p), t, sizeof t); return String(t); };
        struct G { const char *name; String value; bool toggle; bool on; } gl[N] = {
            {"INTERNAL CLOCK", {}, true, proc.value(P_INTCLOCK) != 0},
            {"CLOCK TEMPO", val(P_TEMPO), false, false},
            {"LFO CLOCK SYNC", {}, true, proc.value(P_LSYNC) != 0},
            {"BEND RANGE", val(P_BENDRANGE), false, false},
            {"BENDER VCF", val(P_BVCF), false, false},
            {"MOD LEVER LFO", val(P_MODLFO), false, false},
            {"MASTER TUNE", val(P_MTUNE), false, false},
            {"SEQ LENGTH", val(P_SEQLEN), false, false},
            {"VCM", String((int)proc.apvts.getRawParameterValue("vcm")->load()) + " %", false, false},
            {"FINISH", {}, true, proc.apvts.getRawParameterValue("finish")->load() > 0.5f},
        };
        for (int i = 0; i < N; i++) {
            auto gr = global(i);
            g.setColour(col::legend);
            g.setFont(font(Face::label, 14.0f));
            g.drawText(gl[i].name, gr.withHeight(20.0f), Justification::centred);
            auto vr = gr.withTrimmedTop(24.0f).withHeight(34.0f);
            if (gl[i].toggle)
                drawToggle(g, vr, gl[i].on);
            else {
                g.setColour(Colour(0xff070605));
                g.fillRoundedRectangle(vr.reduced(6.0f, 2.0f), 4.0f);
                g.setColour(col::accent);
                g.setFont(font(Face::mono, 16.0f));
                g.drawFittedText("- " + gl[i].value + " +", vr.toNearestInt(), Justification::centred, 1, 0.8f);
            }
        }
        g.setColour(col::legend.withAlpha(0.6f));
        g.setFont(font(Face::label, 13.0f));
        g.drawText("CLOCK: the arpeggio, the sequence and the synced LFO follow the host while it plays, the internal tempo otherwise or when switched on.",
                   Rectangle<float>(30.0f, (float)H - 50.0f, (float)W - 60.0f, 34.0f), Justification::centredLeft, true);
        g.setColour(col::legend.withAlpha(0.8f));
        auto x = closeR();
        g.drawLine(x.getX() + 8, x.getY() + 8, x.getRight() - 8, x.getBottom() - 8, 2.0f);
        g.drawLine(x.getRight() - 8, x.getY() + 8, x.getX() + 8, x.getBottom() - 8, 2.0f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto pt = e.position;
        if (closeR().contains(pt)) { if (onClose) onClose(); return; }
        for (int i = 0; i < N; i++) {
            auto vr = global(i).withTrimmedTop(24.0f).withHeight(34.0f);
            if (!vr.contains(pt)) continue;
            const int dir = pt.x > vr.getCentreX() ? 1 : -1, big = e.mods.isShiftDown() ? 1 : 5;
            auto *vcm = proc.apvts.getParameter("vcm");
            auto *fin = proc.apvts.getParameter("finish");
            switch (i) {
            case 0: proc.setValue(P_INTCLOCK, proc.value(P_INTCLOCK) ? 0 : 1); break;
            case 1: proc.setValue(P_TEMPO, proc.value(P_TEMPO) + dir * big); break;
            case 2: proc.setValue(P_LSYNC, proc.value(P_LSYNC) ? 0 : 1); break;
            case 3: proc.setValue(P_BENDRANGE, proc.value(P_BENDRANGE) + dir); break;
            case 4: proc.setValue(P_BVCF, proc.value(P_BVCF) + dir * 10 * big); break;
            case 5: proc.setValue(P_MODLFO, proc.value(P_MODLFO) + dir * 10 * big); break;
            case 6: proc.setValue(P_MTUNE, proc.value(P_MTUNE) + dir * 5 * (e.mods.isShiftDown() ? 1 : 5)); break;
            case 7: proc.setValue(P_SEQLEN, proc.value(P_SEQLEN) + dir); break;
            case 8: vcm->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, vcm->getValue() + 0.1f * (float)dir)); break;
            case 9: fin->setValueNotifyingHost(fin->getValue() > 0.5f ? 0.0f : 1.0f); break;
            default: break;
            }
            repaint();
            return;
        }
    }
    bool keyPressed(const juce::KeyPress &k) override
    {
        if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
        return false;
    }

private:
    GelenkbusfahrerProcessor &proc;
    std::function<void()> onClose;
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> global(int i) const { return {30.0f + 142.0f * (float)(i % 5), 92.0f + 92.0f * (float)(i / 5), 132.0f, 64.0f}; }
    juce::Rectangle<float> closeR() const { return {(float)W - 56.0f, 16.0f, 36.0f, 36.0f}; }
    static void drawToggle(juce::Graphics &g, juce::Rectangle<float> r, bool on)
    {
        using namespace juce;
        auto c = r.getCentre();
        if (on) {
            g.setGradientFill(ColourGradient(col::accent.withAlpha(0.35f), c.x, c.y, col::accent.withAlpha(0.0f), c.x + 16.0f, c.y, true));
            g.fillEllipse(Rectangle<float>(32.0f, 32.0f).withCentre(c));
        }
        g.setColour(on ? col::accent.interpolatedWith(Colours::white, 0.4f) : col::accentOff.brighter(0.3f));
        g.fillEllipse(Rectangle<float>(12.0f, 12.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.5f));
        g.fillEllipse(Rectangle<float>(4.0f, 3.0f).withCentre(c.translated(-2.0f, -2.5f)));
    }
};

/* ======================================================================= the sequence's steps === */
/* the 64 steps as a lit grid (four bars of sixteen): each a small window with its note, a rest's dash, a tie's arc;
 * the step playing (or the next to record) glows, the steps past SEQ LENGTH are dim. Drag a step up or down (or the
 * wheel) to change its note, double-click for a rest, right-click for rest / tie / the length to end here */
class Steps : public juce::Component, public Panel::Live
{
public:
    explicit Steps(Panel &pn) : panel(pn) {}
    static constexpr float CW = 56, CH = 40, GX = 2, GY = 6;
    juce::Rectangle<float> cell(int i) const { return {(float)(i % 16) * (CW + GX), (float)(i / 16) * (CH + GY), CW, CH}; }
    int at(juce::Point<float> p) const
    {
        for (int i = 0; i < NSTEP; i++) if (cell(i).contains(p)) return i;
        return -1;
    }
    static juce::String noteName(int n)
    {
        static const char *nm[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        return juce::String(nm[n % 12]) + juce::String(n / 12 - 2);   /* (C3 = MIDI 60, as on the keyboards) */
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        const int len = panel.proc.value(P_SEQLEN), now = panel.proc.stepNow.load();
        const bool rec = panel.proc.recOn.load();
        for (int i = 0; i < NSTEP; i++) {
            auto r = cell(i);
            const int v = panel.proc.stepMirror[i].load();
            const bool inside = i < len, cur = i == now;
            g.setColour(Colours::black.withAlpha(0.55f));
            g.fillRoundedRectangle(r.translated(0.8f, 1.4f), 4.0f);
            g.setColour(Colour(0xff0a0908));
            g.fillRoundedRectangle(r, 4.0f);
            if (cur) {
                ColourGradient glow(col::accent.withAlpha(rec ? 0.30f : 0.42f), r.getCentreX(), r.getCentreY(), col::accent.withAlpha(0.0f), r.getRight() + 6.0f, r.getCentreY(), true);
                g.setGradientFill(glow);
                g.fillRoundedRectangle(r.reduced(1.0f), 4.0f);
            }
            const Colour ink = cur ? col::accent.interpolatedWith(Colours::white, 0.35f) : col::accent.withAlpha(inside ? 0.85f : 0.22f);
            g.setColour(ink);
            if (v >= 0) {
                /* the note's height: a short bar along the bottom, its name above */
                float h = (float)juce::jlimit(0, 60, v - 24) / 60.0f;
                g.fillRect(r.getX() + 6.0f, r.getBottom() - 6.0f, (r.getWidth() - 12.0f) * (0.15f + 0.85f * h), 2.0f);
                g.setFont(font(Face::mono, 15.0f));
                g.drawText(noteName(v), r.withTrimmedBottom(8.0f), Justification::centred);
            } else if (v == ST_TIE) {
                Path arc;
                arc.addCentredArc(r.getCentreX(), r.getCentreY() + 6.0f, r.getWidth() * 0.32f, 7.0f, 0.0f, deg(-80.0f), deg(80.0f), true);
                g.strokePath(arc, PathStrokeType(1.6f));
            } else {
                g.fillRect(r.getCentreX() - 7.0f, r.getCentreY() - 1.0f, 14.0f, 2.0f);
            }
            g.setColour(Colours::white.withAlpha(0.06f));
            g.drawRoundedRectangle(r.expanded(0.5f), 4.5f, 0.8f);
            /* the glass: a soft sheen at the top */
            g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.05f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(), r.getY() + r.getHeight() * 0.5f, false));
            g.fillRoundedRectangle(r.reduced(1.0f), 3.5f);
        }
    }
    void poll() override
    {
        uint64_t h = (uint64_t)panel.proc.value(P_SEQLEN) * 131u + (uint64_t)(panel.proc.stepNow.load() + 2) * 7u + (panel.proc.recOn.load() ? 1u : 0u);
        for (int i = 0; i < NSTEP; i++) h = h * 1099511628211ull + (uint64_t)(panel.proc.stepMirror[i].load() + 3);
        if (h != shown) { shown = h; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        drag = at(e.position);
        if (drag < 0) return;
        if (e.mods.isPopupMenu()) { menu(drag); drag = -1; return; }
        startY = e.position.y;
        int v = panel.proc.stepMirror[drag].load();
        startV = v >= 0 ? v : 48;
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (drag < 0) return;
        int v = juce::jlimit(0, 127, startV + (int)std::lround((startY - e.position.y) / 6.0f));
        if (v != panel.proc.stepMirror[drag].load()) { panel.proc.setStep(drag, v); panel.say("STEP " + juce::String(drag + 1) + "  " + noteName(v)); }
    }
    void mouseUp(const juce::MouseEvent &) override { drag = -1; }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        int i = at(e.position);
        if (i >= 0 && !e.mods.isPopupMenu()) panel.proc.setStep(i, ST_REST);
    }
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w) override
    {
        int i = at(e.position);
        if (i < 0) return;
        int dir = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0, v = panel.proc.stepMirror[i].load();
        if (!dir) return;
        v = juce::jlimit(0, 127, (v >= 0 ? v : 47) + dir);
        panel.proc.setStep(i, v);
        panel.say("STEP " + juce::String(i + 1) + "  " + noteName(v));
    }
    swtd::Found tip() const { swtd::Found f; f.label = "SEQUENCE STEPS"; return f; }

private:
    Panel &panel;
    int drag = -1, startV = 48;
    float startY = 0.0f;
    uint64_t shown = 0;
    void menu(int i)
    {
        juce::PopupMenu m;
        m.addSectionHeader("STEP " + juce::String(i + 1));
        m.addItem(1, "Rest");
        m.addItem(2, "Tie (the step before rings on)");
        m.addItem(3, "Note C3");
        m.addSeparator();
        m.addItem(4, "The sequence ends here (" + juce::String(i + 1) + " steps)");
        juce::Component::SafePointer<Steps> self(this);
        m.showMenuAsync(juce::PopupMenu::Options(), [self, i](int r) {
            if (!self) return;
            auto &p = self->panel.proc;
            if (r == 1) p.setStep(i, ST_REST);
            else if (r == 2) p.setStep(i, ST_TIE);
            else if (r == 3) p.setStep(i, 60);
            else if (r == 4) p.setValue(P_SEQLEN, i + 1);
        });
    }
};
} // namespace

/* ================================================================================= the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(raw);
    if (auto *l = dynamic_cast<Live *>(raw))
        live.push_back(l);
    parts.push_back(std::move(c));
    return raw;
}

Panel::GelenkbusfahrerPanel(GelenkbusfahrerProcessor &p) : proc(p)
{
    setOpaque(true);
    rvart::setHQ(winsize::setting("GELENKBUSFAHRER", "hq", 1.0) > 0.5);
    applyLight();
    setLookAndFeel(&look);
    build();
    startTimerHz(30);
}
Panel::~GelenkbusfahrerPanel()
{
    stopTimer();
    if (dialog)
        dialog->exitModalState(0);
    delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

void Panel::touch(int p)
{
    shownParam = p;
    shownAt = juce::Time::getMillisecondCounterHiRes();
}
void Panel::say(const juce::String &m)
{
    message = m;
    messageAt = juce::Time::getMillisecondCounterHiRes();
}
void Panel::showEdit(bool on)
{
    if (onEdit) onEdit(on);
}

juce::String Panel::windowText() const
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (message.isNotEmpty() && now - messageAt < 2500.0)
        return message;
    if (shownParam >= 0 && now - shownAt < 2500.0) {
        char t[40];
        paramText(shownParam, proc.value(shownParam), t, sizeof t);
        return juce::String(PARAMS[shownParam].name).toUpperCase() + "  " + juce::String(t);
    }
    int pr = proc.getCurrentProgram();
    juce::String num = pr < NFACTORY ? juce::String(pr + 1).paddedLeft('0', 2) : "U" + juce::String(pr - NFACTORY + 1);
    return num + "  " + proc.programName() + (proc.edited() ? "  *" : "");
}

void Panel::stepProgram(int d)
{
    const int n = proc.programCount();
    if (n <= 0) return;
    proc.setCurrentProgram((juce::jlimit(0, n - 1, proc.getCurrentProgram()) + d + n) % n);
    shownParam = -1;
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("GELENKBUSFAHRER");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, juce::String(i + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - NFACTORY, [this](juce::PopupMenu &t, int u) {
        int i = NFACTORY + u;
        t.addItem(i + 1, "U" + juce::String(u + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty())
        m.addItem(-1, "(SAVE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(-2, "Save the sound...");
    m.addItem(-3, "Graphics: " + juce::String(rvart::isHQ() ? "HQ (switch to SQ, lighter)" : "SQ (switch to HQ)"));
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(300), [self](int r) {
        if (!self) return;
        if (r > 0) { self->proc.setCurrentProgram(r - 1); self->shownParam = -1; }
        else if (r == -2) self->writeDialog();
        else if (r == -4 || r == -5) self->setNight(r == -4);
        else if (r == -3) {
            rvart::setHQ(!rvart::isHQ());
            winsize::remember("GELENKBUSFAHRER", {{"hq", rvart::isHQ() ? 1.0 : 0.0}});
            rvart::releaseRendered();
            for (auto *c : self->getChildren()) c->repaint();
            self->redrawPanel();
        }
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("SAVE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, GelenkbusfahrerProcessor::programFolder(), ".gelenkbusfahrer", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1)
                               if (pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self) >= 0)
                                   self->say("Saved");
                       }),
                       true);
}

void Panel::build()
{
    int seed = 1;
    auto knob = [&](int p, float x, float y, rvart::Tone t, float d, std::vector<float> ang = {}) {
        auto *k = add<Knob>(*this, p, t, d, std::move(ang));
        k->setBounds(Knob::boundsAt(x, y, d).toNearestInt());
        k->seed = seed++ * 7919 + (int)x * 3 + (int)y;
        return k;
    };
    auto slide = [&](int p, float x, float y, bool across, std::vector<int> vals) {
        auto *s = add<Slide>(*this, p, across, std::move(vals));
        s->setBounds(Slide::boundsAt(x, y, across).toNearestInt());
        return s;
    };
    auto led = [&](float x, float y, std::function<float()> f) {
        auto *l = add<Led>(std::move(f));
        l->setBounds(Led::boundsAt(x, y).toNearestInt());
        leds.push_back(l);
    };
    auto cap = [&](float x, float y, const char *label, std::function<void(bool)> f) {
        auto *t = add<Cap>(std::move(f));
        t->setBounds(juce::Rectangle<float>(40, 40).withCentre({x, y}).toNearestInt());
        t->label = label;
        t->seed = seed++ * 31 + 400;
        return t;
    };
    auto btn = [this](int b) { return [this, b](bool down) { if (down) proc.command(GelenkbusfahrerProcessor::C_BUTTON, b); }; };

    /* LFO */
    knob(P_LRATE, XL1, TY, rvart::IVORY, DM);
    knob(P_LDELAY, XL2, TY, rvart::IVORY, DM);
    knob(P_LWAVE, XLM, BY, rvart::IVORY, DM, A_LWAVE);
    led(XL1 + 40, TY - 56, [this] { return proc.lfoLed[0].load(); });
    /* VCO */
    knob(P_RANGE, XV1, TY, rvart::IVORY, DM, A_RANGE);
    knob(P_VMOD, XV2, TY, rvart::IVORY, DM);
    knob(P_VENV, XV3, TY, rvart::IVORY, DM);
    knob(P_PWM, XVP, BY, rvart::IVORY, DM);
    slide(P_PWMSRC, XVS, BY - 6, false, {PS_LFO, PS_MAN, PS_ENV});
    /* SOURCE: the mixer */
    knob(P_PULSE, XS1, TY, rvart::KHAKI, DM);
    knob(P_SAW, XS2, TY, rvart::KHAKI, DM);
    knob(P_SUB, XS3, TY, rvart::KHAKI, DM);
    knob(P_NOISE, XS1, BY, rvart::KHAKI, DM);
    knob(P_DRIVE, XS2, BY, rvart::IVORY, DM);
    slide(P_SUBTYPE, XS3 - 16, BY - 6, false, {SB_1OCT, SB_2OCT, SB_2PUL});
    /* VCF */
    knob(P_CUT, XF1, TY, rvart::IVORY, DL);
    knob(P_RES, XF2, TY, rvart::IVORY, DM);
    knob(P_FENV, XB1, BY, rvart::IVORY, DM);
    knob(P_FMOD, XB2, BY, rvart::IVORY, DM);
    knob(P_TRACK, XB3, BY, rvart::IVORY, DM);
    /* ENV 1, ENV 2, the trigger, the VCA */
    const int e1[4] = {P_A1, P_D1, P_S1, P_R1}, e2[4] = {P_A2, P_D2, P_S2, P_R2};
    for (int i = 0; i < 4; i++) {
        knob(e1[i], XE[i], TY, rvart::IVORY, DS);
        knob(e2[i], XE[i], BY, rvart::IVORY, DS);
    }
    slide(P_ETRIG, XES - 14, TY - 2, false, {ET_GATETRIG, ET_GATE, ET_LFO});
    slide(P_VMODE, XES - 14, BY - 6, false, {VM_ENV1, VM_ENV2, VM_GATE});
    led(XE[3] + 34, TY - 54, [this] { return proc.envLed[0].load(); });
    /* OUT */
    slide(P_PORTA, XO, 166, true, {PO_OFF, PO_AUTO, PO_ON});
    knob(P_GLIDE, XO, 268, rvart::IVORY, DS);
    knob(P_MVOL, XO, 410, rvart::KHAKI, DL - 6);
    led(XO + 52, 366, [this] { return proc.gateLed[0].load() ? 1.0f : 0.0f; });

    /* the performance strip: arpeggio and sequence */
    knob(P_MODE, XP[0], PY, rvart::IVORY, DM, A_MODE);
    knob(P_ARPMODE, XP[1], PY, rvart::IVORY, DM, A_ARP);
    knob(P_ARPOCT, XP[2], PY, rvart::IVORY, DM, A_OCT);
    knob(P_RATE, XP[3], PY, rvart::IVORY, DM, A_RATE);
    knob(P_GATELEN, XP[4], PY, rvart::IVORY, DM);
    cap(XC[0], CY1, "HOLD", [this](bool down) { if (down) proc.setValue(P_HOLD, proc.value(P_HOLD) ? 0 : 1); });
    cap(XC[1], CY1, "RUN", btn(Engine::B_RUN));
    cap(XC[2], CY1, "REC", btn(Engine::B_REC));
    cap(XC[0], CY2, "REST", btn(Engine::B_REST));
    cap(XC[1], CY2, "TIE", btn(Engine::B_TIE));
    cap(XC[2], CY2, "CLEAR", [this](bool down) {
        if (!down) return;
        if (juce::Time::getMillisecondCounterHiRes() - clearAt < 1500.0) { proc.command(GelenkbusfahrerProcessor::C_BUTTON, Engine::B_CLEAR); say("SEQUENCE CLEARED"); clearAt = 0.0; }
        else { clearAt = juce::Time::getMillisecondCounterHiRes(); say("CLEAR AGAIN TO EMPTY THE SEQUENCE"); }
    });
    led(XC[0] + 22, CY1 - 26, [this] { return proc.value(P_HOLD) ? 1.0f : 0.0f; });
    led(XC[1] + 22, CY1 - 26, [this] { return proc.seqOn[0].load() ? (proc.clockLed.load() ? 1.0f : 0.55f) : 0.0f; });
    led(XC[2] + 22, CY1 - 26, [this] { return proc.recOn.load() ? 1.0f : 0.0f; });
    auto *st = add<Steps>(*this);
    st->setBounds(juce::Rectangle<float>(16 * (Steps::CW + Steps::GX) - Steps::GX, 4 * (Steps::CH + Steps::GY) - Steps::GY)
                      .withPosition(XG0 + 24, SY0 + 46).toNearestInt());

    /* the header: the program's window and keys, EDIT, PHONE */
    auto *win = add<Window>(*this);
    win->setBounds(1060, 26, 380, 56);
    window = win;
    auto *pv = add<TextKey>(juce::String::fromUTF8("\xe2\x97\x80"), [this] { stepProgram(-1); });
    pv->setBounds(1016, 34, 40, 40);
    pv->tipLabel = "PROGRAM DOWN";
    auto *nx = add<TextKey>(juce::String::fromUTF8("\xe2\x96\xb6"), [this] { stepProgram(1); });
    nx->setBounds(1444, 34, 40, 40);
    nx->tipLabel = "PROGRAM UP";
    auto *sv = add<TextKey>("SAVE", [this] { writeDialog(); });
    sv->setBounds(1490, 34, 62, 40);
    auto *ed = add<TextKey>("EDIT", [this] { showEdit(true); });
    ed->setBounds(1556, 34, 58, 40);
    auto *ph = add<TextKey>("PHONE", [] {});
    ph->setBounds(1618, 34, 74, 40);
    ph->onClick = [this, ph] { proc.remote.showPanel(*this, ph->getBounds()); };
    phoneR = ph->getBounds().toFloat();
}

/* ----------------------------------------------------------------------------- the picture --- */
namespace
{
/* the layout's own check (GELENKBUSFAHRER_LAYCHECK): every scale ring, legend, tab and line of the panel noted as it is
 * drawn, then measured against each other, so that nothing touches (a tick on a line, a tab on a scale) */
namespace lay {
struct Ring { juce::Point<float> c; float r, span; };
struct Box { juce::Rectangle<float> r; juce::String name; bool tab; };
struct Rec { std::vector<Ring> rings; std::vector<Box> boxes; std::vector<juce::Line<float>> lines; };
Rec *rec = nullptr;
void line(juce::Graphics &g, float x1, float y1, float x2, float y2, float lw)
{
    g.drawLine(x1, y1, x2, y2, lw);
    if (rec) rec->lines.push_back({x1, y1, x2, y2});
}
float distTo(juce::Rectangle<float> r, juce::Point<float> p, juce::Point<float> *near = nullptr)
{
    juce::Point<float> q(juce::jlimit(r.getX(), r.getRight(), p.x), juce::jlimit(r.getY(), r.getBottom(), p.y));
    if (near) *near = q;
    return p.getDistanceFrom(q);
}
bool hits(juce::Line<float> l, juce::Rectangle<float> r)
{
    for (int i = 0; i <= 40; i++)
        if (r.contains(l.getPointAlongLineProportionally((float)i / 40.0f))) return true;
    return false;
}
int report(const Rec &R)
{
    int bad = 0;
    auto say = [&](const juce::String &m) { std::fprintf(stderr, "LAYOUT: %s\n", m.toRawUTF8()); bad++; };
    auto where = [](juce::Point<float> c) { return "(" + juce::String((int)c.x) + "," + juce::String((int)c.y) + ")"; };
    for (auto &k : R.rings) {
        for (auto &l : R.lines) {
            juce::Point<float> q;
            float d = l.getDistanceFromPoint(k.c, q);
            if (d < k.r + 1.0f + 8.0f) say("scale " + where(k.c) + " r" + juce::String(k.r, 0) + " is " + juce::String(d - k.r - 1.0f, 1) + " from a line");
        }
        for (auto &b : R.boxes) {
            juce::Point<float> q;
            float d = distTo(b.r, k.c, &q);
            float ang = std::atan2(q.x - k.c.x, -(q.y - k.c.y)) * 180.0f / 3.14159f;
            if (std::fabs(ang) > k.span + 8.0f && !b.tab) continue;    /* (in the scale's open bottom: its own name) */
            if (d < k.r + (b.tab ? 8.0f : 3.0f)) say("scale " + where(k.c) + " touches '" + b.name + "' (" + juce::String(d - k.r, 1) + ")");
        }
        for (auto &o : R.rings)
            if (&o < &k && o.r > 4.0f && k.r > 4.0f && o.c.getDistanceFrom(k.c) < o.r + k.r + 6.0f)
                say("scales " + where(k.c) + " and " + where(o.c) + " too close");
    }
    for (auto &b : R.boxes) {
        if (!b.tab)
            for (auto &l : R.lines)
                if (hits(l, b.r.expanded(4.0f))) say("'" + b.name + "' " + where(b.r.getCentre()) + " on a line");
        for (auto &o : R.boxes)
            if (&o < &b && o.r.expanded(1.0f).intersects(b.r)) say("'" + b.name + "' and '" + o.name + "' overlap");
    }
    return bad;
}
} // namespace lay
void legend(juce::Graphics &g, const juce::String &t, float cx, float y, float size = 13.0f, float w = 120.0f,
            juce::Justification j = juce::Justification::centred)
{
    g.setColour(col::legend);
    g.setFont(font(Face::label, size * LG));
    g.drawFittedText(t, juce::Rectangle<float>(cx - w * 0.5f, y, w, size * 1.4f).toNearestInt(), j, 1, 0.82f);
    if (lay::rec) {
        float tw = juce::jmin(w, textWidth(font(Face::label, size * LG), t)), x = cx - w * 0.5f;
        if (j.testFlags(juce::Justification::horizontallyCentred)) x = cx - tw * 0.5f;
        else if (j.testFlags(juce::Justification::right)) x = cx + w * 0.5f - tw;
        lay::rec->boxes.push_back({{x, y + size * 0.2f, tw, size * 1.0f}, t, false});
    }
}
/* the scale round a knob: fine ticks over its sweep, a dot at its start (at the top for the ones with a middle) */
void scale(juce::Graphics &g, float x, float y, float capD, bool bipolar, float span = 150.0f, int n = 31)
{
    const float r0 = capD * 0.5f + 3.0f, r1 = capD * 0.5f + 9.0f;
    g.setColour(col::legend.withAlpha(0.86f));
    for (int i = 0; i < n; i++) {
        float a = deg(-span + 2.0f * span * (float)i / (float)(n - 1));
        bool lng = i == 0 || i == n - 1 || (bipolar && i == n / 2);
        float rr = lng ? r1 + 3.0f : r1;
        g.drawLine(x + r0 * std::sin(a), y - r0 * std::cos(a), x + rr * std::sin(a), y - rr * std::cos(a), 1.15f);
    }
    if (lay::rec && n > 2) lay::rec->rings.push_back({{x, y}, r1 + 3.6f, span});
}
/* two small names by a scale's open ends (left and right, outside the ticks) */
void endNames(juce::Graphics &g, float x, float y, float capD, const juce::String &l, const juce::String &r, float size)
{
    const float rr = capD * 0.5f + 12.6f + 15.0f, cx = 0.707f * rr, cy = 0.707f * rr;
    legend(g, l, x - cx, y + cy - 0.7f * size, size, 34);
    legend(g, r, x + cx, y + cy - 0.7f * size, size, 34);
}
/* the small waveform pictures */
void glyph(juce::Graphics &g, int kind, juce::Point<float> c, float s)
{
    juce::Path p;
    const float w = s, h = s * 0.62f, x0 = c.x - w * 0.5f, y0 = c.y - h * 0.5f;
    if (lay::rec) lay::rec->boxes.push_back({{x0, y0, w, h}, "glyph " + juce::String(kind), false});
    switch (kind) {
    case 0:   /* sine */
        for (int i = 0; i <= 20; i++) {
            float t = (float)i / 20.0f;
            juce::Point<float> q(x0 + w * t, c.y - h * 0.5f * std::sin(t * 2.0f * PI));
            if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
        }
        break;
    case 1: p.startNewSubPath(x0, y0 + h); p.lineTo(c.x, y0); p.lineTo(x0 + w, y0 + h); break;   /* triangle */
    case 2: p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + w * 0.2f, y0 + h); p.lineTo(x0 + w * 0.2f, y0); p.lineTo(x0 + w * 0.6f, y0);
            p.lineTo(x0 + w * 0.6f, y0 + h); p.lineTo(x0 + w, y0 + h); p.lineTo(x0 + w, y0); break;    /* square */
    case 3: p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + w, y0); p.lineTo(x0 + w, y0 + h); break;     /* saw */
    case 4: {   /* noise */
        juce::Random r(5);
        for (int i = 0; i < 9; i++) {
            float hh = h * (0.3f + 0.7f * r.nextFloat());
            p.startNewSubPath(x0 + w * (float)i / 8.0f, c.y - hh * 0.5f);
            p.lineTo(x0 + w * (float)i / 8.0f, c.y + hh * 0.5f);
        }
        break;
    }
    case 5: p.startNewSubPath(x0, y0); p.lineTo(x0 + w * 0.5f, y0 + h); p.lineTo(x0 + w, y0); p.lineTo(x0 + w, y0 + h); break;   /* saw down */
    default: break;
    }
    g.setColour(col::legend);
    g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
}
/* a section's tab on a frame line: a pale pill with the name in dark italic */
void tab(juce::Graphics &g, const juce::String &t, float cx, float y, float w = 50.0f)
{
    auto r = juce::Rectangle<float>(w, 20.0f).withCentre({cx, y});
    g.setColour(col::line);
    g.fillRoundedRectangle(r, 6.0f);
    if (lay::rec) lay::rec->boxes.push_back({r, "tab " + t, true});
    g.setColour(col::ink);
    g.setFont(font(Face::label, 14.0f * LG).italicised());
    g.drawText(t, r, juce::Justification::centred);
}
void pill(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r)
{
    g.setColour(col::line);
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    if (lay::rec) lay::rec->boxes.push_back({r, "pill " + t, false});
    g.setColour(col::ink);
    g.setFont(font(Face::label, 12.5f * LG));
    g.drawText(t, r, juce::Justification::centred);
}
} // namespace

void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    auto face = Rectangle<float>(0, 0, (float)W, (float)H);
    drawPanelFace(g, face, sc);
    lay::Rec rec;
    static const bool check = std::getenv("GELENKBUSFAHRER_LAYCHECK") != nullptr;
    if (check) lay::rec = &rec;
    /* the name: GELENK in the print's white, BUSFAHRER in the light's colour; what it is beside it */
    {
        g.setFont(font(Face::title, 46.0f));
        float x = 60.0f;
        g.setColour(col::legend);
        g.drawText("GELENK", Rectangle<float>(x, 26, 260, 54), Justification::centredLeft);
        float w1 = textWidth(font(Face::title, 46.0f), "GELENK");
        g.setColour(col::accent.withMultipliedSaturation(0.95f));
        g.drawText("BUSFAHRER", Rectangle<float>(x + w1 + 2.0f, 26, 320, 54), Justification::centredLeft);
        float w2 = textWidth(font(Face::title, 46.0f), "BUSFAHRER");
        g.setColour(col::legend.withAlpha(0.92f));
        g.setFont(font(Face::label, 22.0f));
        g.drawText("monophonic synthesizer", Rectangle<float>(x + w1 + w2 + 22.0f, 41, 300, 36), Justification::centredLeft);
    }
    const float lw = 2.0f;
    auto frame = [&](Rectangle<float> f) {
        g.setColour(col::line);
        g.drawRoundedRectangle(f.reduced(lw * 0.5f), 14.0f, lw);
        if (lay::rec)
            for (auto e : {Line<float>(f.getX(), f.getY() + 1, f.getRight(), f.getY() + 1), Line<float>(f.getX(), f.getBottom() - 1, f.getRight(), f.getBottom() - 1),
                           Line<float>(f.getX() + 1, f.getY(), f.getX() + 1, f.getBottom()), Line<float>(f.getRight() - 1, f.getY(), f.getRight() - 1, f.getBottom())})
                lay::rec->lines.push_back(e);
    };
    /* the switch-knobs' printed positions */
    auto around = [&](float x, float y, float d, const std::vector<float> &ang, std::initializer_list<const char *> names, float size = 11.0f, float out = 13.0f) {
        int i = 0;
        for (auto *nm : names) {
            float a = deg(ang[(size_t)i++]), rr = d * 0.5f + out + size * 0.5f;
            legend(g, nm, x + rr * std::sin(a), y - rr * std::cos(a) - size * 0.7f, size, 44);
        }
    };
    /* a vertical slide's position names, to its right */
    auto slideNames = [&](float x, float y, std::initializer_list<const char *> names, float size = 11.0f) {
        int i = 0;
        for (auto *nm : names) {
            float yy = y + (float)(i++ - 1) * ((Slide::LEN - Slide::WID) * 0.5f);
            legend(g, nm, x + 22.0f + 30.0f, yy - size * 0.7f, size, 60, Justification::centredLeft);
        }
    };

    /* ---- the voice */
    frame({FX0, FY0, FX1 - FX0, FY1 - FY0});
    g.setColour(col::line);
    for (float x : {XD1, XD2, XD3, XD4, XD5}) lay::line(g, x, FY0 + 8, x, FY1 - 8, lw);
    tab(g, "LFO", (FX0 + XD1) * 0.5f, FY0, 54);
    tab(g, "VCO", (XD1 + XD2) * 0.5f, FY0, 54);
    tab(g, "SOURCE", (XD2 + XD3) * 0.5f, FY0, 80);
    tab(g, "VCF", (XD3 + XD4) * 0.5f, FY0, 54);
    tab(g, "ENV", (XD4 + XD5) * 0.5f, FY0, 54);
    tab(g, "OUT", (XD5 + FX1) * 0.5f, FY0, 54);
    for (auto s : {Rectangle<float>(FX0, FY0, XD1 - FX0, FY1 - FY0), Rectangle<float>(XD1, FY0, XD2 - XD1, FY1 - FY0), Rectangle<float>(XD2, FY0, XD3 - XD2, FY1 - FY0),
                   Rectangle<float>(XD3, FY0, XD4 - XD3, FY1 - FY0), Rectangle<float>(XD4, FY0, XD5 - XD4, FY1 - FY0), Rectangle<float>(XD5, FY0, FX1 - XD5, FY1 - FY0)})
        szoom::record(s, Rectangle<float>(80, 22).withCentre({s.getCentreX(), FY0}));
    /* LFO */
    scale(g, XL1, TY, DM, false);
    legend(g, "RATE", XL1, TY + 44, 13.0f);
    scale(g, XL2, TY, DM, false);
    legend(g, "DELAY", XL2, TY + 44, 13.0f);
    {
        const auto &a = A_LWAVE;
        const float rr = DM * 0.5f + 16.0f;
        int kinds[4] = {1, 2, 3, 0};
        for (int i = 0; i < 4; i++) glyph(g, kinds[i], {XLM + rr * std::sin(deg(a[(size_t)i])), BY - rr * std::cos(deg(a[(size_t)i]))}, 13.0f);
        legend(g, "RND", XLM + (rr + 6.0f) * std::sin(deg(a[4])), BY - (rr + 6.0f) * std::cos(deg(a[4])) - 8.0f, 11.0f, 36);
        legend(g, "NOISE", XLM + (rr + 10.0f) * std::sin(deg(a[5])), BY - (rr + 10.0f) * std::cos(deg(a[5])) - 8.0f, 11.0f, 44);
    }
    legend(g, "WAVE", XLM, BY + 44, 13.0f);
    /* VCO */
    around(XV1, TY, DM, A_RANGE, {"16'", "8'", "4'", "2'"});
    legend(g, "RANGE", XV1, TY + 44, 13.0f);
    scale(g, XV2, TY, DM, false);
    legend(g, "MOD", XV2, TY + 44, 13.0f);
    scale(g, XV3, TY, DM, true);
    legend(g, "ENV", XV3, TY + 44, 13.0f);
    scale(g, XVP, BY, DM, false);
    legend(g, "PULSE WIDTH", XVP, BY + 44, 13.0f, 110);
    slideNames(XVS, BY - 6, {"LFO", "MAN", "ENV"});
    legend(g, "PWM", XVS + 10, BY + 44, 13.0f, 60);
    /* SOURCE */
    scale(g, XS1, TY, DM, false);
    legend(g, "PULSE", XS1, TY + 44, 13.0f);
    scale(g, XS2, TY, DM, false);
    legend(g, "SAW", XS2, TY + 44, 13.0f);
    scale(g, XS3, TY, DM, false);
    legend(g, "SUB", XS3, TY + 44, 13.0f);
    glyph(g, 2, {XS1, TY - 66}, 13.0f);
    glyph(g, 3, {XS2, TY - 66}, 13.0f);
    scale(g, XS1, BY, DM, false);
    legend(g, "NOISE", XS1, BY + 44, 13.0f);
    scale(g, XS2, BY, DM, false);
    legend(g, "DRIVE", XS2, BY + 44, 13.0f);
    slideNames(XS3 - 16, BY - 6, {"-1 OCT", "-2 OCT", "-2 PUL"}, 10.5f);
    legend(g, "SUB TYPE", XS3 + 4, BY + 44, 13.0f, 80);
    /* VCF */
    scale(g, XF1, TY, DL, false);
    legend(g, "CUTOFF", XF1, TY + 48, 13.0f);
    scale(g, XF2, TY, DM, false);
    legend(g, "RES", XF2, TY + 44, 13.0f);
    scale(g, XB1, BY, DM, false);
    legend(g, "ENV", XB1, BY + 44, 13.0f);
    scale(g, XB2, BY, DM, false);
    legend(g, "MOD", XB2, BY + 44, 13.0f);
    scale(g, XB3, BY, DM, false);
    legend(g, "KYBD", XB3, BY + 44, 13.0f);
    /* ENV */
    const char *adsr[4] = {"A", "D", "S", "R"};
    for (int i = 0; i < 4; i++) {
        scale(g, XE[i], TY, DS, false);
        legend(g, adsr[i], XE[i], TY + 40, 13.0f, 40);
        scale(g, XE[i], BY, DS, false);
        legend(g, adsr[i], XE[i], BY + 40, 13.0f, 40);
    }
    pill(g, "ENV 1", Rectangle<float>(56, 17).withCentre({(XE[0] + XE[3]) * 0.5f, TY - 58}));
    pill(g, "ENV 2", Rectangle<float>(56, 17).withCentre({(XE[0] + XE[3]) * 0.5f, BY - 58}));
    slideNames(XES - 14, TY - 2, {"G+T", "GATE", "LFO"});
    legend(g, "TRIG", XES - 4, TY + 44, 13.0f, 60);
    slideNames(XES - 14, BY - 6, {"ENV 1", "ENV 2", "GATE"});
    legend(g, "VCA", XES - 4, BY + 44, 13.0f, 60);
    /* OUT */
    {
        const char *pn[3] = {"OFF", "AUTO", "ON"};
        for (int i = 0; i < 3; i++)
            legend(g, pn[i], XO + (float)(i - 1) * ((Slide::LEN - Slide::WID) * 0.5f + 8.0f), 138, 11.0f, 40);
        legend(g, "PORTAMENTO", XO, 200, 13.0f, 120);
    }
    scale(g, XO, 268, DS, false);
    legend(g, "GLIDE", XO, 268 + 40, 13.0f);
    scale(g, XO, 410, DL - 6, false);
    legend(g, "VOLUME", XO, 410 + 46, 13.0f);

    /* ---- the performance strip */
    frame({FX0, SY0, FX1 - FX0, SY1 - SY0});
    g.setColour(col::line);
    lay::line(g, XG0, SY0 + 8, XG0, SY1 - 8, lw);
    tab(g, "ARP / SEQ", (FX0 + XG0) * 0.5f, SY0, 96);
    tab(g, "SEQUENCE", (XG0 + FX1) * 0.5f, SY0, 100);
    szoom::record(Rectangle<float>(FX0, SY0, XG0 - FX0, SY1 - SY0), Rectangle<float>(96, 22).withCentre({(FX0 + XG0) * 0.5f, SY0}));
    szoom::record(Rectangle<float>(XG0, SY0, FX1 - XG0, SY1 - SY0), Rectangle<float>(100, 22).withCentre({(XG0 + FX1) * 0.5f, SY0}));
    around(XP[0], PY, DM, A_MODE, {"OFF", "ARP", "SEQ"});
    legend(g, "MODE", XP[0], PY + 44, 13.0f);
    around(XP[1], PY, DM, A_ARP, {"UP", "DN", "U/D", "RND", "ORD"});
    legend(g, "ARP", XP[1], PY + 44, 13.0f);
    around(XP[2], PY, DM, A_OCT, {"1", "2", "3"});
    legend(g, "OCTAVES", XP[2], PY + 44, 13.0f);
    around(XP[3], PY, DM, A_RATE, {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"}, 10.5f, 15.0f);
    legend(g, "RATE", XP[3], PY + 44, 13.0f);
    scale(g, XP[4], PY, DM, false);
    legend(g, "GATE", XP[4], PY + 44, 13.0f);
    const char *cn[6] = {"HOLD", "RUN", "REC", "REST", "TIE", "CLEAR"};
    for (int i = 0; i < 6; i++) legend(g, cn[i], XC[i % 3], (i < 3 ? CY1 : CY2) + 24, 12.0f, 56);
    for (int r = 0; r < 4; r++)
        legend(g, String(r * 16 + 1), XG0 + 15.0f, SY0 + 46 + (float)r * (Steps::CH + Steps::GY) + 12.0f, 10.0f, 12);
    /* the maker's tag: a worn sticker bottom right */
    {
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(-0.018f, FX1 - 80, (float)H - 28));
        drawTag(g, Rectangle<float>(FX1 - 166, (float)H - 46, 166, 34), col::legend.withAlpha(0.92f), RectanglePlacement::centred);
    }
    for (Point<float> s : {Point<float>(16, 16), Point<float>((float)W - 16, 16), Point<float>(16, (float)H - 16), Point<float>((float)W - 16, (float)H - 16)})
        drawScrew(g, s, 5.0f);
    drawPanelEdge(g, face);
    /* a few years on the road: dust and smudges between the controls, never on them */
    std::vector<Rectangle<float>> keepOut, knobs;
    for (auto *c : getChildren())
        if (c->isVisible()) {
            if (auto *k = dynamic_cast<Knob *>(c)) knobs.push_back(k->cap() + k->getPosition().toFloat());
            else keepOut.push_back(c->getBounds().toFloat());
        }
    if (check) {
        lay::rec = nullptr;
        std::fprintf(stderr, "LAYOUT: %d problems\n", lay::report(rec));
    }
    rvart::wear(g, face, 1.0f / sc, {{XF1, TY}, {XS2, TY}, {XO, 410}, {XP[0], PY}, {XE[1], TY}}, keepOut, knobs);
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    float full = sharp.full(sc);
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = juce::Image(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

/* the palette under the light: at night the print, the frames and the steel take the bulb's warmth */
void Panel::applyLight()
{
    rvui::setTheme(8);
    if (nightLook) {
        auto warm = [](juce::Colour c) {
            auto f = [](juce::uint8 v, float k) { float x = std::pow((float)v / 255.0f, 2.2f) * k; return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(std::pow(x, 1.0f / 2.2f) * 255.0f)); };
            return juce::Colour(f(c.getRed(), BULB_R), f(c.getGreen(), BULB_G), f(c.getBlue(), BULB_B));
        };
        col::legend = warm(col::legend);
        col::line = warm(col::line);
        col::chassis = warm(col::chassis);
        rvart::setTint(BULB_R, BULB_G, BULB_B);
    } else
        rvart::setTint(1.0f, 1.0f, 1.0f);
    rvart::releaseRendered();
    nightMap = juce::Image();
}

void Panel::setNight(bool on)
{
    nightLook = on;
    winsize::remember("GELENKBUSFAHRER", {{"night", on ? 1.0 : 0.0}});
    applyLight();
    for (auto *c : getChildren()) c->repaint();
    redrawPanel();
}

/* the desk lamp's light over the whole picture: a quarter-size map, stretched smooth - each pixel the colour that,
 * laid over the panel, leaves of it what the lamp lights (lum) and warms it a little (the shade's warm bulb) */
void Panel::paintOverChildren(juce::Graphics &g)
{
    using namespace juce;
    if (!nightLook) return;
    if (!nightMap.isValid()) {
        const int w = W / 4, h = H / 4;
        nightMap = Image(Image::ARGB, w, h, false);
        Image::BitmapData bd(nightMap, Image::BitmapData::writeOnly);
        const float wr = 1.0f, wg = 0.62f, wb = 0.30f, warm = 0.0f;     /* (the bulb's colour is in the parts themselves) */
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const float lum = lampAt(((float)x + 0.5f) * 4.0f, ((float)y + 0.5f) * 4.0f);
                const float A = 1.0f - lum * (1.0f - warm);              /* (the colour left: c * lum * (1 - warm) + bulb * warm * lum) */
                const float k = warm * lum;
                auto *p = (PixelARGB *)bd.getPixelPointer(x, y);
                p->setARGB((uint8)jlimit(0, 255, (int)std::lround(A * 255.0f)), (uint8)jlimit(0, 255, (int)std::lround(k * wr * 255.0f)),
                           (uint8)jlimit(0, 255, (int)std::lround(k * wg * 255.0f)), (uint8)jlimit(0, 255, (int)std::lround(k * wb * 255.0f)));
            }
    }
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.drawImage(nightMap, getLocalBounds().toFloat(), RectanglePlacement::stretchToFit);
    /* what glows by itself: the LEDs, the program window's letters */
    for (auto *c : leds)
        if (auto *l = dynamic_cast<Led *>(c))
            l->paintGlow(g, c->getBounds().toFloat().getCentre());
    if (auto *w = dynamic_cast<Window *>(window)) {
        Graphics::ScopedSaveState ss(g);
        g.setOrigin(w->getPosition());
        w->paintText(g, w->getLocalBounds().toFloat().reduced(4.0f));
    }
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    if (int i = watch.poll(proc); i >= 0 && isShowing()) {
        auto *moved = proc.getParameters()[i];
        for (int p = 0; p < NPARAM; p++)
            if (proc.param(p) == moved) { touch(p); break; }
    }
}

std::vector<szoom::Section> Panel::zoomSections()
{
    return szoom::collect([this](juce::Graphics &g) { paintBackground(g, 1.0f); });
}

/* ============================================================================== the editor === */
GelenkbusfahrerEditor::GelenkbusfahrerEditor(GelenkbusfahrerProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, GelenkbusfahrerPanel::W, GelenkbusfahrerPanel::H);
    zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>());
    const double W = GelenkbusfahrerPanel::W, H = GelenkbusfahrerPanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.3, 1.6, fit);
    /* the first time: at most 100 % and about 70 % of the screen (a host's own frame round it); after that as it was
       left, never larger than the screen */
    double first = juce::jmin(1.0, 0.70 * area.getWidth() / W, 0.70 * area.getHeight() / H);
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.3), (int)(H * 0.3), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("GELENKBUSFAHRER", first);
    s = juce::jlimit(0.3, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    edit = std::make_unique<EditPage>(proc, [this] { showEdit(false); });
    addChildComponent(*edit);
    panel.onEdit = [this](bool on) { showEdit(on); };
    help.withManual(kManual, juce::String::fromUTF8("GELENKBUSFAHRER"));
    help.withZoom();
    help.onChange = [this] { zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>()); };
    addAndMakeVisible(help);
    placeHelp();
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Slide *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Cap *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Steps *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Window *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<TextKey *>(&c)) return k->tip();
        return {};
    });
    if (std::getenv("GELENKBUSFAHRER_EDIT") != nullptr)   /* (the picture tool: the page open) */
        showEdit(true);
    if (welcome::pending("GELENKBUSFAHRER")) {
        welcome::Card::Info wi;
        wi.plugin = "GELENKBUSFAHRER";
        wi.title = "GELENKBUSFAHRER";
        wi.glow = rvui::col::accent;
        for (int i = 1; i < gb::NFACTORY && i <= 3; i++) {
            juce::String n(gb::FACTORY[i].name);
            wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n);
        }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<GelenkbusfahrerEditor>(this)] {
            if (sp != nullptr) sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

GelenkbusfahrerEditor::~GelenkbusfahrerEditor()
{
    if (sized && getWidth() > 0) {
        double s = (double)getWidth() / (double)GelenkbusfahrerPanel::W;
        proc.uiScale = (float)s;
        proc.uiScaleSet = true;
        winsize::remember("GELENKBUSFAHRER", s);
    }
}

void GelenkbusfahrerEditor::placeHelp()
{
    /* (in the header, right of PHONE) */
    help.place(0.975f, 0.066f, 0.022f);
}

void GelenkbusfahrerEditor::showEdit(bool on)
{
    edit->setVisible(on);
    if (on) {
        edit->toFront(true);
        edit->grabKeyboardFocus();
    }
    help.toFront(false);
}

void GelenkbusfahrerEditor::resized()
{
    const float s = (float)getWidth() / (float)GelenkbusfahrerPanel::W;
    if (edit != nullptr) {
        edit->setTransform(juce::AffineTransform::scale(s));
        edit->setBounds((GelenkbusfahrerPanel::W - EditPage::W) / 2, 160, EditPage::W, EditPage::H);
    }
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("GELENKBUSFAHRER", (double)s);
}
