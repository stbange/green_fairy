#ifndef GF_DSP_EXT_SYNTHS_H
#define GF_DSP_EXT_SYNTHS_H

#include "core/prng.h"

#include <stdbool.h>
#include <stdint.h>

#define GF_EXT_POLY       6
#define GF_MODAL_MODES    12
#define GF_HARP_STRINGS   6
#define GF_HARP_MAX_DELAY 1024

typedef struct GFModalParams {
    float mix;        /* [0..1] */
    float structure;  /* [0..1] harmonic -> marimba -> crystal bell -> gong */
    float brightness; /* [0..1] */
    float damping;    /* [0..1] */
    float position;   /* [0.05..0.95] strike position */
    int exciter;      /* 0=strike, 1=bow, 2=blow, 3=ext_in */
} GFModalParams;

typedef struct GFModalVoice {
    float bp[GF_MODAL_MODES];
    float lp[GF_MODAL_MODES];
    float base_freq;
    float strike_env;
    float bow_env;
    float vel;
    float exc_lp;
    int midi_note;
    uint32_t age;
    bool gate;
    bool active;
} GFModalVoice;

typedef struct GFModalState {
    GFModalVoice voices[GF_EXT_POLY];
    uint32_t age_counter;
    float norm_smooth;
    float c_struct, c_bright, c_damp, c_pos;
    bool  cache_valid;
    float ratios[GF_MODAL_MODES];
    float weights[GF_MODAL_MODES];
    float qs[GF_MODAL_MODES];
    GFPrng rng;
} GFModalState;

typedef struct GFWestCoastParams {
    float mix;         /* [0..1] */
    float ratio;       /* [0.25..8.0] modulator frequency ratio */
    float tzfm;        /* [0..4.0] thru-zero FM index */
    float fold;        /* [0..1.0] 5-stage Buchla wavefolder depth */
    float symmetry;    /* [-0.6..0.6] wavefolder bias symmetry */
    float lpg_decay;   /* [0.05..2.5] vactrol decay seconds */
    int lpg_mode;      /* 0=both(LP+VCA), 1=LP, 2=VCA, 3=open */
    float uncert_rate; /* [0.1..16.0] Source of Uncertainty Hz */
} GFWestCoastParams;

typedef struct GFWestCoastVoice {
    float car_phase;
    float mod_phase;
    float freq;
    float lpg_env;
    float lpg_target;
    float lpg_tail;
    float lpg_flt;
    int midi_note;
    uint32_t age;
    bool gate;
    bool active;
} GFWestCoastVoice;

typedef struct GFWestCoastState {
    GFWestCoastVoice voices[GF_EXT_POLY];
    uint32_t age_counter;
    float norm_smooth;
    float uncert_phase;
    float uncert_cur;
    float uncert_target;
    float uncert_smooth;
    float prev_trig;
    GFPrng rng;
} GFWestCoastState;

typedef struct GFVocalParams {
    float mix;     /* [0..1] */
    float vowel;   /* [0..1] A -> E -> I -> O -> U */
    float shift;   /* [-12..12] formant shift semitones */
    float breath;  /* [0..1] aspiration noise */
    float vibrato; /* [0..1] pitch vibrato depth */
} GFVocalParams;

typedef struct GFVocalVoice {
    float phase_a;
    float phase_b;
    float vib_phase;
    float freq;
    float amp_env;
    float f_lp[4];
    float f_bp[4];
    int midi_note;
    uint32_t age;
    bool gate;
    bool active;
} GFVocalVoice;

typedef struct GFVocalState {
    GFVocalVoice voices[GF_EXT_POLY];
    uint32_t age_counter;
    float norm_smooth;
    GFPrng rng;
} GFVocalState;

typedef struct GFHarpParams {
    float mix;      /* [0..1] */
    float pick_pos; /* [0.05..0.95] */
    float stiffness;/* [0..0.85] allpass dispersion */
    float damping;  /* [0.02..0.95] */
    float sympathy; /* [0..0.45] inter-string bridge coupling */
} GFHarpParams;

typedef struct GFHarpState {
    float lines[GF_HARP_STRINGS][GF_HARP_MAX_DELAY];
    int write_pos[GF_HARP_STRINGS];
    float lp_state[GF_HARP_STRINGS];
    float ap_x1[GF_HARP_STRINGS];
    float ap_y1[GF_HARP_STRINGS];
    float freqs[GF_HARP_STRINGS];
    float energy[GF_HARP_STRINGS];
    int midi_notes[GF_HARP_STRINGS];
    uint32_t ages[GF_HARP_STRINGS];
    uint32_t age_counter;
    float base_freq;
    GFPrng rng;
} GFHarpState;

void gf_modal_params_default(GFModalParams *p);
void gf_modal_init(GFModalState *st, uint32_t seed);
void gf_modal_note_on(GFModalState *st, float freq_hz, float velocity);
void gf_modal_note_on_ex(GFModalState *st, int midi_note, float freq_hz, float velocity);
void gf_modal_note_off(GFModalState *st);
void gf_modal_note_off_note(GFModalState *st, int midi_note);
void gf_modal_step(GFModalState *st, const GFModalParams *p, float ext_in, float pitch_cv,
                   float *out_l, float *out_r, float sample_rate);

void gf_westcoast_params_default(GFWestCoastParams *p);
void gf_westcoast_init(GFWestCoastState *st, uint32_t seed);
void gf_westcoast_note_on(GFWestCoastState *st, float freq_hz, float velocity);
void gf_westcoast_note_on_ex(GFWestCoastState *st, int midi_note, float freq_hz, float velocity);
void gf_westcoast_note_off(GFWestCoastState *st);
void gf_westcoast_note_off_note(GFWestCoastState *st, int midi_note);
void gf_westcoast_step(GFWestCoastState *st, const GFWestCoastParams *p, float trig_in, float pitch_cv,
                       float *out_l, float *out_r, float *out_uncert, float sample_rate);

void gf_vocal_params_default(GFVocalParams *p);
void gf_vocal_init(GFVocalState *st, uint32_t seed);
void gf_vocal_note_on(GFVocalState *st, float freq_hz, float velocity);
void gf_vocal_note_on_ex(GFVocalState *st, int midi_note, float freq_hz, float velocity);
void gf_vocal_note_off(GFVocalState *st);
void gf_vocal_note_off_note(GFVocalState *st, int midi_note);
void gf_vocal_step(GFVocalState *st, const GFVocalParams *p, float pitch_cv,
                   float *out_l, float *out_r, float sample_rate);

void gf_harp_params_default(GFHarpParams *p);
void gf_harp_init(GFHarpState *st, uint32_t seed);
void gf_harp_note_on(GFHarpState *st, const GFHarpParams *p, float freq_hz, float velocity, float sample_rate);
void gf_harp_note_on_ex(GFHarpState *st, const GFHarpParams *p, int midi_note, float freq_hz, float velocity, float sample_rate);
void gf_harp_step(GFHarpState *st, const GFHarpParams *p, float *out_l, float *out_r, float sample_rate);

#endif
