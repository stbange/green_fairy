#include "dsp/synth_internal.h"
#include "dsp/ext_fx.h"
#include "dsp/morph_bank.h"

#include "core/math3d.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void publish_patch_plan(GFSynth *s) {
    int cur = atomic_load_explicit(&s->active_plan_idx, memory_order_relaxed);
    int nxt = 1 - cur;
    gf_patchbay_compile(&s->patchbay, &s->plans[nxt]);
    atomic_store_explicit(&s->active_plan_idx, nxt, memory_order_release);
}

const GFPatchPlan *gf_synth_active_plan(const GFSynth *s) {
    if (!s) return NULL;
    int idx = atomic_load_explicit(&s->active_plan_idx, memory_order_acquire);
    return &s->plans[idx];
}

void gf_synth_clear_cables(GFSynth *s) {
    if (!s) return;
    gf_patchbay_clear(&s->patchbay);
    publish_patch_plan(s);
}

void gf_synth_wire_default_cables(GFSynth *s) {
    if (!s) return;
    gf_patchbay_wire_default_absynth(&s->patchbay);
    publish_patch_plan(s);
}

int gf_synth_connect_cable(GFSynth *s, GFPortId src, GFPortId dst, float gain) {
    if (!s) return -1;
    int id = gf_patchbay_connect(&s->patchbay, src, dst, gain);
    if (id > 0) publish_patch_plan(s);
    return id;
}

bool gf_synth_disconnect_cable(GFSynth *s, int cable_id) {
    if (!s) return false;
    bool ok = gf_patchbay_disconnect(&s->patchbay, cable_id);
    if (ok) publish_patch_plan(s);
    return ok;
}

bool gf_synth_set_cable_gain(GFSynth *s, int cable_id, float gain) {
    if (!s) return false;
    bool ok = gf_patchbay_set_gain(&s->patchbay, cable_id, gain);
    if (ok) publish_patch_plan(s);
    return ok;
}

static void init_default_snapshot(GFPatchSnapshot *p) {
    memset(p, 0, sizeof(*p));
    p->master_gain = 0.72f;
    p->master_filter = (GFFilterParams){GF_FILTER_LADDER_LP24, 11500.0f, 0.16f, 0.2f};
    p->master_shaper = (GFShaperParams){.mode = GF_SHAPER_SOFTCLIP, .drive = 1.25f, .mix = 0.20f, .phase_offset = 0.0f};
    p->pipe      = (GFPipeParams){220.0f, 0.72f, 0.45f, 0.37f, 0.0f};
    p->multicomb = (GFMultiCombParams){110.0f, 0, 0.75f, 0.40f, 0.0f};
    p->multitap  = (GFMultiTapParams){0.36f, 0.42f, 0.75f, 0.18f};
    p->aether    = (GFAetherParams){0.34f, 0.46f, 0.40f, 0.42f, 0.28f, 12.0f, 0.25f};
    p->reverb    = (GFSpaceReverbParams){0.86f, 0.35f, 0.22f, 1.0f, 0.34f, false};

    /* Ch 1: Emerald Mip-Mapped Double Wavetable */
    p->ch[0].osc = (GFOscParams){
        .mode = GF_OSC_WAVETABLE_DOUBLE, .level = 0.72f, .pan = -0.18f,
        .detune_semi = 0.0f, .fine_cents = -4.0f, .morph = 0.35f,
        .mod_ratio = 2.0f, .fm_index = 1.5f, .fm_feedback = 0.15f,
        .fractal_depth = 0.4f, .fractal_ratio = 2.0f, .shift_hz = 7.0f,
        .grain_size = 0.08f, .grain_density = 16.0f, .grain_pos = 0.25f,
        .grain_spray = 0.08f, .grain_reverse = 0.2f, .grain_freeze = false,
        .unison_voices = 5, .unison_detune = 0.28f, .unison_spread = 0.75f,
        .sample_index = 0, .sample_loop = true
    };
    p->ch[0].filter = (GFFilterParams){GF_FILTER_LADDER_LP24, 4600.0f, 0.24f, 0.3f};
    p->ch[0].shaper = (GFShaperParams){.mode = GF_SHAPER_BYPASS, .drive = 1.0f, .mix = 0.0f};

    /* Ch 2: FM Crystal Shimmer */
    p->ch[1].osc = p->ch[0].osc;
    p->ch[1].osc.mode = GF_OSC_FM;
    p->ch[1].osc.level = 0.42f;
    p->ch[1].osc.pan = 0.22f;
    p->ch[1].osc.detune_semi = 12.0f;
    p->ch[1].osc.fine_cents = 5.0f;
    p->ch[1].osc.mod_ratio = 3.0f;
    p->ch[1].osc.fm_index = 2.1f;
    p->ch[1].filter = (GFFilterParams){GF_FILTER_BP, 2800.0f, 0.28f, 0.4f};
    p->ch[1].shaper = (GFShaperParams){.mode = GF_SHAPER_SOFTCLIP, .drive = 1.4f, .mix = 0.18f};

    /* Ch 3: Sub Super-Unison / Ringmod */
    p->ch[2].osc = p->ch[0].osc;
    p->ch[2].osc.mode = GF_OSC_SUPER_UNISON;
    p->ch[2].osc.level = 0.38f;
    p->ch[2].osc.pan = 0.0f;
    p->ch[2].osc.detune_semi = -12.0f;
    p->ch[2].osc.fine_cents = 0.0f;
    p->ch[2].filter = (GFFilterParams){GF_FILTER_LP, 1900.0f, 0.15f, 0.2f};
    p->ch[2].shaper = (GFShaperParams){.mode = GF_SHAPER_BYPASS, .drive = 1.0f, .mix = 0.0f};

    p->lfo[0] = (GFLfoParams){GF_LFO_SINE, GF_MOD_FILTER_CUTOFF, 0.55f, 0.35f, 0.0f};
    p->lfo[1] = (GFLfoParams){GF_LFO_TRI,  GF_MOD_FM_INDEX,      0.28f, 0.45f, 0.25f};
    p->lfo[2] = (GFLfoParams){GF_LFO_SINE, GF_MOD_PAN,           0.38f, 0.25f, 0.5f};
}

void gf_synth_reset_default_patch(GFSynth *s) {
    if (!s) return;
    init_default_snapshot(&s->base_patch);
    for (int i = 0; i < 4; ++i) s->xy_corners[i] = s->base_patch;
    s->xy_corners[1].ch[0].filter.cutoff_hz = 12000.0f;
    s->xy_corners[1].ch[1].osc.fm_index = 5.5f;
    s->xy_corners[2].ch[0].filter.cutoff_hz = 750.0f;
    s->xy_corners[2].reverb.wet_mix = 0.68f;
    s->xy_corners[3].ch[1].osc.fm_index = 7.5f;
    s->xy_corners[3].master_filter.cutoff_hz = 15000.0f;
    s->xy_corners[3].aether.wet_mix = 0.60f;
    s->xy_enabled = true;
    s->xy_x = 0.30f;
    s->xy_y = 0.25f;
    s->xy_z = 0.50f;

    s->tuning_scale = GF_SCALE_12TET;
    s->tuning_a4_hz = 440.0f;
    s->voice_glide = 0.02f;
    s->drone_latch = false;
    gf_seq_init(&s->sequencer);

    gf_env_init_adsr(&s->env_defs[0], 0.035f, 0.45f, 0.76f, 0.85f); /* Amp */
    gf_env_init_adsr(&s->env_defs[1], 0.060f, 0.60f, 0.48f, 0.70f); /* Filter */
    gf_env_init_adsr(&s->env_defs[2], 0.120f, 0.55f, 0.35f, 0.60f); /* FM / Mod */
    for (int e = 3; e < GF_NUM_ENVS; ++e) {
        gf_env_init_adsr(&s->env_defs[e], 0.08f + 0.03f * (float)e, 0.5f, 0.5f, 0.6f);
    }

    gf_wavetable_gen_emerald(&s->wt_a[0]);
    gf_wavetable_gen_vocal(&s->wt_b[0]);
    gf_wavetable_gen_sine(&s->wt_a[1]);
    gf_wavetable_gen_square(&s->wt_b[1]);
    gf_wavetable_gen_saw(&s->wt_a[2]);
    gf_wavetable_gen_emerald(&s->wt_b[2]);

    gf_patchbay_init(&s->patchbay);
    gf_synth_wire_default_cables(s);
    gf_ext_dsp_reset_default_params(s->ext_dsp);
    gf_synth_clear_param_mirrors(s);
}

void gf_synth_set_listener_pos(GFSynth *s, float x, float y, float z) {
    if (!s || !s->ext_dsp) return;
    gf_spatial_link_set_pos(&s->ext_dsp->spatial, x, y, z);
}

void gf_synth_init(GFSynth *s, float sample_rate, uint32_t seed) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->sample_rate = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    s->base_seed = seed ? seed : 0x51A7BEEFu;
    s->pitch_bend_range = 2.0f;
    s->mpe_bend_range = 48.0f;
    s->spillover_enabled = true;
    s->poly_gain_smooth = 1.0f;
    gf_dj_master_params_default(&s->dj_params);
    s->cmd_storage = (GFSynthCmd *)calloc(GF_CMD_QUEUE_CAP, sizeof(GFSynthCmd));
    gf_ringbuf_init(&s->cmd_queue, s->cmd_storage, sizeof(GFSynthCmd), GF_CMD_QUEUE_CAP);
    atomic_init(&s->active_plan_idx, 0);
    atomic_init(&s->telemetry_idx, 0);
    gf_pipe_reset(&s->pipe);
    gf_multicomb_reset(&s->multicomb);
    gf_multitap_reset(&s->multitap);
    gf_aether_reset(&s->aether);
    gf_reverb_reset(&s->reverb);
    s->spillover = (GFFxSpillover *)calloc(1, sizeof(GFFxSpillover));
    s->dj_master = (GFDjMasterState *)calloc(1, sizeof(GFDjMasterState));
    if (s->dj_master) gf_dj_master_init(s->dj_master, s->sample_rate);
    s->morph_bank = (GFMorphBank *)calloc(1, sizeof(GFMorphBank));
    if (s->morph_bank) gf_morph_bank_init(s->morph_bank);
    s->ext_dsp = gf_ext_dsp_create(s->base_seed);
    gf_clock_init(&s->clock, s->sample_rate, 112.0f);
    gf_wav_rec_init(&s->wav_rec);
    gf_synth_reset_default_patch(s);
}

void gf_synth_destroy(GFSynth *s) {
    if (!s) return;
    for (int i = 0; i < GF_NUM_SAMPLES; ++i) {
        gf_audio_sample_free(&s->samples[i]);
    }
    free(s->cmd_storage);
    s->cmd_storage = NULL;
    free(s->spillover);
    s->spillover = NULL;
    if (s->dj_master) {
        gf_dj_master_destroy(s->dj_master);
        free(s->dj_master);
        s->dj_master = NULL;
    }
    free(s->morph_bank);
    s->morph_bank = NULL;
    gf_ext_dsp_destroy(s->ext_dsp);
    s->ext_dsp = NULL;
    gf_wav_rec_destroy(&s->wav_rec);
}

bool gf_synth_note_on(GFSynth *s, int midi_note, float velocity) {
    if (!s || midi_note < 0 || midi_note > 127) return false;
    GFSynthCmd cmd = {GF_CMD_NOTE_ON, midi_note, gf_clampf(velocity, 0.01f, 1.0f), 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_note_off(GFSynth *s, int midi_note) {
    if (!s || midi_note < 0 || midi_note > 127) return false;
    GFSynthCmd cmd = {GF_CMD_NOTE_OFF, midi_note, 0.0f, 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_note_on_ch(GFSynth *s, int channel, int midi_note, float velocity) {
    if (!s || channel < 0 || channel > 15 || midi_note < 0 || midi_note > 127) return false;
    GFSynthCmd cmd = {GF_CMD_NOTE_ON_CH, (channel << 8) | midi_note, gf_clampf(velocity, 0.01f, 1.0f), 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_note_off_ch(GFSynth *s, int channel, int midi_note) {
    if (!s || channel < 0 || channel > 15 || midi_note < 0 || midi_note > 127) return false;
    GFSynthCmd cmd = {GF_CMD_NOTE_OFF_CH, (channel << 8) | midi_note, 0.0f, 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_mpe_pitch_bend(GFSynth *s, int channel, float bend_norm) {
    if (!s || channel < 0 || channel > 15) return false;
    GFSynthCmd cmd = {GF_CMD_MPE_PITCH_BEND, channel, gf_clampf(bend_norm, -1.0f, 1.0f), 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_mpe_timbre(GFSynth *s, int channel, float timbre) {
    if (!s || channel < 0 || channel > 15) return false;
    GFSynthCmd cmd = {GF_CMD_MPE_TIMBRE, channel, gf_clampf(timbre, 0.0f, 1.0f), 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_mpe_pressure(GFSynth *s, int channel, float pressure) {
    if (!s || channel < 0 || channel > 15) return false;
    GFSynthCmd cmd = {GF_CMD_MPE_PRESSURE, channel, gf_clampf(pressure, 0.0f, 1.0f), 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_all_notes_off(GFSynth *s) {
    if (!s) return false;
    GFSynthCmd cmd = {GF_CMD_ALL_NOTES_OFF, 0, 0.0f, 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_set_param(GFSynth *s, GFParamId id, float value) {
    if (!s || id < 0 || id >= GF_P_COUNT) return false;
    gf_synth_mirror_param(s, id, value);
    GFSynthCmd cmd = {GF_CMD_SET_PARAM, (int32_t)id, value, 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_set_xy(GFSynth *s, float x, float y) {
    if (!s) return false;
    return gf_synth_set_xyz(s, x, y, s->xy_z);
}

bool gf_synth_set_xyz(GFSynth *s, float x, float y, float z) {
    if (!s) return false;
    float cx = gf_clampf(x, 0.0f, 1.0f), cy = gf_clampf(y, 0.0f, 1.0f), cz = gf_clampf(z, 0.0f, 1.0f);
    gf_synth_mirror_param(s, GF_P_XY_X, cx);
    gf_synth_mirror_param(s, GF_P_XY_Y, cy);
    gf_synth_mirror_param(s, GF_P_XY_Z, cz);
    GFSynthCmd cmd = {GF_CMD_SET_XYZ, 0, cx, cy, cz};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_set_macro(GFSynth *s, int macro_idx, float value) {
    if (!s || macro_idx < 0 || macro_idx >= GF_NUM_MACROS) return false;
    float cv = gf_clampf(value, 0.0f, 1.0f);
    gf_synth_mirror_param(s, (GFParamId)(GF_P_MACRO_BASE + macro_idx), cv);
    GFSynthCmd cmd = {GF_CMD_SET_MACRO, macro_idx, cv, 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_set_sustain(GFSynth *s, bool down) {
    if (!s) return false;
    gf_synth_mirror_param(s, GF_P_MIDI_SUSTAIN, down ? 1.0f : 0.0f);
    GFSynthCmd cmd = {GF_CMD_SET_SUSTAIN, down ? 1 : 0, down ? 1.0f : 0.0f, 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_set_pitch_bend(GFSynth *s, float bend_norm) {
    if (!s) return false;
    float cb = gf_clampf(bend_norm, -1.0f, 1.0f);
    gf_synth_mirror_param(s, GF_P_MIDI_PITCH_BEND, cb);
    GFSynthCmd cmd = {GF_CMD_SET_PITCH_BEND, 0, cb, 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_set_note_aftertouch(GFSynth *s, int midi_note, float pressure) {
    if (!s || midi_note < 0 || midi_note > 127) return false;
    GFSynthCmd cmd = {GF_CMD_SET_NOTE_AFTERTOUCH, midi_note, gf_clampf(pressure, 0.0f, 1.0f), 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_set_channel_aftertouch(GFSynth *s, float pressure) {
    if (!s) return false;
    float cp = gf_clampf(pressure, 0.0f, 1.0f);
    gf_synth_mirror_param(s, GF_P_MIDI_AFTERTOUCH, cp);
    GFSynthCmd cmd = {GF_CMD_SET_CHANNEL_AFTERTOUCH, 0, cp, 0.0f, 0.0f};
    return gf_ringbuf_push(&s->cmd_queue, &cmd);
}

bool gf_synth_trigger_spillover(GFSynth *s) {
    if (!s || !s->spillover || !s->spillover_enabled) return false;
    GFFxSpillover *sp = s->spillover;
    sp->multitap = s->multitap;
    sp->aether   = s->aether;
    sp->reverb   = s->reverb;
    sp->mtap_p   = s->base_patch.multitap;
    sp->aether_p = s->base_patch.aether;
    sp->rev_p    = s->base_patch.reverb;
    /* Ensure spillover decays smoothly even if outgoing preset was frozen */
    sp->rev_p.freeze = false;
    if (sp->rev_p.decay > 0.985f) sp->rev_p.decay = 0.985f;
    sp->samples_left = (uint32_t)(s->sample_rate * 8.0f);
    sp->active = true;

    /* Reset active FX buffers so incoming preset starts pristine while outgoing rings out */
    gf_multitap_reset(&s->multitap);
    gf_aether_reset(&s->aether);
    gf_reverb_reset(&s->reverb);

    /* Gracefully release voices instead of hard-cutting */
    for (int i = 0; i < GF_MAX_VOICES; ++i) {
        if (s->voices[i].active) {
            s->voices[i].gate = false;
            s->voices[i].latched = false;
            s->voices[i].sustained = false;
            for (int e = 0; e < GF_NUM_ENVS; ++e) {
                gf_env_release(&s->voices[i].env[e], &s->env_defs[e]);
            }
        }
    }
    return true;
}

void gf_synth_set_xy_corner(GFSynth *s, int corner_idx, const GFPatchSnapshot *snap) {
    if (!s || !snap || corner_idx < 0 || corner_idx >= 4) return;
    s->xy_corners[corner_idx] = *snap;
}

bool gf_synth_set_wavetable(GFSynth *s, int ch_idx, bool slot_b, const float *samples, int count) {
    if (!s || ch_idx < 0 || ch_idx >= GF_NUM_CHANNELS) return false;
    GFWavetable *dst = slot_b ? &s->wt_b[ch_idx] : &s->wt_a[ch_idx];
    return gf_wavetable_load_custom(dst, samples, count);
}

bool gf_synth_set_harmonics(GFSynth *s, int ch_idx, bool slot_b, const float *harms, int count) {
    if (!s || ch_idx < 0 || ch_idx >= GF_NUM_CHANNELS || !harms || count <= 0) return false;
    GFWavetable *dst = slot_b ? &s->wt_b[ch_idx] : &s->wt_a[ch_idx];
    gf_wavetable_from_harmonics(dst, harms, count);
    return true;
}

bool gf_synth_set_shaper_curve(GFSynth *s, int ch_idx, const float *pts, int count) {
    if (!s || !pts || count < 2) return false;
    if (ch_idx < 0) {
        gf_waveshaper_set_curve(&s->base_patch.master_shaper, pts, count);
        return true;
    }
    if (ch_idx >= GF_NUM_CHANNELS) return false;
    gf_waveshaper_set_curve(&s->base_patch.ch[ch_idx].shaper, pts, count);
    return true;
}

bool gf_synth_set_envelope(GFSynth *s, int env_slot, const GFEnvPoint *pts, int count,
                           int sustain_idx, int loop_start, int loop_end) {
    if (!s || env_slot < 0 || env_slot >= GF_NUM_ENVS) return false;
    return gf_env_set_points(&s->env_defs[env_slot], pts, count, sustain_idx, loop_start, loop_end);
}

bool gf_synth_set_seq_step(GFSynth *s, int step_idx, float pitch_semi, float mod_val, bool gate) {
    if (!s || step_idx < 0 || step_idx >= GF_SEQ_MAX_STEPS) return false;
    s->sequencer.steps[step_idx].pitch_semi = gf_clampf(pitch_semi, -24.0f, 24.0f);
    s->sequencer.steps[step_idx].mod_val = gf_clampf(mod_val, 0.0f, 1.0f);
    s->sequencer.steps[step_idx].gate = gate;
    return true;
}

bool gf_synth_load_sample(GFSynth *s, int slot, const GFAudioSample *src) {
    if (!s || !src || !src->samples || src->frame_count == 0 || slot < 0 || slot >= GF_NUM_SAMPLES) {
        return false;
    }
    gf_audio_sample_free(&s->samples[slot]);
    size_t count = (size_t)src->frame_count * (size_t)src->channels;
    float *copy = (float *)malloc(count * sizeof(float));
    if (!copy) return false;
    memcpy(copy, src->samples, count * sizeof(float));
    s->samples[slot].samples = copy;
    s->samples[slot].frame_count = src->frame_count;
    s->samples[slot].sample_rate = src->sample_rate;
    s->samples[slot].channels = src->channels;
    return true;
}

static float bilerp(float c00, float c10, float c01, float c11, float x, float y) {
    return gf_lerpf(gf_lerpf(c00, c10, x), gf_lerpf(c01, c11, x), y);
}

static GFPatchSnapshot compute_effective_patch(const GFSynth *s) {
    GFPatchSnapshot eff = s->base_patch;
    if (s->morph_bank && s->morph_bank->ab_enabled && s->morph_bank->has_a && s->morph_bank->has_b) {
        gf_snapshot_lerp(&s->morph_bank->slot_a, &s->morph_bank->slot_b, s->morph_bank->ab_morph, &eff);
    }
    if (s->xy_enabled) {
        const GFPatchSnapshot *c = s->xy_corners;
        float x = s->xy_x, y = s->xy_y, z = s->xy_z;
        /* Blend base_patch with 4-corner XY morph proportionally to Z depth */
        float mcut = bilerp(c[0].master_filter.cutoff_hz, c[1].master_filter.cutoff_hz,
                            c[2].master_filter.cutoff_hz, c[3].master_filter.cutoff_hz, x, y);
        eff.master_filter.cutoff_hz = gf_lerpf(eff.master_filter.cutoff_hz, mcut, 0.45f * z);
        eff.reverb.wet_mix = gf_clampf(eff.reverb.wet_mix + (y - 0.25f) * 0.25f * z, 0.0f, 0.95f);
        eff.aether.wet_mix = gf_clampf(eff.aether.wet_mix + (x - 0.30f) * 0.25f * z, 0.0f, 0.95f);
        for (int i = 0; i < GF_NUM_CHANNELS; ++i) {
            eff.ch[i].osc.morph = gf_clampf(eff.ch[i].osc.morph + (x - 0.3f) * 0.5f * z, 0.0f, 1.0f);
            eff.ch[i].filter.morph = gf_clampf(eff.ch[i].filter.morph + (y - 0.25f) * 0.6f * z, 0.0f, 1.0f);
        }
    }
    eff.master_filter.cutoff_hz = gf_clampf(eff.master_filter.cutoff_hz * (1.0f + s->macros[0] * 1.4f), 20.0f, 18000.0f);
    eff.aether.wet_mix = gf_clampf(eff.aether.wet_mix + s->macros[1] * 0.4f, 0.0f, 1.0f);
    eff.reverb.wet_mix = gf_clampf(eff.reverb.wet_mix + s->macros[2] * 0.4f, 0.0f, 1.0f);
    eff.ch[0].osc.grain_pos = gf_clampf(eff.ch[0].osc.grain_pos + s->macros[3] * 0.5f, 0.0f, 0.96f);
    return eff;
}

static void handle_note_on(GFSynth *s, int ch, int note, float vel) {
    /* 1. Re-trigger smoothly if same note is already latched or releasing (!gate) */
    int chosen = -1;
    for (int i = 0; i < GF_MAX_VOICES; ++i) {
        if (s->voices[i].active && s->voices[i].midi_note == note &&
            (s->voices[i].latched || !s->voices[i].gate)) {
            chosen = i;
            break;
        }
    }
    /* 2. Prefer a completely idle voice slot */
    if (chosen < 0) {
        for (int i = 0; i < GF_MAX_VOICES; ++i) {
            if (!s->voices[i].active) { chosen = i; break; }
        }
    }
    /* 3. Voice stealing: prefer quietest released (!gate) voice first, else oldest held voice */
    if (chosen < 0) {
        float quietest = 1e9f;
        for (int i = 0; i < GF_MAX_VOICES; ++i) {
            if (!s->voices[i].gate && s->voices[i].env[0].value < quietest) {
                quietest = s->voices[i].env[0].value;
                chosen = i;
            }
        }
    }
    if (chosen < 0) {
        uint64_t oldest = UINT64_MAX;
        for (int i = 0; i < GF_MAX_VOICES; ++i) {
            if (s->voices[i].age_counter < oldest) {
                oldest = s->voices[i].age_counter;
                chosen = i;
            }
        }
    }

    GFVoice *v = &s->voices[chosen];
    bool was_active = v->active && (v->env[0].value > 1e-4f);
    float prev_freq = v->active ? v->current_freq : 0.0f;

    if (!was_active) {
        memset(v, 0, sizeof(*v));
    }
    v->active = true;
    v->gate = true;
    v->sustained = false;
    v->latched = s->drone_latch;
    v->midi_note = note;
    v->midi_channel = ch;
    v->velocity = vel;
    v->aftertouch = 0.0f;
    v->mpe_pitch_bend = 0.0f;
    v->mpe_timbre = 0.0f;
    v->target_freq = gf_tuning_midi_to_hz(note, s->tuning_scale, s->tuning_a4_hz);
    v->current_freq = (prev_freq > 20.0f && s->voice_glide > 0.01f) ? prev_freq : v->target_freq;
    v->age_counter = ++s->note_seq;

    if (!was_active) {
        for (int c = 0; c < GF_NUM_CHANNELS; ++c) {
            gf_osc_reset(&v->osc[c], s->base_seed ^ (uint32_t)(v->age_counter * 131u + (uint32_t)c * 17u));
            gf_filter_reset(&v->ch_filter[c]);
        }
        for (int e = 0; e < GF_NUM_ENVS; ++e) {
            gf_env_trigger(&v->env[e], &s->env_defs[e]);
        }
        for (int l = 0; l < GF_NUM_LFOS; ++l) {
            gf_lfo_reset(&v->lfo[l], s->base_patch.lfo[l].phase_offset, s->base_seed + (uint32_t)l * 997u);
        }
    } else {
        /* Smooth clickless retrigger: keep oscillator/filter continuity & ramp envelopes from current value */
        for (int c = 0; c < GF_NUM_CHANNELS; ++c) {
            v->osc[c].sample_pos = 0.0f;
        }
        for (int e = 0; e < GF_NUM_ENVS; ++e) {
            gf_env_retrigger(&v->env[e], &s->env_defs[e]);
        }
    }
    if (s->ext_dsp) {
        gf_ext_dsp_note_on_ex(s->ext_dsp, note, v->target_freq, vel, s->sample_rate);
    }
}

static void handle_note_off(GFSynth *s, int ch, int note) {
    bool released = false;
    for (int i = 0; i < GF_MAX_VOICES; ++i) {
        if (s->voices[i].active && s->voices[i].gate && s->voices[i].midi_note == note &&
            (ch < 0 || s->voices[i].midi_channel == ch)) {
            if (s->drone_latch) {
                s->voices[i].latched = true;
                continue;
            }
            if (s->sustain_pedal) {
                s->voices[i].sustained = true;
                continue;
            }
            s->voices[i].gate = false;
            released = true;
            for (int e = 0; e < GF_NUM_ENVS; ++e) {
                gf_env_release(&s->voices[i].env[e], &s->env_defs[e]);
            }
        }
    }
    if (s->ext_dsp && released) {
        bool same_note_still_held = false;
        for (int i = 0; i < GF_MAX_VOICES; ++i) {
            if (s->voices[i].active && s->voices[i].gate && s->voices[i].midi_note == note) {
                same_note_still_held = true;
                break;
            }
        }
        if (!same_note_still_held) {
            gf_ext_dsp_note_off_note(s->ext_dsp, note);
        }
    }
}

static void drain_commands(GFSynth *s) {
    GFSynthCmd cmd;
    while (gf_ringbuf_pop(&s->cmd_queue, &cmd)) {
        switch (cmd.type) {
            case GF_CMD_NOTE_ON:
                handle_note_on(s, 0, cmd.iarg, cmd.farg0);
                break;
            case GF_CMD_NOTE_OFF:
                handle_note_off(s, -1, cmd.iarg);
                break;
            case GF_CMD_NOTE_ON_CH:
                handle_note_on(s, (cmd.iarg >> 8) & 0x0F, cmd.iarg & 0x7F, cmd.farg0);
                break;
            case GF_CMD_NOTE_OFF_CH:
                handle_note_off(s, (cmd.iarg >> 8) & 0x0F, cmd.iarg & 0x7F);
                break;
            case GF_CMD_MPE_PITCH_BEND:
                for (int i = 0; i < GF_MAX_VOICES; ++i) {
                    if (s->voices[i].active && s->voices[i].midi_channel == cmd.iarg) {
                        s->voices[i].mpe_pitch_bend = cmd.farg0 * s->mpe_bend_range;
                    }
                }
                break;
            case GF_CMD_MPE_TIMBRE:
                for (int i = 0; i < GF_MAX_VOICES; ++i) {
                    if (s->voices[i].active && s->voices[i].midi_channel == cmd.iarg) {
                        s->voices[i].mpe_timbre = cmd.farg0;
                    }
                }
                break;
            case GF_CMD_MPE_PRESSURE:
                for (int i = 0; i < GF_MAX_VOICES; ++i) {
                    if (s->voices[i].active && s->voices[i].midi_channel == cmd.iarg) {
                        s->voices[i].aftertouch = cmd.farg0;
                    }
                }
                break;
            case GF_CMD_ALL_NOTES_OFF:
                for (int i = 0; i < GF_MAX_VOICES; ++i) {
                    if (s->voices[i].active) {
                        s->voices[i].gate = false;
                        s->voices[i].latched = false;
                        s->voices[i].sustained = false;
                        for (int e = 0; e < GF_NUM_ENVS; ++e) gf_env_release(&s->voices[i].env[e], &s->env_defs[e]);
                    }
                }
                if (s->ext_dsp) gf_ext_dsp_note_off(s->ext_dsp);
                break;
            case GF_CMD_SET_PARAM:
                gf_synth_apply_param_internal(s, (GFParamId)cmd.iarg, cmd.farg0);
                break;
            case GF_CMD_SET_XYZ:
                s->xy_x = cmd.farg0; s->xy_y = cmd.farg1; s->xy_z = cmd.farg2;
                s->param_mirror_dirty[GF_P_XY_X] = 0;
                s->param_mirror_dirty[GF_P_XY_Y] = 0;
                s->param_mirror_dirty[GF_P_XY_Z] = 0;
                break;
            case GF_CMD_SET_MACRO:
                if (cmd.iarg >= 0 && cmd.iarg < GF_NUM_MACROS) {
                    s->macros[cmd.iarg] = cmd.farg0;
                    s->param_mirror_dirty[GF_P_MACRO_BASE + cmd.iarg] = 0;
                }
                break;
            case GF_CMD_SET_SUSTAIN:
                gf_synth_apply_param_internal(s, GF_P_MIDI_SUSTAIN, cmd.farg0);
                break;
            case GF_CMD_SET_PITCH_BEND:
                s->pitch_bend = gf_clampf(cmd.farg0, -1.0f, 1.0f);
                s->param_mirror_dirty[GF_P_MIDI_PITCH_BEND] = 0;
                break;
            case GF_CMD_SET_NOTE_AFTERTOUCH:
                for (int i = 0; i < GF_MAX_VOICES; ++i) {
                    if (s->voices[i].active && s->voices[i].midi_note == cmd.iarg) {
                        s->voices[i].aftertouch = gf_clampf(cmd.farg0, 0.0f, 1.0f);
                    }
                }
                break;
            case GF_CMD_SET_CHANNEL_AFTERTOUCH:
                s->channel_aftertouch = gf_clampf(cmd.farg0, 0.0f, 1.0f);
                s->param_mirror_dirty[GF_P_MIDI_AFTERTOUCH] = 0;
                break;
            case GF_CMD_TRIGGER_SPILLOVER:
                gf_synth_trigger_spillover(s);
                break;
        }
    }
}

static void step_spillover_sample(GFSynth *s, float *out_l, float *out_r, float *block_peak) {
    GFFxSpillover *sp = s->spillover;
    if (!sp || !sp->active) { *out_l = 0.0f; *out_r = 0.0f; return; }
    float sl = 0.0f, sr = 0.0f, nl = 0.0f, nr = 0.0f;
    if (sp->mtap_p.wet_mix > 1e-5f) {
        gf_multitap_process(&sp->multitap, &sp->mtap_p, sl, sr, 0.0f, &nl, &nr, s->sample_rate);
        sl = nl; sr = nr;
    }
    if (sp->aether_p.wet_mix > 1e-5f) {
        gf_aether_process(&sp->aether, &sp->aether_p, sl, sr, 0.0f, 0.0f, &nl, &nr, s->sample_rate);
        sl = nl; sr = nr;
    }
    if (sp->rev_p.wet_mix > 1e-5f) {
        gf_reverb_process(&sp->reverb, &sp->rev_p, sl, sr, 0.0f, false, &nl, &nr, s->sample_rate);
        sl = nl; sr = nr;
    }
    float ap = fabsf(sl) > fabsf(sr) ? fabsf(sl) : fabsf(sr);
    if (ap > *block_peak) *block_peak = ap;
    if (sp->samples_left > 0u) sp->samples_left--;
    *out_l = sl;
    *out_r = sr;
}

void gf_synth_render_block(GFSynth *s, float *out_lr, int frames) {
    if (!s || !out_lr || frames <= 0) return;

    drain_commands(s);
    if (s->morph_bank) {
        gf_morph_bank_step_glide(s->morph_bank, (float)frames / s->sample_rate, &s->base_patch);
    }
    GFPatchSnapshot eff = compute_effective_patch(s);
    const GFPatchPlan *plan = gf_synth_active_plan(s);
    float dt = 1.0f / s->sample_rate;
    float glide_coeff = (s->voice_glide > 0.001f) ? (1.0f - s->voice_glide * 0.9992f) : 1.0f;

    int write_tel = 1 - atomic_load_explicit(&s->telemetry_idx, memory_order_relaxed);
    GFAudioTelemetry *tel = &s->telemetry_buf[write_tel];
    memset(tel, 0, sizeof(*tel));
    tel->cable_count = plan ? plan->cable_count : 0;

    float sum_sq_l = 0.0f, sum_sq_r = 0.0f, peak = 0.0f;
    float spill_peak = 0.0f;

    for (int f = 0; f < frames; ++f) {
        gf_clock_step_sample(&s->clock);
        s->sequencer.bpm = s->clock.bpm;
        float seq_pitch = 0.0f, seq_gate = 0.0f, seq_mod = 0.0f;
        gf_seq_step_sample(&s->sequencer, s->sample_rate, &seq_pitch, &seq_gate, &seq_mod);
        s->pitch_bend_smooth += 0.004f * (s->pitch_bend - s->pitch_bend_smooth);
        float global_bend_oct = (s->pitch_bend_smooth * s->pitch_bend_range) / 12.0f;

        /* Step Expansion Modulation & Polyrhythmic Sources (Clock-Synced Drums, Chaos, Turing, Dual Maths) */
        float ext_drm_l = 0.0f, ext_drm_r = 0.0f, ext_drm_trig = 0.0f;
        float ext_chaos_aud = 0.0f, ext_chaos_cv = 0.0f;
        float ext_tur_pitch = 0.0f, ext_tur_gate = 0.0f, ext_tur_logic = 0.0f;
        float ext_maths_1 = 0.0f, ext_maths_2 = 0.0f, ext_maths_eor = 0.0f;
        float ext_wc_uncert = 0.0f;
        if (s->ext_dsp) {
            GFExtDspState *ex = s->ext_dsp;
            gf_drums_step(&ex->drums, &ex->drums_p, s->clock.bpm, &ext_drm_l, &ext_drm_r, &ext_drm_trig, s->sample_rate);
            gf_chaos_step(&ex->chaos, &ex->chaos_p, &ext_chaos_aud, &ext_chaos_cv, s->sample_rate);
            gf_turing_step(&ex->turing, &ex->turing_p, s->clock.bpm, &ext_tur_pitch, &ext_tur_gate, &ext_tur_logic, s->sample_rate);
            float m_in1 = gf_patch_plan_port_connected(plan, GF_PORT_MATHS_IN1)
                        ? s->master_feedback_bus[GF_PORT_MATHS_IN1] : ext_tur_gate;
            float m_in2 = gf_patch_plan_port_connected(plan, GF_PORT_MATHS_IN2)
                        ? s->master_feedback_bus[GF_PORT_MATHS_IN2] : ext_drm_trig;
            gf_maths_step(&ex->maths, &ex->maths_p, m_in1, m_in2, &ext_maths_1, &ext_maths_2, &ext_maths_eor, s->sample_rate);
            ext_wc_uncert = ex->wc.uncert_smooth;
        }

        float voice_sum_l = 0.0f;
        float voice_sum_r = 0.0f;
        int active_voices = 0;
        float voice_port_sums[GF_PORT_IN_START];
        memset(voice_port_sums, 0, sizeof(voice_port_sums));

        for (int vi = 0; vi < GF_MAX_VOICES; ++vi) {
            GFVoice *v = &s->voices[vi];
            if (!v->active) continue;

            v->current_freq += glide_coeff * (v->target_freq - v->current_freq);
            float at = v->aftertouch > s->channel_aftertouch ? v->aftertouch : s->channel_aftertouch;
            v->vibrato_phase += 5.5f * dt;
            if (v->vibrato_phase >= 1.0f) v->vibrato_phase -= 1.0f;
            float at_vib_oct = (at > 0.01f) ? (sinf(v->vibrato_phase * GF_TAU) * at * 0.025f) : 0.0f;

            float bus[GF_PORT_COUNT];
            memset(bus, 0, sizeof(bus));

            /* Populate performance source ports */
            bus[GF_PORT_MIDI_PITCH_CV] = ((float)v->midi_note - 60.0f) / 12.0f + global_bend_oct + v->mpe_pitch_bend / 12.0f;
            bus[GF_PORT_MIDI_GATE_OUT] = v->gate ? 1.0f : 0.0f;
            bus[GF_PORT_MIDI_VEL_OUT]  = v->velocity;
            bus[GF_PORT_MIDI_AT_OUT]   = at;
            bus[GF_PORT_XYZ_X_OUT]     = s->xy_x;
            bus[GF_PORT_XYZ_Y_OUT]     = s->xy_y;
            bus[GF_PORT_XYZ_Z_OUT]     = s->xy_z;
            for (int m = 0; m < GF_NUM_MACROS; ++m) bus[GF_PORT_MACRO_1_OUT + m] = s->macros[m];

            /* Inherit master-level feedback into voice feedback bus */
            v->feedback_bus[GF_PORT_AETHER_OUT]   = s->master_feedback_bus[GF_PORT_AETHER_OUT];
            v->feedback_bus[GF_PORT_REVERB_OUT]   = s->master_feedback_bus[GF_PORT_REVERB_OUT];
            v->feedback_bus[GF_PORT_FEEDBACK_OUT] = s->master_feedback_bus[GF_PORT_FEEDBACK_OUT];

            float ch_stereo_r[GF_NUM_CHANNELS] = {0, 0, 0};
            for (int step = 0; step < plan->voice_exec_count; ++step) {
                GFModuleId mod = plan->voice_exec_order[step];

                gf_patch_plan_route_module(plan, mod, bus, v->feedback_bus, tel->cable_levels);

                if (mod == GF_MOD_NODE_ENVS) {
                    for (int e = 0; e < GF_NUM_ENVS; ++e) {
                        if (e > 0 && !gf_patch_plan_out_connected(plan, (GFPortId)(GF_PORT_ENV_1_OUT + e))) {
                            continue;
                        }
                        float rmod = (e < 4) ? bus[GF_PORT_ENV_1_RATE_CV + e] : 0.0f;
                        float scrub = (e < 4 && gf_patch_plan_port_connected(plan, (GFPortId)(GF_PORT_ENV_1_SCRUB_IN + e)))
                            ? bus[GF_PORT_ENV_1_SCRUB_IN + e] : s->xy_x;
                        bus[GF_PORT_ENV_1_OUT + e] = gf_env_step(&v->env[e], &s->env_defs[e], dt, rmod, scrub);
                    }
                } else if (mod == GF_MOD_NODE_LFOS_SEQ) {
                    for (int l = 0; l < GF_NUM_LFOS; ++l) {
                        if (!gf_patch_plan_out_connected(plan, (GFPortId)(GF_PORT_LFO_1_OUT + l))) continue;
                        GFLfoParams lp = eff.lfo[l];
                        float rcv = bus[GF_PORT_LFO_1_RATE_CV + l];
                        if (fabsf(rcv) > 1e-5f) lp.rate_hz *= gf_fast_exp2f(gf_clampf(rcv, -3.0f, 3.0f));
                        bus[GF_PORT_LFO_1_OUT + l] = gf_lfo_step(&v->lfo[l], &lp, s->sample_rate);
                    }
                    bus[GF_PORT_SEQ_PITCH_CV] = seq_pitch;
                    bus[GF_PORT_SEQ_GATE_OUT] = seq_gate;
                    bus[GF_PORT_SEQ_MOD_CV]   = seq_mod;
                } else if (mod == GF_MOD_NODE_EXP_MOD) {
                    bus[GF_PORT_WC_UNCERT_OUT]    = ext_wc_uncert;
                    bus[GF_PORT_DRUMS_TRIG_OUT]   = ext_drm_trig;
                    bus[GF_PORT_CHAOS_CV_OUT]     = ext_chaos_cv;
                    bus[GF_PORT_TURING_PITCH_CV]  = ext_tur_pitch;
                    bus[GF_PORT_TURING_GATE_OUT]  = ext_tur_gate;
                    bus[GF_PORT_TURING_LOGIC_OUT] = ext_tur_logic;
                    bus[GF_PORT_MATHS_OUT1]       = ext_maths_1;
                    bus[GF_PORT_MATHS_OUT2]       = ext_maths_2;
                    bus[GF_PORT_MATHS_EOR_OUT]    = ext_maths_eor;
                } else if (mod == GF_MOD_NODE_VCAS) {
                    for (int k = 0; k < 4; ++k) {
                        if (!gf_patch_plan_out_connected(plan, (GFPortId)(GF_PORT_VCA_1_OUT + k))) continue;
                        float cv = gf_patch_plan_port_connected(plan, (GFPortId)(GF_PORT_VCA_1_CV + k * 2))
                            ? bus[GF_PORT_VCA_1_CV + k * 2] : 1.0f;
                        bus[GF_PORT_VCA_1_OUT + k] = bus[GF_PORT_VCA_1_IN + k * 2] * cv;
                    }
                } else if (mod >= GF_MOD_NODE_OSC1 && mod <= GF_MOD_NODE_OSC3) {
                    int c = (int)(mod - GF_MOD_NODE_OSC1);
                    if (!gf_patch_plan_out_connected(plan, (GFPortId)(GF_PORT_OSC_1_OUT + c))) continue;
                    const GFChannelPatch *cp = &eff.ch[c];
                    if (cp->osc.mode == GF_OSC_OFF || cp->osc.level <= 1e-5f) continue;
                    GFPortId p_base = (GFPortId)(GF_PORT_OSC_1_PITCH_CV + c * 5);
                    float pitch_oct = bus[p_base + 0] + global_bend_oct + (v->mpe_pitch_bend * (1.0f / 12.0f)) + at_vib_oct
                                    + (s->sequencer.enabled ? seq_pitch : 0.0f);
                    float ofreq = (fabsf(pitch_oct) < 1e-5f)
                        ? v->current_freq
                        : (v->current_freq * gf_fast_exp2f(gf_clampf(pitch_oct, -4.0f, 4.0f)));
                    int sidx = cp->osc.sample_index;
                    const GFAudioSample *samp = (sidx >= 0 && sidx < GF_NUM_SAMPLES && s->samples[sidx].samples)
                        ? &s->samples[sidx] : NULL;
                    bus[GF_PORT_OSC_1_OUT + c] = gf_osc_step(
                        &v->osc[c], &cp->osc, &s->wt_a[c], &s->wt_b[c], samp,
                        ofreq, bus[p_base + 1], bus[p_base + 2], bus[p_base + 3], bus[p_base + 4],
                        &ch_stereo_r[c], s->sample_rate);
                } else if (mod >= GF_MOD_NODE_FLT1 && mod <= GF_MOD_NODE_FLT3) {
                    int c = (int)(mod - GF_MOD_NODE_FLT1);
                    if (!gf_patch_plan_out_connected(plan, (GFPortId)(GF_PORT_FLT_1_OUT + c))) continue;
                    GFPortId f_base = (GFPortId)(GF_PORT_FLT_1_IN + c * 4);
                    float expr_cut = bus[f_base + 1] * 2.5f + at * 0.9f + v->mpe_timbre * 1.4f;
                    bus[GF_PORT_FLT_1_OUT + c] = gf_filter_step(
                        &v->ch_filter[c], &eff.ch[c].filter,
                        bus[f_base + 0], expr_cut, bus[f_base + 2], bus[f_base + 3] + v->mpe_timbre * 0.35f,
                        s->sample_rate);
                } else if (mod >= GF_MOD_NODE_SHP1 && mod <= GF_MOD_NODE_SHP3) {
                    int c = (int)(mod - GF_MOD_NODE_SHP1);
                    if (!gf_patch_plan_out_connected(plan, (GFPortId)(GF_PORT_SHP_1_OUT + c))) continue;
                    GFPortId s_base = (GFPortId)(GF_PORT_SHP_1_IN + c * 2);
                    bus[GF_PORT_SHP_1_OUT + c] = gf_waveshaper_process(
                        &eff.ch[c].shaper, bus[s_base + 0], bus[s_base + 1]);
                } else if (mod == GF_MOD_NODE_VOICE_MIX) {
                    float amp_cv = gf_patch_plan_port_connected(plan, GF_PORT_VOICE_AMP_CV)
                        ? gf_clampf(bus[GF_PORT_VOICE_AMP_CV], 0.0f, 1.5f)
                        : v->env[0].value;
                    float pan = gf_clampf(bus[GF_PORT_VOICE_PAN_CV], -1.0f, 1.0f);
                    float gl = 0.70710678f, gr = 0.70710678f;
                    if (fabsf(pan) > 1e-4f) {
                        gl = cosf((pan + 1.0f) * 0.25f * GF_PI);
                        gr = sinf((pan + 1.0f) * 0.25f * GF_PI);
                    }
                    float gain = amp_cv * v->velocity * 0.45f;
                    voice_sum_l += bus[GF_PORT_VOICE_BUS_L] * gl * gain;
                    voice_sum_r += bus[GF_PORT_VOICE_BUS_R] * gr * gain;
                }
            }

            if (v->env[0].finished) {
                v->active = false;
                continue;
            }
            active_voices++;
            float v_scale = v->env[0].value * v->velocity * 0.45f;
            for (int p = GF_PORT_MIDI_PITCH_CV; p <= GF_PORT_MIDI_AT_OUT; ++p) {
                voice_port_sums[p] += bus[p];
            }
            for (int p = GF_PORT_ENV_1_OUT; p < GF_PORT_VOICE_OUT_L; ++p) {
                voice_port_sums[p] += (p >= GF_PORT_OSC_1_OUT) ? (bus[p] * v_scale) : bus[p];
            }
            gf_patch_plan_commit_feedback_plan(plan, bus, v->feedback_bus);
        }

        /* Average & smoothly slew master-bus CV modulation across active voices so
           staggered key presses/releases never cause abrupt jumps in master FX or filters */
        float inv_v = (active_voices > 0) ? (1.0f / (float)active_voices) : 0.0f;
        for (int p = GF_PORT_MIDI_PITCH_CV; p <= GF_PORT_MIDI_AT_OUT; ++p) {
            float tgt_cv = (active_voices > 0) ? (voice_port_sums[p] * inv_v) : s->master_cv_smooth[p];
            s->master_cv_smooth[p] += 0.003f * (tgt_cv - s->master_cv_smooth[p]);
            voice_port_sums[p] = s->master_cv_smooth[p];
        }
        for (int p = GF_PORT_ENV_1_OUT; p < GF_PORT_OSC_1_OUT; ++p) {
            float tgt_cv = voice_port_sums[p] * inv_v;
            s->master_cv_smooth[p] += 0.003f * (tgt_cv - s->master_cv_smooth[p]);
            voice_port_sums[p] = s->master_cv_smooth[p];
        }
        float target_pg = (active_voices > 1)
            ? (1.0f / sqrtf(1.0f + 0.18f * (float)(active_voices - 1))) : 1.0f;
        float pg_slew = (target_pg < s->poly_gain_smooth) ? 0.008f : 0.0015f;
        s->poly_gain_smooth += pg_slew * (target_pg - s->poly_gain_smooth);
        voice_sum_l *= s->poly_gain_smooth;
        voice_sum_r *= s->poly_gain_smooth;

        /* Execute Stereo Master, Citadel Expansion Modules & Studio Acoustics FX Graph */
        float mbus[GF_PORT_COUNT];
        memset(mbus, 0, sizeof(mbus));
        memcpy(mbus, voice_port_sums, sizeof(voice_port_sums));
        mbus[GF_PORT_VOICE_OUT_L] = voice_sum_l;
        mbus[GF_PORT_VOICE_OUT_R] = voice_sum_r;
        mbus[GF_PORT_XYZ_X_OUT] = s->xy_x;
        mbus[GF_PORT_XYZ_Y_OUT] = s->xy_y;
        mbus[GF_PORT_XYZ_Z_OUT] = s->xy_z;
        for (int m = 0; m < GF_NUM_MACROS; ++m) mbus[GF_PORT_MACRO_1_OUT + m] = s->macros[m];
        mbus[GF_PORT_WC_UNCERT_OUT]    = ext_wc_uncert;
        mbus[GF_PORT_DRUMS_TRIG_OUT]   = ext_drm_trig;
        mbus[GF_PORT_CHAOS_CV_OUT]     = ext_chaos_cv;
        mbus[GF_PORT_TURING_PITCH_CV]  = ext_tur_pitch;
        mbus[GF_PORT_TURING_GATE_OUT]  = ext_tur_gate;
        mbus[GF_PORT_TURING_LOGIC_OUT] = ext_tur_logic;
        mbus[GF_PORT_MATHS_OUT1]       = ext_maths_1;
        mbus[GF_PORT_MATHS_OUT2]       = ext_maths_2;
        mbus[GF_PORT_MATHS_EOR_OUT]    = ext_maths_eor;

        /* Step Expansion Voice/Generator Engines (Modal, West Coast, Vocal, Harp, Drums, Chaos) */
        float ext_gen_l = 0.0f, ext_gen_r = 0.0f;
        if (s->ext_dsp) {
            GFExtDspState *ex = s->ext_dsp;
            gf_patch_plan_route_module(plan, GF_MOD_NODE_MODAL, mbus, s->master_feedback_bus, tel->cable_levels);
            gf_patch_plan_route_module(plan, GF_MOD_NODE_WESTCOAST, mbus, s->master_feedback_bus, tel->cable_levels);
            gf_patch_plan_route_module(plan, GF_MOD_NODE_VOCAL, mbus, s->master_feedback_bus, tel->cable_levels);

            float mod_l = 0.0f, mod_r = 0.0f;
            float mod_in = gf_patch_plan_port_connected(plan, GF_PORT_MODAL_IN)
                         ? mbus[GF_PORT_MODAL_IN]
                         : (ex->modal_p.exciter == 3 ? 0.5f * (voice_sum_l + voice_sum_r) : 0.0f);
            gf_modal_step(&ex->modal, &ex->modal_p, mod_in, mbus[GF_PORT_MODAL_PITCH_CV] + global_bend_oct,
                          &mod_l, &mod_r, s->sample_rate);
            mbus[GF_PORT_MODAL_OUT] = 0.5f * (mod_l + mod_r);
            ext_gen_l += mod_l * ex->modal_p.mix * 0.62f;
            ext_gen_r += mod_r * ex->modal_p.mix * 0.62f;

            float wc_l = 0.0f, wc_r = 0.0f, wc_u = 0.0f;
            gf_westcoast_step(&ex->wc, &ex->wc_p, mbus[GF_PORT_WC_TRIG_IN], mbus[GF_PORT_WC_PITCH_CV] + global_bend_oct,
                              &wc_l, &wc_r, &wc_u, s->sample_rate);
            mbus[GF_PORT_WC_OUT] = 0.5f * (wc_l + wc_r);
            mbus[GF_PORT_WC_UNCERT_OUT] = wc_u;
            ext_gen_l += wc_l * ex->wc_p.mix * 0.60f;
            ext_gen_r += wc_r * ex->wc_p.mix * 0.60f;

            float voc_l = 0.0f, voc_r = 0.0f;
            gf_vocal_step(&ex->vocal, &ex->vocal_p, mbus[GF_PORT_VOCAL_PITCH_CV] + global_bend_oct,
                          &voc_l, &voc_r, s->sample_rate);
            mbus[GF_PORT_VOCAL_OUT] = 0.5f * (voc_l + voc_r);
            ext_gen_l += voc_l * ex->vocal_p.mix * 0.58f;
            ext_gen_r += voc_r * ex->vocal_p.mix * 0.58f;

            float hrp_l = 0.0f, hrp_r = 0.0f;
            gf_harp_step(&ex->harp, &ex->harp_p, &hrp_l, &hrp_r, s->sample_rate);
            mbus[GF_PORT_HARP_OUT] = 0.5f * (hrp_l + hrp_r);
            ext_gen_l += hrp_l * ex->harp_p.mix * 0.62f;
            ext_gen_r += hrp_r * ex->harp_p.mix * 0.62f;

            mbus[GF_PORT_DRUMS_OUT] = 0.5f * (ext_drm_l + ext_drm_r);
            ext_gen_l += ext_drm_l * ex->drums_p.mix * 0.65f;
            ext_gen_r += ext_drm_r * ex->drums_p.mix * 0.65f;

            mbus[GF_PORT_CHAOS_AUDIO_OUT] = ext_chaos_aud;
            ext_gen_l += ext_chaos_aud * ex->chaos_p.audio_mix * 0.36f;
            ext_gen_r += ext_chaos_aud * ex->chaos_p.audio_mix * 0.36f;
        }

        bool dj_freeze = false;
        float rev_wet_add = 0.0f, rev_dec_add = 0.0f, mtap_fb_add = 0.0f;
        gf_dj_master_fx_mods(s->dj_master, &s->dj_params, &dj_freeze, &rev_wet_add, &rev_dec_add, &mtap_fb_add);

        float st_l = voice_sum_l + ext_gen_l;
        float st_r = voice_sum_r + ext_gen_r;

        for (int step = 0; step < plan->master_exec_count; ++step) {
            GFModuleId mod = plan->master_exec_order[step];

            gf_patch_plan_route_module(plan, mod, mbus, s->master_feedback_bus, tel->cable_levels);

            if (mod == GF_MOD_NODE_MFLT) {
                if (gf_patch_plan_port_connected(plan, GF_PORT_MFLT_IN)) {
                    float in_delta = mbus[GF_PORT_MFLT_IN] - 0.5f * (voice_sum_l + voice_sum_r);
                    st_l = gf_filter_step(&s->master_flt_l, &eff.master_filter, voice_sum_l + ext_gen_l + in_delta,
                                          mbus[GF_PORT_MFLT_CUTOFF_CV] * 2.0f, mbus[GF_PORT_MFLT_RES_CV], 0.0f, s->sample_rate);
                    st_r = gf_filter_step(&s->master_flt_r, &eff.master_filter, voice_sum_r + ext_gen_r + in_delta,
                                          mbus[GF_PORT_MFLT_CUTOFF_CV] * 2.0f, mbus[GF_PORT_MFLT_RES_CV], 0.0f, s->sample_rate);
                    st_l = gf_waveshaper_process(&eff.master_shaper, st_l, 0.0f);
                    st_r = gf_waveshaper_process(&eff.master_shaper, st_r, 0.0f);
                }
                mbus[GF_PORT_MFLT_OUT] = 0.5f * (st_l + st_r);
            } else if (mod == GF_MOD_NODE_PIPE) {
                if (gf_patch_plan_port_connected(plan, GF_PORT_PIPE_IN)) {
                    float nl = 0.0f, nr = 0.0f;
                    gf_pipe_process(&s->pipe, &eff.pipe, st_l, st_r, mbus[GF_PORT_PIPE_FREQ_CV], &nl, &nr, s->sample_rate);
                    st_l = nl; st_r = nr;
                }
                mbus[GF_PORT_PIPE_OUT] = 0.5f * (st_l + st_r);
            } else if (mod == GF_MOD_NODE_MCOMB) {
                if (gf_patch_plan_port_connected(plan, GF_PORT_MCOMB_IN)) {
                    float nl = 0.0f, nr = 0.0f;
                    gf_multicomb_process(&s->multicomb, &eff.multicomb, st_l, st_r, mbus[GF_PORT_MCOMB_TUNE_CV], &nl, &nr, s->sample_rate);
                    st_l = nl; st_r = nr;
                }
                mbus[GF_PORT_MCOMB_OUT] = 0.5f * (st_l + st_r);
            } else if (mod == GF_MOD_NODE_MTAP) {
                if (gf_patch_plan_port_connected(plan, GF_PORT_MTAP_IN)) {
                    GFMultiTapParams mp = eff.multitap;
                    mp.feedback = gf_clampf(mp.feedback + mtap_fb_add, 0.0f, 0.88f);
                    if (mtap_fb_add > 0.01f && mp.wet_mix < 0.25f) mp.wet_mix = gf_clampf(mp.wet_mix + mtap_fb_add, 0.0f, 0.7f);
                    float nl = 0.0f, nr = 0.0f;
                    gf_multitap_process(&s->multitap, &mp, st_l, st_r, mbus[GF_PORT_MTAP_TIME_CV], &nl, &nr, s->sample_rate);
                    st_l = nl; st_r = nr;
                }
                mbus[GF_PORT_MTAP_OUT] = 0.5f * (st_l + st_r);
            } else if (mod == GF_MOD_NODE_AETHER) {
                if (gf_patch_plan_port_connected(plan, GF_PORT_AETHER_IN)) {
                    float nl = 0.0f, nr = 0.0f;
                    gf_aether_process(&s->aether, &eff.aether, st_l, st_r,
                                      mbus[GF_PORT_AETHER_PITCH_CV], mbus[GF_PORT_AETHER_MIX_CV],
                                      &nl, &nr, s->sample_rate);
                    st_l = nl; st_r = nr;
                }
                mbus[GF_PORT_AETHER_OUT] = 0.5f * (st_l + st_r);

                /* Expansion Master FX: 16-Band Spectral Freeze + Analog Tape/BBD/Crush/Micro-Looper */
                if (s->ext_dsp) {
                    GFExtDspState *ex = s->ext_dsp;
                    gf_patch_plan_route_module(plan, GF_MOD_NODE_SPECTRAL, mbus, s->master_feedback_bus, tel->cable_levels);
                    gf_patch_plan_route_module(plan, GF_MOD_NODE_TAPE, mbus, s->master_feedback_bus, tel->cable_levels);
                    float sp_in_l = st_l + mbus[GF_PORT_SPECTRAL_IN] * 0.45f;
                    float sp_in_r = st_r + mbus[GF_PORT_SPECTRAL_IN] * 0.45f;
                    float nl = 0.0f, nr = 0.0f;
                    gf_spectral_process(&ex->spectral, &ex->spectral_p, sp_in_l, sp_in_r, &nl, &nr, s->sample_rate);
                    st_l = nl; st_r = nr;
                    mbus[GF_PORT_SPECTRAL_OUT] = 0.5f * (st_l + st_r);

                    float tp_in_l = st_l + mbus[GF_PORT_TAPE_IN] * 0.45f;
                    float tp_in_r = st_r + mbus[GF_PORT_TAPE_IN] * 0.45f;
                    gf_tape_process(&ex->tape, &ex->tape_p, tp_in_l, tp_in_r, &nl, &nr, s->sample_rate);
                    st_l = nl; st_r = nr;
                    mbus[GF_PORT_TAPE_OUT] = 0.5f * (st_l + st_r);
                }
            } else if (mod == GF_MOD_NODE_REVERB) {
                if (gf_patch_plan_port_connected(plan, GF_PORT_REVERB_IN)) {
                    GFSpaceReverbParams rp = eff.reverb;
                    rp.wet_mix = gf_clampf(rp.wet_mix + rev_wet_add, 0.0f, 1.0f);
                    rp.decay = gf_clampf(rp.decay + rev_dec_add, 0.20f, 0.994f);
                    float nl = 0.0f, nr = 0.0f;
                    gf_reverb_process(&s->reverb, &rp, st_l, st_r,
                                      mbus[GF_PORT_REVERB_DECAY_CV],
                                      (mbus[GF_PORT_REVERB_FREEZE_GATE] > 0.5f) || dj_freeze,
                                      &nl, &nr, s->sample_rate);
                    st_l = nl; st_r = nr;
                }
                mbus[GF_PORT_REVERB_OUT] = 0.5f * (st_l + st_r);
            }
        }

        /* Add outgoing preset FX spillover tail cleanly before master bus gate */
        float sp_l = 0.0f, sp_r = 0.0f;
        step_spillover_sample(s, &sp_l, &sp_r, &spill_peak);
        st_l += sp_l;
        st_r += sp_r;

        /* Master output combines stereo chain (when Reverb->Master is patched) plus any direct Master cables! */
        float direct_l = mbus[GF_PORT_MASTER_IN_L] - (gf_patch_plan_port_connected(plan, GF_PORT_REVERB_IN) ? mbus[GF_PORT_REVERB_OUT] : 0.0f);
        float direct_r = mbus[GF_PORT_MASTER_IN_R] - (gf_patch_plan_port_connected(plan, GF_PORT_REVERB_IN) ? mbus[GF_PORT_REVERB_OUT] : 0.0f);
        bool master_l_conn = gf_patch_plan_port_connected(plan, GF_PORT_MASTER_IN_L);
        bool master_r_conn = gf_patch_plan_port_connected(plan, GF_PORT_MASTER_IN_R);
        float final_l = 0.0f, final_r = 0.0f;
        if (master_l_conn) {
            final_l = (gf_patch_plan_port_connected(plan, GF_PORT_REVERB_IN) ? st_l : sp_l) + direct_l;
        }
        if (master_r_conn) {
            final_r = (gf_patch_plan_port_connected(plan, GF_PORT_REVERB_IN) ? st_r : sp_r) + direct_r;
        }
        if ((master_l_conn || master_r_conn) && s->ext_dsp) {
            gf_spatial_link_process(&s->ext_dsp->spatial, &s->ext_dsp->spatial_p,
                                    final_l, final_r, &final_l, &final_r, s->sample_rate);
        }
        mbus[GF_PORT_FEEDBACK_OUT] = 0.5f * (final_l + final_r);
        gf_patch_plan_commit_feedback_plan(plan, mbus, s->master_feedback_bus);

        float ol = final_l * eff.master_gain;
        float or_ = final_r * eff.master_gain;
        if (s->dj_master) {
            gf_dj_master_process_sample(s->dj_master, &s->dj_params, s->clock.bpm, ol, or_, &ol, &or_);
            if (!master_l_conn && !master_r_conn && !s->dj_params.dj_stutter) {
                ol = 0.0f;
                or_ = 0.0f;
            }
        } else {
            ol = gf_fast_tanhf(ol);
            or_ = gf_fast_tanhf(or_);
        }
        gf_wav_rec_capture_sample(&s->wav_rec, ol, or_);
        out_lr[f * 2 + 0] = ol;
        out_lr[f * 2 + 1] = or_;

        sum_sq_l += ol * ol;
        sum_sq_r += or_ * or_;
        float a = fabsf(ol) > fabsf(or_) ? fabsf(ol) : fabsf(or_);
        if (a > peak) peak = a;

        int scope_i = (f * GF_TELEMETRY_SCOPE) / frames;
        if (scope_i >= 0 && scope_i < GF_TELEMETRY_SCOPE) {
            tel->scope[scope_i] = 0.5f * (ol + or_);
        }
    }

    if (s->spillover && s->spillover->active && (s->spillover->samples_left == 0u || spill_peak < 1e-4f)) {
        s->spillover->active = false;
    }

    tel->rms_l = sqrtf(sum_sq_l / (float)frames);
    tel->rms_r = sqrtf(sum_sq_r / (float)frames);
    tel->peak = peak;
    tel->seq_step = s->sequencer.current_step;
    tel->spillover_active = (s->spillover && s->spillover->active);
    gf_clock_get_info(&s->clock, &tel->bpm, &tel->beat_phase, &tel->bar_beat, &tel->bar_index);
    if (s->dj_master) gf_dj_master_update_meters(s->dj_master, &tel->master_meters);

    int active_cnt = 0;
    for (int vi = 0; vi < GF_MAX_VOICES; ++vi) {
        if (s->voices[vi].active) {
            active_cnt++;
            tel->voice_levels[vi] = s->voices[vi].env[0].value * s->voices[vi].velocity;
        }
    }
    tel->active_voices = active_cnt;

    int seg = GF_TELEMETRY_SCOPE / GF_TELEMETRY_BANDS;
    for (int b = 0; b < GF_TELEMETRY_BANDS; ++b) {
        float acc = 0.0f;
        for (int k = 0; k < seg; ++k) {
            float s0 = tel->scope[b * seg + k];
            float prev = (k > 0) ? tel->scope[b * seg + k - 1] : 0.0f;
            acc += (b < 4) ? fabsf(s0) : fabsf(s0 - prev);
        }
        tel->bands[b] = gf_clampf((acc / (float)seg) * 3.5f, 0.0f, 1.0f);
    }

    atomic_store_explicit(&s->telemetry_idx, write_tel, memory_order_release);
}

void gf_synth_get_telemetry(const GFSynth *s, GFAudioTelemetry *out) {
    if (!s || !out) return;
    int idx = atomic_load_explicit(&s->telemetry_idx, memory_order_acquire);
    *out = s->telemetry_buf[idx];
}
