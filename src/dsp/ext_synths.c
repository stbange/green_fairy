#include "dsp/ext_synths.h"

#include "core/math3d.h"

#include <math.h>
#include <string.h>

/* =========================================================================
 * 1. Modal Resonator (6-Voice Polyphonic 12-Mode Coupled Resonant Bank)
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
    st->norm_smooth = 0.55f;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        st->voices[i].base_freq = 220.0f;
        st->voices[i].midi_note = -1;
    }
    gf_prng_seed(&st->rng, seed ? seed : 0xA11CE501u);
}

static int pick_modal_voice(GFModalState *st, int midi_note) {
    if (midi_note >= 0) {
        for (int i = 0; i < GF_EXT_POLY; ++i) {
            if (st->voices[i].active && st->voices[i].midi_note == midi_note) return i;
        }
    }
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (!st->voices[i].active) return i;
    }
    int best = 0;
    uint32_t oldest = UINT32_MAX;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (!st->voices[i].gate && st->voices[i].age < oldest) {
            oldest = st->voices[i].age;
            best = i;
        }
    }
    if (oldest != UINT32_MAX) return best;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (st->voices[i].age < oldest) {
            oldest = st->voices[i].age;
            best = i;
        }
    }
    return best;
}

void gf_modal_note_on_ex(GFModalState *st, int midi_note, float freq_hz, float velocity) {
    if (!st) return;
    float f = gf_clampf(freq_hz, 32.0f, 2600.0f);
    int idx = pick_modal_voice(st, midi_note);
    GFModalVoice *v = &st->voices[idx];
    if (!v->active) {
        memset(v->bp, 0, sizeof(v->bp));
        memset(v->lp, 0, sizeof(v->lp));
        v->exc_lp = 0.0f;
        v->bow_env = 0.0f;
    }
    v->base_freq = f;
    v->vel = gf_clampf(velocity, 0.05f, 1.0f);
    v->strike_env = 1.0f;
    v->midi_note = midi_note;
    v->age = ++st->age_counter;
    v->gate = true;
    v->active = true;
}

void gf_modal_note_on(GFModalState *st, float freq_hz, float velocity) {
    gf_modal_note_on_ex(st, -1, freq_hz, velocity);
}

void gf_modal_note_off_note(GFModalState *st, int midi_note) {
    if (!st) return;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (midi_note < 0 || st->voices[i].midi_note == midi_note) {
            st->voices[i].gate = false;
        }
    }
}

void gf_modal_note_off(GFModalState *st) {
    gf_modal_note_off_note(st, -1);
}

void gf_modal_step(GFModalState *st, const GFModalParams *p, float ext_in, float pitch_cv,
                   float *out_l, float *out_r, float sample_rate) {
    if (!st || !p || !out_l || !out_r) return;
    *out_l = 0.0f;
    *out_r = 0.0f;
    if (p->mix <= 0.0005f && fabsf(ext_in) < 1e-5f) return;

    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    float st_v = gf_clampf(p->structure, 0.0f, 1.0f);
    float bright = gf_clampf(p->brightness, 0.0f, 1.0f);
    float damp = gf_clampf(p->damping, 0.0f, 1.0f);
    float pos = gf_clampf(p->position, 0.05f, 0.95f);
    float pitch_mul = (fabsf(pitch_cv) < 1e-5f) ? 1.0f : gf_fast_exp2f(gf_clampf(pitch_cv, -3.0f, 3.0f));

    /* Cache per-mode ratios, strike node weights, and damping rolloff when params are steady */
    if (!st->cache_valid ||
        fabsf(st_v - st->c_struct) > 1e-4f || fabsf(bright - st->c_bright) > 1e-4f ||
        fabsf(damp - st->c_damp) > 1e-4f || fabsf(pos - st->c_pos) > 1e-4f) {
        for (int m = 0; m < GF_MODAL_MODES; ++m) {
            float harm = (float)(m + 1);
            st->ratios[m] = (st_v < 0.5f)
                ? gf_lerpf(harm, k_modal_wood[m], st_v * 2.0f)
                : gf_lerpf(k_modal_wood[m], k_modal_bell[m], (st_v - 0.5f) * 2.0f);
            float node_w = fabsf(sinf(GF_PI * harm * pos));
            float rolloff = 1.0f / powf(harm, 1.35f - bright * 0.95f);
            st->weights[m] = (0.25f + 0.75f * node_w) * rolloff;
            st->qs[m] = gf_clampf(0.0028f + damp * 0.042f + (float)m * (0.0012f + (1.0f - bright) * 0.0045f), 0.002f, 0.55f);
        }
        st->c_struct = st_v;
        st->c_bright = bright;
        st->c_damp = damp;
        st->c_pos = pos;
        st->cache_valid = true;
    }

    int any_active = 0;
    for (int vi = 0; vi < GF_EXT_POLY; ++vi) {
        if (st->voices[vi].active) any_active++;
    }
    if (any_active == 0 && p->exciter == 3 && fabsf(ext_in) > 1e-5f) {
        st->voices[0].active = true;
        any_active = 1;
    }
    if (any_active == 0) return;

    float strike_dec = expf(-1.0f / (sr * (0.0045f + (1.0f - bright) * 0.012f)));
    float sum_l = 0.0f, sum_r = 0.0f;

    for (int vi = 0; vi < GF_EXT_POLY; ++vi) {
        GFModalVoice *v = &st->voices[vi];
        if (!v->active) continue;

        float noise = gf_prng_f32(&st->rng) * 2.0f - 1.0f;
        float exc = 0.0f;
        if (p->exciter == 0) {
            if (v->strike_env > 1e-7f) {
                float lp_c = 0.08f + bright * 0.55f;
                v->exc_lp += (noise - v->exc_lp) * lp_c;
                exc = (v->exc_lp * 0.65f + noise * 0.35f) * v->strike_env * v->vel * 0.52f;
                v->strike_env *= strike_dec;
            } else {
                v->strike_env = 0.0f;
            }
        } else if (p->exciter == 1) {
            float tgt = v->gate ? v->vel : 0.0f;
            v->bow_env = gf_flush_denorm(v->bow_env + (tgt - v->bow_env) * (1.0f / (sr * 0.045f)));
            v->exc_lp = gf_flush_denorm(v->exc_lp + (noise - v->exc_lp) * (0.14f + bright * 0.35f));
            exc = gf_fast_tanhf((noise - v->exc_lp) * 2.4f) * v->bow_env * 0.14f;
        } else if (p->exciter == 2) {
            float tgt = v->gate ? v->vel : 0.0f;
            v->bow_env = gf_flush_denorm(v->bow_env + (tgt - v->bow_env) * (1.0f / (sr * 0.030f)));
            v->exc_lp = gf_flush_denorm(v->exc_lp + (noise - v->exc_lp) * 0.25f);
            exc = v->exc_lp * v->bow_env * 0.18f;
        }
        exc += ext_in * (p->exciter == 3 ? 0.65f : 0.16f);

        float f0 = v->base_freq * pitch_mul;
        float w_scale = GF_TAU / sr;
        float v_energy = 0.0f;
        for (int m = 0; m < GF_MODAL_MODES; ++m) {
            float mf = f0 * st->ratios[m];
            if (mf >= sr * 0.43f) continue;

            float w = mf * w_scale;
            float f_coef = gf_clampf(w * (1.0f - w * w * 0.0416667f), 0.0005f, 1.15f);
            float hp = exc - v->lp[m] - st->qs[m] * v->bp[m];
            v->bp[m] = gf_flush_denorm(gf_clampf(v->bp[m] + f_coef * hp, -4.0f, 4.0f));
            v->lp[m] = gf_flush_denorm(gf_clampf(v->lp[m] + f_coef * v->bp[m], -4.0f, 4.0f));

            float sig = v->bp[m] * st->weights[m];
            v_energy += fabsf(sig);
            if ((m + vi) & 1) {
                sum_l += sig * 0.44f;
                sum_r += sig * 0.70f;
            } else {
                sum_l += sig * 0.70f;
                sum_r += sig * 0.44f;
            }
        }
        bool strike_done = (p->exciter == 0 && v->strike_env == 0.0f && fabsf(ext_in) < 1e-6f);
        if ((!v->gate || strike_done) && v->strike_env < 1e-4f && v->bow_env < 1e-4f && v_energy < 1e-5f && p->exciter != 3) {
            v->active = false;
        }
    }

    float target_norm = 0.55f / sqrtf(1.0f + 0.35f * (float)(any_active - 1));
    st->norm_smooth += 0.003f * (target_norm - st->norm_smooth);
    *out_l = gf_fast_tanhf(sum_l * st->norm_smooth);
    *out_r = gf_fast_tanhf(sum_r * st->norm_smooth);
}

/* =========================================================================
 * 2. West Coast Complex Oscillator + 5-Stage Wavefolder + Vactrol LPG (6-Voice Poly)
 * ========================================================================= */

static float buchla_wavefold(float x, float fold_depth, float sym) {
    float gain = 1.0f + fold_depth * 6.5f;
    float bias = sym * fold_depth * 1.35f;
    float y = x * gain + bias;
    for (int s = 0; s < 5; ++s) {
        if (y > 1.0f) y = 2.0f - y;
        else if (y < -1.0f) y = -2.0f - y;
    }
    /* Remove static DC offset from asymmetric wavefolding so note attacks never step-click */
    float b0 = bias;
    for (int s = 0; s < 5; ++s) {
        if (b0 > 1.0f) b0 = 2.0f - b0;
        else if (b0 < -1.0f) b0 = -2.0f - b0;
    }
    return sinf(y * 1.5707963f) - sinf(b0 * 1.5707963f) * 0.85f;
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
    st->norm_smooth = 0.75f;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        st->voices[i].freq = 110.0f;
        st->voices[i].midi_note = -1;
    }
    gf_prng_seed(&st->rng, seed ? seed : 0xB0C41A02u);
}

static int pick_wc_voice(GFWestCoastState *st, int midi_note) {
    if (midi_note >= 0) {
        for (int i = 0; i < GF_EXT_POLY; ++i) {
            if (st->voices[i].active && st->voices[i].midi_note == midi_note) return i;
        }
    }
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (!st->voices[i].active) return i;
    }
    int best = 0;
    uint32_t oldest = UINT32_MAX;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (!st->voices[i].gate && st->voices[i].age < oldest) {
            oldest = st->voices[i].age;
            best = i;
        }
    }
    if (oldest != UINT32_MAX) return best;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (st->voices[i].age < oldest) {
            oldest = st->voices[i].age;
            best = i;
        }
    }
    return best;
}

void gf_westcoast_note_on_ex(GFWestCoastState *st, int midi_note, float freq_hz, float velocity) {
    if (!st) return;
    int idx = pick_wc_voice(st, midi_note);
    GFWestCoastVoice *v = &st->voices[idx];
    float f = gf_clampf(freq_hz, 24.0f, 3200.0f);
    if (!v->active) {
        v->car_phase = 0.0f;
        v->mod_phase = 0.0f;
        v->lpg_flt = 0.0f;
        v->lpg_env = 0.0f;
        v->lpg_tail = 0.0f;
    }
    v->freq = f;
    v->lpg_target = gf_clampf(velocity, 0.1f, 1.0f);
    v->midi_note = midi_note;
    v->age = ++st->age_counter;
    v->gate = true;
    v->active = true;
}

void gf_westcoast_note_on(GFWestCoastState *st, float freq_hz, float velocity) {
    gf_westcoast_note_on_ex(st, -1, freq_hz, velocity);
}

void gf_westcoast_note_off_note(GFWestCoastState *st, int midi_note) {
    if (!st) return;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (midi_note < 0 || st->voices[i].midi_note == midi_note) {
            st->voices[i].gate = false;
        }
    }
}

void gf_westcoast_note_off(GFWestCoastState *st) {
    gf_westcoast_note_off_note(st, -1);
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

    /* Rising edge trigger pings the most recent voice (or voice 0) smoothly */
    if (trig_in > 0.45f && st->prev_trig <= 0.45f) {
        int latest = 0;
        uint32_t max_age = 0;
        for (int i = 0; i < GF_EXT_POLY; ++i) {
            if (st->voices[i].age > max_age) {
                max_age = st->voices[i].age;
                latest = i;
            }
        }
        st->voices[latest].lpg_target = 1.0f;
        st->voices[latest].active = true;
    }
    st->prev_trig = trig_in;

    if (p->mix <= 0.0005f) {
        if (out_l) *out_l = 0.0f;
        if (out_r) *out_r = 0.0f;
        return;
    }

    float pitch_mul = (fabsf(pitch_cv) < 1e-5f) ? 1.0f : gf_fast_exp2f(gf_clampf(pitch_cv, -3.0f, 3.0f));
    float ratio = gf_clampf(p->ratio, 0.25f, 8.0f);
    float tzfm = gf_clampf(p->tzfm, 0.0f, 4.0f);
    float fold = gf_clampf(p->fold, 0.0f, 1.0f);
    float sym = p->symmetry + st->uncert_smooth * 0.08f;
    float dec = gf_clampf(p->lpg_decay, 0.04f, 3.0f);
    float atk_slew = 1.0f / (sr * 0.0028f); /* Natural ~2.8ms optical vactrol attack */
    float env_mul = expf(-1.0f / (sr * (0.045f + dec * 0.28f)));
    float tail_mul = expf(-1.0f / (sr * (0.14f + dec * 0.92f)));

    float sum_l = 0.0f, sum_r = 0.0f;
    int active_n = 0;

    for (int vi = 0; vi < GF_EXT_POLY; ++vi) {
        GFWestCoastVoice *v = &st->voices[vi];
        if (!v->active) continue;

        if (v->lpg_target > 0.0f) {
            v->lpg_env += (v->lpg_target - v->lpg_env) * atk_slew;
            v->lpg_tail += (v->lpg_target * 0.85f - v->lpg_tail) * atk_slew;
            if (!v->gate && v->lpg_env >= v->lpg_target * 0.92f) {
                v->lpg_target = 0.0f;
            }
        } else if (!v->gate) {
            v->lpg_env *= env_mul;
            v->lpg_tail *= tail_mul;
            if (v->lpg_env < 1e-4f && v->lpg_tail < 1e-4f) {
                v->active = false;
                continue;
            }
        }
        active_n++;

        float f0 = v->freq * pitch_mul;
        v->mod_phase += (f0 * ratio) / sr;
        if (v->mod_phase >= 1.0f) v->mod_phase -= floorf(v->mod_phase);
        float mod_sig = sinf(v->mod_phase * GF_TAU);

        float inst_f = f0 * (1.0f + mod_sig * tzfm);
        v->car_phase += inst_f / sr;
        v->car_phase -= floorf(v->car_phase);
        float car_sig = sinf(v->car_phase * GF_TAU);

        float folded = buchla_wavefold(car_sig, fold, sym);
        float vactrol = gf_clampf(v->lpg_env * 0.62f + v->lpg_tail * 0.48f, 0.0f, 1.0f);

        float sig = folded;
        if (p->lpg_mode == 0 || p->lpg_mode == 1) {
            float cut = 90.0f + vactrol * vactrol * 9800.0f;
            float a = gf_clampf(GF_TAU * gf_clampf(cut, 60.0f, sr * 0.42f) / sr, 0.002f, 0.88f);
            v->lpg_flt += (folded - v->lpg_flt) * a;
            sig = v->lpg_flt;
        }
        if (p->lpg_mode == 0 || p->lpg_mode == 2 || p->lpg_mode == 3) {
            sig *= vactrol;
        }

        float sub = car_sig * vactrol * 0.22f;
        float pan = -0.35f + (float)vi * (0.70f / (float)(GF_EXT_POLY - 1));
        float gl = 1.0f - pan * 0.35f;
        float gr = 1.0f + pan * 0.35f;
        sum_l += (sig + sub) * gl;
        sum_r += (sig * 0.92f - sub * 0.65f + folded * vactrol * 0.12f) * gr;
    }

    if (active_n > 0) {
        float target_norm = 0.75f / sqrtf(1.0f + 0.38f * (float)(active_n - 1));
        st->norm_smooth += 0.003f * (target_norm - st->norm_smooth);
    }
    float norm = (active_n > 0) ? st->norm_smooth : 0.0f;
    if (out_l) *out_l = gf_fast_tanhf(sum_l * norm);
    if (out_r) *out_r = gf_fast_tanhf(sum_r * norm);
}

/* =========================================================================
 * 3. Vocal Tract / Choir Formant Physical Synth (6-Voice Polyphonic Choir)
 * ========================================================================= */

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
    st->norm_smooth = 0.62f;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        st->voices[i].freq = 220.0f;
        st->voices[i].midi_note = -1;
    }
    gf_prng_seed(&st->rng, seed ? seed : 0xC4018003u);
}

static int pick_vocal_voice(GFVocalState *st, int midi_note) {
    if (midi_note >= 0) {
        for (int i = 0; i < GF_EXT_POLY; ++i) {
            if (st->voices[i].active && st->voices[i].midi_note == midi_note) return i;
        }
    }
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (!st->voices[i].active) return i;
    }
    int best = 0;
    uint32_t oldest = UINT32_MAX;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (!st->voices[i].gate && st->voices[i].age < oldest) {
            oldest = st->voices[i].age;
            best = i;
        }
    }
    if (oldest != UINT32_MAX) return best;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (st->voices[i].age < oldest) {
            oldest = st->voices[i].age;
            best = i;
        }
    }
    return best;
}

void gf_vocal_note_on_ex(GFVocalState *st, int midi_note, float freq_hz, float velocity) {
    if (!st) return;
    (void)velocity;
    int idx = pick_vocal_voice(st, midi_note);
    GFVocalVoice *v = &st->voices[idx];
    float f = gf_clampf(freq_hz, 55.0f, 1800.0f);
    if (!v->active) {
        memset(v->f_lp, 0, sizeof(v->f_lp));
        memset(v->f_bp, 0, sizeof(v->f_bp));
        v->amp_env = 0.0f;
        v->vib_phase = (float)idx * 0.17f;
    }
    v->freq = f;
    v->midi_note = midi_note;
    v->age = ++st->age_counter;
    v->gate = true;
    v->active = true;
}

void gf_vocal_note_on(GFVocalState *st, float freq_hz, float velocity) {
    gf_vocal_note_on_ex(st, -1, freq_hz, velocity);
}

void gf_vocal_note_off_note(GFVocalState *st, int midi_note) {
    if (!st) return;
    for (int i = 0; i < GF_EXT_POLY; ++i) {
        if (midi_note < 0 || st->voices[i].midi_note == midi_note) {
            st->voices[i].gate = false;
        }
    }
}

void gf_vocal_note_off(GFVocalState *st) {
    gf_vocal_note_off_note(st, -1);
}

static float rosenberg_glottal(float ph) {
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
    float v_pos = gf_clampf(p->vowel, 0.0f, 1.0f) * 4.0f;
    int v0 = (int)floorf(v_pos);
    if (v0 > 3) v0 = 3;
    int v1 = v0 + 1;
    float vt = v_pos - (float)v0;
    float shift_mul = gf_fast_exp2f(gf_clampf(p->shift, -12.0f, 12.0f) * (1.0f / 12.0f));
    float breath_amt = gf_clampf(p->breath, 0.0f, 1.0f) * 0.32f;

    float fc[4];
    float qs[4];
    for (int f = 0; f < 4; ++f) {
        float ff = gf_clampf(gf_lerpf(k_vowel_f[v0][f], k_vowel_f[v1][f], vt) * shift_mul, 120.0f, sr * 0.42f);
        fc[f] = gf_clampf(2.0f * sinf(GF_PI * ff / sr), 0.002f, 1.15f);
        qs[f] = 0.095f + (float)f * 0.022f;
    }

    float atk_r = 1.0f / (sr * 0.065f);
    float rel_r = 1.0f / (sr * 0.32f);
    float sum_l = 0.0f, sum_r = 0.0f;
    int active_n = 0;

    for (int vi = 0; vi < GF_EXT_POLY; ++vi) {
        GFVocalVoice *v = &st->voices[vi];
        if (!v->active) continue;

        float tgt = v->gate ? 1.0f : 0.0f;
        v->amp_env += (tgt - v->amp_env) * (v->gate ? atk_r : rel_r);
        if (!v->gate && v->amp_env < 1e-4f) {
            v->active = false;
            continue;
        }
        active_n++;

        v->vib_phase += (5.1f + (float)vi * 0.14f) / sr;
        if (v->vib_phase >= 1.0f) v->vib_phase -= 1.0f;
        float vib = sinf(v->vib_phase * GF_TAU) * p->vibrato * 0.018f;

        float f0 = v->freq * gf_fast_exp2f(gf_clampf(pitch_cv + vib, -3.0f, 3.0f));
        v->phase_a += f0 / sr;
        if (v->phase_a >= 1.0f) v->phase_a -= floorf(v->phase_a);
        v->phase_b += (f0 * 1.0065f) / sr;
        if (v->phase_b >= 1.0f) v->phase_b -= floorf(v->phase_b);

        float noise = (gf_prng_f32(&st->rng) * 2.0f - 1.0f) * breath_amt;
        float src = (rosenberg_glottal(v->phase_a) + rosenberg_glottal(v->phase_b)) * 0.45f + noise;

        float vl = 0.0f, vr = 0.0f;
        for (int f = 0; f < 4; ++f) {
            float hp = src - v->f_lp[f] - qs[f] * v->f_bp[f];
            v->f_bp[f] = gf_clampf(v->f_bp[f] + fc[f] * hp, -4.0f, 4.0f);
            v->f_lp[f] = gf_clampf(v->f_lp[f] + fc[f] * v->f_bp[f], -4.0f, 4.0f);
            float val = v->f_bp[f] * k_vowel_g[f];
            if ((f + vi) & 1) {
                vl += val * 0.46f;
                vr += val * 0.68f;
            } else {
                vl += val * 0.68f;
                vr += val * 0.46f;
            }
        }
        sum_l += vl * v->amp_env;
        sum_r += vr * v->amp_env;
    }

    if (active_n > 0) {
        float target_norm = 0.62f / sqrtf(1.0f + 0.38f * (float)(active_n - 1));
        st->norm_smooth += 0.003f * (target_norm - st->norm_smooth);
    }
    float norm = (active_n > 0) ? st->norm_smooth : 0.0f;
    *out_l = gf_fast_tanhf(sum_l * norm);
    *out_r = gf_fast_tanhf(sum_r * norm);
}

/* =========================================================================
 * 4. Multi-String Sympathetic Harp (True 6-String Polyphonic Karplus-Strong)
 * ========================================================================= */

static const float k_harp_symp_semis[GF_HARP_STRINGS] = { 0.0f, 7.0f, 12.0f, 19.0f, 24.0f, -12.0f };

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
        st->freqs[i] = st->base_freq * powf(2.0f, k_harp_symp_semis[i] / 12.0f);
        st->midi_notes[i] = -1;
    }
    gf_prng_seed(&st->rng, seed ? seed : 0x4A995004u);
}

static int pick_harp_string(GFHarpState *st, int midi_note) {
    if (midi_note >= 0) {
        for (int s = 0; s < GF_HARP_STRINGS; ++s) {
            if (st->midi_notes[s] == midi_note) return s;
        }
    }
    int best = 0;
    float lowest_e = 1e9f;
    for (int s = 0; s < GF_HARP_STRINGS; ++s) {
        if (st->energy[s] < 0.002f && st->ages[s] == 0u) return s;
        if (st->energy[s] < lowest_e) {
            lowest_e = st->energy[s];
            best = s;
        }
    }
    if (lowest_e < 0.01f) return best;
    uint32_t oldest = UINT32_MAX;
    for (int s = 0; s < GF_HARP_STRINGS; ++s) {
        if (st->ages[s] < oldest) {
            oldest = st->ages[s];
            best = s;
        }
    }
    return best;
}

void gf_harp_note_on_ex(GFHarpState *st, const GFHarpParams *p, int midi_note,
                        float freq_hz, float velocity, float sample_rate) {
    if (!st || !p) return;
    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    float f = gf_clampf(freq_hz, 48.0f, 2400.0f);
    st->base_freq = f;
    float vel = gf_clampf(velocity, 0.1f, 1.0f);
    float pick = gf_clampf(p->pick_pos, 0.05f, 0.95f);

    /* Allocate ONE string for this note — never retune or corrupt other ringing strings! */
    int s = pick_harp_string(st, midi_note);
    if (st->energy[s] < 0.001f) {
        memset(st->lines[s], 0, sizeof(st->lines[s]));
        st->lp_state[s] = 0.0f;
        st->ap_x1[s] = 0.0f;
        st->ap_y1[s] = 0.0f;
    }
    st->freqs[s] = f;
    st->midi_notes[s] = midi_note;
    st->ages[s] = ++st->age_counter;
    st->energy[s] = vel;

    int len = (int)gf_clampf(sr / f, 12.0f, (float)(GF_HARP_MAX_DELAY - 4));
    int pick_off = (int)((float)len * pick);
    if (pick_off < 1) pick_off = 1;
    float amp = vel * 0.58f;
    float prev_n = 0.0f;
    for (int i = 0; i < len; ++i) {
        float win = sinf(GF_PI * (float)i / (float)len);
        float raw_n = gf_prng_f32(&st->rng) * 2.0f - 1.0f;
        prev_n = 0.45f * prev_n + 0.55f * raw_n;
        float n = prev_n * win;
        int idx = (st->write_pos[s] - 1 - i + GF_HARP_MAX_DELAY) & (GF_HARP_MAX_DELAY - 1);
        int p_idx = (st->write_pos[s] - 1 - ((i + pick_off) % len) + GF_HARP_MAX_DELAY) & (GF_HARP_MAX_DELAY - 1);
        st->lines[s][idx] = gf_clampf(st->lines[s][idx] * 0.45f + n * amp - st->lines[s][p_idx] * 0.18f * amp, -1.5f, 1.5f);
    }

    /* Tune completely silent idle strings sympathetically without disturbing any ringing string */
    for (int k = 0; k < GF_HARP_STRINGS; ++k) {
        if (k == s || st->energy[k] > 0.002f) continue;
        float sf = gf_clampf(f * gf_fast_exp2f(k_harp_symp_semis[k] * (1.0f / 12.0f)), 46.0f, 3200.0f);
        st->freqs[k] = sf;
    }
}

void gf_harp_note_on(GFHarpState *st, const GFHarpParams *p, float freq_hz, float velocity, float sample_rate) {
    gf_harp_note_on_ex(st, p, -1, freq_hz, velocity, sample_rate);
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
        st->energy[s] = st->energy[s] * 0.9992f + fabsf(raw) * 0.0008f;
        bridge_sum += raw;
    }
    bridge_sum *= (symp * 0.024f);

    float sum_l = 0.0f, sum_r = 0.0f;
    for (int s = 0; s < GF_HARP_STRINGS; ++s) {
        float x = string_outs[s] + bridge_sum;
        float lp_c = 0.14f + (1.0f - damp) * 0.62f;
        st->lp_state[s] += (x - st->lp_state[s]) * lp_c;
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

    *out_l = gf_fast_tanhf(sum_l * 0.72f);
    *out_r = gf_fast_tanhf(sum_r * 0.72f);
}
