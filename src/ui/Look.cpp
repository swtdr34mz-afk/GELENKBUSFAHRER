#include <thread>
/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
#include "Look.h"
#include "Render.h"
#include "../SectionZoom.h"
#include "BinaryData.h"
#include <map>
#include "../../common/SwtdPicture.h"

namespace rvui
{
/* the fonts and the tag: plain pointers, made when first drawn and freed when the last editor closes. Never function
 * statics: those are freed while the host unloads the DLL, under Windows' loader lock (PROPHET 67's lesson) */
struct Store
{
    juce::Typeface::Ptr t[4];
    juce::Image autograph;   /* (the maker's own hand, from a photo: its ink as alpha) */
    juce::Image tag;
    std::map<int, juce::Image> coat;     /* the powder coat's tile, per pixel density */
    std::map<juce::int64, juce::Image> glint;   /* the lamp mirrored in that coat, per density and sheet size */
};
static Store *store = nullptr;
static Store &get()
{
    if (store == nullptr)
    {
        store = new Store();
        store->t[0] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
        store->t[1] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
        store->t[2] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansExtraBold_ttf, BinaryData::FiraSansExtraBold_ttfSize);
        store->t[3] = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
        store->autograph = swtd::soft(juce::ImageFileFormat::loadFrom(BinaryData::autograph_png, BinaryData::autograph_pngSize));
        store->tag = swtd::soft(juce::ImageFileFormat::loadFrom(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
    }
    return *store;
}
UiResources::~UiResources()
{
    rvart::releaseRendered();
    /* (the last editor closed: the fonts, the coat and the tag let go here, on the message thread, never when the
     * host unloads the plugin: on Windows that runs under the loader's lock, and freeing fonts there hung FL Studio) */
    delete store;
    store = nullptr;
    juce::Typeface::clearTypefaceCache();
    juce::ImageCache::releaseUnusedImages();
}

juce::Font font(Face f, float height) { return juce::Font(juce::FontOptions(get().t[(int)f]).withHeight(height)); }

float textWidth(const juce::Font &f, const juce::String &t)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, t, 0.0f, 0.0f);
    return ga.getBoundingBox(0, -1, true).getWidth();
}

Look::Look()
{
    using namespace juce;
    setColour(ResizableWindow::backgroundColourId, col::panelBottom);
    setColour(PopupMenu::backgroundColourId, Colour(0xff1d1e21));
    setColour(PopupMenu::textColourId, col::legend);
    setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xffb3241a));
    setColour(PopupMenu::highlightedTextColourId, Colours::white);
    setColour(PopupMenu::headerTextColourId, col::dim);
    setColour(AlertWindow::backgroundColourId, Colour(0xff1d1e21));
    setColour(AlertWindow::textColourId, col::legend);
    setColour(TextEditor::backgroundColourId, Colour(0xff0b0b0c));
    setColour(TextEditor::textColourId, col::legend);
    setColour(TextButton::buttonColourId, Colour(0xff2a2b2e));
}

juce::Typeface::Ptr Look::getTypefaceForFont(const juce::Font &) { return get().t[0]; }

void Look::drawPopupMenuBackground(juce::Graphics &g, int w, int h)
{
    g.fillAll(findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(col::frame.withAlpha(0.6f));
    g.drawRect(0, 0, w, h, 1);
}

void setTheme(int t)
{
    using namespace juce;
    col::theme = t;
    if (t == 4) {        /* skinned: a late-90s media-player skin - grey bevels, a black readout, phosphor green */
        col::chassis = Colour(0xff2a2a3c); col::legend = Colour(0xffdcdcea); col::line = Colour(0xff6c6c88); col::ink = Colour(0xff10101a);
        col::accent = Colour(0xff00f040); col::accentDeep = Colour(0xff00961e); col::accentOff = Colour(0xff0a2410);
        col::capTop = Colour(0xff8a8aa2); col::capBottom = Colour(0xff4a4a60); col::skirt = Colour(0xff15151f);
    } else if (t == 3) { /* frontier: an 80s space-western cockpit - indigo metal, chrome lines, neon red light */
        col::chassis = Colour(0xff161c44); col::legend = Colour(0xfff6f1e2); col::line = Colour(0xffc9d2ee); col::ink = Colour(0xff0b0e22);
        col::accent = Colour(0xffff2e55); col::accentDeep = Colour(0xffb5102f); col::accentOff = Colour(0xff2c0a14);
        col::capTop = Colour(0xff56628c); col::capBottom = Colour(0xff283055); col::skirt = Colour(0xff0a0d1e);
    } else if (t == 1) { /* champagne: a light brushed anodising, dark print, amber light */
        col::chassis = Colour(0xffcdbf9f); col::legend = Colour(0xff26221c); col::line = Colour(0xff5a5140); col::ink = Colour(0xff1a1714);
        col::accent = Colour(0xffffa526); col::accentDeep = Colour(0xffd9780e); col::accentOff = Colour(0xff3a2c12);
        col::capTop = Colour(0xfff1ece2); col::capBottom = Colour(0xffbfb7a6); col::skirt = Colour(0xff17150f);
    } else if (t == 2) { /* midnight: a deep blue anodising, cream print, warm white light */
        col::chassis = Colour(0xff1d2b40); col::legend = Colour(0xffeee5d2); col::line = Colour(0xffa8b4c4); col::ink = Colour(0xff0f1724);
        col::accent = Colour(0xffffd9a0); col::accentDeep = Colour(0xffe0963a); col::accentOff = Colour(0xff2a2418);
        col::capTop = Colour(0xff55657c); col::capBottom = Colour(0xff2c3a4f); col::skirt = Colour(0xff0c121c);
    } else if (t == 5) { /* GELENKBUSFAHRER A: the Evolver's blues turned round - a cobalt powder coat, the sections in deep ink, amber light */
        col::chassis = Colour(0xff2b4290); col::legend = Colour(0xffeef0f6); col::line = Colour(0xff9fb3ea); col::ink = Colour(0xff0c1124);
        col::accent = Colour(0xffffa033); col::accentDeep = Colour(0xffc8650e); col::accentOff = Colour(0xff2a1a0c);
        col::plateTop = Colour(0xff17204a); col::plateBottom = Colour(0xff0f1534); col::amber = Colour(0xffe9a24b);
        col::capTop = Colour(0xff5a5e64); col::capBottom = Colour(0xff34373b); col::skirt = Colour(0xff151618);
    } else if (t == 7) { /* GELENKBUSFAHRER: black powder-coated steel, mint-white print, one amber light */
        /* (calm in a dark studio: the print and the frames a soft grey, nothing glaring) */
        col::chassis = Colour(0xff151517); col::legend = Colour(0xffb4b8b2); col::line = Colour(0xff858f8a); col::ink = Colour(0xff0e0e10);
        col::accent = Colour(0xffe8902e); col::accentDeep = Colour(0xffd0700f); col::accentOff = Colour(0xff2c1c0c);
        col::plateTop = Colour(0xff1b1b1e); col::plateBottom = Colour(0xff121214); col::amber = Colour(0xffffa83c);
        col::capTop = Colour(0xffefe8d8); col::capBottom = Colour(0xffcfc6b2); col::skirt = Colour(0xff151618);
    } else if (t == 9) { /* GELENKBUSFAHRER: a charcoal fader synth, white print, one green light; the switches' stripes orange */
        col::chassis = Colour(0xff2a2c2f); col::legend = Colour(0xffe8eaea); col::line = Colour(0xff6d7276); col::ink = Colour(0xff0d0e0f);
        col::accent = Colour(0xff3fe4ff); col::accentDeep = Colour(0xff0b8fbf); col::accentOff = Colour(0xff0a2027);
        col::plateTop = Colour(0xff222427); col::plateBottom = Colour(0xff1a1b1d); col::amber = Colour(0xffff8a1c);
        col::capTop = Colour(0xff2c2e31); col::capBottom = Colour(0xff151618); col::skirt = Colour(0xff0e0f10);
    } else if (t == 8) { /* GELENKBUSFAHRER: an anthracite powder coat (a bus's dashboard), warm off-white print, one signal-red light */
        col::chassis = Colour(0xff25292d); col::legend = Colour(0xffd9d4c8); col::line = Colour(0xff8f969b); col::ink = Colour(0xff101214);
        col::accent = Colour(0xffff4d36); col::accentDeep = Colour(0xffc4210f); col::accentOff = Colour(0xff2c0f0b);
        col::plateTop = Colour(0xff1d2023); col::plateBottom = Colour(0xff141618); col::amber = Colour(0xffff6a4a);
        col::capTop = Colour(0xffe9e3d4); col::capBottom = Colour(0xffc9c0ac); col::skirt = Colour(0xff151618);
    } else if (t == 6) { /* GELENKBUSFAHRER B: a dusk indigo coat, the sections near black, the original's red light */
        col::chassis = Colour(0xff34337a); col::legend = Colour(0xfff1eff6); col::line = Colour(0xffb3b0e6); col::ink = Colour(0xff0d0d18);
        col::accent = Colour(0xff3fe4ff); col::accentDeep = Colour(0xff0b8fbf); col::accentOff = Colour(0xff0a2027);   /* (the light: cyan) */
        col::plateTop = Colour(0xff15151f); col::plateBottom = Colour(0xff0c0c13); col::amber = Colour(0xffe39a4a);
        col::capTop = Colour(0xff5a5e64); col::capBottom = Colour(0xff34373b); col::skirt = Colour(0xff151618);
    } else {             /* graphite (the look it ships with): a dark grey brushed anodising, light print; one light for keys, LEDs and displays: cyan */
        col::chassis = Colour(0xff2c2e31); col::legend = Colour(0xffe8e6e1); col::line = Colour(0xffaeb2b6); col::ink = Colour(0xff15171a);
        col::accent = Colour(0xff40e2ff); col::accentDeep = Colour(0xff0a8cb8); col::accentOff = Colour(0xff082128);
        col::capTop = Colour(0xff5a5e64); col::capBottom = Colour(0xff34373b); col::skirt = Colour(0xff151618);
    }
}

/* ------------------------------------------------------------------------------- the knob --- */
/* PROPHET 67's knob, seen from above: white scale ticks around it, the black ribbed body, a chrome ring, a dark
 * spun-metal cap and its white line */
void drawKnobScale(juce::Graphics &g, juce::Rectangle<float> r, bool bipolar)
{
    using namespace juce;
    const float d = jmin(r.getWidth(), r.getHeight()), R = d * 0.5f;
    const Point<float> c = r.getCentre();
    const float a0 = -2.4f, a1 = 2.4f;
    {                                    /* the scale */
        g.setColour(col::legend);
        for (int i = 0; i <= 10; i++) {
            float a = a0 + (a1 - a0) * (float)i / 10.0f;
            g.drawLine(Line<float>(c.getPointOnCircumference(R * 0.83f, a), c.getPointOnCircumference(R * (i == 5 && bipolar ? 1.0f : 0.97f), a)),
                       jmax(1.4f, d * 0.042f));
        }
        if (bipolar) {
            g.setFont(font(Face::title, jmax(8.0f, d * 0.2f)));
            /* (beside the scale's ends, clear of the legend under the knob) */
            auto pm = c.translated(-R * 0.98f, R * 0.58f), pp = c.translated(R * 0.98f, R * 0.58f);
            g.drawText("-", Rectangle<float>(12.0f, 12.0f).withCentre(pm), Justification::centred, false);
            g.drawText("+", Rectangle<float>(12.0f, 12.0f).withCentre(pp), Justification::centred, false);
        }
    }
}

void drawKnob(juce::Graphics &g, juce::Rectangle<float> r, float pos, bool bipolar, bool endless, bool pointer)
{
    using namespace juce;
    const float d = jmin(r.getWidth(), r.getHeight()), R = d * 0.5f;
    const Point<float> c = r.getCentre();
    const float a0 = -2.4f, a1 = 2.4f;
    const float ang = endless ? pos * MathConstants<float>::twoPi : a0 + pos * (a1 - a0);
    const float rb = R * 0.70f;

    if (!endless) {                      /* the scale */
        g.setColour(col::legend);
        for (int i = 0; i <= 10; i++) {
            float a = a0 + (a1 - a0) * (float)i / 10.0f;
            g.drawLine(Line<float>(c.getPointOnCircumference(R * 0.84f, a), c.getPointOnCircumference(R * (i == 5 && bipolar ? 1.0f : 0.96f), a)),
                       jmax(1.0f, d * 0.03f));
        }
        if (bipolar) {
            g.setFont(font(Face::title, jmax(8.0f, d * 0.2f)));
            /* (beside the scale's ends, clear of the legend under the knob) */
            auto pm = c.translated(-R * 0.98f, R * 0.58f), pp = c.translated(R * 0.98f, R * 0.58f);
            g.drawText("-", Rectangle<float>(12.0f, 12.0f).withCentre(pm), Justification::centred, false);
            g.drawText("+", Rectangle<float>(12.0f, 12.0f).withCentre(pp), Justification::centred, false);
        }
    }
    /* TREEGONE's knob: a dark knurled skirt, a brushed aluminium cap, its shadow under it */
    const float bd = rb * 2.0f;
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.55f), c.x, c.y + bd * 0.1f, Colours::transparentBlack, c.x + bd * 0.62f, c.y + bd * 0.1f, true));
    g.fillEllipse(Rectangle<float>(bd, bd).withCentre(c).expanded(bd * 0.12f).translated(bd * 0.03f, bd * 0.08f));
    auto body = Rectangle<float>(bd, bd).withCentre(c);
    g.setColour(col::skirt);
    g.fillEllipse(body);
    for (int i = 0; i < 40; i++) {      /* the knurl */
        float a = MathConstants<float>::twoPi * (float)i / 40.0f;
        float lit = 0.5f + 0.5f * std::cos(a + 0.9f);
        g.setColour(Colours::white.withAlpha(0.05f + 0.14f * lit));
        g.drawLine(Line<float>(c.getPointOnCircumference(bd * 0.42f, a), c.getPointOnCircumference(bd * 0.497f, a)), jmax(0.7f, d * 0.016f));
    }
    auto cap = body.reduced(bd * 0.12f);
    if (col::theme == 4) {   /* (a skin's knob, made well: a spun grey-lilac metal cap, a bevelled rim, the lamp up left) */
        const float cr = cap.getWidth() * 0.5f;
        const float v = std::fmod(std::abs(c.x * 0.37f + c.y * 0.71f), 1.0f);   /* (no two quite alike: the sheen moves a little) */
        g.setGradientFill(ColourGradient(Colour(0xffd6d6e6), cap.getX(), cap.getY(), Colour(0xff3c3c52), cap.getRight(), cap.getBottom(), false));
        g.fillEllipse(cap);                                           /* (the rim: lit up left, in shadow down right) */
        auto top = cap.reduced(cr * 0.13f);
        ColourGradient face(Colour(0xffa6a6bc), top.getX() + top.getWidth() * (0.25f + 0.1f * v), top.getY() + top.getHeight() * 0.22f,
                            Colour(0xff4e4e66), top.getRight(), top.getBottom(), true);
        face.addColour(0.45, Colour(0xff7e7e96));
        g.setGradientFill(face);
        g.fillEllipse(top);
        for (int k = 1; k < 10; k++) {                                /* (spun: fine rings) */
            g.setColour((k % 2 ? Colours::white : Colours::black).withAlpha(0.045f));
            float rr = top.getWidth() * (float)k / 10.0f;
            g.drawEllipse(Rectangle<float>(rr, rr).withCentre(top.getCentre()), 0.6f);
        }
        {   /* worn, each its own way: a thumb's gloss on the cap, grime in the knurl, a cap a hair darker or lighter */
            Random kr((int64)(v * 100000.0f) + 3);
            g.setColour((kr.nextBool() ? Colours::white : Colours::black).withAlpha(0.03f + 0.05f * kr.nextFloat()));
            g.fillEllipse(top);
            const float tr = top.getWidth() * 0.5f;
            auto th = top.getCentre().translated((kr.nextFloat() - 0.5f) * tr * 0.7f, (kr.nextFloat() - 0.5f) * tr * 0.7f);
            g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f + 0.06f * kr.nextFloat()), th.x, th.y, Colours::transparentWhite, th.x + tr * 0.45f, th.y, true));
            g.fillEllipse(Rectangle<float>(tr * 0.9f, tr * 0.75f).withCentre(th));
            for (int k = 0; k < 14; k++) {
                float a = kr.nextFloat() * MathConstants<float>::twoPi, rr = bd * (0.43f + 0.06f * kr.nextFloat()), sz = 0.6f + kr.nextFloat() * 0.9f;
                auto p = c.getPointOnCircumference(rr, a);
                g.setColour((k % 3 ? Colour(0xff6e6650) : Colour(0xffb8b4a6)).withAlpha(0.25f + 0.3f * kr.nextFloat()));
                g.fillEllipse(p.x, p.y, sz, sz);
            }
        }
        Path clip;   /* (the lamp's light across the spun face: two soft wedges, as a turned surface catches it) */
        clip.addEllipse(top);
        {
            Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(clip);
            const float a = -2.3f + 0.25f * v, tr = top.getWidth() * 0.5f;
            for (float w : {0.0f, MathConstants<float>::pi}) {
                Path wedge;
                wedge.addPieSegment(top, a + w - 0.35f, a + w + 0.35f, 0.0f);
                g.setGradientFill(ColourGradient(Colours::white.withAlpha(w == 0.0f ? 0.30f : 0.10f), top.getCentreX(), top.getCentreY(),
                                                 Colours::white.withAlpha(0.0f), top.getCentreX() + tr, top.getCentreY(), true));
                g.fillPath(wedge);
            }
            /* a small bright glint where the lamp shows itself */
            auto gl = top.getCentre().translated(-tr * 0.42f, -tr * 0.48f);
            g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.75f), gl.x, gl.y, Colours::white.withAlpha(0.0f), gl.x + tr * 0.32f, gl.y, true));
            g.fillEllipse(Rectangle<float>(tr * 0.64f, tr * 0.64f).withCentre(gl));
        }
        g.setColour(Colours::black.withAlpha(0.55f));
        g.drawEllipse(top, 0.7f);
        g.setColour(Colours::black.withAlpha(0.8f));
        g.drawEllipse(cap, 1.0f);
        if (pointer)
            drawKnobPointer(g, r, pos, endless);
        return;
    }
    g.setGradientFill(ColourGradient(Colour(0xffe9e6df), cap.getX(), cap.getY(), Colour(0xff8d8a83), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse(cap);
    {   /* brushed: fine circles, a sheen where the light falls */
        const float cr = cap.getWidth() * 0.5f;
        for (int k = 1; k < 9; k++) {
            g.setColour((k % 2 ? Colours::white : Colours::black).withAlpha(0.05f));
            g.drawEllipse(Rectangle<float>(cr * 2.0f * (float)k / 9.0f, cr * 2.0f * (float)k / 9.0f).withCentre(c), 0.6f);
        }
        ColourGradient sh(Colours::white.withAlpha(0.45f), c.x - cr * 0.45f, c.y - cr * 0.55f, Colours::white.withAlpha(0.0f), c.x + cr * 0.2f, c.y + cr * 0.1f, true);
        g.setGradientFill(sh);
        g.fillEllipse(cap);
    }
    g.setColour(Colours::black.withAlpha(0.45f));
    g.drawEllipse(cap, 0.8f);
    ignoreUnused(ang);
    if (pointer)
        drawKnobPointer(g, r, pos, endless);
}

void drawKnobPointer(juce::Graphics &g, juce::Rectangle<float> r, float pos, bool endless)
{
    using namespace juce;
    const float d = jmin(r.getWidth(), r.getHeight()), bd = d * 0.70f;   /* (the knob's diameter) */
    const Point<float> c = r.getCentre();
    const float ang = endless ? pos * MathConstants<float>::twoPi : -2.4f + pos * 4.8f;
    /* the line cut into the cap, filled dark green */
    g.setColour(col::ink);
    g.drawLine(Line<float>(c.getPointOnCircumference(bd * 0.08f, ang), c.getPointOnCircumference(bd * 0.37f, ang)), jmax(1.6f, d * 0.05f));
}

/* ---------------------------------------------------------------------------- the button --- */
void drawButton(juce::Graphics &g, juce::Rectangle<float> r, bool on, bool down, bool over)
{
    using namespace juce;
    if (on && col::theme != 4) {
        g.setGradientFill(ColourGradient(col::accent.withAlpha(0.45f), r.getCentreX(), r.getCentreY(), Colours::transparentBlack,
                                         r.getRight() + r.getWidth() * 0.45f, r.getCentreY(), true));
        g.fillEllipse(r.expanded(r.getWidth() * 0.5f, r.getHeight() * 1.1f));
    }
    if (col::theme == 4) {
        /* a real key of grey-lilac plastic in a hole of the plate. Lit, the green shines through it from inside: brightest
         * in the middle, deeper to its edges, its glow on the plate round it (fading out inside the button's own
         * component, its margin: no box). Each key a hair turned and shifted, worn in its own way: rubbed glossy in the
         * middle, a little dirt at its lower edge, now and then a scratch */
        const float v = std::fmod(std::abs(r.getCentreX() * 0.731f + r.getCentreY() * 0.377f), 1.0f);
        Random rnd((int64)(v * 100000.0f) + 17);
        const float rad = 2.4f;
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation((v - 0.5f) * 0.035f, r.getCentreX(), r.getCentreY())
                           .translated((rnd.nextFloat() - 0.5f) * 0.7f, (rnd.nextFloat() - 0.5f) * 0.5f));
        auto soft = [&](Rectangle<float> b, Colour c, float a, int n, float dy) {   /* (a soft halo, n units wide) */
            for (int i = n; i >= 1; i--) {
                float t = 1.0f - (float)i / (float)(n + 1);
                g.setColour(c.withAlpha(a * t * t));
                g.fillRoundedRectangle(b.expanded((float)i).translated(0.0f, dy), rad + (float)i);
            }
        };
        if (on)
            soft(r, col::accent, 0.30f, 6, 0.0f);
        else
            soft(r, Colours::black, 0.10f, 4, 1.5f);
        auto hole = r.expanded(1.6f);
        g.setColour(Colours::white.withAlpha(0.08f));   /* (the hole's lower lip catching the light) */
        g.fillRoundedRectangle(hole.translated(0.0f, 0.9f), rad + 1.6f);
        g.setColour(Colour(0xff06060a));
        g.fillRoundedRectangle(hole, rad + 1.6f);
        auto key = r.translated(0.0f, down ? 0.8f : 0.0f);
        auto face = key.withTrimmedBottom(down ? 1.0f : 2.2f).reduced(0.5f, 0.0f);
        g.setGradientFill(ColourGradient(on ? col::accentDeep : Colour(0xff5e5e78), key.getX(), key.getY(),
                                         on ? col::accentDeep.darker(0.6f) : Colour(0xff2e2e40), key.getX(), key.getBottom(), false));
        g.fillRoundedRectangle(key, rad);
        if (on) {
            ColourGradient cg(col::accent.interpolatedWith(Colours::white, 0.62f), face.getCentreX(), face.getCentreY() - face.getHeight() * 0.06f,
                              col::accentDeep, face.getRight() + face.getWidth() * 0.06f, face.getBottom(), true);
            cg.addColour(0.32, col::accent.brighter(0.35f));
            cg.addColour(0.70, col::accent);
            g.setGradientFill(cg);
        } else {
            const float tint = (rnd.nextFloat() - 0.5f) * 0.08f;   /* (no two caps quite the same grey) */
            ColourGradient cg(Colour(0xff9a9ab4).brighter(tint), face.getX(), face.getY(), Colour(0xff62627c).brighter(tint), face.getX(), face.getBottom(), false);
            cg.addColour(0.18, Colour(0xff8a8aa4).brighter(tint));
            g.setGradientFill(cg);
        }
        g.fillRoundedRectangle(face, rad);
        {
            Path clip;
            clip.addRoundedRectangle(face, rad);
            Graphics::ScopedSaveState s2(g);
            g.reduceClipRegion(clip);
            Random gr(4711);   /* the moulded plastic's fine grain */
            const int n = (int)(face.getWidth() * face.getHeight() * 0.3f);
            for (int i = 0; i < n; i++) {
                float x = face.getX() + gr.nextFloat() * face.getWidth(), y = face.getY() + gr.nextFloat() * face.getHeight();
                g.setColour(gr.nextBool() ? Colours::white.withAlpha(on ? 0.10f : 0.05f) : Colours::black.withAlpha(on ? 0.08f : 0.10f));
                g.fillRect(x, y, 0.7f, 0.7f);
            }
            /* worn: rubbed glossy where the finger presses, dirt along the lower edge */
            auto fc = face.getCentre().translated((rnd.nextFloat() - 0.5f) * face.getWidth() * 0.25f, -face.getHeight() * 0.05f);
            g.setGradientFill(ColourGradient(Colours::white.withAlpha(on ? 0.10f : 0.09f + 0.06f * rnd.nextFloat()), fc.x, fc.y,
                                             Colours::transparentWhite, fc.x + face.getWidth() * 0.32f, fc.y, true));
            g.fillEllipse(Rectangle<float>(face.getWidth() * 0.64f, face.getHeight() * 0.7f).withCentre(fc));
            g.setGradientFill(ColourGradient(Colours::transparentBlack, 0.0f, face.getBottom() - face.getHeight() * 0.32f,
                                             Colour(0xff1a160e).withAlpha(0.22f + 0.12f * rnd.nextFloat()), 0.0f, face.getBottom(), false));
            g.fillRect(face);
            if (rnd.nextFloat() > 0.72f) {   /* (a small scratch) */
                float x0 = face.getX() + face.getWidth() * (0.15f + 0.5f * rnd.nextFloat()), y0 = face.getY() + face.getHeight() * (0.25f + 0.5f * rnd.nextFloat());
                float x1 = x0 + 3.0f + 5.0f * rnd.nextFloat(), y1 = y0 + (rnd.nextFloat() - 0.5f) * 3.0f;
                g.setColour(Colours::black.withAlpha(0.22f));
                g.drawLine(x0 + 0.4f, y0 + 0.4f, x1 + 0.4f, y1 + 0.4f, 0.6f);
                g.setColour(Colours::white.withAlpha(0.20f));
                g.drawLine(x0, y0, x1, y1, 0.5f);
            }
        }
        /* the bevel: the top and the left edge lit */
        g.setColour(Colours::white.withAlpha(on ? 0.50f : 0.42f));
        g.drawLine(face.getX() + rad, face.getY() + 0.7f, face.getRight() - rad, face.getY() + 0.7f, 1.0f);
        g.setColour(Colours::white.withAlpha(on ? 0.20f : 0.16f));
        g.drawLine(face.getX() + 0.8f, face.getY() + rad, face.getX() + 0.8f, face.getBottom() - rad, 0.8f);
        g.setColour(Colours::black.withAlpha(0.6f));
        g.drawRoundedRectangle(key, rad, 0.8f);
        if (over && !down) {
            g.setColour(Colours::white.withAlpha(0.06f));
            g.fillRoundedRectangle(face, rad);
        }
        return;
    }
    const float rr = r.getHeight() * 0.45f;   /* (TREEGONE's caps: well rounded) */
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillRoundedRectangle(r.translated(0.6f, 1.8f).expanded(0.6f), rr);
    g.setColour(Colour(0xff0e140f));
    g.fillRoundedRectangle(r, rr);
    auto face = r.reduced(1.8f).translated(0.0f, down ? 0.8f : 0.0f);
    if (on) {
        ColourGradient lit(col::accent.brighter(0.6f), face.getCentreX(), face.getCentreY(), col::accentDeep, face.getRight(), face.getBottom(), true);
        lit.addColour(0.5, col::accent);
        g.setGradientFill(lit);
    } else
        g.setGradientFill(ColourGradient(col::capTop, face.getX(), face.getY(), col::capBottom, face.getX(), face.getBottom(), false));
    const float fr = face.getHeight() * 0.45f;
    g.fillRoundedRectangle(face, fr);
    g.setColour(Colours::white.withAlpha(on ? 0.45f : 0.35f));   /* (the light on its upper edge) */
    g.drawLine(face.getX() + fr, face.getY() + 0.8f, face.getRight() - fr, face.getY() + 0.8f, 1.0f);
    g.setColour(Colours::black.withAlpha(0.25f));
    g.drawRoundedRectangle(face, fr, 0.8f);
    if (over && !down) {
        g.setColour(Colours::white.withAlpha(0.08f));
        g.fillRoundedRectangle(face, fr);
    }
}

/* over a rendered dark cap: lit, the Rev2's red glowing through its fine grid (brightest in the middle), the glow
 * spilling on the panel round it; pressed a hair darker; under the mouse a faint sheen */
void drawButtonLight(juce::Graphics &g, juce::Rectangle<float> r, bool on, bool down, bool over)
{
    using namespace juce;
    auto face = r.reduced(1.6f).translated(0.0f, down ? 0.5f : 0.0f);
    if (col::theme >= 5) {
        /* GELENKBUSFAHRER: the Evolver's grey rubber pill, lit from inside - the middle nearly white, deeper to its rim, its
           light on the plate round it (gone within the button's margin) */
        const float pr = face.getHeight() * 0.5f;
        if (on) {
            /* its light on the plate: a wide soft pool (the panel lit round it, the coat catching it) and a closer,
               brighter halo - all gone inside the key's own margin */
            {
                auto pool = face.expanded(12.5f, 11.0f);
                ColourGradient pg(col::accent.withAlpha(0.30f), face.getCentreX(), face.getCentreY(), col::accent.withAlpha(0.0f), pool.getRight(), face.getCentreY(), true);
                pg.addColour(0.35, col::accent.withAlpha(0.17f));
                pg.addColour(0.7, col::accent.withAlpha(0.05f));
                g.setGradientFill(pg);
                g.fillEllipse(pool);
            }
            for (int i = 7; i >= 1; i--) {
                float t = 1.0f - (float)i / 8.0f;
                g.setColour(col::accent.withAlpha(0.30f * t * t));
                g.fillRoundedRectangle(face.expanded((float)i + 1.0f), pr + (float)i);
            }
            ColourGradient lit(col::accent.interpolatedWith(Colours::white, 0.7f), face.getCentreX(), face.getCentreY() - face.getHeight() * 0.08f,
                               col::accentDeep, face.getRight(), face.getBottom(), true);
            lit.addColour(0.25, col::accent.interpolatedWith(Colours::white, 0.35f));
            lit.addColour(0.6, col::accent);
            g.setGradientFill(lit);
            g.fillRoundedRectangle(face, pr);
            g.setColour(Colours::white.withAlpha(0.30f));
            g.drawLine(face.getX() + pr, face.getY() + 0.8f, face.getRight() - pr, face.getY() + 0.8f, 1.0f);
        }
        if (down) {
            g.setColour(Colours::black.withAlpha(0.22f));
            g.fillRoundedRectangle(face, pr);
        } else if (over) {
            g.setColour(Colours::white.withAlpha(0.05f));
            g.fillRoundedRectangle(face, pr);
        }
        return;
    }
    if (on) {
        /* its light on the plate round it: a soft halo, gone within the button's own margin (no box) */
        for (int i = 6; i >= 1; i--) {
            float t = 1.0f - (float)i / 7.0f;
            g.setColour(col::accent.withAlpha(0.27f * t * t));
            g.fillRoundedRectangle(face.expanded((float)i + 1.0f), 2.0f + (float)i);
        }
        /* the light from inside, through the cap's fine grid: brightest in the middle, deeper to its edges */
        ColourGradient lit(col::accent.interpolatedWith(Colours::white, 0.55f), face.getCentreX(), face.getCentreY() - face.getHeight() * 0.1f,
                           col::accentDeep.darker(0.25f), face.getRight(), face.getBottom(), true);
        lit.addColour(0.45, col::accent);
        g.setGradientFill(lit);
        g.fillRoundedRectangle(face, 1.8f);
        g.setColour(col::accentDeep.darker(0.9f).withAlpha(0.25f));
        for (float x = face.getX() + 2.0f; x < face.getRight() - 1.0f; x += 2.6f)
            g.drawVerticalLine((int)x, face.getY() + 1.5f, face.getBottom() - 1.5f);
        for (float y = face.getY() + 2.0f; y < face.getBottom() - 1.0f; y += 2.6f)
            g.drawHorizontalLine((int)y, face.getX() + 1.5f, face.getRight() - 1.5f);
        g.setColour(Colours::white.withAlpha(0.28f));
        g.drawLine(face.getX() + 2.0f, face.getY() + 0.7f, face.getRight() - 2.0f, face.getY() + 0.7f, 1.0f);
    }
    if (!on) {                           /* (unlit: the cap's moulded grid, its ridges catching the light) */
        auto gr = face.reduced(1.4f);
        for (float x = gr.getX() + 1.0f; x < gr.getRight() - 0.5f; x += 2.2f) {
            g.setColour(Colour(0x40000000));
            g.fillRect(x, gr.getY(), 0.9f, gr.getHeight());
            g.setColour(Colour(0x12ffffff));
            g.fillRect(x - 0.7f, gr.getY(), 0.6f, gr.getHeight());
        }
        for (float y = gr.getY() + 1.0f; y < gr.getBottom() - 0.5f; y += 2.2f) {
            g.setColour(Colour(0x40000000));
            g.fillRect(gr.getX(), y, gr.getWidth(), 0.9f);
            g.setColour(Colour(0x10ffffff));
            g.fillRect(gr.getX(), y - 0.7f, gr.getWidth(), 0.6f);
        }
    }
    if (down) {
        g.setColour(Colours::black.withAlpha(0.22f));
        g.fillRoundedRectangle(face, 1.8f);
    } else if (over) {
        g.setColour(Colours::white.withAlpha(0.04f));
        g.fillRoundedRectangle(face, 1.8f);
    }
}

void drawLed(juce::Graphics &g, juce::Point<float> c, float s, float level)
{
    s *= 1.15f;
    using namespace juce;
    level = jlimit(0.0f, 1.0f, level);
    if (col::theme >= 5) {   /* (GELENKBUSFAHRER: a small round LED, as the Evolver's) */
        if (level > 0.02f)
            for (auto [rad, a] : {std::pair<float, float>{8.6f, 0.32f}, {5.2f, 0.50f}}) {
                ColourGradient bl(col::accent.withAlpha(a * level), c.x, c.y, col::accent.withAlpha(0.0f), c.x + rad, c.y, true);
                bl.addColour(0.45, col::accent.withAlpha(a * level * 0.35f));
                g.setGradientFill(bl);
                g.fillEllipse(Rectangle<float>(rad * 2.0f, rad * 2.0f).withCentre(c));
            }
        const float rr = s * 0.55f;
        g.setColour(Colours::black.withAlpha(0.75f));
        g.fillEllipse(Rectangle<float>(rr * 2.5f, rr * 2.5f).withCentre(c.translated(0.2f, 0.5f)));
        g.setGradientFill(ColourGradient(col::accentOff.brighter(0.4f).interpolatedWith(col::accent.interpolatedWith(Colours::white, 0.6f), level),
                                         c.x - rr * 0.3f, c.y - rr * 0.35f, col::accentOff.interpolatedWith(col::accentDeep, level), c.x + rr, c.y + rr, true));
        g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.30f + 0.3f * level));
        g.fillEllipse(Rectangle<float>(rr * 0.6f, rr * 0.45f).withCentre(c.translated(-rr * 0.32f, -rr * 0.38f)));
        return;
    }
    auto body = Rectangle<float>(s * 1.5f, s).withCentre(c);
    if (level > 0.02f) {   /* (its light on the panel: a wide faint bloom and a closer, brighter one, round, gone before 8.5 units) */
        for (auto [rad, a] : {std::pair<float, float>{8.4f, 0.20f}, {5.0f, 0.38f}}) {
            ColourGradient bl(col::accent.withAlpha(a * level), c.x, c.y, col::accent.withAlpha(0.0f), c.x + rad, c.y, true);
            bl.addColour(0.45, col::accent.withAlpha(a * level * 0.35f));
            g.setGradientFill(bl);
            g.fillEllipse(Rectangle<float>(rad * 2.0f, rad * 2.0f).withCentre(c));
        }
    }
    g.setColour(Colours::black.withAlpha(0.9f));
    g.fillRect(body.expanded(1.0f));
    g.setGradientFill(ColourGradient(col::accentOff.brighter(0.2f).interpolatedWith(col::accent.brighter(0.5f), level), c.x, c.y,
                                     col::accentOff.interpolatedWith(col::accentDeep, level), body.getRight(), body.getBottom(), true));
    g.fillRect(body);
    if (level > 0.02f) {   /* (its hot middle, nearly white, as a lit LED looks to a camera) */
        g.setGradientFill(ColourGradient(col::accent.interpolatedWith(Colours::white, 0.75f).withAlpha(0.9f * level), c.x, c.y,
                                         col::accent.withAlpha(0.0f), c.x + s * 0.7f, c.y, true));
        g.fillEllipse(Rectangle<float>(s * 1.3f, s * 0.9f).withCentre(c));
    }
}

/* ------------------------------------------------------------------- sections and the face --- */
void drawLegend(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float size, juce::Justification j)
{
    g.setColour(col::legend);
    g.setFont(font(Face::title, size).withExtraKerningFactor(0.02f));
    g.drawFittedText(t, r.toNearestInt(), j, 2, 0.75f);
}

void drawSection(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &title, bool tabRight)
{
    /* TREEGONE's own: a fine line engraved into the plate (its dark cut, the light catching its lower lip), the name at
     * the upper left (right, tabRight) in a gap of the line */
    using namespace juce;
    auto f = font(Face::title, 15.0f).withExtraKerningFactor(0.18f);
    const float rad = 6.0f;
    float tw = textWidth(f, title);
    float gl = tabRight ? r.getRight() - 18.0f - tw - 8.0f : col::theme == 0 ? r.getCentreX() - tw * 0.5f - 6.0f : r.getX() + 14.0f, gr = gl + tw + 12.0f;   /* (graphite: the name in the middle, as the Trigon-6 has it) */
    auto name = Rectangle<float>(gl, r.getY() - 10.0f, gr - gl, 20.0f);
    if (title.isNotEmpty())   /* (the section zoom: its name is where a click shows the section large) */
        szoom::record(r, name);
    if (col::theme >= 5) {
        /* GELENKBUSFAHRER: the Evolver's sections - a printed field of the second colour, its fine light outline, the name
           inside at the upper left */
        auto tf = font(Face::title, 14.0f).withExtraKerningFactor(0.08f);
        const float tw5 = textWidth(tf, title) + 6.0f;
        /* (a narrow one-knob section: its name in the middle, over its knob) */
        auto nm = Rectangle<float>(r.getWidth() < 130.0f ? r.getCentreX() - tw5 * 0.5f : r.getX() + 12.0f, r.getY() + 5.0f, tw5, 18.0f);
        if (title.isNotEmpty())
            szoom::record(r, nm);
        Path p;
        p.addRoundedRectangle(r, 7.0f);
        g.setGradientFill(ColourGradient(col::plateTop, r.getX(), r.getY(), col::plateBottom, r.getX() + r.getWidth() * 0.35f, r.getBottom(), false));
        g.fillPath(p);
        g.setColour(Colours::black.withAlpha(0.18f));
        g.strokePath(p, PathStrokeType(1.4f), AffineTransform::translation(0.4f, 0.8f));
        g.setColour(col::line.withAlpha(0.85f));
        g.strokePath(p, PathStrokeType(1.1f));
        if (title.isNotEmpty()) {
            g.setColour(col::legend);
            g.setFont(tf);
            g.drawText(title, nm, Justification::centredLeft, false);
        }
        return;
    }
    if (col::theme == 4) {
        /* a raised, bevelled frame, a title bar along its top: the name in the middle of grip stripes */
        auto bar = Rectangle<float>(r.getX(), r.getY() - 9.0f, r.getWidth(), 17.0f);
        auto body = r.withTop(bar.getY());
        g.setColour(Colours::black.withAlpha(0.18f));
        g.fillRect(body.withTrimmedTop(bar.getHeight()));
        auto bevel = [&](Rectangle<float> b, float a) {
            g.setColour(Colour(0xffa8a8c4).withAlpha(a));
            g.fillRect(b.getX(), b.getY(), b.getWidth(), 1.0f);
            g.fillRect(b.getX(), b.getY(), 1.0f, b.getHeight());
            g.setColour(Colours::black.withAlpha(a));
            g.fillRect(b.getX(), b.getBottom() - 1.0f, b.getWidth(), 1.0f);
            g.fillRect(b.getRight() - 1.0f, b.getY(), 1.0f, b.getHeight());
        };
        bevel(body, 0.9f);
        bevel(body.reduced(2.0f).withTrimmedTop(bar.getHeight() - 2.0f), 0.0f);
        g.setColour(Colours::black.withAlpha(0.55f));      /* (the inner well: sunk, the other way round) */
        auto well = body.reduced(3.0f).withTrimmedTop(bar.getHeight() - 1.0f);
        g.fillRect(well.getX(), well.getY(), well.getWidth(), 1.0f);
        g.fillRect(well.getX(), well.getY(), 1.0f, well.getHeight());
        g.setColour(Colour(0xff8a8aa6).withAlpha(0.5f));
        g.fillRect(well.getX(), well.getBottom() - 1.0f, well.getWidth(), 1.0f);
        g.fillRect(well.getRight() - 1.0f, well.getY(), 1.0f, well.getHeight());
        auto tb = bar.reduced(3.0f, 2.0f);
        g.setGradientFill(ColourGradient(Colour(0xff3c3c5a), tb.getX(), tb.getY(), Colour(0xff22223a), tb.getX(), tb.getBottom(), false));
        g.fillRect(tb);
        auto tf = font(Face::title, 12.5f).withExtraKerningFactor(0.22f);
        float w = textWidth(tf, title) + 16.0f;
        float tx = tabRight ? tb.getRight() - 30.0f - w : tb.getCentreX() - w * 0.5f;
        auto tr = Rectangle<float>(tx, tb.getY(), w, tb.getHeight());
        for (int k = 0; k < 3; k++) {   /* (the grip: gold-grey stripes either side of the name) */
            float y = tb.getY() + 3.0f + (float)k * 4.0f;
            for (auto seg : {Range<float>(tabRight ? jmax(tb.getX() + 4.0f, tr.getX() - 160.0f) : tb.getX() + 4.0f, tr.getX() - 2.0f), Range<float>(tr.getRight() + 2.0f, tb.getRight() - 4.0f)}) {
                if (seg.getLength() < 4.0f) continue;
                g.setColour(Colour(0xffb8a868).withAlpha(0.75f));
                g.fillRect(seg.getStart(), y, seg.getLength(), 1.0f);
                g.setColour(Colours::black.withAlpha(0.7f));
                g.fillRect(seg.getStart(), y + 1.0f, seg.getLength(), 1.0f);
            }
        }
        if (title.isNotEmpty()) {
            szoom::record(r, tr);
            g.setColour(col::legend);
            g.setFont(tf);
            g.drawText(title, tr, Justification::centred, false);
        }
        return;
    }
    Path p;
    if (title.isNotEmpty()) {
        p.startNewSubPath(gr, r.getY());
        p.lineTo(r.getRight() - rad, r.getY());
    } else
        p.startNewSubPath(r.getX() + rad, r.getY()), p.lineTo(r.getRight() - rad, r.getY());
    p.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + rad);
    p.lineTo(r.getRight(), r.getBottom() - rad);
    p.quadraticTo(r.getRight(), r.getBottom(), r.getRight() - rad, r.getBottom());
    p.lineTo(r.getX() + rad, r.getBottom());
    p.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - rad);
    p.lineTo(r.getX(), r.getY() + rad);
    p.quadraticTo(r.getX(), r.getY(), r.getX() + rad, r.getY());
    if (title.isNotEmpty())
        p.lineTo(gl, r.getY());
    else
        p.closeSubPath();
    const bool light = col::theme == 1;
    g.setColour((light ? Colours::white : Colours::white).withAlpha(light ? 0.55f : 0.10f));
    g.strokePath(p, PathStrokeType(1.0f), AffineTransform::translation(0.7f, 0.9f));
    g.setColour(col::line.withAlpha(light ? 0.75f : 0.55f));
    g.strokePath(p, PathStrokeType(1.1f));
    if (title.isNotEmpty()) {
        g.setColour(col::legend);
        g.setFont(f);
        if (col::theme == 3) {   /* (slanted, a racing hand) */
            Graphics::ScopedSaveState ss(g);
            g.addTransform(AffineTransform::shear(-0.22f, 0.0f).translated(0.22f * name.getCentreY(), 0.0f));
            g.drawText(title, name, Justification::centred, false);
        } else
            g.drawText(title, name, Justification::centred, false);
    }
}

/* ---------------------------------------------------------------------------------- the coat --- */
/* The panel's finish (SOLARIS-23's): a black textured powder coat on steel, a dense, even field of tiny round bumps,
 * each about a panel unit across and lit from the upper left (a bright crown, a dark foot), the pigment's own grain
 * between them: at arm's length a soft matte black metal, close up a fine pebbling. Made at the pixel density it is
 * shown at (an 8K screen gets its own), kept per density, tiling seamlessly. */
static std::vector<float> coatHeight(float sc, juce::Random &rnd)
{
    using namespace juce;
    const int T = 512;
    std::vector<float> h((size_t)(T * T), 0.0f);
    const float spacing = jmax(1.6f, 1.05f * sc);
    const int n = (int)((float)T / spacing);
    const float cell = (float)T / (float)n;
    for (int gy = 0; gy < n; gy++)
        for (int gx = 0; gx < n; gx++) {
            float cx = ((float)gx + 0.2f + 0.6f * rnd.nextFloat()) * cell, cy = ((float)gy + 0.2f + 0.6f * rnd.nextFloat()) * cell;
            float rad = cell * (0.42f + 0.18f * rnd.nextFloat()), amp = 0.7f + 0.5f * rnd.nextFloat();
            int x0 = (int)std::floor(cx - rad * 1.8f), x1 = (int)std::ceil(cx + rad * 1.8f);
            int y0 = (int)std::floor(cy - rad * 1.8f), y1 = (int)std::ceil(cy + rad * 1.8f);
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    float dx = ((float)x - cx) / rad, dy = ((float)y - cy) / rad, e = dx * dx + dy * dy;
                    if (e < 3.2f)
                        h[(size_t)(((y % T + T) % T) * T + ((x % T + T) % T))] += amp * std::exp(-e);
                }
        }
    return h;
}

static juce::Image makeCoat(float sc)
{
    using namespace juce;
    const int T = 512;
    Random rnd(7719);
    auto h = coatHeight(sc, rnd);
    Image im = swtd::picture(Image::ARGB, T, T, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float LX = -0.55f, LY = -0.68f, LZ = 0.48f, ln = std::sqrt(LX * LX + LY * LY + LZ * LZ);
    const float lx = LX / ln, ly = LY / ln, lz = LZ / ln, k = 0.9f;
    const float soft = jlimit(0.55f, 1.0f, sc * 0.5f);   /* (at one pixel a unit the bumps are pixels: quieter) */
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            float dx = h[(size_t)(y * T + (x + 1) % T)] - h[(size_t)(y * T + (x + T - 1) % T)];
            float dy = h[(size_t)(((y + 1) % T) * T + x)] - h[(size_t)(((y + T - 1) % T) * T + x)];
            float nx = -dx * k, ny = -dy * k, nl = std::sqrt(nx * nx + ny * ny + 1.0f);
            float v = (nx * lx + ny * ly + lz) / nl - lz + (rnd.nextFloat() - 0.5f) * 0.05f;
            /* (a fine satin coat: the grain felt more than seen - never a crinkle or a stone) */
            Colour c = v > 0.0f ? Colour(0xffe8e6e0).withAlpha(soft * jmin(0.04f, v * 0.11f)) : Colours::black.withAlpha(soft * jmin(0.28f, -v * 0.5f));
            bd.setPixelColour(x, y, c);
        }
    return im;
}

/* the studio lamp mirrored in the powder coat, worked out per pixel of the sheet at the coat tile's own density (so
 * every bump of the coat is the bump that catches it): the lamp a soft box up to the left, a little above the panel;
 * the eye in front of it at a desk's distance. Each point mirrors the way between the two (its half vector); the
 * coat's satin top blurs the box into a broad soft patch (a wide lobe), and inside it the crowns of the coat's bumps
 * turned to that way catch more of it than the hollows - the structure shows in the light, as on a real coat.
 * Dielectric: the reflection is the lamp's own white, not the coat's colour. Premultiplied white, over the coat */
static juce::Image makeGlint(float tileSc, int W, int H)
{
    using namespace juce;
    const int T = 512;
    Random rnd(7719);
    auto h = coatHeight(tileSc, rnd);
    std::vector<float> nxs((size_t)(T * T)), nys((size_t)(T * T));
    const float k = 0.9f;
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            nxs[(size_t)(y * T + x)] = -(h[(size_t)(y * T + (x + 1) % T)] - h[(size_t)(y * T + (x + T - 1) % T)]) * k;
            nys[(size_t)(y * T + x)] = -(h[(size_t)(((y + 1) % T) * T + x)] - h[(size_t)(((y + T - 1) % T) * T + x)]) * k;
        }
    Image im = swtd::picture(Image::ARGB, W, H, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float Wf = (float)W, Hf = (float)H;
    /* (the lamp: up left, a little in front, about half the sheet's width above it; the eye: in front, above the
     *  middle, a panel's width and a half away - all in the sheet's own pixels) */
    const float D = 1.5f * Wf, Ex = 0.5f * Wf, Ey = 0.5f * Hf + D * 0.36f, Ez = D;
    /* (the lamp placed where the flat sheet mirrors it at the left side, by the logo: P mirrored about the sheet along
     *  the eye's line, a third of the way to the eye's height) */
    const float Px = 0.11f * Wf, Py = 0.36f * Hf, t = 0.36f;
    const float Lx = Px - t * (Ex - Px), Ly = Py - t * (Ey - Py), Lz = t * Ez;
    auto nrm3 = [](float &x, float &y, float &z) { float l = std::sqrt(x * x + y * y + z * z); x /= l; y /= l; z /= l; };
    const int nThreads = jlimit(1, 8, (int)std::thread::hardware_concurrency());
    std::vector<std::thread> th;
    for (int t = 0; t < nThreads; t++)
        th.emplace_back([&, t] {
            for (int y = t; y < H; y += nThreads) {
                for (int x = 0; x < W; x++) {
                    float lx = Lx - x, ly = Ly - y, lz = Lz, vx = Ex - x, vy = Ey - y, vz = Ez;
                    nrm3(lx, ly, lz); nrm3(vx, vy, vz);
                    float hx = lx + vx, hy = ly + vy, hz = lz + vz;
                    nrm3(hx, hy, hz);
                    /* the satin top: a broad lobe round the flat sheet's mirror way */
                    float macro = std::pow(jmax(0.0f, hz), 60.0f);
                    if (macro < 0.004f) continue;
                    /* the bumps: their own normals tilt the lobe; crowns towards the half vector brighter */
                    size_t ti = (size_t)((y % T) * T + (x % T));
                    float nx = nxs[ti], ny = nys[ti], nz = 1.0f;
                    nrm3(nx, ny, nz);
                    float nh = jmax(0.0f, nx * hx + ny * hy + nz * hz);
                    float micro = std::pow(nh, 70.0f) / jmax(0.02f, std::pow(hz, 70.0f));   /* (relative to the flat: >1 on a crown) */
                    float fres = 0.04f + 0.96f * std::pow(1.0f - jmax(0.0f, vz), 5.0f);
                    float a = macro * (0.12f + 0.07f * jlimit(0.0f, 2.5f, micro)) * (0.8f + 4.0f * fres);
                    a = jlimit(0.0f, 0.30f, a);
                    if (a < 0.003f) continue;
                    uint8 A = (uint8)(a * 255.0f);
                    auto *p = bd.getPixelPointer(x, y);
                    p[0] = (uint8)(A * 0.98f); p[1] = A; p[2] = A; p[3] = A;   /* (B, G, R, A: the lamp a hair warm) */
                }
            }
        });
    for (auto &t : th) t.join();
    return im;
}

void drawPanelFace(juce::Graphics &g, juce::Rectangle<float> r, float sc)
{
    /* TREEGONE's faceplate: brushed, anodised aluminium; a lamp above it to the left, its reflection seen only in a soft
     * patch; a little dust */
    using namespace juce;
    ignoreUnused(sc);
    if (col::theme >= 5) {   /* (GELENKBUSFAHRER: the coloured powder coat, the same coat and light as graphite's) */
        const Colour base = col::chassis;
        g.setColour(base);
        g.fillRect(r);
        Random rnd(1923);
        for (int i = 0; i < (int)(r.getWidth() * r.getHeight() / 30000.0f); i++) {
            float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
            float s = 40.0f + rnd.nextFloat() * 180.0f;
            Colour c = rnd.nextFloat() < 0.5f ? base.brighter(0.25f) : base.darker(0.35f);
            ColourGradient cg(c.withAlpha(0.10f), x, y, c.withAlpha(0.0f), x + s, y, true);
            g.setGradientFill(cg);
            g.fillEllipse(x - s, y - s, s * 2.0f, s * 2.0f);
        }
        {
            auto &cache = get().coat;
            int key = jlimit(4, 32, (int)std::lround(sc * 4.0f));
            auto it = cache.find(key);
            if (it == cache.end())
                it = cache.emplace(key, makeCoat((float)key / 4.0f)).first;
            Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(r.toNearestInt());
            float k = 4.0f / (float)key;
            g.setFillType(FillType(it->second, AffineTransform::scale(k).translated(r.getX(), r.getY())));
            g.fillRect(r);
            /* the lamp in it, at the tile's density, aligned with it pixel for pixel */
            const int W = (int)std::ceil(r.getWidth() / k), H = (int)std::ceil(r.getHeight() / k);
            const juce::int64 gk = ((juce::int64)key << 40) | ((juce::int64)W << 20) | (juce::int64)H;
            auto &gc = get().glint;
            auto gi = gc.find(gk);
            if (gi == gc.end()) {
                gc.clear();
                gi = gc.emplace(gk, makeGlint((float)key / 4.0f, W, H)).first;
            }
            g.drawImageTransformed(gi->second, AffineTransform::scale(k).translated(r.getX(), r.getY()));
        }
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.05f), r.getX(), r.getY(), Colours::black.withAlpha(0.20f), r.getRight(),
                                         r.getBottom(), false));
        g.fillRect(r);
        return;
    }
    if (col::theme == 0) {   /* (graphite, as released: the Trigon-6's black powder-coated steel) */
    /* the steel's black, a little warmer and cooler in large soft patches (the coat thicker and thinner) */
        g.setColour(Colour(0xff141416));
        g.fillRect(r);
        Random rnd(1923);
        for (int i = 0; i < (int)(r.getWidth() * r.getHeight() / 30000.0f); i++) {
            float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
            float s = 40.0f + rnd.nextFloat() * 180.0f;
            Colour c = rnd.nextFloat() < 0.5f ? Colour(0xff26262a) : Colour(0xff0a0a0b);
            ColourGradient cg(c.withAlpha(0.08f), x, y, c.withAlpha(0.0f), x + s, y, true);
            g.setGradientFill(cg);
            g.fillEllipse(x - s, y - s, s * 2.0f, s * 2.0f);
        }
        /* the coat, at this density */
        {
            auto &cache = get().coat;
            int key = jlimit(4, 32, (int)std::lround(sc * 4.0f));
            auto it = cache.find(key);
            if (it == cache.end())
                it = cache.emplace(key, makeCoat((float)key / 4.0f)).first;
            Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(r.toNearestInt());
            float k = 4.0f / (float)key;
            g.setFillType(FillType(it->second, AffineTransform::scale(k).translated(r.getX(), r.getY())));
            g.fillRect(r);
        }
        /* the light across the sheet: brighter at the upper left, a soft sheen across the middle */
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.035f), r.getX(), r.getY(), Colours::black.withAlpha(0.16f), r.getRight(),
                                         r.getBottom(), false));
        g.fillRect(r);
        ColourGradient sheen(Colours::white.withAlpha(0.0f), r.getX(), r.getY() + r.getHeight() * 0.1f, Colours::white.withAlpha(0.0f),
                             r.getRight(), r.getBottom(), false);
        sheen.addColour(0.42, Colours::white.withAlpha(0.025f));
        g.setGradientFill(sheen);
        g.fillRect(r);
        return;
    }
    const bool light = col::theme == 1;
    g.setGradientFill(ColourGradient(col::chassis.brighter(light ? 0.06f : 0.12f), r.getX(), r.getY(), col::chassis.darker(light ? 0.12f : 0.25f), r.getX(), r.getBottom(), false));
    g.fillRect(r);
    Random rnd(7319);
    if (col::theme == 4) {
        /* dark blue-violet anodised aluminium: a fine horizontal brushing in it (the lamp's sheen and the dust come
         * with drawSkinLight, over the print, as on a real plate) */
        g.setGradientFill(ColourGradient(Colour(0xff34344e), r.getX(), r.getY(), Colour(0xff20202f), r.getX(), r.getBottom(), false));
        g.fillRect(r);
        for (int i = 0; i < (int)(r.getHeight() * 9.0f); i++) {
            float y = r.getY() + rnd.nextFloat() * r.getHeight(), x = r.getX() - 40.0f + rnd.nextFloat() * r.getWidth();
            float len = 40.0f + rnd.nextFloat() * r.getWidth() * 0.5f;
            g.setColour((rnd.nextBool() ? Colour(0xffc8c8ec) : Colours::black).withAlpha(0.018f + 0.02f * rnd.nextFloat()));
            g.fillRect(x, y, len, 0.55f);
        }
        for (int i = 0; i < 3; i++) {
            auto e = r.reduced((float)i);
            g.setColour(Colour(0xffb0b0cc).withAlpha(0.5f - 0.15f * (float)i));
            g.fillRect(e.getX(), e.getY(), e.getWidth(), 1.0f);
            g.fillRect(e.getX(), e.getY(), 1.0f, e.getHeight());
            g.setColour(Colours::black.withAlpha(0.8f - 0.2f * (float)i));
            g.fillRect(e.getX(), e.getBottom() - 1.0f, e.getWidth(), 1.0f);
            g.fillRect(e.getRight() - 1.0f, e.getY(), 1.0f, e.getHeight());
        }
        return;
    }
    if (col::theme == 3) {
        /* the night sky turning violet towards the bottom */
        g.setGradientFill(ColourGradient(Colour(0xff0d1236), r.getX(), r.getY(), Colour(0xff3a1550), r.getX(), r.getBottom(), false));
        g.fillRect(r);
        for (int i = 0; i < 260; i++) {   /* (stars) */
            float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight() * 0.85f, sz = 0.6f + rnd.nextFloat() * 1.3f;
            g.setColour(Colours::white.withAlpha(0.15f + rnd.nextFloat() * 0.45f));
            g.fillEllipse(x, y, sz, sz);
        }
        /* the horizon's grid, faint, along the bottom */
        float hz = r.getBottom() - r.getHeight() * 0.16f, cx = r.getCentreX();
        g.setGradientFill(ColourGradient(Colour(0xffff3a8a).withAlpha(0.0f), 0.0f, hz, Colour(0xffff3a8a).withAlpha(0.22f), 0.0f, r.getBottom(), false));
        for (int k = -24; k <= 24; k++)
            g.drawLine(cx + (float)k * 20.0f, hz, cx + (float)k * 110.0f, r.getBottom(), 1.0f);
        for (int k = 0; k < 7; k++) {
            float t = (float)k / 6.0f, y = hz + (r.getBottom() - hz) * t * t;
            g.drawLine(r.getX(), y, r.getRight(), y, 1.0f);
        }
        /* racing stripes, yellow, red, sky blue, across the lower right corner */
        const Colour st[3] = {Colour(0xffffc21f), Colour(0xffe5163a), Colour(0xff35a8ff)};
        for (int k = 0; k < 3; k++) {
            Path sp;
            float d = 112.0f - (float)k * 20.0f, x0 = r.getRight() - d, y0 = r.getBottom();
            sp.startNewSubPath(x0, y0);
            sp.lineTo(x0 + 13.0f, y0);
            sp.lineTo(r.getRight(), r.getBottom() - d + 13.0f);
            sp.lineTo(r.getRight(), r.getBottom() - d);
            sp.closeSubPath();
            g.setColour(st[k].withAlpha(0.85f));
            g.fillPath(sp);
        }
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.0f), r.getCentreX(), r.getCentreY(), Colours::black.withAlpha(0.35f), r.getX(), r.getY(), true));
        g.fillRect(r);
        return;
    }
    for (int i = 0; i < (int)(r.getHeight() * 7.0f); i++) {   /* (the brushing: fine horizontal strokes) */
        float y = r.getY() + rnd.nextFloat() * r.getHeight(), x = r.getX() + rnd.nextFloat() * r.getWidth() * 0.9f;
        float len = 60.0f + rnd.nextFloat() * r.getWidth() * 0.6f;
        g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(light ? 0.035f : 0.045f));
        g.fillRect(x, y, len, 0.6f);
    }
    {   /* the lamp's reflection, only where the plate faces it */
        float cx = r.getX() + r.getWidth() * 0.30f, cy = r.getY() + r.getHeight() * 0.08f;
        ColourGradient lamp(Colours::white.withAlpha(light ? 0.28f : 0.10f), cx, cy, Colours::white.withAlpha(0.0f), cx + r.getWidth() * 0.32f, cy + r.getHeight() * 0.3f, true);
        g.setGradientFill(lamp);
        g.fillRect(r);
    }
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.0f), r.getCentreX(), r.getCentreY(), Colours::black.withAlpha(light ? 0.16f : 0.30f),
                                     r.getX(), r.getY(), true));
    g.fillRect(r);
    for (int i = 0; i < (int)(r.getWidth() * r.getHeight() / 2600.0f); i++) {   /* (dust: a few motes, some catching the light) */
        float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        float sz = 0.5f + rnd.nextFloat() * 0.9f;
        g.setColour((light ? Colour(0xff6b6150) : Colours::white).withAlpha(0.10f + rnd.nextFloat() * 0.18f));
        g.fillEllipse(x, y, sz, sz);
    }
}

void drawPanelEdge(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    for (int i = 0; i < 4; i++) {        /* the sheet's folded edge: lit along the top, in shadow along the bottom */
        float a = 0.18f - 0.04f * (float)i;
        auto e = r.reduced((float)i + 0.5f);
        g.setColour(Colour(0xffdedcd6).withAlpha(a));
        g.drawLine(e.getX(), e.getY(), e.getRight(), e.getY(), 1.0f);
        g.setColour(Colours::black.withAlpha(a * 2.4f));
        g.drawLine(e.getX(), e.getBottom(), e.getRight(), e.getBottom(), 1.0f);
    }
}

/* A few years of use, over the print: the coat rubbed glossy round the knobs played most, light scuffs, fine
 * scratches (most along the hand's way across the panel), a few chips at the edges, the print worn thin in pin-holes.
 * Gentle: a cared-for instrument, not a relic. px: one screen pixel in panel units (hairlines a pixel wide). Fixed
 * seeds: the same panel every time. */
void drawWear(juce::Graphics &g, juce::Rectangle<float> r, float px, const std::vector<juce::Point<float>> &played)
{
    using namespace juce;
    Random rnd(4242);
    auto P = [&](float mx, float my) { return Point<float>(r.getX() + mx * r.getWidth(), r.getY() + my * r.getHeight()); };
    /* round the knobs played most: the coat polished in a ring, fine circular scratches from the fingers */
    for (auto c : played) {
        float rr = 30.0f + rnd.nextFloat() * 8.0f;
        ColourGradient cg(Colours::white.withAlpha(0.0f), c.x, c.y, Colours::white.withAlpha(0.0f), c.x + rr * 1.6f, c.y, true);
        cg.addColour(0.62, Colours::white.withAlpha(0.035f + 0.02f * rnd.nextFloat()));
        g.setGradientFill(cg);
        g.fillEllipse(Rectangle<float>(rr * 3.2f, rr * 3.2f).withCentre(c));
        for (int k = 0; k < 26; k++) {
            float a0 = rnd.nextFloat() * 6.283f, len = 0.3f + rnd.nextFloat() * 1.1f, rad = rr * (0.85f + rnd.nextFloat() * 0.6f);
            Path p;
            p.addCentredArc(c.x, c.y, rad, rad, 0.0f, a0, a0 + len, true);
            g.setColour(Colour(0xffcfccc4).withAlpha(0.05f + 0.07f * rnd.nextFloat()));
            g.strokePath(p, PathStrokeType(px));
        }
    }
    /* light scuffs */
    for (int i = 0; i < 9; i++) {
        auto c = P(rnd.nextFloat(), rnd.nextFloat());
        float w = 30.0f + rnd.nextFloat() * 120.0f, h = w * (0.2f + rnd.nextFloat() * 0.3f), ang = rnd.nextFloat() * 3.14f;
        Graphics::ScopedSaveState s(g);
        g.addTransform(AffineTransform::rotation(ang, c.x, c.y));
        float a = 0.025f + 0.04f * rnd.nextFloat();
        g.setGradientFill(ColourGradient(Colour(0xff8a8780).withAlpha(a), c.x, c.y, Colour(0xff8a8780).withAlpha(0.0f), c.x + w * 0.5f, c.y, true));
        g.fillEllipse(c.x - w * 0.5f, c.y - h * 0.5f, w, h);
        for (int k = 0; k < 10; k++) {
            float yy = c.y + (rnd.nextFloat() - 0.5f) * h * 0.8f, xx = c.x + (rnd.nextFloat() - 0.5f) * w * 0.6f;
            g.setColour(Colour(0xff9a968c).withAlpha(a * 0.9f));
            g.drawLine(xx - w * 0.2f, yy, xx + w * 0.2f, yy, px);
        }
    }
    /* fine scratches: a groove's shadow and its lit lip */
    for (int i = 0; i < 260; i++) {
        auto a = P(rnd.nextFloat(), rnd.nextFloat());
        float len = rnd.nextFloat() < 0.85f ? 4.0f + rnd.nextFloat() * 30.0f : 30.0f + rnd.nextFloat() * 120.0f;
        float ang = rnd.nextFloat() < 0.6f ? -0.3f + rnd.nextFloat() * 0.6f : rnd.nextFloat() * 3.14f;
        auto b = a + Point<float>(std::cos(ang), std::sin(ang)) * len;
        Path p;
        p.startNewSubPath(a);
        p.quadraticTo((a + b) * 0.5f + Point<float>(rnd.nextFloat() - 0.5f, rnd.nextFloat() - 0.5f) * len * 0.15f, b);
        float w = px * (1.0f + rnd.nextFloat() * 0.6f);
        PathStrokeType st(w, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour(Colours::black.withAlpha(0.25f));
        g.strokePath(p, st, AffineTransform::translation(w * 0.7f, w * 0.7f));
        g.setColour(Colour(0xffc4c1b8).withAlpha(len > 50.0f ? 0.035f + 0.04f * rnd.nextFloat() : 0.05f + 0.1f * rnd.nextFloat()));
        g.strokePath(p, st);
    }
    /* a few chips at the edges, bare steel with a dark lip */
    for (int i = 0; i < 26; i++) {
        float t = rnd.nextFloat();
        int side = rnd.nextInt(2);
        Point<float> c = side == 0 ? P(t, 0.0f) : P(t, 1.0f);
        c.y += (side == 0 ? 1.0f : -1.0f) * rnd.nextFloat() * 3.0f;
        Path chip;
        int n = 7 + rnd.nextInt(4);
        float s = 0.8f + rnd.nextFloat() * rnd.nextFloat() * 3.5f;
        for (int k = 0; k < n; k++) {
            float a = (float)k / (float)n * 6.283f;
            auto q = c + Point<float>(std::cos(a), std::sin(a)) * s * (0.45f + rnd.nextFloat() * 0.7f);
            if (k)
                chip.lineTo(q);
            else
                chip.startNewSubPath(q);
        }
        chip.closeSubPath();
        g.setColour(Colours::black.withAlpha(0.5f));
        g.strokePath(chip, PathStrokeType(px * 1.4f));
        g.setGradientFill(ColourGradient(Colour(0xffc8c9c4), c.x - s, c.y - s, Colour(0xff626360), c.x + s, c.y + s, false));
        g.fillPath(chip);
    }
    /* the print worn: pin-holes of the coat over it */
    const int n = (int)(r.getWidth() * r.getHeight() * 0.0025f / jmax(0.25f, px));
    for (int i = 0; i < n; i++) {
        auto c = P(rnd.nextFloat(), rnd.nextFloat());
        float s = px * (0.8f + rnd.nextFloat() * 1.4f);
        g.setColour(Colour(0xff141416).withAlpha(0.5f + 0.5f * rnd.nextFloat()));
        g.fillEllipse(c.x, c.y, s, s * (0.6f + rnd.nextFloat() * 0.8f));
    }
}

/* a panel screw: a dome of dull steel, its slot worn a little by screwdrivers */
/* An end cheek of bead-blasted, dark anodised aluminium (TREEGONE's own, no wood): a fine vertical brushing, the lamp's
 * soft sheen down it, a polished chamfer on the edge towards the panel and on the outer edge, two countersunk screws, a
 * few hairline marks. right: which side (the chamfers mirrored) */
void drawMetalCheek(juce::Graphics &g, juce::Rectangle<float> r, bool right, int seed)
{
    using namespace juce;
    Random rnd(seed * 811 + 5);
    ColourGradient base(Colour(0xff4a4b4f), r.getX(), r.getY(), Colour(0xff26272a), r.getX(), r.getBottom(), false);
    base.addColour(0.35, Colour(0xff3d3e42));
    g.setGradientFill(base);
    g.fillRect(r);
    /* the brushing: fine vertical streaks, lighter and darker */
    for (int i = 0; i < (int)(r.getWidth() * 3.0f); i++) {
        float x = r.getX() + rnd.nextFloat() * r.getWidth();
        float y0 = r.getY() + rnd.nextFloat() * r.getHeight() * 0.6f, len = r.getHeight() * (0.2f + 0.8f * rnd.nextFloat());
        bool lite = rnd.nextBool();
        g.setColour((lite ? Colours::white : Colours::black).withAlpha(lite ? 0.025f + 0.04f * rnd.nextFloat() : 0.06f + 0.08f * rnd.nextFloat()));
        g.fillRect(x, y0, 0.6f + 0.6f * rnd.nextFloat(), len);
    }
    /* the lamp's sheen: a broad soft band across the upper part, brighter on the left cheek (the lamp is up-left) */
    ColourGradient sheen(Colours::white.withAlpha(0.0f), r.getX(), r.getY() + r.getHeight() * 0.05f, Colours::white.withAlpha(0.0f), r.getX(),
                         r.getY() + r.getHeight() * 0.55f, false);
    sheen.addColour(0.35, Colours::white.withAlpha(right ? 0.05f : 0.11f));
    g.setGradientFill(sheen);
    g.fillRect(r);
    /* the chamfers: a bright polished edge where it meets the panel and on the outside, a dark seam beyond */
    float inner = right ? r.getX() : r.getRight(), outer = right ? r.getRight() : r.getX(), dir = right ? 1.0f : -1.0f;
    for (int i = 0; i < 3; i++) {
        float a = 0.38f - 0.11f * (float)i;
        g.setColour(Colour(0xffe8e6e0).withAlpha(a * (right ? 0.7f : 1.0f)));
        g.fillRect(Rectangle<float>(inner + dir * (1.0f + (float)i) - (right ? 0.0f : 1.0f), r.getY(), 1.0f, r.getHeight()));
        g.setColour(Colour(0xffe8e6e0).withAlpha(a * 0.5f));
        g.fillRect(Rectangle<float>(outer - dir * (2.0f + (float)i) - (right ? 1.0f : 0.0f), r.getY(), 1.0f, r.getHeight()));
    }
    g.setColour(Colours::black.withAlpha(0.7f));
    g.fillRect(Rectangle<float>(right ? r.getX() : r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight()));
    g.fillRect(Rectangle<float>(right ? r.getRight() - 1.0f : r.getX(), r.getY(), 1.0f, r.getHeight()));
    /* the top and bottom ends a hair darker (the edges rounded off) */
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), 0, r.getY(), Colours::transparentBlack, 0, r.getY() + 10.0f, false));
    g.fillRect(r.withHeight(10.0f));
    g.setGradientFill(ColourGradient(Colours::transparentBlack, 0, r.getBottom() - 12.0f, Colours::black.withAlpha(0.45f), 0, r.getBottom(), false));
    g.fillRect(r.withTop(r.getBottom() - 12.0f));
    /* a few hairline marks of use */
    for (int i = 0; i < 4; i++) {
        float x = r.getX() + 6.0f + rnd.nextFloat() * (r.getWidth() - 12.0f), y = r.getY() + 30.0f + rnd.nextFloat() * (r.getHeight() - 60.0f);
        float ang = -0.4f + rnd.nextFloat() * 0.8f, len = 4.0f + rnd.nextFloat() * 12.0f;
        g.setColour(Colours::white.withAlpha(0.10f + 0.08f * rnd.nextFloat()));
        g.drawLine(x, y, x + std::sin(ang) * len, y + std::cos(ang) * len, 0.6f);
    }
    /* two countersunk screws */
    for (float fy : {0.12f, 0.88f})
        drawScrew(g, {r.getCentreX(), r.getY() + r.getHeight() * fy}, 5.0f);
}

void drawScrew(juce::Graphics &g, juce::Point<float> c, float rr)
{
    using namespace juce;
    Random rnd((int64)(c.x * 13.0f + c.y * 7.0f));
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillEllipse(Rectangle<float>(rr * 2.3f, rr * 2.3f).withCentre(c.translated(0.4f, 0.7f)));
    ColourGradient hg(Colour(0xffd6d3cb), c.x - rr * 0.5f, c.y - rr * 0.6f, Colour(0xff3c3b38), c.x + rr, c.y + rr, true);
    hg.addColour(0.35, Colour(0xff95928a));
    g.setGradientFill(hg);
    g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c));
    float a = 0.4f + rnd.nextFloat();
    Path p;
    p.addRoundedRectangle(-rr * 0.75f, -rr * 0.13f, rr * 1.5f, rr * 0.26f, rr * 0.05f);
    g.setColour(Colour(0xff121212));
    g.fillPath(p, AffineTransform::rotation(a).translated(c));
    g.setColour(Colours::white.withAlpha(0.22f));
    g.strokePath(p, PathStrokeType(rr * 0.05f), AffineTransform::rotation(a).translated(c.translated(rr * 0.04f, rr * 0.06f)));
}

void drawWood(juce::Graphics &g, juce::Rectangle<float> r, int seed)
{
    using namespace juce;
    ColourGradient base(Colour(0xff4a2412), r.getX(), 0.0f, Colour(0xff3c1d0f), r.getRight(), 0.0f, false);
    base.addColour(0.35, Colour(0xff7a3e1f));
    base.addColour(0.7, Colour(0xff653319));
    g.setGradientFill(base);
    g.fillRect(r);
    Random rnd(seed);
    for (int i = 0; i < 34; i++) {
        float x0 = r.getX() + rnd.nextFloat() * r.getWidth(), amp = 1.0f + rnd.nextFloat() * 3.5f,
              f = 0.004f + rnd.nextFloat() * 0.01f, ph = rnd.nextFloat() * 6.28f;
        Path p;
        p.startNewSubPath(x0, r.getY());
        for (float y = r.getY(); y <= r.getBottom(); y += 12.0f)
            p.lineTo(x0 + amp * std::sin(y * f + ph) + 1.2f * std::sin(y * f * 3.7f + ph * 2.0f), y);
        bool dark = rnd.nextFloat() < 0.7f;
        g.setColour(dark ? Colour(0xff200d05).withAlpha(0.16f + 0.2f * rnd.nextFloat())
                         : Colour(0xffa86a40).withAlpha(0.10f + 0.12f * rnd.nextFloat()));
        g.strokePath(p, PathStrokeType(0.5f + rnd.nextFloat() * 1.6f));
    }
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.10f), r.getX(), 0.0f, Colours::transparentWhite, r.getX() + r.getWidth() * 0.3f, 0.0f, false));
    g.fillRect(r);
}

void drawMaple(juce::Graphics &g, juce::Rectangle<float> r, int seed)
{
    using namespace juce;
    ColourGradient base(Colour(0xffc8a173), r.getX(), 0.0f, Colour(0xffb88f60), r.getRight(), 0.0f, false);
    base.addColour(0.4, Colour(0xffdcb98a));
    base.addColour(0.75, Colour(0xffcfa877));
    g.setGradientFill(base);
    g.fillRect(r);
    Random rnd(seed);
    for (int i = 0; i < 60; i++) {
        float x0 = r.getX() + rnd.nextFloat() * r.getWidth(), amp = 0.4f + rnd.nextFloat() * 1.2f, f = 0.002f + rnd.nextFloat() * 0.006f,
              ph = rnd.nextFloat() * 6.28f;
        Path p;
        p.startNewSubPath(x0, r.getY());
        for (float y = r.getY(); y <= r.getBottom(); y += 10.0f)
            p.lineTo(x0 + amp * std::sin(y * f + ph), y);
        bool dark = rnd.nextFloat() < 0.65f;
        g.setColour(dark ? Colour(0xff8a5e32).withAlpha(0.10f + 0.16f * rnd.nextFloat()) : Colour(0xfff2dcb4).withAlpha(0.10f + 0.12f * rnd.nextFloat()));
        g.strokePath(p, PathStrokeType(0.4f + rnd.nextFloat() * 1.2f));
    }
    /* the lacquer's sheen, the edges rounded off */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.22f), r.getX() + r.getWidth() * 0.3f, 0.0f, Colours::transparentWhite,
                                     r.getRight(), 0.0f, false));
    g.fillRect(r);
    g.setColour(Colours::black.withAlpha(0.35f));
    g.drawLine(r.getRight() - 0.5f, r.getY(), r.getRight() - 0.5f, r.getBottom(), 1.0f);
    g.drawLine(r.getX() + 0.5f, r.getY(), r.getX() + 0.5f, r.getBottom(), 1.0f);
}

/* the segments: a b c d e f g as bits 0..6 */
static int segOf(juce::juce_wchar ch)
{
    switch (juce::CharacterFunctions::toUpperCase(ch)) {
    case '0': case 'O': case 'D': return 0x3F;
    case '1': case 'I': return 0x06;
    case '2': case 'Z': return 0x5B;
    case '3': return 0x4F;
    case '4': return 0x66;
    case '5': case 'S': return 0x6D;
    case '6': case 'G': return 0x7D;
    case '7': return 0x07;
    case '8': case 'B': return 0x7F;
    case '9': return 0x6F;
    case 'A': return 0x77;
    case 'C': return 0x39;
    case 'E': return 0x79;
    case 'F': return 0x71;
    case 'H': case 'X': return 0x76;
    case 'J': return 0x1E;
    case 'K': return 0x75;
    case 'L': return 0x38;
    case 'M': case 'N': return 0x37;
    case 'P': return 0x73;
    case 'Q': return 0x67;
    case 'R': return 0x50;
    case 'T': return 0x78;
    case 'U': case 'V': case 'W': return 0x3E;
    case 'Y': return 0x6E;
    case '-': return 0x40;
    case '_': return 0x08;
    case '=': return 0x48;
    default: return 0;
    }
}

void drawSeg7(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &text, int n, float level)
{
    using namespace juce;
    g.setColour(Colour(0xff0b0303));
    g.fillRoundedRectangle(r, 2.0f);
    g.setColour(Colours::black);
    g.drawRoundedRectangle(r, 2.0f, 1.2f);
    /* the characters, right-aligned as the Trigon's */
    std::vector<int> segs;
    std::vector<bool> dots;
    for (int i = 0; i < text.length(); i++) {
        auto c = text[i];
        if (c == '.' && !segs.empty()) {
            dots.back() = true;
            continue;
        }
        segs.push_back(segOf(c));
        dots.push_back(false);
    }
    while ((int)segs.size() < n) {
        segs.insert(segs.begin(), 0);
        dots.insert(dots.begin(), false);
    }
    while ((int)segs.size() > n) {
        segs.pop_back();
        dots.pop_back();
    }
    auto in = r.reduced(r.getHeight() * 0.16f, r.getHeight() * 0.14f);
    float cw = in.getWidth() / (float)n, h = in.getHeight(), w = jmin(cw * 0.72f, h * 0.55f), t = jmax(1.6f, h * 0.11f);
    /* (GELENKBUSFAHRER: the program number stays the Evolver's red, whatever the keys' light) */
    Colour on = col::theme >= 5 ? Colour(0xffff3b2e) : col::accent, off = col::theme >= 5 ? Colour(0xff2c0b0a) : col::accentOff;
    for (int i = 0; i < n; i++) {
        float x = in.getX() + cw * (float)i + (cw - w) * 0.5f, y = in.getY(), sk = h * 0.08f;
        auto seg = [&](int k) {
            /* each segment a slanted bar (the display leans a little) */
            Point<float> a, b;
            float m = y + h * 0.5f;
            switch (k) {
            case 0: a = {x + t * 0.6f, y}; b = {x + w - t * 0.6f, y}; break;
            case 1: a = {x + w, y + t * 0.6f}; b = {x + w, m - t * 0.5f}; break;
            case 2: a = {x + w, m + t * 0.5f}; b = {x + w, y + h - t * 0.6f}; break;
            case 3: a = {x + t * 0.6f, y + h}; b = {x + w - t * 0.6f, y + h}; break;
            case 4: a = {x, m + t * 0.5f}; b = {x, y + h - t * 0.6f}; break;
            case 5: a = {x, y + t * 0.6f}; b = {x, m - t * 0.5f}; break;
            default: a = {x + t * 0.6f, m}; b = {x + w - t * 0.6f, m}; break;
            }
            auto lean = [&](Point<float> p) { return Point<float>(p.x + sk * (1.0f - (p.y - y) / h), p.y); };
            return Line<float>(lean(a), lean(b));
        };
        for (int k = 0; k < 7; k++) {
            bool lit = (segs[(size_t)i] >> k) & 1;
            auto ln = seg(k);
            if (lit && level > 0.0f) {
                /* analogue: the light blooms in the smoked glass (wide and faint, then closer and brighter), the
                 * segment itself bright, its middle nearly white */
                Path sp;
                sp.startNewSubPath(ln.getStart());
                sp.lineTo(ln.getEnd());
                for (auto [w, a] : {std::pair<float, float>{3.4f, 0.05f}, {2.6f, 0.07f}, {1.9f, 0.13f}}) {
                    g.setColour(on.withAlpha(a * level));
                    g.strokePath(sp, PathStrokeType(t * w, PathStrokeType::curved, PathStrokeType::rounded));
                }
                g.setColour(on.withMultipliedAlpha(level));
                g.drawLine(ln, t);
                g.setColour(on.interpolatedWith(Colours::white, 0.6f).withAlpha(0.85f * level));
                g.drawLine(ln, t * 0.4f);
            } else {
                g.setColour(off);
                g.drawLine(ln, t);
            }
        }
        if (dots[(size_t)i]) {
            g.setColour(on.withMultipliedAlpha(level));
            g.fillEllipse(x + w + t * 0.6f, y + h - t * 0.6f, t * 1.2f, t * 1.2f);
        }
    }
    drawGlass(g, r.reduced(1.0f), 2.0f);
}

void drawTag(juce::Graphics &g, juce::Rectangle<float> r) { drawTag(g, r, col::legend, juce::RectanglePlacement::centred); }
void drawTag(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour c, juce::RectanglePlacement place)
{
    const juce::Image &tag = get().tag;
    if (tag.isNull())
        return;
    auto fit = place.appliedTo(tag.getBounds().toFloat(), r);
    g.setColour(c);
    g.drawImage(tag, fit, juce::RectanglePlacement::stretchToFit, true);
}

void drawGlass(juce::Graphics &g, juce::Rectangle<float> r, float rad)
{
    using namespace juce;
    Graphics::ScopedSaveState ss(g);
    Path clip;
    clip.addRoundedRectangle(r, rad);
    g.reduceClipRegion(clip);
    /* lighter at the top, the bezel's shadow along the bottom and down the left */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), 0.0f, r.getY(), Colours::transparentWhite, 0.0f, r.getY() + r.getHeight() * 0.4f, false));
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::transparentBlack, 0.0f, r.getBottom() - r.getHeight() * 0.25f, Colours::black.withAlpha(0.45f), 0.0f, r.getBottom(), false));
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.3f), r.getX(), 0.0f, Colours::transparentBlack, r.getX() + jmin(10.0f, r.getWidth() * 0.1f), 0.0f, false));
    g.fillRect(r);
    /* the lamp (up left) blurred in it: a broad soft patch, no edges, leaning as the light comes in */
    auto c = Point<float>(r.getX() + r.getWidth() * 0.3f, r.getY() + r.getHeight() * 0.3f);
    const float w = jmax(r.getWidth() * 0.55f, r.getHeight() * 1.4f);
    g.addTransform(AffineTransform::scale(1.0f, 0.42f, c.x, c.y).followedBy(AffineTransform::rotation(-0.45f, c.x, c.y)));
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.17f), c.x, c.y, Colours::transparentWhite, c.x + w * 0.5f, c.y, true));
    g.fillEllipse(Rectangle<float>(w, w).withCentre(c));
}

void drawSkinLight(juce::Graphics &g, juce::Rectangle<float> r, const std::vector<juce::Rectangle<float>> &keepOut)
{
    using namespace juce;
    /* the studio lamp to the left of the synth: its reflection a broad, soft brightening in the anodised metal, running
     * out across the plate (the brushing still shows through); the far corner in its own shade */
    auto c = Point<float>(r.getX() + r.getWidth() * 0.16f, r.getY() + r.getHeight() * 0.18f);
    ColourGradient lamp(Colour(0xffdcdcff).withAlpha(0.10f), c.x, c.y, Colour(0xffdcdcff).withAlpha(0.0f), c.x + r.getWidth() * 0.5f, c.y, true);
    lamp.addColour(0.35, Colour(0xffdcdcff).withAlpha(0.05f));
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(r.toNearestInt());
        g.addTransform(AffineTransform::scale(1.0f, 0.55f, c.x, c.y).followedBy(AffineTransform::rotation(0.18f, c.x, c.y)));
        g.setGradientFill(lamp);
        g.fillEllipse(Rectangle<float>(r.getWidth(), r.getWidth()).withCentre(c));
    }
    g.setGradientFill(ColourGradient(Colours::transparentBlack, r.getCentreX(), r.getCentreY(), Colours::black.withAlpha(0.22f), r.getRight(), r.getBottom(), true));
    g.fillRect(r);
    /* dust: fine motes on the plate, never on a control */
    Random rnd(9091);
    auto clear = [&](Point<float> p) {
        for (auto &k : keepOut)
            if (k.expanded(2.0f).contains(p)) return false;
        return true;
    };
    const int n = (int)(r.getWidth() * r.getHeight() / 3200.0f);
    for (int i = 0; i < n; i++) {
        float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + std::pow(rnd.nextFloat(), 0.7f) * r.getHeight();
        if (!clear({x, y})) continue;
        float sz = 0.5f + rnd.nextFloat() * rnd.nextFloat() * 1.4f;
        g.setColour(Colour(0xffd8d4c8).withAlpha(0.08f + rnd.nextFloat() * 0.16f));
        g.fillEllipse(x, y, sz, sz * (0.7f + 0.5f * rnd.nextFloat()));
    }
}
/* ------------------------------------------------------------------------------- the wear --- */
/* a knob's own life (cap: its cap's square; seed: its place): how much it is turned - most a little, a few a lot -
 * shows as the thumb's shine on its top, grime in the knurling, dust on the ones left alone, a fluff at its seat;
 * and each cap a hair lighter or darker than the next (no two moulded alike) */
void drawKnobWear(juce::Graphics &g, juce::Rectangle<float> cap, int seed)
{
    using namespace juce;
    Random rnd(seed * 7919 + 17);
    const Point<float> c = cap.getCentre();
    const float R = cap.getWidth() * 0.5f, rk = R * 0.80f, band = R * 0.18f;
    const float used = 0.05f + 0.95f * std::pow(rnd.nextFloat(), 1.6f), dusty = (1.0f - used) * (0.4f + 0.6f * rnd.nextFloat());
    {   /* its moulding: a shade of its own */
        float t = rnd.nextFloat() - 0.5f;
        g.setColour(t > 0 ? Colours::white.withAlpha(0.045f * t) : Colours::black.withAlpha(-0.12f * t));
        g.fillEllipse(Rectangle<float>(rk * 2.0f, rk * 2.0f).withCentre(c));
    }
    {   /* the thumb's shine on the top */
        auto p = c.getPointOnCircumference(rk * 0.42f, rnd.nextFloat() * 6.283f);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.09f * used), p.x, p.y, Colours::white.withAlpha(0.0f), p.x + rk * 0.7f, p.y, true));
        g.fillEllipse(Rectangle<float>(rk * 1.4f, rk * 1.4f).withCentre(p));
    }
    for (int i = 0, n = 1 + (int)(used * 5.0f); i < n; i++) {   /* skin left on it: faint smudges */
        auto p = c.getPointOnCircumference(rk * (0.2f + 0.6f * rnd.nextFloat()), rnd.nextFloat() * 6.283f);
        float w = rk * (0.25f + 0.3f * rnd.nextFloat());
        g.setGradientFill(ColourGradient(Colour(0xffb8b0a6).withAlpha(0.035f + 0.035f * rnd.nextFloat()), p.x, p.y, Colour(0xffb8b0a6).withAlpha(0.0f), p.x + w * 0.5f, p.y, true));
        g.fillEllipse(Rectangle<float>(w, w * 0.6f).withCentre(p));
    }
    for (int i = 0, n = (int)(10 + 26 * used + 26 * dusty); i < n; i++) {   /* grime in the knurling, dust on its edge */
        float a = rnd.nextFloat() * 6.283f, rr = rk + band * (0.05f + 0.9f * rnd.nextFloat());
        auto p = c.getPointOnCircumference(rr, a);
        bool dust = rnd.nextFloat() < 0.25f + 0.55f * dusty;
        g.setColour(dust ? Colour(0xffc4bfb4).withAlpha(0.14f + 0.22f * rnd.nextFloat()) : Colours::black.withAlpha(0.3f + 0.25f * used));
        float sz = 0.35f + rnd.nextFloat() * (dust ? 0.8f : 1.1f);
        g.fillEllipse(p.x - sz * 0.5f, p.y - sz * 0.5f, sz, sz);
    }
    if (dusty > 0.25f) {   /* a fine fluff caught at the top's edge */
        float a = rnd.nextFloat() * 6.283f;
        Path fl;
        fl.addCentredArc(c.x, c.y, rk * 1.01f, rk * 1.01f, 0.0f, a, a + 0.3f + 0.5f * rnd.nextFloat(), true);
        g.setColour(Colour(0xffc9c4b8).withAlpha(0.16f * dusty + 0.05f));
        g.strokePath(fl, PathStrokeType(0.5f));
    }
    if (used > 0.7f && rnd.nextFloat() < 0.5f) {   /* a hairline scuff on a busy one */
        auto p = c.getPointOnCircumference(rk * 0.5f * rnd.nextFloat(), rnd.nextFloat() * 6.283f);
        float ang = rnd.nextFloat() * 6.283f, len = rk * (0.2f + 0.3f * rnd.nextFloat());
        g.setColour(Colours::white.withAlpha(0.08f));
        g.drawLine(p.x, p.y, p.x + std::cos(ang) * len, p.y + std::sin(ang) * len, 0.45f);
    }
}

/* a key's: its rubber worn smooth in the middle (a faint shine), grime at its foot, now and then a scuff */
void drawButtonWear(juce::Graphics &g, juce::Rectangle<float> face, int seed)
{
    using namespace juce;
    Random rnd(seed * 104729 + 5);
    const float used = 0.1f + 0.9f * std::pow(rnd.nextFloat(), 1.5f);
    Graphics::ScopedSaveState st(g);
    Path pill;
    pill.addRoundedRectangle(face, face.getHeight() * 0.5f);
    g.reduceClipRegion(pill);
    auto c = face.getCentre().translated((rnd.nextFloat() - 0.5f) * face.getWidth() * 0.3f, (rnd.nextFloat() - 0.4f) * face.getHeight() * 0.2f);
    float rr = face.getWidth() * (0.25f + 0.15f * rnd.nextFloat());
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.10f * used), c.x, c.y, Colours::white.withAlpha(0.0f), c.x + rr, c.y, true));
    g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 1.2f).withCentre(c));
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.0f), 0.0f, face.getBottom() - face.getHeight() * 0.35f, Colours::black.withAlpha(0.16f * used), 0.0f, face.getBottom(), false));
    g.fillRect(face.withTop(face.getBottom() - face.getHeight() * 0.35f));
    for (int i = 0, n = 3 + (int)(6.0f * (1.0f - used)); i < n; i++) {   /* dust in its seam */
        float x = face.getX() + face.getWidth() * rnd.nextFloat(), y = rnd.nextFloat() < 0.5f ? face.getY() + 0.8f : face.getBottom() - 0.8f;
        g.setColour(Colour(0xffc4bfb4).withAlpha(0.12f + 0.15f * rnd.nextFloat()));
        g.fillEllipse(x, y - 0.4f, 0.7f, 0.7f);
    }
    if (rnd.nextFloat() < 0.3f * used + 0.08f) {
        float x = face.getX() + face.getWidth() * (0.2f + 0.6f * rnd.nextFloat()), y = face.getY() + face.getHeight() * (0.3f + 0.4f * rnd.nextFloat());
        float len = 2.0f + rnd.nextFloat() * 4.0f, ang = (rnd.nextFloat() - 0.5f) * 1.2f;
        g.setColour(Colours::white.withAlpha(0.12f));
        g.drawLine(x, y, x + std::cos(ang) * len, y + std::sin(ang) * len, 0.5f);
    }
}

/* ---------------------------------------------------------------------------- the autograph --- */
/* "Error Kit", signed on the panel long ago with a silver paint marker - the maker's own hand: most of it rubbed away
 * by hands, gigs and cases; you find it only when you look. Worn: a wiped band where palms rest across it, the
 * lacquer's grain showing through, the thin ends of the strokes gone */
void drawAutograph(juce::Graphics &g, juce::Rectangle<float> area, float angle, float sc)
{
    using namespace juce;
    const Image &hand = get().autograph;
    if (!hand.isValid())
        return;
    const float W = area.getWidth(), H = area.getHeight();
    const int iw = jmax(1, (int)std::ceil(W * sc)), ih = jmax(1, (int)std::ceil(H * sc));
    Image ink = swtd::picture(Image::ARGB, iw, ih, true);
    {
        Graphics ig(ink);
        ig.setColour(Colour(0xffdfe2ea));
        /* (a marker's line, fuller than the pen it was written with) */
        const float o = 0.55f * sc;
        for (auto d : { Point<float>(0, 0), Point<float>(o, 0), Point<float>(-o, 0), Point<float>(0, o), Point<float>(0, -o) })
            ig.drawImage(hand, Rectangle<float>(d.x, d.y, (float)iw, (float)ih), RectanglePlacement::stretchToFit, true);
    }
    {   /* the wear: per pixel, the ink kept where the noise allows */
        Image::BitmapData bd(ink, Image::BitmapData::readWrite);
        auto hash = [](int x, int y, int s) { uint32_t h = (uint32_t)(x * 374761393 + y * 668265263 + s * 2147483647); h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f; };
        auto smoothstep = [](float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); };
        auto vnoise = [&](float x, float y, int s) {
            int xi = (int)std::floor(x), yi = (int)std::floor(y);
            float fx = x - (float)xi, fy = y - (float)yi;
            fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
            float a = hash(xi, yi, s), bb = hash(xi + 1, yi, s), c = hash(xi, yi + 1, s), d = hash(xi + 1, yi + 1, s);
            return (a + (bb - a) * fx) + ((c + (d - c) * fx) - (a + (bb - a) * fx)) * fy;
        };
        for (int y = 0; y < bd.height; y++)
            for (int x = 0; x < bd.width; x++) {
                auto c = bd.getPixelColour(x, y);
                if (c.getAlpha() == 0) continue;
                float u = (float)x / sc, v = (float)y / sc;
                float blot = 0.55f * vnoise(u / 9.0f, v / 9.0f, 3) + 0.3f * vnoise(u / 3.5f, v / 3.5f, 7) + 0.15f * vnoise(u / 1.2f, v / 1.2f, 11);
                /* the palm's band: across the middle, a little slanted */
                float band = std::exp(-std::pow((u / W - 0.55f - (v / H - 0.5f) * 0.35f) / 0.16f, 2.0f));
                float keep = smoothstep(0.27f + 0.22f * band, 0.52f + 0.2f * band, blot);
                float grain = 0.75f + 0.25f * hash(x, y, 19);
                bd.setPixelColour(x, y, c.withMultipliedAlpha(keep * grain * 0.46f));
            }
    }
    Graphics::ScopedSaveState ss(g);
    g.addTransform(AffineTransform::rotation(angle, area.getCentreX(), area.getCentreY()));
    g.drawImage(ink, area);
}

} // namespace rvui

