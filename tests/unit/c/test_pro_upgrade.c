#include "test_harness.h"

#include "assets/asset_manager.h"
#include "assets/loaders.h"
#include "dsp/dj_master.h"
#include "dsp/synth.h"
#include "lua/lua_host.h"
#include "platform/app.h"
#include "render/scene.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static float buf_rms(const float *lr, int frames) {
    double acc = 0.0;
    for (int i = 0; i < frames * 2; ++i) {
        acc += (double)lr[i] * (double)lr[i];
    }
    return (float)sqrt(acc / (double)(frames * 2));
}

static float buf_hf_ratio(const float *lr, int frames) {
    double diff = 0.0, mag = 1e-9;
    for (int i = 1; i < frames; ++i) {
        double a = 0.5 * (lr[i * 2] + lr[i * 2 + 1]);
        double b = 0.5 * (lr[(i - 1) * 2] + lr[(i - 1) * 2 + 1]);
        diff += fabs(a - b);
        mag += fabs(a);
    }
    return (float)(diff / mag);
}

static void test_tier1_fx_tail_spillover(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 101u);

    /* Configure wet cathedral reverb + multitap delay + aetherizer on outgoing preset */
    gf_synth_set_param(&s, GF_P_MASTER_GAIN, 1.35f);
    gf_synth_set_param(&s, GF_P_REVERB_MIX, 0.80f);
    gf_synth_set_param(&s, GF_P_REVERB_DECAY, 0.94f);
    gf_synth_set_param(&s, GF_P_MTAP_MIX, 0.55f);
    gf_synth_set_param(&s, GF_P_MTAP_FEEDBACK, 0.65f);
    gf_synth_set_param(&s, GF_P_AETHER_MIX, 0.45f);
    gf_synth_set_param(&s, GF_P_FX_SPILLOVER, 1.0f);

    float buf[2048];
    gf_synth_note_on(&s, 48, 1.0f);
    gf_synth_note_on(&s, 60, 0.95f);
    gf_synth_note_on(&s, 67, 0.90f);
    for (int i = 0; i < 14; ++i) gf_synth_render_block(&s, buf, 1024);
    GF_ASSERT(buf_rms(buf, 1024) > 0.015f);

    /* Trigger preset spillover and immediately switch to a completely dry preset with no new notes */
    GF_ASSERT(gf_synth_trigger_spillover(&s));
    gf_synth_reset_default_patch(&s);
    gf_synth_set_param(&s, GF_P_MASTER_GAIN, 1.35f);
    gf_synth_set_param(&s, GF_P_REVERB_MIX, 0.0f);
    gf_synth_set_param(&s, GF_P_MTAP_MIX, 0.0f);
    gf_synth_set_param(&s, GF_P_AETHER_MIX, 0.0f);
    /* Force immediate voice completion so ONLY the spillover tail contributes audio */
    for (int v = 0; v < GF_MAX_VOICES; ++v) s.voices[v].active = false;

    gf_synth_render_block(&s, buf, 1024);
    float tail_rms_early = buf_rms(buf, 1024);
    GF_ASSERT(tail_rms_early > 0.002f);
    for (int i = 0; i < 2048; ++i) GF_ASSERT(isfinite(buf[i]));

    GFAudioTelemetry tel;
    gf_synth_get_telemetry(&s, &tel);
    GF_ASSERT(tel.spillover_active);

    /* Verify spillover decays naturally over time without sticking */
    for (int i = 0; i < 65; ++i) gf_synth_render_block(&s, buf, 1024);
    float tail_rms_late = buf_rms(buf, 1024);
    GF_ASSERT(tail_rms_late < tail_rms_early);

    /* Spillover toggle off skips handoff */
    gf_synth_set_param(&s, GF_P_FX_SPILLOVER, 0.0f);
    gf_synth_render_block(&s, buf, 64);
    GF_ASSERT(!gf_synth_trigger_spillover(&s));
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_FX_SPILLOVER), 0.0f, 1e-5f);

    gf_synth_destroy(&s);
}

static void test_tier1_dj_bipolar_filter_and_stage_pads(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 202u);
    /* Sawtooth harmonic source for clear spectral filter measurement */
    gf_synth_set_param(&s, GF_P_MASTER_GAIN, 1.25f);
    gf_synth_set_param(&s, (GFParamId)(GF_P_CH_BASE + 0), (float)GF_OSC_WAVETABLE_SINGLE);
    gf_synth_set_param(&s, (GFParamId)(GF_P_CH_BASE + 22), 16000.0f);
    gf_synth_set_param(&s, GF_P_MASTER_FILTER_CUTOFF, 16000.0f);
    gf_synth_note_on(&s, 48, 0.95f);
    gf_synth_note_on(&s, 60, 0.90f);

    float buf_flat[2048], buf_lp[2048], buf_hp[2048];
    for (int i = 0; i < 8; ++i) gf_synth_render_block(&s, buf_flat, 1024);
    float hf_flat = buf_hf_ratio(buf_flat, 1024);

    /* Sweep DJ Bipolar Filter into Low-Pass (-0.78) */
    gf_synth_set_param(&s, GF_P_DJ_FILTER, -0.78f);
    gf_synth_set_param(&s, GF_P_DJ_FILTER_RES, 0.35f);
    for (int i = 0; i < 8; ++i) gf_synth_render_block(&s, buf_lp, 1024);
    float hf_lp = buf_hf_ratio(buf_lp, 1024);
    GF_ASSERT(hf_lp < hf_flat * 0.75f);

    /* Sweep DJ Bipolar Filter into High-Pass (+0.72) */
    gf_synth_set_param(&s, GF_P_DJ_FILTER, 0.72f);
    for (int i = 0; i < 8; ++i) gf_synth_render_block(&s, buf_hp, 1024);
    float hf_hp = buf_hf_ratio(buf_hp, 1024);
    GF_ASSERT(hf_hp > hf_lp * 1.8f);

    /* Return to neutral center and settle before stutter capture */
    gf_synth_set_param(&s, GF_P_DJ_FILTER, 0.0f);
    for (int i = 0; i < 8; ++i) gf_synth_render_block(&s, buf_flat, 1024);

    /* Momentary DJ Stage FX Pads: FREEZE, STUTTER (all 4 divisions), WASHOUT */
    gf_synth_set_param(&s, GF_P_DJ_FREEZE, 1.0f);
    gf_synth_render_block(&s, buf_flat, 1024);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_DJ_FREEZE), 1.0f, 1e-5f);
    gf_synth_set_param(&s, GF_P_DJ_FREEZE, 0.0f);

    for (int div = 0; div < 4; ++div) {
        gf_synth_set_param(&s, GF_P_DJ_STUTTER_DIV, (float)div);
        gf_synth_set_param(&s, GF_P_DJ_STUTTER, 1.0f);
        gf_synth_render_block(&s, buf_flat, 1024);
        gf_synth_render_block(&s, buf_flat, 1024);
        GF_ASSERT(buf_rms(buf_flat, 1024) > 0.004f);
        gf_synth_set_param(&s, GF_P_DJ_STUTTER, 0.0f);
        gf_synth_render_block(&s, buf_flat, 256);
    }

    gf_synth_set_param(&s, GF_P_DJ_WASHOUT, 1.0f);
    for (int i = 0; i < 14; ++i) gf_synth_render_block(&s, buf_flat, 1024);
    GF_ASSERT(buf_rms(buf_flat, 1024) > 0.002f);
    gf_synth_set_param(&s, GF_P_DJ_WASHOUT, 0.0f);
    for (int i = 0; i < 4; ++i) gf_synth_render_block(&s, buf_flat, 1024);

    /* Verify param name roundtrip */
    GF_ASSERT(gf_synth_param_from_name("dj.filter") == GF_P_DJ_FILTER);
    GF_ASSERT(strcmp(gf_synth_param_name(GF_P_DJ_STUTTER), "dj.stutter") == 0);

    gf_synth_destroy(&s);
}

static void test_tier1_sustain_pitch_bend_and_aftertouch(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 303u);

    /* Short release so non-sustained note dies quickly, sustained note holds indefinitely */
    GFEnvPoint short_env[4] = {
        {.time_sec = 0.0f, .level = 0.0f}, {.time_sec = 0.01f, .level = 1.0f},
        {.time_sec = 0.04f, .level = 0.8f}, {.time_sec = 0.08f, .level = 0.0f}
    };
    gf_synth_set_envelope(&s, 0, short_env, 4, 2, -1, -1);

    float buf[2048];
    GF_ASSERT(gf_synth_set_sustain(&s, true));
    gf_synth_note_on(&s, 60, 0.90f);
    gf_synth_render_block(&s, buf, 1024);
    gf_synth_note_off(&s, 60); /* Should stay sustained because CC64 is down */
    for (int i = 0; i < 10; ++i) gf_synth_render_block(&s, buf, 1024);

    GFAudioTelemetry tel;
    gf_synth_get_telemetry(&s, &tel);
    GF_ASSERT(tel.active_voices >= 1);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MIDI_SUSTAIN), 1.0f, 1e-5f);

    /* Pitch bend & poly/channel aftertouch */
    GF_ASSERT(gf_synth_set_param(&s, GF_P_MIDI_BEND_RANGE, 12.0f));
    GF_ASSERT(gf_synth_set_pitch_bend(&s, 1.0f));
    GF_ASSERT(gf_synth_set_note_aftertouch(&s, 60, 0.85f));
    GF_ASSERT(gf_synth_set_channel_aftertouch(&s, 0.65f));
    for (int i = 0; i < 4; ++i) gf_synth_render_block(&s, buf, 1024);
    GF_ASSERT(buf_rms(buf, 1024) > 0.005f);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MIDI_PITCH_BEND), 1.0f, 1e-5f);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MIDI_BEND_RANGE), 12.0f, 1e-5f);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MIDI_AFTERTOUCH), 0.65f, 1e-5f);

    /* Release sustain pedal -> voice releases and finishes cleanly */
    GF_ASSERT(gf_synth_set_sustain(&s, false));
    for (int i = 0; i < 12; ++i) gf_synth_render_block(&s, buf, 1024);
    gf_synth_get_telemetry(&s, &tel);
    GF_ASSERT(tel.active_voices == 0);

    /* Null/bounds safety checks */
    GF_ASSERT(!gf_synth_set_sustain(NULL, true));
    GF_ASSERT(!gf_synth_set_pitch_bend(NULL, 0.5f));
    GF_ASSERT(!gf_synth_set_note_aftertouch(&s, 200, 0.5f));
    GF_ASSERT(!gf_synth_set_channel_aftertouch(NULL, 0.5f));

    gf_synth_destroy(&s);
}

static void test_tier1_mastering_strip_limiter_and_lufs(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 404u);
    gf_synth_set_param(&s, GF_P_MASTER_GAIN, 1.5f);
    gf_synth_set_param(&s, GF_P_MASTER_HPF_HZ, 95.0f);
    gf_synth_set_param(&s, GF_P_MASTER_TILT_DB, 4.5f);
    gf_synth_set_param(&s, GF_P_MASTER_LIMITER_ON, 1.0f);
    gf_synth_set_param(&s, GF_P_MASTER_LIMITER_CEIL, -4.0f);
    gf_synth_set_param(&s, GF_P_MASTER_LIMITER_DRIVE, 12.0f);

    float ceil_lin = powf(10.0f, -4.0f / 20.0f);
    float buf[2048];
    gf_synth_note_on(&s, 48, 1.0f);
    gf_synth_note_on(&s, 55, 1.0f);
    gf_synth_note_on(&s, 60, 1.0f);
    gf_synth_note_on(&s, 64, 1.0f);
    gf_synth_note_on(&s, 67, 1.0f);
    gf_synth_note_on(&s, 72, 1.0f);

    float max_peak = 0.0f;
    float strongest_gr = 0.0f;
    for (int b = 0; b < 12; ++b) {
        gf_synth_render_block(&s, buf, 1024);
        GFAudioTelemetry bt;
        gf_synth_get_telemetry(&s, &bt);
        if (bt.master_meters.limiter_gr_db < strongest_gr) strongest_gr = bt.master_meters.limiter_gr_db;
        for (int i = 0; i < 2048; ++i) {
            GF_ASSERT(isfinite(buf[i]));
            float a = fabsf(buf[i]);
            if (a > max_peak) max_peak = a;
        }
    }
    GF_ASSERT(max_peak <= ceil_lin + 1e-4f);
    GF_ASSERT(strongest_gr < -0.5f);

    GFAudioTelemetry tel;
    gf_synth_get_telemetry(&s, &tel);
    GF_ASSERT(tel.master_meters.stereo_corr >= -1.0f && tel.master_meters.stereo_corr <= 1.0f);
    GF_ASSERT(tel.master_meters.lufs_momentary > -40.0f && tel.master_meters.lufs_momentary <= 6.0f);
    GF_ASSERT(tel.master_meters.lufs_short > -50.0f && tel.master_meters.lufs_short <= 6.0f);
    GF_ASSERT(tel.master_meters.true_peak_db <= -3.8f);

    /* Test limiter bypass path and negative tilt EQ */
    gf_synth_set_param(&s, GF_P_MASTER_LIMITER_ON, 0.0f);
    gf_synth_set_param(&s, GF_P_MASTER_TILT_DB, -4.5f);
    gf_synth_render_block(&s, buf, 1024);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MASTER_LIMITER_ON), 0.0f, 1e-5f);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MASTER_HPF_HZ), 95.0f, 1e-3f);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MASTER_TILT_DB), -4.5f, 1e-3f);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MASTER_LIMITER_CEIL), -4.0f, 1e-3f);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MASTER_LIMITER_DRIVE), 12.0f, 1e-3f);

    /* Direct dj_master extreme drive test to hit hard ceiling clamp & null safety */
    GFDjMasterState dm;
    GFDjMasterParams dp;
    gf_dj_master_params_default(&dp);
    GF_ASSERT(gf_dj_master_init(&dm, 44100.0f));
    dp.limiter_ceil_db = -3.0f;
    dp.limiter_drive_db = 12.0f;
    float ol = 0.0f, or_ = 0.0f;
    gf_dj_master_process_sample(&dm, &dp, 120.0f, 5.0f, -5.0f, &ol, &or_);
    GF_ASSERT(fabsf(ol) <= powf(10.0f, -3.0f / 20.0f) + 1e-4f);
    gf_dj_master_destroy(&dm);

    gf_dj_master_params_default(NULL);
    GF_ASSERT(!gf_dj_master_init(NULL, 44100.0f));
    gf_dj_master_destroy(NULL);
    gf_dj_master_reset(NULL);
    gf_dj_master_update_meters(NULL, NULL);

    gf_synth_destroy(&s);
}

static void test_tier2_master_clock_tap_and_nudge(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 505u);

    /* Tap tempo: 4 taps spaced 0.5s apart -> 120 BPM */
    gf_clock_tap(&s.clock, 1.0);
    gf_clock_tap(&s.clock, 1.5);
    gf_clock_tap(&s.clock, 2.0);
    float bpm = gf_clock_tap(&s.clock, 2.5);
    GF_ASSERT_NEAR(bpm, 120.0f, 0.25f);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_CLOCK_BPM), 120.0f, 0.25f);

    /* Stale tap gap (>2.5s) resets tap history cleanly */
    float bpm_same = gf_clock_tap(&s.clock, 10.0);
    GF_ASSERT_NEAR(bpm_same, 120.0f, 0.25f);

    /* Set BPM via clock.bpm syncs seq.bpm and vice versa */
    GF_ASSERT(gf_synth_set_param(&s, GF_P_CLOCK_BPM, 134.0f));
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_SEQ_BPM), 134.0f, 0.1f);
    GF_ASSERT(gf_synth_set_param(&s, GF_P_SEQ_BPM, 96.0f));
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_CLOCK_BPM), 96.0f, 0.1f);
    GF_ASSERT(gf_synth_param_from_name("clock.bpm") == GF_P_CLOCK_BPM);

    /* Beat nudge smoothly shifts beat phase without discontinuous glitch */
    float buf[1024];
    gf_synth_render_block(&s, buf, 512);
    float b_before = s.clock.beat_phase;
    gf_clock_nudge(&s.clock, 0.12f);
    gf_synth_render_block(&s, buf, 512);
    gf_clock_nudge(&s.clock, -0.06f);
    gf_synth_render_block(&s, buf, 512);

    GFAudioTelemetry tel;
    gf_synth_get_telemetry(&s, &tel);
    GF_ASSERT_NEAR(tel.bpm, 96.0f, 0.2f);
    GF_ASSERT(tel.beat_phase >= 0.0f && tel.beat_phase < 1.0f);
    GF_ASSERT(tel.bar_beat >= 0.0f && tel.bar_beat < 4.0f);
    GF_ASSERT(tel.beat_phase != b_before);

    /* Null / bounds safety */
    gf_clock_init(NULL, 44100.0f, 112.0f);
    gf_clock_set_bpm(NULL, 120.0f);
    gf_clock_nudge(NULL, 0.1f);
    GF_ASSERT_NEAR(gf_clock_tap(NULL, 1.0), 112.0f, 0.1f);
    gf_clock_get_info(NULL, NULL, NULL, NULL, NULL);
    gf_clock_step_sample(NULL);

    gf_synth_destroy(&s);
}

static void test_tier2_wav_recorder_and_stem_export(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 606u);
    gf_synth_set_param(&s, GF_P_MASTER_GAIN, 1.2f);
    gf_synth_note_on(&s, 57, 0.95f);

    GF_ASSERT(gf_wav_rec_start(&s.wav_rec, 44100u, 2u));
    GF_ASSERT(gf_wav_rec_is_recording(&s.wav_rec));

    float buf[2048];
    for (int i = 0; i < 10; ++i) {
        gf_synth_render_block(&s, buf, 1024);
    }
    gf_wav_rec_stop(&s.wav_rec);
    GF_ASSERT(!gf_wav_rec_is_recording(&s.wav_rec));
    GF_ASSERT(gf_wav_rec_frames(&s.wav_rec) == 10240u);
    GF_ASSERT(gf_wav_rec_seconds(&s.wav_rec) > 0.22f);

    /* Build WAV byte buffer and verify RIFF/WAVE header + non-zero PCM payload + gf_load_wav_memory decode */
    size_t wav_len = 0;
    uint8_t *wav = gf_wav_rec_build_wav_bytes(&s.wav_rec, &wav_len);
    GF_ASSERT(wav != NULL);
    GF_ASSERT(wav_len == 44u + 10240u * 4u);
    GF_ASSERT(memcmp(wav, "RIFF", 4) == 0);
    GF_ASSERT(memcmp(wav + 8, "WAVE", 4) == 0);
    GF_ASSERT(memcmp(wav + 36, "data", 4) == 0);

    int nonzero = 0;
    for (size_t i = 44; i < wav_len; i += 2) {
        int16_t smp = (int16_t)(wav[i] | (wav[i + 1] << 8));
        if (smp != 0) nonzero++;
    }
    GF_ASSERT(nonzero > 1000);

    GFAudioSample reloaded;
    GF_ASSERT(gf_load_wav_memory(wav, wav_len, &reloaded));
    GF_ASSERT(reloaded.channels == 2 && reloaded.frame_count == 10240u && reloaded.sample_rate == 44100u);
    gf_audio_sample_free(&reloaded);
    free(wav);

    /* Save to file and check disk write */
    const char *tmp_wav = "/tmp/gf_test_stem_export.wav";
    GF_ASSERT(gf_wav_rec_save_file(&s.wav_rec, tmp_wav));

    /* Clear & null safety */
    gf_wav_rec_clear(&s.wav_rec);
    GF_ASSERT(gf_wav_rec_frames(&s.wav_rec) == 0u);
    GF_ASSERT(!gf_wav_rec_save_file(&s.wav_rec, tmp_wav));
    GF_ASSERT(!gf_wav_rec_start(NULL, 44100u, 2u));
    GF_ASSERT(gf_wav_rec_build_wav_bytes(NULL, &wav_len) == NULL);
    gf_wav_rec_stop(NULL);
    gf_wav_rec_clear(NULL);
    gf_wav_rec_destroy(NULL);

    gf_synth_destroy(&s);
}

static GFGLuint g_pro_gid = 0;
static GFGLuint GF_APIENTRY mp_id(void) { return ++g_pro_gid; }
static GFGLuint GF_APIENTRY mp_sh(GFGLenum t) { (void)t; return ++g_pro_gid; }
static void GF_APIENTRY mp_ss(GFGLuint s, GFGLsizei c, const char *const *str, const GFGLint *l) { (void)s;(void)c;(void)str;(void)l; }
static void GF_APIENTRY mp_u1(GFGLuint x) { (void)x; }
static void GF_APIENTRY mp_iv(GFGLuint s, GFGLenum p, GFGLint *o) { (void)s;(void)p; *o = 1; }
static void GF_APIENTRY mp_log(GFGLuint s, GFGLsizei m, GFGLsizei *l, char *b) { (void)s;(void)m;(void)l; b[0] = 0; }
static void GF_APIENTRY mp_att(GFGLuint p, GFGLuint s) { (void)p;(void)s; }
static GFGLint GF_APIENTRY mp_loc(GFGLuint p, const char *n) { (void)p;(void)n; return 0; }
static void GF_APIENTRY mp_f1(GFGLint l, float a) { (void)l;(void)a; }
static void GF_APIENTRY mp_i1(GFGLint l, GFGLint a) { (void)l;(void)a; }
static void GF_APIENTRY mp_f2(GFGLint l, float a, float b) { (void)l;(void)a;(void)b; }
static void GF_APIENTRY mp_f3(GFGLint l, float a, float b, float c) { (void)l;(void)a;(void)b;(void)c; }
static void GF_APIENTRY mp_f4(GFGLint l, float a, float b, float c, float d) { (void)l;(void)a;(void)b;(void)c;(void)d; }
static void GF_APIENTRY mp_m4(GFGLint l, GFGLsizei c, GFGLboolean t, const float *v) { (void)l;(void)c;(void)t;(void)v; }
static void GF_APIENTRY mp_gen(GFGLsizei n, GFGLuint *ids) { for (GFGLsizei i = 0; i < n; ++i) ids[i] = ++g_pro_gid; }
static void GF_APIENTRY mp_del(GFGLsizei n, const GFGLuint *ids) { (void)n;(void)ids; }
static void GF_APIENTRY mp_bt(GFGLenum t, GFGLuint id) { (void)t;(void)id; }
static void GF_APIENTRY mp_bd(GFGLenum t, GFGLsizeiptr s, const void *d, GFGLenum u) { (void)t;(void)s;(void)d;(void)u; }
static void GF_APIENTRY mp_vp(GFGLuint i, GFGLint s, GFGLenum t, GFGLboolean n, GFGLsizei st, const void *p) { (void)i;(void)s;(void)t;(void)n;(void)st;(void)p; }
static void GF_APIENTRY mp_ti(GFGLenum t, GFGLint l, GFGLint i, GFGLsizei w, GFGLsizei h, GFGLint b, GFGLenum f, GFGLenum ty, const void *d) { (void)t;(void)l;(void)i;(void)w;(void)h;(void)b;(void)f;(void)ty;(void)d; }
static void GF_APIENTRY mp_tp(GFGLenum t, GFGLenum p, GFGLint v) { (void)t;(void)p;(void)v; }
static void GF_APIENTRY mp_vw(GFGLint x, GFGLint y, GFGLsizei w, GFGLsizei h) { (void)x;(void)y;(void)w;(void)h; }
static void GF_APIENTRY mp_bf(GFGLenum s, GFGLenum d) { (void)s;(void)d; }
static void GF_APIENTRY mp_cc(float r, float g, float b, float a) { (void)r;(void)g;(void)b;(void)a; }
static void GF_APIENTRY mp_de(GFGLenum m, GFGLsizei c, GFGLenum t, const void *p) { (void)m;(void)c;(void)t;(void)p; }
static void GF_APIENTRY mp_da(GFGLenum m, GFGLint f, GFGLsizei c) { (void)m;(void)f;(void)c; }
static void GF_APIENTRY mp_rp(GFGLint x, GFGLint y, GFGLsizei w, GFGLsizei h, GFGLenum f, GFGLenum t, void *px) {
    (void)x;(void)y;(void)f;(void)t; memset(px, 0x44, (size_t)w * (size_t)h * 4u);
}

static GFGlApi make_mock_gl(void) {
    GFGlApi api = {
        .CreateShader = mp_sh, .ShaderSource = mp_ss, .CompileShader = mp_u1,
        .GetShaderiv = mp_iv, .GetShaderInfoLog = mp_log, .DeleteShader = mp_u1,
        .CreateProgram = mp_id, .AttachShader = mp_att, .LinkProgram = mp_u1,
        .GetProgramiv = mp_iv, .GetProgramInfoLog = mp_log, .DeleteProgram = mp_u1,
        .UseProgram = mp_u1, .GetUniformLocation = mp_loc,
        .Uniform1f = mp_f1, .Uniform1i = mp_i1, .Uniform2f = mp_f2, .Uniform3f = mp_f3, .Uniform4f = mp_f4, .UniformMatrix4fv = mp_m4,
        .GenVertexArrays = mp_gen, .BindVertexArray = mp_u1, .DeleteVertexArrays = mp_del,
        .GenBuffers = mp_gen, .BindBuffer = mp_bt, .BufferData = mp_bd, .DeleteBuffers = mp_del,
        .EnableVertexAttribArray = mp_u1, .VertexAttribPointer = mp_vp,
        .GenTextures = mp_gen, .BindTexture = mp_bt, .TexImage2D = mp_ti, .TexParameteri = mp_tp,
        .DeleteTextures = mp_del, .ActiveTexture = mp_u1,
        .Viewport = mp_vw, .Enable = mp_u1, .Disable = mp_u1, .BlendFunc = mp_bf,
        .ClearColor = mp_cc, .Clear = mp_u1, .DrawElements = mp_de, .DrawArrays = mp_da, .ReadPixels = mp_rp
    };
    return api;
}

static void test_tier2_app_pro_commands_and_midi(void) {
    GFGlApi gl = make_mock_gl();
    GFAppConfig cfg;
    gf_app_config_default(&cfg);
    cfg.assets_dir = "assets";
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;

    GFApp app;
    GF_ASSERT(gf_app_init(&app, &cfg, &gl, false));
    gf_app_set_input_mode(&app, GF_INPUT_DESKTOP);

    /* Exercise MIDI dispatch (Note On/Off, CC64 sustain, Poly AT, Channel AT, Pitch Bend) */
    gf_app_handle_midi(&app, 0x90, 60, 110);
    gf_app_handle_midi(&app, 0xB0, 64, 127);
    gf_app_handle_midi(&app, 0xA0, 60, 96);
    gf_app_handle_midi(&app, 0xD0, 88, 0);
    gf_app_handle_midi(&app, 0xE0, 0, 112);
    gf_app_handle_midi(&app, 0x80, 60, 0);
    gf_app_handle_midi(&app, 0xB0, 64, 0);

    /* Exercise E2E script commands: CLOCK_TAP, CLOCK_NUDGE, WAV_REC, MIDI, POINTER wheel, PRO_ACTION */
    const char *script_path = "/tmp/gf_tier2_e2e_unit.txt";
    FILE *fp = fopen(script_path, "wb");
    GF_ASSERT(fp != NULL);
    fprintf(fp,
        "CLOCK_TAP 1.0\n"
        "CLOCK_TAP 1.5\n"
        "CLOCK_TAP 2.0\n"
        "CLOCK_NUDGE 0.05\n"
        "WAV_REC start\n"
        "STEP 4 0.02\n"
        "WAV_REC stop\n"
        "MIDI 176 64 127\n"
        "MIDI 176 64 0\n"
        "POINTER wheel 640 360 1.0\n"
        "PRO_ACTION preset:ab_toggle\n"
        "PRO_ACTION mutator:lock:osc\n"
        "WAV_REC clear\n");
    fclose(fp);
    GF_ASSERT(gf_app_run_e2e_script(&app, script_path));

    char exported[32768];
    GF_ASSERT(gf_lua_pro_action(&app.lua, "preset:export", exported, sizeof(exported)));
    GF_ASSERT(strstr(exported, "Gen.apply_patch(patch)") != NULL);

    char status[4096];
    gf_app_get_status_json(&app, status, sizeof(status));
    GF_ASSERT(strstr(status, "\"bpm\":") != NULL);
    GF_ASSERT(strstr(status, "\"wavRecSec\":") != NULL);
    GF_ASSERT(strstr(status, "\"lufsShort\":") != NULL);
    GF_ASSERT(strstr(status, "\"stereoCorr\":") != NULL);
    GF_ASSERT(strstr(status, "\"limiterGrDb\":") != NULL);
    GF_ASSERT(strstr(status, "\"mpe\":") != NULL);
    GF_ASSERT(strstr(status, "\"sceneMask\":") != NULL);

    /* Exercise MPE MIDI routing through gf_app_handle_midi */
    gf_synth_set_param(&app.synth, GF_P_MIDI_MPE_ENABLED, 1.0f);
    gf_app_handle_midi(&app, 0x92, 60, 110);
    gf_app_handle_midi(&app, 0xE2, 0, 120);
    gf_app_handle_midi(&app, 0xB2, 74, 108);
    gf_app_handle_midi(&app, 0xD2, 95, 0);
    gf_app_step(&app, 0.02f, true);
    gf_app_handle_midi(&app, 0x82, 60, 0);
    gf_synth_set_param(&app.synth, GF_P_MIDI_MPE_ENABLED, 0.0f);

    gf_app_destroy(&app);
}

static void test_tier3_mpe_per_channel_expression(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 707u);
    GF_ASSERT(gf_synth_set_param(&s, GF_P_MIDI_MPE_ENABLED, 1.0f));
    GF_ASSERT(gf_synth_set_param(&s, GF_P_MIDI_MPE_BEND_RANGE, 48.0f));
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MIDI_MPE_ENABLED), 1.0f, 1e-5f);
    GF_ASSERT_NEAR(gf_synth_get_param(&s, GF_P_MIDI_MPE_BEND_RANGE), 48.0f, 1e-3f);

    GF_ASSERT(gf_synth_note_on_ch(&s, 2, 60, 0.90f));
    GF_ASSERT(gf_synth_note_on_ch(&s, 3, 60, 0.90f));
    GF_ASSERT(gf_synth_mpe_pitch_bend(&s, 2, 0.5f)); /* +24 semitones on ch 2 only */
    GF_ASSERT(gf_synth_mpe_timbre(&s, 2, 0.85f));
    GF_ASSERT(gf_synth_mpe_pressure(&s, 2, 0.75f));

    float buf[1024];
    gf_synth_render_block(&s, buf, 512);
    GF_ASSERT(buf_rms(buf, 512) > 0.005f);

    int found_ch2 = 0, found_ch3 = 0;
    for (int i = 0; i < GF_MAX_VOICES; ++i) {
        if (!s.voices[i].active) continue;
        if (s.voices[i].midi_channel == 2) {
            found_ch2++;
            GF_ASSERT_NEAR(s.voices[i].mpe_pitch_bend, 24.0f, 0.1f);
            GF_ASSERT_NEAR(s.voices[i].mpe_timbre, 0.85f, 1e-4f);
            GF_ASSERT_NEAR(s.voices[i].aftertouch, 0.75f, 1e-4f);
        } else if (s.voices[i].midi_channel == 3) {
            found_ch3++;
            GF_ASSERT_NEAR(s.voices[i].mpe_pitch_bend, 0.0f, 1e-4f);
            GF_ASSERT_NEAR(s.voices[i].mpe_timbre, 0.0f, 1e-4f);
        }
    }
    GF_ASSERT(found_ch2 == 1 && found_ch3 == 1);

    GF_ASSERT(gf_synth_note_off_ch(&s, 2, 60));
    GF_ASSERT(gf_synth_note_off_ch(&s, 3, 60));
    gf_synth_render_block(&s, buf, 256);

    /* Bounds & null safety */
    GF_ASSERT(!gf_synth_note_on_ch(NULL, 1, 60, 0.8f));
    GF_ASSERT(!gf_synth_note_on_ch(&s, 16, 60, 0.8f));
    GF_ASSERT(!gf_synth_note_off_ch(&s, -1, 60));
    GF_ASSERT(!gf_synth_mpe_pitch_bend(&s, 16, 0.5f));
    GF_ASSERT(!gf_synth_mpe_timbre(NULL, 2, 0.5f));
    GF_ASSERT(!gf_synth_mpe_pressure(&s, -1, 0.5f));

    gf_synth_destroy(&s);
}

static void test_tier3_wav_import_24bit_and_sample_slot(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 808u);

    /* Build a valid 24-bit signed mono PCM WAV in memory (256 frames of 440 Hz sine) */
    uint32_t frames = 256u;
    uint32_t data_sz = frames * 3u;
    size_t wav_sz = 44u + data_sz;
    uint8_t *wav24 = (uint8_t *)calloc(1, wav_sz);
    GF_ASSERT(wav24 != NULL);
    memcpy(wav24, "RIFF", 4);
    uint32_t riff_sz = (uint32_t)(wav_sz - 8u);
    memcpy(wav24 + 4, &riff_sz, 4);
    memcpy(wav24 + 8, "WAVEfmt ", 8);
    uint32_t fmt_sz = 16u;
    uint16_t audio_fmt = 1u, chans = 1u, bits = 24u, align = 3u;
    uint32_t sr = 44100u, br = sr * align;
    memcpy(wav24 + 16, &fmt_sz, 4);
    memcpy(wav24 + 20, &audio_fmt, 2);
    memcpy(wav24 + 22, &chans, 2);
    memcpy(wav24 + 24, &sr, 4);
    memcpy(wav24 + 28, &br, 4);
    memcpy(wav24 + 32, &align, 2);
    memcpy(wav24 + 34, &bits, 2);
    memcpy(wav24 + 36, "data", 4);
    memcpy(wav24 + 40, &data_sz, 4);
    for (uint32_t i = 0; i < frames; ++i) {
        double v = sin(2.0 * 3.141592653589793 * 440.0 * (double)i / 44100.0);
        int32_t q = (int32_t)(v * 8000000.0);
        wav24[44 + i * 3 + 0] = (uint8_t)(q & 0xFF);
        wav24[44 + i * 3 + 1] = (uint8_t)((q >> 8) & 0xFF);
        wav24[44 + i * 3 + 2] = (uint8_t)((q >> 16) & 0xFF);
    }

    GF_ASSERT(gf_synth_load_wav_memory(&s, 0, wav24, wav_sz, "DropBell24.wav", 0));
    GF_ASSERT(strcmp(gf_synth_sample_name(&s, 0), "DropBell24.wav") == 0);
    GF_ASSERT(strcmp(gf_synth_sample_name(&s, 99), "") == 0);
    GF_ASSERT(!gf_synth_load_wav_memory(&s, 0, wav24, 10, "Bad", 0));
    GF_ASSERT(!gf_synth_load_wav_memory(NULL, 0, wav24, wav_sz, "Null", 0));
    free(wav24);

    /* Trigger note 60 and verify dropped 24-bit WAV renders finite non-zero audio */
    float buf[1024];
    gf_synth_note_on(&s, 60, 0.95f);
    for (int b = 0; b < 4; ++b) gf_synth_render_block(&s, buf, 512);
    GF_ASSERT(buf_rms(buf, 512) > 0.005f);
    for (int i = 0; i < 1024; ++i) GF_ASSERT(isfinite(buf[i]));

    gf_synth_destroy(&s);
}

static void test_tier3_dual_preset_morph_and_8_scenes(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 909u);

    /* Configure Slot A (Dark) and Slot B (Bright) */
    gf_synth_set_param(&s, (GFParamId)(GF_P_CH_BASE + 22), 400.0f);
    gf_synth_set_param(&s, GF_P_REVERB_MIX, 0.10f);
    GF_ASSERT(gf_synth_morph_store_a(&s, "Dark A"));

    gf_synth_set_param(&s, (GFParamId)(GF_P_CH_BASE + 22), 10400.0f);
    gf_synth_set_param(&s, GF_P_REVERB_MIX, 0.90f);
    GF_ASSERT(gf_synth_morph_store_b(&s, "Bright B"));

    GF_ASSERT(gf_synth_set_param(&s, GF_P_MORPH_AB_ENABLED, 1.0f));
    GF_ASSERT(gf_synth_set_param(&s, GF_P_MORPH_AB, 0.5f));
    GF_ASSERT(gf_synth_set_param(&s, GF_P_MORPH_SCENE_TIME, 0.05f));

    gf_synth_note_on(&s, 55, 0.90f);
    float buf[1024];
    for (int step = 0; step <= 4; ++step) {
        gf_synth_set_param(&s, GF_P_MORPH_AB, (float)step * 0.25f);
        gf_synth_render_block(&s, buf, 512);
        for (int i = 0; i < 1024; ++i) GF_ASSERT(isfinite(buf[i]));
    }
    GF_ASSERT(buf_rms(buf, 512) > 0.005f);
    gf_synth_set_param(&s, GF_P_MORPH_AB_ENABLED, 0.0f);

    /* Store all 8 morphable scene snapshots with distinct filter cutoffs */
    for (int sc = 0; sc < 8; ++sc) {
        gf_synth_set_param(&s, (GFParamId)(GF_P_CH_BASE + 22), 500.0f + (float)sc * 1000.0f);
        GF_ASSERT(gf_synth_morph_store_scene(&s, sc, "Scene"));
    }

    /* Instant recall Scene 0 -> 500 Hz */
    GF_ASSERT(gf_synth_morph_recall_scene(&s, 0, 0.0f));
    GF_ASSERT_NEAR(gf_synth_get_param(&s, (GFParamId)(GF_P_CH_BASE + 22)), 500.0f, 1.0f);

    /* Smooth glide recall Scene 7 (7500 Hz) over 0.04s */
    GF_ASSERT(gf_synth_morph_recall_scene(&s, 7, 0.04f));
    gf_synth_render_block(&s, buf, 512); /* Mid-glide */
    float mid_cut = gf_synth_get_param(&s, (GFParamId)(GF_P_CH_BASE + 22));
    GF_ASSERT(mid_cut > 550.0f && mid_cut < 7450.0f);
    for (int b = 0; b < 6; ++b) gf_synth_render_block(&s, buf, 512); /* Finish glide */
    GF_ASSERT_NEAR(gf_synth_get_param(&s, (GFParamId)(GF_P_CH_BASE + 22)), 7500.0f, 2.0f);

    bool ab_en = false, has_a = false, has_b = false;
    float ab_pos = 0.0f;
    int act_sc = -1;
    uint8_t mask = 0;
    gf_synth_morph_get_info(&s, &ab_en, &ab_pos, &has_a, &has_b, &act_sc, &mask);
    GF_ASSERT(!ab_en && has_a && has_b && act_sc == 7 && mask == 0xFFu);

    /* Null / bounds safety */
    GF_ASSERT(!gf_synth_morph_store_a(NULL, "A"));
    GF_ASSERT(!gf_synth_morph_store_b(NULL, "B"));
    GF_ASSERT(!gf_synth_morph_store_scene(&s, 9, "Bad"));
    GF_ASSERT(!gf_synth_morph_recall_scene(&s, -1, 0.1f));
    gf_synth_morph_get_info(NULL, &ab_en, &ab_pos, &has_a, &has_b, &act_sc, &mask);

    gf_synth_destroy(&s);
}

int main(void) {
    GF_RUN_TEST(test_tier1_fx_tail_spillover);
    GF_RUN_TEST(test_tier1_dj_bipolar_filter_and_stage_pads);
    GF_RUN_TEST(test_tier1_sustain_pitch_bend_and_aftertouch);
    GF_RUN_TEST(test_tier1_mastering_strip_limiter_and_lufs);
    GF_RUN_TEST(test_tier2_master_clock_tap_and_nudge);
    GF_RUN_TEST(test_tier2_wav_recorder_and_stem_export);
    GF_RUN_TEST(test_tier2_app_pro_commands_and_midi);
    GF_RUN_TEST(test_tier3_mpe_per_channel_expression);
    GF_RUN_TEST(test_tier3_wav_import_24bit_and_sample_slot);
    GF_RUN_TEST(test_tier3_dual_preset_morph_and_8_scenes);
    GF_TEST_SUMMARY();
}
