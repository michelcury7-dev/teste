/* The JUNO-106 style chorus of Chorus106 (Michel Cury), its DSP (Source/Chorus.h) in single-precision C at 44.1 kHz:
 * one delay line of the mono sum, two taps swept in opposition by a triangle, a 4.5 kHz low-pass on each, and the
 * instrument's hiss. The dry sound stays as it comes (the STEREO spread too). After the synth's output */
#pragma once
#include <stdint.h>

#define CHO_LEN 1024u                    /* 23 ms; the longest tap is 5.7 ms */
enum { CHO_OFF, CHO_I, CHO_II };
enum { CHO_STEREO, CHO_MONO, CHO_WIDE };

typedef struct {
    float w1, w2, n1, n2, x1;            /* the low-pass, the hiss's filter and its tilt */
    uint32_t rng;
} cho_side_t;

typedef struct {
    float delay[CHO_LEN];
    cho_side_t side[2];
    float mix, mono, wide;               /* gliding to what is asked */
    uint32_t write, phase;               /* phase: a turn is 2^32 */
    int running;
} cho_t;

static inline void cho_reset(cho_t *c)
{
    uint32_t i;
    for (i = 0; i < CHO_LEN; i++)
        c->delay[i] = 0.0f;
    for (i = 0; i < 2u; i++) {
        cho_side_t *s = &c->side[i];
        s->w1 = s->w2 = s->n1 = s->n2 = s->x1 = 0.0f;
    }
    c->side[0].rng = 0x6D2B79F5u;
    c->side[1].rng = 0x1F123BB5u;
    c->mix = c->mono = c->wide = 0.0f;
    c->write = c->phase = 0;
    c->running = 0;
}

/* mode CHO_*, mix 0 .. 1 (0.5: the real instrument). trim: how much the whole is turned down at full effect, so that
 * the effect is not much louder than the sound without it (0: as the plugin) */
static inline void cho_process(cho_t *c, float *left, float *right, uint32_t n, int mode, int noise, float mix,
                               int output, float trim)
{
    const float smooth = 0.0022650f;     /* 10 ms */
    const float want = mode == CHO_OFF ? 0.0f : mix;
    const float mono_to = mode != CHO_OFF && output == CHO_MONO ? 1.0f : 0.0f;
    const float wide_to = mode != CHO_OFF && output == CHO_WIDE ? 1.0f : 0.0f;
    const uint32_t inc = mode == CHO_II ? 87652u : 52981u;       /* 0.900 and 0.544 Hz */
    uint32_t i, k;
    if (!c->running) {
        if (mode == CHO_OFF)
            return;                      /* off and faded out: nothing to do, the sound untouched */
        cho_reset(c);
        c->running = 1;
        c->mono = mono_to;
        c->wide = wide_to;
    }
    for (i = 0; i < n; i++) {
        const float l = left[i], r = right[i];
        float out[2], dry, amount, u, yl, yr, mid, level;
        c->mix += smooth * (want - c->mix);
        dry = 2.0f * (1.0f - c->mix);
        dry = dry > 1.0f ? 1.0f : dry;
        amount = 2.0f * c->mix;
        amount = amount > 1.0f ? 1.0f : amount;
        c->delay[c->write] = 0.5f * (l + r);
        u = (float)(c->phase >> 8) * (1.0f / 8388608.0f);        /* 0 .. 2 */
        u = u > 1.0f ? 2.0f - u : u;     /* the triangle, 0 .. 1 */
        for (k = 0; k < 2u; k++) {
            cho_side_t *s = &c->side[k];
            const float pos = k ? 1.0f - u : u;                  /* the sides in opposition */
            const float back = (k ? 1.782f + 3.949f * pos : 1.351f + 3.899f * pos) * 44.1f;
            const uint32_t whole = (uint32_t)back;
            const float frac = back - (float)whole;              /* (in samples behind the write) */
            const float a = c->delay[(c->write - whole) & (CHO_LEN - 1u)];
            const float b = c->delay[(c->write - whole - 1u) & (CHO_LEN - 1u)];
            const float x = a + frac * (b - a);
            const float w = 0.06432002f * x + s->w1;
            s->w1 = 0.12864004f * x + 1.03827751f * w + s->w2;
            s->w2 = 0.06432002f * x - 0.29555760f * w;
            out[k] = 1.387f * amount * w;
            if (!noise)                  /* (hiss off: its CPU saved too) */
                continue;
            s->rng ^= s->rng << 13;
            s->rng ^= s->rng >> 17;
            s->rng ^= s->rng << 5;
            {
                const float white = (float)(int32_t)(s->rng ^ 0x80000000u) * (1.0f / 2147483648.0f);
                const float t = white - 0.61784576f * s->x1;
                const float h = 0.17415303f * t + s->n1;
                s->n1 = 0.34830606f * t + 0.52428096f * h + s->n2;
                s->n2 = 0.17415303f * t - 0.22089308f * h;
                s->x1 = white;
                out[k] += h * amount * (0.00009825f + 0.00032820f * pos);
            }
        }
        yl = dry * l + out[0];
        yr = dry * r + out[1];
        c->mono += smooth * (mono_to - c->mono);
        c->wide += smooth * (wide_to - c->wide);
        mid = 0.5f * (yl + yr);
        yl += c->mono * (mid - yl);
        yr += c->mono * (mid - yr);
        yl += c->wide * (dry * 0.5f * (l + r) - yl);             /* wide: clean left, chorus right */
        yr += c->wide * (0.5f * (out[0] + out[1]) - yr);
        level = 1.0f - trim * amount;
        yl *= level;
        yr *= level;
        left[i] = yl > 1.0f ? 1.0f : yl < -1.0f ? -1.0f : yl;
        right[i] = yr > 1.0f ? 1.0f : yr < -1.0f ? -1.0f : yr;
        c->write = (c->write + 1u) & (CHO_LEN - 1u);
        c->phase += inc;
    }
    if (mode == CHO_OFF && c->mix < 0.001f)
        c->running = 0;
}
