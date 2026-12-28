#include <atomic>
/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
#include "Engine.h"
#include "EnvReach.h"
#include "Finish.h"
#include "Space.h"
#include "swtd_vcm.h"
#include <algorithm>
#include <cstring>

#ifndef RES_TOP_CUT
#define RES_TOP_CUT 0.75f   /* (the share the resonance loses at 17.5 kHz: measured, a whistle 27 dB under the note) */
#endif
namespace gb
{
namespace
{
constexpr int OS = 2, BLOCK = 16;
inline float knob(const Live &p, int i) { return (float)p.p[i] * 0.001f; }          /* 0..1 */
inline float bip(const Live &p, int i) { return (float)p.p[i] * 0.002f; }           /* -1..1 */
inline float fastHz(float semi) { return 440.0f * fexp2((semi - 69.0f) * (1.0f / 12.0f)); }

/* LFO clock divisions (cycles a quarter note: 1, 1/2, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/32) */
const float DIV[8] = {0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 8.0f};
/* the clock's steps a quarter note: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 */
const int SPQ[NRATE] = {1, 2, 3, 4, 6, 8};

/* ------------------------------------------------------------------ the VCO --- */
/* One core, as in the classic circuit: a rising ramp (the sawtooth), the pulse cut from it by a comparator, the
 * triangle folded from it, and the sub counted down from it by flip-flops - so the sub is locked to the core exactly
 * (its edges fall on the core's own wraps), never drifting against it. Every jump band-limited (a two-sample BLEP at
 * its fraction of the sample); the output a sample late, so the correction before a corner can still land. */
struct Core {
    float ph = 0.0f;
    int div = 0;                                 /* (the flip-flops: the core's wraps counted) */
    float hSaw = 0, hPul = 0, hSub = 0, cSaw = 0, cPul = 0, cSub = 0;
    void clear() { *this = Core(); }
    static inline void step(float &held, float &cur, float J, float f) { held += J * (1.0f - f) * (1.0f - f) * 0.5f; cur -= J * f * f * 0.5f; }
    /* subMode: 0 a square an octave down, 1 two octaves down, 2 two down as a quarter pulse */
    static inline float subVal(int mode, int d) { return mode == 0 ? (d < 1 ? 1.0f : -1.0f) : mode == 1 ? (d < 2 ? 1.0f : -1.0f) : (d < 1 ? 1.0f : -1.0f); }
    inline void tick(float inc, float pw, int subMode, float &saw, float &pul, float &tri, float &sub)
    {
        cSaw = cPul = cSub = 0.0f;
        const float p = ph;
        float pn = p + inc;
        const int n = subMode == 0 ? 2 : 4;
        if (pn >= 1.0f) {
            const float tw = (1.0f - p) / inc;
            if (p < pw) step(hPul, cPul, -2.0f, (pw - p) / inc);
            step(hSaw, cSaw, -2.0f, tw);                                   /* (the ramp falls) */
            step(hPul, cPul, 2.0f, tw);
            const int nd = (div + 1) % n;
            const float J = subVal(subMode, nd) - subVal(subMode, div % n);
            if (J != 0.0f) step(hSub, cSub, J, tw);
            div = nd;
            pn -= 1.0f;
            if (pn >= pw) step(hPul, cPul, -2.0f, juce_min1(tw + pw / inc));
        } else if (p < pw && pn >= pw)
            step(hPul, cPul, -2.0f, (pw - p) / inc);
        ph = pn;
        saw = hSaw;
        hSaw = (2.0f * pn - 1.0f) + cSaw;
        pul = hPul;
        hPul = (pn < pw ? 1.0f : -1.0f) + cPul;
        sub = hSub;
        hSub = subVal(subMode, div % n) + cSub;
        tri = pn < 0.5f ? 4.0f * pn - 1.0f : 3.0f - 4.0f * pn;           /* (gentle corners: a 2x rate is enough) */
    }
    static inline float juce_min1(float f) { return f < 0.999f ? f : 0.999f; }
};

/* ------------------------------------------------------------------ the VCF --- */
/* the four OTA stages of the classic 24 dB low pass: each a one-pole whose input saturates as a transconductor does,
 * the resonance taken from the last stage, one sample late at twice the rate. As in the original the bass thins as
 * the resonance rises (only part of it made up); at the top it sings by itself, a near sine */
/* tanh without the aliasing (first-order antiderivative anti-aliasing): the drive clips hard at high notes */
struct TanhAA {
    float xp = 0.0f, Fp = 0.0f;
    static inline float lc(float x) { const float a = std::fabs(x); return a + std::log1p(std::exp(-2.0f * a)) - 0.69314718f; }
    inline float run(float x)
    {
        const float F = lc(x), dx = x - xp;
        const float y = std::fabs(dx) > 1e-4f ? (F - Fp) / dx : std::tanh(0.5f * (x + xp));
        xp = x; Fp = F;
        return y;
    }
};

struct Ladder {
    float s[4] = {}, y = 0.0f;
    void clear() { std::memset(s, 0, sizeof s); y = 0.0f; }
    inline float run(float x, float G, float k)
    {
        float in = softT(x - k * y);
        for (int i = 0; i < 4; i++) {
            float v = (softT(in) - softT(s[i])) * G;
            float o = v + s[i];
            s[i] = flushDn(o + v);
            in = o;
        }
        y = in;
        return y;
    }
};

/* ------------------------------------------------------------ the envelopes --- */
/* fast and snappy as the classic's: the attack runs at a target above the top (an RC charging), decay and release fall
 * exponentially; times from under a millisecond to several seconds */
struct Env {
    float v = 0.0f, aK = 0.01f, dK = 0.001f, rK = 0.001f, sus = 0.7f;
    int stage = 0;                                                         /* 0 idle, 1 attack, 2 decay/sustain, 3 release */
    inline void gateOn() { stage = 1; }
    inline void gateOff() { if (stage != 0) stage = 3; }
    inline float tick()
    {
        switch (stage) {
        case 1:
            v += (1.35f - v) * aK;
            if (v >= 1.0f) { v = 1.0f; stage = 2; }
            break;
        case 2: v += (sus - v) * dK; break;
        case 3:
            v += (0.0f - v) * rK;
            if (v < 1e-5f) { v = 0.0f; stage = 0; }
            break;
        default: break;
        }
        return v;
    }
    void set(float a, float d, float s, float r, float sr, float scale)
    {
        const float tA = 0.0005f * std::pow(8000.0f, a) * scale;            /* 0.5 ms .. 4 s */
        const float tD = 0.002f * std::pow(5000.0f, d) * scale;             /* 2 ms .. 10 s */
        const float tR = 0.002f * std::pow(5000.0f, r) * scale;
        aK = 1.0f - std::exp(-1.5f / (tA * sr));
        dK = 1.0f - std::exp(-3.5f / (tD * sr));
        rK = 1.0f - std::exp(-3.5f / (tR * sr));
        sus = s;
    }
};

/* the driver's button: a fart instead of the voice, modelled on the real thing. A flap (the sphincter) opens once
 * per cycle and lets out a puff of air: each puff rings two body resonances (a low one ~120-260 Hz, a mid one
 * ~350-700 Hz) and has a short hiss of air with it. The pressure behind it rises, wobbles and dies away; the flap
 * buzzes faster when the pressure is high, never exactly in time (jitter), never equally loud (shimmer), and when
 * the pressure drops below what keeps it shut it sputters or only hisses. All of it muffled, as through clothes.
 * Every note picks one of five kinds at random, with its own numbers */
struct Fart {
    int kind = 0;
    float t = 0.0f, dur = 1.0f, f0 = 80.0f, ph = 0.0f, jit = 1.0f, jitAmt = 0.08f, rise = 0.02f, fallPow = 1.0f;
    float wob = 1.0f, wobT = 1.0f, wobN = 0.0f, wobRate = 25.0f, wobDepth = 0.1f, tens = 1.0f, tensT = 1.0f, tensEnd = 1.0f;
    float wet = 0.2f, thr = 0.06f, hiss = 0.0f, hissE = 0.0f, rel = 1.0f, drive = 1.0f, gain = 1.0f;
    float fr1 = 180.0f, fr2 = 500.0f, q1 = 6.0f, q2 = 4.0f, lpHz = 1400.0f;
    float a1 = 0, a2 = 0, b1 = 0, y11 = 0, y12 = 0, c1 = 0, c2 = 0, d1 = 0, y21 = 0, y22 = 0, lp1 = 0, lp2 = 0, lpK = 0.2f, srd = 48000.0f;
    bool on = false;
    static float r01(uint32_t &s) { s = s * 1664525u + 1013904223u; return (float)(s >> 8) * (1.0f / 16777216.0f); }
    static void reso(float f, float q, float sr, float &A1, float &A2, float &B)
    {
        const float r = std::exp(-3.14159265f * f / (q * sr)), w = 6.2831853f * f / sr;
        A1 = 2.0f * r * std::cos(w); A2 = -r * r; B = (1.0f - r * r) * 0.5f;
    }
    void start(int note, uint32_t &s, float sr)
    {
        static std::atomic<uint32_t> calls{0};                         /* (a new one every time, in every instance) */
        s ^= (++calls) * 0x9E3779B9u + (uint32_t)note * 7919u;
        r01(s);
        kind = (int)(r01(s) * 5.0f) % 5;
        auto rr = [&](float a, float b) { return a + (b - a) * r01(s); };
        const float k = std::pow(2.0f, (float)(note - 60) / 30.0f);    /* (the keys move it a little) */
        switch (kind) {
        case 0: /* the classic: a firm "brrp", quick rise, dies away */
            dur = rr(0.35f, 0.7f); f0 = rr(70, 110); jitAmt = 0.07f; rise = 0.012f; fallPow = 1.6f; wobRate = rr(14, 24); wobDepth = 0.12f;
            tensEnd = rr(1.0f, 1.4f); wet = 0.12f; thr = 0.05f; fr1 = rr(150, 210); fr2 = rr(420, 560); q1 = 7; q2 = 5; lpHz = 1500; drive = 1.6f; break;
        case 1: /* the squeaker: tight, high, long, gets tighter */
            dur = rr(0.9f, 1.8f); f0 = rr(150, 230); jitAmt = 0.035f; rise = 0.04f; fallPow = 0.8f; wobRate = rr(5, 9); wobDepth = 0.18f;
            tensEnd = rr(1.3f, 1.9f); wet = 0.04f; thr = 0.04f; fr1 = rr(240, 320); fr2 = rr(600, 800); q1 = 9; q2 = 7; lpHz = 2200; drive = 1.3f; break;
        case 2: /* the wet one: low, loose, sputtering */
            dur = rr(0.6f, 1.2f); f0 = rr(45, 70); jitAmt = 0.22f; rise = 0.008f; fallPow = 1.2f; wobRate = rr(18, 32); wobDepth = 0.55f;
            tensEnd = rr(0.9f, 1.2f); wet = 0.6f; thr = 0.16f; fr1 = rr(120, 170); fr2 = rr(350, 450); q1 = 4; q2 = 3; lpHz = 1100; drive = 2.2f; break;
        case 3: /* the long rumble: deep, slow, rolling */
            dur = rr(1.4f, 2.4f); f0 = rr(38, 55); jitAmt = 0.1f; rise = 0.06f; fallPow = 0.9f; wobRate = rr(4, 8); wobDepth = 0.35f;
            tensEnd = rr(1.1f, 1.6f); wet = 0.2f; thr = 0.07f; fr1 = rr(110, 150); fr2 = rr(320, 420); q1 = 6; q2 = 4; lpHz = 900; drive = 2.0f; break;
        default: /* the stutter: pfft-pfft-prrt, pressure in bursts */
            dur = rr(0.6f, 1.1f); f0 = rr(80, 130); jitAmt = 0.12f; rise = 0.005f; fallPow = 1.0f; wobRate = rr(6, 11); wobDepth = 0.95f;
            tensEnd = rr(1.0f, 1.5f); wet = 0.3f; thr = 0.25f; fr1 = rr(160, 230); fr2 = rr(450, 650); q1 = 6; q2 = 4; lpHz = 1300; drive = 1.8f; break;
        }
        f0 *= k;
        srd = sr;
        reso(fr1, q1, sr, a1, a2, b1);
        reso(fr2, q2, sr, c1, c2, d1);
        lpK = 1.0f - std::exp(-6.2831853f * lpHz / sr);
        gain = 6.0f * std::sqrt(q1 * 0.25f);
        t = 0.0f; ph = 0.0f; jit = 1.0f; wob = 1.0f; wobT = 1.0f; wobN = 0.0f; tens = 1.0f; tensT = 1.0f;
        y11 = y12 = y21 = y22 = lp1 = lp2 = 0.0f; hissE = 0.0f; rel = 1.0f;
        on = true;
    }
    inline float tick(bool gate, float sr, uint32_t &s)
    {
        if (!on) return 0.0f;
        const float x = t / dur;
        t += 1.0f / sr;
        if (!gate) rel -= 1.0f / (0.06f * sr);                           /* (let go: gone in 60 ms, a squeeze) */
        if (x >= 1.0f || rel <= 0.0f) { on = false; return 0.0f; }
        /* the pressure: a quick rise, a fall shaped per kind, wobbling at random (the gut pushes unevenly) */
        float pr = std::min(1.0f, t / rise) * std::pow(1.0f - x, fallPow) * std::max(0.0f, rel);
        wobN += wobRate / sr;
        if (wobN >= 1.0f) { wobN -= 1.0f; wobT = 1.0f - wobDepth * r01(s); tensT = 1.0f + 0.12f * (r01(s) - 0.5f); }
        wob += (wobT - wob) * (60.0f / sr);
        tens += (tensT - tens) * (8.0f / sr);
        pr *= wob;
        /* the flap: faster with more pressure, tighter towards the end */
        const float tight = tens * (1.0f + (tensEnd - 1.0f) * x);
        const float f = f0 * tight * (0.7f + 0.5f * std::sqrt(std::max(0.0f, pr))) * jit;
        float exc = 0.0f;
        const bool buzz = pr > thr;
        if (buzz) {
            ph += f / sr;
            if (ph >= 1.0f) {
                ph -= 1.0f;
                jit = 1.0f + jitAmt * (2.0f * r01(s) - 1.0f);
                const float shimmer = 0.6f + 0.8f * r01(s);
                exc = (pr - thr) * shimmer;                                   /* (a puff) */
                hissE = std::max(hissE, wet * pr * shimmer);                  /* (and its splutter) */
            }
        } else {
            ph = 0.9f;                                                        /* (shut: the next opening comes at once) */
        }
        /* the air: a hiss with every puff, a little leak while it's shut */
        hissE *= 1.0f - 600.0f / sr;
        hiss += ((r01(s) * 2.0f - 1.0f) - hiss) * 0.7f;
        const float air = hiss * (hissE + (buzz ? 0.0f : 0.05f * pr));
        /* the body: two resonances rung by the puffs; the air goes mostly through the upper one */
        const float in1 = exc * gain, in2 = exc * gain * 0.6f + air * 2.0f;
        const float y1 = a1 * y11 + a2 * y12 + b1 * in1;
        y12 = y11; y11 = y1;
        const float y2 = c1 * y21 + c2 * y22 + d1 * in2;
        y22 = y21; y21 = y2;
        float y = std::tanh((y1 + 0.7f * y2 + air * 0.15f) * drive) / drive;
        /* through clothes: muffled */
        lp1 += (y - lp1) * lpK;
        lp2 += (lp1 - lp2) * lpK;
        return lp2 * 2.2f;
    }
};

struct Voice {
    bool gate = false, glideNow = false;
    int note = 60;
    float vel = 1.0f, pitch = 60.0f, genv = 0.0f, ldel = 1.0f;
    uint32_t age = 0;
    Env e1, e2;
    Fart fart;
    Core vco;
    Ladder lp;
    HalfBand hb;
    float nlp = 0.0f, dcX = 0.0f, dcY = 0.0f, cutSm = 80.0f, panL = 0.707f, panR = 0.707f, detune = 0.0f;
    float drift = 0.0f, driftT = 0.0f;
    float nLo = 0.0f, nAud = 0.0f, nCv = 0.0f;
    TanhAA aaPre, aaPost;
    float acX = 0.0f, acY = 0.0f;                                         /* (the coupling cap between filter and VCA) */                                                 /* (the DRIVE's two stages) */                           /* (the noise circuit: one source for the mixer and the modulator) */
    int driftN = 0;
    uint32_t rng = 0x9E3779B9u;
    bool sounding() const { return gate || e1.stage != 0 || e2.stage != 0 || genv > 1e-5f || fart.on; }
};
} // namespace

struct Engine::Impl {
    Voice v[NVOICE];
    swtd_vcm_card_t vcm[NVOICE];
    Finish finish;
    Space space;
    uint32_t clock = 0;
    /* the keys: held (in the order played), under the sustain pedal */
    int held[16] = {}, nHeld = 0;
    int latch[16] = {}, nLatch = 0;                                      /* (the arp's chord under HOLD: stays after the keys are up) */
    bool susp[128] = {};
    bool sus = false;
    /* MIDI controllers */
    float bend = 0.0f, mod = 0.0f, at = 0.0f, cc74 = 0.5f;
    /* the LFO (one for all voices, as on the panel) */
    float lph = 0.0f, lval = 0.0f, lsh = 0.0f, lhz = 1.0f;
    int ldiv = 2;
    /* the arpeggio */
    int arp[16] = {}, nArp = 0, arpI = -1, arpDir = 1;
    /* the sequence */
    bool run = false, rec = false;
    int recPos = 0, recN = 0, transpose = 0;
    /* the clock */
    bool wasRunning = false;
    double freePos = 0.0;
    long lastStep = -1;
    int stepIdx = -1, playing = -1, arpStep = 0;
    bool trigBtn = false;
    int chgI[32] = {}, chgV[32] = {}, nChg = 0;
    double hostPpq = 0.0, hostBpm = 120.0;
    bool hostPlaying = false;
    float clockPh = 0.0f, srOS = 88200.0f;
    /* the controls, eased (12 ms, two stages for the cutoff): a host's block-rate automation and a fader's steps glide, no zipper */
    float sCut[2] = {-1.0f, 0.0f}, sRes = 0.0f, sDrive = 0.0f, sLv[5] = {};
    int quiet = 0;
    uint32_t rng = 12345u;
    float dcX[2] = {}, dcY[2] = {}, lim = 1.0f, hfLp[2] = {}, hfEnv = 0.0f, meter = 0.0f;
};

Engine::Engine()
{
    { Program p; programInit(p); prog = p; };
    d = new Impl();
    for (int i = 0; i < NVOICE; i++) d->v[i].rng = 0x9E3779B9u * (uint32_t)(i + 1);
    setVcm(0.5f);
}
Engine::~Engine() { delete d; }

void Engine::prepare(double s)
{
    sr = (float)s;
    d->srOS = sr * (float)OS;
    d->finish.prepare(s);
    d->space.prepare(sr);
    panic();
}

void Engine::setVcm(float amount) { swtd_vcm_make(d->vcm, NVOICE, 1, swtd_vcm_seed("gelenkbusfahrer"), amount); }

void Engine::setProgram(const Program &p)
{
    const bool reset = p.p[P_MODE] != prog.p[P_MODE];
    prog = p;
    if (reset) allOff();
}

static void rebuildArp(Engine::Impl &D, const Live &P);
void Engine::setParam(int p, float v)
{
    if (p < 0 || p >= NPARAM || prog.p[p] == v) return;
    prog.set(p, v);
    if (p == P_MODE) allOff();
    if (p == P_HOLD) {                                                   /* (on: the keys held now are the chord) */
        if (v) { std::memcpy(d->latch, d->held, sizeof(int) * (size_t)d->nHeld); d->nLatch = d->nHeld; }
        rebuildArp(*d, prog);
    }
}

void Engine::setStep(int i, int v)
{
    if (i >= 0 && i < NSTEP) prog.step[i] = (int8_t)v;
}
void Engine::setStepVel(int i, int v)
{
    if (i >= 0 && i < NSTEP) prog.vel[i] = (int8_t)std::clamp(v, 1, 127);
}

int Engine::takeStepChange(int &value)
{
    if (d->nChg == 0) return -1;
    int i = d->chgI[0];
    value = d->chgV[0];
    d->nChg--;
    for (int k = 0; k < d->nChg; k++) { d->chgI[k] = d->chgI[k + 1]; d->chgV[k] = d->chgV[k + 1]; }
    return i;
}

/* ============================================================== the voices: start, stop === */
/* (the arpeggio and the sequence play one line: in POLY they use the first voice) */
static int voiceMode(const Live &) { return VO_MONO; }   /* (a mono synth, as the original) */

/* the LFO's retrigger: ON every new key, OFF only the first after all were up, FREE never */
static void lfoKey(Engine::Impl &D, const Live &P, bool first)
{
    const int r = P.p[P_LRETRIG];
    if (r == LR_ON || (r == LR_OFF && first)) D.lph = 0.0f;
}

static void startVoice(Engine::Impl &D, const Live &P, Voice &h, int note, float vel, bool legato)
{
    const int porta = P.p[P_PORTA];
    h.glideNow = porta == PO_ON || (porta == PO_AUTO && legato);
    if (!h.glideNow) h.pitch = (float)note;
    h.note = note;
    h.vel = vel;
    h.age = ++D.clock;
    if (!legato || P.p[P_E1RETRIG]) h.e1.gateOn();
    if (!legato || P.p[P_E2RETRIG]) h.e2.gateOn();
    if (P.p[P_FART] && (!legato || !h.fart.on)) h.fart.start(note, h.rng, D.srOS * 0.5f);
    if (!legato) {
        h.gate = true;
        if (P.p[P_LDELAY] > 0) h.ldel = 0.0f;
    }
}
static void stopVoice(Voice &h)
{
    h.gate = false;
    h.e1.gateOff();
    h.e2.gateOff();
}

/* mono and unison: one line (unison: all six voices on it) */
static void lineOn(Engine::Impl &D, const Live &P, int note, float vel)
{
    const bool uni = voiceMode(P) == VO_UNISON;
    const bool legato = D.v[0].gate;
    lfoKey(D, P, !legato);
    for (int i = 0; i < (uni ? NVOICE : 1); i++) startVoice(D, P, D.v[i], note, vel, legato);
}
static void lineOff(Engine::Impl &D)
{
    for (auto &h : D.v) stopVoice(h);
}
/* poly: the same key's voice, a free one (the quietest), else the oldest */
static void polyOn(Engine::Impl &D, const Live &P, int note, float vel)
{
    int best = -1;
    for (int i = 0; i < NVOICE; i++)
        if (D.v[i].gate && D.v[i].note == note) best = i;
    if (best < 0) {
        float lowest = 1e9f;
        for (int i = 0; i < NVOICE; i++)
            if (!D.v[i].gate) {
                float l = D.v[i].e2.v + D.v[i].genv + (float)D.v[i].age * 1e-9f;
                if (l < lowest) { lowest = l; best = i; }
            }
    }
    if (best < 0) {
        uint32_t oldest = 0xffffffffu;
        for (int i = 0; i < NVOICE; i++)
            if (D.v[i].age < oldest) { oldest = D.v[i].age; best = i; }
    }
    bool any = false;
    for (auto &h : D.v) any |= h.gate;
    lfoKey(D, P, !any);
    startVoice(D, P, D.v[best], note, vel, false);
}
static void polyOff(Engine::Impl &D, int note)
{
    for (auto &h : D.v)
        if (h.gate && h.note == note) stopVoice(h);
}

static void clockNote(Engine::Impl &D, const Live &P, int note, float vel)
{
    D.playing = std::clamp(note, 0, 127);
    lineOn(D, P, D.playing, vel);
}

static bool clockActive(const Engine::Impl &D, const Live &P)
{
    if (D.rec) return false;
    const int mode = P.p[P_MODE];
    if (mode == MD_ARP) return D.nArp > 0;
    if (mode == MD_SEQ) return D.run || D.nHeld > 0 || D.trigBtn;
    return false;
}

static void rebuildArp(Engine::Impl &D, const Live &P)
{
    const bool hold = P.p[P_HOLD] != 0;
    const int *src = hold ? D.latch : D.held;
    int n = hold ? D.nLatch : D.nHeld;
    if (n == 0) { D.nArp = 0; return; }
    int base[16];
    std::memcpy(base, src, sizeof(int) * (size_t)n);
    std::sort(base, base + n);
    const int oct = std::clamp((int)P.p[P_ARPOCT], 1, 3);
    int m = 0;
    for (int o = 0; o < oct; o++)
        for (int i = 0; i < n && m < 16; i++) D.arp[m++] = base[i] + 12 * o;
    D.nArp = m;
    if (D.arpI >= m) D.arpI = m - 1;
}

static int arpNext(Engine::Impl &D, const Live &P)
{
    const int n = D.nArp;
    if (n <= 0) return -1;
    auto bounce = [&](int startDir) {
        if (n == 1) { D.arpI = 0; return; }
        if (D.arpI < 0) { D.arpI = startDir > 0 ? 0 : n - 1; D.arpDir = startDir; return; }
        D.arpI += D.arpDir;
        if (D.arpI >= n) { D.arpI = n - 2; D.arpDir = -1; }
        if (D.arpI < 0) { D.arpI = 1; D.arpDir = 1; }
    };
    switch ((int)P.p[P_ARPMODE]) {
    case AM_DOWN: D.arpI = D.arpI <= 0 ? n - 1 : D.arpI - 1; break;
    case AM_DOWNUP: bounce(-1); break;
    case AM_UPDOWN: bounce(1); break;
    case AM_RANDOM: D.arpI = (int)(rndU(D.rng) % (uint32_t)n); break;
    default: D.arpI = (D.arpI + 1) % n; break;
    }
    return D.arp[D.arpI];
}

static void recordStep(Engine::Impl &D, Engine &E, int value)
{
    if (D.recPos >= NSTEP) D.recPos = 0;
    E.setStep(D.recPos, value);
    if (D.nChg < 32) { D.chgI[D.nChg] = D.recPos; D.chgV[D.nChg] = value; D.nChg++; }
    D.recPos++;
    D.recN = std::min(NSTEP, D.recN + 1);
}

/* ========================================================================== MIDI === */
void Engine::noteOn(int, int note, float vel)
{
    Impl &D = *d;
    if (note < 0 || note > 127) return;
    D.susp[note] = false;
    for (int i = 0; i < D.nHeld; i++)
        if (D.held[i] == note) { std::memmove(D.held + i, D.held + i + 1, sizeof(int) * (size_t)(D.nHeld - i - 1)); D.nHeld--; break; }
    if (D.nHeld == 16) { std::memmove(D.held, D.held + 1, sizeof(int) * 15); D.nHeld--; }
    const bool first = D.nHeld == 0;
    D.held[D.nHeld++] = note;
    const int mode = prog.p[P_MODE];
    if (D.rec) {
        recordStep(D, *this, note);
        lineOn(D, prog, note, vel);
        return;
    }
    if (mode == MD_ARP) {
        if (prog.p[P_HOLD]) {
            if (first) D.nLatch = 0;                                      /* (a new chord replaces the old one) */
            bool in = false;
            for (int i = 0; i < D.nLatch; i++) in |= D.latch[i] == note;
            if (!in && D.nLatch < 16) D.latch[D.nLatch++] = note;
        }
        rebuildArp(D, prog);
        return;
    }
    if (mode == MD_SEQ) {
        D.transpose = note - 60;
        return;
    }
    if (voiceMode(prog) == VO_POLY) polyOn(D, prog, note, vel);
    else lineOn(D, prog, note, vel);
}

void Engine::noteOff(int, int note)
{
    Impl &D = *d;
    if (note < 0 || note > 127) return;
    if (D.sus) { D.susp[note] = true; return; }
    int at = -1;
    for (int i = 0; i < D.nHeld; i++)
        if (D.held[i] == note) at = i;
    if (at < 0) return;
    const bool wasTop = at == D.nHeld - 1;
    std::memmove(D.held + at, D.held + at + 1, sizeof(int) * (size_t)(D.nHeld - at - 1));
    D.nHeld--;
    const int mode = prog.p[P_MODE];
    if (D.rec) {
        if (D.nHeld == 0) lineOff(D);
        return;
    }
    if (mode == MD_ARP) { if (!prog.p[P_HOLD]) rebuildArp(D, prog); return; }   /* (under HOLD the chord stays whole) */
    if (mode == MD_SEQ) {
        if (D.nHeld > 0) D.transpose = D.held[D.nHeld - 1] - 60;
        return;
    }
    if (voiceMode(prog) == VO_POLY) { polyOff(D, note); return; }
    if (!wasTop) return;
    if (D.nHeld > 0) lineOn(D, prog, D.held[D.nHeld - 1], D.v[0].vel);   /* back to the key still held */
    else lineOff(D);
}

int Engine::lineNote() const { return d->playing; }
void Engine::bend(int, float v) { d->bend = v; }
void Engine::modWheel(int, float v) { d->mod = v; }
void Engine::pressure(int, float v) { d->at = v; }
void Engine::cutoffCC(int, float v) { d->cc74 = v; }
void Engine::sustain(int, bool on)
{
    d->sus = on;
    if (!on)
        for (int n = 0; n < 128; n++)
            if (d->susp[n]) { d->susp[n] = false; noteOff(1, n); }
}
void Engine::allOff()
{
    Impl &D = *d;
    D.nHeld = 0;
    std::memset(D.susp, 0, sizeof D.susp);
    D.nArp = 0;
    D.arpI = -1;
    D.run = D.rec = D.trigBtn = false;
    D.playing = -1;
    D.lastStep = -1;
    lineOff(D);
}
void Engine::panic()
{
    allOff();
    for (auto &h : d->v) {
        h.e1 = Env();
        h.e2 = Env();
        h.genv = 0.0f;
        h.lp.clear();
        h.vco.clear();
        h.hb = HalfBand();
    }
    d->bend = d->mod = d->at = 0.0f;
    d->cc74 = 0.5f;
    d->lim = 1.0f;
    d->hfEnv = 0.0f;
    d->finish.clear();
    d->space.clear();
    for (int c = 0; c < 2; c++) d->dcX[c] = d->dcY[c] = d->hfLp[c] = 0.0f;
}

void Engine::host(bool playing, double ppq, double bpm)
{
    d->hostPlaying = playing;
    d->hostPpq = ppq;
    if (bpm > 20.0 && bpm < 999.0) d->hostBpm = bpm;
}

void Engine::button(int b)
{
    Impl &D = *d;
    switch (b) {
    case B_RUN:
        if (prog.p[P_MODE] == MD_ARP) {
            if (D.nHeld == 0) { D.nArp = 0; if (D.playing >= 0) lineOff(D); D.playing = -1; }
        } else {
            D.run = !D.run;
            if (!D.run && D.playing >= 0) { lineOff(D); D.playing = -1; }
        }
        break;
    case B_REC:
        if (D.rec) {
            D.rec = false;
            if (D.recN > 0 && D.nChg < 32) { D.chgI[D.nChg] = NSTEP; D.chgV[D.nChg] = D.recN; D.nChg++; prog.p[P_SEQLEN] = (int16_t)D.recN; }
            lineOff(D);
        } else {
            D.rec = true;
            D.run = false;
            D.recPos = 0;
            D.recN = 0;
            if (D.playing >= 0) { lineOff(D); D.playing = -1; }
        }
        break;
    case B_REST: if (D.rec) recordStep(D, *this, ST_REST); break;
    case B_TIE: if (D.rec) recordStep(D, *this, ST_TIE); break;
    case B_CLEAR:
        for (int i = 0; i < NSTEP; i++) prog.step[i] = ST_REST;
        if (D.nChg < 32) { D.chgI[D.nChg] = -2; D.chgV[D.nChg] = 0; D.nChg++; }
        break;
    case B_TRIG_DOWN:
        if (prog.p[P_MODE] == MD_SEQ) D.trigBtn = true;
        else if (prog.p[P_MODE] == MD_OFF) lineOn(D, prog, 48, 0.85f);
        break;
    case B_TRIG_UP:
        D.trigBtn = false;
        if (prog.p[P_MODE] == MD_OFF && D.nHeld == 0) lineOff(D);
        break;
    default: break;
    }
}

/* ======================================================================= the sound === */
void Engine::render(const float *, const float *, float *L, float *R, int n, float *const *chOut)
{
    Impl &D = *d;
    const Live &P = prog;
    const bool clockFree = P.p[P_INTCLOCK] != 0 || !D.hostPlaying;
    const double bpm = P.p[P_INTCLOCK] ? (double)P.p[P_TEMPO] : D.hostBpm;
    const float mtune = bip(P, P_MTUNE);
    const float bendRange = (float)P.p[P_BENDRANGE];
    const int spq = SPQ[std::clamp((int)P.p[P_RATE], 0, NRATE - 1)];
    const float gateLen = 0.05f + 0.95f * knob(P, P_GATELEN);
    const int seqLen = std::clamp((int)P.p[P_SEQLEN], 1, NSTEP);
    const int vmode = P.p[P_VMODE], vmodeV = voiceMode(P);
    const bool fartOn = P.p[P_FART] != 0;
    const int nv = vmodeV == VO_MONO ? 1 : NVOICE;

    D.clockPh += (float)(bpm / 60.0 * (double)n / (double)sr);
    D.clockPh -= std::floor(D.clockPh);
    clockShow = (P.p[P_MODE] != MD_OFF || P.p[P_LSYNC]) && D.clockPh < 0.2f;
    keysShow = D.nHeld;

    bool anySound = vmode == VM_DRONE || vmode == VM_CYCLE || clockActive(D, P) || D.space.tail() > 1e-5f;
    for (int i = 0; i < NVOICE; i++) anySound |= D.v[i].sounding();
    if (!anySound && D.quiet > (int)sr) {
        std::fill(L, L + n, 0.0f);
        std::fill(R, R + n, 0.0f);
        if (chOut && chOut[0]) std::fill(chOut[0], chOut[0] + n, 0.0f);
        envShow = 0.0f;
        gateShow = runShow = false;
        recShow = D.rec;
        stepShow = D.rec ? D.recPos : -1;
        recNShow = D.recN;
        meterLvl = D.meter *= 0.5f;
        D.wasRunning = false;
        return;
    }
    D.quiet = anySound ? 0 : D.quiet + n;
    std::fill(L, L + n, 0.0f);
    std::fill(R, R + n, 0.0f);

    for (int at = 0; at < n; at += BLOCK) {
        const int m = std::min(BLOCK, n - at);
        /* ---- the clock: the arpeggio's and the sequence's steps */
        const bool running = clockActive(D, P);
        if (running && !D.wasRunning) { D.freePos = 0.0; D.lastStep = -1; D.arpI = -1; D.arpDir = 1; D.stepIdx = -1; D.arpStep = 0; }
        if (!running && D.wasRunning && D.playing >= 0) {
            if (P.p[P_MODE] != MD_OFF || D.nHeld == 0) lineOff(D);
            D.playing = -1;
        }
        D.wasRunning = running;
        if (running) {
            double pos;
            if (!clockFree) pos = (D.hostPpq + (double)at / (double)sr * bpm / 60.0) * (double)spq;
            else { pos = D.freePos; D.freePos += (double)m / (double)sr * bpm / 60.0 * (double)spq; }
            const long st = (long)std::floor(pos);
            const double frac = pos - (double)st;
            if (st != D.lastStep) {
                D.lastStep = st;
                if (P.p[P_MODE] == MD_ARP) {
                    /* TRIGGER EDIT: a sixteenth off is a rest (the arpeggio waits, its order goes on at the next) */
                    const int t = D.arpStep++ & 15;
                    if (!((P.arpTrig >> t) & 1u)) { if (D.playing >= 0) { lineOff(D); D.playing = -1; } }
                    else {
                        int note = arpNext(D, P);
                        if (note >= 0) { if (D.playing >= 0) lineOff(D); clockNote(D, P, note, t % 4 == 0 ? 0.95f : 0.82f); }
                    }
                } else {
                    D.stepIdx = clockFree ? (D.stepIdx + 1) % seqLen : (int)(((st % seqLen) + seqLen) % seqLen);
                    const int v = P.step[D.stepIdx];
                    if (v == ST_REST) { if (D.playing >= 0) { lineOff(D); D.playing = -1; } }
                    else if (v != ST_TIE) { if (D.playing >= 0) lineOff(D); clockNote(D, P, v + D.transpose, (float)std::clamp((int)P.vel[D.stepIdx], 1, 127) / 127.0f); }
                }
            }
            if (D.playing >= 0 && frac >= gateLen && D.v[0].gate) {
                bool tieNext = P.p[P_MODE] == MD_SEQ && D.stepIdx >= 0 && P.step[(D.stepIdx + 1) % seqLen] == ST_TIE;
                if (!tieNext) lineOff(D);
            }
        }
        runShow = running;

        /* ---- the control rate */
        const bool merge = P.p[P_ENVMERGE] != 0;
        const float spread = vmodeV == VO_UNISON ? 0.0f : 0.0f;
        for (int i = 0; i < nv; i++) {
            Voice &h = D.v[i];
            const auto &cd = D.vcm[i];
            if (merge) h.e1.set(knob(P, P_A2), knob(P, P_D2), knob(P, P_S2), knob(P, P_R2), sr, cd.env);
            else h.e1.set(knob(P, P_A1), knob(P, P_D1), knob(P, P_S1), knob(P, P_R1), sr, cd.env);
            h.e2.set(knob(P, P_A2), knob(P, P_D2), knob(P, P_S2), knob(P, P_R2), sr, cd.env);
            /* unison: the voices fanned out in pitch and across the stereo; poly: a little apart */
            const float pos = nv > 1 ? ((float)i / (float)(nv - 1)) * 2.0f - 1.0f : 0.0f;
            h.detune = spread * 0.35f * pos;                                   /* (up to +-35 cents) */
            const float pan = vmodeV == VO_UNISON ? pos * (0.3f + 0.6f * spread) : vmodeV == VO_POLY ? pos * 0.25f : 0.0f;
            const float th = (pan + 1.0f) * 0.25f * PI;
            h.panL = std::cos(th);
            h.panR = std::sin(th);
        }
        const float gl = knob(P, P_GLIDE);
        const float glK = gl <= 0.001f ? 1.0f : 1.0f - std::exp(-1.0f / (0.0015f * std::pow(1000.0f, gl) * sr));   /* (up to ~5 s) */
        if (P.p[P_LSYNC]) {
            int dv = std::min(7, (int)(knob(P, P_LRATE) * 8.0f));
            if (D.lph < 0.02f) D.ldiv = dv;
            D.lhz = (float)(bpm / 60.0) * DIV[D.ldiv];
        } else
            D.lhz = 0.1f * std::pow(P.p[P_AUDIORATE] ? 2000.0f : 300.0f, knob(P, P_LRATE));   /* 0.1..30 Hz, AUDIO RATE 0.1..200 Hz */
        const float lfoInc = D.lhz / sr;
        const float delK = knob(P, P_LDELAY) < 0.01f ? 1.0f : 1.0f / (knob(P, P_LDELAY) * 3.0f * sr);
        const int lw = P.p[P_LWAVE];
        const float lvP = knob(P, P_PULSE), lvS = knob(P, P_SAW), lvT = knob(P, P_TRI), lvB = knob(P, P_SUB), lvN = knob(P, P_NOISE);
        const int subT = P.p[P_SUBTYPE];
        const int range = P.p[P_RANGE];
        const float rangeSemi = range == RG_16 ? -12.0f : range == RG_8 ? 0.0f : range == RG_4 ? 12.0f : 24.0f;
        const float sk = 1.0f - std::exp(-1.0f / (0.012f * sr));
        const float mv = knob(P, P_MVOL), mg = mv * mv * 1.3f * (nv > 1 ? 0.55f : 1.0f);
        const float vmod = knob(P, P_VMOD), venv = knob(P, P_VENV), pwm = knob(P, P_PWM), fenv = knob(P, P_FENV), fmod = knob(P, P_FMOD);
        const float fenvMore = swtd_reach_more(&ENV_REACH, (float)P.p[P_FENV]);
        const int psrc = P.p[P_PWMSRC];
        const float track = knob(P, P_TRACK);
        const float tgCut = knob(P, P_CUT), tgRes = knob(P, P_RES), tgDrive = knob(P, P_DRIVE);
        const float tgLv[5] = {lvP, lvS, lvT, lvB, lvN};
        if (D.sCut[0] < 0.0f) { D.sCut[0] = D.sCut[1] = tgCut; D.sRes = tgRes; D.sDrive = tgDrive; for (int k = 0; k < 5; k++) D.sLv[k] = tgLv[k]; }
        const float modLfo = knob(P, P_MODLFO), bvcf = knob(P, P_BVCF);

        for (int s = 0; s < m; s++) {
            const int si = at + s;
            D.sCut[0] += (tgCut - D.sCut[0]) * sk;
            D.sCut[1] += (D.sCut[0] - D.sCut[1]) * sk;
            D.sRes += (tgRes - D.sRes) * sk;
            D.sDrive += (tgDrive - D.sDrive) * sk;
            for (int k = 0; k < 5; k++) D.sLv[k] += (tgLv[k] - D.sLv[k]) * sk;
            const float kRes = 4.1f * std::pow(D.sRes / 0.82f, 1.2f);
            const float comp = 1.0f + 0.3f * std::min(kRes, 4.4f);   /* (only part of the bass made up: the thinning stays) */
            const float cut0 = 15.5f + D.sCut[1] * 120.0f;
            const float dv = D.sDrive;
            /* DRIVE pushes the mix into the filter AND the filter into the VCA (as overdriving a real voice does): before the
             * filter it is asymmetric (a transistor stage: even harmonics, a growl), after it the VCA's top rounds off - so it
             * bites even with the filter nearly shut. Louder a little with more drive, as hardware is */
            const float driveG = 1.0f + dv * dv * 5.0f, driveB = 0.3f * dv, driveB0 = std::tanh(driveB), driveN = 1.0f / (1.0f + dv * dv * 3.2f);
            const float postG = 1.0f + dv * dv * 40.0f, driveC = std::pow(10.0f, (-11.3f * std::pow(std::tanh(5.0f * dv), 1.5f) + 2.0f * std::max(0.0f, dv - 0.5f)) / 20.0f);   /* (measured: about +3 dB at full drive, no pumping) */
            /* -- the LFO: triangle, square, random (sample and hold), noise - the noise raw, at the full rate (the
               classic's: a rough, breathing grain on whatever it moves), saw, sine */
            bool wrap = false;
            const float lphWas = D.lph;
            if (P.p[P_LSYNC] && D.hostPlaying && !P.p[P_INTCLOCK]) {
                double cyc = D.hostPpq * (double)DIV[D.ldiv] + (double)si / (double)sr * (double)D.lhz;
                float np = (float)(cyc - std::floor(cyc));
                wrap = np < D.lph;
                D.lph = np;
            } else {
                D.lph += lfoInc;
                if (D.lph >= 1.0f) { D.lph -= 1.0f; wrap = true; }
            }
            if (wrap) D.lsh = rndF(D.rng);
            const float triNow = D.lph < 0.5f ? 4.0f * D.lph - 1.0f : 3.0f - 4.0f * D.lph;
            switch (lw) {
            case LW_SQUARE: D.lval = D.lph < 0.5f ? 1.0f : -1.0f; break;
            case LW_SAW: D.lval = 1.0f - 2.0f * D.lph; break;
            case LW_SINE: D.lval = sinTurn(D.lph); break;
            case LW_SH: D.lval = D.lsh; break;
            case LW_NOISE: D.lval = D.v[0].nCv * 2.75f; break;                 /* (the display; the voice takes it sample by sample) */
            default: D.lval = triNow; break;
            }
            /* CYCLE: the LFO fires ENV 2, its gate half a cycle long */
            if (vmode == VM_CYCLE) {
                if (wrap) for (int i = 0; i < nv; i++) D.v[i].e2.gateOn();
                if (D.lph >= 0.5f && lphWas < 0.5f) for (int i = 0; i < nv; i++) if (!D.v[i].gate) D.v[i].e2.gateOff();
            }
            float sumL = 0.0f, sumR = 0.0f;
            for (int i = 0; i < nv; i++) {
                Voice &h = D.v[i];
                const auto &cd = D.vcm[i];
                h.ldel = minf(1.0f, h.ldel + delK);
                const float dl = h.ldel * h.ldel, lfo = D.lval * dl;
                const float vel1 = P.p[P_E1VEL] ? 0.3f + 0.7f * h.vel : 1.0f, vel2 = P.p[P_E2VEL] ? 0.3f + 0.7f * h.vel : 1.0f;
                const float env1 = h.e1.tick() * vel1, env2 = h.e2.tick();
                h.genv += ((h.gate ? 1.0f : 0.0f) - h.genv) * (h.gate ? 0.03f : 0.012f) * (44100.0f / sr);
                if (h.genv < 1e-6f) h.genv = 0.0f;
                const float amp = vmode == VM_DRONE ? 0.8f : vmode == VM_GATE ? h.genv * vel2 : env2 * vel2;
                if (--h.driftN <= 0) { h.driftN = (int)(sr * (1.5f + 2.5f * (0.5f + 0.5f * rndF(h.rng)))); h.driftT = rndF(h.rng) * 2.5f; }
                h.drift += (h.driftT - h.drift) * (1.0f / (1.2f * sr));
                if (fartOn) {                                                     /* (the driver's button) */
                    const float y = h.fart.tick(h.gate, sr, h.rng) * (0.4f + 0.6f * h.vel);
                    float yd = y - h.dcX + 0.9995f * h.dcY;
                    h.dcX = y;
                    h.dcY = flushDn(yd);
                    sumL += yd * h.panL;
                    sumR += yd * h.panR;
                    continue;
                }
                if (amp <= 1e-6f && !h.gate && h.e1.stage == 0) {
                    h.hb.down(0.0f, 0.0f);
                    continue;
                }
                /* -- the pitch */
                h.pitch += ((float)h.note - h.pitch) * (h.glideNow ? glK : 1.0f);
                float semi = h.pitch + rangeSemi + D.bend * bendRange + mtune + swtd_vcm_cents(&cd, h.pitch) * 0.01f + h.drift * 0.01f + h.detune;
                semi += venv * venv * 36.0f * env1;
                const bool noiseMod = lw == LW_NOISE;
                if (!noiseMod) semi += D.mod * modLfo * 1.5f * D.lval;
                if (!noiseMod) semi += vmod * vmod * 12.0f * lfo;
                /* -- the pulse's width: from the LFO (its triangle, as the panel says), by hand, or ENV 1 */
                const float pwAmt = psrc == PS_MAN ? pwm : psrc == PS_ENV ? pwm * env1 : pwm * (0.5f + 0.5f * triNow * dl);
                const float pw = 0.5f - 0.46f * clampf(pwAmt, 0.0f, 1.0f);
                /* -- the cutoff */
                float cutT = cut0 + cd.cutoff * 12.0f + ((float)h.note - 60.0f) * track;
                cutT += (fenv * (0.35f + 0.65f * fenv) * 84.0f + fenvMore) * env1;
                if (!noiseMod) cutT += lfo * fmod * fmod * 48.0f;
                cutT += D.bend * bvcf * 36.0f + D.at * 24.0f + (D.cc74 - 0.5f) * 72.0f;
                h.cutSm += (cutT - h.cutSm) * 0.25f;
                const float kR = clampf(kRes + cd.reso * 4.0f, 0.0f, 4.6f);
                const float hz = clampf(fastHz(semi), 2.0f, D.srOS * 0.45f);
                const float inc = hz / D.srOS;
                float os[OS];
                for (int k = 0; k < OS; k++) {
                    float sw, pl, tr, sb;
                    float incK = inc, cutK = h.cutSm;
                    /* the noise circuit, as on the classic: ONE analog noise source (a hiss with a little weight
                     * low down, its very top rolled off) feeds both the mixer's NOISE and the modulator. With the
                     * waveform on NOISE it goes into the pitch and the filter as it is, sample by sample - only
                     * through the CV path's own bandwidth (~7 kHz); the RATE has no say, as on the original */
                    const float wh = rndF(h.rng);
                    h.nLo += (wh - h.nLo) * 0.0177f;
                    h.nAud += (wh * 0.85f + h.nLo * 1.6f - h.nAud) * 0.6f;
                    h.nCv += (h.nAud - h.nCv) * 0.393f;
                    if (noiseMod) {
                        const float nz = h.nCv * 2.75f * dl;
                        incK = inc * fexp2(vmod * vmod * nz + D.mod * modLfo * 0.125f * nz);
                        cutK += nz * fmod * fmod * 48.0f;
                    }
                    h.vco.tick(clampf(incK, 1e-6f, 0.45f), pw, subT, sw, pl, tr, sb);
                    const float nzA = h.nAud * 1.08f;
                    float x = (pl - (2.0f * pw - 1.0f)) * D.sLv[0] * 0.75f   /* (the pulse AC-coupled: its width moves no DC, so no thump when the note stops) */
                         + sw * D.sLv[1] * 0.85f + tr * D.sLv[2] * 0.9f + sb * D.sLv[3] * 0.8f + nzA * D.sLv[4] * 0.9f;
                    if (dv > 1e-3f) x = (h.aaPre.run(x * driveG + driveB) - driveB0) * driveN * 1.4f;
                    const float fc = clampf(fastHz(cutK), 10.0f, D.srOS * 0.36f);
                    const float g = tanW(PI * fc / D.srOS), G = g / (1.0f + g);
                    /* the resonance gives out towards the very top, as an analogue filter's does: no piercing whistle
                     * with CUTOFF and RESONANCE all the way up (from 10 kHz to 17.5 kHz; below as before) */
                    const float tt = clampf((std::log2(fc) - 13.29f) * (1.0f / 0.81f), 0.0f, 1.0f);
                    float y = h.lp.run(x * 0.7f, G, kR * (1.0f - RES_TOP_CUT * tt * (2.0f - tt))) * comp;
                    if (dv > 1e-3f) y = h.aaPost.run(y * postG) * driveC;
                    {   /* AC-coupled into the VCA, as the hardware is: whatever DC the filter makes never reaches the
                         * output, so closing the VCA can't leave a thump behind (was: a click on release with PWM) */
                        const float ac = y - h.acX + 0.99929f * h.acY;
                        h.acX = y; h.acY = flushDn(ac); y = ac;
                    }
                    float o = amp * cd.level * y;
                    os[k] = softT(o * 0.85f) * 1.18f;                              /* (the VCA: soft at its top) */
                }
                float y = h.hb.down(os[0], os[1]);
                float yd = y - h.dcX + 0.9995f * h.dcY;
                h.dcX = y;
                h.dcY = flushDn(yd);
                sumL += yd * h.panL;
                sumR += yd * h.panR;
            }
            L[si] = sumL * mg * 1.414f;
            R[si] = sumR * mg * 1.414f;
            if (chOut && chOut[0]) chOut[0][si] = 0.5f * (L[si] + R[si]);
        }
    }
    const Voice &v0 = D.v[0];
    envShow = vmode == VM_GATE ? v0.genv : v0.e2.v;
    lfoShow = 0.5f + 0.5f * D.lval;
    gateShow = v0.gate;
    recShow = D.rec;
    stepShow = D.rec ? D.recPos : (runShow && P.p[P_MODE] == MD_SEQ ? D.stepIdx : -1);
    recNShow = D.recN;

    D.space.process(L, R, n, knob(P, P_HALL), knob(P, P_HALLTIME), knob(P, P_HALLTONE), knob(P, P_HALLSHIM));
    if (finishOn) {
        int keys = 0, low = 128;
        for (int i = 0; i < nv; i++) if (D.v[i].gate) { keys++; low = std::min(low, D.v[i].note); }
        D.finish.setContext(keys, low);
        D.finish.process(L, R, n);
    }
    /* ---- the output's guard (no NaN, no DC, a limit at -3 dBFS, the shrill highs tamed) */
    const float a5 = 1.0f - std::exp(-2.0f * PI * 5000.0f / sr);
    for (int i = 0; i < n; i++) {
        float x[2] = {L[i], R[i]};
        if (!std::isfinite(x[0]) || !std::isfinite(x[1])) {
            panic();
            x[0] = x[1] = 0.0f;
        }
        for (int c = 0; c < 2; c++) {
            float y = x[c] - D.dcX[c] + 0.9995f * D.dcY[c];
            D.dcX[c] = x[c];
            D.dcY[c] = flushDn(y);
            x[c] = y;
        }
        float hiPk = 0.0f, lo[2], hi[2];
        for (int c = 0; c < 2; c++) {
            D.hfLp[c] += (x[c] - D.hfLp[c]) * a5;
            lo[c] = D.hfLp[c];
            hi[c] = x[c] - lo[c];
            hiPk = maxf(hiPk, std::fabs(hi[c]));
        }
        D.hfEnv = hiPk > D.hfEnv ? D.hfEnv + (hiPk - D.hfEnv) * 0.05f : D.hfEnv * 0.9997f;
        float hiG = D.hfEnv > 0.35f ? 0.35f / D.hfEnv : 1.0f;
        for (int c = 0; c < 2; c++) x[c] = lo[c] + hi[c] * hiG;
        const float ceil = 0.7079f;
        float pk = maxf(std::fabs(x[0]), std::fabs(x[1]));
        float want = pk * D.lim > ceil ? ceil / pk : 1.0f;
        D.lim = want < D.lim ? want : D.lim + (1.0f - D.lim) * 0.0004f;
        L[i] = clampf(x[0] * D.lim, -ceil, ceil);
        R[i] = clampf(x[1] * D.lim, -ceil, ceil);
        D.meter = maxf(D.meter * 0.9995f, pk);
    }
    meterLvl = D.meter;
}
} // namespace gb
