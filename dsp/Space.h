/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
/* HALL: a big, slow, lush ambient hall at the end of the voice - swtd-common's hall tank grown past a concert hall, its
 * tail drifting a little in pitch (two slow, out-of-phase wobbles on what goes in, so the wash never sits still), and a
 * SHIMMER: the tail pitched an octave up and fed back in, so long notes bloom into a choir above them.
 *   mix 0..1 (the knob), time 0..1 (2 s .. 30 s), tone 0..1 (dark .. bright), shimmer 0..1 */
#pragma once
#include "Dsp.h"
#include "swtd_hall.h"
#include <vector>

namespace gb
{
class Space
{
public:
    void prepare(float rate)
    {
        sr = rate;
        hall.prepare(sr, 2.2f);
        const int n = 4096;
        shBuf.assign((size_t)n, 0.0f);
        clear();
    }
    void clear()
    {
        hall.clear();
        std::fill(shBuf.begin(), shBuf.end(), 0.0f);
        shW = 0;
        shPh = 0.0f;
        fb = 0.0f;
        wob = 0.0f;
        level = 0.0f;
        lpL = lpR = 0.0f;
    }
    /* adds the hall to L, R (n samples) */
    void process(float *L, float *R, int n, float mix, float time, float tone, float shimmer)
    {
        if (mix <= 0.001f && level < 1e-6f) return;
        const float t60 = 2.0f * std::pow(15.0f, time);                 /* 2 .. 30 s */
        const float damp = 1800.0f * std::pow(6.0f, tone);              /* 1.8 .. 11 kHz */
        const float size = 1.5f + 0.6f * time;
        const float wet = mix * mix * 1.1f, dry = 1.0f - 0.35f * mix;
        const int N = (int)shBuf.size();
        const float win = 2048.0f;
        const float lpK = 1.0f - std::exp(-2.0f * PI * (2500.0f + 9000.0f * tone) / sr);
        for (int i = 0; i < n; i++) {
            /* the input: the voice, mono, plus the shimmer's octave */
            wob += 0.37f / sr;
            if (wob >= 1.0f) wob -= 1.0f;
            float in = 0.5f * (L[i] + R[i]);
            in += fb * shimmer * 0.55f;
            float yl, yr;
            hall.run(in * 0.6f, t60, damp, yl, yr, size * (1.0f + 0.004f * sinTurn(wob)), 0.035f);
            /* SHIMMER: the tail written into a ring, read back twice as fast by two grains half a window apart */
            shBuf[(size_t)shW] = 0.5f * (yl + yr);
            shPh += 1.0f;                                                  /* (the read pointers run one sample ahead each sample: 2x) */
            if (shPh >= win) shPh -= win;
            float s = 0.0f;
            for (int g = 0; g < 2; g++) {
                float ph = shPh + (float)g * win * 0.5f;
                if (ph >= win) ph -= win;
                /* the grain's delay shrinks from a window to nothing at one sample per sample: it reads twice as fast */
                float idx = (float)shW - (win - ph);
                while (idx < 0.0f) idx += (float)N;
                while (idx >= (float)N) idx -= (float)N;
                int i0 = (int)idx;
                float fr = idx - (float)i0;
                float a = shBuf[(size_t)i0], b = shBuf[(size_t)((i0 + 1) % N)];
                float w = 0.5f - 0.5f * std::cos(2.0f * PI * ph / win);
                s += (a + fr * (b - a)) * w;
            }
            shW = (shW + 1) % N;
            fb = softT(s);
            /* the tail's top softened (a hall far away), then into the mix */
            lpL += (yl - lpL) * lpK;
            lpR += (yr - lpR) * lpK;
            L[i] = L[i] * dry + lpL * wet;
            R[i] = R[i] * dry + lpR * wet;
            level = maxf(level * 0.9999f, std::fabs(lpL) + std::fabs(lpR));
        }
        hall.flush();
    }
    float tail() const { return level; }

private:
    swtd::Hall hall;
    std::vector<float> shBuf;
    int shW = 0;
    float sr = 48000.0f, shPh = 0.0f, fb = 0.0f, wob = 0.0f, level = 0.0f, lpL = 0.0f, lpR = 0.0f;
};
} // namespace gb
