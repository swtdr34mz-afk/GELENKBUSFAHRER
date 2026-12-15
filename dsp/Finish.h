#pragma once
/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (GELENKBUSFAHRER) */
/* FINISH: the last stage before the output's guard, always on unless switched off - a hint of a good console, not an
 * effect (about 10-15 %, never heard as a compressor):
 *   - EQ: weight in the lows (a shelf, the slight bump of a transformer at ~80 Hz), the boxy low mids eased, a
 *     broad creamy lift round 900 Hz, presence at 3 kHz, air on top - and above 17 kHz rolled off, warm;
 *   - an exciter that listens to what is played (the keys held, how low, how many):
 *       a bass (one low note)  - its 2nd and 3rd harmonics brought out (heard on small speakers too), less air;
 *       a single line          - the top's overtones (definition);
 *       chords                 - the least saturation (many notes: intermodulation is mud), a little more air and
 *                                the low mids eased a little more;
 *     the three blended smoothly (a quarter of a second), no step heard;
 *   - the console's own saturation: soft, slightly asymmetric (even harmonics), linear when quiet. */
#include <cmath>
#include <initializer_list>

namespace gb {

class Finish
{
public:
    void prepare(double sampleRate)
    {
        sr = (float)sampleRate;
        lowShelf.shelf(sr, 100.0f, 1.5f, true);
        bump.peak(sr, 78.0f, 0.8f, 1.3f);
        box.peak(sr, 360.0f, -1.0f, 0.8f);
        cream.peak(sr, 900.0f, 0.6f, 0.55f);
        pres.peak(sr, 3000.0f, 1.0f, 0.7f);
        air.shelf(sr, 11000.0f, 1.8f, false);
        warm.lp(sr, std::fmin(17500.0f, sr * 0.45f));
        exHp.hp(sr, 3200.0f);
        exLp.lp(sr, std::fmin(15000.0f, sr * 0.45f));
        bsLp.lp(sr, 220.0f);
        bhHp.hp(sr, 180.0f);
        bhLp.lp(sr, 1400.0f);
        smK = 1.0f - std::exp(-1.0f / (0.25f * sr));
        clear();
    }
    void clear()
    {
        for (Bq *b : {&lowShelf, &bump, &box, &cream, &pres, &air, &warm, &exHp, &exLp, &bsLp, &bhHp, &bhLp})
            b->z[0][0] = b->z[0][1] = b->z[1][0] = b->z[1][1] = 0.0f;
    }
    /* what is played: how many keys, the lowest of them (MIDI note) */
    void setContext(int keys, int lowest)
    {
        float bass = keys >= 1 && keys <= 2 && lowest < 52 ? 1.0f : 0.0f;
        float chord = keys >= 3 ? 1.0f : 0.0f;
        tBass = bass;
        tChord = chord * (1.0f - bass);
        tLine = keys >= 1 ? 1.0f - tBass - tChord : tLine;
    }
    void process(float *L, float *R, int n)
    {
        for (int i = 0; i < n; i++) {
            mBass += (tBass - mBass) * smK;
            mChord += (tChord - mChord) * smK;
            mLine += (tLine - mLine) * smK;
            const float exTop = 0.55f * mLine + 0.30f * mBass + 0.22f * mChord;   /* the top's overtones */
            const float exLow = 0.55f * mBass + 0.12f * mLine;                    /* the bass's harmonics */
            const float airX = 0.08f * mChord - 0.06f * mBass;                    /* air, a little more or less */
            const float boxX = 0.10f * mChord;                                    /* the low mids, eased for chords */
            for (int c = 0; c < 2; c++) {
                float &x = c ? R[i] : L[i];
                float y = x;
                y = lowShelf.run(y, c);
                y = bump.run(y, c);
                const float bx = box.run(y, c);
                y = bx + (bx - y) * boxX * 8.0f;
                y = cream.run(y, c);
                y = pres.run(y, c);
                const float a = air.run(y, c);
                y = a + (a - y) * airX * 4.0f;
                /* the exciter: the top's overtones */
                const float hi = exHp.run(y, c);
                y += exLp.run((std::tanh(hi * 3.2f) * (1.0f / 3.2f) - hi) * 2.0f * exTop, c);
                /* the bass's harmonics: the lows through a soft rectifier, only what lands above them kept */
                const float lo = bsLp.run(y, c);
                const float h = std::tanh(lo * 2.4f + 0.35f * lo * lo * 6.0f) * (1.0f / 2.4f) - lo;
                y += bhLp.run(bhHp.run(h, c), c) * 0.9f * exLow;
                /* the console: soft, a little asymmetric, linear when quiet */
                y = (std::tanh(y * 0.9f + 0.03f) - 0.029991f) * (1.0f / 0.9f);
                y = warm.run(y, c);
                x = std::isfinite(y) ? y : 0.0f;
            }
        }
    }

private:
    struct Bq {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z[2][2] = {};
        float run(float x, int c)
        {
            const float y = b0 * x + z[c][0];
            z[c][0] = b1 * x - a1 * y + z[c][1];
            z[c][1] = b2 * x - a2 * y;
            return y;
        }
        void set(float B0, float B1, float B2, float A0, float A1, float A2) { b0 = B0 / A0, b1 = B1 / A0, b2 = B2 / A0, a1 = A1 / A0, a2 = A2 / A0; }
        void peak(float sr, float f, float db, float q)
        {
            const float A = std::pow(10.0f, db / 40.0f), w = 2.0f * 3.14159265f * f / sr, al = std::sin(w) / (2.0f * q), cs = std::cos(w);
            set(1 + al * A, -2 * cs, 1 - al * A, 1 + al / A, -2 * cs, 1 - al / A);
        }
        void shelf(float sr, float f, float db, bool low)
        {
            const float A = std::pow(10.0f, db / 40.0f), w = 2.0f * 3.14159265f * f / sr, cs = std::cos(w), sn = std::sin(w);
            const float al = sn / 2.0f * std::sqrt(2.0f), sA = 2.0f * std::sqrt(A) * al;
            if (low)
                set(A * ((A + 1) - (A - 1) * cs + sA), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - sA),
                    (A + 1) + (A - 1) * cs + sA, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - sA);
            else
                set(A * ((A + 1) + (A - 1) * cs + sA), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - sA),
                    (A + 1) - (A - 1) * cs + sA, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - sA);
        }
        void hp(float sr, float f)
        {
            const float w = 2.0f * 3.14159265f * f / sr, cs = std::cos(w), al = std::sin(w) / (2.0f * 0.7071f);
            set((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al);
        }
        void lp(float sr, float f)
        {
            const float w = 2.0f * 3.14159265f * f / sr, cs = std::cos(w), al = std::sin(w) / (2.0f * 0.7071f);
            set((1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + al, -2 * cs, 1 - al);
        }
    };
    float sr = 48000.0f, smK = 0.001f;
    float tBass = 0, tChord = 0, tLine = 1, mBass = 0, mChord = 0, mLine = 1;
    Bq lowShelf, bump, box, cream, pres, air, warm, exHp, exLp, bsLp, bhHp, bhLp;
};

} // namespace gb
