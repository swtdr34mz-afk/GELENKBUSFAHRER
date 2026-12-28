/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
#include "Presets.h"
#include "EnvReach.h"
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace gb
{
namespace
{
struct Set {
    int p, v;
};
Program make(const char *name, std::initializer_list<Set> sets, std::initializer_list<int> steps = {})
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", name);
    for (auto &s : sets) p.p[s.p] = (int16_t)s.v;
    if (steps.size()) {
        int i = 0;
        for (int s : steps) p.step[i++] = (int8_t)s;
        for (; i < NSTEP; i++) p.step[i] = ST_REST;
    }
    return p;
}
constexpr int R = ST_REST, T = ST_TIE;
std::vector<Program> build()
{
    std::vector<Program> v;
    v.push_back(make("Init Patch", {}));
    /* SIGNATURE 1, the lead: sawtooth and pulse together, the pulse's width breathing on a slow LFO, a little sub for
       weight; the filter half open with some bite, the envelope's decay settling a third down; AUTO portamento so a
       legato line slides and a new phrase lands clean; the vibrato fades in late (LFO DELAY) the way a player would
       add it; DRIVE warms the filter's input */
    v.push_back(make("SIG Gelenk Lead", {
        {P_SAW, 760}, {P_PULSE, 520}, {P_SUB, 180}, {P_SUBTYPE, SB_1OCT},
        {P_PWM, 420}, {P_PWMSRC, PS_LFO}, {P_VMOD, 120}, {P_LRATE, 520}, {P_LWAVE, LW_TRI}, {P_LDELAY, 380},
        {P_CUT, 560}, {P_RES, 330}, {P_FENV, 380}, {P_TRACK, 600},
        {P_A1, 40}, {P_D1, 540}, {P_S1, 520}, {P_R1, 330}, {P_A2, 30}, {P_D2, 600}, {P_S2, 820}, {P_R2, 330},
        {P_PORTA, PO_AUTO}, {P_GLIDE, 300}, {P_DRIVE, 330}, {P_MODLFO, 600}, {P_MVOL, 700}}));
    /* SIGNATURE 2, the bass: square and the sub an octave down, the filter low with a resonant snap from a short ENV 1
       (no sustain), the VCA on ENV 2 (full sustain, a short release) so the note holds its body while the filter
       closes; key follow keeps the high notes as bright as the low ones; DRIVE for the grit */
    v.push_back(make("SIG Rubber Bass", {
        {P_SAW, 0}, {P_PULSE, 780}, {P_PWM, 80}, {P_PWMSRC, PS_MAN}, {P_SUB, 700}, {P_SUBTYPE, SB_1OCT},
        {P_RANGE, RG_16},
        {P_CUT, 300}, {P_RES, 460}, {P_FENV, 560}, {P_TRACK, 650},
        {P_A1, 0}, {P_D1, 330}, {P_S1, 0}, {P_R1, 180},
        {P_A2, 0}, {P_D2, 500}, {P_S2, 1000}, {P_R2, 120},
        {P_DRIVE, 480}, {P_PORTA, PO_AUTO}, {P_GLIDE, 160}, {P_MVOL, 720}}));
    /* SIGNATURE 3, the sequence: the 16-step line that made the classic monosynth famous - octave jumps, a tie that
       lets one note swallow the next, rests that give it swing; a narrow pulse whose width follows the envelope, the
       resonance high, a short decay, the GATE at under half a step. Press RUN (or hold a key to transpose it) */
    v.push_back(make("SIG Night Bus", {
        {P_MODE, MD_SEQ}, {P_RATE, RT_16}, {P_GATELEN, 420}, {P_SEQLEN, 16},
        {P_SAW, 300}, {P_PULSE, 760}, {P_PWM, 520}, {P_PWMSRC, PS_ENV}, {P_SUB, 380}, {P_SUBTYPE, SB_2PUL},
        {P_CUT, 360}, {P_RES, 620}, {P_FENV, 520}, {P_FMOD, 160}, {P_LRATE, 300}, {P_LWAVE, LW_TRI}, {P_TRACK, 500},
        {P_A1, 0}, {P_D1, 300}, {P_S1, 100}, {P_R1, 200}, {P_A2, 0}, {P_D2, 420}, {P_S2, 600}, {P_R2, 160},
        {P_DRIVE, 380}, {P_MVOL, 700}},
        {48, 60, R, 48, 58, 48, T, 55, 48, 63, 48, R, 60, 48, 51, 53}));
    for (auto &p : v)   /* (made with the envelope's shorter reach: the same sound on the longer one) */
        for (int i : {(int)P_FENV}) p.p[i] = (int16_t)swtd_reach_upgrade(&ENV_REACH, (float)p.p[i]);
    return v;
}
const std::vector<Program> &all()
{
    static const std::vector<Program> v = build();
    return v;
}
} // namespace
const int NFACTORY = (int)all().size();
const Program *const FACTORY = all().data();
} // namespace gb
