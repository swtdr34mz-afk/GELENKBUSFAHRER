/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
/* GELENKBUSFAHRER's engine: one monophonic analog-style voice in the classic one-oscillator layout, with the extras of
 * its modern descendants.
 *
 *   VCO         one core, 16' to 2': sawtooth and pulse side by side, the sub (one octave down, two down, or two down
 *               as a narrow pulse) counted down from the core, white noise; the source mixer sets each level.
 *               MOD (the LFO) and ENV (+-) to the pitch, the pulse width from the LFO, by hand or by the envelope
 *   VCF         24 dB, four saturating poles in a loop, self-oscillating at the top; ENV, MOD, key follow, the bender
 *   ENV 1, 2    two ADSR. ENV 1 for the filter (and the pitch, the width); the VCA follows ENV 1, ENV 2 or the gate.
 *               Trigger: GATE + TRIG (every new key), GATE (legato keeps it), LFO (re-fired every LFO cycle)
 *   LFO         triangle, square, saw, sine, random, noise; free or clock-synced; a delay before it fades in;
 *               the mod lever brings in vibrato on top
 *   PORTAMENTO  off, auto (legato only), on
 *   ARP         up, down, up/down, random, as played; 1-3 octaves; HOLD
 *   SEQ         64 steps (a note, a rest or a tie), played by the clock, transposed by the key held (C3: as written);
 *               recorded from the keys (REC), a rest or a tie by the buttons
 *   clock       the host's tempo and bar while it plays, the internal tempo otherwise or when switched on
 *   analog      VCM (the voice's fixed character), a slow drift, a drive before the VCA, the console FINISH,
 *               the output's guard (no NaN, no DC, -3 dBFS, the shrill highs tamed)
 *
 * The oscillators and the filter run at twice the rate. All calls from the audio thread. */
#pragma once
#include "Dsp.h"
#include "Params.h"

namespace gb
{
/* the program as it sounds: a knob on its way (swtd::Glide) is between two steps. (Program's own p: whole numbers) */
struct Live : Program {
    float p[NPARAM];
    Live &operator=(const Program &o)
    {
        static_cast<Program &>(*this) = o;
        for (int i = 0; i < NPARAM; i++)
            p[i] = o.p[i];
        return *this;
    }
    void set(int i, float v)
    {
        p[i] = v;
        Program::p[i] = (int16_t)(v < 0.0f ? v - 0.5f : v + 0.5f);
    }
};

class Engine
{
public:
    Engine();
    ~Engine();
    void prepare(double sampleRate);
    void setProgram(const Program &p);
    const Program &program() const { return prog; }
    void setParam(int p, float v);
    void setStep(int i, int v);
    void setStepVel(int i, int v);
    void setArpTrig(int mask) { prog.arpTrig = (uint16_t)mask; }
    void setVcm(float amount);
    void setFinish(bool on) { finishOn = on; }
    void setMpe(bool) {}
    /* MIDI (every channel plays the one voice) */
    void noteOn(int ch, int note, float vel);
    void noteOff(int ch, int note);
    void bend(int ch, float v);                  /* -1..1 */
    void modWheel(int ch, float v);              /* 0..1 */
    void pressure(int ch, float v);              /* 0..1 */
    void cutoffCC(int ch, float v);              /* CC 74, 0..1: the cutoff around its knob */
    void sustain(int ch, bool on);
    void allOff();
    void panic();
    /* the panel: RUN starts and stops the arpeggio / sequence (with HOLD or the clock alone); REC records the sequence
       from the keys; REST and TIE write a step while recording; CLEAR empties the sequence */
    enum Button { B_RUN, B_REC, B_REST, B_TIE, B_CLEAR, B_TRIG_DOWN, B_TRIG_UP };
    void button(int b);
    void trig(int, bool down) { button(down ? B_TRIG_DOWN : B_TRIG_UP); }
    /* the host's transport */
    void host(bool playing, double ppq, double bpm);
    void render(const float *inL, const float *inR, float *L, float *R, int n, float *const *chOut = nullptr);
    /* for the panel's lights and display */
    float envLed(int) const { return envShow; }
    float lfoLed(int) const { return lfoShow; }
    bool gateLed(int) const { return gateShow; }
    bool seqRunning(int) const { return runShow; }
    bool recording() const { return recShow; }
    int stepShown() const { return stepShow; }   /* the step playing (or the one to record), -1 none */
    int recCount() const { return recNShow; }
    bool clockLed() const { return clockShow; }
    float meter() const { return meterLvl; }
    int keysDown() const { return keysShow; }
    int lineNote() const;                         /* the note the line plays now (-1 none) */
    /* a step changed by recording (the processor copies it into the program it keeps): -1 none */
    int takeStepChange(int &value);
    struct Impl;

private:
    Live prog;
    float sr = 44100.0f;
    bool finishOn = true;
    float envShow = 0.0f, lfoShow = 0.0f, meterLvl = 0.0f;
    bool gateShow = false, runShow = false, recShow = false, clockShow = false;
    int stepShow = -1, recNShow = 0, keysShow = 0;
    Impl *d = nullptr;
};
} // namespace gb
