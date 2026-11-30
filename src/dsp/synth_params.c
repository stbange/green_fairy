#include "dsp/synth_internal.h"
#include "dsp/ext_fx.h"
#include "dsp/morph_bank.h"

#include "assets/loaders.h"
#include "core/math3d.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void gf_synth_clear_param_mirrors(GFSynth *s) {
    if (!s) return;
    memset(s->param_mirror_dirty, 0, sizeof(s->param_mirror_dirty));
}

void gf_synth_mirror_param(GFSynth *s, GFParamId id, float val) {
    if (!s || id < 0 || id >= GF_P_COUNT) return;
    if (id == GF_P_CLOCK_BPM || id == GF_P_SEQ_BPM) {
        float b = gf_clampf(val, 30.0f, 240.0f);
        s->param_mirror[GF_P_CLOCK_BPM] = b;
        s->param_mirror[GF_P_SEQ_BPM] = b;
        s->param_mirror_dirty[GF_P_CLOCK_BPM] = 1;
        s->param_mirror_dirty[GF_P_SEQ_BPM] = 1;
        return;
    }
    s->param_mirror[id] = val;
    s->param_mirror_dirty[id] = 1;
}

static bool apply_snapshot_param(GFPatchSnapshot *p, GFParamId id, float val) {
    if (id >= GF_P_CH_BASE && id < GF_P_CH_BASE + GF_NUM_CHANNELS * GF_P_CH_STRIDE) {
        int rel = id - GF_P_CH_BASE;
        GFChannelPatch *c = &p->ch[rel / GF_P_CH_STRIDE];
        switch (rel % GF_P_CH_STRIDE) {
            case 0:  c->osc.mode = (GFOscMode)gf_clampf(val, 0.0f, 9.0f); break;
            case 1:  c->osc.level = gf_clampf(val, 0.0f, 1.0f); break;
            case 2:  c->osc.pan = gf_clampf(val, -1.0f, 1.0f); break;
            case 3:  c->osc.detune_semi = gf_clampf(val, -36.0f, 36.0f); break;
            case 4:  c->osc.fine_cents = gf_clampf(val, -100.0f, 100.0f); break;
            case 5:  c->osc.morph = gf_clampf(val, 0.0f, 1.0f); break;
            case 6:  c->osc.mod_ratio = gf_clampf(val, 0.125f, 16.0f); break;
            case 7:  c->osc.fm_index = gf_clampf(val, 0.0f, 12.0f); break;
            case 8:  c->osc.fm_feedback = gf_clampf(val, 0.0f, 0.95f); break;
            case 9:  c->osc.fractal_depth = gf_clampf(val, 0.0f, 1.0f); break;
            case 10: c->osc.fractal_ratio = gf_clampf(val, 1.5f, 4.0f); break;
            case 11: c->osc.shift_hz = gf_clampf(val, -2000.0f, 2000.0f); break;
            case 12: c->osc.grain_size = gf_clampf(val, 0.012f, 0.35f); break;
            case 13: c->osc.grain_density = gf_clampf(val, 2.0f, 60.0f); break;
            case 14: c->osc.grain_pos = gf_clampf(val, 0.0f, 1.0f); break;
            case 15: c->osc.grain_spray = gf_clampf(val, 0.0f, 0.5f); break;
            case 16: c->osc.grain_reverse = gf_clampf(val, 0.0f, 1.0f); break;
            case 17: c->osc.unison_voices = (int)gf_clampf(val, 1.0f, 8.0f); break;
            case 18: c->osc.unison_detune = gf_clampf(val, 0.0f, 1.0f); break;
            case 19: c->osc.unison_spread = gf_clampf(val, 0.0f, 1.0f); break;
            case 20: c->osc.sample_index = (int)gf_clampf(val, 0.0f, (float)(GF_NUM_SAMPLES - 1)); break;
            case 21: c->filter.mode = (GFFilterMode)gf_clampf(val, 0.0f, 13.0f); break;
            case 22: c->filter.cutoff_hz = gf_clampf(val, 20.0f, 18000.0f); break;
            case 23: c->filter.resonance = gf_clampf(val, 0.0f, 0.97f); break;
        }
        return true;
    }
    if (id >= GF_P_CH_EXT_BASE && id < GF_P_CH_EXT_BASE + GF_NUM_CHANNELS * GF_P_CH_EXT_STRIDE) {
        int rel = id - GF_P_CH_EXT_BASE;
        GFChannelPatch *c = &p->ch[rel / GF_P_CH_EXT_STRIDE];
        switch (rel % GF_P_CH_EXT_STRIDE) {
            case 0: c->filter.morph = gf_clampf(val, 0.0f, 1.0f); break;
            case 1: c->shaper.mode = (GFShaperMode)gf_clampf(val, 0.0f, 5.0f); break;
            case 2: c->shaper.drive = gf_clampf(val, 1.0f, 20.0f); if (val > 1.05f && c->shaper.mix <= 0.0f) c->shaper.mix = 0.5f; break;
            case 3: c->shaper.mix = gf_clampf(val, 0.0f, 1.0f); break;
        }
        return true;
    }
    if (id >= GF_P_LFO_BASE && id < GF_P_LFO_BASE + GF_NUM_LFOS * GF_P_LFO_STRIDE) {
        int rel = id - GF_P_LFO_BASE;
        GFLfoParams *l = &p->lfo[rel / GF_P_LFO_STRIDE];
        switch (rel % GF_P_LFO_STRIDE) {
            case 0: l->wave = (GFLfoWave)gf_clampf(val, 0.0f, 4.0f); break;
            case 1: l->target = (GFModTarget)gf_clampf(val, 0.0f, 5.0f); break;
            case 2: l->rate_hz = gf_clampf(val, 0.01f, 40.0f); break;
            case 3: l->depth = gf_clampf(val, 0.0f, 4.0f); break;
        }
        return true;
    }
    switch (id) {
        case GF_P_MASTER_GAIN:          p->master_gain = gf_clampf(val, 0.0f, 1.5f); return true;
        case GF_P_MASTER_FILTER_MODE:   p->master_filter.mode = (GFFilterMode)gf_clampf(val, 0.0f, 13.0f); return true;
        case GF_P_MASTER_FILTER_CUTOFF: p->master_filter.cutoff_hz = gf_clampf(val, 20.0f, 18000.0f); return true;
        case GF_P_MASTER_FILTER_RES:    p->master_filter.resonance = gf_clampf(val, 0.0f, 0.97f); return true;
        case GF_P_MASTER_FILTER_MORPH:  p->master_filter.morph = gf_clampf(val, 0.0f, 1.0f); return true;
        case GF_P_MASTER_SHAPER_MODE:   p->master_shaper.mode = (GFShaperMode)gf_clampf(val, 0.0f, 5.0f); return true;
        case GF_P_MASTER_SHAPER_DRIVE:  p->master_shaper.drive = gf_clampf(val, 1.0f, 20.0f); return true;
        case GF_P_MASTER_SHAPER_MIX:    p->master_shaper.mix = gf_clampf(val, 0.0f, 1.0f); return true;
        case GF_P_PIPE_FREQ:            p->pipe.freq_hz = gf_clampf(val, 25.0f, 2500.0f); return true;
        case GF_P_PIPE_FEEDBACK:        p->pipe.feedback = gf_clampf(val, 0.0f, 0.985f); return true;
        case GF_P_PIPE_DAMPING:         p->pipe.damping = gf_clampf(val, 0.02f, 0.92f); return true;
        case GF_P_PIPE_PICKUP:          p->pipe.pickup_pos = gf_clampf(val, 0.1f, 0.9f); return true;
        case GF_P_PIPE_MIX:             p->pipe.wet_mix = gf_clampf(val, 0.0f, 1.0f); return true;
        case GF_P_MCOMB_FREQ:           p->multicomb.base_hz = gf_clampf(val, 35.0f, 1600.0f); return true;
        case GF_P_MCOMB_CHORD:          p->multicomb.chord_type = (int)gf_clampf(val, 0.0f, 5.0f); return true;
        case GF_P_MCOMB_FEEDBACK:       p->multicomb.feedback = gf_clampf(val, 0.0f, 0.975f); return true;
        case GF_P_MCOMB_DAMPING:        p->multicomb.damping = gf_clampf(val, 0.05f, 0.90f); return true;
        case GF_P_MCOMB_MIX:            p->multicomb.wet_mix = gf_clampf(val, 0.0f, 1.0f); return true;
        case GF_P_MTAP_TIME:            p->multitap.base_time_sec = gf_clampf(val, 0.04f, 1.2f); return true;
        case GF_P_MTAP_FEEDBACK:        p->multitap.feedback = gf_clampf(val, 0.0f, 0.88f); return true;
        case GF_P_MTAP_SPREAD:          p->multitap.spread = gf_clampf(val, 0.0f, 1.0f); return true;
        case GF_P_MTAP_MIX:             p->multitap.wet_mix = gf_clampf(val, 0.0f, 1.0f); return true;
        case GF_P_AETHER_TIME:          p->aether.time_sec = gf_clampf(val, 0.02f, 1.2f); return true;
        case GF_P_AETHER_FEEDBACK:      p->aether.feedback = gf_clampf(val, 0.0f, 0.92f); return true;
        case GF_P_AETHER_MOD:           p->aether.mod_depth = gf_clampf(val, 0.0f, 1.0f); return true;
        case GF_P_AETHER_DAMPING:       p->aether.damping = gf_clampf(val, 0.0f, 0.95f); return true;
        case GF_P_AETHER_MIX:           p->aether.wet_mix = gf_clampf(val, 0.0f, 1.0f); return true;
        case GF_P_AETHER_PITCH:         p->aether.pitch_semi = gf_clampf(val, -12.0f, 24.0f); return true;
        case GF_P_AETHER_REVERSE:       p->aether.reverse_prob = gf_clampf(val, 0.0f, 1.0f); return true;
        case GF_P_REVERB_DECAY:         p->reverb.decay = gf_clampf(val, 0.20f, 0.994f); return true;
        case GF_P_REVERB_DAMPING:       p->reverb.damping = gf_clampf(val, 0.05f, 0.90f); return true;
        case GF_P_REVERB_SHIMMER:       p->reverb.shimmer = gf_clampf(val, 0.0f, 0.65f); return true;
        case GF_P_REVERB_SIZE:          p->reverb.size = gf_clampf(val, 0.35f, 1.55f); return true;
        case GF_P_REVERB_MIX:           p->reverb.wet_mix = gf_clampf(val, 0.0f, 1.0f); return true;
        case GF_P_REVERB_FREEZE:        p->reverb.freeze = (val >= 0.5f); return true;
        default: return false;
    }
}

void gf_synth_capture_ui_snapshot(const GFSynth *s, GFPatchSnapshot *out) {
    if (!s || !out) return;
    *out = s->base_patch;
    for (int id = 0; id < GF_P_COUNT; ++id) {
        if (s->param_mirror_dirty[id]) {
            apply_snapshot_param(out, (GFParamId)id, s->param_mirror[id]);
        }
    }
}

void gf_synth_apply_param_internal(GFSynth *s, GFParamId id, float val) {
    if (id >= 0 && id < GF_P_COUNT) {
        s->param_mirror_dirty[id] = 0;
    }
    if (apply_snapshot_param(&s->base_patch, id, val)) {
        return;
    }

    if (id >= GF_P_ENV_BASE && id < GF_P_ENV_BASE + GF_NUM_ENVS * GF_P_ENV_STRIDE) {
        int rel = id - GF_P_ENV_BASE;
        GFEnvDef *e = &s->env_defs[rel / GF_P_ENV_STRIDE];
        switch (rel % GF_P_ENV_STRIDE) {
            case 0: e->mode = (GFEnvMode)gf_clampf(val, 0.0f, 4.0f); break;
            case 1: e->time_scale = gf_clampf(val, 0.1f, 8.0f); break;
            case 2: e->lfo_rate_hz = gf_clampf(val, 0.1f, 30.0f); break;
            case 3: e->lfo_depth = gf_clampf(val, 0.0f, 0.8f); break;
        }
        return;
    }

    if (id >= GF_P_MACRO_BASE && id < GF_P_MACRO_BASE + GF_NUM_MACROS) {
        s->macros[id - GF_P_MACRO_BASE] = gf_clampf(val, 0.0f, 1.0f);
        return;
    }

    if (id >= GF_P_EXT_BASE && id < GF_P_EXT_BASE + GF_P_EXT_COUNT) {
        gf_ext_dsp_set_param(s->ext_dsp, id - GF_P_EXT_BASE, val);
        return;
    }

    switch (id) {
        case GF_P_XY_X:                 s->xy_x = gf_clampf(val, 0.0f, 1.0f); break;
        case GF_P_XY_Y:                 s->xy_y = gf_clampf(val, 0.0f, 1.0f); break;
        case GF_P_XY_Z:                 s->xy_z = gf_clampf(val, 0.0f, 1.0f); break;
        case GF_P_XY_ENABLED:           s->xy_enabled = (val >= 0.5f); break;
        case GF_P_TUNING_SCALE:         s->tuning_scale = (GFTuningScale)gf_clampf(val, 0.0f, 7.0f); break;
        case GF_P_TUNING_A4:            s->tuning_a4_hz = gf_clampf(val, 380.0f, 480.0f); break;
        case GF_P_VOICE_GLIDE:          s->voice_glide = gf_clampf(val, 0.0f, 0.999f); break;
        case GF_P_DRONE_LATCH: {
            bool next = (val >= 0.5f);
            if (s->drone_latch && !next) {
                for (int i = 0; i < GF_MAX_VOICES; ++i) {
                    if (s->voices[i].active && s->voices[i].latched) {
                        s->voices[i].latched = false;
                        s->voices[i].gate = false;
                        for (int e = 0; e < GF_NUM_ENVS; ++e) gf_env_release(&s->voices[i].env[e], &s->env_defs[e]);
                    }
                }
            }
            s->drone_latch = next;
            break;
        }
        case GF_P_SEQ_ENABLED:          s->sequencer.enabled = (val >= 0.5f); break;
        case GF_P_SEQ_BPM:
        case GF_P_CLOCK_BPM: {
            float b = gf_clampf(val, 30.0f, 240.0f);
            s->sequencer.bpm = b;
            gf_clock_set_bpm(&s->clock, b);
            s->param_mirror_dirty[GF_P_CLOCK_BPM] = 0;
            s->param_mirror_dirty[GF_P_SEQ_BPM] = 0;
            break;
        }
        case GF_P_SEQ_STEPS:            s->sequencer.step_count = (int)gf_clampf(val, 1.0f, 16.0f); break;
        case GF_P_SEQ_SWING:            s->sequencer.swing = gf_clampf(val, 0.0f, 0.45f); break;
        case GF_P_SEQ_SLEW:             s->sequencer.slew = gf_clampf(val, 0.0f, 0.99f); break;
        case GF_P_DJ_FILTER:            s->dj_params.dj_filter = gf_clampf(val, -1.0f, 1.0f); break;
        case GF_P_DJ_FILTER_RES:        s->dj_params.dj_filter_res = gf_clampf(val, 0.0f, 0.90f); break;
        case GF_P_DJ_FREEZE:            s->dj_params.dj_freeze = (val >= 0.5f); break;
        case GF_P_DJ_STUTTER:           s->dj_params.dj_stutter = (val >= 0.5f); break;
        case GF_P_DJ_STUTTER_DIV:       s->dj_params.dj_stutter_div = (int)gf_clampf(val, 0.0f, 3.0f); break;
        case GF_P_DJ_WASHOUT:           s->dj_params.dj_washout = (val >= 0.5f); break;
        case GF_P_MIDI_SUSTAIN: {
            bool next = (val >= 0.5f);
            if (s->sustain_pedal && !next) {
                for (int i = 0; i < GF_MAX_VOICES; ++i) {
                    if (s->voices[i].active && s->voices[i].sustained && !s->voices[i].latched) {
                        s->voices[i].sustained = false;
                        s->voices[i].gate = false;
                        for (int e = 0; e < GF_NUM_ENVS; ++e) gf_env_release(&s->voices[i].env[e], &s->env_defs[e]);
                        if (s->ext_dsp) gf_ext_dsp_note_off_note(s->ext_dsp, s->voices[i].midi_note);
                    }
                }
            }
            s->sustain_pedal = next;
            break;
        }
        case GF_P_MIDI_PITCH_BEND:      s->pitch_bend = gf_clampf(val, -1.0f, 1.0f); break;
        case GF_P_MIDI_BEND_RANGE:      s->pitch_bend_range = gf_clampf(val, 1.0f, 24.0f); break;
        case GF_P_MIDI_AFTERTOUCH:      s->channel_aftertouch = gf_clampf(val, 0.0f, 1.0f); break;
        case GF_P_MIDI_MPE_ENABLED:     s->mpe_enabled = (val >= 0.5f); break;
        case GF_P_MIDI_MPE_BEND_RANGE:  s->mpe_bend_range = gf_clampf(val, 1.0f, 96.0f); break;
        case GF_P_FX_SPILLOVER:         s->spillover_enabled = (val >= 0.5f); break;
        case GF_P_MASTER_HPF_HZ:        s->dj_params.hpf_hz = gf_clampf(val, 20.0f, 250.0f); break;
        case GF_P_MASTER_TILT_DB:       s->dj_params.tilt_db = gf_clampf(val, -6.0f, 6.0f); break;
        case GF_P_MASTER_LIMITER_ON:    s->dj_params.limiter_on = (val >= 0.5f); break;
        case GF_P_MASTER_LIMITER_CEIL:  s->dj_params.limiter_ceil_db = gf_clampf(val, -6.0f, 0.0f); break;
        case GF_P_MASTER_LIMITER_DRIVE: s->dj_params.limiter_drive_db = gf_clampf(val, 0.0f, 12.0f); break;
        case GF_P_MORPH_AB:             if (s->morph_bank) s->morph_bank->ab_morph = gf_clampf(val, 0.0f, 1.0f); break;
        case GF_P_MORPH_AB_ENABLED:     if (s->morph_bank) s->morph_bank->ab_enabled = (val >= 0.5f); break;
        case GF_P_MORPH_SCENE_TIME:     if (s->morph_bank) s->morph_bank->scene_glide_sec = gf_clampf(val, 0.02f, 4.0f); break;
        default: break;
    }
}

float gf_synth_get_param(const GFSynth *s, GFParamId id) {
    if (!s || id < 0 || id >= GF_P_COUNT) return 0.0f;
    if (s->param_mirror_dirty[id]) {
        return s->param_mirror[id];
    }
    if (id >= GF_P_EXT_BASE && id < GF_P_EXT_BASE + GF_P_EXT_COUNT) {
        return gf_ext_dsp_get_param(s->ext_dsp, id - GF_P_EXT_BASE);
    }
    const GFPatchSnapshot *p = &s->base_patch;

    if (id >= GF_P_CH_BASE && id < GF_P_CH_BASE + GF_NUM_CHANNELS * GF_P_CH_STRIDE) {
        int rel = id - GF_P_CH_BASE;
        const GFChannelPatch *c = &p->ch[rel / GF_P_CH_STRIDE];
        switch (rel % GF_P_CH_STRIDE) {
            case 0:  return (float)c->osc.mode;
            case 1:  return c->osc.level;
            case 2:  return c->osc.pan;
            case 3:  return c->osc.detune_semi;
            case 4:  return c->osc.fine_cents;
            case 5:  return c->osc.morph;
            case 6:  return c->osc.mod_ratio;
            case 7:  return c->osc.fm_index;
            case 8:  return c->osc.fm_feedback;
            case 9:  return c->osc.fractal_depth;
            case 10: return c->osc.fractal_ratio;
            case 11: return c->osc.shift_hz;
            case 12: return c->osc.grain_size;
            case 13: return c->osc.grain_density;
            case 14: return c->osc.grain_pos;
            case 15: return c->osc.grain_spray;
            case 16: return c->osc.grain_reverse;
            case 17: return (float)c->osc.unison_voices;
            case 18: return c->osc.unison_detune;
            case 19: return c->osc.unison_spread;
            case 20: return (float)c->osc.sample_index;
            case 21: return (float)c->filter.mode;
            case 22: return c->filter.cutoff_hz;
            case 23: return c->filter.resonance;
        }
    }
    if (id >= GF_P_CH_EXT_BASE && id < GF_P_CH_EXT_BASE + GF_NUM_CHANNELS * GF_P_CH_EXT_STRIDE) {
        int rel = id - GF_P_CH_EXT_BASE;
        const GFChannelPatch *c = &p->ch[rel / GF_P_CH_EXT_STRIDE];
        switch (rel % GF_P_CH_EXT_STRIDE) {
            case 0: return c->filter.morph;
            case 1: return (float)c->shaper.mode;
            case 2: return c->shaper.drive;
            case 3: return c->shaper.mix;
        }
    }
    if (id >= GF_P_LFO_BASE && id < GF_P_LFO_BASE + GF_NUM_LFOS * GF_P_LFO_STRIDE) {
        int rel = id - GF_P_LFO_BASE;
        const GFLfoParams *l = &p->lfo[rel / GF_P_LFO_STRIDE];
        switch (rel % GF_P_LFO_STRIDE) {
            case 0: return (float)l->wave;
            case 1: return (float)l->target;
            case 2: return l->rate_hz;
            case 3: return l->depth;
        }
    }
    if (id >= GF_P_ENV_BASE && id < GF_P_ENV_BASE + GF_NUM_ENVS * GF_P_ENV_STRIDE) {
        int rel = id - GF_P_ENV_BASE;
        const GFEnvDef *e = &s->env_defs[rel / GF_P_ENV_STRIDE];
        switch (rel % GF_P_ENV_STRIDE) {
            case 0: return (float)e->mode;
            case 1: return e->time_scale;
            case 2: return e->lfo_rate_hz;
            case 3: return e->lfo_depth;
        }
    }
    if (id >= GF_P_MACRO_BASE && id < GF_P_MACRO_BASE + GF_NUM_MACROS) {
        return s->macros[id - GF_P_MACRO_BASE];
    }

    switch (id) {
        case GF_P_MASTER_GAIN:          return p->master_gain;
        case GF_P_MASTER_FILTER_MODE:   return (float)p->master_filter.mode;
        case GF_P_MASTER_FILTER_CUTOFF: return p->master_filter.cutoff_hz;
        case GF_P_MASTER_FILTER_RES:    return p->master_filter.resonance;
        case GF_P_MASTER_FILTER_MORPH:  return p->master_filter.morph;
        case GF_P_MASTER_SHAPER_MODE:   return (float)p->master_shaper.mode;
        case GF_P_MASTER_SHAPER_DRIVE:  return p->master_shaper.drive;
        case GF_P_MASTER_SHAPER_MIX:    return p->master_shaper.mix;
        case GF_P_PIPE_FREQ:            return p->pipe.freq_hz;
        case GF_P_PIPE_FEEDBACK:        return p->pipe.feedback;
        case GF_P_PIPE_DAMPING:         return p->pipe.damping;
        case GF_P_PIPE_PICKUP:          return p->pipe.pickup_pos;
        case GF_P_PIPE_MIX:             return p->pipe.wet_mix;
        case GF_P_MCOMB_FREQ:           return p->multicomb.base_hz;
        case GF_P_MCOMB_CHORD:          return (float)p->multicomb.chord_type;
        case GF_P_MCOMB_FEEDBACK:       return p->multicomb.feedback;
        case GF_P_MCOMB_DAMPING:        return p->multicomb.damping;
        case GF_P_MCOMB_MIX:            return p->multicomb.wet_mix;
        case GF_P_MTAP_TIME:            return p->multitap.base_time_sec;
        case GF_P_MTAP_FEEDBACK:        return p->multitap.feedback;
        case GF_P_MTAP_SPREAD:          return p->multitap.spread;
        case GF_P_MTAP_MIX:             return p->multitap.wet_mix;
        case GF_P_AETHER_TIME:          return p->aether.time_sec;
        case GF_P_AETHER_FEEDBACK:      return p->aether.feedback;
        case GF_P_AETHER_MOD:           return p->aether.mod_depth;
        case GF_P_AETHER_DAMPING:       return p->aether.damping;
        case GF_P_AETHER_MIX:           return p->aether.wet_mix;
        case GF_P_AETHER_PITCH:         return p->aether.pitch_semi;
        case GF_P_AETHER_REVERSE:       return p->aether.reverse_prob;
        case GF_P_REVERB_DECAY:         return p->reverb.decay;
        case GF_P_REVERB_DAMPING:       return p->reverb.damping;
        case GF_P_REVERB_SHIMMER:       return p->reverb.shimmer;
        case GF_P_REVERB_SIZE:          return p->reverb.size;
        case GF_P_REVERB_MIX:           return p->reverb.wet_mix;
        case GF_P_REVERB_FREEZE:        return p->reverb.freeze ? 1.0f : 0.0f;
        case GF_P_XY_X:                 return s->xy_x;
        case GF_P_XY_Y:                 return s->xy_y;
        case GF_P_XY_Z:                 return s->xy_z;
        case GF_P_XY_ENABLED:           return s->xy_enabled ? 1.0f : 0.0f;
        case GF_P_TUNING_SCALE:         return (float)s->tuning_scale;
        case GF_P_TUNING_A4:            return s->tuning_a4_hz;
        case GF_P_VOICE_GLIDE:          return s->voice_glide;
        case GF_P_DRONE_LATCH:          return s->drone_latch ? 1.0f : 0.0f;
        case GF_P_SEQ_ENABLED:          return s->sequencer.enabled ? 1.0f : 0.0f;
        case GF_P_SEQ_BPM:              return s->sequencer.bpm;
        case GF_P_SEQ_STEPS:            return (float)s->sequencer.step_count;
        case GF_P_SEQ_SWING:            return s->sequencer.swing;
        case GF_P_SEQ_SLEW:             return s->sequencer.slew;
        case GF_P_DJ_FILTER:            return s->dj_params.dj_filter;
        case GF_P_DJ_FILTER_RES:        return s->dj_params.dj_filter_res;
        case GF_P_DJ_FREEZE:            return s->dj_params.dj_freeze ? 1.0f : 0.0f;
        case GF_P_DJ_STUTTER:           return s->dj_params.dj_stutter ? 1.0f : 0.0f;
        case GF_P_DJ_STUTTER_DIV:       return (float)s->dj_params.dj_stutter_div;
        case GF_P_DJ_WASHOUT:           return s->dj_params.dj_washout ? 1.0f : 0.0f;
        case GF_P_MIDI_SUSTAIN:         return s->sustain_pedal ? 1.0f : 0.0f;
        case GF_P_MIDI_PITCH_BEND:      return s->pitch_bend;
        case GF_P_MIDI_BEND_RANGE:      return s->pitch_bend_range;
        case GF_P_MIDI_AFTERTOUCH:      return s->channel_aftertouch;
        case GF_P_FX_SPILLOVER:         return s->spillover_enabled ? 1.0f : 0.0f;
        case GF_P_MASTER_HPF_HZ:        return s->dj_params.hpf_hz;
        case GF_P_MASTER_TILT_DB:       return s->dj_params.tilt_db;
        case GF_P_MASTER_LIMITER_ON:    return s->dj_params.limiter_on ? 1.0f : 0.0f;
        case GF_P_MASTER_LIMITER_CEIL:  return s->dj_params.limiter_ceil_db;
        case GF_P_MASTER_LIMITER_DRIVE: return s->dj_params.limiter_drive_db;
        case GF_P_CLOCK_BPM:            return s->clock.bpm;
        case GF_P_MIDI_MPE_ENABLED:     return s->mpe_enabled ? 1.0f : 0.0f;
        case GF_P_MIDI_MPE_BEND_RANGE:  return s->mpe_bend_range;
        case GF_P_MORPH_AB:             return s->morph_bank ? s->morph_bank->ab_morph : 0.0f;
        case GF_P_MORPH_AB_ENABLED:     return (s->morph_bank && s->morph_bank->ab_enabled) ? 1.0f : 0.0f;
        case GF_P_MORPH_SCENE_TIME:     return s->morph_bank ? s->morph_bank->scene_glide_sec : 0.35f;
        default:                        return 0.0f;
    }
}

typedef struct ParamNameEntry { GFParamId id; const char *name; } ParamNameEntry;
static const ParamNameEntry g_param_names[] = {
    {GF_P_MASTER_GAIN, "master.gain"},
    {GF_P_MASTER_FILTER_MODE, "master.filter.mode"},
    {GF_P_MASTER_FILTER_CUTOFF, "master.filter.cutoff"},
    {GF_P_MASTER_FILTER_RES, "master.filter.res"},
    {GF_P_MASTER_FILTER_MORPH, "master.filter.morph"},
    {GF_P_MASTER_SHAPER_MODE, "master.shaper.mode"},
    {GF_P_MASTER_SHAPER_DRIVE, "master.shaper.drive"},
    {GF_P_MASTER_SHAPER_MIX, "master.shaper.mix"},
    {GF_P_PIPE_FREQ, "pipe.freq"}, {GF_P_PIPE_FEEDBACK, "pipe.feedback"},
    {GF_P_PIPE_DAMPING, "pipe.damping"}, {GF_P_PIPE_PICKUP, "pipe.pickup"}, {GF_P_PIPE_MIX, "pipe.mix"},
    {GF_P_MCOMB_FREQ, "multicomb.freq"}, {GF_P_MCOMB_CHORD, "multicomb.chord"},
    {GF_P_MCOMB_FEEDBACK, "multicomb.feedback"}, {GF_P_MCOMB_DAMPING, "multicomb.damping"}, {GF_P_MCOMB_MIX, "multicomb.mix"},
    {GF_P_MTAP_TIME, "multitap.time"}, {GF_P_MTAP_FEEDBACK, "multitap.feedback"},
    {GF_P_MTAP_SPREAD, "multitap.spread"}, {GF_P_MTAP_MIX, "multitap.mix"},
    {GF_P_AETHER_TIME, "aether.time"}, {GF_P_AETHER_FEEDBACK, "aether.feedback"},
    {GF_P_AETHER_MOD, "aether.mod"}, {GF_P_AETHER_DAMPING, "aether.damping"},
    {GF_P_AETHER_MIX, "aether.mix"}, {GF_P_AETHER_PITCH, "aether.pitch"}, {GF_P_AETHER_REVERSE, "aether.reverse"},
    {GF_P_REVERB_DECAY, "reverb.decay"}, {GF_P_REVERB_DAMPING, "reverb.damping"},
    {GF_P_REVERB_SHIMMER, "reverb.shimmer"}, {GF_P_REVERB_SIZE, "reverb.size"},
    {GF_P_REVERB_MIX, "reverb.mix"}, {GF_P_REVERB_FREEZE, "reverb.freeze"},
    {GF_P_XY_X, "xy.x"}, {GF_P_XY_Y, "xy.y"}, {GF_P_XY_Z, "xy.z"}, {GF_P_XY_ENABLED, "xy.enabled"},
    {GF_P_TUNING_SCALE, "tuning.scale"}, {GF_P_TUNING_A4, "tuning.a4"},
    {GF_P_VOICE_GLIDE, "voice.glide"}, {GF_P_DRONE_LATCH, "voice.drone_latch"},
    {GF_P_SEQ_ENABLED, "seq.enabled"}, {GF_P_SEQ_BPM, "seq.bpm"},
    {GF_P_SEQ_STEPS, "seq.steps"}, {GF_P_SEQ_SWING, "seq.swing"}, {GF_P_SEQ_SLEW, "seq.slew"},
    {GF_P_DJ_FILTER, "dj.filter"}, {GF_P_DJ_FILTER_RES, "dj.filter_res"},
    {GF_P_DJ_FREEZE, "dj.freeze"}, {GF_P_DJ_STUTTER, "dj.stutter"},
    {GF_P_DJ_STUTTER_DIV, "dj.stutter_div"}, {GF_P_DJ_WASHOUT, "dj.washout"},
    {GF_P_MIDI_SUSTAIN, "midi.sustain"}, {GF_P_MIDI_PITCH_BEND, "midi.pitch_bend"},
    {GF_P_MIDI_BEND_RANGE, "midi.bend_range"}, {GF_P_MIDI_AFTERTOUCH, "midi.aftertouch"},
    {GF_P_MIDI_MPE_ENABLED, "midi.mpe_enabled"}, {GF_P_MIDI_MPE_BEND_RANGE, "midi.mpe_bend_range"},
    {GF_P_FX_SPILLOVER, "fx.spillover"},
    {GF_P_MASTER_HPF_HZ, "master.hpf_hz"}, {GF_P_MASTER_TILT_DB, "master.tilt_db"},
    {GF_P_MASTER_LIMITER_ON, "master.limiter_on"}, {GF_P_MASTER_LIMITER_CEIL, "master.limiter_ceil"},
    {GF_P_MASTER_LIMITER_DRIVE, "master.limiter_drive"}, {GF_P_CLOCK_BPM, "clock.bpm"},
    {GF_P_MORPH_AB, "morph.ab"}, {GF_P_MORPH_AB_ENABLED, "morph.ab_enabled"},
    {GF_P_MORPH_SCENE_TIME, "morph.scene_time"},
};

static const char *g_ch_suffixes[GF_P_CH_STRIDE] = {
    "mode", "level", "pan", "detune", "fine", "morph", "mod_ratio", "fm_index",
    "fm_feedback", "fractal_depth", "fractal_ratio", "shift_hz",
    "grain_size", "grain_density", "grain_pos", "grain_spray", "grain_reverse",
    "unison_voices", "unison_detune", "unison_spread", "sample",
    "filter.mode", "filter.cutoff", "filter.res"
};

static const char *g_ch_ext_suffixes[GF_P_CH_EXT_STRIDE] = {
    "filter.morph", "shaper.mode", "shaper.drive", "shaper.mix"
};

static const char *g_lfo_suffixes[GF_P_LFO_STRIDE] = {"wave", "target", "rate", "depth"};
static const char *g_env_suffixes[GF_P_ENV_STRIDE] = {"mode", "scale", "lfo_rate", "lfo_depth"};

int gf_synth_param_from_name(const char *name) {
    if (!name || name[0] == '\0') return -1;
    for (size_t i = 0; i < sizeof(g_param_names) / sizeof(g_param_names[0]); ++i) {
        if (strcmp(name, g_param_names[i].name) == 0) return (int)g_param_names[i].id;
    }
    if (strncmp(name, "ch", 2) == 0 && name[2] >= '1' && name[2] <= '3' && name[3] == '.') {
        int ch = name[2] - '1';
        const char *suf = name + 4;
        for (int k = 0; k < GF_P_CH_STRIDE; ++k) {
            if (strcmp(suf, g_ch_suffixes[k]) == 0) return GF_P_CH_BASE + ch * GF_P_CH_STRIDE + k;
        }
        for (int k = 0; k < GF_P_CH_EXT_STRIDE; ++k) {
            if (strcmp(suf, g_ch_ext_suffixes[k]) == 0) return GF_P_CH_EXT_BASE + ch * GF_P_CH_EXT_STRIDE + k;
        }
    }
    if (strncmp(name, "lfo", 3) == 0 && name[3] >= '1' && name[3] <= '3' && name[4] == '.') {
        int idx = name[3] - '1';
        const char *suf = name + 5;
        for (int k = 0; k < GF_P_LFO_STRIDE; ++k) {
            if (strcmp(suf, g_lfo_suffixes[k]) == 0) return GF_P_LFO_BASE + idx * GF_P_LFO_STRIDE + k;
        }
    }
    if (strncmp(name, "env", 3) == 0) {
        int idx = -1;
        const char *dot = strchr(name + 3, '.');
        if (dot) {
            idx = atoi(name + 3) - 1;
            if (idx >= 0 && idx < GF_NUM_ENVS) {
                for (int k = 0; k < GF_P_ENV_STRIDE; ++k) {
                    if (strcmp(dot + 1, g_env_suffixes[k]) == 0) return GF_P_ENV_BASE + idx * GF_P_ENV_STRIDE + k;
                }
            }
        }
    }
    if (strncmp(name, "macro.", 6) == 0 && name[6] >= '1' && name[6] <= '8' && name[7] == '\0') {
        return GF_P_MACRO_BASE + (name[6] - '1');
    }
    int ext_idx = gf_ext_dsp_param_from_name(name);
    if (ext_idx >= 0) {
        return GF_P_EXT_BASE + ext_idx;
    }
    return -1;
}

const char *gf_synth_param_name(GFParamId id) {
    static char scratch[48];
    if (id >= GF_P_EXT_BASE && id < GF_P_EXT_BASE + GF_P_EXT_COUNT) {
        return gf_ext_dsp_param_name(id - GF_P_EXT_BASE);
    }
    for (size_t i = 0; i < sizeof(g_param_names) / sizeof(g_param_names[0]); ++i) {
        if (g_param_names[i].id == id) return g_param_names[i].name;
    }
    if (id >= GF_P_CH_BASE && id < GF_P_CH_BASE + GF_NUM_CHANNELS * GF_P_CH_STRIDE) {
        int rel = id - GF_P_CH_BASE;
        snprintf(scratch, sizeof(scratch), "ch%d.%s", (rel / GF_P_CH_STRIDE) + 1, g_ch_suffixes[rel % GF_P_CH_STRIDE]);
        return scratch;
    }
    if (id >= GF_P_CH_EXT_BASE && id < GF_P_CH_EXT_BASE + GF_NUM_CHANNELS * GF_P_CH_EXT_STRIDE) {
        int rel = id - GF_P_CH_EXT_BASE;
        snprintf(scratch, sizeof(scratch), "ch%d.%s", (rel / GF_P_CH_EXT_STRIDE) + 1, g_ch_ext_suffixes[rel % GF_P_CH_EXT_STRIDE]);
        return scratch;
    }
    if (id >= GF_P_LFO_BASE && id < GF_P_LFO_BASE + GF_NUM_LFOS * GF_P_LFO_STRIDE) {
        int rel = id - GF_P_LFO_BASE;
        snprintf(scratch, sizeof(scratch), "lfo%d.%s", (rel / GF_P_LFO_STRIDE) + 1, g_lfo_suffixes[rel % GF_P_LFO_STRIDE]);
        return scratch;
    }
    if (id >= GF_P_ENV_BASE && id < GF_P_ENV_BASE + GF_NUM_ENVS * GF_P_ENV_STRIDE) {
        int rel = id - GF_P_ENV_BASE;
        snprintf(scratch, sizeof(scratch), "env%d.%s", (rel / GF_P_ENV_STRIDE) + 1, g_env_suffixes[rel % GF_P_ENV_STRIDE]);
        return scratch;
    }
    if (id >= GF_P_MACRO_BASE && id < GF_P_MACRO_BASE + GF_NUM_MACROS) {
        snprintf(scratch, sizeof(scratch), "macro.%d", (id - GF_P_MACRO_BASE) + 1);
        return scratch;
    }
    return "";
}

bool gf_synth_load_wav_memory(GFSynth *s, int slot, const uint8_t *data, size_t size,
                              const char *name, int auto_assign_ch) {
    if (!s || !data || size < 44 || slot < 0 || slot >= GF_NUM_SAMPLES) return false;
    GFAudioSample decoded;
    if (!gf_load_wav_memory(data, size, &decoded)) return false;
    bool ok = gf_synth_load_sample(s, slot, &decoded);
    gf_audio_sample_free(&decoded);
    if (!ok) return false;
    snprintf(s->sample_names[slot], sizeof(s->sample_names[slot]), "%s",
             (name && name[0]) ? name : "User Sample");
    if (auto_assign_ch >= 0 && auto_assign_ch < GF_NUM_CHANNELS) {
        gf_synth_set_param(s, (GFParamId)(GF_P_CH_BASE + auto_assign_ch * GF_P_CH_STRIDE + 20), (float)slot);
        GFOscMode cur_mode = s->base_patch.ch[auto_assign_ch].osc.mode;
        if (cur_mode != GF_OSC_SAMPLE && cur_mode != GF_OSC_GRANULAR) {
            gf_synth_set_param(s, (GFParamId)(GF_P_CH_BASE + auto_assign_ch * GF_P_CH_STRIDE + 0), (float)GF_OSC_SAMPLE);
        }
    }
    return true;
}

const char *gf_synth_sample_name(const GFSynth *s, int slot) {
    if (!s || slot < 0 || slot >= GF_NUM_SAMPLES) return "";
    return s->sample_names[slot];
}
