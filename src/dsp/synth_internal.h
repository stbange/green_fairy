#ifndef GF_DSP_SYNTH_INTERNAL_H
#define GF_DSP_SYNTH_INTERNAL_H

#include "dsp/synth.h"

void gf_synth_apply_param_internal(GFSynth *s, GFParamId id, float val);
void gf_synth_mirror_param(GFSynth *s, GFParamId id, float val);
void gf_synth_clear_param_mirrors(GFSynth *s);
void gf_synth_capture_ui_snapshot(const GFSynth *s, GFPatchSnapshot *out);

#endif
