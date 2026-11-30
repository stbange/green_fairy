#include "dsp/ext_synths.h"

#include "core/math3d.h"

#include <math.h>
#include <string.h>

/* =========================================================================
 * 1. Modal Resonator (Mutable Rings/Elements-style 12-Mode Resonant Bank)
 * ========================================================================= */

static const float k_modal_bell[GF_MODAL_MODES] = {
    1.000f, 2.000f, 2.756f, 3.890f, 5.404f, 6.720f,
    8.933f, 10.65f, 12.82f, 14.95f, 17.40f, 19.80f
};
static const float k_modal_wood[GF_MODAL_MODES] = {
    1.000f, 2.980f, 3.930f, 5.420f, 6.950f, 8.210f,
    9.540f, 11.10f, 12.75f, 14.30f, 16.20f, 18.05f
};

void gf_modal_params_default(GFModalParams *p) {
    if (!p) return;
    p->mix = 0.0f;
    p->structure = 0.38f;
    p->brightness = 0.62f;
    p->damping = 0.35f;
    p->position = 0.28f;
    p->exciter = 0;
}

void gf_modal_init(GFModalState *st, uint32_t seed) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->base_freq = 220.0f;
    gf_prng_seed(&st->rng, seed ? seed : 0xA11CE501u);
}

void gf_modal_note_on(GFModalState *st, float freq_hz, float velocity) {
    if (!st) return;
    st->base_freq = gf_clampf(freq_hz, 32.0f, 2600.0f);
    st->vel = gf_clampf(velocity, 0.05f, 1.0f);
    st->strike_env = 1.0f;
    st->gate = true;
}

void gf_modal_note_off(GFModalState *st) {
    if (!st) return;
    st->gate = false;
}

void gf_modal_step(GFModalState *st, const GFModalParams *p, float ext_in, float pitch_cv,
                   float *out_l, float *out_r, float sample_rate) {
    if (!st || !p || !out_l || !out_r) return;
    *out_l = 0.0f;
    *out_r = 0.0f;
    if (p->mix <= 0.0005f && fabsf(ext_in) < 1e-5f) return;

    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    float noise = gf_prng_f32(&st->rng) * 2.0f - 1.0f;

    /* Sculpt exciter impulse / bow / breath / external audio */
    float exc = 0.0f;
    if (p->exciter == 0) {
        /* Mallet strike: bright transient click + filtered thump */
        float lp_c = 0.08f + p->brightness * 0.55f;
        st->exc_lp += (noise - st->exc_lp) * lp_c;
        exc = (st->exc_lp * 0.65f + noise * 0.35f) * st->strike_env * st->vel * 0.52f;
        st->strike_env *= expf(-1.0f / (sr * (0.0045f + (1.0f - p->brightness) * 0.012f)));
    } else if (p->exciter == 1) {
        /* Continuous rosin bow friction */
        float tgt = st->gate ? st->vel : 0.0f;
        st->bow_env += (tgt - st->bow_env) * (1.0f / (sr * 0.045f));
        st->exc_lp += (noise - st->exc_lp) * (0.14f + p->brightness * 0.35f);
        exc = tanhf((noise - st->exc_lp) * 2.4f) * st->bow_env * 0.14f;
    } else if (p->exciter == 2) {
        /* Breathy tube blow */
        float tgt = st->gate ? st->vel : 0.0f;
        st->bow_env += (tgt - st->bow_env) * (1.0f / (sr * 0.030f));
        st->exc_lp += (noise - st->exc_lp) * 0.25f;
        exc = st->exc_lp * st->bow_env * 0.18f;
    }
    exc += ext_in * (p->exciter == 3 ? 0.65f : 0.22f);

    float f0 = st->base_freq * powf(2.0f, gf_clampf(pitch_cv, -3.0f, 3.0f));
    float st_v = gf_clampf(p->structure, 0.0f, 1.0f);
    float bright = gf_clampf(p->brightness, 0.0f, 1.0f);
    float damp = gf_clampf(p->damping, 0.0f, 1.0f);
    float pos = gf_clampf(p->position, 0.05f, 0.95f);

    float sum_l = 0.0f, sum_r = 0.0f;
    for (int m = 0; m < GF_MODAL_MODES; ++m) {
        float harm = (float)(m + 1);
        float ratio;
        if (st_v < 0.5f) {
            ratio = gf_lerpf(harm, k_modal_wood[m], st_v * 2.0f);
        } else {
            ratio = gf_lerpf(k_modal_wood[m], k_modal_bell[m], (st_v - 0.5f) * 2.0f);
        }
        float mf = f0 * ratio;
        if (mf >= sr * 0.43f) continue;

        float f_coef = 2.0f * sinf(GF_PI * mf / sr);
        f_coef = gf_clampf(f_coef, 0.0005f, 1.15f);
        float q = 0.0028f + damp * 0.042f + (float)m * (0.0012f + (1.0f - bright) * 0.0045f);
        q = gf_clampf(q, 0.002f, 0.55f);

        float hp = exc - st->lp[m] - q * st->bp[m];
        st->bp[m] += f_coef * hp;
        st->lp[m] += f_coef * st->bp[m];
        st->bp[m] = gf_clampf(st->bp[m], -4.0f, 4.0f);
        st->lp[m] = gf_clampf(st->lp[m], -4.0f, 4.0f);

        float node_w = fabsf(sinf(GF_PI * (float)(m + 1) * pos));
        float rolloff = 1.0f / powf((float)(m + 1), 1.35f - bright * 0.95f);
        float w = (0.25f + 0.75f * node_w) * rolloff;
        float sig = st->bp[m] * w;
        if (m & 1) {
            sum_l += sig * 0.42f;
            sum_r += sig * 0.72f;
        } else {
            sum_l += sig * 0.72f;
            sum_r += sig * 0.42f;
        }
    }

    *out_l = tanhf(sum_l * 0.55f);
    *out_r = tanhf(sum_r * 0.55f);
}

/* =========================================================================
 * 2. West Coast Complex Oscillator + 5-Stage Wavefolder + Vactrol LPG + Uncertainty
 * ========================================================================= */

static float buchla_wavefold(float x, float fold_depth, float sym) {
    float gain = 1.0f + fold_depth * 6.5f;
    float y = x * gain + sym * fold_depth * 1.35f;
    /* 5-stage smooth trigonometric wavefolder */
    for (int s = 0; s < 5; ++s) {
        if (y > 1.0f) y = 2.0f - y;
        else if (y < -1.0f) y = -2.0f - y;
    }
    return sinf(y * 1.5707963f);
}

void gf_westcoast_params_default(GFWestCoastParams *p) {
    if (!p) return;
    p->mix = 0.0f;
    p->ratio = 1.5f;
    p->tzfm = 0.85f;
    p->fold = 0.48f;
    p->symmetry = 0.08f;
    p->lpg_decay = 0.45f;
    p->lpg_mode = 0;
    p->uncert_rate = 1.6f;
}

void gf_westcoast_init(GFWestCoastState *st, uint32_t seed) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->freq = 110.0f;
    gf_prng_seed(&st->rng, seed ? seed : 0xB0C41A02u);
}

void gf_westcoast_note_on(GFWestCoastState *st, float freq_hz, float velocity) {
    if (!st) return;
    st->freq = gf_clampf(freq_hz, 24.0f, 3200.0f);
    st->lpg_env = gf_clampf(velocity, 0.1f, 1.0f);
    st->lpg_tail = gf_clampf(velocity * 0.85f, 0.08f, 1.0f);
    st->gate = true;
}

void gf_westcoast_note_off(GFWestCoastState *st) {
    if (!st) return;
    st->gate = false;
}

void gf_westcoast_step(GFWestCoastState *st, const GFWestCoastParams *p, float trig_in, float pitch_cv,
                       float *out_l, float *out_r, float *out_uncert, float sample_rate) {
    if (!st || !p) return;
    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;

    /* Source of Uncertainty always runs so patchbay CV works even when mix=0 */
    st->uncert_phase += gf_clampf(p->uncert_rate, 0.05f, 20.0f) / sr;
    if (st->uncert_phase >= 1.0f) {
        st->uncert_phase -= 1.0f;
        st->uncert_cur = st->uncert_target;
        st->uncert_target = gf_prng_f32(&st->rng) * 2.0f - 1.0f;
    }
    float fluc = gf_lerpf(st->uncert_cur, st->uncert_target, st->uncert_phase);
    st->uncert_smooth += (fluc - st->uncert_smooth) * (1.0f / (sr * 0.015f));
    if (out_uncert) *out_uncert = st->uncert_smooth;

    /* Rising edge trigger pings the Vactrol LPG */
    if (trig_in > 0.45f && st->prev_trig <= 0.45f) {
        st->lpg_env = 1.0f;
        st->lpg_tail = 0.88f;
    }
    st->prev_trig = trig_in;

    if (p->mix <= 0.0005f) {
        if (out_l) *out_l = 0.0f;
        if (out_r) *out_r = 0.0f;
        return;
    }

    float f0 = st->freq * powf(2.0f, gf_clampf(pitch_cv, -3.0f, 3.0f));
    float mf = f0 * gf_clampf(p->ratio, 0.25f, 8.0f);
    st->mod_phase += mf / sr;
    if (st->mod_phase >= 1.0f) st->mod_phase -= floorf(st->mod_phase);
    float mod_sig = sinf(st->mod_phase * GF_TAU);

    /* True Thru-Zero Linear FM: carrier phase reverses smoothly when instantaneous freq < 0 */
    float inst_f = f0 * (1.0f + mod_sig * gf_clampf(p->tzfm, 0.0f, 4.0f));
    st->car_phase += inst_f / sr;
    st->car_phase -= floorf(st->car_phase);
    float car_sig = sinf(st->car_phase * GF_TAU);

    float folded = buchla_wavefold(car_sig, gf_clampf(p->fold, 0.0f, 1.0f),
                                   p->symmetry + st->uncert_smooth * 0.08f);

    /* Dual-time-constant Vactrol photoresistor decay (snappy ping + warm wooden tail) */
    float dec = gf_clampf(p->lpg_decay, 0.04f, 3.0f);
    if (!st->gate) {
        st->lpg_env *= expf(-1.0f / (sr * (0.045f + dec * 0.28f)));
        st->lpg_tail *= expf(-1.0f / (sr * (0.14f + dec * 0.92f)));
    }
    float vactrol = gf_clampf(st->lpg_env * 0.62f + st->lpg_tail * 0.48f, 0.0f, 1.0f);

    float sig = folded;
    if (p->lpg_mode == 0 || p->lpg_mode == 1) {
        float cut = 90.0f + vactrol * vactrol * 9800.0f;
        float a = 1.0f - expf(-GF_TAU * gf_clampf(cut, 60.0f, sr * 0.42f) / sr);
        st->lpg_flt += (folded - st->lpg_flt) * a;
        sig = st->lpg_flt;
    }
    if (p->lpg_mode == 0 || p->lpg_mode == 2) {
        sig *= vactrol;
    }

    float sub = sinf(st->car_phase * GF_TAU) * (p->lpg_mode == 3 ? 0.25f : vactrol * 0.22f);
    if (out_l) *out_l = tanhf((sig + sub) * 0.78f);
    if (out_r) *out_r = tanhf((sig * 0.92f - sub * 0.65f + folded * vactrol * 0.12f) * 0.78f);
}

/* =========================================================================
 * 3. Vocal Tract / Choir Formant Physical Synth
 * ========================================================================= */

/* 5 canonical choir vowels: A, E, I, O, U (F1..F4 Hz) */
static const float k_vowel_f[5][4] = {
    { 730.0f, 1090.0f, 2440.0f, 3400.0f }, /* A */
    { 530.0f, 1840.0f, 2480.0f, 3500.0f }, /* E */
    { 270.0f, 2290.0f, 3010.0f, 3700.0f }, /* I */
    { 570.0f,  840.0f, 2410.0f, 3300.0f }, /* O */
    { 300.0f,  870.0f, 2240.0f, 3200.0f }, /* U */
};
static const float k_vowel_g[4] = { 1.00f, 0.68f, 0.38f, 0.22f };

void gf_vocal_params_default(GFVocalParams *p) {
    if (!p) return;
    p->mix = 0.0f;
    p->vowel = 0.25f;
    p->shift = 0.0f;
    p->breath = 0.16f;
    p->vibrato = 0.30f;
}

void gf_vocal_init(GFVocalState *st, uint32_t seed) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->freq = 220.0f;
    gf_prng_seed(&st->rng, seed ? seed : 0xC4018003u);
}

void gf_vocal_note_on(GFVocalState *st, float freq_hz, float velocity) {
    if (!st) return;
    st->freq = gf_clampf(freq_hz, 55.0f, 1800.0f);
    st->gate = true;
    if (st->amp_env < velocity * 0.2f) st->amp_env = velocity * 0.2f;
}

void gf_vocal_note_off(GFVocalState *st) {
    if (!st) return;
    st->gate = false;
}

static float rosenberg_glottal(float ph) {
    /* Smooth asymmetric glottal pulse with rich vocal harmonics */
    if (ph < 0.42f) {
        float t = ph / 0.42f;
        return 0.5f * (1.0f - cosf(GF_PI * t)) - 0.35f;
    }
    if (ph < 0.62f) {
        float t = (ph - 0.42f) / 0.20f;
        return cosf(GF_PI * 0.5f * t) - 0.35f;
    }
    return -0.35f;
}

void gf_vocal_step(GFVocalState *st, const GFVocalParams *p, float pitch_cv,
                   float *out_l, float *out_r, float sample_rate) {
    if (!st || !p || !out_l || !out_r) return;
    *out_l = 0.0f;
    *out_r = 0.0f;
    if (p->mix <= 0.0005f) return;

    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    float tgt = st->gate ? 1.0f : 0.0f;
    float rate = st->gate ? (1.0f / (sr * 0.085f)) : (1.0f / (sr * 0.32f));
    st->amp_env += (tgt - st->amp_env) * rate;
    if (st->amp_env < 1e-4f) return;

    st->vib_phase += 5.4f / sr;
    if (st->vib_phase >= 1.0f) st->vib_phase -= 1.0f;
    float vib = sinf(st->vib_phase * GF_TAU) * p->vibrato * 0.018f;

    float f0 = st->freq * powf(2.0f, gf_clampf(pitch_cv + vib, -3.0f, 3.0f));
    st->phase_a += f0 / sr;
    if (st->phase_a >= 1.0f) st->phase_a -= floorf(st->phase_a);
    st->phase_b += (f0 * 1.0065f) / sr;
    if (st->phase_b >= 1.0f) st->phase_b -= floorf(st->phase_b);

    float noise = (gf_prng_f32(&st->rng) * 2.0f - 1.0f) * gf_clampf(p->breath, 0.0f, 1.0f) * 0.32f;
    float src = (rosenberg_glottal(st->phase_a) + rosenberg_glottal(st->phase_b)) * 0.45f + noise;

    float v_pos = gf_clampf(p->vowel, 0.0f, 1.0f) * 4.0f;
    int v0 = (int)floorf(v_pos);
    if (v0 > 3) v0 = 3;
    int v1 = v0 + 1;
    float vt = v_pos - (float)v0;
    float shift_mul = powf(2.0f, gf_clampf(p->shift, -12.0f, 12.0f) / 12.0f);

    float sum_l = 0.0f, sum_r = 0.0f;
    for (int f = 0; f < 4; ++f) {
        float ff = gf_lerpf(k_vowel_f[v0][f], k_vowel_f[v1][f], vt) * shift_mul;
        ff = gf_clampf(ff, 120.0f, sr * 0.42f);
        float fc = gf_clampf(2.0f * sinf(GF_PI * ff / sr), 0.002f, 1.15f);
        float q = 0.095f + (float)f * 0.022f;
        float hp = src - st->f_lp[f] - q * st->f_bp[f];
        st->f_bp[f] += fc * hp;
        st->f_lp[f] += fc * st->f_bp[f];
        st->f_bp[f] = gf_clampf(st->f_bp[f], -4.0f, 4.0f);
        st->f_lp[f] = gf_clampf(st->f_lp[f], -4.0f, 4.0f);

        float val = st->f_bp[f] * k_vowel_g[f];
        if (f & 1) {
            sum_l += val * 0.46f;
            sum_r += val * 0.68f;
        } else {
            sum_l += val * 0.68f;
            sum_r += val * 0.46f;
        }
    }

    *out_l = tanhf(sum_l * st->amp_env * 0.62f);
    *out_r = tanhf(sum_r * st->amp_env * 0.62f);
}

/* =========================================================================
 * 4. Multi-String Sympathetic Harp (6-String Extended Karplus-Strong)
 * ========================================================================= */

static const float k_harp_semis[GF_HARP_STRINGS] = { 0.0f, 7.0f, 12.0f, 19.0f, 24.0f, -12.0f };

void gf_harp_params_default(GFHarpParams *p) {
    if (!p) return;
    p->mix = 0.0f;
    p->pick_pos = 0.34f;
    p->stiffness = 0.24f;
    p->damping = 0.26f;
    p->sympathy = 0.22f;
}

void gf_harp_init(GFHarpState *st, uint32_t seed) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->base_freq = 220.0f;
    for (int i = 0; i < GF_HARP_STRINGS; ++i) {
        st->freqs[i] = st->base_freq * powf(2.0f, k_harp_semis[i] / 12.0f);
    }
    gf_prng_seed(&st->rng, seed ? seed : 0x4A995004u);
}

void gf_harp_note_on(GFHarpState *st, const GFHarpParams *p, float freq_hz, float velocity, float sample_rate) {
    if (!st || !p) return;
    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    st->base_freq = gf_clampf(freq_hz, 55.0f, 1600.0f);
    float vel = gf_clampf(velocity, 0.1f, 1.0f);
    float pick = gf_clampf(p->pick_pos, 0.05f, 0.95f);

    for (int s = 0; s < GF_HARP_STRINGS; ++s) {
        float f = gf_clampf(st->base_freq * powf(2.0f, k_harp_semis[s] / 12.0f), 46.0f, 3400.0f);
        st->freqs[s] = f;
        int len = (int)gf_clampf(sr / f, 12.0f, (float)(GF_HARP_MAX_DELAY - 4));
        int pick_off = (int)((float)len * pick);
        if (pick_off < 1) pick_off = 1;
        /* Primary string + subtle sympathetic harmonic pluck on octaves/fifths */
        float amp = (s == 0) ? (vel * 0.52f) : (vel * 0.14f * (0.4f + p->sympathy));
        for (int i = 0; i < len; ++i) {
            float n = gf_prng_f32(&st->rng) * 2.0f - 1.0f;
            int idx = (st->write_pos[s] - i + GF_HARP_MAX_DELAY) & (GF_HARP_MAX_DELAY - 1);
            int p_idx = (st->write_pos[s] - ((i + pick_off) % len) + GF_HARP_MAX_DELAY) & (GF_HARP_MAX_DELAY - 1);
            st->lines[s][idx] = gf_clampf(st->lines[s][idx] + n * amp - st->lines[s][p_idx] * 0.18f * amp, -1.5f, 1.5f);
        }
    }
}

void gf_harp_step(GFHarpState *st, const GFHarpParams *p, float *out_l, float *out_r, float sample_rate) {
    if (!st || !p || !out_l || !out_r) return;
    *out_l = 0.0f;
    *out_r = 0.0f;
    if (p->mix <= 0.0005f) return;

    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    float damp = gf_clampf(p->damping, 0.02f, 0.95f);
    float stiff = gf_clampf(p->stiffness, 0.0f, 0.85f);
    float symp = gf_clampf(p->sympathy, 0.0f, 0.45f);
    float decay = 0.9965f - damp * 0.016f;

    float string_outs[GF_HARP_STRINGS];
    float bridge_sum = 0.0f;
    for (int s = 0; s < GF_HARP_STRINGS; ++s) {
        float d = gf_clampf(sr / (st->freqs[s] > 40.0f ? st->freqs[s] : 220.0f), 8.0f, (float)(GF_HARP_MAX_DELAY - 4));
        int di = (int)d;
        float frac = d - (float)di;
        int r0 = (st->write_pos[s] - di + GF_HARP_MAX_DELAY) & (GF_HARP_MAX_DELAY - 1);
        int r1 = (r0 - 1 + GF_HARP_MAX_DELAY) & (GF_HARP_MAX_DELAY - 1);
        float raw = st->lines[s][r0] * (1.0f - frac) + st->lines[s][r1] * frac;
        string_outs[s] = raw;
        bridge_sum += raw;
    }
    bridge_sum *= (symp * 0.028f);

    float sum_l = 0.0f, sum_r = 0.0f;
    for (int s = 0; s < GF_HARP_STRINGS; ++s) {
        float x = string_outs[s] + bridge_sum;
        /* One-pole string damping */
        float lp_c = 0.14f + (1.0f - damp) * 0.62f;
        st->lp_state[s] += (x - st->lp_state[s]) * lp_c;
        /* First-order allpass dispersion for metallic harp stiffness */
        float ap = -stiff * st->lp_state[s] + st->ap_x1[s] + stiff * st->ap_y1[s];
        st->ap_x1[s] = st->lp_state[s];
        st->ap_y1[s] = gf_clampf(ap, -2.0f, 2.0f);

        float fb = gf_clampf(st->ap_y1[s] * decay, -1.8f, 1.8f);
        st->lines[s][st->write_pos[s]] = fb;
        st->write_pos[s] = (st->write_pos[s] + 1) & (GF_HARP_MAX_DELAY - 1);

        float pan = -0.65f + (float)s * (1.30f / (float)(GF_HARP_STRINGS - 1));
        float gl = 0.5f * (1.0f - pan * 0.6f);
        float gr = 0.5f * (1.0f + pan * 0.6f);
        sum_l += string_outs[s] * gl;
        sum_r += string_outs[s] * gr;
    }

    *out_l = tanhf(sum_l * 0.72f);
    *out_r = tanhf(sum_r * 0.72f);
}
