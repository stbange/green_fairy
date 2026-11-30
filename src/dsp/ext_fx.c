#include "dsp/ext_fx.h"

#include "core/math3d.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * 9. 16-Band Spectral Resynthesis & Freeze / Formant-Shift Filter Bank
 * ========================================================================= */

static const float k_spec_freqs[GF_SPEC_BANDS] = {
     95.0f,  132.0f,  185.0f,  255.0f,  355.0f,  490.0f,  680.0f,  940.0f,
   1300.0f, 1790.0f, 2460.0f, 3380.0f, 4620.0f, 6250.0f, 8100.0f, 9600.0f
};

void gf_spectral_params_default(GFSpectralParams *p) {
    if (!p) return;
    p->mix = 0.0f;
    p->freeze = false;
    p->blur = 0.35f;
    p->shift = 0.0f;
    p->tilt = 0.0f;
}

void gf_spectral_init(GFSpectralState *st, uint32_t seed) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    gf_prng_seed(&st->rng, seed ? seed : 0x59EC7009u);
}

void gf_spectral_process(GFSpectralState *st, const GFSpectralParams *p,
                         float in_l, float in_r, float *out_l, float *out_r, float sample_rate) {
    if (!st || !p || !out_l || !out_r) return;
    if (p->mix <= 0.0005f) {
        *out_l = in_l;
        *out_r = in_r;
        st->was_frozen = p->freeze;
        return;
    }

    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    float mono = 0.5f * (in_l + in_r);
    float blur = gf_clampf(p->blur, 0.0f, 1.0f);
    float env_c = 1.0f / (sr * (0.015f + blur * 0.24f));
    float shift_mul = gf_fast_exp2f(gf_clampf(p->shift, -12.0f, 12.0f) * (1.0f / 12.0f));
    float tilt = gf_clampf(p->tilt, -1.0f, 1.0f);

    if (p->freeze && !st->was_frozen) {
        float max_e = 0.0f;
        for (int b = 0; b < GF_SPEC_BANDS; ++b) {
            st->frozen_env[b] = st->env[b];
            if (st->frozen_env[b] > max_e) max_e = st->frozen_env[b];
        }
        /* Seed graceful harmonic chord if user hits freeze during silence */
        if (max_e < 0.015f) {
            for (int b = 0; b < GF_SPEC_BANDS; ++b) {
                st->frozen_env[b] = (b % 3 == 0) ? (0.20f / (1.0f + (float)b * 0.2f)) : 0.03f;
            }
        }
    }
    st->was_frozen = p->freeze;

    float w_scale = GF_TAU / sr;
    float wet_l = 0.0f, wet_r = 0.0f;
    for (int b = 0; b < GF_SPEC_BANDS; ++b) {
        float af = gf_clampf(k_spec_freqs[b], 60.0f, sr * 0.42f);
        float w = af * w_scale;
        float fc = gf_clampf(w * (1.0f - w * w * 0.0416667f), 0.002f, 1.15f);
        float q = 0.16f;
        float hp = mono - st->ana_lp[b] - q * st->ana_bp[b];
        st->ana_bp[b] = gf_flush_denorm(gf_clampf(st->ana_bp[b] + fc * hp, -4.0f, 4.0f));
        st->ana_lp[b] = gf_flush_denorm(gf_clampf(st->ana_lp[b] + fc * st->ana_bp[b], -4.0f, 4.0f));

        float mag = fabsf(st->ana_bp[b]);
        st->env[b] = gf_flush_denorm(st->env[b] + (mag - st->env[b]) * env_c);

        float amp = p->freeze ? st->frozen_env[b] : st->env[b];
        /* Blur smears neighboring spectral bins */
        if (blur > 0.05f) {
            float prev_a = (b > 0) ? (p->freeze ? st->frozen_env[b - 1] : st->env[b - 1]) : amp;
            float next_a = (b + 1 < GF_SPEC_BANDS) ? (p->freeze ? st->frozen_env[b + 1] : st->env[b + 1]) : amp;
            amp = gf_lerpf(amp, (prev_a + amp * 2.0f + next_a) * 0.25f, blur * 0.72f);
        }

        /* Odd/even spectral tilt */
        float tilt_g = (b & 1) ? (1.0f + tilt * 0.65f) : (1.0f - tilt * 0.55f);
        float sf = gf_clampf(k_spec_freqs[b] * shift_mul, 55.0f, sr * 0.44f);
        st->syn_phase[b] += sf / sr;
        if (st->syn_phase[b] >= 1.0f) st->syn_phase[b] -= floorf(st->syn_phase[b]);

        float resyn = sinf(st->syn_phase[b] * GF_TAU) * amp * tilt_g * 0.52f;
        if (b & 1) {
            wet_l += resyn * 0.40f;
            wet_r += resyn * 0.78f;
        } else {
            wet_l += resyn * 0.78f;
            wet_r += resyn * 0.40f;
        }
    }

    float wet = gf_clampf(p->mix, 0.0f, 1.0f);
    *out_l = gf_lerpf(in_l, gf_fast_tanhf(wet_l * 1.45f), wet);
    *out_r = gf_lerpf(in_r, gf_fast_tanhf(wet_r * 1.45f), wet);
}

/* =========================================================================
 * 10. Analog Tape Echo + BBD Ensemble Chorus + Bitcrusher + Live Micro-Looper
 * ========================================================================= */

void gf_tape_params_default(GFTapeParams *p) {
    if (!p) return;
    p->mix = 0.0f;
    p->time = 0.34f;
    p->feedback = 0.44f;
    p->wow = 0.28f;
    p->sat = 0.30f;
    p->bbd_mix = 0.0f;
    p->bbd_rate = 0.85f;
    p->crush = 0.0f;
    p->micro_freeze = false;
    p->micro_size = 0.14f;
    p->micro_mix = 0.0f;
}

void gf_tape_init(GFTapeState *st) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->tape_l = (float *)calloc(GF_TAPE_BUF_LEN, sizeof(float));
    st->tape_r = (float *)calloc(GF_TAPE_BUF_LEN, sizeof(float));
    st->micro_l = (float *)calloc(GF_MICRO_BUF_LEN, sizeof(float));
    st->micro_r = (float *)calloc(GF_MICRO_BUF_LEN, sizeof(float));
}

void gf_tape_destroy(GFTapeState *st) {
    if (!st) return;
    free(st->tape_l);  st->tape_l = NULL;
    free(st->tape_r);  st->tape_r = NULL;
    free(st->micro_l); st->micro_l = NULL;
    free(st->micro_r); st->micro_r = NULL;
}

void gf_tape_reset(GFTapeState *st) {
    if (!st) return;
    if (st->tape_l) memset(st->tape_l, 0, GF_TAPE_BUF_LEN * sizeof(float));
    if (st->tape_r) memset(st->tape_r, 0, GF_TAPE_BUF_LEN * sizeof(float));
    if (st->micro_l) memset(st->micro_l, 0, GF_MICRO_BUF_LEN * sizeof(float));
    if (st->micro_r) memset(st->micro_r, 0, GF_MICRO_BUF_LEN * sizeof(float));
    memset(st->bbd_l, 0, sizeof(st->bbd_l));
    memset(st->bbd_r, 0, sizeof(st->bbd_r));
    st->tape_lp_l = 0.0f;
    st->tape_lp_r = 0.0f;
}

static float read_frac_ring(const float *buf, int len, float pos) {
    while (pos < 0.0f) pos += (float)len;
    while (pos >= (float)len) pos -= (float)len;
    int i0 = (int)pos;
    int i1 = (i0 + 1) % len;
    float fr = pos - (float)i0;
    return buf[i0] * (1.0f - fr) + buf[i1] * fr;
}

void gf_tape_process(GFTapeState *st, const GFTapeParams *p,
                     float in_l, float in_r, float *out_l, float *out_r, float sample_rate) {
    if (!st || !p || !out_l || !out_r) return;
    float sl = in_l, sr_sig = in_r;
    if (p->mix <= 0.0005f && p->bbd_mix <= 0.0005f && p->crush <= 0.0005f && p->micro_mix <= 0.0005f) {
        *out_l = sl;
        *out_r = sr_sig;
        return;
    }

    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;

    /* 1. Bitcrusher + Sample-Rate Decimator */
    if (p->crush > 0.001f) {
        float cr = gf_clampf(p->crush, 0.0f, 1.0f);
        float hold_samples = 1.0f + cr * cr * 26.0f;
        st->crush_acc += 1.0f;
        if (st->crush_acc >= hold_samples) {
            st->crush_acc -= hold_samples;
            float levels = powf(2.0f, gf_lerpf(12.0f, 3.0f, cr));
            st->crush_hold_l = floorf(sl * levels + 0.5f) / levels;
            st->crush_hold_r = floorf(sr_sig * levels + 0.5f) / levels;
        }
        sl = gf_lerpf(sl, st->crush_hold_l, cr);
        sr_sig = gf_lerpf(sr_sig, st->crush_hold_r, cr);
    }

    /* 2. BBD Ensemble Stereo Chorus (3-phase warm analog chorus) */
    if (p->bbd_mix > 0.001f) {
        st->bbd_l[st->bbd_write] = sl;
        st->bbd_r[st->bbd_write] = sr_sig;
        st->bbd_ph += gf_clampf(p->bbd_rate, 0.1f, 6.0f) / sr;
        if (st->bbd_ph >= 1.0f) st->bbd_ph -= 1.0f;

        float lfo1 = sinf(st->bbd_ph * GF_TAU);
        float lfo2 = sinf((st->bbd_ph + 0.3333f) * GF_TAU);
        float lfo3 = sinf((st->bbd_ph + 0.6667f) * GF_TAU);

        float d1 = (0.009f + 0.0045f * lfo1) * sr;
        float d2 = (0.013f + 0.0052f * lfo2) * sr;
        float d3 = (0.017f + 0.0048f * lfo3) * sr;

        float cl = (read_frac_ring(st->bbd_l, GF_BBD_BUF_LEN, (float)st->bbd_write - d1)
                  + read_frac_ring(st->bbd_l, GF_BBD_BUF_LEN, (float)st->bbd_write - d3)) * 0.5f;
        float cr_ = (read_frac_ring(st->bbd_r, GF_BBD_BUF_LEN, (float)st->bbd_write - d2)
                   + read_frac_ring(st->bbd_r, GF_BBD_BUF_LEN, (float)st->bbd_write - d1)) * 0.5f;
        st->bbd_write = (st->bbd_write + 1) % GF_BBD_BUF_LEN;
        float bm = gf_clampf(p->bbd_mix, 0.0f, 1.0f);
        sl = gf_lerpf(sl, (sl + cl) * 0.68f, bm);
        sr_sig = gf_lerpf(sr_sig, (sr_sig + cr_) * 0.68f, bm);
    }

    /* 3. Analog Tape Echo (Wow/Flutter + Warm Tape Saturation + Tone Rolloff) */
    if (p->mix > 0.001f && st->tape_l && st->tape_r) {
        st->wow_ph1 += 0.65f / sr;
        st->wow_ph2 += 5.80f / sr;
        if (st->wow_ph1 >= 1.0f) st->wow_ph1 -= 1.0f;
        if (st->wow_ph2 >= 1.0f) st->wow_ph2 -= 1.0f;

        float drift = (sinf(st->wow_ph1 * GF_TAU) * 0.0045f + sinf(st->wow_ph2 * GF_TAU) * 0.0011f)
                    * gf_clampf(p->wow, 0.0f, 1.0f);
        float d_l = gf_clampf((p->time + drift) * sr, 128.0f, (float)(GF_TAPE_BUF_LEN - 4));
        float d_r = gf_clampf((p->time * 1.07f - drift) * sr, 128.0f, (float)(GF_TAPE_BUF_LEN - 4));

        float tap_l = read_frac_ring(st->tape_l, GF_TAPE_BUF_LEN, (float)st->tape_write - d_l);
        float tap_r = read_frac_ring(st->tape_r, GF_TAPE_BUF_LEN, (float)st->tape_write - d_r);

        st->tape_lp_l += (tap_l - st->tape_lp_l) * 0.24f;
        st->tape_lp_r += (tap_r - st->tape_lp_r) * 0.24f;

        float drive = 1.0f + gf_clampf(p->sat, 0.0f, 1.0f) * 2.4f;
        float fb = gf_clampf(p->feedback, 0.0f, 0.90f);
        st->tape_l[st->tape_write] = tanhf((sl + st->tape_lp_r * fb) * drive) / drive;
        st->tape_r[st->tape_write] = tanhf((sr_sig + st->tape_lp_l * fb) * drive) / drive;
        st->tape_write = (st->tape_write + 1) % GF_TAPE_BUF_LEN;

        float tm = gf_clampf(p->mix, 0.0f, 1.0f);
        sl = gf_lerpf(sl, sl + st->tape_lp_l * 0.85f, tm);
        sr_sig = gf_lerpf(sr_sig, sr_sig + st->tape_lp_r * 0.85f, tm);
    }

    /* 4. Clouds/Mood-Style Live Input Granular Micro-Looper */
    if (p->micro_mix > 0.001f && st->micro_l && st->micro_r) {
        if (!p->micro_freeze) {
            st->micro_l[st->micro_write] = sl;
            st->micro_r[st->micro_write] = sr_sig;
            st->micro_write = (st->micro_write + 1) % GF_MICRO_BUF_LEN;
            st->micro_loop_start = st->micro_write;
        }
        float win_len = gf_clampf(p->micro_size * sr, 480.0f, (float)(GF_MICRO_BUF_LEN - 64));
        st->micro_read_pos += p->micro_freeze ? 1.5f : 1.0f;
        if (st->micro_read_pos >= win_len) st->micro_read_pos -= win_len;
        float ph = st->micro_read_pos / win_len;
        float hann = 0.5f - 0.5f * cosf(GF_TAU * ph);

        /* Reverse stereo grain on right channel for crystalline Mood cloud */
        float idx_l = (float)st->micro_loop_start - win_len + st->micro_read_pos;
        float idx_r = (float)st->micro_loop_start - st->micro_read_pos;
        float ml = read_frac_ring(st->micro_l, GF_MICRO_BUF_LEN, idx_l) * hann;
        float mr = read_frac_ring(st->micro_r, GF_MICRO_BUF_LEN, idx_r) * hann;

        float mm = gf_clampf(p->micro_mix, 0.0f, 1.0f);
        sl = gf_lerpf(sl, sl * 0.65f + ml * 0.95f, mm);
        sr_sig = gf_lerpf(sr_sig, sr_sig * 0.65f + mr * 0.95f, mm);
    }

    *out_l = tanhf(sl);
    *out_r = tanhf(sr_sig);
}

/* =========================================================================
 * 11. Spatial 3D Acoustic Link (Couples Player 3D Position/Elevation to Audio)
 * ========================================================================= */

void gf_spatial_link_params_default(GFSpatialLinkParams *p) {
    if (!p) return;
    p->link_enabled = true;
    p->outdoor_air = 0.45f;
    p->depth = 0.50f;
}

void gf_spatial_link_init(GFSpatialLinkState *st) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->listener_y = 1.62f;
}

void gf_spatial_link_set_pos(GFSpatialLinkState *st, float x, float y, float z) {
    if (!st) return;
    st->listener_x = x;
    st->listener_y = y;
    st->listener_z = z;
}

void gf_spatial_link_process(GFSpatialLinkState *st, const GFSpatialLinkParams *p,
                             float in_l, float in_r, float *out_l, float *out_r, float sample_rate) {
    if (!st || !p || !out_l || !out_r) return;
    if (!p->link_enabled || (p->outdoor_air <= 0.001f && p->depth <= 0.001f)) {
        *out_l = in_l;
        *out_r = in_r;
        return;
    }

    float sr = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    float dist = sqrtf(st->listener_x * st->listener_x + st->listener_z * st->listener_z);
    float target_dist = gf_clampf((dist - 18.0f) / 56.0f, 0.0f, 1.0f);
    float target_elev = gf_clampf((st->listener_y - 2.0f) / 11.0f, 0.0f, 1.0f);

    float sm = 1.0f / (sr * 0.08f);
    st->smooth_dist += (target_dist - st->smooth_dist) * sm;
    st->smooth_elev += (target_elev - st->smooth_elev) * sm;

    /* High-altitude & outdoor valley air shelf + Mid/Side panoramic stereo expansion */
    float openness = gf_clampf(st->smooth_dist * 0.72f + st->smooth_elev * 0.85f, 0.0f, 1.0f);
    st->air_ph += (0.28f + openness * 0.35f) / sr;
    if (st->air_ph >= 1.0f) st->air_ph -= 1.0f;

    float lp_c = 0.22f;
    st->lp_l += (in_l - st->lp_l) * lp_c;
    st->lp_r += (in_r - st->lp_r) * lp_c;
    float hi_l = in_l - st->lp_l;
    float hi_r = in_r - st->lp_r;

    float breeze = 1.0f + 0.14f * sinf(st->air_ph * GF_TAU) * openness;
    float air_boost = openness * gf_clampf(p->outdoor_air, 0.0f, 1.0f) * 0.42f * breeze;
    float al = in_l + hi_l * air_boost;
    float ar = in_r + hi_r * air_boost;

    float mid = 0.5f * (al + ar);
    float side = 0.5f * (al - ar) * (1.0f + openness * gf_clampf(p->depth, 0.0f, 1.0f) * 0.55f);
    *out_l = mid + side;
    *out_r = mid - side;
}

/* =========================================================================
 * Combined GFExtDspState Lifecycle & 73-Parameter Registry
 * ========================================================================= */

GFExtDspState *gf_ext_dsp_create(uint32_t seed) {
    GFExtDspState *ext = (GFExtDspState *)calloc(1, sizeof(GFExtDspState));
    if (!ext) return NULL;
    gf_modal_init(&ext->modal, seed ^ 0x101u);
    gf_westcoast_init(&ext->wc, seed ^ 0x202u);
    gf_vocal_init(&ext->vocal, seed ^ 0x303u);
    gf_harp_init(&ext->harp, seed ^ 0x404u);
    gf_drums_init(&ext->drums, seed ^ 0x505u);
    gf_chaos_init(&ext->chaos);
    gf_turing_init(&ext->turing, seed ^ 0x707u);
    gf_maths_init(&ext->maths);
    gf_spectral_init(&ext->spectral, seed ^ 0x909u);
    gf_tape_init(&ext->tape);
    gf_spatial_link_init(&ext->spatial);
    gf_ext_dsp_reset_default_params(ext);
    return ext;
}

void gf_ext_dsp_destroy(GFExtDspState *ext) {
    if (!ext) return;
    gf_tape_destroy(&ext->tape);
    free(ext);
}

void gf_ext_dsp_reset_default_params(GFExtDspState *ext) {
    if (!ext) return;
    gf_modal_params_default(&ext->modal_p);
    gf_westcoast_params_default(&ext->wc_p);
    gf_vocal_params_default(&ext->vocal_p);
    gf_harp_params_default(&ext->harp_p);
    gf_drums_params_default(&ext->drums_p);
    gf_chaos_params_default(&ext->chaos_p);
    gf_turing_params_default(&ext->turing_p);
    gf_maths_params_default(&ext->maths_p);
    gf_spectral_params_default(&ext->spectral_p);
    gf_tape_params_default(&ext->tape_p);
    gf_spatial_link_params_default(&ext->spatial_p);
    gf_tape_reset(&ext->tape);
    gf_ext_dsp_note_off(ext);
}

void gf_ext_dsp_note_on_ex(GFExtDspState *ext, int midi_note, float freq_hz, float velocity, float sample_rate) {
    if (!ext) return;
    if (ext->modal_p.mix > 0.0005f || ext->modal_p.exciter == 3) {
        gf_modal_note_on_ex(&ext->modal, midi_note, freq_hz, velocity);
    }
    if (ext->wc_p.mix > 0.0005f) {
        gf_westcoast_note_on_ex(&ext->wc, midi_note, freq_hz, velocity);
    }
    if (ext->vocal_p.mix > 0.0005f) {
        gf_vocal_note_on_ex(&ext->vocal, midi_note, freq_hz, velocity);
    }
    if (ext->harp_p.mix > 0.0005f) {
        gf_harp_note_on_ex(&ext->harp, &ext->harp_p, midi_note, freq_hz, velocity, sample_rate);
    }
}

void gf_ext_dsp_note_on(GFExtDspState *ext, float freq_hz, float velocity, float sample_rate) {
    gf_ext_dsp_note_on_ex(ext, -1, freq_hz, velocity, sample_rate);
}

void gf_ext_dsp_note_off_note(GFExtDspState *ext, int midi_note) {
    if (!ext) return;
    gf_modal_note_off_note(&ext->modal, midi_note);
    gf_westcoast_note_off_note(&ext->wc, midi_note);
    gf_vocal_note_off_note(&ext->vocal, midi_note);
}

void gf_ext_dsp_note_off(GFExtDspState *ext) {
    gf_ext_dsp_note_off_note(ext, -1);
}

static const char *const k_ext_param_names[73] = {
    "modal.mix", "modal.structure", "modal.brightness", "modal.damping", "modal.position", "modal.exciter",
    "wc.mix", "wc.ratio", "wc.tzfm", "wc.fold", "wc.symmetry", "wc.lpg_decay", "wc.lpg_mode", "wc.uncert_rate",
    "vocal.mix", "vocal.vowel", "vocal.shift", "vocal.breath", "vocal.vibrato",
    "harp.mix", "harp.pick_pos", "harp.stiffness", "harp.damping", "harp.sympathy",
    "drums.mix", "drums.enabled", "drums.kick_steps", "drums.kick_pulses",
    "drums.snare_steps", "drums.snare_pulses", "drums.hat_steps", "drums.hat_pulses",
    "drums.tom_steps", "drums.tom_pulses", "drums.rot", "drums.tone",
    "chaos.model", "chaos.rate", "chaos.rho", "chaos.audio_mix", "chaos.cv_depth",
    "turing.enabled", "turing.lock", "turing.length", "turing.scale", "turing.clock_div", "turing.logic_mode",
    "maths.rise1", "maths.fall1", "maths.cycle1", "maths.rise2", "maths.fall2", "maths.cycle2", "maths.exp_curve",
    "spectral.mix", "spectral.freeze", "spectral.blur", "spectral.shift", "spectral.tilt",
    "tape.mix", "tape.time", "tape.feedback", "tape.wow", "tape.sat",
    "tape.bbd_mix", "tape.bbd_rate", "tape.crush", "tape.micro_freeze", "tape.micro_size", "tape.micro_mix",
    "spatial.link_enabled", "spatial.outdoor_air", "spatial.depth"
};

int gf_ext_dsp_param_from_name(const char *name) {
    if (!name || !name[0]) return -1;
    for (int i = 0; i < 73; ++i) {
        if (strcmp(k_ext_param_names[i], name) == 0) return i;
    }
    return -1;
}

const char *gf_ext_dsp_param_name(int rel_idx) {
    if (rel_idx < 0 || rel_idx >= 73) return "";
    return k_ext_param_names[rel_idx];
}

bool gf_ext_dsp_set_param(GFExtDspState *e, int idx, float v) {
    if (!e || idx < 0 || idx >= 73) return false;
    switch (idx) {
        case  0: e->modal_p.mix = gf_clampf(v, 0.0f, 1.0f); return true;
        case  1: e->modal_p.structure = gf_clampf(v, 0.0f, 1.0f); return true;
        case  2: e->modal_p.brightness = gf_clampf(v, 0.0f, 1.0f); return true;
        case  3: e->modal_p.damping = gf_clampf(v, 0.0f, 1.0f); return true;
        case  4: e->modal_p.position = gf_clampf(v, 0.05f, 0.95f); return true;
        case  5: e->modal_p.exciter = (int)gf_clampf(v, 0.0f, 3.0f); return true;
        case  6: e->wc_p.mix = gf_clampf(v, 0.0f, 1.0f); return true;
        case  7: e->wc_p.ratio = gf_clampf(v, 0.25f, 8.0f); return true;
        case  8: e->wc_p.tzfm = gf_clampf(v, 0.0f, 4.0f); return true;
        case  9: e->wc_p.fold = gf_clampf(v, 0.0f, 1.0f); return true;
        case 10: e->wc_p.symmetry = gf_clampf(v, -0.6f, 0.6f); return true;
        case 11: e->wc_p.lpg_decay = gf_clampf(v, 0.05f, 2.5f); return true;
        case 12: e->wc_p.lpg_mode = (int)gf_clampf(v, 0.0f, 3.0f); return true;
        case 13: e->wc_p.uncert_rate = gf_clampf(v, 0.1f, 16.0f); return true;
        case 14: e->vocal_p.mix = gf_clampf(v, 0.0f, 1.0f); return true;
        case 15: e->vocal_p.vowel = gf_clampf(v, 0.0f, 1.0f); return true;
        case 16: e->vocal_p.shift = gf_clampf(v, -12.0f, 12.0f); return true;
        case 17: e->vocal_p.breath = gf_clampf(v, 0.0f, 1.0f); return true;
        case 18: e->vocal_p.vibrato = gf_clampf(v, 0.0f, 1.0f); return true;
        case 19: e->harp_p.mix = gf_clampf(v, 0.0f, 1.0f); return true;
        case 20: e->harp_p.pick_pos = gf_clampf(v, 0.05f, 0.95f); return true;
        case 21: e->harp_p.stiffness = gf_clampf(v, 0.0f, 0.85f); return true;
        case 22: e->harp_p.damping = gf_clampf(v, 0.02f, 0.95f); return true;
        case 23: e->harp_p.sympathy = gf_clampf(v, 0.0f, 0.45f); return true;
        case 24: e->drums_p.mix = gf_clampf(v, 0.0f, 1.0f); return true;
        case 25: e->drums_p.enabled = (v >= 0.5f); return true;
        case 26: e->drums_p.kick_steps = (int)gf_clampf(v, 1.0f, 16.0f); return true;
        case 27: e->drums_p.kick_pulses = (int)gf_clampf(v, 0.0f, 16.0f); return true;
        case 28: e->drums_p.snare_steps = (int)gf_clampf(v, 1.0f, 16.0f); return true;
        case 29: e->drums_p.snare_pulses = (int)gf_clampf(v, 0.0f, 16.0f); return true;
        case 30: e->drums_p.hat_steps = (int)gf_clampf(v, 1.0f, 16.0f); return true;
        case 31: e->drums_p.hat_pulses = (int)gf_clampf(v, 0.0f, 16.0f); return true;
        case 32: e->drums_p.tom_steps = (int)gf_clampf(v, 1.0f, 16.0f); return true;
        case 33: e->drums_p.tom_pulses = (int)gf_clampf(v, 0.0f, 16.0f); return true;
        case 34: e->drums_p.rotation = (int)gf_clampf(v, 0.0f, 15.0f); return true;
        case 35: e->drums_p.tone = gf_clampf(v, 0.0f, 1.0f); return true;
        case 36: e->chaos_p.model = (int)gf_clampf(v, 0.0f, 2.0f); return true;
        case 37: e->chaos_p.rate = gf_clampf(v, 0.0f, 1.0f); return true;
        case 38: e->chaos_p.rho = gf_clampf(v, 0.0f, 1.0f); return true;
        case 39: e->chaos_p.audio_mix = gf_clampf(v, 0.0f, 1.0f); return true;
        case 40: e->chaos_p.cv_depth = gf_clampf(v, 0.0f, 1.0f); return true;
        case 41: e->turing_p.enabled = (v >= 0.5f); return true;
        case 42: e->turing_p.lock = gf_clampf(v, 0.0f, 1.0f); return true;
        case 43: e->turing_p.length = (int)gf_clampf(v, 2.0f, 16.0f); return true;
        case 44: e->turing_p.scale = (int)gf_clampf(v, 0.0f, 5.0f); return true;
        case 45: e->turing_p.clock_div = (int)gf_clampf(v, 1.0f, 8.0f); return true;
        case 46: e->turing_p.logic_mode = (int)gf_clampf(v, 0.0f, 3.0f); return true;
        case 47: e->maths_p.rise1 = gf_clampf(v, 0.004f, 3.0f); return true;
        case 48: e->maths_p.fall1 = gf_clampf(v, 0.004f, 3.0f); return true;
        case 49: e->maths_p.cycle1 = (v >= 0.5f); return true;
        case 50: e->maths_p.rise2 = gf_clampf(v, 0.004f, 3.0f); return true;
        case 51: e->maths_p.fall2 = gf_clampf(v, 0.004f, 3.0f); return true;
        case 52: e->maths_p.cycle2 = (v >= 0.5f); return true;
        case 53: e->maths_p.exp_curve = gf_clampf(v, 0.0f, 1.0f); return true;
        case 54: e->spectral_p.mix = gf_clampf(v, 0.0f, 1.0f); return true;
        case 55: e->spectral_p.freeze = (v >= 0.5f); return true;
        case 56: e->spectral_p.blur = gf_clampf(v, 0.0f, 1.0f); return true;
        case 57: e->spectral_p.shift = gf_clampf(v, -12.0f, 12.0f); return true;
        case 58: e->spectral_p.tilt = gf_clampf(v, -1.0f, 1.0f); return true;
        case 59: e->tape_p.mix = gf_clampf(v, 0.0f, 1.0f); return true;
        case 60: e->tape_p.time = gf_clampf(v, 0.04f, 1.1f); return true;
        case 61: e->tape_p.feedback = gf_clampf(v, 0.0f, 0.90f); return true;
        case 62: e->tape_p.wow = gf_clampf(v, 0.0f, 1.0f); return true;
        case 63: e->tape_p.sat = gf_clampf(v, 0.0f, 1.0f); return true;
        case 64: e->tape_p.bbd_mix = gf_clampf(v, 0.0f, 1.0f); return true;
        case 65: e->tape_p.bbd_rate = gf_clampf(v, 0.1f, 6.0f); return true;
        case 66: e->tape_p.crush = gf_clampf(v, 0.0f, 1.0f); return true;
        case 67: e->tape_p.micro_freeze = (v >= 0.5f); return true;
        case 68: e->tape_p.micro_size = gf_clampf(v, 0.02f, 0.45f); return true;
        case 69: e->tape_p.micro_mix = gf_clampf(v, 0.0f, 1.0f); return true;
        case 70: e->spatial_p.link_enabled = (v >= 0.5f); return true;
        case 71: e->spatial_p.outdoor_air = gf_clampf(v, 0.0f, 1.0f); return true;
        case 72: e->spatial_p.depth = gf_clampf(v, 0.0f, 1.0f); return true;
        default: return false;
    }
}

float gf_ext_dsp_get_param(const GFExtDspState *e, int idx) {
    if (!e || idx < 0 || idx >= 73) return 0.0f;
    switch (idx) {
        case  0: return e->modal_p.mix;
        case  1: return e->modal_p.structure;
        case  2: return e->modal_p.brightness;
        case  3: return e->modal_p.damping;
        case  4: return e->modal_p.position;
        case  5: return (float)e->modal_p.exciter;
        case  6: return e->wc_p.mix;
        case  7: return e->wc_p.ratio;
        case  8: return e->wc_p.tzfm;
        case  9: return e->wc_p.fold;
        case 10: return e->wc_p.symmetry;
        case 11: return e->wc_p.lpg_decay;
        case 12: return (float)e->wc_p.lpg_mode;
        case 13: return e->wc_p.uncert_rate;
        case 14: return e->vocal_p.mix;
        case 15: return e->vocal_p.vowel;
        case 16: return e->vocal_p.shift;
        case 17: return e->vocal_p.breath;
        case 18: return e->vocal_p.vibrato;
        case 19: return e->harp_p.mix;
        case 20: return e->harp_p.pick_pos;
        case 21: return e->harp_p.stiffness;
        case 22: return e->harp_p.damping;
        case 23: return e->harp_p.sympathy;
        case 24: return e->drums_p.mix;
        case 25: return e->drums_p.enabled ? 1.0f : 0.0f;
        case 26: return (float)e->drums_p.kick_steps;
        case 27: return (float)e->drums_p.kick_pulses;
        case 28: return (float)e->drums_p.snare_steps;
        case 29: return (float)e->drums_p.snare_pulses;
        case 30: return (float)e->drums_p.hat_steps;
        case 31: return (float)e->drums_p.hat_pulses;
        case 32: return (float)e->drums_p.tom_steps;
        case 33: return (float)e->drums_p.tom_pulses;
        case 34: return (float)e->drums_p.rotation;
        case 35: return e->drums_p.tone;
        case 36: return (float)e->chaos_p.model;
        case 37: return e->chaos_p.rate;
        case 38: return e->chaos_p.rho;
        case 39: return e->chaos_p.audio_mix;
        case 40: return e->chaos_p.cv_depth;
        case 41: return e->turing_p.enabled ? 1.0f : 0.0f;
        case 42: return e->turing_p.lock;
        case 43: return (float)e->turing_p.length;
        case 44: return (float)e->turing_p.scale;
        case 45: return (float)e->turing_p.clock_div;
        case 46: return (float)e->turing_p.logic_mode;
        case 47: return e->maths_p.rise1;
        case 48: return e->maths_p.fall1;
        case 49: return e->maths_p.cycle1 ? 1.0f : 0.0f;
        case 50: return e->maths_p.rise2;
        case 51: return e->maths_p.fall2;
        case 52: return e->maths_p.cycle2 ? 1.0f : 0.0f;
        case 53: return e->maths_p.exp_curve;
        case 54: return e->spectral_p.mix;
        case 55: return e->spectral_p.freeze ? 1.0f : 0.0f;
        case 56: return e->spectral_p.blur;
        case 57: return e->spectral_p.shift;
        case 58: return e->spectral_p.tilt;
        case 59: return e->tape_p.mix;
        case 60: return e->tape_p.time;
        case 61: return e->tape_p.feedback;
        case 62: return e->tape_p.wow;
        case 63: return e->tape_p.sat;
        case 64: return e->tape_p.bbd_mix;
        case 65: return e->tape_p.bbd_rate;
        case 66: return e->tape_p.crush;
        case 67: return e->tape_p.micro_freeze ? 1.0f : 0.0f;
        case 68: return e->tape_p.micro_size;
        case 69: return e->tape_p.micro_mix;
        case 70: return e->spatial_p.link_enabled ? 1.0f : 0.0f;
        case 71: return e->spatial_p.outdoor_air;
        case 72: return e->spatial_p.depth;
        default: return 0.0f;
    }
}
