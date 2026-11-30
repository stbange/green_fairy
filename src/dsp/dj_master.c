#include "dsp/dj_master.h"

#include "core/math3d.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static float db_to_lin(float db) {
    return powf(10.0f, db * 0.05f);
}

static float lin_to_db(float lin) {
    if (lin < 1e-6f) return -120.0f;
    return 20.0f * log10f(lin);
}

static float biquad_step(GFBiquad *b, float x, float b0, float b1, float b2, float a1, float a2) {
    float y = b0 * x + b->z1;
    b->z1 = b1 * x - a1 * y + b->z2;
    b->z2 = b2 * x - a2 * y;
    return y;
}

static float ladder_lp4(float stg[4], float x, float g, float res) {
    float k = res * 3.55f;
    float fb = gf_fast_tanhf(x - k * stg[3]);
    float s = fb;
    for (int i = 0; i < 4; ++i) {
        stg[i] += g * (gf_fast_tanhf(s) - gf_fast_tanhf(stg[i]));
        s = stg[i];
    }
    return s;
}

static float ladder_hp4(float stg[4], float x, float g, float res) {
    float k = res * 3.1f;
    float lp = stg[3];
    float fb = gf_fast_tanhf(x - k * (x - lp));
    float s = fb;
    for (int i = 0; i < 4; ++i) {
        stg[i] += g * (gf_fast_tanhf(s) - gf_fast_tanhf(stg[i]));
        s = stg[i];
    }
    /* High-pass complement of 4-pole cascaded low-pass */
    return fb - 4.0f * stg[0] + 6.0f * stg[1] - 4.0f * stg[2] + stg[3];
}

void gf_dj_master_params_default(GFDjMasterParams *p) {
    if (!p) return;
    memset(p, 0, sizeof(*p));
    p->dj_filter = 0.0f;
    p->dj_filter_res = 0.25f;
    p->dj_freeze = false;
    p->dj_stutter = false;
    p->dj_stutter_div = 2; /* 1/16 note default */
    p->dj_washout = false;
    p->hpf_hz = 20.0f;
    p->tilt_db = 0.0f;
    p->limiter_on = true;
    p->limiter_ceil_db = -0.3f;
    p->limiter_drive_db = 0.0f;
}

bool gf_dj_master_init(GFDjMasterState *st, float sample_rate) {
    if (!st) return false;
    memset(st, 0, sizeof(*st));
    st->sample_rate = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    st->stut_l = (float *)calloc(GF_STUTTER_BUF_LEN, sizeof(float));
    st->stut_r = (float *)calloc(GF_STUTTER_BUF_LEN, sizeof(float));
    if (!st->stut_l || !st->stut_r) {
        gf_dj_master_destroy(st);
        return false;
    }
    gf_dj_master_reset(st);
    return true;
}

void gf_dj_master_destroy(GFDjMasterState *st) {
    if (!st) return;
    free(st->stut_l);
    free(st->stut_r);
    st->stut_l = NULL;
    st->stut_r = NULL;
}

void gf_dj_master_reset(GFDjMasterState *st) {
    if (!st) return;
    float sr = (st->sample_rate >= 8000.0f) ? st->sample_rate : 44100.0f;
    float *sl = st->stut_l;
    float *sr_b = st->stut_r;
    memset(st, 0, sizeof(*st));
    st->sample_rate = sr;
    st->stut_l = sl;
    st->stut_r = sr_b;
    if (sl) memset(sl, 0, GF_STUTTER_BUF_LEN * sizeof(float));
    if (sr_b) memset(sr_b, 0, GF_STUTTER_BUF_LEN * sizeof(float));
    st->c_lim_rel = 1.0f - expf(-1.0f / (sr * 0.080f));
    st->c_tilt_alpha = 1.0f - expf(-GF_TAU * 1000.0f / sr);
    st->c_alpha_m = 1.0f - expf(-1.0f / (sr * 0.40f));
    st->c_alpha_s = 1.0f - expf(-1.0f / (sr * 3.00f));
    st->c_alpha_c = 1.0f - expf(-1.0f / (sr * 0.15f));
    st->meters.lufs_momentary = -70.0f;
    st->meters.lufs_short = -70.0f;
    st->meters.true_peak_db = -120.0f;
    st->meters.stereo_corr = 1.0f;
}

void gf_dj_master_fx_mods(const GFDjMasterState *st, const GFDjMasterParams *p,
                          bool *out_freeze, float *out_reverb_wet_add,
                          float *out_reverb_decay_add, float *out_delay_fb_add) {
    float wash = st ? st->washout_env : 0.0f;
    bool frz = (p && p->dj_freeze);
    if (out_freeze) *out_freeze = frz;
    if (out_reverb_wet_add) *out_reverb_wet_add = wash * 0.55f + (frz ? 0.35f : 0.0f);
    if (out_reverb_decay_add) *out_reverb_decay_add = wash * 0.14f;
    if (out_delay_fb_add) *out_delay_fb_add = wash * 0.35f;
}

static void compute_hpf_coeffs(float hz, float sr, float *b0, float *b1, float *b2, float *a1, float *a2) {
    float w0 = GF_TAU * gf_clampf(hz, 15.0f, sr * 0.42f) / sr;
    float c = cosf(w0);
    float s = sinf(w0);
    float alpha = s / 1.41421356f; /* Butterworth Q = 0.7071 */
    float a0 = 1.0f + alpha;
    float inv = 1.0f / a0;
    *b0 = (1.0f + c) * 0.5f * inv;
    *b1 = -(1.0f + c) * inv;
    *b2 = *b0;
    *a1 = (-2.0f * c) * inv;
    *a2 = (1.0f - alpha) * inv;
}

void gf_dj_master_process_sample(GFDjMasterState *st, const GFDjMasterParams *p,
                                 float bpm, float in_l, float in_r,
                                 float *out_l, float *out_r) {
    if (!st || !p || !out_l || !out_r) return;
    float sr = st->sample_rate;
    float l = in_l;
    float r = in_r;

    /* 1. DJ Bipolar Master Filter ([-1, 0) = resonant 24dB LP, 0 = transparent, (0, +1] = resonant 24dB HP) */
    float target_dj = gf_clampf(p->dj_filter, -1.0f, 1.0f);
    st->smooth_dj_filter += 0.004f * (target_dj - st->smooth_dj_filter);
    float djf = st->smooth_dj_filter;
    float dj_res = gf_clampf(p->dj_filter_res, 0.0f, 0.90f);

    if (djf < -0.005f) {
        float amt = gf_clampf((-djf - 0.005f) / 0.995f, 0.0f, 1.0f);
        float cutoff = 18000.0f * powf(55.0f / 18000.0f, amt);
        float g = gf_clampf(1.0f - expf(-GF_TAU * cutoff / sr), 0.002f, 0.92f);
        float fl = ladder_lp4(st->lp_l, l, g, dj_res);
        float fr = ladder_lp4(st->lp_r, r, g, dj_res);
        float blend = gf_clampf(amt * 14.0f, 0.0f, 1.0f);
        l = gf_lerpf(l, fl, blend);
        r = gf_lerpf(r, fr, blend);
    } else if (djf > 0.005f) {
        float amt = gf_clampf((djf - 0.005f) / 0.995f, 0.0f, 1.0f);
        float cutoff = 28.0f * powf(9500.0f / 28.0f, amt);
        float g = gf_clampf(1.0f - expf(-GF_TAU * cutoff / sr), 0.002f, 0.92f);
        float fl = ladder_hp4(st->hp_l, l, g, dj_res);
        float fr = ladder_hp4(st->hp_r, r, g, dj_res);
        float blend = gf_clampf(amt * 14.0f, 0.0f, 1.0f);
        l = gf_lerpf(l, fl, blend);
        r = gf_lerpf(r, fr, blend);
    }

    /* 2. Momentary Beat-Synced Stereo Stutter Repeater */
    if (st->stut_l && st->stut_r) {
        st->stut_l[st->stut_wpos] = l;
        st->stut_r[st->stut_wpos] = r;
        if (st->stut_filled < GF_STUTTER_BUF_LEN) st->stut_filled++;

        if (p->dj_stutter) {
            if (!st->stut_latched) {
                static const float div_beats[4] = {1.0f, 0.5f, 0.25f, 0.125f};
                int d_idx = p->dj_stutter_div < 0 ? 0 : (p->dj_stutter_div > 3 ? 3 : p->dj_stutter_div);
                float eff_bpm = gf_clampf(bpm, 30.0f, 240.0f);
                uint32_t len = (uint32_t)((60.0f / eff_bpm) * div_beats[d_idx] * sr);
                if (len < 256u) len = 256u;
                if (len > (GF_STUTTER_BUF_LEN - 256u)) len = GF_STUTTER_BUF_LEN - 256u;
                if (st->stut_filled > 256u && len > st->stut_filled - 64u) len = st->stut_filled - 64u;
                st->stut_len = len;
                st->stut_start = (st->stut_wpos + GF_STUTTER_BUF_LEN - len) & GF_STUTTER_BUF_MASK;
                st->stut_play = 0u;
                st->stut_latched = true;
            }
            uint32_t ridx = (st->stut_start + st->stut_play) & GF_STUTTER_BUF_MASK;
            float sl = st->stut_l[ridx];
            float sr_s = st->stut_r[ridx];
            /* 64-sample micro-fade at loop edges prevents clicks */
            float edge = 1.0f;
            if (st->stut_play < 64u) edge = (float)st->stut_play / 64.0f;
            else if (st->stut_play + 64u > st->stut_len) edge = (float)(st->stut_len - st->stut_play) / 64.0f;
            l = sl * (0.35f + 0.65f * edge);
            r = sr_s * (0.35f + 0.65f * edge);
            st->stut_play = (st->stut_play + 1u) % st->stut_len;
        } else {
            st->stut_latched = false;
        }
        st->stut_wpos = (st->stut_wpos + 1u) & GF_STUTTER_BUF_MASK;
    }

    /* 3. Momentary DJ Washout Transition (smooth HPF rise + airy ducking, crisp drop on release) */
    if (p->dj_washout) {
        st->washout_env = gf_clampf(st->washout_env + (1.0f / (sr * 0.90f)), 0.0f, 1.0f);
    } else {
        st->washout_env = gf_clampf(st->washout_env - (1.0f / (sr * 0.04f)), 0.0f, 1.0f);
    }
    if (st->washout_env > 0.002f) {
        float whz = 60.0f * powf(2400.0f / 60.0f, st->washout_env);
        float b0, b1, b2, a1, a2;
        compute_hpf_coeffs(whz, sr, &b0, &b1, &b2, &a1, &a2);
        float wl = biquad_step(&st->wash_hp_l, l, b0, b1, b2, a1, a2);
        float wr = biquad_step(&st->wash_hp_r, r, b0, b1, b2, a1, a2);
        float atten = 1.0f - 0.25f * st->washout_env;
        l = gf_lerpf(l, wl, st->washout_env) * atten;
        r = gf_lerpf(r, wr, st->washout_env) * atten;
    }

    /* 4. Mastering Rumble High-Pass Filter (20-250 Hz, 2-pole Butterworth) */
    if (p->hpf_hz > 20.5f) {
        float b0, b1, b2, a1, a2;
        compute_hpf_coeffs(gf_clampf(p->hpf_hz, 20.0f, 250.0f), sr, &b0, &b1, &b2, &a1, &a2);
        l = biquad_step(&st->hpf_l, l, b0, b1, b2, a1, a2);
        r = biquad_step(&st->hpf_r, r, b0, b1, b2, a1, a2);
    }

    /* 5. Mastering 1 kHz Pivot Tilt EQ (-6..+6 dB) */
    float tilt_db = gf_clampf(p->tilt_db, -6.0f, 6.0f);
    if (fabsf(tilt_db) > 0.02f) {
        st->tilt_lp_l += st->c_tilt_alpha * (l - st->tilt_lp_l);
        st->tilt_lp_r += st->c_tilt_alpha * (r - st->tilt_lp_r);
        float hi_l = l - st->tilt_lp_l;
        float hi_r = r - st->tilt_lp_r;
        float g_hi = db_to_lin(tilt_db * 0.5f);
        float g_lo = db_to_lin(-tilt_db * 0.5f);
        l = st->tilt_lp_l * g_lo + hi_l * g_hi;
        r = st->tilt_lp_r * g_lo + hi_r * g_hi;
    }

    /* 6. 32-Sample Lookahead Smooth Brickwall Limiter (clickless attack ramp ahead of peaks, 80ms release) */
    if (p->limiter_on) {
        float drive = (fabsf(p->limiter_drive_db) < 1e-4f) ? 1.0f : db_to_lin(gf_clampf(p->limiter_drive_db, 0.0f, 12.0f));
        float ceil_lin = db_to_lin(gf_clampf(p->limiter_ceil_db, -6.0f, 0.0f));
        float dl_in = l * drive;
        float dr_in = r * drive;
        float in_pk = fabsf(dl_in) > fabsf(dr_in) ? fabsf(dl_in) : fabsf(dr_in);

        uint32_t idx = st->look_pos;
        float dl = st->look_l[idx];
        float dr = st->look_r[idx];
        st->look_l[idx] = dl_in;
        st->look_r[idx] = dr_in;
        st->look_pk[idx] = in_pk;
        st->look_pos = (idx + 1u) & (GF_LIMITER_LOOKAHEAD - 1u);

        float win_pk = in_pk;
        for (uint32_t k = 0; k < GF_LIMITER_LOOKAHEAD; ++k) {
            if (st->look_pk[k] > win_pk) win_pk = st->look_pk[k];
        }

        if (win_pk > st->lim_env) {
            st->lim_env += (win_pk - st->lim_env) * (2.5f / (float)GF_LIMITER_LOOKAHEAD);
        } else {
            st->lim_env += st->c_lim_rel * (win_pk - st->lim_env);
        }

        float del_pk = fabsf(dl) > fabsf(dr) ? fabsf(dl) : fabsf(dr);
        float eff_env = st->lim_env > del_pk ? st->lim_env : del_pk;
        float gain = (eff_env > ceil_lin && eff_env > 1e-6f) ? (ceil_lin / eff_env) : 1.0f;
        l = dl * gain;
        r = dr * gain;

        float gr = (st->lim_env > ceil_lin && st->lim_env > 1e-6f) ? lin_to_db(ceil_lin / st->lim_env) : 0.0f;
        st->lim_gr_db = gr;
        if (gr < st->lim_gr_block_min) st->lim_gr_block_min = gr;
    } else {
        l = gf_fast_tanhf(l);
        r = gf_fast_tanhf(r);
        st->lim_gr_db = 0.0f;
    }

    /* 7. Stereo Correlation & BS.1770 K-Weighted LUFS Metering */
    float k1_l = biquad_step(&st->kw1_l, l, 1.53512486f, -2.69169619f, 1.19839281f, -1.69065929f, 0.73248077f);
    float k1_r = biquad_step(&st->kw1_r, r, 1.53512486f, -2.69169619f, 1.19839281f, -1.69065929f, 0.73248077f);
    float k2_l = biquad_step(&st->kw2_l, k1_l, 1.0f, -2.0f, 1.0f, -1.99004745f, 0.99007225f);
    float k2_r = biquad_step(&st->kw2_r, k1_r, 1.0f, -2.0f, 1.0f, -1.99004745f, 0.99007225f);

    float energy = k2_l * k2_l + k2_r * k2_r;
    st->lufs_m_acc += st->c_alpha_m * (energy - st->lufs_m_acc);
    st->lufs_s_acc += st->c_alpha_s * (energy - st->lufs_s_acc);

    st->corr_lr += st->c_alpha_c * (l * r - st->corr_lr);
    st->corr_ll += st->c_alpha_c * (l * l - st->corr_ll);
    st->corr_rr += st->c_alpha_c * (r * r - st->corr_rr);

    float ap = fabsf(l) > fabsf(r) ? fabsf(l) : fabsf(r);
    if (ap > st->peak_hold) st->peak_hold = ap;
    else st->peak_hold *= 0.9997f;

    *out_l = l;
    *out_r = r;
}

void gf_dj_master_update_meters(GFDjMasterState *st, GFMasterMeters *out) {
    if (!st) return;
    float denom = sqrtf(st->corr_ll * st->corr_rr);
    float corr = (denom > 1e-8f) ? gf_clampf(st->corr_lr / denom, -1.0f, 1.0f) : 1.0f;
    float lm = (st->lufs_m_acc > 1e-10f) ? (-0.691f + 10.0f * log10f(st->lufs_m_acc)) : -70.0f;
    float ls = (st->lufs_s_acc > 1e-10f) ? (-0.691f + 10.0f * log10f(st->lufs_s_acc)) : -70.0f;
    st->meters.stereo_corr = corr;
    st->meters.lufs_momentary = gf_clampf(lm, -70.0f, 6.0f);
    st->meters.lufs_short = gf_clampf(ls, -70.0f, 6.0f);
    st->meters.limiter_gr_db = st->lim_gr_block_min;
    st->lim_gr_block_min = 0.0f;
    st->meters.true_peak_db = gf_clampf(lin_to_db(st->peak_hold), -120.0f, 6.0f);
    if (out) *out = st->meters;
}
