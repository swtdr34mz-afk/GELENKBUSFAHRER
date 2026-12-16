/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
/* GELENKBUSFAHRER's engine alone (no JUCE): it plays in tune, the sub sits an octave down, the envelopes are as
 * long as they say, every program and any patch stays finite and under -3 dBFS (the ear's guard), no program sounds by
 * itself, the arpeggio and the sequence keep time and leave no note hanging, CC 74 never holds the cutoff, and
 * nothing costs anything when nothing plays. Run: build-tests/engine_tests (exit 1 on a failure). */
#include "Engine.h"
#include "Presets.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

using namespace gb;
static int fails = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            std::printf("FAIL: " __VA_ARGS__);                                                                         \
            std::printf("\n");                                                                                         \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

static const float SR = 48000.0f;
struct Run {
    std::vector<float> L, R;
    float peak = 0.0f;
    bool finite = true;
};
static Run play(Engine &e, int samples, float *const *chOut = nullptr)
{
    Run r;
    r.L.resize((size_t)samples);
    r.R.resize((size_t)samples);
    for (int at = 0; at < samples; at += 256) {
        int n = std::min(256, samples - at);
        float *co[NCH] = {};
        if (chOut)
            for (int c = 0; c < NCH; c++) co[c] = chOut[c] ? chOut[c] + at : nullptr;
        e.render(nullptr, nullptr, r.L.data() + at, r.R.data() + at, n, chOut ? co : nullptr);
    }
    for (int i = 0; i < samples; i++) {
        if (!std::isfinite(r.L[(size_t)i]) || !std::isfinite(r.R[(size_t)i])) r.finite = false;
        r.peak = std::max(r.peak, std::max(std::fabs(r.L[(size_t)i]), std::fabs(r.R[(size_t)i])));
    }
    return r;
}
static float rms(const std::vector<float> &x, size_t a, size_t b)
{
    double s = 0.0;
    for (size_t i = a; i < b && i < x.size(); i++) s += (double)x[i] * x[i];
    return (float)std::sqrt(s / (double)std::max<size_t>(1, b - a));
}
static float pitchHz(const std::vector<float> &x, size_t a, size_t b)
{
    int n = 0;
    size_t first = 0, last = 0;
    for (size_t i = a + 1; i < b; i++)
        if (x[i - 1] <= 0.0f && x[i] > 0.0f) {
            if (!n) first = i;
            last = i;
            n++;
        }
    return n > 1 ? (float)(n - 1) * SR / (float)(last - first) : 0.0f;
}
static Program open()
{
    Program p = FACTORY[0];
    p.p[P_CUT] = 1000;
    p.p[P_RES] = 0;
    p.p[P_FENV] = 0;
    p.p[P_S1] = 1000;
    p.p[P_S2] = 1000;
    return p;
}
static Engine &fresh(Engine &e, const Program &p)
{
    e.prepare(SR);
    e.setProgram(p);
    e.setVcm(0.0f);
    e.setFinish(false);
    return e;
}
#include <complex>
/* level (dB) of the strongest component above lo Hz vs the fundamental f0's (both from one 16k window, Hann) */
static void whistle(const std::vector<float>&x,double sr,double f0,double lo,double &ratio,double &fpk){
 int N=16384; size_t st=x.size()-N; std::vector<std::complex<double>> a(N);
 for(int i=0;i<N;i++){double w=0.5-0.5*cos(2*M_PI*i/(N-1));a[i]=x[st+i]*w;}
 // radix-2 fft
 for(int i=1,j=0;i<N;i++){int b=N>>1;for(;j&b;b>>=1)j^=b;j|=b;if(i<j)std::swap(a[i],a[j]);}
 for(int len=2;len<=N;len<<=1){double ang=-2*M_PI/len;std::complex<double> wl(cos(ang),sin(ang));
  for(int i=0;i<N;i+=len){std::complex<double> w(1);for(int j=0;j<len/2;j++){auto u=a[i+j],v=a[i+j+len/2]*w;a[i+j]=u+v;a[i+j+len/2]=u-v;w*=wl;}}}
 auto mag=[&](int k){return std::abs(a[k]);};
 int k0=(int)std::lround(f0*N/sr); double m0=0; for(int k=k0-3;k<=k0+3;k++) m0=std::max(m0,mag(k));
 double mp=0;int kp=0; for(int k=(int)(lo*N/sr);k<N/2;k++) if(mag(k)>mp){mp=mag(k);kp=k;}
 ratio=20*log10((mp+1e-12)/(m0+1e-12)); fpk=kp*sr/N;}

/* the resonance whistle (a user's report): INIT, CUTOFF and RESONANCE all the way up, DRIVE off and full - the
 * strongest component above 9 kHz at least 20 dB under the note's */
static bool testWhistle()
{
    const double sr = 48000.0;
    bool ok = true;
    for (int dv : {0, 1000}) {
        static Engine e;
        e.prepare(sr);
        e.setProgram(FACTORY[0]);
        e.setParam(P_CUT, 1000);
        e.setParam(P_RES, 1000);
        e.setParam(P_DRIVE, dv);
        e.noteOn(0, 60, 0.8f);
        std::vector<float> L(256), R(256), Z(256, 0.0f), out;
        for (int b = 0; b < (int)(1.5 * sr / 256); b++) {
            e.render(Z.data(), Z.data(), L.data(), R.data(), 256);
            for (int i = 0; i < 256; i++)
                out.push_back(L[(size_t)i] + R[(size_t)i]);
        }
        double r, f;
        whistle(out, sr, 261.63, 9000.0, r, f);
        std::printf("  whistle: drive %d: %.0f Hz at %+.1f dB\n", dv, f, r);
        ok = ok && r < -20.0;
    }
    return ok;
}

int main()
{
    CHECK(testWhistle(), "resonance whistle above -20 dB");
    /* 1. in tune: A4 at 440 Hz (8'), 16' an octave down, 2' two up */
    {
        Engine e;
        Program p = open();
        p.p[P_SAW] = 0;
        p.p[P_PULSE] = 900;
        fresh(e, p);
        e.noteOn(1, 69, 1.0f);
        Run r = play(e, (int)SR);
        float f = pitchHz(r.L, 12000, 44000);
        CHECK(std::fabs(f - 440.0f) < 2.0f, "A4 plays %.2f Hz, not 440", f);
        p.p[P_RANGE] = RG_16;
        fresh(e, p);
        e.noteOn(1, 69, 1.0f);
        r = play(e, (int)SR);
        f = pitchHz(r.L, 12000, 44000);
        CHECK(std::fabs(f - 220.0f) < 1.5f, "16' plays %.2f Hz, not 220", f);
    }
    /* 2. the sub alone: an octave (two) below the note */
    {
        Engine e;
        Program p = open();
        p.p[P_SAW] = 0;
        p.p[P_SUB] = 900;
        fresh(e, p);
        e.noteOn(1, 69, 1.0f);
        Run r = play(e, (int)SR);
        float f = pitchHz(r.L, 12000, 44000);
        CHECK(std::fabs(f - 220.0f) < 2.0f, "the sub (1 oct) plays %.2f Hz, not 220", f);
        p.p[P_SUBTYPE] = SB_2OCT;
        fresh(e, p);
        e.noteOn(1, 69, 1.0f);
        r = play(e, (int)SR);
        f = pitchHz(r.L, 12000, 44000);
        CHECK(std::fabs(f - 110.0f) < 1.5f, "the sub (2 oct) plays %.2f Hz, not 110", f);
    }
    /* 3. the envelopes: a long release still sounds a second after the key */
    {
        Engine e;
        Program p = open();
        p.p[P_R2] = 1000;
        fresh(e, p);
        e.noteOn(1, 60, 1.0f);
        play(e, (int)(SR * 0.3f));
        e.noteOff(1, 60);
        Run r = play(e, (int)(SR * 1.2f));
        CHECK(rms(r.L, (size_t)(SR * 1.0f), (size_t)(SR * 1.1f)) > 0.01f, "the longest release is gone after a second");
        p.p[P_R2] = 0;
        fresh(e, p);
        e.noteOn(1, 60, 1.0f);
        play(e, (int)(SR * 0.3f));
        e.noteOff(1, 60);
        r = play(e, (int)(SR * 0.5f));
        CHECK(rms(r.L, (size_t)(SR * 0.3f), (size_t)(SR * 0.4f)) < 1e-3f, "the shortest release still sounds");
    }
    /* 4. last-note priority: back to the key still held */
    {
        Engine e;
        Program p = open();
        fresh(e, p);
        e.noteOn(1, 57, 1.0f);
        e.noteOn(1, 69, 1.0f);
        play(e, (int)(SR * 0.2f));
        e.noteOff(1, 69);
        Run r = play(e, (int)SR);
        float f = pitchHz(r.L, 12000, 44000);
        CHECK(std::fabs(f - 220.0f) < 2.0f, "after letting go of the top key it plays %.2f Hz, not 220", f);
        e.noteOff(1, 57);
        r = play(e, (int)SR);
        CHECK(rms(r.L, 30000, 48000) < 1e-3f, "a note hangs after all keys are up");
    }
    /* 5. every program and random patches: finite, under -3 dBFS; no program sounds by itself */
    {
        for (int i = 0; i < NFACTORY; i++) {
            Engine e;
            e.prepare(SR);
            e.setProgram(FACTORY[i]);
            Run r = play(e, (int)SR);
            CHECK(r.peak < 1e-4f, "program %d (%s) sounds by itself", i, FACTORY[i].name);
            for (int n : {36, 48, 60, 72, 84}) e.noteOn(1, n, 1.0f);
            r = play(e, (int)SR);
            CHECK(r.finite && r.peak <= 0.7080f, "program %d: peak %.3f", i, r.peak);
            e.button(Engine::B_RUN);
            r = play(e, (int)(SR * 2));
            CHECK(r.finite && r.peak <= 0.7080f, "program %d running: peak %.3f", i, r.peak);
        }
        std::mt19937 rng(7);
        for (int t = 0; t < 60; t++) {
            Program p = FACTORY[0];
            for (int i = 0; i < NPARAM; i++) {
                const ParamDef &d = PARAMS[i];
                p.p[i] = (int16_t)(d.lo + (int)(rng() % (unsigned)(d.hi - d.lo + 1)));
            }
            p.p[P_RES] = t % 3 == 0 ? 1000 : p.p[P_RES];
            p.p[P_DRIVE] = t % 4 == 0 ? 1000 : p.p[P_DRIVE];
            p.p[P_VMODE] = t % 5 == 0 ? VM_DRONE : p.p[P_VMODE];
            p.p[P_FART] = (int16_t)(t % 7 == 0);
            if (t % 6 == 0) { p.p[P_HALL] = 1000; p.p[P_HALLTIME] = 1000; p.p[P_HALLSHIM] = 1000; }
            Engine e;
            e.prepare(SR);
            e.setProgram(p);
            e.button(Engine::B_RUN);
            for (int n : {24, 60, 96}) e.noteOn(1, n, 1.0f);
            Run r = play(e, (int)SR);
            CHECK(r.finite && r.peak <= 0.7080f, "random patch %d: peak %.3f", t, r.peak);
        }
    }
    /* 6d. PWM up: the note stops clean (the pulse's DC went into the VCA and was left behind as a thump on release) */
    for (int pwm : {500, 1000}) {
        Engine e;
        Program p = open();
        p.p[P_SAW] = 0; p.p[P_PULSE] = 1000; p.p[P_PWM] = (int16_t)pwm; p.p[P_PWMSRC] = PS_MAN; p.p[P_HALL] = 0;
        fresh(e, p);
        e.noteOn(1, 48, 1.0f);
        play(e, (int)(SR * 0.3f));
        e.noteOff(1, 48);
        play(e, (int)(SR * 0.05f));
        Run t2 = play(e, (int)(SR * 0.25f));
        CHECK(t2.peak < 0.002f, "PWM: a thump is left after the note stops");
    }
    /* 6c. DRIVE bites: at a low cutoff, full drive adds clear grit and stays within a few dB (it did next to nothing) */
    {
        auto grit = [&](int drive, float &level) {
            Engine e;
            Program p = open();
            p.p[P_DRIVE] = (int16_t)drive; p.p[P_CUT] = 550; p.p[P_RES] = 200; p.p[P_SAW] = 1000; p.p[P_PULSE] = 0; p.p[P_SUB] = 0;
            p.p[P_FENV] = 0; p.p[P_S2] = 1000; p.p[P_HALL] = 0;
            fresh(e, p);
            e.noteOn(1, 36, 1.0f);
            Run r = play(e, (int)SR);
            double all = 0.0, hi = 0.0, l1 = 0.0, l2 = 0.0, l3 = 0.0;
            for (size_t i = 12000; i < r.L.size(); i++) {   /* (the top: three one-pole high passes at ~1 kHz) */
                const double x = r.L[i];
                l1 += (x - l1) * 0.123; const double h1 = x - l1;
                l2 += (h1 - l2) * 0.123; const double h2 = h1 - l2;
                l3 += (h2 - l3) * 0.123; const double h3 = h2 - l3;
                all += x * x; hi += h3 * h3;
            }
            level = (float)(10.0 * std::log10(all / (double)(r.L.size() - 12000)));
            return (float)(10.0 * std::log10(hi / all));
        };
        float l0, l1;
        const float g0 = grit(0, l0), g1 = grit(1000, l1);
        CHECK(g1 - g0 > 10.0f, "DRIVE adds no grit");
        CHECK(l1 - l0 > -1.0f && l1 - l0 < 6.0f, "DRIVE changes the level too much");
    }
    /* 6b. ARP + HOLD: a chord played and let go key by key keeps all its notes (was: only the last one) */
    {
        Engine e;
        Program p = open();
        p.p[P_MODE] = MD_ARP;
        p.p[P_HOLD] = 1;
        p.p[P_INTCLOCK] = 1;
        p.p[P_TEMPO] = 120;
        p.p[P_RATE] = RT_16;
        fresh(e, p);
        for (int k : {60, 64, 67}) e.noteOn(1, k, 1.0f);
        play(e, (int)(SR * 0.1f));
        for (int k : {60, 64, 67}) { e.noteOff(1, k); play(e, (int)(SR * 0.05f)); }
        bool seen[128] = {};
        for (int b = 0; b < 200; b++) { play(e, (int)(SR * 0.01f)); int n = e.lineNote(); if (n >= 0 && n < 128) seen[n] = true; }
        CHECK(seen[60] && seen[64] && seen[67], "ARP + HOLD lost the chord after the keys were let go");
        e.noteOn(1, 62, 1.0f); e.noteOff(1, 62);                       /* (a new key after all were up: a new chord) */
        bool seen2[128] = {};
        for (int b = 0; b < 200; b++) { play(e, (int)(SR * 0.01f)); int n = e.lineNote(); if (n >= 0 && n < 128) seen2[n] = true; }
        CHECK(seen2[62] && !seen2[60] && !seen2[67], "ARP + HOLD: a new chord doesn't replace the old one");
    }
    /* 6. the arpeggio keeps time: 1/16 at 120 BPM is 8 notes a second, and stops with the keys (HOLD off) */
    {
        Engine e;
        Program p = open();
        p.p[P_MODE] = MD_ARP;
        p.p[P_INTCLOCK] = 1;
        p.p[P_TEMPO] = 120;
        p.p[P_RATE] = RT_16;
        p.p[P_GATELEN] = 400;
        p.p[P_R2] = 0;
        fresh(e, p);
        e.noteOn(1, 60, 1.0f);
        e.noteOn(1, 64, 1.0f);
        e.noteOn(1, 67, 1.0f);
        Run r = play(e, (int)SR);
        int onsets = 0;
        bool loud = false;
        for (size_t i = 0; i < r.L.size(); i += 48) {
            float v = rms(r.L, i, i + 48);
            if (!loud && v > 0.02f) onsets++;
            loud = v > 0.008f;
        }
        CHECK(onsets >= 7 && onsets <= 9, "the arpeggio plays %d notes a second, not 8", onsets);
        e.noteOff(1, 60);
        e.noteOff(1, 64);
        e.noteOff(1, 67);
        play(e, (int)(SR * 0.3f));
        r = play(e, (int)(SR * 0.5f));
        CHECK(r.peak < 1e-3f, "the arpeggio keeps playing after the keys are up");
    }
    /* 7. the sequence: RUN plays it, a held key transposes it, RUN again stops it; recording writes steps */
    {
        Engine e;
        Program p = open();
        p.p[P_MODE] = MD_SEQ;
        p.p[P_INTCLOCK] = 1;
        p.p[P_SEQLEN] = 4;
        p.p[P_GATELEN] = 900;
        for (int i = 0; i < 4; i++) p.step[i] = 57;                    /* A3: 220 Hz */
        fresh(e, p);
        e.button(Engine::B_RUN);
        Run r = play(e, (int)SR);
        float f = pitchHz(r.L, 6000, 44000);
        CHECK(std::fabs(f - 220.0f) < 3.0f, "the sequence plays %.2f Hz, not 220", f);
        e.noteOn(1, 72, 1.0f);                                          /* +12 */
        play(e, (int)(SR * 0.3f));
        r = play(e, (int)SR);
        f = pitchHz(r.L, 6000, 44000);
        CHECK(std::fabs(f - 440.0f) < 5.0f, "the transposed sequence plays %.2f Hz, not 440", f);
        e.noteOff(1, 72);
        e.button(Engine::B_RUN);
        play(e, (int)(SR * 0.5f));
        r = play(e, (int)(SR * 0.5f));
        CHECK(r.peak < 1e-3f, "the sequence keeps playing after RUN stops it");
        /* recording */
        e.button(Engine::B_REC);
        e.noteOn(1, 50, 1.0f); e.noteOff(1, 50);
        e.button(Engine::B_REST);
        e.button(Engine::B_TIE);
        e.noteOn(1, 52, 1.0f); e.noteOff(1, 52);
        e.button(Engine::B_REC);
        CHECK(e.program().step[0] == 50 && e.program().step[1] == ST_REST && e.program().step[2] == ST_TIE &&
                  e.program().step[3] == 52 && e.program().p[P_SEQLEN] == 4,
              "recording wrote %d %d %d %d (len %d)", e.program().step[0], e.program().step[1], e.program().step[2],
              e.program().step[3], e.program().p[P_SEQLEN]);
        int v = 0, k = 0;
        while (e.takeStepChange(v) != -1) k++;
        CHECK(k == 5, "the processor hears of %d changes, not 5", k);
    }
    /* 8. CC 74 moves the cutoff round its knob and never holds it */
    {
        Engine e;
        Program p = FACTORY[0];
        p.p[P_CUT] = 300;
        p.p[P_FENV] = 0;
        p.p[P_S1] = 1000;
        p.p[P_S2] = 1000;
        fresh(e, p);
        e.noteOn(1, 48, 1.0f);
        Run a = play(e, (int)SR);
        e.cutoffCC(1, 1.0f);
        Run b = play(e, (int)SR);
        CHECK(rms(b.L, 20000, 46000) > rms(a.L, 20000, 46000) * 1.2f, "CC 74 does not open the filter");
        e.cutoffCC(1, 0.5f);
        e.setParam(P_CUT, 900);
        Run c = play(e, (int)SR);
        CHECK(rms(c.L, 20000, 46000) > rms(a.L, 20000, 46000) * 1.2f, "after CC 74 the knob no longer moves the cutoff");
    }
    /* 9. quiet costs nothing: silence is skipped */
    {
        Engine e;
        fresh(e, FACTORY[0]);
        play(e, (int)(SR * 2));
        auto t0 = std::chrono::steady_clock::now();
        play(e, (int)(SR * 20));
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        CHECK(ms < 40.0, "20 s of silence took %.1f ms", ms);
        e.noteOn(1, 48, 1.0f);
        t0 = std::chrono::steady_clock::now();
        play(e, (int)(SR * 10));
        ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("10 s of a held note: %.1f ms\n", ms);
    }
    /* 12. TRIGGER EDIT: every other sixteenth off - half as many notes; a step's velocity reaches the VCA */
    {
        Engine e;
        Program p = open();
        p.p[P_MODE] = MD_ARP;
        p.p[P_INTCLOCK] = 1;
        p.p[P_RATE] = RT_16;
        p.p[P_GATELEN] = 400;
        p.p[P_R2] = 0;
        p.arpTrig = 0x5555;
        fresh(e, p);
        e.noteOn(1, 60, 1.0f);
        e.noteOn(1, 67, 1.0f);
        Run r = play(e, (int)SR);
        int onsets = 0;
        bool loud = false;
        for (size_t i = 0; i < r.L.size(); i += 48) {
            float v = rms(r.L, i, i + 48);
            if (!loud && v > 0.02f) onsets++;
            loud = v > 0.008f;
        }
        CHECK(onsets >= 3 && onsets <= 5, "TRIGGER EDIT: %d notes a second, not 4", onsets);
        Program q = open();
        q.p[P_MODE] = MD_SEQ;
        q.p[P_INTCLOCK] = 1;
        q.p[P_SEQLEN] = 2;
        q.p[P_GATELEN] = 900;
        q.step[0] = q.step[1] = 57;
        q.vel[0] = 127;
        q.vel[1] = 20;
        Engine e2;
        fresh(e2, q);
        e2.button(Engine::B_RUN);
        r = play(e2, (int)(SR * 0.25f));
        float a = rms(r.L, 1000, 5000), b = rms(r.L, 7500, 11500);
        CHECK(a > b * 1.5f, "a step's velocity does nothing (%.3f vs %.3f)", a, b);
    }
    /* 14. the driver's button: every note a fart, each one different, gone by itself even when held */
    {
        Program p = open();
        p.p[P_FART] = 1;
        float last = -1.0f; int differ = 0;
        for (int k = 0; k < 6; k++) {
            Engine e;
            fresh(e, p);
            e.noteOn(1, 48, 1.0f);
            Run r = play(e, (int)(SR * 3.0f));
            const float a = rms(r.L, 0, (size_t)(SR * 0.15f));
            CHECK(a > 0.01f, "the fart is silent");
            CHECK(rms(r.L, (size_t)(SR * 2.6f), (size_t)(SR * 2.9f)) < 1e-4f, "the fart doesn't end");
            CHECK(r.peak <= 0.708f && r.finite, "the fart is too loud");
            if (last >= 0.0f && std::fabs(a - last) > 0.002f) differ++;
            last = a;
        }
        CHECK(differ >= 3, "the farts all sound the same");
    }
    /* 13. the envelopes are snappy: ENV 2 with decay and sustain at zero is gone within 20 ms (a 303-tight pluck) */
    {
        Engine e;
        Program p = open();
        p.p[P_A2] = 0; p.p[P_D2] = 0; p.p[P_S2] = 0; p.p[P_R2] = 0;
        fresh(e, p);
        e.noteOn(1, 48, 1.0f);
        Run r = play(e, (int)(SR * 0.2f));
        float pk0 = 0.0f;
        for (size_t i = 0; i < (size_t)(SR * 0.004f); i++) pk0 = std::max(pk0, std::fabs(r.L[i]));
        CHECK(pk0 > 0.05f && rms(r.L, (size_t)(SR * 0.02f), (size_t)(SR * 0.03f)) < pk0 * 0.08f, "the shortest decay is not snappy");
    }
    /* 10. mono: a chord plays one note (the last), as the original */
    {
        Engine e;
        Program p = open();
        fresh(e, p);
        for (int k : {48, 55, 64}) e.noteOn(1, k, 1.0f);
        Run r = play(e, (int)(SR * 0.5f));
        CHECK(r.finite && rms(r.L, 10000, 20000) > 0.02f, "a chord is silent");
        for (int k : {48, 55, 64}) e.noteOff(1, k);
        play(e, (int)SR);
        r = play(e, (int)(SR * 0.5f));
        CHECK(r.peak < 1e-3f, "a note hangs after all keys are up");
    }
    /* 11. the sub is locked to the core: one octave down exactly, no beating over ten seconds */
    {
        Engine e;
        Program p = open();
        p.p[P_SAW] = 0;
        p.p[P_SUB] = 900;
        fresh(e, p);
        e.noteOn(1, 45, 1.0f);
        Run r = play(e, (int)(SR * 10));
        float a = rms(r.L, 24000, 48000), b = rms(r.L, (size_t)(SR * 9), (size_t)(SR * 9.5f));
        CHECK(std::fabs(a - b) < 0.1f * a, "the sub drifts against the core (%.3f vs %.3f)", a, b);
    }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
