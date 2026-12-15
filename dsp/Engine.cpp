/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
#include "Engine.h"
#include "Finish.h"
#include "swtd_vcm.h"
#include <algorithm>
#include <cstring>

namespace gb
{
namespace
{
constexpr int OS = 2, BLOCK = 16;
inline float knob(const Program &p, int i) { return (float)p.p[i] * 0.001f; }          /* 0..1 */
inline float bip(const Program &p, int i) { return (float)p.p[i] * 0.002f; }           /* -1..1 */
inline float curve(float a) { return a * std::fabs(a); }                                /* fine near the middle */
inline float fastHz(float semi) { return 440.0f * fexp2((semi - 69.0f) * (1.0f / 12.0f)); }

/* LFO clock divisions (cycles a quarter note: 1, 1/2, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/32) */
const float DIV[8] = {0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 8.0f};
/* the clock's steps a quarter note: 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32 */
const int SPQ[NRATE] = {1, 2, 3, 4, 6, 8};

enum Wv { W_SAW, W_SQUARE, W_TRI };

/* ------------------------------------------------------------------ the VCO --- */
/* A naive waveform made band-limited at its corners (a two-sample BLEP for the jumps); the output a sample late, so
 * the correction before a corner can still land */
struct Vco {
    float ph = 0.0f, held = 0.0f, cur = 0.0f;
    void clear() { ph = 0.0f; held = 0.0f; cur = 0.0f; }
    static inline float val(int w, float p, float pw)
    {
        if (w == W_SQUARE) return p < pw ? 1.0f : -1.0f;
        return 1.0f - 2.0f * p;                                            /* the sawtooth, falling */
    }
    inline void step(float J, float f) { held += J * (1.0f - f) * (1.0f - f) * 0.5f; cur -= J * f * f * 0.5f; }
    inline float tick(int w, float inc, float pw, bool &wrapped)
    {
        cur = 0.0f;
        wrapped = false;
        float p = ph, pn = p + inc;
        if (pn >= 1.0f) {
            float tw = (1.0f - p) / inc;
            if (w == W_SQUARE && p < pw) step(-2.0f, (pw - p) / inc);    /* (the fall, then the wrap's rise) */
            step(w == W_SAW ? 2.0f : val(w, 0.0f, pw) - val(w, 0.99999f, pw), tw);
            pn -= 1.0f;
            if (w == W_SQUARE && pn >= pw) step(-2.0f, tw + pw / inc);
            wrapped = true;
        } else if (w == W_SQUARE && p < pw && pn >= pw)
            step(-2.0f, (pw - p) / inc);
        ph = pn;
        float out = held;
        held = val(w, pn, pw) + cur;
        return out;
    }
};

/* ------------------------------------------------------------------ the VCF --- */
/* four one-poles (trapezoidal) in a loop with a saturating input: 24 dB. The resonance's feedback from the last stage,
 * one sample late at twice the rate */
struct Ladder {
    float s[4] = {}, y = 0.0f;
    void clear() { std::memset(s, 0, sizeof s); y = 0.0f; }
    inline float run(float x, float G, float k)
    {
        float in = softT(x - k * y);
        for (int i = 0; i < 4; i++) {
            float v = (in - s[i]) * G;
            float o = v + s[i];
            s[i] = flushDn(o + v);
            in = i < 3 ? softT(o * 1.05f) * (1.0f / 1.05f) : o;
        }
        y = in;
        return y;
    }
};

struct Env {
    float v = 0.0f, aK = 0.01f, dK = 0.001f, rK = 0.001f, sus = 0.7f;
    int stage = 0;                                                         /* 0 idle, 1 attack, 2 decay/sustain, 3 release */
    inline void gateOn() { stage = 1; }
    inline void gateOff() { if (stage != 0) stage = 3; }
    inline float tick()
    {
        switch (stage) {
        case 1:
            v += (1.3f - v) * aK;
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
        const float tA = 0.0006f * std::pow(16000.0f, a) * scale;          /* 0.6 ms .. 10 s */
        const float tD = 0.003f * std::pow(5000.0f, d) * scale;            /* 3 ms .. 15 s */
        const float tR = 0.003f * std::pow(5000.0f, r) * scale;
        aK = 1.0f - std::exp(-1.466f / (tA * sr));
        dK = 1.0f - std::exp(-3.0f / (tD * sr));
        rK = 1.0f - std::exp(-3.0f / (tR * sr));
        sus = s;
    }
};

struct Voice {
    bool gate = false, glideNow = false;
    int note = 60;
    float vel = 1.0f, pitch = 60.0f, glK = 1.0f;
    Env e1, e2;
    float genv = 0.0f;
    /* the LFO */
    float lph = 0.0f, lval = 0.0f, lsh = 0.0f, lhz = 1.0f, lnz = 0.0f, ldel = 1.0f, ldelK = 1.0f;
    int ldiv = 2;
    /* the sound */
    Vco saw, pul, sub;
    Ladder lp;
    HalfBand hb;
    float nlp = 0.0f;
    float dcX = 0.0f, dcY = 0.0f;
    float cutSm = 80.0f, resSm = 0.0f, volSm = 0.0f, kc[2] = {-1.0f, 0.0f}, kr1 = 0.0f;
    float lvP = 0, lvS = 0, lvB = 0, lvN = 0;                               /* the mixer, smoothed */
    float drift = 0.0f, driftT = 0.0f;
    int driftN = 0;
    uint32_t rng = 0x9E3779B9u;
};
} // namespace

struct Engine::Impl {
    Voice v;
    swtd_vcm_card_t vcm[1];
    Finish finish;
    /* the keys: held (in the order played), under the sustain pedal */
    int held[16] = {}, nHeld = 0;
    bool susp[128] = {};
    bool sus = false;
    /* MIDI controllers */
    float bend = 0.0f, mod = 0.0f, at = 0.0f, cc74 = 0.5f;
    /* the arpeggio: the notes it plays (latched with HOLD), where it is */
    int arp[16] = {}, nArp = 0, arpI = -1, arpDir = 1;
    bool latchNew = true;
    /* the sequence */
    bool run = false, rec = false;
    int recPos = 0, recN = 0, transpose = 0;
    /* the clock */
    bool wasRunning = false;
    double freePos = 0.0;
    long lastStep = -1;
    int stepIdx = -1, playing = -1;                                         /* (the note the clock plays) */
    bool trigBtn = false;
    /* step changes for the processor */
    int chgI[32] = {}, chgV[32] = {}, nChg = 0;
    double hostPpq = 0.0, hostBpm = 120.0;
    bool hostPlaying = false;
    float clockPh = 0.0f, srOS = 88200.0f;
    int quiet = 0;
    uint32_t rng = 12345u;
    float dcX[2] = {}, dcY[2] = {}, lim = 1.0f, hfLp[2] = {}, hfEnv = 0.0f, meter = 0.0f;
};

Engine::Engine()
{
    programInit(prog);
    d = new Impl();
    setVcm(0.5f);
}
Engine::~Engine() { delete d; }

void Engine::prepare(double s)
{
    sr = (float)s;
    d->srOS = sr * (float)OS;
    d->finish.prepare(s);
    panic();
}

void Engine::setVcm(float amount) { swtd_vcm_make(d->vcm, 1, 1, swtd_vcm_seed("gelenkbusfahrer"), amount); }

void Engine::setProgram(const Program &p)
{
    const bool modeChange = p.p[P_MODE] != prog.p[P_MODE];
    prog = p;
    if (modeChange) allOff();
}

void Engine::setParam(int p, int v)
{
    if (p < 0 || p >= NPARAM || prog.p[p] == v) return;
    prog.p[p] = (int16_t)v;
    if (p == P_MODE) allOff();
    if (p == P_HOLD && v == 0 && d->nHeld == 0) d->nArp = 0;
}

void Engine::setStep(int i, int v)
{
    if (i >= 0 && i < NSTEP) prog.step[i] = (int8_t)v;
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

/* ============================================================== the voice: start, stop === */
static void voiceOn(Engine::Impl &D, const Program &P, int note, float vel)
{
    Voice &h = D.v;
    const bool legato = h.gate;
    const int porta = P.p[P_PORTA];
    h.glideNow = porta == PO_ON || (porta == PO_AUTO && legato);
    if (!h.glideNow) h.pitch = (float)note;
    h.note = note;
    h.vel = vel;
    if (!legato || P.p[P_ETRIG] == ET_GATETRIG || P.p[P_ETRIG] == ET_LFO) { h.e1.gateOn(); h.e2.gateOn(); }
    if (!legato) {
        h.gate = true;
        if (P.p[P_LDELAY] > 0) h.ldel = 0.0f;
    }
}
static void voiceOff(Engine::Impl &D)
{
    Voice &h = D.v;
    h.gate = false;
    h.e1.gateOff();
    h.e2.gateOff();
}

/* the clock plays a note (or ties on): from the sequencer and the arpeggiator */
static void clockNote(Engine::Impl &D, const Program &P, int note, float vel)
{
    note = std::clamp(note, 0, 127);
    if (D.playing >= 0 && P.p[P_ETRIG] == ET_GATE) {
        /* GATE: a new step after a released one still starts the envelope (the gate closed in between) */
    }
    D.playing = note;
    voiceOn(D, P, note, vel);
}

static bool clockActive(const Engine::Impl &D, const Program &P)
{
    if (D.rec) return false;
    const int mode = P.p[P_MODE];
    if (mode == MD_ARP) return D.nArp > 0;
    if (mode == MD_SEQ) return D.run || D.nHeld > 0 || D.trigBtn;
    return false;
}

/* the arpeggio's notes: the keys held (or latched), sorted, over the octaves */
static void rebuildArp(Engine::Impl &D, const Program &P)
{
    int src[16], n = 0;
    if (D.nHeld > 0) {
        for (int i = 0; i < D.nHeld; i++) src[n++] = D.held[i];
    } else if (P.p[P_HOLD]) {
        return;                                                               /* (latched: keep what there is) */
    }
    if (n == 0) { D.nArp = 0; return; }
    const int oct = std::clamp((int)P.p[P_ARPOCT], 1, 3);
    int base[16];
    std::memcpy(base, src, sizeof(int) * (size_t)n);
    if (P.p[P_ARPMODE] != AM_ORDER) std::sort(base, base + n);
    int m = 0;
    for (int o = 0; o < oct; o++)
        for (int i = 0; i < n && m < 16; i++) D.arp[m++] = base[i] + 12 * o;
    D.nArp = m;
    if (D.arpI >= m) D.arpI = m - 1;
}

static int arpNext(Engine::Impl &D, const Program &P)
{
    const int n = D.nArp;
    if (n <= 0) return -1;
    switch (P.p[P_ARPMODE]) {
    case AM_DOWN: D.arpI = D.arpI <= 0 ? n - 1 : D.arpI - 1; break;
    case AM_UPDOWN:
        if (n == 1) { D.arpI = 0; break; }
        if (D.arpI < 0) { D.arpI = 0; D.arpDir = 1; break; }
        D.arpI += D.arpDir;
        if (D.arpI >= n) { D.arpI = n - 2; D.arpDir = -1; }
        if (D.arpI < 0) { D.arpI = 1; D.arpDir = 1; }
        break;
    case AM_RANDOM: D.arpI = (int)(rndU(D.rng) % (uint32_t)n); break;
    default: D.arpI = (D.arpI + 1) % n; break;                               /* UP, ORDER */
    }
    return D.arp[D.arpI];
}

static void recordStep(Engine::Impl &D, Engine &E, int value)
{
    const Program &P = E.program();
    if (D.recPos >= NSTEP) D.recPos = 0;
    E.setStep(D.recPos, value);
    if (D.nChg < 32) { D.chgI[D.nChg] = D.recPos; D.chgV[D.nChg] = value; D.nChg++; }
    D.recPos++;
    D.recN = std::min(NSTEP, D.recN + 1);
    (void)P;
}

/* ========================================================================== MIDI === */
void Engine::noteOn(int, int note, float vel)
{
    Impl &D = *d;
    if (note < 0 || note > 127) return;
    D.susp[note] = false;
    /* the key into the held list (to the end: the newest) */
    for (int i = 0; i < D.nHeld; i++)
        if (D.held[i] == note) { std::memmove(D.held + i, D.held + i + 1, sizeof(int) * (size_t)(D.nHeld - i - 1)); D.nHeld--; break; }
    if (D.nHeld == 16) { std::memmove(D.held, D.held + 1, sizeof(int) * 15); D.nHeld--; }
    const bool first = D.nHeld == 0;
    D.held[D.nHeld++] = note;
    const int mode = prog.p[P_MODE];
    if (D.rec) {                                                          /* recording: the key written, heard */
        recordStep(D, *this, note);
        voiceOn(D, prog, note, vel);
        return;
    }
    if (mode == MD_ARP) {
        if (first && prog.p[P_HOLD]) D.nArp = 0;                          /* (a new chord replaces the latched one) */
        rebuildArp(D, prog);
        return;
    }
    if (mode == MD_SEQ) {
        D.transpose = note - 60;
        return;
    }
    voiceOn(D, prog, note, vel);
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
        if (D.nHeld == 0) voiceOff(D);
        return;
    }
    if (mode == MD_ARP) {
        if (D.nHeld > 0 || !prog.p[P_HOLD]) rebuildArp(D, prog);
        return;
    }
    if (mode == MD_SEQ) {
        if (D.nHeld > 0) D.transpose = D.held[D.nHeld - 1] - 60;
        return;
    }
    if (!wasTop) return;
    if (D.nHeld > 0) voiceOn(D, prog, D.held[D.nHeld - 1], D.v.vel);   /* back to the key still held */
    else voiceOff(D);
}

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
    voiceOff(D);
}
void Engine::panic()
{
    allOff();
    Voice &h = d->v;
    h.e1 = Env();
    h.e2 = Env();
    h.genv = 0.0f;
    h.lp.clear();
    h.saw.clear();
    h.pul.clear();
    h.sub.clear();
    h.hb = HalfBand();
    d->bend = d->mod = d->at = 0.0f;
    d->cc74 = 0.5f;
    d->lim = 1.0f;
    d->hfEnv = 0.0f;
    d->finish.clear();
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
        if (prog.p[P_MODE] == MD_ARP) {                                      /* (ARP: stops a latched arpeggio) */
            if (D.nHeld == 0) { D.nArp = 0; if (D.playing >= 0) voiceOff(D); D.playing = -1; }
        } else {
            D.run = !D.run;
            if (!D.run && D.playing >= 0) { voiceOff(D); D.playing = -1; }
        }
        break;
    case B_REC:
        if (D.rec) {
            D.rec = false;
            if (D.recN > 0 && D.nChg < 32) { D.chgI[D.nChg] = NSTEP; D.chgV[D.nChg] = D.recN; D.nChg++; prog.p[P_SEQLEN] = (int16_t)D.recN; }
            voiceOff(D);
        } else {
            D.rec = true;
            D.run = false;
            D.recPos = 0;
            D.recN = 0;
            if (D.playing >= 0) { voiceOff(D); D.playing = -1; }
        }
        break;
    case B_REST: if (D.rec) recordStep(D, *this, ST_REST); break;
    case B_TIE: if (D.rec) recordStep(D, *this, ST_TIE); break;
    case B_CLEAR:
        for (int i = 0; i < NSTEP; i++) {
            prog.step[i] = ST_REST;
            if (D.nChg < 32 && i < 1) { D.chgI[D.nChg] = -2; D.chgV[D.nChg] = 0; D.nChg++; }   /* (-2: all cleared) */
        }
        break;
    case B_TRIG_DOWN:
        if (prog.p[P_MODE] == MD_SEQ) D.trigBtn = true;
        else if (prog.p[P_MODE] == MD_OFF) voiceOn(D, prog, 48, 0.85f);
        break;
    case B_TRIG_UP:
        D.trigBtn = false;
        if (prog.p[P_MODE] == MD_OFF && D.nHeld == 0) voiceOff(D);
        break;
    default: break;
    }
}

/* ======================================================================= the sound === */
void Engine::render(const float *, const float *, float *L, float *R, int n, float *const *chOut)
{
    Impl &D = *d;
    const Program &P = prog;
    Voice &h = D.v;
    const auto &cd = D.vcm[0];
    const bool clockFree = P.p[P_INTCLOCK] != 0 || !D.hostPlaying;
    const double bpm = P.p[P_INTCLOCK] ? (double)P.p[P_TEMPO] : D.hostBpm;
    const float mtune = bip(P, P_MTUNE);                                      /* +-1 semitone */
    const float bendRange = (float)P.p[P_BENDRANGE];
    const int spq = SPQ[std::clamp((int)P.p[P_RATE], 0, NRATE - 1)];
    const float gateLen = 0.05f + 0.95f * knob(P, P_GATELEN);
    const int seqLen = std::clamp((int)P.p[P_SEQLEN], 1, NSTEP);

    D.clockPh += (float)(bpm / 60.0 * (double)n / (double)sr);
    D.clockPh -= std::floor(D.clockPh);
    clockShow = (P.p[P_MODE] != MD_OFF || P.p[P_LSYNC]) && D.clockPh < 0.2f;

    keysShow = D.nHeld;
    const bool active = h.gate || h.e1.stage != 0 || h.e2.stage != 0 || h.genv > 1e-5f || clockActive(D, P) || P.p[P_VMODE] == VM_DRONE;
    if (!active && D.quiet > (int)sr) {
        std::fill(L, L + n, 0.0f);
        std::fill(R, R + n, 0.0f);
        if (chOut && chOut[0]) std::fill(chOut[0], chOut[0] + n, 0.0f);
        envShow = 0.0f;
        gateShow = false;
        runShow = false;
        recShow = D.rec;
        stepShow = D.rec ? D.recPos : -1;
        recNShow = D.recN;
        meterLvl = D.meter *= 0.5f;
        D.wasRunning = false;
        return;
    }
    D.quiet = active ? 0 : D.quiet + n;

    for (int at = 0; at < n; at += BLOCK) {
        const int m = std::min(BLOCK, n - at);
        /* ---- the clock: the arpeggio's and the sequence's steps */
        const bool running = clockActive(D, P);
        if (running && !D.wasRunning) { D.freePos = 0.0; D.lastStep = -1; D.arpI = -1; D.arpDir = 1; D.stepIdx = -1; }
        if (!running && D.wasRunning && D.playing >= 0) {
            if (P.p[P_MODE] != MD_OFF || D.nHeld == 0) voiceOff(D);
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
                    int note = arpNext(D, P);
                    if (note >= 0) {
                        if (D.playing >= 0) voiceOff(D);
                        clockNote(D, P, note, 0.85f);
                    }
                } else {
                    D.stepIdx = clockFree ? (D.stepIdx + 1) % seqLen : (int)(((st % seqLen) + seqLen) % seqLen);
                    const int v = P.step[D.stepIdx];
                    if (v == ST_TIE) {
                        /* (the note before rings on) */
                    } else if (v == ST_REST) {
                        if (D.playing >= 0) { voiceOff(D); D.playing = -1; }
                    } else {
                        if (D.playing >= 0) voiceOff(D);
                        clockNote(D, P, v + D.transpose, D.stepIdx % 4 == 0 ? 0.95f : 0.8f);
                    }
                }
            }
            /* the gate's end: the step's GATE LENGTH (not before a tie) */
            if (D.playing >= 0 && frac >= gateLen && h.gate) {
                bool tieNext = false;
                if (P.p[P_MODE] == MD_SEQ && D.stepIdx >= 0) tieNext = P.step[(D.stepIdx + 1) % seqLen] == ST_TIE;
                if (!tieNext) voiceOff(D);
            }
        }
        runShow = running;

        /* ---- the control rate */
        const float sk = 1.0f - std::exp(-1.0f / (0.008f * sr)), sk2 = 1.0f - std::exp(-1.0f / (0.012f * sr));
        h.e1.set(knob(P, P_A1), knob(P, P_D1), knob(P, P_S1), knob(P, P_R1), sr, cd.env);
        h.e2.set(knob(P, P_A2), knob(P, P_D2), knob(P, P_S2), knob(P, P_R2), sr, cd.env);
        {
            const float gl = knob(P, P_GLIDE);
            h.glK = gl <= 0.001f ? 1.0f : 1.0f - std::exp(-1.0f / (0.0012f * std::pow(3000.0f, gl) * sr));
        }
        if (P.p[P_LSYNC]) {
            int dv = std::min(7, (int)(knob(P, P_LRATE) * 8.0f));
            if (h.lph < 0.02f) h.ldiv = dv;
            h.lhz = (float)(bpm / 60.0) * DIV[h.ldiv];
        } else
            h.lhz = 0.05f * std::pow(600.0f, knob(P, P_LRATE));               /* 0.05 .. 30 Hz */
        const float lfoInc = h.lhz / sr;
        {
            const float dl = knob(P, P_LDELAY) * 3.0f;
            h.ldelK = dl < 0.01f ? 1.0f : 1.0f / (dl * sr);
        }
        const int lw = P.p[P_LWAVE];
        const float tgP = knob(P, P_PULSE), tgS = knob(P, P_SAW), tgB = knob(P, P_SUB), tgN = knob(P, P_NOISE);
        const int subT = P.p[P_SUBTYPE];
        const int range = P.p[P_RANGE];
        const float rangeSemi = range == RG_16 ? -12.0f : range == RG_8 ? 0.0f : range == RG_4 ? 12.0f : 24.0f;
        const float drive = knob(P, P_DRIVE);
        const float driveG = 1.0f + drive * drive * 5.0f, driveC = 1.0f / (1.0f + drive * 1.6f);
        const float mv = knob(P, P_MVOL), mg = mv * mv * 1.3f;

        for (int i = 0; i < m; i++) {
            const int si = at + i;
            /* -- the LFO */
            if (P.p[P_LSYNC] && D.hostPlaying && !P.p[P_INTCLOCK]) {
                double cyc = D.hostPpq * (double)DIV[h.ldiv] + (double)si / (double)sr * (double)h.lhz;
                float np = (float)(cyc - std::floor(cyc));
                if (np < h.lph) { h.lsh = rndF(h.rng); if (P.p[P_ETRIG] == ET_LFO && h.gate) { h.e1.gateOn(); h.e2.gateOn(); } }
                h.lph = np;
            } else {
                h.lph += lfoInc;
                if (h.lph >= 1.0f) {
                    h.lph -= 1.0f;
                    h.lsh = rndF(h.rng);
                    if (P.p[P_ETRIG] == ET_LFO && h.gate) { h.e1.gateOn(); h.e2.gateOn(); }
                }
            }
            switch (lw) {
            case LW_SQUARE: h.lval = h.lph < 0.5f ? 1.0f : -1.0f; break;
            case LW_SAW: h.lval = 1.0f - 2.0f * h.lph; break;
            case LW_SINE: h.lval = sinTurn(h.lph); break;
            case LW_SH: h.lval = h.lsh; break;
            case LW_NOISE: h.lnz += (rndF(h.rng) - h.lnz) * 0.08f; h.lval = clampf(h.lnz * 2.5f, -1.0f, 1.0f); break;
            default: h.lval = h.lph < 0.5f ? 4.0f * h.lph - 1.0f : 3.0f - 4.0f * h.lph; break;
            }
            h.ldel = minf(1.0f, h.ldel + h.ldelK);
            const float lfo = h.lval * h.ldel * h.ldel;
            /* -- the envelopes */
            const float env1 = h.e1.tick(), env2 = h.e2.tick();
            h.genv += ((h.gate ? 1.0f : 0.0f) - h.genv) * (h.gate ? 0.03f : 0.012f) * (44100.0f / sr);
            if (h.genv < 1e-6f) h.genv = 0.0f;
            const int vmode = P.p[P_VMODE];
            const float velK = 0.75f + 0.25f * h.vel;
            const float amp = vmode == VM_DRONE ? 0.8f : (vmode == VM_GATE ? h.genv : vmode == VM_ENV2 ? env2 : env1) * velK;
            /* -- the smoothed controls */
            h.volSm += (1.0f - h.volSm) * sk;
            h.kr1 += (knob(P, P_RES) - h.kr1) * sk2;
            h.resSm += (h.kr1 - h.resSm) * sk2;
            {
                float t = knob(P, P_CUT);
                if (h.kc[0] < 0.0f) h.kc[0] = h.kc[1] = t;
                h.kc[0] += (t - h.kc[0]) * sk2;
                h.kc[1] += (h.kc[0] - h.kc[1]) * sk2;
            }
            h.lvP += (tgP - h.lvP) * sk;
            h.lvS += (tgS - h.lvS) * sk;
            h.lvB += (tgB - h.lvB) * sk;
            h.lvN += (tgN - h.lvN) * sk;
            if (--h.driftN <= 0) { h.driftN = (int)(sr * (1.5f + 2.5f * (0.5f + 0.5f * rndF(h.rng)))); h.driftT = rndF(h.rng) * 2.5f; }
            h.drift += (h.driftT - h.drift) * (1.0f / (1.2f * sr));

            if (amp <= 1e-6f && !h.gate && h.e1.stage == 0 && vmode != VM_DRONE) {
                if (chOut && chOut[0]) chOut[0][si] = 0.0f;
                L[si] = R[si] = 0.0f;
                h.hb.down(0.0f, 0.0f);
                continue;
            }
            /* -- the pitch */
            h.pitch += ((float)h.note - h.pitch) * (h.glideNow ? h.glK : 1.0f);
            const float vmod = knob(P, P_VMOD);
            float semi = h.pitch + rangeSemi + D.bend * bendRange + mtune + cd.cents * 0.01f + h.drift * 0.01f;
            semi += vmod * vmod * 12.0f * lfo;
            semi += curve(bip(P, P_VENV)) * 24.0f * env1;
            semi += D.mod * knob(P, P_MODLFO) * 1.5f * h.lval;                 /* (the mod lever: vibrato, no delay) */
            /* -- the pulse's width */
            const float pwm = knob(P, P_PWM);
            const int psrc = P.p[P_PWMSRC];
            const float pwAmt = psrc == PS_MAN ? pwm : psrc == PS_ENV ? pwm * env1 : pwm * (0.5f + 0.5f * lfo);
            const float pw = 0.5f - 0.46f * clampf(pwAmt, 0.0f, 1.0f);
            /* -- the cutoff */
            float cutT = 15.5f + h.kc[1] * 120.0f + cd.cutoff * 12.0f;
            cutT += ((float)h.note - 60.0f) * knob(P, P_TRACK);
            cutT += knob(P, P_FENV) * (0.35f + 0.65f * knob(P, P_FENV)) * 84.0f * env1;
            cutT += lfo * knob(P, P_FMOD) * knob(P, P_FMOD) * 48.0f;
            cutT += D.bend * knob(P, P_BVCF) * 36.0f + D.at * 24.0f + (D.cc74 - 0.5f) * 72.0f;
            h.cutSm += (cutT - h.cutSm) * 0.25f;
            const float r0 = clampf(h.resSm + cd.reso, 0.0f, 1.0f);
            const float kRes = 4.05f * std::pow(r0 / 0.8f, 1.25f);
            const float comp = 1.0f + 0.55f * std::min(kRes, 4.4f);
            const float hz = clampf(fastHz(semi), 2.0f, D.srOS * 0.45f);
            const float inc = hz / D.srOS;
            const float incSub = inc * (subT == SB_1OCT ? 0.5f : 0.25f);
            const float pwSub = subT == SB_2PUL ? 0.25f : 0.5f;
            float os[OS];
            for (int k = 0; k < OS; k++) {
                bool w;
                const float xs = h.saw.tick(W_SAW, inc, 0.5f, w);
                const float xp = h.pul.tick(W_SQUARE, inc, pw, w);
                const float xb = h.sub.tick(W_SQUARE, incSub, pwSub, w) - (subT == SB_2PUL ? -0.5f : 0.0f);
                h.nlp += (rndF(h.rng) - h.nlp) * 0.6f;
                float x = xs * h.lvS * 0.9f + xp * h.lvP * 0.75f + xb * h.lvB * 0.8f + h.nlp * h.lvN * 0.9f;
                x *= driveG;
                const float fc = clampf(fastHz(h.cutSm), 10.0f, D.srOS * 0.36f);
                const float g = tanW(PI * fc / D.srOS), G = g / (1.0f + g);
                float y = h.lp.run(x * 0.8f, G, kRes) * comp * driveC;
                float o = amp * cd.level * y;
                os[k] = softT(o * 0.8f) * 1.25f;
            }
            float y = h.hb.down(os[0], os[1]);
            float yd = y - h.dcX + 0.9995f * h.dcY;
            h.dcX = y;
            h.dcY = flushDn(yd);
            const float out = yd * mg;
            if (chOut && chOut[0]) chOut[0][si] = out;
            L[si] = out;
            R[si] = out;
        }
    }
    envShow = P.p[P_VMODE] == VM_GATE ? h.genv : P.p[P_VMODE] == VM_ENV2 ? h.e2.v : h.e1.v;
    lfoShow = 0.5f + 0.5f * h.lval;
    gateShow = h.gate;
    recShow = D.rec;
    stepShow = D.rec ? D.recPos : (runShow && P.p[P_MODE] == MD_SEQ ? D.stepIdx : -1);
    recNShow = D.recN;

    if (finishOn) {
        D.finish.setContext(h.gate ? 1 : 0, h.note);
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
