#ifndef GF_DSP_DJ_MASTER_H
#define GF_DSP_DJ_MASTER_H

#include <stdbool.h>
#include <stdint.h>

#define GF_STUTTER_BUF_LEN  65536
#define GF_STUTTER_BUF_MASK (GF_STUTTER_BUF_LEN - 1)
#define GF_LIMITER_LOOKAHEAD 32

typedef struct GFDjMasterParams {
    /* Tier 1: DJ Bipolar Filter & Momentary Stage FX */
    float dj_filter;      /* [-1.0, +1.0]: <0 resonant LP, 0 transparent, >0 resonant HP */
    float dj_filter_res;  /* [0.0, 0.90] */
    bool  dj_freeze;      /* Momentary infinite reverb freeze / wash */
    bool  dj_stutter;     /* Momentary beat-synced stereo micro-loop repeat */
    int   dj_stutter_div; /* 0=1/4, 1=1/8, 2=1/16, 3=1/32 beat division */
    bool  dj_washout;     /* Momentary DJ transition HPF sweep + reverb/delay swell */

    /* Tier 2: Mastering Strip (Rumble HPF, Tilt EQ, Brickwall Limiter) */
    float hpf_hz;         /* [20.0, 250.0] rumble high-pass (<=20.5 bypassed) */
    float tilt_db;        /* [-6.0, +6.0] 1 kHz pivot tilt EQ */
    bool  limiter_on;     /* Brickwall lookahead limiter enable */
    float limiter_ceil_db;/* [-6.0, 0.0] default -0.3 dBFS */
    float limiter_drive_db;/* [0.0, 12.0] input drive boost */
} GFDjMasterParams;

typedef struct GFMasterMeters {
    float stereo_corr;     /* [-1.0, +1.0] stereo phase correlation */
    float lufs_momentary;  /* ITU-R BS.1770 K-weighted ~400ms LUFS */
    float lufs_short;      /* ITU-R BS.1770 K-weighted ~3s short-term LUFS */
    float limiter_gr_db;   /* Current limiter gain reduction in dB (<= 0.0) */
    float true_peak_db;    /* Peak output in dBFS */
} GFMasterMeters;

typedef struct GFBiquad {
    float z1;
    float z2;
} GFBiquad;

typedef struct GFDjMasterState {
    float sample_rate;

    /* DJ Bipolar 24dB Ladder LP/HP states */
    float smooth_dj_filter;
    float lp_l[4], lp_r[4];
    float hp_l[4], hp_r[4];

    /* Momentary Washout sweep state */
    float washout_env;
    GFBiquad wash_hp_l;
    GFBiquad wash_hp_r;

    /* Momentary Beat-Synced Stutter Micro-Loop (heap-allocated to avoid stack bloat) */
    float *stut_l;
    float *stut_r;
    uint32_t stut_wpos;
    uint32_t stut_filled;
    bool     stut_latched;
    uint32_t stut_start;
    uint32_t stut_len;
    uint32_t stut_play;

    /* Mastering HPF + Tilt EQ states */
    GFBiquad hpf_l;
    GFBiquad hpf_r;
    float tilt_lp_l;
    float tilt_lp_r;

    /* True 32-Sample Lookahead Brickwall Limiter (smooth ramp ahead of peaks, 80ms release) */
    float look_l[GF_LIMITER_LOOKAHEAD];
    float look_r[GF_LIMITER_LOOKAHEAD];
    float look_pk[GF_LIMITER_LOOKAHEAD];
    uint32_t look_pos;
    float lim_env;
    float lim_gr_db;
    float lim_gr_block_min;
    float c_lim_rel;
    float c_tilt_alpha;
    float c_alpha_m;
    float c_alpha_s;
    float c_alpha_c;

    /* K-Weighting (BS.1770) & Stereo Correlation Metering */
    GFBiquad kw1_l, kw1_r; /* Stage 1: high-shelf +4 dB @ 1500 Hz */
    GFBiquad kw2_l, kw2_r; /* Stage 2: RLB high-pass @ 38 Hz */
    float lufs_m_acc;      /* ~400ms leaky mean-square */
    float lufs_s_acc;      /* ~3.0s leaky mean-square */
    float corr_lr;
    float corr_ll;
    float corr_rr;
    float peak_hold;
    GFMasterMeters meters;
} GFDjMasterState;

void gf_dj_master_params_default(GFDjMasterParams *p);
bool gf_dj_master_init(GFDjMasterState *st, float sample_rate);
void gf_dj_master_destroy(GFDjMasterState *st);
void gf_dj_master_reset(GFDjMasterState *st);

/* Computes momentary FX modifiers to apply to reverb/multitap before master stage */
void gf_dj_master_fx_mods(const GFDjMasterState *st, const GFDjMasterParams *p,
                          bool *out_freeze, float *out_reverb_wet_add,
                          float *out_reverb_decay_add, float *out_delay_fb_add);

/* Processes one stereo frame through DJ Bipolar Filter -> Stutter -> Washout -> Mastering Strip & Meters */
void gf_dj_master_process_sample(GFDjMasterState *st, const GFDjMasterParams *p,
                                 float bpm, float in_l, float in_r,
                                 float *out_l, float *out_r);

/* Finalizes per-block meter snapshot */
void gf_dj_master_update_meters(GFDjMasterState *st, GFMasterMeters *out);

#endif
