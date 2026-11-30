#ifndef GF_DSP_SYNTH_H
#define GF_DSP_SYNTH_H

#include "assets/loaders.h"
#include "core/ringbuf.h"
#include "dsp/aetherizer.h"
#include "dsp/dj_master.h"
#include "dsp/envelope.h"
#include "dsp/filter.h"
#include "dsp/fx_acoustics.h"
#include "dsp/lfo.h"
#include "dsp/master_clock.h"
#include "dsp/oscillator.h"
#include "dsp/patchbay.h"
#include "dsp/sequencer.h"
#include "dsp/wav_recorder.h"
#include "dsp/waveshaper.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#define GF_MAX_VOICES      16
#define GF_NUM_CHANNELS    3
#define GF_NUM_ENVS        12
#define GF_NUM_LFOS        3
#define GF_NUM_MACROS      8
#define GF_NUM_SAMPLES     16
#define GF_CMD_QUEUE_CAP   8192
#define GF_TELEMETRY_SCOPE 256
#define GF_TELEMETRY_BANDS 16

typedef enum GFParamId {
    GF_P_MASTER_GAIN = 0,
    GF_P_MASTER_FILTER_MODE,
    GF_P_MASTER_FILTER_CUTOFF,
    GF_P_MASTER_FILTER_RES,
    GF_P_MASTER_FILTER_MORPH,
    GF_P_MASTER_SHAPER_MODE,
    GF_P_MASTER_SHAPER_DRIVE,
    GF_P_MASTER_SHAPER_MIX,

    /* Studio Acoustics & Space FX (Room 5) */
    GF_P_PIPE_FREQ,
    GF_P_PIPE_FEEDBACK,
    GF_P_PIPE_DAMPING,
    GF_P_PIPE_PICKUP,
    GF_P_PIPE_MIX,

    GF_P_MCOMB_FREQ,
    GF_P_MCOMB_CHORD,
    GF_P_MCOMB_FEEDBACK,
    GF_P_MCOMB_DAMPING,
    GF_P_MCOMB_MIX,

    GF_P_MTAP_TIME,
    GF_P_MTAP_FEEDBACK,
    GF_P_MTAP_SPREAD,
    GF_P_MTAP_MIX,

    GF_P_AETHER_TIME,
    GF_P_AETHER_FEEDBACK,
    GF_P_AETHER_MOD,
    GF_P_AETHER_DAMPING,
    GF_P_AETHER_MIX,
    GF_P_AETHER_PITCH,
    GF_P_AETHER_REVERSE,

    GF_P_REVERB_DECAY,
    GF_P_REVERB_DAMPING,
    GF_P_REVERB_SHIMMER,
    GF_P_REVERB_SIZE,
    GF_P_REVERB_MIX,
    GF_P_REVERB_FREEZE,

    /* Performance, Tuning, Sequencer & XYZ Morph (Rooms 4 & 6) */
    GF_P_XY_X,
    GF_P_XY_Y,
    GF_P_XY_Z,
    GF_P_XY_ENABLED,
    GF_P_TUNING_SCALE,
    GF_P_TUNING_A4,
    GF_P_VOICE_GLIDE,
    GF_P_DRONE_LATCH,

    GF_P_SEQ_ENABLED,
    GF_P_SEQ_BPM,
    GF_P_SEQ_STEPS,
    GF_P_SEQ_SWING,
    GF_P_SEQ_SLEW,

    /* Per-channel parameters: ch 0..2, 24 params per channel */
    GF_P_CH_BASE = 56,
    GF_P_CH_STRIDE = 24,
    /* Offsets within a channel:
       0:mode, 1:level, 2:pan, 3:detune, 4:fine, 5:morph, 6:mod_ratio, 7:fm_index,
       8:fm_feedback, 9:fractal_depth, 10:fractal_ratio, 11:shift_hz,
       12:grain_size, 13:grain_density, 14:grain_pos, 15:grain_spray, 16:grain_reverse,
       17:unison_voices, 18:unison_detune, 19:unison_spread, 20:sample,
       21:filter.mode, 22:filter.cutoff, 23:filter.res */

    /* Extra channel filter morph + shaper: ch 0..2, 4 params per channel */
    GF_P_CH_EXT_BASE = 128,
    GF_P_CH_EXT_STRIDE = 4,
    /* Offsets: 0:filter.morph, 1:shaper.mode, 2:shaper.drive, 3:shaper.mix */

    /* LFOs 0..2: 4 params per LFO */
    GF_P_LFO_BASE = 140,
    GF_P_LFO_STRIDE = 4,

    /* Envelopes 0..11: 4 params per Env (mode, time_scale, lfo_rate, lfo_depth) */
    GF_P_ENV_BASE = 152,
    GF_P_ENV_STRIDE = 4,

    /* Macros 0..7 */
    GF_P_MACRO_BASE = 200,

    /* Pro DJ Performance, Expressive MIDI & Mastering Strip (208+) */
    GF_P_DJ_FILTER = 208,
    GF_P_DJ_FILTER_RES,
    GF_P_DJ_FREEZE,
    GF_P_DJ_STUTTER,
    GF_P_DJ_STUTTER_DIV,
    GF_P_DJ_WASHOUT,
    GF_P_MIDI_SUSTAIN,
    GF_P_MIDI_PITCH_BEND,
    GF_P_MIDI_BEND_RANGE,
    GF_P_MIDI_AFTERTOUCH,
    GF_P_FX_SPILLOVER,
    GF_P_MASTER_HPF_HZ,
    GF_P_MASTER_TILT_DB,
    GF_P_MASTER_LIMITER_ON,
    GF_P_MASTER_LIMITER_CEIL,
    GF_P_MASTER_LIMITER_DRIVE,
    GF_P_CLOCK_BPM,
    GF_P_MIDI_MPE_ENABLED,
    GF_P_MIDI_MPE_BEND_RANGE,
    GF_P_MORPH_AB,
    GF_P_MORPH_AB_ENABLED,
    GF_P_MORPH_SCENE_TIME,

    /* Citadel Expansion Modules (11 DSP engines, 73 params: 240..312) */
    GF_P_EXT_BASE = 240,
    GF_P_EXT_COUNT = 73,

    GF_P_COUNT = GF_P_EXT_BASE + GF_P_EXT_COUNT
} GFParamId;

typedef struct GFChannelPatch {
    GFOscParams osc;
    GFFilterParams filter;
    GFShaperParams shaper;
} GFChannelPatch;

typedef struct GFPatchSnapshot {
    float master_gain;
    GFFilterParams master_filter;
    GFShaperParams master_shaper;
    GFPipeParams pipe;
    GFMultiCombParams multicomb;
    GFMultiTapParams multitap;
    GFAetherParams aether;
    GFSpaceReverbParams reverb;
    GFChannelPatch ch[GF_NUM_CHANNELS];
    GFLfoParams lfo[GF_NUM_LFOS];
} GFPatchSnapshot;

typedef enum GFSynthCmdType {
    GF_CMD_NOTE_ON = 1,
    GF_CMD_NOTE_OFF = 2,
    GF_CMD_ALL_NOTES_OFF = 3,
    GF_CMD_SET_PARAM = 4,
    GF_CMD_SET_XYZ = 5,
    GF_CMD_SET_MACRO = 6,
    GF_CMD_SET_SUSTAIN = 7,
    GF_CMD_SET_PITCH_BEND = 8,
    GF_CMD_SET_NOTE_AFTERTOUCH = 9,
    GF_CMD_SET_CHANNEL_AFTERTOUCH = 10,
    GF_CMD_TRIGGER_SPILLOVER = 11,
    GF_CMD_NOTE_ON_CH = 12,
    GF_CMD_NOTE_OFF_CH = 13,
    GF_CMD_MPE_PITCH_BEND = 14,
    GF_CMD_MPE_TIMBRE = 15,
    GF_CMD_MPE_PRESSURE = 16
} GFSynthCmdType;

typedef struct GFSynthCmd {
    GFSynthCmdType type;
    int32_t iarg;
    float farg0;
    float farg1;
    float farg2;
} GFSynthCmd;

typedef struct GFFxSpillover {
    bool active;
    uint32_t samples_left;
    GFMultiTapState multitap;
    GFAetherizer aether;
    GFSpaceReverbState reverb;
    GFMultiTapParams mtap_p;
    GFAetherParams aether_p;
    GFSpaceReverbParams rev_p;
} GFFxSpillover;

typedef struct GFVoice {
    bool active;
    bool gate;
    bool latched;
    bool sustained;
    int midi_note;
    int midi_channel;
    float velocity;
    float aftertouch;
    float mpe_pitch_bend;
    float mpe_timbre;
    float vibrato_phase;
    float current_freq;
    float target_freq;
    uint64_t age_counter;
    GFOscState osc[GF_NUM_CHANNELS];
    GFFilterState ch_filter[GF_NUM_CHANNELS];
    GFEnvState env[GF_NUM_ENVS];
    GFLfoState lfo[GF_NUM_LFOS];
    float feedback_bus[GF_PORT_COUNT];
} GFVoice;

typedef struct GFAudioTelemetry {
    float rms_l;
    float rms_r;
    float peak;
    int active_voices;
    float voice_levels[GF_MAX_VOICES];
    float bands[GF_TELEMETRY_BANDS];
    float scope[GF_TELEMETRY_SCOPE];
    int cable_count;
    float cable_levels[GF_MAX_CABLES];
    int seq_step;
    GFMasterMeters master_meters;
    bool spillover_active;
    float bpm;
    float beat_phase;
    float bar_beat;
    int bar_index;
} GFAudioTelemetry;

typedef struct GFSynth {
    float sample_rate;
    uint32_t base_seed;
    uint64_t note_seq;

    GFPatchSnapshot base_patch;
    GFPatchSnapshot xy_corners[4];
    bool xy_enabled;
    float xy_x;
    float xy_y;
    float xy_z;
    float macros[GF_NUM_MACROS];

    GFTuningScale tuning_scale;
    float tuning_a4_hz;
    float voice_glide;
    bool drone_latch;

    /* Expressive MIDI & MPE Performance State */
    bool sustain_pedal;
    float pitch_bend;
    float pitch_bend_smooth;
    float pitch_bend_range;
    float channel_aftertouch;
    bool mpe_enabled;
    float mpe_bend_range;
    bool spillover_enabled;

    GFEnvDef env_defs[GF_NUM_ENVS];
    GFSequencer sequencer;
    GFMasterClock clock;

    GFWavetable wt_a[GF_NUM_CHANNELS];
    GFWavetable wt_b[GF_NUM_CHANNELS];
    GFAudioSample samples[GF_NUM_SAMPLES];
    char sample_names[GF_NUM_SAMPLES][64];

    GFPatchbay patchbay;
    GFPatchPlan plans[2];
    atomic_int active_plan_idx;

    GFVoice voices[GF_MAX_VOICES];
    GFFilterState master_flt_l;
    GFFilterState master_flt_r;
    GFPipeState pipe;
    GFMultiCombState multicomb;
    GFMultiTapState multitap;
    GFAetherizer aether;
    GFSpaceReverbState reverb;
    float master_feedback_bus[GF_PORT_COUNT];
    float poly_gain_smooth;
    float master_cv_smooth[GF_PORT_OSC_1_OUT];

    /* Heap-allocated spillover FX tail bank, DJ/Mastering DSP, Morph Bank, Expansion DSP & WAV Recorder */
    GFFxSpillover *spillover;
    GFDjMasterParams dj_params;
    GFDjMasterState *dj_master;
    struct GFMorphBank *morph_bank;
    struct GFExtDspState *ext_dsp;
    GFWavRecorder wav_rec;

    GFSynthCmd *cmd_storage;
    GFRingBuf cmd_queue;
    float param_mirror[GF_P_COUNT];
    uint8_t param_mirror_dirty[GF_P_COUNT];

    GFAudioTelemetry telemetry_buf[2];
    atomic_int telemetry_idx;
} GFSynth;

void gf_synth_init(GFSynth *s, float sample_rate, uint32_t seed);
void gf_synth_destroy(GFSynth *s);
void gf_synth_reset_default_patch(GFSynth *s);
void gf_synth_set_listener_pos(GFSynth *s, float x, float y, float z);

/* Control-thread safe API */
bool gf_synth_note_on(GFSynth *s, int midi_note, float velocity);
bool gf_synth_note_off(GFSynth *s, int midi_note);
bool gf_synth_note_on_ch(GFSynth *s, int channel, int midi_note, float velocity);
bool gf_synth_note_off_ch(GFSynth *s, int channel, int midi_note);
bool gf_synth_mpe_pitch_bend(GFSynth *s, int channel, float bend_norm);
bool gf_synth_mpe_timbre(GFSynth *s, int channel, float timbre);
bool gf_synth_mpe_pressure(GFSynth *s, int channel, float pressure);
bool gf_synth_all_notes_off(GFSynth *s);
bool gf_synth_set_param(GFSynth *s, GFParamId id, float value);
float gf_synth_get_param(const GFSynth *s, GFParamId id);
bool gf_synth_set_xy(GFSynth *s, float x, float y);
bool gf_synth_set_xyz(GFSynth *s, float x, float y, float z);
bool gf_synth_set_macro(GFSynth *s, int macro_idx, float value);
bool gf_synth_set_sustain(GFSynth *s, bool down);
bool gf_synth_set_pitch_bend(GFSynth *s, float bend_norm);
bool gf_synth_set_note_aftertouch(GFSynth *s, int midi_note, float pressure);
bool gf_synth_set_channel_aftertouch(GFSynth *s, float pressure);
bool gf_synth_trigger_spillover(GFSynth *s);

/* Dual-Preset A<->B Morphing & 8 Morphable Scene Snapshots */
bool gf_synth_morph_store_a(GFSynth *s, const char *name);
bool gf_synth_morph_store_b(GFSynth *s, const char *name);
bool gf_synth_morph_store_scene(GFSynth *s, int idx, const char *name);
bool gf_synth_morph_recall_scene(GFSynth *s, int idx, float glide_sec);
void gf_synth_morph_get_info(const GFSynth *s, bool *ab_en, float *ab_pos, bool *has_a, bool *has_b,
                             int *active_scene, uint8_t *scene_mask);

int gf_synth_param_from_name(const char *name);
const char *gf_synth_param_name(GFParamId id);

/* Modular Patchbay API (compiles & atomically publishes updated GFPatchPlan) */
void gf_synth_clear_cables(GFSynth *s);
void gf_synth_wire_default_cables(GFSynth *s);
int gf_synth_connect_cable(GFSynth *s, GFPortId src, GFPortId dst, float gain);
bool gf_synth_disconnect_cable(GFSynth *s, int cable_id);
bool gf_synth_set_cable_gain(GFSynth *s, int cable_id, float gain);
const GFPatchPlan *gf_synth_active_plan(const GFSynth *s);

/* Patch / Wavetable / Harmonics / Envelope / Sequencer / User WAV Sample management */
void gf_synth_set_xy_corner(GFSynth *s, int corner_idx, const GFPatchSnapshot *snap);
bool gf_synth_set_wavetable(GFSynth *s, int ch_idx, bool slot_b, const float *samples, int count);
bool gf_synth_set_harmonics(GFSynth *s, int ch_idx, bool slot_b, const float *harms, int count);
bool gf_synth_set_shaper_curve(GFSynth *s, int ch_idx, const float *pts, int count);
bool gf_synth_set_envelope(GFSynth *s, int env_slot, const GFEnvPoint *pts, int count,
                           int sustain_idx, int loop_start, int loop_end);
bool gf_synth_set_seq_step(GFSynth *s, int step_idx, float pitch_semi, float mod_val, bool gate);
bool gf_synth_load_sample(GFSynth *s, int slot, const GFAudioSample *src);
bool gf_synth_load_wav_memory(GFSynth *s, int slot, const uint8_t *data, size_t size,
                              const char *name, int auto_assign_ch);
const char *gf_synth_sample_name(const GFSynth *s, int slot);

/* Real-time safe / deterministic offline stereo render */
void gf_synth_render_block(GFSynth *s, float *out_lr, int frames);
void gf_synth_get_telemetry(const GFSynth *s, GFAudioTelemetry *out);

#endif
