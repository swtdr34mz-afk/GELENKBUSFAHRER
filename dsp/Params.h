/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
/* GELENKBUSFAHRER's parameters: one monophonic voice in the classic one-oscillator layout (VCO with a source mixer -
 * pulse, sawtooth, sub, noise - a 24 dB low pass, two envelopes, an LFO, the VCA), portamento, the bender, the
 * arpeggiator and the 64-step sequencer. Every value an integer: the knobs and sliders 0..1000 (bipolar -500..500,
 * the middle 0), the switches their positions, so a host automates them and a program keeps them.
 * The sequence itself (64 steps) lives in the program beside the parameters (not automatable). */
#pragma once
#include <cstdint>
#include <string>

namespace gb
{
constexpr int NCH = 1;               /* (one voice: the panel's lights and the processor's arrays keep their shape) */
constexpr int NSTEP = 64;
constexpr int8_t ST_REST = -1, ST_TIE = -2;

enum Range { RG_16, RG_8, RG_4, RG_2, NRANGE };
enum PwmSrc { PS_LFO, PS_MAN, PS_ENV, NPWMSRC };
enum SubType { SB_1OCT, SB_2OCT, SB_2PUL, NSUB };
enum VcaMode { VM_ENV1, VM_ENV2, VM_GATE, VM_DRONE, NVCAMODE };   /* (DRONE: the VCA open, the voice sounds on its own) */
enum EnvTrig { ET_GATETRIG, ET_GATE, ET_LFO, NENVTRIG };
enum LfoWave { LW_TRI, LW_SQUARE, LW_SAW, LW_SINE, LW_SH, LW_NOISE, NLFOWAVE };
enum Porta { PO_OFF, PO_AUTO, PO_ON, NPORTA };
enum Mode { MD_OFF, MD_ARP, MD_SEQ, NMODE };
enum ArpMode { AM_UP, AM_DOWN, AM_UPDOWN, AM_RANDOM, AM_ORDER, NARPMODE };
enum Rate { RT_4, RT_8, RT_8T, RT_16, RT_16T, RT_32, NRATE };

enum Param {
    /* VCO */
    P_RANGE, P_VMOD, P_VENV, P_PWM, P_PWMSRC,
    /* the source mixer */
    P_PULSE, P_SAW, P_SUB, P_SUBTYPE, P_NOISE,
    /* VCF */
    P_CUT, P_RES, P_FENV, P_FMOD, P_TRACK,
    /* VCA, ENV 1, ENV 2 */
    P_VMODE, P_A1, P_D1, P_S1, P_R1, P_ETRIG, P_A2, P_D2, P_S2, P_R2,
    /* LFO */
    P_LRATE, P_LWAVE, P_LSYNC, P_LDELAY,
    /* the controllers */
    P_PORTA, P_GLIDE, P_BENDRANGE, P_BVCF, P_MODLFO,
    /* arpeggiator, sequencer, clock */
    P_MODE, P_ARPMODE, P_ARPOCT, P_HOLD, P_RATE, P_GATELEN, P_SEQLEN, P_INTCLOCK, P_TEMPO,
    /* master */
    P_DRIVE, P_MTUNE, P_MVOL,
    NPARAM
};

enum Kind : uint8_t { K_KNOB, K_BIPOLAR, K_CHOICE, K_ONOFF, K_NUM };

struct ParamDef {
    const char *id;            /* the host's id (stable: saved projects) */
    const char *name;          /* the host's and the display's name */
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};

extern const ParamDef PARAMS[NPARAM];
extern const char *const RANGE_NAME[NRANGE];
extern const char *const LWAVE_NAME[NLFOWAVE];
extern const char *const ARPMODE_NAME[NARPMODE];
extern const char *const RATE_NAME[NRATE];
extern const char *const MODE_NAME[NMODE];

void paramText(int p, int v, char *out, int n);
std::string tipName(int p);

constexpr int NAME_LEN = 20;
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
    int8_t step[NSTEP];        /* a note 0..127, ST_REST or ST_TIE */
};
void programInit(Program &p);
} // namespace gb
