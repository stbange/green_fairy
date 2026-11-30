#ifndef GF_DSP_EXT_FX_H
#define GF_DSP_EXT_FX_H

#include "core/prng.h"
#include "dsp/ext_perc_mod.h"
#include "dsp/ext_synths.h"

#include <stdbool.h>
#include <stdint.h>

#define GF_SPEC_BANDS      16
#define GF_TAPE_BUF_LEN    57600
#define GF_BBD_BUF_LEN     2048
#define GF_MICRO_BUF_LEN   22050

typedef struct GFSpectralParams {
    float mix;    /* [0..1] */
    bool freeze;  /* Holds harmonic spectrum indefinitely */
    float blur;   /* [0..1] spectral smear / smoothing */
    float shift;  /* [-12..12] formant/spectral shift semitones */
    float tilt;   /* [-1..1] odd/even & spectral tilt */
} GFSpectralParams;

typedef struct GFSpectralState {
    float ana_lp[GF_SPEC_BANDS];
    float ana_bp[GF_SPEC_BANDS];
    float env[GF_SPEC_BANDS];
    float frozen_env[GF_SPEC_BANDS];
    float syn_phase[GF_SPEC_BANDS];
    bool was_frozen;
    GFPrng rng;
} GFSpectralState;

typedef struct GFTapeParams {
    float mix;          /* [0..1] tape echo wet */
    float time;         /* [0.04..1.1] sec */
    float feedback;     /* [0..0.90] */
    float wow;          /* [0..1] wow & flutter depth */
    float sat;          /* [0..1] tape drive saturation */
    float bbd_mix;      /* [0..1] BBD ensemble chorus wet */
    float bbd_rate;     /* [0.1..6.0] Hz */
    float crush;        /* [0..1] bitcrusher + sample-rate decimator */
    bool micro_freeze;  /* Clouds/Mood-style live micro-looper freeze */
    float micro_size;   /* [0.02..0.45] sec micro-loop grain length */
    float micro_mix;    /* [0..1] micro-looper wet */
} GFTapeParams;

typedef struct GFTapeState {
    float *tape_l;
    float *tape_r;
    int tape_write;
    float wow_ph1, wow_ph2;
    float tape_lp_l, tape_lp_r;

    float bbd_l[GF_BBD_BUF_LEN];
    float bbd_r[GF_BBD_BUF_LEN];
    int bbd_write;
    float bbd_ph;

    float crush_hold_l, crush_hold_r;
    float crush_acc;

    float *micro_l;
    float *micro_r;
    int micro_write;
    float micro_read_pos;
    int micro_loop_start;
} GFTapeState;

typedef struct GFSpatialLinkParams {
    bool link_enabled;
    float outdoor_air; /* [0..1] brightness & breeze air outside / upper levels */
    float depth;       /* [0..1] spatial width & horizon ambience coupling */
} GFSpatialLinkParams;

typedef struct GFSpatialLinkState {
    float listener_x;
    float listener_y;
    float listener_z;
    float smooth_dist;
    float smooth_elev;
    float lp_l, lp_r;
    float air_ph;
} GFSpatialLinkState;

/* Combined heap-allocated expansion DSP state owned by GFSynth */
typedef struct GFExtDspState {
    GFModalParams modal_p;
    GFModalState modal;

    GFWestCoastParams wc_p;
    GFWestCoastState wc;

    GFVocalParams vocal_p;
    GFVocalState vocal;

    GFHarpParams harp_p;
    GFHarpState harp;

    GFDrumsParams drums_p;
    GFDrumsState drums;

    GFChaosParams chaos_p;
    GFChaosState chaos;

    GFTuringParams turing_p;
    GFTuringState turing;

    GFMathsParams maths_p;
    GFMathsState maths;

    GFSpectralParams spectral_p;
    GFSpectralState spectral;

    GFTapeParams tape_p;
    GFTapeState tape;

    GFSpatialLinkParams spatial_p;
    GFSpatialLinkState spatial;
} GFExtDspState;

void gf_spectral_params_default(GFSpectralParams *p);
void gf_spectral_init(GFSpectralState *st, uint32_t seed);
void gf_spectral_process(GFSpectralState *st, const GFSpectralParams *p,
                         float in_l, float in_r, float *out_l, float *out_r, float sample_rate);

void gf_tape_params_default(GFTapeParams *p);
void gf_tape_init(GFTapeState *st);
void gf_tape_destroy(GFTapeState *st);
void gf_tape_reset(GFTapeState *st);
void gf_tape_process(GFTapeState *st, const GFTapeParams *p,
                     float in_l, float in_r, float *out_l, float *out_r, float sample_rate);

void gf_spatial_link_params_default(GFSpatialLinkParams *p);
void gf_spatial_link_init(GFSpatialLinkState *st);
void gf_spatial_link_set_pos(GFSpatialLinkState *st, float x, float y, float z);
void gf_spatial_link_process(GFSpatialLinkState *st, const GFSpatialLinkParams *p,
                             float in_l, float in_r, float *out_l, float *out_r, float sample_rate);

GFExtDspState *gf_ext_dsp_create(uint32_t seed);
void gf_ext_dsp_destroy(GFExtDspState *ext);
void gf_ext_dsp_reset_default_params(GFExtDspState *ext);
void gf_ext_dsp_note_on(GFExtDspState *ext, float freq_hz, float velocity, float sample_rate);
void gf_ext_dsp_note_on_ex(GFExtDspState *ext, int midi_note, float freq_hz, float velocity, float sample_rate);
void gf_ext_dsp_note_off(GFExtDspState *ext);
void gf_ext_dsp_note_off_note(GFExtDspState *ext, int midi_note);

/* Expansion parameter dispatch (rel_idx = id - GF_P_EXT_BASE) */
bool gf_ext_dsp_set_param(GFExtDspState *ext, int rel_idx, float val);
float gf_ext_dsp_get_param(const GFExtDspState *ext, int rel_idx);
int gf_ext_dsp_param_from_name(const char *name);
const char *gf_ext_dsp_param_name(int rel_idx);

#endif
