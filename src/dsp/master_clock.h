#ifndef GF_DSP_MASTER_CLOCK_H
#define GF_DSP_MASTER_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

typedef struct GFMasterClock {
    float  sample_rate;
    float  bpm;           /* Unified Master BPM [30, 240] */
    double beat_phase;    /* Continuous monotonic beat counter */
    float  nudge_pending; /* Smoothly applied phase nudge in beats */
    double tap_times[4];
    int    tap_count;
    double last_tap_sec;
} GFMasterClock;

void  gf_clock_init(GFMasterClock *c, float sample_rate, float initial_bpm);
void  gf_clock_set_bpm(GFMasterClock *c, float bpm);
float gf_clock_tap(GFMasterClock *c, double now_sec);
void  gf_clock_nudge(GFMasterClock *c, float delta_beats);
void  gf_clock_step_sample(GFMasterClock *c);
void  gf_clock_get_info(const GFMasterClock *c, float *out_bpm, float *out_beat_phase,
                        float *out_bar_beat, int *out_bar_index);

#endif
