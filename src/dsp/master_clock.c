#include "dsp/master_clock.h"

#include "core/math3d.h"

#include <math.h>
#include <string.h>

void gf_clock_init(GFMasterClock *c, float sample_rate, float initial_bpm) {
    if (!c) return;
    memset(c, 0, sizeof(*c));
    c->sample_rate = (sample_rate >= 8000.0f) ? sample_rate : 44100.0f;
    c->bpm = gf_clampf(initial_bpm > 1.0f ? initial_bpm : 112.0f, 30.0f, 240.0f);
    c->last_tap_sec = -10.0;
}

void gf_clock_set_bpm(GFMasterClock *c, float bpm) {
    if (!c) return;
    c->bpm = gf_clampf(bpm, 30.0f, 240.0f);
}

float gf_clock_tap(GFMasterClock *c, double now_sec) {
    if (!c) return 112.0f;
    if (c->tap_count > 0 && (now_sec - c->last_tap_sec > 2.5 || now_sec <= c->last_tap_sec)) {
        c->tap_count = 0;
    }
    if (c->tap_count < 4) {
        c->tap_times[c->tap_count++] = now_sec;
    } else {
        memmove(&c->tap_times[0], &c->tap_times[1], 3 * sizeof(double));
        c->tap_times[3] = now_sec;
    }
    c->last_tap_sec = now_sec;

    if (c->tap_count >= 2) {
        double total = c->tap_times[c->tap_count - 1] - c->tap_times[0];
        double avg_sec = total / (double)(c->tap_count - 1);
        if (avg_sec > 0.15 && avg_sec < 2.5) {
            c->bpm = gf_clampf((float)(60.0 / avg_sec), 30.0f, 240.0f);
        }
    }
    return c->bpm;
}

void gf_clock_nudge(GFMasterClock *c, float delta_beats) {
    if (!c) return;
    c->nudge_pending = gf_clampf(c->nudge_pending + delta_beats, -1.0f, 1.0f);
}

void gf_clock_step_sample(GFMasterClock *c) {
    if (!c || c->sample_rate <= 1.0f) return;
    double inc = ((double)c->bpm / 60.0) / (double)c->sample_rate;
    if (fabsf(c->nudge_pending) > 1e-6f) {
        float step = c->nudge_pending * (1.0f / (c->sample_rate * 0.08f));
        if (fabsf(step) > fabsf(c->nudge_pending)) step = c->nudge_pending;
        c->nudge_pending -= step;
        inc += (double)step;
    }
    c->beat_phase += inc;
    if (c->beat_phase < 0.0) c->beat_phase = 0.0;
}

void gf_clock_get_info(const GFMasterClock *c, float *out_bpm, float *out_beat_phase,
                       float *out_bar_beat, int *out_bar_index) {
    if (!c) return;
    double bp = c->beat_phase;
    int bar = (int)floor(bp * 0.25);
    double bb = bp - (double)bar * 4.0;
    if (out_bpm) *out_bpm = c->bpm;
    if (out_beat_phase) *out_beat_phase = (float)bp;
    if (out_bar_beat) *out_bar_beat = (float)bb;
    if (out_bar_index) *out_bar_index = bar;
}
