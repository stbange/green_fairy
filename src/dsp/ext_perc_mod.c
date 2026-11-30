#include "dsp/ext_perc_mod.h"

#include "core/math3d.h"

#include <math.h>
#include <string.h>

/* =========================================================================
 * 5. Modular Analog/FM Drum Engine + 4-Lane Euclidean Polyrhythmic Sequencer
 * ========================================================================= */

bool gf_euclidean_hit(int step, int steps, int pulses, int rot) {
    if (steps <= 0 || pulses <= 0) return false;
    if (pulses >= steps) return true;
    int s = ((step + rot) % steps + steps) % steps;
    int cur = (s * pulses) % steps;
    return cur < pulses;
}

void gf_drums_params_default(GFDrumsParams *p) {
    if (!p) return;
    p->mix = 0.0f;
    p->enabled = false;
    p->kick_steps = 16;
    p->kick_pulses = 4;
    p->snare_steps = 16;
    p->snare_pulses = 2;
    p->hat_steps = 16;
    p->hat_pulses = 7;
    p->tom_steps = 12;
    p->tom_pulses = 5;
    p->rotation = 0;
    p->tone = 0.50f;
}

void gf_drums_init(GFDrumsState *st, uint32_t seed) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    gf_prng_seed(&st->rng, seed ? seed : 0xD2035005u);
}

void gf_drums_step(GFDrumsState *st, const GFDrumsParams *p, float bpm,
                   float *out_l, float *out_r, float *out_trig, float sample_rate) {
    if (!st || !p) return;
    if (out_l) *out_l = 0.0f;
    if (out_r) *out_r = 0.0f;
    if (out_trig) *out_trig = 0.0f;
    if (!p->enabled && st->kick_env < 1e-4f && st->snare_env < 1e-4f && st->hat_env < 1e-4f && st->tom_env < 1e-4f) {
        return;
    }

    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    if (p->enabled) {
        double steps_per_sec = ((double)gf_clampf(bpm, 30.0f, 240.0f) / 60.0) * 4.0;
        st->step_phase += steps_per_sec / (double)sr;
        if (st->step_phase >= 1.0) {
            st->step_phase -= floor(st->step_phase);
            int idx = st->step_index++;
            bool fired = false;
            if (gf_euclidean_hit(idx, p->kick_steps, p->kick_pulses, p->rotation)) {
                st->kick_env = 1.0f;
                st->kick_phase = 0.0f;
                fired = true;
            }
            if (gf_euclidean_hit(idx, p->snare_steps, p->snare_pulses, p->rotation + 4)) {
                st->snare_env = 1.0f;
                fired = true;
            }
            if (gf_euclidean_hit(idx, p->hat_steps, p->hat_pulses, p->rotation + 1)) {
                st->hat_env = 1.0f;
                fired = true;
            }
            if (gf_euclidean_hit(idx, p->tom_steps, p->tom_pulses, p->rotation + 2)) {
                st->tom_env = 1.0f;
                st->tom_phase = 0.0f;
                fired = true;
            }
            if (fired) st->trig_pulse = 1.0f;
        }
    }

    float tone = gf_clampf(p->tone, 0.0f, 1.0f);
    float l = 0.0f, r = 0.0f;

    /* 1. Analog Pitch-Swept Kick */
    if (st->kick_env > 1e-4f) {
        float kf = (46.0f + tone * 20.0f) + st->kick_env * st->kick_env * 165.0f;
        st->kick_phase += kf / sr;
        if (st->kick_phase >= 1.0f) st->kick_phase -= 1.0f;
        float ksig = tanhf(sinf(st->kick_phase * GF_TAU) * (1.25f + st->kick_env * 0.9f)) * st->kick_env * 0.72f;
        l += ksig;
        r += ksig;
        st->kick_env *= expf(-1.0f / (sr * (0.14f + (1.0f - tone) * 0.14f)));
    }

    /* 2. Dual-Body + Noise Snare */
    if (st->snare_env > 1e-4f) {
        st->snare_phase1 += (185.0f + tone * 45.0f) / sr;
        st->snare_phase2 += (330.0f + tone * 70.0f) / sr;
        if (st->snare_phase1 >= 1.0f) st->snare_phase1 -= 1.0f;
        if (st->snare_phase2 >= 1.0f) st->snare_phase2 -= 1.0f;
        float body = (sinf(st->snare_phase1 * GF_TAU) + 0.55f * sinf(st->snare_phase2 * GF_TAU)) * 0.35f;
        float n = (gf_prng_f32(&st->rng) * 2.0f - 1.0f) * 0.65f;
        float ssig = (body + n) * st->snare_env * 0.52f;
        l += ssig * 0.92f;
        r += ssig * 1.05f;
        st->snare_env *= expf(-1.0f / (sr * 0.11f));
    }

    /* 3. FM Metallic Hats */
    if (st->hat_env > 1e-4f) {
        static const float k_hf[4] = { 2140.0f, 3190.0f, 4520.0f, 6180.0f };
        float metal = 0.0f;
        for (int h = 0; h < 4; ++h) {
            st->hat_p[h] += (k_hf[h] * (0.78f + tone * 0.52f)) / sr;
            if (st->hat_p[h] >= 1.0f) st->hat_p[h] -= 1.0f;
            metal += (st->hat_p[h] < 0.5f) ? 0.25f : -0.25f;
        }
        float hp = metal - st->hat_hp_prev;
        st->hat_hp_prev = metal * 0.72f;
        float hsig = hp * st->hat_env * 0.26f;
        l += hsig * 0.65f;
        r += hsig * 1.15f;
        st->hat_env *= expf(-1.0f / (sr * (0.025f + tone * 0.055f)));
    }

    /* 4. Modal Tom / Tabla */
    if (st->tom_env > 1e-4f) {
        float tf = (115.0f + tone * 140.0f) + st->tom_env * 65.0f;
        st->tom_phase += tf / sr;
        if (st->tom_phase >= 1.0f) st->tom_phase -= 1.0f;
        float tsig = sinf(st->tom_phase * GF_TAU + 0.45f * sinf(st->tom_phase * GF_TAU * 2.41f)) * st->tom_env * 0.44f;
        l += tsig * 1.12f;
        r += tsig * 0.70f;
        st->tom_env *= expf(-1.0f / (sr * 0.16f));
    }

    st->trig_pulse = (st->trig_pulse > 1e-6f) ? (st->trig_pulse * expf(-1.0f / (sr * 0.012f))) : 0.0f;
    if (out_trig) *out_trig = st->trig_pulse;
    if (out_l) *out_l = gf_fast_tanhf(l * 0.85f);
    if (out_r) *out_r = gf_fast_tanhf(r * 0.85f);
}

/* =========================================================================
 * 6. Chaos Strange-Attractor Oscillator & CV (Lorenz / Rossler / Chua)
 * ========================================================================= */

void gf_chaos_params_default(GFChaosParams *p) {
    if (!p) return;
    p->model = 0;
    p->rate = 0.28f;
    p->rho = 0.55f;
    p->audio_mix = 0.0f;
    p->cv_depth = 0.50f;
}

void gf_chaos_init(GFChaosState *st) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->x = 0.12f;
    st->y = 0.35f;
    st->z = 0.85f;
}

void gf_chaos_step(GFChaosState *st, const GFChaosParams *p,
                   float *out_audio, float *out_cv, float sample_rate) {
    if (!st || !p) return;
    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    float r = gf_clampf(p->rate, 0.0f, 1.0f);
    float rho_n = gf_clampf(p->rho, 0.0f, 1.0f);

    /* Span from glacial 0.4 Hz LFO drift up into audio-rate chaos */
    float dt = (0.35f * gf_fast_exp2f(r * 9.344296f)) / sr;
    dt = gf_clampf(dt, 1e-5f, 0.012f);

    float dx = 0.0f, dy = 0.0f, dz = 0.0f;
    float norm_x = 0.0f;

    if (p->model == 0) {
        /* Lorenz Attractor */
        float sigma = 10.0f;
        float rho = 20.0f + rho_n * 16.0f;
        float beta = 2.666667f;
        dx = sigma * (st->y - st->x);
        dy = st->x * (rho - st->z) - st->y;
        dz = st->x * st->y - beta * st->z;
        st->x = gf_clampf(st->x + dx * dt, -35.0f, 35.0f);
        st->y = gf_clampf(st->y + dy * dt, -40.0f, 40.0f);
        st->z = gf_clampf(st->z + dz * dt,  -5.0f, 65.0f);
        norm_x = st->x * 0.048f;
    } else if (p->model == 1) {
        /* Rossler Attractor */
        float a = 0.2f;
        float b = 0.2f;
        float c = 3.6f + rho_n * 3.0f;
        float rdt = dt * 3.2f;
        dx = -st->y - st->z;
        dy = st->x + a * st->y;
        dz = b + st->z * (st->x - c);
        st->x = gf_clampf(st->x + dx * rdt, -22.0f, 22.0f);
        st->y = gf_clampf(st->y + dy * rdt, -22.0f, 22.0f);
        st->z = gf_clampf(st->z + dz * rdt, -10.0f, 36.0f);
        norm_x = st->x * 0.085f;
    } else {
        /* Chua's Double-Scroll Circuit */
        float alpha = 9.0f + rho_n * 6.5f;
        float beta = 14.87f;
        float m0 = -1.27f, m1 = -0.68f;
        float h = m1 * st->x + 0.5f * (m0 - m1) * (fabsf(st->x + 1.0f) - fabsf(st->x - 1.0f));
        float cdt = dt * 1.4f;
        dx = alpha * (st->y - st->x - h);
        dy = st->x - st->y + st->z;
        dz = -beta * st->y;
        st->x = gf_clampf(st->x + dx * cdt, -6.0f, 6.0f);
        st->y = gf_clampf(st->y + dy * cdt, -4.0f, 4.0f);
        st->z = gf_clampf(st->z + dz * cdt, -8.0f, 8.0f);
        norm_x = st->x * 0.36f;
    }

    /* Prevent collapse to trivial fixed point */
    if (fabsf(st->x) + fabsf(st->y) < 1e-4f) {
        st->x = 0.15f;
        st->y = 0.28f;
        st->z = 0.60f;
    }

    float cv = gf_fast_tanhf(norm_x) * gf_clampf(p->cv_depth, 0.0f, 1.0f);
    float hp = norm_x - st->dc_x1 + 0.994f * st->dc_y1;
    st->dc_x1 = norm_x;
    st->dc_y1 = gf_flush_denorm(gf_clampf(hp, -4.0f, 4.0f));
    float aud = gf_fast_tanhf(st->dc_y1 * 0.85f);

    st->cv_out = cv;
    st->audio_out = aud;
    if (out_audio) *out_audio = aud;
    if (out_cv) *out_cv = cv;
}

/* =========================================================================
 * 7. Generative Turing Machine + Scale Quantizer + Clock Divider + Gate Logic
 * ========================================================================= */

static float quantize_turing_octaves(uint8_t byte_val, int scale_idx) {
    static const int k_scales[6][12] = {
        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, /* 0: Chromatic */
        { 0, 2, 3, 5, 7, 9, 10, 12, 14, 15, 17, 19 }, /* 1: Dorian */
        { 0, 3, 5, 7, 10, 12, 15, 17, 19, 22, 24, 27 }, /* 2: Minor Pentatonic */
        { 0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19 }, /* 3: Lydian */
        { 0, 2, 3, 7, 8, 12, 14, 15, 19, 20, 24, 26 }, /* 4: Hirajoshi */
        { 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22 }, /* 5: Whole Tone */
    };
    int sc = scale_idx;
    if (sc < 0) sc = 0;
    if (sc > 5) sc = 5;
    int deg = (int)((byte_val * 12u) >> 8);
    if (deg > 11) deg = 11;
    return ((float)k_scales[sc][deg] - 12.0f) / 12.0f;
}

void gf_turing_params_default(GFTuringParams *p) {
    if (!p) return;
    p->enabled = false;
    p->lock = 0.85f;
    p->length = 8;
    p->scale = 1;
    p->clock_div = 2;
    p->logic_mode = 0;
}

void gf_turing_init(GFTuringState *st, uint32_t seed) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->reg = 0xA5C3u;
    gf_prng_seed(&st->rng, seed ? seed : 0x70516007u);
}

void gf_turing_step(GFTuringState *st, const GFTuringParams *p, float bpm,
                    float *out_pitch_cv, float *out_gate, float *out_logic, float sample_rate) {
    if (!st || !p) return;
    if (!p->enabled) {
        if (out_pitch_cv) *out_pitch_cv = 0.0f;
        if (out_gate) *out_gate = 0.0f;
        if (out_logic) *out_logic = 0.0f;
        return;
    }

    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    double steps_per_sec = ((double)gf_clampf(bpm, 30.0f, 240.0f) / 60.0) * 4.0;
    st->step_phase += steps_per_sec / (double)sr;
    if (st->step_phase >= 1.0) {
        st->step_phase -= floor(st->step_phase);
        st->tick_count++;
        int div = p->clock_div > 0 ? p->clock_div : 1;
        bool div_hit = (st->tick_count % div) == 0;
        if (div_hit) {
            int len = p->length;
            if (len < 2) len = 2;
            if (len > 16) len = 16;
            uint16_t bit = (uint16_t)((st->reg >> (len - 1)) & 1u);
            float lock = gf_clampf(p->lock, 0.0f, 1.0f);
            float r = gf_prng_f32(&st->rng);
            /* Classic Turing Machine probability curve: 1.0=locked, 0.5=random, 0.0=inverted loop */
            float flip_prob = (lock >= 0.5f) ? ((1.0f - lock) * 2.0f * 0.5f) : (0.5f + (0.5f - lock));
            if (r < flip_prob) bit ^= 1u;
            st->reg = (uint16_t)(((st->reg << 1) | bit) & 0xFFFFu);
            st->pitch_cv = quantize_turing_octaves((uint8_t)(st->reg & 0xFFu), p->scale);
            st->gate_out = 1.0f;
        }
        bool a = div_hit;
        bool b = (st->reg & 1u) != 0u;
        bool res = false;
        switch (p->logic_mode) {
            case 0: res = a && b; break;
            case 1: res = a != b; break;
            case 2: res = !(a && b); break;
            default: res = a || b; break;
        }
        st->logic_out = res ? 1.0f : 0.0f;
    }

    st->gate_out = (st->gate_out > 1e-6f) ? (st->gate_out * expf(-1.0f / (sr * 0.045f))) : 0.0f;
    if (out_pitch_cv) *out_pitch_cv = st->pitch_cv;
    if (out_gate) *out_gate = st->gate_out;
    if (out_logic) *out_logic = st->logic_out;
}

/* =========================================================================
 * 8. Dual Function Generator (Make Noise Maths Style)
 * ========================================================================= */

void gf_maths_params_default(GFMathsParams *p) {
    if (!p) return;
    p->rise1 = 0.14f;
    p->fall1 = 0.42f;
    p->cycle1 = false;
    p->rise2 = 0.35f;
    p->fall2 = 0.65f;
    p->cycle2 = false;
    p->exp_curve = 0.45f;
}

void gf_maths_init(GFMathsState *st) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->rising1 = true;
    st->rising2 = true;
}

static float step_maths_ch(float *val, bool *rising, float target_in, bool cycle,
                           float rise_s, float fall_s, float exp_c, float sr, bool *out_eor) {
    if (out_eor) *out_eor = false;
    float r_step = 1.0f / (sr * gf_clampf(rise_s, 0.004f, 4.0f));
    float f_step = 1.0f / (sr * gf_clampf(fall_s, 0.004f, 4.0f));

    if (cycle) {
        if (*rising) {
            float delta = r_step * (1.0f + exp_c * (1.2f - *val));
            *val += delta;
            if (*val >= 1.0f) {
                *val = 1.0f;
                *rising = false;
                if (out_eor) *out_eor = true;
            }
        } else {
            float delta = f_step * (1.0f + exp_c * (*val * 1.4f));
            *val -= delta;
            if (*val <= 0.0f) {
                *val = 0.0f;
                *rising = true;
            }
        }
    } else {
        float tgt = gf_clampf(target_in, -1.0f, 1.0f);
        float diff = tgt - *val;
        if (diff > 0.0f) {
            float step = r_step * (1.0f + exp_c * fabsf(diff) * 2.0f);
            *val += (diff < step) ? diff : step;
            if (*val >= 0.98f && !*rising) {
                *rising = true;
                if (out_eor) *out_eor = true;
            }
        } else if (diff < 0.0f) {
            float step = f_step * (1.0f + exp_c * fabsf(diff) * 2.0f);
            *val -= ((-diff) < step) ? (-diff) : step;
            if (*val < 0.25f) *rising = false;
        }
    }
    *val = gf_clampf(*val, -1.0f, 1.0f);
    return *val;
}

void gf_maths_step(GFMathsState *st, const GFMathsParams *p, float in1, float in2,
                   float *out1, float *out2, float *out_eor, float sample_rate) {
    if (!st || !p) return;
    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    float exp_c = gf_clampf(p->exp_curve, 0.0f, 1.0f);

    bool eor = false;
    float v1 = step_maths_ch(&st->val1, &st->rising1, in1, p->cycle1, p->rise1, p->fall1, exp_c, sr, &eor);
    float v2 = step_maths_ch(&st->val2, &st->rising2, in2, p->cycle2, p->rise2, p->fall2, exp_c, sr, NULL);
    if (eor) st->eor_pulse = 1.0f;
    st->eor_pulse = (st->eor_pulse > 1e-6f) ? (st->eor_pulse * expf(-1.0f / (sr * 0.015f))) : 0.0f;

    if (out1) *out1 = v1;
    if (out2) *out2 = v2;
    if (out_eor) *out_eor = st->eor_pulse;
}
