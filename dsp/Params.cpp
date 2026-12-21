/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
#include "Params.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace gb
{
static const char *const ONOFF[] = {"Off", "On"};
const char *const RANGE_NAME[NRANGE] = {"16'", "8'", "4'", "2'"};
static const char *const PWMSRC_NAME[NPWMSRC] = {"LFO", "Manual", "Env 1"};
static const char *const SUB_NAME[NSUB] = {"1 Oct Down", "2 Oct Down", "2 Oct Pulse"};
static const char *const VMODE_NAME[NVCAMODE] = {"Env 2", "Gate", "Cycle", "Drone"};
const char *const LWAVE_NAME[NLFOWAVE] = {"Triangle", "Square", "Random", "Noise", "Saw", "Sine"};
static const char *const LRETRIG_NAME[NLFORETRIG] = {"On", "Off", "Free"};
static const char *const PORTA_NAME[NPORTA] = {"Off", "On", "Auto"};
const char *const MODE_NAME[NMODE] = {"Off", "Arp", "Seq"};
const char *const ARPMODE_NAME[NARPMODE] = {"Down", "Down & Up", "Up & Down", "Up", "Random"};
const char *const RATE_NAME[NRATE] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};

#define KN(id, nm, def) {id, nm, 0, 1000, def, K_KNOB, nullptr}
#define CH(id, nm, n, def, list) {id, nm, 0, (n) - 1, def, K_CHOICE, list}
#define OO(id, nm, def) {id, nm, 0, 1, def, K_ONOFF, ONOFF}

const ParamDef PARAMS[NPARAM] = {
    CH("range", "VCO Range", NRANGE, RG_8, RANGE_NAME),
    KN("vmod", "Pitch Mod LFO", 0),
    KN("venv", "Pitch Mod Env 1", 0),
    KN("pwm", "PWM Mod", 0),
    CH("pwmsrc", "PWM Source", NPWMSRC, PS_MAN, PWMSRC_NAME),
    KN("sub", "Sub Level", 0),
    CH("subtype", "Sub Range", NSUB, SB_1OCT, SUB_NAME),
    KN("pulse", "Pulse Level", 0),
    KN("saw", "Saw Level", 800),
    KN("tri", "Triangle Level", 0),
    KN("noise", "Noise Level", 0),
    KN("drive", "Drive", 150),
    KN("cut", "Cutoff", 620),
    KN("res", "Resonance", 150),
    KN("fenv", "VCF Env 1", 300),
    KN("fmod", "VCF LFO", 0),
    KN("track", "Key Follow", 500),
    KN("a1", "Env 1 Attack", 0),
    KN("d1", "Env 1 Decay", 400),
    KN("s1", "Env 1 Sustain", 650),
    KN("r1", "Env 1 Release", 250),
    KN("a2", "Env 2 Attack", 0),
    KN("d2", "Env 2 Decay", 400),
    KN("s2", "Env 2 Sustain", 800),
    KN("r2", "Env 2 Release", 250),
    OO("envmerge", "Env Merge", 0),
    OO("e1retrig", "Env 1 Retrig", 1),
    OO("e2retrig", "Env 2 Retrig", 1),
    OO("e1vel", "Env 1 Velocity", 0),
    OO("e2vel", "Env 2 Velocity", 1),
    CH("vmode", "VCA Mode", NVCAMODE, VM_ENV2, VMODE_NAME),
    KN("lrate", "LFO Rate", 450),
    CH("lwave", "LFO Wave", NLFOWAVE, LW_TRI, LWAVE_NAME),
    OO("lsync", "LFO Clock Sync", 0),
    OO("audiorate", "LFO Audio Rate", 0),
    KN("ldelay", "LFO Delay", 0),
    CH("lretrig", "LFO Retrig", NLFORETRIG, LR_FREE, LRETRIG_NAME),
    CH("porta", "Glide Mode", NPORTA, PO_OFF, PORTA_NAME),
    KN("glide", "Glide Speed", 250),
    {"bendrange", "Bend Range", 1, 12, 2, K_NUM, nullptr},
    KN("bvcf", "Bender VCF", 0),
    KN("modlfo", "Mod Lever LFO", 500),
    CH("mode", "Arp / Seq", NMODE, MD_OFF, MODE_NAME),
    CH("arpmode", "Arp Mode", NARPMODE, AM_UP, ARPMODE_NAME),
    {"arpoct", "Arp Octaves", 1, 3, 1, K_NUM, nullptr},
    OO("hold", "Hold", 0),
    CH("rate", "Clock Rate", NRATE, RT_16, RATE_NAME),
    KN("gatelen", "Gate Length", 550),
    {"seqlen", "Seq Length", 1, NSTEP, 16, K_NUM, nullptr},
    OO("intclock", "Internal Clock", 0),
    {"tempo", "Tempo", 40, 240, 120, K_NUM, nullptr},
    {"mtune", "Master Tune", -500, 500, 0, K_BIPOLAR, nullptr},
    KN("mvol", "Volume", 720),
    KN("hall", "Tunnel", 0),
    KN("halltime", "Tunnel Time", 550),
    KN("halltone", "Tunnel Tone", 400),
    KN("hallshim", "Tunnel Shimmer", 0),
    OO("fart", "Gelenkbusfahrer", 0),
};

void paramText(int p, int v, char *out, int n, bool synced)
{
    if (p < 0 || p >= NPARAM) { std::snprintf(out, (size_t)n, "%d", v); return; }
    const ParamDef &d = PARAMS[p];
    switch (d.kind) {
    case K_KNOB: std::snprintf(out, (size_t)n, "%.1f", v * 0.01); break;
    case K_BIPOLAR: std::snprintf(out, (size_t)n, v > 0 ? "+%.1f" : "%.1f", v * 0.01); break;
    case K_CHOICE:
    case K_ONOFF: std::snprintf(out, (size_t)n, "%s", d.choice[v < d.lo ? d.lo : v > d.hi ? d.hi : v]); break;
    default: std::snprintf(out, (size_t)n, "%d", v); break;
    }
    if (p == P_MTUNE) std::snprintf(out, (size_t)n, "%+.0f ct", v * 100.0 / 500.0);
    else if (p == P_LRATE && synced) {   /* LFO CLOCK SYNC: the knob picks one of eight divisions, as the engine does (DIV) */
        static const char *const DV[8] = {"1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/32"};
        std::snprintf(out, (size_t)n, "%s", DV[std::min(7, (int)((float)v * 0.001f * 8.0f))]);
    } else if (p == P_TEMPO) std::snprintf(out, (size_t)n, "%d BPM", v);
    else if (p == P_BENDRANGE) std::snprintf(out, (size_t)n, "+-%d st", v);
    else if (p == P_ARPOCT) std::snprintf(out, (size_t)n, "%d Oct", v);
    else if (p == P_SEQLEN) std::snprintf(out, (size_t)n, "%d Steps", v);
    else if (p == P_GATELEN) std::snprintf(out, (size_t)n, "%d %%", 5 + v * 95 / 1000);
}

/* the printed names, as the manual's rows (the tooltips are looked up by them) */
std::string tipName(int p)
{
    switch (p) {
    case P_PORTA: return "GLIDE MODE";
    case P_GLIDE: return "GLIDE SPEED";
    case P_HALL: return "GLIDE TUNNEL";
    case P_LWAVE: return "MODULATOR WAVEFORM";
    case P_LRATE: return "MODULATOR LFO RATE";
    case P_LDELAY: return "MODULATOR DELAY";
    case P_AUDIORATE: case P_LSYNC: return "MODULATOR AUDIO RATE";
    case P_RANGE: return "VCO RANGE";
    case P_VMOD: return "VCO PITCH MOD LFO";
    case P_VENV: return "VCO PITCH MOD ENV 1";
    case P_PWM: return "VCO PWM MOD";
    case P_PWMSRC: return "VCO PWM SOURCE";
    case P_SUBTYPE: return "SOURCE MIXER SUB RANGE";
    case P_SUB: case P_PULSE: case P_SAW: case P_TRI: case P_NOISE: return "SOURCE MIXER SUB, PULSE, SAW, TRI, NOISE";
    case P_DRIVE: return "SOURCE MIXER DRIVE";
    case P_CUT: return "VCF FREQ";
    case P_RES: return "VCF RES";
    case P_FENV: return "VCF ENV 1";
    case P_FMOD: return "VCF LFO";
    case P_TRACK: return "VCF KYBD";
    case P_A1: case P_A2: return "ENV 1 ENV 2 ATTACK";
    case P_D1: case P_D2: return "ENV 1 ENV 2 DECAY";
    case P_S1: case P_S2: return "ENV 1 ENV 2 SUSTAIN";
    case P_R1: case P_R2: return "ENV 1 ENV 2 RELEASE";
    case P_VMODE: return "VCA ENV 2";
    case P_MODE: return "ARP SEQ SEQ";
    case P_HOLD: return "ARP SEQ HOLD";
    case P_TEMPO: case P_INTCLOCK: return "ARP SEQ TEMPO, INT";
    case P_MVOL: return "VOLUME";
    case P_FART: return "STOP";
    default: return (p >= 0 && p < NPARAM) ? PARAMS[p].name : "";
    }
}

void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++) p.p[i] = (int16_t)PARAMS[i].def;
    /* a sequence to start from: a classic sixteenth bass line round C3 */
    static const int8_t first[16] = {48, 48, 60, 48, ST_REST, 48, 58, 48, 51, 48, 60, ST_TIE, 48, 55, 48, 58};
    for (int i = 0; i < NSTEP; i++) p.step[i] = i < 16 ? first[i] : ST_REST;
    for (int i = 0; i < NSTEP; i++) p.vel[i] = (int8_t)(i % 4 == 0 ? 112 : 96);
    p.arpTrig = 0xFFFF;
}
} // namespace gb
