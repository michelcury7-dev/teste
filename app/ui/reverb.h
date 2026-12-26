/* PlateZ, the Dattorro figure-of-eight plate of DATTORRO-PLATE-Z (src/platez.c, its topology, taps and controls), for
 * the FM-1: run at 22.05 kHz with 16-bit delay lines, for 35 KB instead of 166 KB and about half the CPU. The dry
 * sound stays at 44.1 kHz and stereo. The delay lines keep -12 dB of headroom and cut towards zero, so a tail ends */
#pragma once
#include <stdint.h>

/* the controls, 0 .. 100 (RV_ON 0, 1), and the pedal's defaults */
enum { RV_ON, RV_MIX, RV_DECAY, RV_PRE, RV_DIFF, RV_MOD, RV_DAMP, RV_LOCUT, RV_HICUT, NRV };
#define RV_DEFAULTS {0, 17, 82, 60, 90, 73, 65, 80, 39}

#define RV_N(n) (((uint32_t)(n) * 22050u) / 29761u)          /* Dattorro's lengths, from his rate */
#define RV_PRE_LEN 900u                                      /* 40 ms (RAM is short) */
#define RV_TOTAL (RV_PRE_LEN + RV_N(142) + RV_N(107) + RV_N(379) + RV_N(277) + RV_N(672) + 16u + RV_N(4453) \
                  + RV_N(1800) + RV_N(3720) + RV_N(908) + 16u + RV_N(4217) + RV_N(2656) + RV_N(3163))
enum { RL_PRE, RL_IN1, RL_IN2, RL_IN3, RL_IN4, RL_AP1, RL_D1, RL_AP2, RL_D2, RL_AP3, RL_D3, RL_AP4, RL_D4, RL_COUNT };

typedef struct {
    struct {
        uint32_t offset, length, write;
    } line[RL_COUNT];
    uint32_t phase_l, phase_r;
    float lp_l, lp_r, hc_l, hc_r, lc_l, lc_r;
    float decay, dry, wet;               /* gliding to what is asked */
    float held, was_l, was_r, now_l, now_r;   /* the two rates */
    uint32_t odd;
    int running;
    int16_t mem[RV_TOTAL];
} rv_t;

static inline float rv_read(const rv_t *s, int l, uint32_t back)
{
    uint32_t at = s->line[l].write + s->line[l].length - back;
    if (at >= s->line[l].length)
        at -= s->line[l].length;
    return (float)s->mem[s->line[l].offset + at] * (1.0f / 8192.0f);
}

static inline void rv_write(rv_t *s, int l, float x)
{
    const float v = x * 8192.0f;
    s->mem[s->line[l].offset + s->line[l].write] =
        (int16_t)(v > 32767.0f ? 32767 : v < -32767.0f ? -32767 : (int32_t)v);
    if (++s->line[l].write >= s->line[l].length)
        s->line[l].write = 0;
}

static inline float rv_allpass(rv_t *s, int l, float in, float gain, uint32_t back, float frac)
{
    const float a = rv_read(s, l, back);
    const float d = frac > 0.0f ? a + (rv_read(s, l, back + 1u) - a) * frac : a;
    const float v = in - d * gain;
    rv_write(s, l, v);
    return d + v * gain;
}

static inline void rv_reset(rv_t *s)
{
    static const uint32_t LEN[RL_COUNT] = {
        RV_PRE_LEN, RV_N(142), RV_N(107), RV_N(379), RV_N(277), RV_N(672) + 16u, RV_N(4453), RV_N(1800),
        RV_N(3720), RV_N(908) + 16u, RV_N(4217), RV_N(2656), RV_N(3163)};
    uint32_t i, at = 0;
    for (i = 0; i < RL_COUNT; i++) {
        s->line[i].offset = at;
        s->line[i].length = LEN[i];
        s->line[i].write = 0;
        at += LEN[i];
    }
    for (i = 0; i < RV_TOTAL; i++)
        s->mem[i] = 0;
    s->phase_l = 0x13579BDFu;
    s->phase_r = 0x9E3779B9u;
    s->lp_l = s->lp_r = s->hc_l = s->hc_r = s->lc_l = s->lc_r = 0.0f;
    s->held = s->was_l = s->was_r = s->now_l = s->now_r = 0.0f;
    s->odd = 0;
}

static inline int32_t rv_triangle(uint32_t phase)
{
    const int32_t t = (int32_t)(phase >> 19);
    return t < 4096 ? t - 2048 : 6143 - t;
}

static inline float rv_flush(float x) { return x > -1.0e-20f && x < 1.0e-20f ? 0.0f : x; }
/* a one-pole's coefficient at half the rate, for the same cutoff */
static inline float rv_half(float k) { return k * (2.0f - k); }

/* p: the controls (RV_*) */
static inline void rv_process(rv_t *s, float *left, float *right, uint32_t n, const uint8_t *p)
{
    const float diff = (float)p[RV_DIFF] * 0.01f, mix = (float)p[RV_MIX] * 0.01f, dec = (float)p[RV_DECAY] * 0.01f;
    const float lo = (float)p[RV_LOCUT] * 0.01f, hi = (float)p[RV_HICUT] * 0.01f;
    const float hc = rv_half(0.12f + 0.88f * hi * hi), lc = rv_half(0.003f + 0.11f * lo * lo);
    const float damp = rv_half(0.95f - 0.70f * (float)p[RV_DAMP] * 0.01f);
    const float depth = (float)p[RV_MOD] * 0.01f;
    const uint32_t pre = 1u + (uint32_t)p[RV_PRE] * 882u / 100u;
    float decay_to = dec * (1.30f - 0.37f * dec);
    float dry_to = 2.0f * (1.0f - mix), wet_to = 2.0f * mix;
    float k_in, k_tank, d_in, d_tank;
    uint32_t i;
    dry_to = !p[RV_ON] || dry_to > 1.0f ? 1.0f : dry_to;
    wet_to = !p[RV_ON] ? 0.0f : wet_to > 1.0f ? 1.0f : wet_to;
    if (!s->running) {
        if (!p[RV_ON])
            return;                      /* off and faded out: nothing to do, the sound untouched */
        rv_reset(s);
        s->running = 1;
        s->decay = decay_to;
        s->dry = 1.0f;
        s->wet = 0.0f;
    }
    s->decay += (decay_to - s->decay) * 0.1f;
    k_in = 0.55f + 1.8f * s->decay;
    k_tank = 0.30f + 1.6f * s->decay;
    d_in = (k_in > 1.0f ? 1.0f : k_in) * (0.30f + 0.70f * diff);
    d_tank = (k_tank > 1.0f ? 1.0f : k_tank) * (0.50f + 0.50f * diff);
    for (i = 0; i < n; i++) {
        const float l = left[i], r = right[i], in = 0.5f * (l + r);
        float wl, wr, yl, yr;
        if (!s->odd) {                   /* between two of the plate's samples */
            s->held = in;
            wl = s->now_l;
            wr = s->now_r;
        } else {                         /* the plate's turn, at 22.05 kHz */
            const float decay = s->decay;
            float x, a, b;
            int32_t ml, mr;
            rv_write(s, RL_PRE, 0.5f * (s->held + in));
            x = rv_read(s, RL_PRE, pre);
            x = rv_allpass(s, RL_IN1, x, 0.75f * d_in, s->line[RL_IN1].length, 0.0f);
            x = rv_allpass(s, RL_IN2, x, 0.75f * d_in, s->line[RL_IN2].length, 0.0f);
            x = rv_allpass(s, RL_IN3, x, 0.625f * d_in, s->line[RL_IN3].length, 0.0f);
            x = rv_allpass(s, RL_IN4, x, 0.625f * d_in, s->line[RL_IN4].length, 0.0f);
            s->phase_l += 194782u;
            s->phase_r += 136348u;
            ml = (int32_t)((float)rv_triangle(s->phase_l) * depth);     /* Q8 samples */
            mr = (int32_t)((float)rv_triangle(s->phase_r) * depth);

            a = x + rv_read(s, RL_D4, s->line[RL_D4].length) * decay;
            a = rv_allpass(s, RL_AP1, a, -0.70f * d_tank, (uint32_t)((int32_t)RV_N(672) + (ml >> 8)),
                           (float)((uint32_t)ml & 255u) * 0.00390625f);
            rv_write(s, RL_D1, a);
            b = rv_read(s, RL_D1, s->line[RL_D1].length);
            s->lp_l = rv_flush(s->lp_l + (b - s->lp_l) * damp);
            b = rv_allpass(s, RL_AP2, s->lp_l * decay, 0.50f * d_tank, s->line[RL_AP2].length, 0.0f);
            rv_write(s, RL_D2, b);

            a = x + rv_read(s, RL_D2, s->line[RL_D2].length) * decay;
            a = rv_allpass(s, RL_AP3, a, -0.70f * d_tank, (uint32_t)((int32_t)RV_N(908) + (mr >> 8)),
                           (float)((uint32_t)mr & 255u) * 0.00390625f);
            rv_write(s, RL_D3, a);
            b = rv_read(s, RL_D3, s->line[RL_D3].length);
            s->lp_r = rv_flush(s->lp_r + (b - s->lp_r) * damp);
            b = rv_allpass(s, RL_AP4, s->lp_r * decay, 0.50f * d_tank, s->line[RL_AP4].length, 0.0f);
            rv_write(s, RL_D4, b);

            yl = rv_read(s, RL_D3, RV_N(266)) + rv_read(s, RL_D3, RV_N(2974)) - rv_read(s, RL_AP4, RV_N(1913))
                 + rv_read(s, RL_D4, RV_N(1996)) - rv_read(s, RL_D1, RV_N(1990)) - rv_read(s, RL_AP2, RV_N(187))
                 - rv_read(s, RL_D2, RV_N(1066));
            yr = rv_read(s, RL_D1, RV_N(353)) + rv_read(s, RL_D1, RV_N(3627)) - rv_read(s, RL_AP2, RV_N(1228))
                 + rv_read(s, RL_D2, RV_N(2673)) - rv_read(s, RL_D3, RV_N(2111)) - rv_read(s, RL_AP4, RV_N(335))
                 - rv_read(s, RL_D4, RV_N(121));
            s->hc_l = rv_flush(s->hc_l + (yl - s->hc_l) * hc);
            s->hc_r = rv_flush(s->hc_r + (yr - s->hc_r) * hc);
            s->lc_l = rv_flush(s->lc_l + (s->hc_l - s->lc_l) * lc);
            s->lc_r = rv_flush(s->lc_r + (s->hc_r - s->lc_r) * lc);
            s->was_l = s->now_l;
            s->was_r = s->now_r;
            s->now_l = (s->hc_l - s->lc_l) * 0.84f;
            s->now_r = (s->hc_r - s->lc_r) * 0.84f;
            wl = 0.5f * (s->was_l + s->now_l);
            wr = 0.5f * (s->was_r + s->now_r);
        }
        s->odd ^= 1u;
        s->dry += (dry_to - s->dry) * 0.002f;
        s->wet += (wet_to - s->wet) * 0.002f;
        yl = l * s->dry + wl * s->wet;
        yr = r * s->dry + wr * s->wet;
        left[i] = yl > 1.0f ? 1.0f : yl < -1.0f ? -1.0f : yl;
        right[i] = yr > 1.0f ? 1.0f : yr < -1.0f ? -1.0f : yr;
    }
    if (!p[RV_ON] && s->wet < 0.001f)
        s->running = 0;
}
