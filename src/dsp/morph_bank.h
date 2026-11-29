#ifndef GF_DSP_MORPH_BANK_H
#define GF_DSP_MORPH_BANK_H

#include "dsp/synth.h"

#include <stdbool.h>
#include <stdint.h>

#define GF_NUM_SCENES 8

typedef struct GFMorphBank {
    GFPatchSnapshot slot_a;
    GFPatchSnapshot slot_b;
    char slot_a_name[64];
    char slot_b_name[64];
    bool has_a;
    bool has_b;
    float ab_morph;
    bool ab_enabled;

    GFPatchSnapshot scenes[GF_NUM_SCENES];
    bool scene_filled[GF_NUM_SCENES];
    char scene_names[GF_NUM_SCENES][32];
    int active_scene;

    GFPatchSnapshot scene_from;
    int scene_target;
    float scene_pos;
    float scene_glide_sec;
    bool scene_gliding;
} GFMorphBank;

void gf_morph_bank_init(GFMorphBank *mb);
void gf_snapshot_lerp(const GFPatchSnapshot *a, const GFPatchSnapshot *b, float t, GFPatchSnapshot *out);
void gf_morph_bank_step_glide(GFMorphBank *mb, float dt_sec, GFPatchSnapshot *base_patch);

#endif
