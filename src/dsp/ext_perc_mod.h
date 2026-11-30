#ifndef GF_DSP_EXT_PERC_MOD_H
#define GF_DSP_EXT_PERC_MOD_H

#include "core/prng.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct GFDrumsParams {
    float mix;          /* [0..1] */
    bool enabled;
    int kick_steps;     /* [1..16] */
    int kick_pulses;    /* [0..16] */
    int snare_steps;    /* [1..16] */
    int snare_pulses;   /* [0..16] */
    int hat_steps;      /* [1..16] */
    int hat_pulses;     /* [0..16] */
    int tom_steps;      /* [1..16] */
    int tom_pulses;     /* [0..16] */
    int rotation;       /* [0..15] */
    float tone;         /* [0..1] tunes kit brightness & tom pitch */
} GFDrumsParams;

typedef struct GFDrumsState {
    double step_phase;
    int step_index;
    float kick_env, kick_phase;
    float snare_env, snare_phase1, snare_phase2;
    float hat_env, hat_p[4], hat_hp_prev;
    float tom_env, tom_phase;
    float trig_pulse;
    GFPrng rng;
} GFDrumsState;

typedef struct GFChaosParams {
    int model;        /* 0=Lorenz, 1=Rossler, 2=Chua */
    float rate;       /* [0..1] LFO -> Audio rate */
    float rho;        /* [0..1] attractor bifurcation / chaos energy */
    float audio_mix;  /* [0..1] */
    float cv_depth;   /* [0..1] */
} GFChaosParams;

typedef struct GFChaosState {
    float x, y, z;
    float dc_x1, dc_y1;
    float cv_out;
    float audio_out;
} GFChaosState;

typedef struct GFTuringParams {
    bool enabled;
    float lock;       /* [0..1] 1=locked loop, 0.5=random, 0=inverted loop */
    int length;       /* [2..16] */
    int scale;        /* 0=Chromatic, 1=Dorian, 2=MinPent, 3=Lydian, 4=Hirajoshi, 5=WholeTone */
    int clock_div;    /* [1..8] */
    int logic_mode;   /* 0=AND, 1=XOR, 2=NAND, 3=OR */
} GFTuringParams;

typedef struct GFTuringState {
    uint16_t reg;
    double step_phase;
    int tick_count;
    float pitch_cv;   /* Octaves [-1..+1.5] */
    float gate_out;
    float logic_out;
    GFPrng rng;
} GFTuringState;

typedef struct GFMathsParams {
    float rise1;     /* [0.004..3.0] sec */
    float fall1;     /* [0.004..3.0] sec */
    bool cycle1;
    float rise2;     /* [0.004..3.0] sec */
    float fall2;     /* [0.004..3.0] sec */
    bool cycle2;
    float exp_curve; /* [0..1] 0=linear, 1=exponential */
} GFMathsParams;

typedef struct GFMathsState {
    float val1;
    bool rising1;
    float val2;
    bool rising2;
    float eor_pulse;
    float prev_in1;
} GFMathsState;

/* Bjorklund / Bresenham deterministic Euclidean hit test */
bool gf_euclidean_hit(int step, int steps, int pulses, int rot);

void gf_drums_params_default(GFDrumsParams *p);
void gf_drums_init(GFDrumsState *st, uint32_t seed);
void gf_drums_step(GFDrumsState *st, const GFDrumsParams *p, float bpm,
                   float *out_l, float *out_r, float *out_trig, float sample_rate);

void gf_chaos_params_default(GFChaosParams *p);
void gf_chaos_init(GFChaosState *st);
void gf_chaos_step(GFChaosState *st, const GFChaosParams *p,
                   float *out_audio, float *out_cv, float sample_rate);

void gf_turing_params_default(GFTuringParams *p);
void gf_turing_init(GFTuringState *st, uint32_t seed);
void gf_turing_step(GFTuringState *st, const GFTuringParams *p, float bpm,
                    float *out_pitch_cv, float *out_gate, float *out_logic, float sample_rate);

void gf_maths_params_default(GFMathsParams *p);
void gf_maths_init(GFMathsState *st);
void gf_maths_step(GFMathsState *st, const GFMathsParams *p, float in1, float in2,
                   float *out1, float *out2, float *out_eor, float sample_rate);

#endif
