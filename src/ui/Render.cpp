/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
/* The panel's light and the things on it, drawn at the screen's own pixel density (SUPER GEMEIN's way, on the Rev2's
 * black steel): the lamp's fall-off and its broken reflection in the satin black, a few years of use (gentle), the
 * knobs and the buttons rendered pixel by pixel as the solid black plastic they are. The lamp: above, to the left. */
#include "Render.h"
#include <cmath>
#include <map>
#include <atomic>
#include <functional>
#include <thread>
#include <vector>
#include "../../common/SwtdPicture.h"

namespace rvart {
namespace {
/* the lamp: up and to the left (unit vector in the panel's plane, y down) */
float LX = -0.62f, LY = -0.78f;                              /* (set by setLight: the lamp's way across the panel) */
const float VIEW_TAN = 0.36f;                                 /* (the view: 20 degrees from straight down, from in front) */
struct V3 { float x, y, z; };
inline V3 nrm(V3 v) { float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); return { v.x / l, v.y / l, v.z / l }; }
inline float dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float hash2(int x, int y, int s)
{
    juce::uint32 h = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u + (juce::uint32)s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}
V3 LAMP = nrm({ LX * 0.62f, LY * 0.62f, 0.78f });
V3 FILL = nrm({ 0.55f, 0.35f, 0.75f });                       /* (the room: dim, from the other side and in front) */
V3 LAMPS[5];                                                  /* (the lamp a broad box: a few directions round it) */
float HARD = 0.55f;                                           /* (0: a big soft box, 1: a small hard lamp) */
const V3 EYE = nrm({ 0.0f, VIEW_TAN, 1.0f });

/* a surface's light, per colour channel: n its normal, alb (linear), ks/shin its gloss */
V3 shade(V3 n, V3 alb, float ks, float shin, float env)
{
    float diff = std::max(0.0f, dot3(n, LAMP)) * 1.0f + std::max(0.0f, dot3(n, FILL)) * 0.24f;
    float amb = 0.13f + 0.10f * n.z;
    V3 h = nrm({ LAMP.x + EYE.x, LAMP.y + EYE.y, LAMP.z + EYE.z });
    float sp = std::pow(std::max(0.0f, dot3(n, h)), shin) * ks * (shin + 8.0f) / 40.0f;
    V3 h2 = nrm({ FILL.x + EYE.x, FILL.y + EYE.y, FILL.z + EYE.z });
    sp += std::pow(std::max(0.0f, dot3(n, h2)), shin * 0.6f) * ks * 0.10f;
    float nv = std::max(0.0f, dot3(n, EYE));
    float fr = (0.04f + 0.96f * std::pow(1.0f - nv, 5.0f)) * env;
    float k = amb + diff;
    return { alb.x * k + sp + fr, alb.y * k + sp + fr, alb.z * k + sp * 1.02f + fr * 1.04f };
}
inline juce::uint8 toSrgb(float v)
{
    v = juce::jlimit(0.0f, 1.0f, v);
    v = v <= 0.0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f;
    return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(v * 255.0f));
}
/* the plastics: the upper layer's warm white, the lower layer's cyan, the dark grey, the black */
V3 albedo(Tone t, float var)
{
    switch (t) {
    case WHITE: return { 0.80f * var, 0.78f * var, 0.72f * var };
    case CYAN:  return { 0.010f * var, 0.40f * var, 0.52f * var };
    case DARK:  return { 0.040f * var, 0.041f * var, 0.044f * var };
    case IVORY: return { 0.36f * var, 0.33f * var, 0.27f * var };   /* (an aged, greyed ivory: calm, not glaring) */
    case KHAKI: return { 0.19f * var, 0.135f * var, 0.075f * var };
    default:    return { 0.009f * var, 0.009f * var, 0.010f * var };
    }
}

/* the knob as a height field (pixels, centred on its axis) */
struct KnobShape {
    float R, H, ribs, ribDepth, turn, dish, rTop, rShoulder;
    float skirt = 0.0f, rBody = 1.0f;          /* (the Rev2's: a polished chrome skirt round the foot, skirt its height
                                                  (of H), the black body rBody of R above it) */
    float body(float r, float th, float Rk, float *rib) const
    {
        float s = 0.5f + 0.5f * std::cos(ribs * (th - turn));
        s = s * s * (3.0f - 2.0f * s);
        if (rib) *rib = s;
        float Rw = Rk * (1.0f - ribDepth * (1.0f - s)), Rs = Rw * rShoulder, Rt = Rk * rTop;
        const float side = 0.86f;
        if (r >= Rw) return 0.0f;
        if (r >= Rs) return H * side * (Rw - r) / (Rw - Rs);
        if (r >= Rt) {
            float t = (r - Rt) / juce::jmax(0.001f, Rs - Rt);
            return H * (side + (1.0f - side) * std::sqrt(juce::jmax(0.0f, 1.0f - t * t)));
        }
        float q = r / Rt;
        return H - dish * H * (1.0f - q * q);
    }
    bool cap = false;                          /* (the Rev2's: a tall fluted black body, a turned aluminium cap in its top) */
    float height(float x, float y, float *rib = nullptr, int *zone = nullptr) const
    {
        float r2 = x * x + y * y;
        if (zone) *zone = 0;
        if (r2 >= R * R) return 0.0f;
        float r = std::sqrt(r2), th = std::atan2(y, x);
        if (cap) {
            /* the flutes: broad rounded ribs, narrow grooves between them */
            float s = 0.5f + 0.5f * std::cos(ribs * (th - turn));
            s = std::sqrt(s);
            if (rib) *rib = s;
            float Rw = R * (1.0f - ribDepth * (1.0f - s)), Rs = R * rShoulder, Rt = R * rTop;
            const float side = 0.95f;
            if (r >= Rw) return 0.0f;
            if (r >= Rs) return H * side * juce::jmin(1.0f, (Rw - r) / (R * 0.02f));     /* (the black body: its wall, its rim) */
            if (zone) *zone = r >= Rt ? 3 : 2;                                           /* (the cap's chamfer, its face) */
            if (r >= Rt) return H * (1.0f - (1.0f - side) * (r - Rt) / (Rs - Rt));
            return H;
        }
        if (skirt <= 0.0f) return body(r, th, R, rib);
        float b = body(r, th, R * rBody, rib);
        /* the skirt: flat on top, its outer edge rounded down to the panel */
        float t = (r - R * rBody * 0.9f) / (R - R * rBody * 0.9f), z = 0.0f;
        if (t > 0.0f) {
            float e = juce::jmax(0.0f, (t - 0.45f) / 0.55f);
            z = skirt * H * std::sqrt(juce::jmax(0.0f, 1.0f - e * e));
        } else
            z = skirt * H;
        if (z >= b) {
            if (zone) *zone = 2;
            if (rib) *rib = 0.0f;
            return z;
        }
        return b;
    }
};
/* polished chrome, turned on a lathe: the room mirrored in it (bright overhead, a softbox up to the lamp's side, a
 * dark band at the horizon, the panel's black below), the lamp a hard highlight and, along the turning marks, a
 * streak drawn round the ring. (ax, ay): the way out from the axis */
/* the softbox up towards the lamp as a smooth surface with normal n mirrors it: 0..1 */
float softbox(V3 n)
{
    auto ss = [](float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); };
    float ne = dot3(n, EYE);
    V3 rf = nrm({ 2.0f * ne * n.x - EYE.x, 2.0f * ne * n.y - EYE.y, 2.0f * ne * n.z - EYE.z });
    float bx = rf.x - LAMP.x * 0.9f, by = rf.y - LAMP.y * 0.9f;
    return (1.0f - ss(0.16f, 0.30f, std::fabs(bx))) * (1.0f - ss(0.10f, 0.22f, std::fabs(by))) * ss(0.3f, 0.5f, rf.z);
}
V3 chrome(V3 n, float ax, float ay)
{
    auto ss = [](float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); };
    auto refl = [](V3 m) { float ne = dot3(m, EYE); return nrm({ 2.0f * ne * m.x - EYE.x, 2.0f * ne * m.y - EYE.y, 2.0f * ne * m.z - EYE.z }); };
    V3 rf = refl(n);
    float sky = 0.08f + 0.50f * ss(0.25f, 0.85f, rf.z) + 0.14f * ss(0.0f, 0.6f, -rf.y * 0.8f + rf.z * 0.2f);
    float band = 1.0f - 0.95f * (ss(-0.05f, 0.15f, rf.z) * (1.0f - ss(0.15f, 0.32f, rf.z)));
    /* the softbox: a bright rectangle up towards the lamp, soft at its edges */
    float bx = rf.x - LAMP.x * 0.9f, by = rf.y - LAMP.y * 0.9f;
    float box = (1.0f - ss(0.16f, 0.24f, std::fabs(bx))) * (1.0f - ss(0.10f, 0.17f, std::fabs(by))) * ss(0.3f, 0.5f, rf.z);
    float lamp = std::pow(std::max(0.0f, dot3(rf, LAMP)), 140.0f) * 2.6f + std::pow(std::max(0.0f, dot3(rf, LAMP)), 14.0f) * 0.22f;
    /* the turning marks: the highlight drawn out round the ring (the normal's part along the ring blurred away) */
    float tx = -ay, ty = ax, tn = n.x * tx + n.y * ty;
    V3 nr = nrm({ n.x - tn * tx, n.y - tn * ty, n.z });
    float aniso = std::pow(std::max(0.0f, dot3(refl(nr), LAMP)), 26.0f) * 0.45f;
    float v = sky * band * 0.8f + box * 1.15f + lamp * 1.2f + aniso;
    return { v * 0.95f, v * 0.965f, v * 1.0f };
}

/* plain pointers, freed with the last window (never function statics: the host may unload the DLL under its loader lock) */
struct Store {
    std::map<juce::int64, juce::Image> knobs, buttons;
};
Store *store = nullptr;
Store &get() { if (store == nullptr) store = new Store(); return *store; }

} // namespace

void releaseRendered() { delete store; store = nullptr; }

/* ------------------------------------------------------------------------------------ the light --- */
static Light current;
static V3 lightVec(float u, float v)
{
    float m = juce::jmin(1.0f, std::hypot(u, v));
    return nrm({ u, v, 1.25f - 0.9f * m });
}
void setLight(const Light &l)
{
    current = l;
    V3 L = lightVec(l.u, l.v);
    float h = std::hypot(L.x, L.y);
    if (h > 1e-3f) { LX = L.x / h; LY = L.y / h; } else { LX = 0.0f; LY = -1.0f; }
    LAMP = L;
    FILL = nrm({ -LX * 0.55f, -LY * 0.45f + 0.2f, 0.8f });
    HARD = juce::jlimit(0.0f, 1.0f, l.hard);
    const float s = 0.025f + 0.2f * (1.0f - HARD);
    LAMPS[0] = L;
    LAMPS[1] = nrm({ L.x + s, L.y, L.z }); LAMPS[2] = nrm({ L.x - s, L.y, L.z });
    LAMPS[3] = nrm({ L.x, L.y + s, L.z }); LAMPS[4] = nrm({ L.x, L.y - s, L.z });
}
const Light &light() { return current; }
void lightVector(float &x, float &y, float &z) { x = LAMP.x; y = LAMP.y; z = LAMP.z; }
Light scene(int i)
{
    Light l;
    l.scene = i;
    switch (i) {
    case 1: l.u = -0.92f; l.v = -0.12f; l.warm = -0.55f; l.hard = 0.25f; l.room = 1.0f; l.vignette = 0.06f; break;   /* DAYLIGHT */
    case 2: l.u = 0.86f; l.v = -0.38f; l.warm = 0.8f; l.hard = 0.7f; l.room = 0.74f; l.vignette = 0.35f; break;      /* EVENING */
    case 3: l.u = 0.0f; l.v = 0.62f; l.warm = -0.08f; l.hard = 0.92f; l.room = 0.86f; l.vignette = 0.22f; break;     /* STAGE */
    case 4: l.u = -0.22f; l.v = -0.5f; l.warm = 0.35f; l.hard = 0.55f; l.room = 0.3f; l.vignette = 0.45f; break;     /* NIGHT */
    default: break;                                                                                                 /* STUDIO */
    }
    return l;
}
const char *sceneName(int i)
{
    static const char *const N[5] = { "STUDIO", "DAYLIGHT", "EVENING", "STAGE", "NIGHT" };
    return N[juce::jlimit(0, 4, i)];
}
namespace { struct LightInit { LightInit() { setLight(Light()); } } lightInit; }
static std::atomic<bool> hqMode{ true };
void setHQ(bool hq) { hqMode.store(hq); }
bool isHQ() { return hqMode.load(); }

void lampFalloff(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    /* the lamp's side of the sheet brighter, the far side in its own shade (stronger the lower and harder the lamp) */
    const float m = jmin(1.0f, std::hypot(current.u, current.v));
    auto near = Point<float>(r.getCentreX() + LX * r.getWidth() * 0.45f * m, r.getCentreY() + LY * r.getHeight() * 0.6f * m);
    auto far = Point<float>(r.getCentreX() - LX * r.getWidth() * 0.55f, r.getCentreY() - LY * r.getHeight() * 0.65f);
    const float k = 0.55f + 0.6f * m * (0.5f + 0.5f * HARD);
    ColourGradient fall(Colours::white.withAlpha(0.025f * k), near.x, near.y, Colours::black.withAlpha(0.30f * k), far.x, far.y, true);
    fall.addColour(0.45, Colours::transparentWhite);
    g.setGradientFill(fall);
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::transparentBlack, 0, r.getBottom() - 120.0f, Colours::black.withAlpha(0.18f), 0, r.getBottom(), false));
    g.fillRect(r.withTop(r.getBottom() - 120.0f));
}

void lampReflection(juce::Graphics &g, juce::Rectangle<float> r, float px)
{
    using namespace juce;
    /* a long streak where the lamp would show in a smooth sheet (on the lamp's side; a hard lamp a smaller, brighter
     * streak, a soft box a broad faint one): only the coat's crowns catch it, so it shows in broken patches */
    Random rnd(5150);
    const float m = jmin(1.0f, std::hypot(current.u, current.v));
    auto c = Point<float>(r.getCentreX() + LX * r.getWidth() * 0.26f * (0.4f + m), r.getCentreY() + LY * r.getHeight() * 0.36f * (0.4f + m));
    const float soft = 1.0f - HARD;
    const float len = r.getWidth() * (0.16f + 0.18f * soft), wid = r.getHeight() * (0.06f + 0.08f * soft);
    const float ang = std::atan2(LY, LX) + 1.5708f + 0.25f;
    const float bright = 0.75f + 0.6f * HARD;
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    g.addTransform(AffineTransform::rotation(ang, c.x, c.y));
    /* (matte powder coat: the lamp a broad soft brightening that runs out across the sheet, the coat showing through;
     *  no glints) */
    ignoreUnused(px, rnd, wid);
    g.addTransform(AffineTransform::scale(1.0f, 0.42f, c.x, c.y));
    ColourGradient base(Colours::white.withAlpha(0.07f * bright), c.x, c.y, Colours::transparentWhite, c.x + len * 1.3f, c.y, true);
    base.addColour(0.4, Colours::white.withAlpha(0.03f * bright));
    g.setGradientFill(base);
    g.fillEllipse(Rectangle<float>(len * 2.6f, len * 2.6f).withCentre(c));
}

void panelEdge(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    /* the folded steel edge: the top catches the lamp, the bottom in shadow, the sides in between */
    for (int i = 0; i < 5; i++) {
        float a = 0.2f - 0.04f * (float)i;
        auto e = r.reduced((float)i + 0.5f);
        g.setColour(Colour(0xffdedcd6).withAlpha(a));
        g.drawLine(e.getX(), e.getY(), e.getRight(), e.getY(), 1.0f);
        g.drawLine(e.getX(), e.getY(), e.getX(), e.getBottom(), 1.0f);
        g.setColour(Colours::black.withAlpha(jmin(1.0f, a * 2.6f)));
        g.drawLine(e.getX(), e.getBottom(), e.getRight(), e.getBottom(), 1.0f);
        g.drawLine(e.getRight(), e.getY(), e.getRight(), e.getBottom(), 1.0f);
    }
}

void wear(juce::Graphics &g, juce::Rectangle<float> r, float px, const std::vector<juce::Point<float>> &played,
          const std::vector<juce::Rectangle<float>> &keepOut, const std::vector<juce::Rectangle<float>> &knobs)
{
    /* A few years of careful use on the black: gentle, a looked-after instrument. The satin rubbed a hair glossier round
     * the knobs played most, a few hazy finger marks where the hands rest, fine hairline scratches that only show where
     * the light catches them, a little dust in the corners. Never on a control (keepOut). */
    using namespace juce;
    Random rnd(4242);
    auto P = [&](float mx, float my) { return Point<float>(r.getX() + mx * r.getWidth(), r.getY() + my * r.getHeight()); };
    auto clear = [&](Point<float> p, float rr) {
        for (auto &k : keepOut) if (k.expanded(rr).contains(p)) return false;
        for (auto &k : knobs) if (p.getDistanceFrom(k.getCentre()) < k.getWidth() * 0.53f + rr) return false;
        return true;
    };
    /* a mote: grey fluff, lit on the lamp's side, a hair of shadow on the other */
    auto mote = [&](Point<float> c, float s, float a) {
        Point<float> l(LX, LY);
        g.setColour(Colours::black.withAlpha(0.35f * a));
        g.fillEllipse(Rectangle<float>(s * 1.1f, s).withCentre(c - l * (s * 0.45f)));
        g.setColour(Colour(0xffc8c4ba).withAlpha(a));
        g.fillEllipse(Rectangle<float>(s, s * (0.6f + 0.6f * rnd.nextFloat())).withCentre(c));
        if (s > px * 1.3f) {
            g.setColour(Colours::white.withAlpha(0.5f * a));
            g.fillEllipse(Rectangle<float>(s * 0.4f, s * 0.4f).withCentre(c + l * (s * 0.22f)));
        }
    };
    /* a fibre: a fine hair of lint, lying in loose curves, its ends thinning out */
    auto fibre = [&](Point<float> a, float len, float alpha) {
        Path f;
        f.startNewSubPath(a);
        float ang = rnd.nextFloat() * 6.283f, bend = (rnd.nextFloat() - 0.5f) * 2.4f;
        auto q = a;
        int segs = 3 + rnd.nextInt(3);
        for (int k = 0; k < segs; k++) {
            ang += bend / (float)segs + (rnd.nextFloat() - 0.5f) * 0.9f;
            auto c1 = q + Point<float>(std::cos(ang), std::sin(ang)) * (len / (float)segs * 0.5f);
            ang += (rnd.nextFloat() - 0.5f) * 0.6f;
            q = c1 + Point<float>(std::cos(ang), std::sin(ang)) * (len / (float)segs * 0.5f);
            f.quadraticTo(c1, q);
        }
        Point<float> l(LX, LY);
        g.setColour(Colours::black.withAlpha(0.3f * alpha));
        g.strokePath(f, PathStrokeType(px * 0.9f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation(-l * px * 0.7f));
        g.setColour(Colour(0xffd2cdc2).withAlpha(alpha));
        g.strokePath(f, PathStrokeType(px * (0.55f + 0.35f * rnd.nextFloat()), PathStrokeType::curved, PathStrokeType::rounded));
    };
    /* round the knobs played most: the satin a hair glossier in a ring (the knob covers its middle) */
    for (auto c : played) {
        float rr = 24.0f + rnd.nextFloat() * 6.0f;
        ColourGradient cg(Colours::white.withAlpha(0.0f), c.x, c.y, Colours::white.withAlpha(0.0f), c.x + rr * 1.3f, c.y, true);
        cg.addColour(0.74, Colours::white.withAlpha(0.022f + 0.014f * rnd.nextFloat()));
        g.setGradientFill(cg);
        g.fillEllipse(Rectangle<float>(rr * 2.6f, rr * 2.6f).withCentre(c));
    }
    /* hazy finger marks where the hands rest: a faint grey sheen, a print's arcs barely there */
    for (int i = 0; i < 11; i++) {
        Point<float> c;
        int tries = 0;
        do c = P(0.04f + 0.92f * rnd.nextFloat(), 0.12f + 0.82f * rnd.nextFloat());
        while (!clear(c, 20.0f) && ++tries < 60);
        if (tries >= 60) continue;
        float w = 14.0f + rnd.nextFloat() * 16.0f, h = w * (0.65f + 0.3f * rnd.nextFloat());
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(rnd.nextFloat() * 3.14f, c.x, c.y));
        g.setGradientFill(ColourGradient(Colour(0xffb8b4aa).withAlpha(0.04f + 0.025f * rnd.nextFloat()), c.x, c.y, Colour(0xffb8b4aa).withAlpha(0.0f), c.x + w * 0.5f, c.y, true));
        g.fillEllipse(c.x - w * 0.5f, c.y - h * 0.5f, w, h);
        for (int k = 0; k < 8; k++) {
            float rr = h * (0.12f + 0.045f * (float)k);
            Path arc;
            arc.addCentredArc(c.x, c.y + h * 0.15f, rr * 1.25f, rr, 0.0f, -1.3f, 1.3f, true);
            g.setColour(Colours::white.withAlpha(0.02f));
            g.strokePath(arc, PathStrokeType(px * 0.8f));
        }
    }
    /* fine hairline scratches: most are lost in the black, a few catch the lamp */
    for (int i = 0; i < 150; i++) {
        auto a = P(rnd.nextFloat(), rnd.nextFloat());
        float len = rnd.nextFloat() < 0.85f ? 4.0f + rnd.nextFloat() * 18.0f : 26.0f + rnd.nextFloat() * 60.0f;
        if (!clear(a, 3.0f)) continue;
        float ang = rnd.nextFloat() < 0.6f ? -0.3f + rnd.nextFloat() * 0.6f : rnd.nextFloat() * 3.14f;
        auto b = a + Point<float>(std::cos(ang), std::sin(ang)) * len;
        Path p;
        p.startNewSubPath(a);
        p.quadraticTo((a + b) * 0.5f + Point<float>(rnd.nextFloat() - 0.5f, rnd.nextFloat() - 0.5f) * len * 0.15f, b);
        /* (how much it catches the light: its angle to the lamp) */
        float catchL = std::pow(std::fabs(std::sin(ang - std::atan2(LY, LX))), 3.0f);
        g.setColour(Colours::white.withAlpha((0.025f + 0.07f * catchL) * (len > 40.0f ? 0.6f : 1.0f)));
        g.strokePath(p, PathStrokeType(px * (0.7f + rnd.nextFloat() * 0.4f), PathStrokeType::curved, PathStrokeType::rounded));
    }
    /* one longer scratch near the lower right corner, a gig's souvenir, faint */
    {
        auto a = P(0.80f, 0.955f), b = a + Point<float>(52.0f, -7.0f);
        Path p;
        p.startNewSubPath(a);
        p.cubicTo(a + Point<float>(16, -5), b + Point<float>(-18, 3), b);
        g.setColour(Colour(0xff8c8a84).withAlpha(0.22f));
        g.strokePath(p, PathStrokeType(px * 1.0f));
    }
    /* two small chips at the edges, bare steel */
    for (int i = 0; i < 4; i++) {
        float t = 0.1f + 0.8f * rnd.nextFloat();
        int side = rnd.nextInt(2);
        Point<float> c = side == 0 ? P(t, 1.0f) : P(1.0f, t);
        if (side == 0) c.y -= rnd.nextFloat() * 2.0f; else c.x -= rnd.nextFloat() * 2.0f;
        if (i >= 2) continue;
        Path chip;
        int n = 7 + rnd.nextInt(4);
        float s = 0.8f + rnd.nextFloat() * 1.6f;
        for (int k = 0; k < n; k++) {
            float ang = (float)k / (float)n * 6.283f;
            auto q = c + Point<float>(std::cos(ang), std::sin(ang)) * s * (0.45f + rnd.nextFloat() * 0.7f);
            if (k) chip.lineTo(q); else chip.startNewSubPath(q);
        }
        chip.closeSubPath();
        g.setGradientFill(ColourGradient(Colour(0xff9a9b98), c.x - s, c.y - s, Colour(0xff4a4b49), c.x + s, c.y + s, false));
        g.fillPath(chip);
    }
    /* dust: grey specks all over the plate, thicker along the edges and in the corners, some catching the lamp */
    const int n = (int)(r.getWidth() * r.getHeight() * 0.0009f);
    for (int i = 0; i < n; i++) {
        float u = rnd.nextFloat(), v = rnd.nextFloat();
        if (rnd.nextFloat() < 0.5f) {
            int e = rnd.nextInt(4);
            if (e == 0) u = rnd.nextFloat() * rnd.nextFloat() * 0.05f;
            else if (e == 1) u = 1.0f - rnd.nextFloat() * rnd.nextFloat() * 0.05f;
            else if (e == 2) v = 1.0f - rnd.nextFloat() * rnd.nextFloat() * 0.07f;
            else v = rnd.nextFloat() * rnd.nextFloat() * 0.04f;
        }
        auto c = P(u, v);
        if (!clear(c, 1.0f)) continue;
        float big = rnd.nextFloat();
        float s = std::max(px * 0.9f, 0.35f + 1.0f * big * big + (big > 0.96f ? 1.2f : 0.0f));
        mote(c, s, 0.16f + 0.34f * rnd.nextFloat());
    }
    /* lint: fine hairs lying about, more of them near the edges */
    for (int i = 0; i < 120; i++) {
        float u = rnd.nextFloat(), v = rnd.nextFloat();
        if (rnd.nextFloat() < 0.45f) { if (rnd.nextBool()) v = rnd.nextBool() ? rnd.nextFloat() * 0.05f : 1.0f - rnd.nextFloat() * 0.07f;
                                       else u = rnd.nextBool() ? rnd.nextFloat() * 0.05f : 1.0f - rnd.nextFloat() * 0.05f; }
        auto a = P(u, v);
        float len = rnd.nextFloat() < 0.85f ? 4.0f + rnd.nextFloat() * 10.0f : 16.0f + rnd.nextFloat() * 16.0f;
        if (!clear(a, len * 0.6f)) continue;
        fibre(a, len, 0.26f + 0.30f * rnd.nextFloat());
    }
}

/* ---------------------------------------------------------------------------------- the knobs --- */
/* ------------------------------------------------------------------- the things handled every day --- */
namespace {
float vnoise(float x, float y, int s)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - (float)xi, fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx); fy = fy * fy * (3.0f - 2.0f * fy);
    float a = hash2(xi, yi, s), b = hash2(xi + 1, yi, s), c = hash2(xi, yi + 1, s), d = hash2(xi + 1, yi + 1, s);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
float fbm(float x, float y, int s)
{
    return 0.5f * vnoise(x, y, s) + 0.27f * vnoise(x * 2.03f, y * 2.03f, s + 101) + 0.14f * vnoise(x * 4.1f, y * 4.1f, s + 202)
           + 0.09f * vnoise(x * 8.3f, y * 8.3f, s + 303);
}
inline float ux0(float v, float R) { return v / R; }
inline float sstep(float a, float b, float x) { float t = juce::jlimit(0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
/* a fingertip's grease (u, v in its own frame, -1..1): ridges in a loop, smeared, faded to its edge */
float printAt(float u, float v, int seed)
{
    float r = std::sqrt(u * u + v * v * 0.75f);
    if (r >= 1.0f) return 0.0f;
    float wu = u + 0.35f * (fbm(u * 1.3f + 7.0f, v * 1.3f, seed) - 0.5f), wv = v + 0.35f * (fbm(u * 1.3f, v * 1.3f + 4.0f, seed + 5) - 0.5f);
    float cu = wu * 1.25f, cv = (wv + 0.35f) * 0.85f;
    float loop = std::sqrt(cu * cu + cv * cv) + 0.22f * cv * std::fabs(cu) - 0.12f * cu;
    float ridge = 0.5f + 0.5f * std::sin(loop * 7.0f * 6.2832f);
    float smear = sstep(0.2f, 0.75f, fbm(u * 0.9f + 3.0f, v * 3.5f, seed + 13));
    return (1.0f - sstep(0.4f, 1.0f, r)) * (0.45f * smear + 0.55f * ridge) * (0.5f + 0.5f * smear);
}
/* rows on all the cores (each row its own: the picture the same however many there are) */
void rows(int H, const std::function<void(int)> &row)
{
    std::atomic<int> next{ 0 };
    auto work = [&] { for (int y; (y = next.fetch_add(2)) < H;) for (int yy = y; yy < std::min(H, y + 2); yy++) row(yy); };
    unsigned n = juce::jlimit(1u, 12u, std::thread::hardware_concurrency());
    std::vector<std::thread> pool;
    for (unsigned i = 1; i < n; i++) pool.emplace_back(work);
    work();
    for (auto &t : pool) t.join();
}
/* the panel under a solid (heights h(x, y)): how much of the lamp it sees, and how close the solid stands */
template <typename HF> float panelShade(HF &&h, float x, float y, float Hmax, float reach, int nl)
{
    float lit = 0.0f;
    for (int li = 0; li < nl; li++) {
        const V3 &L = LAMPS[li];
        bool hit = false;
        const float k = 1.0f / L.z, step = Hmax / 9.0f;
        for (float z = step * 0.5f; z <= Hmax; z += step)
            if (h(x + L.x * k * z, y + L.y * k * z) > z) { hit = true; break; }
        lit += hit ? 0.0f : 1.0f / (float)nl;
    }
    /* the contact: the dark seam right round its foot, fading over a short reach */
    float near = 0.0f;
    for (int i = 0; i < 8; i++) {
        float a = (float)i * 0.785f;
        if (h(x + std::cos(a) * reach, y + std::sin(a) * reach) > 0.0f) near += 0.125f;
        if (h(x + std::cos(a) * reach * 0.4f, y + std::sin(a) * reach * 0.4f) > 0.0f) near += 0.125f;
    }
    return (1.0f - lit) * 0.60f + juce::jmin(1.0f, near) * 0.45f;
}
inline juce::PixelARGB px4(V3 c, float a, float sh)   /* (the solid over its shadow, premultiplied) */
{
    auto cl = [](float v) { return juce::jlimit(0.0f, 1.0f, v); };
    a = cl(a); sh = cl(sh);
    float A = a + sh * (1.0f - a);
    if (A <= 0.0f) return juce::PixelARGB(0, 0, 0, 0);
    /* the shadow: the black steel's own black */
    float r = c.x * a + 0.004f * sh * (1.0f - a), g = c.y * a + 0.004f * sh * (1.0f - a), b = c.z * a + 0.005f * sh * (1.0f - a);
    auto s8 = [](float v) { return toSrgb(v); };
    float k = 1.0f / A;
    return juce::PixelARGB((juce::uint8)std::lround(A * 255.0f), (juce::uint8)std::lround(s8(r * k) * A),
                           (juce::uint8)std::lround(s8(g * k) * A), (juce::uint8)std::lround(s8(b * k) * A));
}
} // namespace

/* ---------------------------------------------------------------------------------- the knobs --- */
static float knobR(float d) { return d * 0.5f * 0.84f; }
constexpr float KNOB_TALL = 1.05f;   /* (the Rev2's knob: about as tall as it is wide) */
static juce::Point<float> knobTop(juce::Rectangle<float> r, Tone tone)
{
    const float d = juce::jmin(r.getWidth(), r.getHeight()), R = knobR(d), H = R * (tone == BLACK ? KNOB_TALL : 0.6f);
    return r.getCentre().translated(0.0f, -H * VIEW_TAN);
}

/* Each knob its own: its plastic a shade off the others, its ribs turned its own way, and its own history - how much
 * it has been turned (the crests polished where the fingers grip it, grime in the valleys), a thumb's shine on its
 * top, now and then a fingerprint or a fine scuff. Rendered with its shadow on the panel: the lamp's soft shadow
 * and the dark seam at its foot, traced. */
void knobBody(juce::Graphics &g, juce::Rectangle<float> r, int seed, Tone tone)
{
    using namespace juce;
    const bool hq = isHQ();
    /* (HQ: nine samples a pixel on an ordinary screen, four on a sharp one: the turned aluminium's fine rings clean) */
    const float dens = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int NS = hq ? (dens >= 1.5f ? 4 : 9) : (dens >= 1.5f ? 1 : 2), NL = hq ? 5 : 1;
    if (!hq) seed = seed % 6;                                  /* (SQ: six of each size and plastic, shared) */
    Random rnd(seed * 7919 + 13);
    const float sc = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const float d = jmin(r.getWidth(), r.getHeight());
    const Point<float> c = r.getCentre();
    const float R = knobR(d), H = R * (tone == BLACK ? KNOB_TALL : 0.6f);
    const bool light = tone == WHITE || tone == CYAN;
    const float S = d * 1.5f;                                  /* (the picture: the knob and its shadow) */
    const int W = (int)std::ceil(S * sc);
    auto &made = get().knobs;
    const juce::int64 key = ((juce::int64)W << 40) | ((juce::int64)hq << 36) | ((juce::int64)tone << 32) | (juce::int64)(juce::uint32)seed;
    auto it = made.find(key);
    if (it == made.end()) {
        Random vr(seed * 31 + (int)tone);
        const float Rp = R * sc, Hp = H * sc;
        const float use = 0.12f + 0.5f * vr.nextFloat() * vr.nextFloat() + 0.15f * vr.nextFloat();   /* (most a little, some more) */
        KnobShape k{ Rp, Hp, 40.0f, 0.03f, vr.nextFloat() * 6.283f, 0.02f + 0.012f * vr.nextFloat(), 0.72f, 0.88f };
        if (tone == BLACK) {                                   /* (the Evolver's) */
            k.cap = false;
            k.ribs = 32.0f;                                    /* (GELENKBUSFAHRER: the Evolver's knob - a black cylinder, finely knurled, a flat top) */
            k.ribDepth = 0.026f;
            k.rTop = 0.80f;
            k.rShoulder = 0.87f;
            k.dish = 0.004f;
        }
        const float polishA = vr.nextFloat() * 6.283f, polishW = 3.0f + 5.0f * vr.nextFloat();
        V3 alb = albedo(tone, 0.94f + 0.12f * vr.nextFloat());
        if (tone == WHITE) { float y = 0.03f * vr.nextFloat(); alb = { alb.x, alb.y * (1.0f - y * 0.4f), alb.z * (1.0f - y) }; }   /* (some a hair yellowed) */
        const float thumbX = (vr.nextFloat() - 0.5f) * 0.6f, thumbY = (vr.nextFloat() - 0.5f) * 0.6f, thumb = use * (0.3f + 0.6f * vr.nextFloat());
        const bool printed = vr.nextFloat() < 0.2f;
        const float prA = vr.nextFloat() * 6.283f, prS = 0.6f + 0.4f * vr.nextFloat();
        const int nScuff = vr.nextFloat() < 0.35f ? 1 + vr.nextInt(2) : 0;
        float scuff[3][4];
        for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) scuff[i][j] = vr.nextFloat();
        const int sd = seed;
        Image img = swtd::picture(Image::ARGB, jmax(1, W), jmax(1, W), true);
        {
            Image::BitmapData bd(img, Image::BitmapData::writeOnly);
            const float cx = (float)W * 0.5f, cy = (float)W * 0.5f;
            const int steps = jmax(10, (int)(Hp * VIEW_TAN * 1.5f));
            auto hfun = [&](float x, float y) { return k.height(x, y); };
            rows(W, [&](int py) {
                for (int px = 0; px < W; px++) {
                    V3 acc{ 0, 0, 0 };
                    float cov = 0.0f, sh = 0.0f;
                    for (int sub = 0; sub < NS; sub++) {
                        float sx = (float)px + (NS == 9 ? ((float)(sub % 3) + 0.5f) / 3.0f : NS == 1 ? 0.5f : 0.25f + 0.5f * (float)((NS == 2 ? sub * 3 : sub) & 1)) - cx;
                        float sy = (float)py + (NS == 9 ? ((float)(sub / 3) + 0.5f) / 3.0f : NS == 1 ? 0.5f : 0.25f + 0.5f * (float)((NS == 2 ? sub * 3 : sub) >> 1)) - cy;
                        bool hit = false;
                        float z = Hp, zPrev = Hp;
                        if (sx * sx + (sy + Hp * VIEW_TAN * 0.5f) * (sy + Hp * VIEW_TAN * 0.5f) <= (Rp + Hp * VIEW_TAN) * (Rp + Hp * VIEW_TAN) + 4.0f)
                            for (int i = 1; i <= steps; i++) {
                                z = Hp * (1.0f - (float)i / (float)steps);
                                if (k.height(sx, sy + z * VIEW_TAN) >= z) { hit = true; break; }
                                zPrev = z;
                            }
                        if (!hit || z <= 0.0f) {
                            /* the panel: the knob's shadow on it */
                            if (sx * sx + sy * sy < Rp * Rp * 2.6f) sh += panelShade(hfun, sx, sy, Hp, Rp * 0.16f, NL);
                            continue;
                        }
                        float lo = z, hi = zPrev;
                        for (int t = 0; t < 7; t++) {
                            float m = 0.5f * (lo + hi);
                            if (k.height(sx, sy + m * VIEW_TAN) >= m) lo = m; else hi = m;
                        }
                        float hz = lo, hy = sy + hz * VIEW_TAN;
                        if (hz < 0.02f * Hp) { sh += 0.75f; continue; }
                        const float e = 0.3f;
                        float rib = 0.0f;
                        int zone = 0;
                        k.height(sx, hy, &rib, &zone);
                        float dx = (k.height(sx + e, hy) - k.height(sx - e, hy)) / (2.0f * e);
                        float dy = (k.height(sx, hy + e) - k.height(sx, hy - e)) / (2.0f * e);
                        V3 n = nrm({ -dx, -dy, 1.0f });
                        float rr = std::sqrt(sx * sx + hy * hy) / (Rp * k.rBody), zz = hz / Hp;
                        if (k.cap && zone >= 2) {
                            /* the aluminium cap, turned on a lathe: its face fine rings that draw the lamp out into a bright
                             * bar through the middle (towards the light and away), mirroring the dark room otherwise; its
                             * chamfer polished, the room bright in it. A little use: dulled patches, a scratch or two */
                            float aa = std::atan2(hy, sx), dist = std::sqrt(sx * sx + hy * hy);
                            float ax = sx / jmax(0.001f, dist), ay = hy / jmax(0.001f, dist);
                            float ring = std::sin(dist / Rp * 300.0f + 2.0f * fbm(aa * 2.0f, dist * 0.05f, sd + 5)) * 0.03f
                                         + (hash2((int)(dist * 2.5f), sd, 77) - 0.5f) * 0.05f;
                            V3 nn = nrm({ n.x + ax * ring, n.y + ay * ring, n.z });
                            float dull = 0.9f + 0.1f * fbm(ux0(sx, Rp) * 3.0f, ux0(hy, Rp) * 3.0f, sd + 41) - 0.12f * use * fbm(sx / Rp * 4.0f, hy / Rp * 4.0f, sd + 9);
                            for (int i = 0; i < nScuff; i++) {               /* (a scratch across the rings) */
                                float x0 = (scuff[i][0] - 0.5f) * 0.9f, y0 = (scuff[i][1] - 0.5f) * 0.9f, ang = scuff[i][2] * 3.14f, len = 0.12f + 0.3f * scuff[i][3];
                                float qx = sx / Rp - x0, qy = hy / Rp - y0;
                                float al = qx * std::cos(ang) + qy * std::sin(ang), ac = -qx * std::sin(ang) + qy * std::cos(ang);
                                if (std::fabs(al) < len && std::fabs(ac) < 0.008f) dull *= 1.5f;
                            }
                            V3 cs;
                            if (zone == 3) {                               /* (the chamfer: polished bright, the room in it) */
                                cs = chrome(nn, ax, ay);
                                float facing = 0.5f + 0.5f * (ax * LX + ay * LY);          /* (towards the lamp: brightest) */
                                float lift = 0.04f + 0.6f * std::pow(facing, 3.0f) + 0.2f * std::max(0.0f, ay);   /* (the front edge catches the room) */
                                cs = { cs.x * 2.0f + lift, cs.y * 2.0f + lift, cs.z * 2.0f + lift * 1.02f };
                            }
                            else {
                                /* the face: brushed round, so the lamp shows where the rings run across its way */
                                V3 hv = nrm({ LAMP.x + EYE.x, LAMP.y + EYE.y, LAMP.z + EYE.z });
                                float hl = std::hypot(hv.x, hv.y), tx = -ay, ty = ax;
                                float across = hl > 1e-4f ? std::fabs(tx * hv.x + ty * hv.y) / hl : 0.0f;
                                float bar = std::pow(jmax(0.0f, 1.0f - across), 16.0f) * (0.45f + 0.55f * (1.0f - dist / (Rp * k.rTop)));
                                float rings = 0.85f + 0.15f * std::sin(dist / Rp * 520.0f + 5.0f * hash2((int)(dist * 0.7f), sd, 3));
                                float v = (0.010f + 0.16f * bar + 0.035f * softbox(nn)) * rings;
                                float lampSpot = std::pow(jmax(0.0f, dot3(nn, hv)), 90.0f) * 0.18f;
                                v += lampSpot;
                                cs = { v * 0.97f, v * 0.985f, v * 1.0f };
                            }
                            acc = { acc.x + cs.x * dull, acc.y + cs.y * dull, acc.z + cs.z * dull };
                            cov += 1.0f;
                            continue;
                        }
                        float ks, shin, env;
                        V3 a = alb;
                        float ux = sx / (Rp * k.rBody), uy = hy / (Rp * k.rBody);
                        float occl = k.skirt > 0.0f ? 0.35f + 0.65f * sstep(k.skirt, k.skirt + 0.22f, zz) : 1.0f;   /* (down by the chrome: less light) */
                        float satin = 0.0f;
                        if (!k.cap && zz > 0.995f - k.dish && rr < k.rTop) {   /* the top: matte, its grain; a thumb's shine */
                            if (k.skirt > 0.0f) {                           /* (the mould's gate: a tiny ring in the middle) */
                                float q = std::hypot(sx, hy) / Rp;
                                float bump = std::exp(-std::pow((q - 0.07f) / 0.012f, 2.0f)) * 0.25f;
                                n = nrm({ n.x + bump * sx / jmax(0.001f, q * Rp), n.y + bump * hy / jmax(0.001f, q * Rp), n.z });
                            }
                            float gx = hash2((int)(sx * 1.7f), (int)(hy * 1.7f), sd) - 0.5f, gy = hash2((int)(hy * 1.7f) + 99, (int)(sx * 1.7f), sd) - 0.5f;
                            float tq = std::hypot(ux - thumbX, uy - thumbY);
                            float polish = thumb * (1.0f - sstep(0.1f, 0.55f, tq)) * (0.6f + 0.4f * fbm(ux * 3.0f, uy * 3.0f, sd));
                            float rough = 0.08f * (1.0f - 0.7f * polish);
                            n = nrm({ n.x + gx * rough, n.y + gy * rough, n.z });
                            ks = (light ? 0.07f : 0.05f) + 0.35f * polish; shin = 8.0f + 40.0f * polish; env = 0.03f + 0.05f * polish;
                            satin = k.skirt > 0.0f ? 0.035f + 0.05f * polish : 0.0f;   /* (the satin top mirrors the softbox, dimly) */
                            float lift = 1.035f;
                            a = { a.x * lift, a.y * lift, a.z * lift };
                            if (printed) {                                   /* a fingerprint's grease: a faint sheen, the ridges */
                                float cs = std::cos(prA), sn = std::sin(prA);
                                float pu = (ux * cs - uy * sn) / (0.42f * prS), pv = (ux * sn + uy * cs) / (0.5f * prS);
                                float pr = printAt(pu, pv, sd + 7);
                                ks += 0.15f * pr; shin = jmax(shin, 20.0f * pr + shin * (1.0f - pr));
                                float dk = 1.0f - 0.05f * pr;
                                a = { a.x * dk, a.y * dk, a.z * dk };
                            }
                            for (int i = 0; i < nScuff; i++) {               /* a fine scuff: lighter, matte */
                                float x0 = (scuff[i][0] - 0.5f) * 1.0f, y0 = (scuff[i][1] - 0.5f) * 1.0f, ang = scuff[i][2] * 3.14f, len = 0.15f + 0.35f * scuff[i][3];
                                float qx = ux - x0, qy = uy - y0;
                                float al = qx * std::cos(ang) + qy * std::sin(ang), ac = -qx * std::sin(ang) + qy * std::cos(ang);
                                if (std::fabs(al) < len && std::fabs(ac) < 0.012f) {
                                    float m = light ? 0.93f : 1.6f;
                                    a = { a.x * m, a.y * m, a.z * m }; ks *= 0.4f;
                                }
                            }
                        } else if (!k.cap && zz > 0.85f) {                 /* the rounded edge: smooth, worn shinier where gripped */
                            float aa = std::atan2(hy, sx);
                            float pol = std::pow(0.5f + 0.5f * std::cos(aa - polishA), polishW) * use;
                            ks = (light ? 0.30f : 0.50f) + 0.4f * pol; shin = 50.0f + 50.0f * pol; env = 0.10f;
                        } else {                                           /* the ribbed side: crests polished, grime in the valleys */
                            float aa = std::atan2(hy, sx);
                            float pol = std::pow(0.5f + 0.5f * std::cos(aa - polishA), polishW) * use * 1.6f;
                            ks = (light ? 0.10f : 0.18f) + 0.22f * rib * (0.4f + pol);
                            shin = 20.0f + 36.0f * rib * (0.5f + pol);
                            env = 0.06f;
                            float grime = (1.0f - rib) * (0.10f + 0.28f * use) * (0.6f + 0.8f * fbm(aa * 4.0f, zz * 3.0f, sd + 3))
                                          * (1.0f - 0.6f * pol) * (light ? 1.0f : 0.3f);
                            float low = 1.0f - 0.25f * (1.0f - zz) * (light ? 1.0f : 0.0f);   /* (dust settled at the foot) */
                            a = { a.x * (1.0f - grime) * low, a.y * (1.0f - grime * 1.05f) * low, a.z * (1.0f - grime * 1.15f) * low };
                        }
                        V3 s = shade(n, a, ks, shin, env);
                        s = { s.x * occl, s.y * occl, s.z * occl };
                        if (satin > 0.0f) { float bx = softbox(n) * satin; s = { s.x + bx, s.y + bx, s.z + bx * 1.03f }; }
                        acc = { acc.x + s.x, acc.y + s.y, acc.z + s.z };
                        cov += 1.0f;
                    }
                    V3 col = cov > 0.0f ? V3{ acc.x / cov, acc.y / cov, acc.z / cov } : V3{ 0, 0, 0 };
                    float a = cov / (float)NS, shA = sh / (float)NS;
                    if (a <= 0.0f && shA < 0.003f) continue;
                    *(juce::PixelARGB *)bd.getPixelPointer(px, py) = px4(col, a, shA);
                }
            });
        }
        it = made.emplace(key, img).first;
    }
    g.setOpacity(1.0f);
    g.drawImage(it->second, Rectangle<float>(S, S).withCentre(c), RectanglePlacement::stretchToFit);
    /* dust on the top, more of it at the foot of the ribs (the side away from the hand) */
    {
        auto tc = c.translated(0.0f, -H * VIEW_TAN);
        float rt = R * (tone == BLACK ? 0.78f : 0.72f);
        int n = rnd.nextInt(3);
        for (int i = 0; i < n; i++) {
            float rr = rt * std::sqrt(rnd.nextFloat()) * 0.92f, aa = rnd.nextFloat() * 6.283f;
            auto p = tc.getPointOnCircumference(rr, aa);
            float s = d * (0.005f + 0.009f * rnd.nextFloat());
            g.setColour((light ? Colour(0xff7a7262) : Colour(0xffcfcac0)).withAlpha(0.12f + 0.26f * rnd.nextFloat()));
            g.fillEllipse(Rectangle<float>(s, s * (0.6f + 0.6f * rnd.nextFloat())).withCentre(p));
        }
        if (false) {
            auto sc0 = c.translated(0.0f, -H * 0.28f * VIEW_TAN);
            for (int i = 0, m = 2 + rnd.nextInt(5); i < m; i++) {
                float aa = rnd.nextFloat() * 6.283f;
                auto p = sc0.getPointOnCircumference(R * (0.865f + 0.05f * rnd.nextFloat()), aa);
                float s = d * (0.004f + 0.007f * rnd.nextFloat());
                g.setColour(Colour(0xffd6d2c8).withAlpha(0.10f + 0.25f * rnd.nextFloat()));
                g.fillEllipse(Rectangle<float>(s, s * (0.6f + 0.5f * rnd.nextFloat())).withCentre(p));
            }
        }
        for (int i = 0, m = tone == BLACK ? 0 : rnd.nextInt(3); i < m; i++) {
            float aa = -2.6f + rnd.nextFloat() * 2.0f;
            auto p = c.getPointOnCircumference(R * (0.92f + 0.06f * rnd.nextFloat()), aa + 1.5708f);
            float s = d * (0.005f + 0.008f * rnd.nextFloat());
            g.setColour((light ? Colour(0xff6e6656) : Colour(0xffcfcac0)).withAlpha(0.12f + 0.2f * rnd.nextFloat()));
            g.fillEllipse(Rectangle<float>(s, s).withCentre(p));
        }
    }
}

static bool blackLine = false;
void setBlackLine(bool on) { blackLine = on; }

void knobPointer(juce::Graphics &g, juce::Rectangle<float> r, float pos, float sweep, Tone tone, int seed)
{
    using namespace juce;
    const float d = jmin(r.getWidth(), r.getHeight()), rt = knobR(d) * (tone == BLACK ? 0.83f * 0.97f : 0.72f);
    const Point<float> c = knobTop(r, tone);
    const float ang = -sweep * MathConstants<float>::pi + pos * 2.0f * sweep * MathConstants<float>::pi;
    if (tone == BLACK && blackLine) {
        /* the Poly Evolver's mark: a white line printed across the flat top, from near its middle to its edge; the
           paint a hair worn at the outer end, each knob its own */
        const float tr = knobR(d) * 0.64f, w = jmax(1.4f, d * 0.05f);
        auto p0 = c.getPointOnCircumference(tr * 0.06f, ang), p1 = c.getPointOnCircumference(knobR(d) * 0.73f, ang);
        g.setColour(Colours::black.withAlpha(0.35f));
        g.drawLine({ p0.translated(0.25f, 0.4f), p1.translated(0.25f, 0.4f) }, w * 1.1f);
        float lit = 0.5f + 0.5f * std::cos(ang - std::atan2(LY, LX) - 1.5708f);
        Colour ink = Colour(0xffe9e6de).interpolatedWith(Colour(0xfffbfaf6), lit);
        g.setGradientFill(ColourGradient(ink, p0.x, p0.y, ink.withMultipliedAlpha(0.85f), p1.x, p1.y, false));
        Path line;
        line.startNewSubPath(p0);
        line.lineTo(p1);
        g.strokePath(line, PathStrokeType(w, PathStrokeType::curved, PathStrokeType::butt));
        if (seed != 0) {
            Random rnd(seed * 131 + 7);
            for (int i = 0, n = rnd.nextInt(3); i < n; i++) {
                auto q = p0 + (p1 - p0) * (0.6f + 0.38f * rnd.nextFloat());
                float sz = w * (0.15f + 0.2f * rnd.nextFloat());
                g.setColour(Colour(0xff141416).withAlpha(0.3f + 0.35f * rnd.nextFloat()));
                g.fillEllipse(Rectangle<float>(sz, sz * 0.8f).withCentre(q));
            }
        }
        return;
    }
    if (tone == BLACK) {
        /* the Trigon-6's mark: a white dot printed on the flat top, near its edge; worn a hair where the thumb turns it */
        const float tr = knobR(d) * 0.64f, dr = jmax(1.3f, tr * 0.17f);
        auto p = c.getPointOnCircumference(tr * 0.62f, ang);
        g.setColour(Colours::black.withAlpha(0.35f));
        g.fillEllipse(Rectangle<float>(dr * 2.0f, dr * 2.0f).withCentre(p.translated(0.25f, 0.4f)));
        ColourGradient dg(Colour(0xfffbfaf6), p.x - dr * 0.4f, p.y - dr * 0.5f, Colour(0xffd8d5cc), p.x + dr, p.y + dr, true);
        g.setGradientFill(dg);
        g.fillEllipse(Rectangle<float>(dr * 2.0f, dr * 2.0f).withCentre(p));
        if (seed != 0) {
            Random rnd(seed * 131 + 7);
            if (rnd.nextFloat() < 0.4f) {
                g.setColour(Colour(0xff1a1a1c).withAlpha(0.35f));
                float a = rnd.nextFloat() * 6.283f;
                g.fillEllipse(Rectangle<float>(dr * 0.5f, dr * 0.4f).withCentre(p.getPointOnCircumference(dr * 0.55f, a)));
            }
        }
        return;
    }
    auto p0 = c.getPointOnCircumference(rt * 0.16f, ang), p1 = c.getPointOnCircumference(rt * 0.93f, ang);
    const float w = jmax(1.2f, d * (tone == BLACK ? 0.038f : 0.05f));
    const bool darkLine = tone == WHITE;
    /* the line printed into the top: a hair worn at its outer end (where the finger rests) */
    g.setColour(Colours::black.withAlpha(darkLine ? 0.10f : 0.30f));
    g.drawLine({ p0.translated(0.3f, 0.45f), p1.translated(0.3f, 0.45f) }, w * 1.1f);
    Colour ink = darkLine ? Colour(0xff2a2b2f) : Colour(0xffefece4);
    if (!darkLine) {
        float lit = 0.5f + 0.5f * std::cos(ang - std::atan2(LY, LX) - 1.5708f);
        ink = ink.interpolatedWith(Colour(0xfffbfaf6), lit);
    }
    ColourGradient lg(ink, p0.x, p0.y, ink.withMultipliedAlpha(0.82f), p1.x, p1.y, false);
    g.setGradientFill(lg);
    Path line;
    line.startNewSubPath(p0);
    line.lineTo(p1);
    g.strokePath(line, PathStrokeType(w, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour(Colours::white.withAlpha(darkLine ? 0.10f : 0.3f));
    g.drawLine({ p0.translated(-0.2f, -0.25f), p1.translated(-0.2f, -0.25f) }, w * 0.3f);
    /* the paint worn through in a few pin-holes towards its outer end (where the finger turns it), its edge a hair
     * ragged: each knob its own */
    if (!darkLine && seed != 0) {
        Random rnd(seed * 131 + 7);
        int n = rnd.nextInt(4);
        for (int i = 0; i < n; i++) {
            float t = 0.55f + 0.42f * rnd.nextFloat();
            auto q = p0 + (p1 - p0) * t;
            float off = (rnd.nextFloat() - 0.5f) * w * 0.7f, sz = w * (0.12f + 0.2f * rnd.nextFloat());
            auto perp = Point<float>(-std::sin(ang - 1.5708f), std::cos(ang - 1.5708f));
            g.setColour(Colour(0xff141416).withAlpha(0.35f + 0.35f * rnd.nextFloat()));
            g.fillEllipse(Rectangle<float>(sz, sz * 0.8f).withCentre(q + perp * off));
        }
    }
}

/* -------------------------------------------------------------------------------- the buttons --- */
/* A square plastic cap in its opening in the panel: a soft rounded top, a little dished; its own shade; the middle
 * of its top polished by the fingers that press it (some much, some hardly), grime round its edge and in the gap,
 * the lamp's soft shadow. Pressed: it sits lower, its shadow shorter. */
void buttonBody(juce::Graphics &g, juce::Rectangle<float> r, int style, bool down, int seed)
{
    const bool dark = style == 1, rev2 = style == 2, evo = style == 3;   /* (3: the Evolver's: a grey rubber pill) */
    using namespace juce;
    const bool hq = isHQ();
    const int NS = hq ? 4 : (g.getInternalContext().getPhysicalPixelScaleFactor() >= 1.5f ? 1 : 2);
    if (!hq) seed = seed % 8;
    const float sc = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const float m = 6.0f;
    const int W = (int)std::ceil((r.getWidth() + 2 * m) * sc), Hh = (int)std::ceil((r.getHeight() + 2 * m) * sc);
    auto &made = get().buttons;
    const juce::int64 key = ((juce::int64)W << 44) | ((juce::int64)Hh << 32) | ((juce::int64)style << 29) | ((juce::int64)(down ? 1 : 0) << 28)
                            | ((juce::int64)hq << 27) | (juce::int64)(seed & 0x7ffffff);
    auto it = made.find(key);
    if (it == made.end()) {
        Random vr(seed * 7 + 11);
        const float hw = r.getWidth() * 0.5f * sc, hh = r.getHeight() * 0.5f * sc, rad = evo ? jmin(hw, hh) * 0.98f : 2.4f * sc;
        const float use = 0.1f + 0.7f * vr.nextFloat() * vr.nextFloat();
        const float tone = 0.94f + 0.1f * vr.nextFloat(), yel = dark ? 0.0f : 0.06f * vr.nextFloat() * vr.nextFloat();
        const float pX = (vr.nextFloat() - 0.5f) * 0.3f, pY = 0.1f + (vr.nextFloat() - 0.5f) * 0.3f;   /* (the finger: a hair below the LED) */
        const bool printed = vr.nextFloat() < 0.3f;
        const float sink = down ? 0.9f * sc : 0.0f;
        const float shOff = down ? 0.5f : 1.0f;
        const V3 base = evo ? V3{ 0.44f * tone, 0.45f * tone, 0.47f * tone } : rev2 ? V3{ 0.25f * tone, 0.33f * tone, 0.43f * tone } : dark ? V3{ 0.024f * tone, 0.024f * tone, 0.026f * tone } : V3{ 0.78f * tone, 0.775f * tone * (1.0f - yel * 0.4f), 0.75f * tone * (1.0f - yel) };
        auto box = [&](float x, float y, float bw, float bh, float br) {
            float qx = std::fabs(x) - (bw - br), qy = std::fabs(y) - (bh - br);
            float o = std::sqrt(jmax(qx, 0.0f) * jmax(qx, 0.0f) + jmax(qy, 0.0f) * jmax(qy, 0.0f));
            return o + jmin(jmax(qx, qy), 0.0f) - br;
        };
        Image img = swtd::picture(Image::ARGB, jmax(1, W), jmax(1, Hh), true);
        {
            Image::BitmapData bd(img, Image::BitmapData::writeOnly);
            const float cx = (float)W * 0.5f, cy = (float)Hh * 0.5f;
            const float lx = -LAMPS[0].x / LAMPS[0].z, ly = -LAMPS[0].y / LAMPS[0].z;   /* (the shadow's way, per unit height) */
            const float capH = (3.2f * sc - sink) * shOff;
            rows(Hh, [&](int py) {
                for (int px = 0; px < W; px++) {
                    V3 acc{ 0, 0, 0 };
                    float cov = 0.0f, sh = 0.0f;
                    for (int sub = 0; sub < NS; sub++) {
                        float x = (float)px + (NS == 1 ? 0.5f : 0.25f + 0.5f * (float)((NS == 2 ? sub * 3 : sub) & 1)) - cx;
                        float y = (float)py + (NS == 1 ? 0.5f : 0.25f + 0.5f * (float)((NS == 2 ? sub * 3 : sub) >> 1)) - cy + sink * 0.3f;
                        float dd = box(x, y, hw, hh, rad);
                        if (dd > 0.0f) {
                            /* the gap in the panel round it, the lamp's soft shadow (down and right), the room's */
                            float gap = dd < 0.9f * sc ? 0.6f : 0.0f;
                            float ds = box(x - lx * capH, y - ly * capH, hw, hh, rad);
                            float soft = 0.42f * (1.0f - sstep(-0.5f * sc, 2.6f * sc, ds));
                            float ao = 0.30f * (1.0f - sstep(0.0f, 2.2f * sc, dd));
                            sh += jmin(1.0f, jmax(gap, soft + ao));
                            continue;
                        }
                        float in = -dd, bevel = jmin(2.6f * sc, hh * 0.4f);
                        float ex = x - jlimit(-hw + rad + bevel, hw - rad - bevel, x), ey = y - jlimit(-hh + rad + bevel, hh - rad - bevel, y);
                        float el = std::sqrt(ex * ex + ey * ey);
                        V3 n{ 0, 0, 1 };
                        if (in < bevel && el > 0.0f) {
                            float t = 1.0f - in / bevel, a = 1.15f * t * t;
                            n = nrm({ std::sin(a) * ex / el, std::sin(a) * ey / el, std::cos(a) });
                        }
                        float u = x / hw, v = y / hh;
                        n = nrm({ n.x - u * 0.06f, n.y - v * 0.06f, n.z });     /* (the top a little dished) */
                        float gx = hash2((int)(x * 1.3f), (int)(y * 1.3f), seed) - 0.5f;
                        float pol = use * (1.0f - sstep(0.15f, 0.75f, std::hypot(u - pX, v - pY))) * (0.6f + 0.5f * fbm(u * 2.0f, v * 2.0f, seed));
                        n = nrm({ n.x + gx * 0.05f * (1.0f - pol), n.y, n.z });
                        V3 a = base;
                        float edgeGrime = (1.0f - sstep(0.0f, bevel * 1.4f, in)) * (0.10f + 0.25f * use) * (dark ? 0.2f : rev2 ? 0.45f : 1.0f)
                                          * (0.5f + fbm(u * 3.0f + 4.0f, v * 3.0f, seed + 3));
                        a = { a.x * (1.0f - edgeGrime), a.y * (1.0f - edgeGrime * 1.05f), a.z * (1.0f - edgeGrime * 1.15f) };
                        /* a fine film of dust where no finger goes (the white shows it, the black hardly) */
                        float film = (1.0f - sstep(0.0f, 0.6f, pol / jmax(0.05f, use))) * (0.02f + 0.05f * use) * (0.4f + 1.2f * fbm(u * 5.0f, v * 5.0f, seed + 21));
                        if (dark) a = { a.x + film * 0.25f, a.y + film * 0.24f, a.z + film * 0.22f };
                        else a = { a.x * (1.0f - film), a.y * (1.0f - film * 1.04f), a.z * (1.0f - film * 1.12f) };
                        float ks = (dark ? 0.035f : 0.10f) + (dark ? 0.12f : 0.35f) * pol, shin = (dark ? 26.0f : 14.0f) + 50.0f * pol;
                        if (printed) {
                            float pr = printAt((u - pX) / 0.7f, (v - pY) / 0.8f, seed + 17);
                            ks += (dark ? 0.07f : 0.12f) * pr;
                        }
                        V3 s = shade(n, a, ks, shin, 0.06f);
                        if (down) s = { s.x * 0.93f, s.y * 0.93f, s.z * 0.93f };
                        acc = { acc.x + s.x, acc.y + s.y, acc.z + s.z };
                        cov += 1.0f;
                    }
                    V3 col = cov > 0.0f ? V3{ acc.x / cov, acc.y / cov, acc.z / cov } : V3{ 0, 0, 0 };
                    float a = cov / (float)NS, shA = sh / (float)NS;
                    if (a <= 0.0f && shA < 0.003f) continue;
                    *(juce::PixelARGB *)bd.getPixelPointer(px, py) = px4(col, a, shA);
                }
            });
        }
        it = made.emplace(key, img).first;
    }
    g.setOpacity(1.0f);
    g.drawImage(it->second, r.expanded(m), RectanglePlacement::stretchToFit);
}

} // namespace rvart

namespace rvart {
/* ------------------------------------------------------------------------------ the star knob --- */
namespace {
struct Star {
    float R, H, hs, Rb, dep, turn, fil;
    bool cap;                                  /* (a plain round button: no flutes, no skirt) */
    inline float rb(float th, float *valley) const
    {
        if (cap) { if (valley) *valley = 0.0f; return Rb; }
        float u = 0.5f + 0.5f * std::cos(8.0f * (th - turn));
        float v = (1.0f - u) * (1.0f - u);
        if (valley) *valley = v;
        return Rb * (1.0f - dep * v);
    }
    /* the height at (x, y), pixels; zone: 0 panel, 1 skirt, 2 side, 3 fillet, 4 top */
    inline float height(float x, float y, float *valley = nullptr, int *zone = nullptr) const
    {
        float r2 = x * x + y * y;
        if (zone) *zone = 0;
        if (r2 >= R * R) return 0.0f;
        float r = std::sqrt(r2), th = std::atan2(y, x);
        float zs = 0.0f;
        if (!cap) {                            /* the skirt: flat, its edge rounded down */
            float e = juce::jmax(0.0f, (r - R * 0.90f) / (R * 0.10f));
            zs = hs * std::sqrt(juce::jmax(0.0f, 1.0f - e * e));
        }
        float base = rb(th, valley), rtop = base * 0.92f;
        float zb = 0.0f;
        int zz = 0;
        if (r < base) {
            float side = (base - r) / (base - rtop) * H;  /* (the side's slight taper) */
            float top = H * (1.0f - 0.035f * (r / rtop) * (r / rtop));
            float f = fil, rf = rtop - f;
            if (r > rf) top = H - f + std::sqrt(juce::jmax(0.0f, f * f - (r - rf) * (r - rf)));
            zb = juce::jmin(side, top);
            zz = side < top ? 2 : (r > rf ? 3 : 4);
        }
        if (zb >= zs) { if (zone) *zone = zz; return zb; }
        if (zone) *zone = zs > 0.0f ? 1 : 0;
        if (valley) *valley = 0.0f;
        return zs;
    }
};
}

static std::atomic<bool> fastRender{ false };
static float tintR = 1.0f, tintG = 1.0f, tintB = 1.0f;
void setTint(float r, float g, float b) { tintR = r; tintG = g; tintB = b; }
void setFastRender(bool fast) { fastRender.store(fast); }
/* a knob's life on the panel and on its top: dust settled at its foot where no cloth reaches (the near side only: the far
 * one is behind it), now and then a hair caught at its skirt; a few motes on its top, turning with it, sometimes a hair */
static void knobDust(juce::Graphics &g, juce::Point<float> c, float d, float topLift, Tone tone, float angle, int seed)
{
    using namespace juce;
    Random rnd(seed * 31 + 977);
    const float R = d * 0.5f;
    for (int i = 0, m = 5 + rnd.nextInt(14); i < m; i++) {
        float aa = 1.75f + rnd.nextFloat() * 2.8f, u = rnd.nextFloat();
        auto p = c.getPointOnCircumference(R * (1.05f + 0.3f * u * u), aa);
        float s = d * (0.009f + 0.02f * rnd.nextFloat() * rnd.nextFloat());
        g.setColour(Colours::black.withAlpha(0.3f));
        g.fillEllipse(Rectangle<float>(s * 1.1f, s).withCentre(p.translated(s * 0.3f, s * 0.35f)));
        g.setColour(Colour(0xffc8c4ba).withAlpha(0.32f + 0.35f * rnd.nextFloat()));
        g.fillEllipse(Rectangle<float>(s, s * (0.6f + 0.5f * rnd.nextFloat())).withCentre(p));
    }
    if (rnd.nextFloat() < 0.4f) {
        float aa = 1.9f + rnd.nextFloat() * 2.5f, len = d * (0.1f + 0.14f * rnd.nextFloat());
        auto p = c.getPointOnCircumference(R * 1.1f, aa);
        float t = aa + 1.5708f * (rnd.nextBool() ? 1.0f : -1.0f);   /* (lying along the rim, a little astray) */
        Point<float> dir(std::sin(t), -std::cos(t));
        auto e = p + dir * len;
        auto mid = (p + e) * 0.5f + (p - c) / R * (len * (0.15f + 0.25f * rnd.nextFloat()));
        Path f;
        f.startNewSubPath(p);
        f.quadraticTo(mid, e);
        g.setColour(Colour(0xffd2cdc2).withAlpha(0.34f + 0.22f * rnd.nextFloat()));
        g.strokePath(f, PathStrokeType(d * 0.006f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    /* on the top: darker grit on the ivory, paler on the khaki */
    const Colour grit = tone == KHAKI ? Colour(0xffbdb6a6) : Colour(0xff857c6a);
    const auto tc = c.translated(0.0f, -topLift);
    for (int i = 0, n = 2 + rnd.nextInt(6); i < n; i++) {
        float rr = R * 0.62f * std::sqrt(rnd.nextFloat()), aa = rnd.nextFloat() * 6.283f + angle;
        auto p = tc.getPointOnCircumference(rr, aa);
        float s = d * (0.007f + 0.013f * rnd.nextFloat());
        g.setColour(grit.withAlpha(0.3f + 0.35f * rnd.nextFloat()));
        g.fillEllipse(Rectangle<float>(s, s * (0.6f + 0.6f * rnd.nextFloat())).withCentre(p));
    }
    if (rnd.nextFloat() < 0.3f) {
        float rr = R * 0.45f * rnd.nextFloat(), aa = rnd.nextFloat() * 6.283f + angle, ang = rnd.nextFloat() * 6.283f + angle;
        float len = d * (0.09f + 0.1f * rnd.nextFloat());
        auto p = tc.getPointOnCircumference(rr, aa);
        auto m1 = p + Point<float>(std::cos(ang), std::sin(ang)) * len * 0.5f;
        ang += (rnd.nextFloat() - 0.5f) * 2.0f;
        auto e = m1 + Point<float>(std::cos(ang), std::sin(ang)) * len * 0.5f;
        Path f;
        f.startNewSubPath(p);
        f.quadraticTo(m1 + Point<float>(rnd.nextFloat() - 0.5f, rnd.nextFloat() - 0.5f) * len * 0.3f, e);
        g.setColour(grit.withAlpha(0.35f + 0.25f * rnd.nextFloat()));
        g.strokePath(f, PathStrokeType(d * 0.0055f, PathStrokeType::curved, PathStrokeType::rounded));
    }
}

static void renderStar(juce::Graphics &g, juce::Rectangle<float> r, int seed, Tone tone, float angle, bool cap, bool pressed)
{
    using namespace juce;
    const bool hq = isHQ() && !fastRender.load();
    const float dens = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int NS = hq ? (dens >= 1.5f ? 4 : 9) : (dens >= 1.5f ? 1 : 2), NL = hq ? 5 : 1;
    const float sc = jmax(1.0f, dens);
    const float d = jmin(r.getWidth(), r.getHeight());
    const Point<float> c = r.getCentre();
    const float R = d * 0.5f, H = cap ? R * (pressed ? 0.42f : 0.55f) : R * 1.02f;
    const float S = d * 1.5f;
    const int W = (int)std::ceil(S * sc);
    const int aq = cap ? 0 : ((int)std::lround(angle / (2.0f * MathConstants<float>::pi) * 300.0f) % 300 + 300) % 300;
    auto &made = get().knobs;
    const juce::int64 key = ((juce::int64)W << 44) | ((juce::int64)hq << 43) | ((juce::int64)(cap ? 8 + (int)pressed : (int)tone) << 39)
                            | ((juce::int64)aq << 30) | (juce::int64)(juce::uint32)(seed & 0x3fffffff) | ((juce::int64)1 << 62)
                            | ((juce::int64)(tintB < 0.99f) << 61);
    auto it = made.find(key);
    if (it == made.end()) {
        if (made.size() > 900) made.clear();
        Random vr(seed * 31 + (int)tone);
        const float Rp = R * sc, Hp = H * sc;
        const float ang = (float)aq / 300.0f * 2.0f * MathConstants<float>::pi;   /* (0 up, clockwise) */
        /* in the picture: x right, y down; the line points to (sin a, -cos a) */
        const float dirX = std::sin(ang), dirY = -std::cos(ang);
        Star k{ Rp, Hp, Hp * 0.17f, Rp * (cap ? 0.98f : 0.80f), 0.16f, std::atan2(dirY, dirX), Rp * 0.09f, cap };
        const float use = 0.15f + 0.55f * vr.nextFloat() * vr.nextFloat();
        V3 alb = albedo(cap ? IVORY : tone, 0.95f + 0.09f * vr.nextFloat());
        { float y = 0.05f * vr.nextFloat(); alb = { alb.x, alb.y * (1.0f - y * 0.3f), alb.z * (1.0f - y) }; }   /* (some a shade yellower) */
        const float thumbX = (vr.nextFloat() - 0.5f) * 0.5f, thumbY = (vr.nextFloat() - 0.5f) * 0.5f, thumb = use * (0.4f + 0.6f * vr.nextFloat());
        const float flash = vr.nextFloat();     /* (the mould's flash on one flute: a hair of a seam) */
        const int sd = seed;
        Image img = swtd::picture(Image::ARGB, jmax(1, W), jmax(1, W), true);
        {
            Image::BitmapData bd(img, Image::BitmapData::writeOnly);
            const float cx = (float)W * 0.5f, cy = (float)W * 0.5f;
            const int steps = jmax(12, (int)(Hp * VIEW_TAN * 1.6f));
            auto hfun = [&](float x, float y) { return k.height(x, y); };
            rows(W, [&](int py) {
                for (int px = 0; px < W; px++) {
                    V3 acc{ 0, 0, 0 };
                    float cov = 0.0f, sh = 0.0f;
                    for (int sub = 0; sub < NS; sub++) {
                        float sx = (float)px + (NS == 9 ? ((float)(sub % 3) + 0.5f) / 3.0f : NS == 1 ? 0.5f : 0.25f + 0.5f * (float)((NS == 2 ? sub * 3 : sub) & 1)) - cx;
                        float sy = (float)py + (NS == 9 ? ((float)(sub / 3) + 0.5f) / 3.0f : NS == 1 ? 0.5f : 0.25f + 0.5f * (float)((NS == 2 ? sub * 3 : sub) >> 1)) - cy;
                        bool hit = false;
                        float z = Hp, zPrev = Hp;
                        if (sx * sx + (sy + Hp * VIEW_TAN * 0.5f) * (sy + Hp * VIEW_TAN * 0.5f) <= (Rp + Hp * VIEW_TAN) * (Rp + Hp * VIEW_TAN) + 4.0f)
                            for (int i = 1; i <= steps; i++) {
                                z = Hp * (1.0f - (float)i / (float)steps);
                                if (k.height(sx, sy + z * VIEW_TAN) >= z) { hit = true; break; }
                                zPrev = z;
                            }
                        if (!hit || z <= 0.0f) {
                            if (sx * sx + sy * sy < Rp * Rp * 2.4f) sh += panelShade(hfun, sx, sy, Hp, Rp * 0.14f, NL);
                            continue;
                        }
                        float lo = z, hi = zPrev;
                        for (int t = 0; t < 7; t++) {
                            float m = 0.5f * (lo + hi);
                            if (k.height(sx, sy + m * VIEW_TAN) >= m) lo = m; else hi = m;
                        }
                        float hz = lo, hy = sy + hz * VIEW_TAN;
                        if (hz < 0.015f * Hp) { sh += 0.75f; continue; }
                        float valley = 0.0f;
                        int zone = 0;
                        k.height(sx, hy, &valley, &zone);
                        const float e = 0.3f;
                        float dx = (k.height(sx + e, hy) - k.height(sx - e, hy)) / (2.0f * e);
                        float dy = (k.height(sx, hy + e) - k.height(sx, hy - e)) / (2.0f * e);
                        V3 n = nrm({ -dx, -dy, 1.0f });
                        /* the knob's own frame: along its line, across it */
                        float ux = sx / Rp, uy = hy / Rp;
                        float along = ux * dirX + uy * dirY, across = -ux * dirY + uy * dirX;
                        V3 a = alb;
                        float ks = 0.11f, shin = 34.0f, env = 0.05f;
                        if (zone == 4) {                                  /* the top: satin, a thumb's shine */
                            float tq = std::hypot(along - thumbX, across - thumbY);
                            float polish = thumb * (1.0f - sstep(0.08f, 0.5f, tq));
                            float gx = hash2((int)(sx * 1.7f), (int)(hy * 1.7f), sd) - 0.5f, gy = hash2((int)(hy * 1.7f) + 99, (int)(sx * 1.7f), sd) - 0.5f;
                            float rough = 0.05f * (1.0f - 0.7f * polish);
                            n = nrm({ n.x + gx * rough, n.y + gy * rough, n.z });
                            ks = 0.10f + 0.30f * polish; shin = 26.0f + 50.0f * polish;
                            /* the line, pressed in and filled black */
                            if (!cap && along > 0.10f && along < 0.70f && std::fabs(across) < 0.040f) {
                                float edge = sstep(0.026f, 0.040f, std::fabs(across));
                                a = { a.x * (0.025f + edge * 0.5f), a.y * (0.025f + edge * 0.5f), a.z * (0.03f + edge * 0.5f) };
                                ks = 0.20f; shin = 60.0f;
                                n = nrm({ n.x - dirY * (across > 0 ? 1.0f : -1.0f) * 0.25f * (1.0f - edge), n.y + dirX * (across > 0 ? 1.0f : -1.0f) * 0.25f * (1.0f - edge), n.z });
                            }
                        } else if (zone == 3) {                           /* the rounded edge: glossier where held */
                            ks = 0.32f + 0.25f * use; shin = 60.0f;
                        } else if (zone == 2) {                           /* the flutes: grime settles in the valleys */
                            float zz = hz / Hp;
                            float grime = valley * (0.05f + 0.22f * use) * (0.6f + 0.8f * fbm(std::atan2(hy, sx) * 4.0f, zz * 3.0f, sd + 3));
                            float low = 1.0f - 0.18f * (1.0f - zz);
                            a = { a.x * (1.0f - grime) * low, a.y * (1.0f - grime * 1.08f) * low, a.z * (1.0f - grime * 1.2f) * low };
                            ks = 0.14f + 0.16f * (1.0f - valley); shin = 30.0f;
                            float fa = std::atan2(hy, sx) - k.turn - 0.3927f * (1.0f + 2.0f * std::floor(flash * 8.0f));
                            fa = std::remainder(fa, 6.2832f);
                            if (std::fabs(fa) < 0.012f) { a = { a.x * 1.06f, a.y * 1.06f, a.z * 1.06f }; ks += 0.1f; }
                        } else if (zone == 1) {                           /* the skirt: its dimple by the line, dust at its foot */
                            float r1 = std::hypot(ux, uy);
                            if (std::hypot(along - 0.95f * 0.9f, across) < 0.032f) { a = { a.x * 0.35f, a.y * 0.33f, a.z * 0.30f }; }
                            float dust = sstep(0.75f, 1.0f, r1) * 0.10f * (0.5f + fbm(ux * 9.0f, uy * 9.0f, sd + 21));
                            a = { a.x * (1.0f - dust), a.y * (1.0f - dust), a.z * (1.0f - dust * 1.1f) };
                            ks = 0.10f; shin = 22.0f;
                        }
                        V3 s = shade(n, a, ks, shin, env);
                        acc = { acc.x + s.x * tintR, acc.y + s.y * tintG, acc.z + s.z * tintB };
                        cov += 1.0f;
                    }
                    V3 col = cov > 0.0f ? V3{ acc.x / cov, acc.y / cov, acc.z / cov } : V3{ 0, 0, 0 };
                    float aa = cov / (float)NS, shA = sh / (float)NS;
                    if (aa <= 0.0f && shA < 0.003f) continue;
                    *(juce::PixelARGB *)bd.getPixelPointer(px, py) = px4(col, aa, shA);
                }
            });
        }
        it = made.emplace(key, img).first;
    }
    g.setOpacity(1.0f);
    g.drawImage(it->second, Rectangle<float>(S, S).withCentre(c), RectanglePlacement::stretchToFit);
    if (!cap) knobDust(g, c, d, H * VIEW_TAN, tone, angle, seed);
}

void starKnob(juce::Graphics &g, juce::Rectangle<float> r, int seed, Tone tone, float angle) { renderStar(g, r, seed, tone, angle, false, false); }
void roundCap(juce::Graphics &g, juce::Rectangle<float> r, int seed, bool pressed) { renderStar(g, r, seed, IVORY, 0.0f, true, pressed); }
} // namespace rvart

namespace rvart {
/* -------------------------------------------------------------------------- the chrome lever --- */
namespace {
struct Lever {
    V3 A, u;           /* pivot, axis (unit) */
    float L;
    /* radius along the lever: the shaft widening, the groove, the cap, its rounded top */
    inline float radius(float s) const
    {
        const float rb = 0.172f * L, rc = 0.226f * L, rg = 0.198f * L, top = 0.05f * L;
        if (s < 0.72f * L) return 0.10f * L + (rb - 0.10f * L) * (s / (0.72f * L));
        if (s < 0.77f * L) return rg;
        if (s < L - top) return rc;
        float e = (s - (L - top)) / top;
        return rc - top + top * std::sqrt(juce::jmax(0.0f, 1.0f - e * e));
    }
    inline float sdf(V3 p) const
    {
        V3 q{ p.x - A.x, p.y - A.y, p.z - A.z };
        float s = q.x * u.x + q.y * u.y + q.z * u.z;
        float sc = juce::jlimit(0.0f, L, s);
        V3 c{ q.x - u.x * sc, q.y - u.y * sc, q.z - u.z * sc };
        float d = std::sqrt(c.x * c.x + c.y * c.y + c.z * c.z) - radius(sc);
        if (s > L) d = juce::jmax(d, s - L);
        if (s < 0.0f) d = juce::jmax(d, -s);
        return d * 0.8f;
    }
};
}

void chromeLever(juce::Graphics &g, juce::Point<float> c, bool across, float offset, float slotLen, float slotWid)
{
    using namespace juce;
    const float sc = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const float Wu = across ? slotLen + 34.0f : slotWid + 44.0f, Hu = across ? slotWid + 44.0f : slotLen + 34.0f;
    const int W = (int)std::ceil(Wu * sc), H = (int)std::ceil(Hu * sc);
    const int pq = (int)std::lround(offset * 4.0f);
    auto &made = get().knobs;
    const juce::int64 key = ((juce::int64)3 << 60) | ((juce::int64)W << 36) | ((juce::int64)H << 20) | ((juce::int64)across << 19) | (juce::int64)(pq + 4096);
    auto it = made.find(key);
    if (it == made.end()) {
        const float L = 37.0f, depth = 13.0f;
        /* the top leans to the position: (offset, height) on a lever of length L from a pivot 'depth' under the slot */
        float off = offset, hgt = std::sqrt(jmax(1.0f, L * L - off * off)) - depth;
        /* (the whole lever moved toward the eye by its height's tilt: its cap seen right over its position, as in a photo
           from above) */
        const float lift = hgt * VIEW_TAN * 0.85f;
        V3 top{ across ? off : 0.0f, (across ? 0.0f : off) + lift, hgt }, A{ 0.0f, lift, -depth };
        V3 ax = nrm({ top.x - A.x, top.y - A.y, top.z - A.z });
        Lever lv{ A, ax, L };
        const float zmax = hgt + 9.0f;
        Image img = swtd::picture(Image::ARGB, W, H, true);
        {
            Image::BitmapData bd(img, Image::BitmapData::writeOnly);
            const float VT = VIEW_TAN, k3 = std::sqrt(1.0f + VT * VT);
            const float hl = slotLen * 0.5f, hw = slotWid * 0.5f;
            auto inSlot = [&](float x, float y) {           /* the opening, its round ends */
                float a = across ? x : y, b = across ? y : x;
                float e = jmax(0.0f, std::fabs(a) - (hl - hw));
                return e * e + b * b < hw * hw;
            };
            rows(H, [&](int py) {
                for (int px = 0; px < W; px++) {
                    V3 acc{ 0, 0, 0 };
                    float cov = 0.0f, sh = 0.0f;
                    for (int sub = 0; sub < 4; sub++) {
                        float sx = ((float)px + 0.25f + 0.5f * (float)(sub & 1)) / sc - Wu * 0.5f;
                        float sy = ((float)py + 0.25f + 0.5f * (float)(sub >> 1)) / sc - Hu * 0.5f;
                        /* the ray: down through (sx, sy + z VT, z) */
                        float z = zmax;
                        bool hit = false;
                        V3 p{};
                        for (int i = 0; i < 80; i++) {
                            p = { sx, sy + z * VT, z };
                            float d = lv.sdf(p);
                            if (d < 0.02f) { hit = true; break; }
                            z -= jmax(0.04f, d / k3);
                            if (z < -depth) break;
                            if (z < 0.0f && !inSlot(sx, sy)) break;    /* (below the steel: only through the opening) */
                        }
                        if (!hit) {
                            /* the panel round it: the lever's soft shadow (toward the lamp: is it in the way?) */
                            if (z >= -0.01f || !inSlot(sx, sy)) {
                                V3 q{ sx, sy, 0.05f };
                                float vis = 1.0f, t = 0.4f;
                                for (int i = 0; i < 40 && t < 50.0f; i++) {
                                    V3 r{ q.x + LAMP.x * t, q.y + LAMP.y * t, q.z + LAMP.z * t };
                                    float d = lv.sdf(r);
                                    vis = jmin(vis, 6.0f * d / t);
                                    if (vis < 0.01f) break;
                                    t += jmax(0.15f, d);
                                }
                                sh += 0.62f * (1.0f - jlimit(0.0f, 1.0f, vis));
                            }
                            continue;
                        }
                        const float e = 0.05f;
                        V3 n = nrm({ lv.sdf({ p.x + e, p.y, p.z }) - lv.sdf({ p.x - e, p.y, p.z }), lv.sdf({ p.x, p.y + e, p.z }) - lv.sdf({ p.x, p.y - e, p.z }),
                                     lv.sdf({ p.x, p.y, p.z + e }) - lv.sdf({ p.x, p.y, p.z - e }) });
                        /* (the way round the lever: the turning marks run round it) */
                        float nu = n.x * ax.x + n.y * ax.y + n.z * ax.z;
                        V3 rad = nrm({ n.x - ax.x * nu, n.y - ax.y * nu, n.z - ax.z * nu });
                        V3 cs = chrome(n, rad.x, rad.y);
                        float v = 0.92f;                                  /* (calm chrome: no glare) */
                        if (p.z < 0.0f) v *= std::exp(p.z / 2.2f) * 0.6f;   /* (inside the slot: in the dark) */
                        acc = { acc.x + cs.x * v, acc.y + cs.y * v, acc.z + cs.z * v };
                        cov += 1.0f;
                    }
                    V3 col = cov > 0.0f ? V3{ acc.x / cov, acc.y / cov, acc.z / cov } : V3{ 0, 0, 0 };
                    float aa = cov / 4.0f, shA = sh / 4.0f;
                    if (aa <= 0.0f && shA < 0.003f) continue;
                    *(PixelARGB *)bd.getPixelPointer(px, py) = px4(col, aa, shA);
                }
            });
        }
        it = made.emplace(key, img).first;
    }
    g.setOpacity(1.0f);
    /* (the picture: the same size it was made at) */
    g.drawImage(it->second, Rectangle<float>(Wu, Hu).withCentre(c), RectanglePlacement::stretchToFit);
}
} // namespace rvart
