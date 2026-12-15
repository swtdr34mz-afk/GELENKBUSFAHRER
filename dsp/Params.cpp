/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
#include "Params.h"
#include <cstdio>
#include <cstring>

namespace gb
{
static const char *const ONOFF[] = {"Off", "On"};
const char *const RANGE_NAME[NRANGE] = {"16'", "8'", "4'", "2'"};
static const char *const PWMSRC_NAME[NPWMSRC] = {"LFO", "Manual", "Env"};
static const char *const SUB_NAME[NSUB] = {"1 Oct Down", "2 Oct Down", "2 Oct Pulse"};
static const char *const VMODE_NAME[NVCAMODE] = {"Env 1", "Env 2", "Gate", "Drone"};
static const char *const ETRIG_NAME[NENVTRIG] = {"Gate + Trig", "Gate", "LFO"};
const char *const LWAVE_NAME[NLFOWAVE] = {"Triangle", "Square", "Saw", "Sine", "Random", "Noise"};
static const char *const PORTA_NAME[NPORTA] = {"Off", "Auto", "On"};
const char *const MODE_NAME[NMODE] = {"Off", "Arp", "Seq"};
const char *const ARPMODE_NAME[NARPMODE] = {"Up", "Down", "Up/Down", "Random", "Order"};
const char *const RATE_NAME[NRATE] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};

#define KN(id, nm, def) {id, nm, 0, 1000, def, K_KNOB, nullptr}
#define BI(id, nm, def) {id, nm, -500, 500, def, K_BIPOLAR, nullptr}
#define CH(id, nm, n, def, list) {id, nm, 0, (n) - 1, def, K_CHOICE, list}
#define OO(id, nm, def) {id, nm, 0, 1, def, K_ONOFF, ONOFF}

const ParamDef PARAMS[NPARAM] = {
    CH("range", "VCO Range", NRANGE, RG_8, RANGE_NAME),
    KN("vmod", "VCO Mod", 0),
    BI("venv", "VCO Env", 0),
    KN("pwm", "Pulse Width", 0),
    CH("pwmsrc", "PWM Source", NPWMSRC, PS_MAN, PWMSRC_NAME),
    KN("pulse", "Pulse Level", 0),
    KN("saw", "Saw Level", 800),
    KN("sub", "Sub Level", 0),
    CH("subtype", "Sub Type", NSUB, SB_1OCT, SUB_NAME),
    KN("noise", "Noise Level", 0),
    KN("cut", "Cutoff", 620),
    KN("res", "Resonance", 150),
    KN("fenv", "VCF Env", 300),
    KN("fmod", "VCF Mod", 0),
    KN("track", "Key Follow", 500),
    CH("vmode", "VCA Mode", NVCAMODE, VM_ENV1, VMODE_NAME),
    KN("a1", "Env 1 Attack", 0),
    KN("d1", "Env 1 Decay", 400),
    KN("s1", "Env 1 Sustain", 650),
    KN("r1", "Env 1 Release", 250),
    CH("etrig", "Env Trigger", NENVTRIG, ET_GATETRIG, ETRIG_NAME),
    KN("a2", "Env 2 Attack", 0),
    KN("d2", "Env 2 Decay", 400),
    KN("s2", "Env 2 Sustain", 800),
    KN("r2", "Env 2 Release", 250),
    KN("lrate", "LFO Rate", 450),
    CH("lwave", "LFO Wave", NLFOWAVE, LW_TRI, LWAVE_NAME),
    OO("lsync", "LFO Clock Sync", 0),
    KN("ldelay", "LFO Delay", 0),
    CH("porta", "Portamento", NPORTA, PO_OFF, PORTA_NAME),
    KN("glide", "Glide Time", 250),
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
    KN("drive", "Drive", 150),
    BI("mtune", "Master Tune", 0),
    KN("mvol", "Volume", 720),
};

void paramText(int p, int v, char *out, int n)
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
    else if (p == P_TEMPO) std::snprintf(out, (size_t)n, "%d BPM", v);
    else if (p == P_BENDRANGE) std::snprintf(out, (size_t)n, "+-%d st", v);
    else if (p == P_ARPOCT) std::snprintf(out, (size_t)n, "%d Oct", v);
    else if (p == P_SEQLEN) std::snprintf(out, (size_t)n, "%d Steps", v);
    else if (p == P_GATELEN) std::snprintf(out, (size_t)n, "%d %%", 5 + v * 95 / 1000);
}

std::string tipName(int p)
{
    if (p < 0 || p >= NPARAM) return {};
    return PARAMS[p].name;
}

void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++) p.p[i] = (int16_t)PARAMS[i].def;
    /* a sequence to start from: a classic sixteenth bass line round C3 */
    static const int8_t first[16] = {48, 48, 60, 48, ST_REST, 48, 58, 48, 51, 48, 60, ST_TIE, 48, 55, 48, 58};
    for (int i = 0; i < NSTEP; i++) p.step[i] = i < 16 ? first[i] : ST_REST;
}
} // namespace gb
