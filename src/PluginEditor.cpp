/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include <cstdlib>
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "BinaryData.h"
#include "ui/Art.h"
#include "../common/SwtdPicture.h"

using namespace rvui;
using namespace gb;
using Panel = GelenkbusfahrerPanel;
using juce::Colour;

namespace
{
constexpr float PI = 3.14159265f;
constexpr float ART = 2.0f;                                    /* (the materials' pixels per unit) */
inline float deg(float d) { return d * PI / 180.0f; }
/* the body: the top band, the header row, the faders' slots, the lower row */
constexpr float BAND_Y = 8, BODY_Y = 64, HEAD_Y = 76, DIV_Y0 = 72, DIV_Y1 = 356, LOW_Y = 364;
constexpr float SLOT_T = 152, SLOT_B = 324, CAP_T = 176, CAP_B = 300;   /* (the cap's centre travels CAP_T..CAP_B) */
constexpr float LAB_Y = 122, SUB_Y = 334, LY = 452;
/* the sections (x from, x to) */
struct Sec { const char *name; float x0, x1; };
const Sec SECS[8] = {{"GLIDE", 14, 162}, {"MODULATOR", 162, 372}, {"VCO", 372, 724}, {"SOURCE MIXER", 724, 1084},
                     {"VCF", 1084, 1366}, {"ENV 1", 1366, 1600}, {"ENV 2", 1600, 1832}, {"VCA", 1832, 1888}};
/* the switch-knobs' printed positions (degrees, 0 up) */
std::vector<float> spread(int n, float span)
{
    std::vector<float> a;
    for (int i = 0; i < n; i++) a.push_back(n < 2 ? 0.0f : -span + 2.0f * span * (float)i / (float)(n - 1));
    return a;
}
const std::vector<float> A_WAVE = spread(6, 100), A_RANGE = spread(4, 70);
const Colour GREEN(0xff3fe4ff), GREEN_DEEP(0xff0b8fbf), ORANGE(0xffff8a1c), PRINT(0xffe8eaea);

static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu()) return false;
    if (p != nullptr) swtd::MidiLearn::showMenuFor(c, p);
    return true;
}
float norm(Panel &pn, int p)
{
    const auto &d = PARAMS[p];
    return (float)(pn.proc.value(p) - d.lo) / (float)juce::jmax(1, d.hi - d.lo);
}
void setNorm(Panel &pn, int p, float t)
{
    const auto &d = PARAMS[p];
    pn.proc.param(p)->setValueNotifyingHost(pn.proc.param(p)->convertTo0to1((float)juce::jlimit(d.lo, d.hi, d.lo + (int)std::lround(t * (float)(d.hi - d.lo)))));
}
/* a light seen through its window: brightest in the middle, the colour deeper to the edges, a glow that stays inside
   the part (r: the window, on 0..1) */
void litWindow(juce::Graphics &g, juce::Rectangle<float> r, float on, Colour c, Colour deep, float rad)
{
    using namespace juce;
    g.setColour(Colour(0xff0b0f0c));
    g.fillRoundedRectangle(r, rad);
    if (on <= 0.01f) {
        g.setColour(c.withAlpha(0.10f));
        g.fillRoundedRectangle(r.reduced(1.0f), rad);
        return;
    }
    ColourGradient gr(c.interpolatedWith(Colours::white, 0.55f).withAlpha(on), r.getCentreX(), r.getCentreY(), deep.withAlpha(on), r.getRight(), r.getCentreY(), true);
    g.setGradientFill(gr);
    g.fillRoundedRectangle(r, rad);
    g.setColour(Colours::white.withAlpha(0.35f * on));
    g.fillRoundedRectangle(r.withSizeKeepingCentre(r.getWidth() * 0.55f, juce::jmax(1.0f, r.getHeight() * 0.28f)), rad * 0.5f);
}

/* a hair of the lamp on a dark cap's upper and left edge, so black parts read on the black panel */
static void rimLight(juce::Graphics &g, juce::Rectangle<float> r, float rad)
{
    juce::Path p;
    p.addRoundedRectangle(r, rad);
    g.saveState();
    g.reduceClipRegion(r.withHeight(r.getHeight() * 0.5f).toNearestInt());
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.30f), r.getX(), r.getY(), juce::Colours::white.withAlpha(0.0f), r.getRight(), r.getY() + r.getHeight() * 0.5f, false));
    g.strokePath(p, juce::PathStrokeType(1.0f));
    g.restoreState();
}

/* ------------------------------------------------------------------------------- a fader --- */
/* a long-throw fader: its slot and scale are printed on the panel; here the black cap, its grip ridges, its lit
 * window (green, glowing from inside); every cap a hair off and worn its own way */
class Fader : public juce::Component, public Panel::Live
{
public:
    Fader(Panel &pn, int param, juce::uint32 v) : panel(pn), p(param), variant(v) {}
    static constexpr float CW = 34, CH = 52;
    static juce::Rectangle<float> boundsAt(float x) { return {x - 26.0f, SLOT_T - 34.0f, 52.0f, SLOT_B - SLOT_T + 68.0f}; }
    float capY() const { return CAP_B - norm(panel, p) * (CAP_B - CAP_T) - (float)getY(); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        juce::Random rv((int64)variant);
        const float off = (rv.nextFloat() - 0.5f) * 1.2f, wear = rv.nextFloat();
        auto c = Point<float>((float)getWidth() * 0.5f + off, capY());
        auto r = Rectangle<float>(CW, CH).withCentre(c);
        /* its shadow on the panel (the lamp up to the left) */
        for (int i = 0; i < 6; i++) {
            float t = (float)i / 5.0f;
            g.setColour(Colours::black.withAlpha(0.10f * (1.0f - t)));
            g.fillRoundedRectangle(r.translated(2.5f, 4.0f).expanded(1.0f + t * 4.0f), 4.0f + t * 3.0f);
        }
        /* the body: satin black plastic, lit from the top left */
        g.setGradientFill(ColourGradient(Colour(0xff2b2d31), r.getX(), r.getY(), Colour(0xff0d0e10), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 3.5f);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.08f), r.getX(), 0, Colours::transparentWhite, r.getX() + 9.0f, 0, false));
        g.fillRoundedRectangle(r, 3.5f);
        /* the two grips: a raised lip at each end, its ridges */
        for (int e = 0; e < 2; e++) {
            auto gr = e == 0 ? r.withHeight(15.0f) : r.withTrimmedTop(CH - 15.0f);
            g.setGradientFill(ColourGradient(Colour(0xff202124), 0, gr.getY(), Colour(0xff0e0f10), 0, gr.getBottom(), false));
            g.fillRoundedRectangle(gr.reduced(0.5f), 3.0f);
            for (int k = 1; k < 4; k++) {
                float y = gr.getY() + gr.getHeight() * (float)k / 4.0f;
                g.setColour(Colours::black.withAlpha(0.3f));
                g.drawHorizontalLine((int)y, gr.getX() + 3.0f, gr.getRight() - 3.0f);
                g.setColour(Colours::white.withAlpha(0.025f + 0.025f * (e == 0 ? wear : 0.0f)));
                g.drawHorizontalLine((int)y + 1, gr.getX() + 3.0f, gr.getRight() - 3.0f);
            }
            if (e == 0) {   /* (the thumb's polish on the upper grip) */
                g.setColour(Colours::white.withAlpha(0.02f + 0.03f * wear));
                g.fillEllipse(gr.reduced(6.0f, 3.0f));
            }
        }
        /* the window and its light */
        auto w = Rectangle<float>(CW - 10.0f, 6.0f).withCentre(r.getCentre());
        litWindow(g, w, 0.92f - 0.1f * wear, GREEN, GREEN_DEEP, 1.5f);
        ColourGradient glow(GREEN.withAlpha(0.14f), w.getCentreX(), w.getCentreY(), GREEN.withAlpha(0.0f), w.getRight() + 3.0f, w.getCentreY(), true);
        g.setGradientFill(glow);
        g.fillRoundedRectangle(r.reduced(2.0f, 12.0f), 2.0f);
        g.setColour(Colours::black.withAlpha(0.6f));
        g.drawRoundedRectangle(r, 3.5f, 0.8f);
        rimLight(g, r.reduced(0.6f), 3.0f);
    }
    void poll() override
    {
        int v = panel.proc.value(p);
        if (v != shown) { shown = v; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (hostMenu(*this, e, panel.proc.param(p))) return;
        startY = e.position.y;
        startT = norm(panel, p);
        swtd::gestureBegin(panel.proc.param(p));
        panel.touch(p);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu()) return;
        float k = e.mods.isShiftDown() ? 0.25f : 1.0f;
        setNorm(panel, p, juce::jlimit(0.0f, 1.0f, startT + (startY - e.position.y) / (CAP_B - CAP_T) * k));
        panel.touch(p);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) { rightClick = false; return; }
        swtd::gestureEnd(panel.proc.param(p));
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int dir = swtd::wheelSteps(this, w);
        if (!dir) return;
        auto *q = panel.proc.param(p);
        panel.proc.setValue(p, panel.proc.value(p) + dir * juce::jmax(1, (PARAMS[p].hi - PARAMS[p].lo) / 100));
        swtd::gestureTouch(this, q);
        panel.touch(p);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        auto *q = panel.proc.param(p);
        swtd::gestureBegin(q);
        q->setValueNotifyingHost(q->getDefaultValue());
        swtd::gestureEnd(q);
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    const int p;

private:
    Panel &panel;
    juce::uint32 variant;
    bool rightClick = false;
    int shown = -99999;
    float startY = 0.0f, startT = 0.0f;
};

/* --------------------------------------------------------------------------- a slide switch --- */
/* the big black lever in its slot, an orange stripe across it, its positions top to bottom (a value for each) */
class Switch : public juce::Component, public Panel::Live
{
public:
    Switch(Panel &pn, int param, std::vector<int> values, juce::uint32 v) : panel(pn), p(param), vals(std::move(values)), variant(v) {}
    static constexpr float STEP = 22, CW = 32, CH = 56;
    static juce::Rectangle<float> boundsAt(float x, float y, int n) { return juce::Rectangle<float>(48.0f, STEP * (float)(n - 1) + CH + 18.0f).withCentre({x, y}); }
    int index() const
    {
        int v = panel.proc.value(p);
        for (size_t i = 0; i < vals.size(); i++) if (vals[i] == v) return (int)i;
        return 0;
    }
    float posY(int i) const { return (float)getHeight() * 0.5f + ((float)i - 0.5f * (float)(vals.size() - 1)) * STEP; }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        juce::Random rv((int64)variant);
        const float cx = (float)getWidth() * 0.5f + (rv.nextFloat() - 0.5f), wear = rv.nextFloat();
        /* the slot */
        auto slot = Rectangle<float>(10.0f, STEP * (float)(vals.size() - 1) + CH - 8.0f).withCentre({cx, (float)getHeight() * 0.5f});
        g.setColour(Colour(0xff050506));
        g.fillRoundedRectangle(slot, 4.0f);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.9f), 0, slot.getY(), Colours::transparentBlack, 0, slot.getY() + 10.0f, false));
        g.fillRoundedRectangle(slot, 4.0f);
        /* the lever */
        auto r = Rectangle<float>(CW, CH).withCentre({cx, posY(index())});
        for (int i = 0; i < 6; i++) {
            float t = (float)i / 5.0f;
            g.setColour(Colours::black.withAlpha(0.12f * (1.0f - t)));
            g.fillRoundedRectangle(r.translated(2.5f, 4.0f).expanded(1.0f + t * 3.0f), 5.0f + t * 3.0f);
        }
        g.setGradientFill(ColourGradient(Colour(0xff2c2e32), r.getX(), r.getY(), Colour(0xff0d0e10), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 5.0f);
        /* its face bends back at the top (a ramp for the thumb) */
        auto top = r.withHeight(CH * 0.42f);
        g.setGradientFill(ColourGradient(Colour(0xff3c3e43), 0, top.getY(), Colour(0xff1a1b1e), 0, top.getBottom(), false));
        g.fillRoundedRectangle(top.reduced(1.0f), 4.5f);
        g.setColour(Colours::white.withAlpha(0.07f + 0.06f * wear));
        g.drawHorizontalLine((int)top.getBottom(), r.getX() + 3.0f, r.getRight() - 3.0f);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.10f), r.getX(), 0, Colours::transparentWhite, r.getX() + 10.0f, 0, false));
        g.fillRoundedRectangle(r, 5.0f);
        /* the stripe: orange paint, a little worn at its ends */
        auto st = Rectangle<float>(CW - 12.0f, 5.0f).withCentre({r.getCentreX(), r.getCentreY()});   /* (level with the position dots) */
        g.setColour(ORANGE.withMultipliedBrightness(0.92f + 0.08f * wear));
        g.fillRoundedRectangle(st, 1.0f);
        g.setColour(Colours::white.withAlpha(0.18f));
        g.fillRect(st.withHeight(1.2f));
        g.setColour(Colour(0xff1b1c1e).withAlpha(0.5f * wear));
        g.fillRect(st.withWidth(2.0f).translated(st.getWidth() - 2.0f, 0.0f));
        g.setColour(Colours::black.withAlpha(0.7f));
        g.drawRoundedRectangle(r, 5.0f, 0.8f);
        rimLight(g, r.reduced(0.8f), 4.5f);
    }
    void poll() override
    {
        int i = index();
        if (i != shown) { shown = i; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, panel.proc.param(p))) return;
        pick(e.position.y);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) pick(e.position.y);
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    const int p;

private:
    Panel &panel;
    std::vector<int> vals;
    juce::uint32 variant;
    int shown = -1;
    void pick(float y)
    {
        int best = 0;
        float bd = 1e9f;
        for (size_t i = 0; i < vals.size(); i++)
            if (float dd = std::abs(posY((int)i) - y); dd < bd) { bd = dd; best = (int)i; }
        if (vals[(size_t)best] != panel.proc.value(p)) {
            panel.proc.setValue(p, vals[(size_t)best]);
            panel.touch(p);
        }
    }
};

/* ------------------------------------------------------------------------------- a knob --- */
/* black plastic, a ribbed side, a satin top, a white line; each one its own (the materials: MF FRANZBAER's). A
 * switch-knob (angles: its printed positions) clicks from one to the next. param -1: the VALUE knob (endless) */
class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &pn, int param, float diameter, juce::uint32 v, std::vector<float> positions = {})
        : panel(pn), p(param), d(diameter), variant(v), angles(std::move(positions)) {}
    static juce::Rectangle<float> boundsAt(float x, float y, float d) { return juce::Rectangle<float>(d + 24.0f, d + 24.0f).withCentre({x, y}); }
    float angleNow() const
    {
        if (p < 0) return endless;
        const int v = panel.proc.value(p);
        if (!angles.empty()) return deg(angles[(size_t)juce::jlimit(0, (int)angles.size() - 1, v - PARAMS[p].lo)]);
        return -0.75f * PI + 1.5f * PI * norm(panel, p);
    }
    void paint(juce::Graphics &g) override
    {
        auto imgs = fb_art::knob(d, getBounds().toFloat().getCentre(), variant, ART);
        float size = imgs.size;
        juce::Rectangle<float> r(((float)getWidth() - size) * 0.5f, ((float)getHeight() - size) * 0.5f, size, size);
        g.setOpacity(1.0f);
        g.drawImage(imgs.body, r, juce::RectanglePlacement::stretchToFit);
        float a = angleNow(), R = d * 0.5f, cx = r.getCentreX(), cy = r.getCentreY();
        float sx = std::sin(a), sy = -std::cos(a);
        float wear = (float)((variant >> 7) & 255) / 255.0f, w = d * 0.07f;
        g.setColour(Colour(0x60000000));
        g.drawLine(cx + sx * R * 0.16f, cy + sy * R * 0.16f + 0.5f, cx + sx * R * 0.8f, cy + sy * R * 0.8f + 0.5f, w + 0.8f);
        Colour paint = Colour(0xfff6f5f0).interpolatedWith(Colour(0xffe4ddcc), wear * 0.7f);
        juce::Path ptr;
        ptr.startNewSubPath(cx + sx * R * 0.16f, cy + sy * R * 0.16f);
        ptr.lineTo(cx + sx * R * 0.71f, cy + sy * R * 0.71f);
        g.setColour(paint.withAlpha(0.94f));
        g.strokePath(ptr, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(paint.withMultipliedBrightness(0.62f).withAlpha(0.85f - 0.4f * wear));
        g.drawLine(cx + sx * R * 0.71f, cy + sy * R * 0.71f, cx + sx * R * 0.8f, cy + sy * R * 0.8f, w * 0.9f);
        g.drawImage(imgs.gloss, r, juce::RectanglePlacement::stretchToFit);
        {   /* the lamp catches the knob's edge (up to the left): the knob stands out of the black panel */
            juce::Path arc;
            arc.addCentredArc(cx, cy, R * 0.96f, R * 0.96f, 0.0f, -2.6f, 0.4f, true);
            g.setColour(juce::Colours::white.withAlpha(0.26f));
            g.strokePath(arc, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            juce::Path ring;
            ring.addEllipse(cx - R * 0.98f, cy - R * 0.98f, R * 1.96f, R * 1.96f);
            g.setColour(juce::Colours::white.withAlpha(0.08f));
            g.strokePath(ring, juce::PathStrokeType(0.9f));
        }
    }
    void poll() override
    {
        if (p < 0) return;
        int v = panel.proc.value(p);
        if (v != shown) { shown = v; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (rightClick && onRightClick) { onRightClick(); return; }
        if (p >= 0 && hostMenu(*this, e, panel.proc.param(p))) return;
        if (rightClick) return;
        startY = e.position.y;
        if (p < 0) return;
        startV = panel.proc.value(p);
        swtd::gestureBegin(panel.proc.param(p));
        panel.touch(p);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu()) return;
        float dy = startY - e.position.y;
        if (p < 0) {                                       /* VALUE: steps (a detent every 14 px) */
            int steps = (int)(dy / 14.0f);
            if (steps != 0 && onStep) { onStep(steps); startY -= (float)steps * 14.0f; endless += 0.35f * (float)steps; repaint(); }
            return;
        }
        const int lo = PARAMS[p].lo, hi = PARAMS[p].hi, range = hi - lo;
        float px = juce::jlimit(0.22f, 22.0f, 240.0f / (float)juce::jmax(1, range)) * (e.mods.isShiftDown() ? 4.0f : 1.0f);
        panel.proc.setValue(p, juce::jlimit(lo, hi, startV + (int)std::lround(dy / px)));
        panel.touch(p);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) { rightClick = false; return; }
        if (p >= 0) swtd::gestureEnd(panel.proc.param(p));
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int dir = swtd::wheelSteps(this, w);
        if (!dir) return;
        if (p < 0) { if (onStep) onStep(dir); endless += 0.35f * (float)dir; repaint(); return; }
        const int range = PARAMS[p].hi - PARAMS[p].lo;
        auto *q = panel.proc.param(p);
        panel.proc.setValue(p, panel.proc.value(p) + dir * (range > 100 ? 10 : 1));
        swtd::gestureTouch(this, q);
        panel.touch(p);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || p < 0) return;
        auto *q = panel.proc.param(p);
        swtd::gestureBegin(q);
        q->setValueNotifyingHost(q->getDefaultValue());
        swtd::gestureEnd(q);
    }
    swtd::Found tip() const
    {
        swtd::Found f;
        if (p >= 0) { f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); }
        else f.label = "VALUE";
        return f;
    }
    std::function<void(int)> onStep;
    std::function<void()> onRightClick;   /* (instead of the host's menu: its own, which offers the host's too) */
    const int p;

private:
    Panel &panel;
    float d;
    juce::uint32 variant;
    std::vector<float> angles;
    bool rightClick = false;
    int shown = -99999, startV = 0;
    float startY = 0.0f, endless = 0.0f;
};

/* ---------------------------------------------------------------------- a square rubber key --- */
/* the transport's keys (and MENU, BACK, SEQ, ARP, SYNC): dark rubber, the print light grey; lit: a green ring of
 * light from inside round the key's edge */
class Key : public juce::Component, public Panel::Live
{
public:
    enum Icon { NONE, PLAY, RECORD, UP, DOWN };
    Key(juce::String t, Icon i, std::function<void(bool)> press, std::function<float()> lit = {})
        : text(std::move(t)), icon(i), onPress(std::move(press)), isLit(std::move(lit)) {}
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(4.0f);
        const float on = shown, rad = 1.8f;
        g.setColour(Colours::black.withAlpha(0.55f));
        g.fillRoundedRectangle(r.translated(1.0f, 2.0f).expanded(1.0f), rad + 1.0f);
        if (on > 0.01f) {   /* the light under the key's edge */
            g.setColour(GREEN.withAlpha(0.35f * on));
            g.fillRoundedRectangle(r.expanded(3.0f), rad + 1.0f);
            g.setColour(GREEN.interpolatedWith(Colours::white, 0.3f).withAlpha(0.9f * on));
            g.drawRoundedRectangle(r.expanded(1.2f), rad + 1.0f, 2.0f);
        }
        auto face = r.translated(0.0f, down ? 1.0f : 0.0f);
        g.setGradientFill(ColourGradient(Colour(0xff1f2022), face.getX(), face.getY(), Colour(0xff0d0e0f), face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle(face, rad);
        g.setColour(Colours::white.withAlpha(down ? 0.03f : 0.07f));
        g.drawRoundedRectangle(face.reduced(0.5f), rad, 1.0f);
        g.setColour(PRINT.withAlpha(0.88f));
        auto c = face.getCentre();
        const float s = juce::jmin(face.getWidth(), face.getHeight()) * 0.22f;
        Path ic;
        switch (icon) {
        case PLAY: ic.addTriangle(c.x - s * 0.7f, c.y - s, c.x - s * 0.7f, c.y + s, c.x + s, c.y); g.fillPath(ic); break;
        case RECORD: g.setColour(Colour(0xfff0a43c)); g.fillEllipse(Rectangle<float>(s * 1.5f, s * 1.5f).withCentre(c)); break;
        case UP: ic.addTriangle(c.x - s, c.y + s * 0.6f, c.x + s, c.y + s * 0.6f, c.x, c.y - s * 0.7f); g.fillPath(ic); break;
        case DOWN: ic.addTriangle(c.x - s, c.y - s * 0.6f, c.x + s, c.y - s * 0.6f, c.x, c.y + s * 0.7f); g.fillPath(ic); break;
        default:
            g.setFont(font(Face::label, juce::jmin(13.0f, face.getHeight() * 0.42f)));
            g.drawFittedText(label ? label() : text, face.reduced(2.0f).toNearestInt(), Justification::centred, 1, 0.8f);
        }
    }
    void poll() override
    {
        float v = isLit ? isLit() : 0.0f;
        if (std::abs(v - shown) > 0.03f) { shown = v; repaint(); }
        if (label) { auto s = label(); if (s != shownText) { shownText = s; repaint(); } }
    }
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
    swtd::Found tip() const { swtd::Found f; f.label = tipLabel.isNotEmpty() ? tipLabel : text; return f; }
    juce::String text, tipLabel;
    std::function<juce::String()> label;

private:
    Icon icon;
    std::function<void(bool)> onPress;
    std::function<float()> isLit;
    bool down = false;
    float shown = -1.0f;
    juce::String shownText;
};

/* ------------------------------------------------------------------------------- an LED --- */
class Led : public juce::Component, public Panel::Live
{
public:
    explicit Led(std::function<float()> lv) : level(std::move(lv)) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        const float v = jlimit(0.0f, 1.0f, shown);
        if (v > 0.02f) {
            g.setGradientFill(ColourGradient(GREEN.withAlpha(0.45f * v), c.x, c.y, GREEN.withAlpha(0.0f), c.x + 11.0f, c.y, true));
            g.fillEllipse(Rectangle<float>(22.0f, 22.0f).withCentre(c));
        }
        auto r = Rectangle<float>(9.0f, 5.0f).withCentre(c);
        litWindow(g, r, v, GREEN, GREEN_DEEP, 1.0f);
    }
    void poll() override
    {
        float v = level ? level() : 0.0f;
        if (std::abs(v - shown) > 0.03f) { shown = v; repaint(); }
    }

private:
    std::function<float()> level;
    float shown = -1.0f;
};

/* ------------------------------------------------------------------------ the sixteen step keys --- */
/* white keys lit from inside. SEQ: the page's sixteen steps - a note lit white, a tie half, a rest dark, the step
 * playing green; drag a key up or down for its note, double-click a rest, right-click for rest / tie / the end.
 * ARP (or SHIFT): the printed functions under them - the arpeggio's order (1-5), its octaves (7-9), the rate (11-16);
 * with SHIFT 1-4 choose the page */
class StepKey : public juce::Component, public Panel::Live
{
public:
    StepKey(Panel &pn, int k) : panel(pn), key(k) {}
    int step() const { return panel.page * 16 + key; }
    bool functionMode() const { return panel.shift; }
    bool trigMode() const { return !panel.shift && panel.proc.value(P_MODE) == MD_ARP; }
    float level(bool &green) const
    {
        green = false;
        auto &P = panel.proc;
        if (trigMode()) return (P.arpTrigMirror.load() >> key) & 1 ? 0.9f : 0.06f;
        if (functionMode()) {
            if (panel.proc.value(P_MODE) != MD_ARP && key < 4) return key == panel.page ? 1.0f : 0.15f;
            if (key < 5) return P.value(P_ARPMODE) == key ? 1.0f : 0.12f;
            if (key >= 6 && key <= 8) return P.value(P_ARPOCT) == key - 5 ? 1.0f : 0.12f;
            if (key >= 10) return P.value(P_RATE) == key - 10 ? 1.0f : 0.12f;
            return 0.0f;
        }
        const int s = step(), v = P.stepMirror[s].load(), len = P.value(P_SEQLEN);
        green = s == P.stepNow.load();
        if (s >= len) return 0.0f;
        return v >= 0 ? 0.35f + 0.6f * (float)P.velMirror[s].load() / 127.0f : v == ST_TIE ? 0.4f : 0.08f;   /* (a soft step: dimmer) */
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        bool green;
        const float v = level(green);
        auto r = getLocalBounds().toFloat().reduced(3.0f);
        g.setColour(Colours::black.withAlpha(0.6f));
        g.fillRoundedRectangle(r.translated(1.0f, 2.0f), 4.0f);
        /* the key: milky white plastic; lit from inside, its middle brightest */
        Colour base = Colour(0xffb9bcbe), lit = green ? GREEN.interpolatedWith(Colours::white, 0.35f) : Colour(0xfffdfdfb);
        Colour mid = base.interpolatedWith(lit, v), edge = base.darker(0.25f).interpolatedWith(green ? GREEN_DEEP : Colour(0xffd8dbdc), v * 0.8f);
        g.setGradientFill(ColourGradient(mid, r.getCentreX(), r.getCentreY(), edge, r.getRight(), r.getBottom(), true));
        g.fillRoundedRectangle(r, 4.0f);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.35f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(), r.getY() + r.getHeight() * 0.45f, false));
        g.fillRoundedRectangle(r.reduced(1.0f), 3.5f);
        g.setColour(Colours::black.withAlpha(0.35f));
        g.drawRoundedRectangle(r, 4.0f, 0.8f);
        if (!functionMode() && key == panel.selStep - panel.page * 16) {   /* (the step in hand: a thin frame) */
            g.setColour(Colour(0xff2a2c2f).withAlpha(0.8f));
            g.drawRoundedRectangle(r.reduced(3.0f), 3.0f, 1.2f);
        }
    }
    void poll() override
    {
        bool green;
        float v = level(green);
        int h = (int)(v * 100.0f) * 4 + (green ? 1 : 0) + (panel.selStep == step() ? 2 : 0);
        if (h != shown) { shown = h; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto &P = panel.proc;
        if (trigMode() && !e.mods.isPopupMenu()) {
            P.setArpTrig(P.arpTrigMirror.load() ^ (1 << key));
            panel.say("TRIGGER " + juce::String(key + 1) + ((P.arpTrigMirror.load() >> key) & 1 ? "  ON" : "  OFF"));
            return;
        }
        if (functionMode() && !e.mods.isPopupMenu()) {
            if (P.value(P_MODE) != MD_ARP && key < 4) { panel.page = key; panel.say("PAGE " + juce::String(key + 1) + " / 4"); return; }
            if (key < 5) { P.setValue(P_ARPMODE, key); panel.touch(P_ARPMODE); }
            else if (key >= 6 && key <= 8) { P.setValue(P_ARPOCT, key - 5); panel.touch(P_ARPOCT); }
            else if (key >= 10) { P.setValue(P_RATE, key - 10); panel.touch(P_RATE); }
            return;
        }
        const int s = step();
        panel.selStep = s;
        if (e.mods.isPopupMenu()) { menu(s); return; }
        startY = e.position.y;
        startX = e.position.x;
        int v = P.stepMirror[s].load();
        startV = v >= 0 ? v : 48;
        startVel = P.velMirror[s].load();
        show(s);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (functionMode() || trigMode() || e.mods.isPopupMenu()) return;
        const int s = step();
        const float dx = e.position.x - startX, dy = startY - e.position.y;
        if (std::abs(dx) > std::abs(dy) + 4.0f || velDrag) {   /* (sideways: the step's velocity) */
            velDrag = true;
            int vv = juce::jlimit(1, 127, startVel + (int)std::lround(dx / 1.5f));
            if (vv != panel.proc.velMirror[s].load()) { panel.proc.setStepVel(s, vv); panel.say("STEP " + juce::String(s + 1) + "  VEL " + juce::String(vv)); }
            return;
        }
        int v = juce::jlimit(0, 127, startV + (int)std::lround(dy / 6.0f));
        if (v != panel.proc.stepMirror[s].load()) { panel.proc.setStep(s, v); show(s); }
    }
    void mouseUp(const juce::MouseEvent &) override { velDrag = false; }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (functionMode() || trigMode() || e.mods.isPopupMenu()) return;
        const int s = step();
        panel.proc.setStep(s, panel.proc.stepMirror[s].load() >= 0 ? ST_REST : 48);
        show(s);
    }
    void mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w) override
    {
        if (functionMode() || trigMode()) return;
        int dir = swtd::wheelSteps(this, w);
        if (!dir) return;
        const int s = step();
        if (e.mods.isAltDown() || e.mods.isCtrlDown()) {   /* (with ALT / CTRL: the velocity) */
            int vv = juce::jlimit(1, 127, panel.proc.velMirror[s].load() + dir * 4);
            panel.proc.setStepVel(s, vv);
            panel.say("STEP " + juce::String(s + 1) + "  VEL " + juce::String(vv));
            return;
        }
        int v = panel.proc.stepMirror[s].load();
        panel.proc.setStep(s, juce::jlimit(0, 127, (v >= 0 ? v : 47) + dir));
        panel.selStep = s;
        show(s);
    }
    static juce::String noteName(int n)
    {
        static const char *nm[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        return juce::String(nm[n % 12]) + juce::String(n / 12 - 2);   /* (C3 = MIDI 60, as on the keyboards) */
    }
    static juce::String stepText(int v) { return v >= 0 ? noteName(v) : v == ST_TIE ? juce::String("TIE") : juce::String("REST"); }
    swtd::Found tip() const
    {
        swtd::Found f;
        f.label = trigMode() ? "ARP TRIGGER " + juce::String(key + 1) : functionMode() ? juce::String(key < 5 ? "ARP ORDER" : key < 10 ? "ARP OCTAVES" : "CLOCK RATE") : "STEP " + juce::String(step() + 1);
        return f;
    }

private:
    Panel &panel;
    const int key;
    int shown = -1, startV = 48, startVel = 100;
    float startY = 0.0f, startX = 0.0f;
    bool velDrag = false;
    void show(int s) { panel.say("STEP " + juce::String(s + 1) + "  " + stepText(panel.proc.stepMirror[s].load())); }
    void menu(int s)
    {
        juce::PopupMenu m;
        m.addSectionHeader("STEP " + juce::String(s + 1));
        m.addItem(1, "Rest");
        m.addItem(2, "Tie (the step before rings on)");
        m.addItem(3, "Note C3");
        m.addSeparator();
        m.addItem(4, "The sequence ends here (" + juce::String(s + 1) + " steps)");
        juce::Component::SafePointer<StepKey> self(this);
        m.showMenuAsync(juce::PopupMenu::Options(), [self, s](int r) {
            if (!self) return;
            auto &p = self->panel.proc;
            if (r == 1) p.setStep(s, ST_REST);
            else if (r == 2) p.setStep(s, ST_TIE);
            else if (r == 3) p.setStep(s, 60);
            else if (r == 4) p.setValue(P_SEQLEN, s + 1);
        });
    }
};

/* ------------------------------------------------------------------------------- the OLED --- */
/* white pixels on black behind glass: the program (or the step, or what was touched and its value), the sequence's
 * page and length, the arpeggio. A click opens the programs */
class Oled : public juce::Component, public Panel::Live
{
public:
    explicit Oled(Panel &pn) : panel(pn) {}
    juce::StringArray lines() const
    {
        auto &P = panel.proc;
        const double now = juce::Time::getMillisecondCounterHiRes();
        juce::StringArray l;
        int pr = P.getCurrentProgram();
        juce::String num = pr < NFACTORY ? juce::String(pr + 1).paddedLeft('0', 3) : "U" + juce::String(pr - NFACTORY + 1).paddedLeft('0', 2);
        const int mode = P.value(P_MODE);
        l.add("PROG " + num + "   PAGE " + juce::String(panel.page + 1) + "/4");
        if (mode == MD_ARP) l.add("ARP " + juce::String(ARPMODE_NAME[P.value(P_ARPMODE)]).toUpperCase() + "  " + juce::String(P.value(P_ARPOCT)) + " OCT  " + RATE_NAME[P.value(P_RATE)]);
        else if (mode == MD_SEQ) l.add(juce::String(P.recOn.load() ? "REC  " : "SEQ  ") + juce::String(P.value(P_SEQLEN)) + " STEPS  " + RATE_NAME[P.value(P_RATE)]);
        else l.add("KEYS  " + juce::String(P.value(P_INTCLOCK) ? juce::String(P.value(P_TEMPO)) + " BPM" : juce::String("HOST CLOCK")));
        if (panel.message.isNotEmpty() && now - panel.messageAt < 2500.0) l.add(panel.message);
        else if (panel.shownParam >= 0 && now - panel.shownAt < 2500.0) {
            char t[40];
            paramText(panel.shownParam, P.value(panel.shownParam), t, sizeof t, P.value(P_LSYNC) != 0);
            l.add(juce::String(PARAMS[panel.shownParam].name).toUpperCase() + "  " + juce::String(t).toUpperCase());
        } else
            l.add(P.programName().toUpperCase() + (P.edited() ? " *" : ""));
        return l;
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(3.0f);
        g.setColour(Colours::black.withAlpha(0.6f));
        g.fillRoundedRectangle(r.translated(1.0f, 2.0f), 5.0f);
        g.setColour(Colour(0xff121314));
        g.fillRoundedRectangle(r, 5.0f);
        auto s = r.reduced(8.0f);
        g.setColour(Colour(0xff030303));
        g.fillRoundedRectangle(s, 2.0f);
        auto l = lines();
        const Colour px(0xfff4f6f7);
        auto row = s.reduced(10.0f, 8.0f);
        g.setFont(font(Face::mono, 13.0f));
        g.setColour(px.withAlpha(0.9f));
        g.drawFittedText(l[0], row.removeFromTop(18.0f).toNearestInt(), Justification::centredLeft, 1, 0.8f);
        g.setColour(px.withAlpha(0.45f));
        g.fillRect(row.removeFromTop(4.0f).withHeight(1.0f));
        g.setColour(px.withAlpha(0.75f));
        g.drawFittedText(l[1], row.removeFromTop(18.0f).toNearestInt(), Justification::centredLeft, 1, 0.8f);
        g.setColour(px);
        g.setFont(font(Face::title, 22.0f));
        g.drawFittedText(l[2], row.removeFromTop(34.0f).toNearestInt(), Justification::centredLeft, 1, 0.7f);
        g.setFont(font(Face::label, 10.5f));
        g.setColour(px.withAlpha(0.6f));
        g.drawFittedText("GELENKBUSFAHRER", row.toNearestInt(), Justification::centredLeft, 1, 0.8f);
        drawGlass(g, s, 2.0f);
    }
    void poll() override
    {
        auto t = lines().joinIntoString("|");
        if (t != shown) { shown = t; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override { if (!e.mods.isPopupMenu()) panel.programMenu(getScreenBounds()); }
    swtd::Found tip() const { swtd::Found f; f.label = "DISPLAY (PROGRAMS)"; return f; }

private:
    Panel &panel;
    juce::String shown;
};

/* ------------------------------------------------------------------------- the top band's keys --- */
class BandKey : public juce::Component
{
public:
    BandKey(juce::String t, std::function<void()> f) : text(std::move(t)), onClick(std::move(f)) { setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(2.0f);
        g.setColour(Colour(0xff1d1e20).withAlpha(isMouseOver() ? 1.0f : 0.85f));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(Colours::white.withAlpha(isMouseOver() ? 0.35f : 0.18f));
        g.drawRoundedRectangle(r, 5.0f, 1.0f);
        g.setColour(PRINT.withAlpha(lit && lit() ? 1.0f : 0.8f));
        g.setFont(font(Face::label, 13.0f));
        g.drawText(text, r, Justification::centred);
        if (lit && lit()) {
            g.setColour(GREEN);
            g.fillRoundedRectangle(r.withTrimmedTop(r.getHeight() - 3.0f).reduced(8.0f, 0.0f), 1.5f);
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && onClick) onClick();
        repaint();
    }
    juce::String text, tipLabel;
    std::function<void()> onClick;
    std::function<bool()> lit;
    swtd::Found tip() const { swtd::Found f; f.label = tipLabel.isNotEmpty() ? tipLabel : text; return f; }
};

/* ------------------------------------------------------------------- the bus's destination sign --- */
/* the name as a bus shows where it goes: amber dots in a black window, the line number in its own box. Now and then
 * the driver's notices roll through ("BITTE NICHT MIT DEM FAHRER SPRECHEN" ...), then the name again */
class DestSign : public juce::Component, private juce::Timer
{
public:
    DestSign() { setInterceptsMouseClicks(false, false); startTimerHz(10); }
    std::function<bool()> fart;
    static constexpr int ROWS = 7;
    static const juce::uint8 *glyph(juce::juce_wchar c)
    {
        static const juce::uint8 F[][7] = {
            {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, /* A B C */
            {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, /* D E F */
            {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, /* G H I */
            {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, /* J K L */
            {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}, {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* M N O */
            {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, /* P Q R */
            {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* S T U */
            {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, /* V W X */
            {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},                                           /* Y Z */
            {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, /* 0 1 2 */
            {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, /* 3 4 5 */
            {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, /* 6 7 8 */
            {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},                                                                                         /* 9 */
            {0x0A, 0x00, 0x0E, 0x11, 0x1F, 0x11, 0x11}, {0x0A, 0x00, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}, /* Ae Ue . */
            {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}, {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}, {0, 0, 0, 0, 0, 0, 0}};                     /* - ! space */
        if (c >= 'A' && c <= 'Z') return F[c - 'A'];
        if (c >= '0' && c <= '9') return F[26 + (c - '0')];
        if (c == 0xC4) return F[36];
        if (c == 0xDC) return F[37];
        if (c == '.') return F[38];
        if (c == '-') return F[39];
        if (c == '!') return F[40];
        return F[41];
    }
    /* a text as columns of dots (5 wide, 1 apart) */
    static std::vector<juce::uint8> columns(const juce::String &t)
    {
        std::vector<juce::uint8> cols;
        for (auto c : t) {
            auto *g = glyph(juce::CharacterFunctions::toUpperCase(c));
            for (int x = 0; x < 5; x++) {
                juce::uint8 col = 0;
                for (int y = 0; y < ROWS; y++) if (g[y] & (0x10 >> x)) col |= (juce::uint8)(1 << y);
                cols.push_back(col);
            }
            cols.push_back(0);
        }
        return cols;
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        const Colour amber(0xffffa51e);
        /* the case: black, a hair of light on its rim; the line's box and the destination's */
        g.setColour(Colour(0xff050505));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(Colours::white.withAlpha(0.08f));
        g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.0f);
        const float pitch = (r.getHeight() - 10.0f) / (float)ROWS, dot = pitch * 0.72f;
        auto lineBox = r.withWidth(pitch * 18.0f + 10.0f).reduced(5.0f);
        auto dest = r.withTrimmedLeft(lineBox.getRight() + 6.0f).reduced(5.0f);
        g.setColour(Colours::white.withAlpha(0.06f));
        g.drawVerticalLine((int)lineBox.getRight() + 3, r.getY() + 5.0f, r.getBottom() - 5.0f);
        auto field = [&](Rectangle<float> box, const std::vector<juce::uint8> &cols, int offset, bool centre) {
            const int n = (int)(box.getWidth() / pitch);
            int start = centre ? juce::jmax(0, (n - (int)cols.size()) / 2) : 0;
            for (int x = 0; x < n; x++) {
                int ci = x - start + offset;
                juce::uint8 col = ci >= 0 && ci < (int)cols.size() ? cols[(size_t)ci] : 0;
                for (int y = 0; y < ROWS; y++) {
                    auto c = Point<float>(box.getX() + pitch * ((float)x + 0.5f), box.getY() + pitch * ((float)y + 0.5f));
                    if (col & (1 << y)) {
                        g.setColour(amber.withAlpha(0.22f));
                        g.fillEllipse(Rectangle<float>(dot * 1.9f, dot * 1.9f).withCentre(c));
                        g.setColour(amber.interpolatedWith(Colours::white, 0.25f));
                        g.fillEllipse(Rectangle<float>(dot, dot).withCentre(c));
                    } else {
                        g.setColour(Colour(0xff1c1610));
                        g.fillEllipse(Rectangle<float>(dot * 0.85f, dot * 0.85f).withCentre(c));
                    }
                }
            }
        };
        field(lineBox, columns("101"), 0, true);
        if (fart && fart())
            field(dest, columns("PUPSEXPRESS"), 0, true);
        else if (notice < 0)
            field(dest, columns("GELENKBUSFAHRER"), 0, true);
        else
            field(dest, noticeCols, scroll - (int)(dest.getWidth() / pitch), false);
        drawGlass(g, r.reduced(2.0f), 3.0f);
    }

private:
    int notice = -1, scroll = 0, ticks = 0;
    std::vector<juce::uint8> noticeCols;
    bool wasFart = false;
    void timerCallback() override
    {
        if (fart && fart() != wasFart) { wasFart = !wasFart; repaint(); }
        static const char *const N[] = {"BITTE NICHT MIT DEM FAHRER SPRECHEN", "F\xc3\x84HRT NICHT WEITER", "BITTE HINTEN EINSTEIGEN", "BETRIEBSFAHRT"};
        if (notice < 0) {
            if (++ticks > 180) {                                   /* (about every 18 s a notice) */
                ticks = 0;
                notice = juce::Random::getSystemRandom().nextInt(4);
                noticeCols = columns(juce::String::fromUTF8(N[notice]));
                scroll = 0;
                startTimerHz(25);
            }
            return;
        }
        scroll++;
        repaint();
        if (scroll > (int)noticeCols.size() + 120) {                 /* rolled through: the name again */
            notice = -1;
            startTimerHz(10);
        }
    }
};

/* --------------------------------------------------------------------- the driver's STOP button --- */
/* a bus's stop-request button: a yellow grab bar's box, the red push button with STOP on it. Pressed in, it glows
 * and the synth plays nothing but farts */
class BusStop : public juce::Component, private juce::Timer
{
public:
    std::function<bool()> lit;
    std::function<void()> onClick;
    juce::Component *hostOf = nullptr;
    juce::RangedAudioParameter *param = nullptr;
    BusStop() { setRepaintsOnMouseActivity(true); startTimerHz(5); }
    bool shown = false;
    void timerCallback() override { if (lit && lit() != shown) { shown = !shown; repaint(); } }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        const bool on = lit && lit();
        auto r = getLocalBounds().toFloat();
        const float cy = r.getCentreY();
        /* the grab pole: a yellow powder-coated tube running through, round in the light (the lamp is to the left) */
        auto pole = Rectangle<float>(r.getX(), cy - 7.0f, r.getWidth(), 14.0f);
        {
            ColourGradient pg(Colour(0xff8a6a06), 0.0f, pole.getY(), Colour(0xff6e5204), 0.0f, pole.getBottom(), false);
            pg.addColour(0.22, Colour(0xfff2cf2a));
            pg.addColour(0.38, Colour(0xffffe878));
            pg.addColour(0.55, Colour(0xffe2b81c));
            pg.addColour(0.85, Colour(0xff9c7708));
            g.setGradientFill(pg);
            g.fillRect(pole);
            Random rnd(4711);                                       /* (worn by hands: darker grip marks, a few specks) */
            for (int i = 0; i < 40; i++) {
                g.setColour(Colour(0xff3a2c02).withAlpha(0.05f + 0.08f * rnd.nextFloat()));
                g.fillEllipse(pole.getX() + rnd.nextFloat() * pole.getWidth(), pole.getY() + 2.0f + rnd.nextFloat() * 10.0f, 1.2f, 1.2f);
            }
        }
        /* the housing: black, glossy moulded plastic, rounded, a bevel catching the light; a screw at each end */
        auto h = Rectangle<float>(r.getWidth() - 22.0f, r.getHeight() - 4.0f).withCentre(r.getCentre());
        g.setColour(Colours::black.withAlpha(0.55f));
        g.fillRoundedRectangle(h.translated(1.5f, 2.0f), 9.0f);
        {
            ColourGradient hg(Colour(0xff3a3c40), h.getX(), h.getY(), Colour(0xff0c0d0e), h.getX(), h.getBottom(), false);
            hg.addColour(0.45, Colour(0xff1a1b1d));
            g.setGradientFill(hg);
            g.fillRoundedRectangle(h, 9.0f);
            /* the gloss: a soft window of the lamp on the left shoulder, a thin rim light on top */
            ColourGradient gl(Colours::white.withAlpha(0.20f), h.getX() + 14.0f, h.getY() + 6.0f, Colours::white.withAlpha(0.0f), h.getX() + 34.0f, h.getY() + 22.0f, true);
            g.setGradientFill(gl);
            g.fillRoundedRectangle(h.reduced(2.0f), 8.0f);
            g.setColour(Colours::white.withAlpha(0.22f));
            Path rim; rim.addRoundedRectangle(h.reduced(0.8f), 8.5f);
            g.saveState(); g.reduceClipRegion(h.withHeight(h.getHeight() * 0.35f).toNearestInt()); g.strokePath(rim, PathStrokeType(1.0f)); g.restoreState();
            g.setColour(Colours::black.withAlpha(0.7f));
            g.drawRoundedRectangle(h.reduced(0.4f), 9.0f, 0.8f);
        }
        for (float sx : {h.getX() + 9.5f, h.getRight() - 9.5f}) {
            auto s = Rectangle<float>(7.0f, 7.0f).withCentre({sx, cy});
            g.setColour(Colours::black.withAlpha(0.6f)); g.fillEllipse(s.expanded(1.0f));
            ColourGradient sg(Colour(0xffd8dade), s.getX(), s.getY(), Colour(0xff55585c), s.getRight(), s.getBottom(), false);
            g.setGradientFill(sg); g.fillEllipse(s);
            g.setColour(Colour(0xff2a2c2e));
            const float a = sx < cy * 4.0f ? 0.6f : 2.1f;                       /* (the two slots never line up) */
            g.drawLine(s.getCentreX() - 2.6f * std::cos(a), cy - 2.6f * std::sin(a), s.getCentreX() + 2.6f * std::cos(a), cy + 2.6f * std::sin(a), 1.2f);
            g.drawLine(s.getCentreX() + 2.6f * std::sin(a), cy - 2.6f * std::cos(a), s.getCentreX() - 2.6f * std::sin(a), cy + 2.6f * std::cos(a), 1.2f);
        }
        /* the bezel and the button: a square red cap with soft corners, white STOP; pressed it sinks and glows inside */
        auto bz = Rectangle<float>(58.0f, h.getHeight() - 8.0f).withCentre(h.getCentre());
        g.setColour(Colour(0xff050505));
        g.fillRoundedRectangle(bz, 4.0f);
        g.setColour(Colours::white.withAlpha(0.10f));
        g.drawLine(bz.getX() + 3.0f, bz.getBottom() - 0.5f, bz.getRight() - 3.0f, bz.getBottom() - 0.5f, 1.0f);
        auto b = bz.reduced(2.5f);
        if (on) b = b.reduced(0.8f).translated(0.0f, 0.8f);
        const Colour red = on ? Colour(0xffff2a14) : Colour(0xffd41a0c);
        {
            ColourGradient rg(red.brighter(0.18f), b.getX(), b.getY(), red.darker(0.35f), b.getX(), b.getBottom(), false);
            g.setGradientFill(rg);
            g.fillRoundedRectangle(b, 3.0f);
            if (on) {                                                    /* (lit from inside: the middle brightest) */
                ColourGradient ig(Colour(0xffff9a6a).withAlpha(0.75f), b.getCentreX(), b.getCentreY(), Colour(0xffff2a14).withAlpha(0.0f), b.getRight(), b.getCentreY(), true);
                g.setGradientFill(ig);
                g.fillRoundedRectangle(b, 3.0f);
            }
            /* the satin top: a faint band of the lamp, a darker lower edge */
            g.setColour(Colours::white.withAlpha(isMouseOver() ? 0.16f : 0.11f));
            g.fillRoundedRectangle(b.withHeight(b.getHeight() * 0.42f).reduced(2.0f, 1.0f), 2.0f);
            g.setColour(Colours::black.withAlpha(0.25f));
            g.drawLine(b.getX() + 2.0f, b.getBottom() - 0.6f, b.getRight() - 2.0f, b.getBottom() - 0.6f, 1.0f);
        }
        g.setColour(Colours::black.withAlpha(0.25f));
        g.setFont(font(Face::label, 14.5f).boldened());
        g.drawText("STOP", b.translated(0.0f, 0.8f), Justification::centred);
        g.setColour(Colour(0xfff6f3ee).withAlpha(on ? 1.0f : 0.95f));
        g.drawText("STOP", b, Justification::centred);
        /* worn: the print rubbed at the middle of the cap, a couple of specks of dust in the bezel */
        g.setColour(red.withAlpha(0.35f));
        g.fillEllipse(Rectangle<float>(10.0f, 5.0f).withCentre(b.getCentre().translated(3.0f, 1.0f)));
        g.setColour(Colour(0xffbfb6a8).withAlpha(0.35f));
        g.fillEllipse(bz.getX() + 1.0f, bz.getBottom() - 3.0f, 1.4f, 1.4f);
        g.fillEllipse(bz.getRight() - 3.5f, bz.getY() + 1.2f, 1.1f, 1.1f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; }
        if (onClick) onClick();
        repaint();
    }
    std::function<void()> onMenu;
    swtd::Found tip() const { swtd::Found f; f.param = param; f.label = "STOP"; return f; }
};

/* ======================================================================== the keyboard drawer === */
/* the 32-key keyboard that snaps on under the synth: smoked, see-through acrylic; the keys play (velocity: how low
 * on the key), BEND springs back, MOD stays, OCT - / + shift it (-2..+2), HOLD keeps what is held */
class KeyBed : public juce::Component, private juce::Timer
{
public:
    explicit KeyBed(GelenkbusfahrerProcessor &p) : proc(p) { startTimerHz(30); }
    static constexpr int NK = 32, BASE = 48;                       /* C2..G4 */
    static constexpr float KX0 = 300, KX1 = 1860, KY0 = 70, KY1 = 330;
    static bool black(int n) { int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
    int whiteCount() const { int c = 0; for (int i = 0; i < NK; i++) if (!black(i)) c++; return c; }
    juce::Rectangle<float> keyRect(int i) const
    {
        const float ww = (KX1 - KX0) / (float)whiteCount();
        int wi = 0;
        for (int k = 0; k < i; k++) if (!black(k)) wi++;
        if (!black(i)) return {KX0 + ww * (float)wi, KY0, ww, KY1 - KY0};
        return {KX0 + ww * (float)wi - ww * 0.31f, KY0, ww * 0.62f, (KY1 - KY0) * 0.6f};
    }
    int keyAt(juce::Point<float> p) const
    {
        for (int i = 0; i < NK; i++) if (black(i) && keyRect(i).contains(p)) return i;
        for (int i = 0; i < NK; i++) if (!black(i) && keyRect(i).contains(p)) return i;
        return -1;
    }
    juce::Rectangle<float> strip(int s) const { return {40.0f + 112.0f * (float)s, 70.0f, 92.0f, 200.0f}; }
    juce::Rectangle<float> btn(int b) const { return {30.0f + 66.0f * (float)b, 290.0f, 58.0f, 30.0f}; }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(10.0f, 0.0f).withTrimmedBottom(10.0f);
        /* the slab: smoked acrylic - the desk shows through it, its edges catch the light */
        g.setColour(Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(r.translated(0.0f, 6.0f), 16.0f);
        g.setGradientFill(ColourGradient(Colour(0xcc4a4d52), r.getX(), r.getY(), Colour(0xd02a2c30), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 16.0f);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.10f), r.getX(), r.getY(), Colours::transparentWhite, r.getX() + r.getWidth() * 0.4f, r.getY() + 120.0f, false));
        g.fillRoundedRectangle(r, 16.0f);
        g.setColour(Colours::white.withAlpha(0.22f));
        g.drawRoundedRectangle(r.reduced(0.5f), 16.0f, 1.2f);
        /* the magnets: two small dark discs where it holds to the synth */
        for (float x : {r.getX() + 160.0f, r.getRight() - 160.0f}) {
            g.setColour(Colour(0x90101012));
            g.fillRoundedRectangle(Rectangle<float>(80.0f, 8.0f).withCentre({x, r.getY() + 14.0f}), 4.0f);
        }
        /* the keys: milky, see-through; held ones pressed down */
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < NK; i++) {
                if (black(i) != (pass == 1)) continue;
                auto k = keyRect(i).reduced(pass ? 0.0f : 1.5f, 0.0f);
                const bool on = held[i];
                if (k.getY() < KY0 + 1.0f) k = k.withTrimmedTop(0.0f);
                auto face = on ? k.translated(0.0f, 2.0f) : k;
                g.setColour(Colours::black.withAlpha(0.35f));
                g.fillRoundedRectangle(k.translated(1.0f, 3.0f), 4.0f);
                if (!black(i)) {
                    g.setGradientFill(ColourGradient(Colour(on ? 0xb0a9adb1 : 0xc0cfd2d5), face.getX(), face.getY(), Colour(on ? 0xa8868a8f : 0xb4a7abb0), face.getX(), face.getBottom(), false));
                    g.fillRoundedRectangle(face, 4.0f);
                    g.setColour(Colours::white.withAlpha(0.35f));
                    g.fillRect(face.withHeight(2.0f).reduced(3.0f, 0.0f));
                } else {
                    g.setGradientFill(ColourGradient(Colour(on ? 0xc8606368 : 0xc84a4d52), face.getX(), face.getY(), Colour(0xc8303235), face.getX(), face.getBottom(), false));
                    g.fillRoundedRectangle(face, 3.0f);
                    g.setColour(Colours::white.withAlpha(0.12f));
                    g.fillRect(face.withTrimmedTop(face.getHeight() - 10.0f).reduced(2.0f, 0.0f).withHeight(1.5f));
                }
                if (on) {
                    g.setColour(GREEN.withAlpha(0.35f));
                    g.fillRoundedRectangle(face.withTrimmedTop(face.getHeight() - 8.0f).reduced(3.0f, 1.0f), 2.0f);
                }
                g.setColour(Colours::black.withAlpha(0.35f));
                g.drawRoundedRectangle(face, 4.0f, 0.8f);
            }
        /* BEND and MOD: touch strips, a light at the touch */
        const char *sn[2] = {"BEND", "MOD"};
        const float sv[2] = {0.5f + 0.5f * bend, mod};
        for (int s = 0; s < 2; s++) {
            auto st = strip(s);
            g.setColour(Colour(0xe01a1b1d));
            g.fillRoundedRectangle(st, 8.0f);
            g.setColour(Colours::white.withAlpha(0.15f));
            g.drawRoundedRectangle(st, 8.0f, 1.0f);
            float y = st.getBottom() - 12.0f - sv[s] * (st.getHeight() - 24.0f);
            auto bar = Rectangle<float>(st.getWidth() - 20.0f, 6.0f).withCentre({st.getCentreX(), y});
            litWindow(g, bar, 0.95f, GREEN, GREEN_DEEP, 2.0f);
            if (s == 0) { g.setColour(Colours::white.withAlpha(0.18f)); g.drawHorizontalLine((int)st.getCentreY(), st.getX() + 6.0f, st.getRight() - 6.0f); }
            g.setColour(PRINT.withAlpha(0.85f));
            g.setFont(font(Face::label, 13.0f));
            g.drawText(sn[s], st.withY(st.getBottom() + 2.0f).withHeight(16.0f), Justification::centred);
        }
        /* OCT -, OCT +, HOLD and the small display */
        const char *bn[3] = {"OCT -", "OCT +", "HOLD"};
        for (int b = 0; b < 3; b++) {
            auto br = btn(b);
            bool lit = (b == 0 && oct < 0) || (b == 1 && oct > 0) || (b == 2 && hold);
            g.setColour(Colour(0xe0202124));
            g.fillRoundedRectangle(br, 5.0f);
            if (lit) { g.setColour(GREEN.withAlpha(0.8f)); g.drawRoundedRectangle(br.reduced(1.0f), 4.0f, 1.6f); }
            g.setColour(PRINT.withAlpha(0.85f));
            g.setFont(font(Face::label, 12.0f));
            g.drawText(bn[b], br, Justification::centred);
        }
        auto disp = Rectangle<float>(40.0f, 22.0f, 204.0f, 32.0f);
        g.setColour(Colour(0xff050505));
        g.fillRoundedRectangle(disp, 4.0f);
        g.setColour(Colour(0xfff4f6f7));
        g.setFont(font(Face::mono, 14.0f));
        g.drawText((oct >= 0 ? "+" : "") + String(oct) + " OCT" + (hold ? "   HOLD" : ""), disp.reduced(10.0f, 0.0f), Justification::centredLeft);
        drawGlass(g, disp, 4.0f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto p = e.position;
        for (int b = 0; b < 3; b++)
            if (btn(b).contains(p)) {
                if (b == 0) oct = juce::jmax(-2, oct - 1);
                else if (b == 1) oct = juce::jmin(2, oct + 1);
                else { hold = !hold; send(juce::MidiMessage::controllerEvent(1, 64, hold ? 127 : 0)); if (!hold) releaseAll(); }
                repaint();
                return;
            }
        for (int s = 0; s < 2; s++)
            if (strip(s).contains(p)) { dragStrip = s; stripTo(s, p.y); return; }
        press(p);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (dragStrip >= 0) { stripTo(dragStrip, e.position.y); return; }
        int k = keyAt(e.position);
        if (k != playing) { release(); press(e.position); }
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (dragStrip == 0) { bend = 0.0f; send(juce::MidiMessage::pitchWheel(1, 8192)); repaint(); }
        dragStrip = -1;
        release();
    }
    swtd::Found tip() const { swtd::Found f; f.label = "KEYBOARD"; return f; }

private:
    GelenkbusfahrerProcessor &proc;
    bool held[NK] = {};
    int playing = -1, oct = 0, dragStrip = -1, playedNote = -1;
    bool hold = false;
    float bend = 0.0f, mod = 0.0f;
    void send(const juce::MidiMessage &m)
    {
        auto mm = m;
        mm.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
        proc.uiMidi.addMessageToQueue(mm);
    }
    void press(juce::Point<float> p)
    {
        int k = keyAt(p);
        if (k < 0) return;
        auto kr = keyRect(k);
        float vel = juce::jlimit(0.15f, 1.0f, 0.25f + 0.8f * (p.y - kr.getY()) / kr.getHeight());
        playing = k;
        playedNote = BASE + 12 * oct + k;
        held[k] = true;
        send(juce::MidiMessage::noteOn(1, playedNote, vel));
        repaint();
    }
    void release()
    {
        if (playing < 0) return;
        send(juce::MidiMessage::noteOff(1, playedNote));
        held[playing] = false;
        playing = -1;
        repaint();
    }
    void releaseAll() { for (auto &h : held) h = false; }
    void stripTo(int s, float y)
    {
        auto st = strip(s);
        float t = juce::jlimit(0.0f, 1.0f, (st.getBottom() - 12.0f - y) / (st.getHeight() - 24.0f));
        if (s == 0) { bend = 2.0f * t - 1.0f; send(juce::MidiMessage::pitchWheel(1, juce::jlimit(0, 16383, (int)std::lround(8192.0f + bend * 8191.0f)))); }
        else { mod = t; send(juce::MidiMessage::controllerEvent(1, 1, (int)std::lround(t * 127.0f))); }
        repaint();
    }
    void timerCallback() override {}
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
    static constexpr int W = 760, H = 420;
    static constexpr int N = 17;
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
        auto val = [&](int p) { paramText(p, proc.value(p), t, sizeof t, proc.value(P_LSYNC) != 0); return String(t); };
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
            {"GATE LENGTH", val(P_GATELEN), false, false},
            {"ENV MERGE", {}, true, proc.value(P_ENVMERGE) != 0},
            {"ENV 1 RETRIG", {}, true, proc.value(P_E1RETRIG) != 0},
            {"ENV 2 RETRIG", {}, true, proc.value(P_E2RETRIG) != 0},
            {"ENV 1 VELOCITY", {}, true, proc.value(P_E1VEL) != 0},
            {"ENV 2 VELOCITY", {}, true, proc.value(P_E2VEL) != 0},
            {"LFO RETRIG", val(P_LRETRIG), false, false},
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
            case 10: proc.setValue(P_GATELEN, proc.value(P_GATELEN) + dir * 10 * big); break;
            case 11: proc.setValue(P_ENVMERGE, proc.value(P_ENVMERGE) ? 0 : 1); break;
            case 12: proc.setValue(P_E1RETRIG, proc.value(P_E1RETRIG) ? 0 : 1); break;
            case 13: proc.setValue(P_E2RETRIG, proc.value(P_E2RETRIG) ? 0 : 1); break;
            case 14: proc.setValue(P_E1VEL, proc.value(P_E1VEL) ? 0 : 1); break;
            case 15: proc.setValue(P_E2VEL, proc.value(P_E2VEL) ? 0 : 1); break;
            case 16: proc.setValue(P_LRETRIG, (proc.value(P_LRETRIG) + dir + NLFORETRIG) % NLFORETRIG); break;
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
    juce::Rectangle<float> global(int i) const { return {30.0f + 118.0f * (float)(i % 6), 92.0f + 92.0f * (float)(i / 6), 110.0f, 64.0f}; }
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
    rvui::setTheme(9);
    rvart::releaseRendered();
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
    fb_art::releaseCaches();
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
    proc.mpeSlide.addTo(m, 900100, true);
    m.addItem(-3, "Graphics: " + juce::String(rvart::isHQ() ? "HQ (switch to SQ, lighter)" : "SQ (switch to HQ)"));
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(300), [self](int r) {
        if (!self) return;
        if (self->proc.mpeSlide.handle(r, 900100)) return;
        if (r > 0) { self->proc.setCurrentProgram(r - 1); self->shownParam = -1; }
        else if (r == -2) self->writeDialog();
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

/* the faders' places (x) and their printed names: above, below */
namespace
{
struct FaderAt { int p; float x; const char *top, *bottom; };
const FaderAt FADERS[] = {
    {P_LRATE, 290, "LFO RATE", nullptr}, {P_LDELAY, 342, "DELAY", nullptr},
    {P_VMOD, 404, "PITCH MOD", "LFO"}, {P_VENV, 562, "PITCH MOD", "ENV 1"}, {P_PWM, 616, "PWM MOD", nullptr},
    {P_SUB, 806, "SUB", nullptr}, {P_PULSE, 856, "PULSE", nullptr}, {P_SAW, 906, "SAW", nullptr}, {P_TRI, 956, "TRI", nullptr},
    {P_NOISE, 1006, "NOISE", nullptr}, {P_DRIVE, 1056, "DRIVE", nullptr},
    {P_CUT, 1114, "FREQ", nullptr}, {P_RES, 1168, "RES", nullptr}, {P_FENV, 1222, "ENV 1", nullptr}, {P_FMOD, 1276, "LFO", nullptr}, {P_TRACK, 1330, "KYBD", nullptr},
    {P_A1, 1396, "ATTACK", nullptr}, {P_D1, 1450, "DECAY", nullptr}, {P_S1, 1504, "SUSTAIN", nullptr}, {P_R1, 1558, "RELEASE", nullptr},
    {P_A2, 1628, "ATTACK", nullptr}, {P_D2, 1682, "DECAY", nullptr}, {P_S2, 1736, "SUSTAIN", nullptr}, {P_R2, 1790, "RELEASE", nullptr},
};
struct SwitchAt { int p; float x, y; std::vector<int> vals; std::vector<const char *> names; };
const SwitchAt SWITCHES[] = {
    {P_PORTA, 46, 250, {PO_OFF, PO_ON, PO_AUTO}, {"OFF", "ON", "AUTO"}},
    {P_PWMSRC, 684, 250, {PS_LFO, PS_MAN, PS_ENV}, {"LFO", "MAN", "ENV 1"}},
    {P_SUBTYPE, 756, 250, {SB_1OCT, SB_2OCT, SB_2PUL}, {"-1 OCT", "-2 OCT", "-2 PUL"}},
    {P_VMODE, 1860, 280, {VM_ENV2, VM_GATE, VM_CYCLE, VM_DRONE}, {"ENV 2", "GATE", "CYCLE", "DRONE"}},
};
constexpr float XSTEP0 = 664, STEPW = 46, VOLX = 70, TEMPOX = 164, XT[6] = {256, 310, 364, 418, 472, 526};
} // namespace

void Panel::build()
{
    juce::uint32 seed = 0x51ED;
    auto nextSeed = [&] { seed = seed * 1664525u + 1013904223u; return seed; };
    for (auto &f : FADERS) {
        auto *c = add<Fader>(*this, f.p, nextSeed());
        c->setBounds(Fader::boundsAt(f.x).toNearestInt());
    }
    for (auto &s : SWITCHES) {
        auto *c = add<Switch>(*this, s.p, s.vals, nextSeed());
        c->setBounds(Switch::boundsAt(s.x, s.y, (int)s.vals.size()).toNearestInt());
    }
    auto knob = [&](int p, float x, float y, float d, std::vector<float> ang = {}) {
        auto *k = add<Knob>(*this, p, d, nextSeed(), std::move(ang));
        k->setBounds(Knob::boundsAt(x, y, d).toNearestInt());
        return k;
    };
    auto key = [&](juce::Rectangle<float> r, const char *t, Key::Icon ic, std::function<void(bool)> f, std::function<float()> lit = {}) {
        auto *k = add<Key>(t, ic, std::move(f), std::move(lit));
        k->setBounds(r.toNearestInt());
        return k;
    };
    auto led = [&](float x, float y, std::function<float()> f) { add<Led>(std::move(f))->setBounds(juce::Rectangle<float>(24, 24).withCentre({x, y}).toNearestInt()); };
    auto btn = [this](int b) { return [this, b](bool down) { if (down) proc.command(GelenkbusfahrerProcessor::C_BUTTON, b); }; };

    /* GLIDE, MODULATOR, VCO */
    knob(P_GLIDE, 118, 200, 46);
    /* HALL: the knob sets how much; a right click its TIME, TONE and SHIMMER (and the host's menu, MIDI learn) */
    auto *hk = knob(P_HALL, 118, 280, 40);
    hk->onRightClick = [this, hk] {
        juce::PopupMenu m, mt, mo, ms;
        auto &P = proc;
        auto pick = [&](juce::PopupMenu &sub, int base, int param, std::initializer_list<std::pair<const char *, int>> items) {
            int k = 0;
            for (auto &it : items) { sub.addItem(base + k, it.first, true, std::abs(P.value(param) - it.second) < 60); k++; }
        };
        pick(mt, 100, P_HALLTIME, {{"Short (2 s)", 0}, {"Medium", 350}, {"Long", 550}, {"Huge", 780}, {"Endless", 1000}});
        pick(mo, 200, P_HALLTONE, {{"Dark", 0}, {"Warm", 400}, {"Bright", 750}, {"Shiny", 1000}});
        pick(ms, 300, P_HALLSHIM, {{"Off", 0}, {"Soft", 350}, {"Full", 700}, {"Choir", 1000}});
        m.addSectionHeader("TUNNEL");
        m.addSubMenu("Time", mt);
        m.addSubMenu("Tone", mo);
        m.addSubMenu("Shimmer", ms);
        m.addSeparator();
        m.addItem(1, "MIDI Learn / host menu...");
        juce::Component::SafePointer<Panel> self(this);
        juce::Component::SafePointer<Knob> kn(hk);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(hk), [self, kn](int r) {
            if (!self) return;
            static const int T[5] = {0, 350, 550, 780, 1000}, O[4] = {0, 400, 750, 1000}, S[4] = {0, 350, 700, 1000};
            if (r == 1 && kn) swtd::MidiLearn::showMenuFor(*kn, self->proc.param(P_HALL));
            else if (r >= 100 && r < 105) { self->proc.setValue(P_HALLTIME, T[r - 100]); self->touch(P_HALLTIME); }
            else if (r >= 200 && r < 204) { self->proc.setValue(P_HALLTONE, O[r - 200]); self->touch(P_HALLTONE); }
            else if (r >= 300 && r < 304) { self->proc.setValue(P_HALLSHIM, S[r - 300]); self->touch(P_HALLSHIM); }
        });
    };
    knob(P_LWAVE, 212, 214, 50, A_WAVE);
    key(juce::Rectangle<float>(76, 30).withCentre({212, 304}), "AUDIO RATE", Key::NONE,
        [this](bool down) {
            if (!down) return;
            const int p = shift ? P_LSYNC : P_AUDIORATE;
            shift = false;
            proc.setValue(p, proc.value(p) ? 0 : 1);
            touch(p);
        },
        [this] { return proc.value(P_AUDIORATE) || proc.value(P_LSYNC) ? 1.0f : 0.0f; })->tipLabel = "AUDIO RATE (SHIFT: CLOCK SYNC)";
    led(258, 128, [this] { return proc.lfoLed[0].load(); });
    knob(P_RANGE, 482, 214, 52, A_RANGE);

    /* the lower row: VOLUME, TEMPO, the transport */
    knob(P_MVOL, VOLX, 444, 54);
    knob(P_TEMPO, TEMPOX, 444, 54);
    key(juce::Rectangle<float>(68, 26).withCentre({TEMPOX, 506}), "INT", Key::NONE,
        [this](bool down) { if (down) { proc.setValue(P_INTCLOCK, proc.value(P_INTCLOCK) ? 0 : 1); touch(P_INTCLOCK); } },
        [this] { return proc.value(P_INTCLOCK) ? 1.0f : 0.0f; })->tipLabel = "INTERNAL CLOCK";
    const float ky = LY, ks = 50;
    auto at = [&](int i) { return juce::Rectangle<float>(ks, ks).withCentre({XT[i], ky}); };
    key(at(0), "RUN", Key::PLAY, btn(Engine::B_RUN), [this] { return proc.seqOn[0].load() ? 1.0f : 0.0f; })->tipLabel = "RUN";
    key(at(1), "REC", Key::RECORD, [this](bool down) {
        if (!down) return;
        if (shift) { shift = false; writeDialog(); return; }
        proc.command(GelenkbusfahrerProcessor::C_BUTTON, Engine::B_REC);
    }, [this] { return proc.recOn.load() ? 1.0f : 0.0f; })->tipLabel = "REC (SHIFT: SAVE)";
    key(at(2), "TIE", Key::NONE, btn(Engine::B_TIE));
    key(at(3), "REST", Key::NONE, [this](bool down) {
        if (!down) return;
        if (!shift) { proc.command(GelenkbusfahrerProcessor::C_BUTTON, Engine::B_REST); return; }
        shift = false;
        if (juce::Time::getMillisecondCounterHiRes() - clearAt < 2500.0) { proc.command(GelenkbusfahrerProcessor::C_BUTTON, Engine::B_CLEAR); say("SEQUENCE CLEARED"); clearAt = 0.0; }
        else { clearAt = juce::Time::getMillisecondCounterHiRes(); say("SHIFT + REST AGAIN: CLEAR"); }
    })->tipLabel = "REST (SHIFT: CLEAR)";
    key(at(4), "HOLD", Key::NONE, [this](bool down) { if (down) proc.setValue(P_HOLD, proc.value(P_HOLD) ? 0 : 1); },
        [this] { return proc.value(P_HOLD) ? 1.0f : 0.0f; });
    key(at(5), "SHIFT", Key::NONE, [this](bool down) { if (down) shift = !shift; }, [this] { return shift ? 1.0f : 0.0f; });
    /* SEQ / ARP */
    auto mode = [this](int m) { return [this, m](bool down) { if (down) { proc.setValue(P_MODE, proc.value(P_MODE) == m ? MD_OFF : m); touch(P_MODE); } }; };
    key(juce::Rectangle<float>(48, 32).withCentre({594, 430}), "SEQ", Key::NONE, mode(MD_SEQ), [this] { return proc.value(P_MODE) == MD_SEQ ? 1.0f : 0.0f; });
    key(juce::Rectangle<float>(48, 32).withCentre({594, 476}), "ARP", Key::NONE, mode(MD_ARP), [this] { return proc.value(P_MODE) == MD_ARP ? 1.0f : 0.0f; });
    /* the sixteen step keys */
    for (int k = 0; k < 16; k++)
        add<StepKey>(*this, k)->setBounds(juce::Rectangle<float>(46, 46).withCentre({XSTEP0 + STEPW * (float)k, ky}).toNearestInt());
    /* the display, VALUE, MENU, BACK */
    add<Oled>(*this)->setBounds(1392, 386, 236, 132);
    auto *val = knob(-1, 1694, 444, 56);
    val->onStep = [this](int s) {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (selStep >= 0 && now - messageAt < 4000.0 && message.startsWith("STEP")) {
            if (shift) proc.setStepVel(selStep, proc.velMirror[selStep].load() + s * 4);
            else proc.setStep(selStep, juce::jlimit(0, 127, (proc.stepMirror[selStep].load() >= 0 ? proc.stepMirror[selStep].load() : 47) + s));
            const int v = proc.stepMirror[selStep].load();
            say("STEP " + juce::String(selStep + 1) + "  " + StepKey::stepText(v) + (shift ? "  VEL " + juce::String(proc.velMirror[selStep].load()) : juce::String()));
        } else if (shownParam >= 0 && now - shownAt < 4000.0) {
            const int range = PARAMS[shownParam].hi - PARAMS[shownParam].lo;
            proc.setValue(shownParam, proc.value(shownParam) + s * (range > 100 ? 10 : 1));
            touch(shownParam);
        } else
            stepProgram(s);
    };
    key(juce::Rectangle<float>(66, 30).withCentre({1786, 426}), "MENU", Key::NONE, [this](bool down) { if (down) showEdit(true); });
    key(juce::Rectangle<float>(66, 30).withCentre({1786, 466}), "BACK", Key::NONE, [this](bool down) {
        if (down) { shownParam = -1; message = {}; selStep = -1; shift = false; }
    });

    /* the name: a bus's destination sign */
    auto *sign = add<DestSign>();
    sign->setBounds(30, 18, 560, 44);
    sign->fart = [this] { return proc.value(P_FART) != 0; };
    /* the driver's STOP button beside it */
    auto *stop = add<BusStop>();
    stop->setBounds(604, 18, 112, 44);
    stop->param = proc.param(P_FART);
    stop->lit = [this] { return proc.value(P_FART) != 0; };
    stop->onClick = [this] { proc.setValue(P_FART, proc.value(P_FART) ? 0 : 1); touch(P_FART); };
    stop->onMenu = [this, stop] { swtd::MidiLearn::showMenuFor(*stop, proc.param(P_FART)); };
    /* the top band: KEYS, SAVE, EDIT, PHONE (the ? beside it) */
    auto band = [&](const char *t, float x, float w, std::function<void()> f) {
        auto *b = add<BandKey>(t, std::move(f));
        b->setBounds(juce::Rectangle<float>(x, 22, w, 32).toNearestInt());
        return b;
    };
    band("KEYS", 1420, 80, [this] { if (onKeys) onKeys(true); })->tipLabel = "KEYBOARD (FOLD OUT / IN)";
    band("SAVE", 1506, 70, [this] { writeDialog(); });
    band("EDIT", 1582, 64, [this] { showEdit(true); });
    auto *ph = band("PHONE", 1652, 84, [] {});
    ph->onClick = [this, ph] { proc.remote.showPanel(*this, ph->getBounds()); };
}

/* ----------------------------------------------------------------------------- the picture --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    ignoreUnused(sc);
    g.fillAll(Colour(0xff0c0d0e));                                  /* (the desk) */
    /* the top band: gloss black, a soft reflection of the room across its left */
    auto band = Rectangle<float>(12, BAND_Y, (float)W - 24, 90);
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillRoundedRectangle(band.translated(0, 3), 16.0f);
    g.setGradientFill(ColourGradient(Colour(0xff121314), 0, band.getY(), Colour(0xff070708), 0, band.getBottom(), false));
    g.fillRoundedRectangle(band, 16.0f);
    {
        Graphics::ScopedSaveState ss(g);
        Path clip;
        clip.addRoundedRectangle(band, 16.0f);
        g.reduceClipRegion(clip);
        Path sheen;
        sheen.addQuadrilateral(band.getX(), band.getY(), band.getX() + 620, band.getY(), band.getX() + 520, band.getBottom(), band.getX(), band.getBottom());
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.07f), band.getX(), band.getY(), Colours::white.withAlpha(0.0f), band.getX() + 560, band.getY() + 40, false));
        g.fillPath(sheen);
        g.setColour(Colours::white.withAlpha(0.10f));
        g.drawHorizontalLine((int)band.getY() + 1, band.getX() + 14, band.getRight() - 14);
    }

    /* the body: charcoal, a fine texture, the lamp in it (the materials' powder coat) */
    auto body = Rectangle<float>(8, BODY_Y, (float)W - 16, (float)H - BODY_Y - 6);
    for (int i = 0; i < 8; i++) {
        float t = (float)i / 7.0f;
        g.setColour(Colours::black.withAlpha(0.14f * (1.0f - t)));
        g.fillRoundedRectangle(body.translated(0, 2.0f).expanded(t * 6.0f), 14.0f + t * 4.0f);
    }
    if (!coat.isValid())
        coat = fb_art::powderCoat((int)body.getWidth(), (int)body.getHeight(), ART, Colour(0xff4a4e53), 0x6B1Fu, body.getX(), body.getY(), {});
    {
        Graphics::ScopedSaveState ss(g);
        Path clip;
        clip.addRoundedRectangle(body, 14.0f);
        g.reduceClipRegion(clip);
        g.drawImage(coat, body, RectanglePlacement::stretchToFit);
        g.setColour(Colour(0xff141517).withAlpha(0.72f));   /* (a deep black over the coat's grain) */
        g.fillRect(body);
        /* the edge: lit along the top, a shadow under the band's lip */
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), 0, body.getY(), Colours::transparentBlack, 0, body.getY() + 10.0f, false));
        g.fillRect(body.withHeight(10.0f));
    }
    g.setColour(Colours::white.withAlpha(0.09f));
    g.drawRoundedRectangle(body.reduced(0.5f), 14.0f, 1.0f);
    /* the lower row: a step down, its edge catching the light */
    g.setColour(Colours::black.withAlpha(0.45f));
    g.drawHorizontalLine((int)LOW_Y, body.getX() + 6, body.getRight() - 6);
    g.setColour(Colours::white.withAlpha(0.07f));
    g.drawHorizontalLine((int)LOW_Y + 1, body.getX() + 6, body.getRight() - 6);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.18f), 0, LOW_Y + 1, Colours::transparentBlack, 0, LOW_Y + 14, false));
    g.fillRect(Rectangle<float>(body.getX() + 6, LOW_Y + 1, body.getWidth() - 12, 13));

    auto print = [&](const String &t, float cx, float y, float size, float w = 90.0f, Justification j = Justification::centred, float alpha = 0.92f, bool bold = false) {
        g.setColour(PRINT.withAlpha(alpha));
        g.setFont(font(bold ? Face::title : Face::label, size));
        g.drawFittedText(t, Rectangle<float>(cx - w * 0.5f, y, w, size * 1.4f).toNearestInt(), j, 1, 0.82f);
    };
    auto box = [&](const String &t, float x0, float x1, float y) {   /* a printed frame with its name: a group of keys */
        g.setColour(PRINT.withAlpha(0.6f));
        g.drawLine(x0, y, x1, y, 1.0f);
        float tw = textWidth(font(Face::label, 10.5f), t) + 12.0f, cx = 0.5f * (x0 + x1);
        auto r = Rectangle<float>(tw, 14.0f).withCentre({cx, y});
        g.setColour(Colour(0xff26282b));
        g.fillRect(r);
        g.setColour(PRINT.withAlpha(0.75f));
        g.drawRect(r, 1.0f);
        g.setFont(font(Face::label, 10.5f));
        g.drawText(t, r, Justification::centred);
    };

    /* the sections: their names, the lines between them */
    for (auto &s : SECS) {
        g.setColour(PRINT);
        g.setFont(font(Face::title, 15.0f));
        g.drawText(s.name, Rectangle<float>(s.x0, HEAD_Y, s.x1 - s.x0, 22), Justification::centred);
        szoom::record(Rectangle<float>(s.x0, BODY_Y, s.x1 - s.x0, LOW_Y - BODY_Y), Rectangle<float>(s.x0 + 6, HEAD_Y, s.x1 - s.x0 - 12, 22));
    }
    for (size_t i = 0; i + 1 < std::size(SECS); i++) {
        float x = SECS[i].x1;
        g.setColour(Colours::black.withAlpha(0.5f));
        g.drawVerticalLine((int)x, DIV_Y0 + 32, DIV_Y1);
        g.setColour(Colours::white.withAlpha(0.06f));
        g.drawVerticalLine((int)x + 1, DIV_Y0 + 32, DIV_Y1);
    }
    /* the faders: their slots, the scales on both sides, the names */
    for (auto &f : FADERS) {
        auto slot = Rectangle<float>(7.0f, SLOT_B - SLOT_T).withCentre({f.x, 0.5f * (SLOT_T + SLOT_B)});
        g.setColour(Colour(0xff060607));
        g.fillRoundedRectangle(slot, 3.5f);
        g.setGradientFill(ColourGradient(Colours::black, 0, slot.getY(), Colours::transparentBlack, 0, slot.getY() + 12.0f, false));
        g.fillRoundedRectangle(slot, 3.5f);
        g.setColour(Colours::white.withAlpha(0.08f));
        g.drawRoundedRectangle(slot.expanded(0.5f), 4.0f, 0.8f);
        for (int i = 0; i < 13; i++) {
            float y = CAP_T + (CAP_B - CAP_T) * (float)i / 12.0f;
            bool end = i == 0 || i == 12 || i == 6;
            g.setColour(PRINT.withAlpha(end ? 0.85f : 0.6f));
            g.drawLine(f.x - 22.0f, y, f.x - (end ? 10.0f : 12.0f), y, 1.0f);
            g.drawLine(f.x + (end ? 10.0f : 12.0f), y, f.x + 22.0f, y, 1.0f);
        }
        float room = 80.0f;   /* (as wide as the neighbours leave it) */
        for (auto &o : FADERS) if (&o != &f && std::abs(o.x - f.x) < 200.0f) room = juce::jmin(room, std::abs(o.x - f.x) - 2.0f);
        print(f.top, f.x, LAB_Y - 3.0f, 13.0f, room, Justification::centred, 1.0f, true);
        if (f.bottom) print(f.bottom, f.x, SUB_Y, 13.0f, room, Justification::centred, 0.9f, true);
    }
    /* the switches: their positions' names above, with a line to each; the dots beside */
    for (auto &s : SWITCHES) {
        const int n = (int)s.vals.size();
        auto b = Switch::boundsAt(s.x, s.y, n);
        for (int i = 0; i < n; i++) {
            float y = LAB_Y + 1.0f + 15.0f * (float)i;
            float py = b.getCentreY() + ((float)i - 0.5f * (float)(n - 1)) * Switch::STEP;
            print(s.names[(size_t)i], s.x - 14.0f, y - 1.0f, 12.0f, 52.0f, Justification::centredRight, 0.95f, true);
            g.setColour(PRINT.withAlpha(0.45f));
            g.drawLine(s.x + 12.0f, y + 7.0f, s.x + 20.0f, y + 7.0f, 0.8f);
            g.setColour(PRINT.withAlpha(0.8f));
            g.fillEllipse(Rectangle<float>(3.2f, 3.2f).withCentre({s.x + 24.0f, py}));
        }
    }
    print("MODE", 46, LAB_Y - 0.0f - 14.0f, 10.5f, 60.0f, Justification::centred, 0.7f);
    print("SPEED", 118, 232, 13.0f, 90.0f, Justification::centred, 1.0f, true);
    print("TUNNEL", 118, 304, 13.0f, 90.0f, Justification::centred, 1.0f, true);
    print("WAVEFORM", 212, LAB_Y - 3.0f, 13.0f, 100.0f, Justification::centred, 1.0f, true);
    {   /* the waveform switch-knob's positions */
        const char *wn[6] = {"TRI", "SQR", "RND", "NOISE", "SAW", "SIN"};
        for (int i = 0; i < 6; i++) {
            float a = deg(A_WAVE[(size_t)i]), rr = 25.0f + 20.0f;
            print(wn[i], 212 + rr * std::sin(a), 214 - rr * std::cos(a) - 7.0f, 9.5f, 40.0f, Justification::centred, 0.85f);
        }
    }
    print("RANGE", 482, LAB_Y - 3.0f, 13.0f, 90.0f, Justification::centred, 1.0f, true);
    {
        const char *rn[4] = {"16'", "8'", "4'", "2'"};
        for (int i = 0; i < 4; i++) {
            float a = deg(A_RANGE[(size_t)i]), rr = 26.0f + 18.0f;
            print(rn[i], 482 + rr * std::sin(a), 214 - rr * std::cos(a) - 7.0f, 10.0f, 30.0f, Justification::centred, 0.85f);
        }
    }
    print("PWM SOURCE", 684, LAB_Y - 14.0f, 10.5f, 80.0f, Justification::centred, 0.7f);
    print("SUB RANGE", 756, LAB_Y - 14.0f, 10.5f, 80.0f, Justification::centred, 0.7f);

    /* the lower row */
    print("VOLUME", VOLX, 478, 13.0f, 90.0f, Justification::centred, 1.0f, true);
    print("TEMPO", TEMPOX, 476, 13.0f, 90.0f, Justification::centred, 1.0f, true);
    box("SAVE", XT[1] - 20, XT[1] + 20, 416);
    box("CLEAR", XT[3] - 20, XT[3] + 20, 416);
    print("SHIFT +", 0.5f * (XT[0] + XT[1]) - 20.0f, 409, 9.5f, 50.0f, Justification::centred, 0.55f);
    box("SHIFT: PAGE", XSTEP0 - 18, XSTEP0 + 3 * STEPW + 18, 416);
    box("ARP: TRIGGER EDIT", XSTEP0 + 6 * STEPW - 18, XSTEP0 + 15 * STEPW + 18, 416);
    {
        const char *arp[5] = {"DWN", "D&U", "U&D", "UP", "RND"}, *oct[3] = {"1", "2", "3"};
        for (int i = 0; i < 5; i++) print(arp[i], XSTEP0 + STEPW * (float)i, 480, 10.0f, 46.0f);
        for (int i = 0; i < 3; i++) print(oct[i], XSTEP0 + STEPW * (float)(6 + i), 480, 10.0f, 46.0f);
        for (int i = 0; i < 6; i++) print(RATE_NAME[i], XSTEP0 + STEPW * (float)(10 + i), 480, 10.0f, 46.0f);
        box("SHIFT: ARP", XSTEP0 - 18, XSTEP0 + 4 * STEPW + 18, 506);
        box("OCTAVES", XSTEP0 + 6 * STEPW - 18, XSTEP0 + 8 * STEPW + 18, 506);
        box("RATE", XSTEP0 + 10 * STEPW - 18, XSTEP0 + 15 * STEPW + 18, 506);
    }
    print("VALUE", 1694, 480, 13.0f, 90.0f, Justification::centred, 1.0f, true);
    /* the maker's tag: a worn sticker bottom right */
    {
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(-0.015f, 1790, 512));
        drawTag(g, Rectangle<float>(1722, 498, 140, 28), PRINT.withAlpha(0.9f), RectanglePlacement::centred);
    }
    /* a few years on the road: dust and smudges between the controls, never on them */
    std::vector<Rectangle<float>> keepOut, knobs;
    for (auto *c : getChildren())
        if (c->isVisible()) {
            if (dynamic_cast<Knob *>(c) != nullptr) knobs.push_back(c->getBounds().toFloat().reduced(12.0f));
            else keepOut.push_back(c->getBounds().toFloat());
        }
    {   /* (a little fine dust, specks only - no hairs, nothing on the parts) */
        juce::Random rnd(0x2d17);
        for (int i = 0; i < 700; i++) {
            Point<float> q(body.getX() + rnd.nextFloat() * body.getWidth(), body.getY() + rnd.nextFloat() * body.getHeight());
            bool clear = true;
            for (auto &k : keepOut) if (k.expanded(2.0f).contains(q)) { clear = false; break; }
            for (auto &k : knobs) if (k.expanded(6.0f).contains(q)) { clear = false; break; }
            if (!clear) continue;
            float s = 0.5f + rnd.nextFloat() * (rnd.nextFloat() < 0.1f ? 1.8f : 1.0f);
            g.setColour(Colour(0xffc8c6c0).withAlpha(0.06f + 0.10f * rnd.nextFloat()));
            g.fillEllipse(q.x, q.y, s, s);
        }
        /* a handful of fine hairs: thin, short, curled, faint - only where nothing is */
        for (int i = 0, n = 0; i < 400 && n < 14; i++) {
            Point<float> q(body.getX() + 20 + rnd.nextFloat() * (body.getWidth() - 40), body.getY() + 20 + rnd.nextFloat() * (body.getHeight() - 40));
            float len = 6.0f + rnd.nextFloat() * 14.0f, a0 = rnd.nextFloat() * 6.283f, bend = (rnd.nextFloat() - 0.5f) * 1.6f;
            Path h;
            h.startNewSubPath(q);
            Point<float> c1(q.x + std::cos(a0) * len * 0.5f + std::cos(a0 + 1.57f) * bend * len * 0.3f, q.y + std::sin(a0) * len * 0.5f + std::sin(a0 + 1.57f) * bend * len * 0.3f);
            Point<float> e(q.x + std::cos(a0 + bend * 0.4f) * len, q.y + std::sin(a0 + bend * 0.4f) * len);
            h.quadraticTo(c1, e);
            auto hb = h.getBounds().expanded(4.0f);
            bool clear = true;
            for (auto &k : keepOut) if (k.intersects(hb)) { clear = false; break; }
            for (auto &k : knobs) if (k.expanded(6.0f).intersects(hb)) { clear = false; break; }
            if (!clear) continue;
            n++;
            g.setColour(Colour(0xffbdbab2).withAlpha(0.10f + 0.08f * rnd.nextFloat()));
            g.strokePath(h, PathStrokeType(0.5f + 0.3f * rnd.nextFloat()));
        }
    }
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    float full = sharp.full(sc);
    if (!keptTried) {   /* (a window opened again: the picture the last one drew, if it fits) */
        keptTried = true;
        if (keptFace->img.isValid() && std::abs(keptFace->scale - full) < 0.01f) { background = keptFace->img; backgroundScale = full; }
    }
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
        keptFace->img = background; keptFace->scale = full;
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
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
    setOpaque(true);
    keys = std::make_unique<KeyBed>(proc);
    addChildComponent(*keys);
    panel.keyboard = keys.get();
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, GelenkbusfahrerPanel::W, GelenkbusfahrerPanel::H);
    zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>());
    keysOpen = proc.uiView.load() != 0;
    const double W = GelenkbusfahrerPanel::W, H = keysOpen ? GelenkbusfahrerPanel::HK : GelenkbusfahrerPanel::H;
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
    keys->setVisible(keysOpen);
    edit = std::make_unique<EditPage>(proc, [this] { showEdit(false); });
    addChildComponent(*edit);
    panel.onEdit = [this](bool on) { showEdit(on); };
    panel.onKeys = [this](bool) { showKeys(!keysOpen); };
    help.withManual(kManual, juce::String::fromUTF8("GELENKBUSFAHRER"));
    help.withZoom();
    help.onChange = [this] { zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>()); };
    addAndMakeVisible(help);
    placeHelp();
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Fader *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Switch *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Key *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<StepKey *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Oled *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<BandKey *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<BusStop *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<KeyBed *>(&c)) return k->tip();
        return {};
    });
    if (std::getenv("GELENKBUSFAHRER_EDIT") != nullptr)   /* (the picture tool: the page open) */
        showEdit(true);
    if (welcome::pending("GELENKBUSFAHRER")) {
        welcome::Card::Info wi;
        wi.plugin = "GELENKBUSFAHRER";
        wi.title = "GELENKBUSFAHRER";
        wi.glow = GREEN;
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
    stopTimer();
    if (sized && getWidth() > 0) {
        double s = (double)getWidth() / (double)GelenkbusfahrerPanel::W;
        proc.uiScale = (float)s;
        proc.uiScaleSet = true;
        winsize::remember("GELENKBUSFAHRER", s);
    }
}

void GelenkbusfahrerEditor::paint(juce::Graphics &g) { g.fillAll(juce::Colour(0xff0c0d0e)); }

void GelenkbusfahrerEditor::placeHelp()
{
    /* (in the top band, right of PHONE; placed by the width: the keyboard changes the height) */
    help.place(1792.0f / GelenkbusfahrerPanel::W, -38.0f / GelenkbusfahrerPanel::W, 0.019f);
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

/* KEYS: the keyboard folds out under the synth (the window grows by its height, the scale stays) and snaps on, a
   little bounce as its magnets catch; folded in, the window shrinks back */
void GelenkbusfahrerEditor::showKeys(bool on)
{
    keysOpen = on;
    proc.uiView = on ? 1 : 0;
    const float s = scaleNow();
    const double W = GelenkbusfahrerPanel::W, H = on ? GelenkbusfahrerPanel::HK : GelenkbusfahrerPanel::H;
    getConstrainer()->setFixedAspectRatio(W / H);
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jlimit(0.3, 1.6, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    setResizeLimits((int)(W * 0.3), (int)(H * 0.3), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    const double sNew = juce::jmin((double)s, fit);
    keys->setVisible(on);
    slideFrom = on ? juce::Time::getMillisecondCounterHiRes() : 0.0;
    setSize((int)std::lround(W * sNew), (int)std::lround(H * sNew));
    if (on) startTimerHz(60);
}

void GelenkbusfahrerEditor::timerCallback()
{
    resized();
    if (juce::Time::getMillisecondCounterHiRes() - slideFrom > 420.0) stopTimer();
}

void GelenkbusfahrerEditor::resized()
{
    const float s = scaleNow();
    if (edit != nullptr) {
        edit->setTransform(juce::AffineTransform::scale(s));
        edit->setBounds((GelenkbusfahrerPanel::W - EditPage::W) / 2, 110, EditPage::W, EditPage::H);
    }
    if (keys != nullptr) {
        /* the slide: out from under the synth, eased, a small overshoot (the magnets) */
        float t = slideFrom > 0.0 ? juce::jlimit(0.0f, 1.0f, (float)((juce::Time::getMillisecondCounterHiRes() - slideFrom) / 380.0)) : 1.0f;
        float e = 1.0f - std::pow(1.0f - t, 3.0f);
        float bounce = t > 0.75f ? std::sin((t - 0.75f) / 0.25f * 3.14159265f) * 0.03f : 0.0f;
        float y = (float)GelenkbusfahrerPanel::H - (float)GelenkbusfahrerPanel::KH * (1.0f - e) + (float)GelenkbusfahrerPanel::KH * bounce - 14.0f;
        keys->setTransform(juce::AffineTransform::scale(s));
        keys->setBounds(0, (int)std::lround(y), GelenkbusfahrerPanel::W, GelenkbusfahrerPanel::KH);
        panel.toFront(false);
        if (edit != nullptr && edit->isVisible()) edit->toFront(false);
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
