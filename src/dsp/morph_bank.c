#include "dsp/morph_bank.h"
#include "dsp/synth_internal.h"

#include "core/math3d.h"

#include <stdio.h>
#include <string.h>

static float lerpf_c(float a, float b, float t) {
    return a + (b - a) * t;
}

void gf_morph_bank_init(GFMorphBank *mb) {
    if (!mb) return;
    memset(mb, 0, sizeof(*mb));
    mb->active_scene = -1;
    mb->scene_target = -1;
    mb->scene_glide_sec = 0.35f;
}

void gf_snapshot_lerp(const GFPatchSnapshot *a, const GFPatchSnapshot *b, float t, GFPatchSnapshot *out) {
    if (!a || !b || !out) return;
    t = gf_clampf(t, 0.0f, 1.0f);
    *out = (t < 0.5f) ? *a : *b;

    for (int i = 0; i < GF_NUM_CHANNELS; ++i) {
        const GFChannelPatch *ca = &a->ch[i];
        const GFChannelPatch *cb = &b->ch[i];
        GFChannelPatch *co = &out->ch[i];

        co->osc.level         = lerpf_c(ca->osc.level, cb->osc.level, t);
        co->osc.pan           = lerpf_c(ca->osc.pan, cb->osc.pan, t);
        co->osc.detune_semi   = lerpf_c(ca->osc.detune_semi, cb->osc.detune_semi, t);
        co->osc.fine_cents    = lerpf_c(ca->osc.fine_cents, cb->osc.fine_cents, t);
        co->osc.morph         = lerpf_c(ca->osc.morph, cb->osc.morph, t);
        co->osc.mod_ratio     = lerpf_c(ca->osc.mod_ratio, cb->osc.mod_ratio, t);
        co->osc.fm_index      = lerpf_c(ca->osc.fm_index, cb->osc.fm_index, t);
        co->osc.fm_feedback   = lerpf_c(ca->osc.fm_feedback, cb->osc.fm_feedback, t);
        co->osc.fractal_depth = lerpf_c(ca->osc.fractal_depth, cb->osc.fractal_depth, t);
        co->osc.fractal_ratio = lerpf_c(ca->osc.fractal_ratio, cb->osc.fractal_ratio, t);
        co->osc.shift_hz      = lerpf_c(ca->osc.shift_hz, cb->osc.shift_hz, t);
        co->osc.grain_size    = lerpf_c(ca->osc.grain_size, cb->osc.grain_size, t);
        co->osc.grain_density = lerpf_c(ca->osc.grain_density, cb->osc.grain_density, t);
        co->osc.grain_pos     = lerpf_c(ca->osc.grain_pos, cb->osc.grain_pos, t);
        co->osc.grain_spray   = lerpf_c(ca->osc.grain_spray, cb->osc.grain_spray, t);
        co->osc.grain_reverse = lerpf_c(ca->osc.grain_reverse, cb->osc.grain_reverse, t);
        co->osc.unison_detune = lerpf_c(ca->osc.unison_detune, cb->osc.unison_detune, t);
        co->osc.unison_spread = lerpf_c(ca->osc.unison_spread, cb->osc.unison_spread, t);

        co->filter.cutoff_hz  = lerpf_c(ca->filter.cutoff_hz, cb->filter.cutoff_hz, t);
        co->filter.resonance  = lerpf_c(ca->filter.resonance, cb->filter.resonance, t);
        co->filter.morph      = lerpf_c(ca->filter.morph, cb->filter.morph, t);

        co->shaper.drive      = lerpf_c(ca->shaper.drive, cb->shaper.drive, t);
        co->shaper.mix        = lerpf_c(ca->shaper.mix, cb->shaper.mix, t);
    }

    for (int i = 0; i < GF_NUM_LFOS; ++i) {
        out->lfo[i].rate_hz = lerpf_c(a->lfo[i].rate_hz, b->lfo[i].rate_hz, t);
        out->lfo[i].depth   = lerpf_c(a->lfo[i].depth, b->lfo[i].depth, t);
    }

    out->master_gain             = lerpf_c(a->master_gain, b->master_gain, t);
    out->master_filter.cutoff_hz = lerpf_c(a->master_filter.cutoff_hz, b->master_filter.cutoff_hz, t);
    out->master_filter.resonance = lerpf_c(a->master_filter.resonance, b->master_filter.resonance, t);
    out->master_filter.morph     = lerpf_c(a->master_filter.morph, b->master_filter.morph, t);
    out->master_shaper.drive     = lerpf_c(a->master_shaper.drive, b->master_shaper.drive, t);
    out->master_shaper.mix       = lerpf_c(a->master_shaper.mix, b->master_shaper.mix, t);

    out->pipe.freq_hz         = lerpf_c(a->pipe.freq_hz, b->pipe.freq_hz, t);
    out->pipe.feedback        = lerpf_c(a->pipe.feedback, b->pipe.feedback, t);
    out->pipe.damping         = lerpf_c(a->pipe.damping, b->pipe.damping, t);
    out->pipe.pickup_pos      = lerpf_c(a->pipe.pickup_pos, b->pipe.pickup_pos, t);
    out->pipe.wet_mix         = lerpf_c(a->pipe.wet_mix, b->pipe.wet_mix, t);

    out->multicomb.base_hz    = lerpf_c(a->multicomb.base_hz, b->multicomb.base_hz, t);
    out->multicomb.feedback   = lerpf_c(a->multicomb.feedback, b->multicomb.feedback, t);
    out->multicomb.damping    = lerpf_c(a->multicomb.damping, b->multicomb.damping, t);
    out->multicomb.wet_mix    = lerpf_c(a->multicomb.wet_mix, b->multicomb.wet_mix, t);

    out->multitap.base_time_sec = lerpf_c(a->multitap.base_time_sec, b->multitap.base_time_sec, t);
    out->multitap.feedback      = lerpf_c(a->multitap.feedback, b->multitap.feedback, t);
    out->multitap.spread        = lerpf_c(a->multitap.spread, b->multitap.spread, t);
    out->multitap.wet_mix       = lerpf_c(a->multitap.wet_mix, b->multitap.wet_mix, t);

    out->aether.time_sec      = lerpf_c(a->aether.time_sec, b->aether.time_sec, t);
    out->aether.feedback      = lerpf_c(a->aether.feedback, b->aether.feedback, t);
    out->aether.mod_depth     = lerpf_c(a->aether.mod_depth, b->aether.mod_depth, t);
    out->aether.damping       = lerpf_c(a->aether.damping, b->aether.damping, t);
    out->aether.wet_mix       = lerpf_c(a->aether.wet_mix, b->aether.wet_mix, t);
    out->aether.pitch_semi    = lerpf_c(a->aether.pitch_semi, b->aether.pitch_semi, t);
    out->aether.reverse_prob  = lerpf_c(a->aether.reverse_prob, b->aether.reverse_prob, t);

    out->reverb.decay         = lerpf_c(a->reverb.decay, b->reverb.decay, t);
    out->reverb.damping       = lerpf_c(a->reverb.damping, b->reverb.damping, t);
    out->reverb.shimmer       = lerpf_c(a->reverb.shimmer, b->reverb.shimmer, t);
    out->reverb.size          = lerpf_c(a->reverb.size, b->reverb.size, t);
    out->reverb.wet_mix       = lerpf_c(a->reverb.wet_mix, b->reverb.wet_mix, t);
}

void gf_morph_bank_step_glide(GFMorphBank *mb, float dt_sec, GFPatchSnapshot *base_patch) {
    if (!mb || !base_patch || !mb->scene_gliding) return;
    if (mb->scene_target < 0 || mb->scene_target >= GF_NUM_SCENES || !mb->scene_filled[mb->scene_target]) {
        mb->scene_gliding = false;
        return;
    }
    float dur = gf_clampf(mb->scene_glide_sec, 0.01f, 8.0f);
    mb->scene_pos += dt_sec / dur;
    if (mb->scene_pos >= 1.0f) {
        mb->scene_pos = 1.0f;
        *base_patch = mb->scenes[mb->scene_target];
        mb->scene_gliding = false;
    } else {
        float s = mb->scene_pos * mb->scene_pos * (3.0f - 2.0f * mb->scene_pos);
        gf_snapshot_lerp(&mb->scene_from, &mb->scenes[mb->scene_target], s, base_patch);
    }
}

bool gf_synth_morph_store_a(GFSynth *s, const char *name) {
    if (!s || !s->morph_bank) return false;
    gf_synth_capture_ui_snapshot(s, &s->morph_bank->slot_a);
    s->morph_bank->has_a = true;
    snprintf(s->morph_bank->slot_a_name, sizeof(s->morph_bank->slot_a_name), "%s", (name && name[0]) ? name : "Slot A");
    return true;
}

bool gf_synth_morph_store_b(GFSynth *s, const char *name) {
    if (!s || !s->morph_bank) return false;
    gf_synth_capture_ui_snapshot(s, &s->morph_bank->slot_b);
    s->morph_bank->has_b = true;
    snprintf(s->morph_bank->slot_b_name, sizeof(s->morph_bank->slot_b_name), "%s", (name && name[0]) ? name : "Slot B");
    return true;
}

bool gf_synth_morph_store_scene(GFSynth *s, int idx, const char *name) {
    if (!s || !s->morph_bank || idx < 0 || idx >= GF_NUM_SCENES) return false;
    gf_synth_capture_ui_snapshot(s, &s->morph_bank->scenes[idx]);
    s->morph_bank->scene_filled[idx] = true;
    s->morph_bank->active_scene = idx;
    snprintf(s->morph_bank->scene_names[idx], sizeof(s->morph_bank->scene_names[idx]), "%s",
             (name && name[0]) ? name : "Scene");
    return true;
}

bool gf_synth_morph_recall_scene(GFSynth *s, int idx, float glide_sec) {
    if (!s || !s->morph_bank || idx < 0 || idx >= GF_NUM_SCENES) return false;
    GFMorphBank *mb = s->morph_bank;
    if (!mb->scene_filled[idx]) return false;
    mb->active_scene = idx;
    uint8_t keep_ab = s->param_mirror_dirty[GF_P_MORPH_AB];
    uint8_t keep_en = s->param_mirror_dirty[GF_P_MORPH_AB_ENABLED];
    if (glide_sec <= 0.005f) {
        s->base_patch = mb->scenes[idx];
        mb->scene_gliding = false;
        mb->scene_target = idx;
        mb->scene_pos = 1.0f;
        memset(s->param_mirror_dirty, 0, sizeof(s->param_mirror_dirty));
    } else {
        gf_synth_capture_ui_snapshot(s, &mb->scene_from);
        mb->scene_target = idx;
        mb->scene_pos = 0.0f;
        mb->scene_glide_sec = gf_clampf(glide_sec, 0.02f, 4.0f);
        mb->scene_gliding = true;
        memset(s->param_mirror_dirty, 0, sizeof(s->param_mirror_dirty));
    }
    s->param_mirror_dirty[GF_P_MORPH_AB] = keep_ab;
    s->param_mirror_dirty[GF_P_MORPH_AB_ENABLED] = keep_en;
    return true;
}

void gf_synth_morph_get_info(const GFSynth *s, bool *ab_en, float *ab_pos, bool *has_a, bool *has_b,
                             int *active_scene, uint8_t *scene_mask) {
    if (ab_en) *ab_en = false;
    if (ab_pos) *ab_pos = 0.0f;
    if (has_a) *has_a = false;
    if (has_b) *has_b = false;
    if (active_scene) *active_scene = -1;
    if (scene_mask) *scene_mask = 0;
    if (!s || !s->morph_bank) return;
    const GFMorphBank *mb = s->morph_bank;
    if (ab_en) *ab_en = gf_synth_get_param(s, GF_P_MORPH_AB_ENABLED) >= 0.5f;
    if (ab_pos) *ab_pos = gf_synth_get_param(s, GF_P_MORPH_AB);
    if (has_a) *has_a = mb->has_a;
    if (has_b) *has_b = mb->has_b;
    if (active_scene) *active_scene = mb->active_scene;
    if (scene_mask) {
        uint8_t m = 0;
        for (int i = 0; i < GF_NUM_SCENES; ++i) {
            if (mb->scene_filled[i]) m |= (uint8_t)(1u << i);
        }
        *scene_mask = m;
    }
}
