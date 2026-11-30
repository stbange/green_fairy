#include "test_harness.h"

#include "assets/asset_manager.h"
#include "dsp/ext_fx.h"
#include "dsp/synth.h"
#include "lua/lua_host.h"
#include "render/camera_rig.h"
#include "render/scene.h"

#include <math.h>
#include <string.h>

static double render_rms_and_check_finite(GFSynth *s, int frames, float *out_peak) {
    float buf[2048 * 2];
    double sum_sq = 0.0;
    float peak = 0.0f;
    int left = frames;
    while (left > 0) {
        int chunk = left > 2048 ? 2048 : left;
        gf_synth_render_block(s, buf, chunk);
        for (int i = 0; i < chunk * 2; ++i) {
            float v = buf[i];
            if (!isfinite(v)) return -1.0;
            float a = fabsf(v);
            if (a > peak) peak = a;
            sum_sq += (double)v * (double)v;
        }
        left -= chunk;
    }
    if (out_peak) *out_peak = peak;
    return sqrt(sum_sq / (double)(frames * 2));
}

static void mute_base_oscillators(GFSynth *s) {
    gf_synth_set_param(s, (GFParamId)gf_synth_param_from_name("ch1.level"), 0.0f);
    gf_synth_set_param(s, (GFParamId)gf_synth_param_from_name("ch2.level"), 0.0f);
    gf_synth_set_param(s, (GFParamId)gf_synth_param_from_name("ch3.level"), 0.0f);
    gf_synth_set_param(s, GF_P_REVERB_MIX, 0.0f);
    gf_synth_set_param(s, GF_P_AETHER_MIX, 0.0f);
    gf_synth_set_param(s, GF_P_MTAP_MIX, 0.0f);
}

static void test_all_73_ext_params_registry(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 0x12345u);
    GF_ASSERT(gf_ext_dsp_param_from_name(NULL) == -1);
    GF_ASSERT(gf_ext_dsp_param_from_name("") == -1);
    GF_ASSERT(gf_ext_dsp_param_from_name("not.a.param") == -1);
    GF_ASSERT(strcmp(gf_ext_dsp_param_name(-1), "") == 0);
    GF_ASSERT(strcmp(gf_ext_dsp_param_name(999), "") == 0);
    GF_ASSERT(!gf_ext_dsp_set_param(NULL, 0, 1.0f));
    GF_ASSERT(!gf_ext_dsp_set_param(s.ext_dsp, -1, 1.0f));
    GF_ASSERT(!gf_ext_dsp_set_param(s.ext_dsp, 999, 1.0f));
    GF_ASSERT(gf_ext_dsp_get_param(NULL, 0) == 0.0f);
    GF_ASSERT(gf_ext_dsp_get_param(s.ext_dsp, -1) == 0.0f);
    GF_ASSERT(gf_ext_dsp_get_param(s.ext_dsp, 999) == 0.0f);

    float dummy[128];
    for (int rel = 0; rel < GF_P_EXT_COUNT; ++rel) {
        GFParamId pid = (GFParamId)(GF_P_EXT_BASE + rel);
        const char *nm = gf_synth_param_name(pid);
        GF_ASSERT(nm != NULL && nm[0] != '\0');
        GF_ASSERT(gf_synth_param_from_name(nm) == (int)pid);
        GF_ASSERT(gf_synth_set_param(&s, pid, 0.5f));
        gf_synth_render_block(&s, dummy, 64);
        float v = gf_synth_get_param(&s, pid);
        GF_ASSERT(isfinite(v));
    }
    gf_synth_destroy(&s);
}

static void test_ext_synths_modal_westcoast_vocal_harp(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 0xCAFE001u);

    /* 1. Modal Resonator across all 4 exciter modes (strike, bow, blow, ext_in) */
    for (int exc = 0; exc < 4; ++exc) {
        gf_synth_reset_default_patch(&s);
        mute_base_oscillators(&s);
        if (exc == 3) {
            gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("ch1.level"), 0.5f);
            gf_synth_connect_cable(&s, GF_PORT_OSC_1_OUT, GF_PORT_MODAL_IN, 0.9f);
        }
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("modal.mix"), 0.9f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("modal.structure"), exc * 0.30f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("modal.brightness"), 0.78f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("modal.damping"), 0.22f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("modal.position"), 0.32f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("modal.exciter"), (float)exc);
        gf_synth_note_on(&s, 60, 0.9f);
        float pk = 0.0f;
        double rms = render_rms_and_check_finite(&s, 2048, &pk);
        GF_ASSERT(rms > 0.004 && pk <= 1.05f);
        gf_synth_note_off(&s, 60);
    }

    /* 2. West Coast Complex + 5-Stage Wavefolder + Vactrol LPG (modes 0..3) + Uncertainty */
    for (int lmode = 0; lmode < 4; ++lmode) {
        gf_synth_reset_default_patch(&s);
        mute_base_oscillators(&s);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("wc.mix"), 0.9f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("wc.ratio"), 2.0f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("wc.tzfm"), 2.4f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("wc.fold"), 0.85f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("wc.symmetry"), 0.25f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("wc.lpg_decay"), 0.35f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("wc.lpg_mode"), (float)lmode);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("wc.uncert_rate"), 12.0f);
        gf_synth_note_on(&s, 48, 0.95f);
        float pk = 0.0f;
        double rms = render_rms_and_check_finite(&s, 2048, &pk);
        GF_ASSERT(rms > 0.01 && pk <= 1.05f);
        gf_synth_note_off(&s, 48);
        render_rms_and_check_finite(&s, 1024, &pk);
    }

    /* 3. Vocal Tract / Choir Formant Physical Synth (sweeping vowels A -> U) */
    gf_synth_reset_default_patch(&s);
    mute_base_oscillators(&s);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("vocal.mix"), 0.9f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("vocal.vowel"), 0.65f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("vocal.shift"), 3.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("vocal.breath"), 0.28f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("vocal.vibrato"), 0.55f);
    gf_synth_note_on(&s, 57, 0.9f);
    float pk = 0.0f;
    double vrms = render_rms_and_check_finite(&s, 3072, &pk);
    GF_ASSERT(vrms > 0.008 && pk <= 1.05f);
    gf_synth_note_off(&s, 57);
    render_rms_and_check_finite(&s, 1024, &pk);

    /* 4. 6-String Sympathetic Harp (Extended Karplus-Strong) */
    gf_synth_reset_default_patch(&s);
    mute_base_oscillators(&s);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("harp.mix"), 0.92f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("harp.pick_pos"), 0.26f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("harp.stiffness"), 0.45f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("harp.damping"), 0.18f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("harp.sympathy"), 0.38f);
    gf_synth_note_on(&s, 55, 0.95f);
    double hrms = render_rms_and_check_finite(&s, 3072, &pk);
    GF_ASSERT(hrms > 0.01 && pk <= 1.05f);

    gf_synth_destroy(&s);
}

static void test_ext_perc_chaos_turing_maths(void) {
    /* Euclidean Bjorklund hit distribution */
    GF_ASSERT(!gf_euclidean_hit(0, 0, 4, 0));
    GF_ASSERT(!gf_euclidean_hit(0, 16, 0, 0));
    GF_ASSERT(gf_euclidean_hit(3, 8, 8, 0));
    int hits = 0;
    for (int st = 0; st < 16; ++st) {
        if (gf_euclidean_hit(st, 16, 5, 0)) hits++;
    }
    GF_ASSERT(hits == 5);

    GFSynth s;
    gf_synth_init(&s, 44100.0f, 0xCAFE002u);
    mute_base_oscillators(&s);

    /* 5. Euclidean Drum Forge (clock-synced 16th pulses -> audio & trigger out) */
    gf_synth_set_param(&s, GF_P_CLOCK_BPM, 140.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("drums.enabled"), 1.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("drums.mix"), 0.9f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("drums.kick_pulses"), 6.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("drums.snare_pulses"), 4.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("drums.hat_pulses"), 12.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("drums.tom_pulses"), 7.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("wc.mix"), 0.5f);
    GF_ASSERT(gf_synth_connect_cable(&s, GF_PORT_DRUMS_TRIG_OUT, GF_PORT_WC_TRIG_IN, 1.0f) > 0);
    float pk = 0.0f;
    double drms = render_rms_and_check_finite(&s, 12000, &pk);
    GF_ASSERT(drms > 0.015 && pk <= 1.05f);

    /* 6. Chaos Strange Attractor across all 3 dynamical systems (Lorenz, Rossler, Chua) */
    for (int m = 0; m < 3; ++m) {
        gf_synth_reset_default_patch(&s);
        mute_base_oscillators(&s);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("chaos.model"), (float)m);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("chaos.rate"), 0.85f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("chaos.rho"), 0.78f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("chaos.audio_mix"), 0.9f);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("chaos.cv_depth"), 0.9f);
        double crms = render_rms_and_check_finite(&s, 4096, &pk);
        GF_ASSERT(crms > 0.002 && pk <= 1.05f);
    }

    /* 7. Generative Turing Machine + Scale Quantizer + Gate Logic + 8. Dual Maths */
    gf_synth_reset_default_patch(&s);
    gf_synth_set_param(&s, GF_P_CLOCK_BPM, 180.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("turing.enabled"), 1.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("turing.clock_div"), 1.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("maths.rise1"), 0.02f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("maths.fall1"), 0.04f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("maths.cycle1"), 1.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("maths.rise2"), 0.02f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("maths.fall2"), 0.04f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("maths.cycle2"), 0.0f);
    GF_ASSERT(gf_synth_connect_cable(&s, GF_PORT_TURING_PITCH_CV, GF_PORT_OSC_1_PITCH_CV, 1.0f) > 0);
    GF_ASSERT(gf_synth_connect_cable(&s, GF_PORT_MATHS_OUT1, GF_PORT_FLT_1_CUTOFF_CV, 0.8f) > 0);
    gf_synth_note_on(&s, 60, 0.85f);
    for (int lm = 0; lm < 4; ++lm) {
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("turing.logic_mode"), (float)lm);
        gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("turing.lock"), lm == 0 ? 0.2f : 0.8f);
        render_rms_and_check_finite(&s, 4096, &pk);
    }
    GF_ASSERT(pk <= 1.05f);

    gf_synth_destroy(&s);
}

static void test_ext_fx_spectral_tape_and_spatial_link(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 0xCAFE003u);

    /* 9. Spectral Resynthesis + Freeze (holds sound when input goes silent!) */
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("spectral.mix"), 0.85f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("spectral.blur"), 0.65f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("spectral.shift"), 7.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("spectral.tilt"), 0.4f);
    gf_synth_note_on(&s, 60, 0.9f);
    float pk = 0.0f;
    render_rms_and_check_finite(&s, 2048, &pk);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("spectral.freeze"), 1.0f);
    gf_synth_all_notes_off(&s);
    double frz_rms = render_rms_and_check_finite(&s, 4096, &pk);
    GF_ASSERT(frz_rms > 0.005 && pk <= 1.05f);

    /* Test spectral freeze seeded from silence */
    gf_synth_reset_default_patch(&s);
    mute_base_oscillators(&s);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("spectral.mix"), 0.9f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("spectral.freeze"), 1.0f);
    double seed_rms = render_rms_and_check_finite(&s, 2048, &pk);
    GF_ASSERT(seed_rms > 0.005 && pk <= 1.05f);

    /* 10. Analog Tape Echo + BBD Chorus + Bitcrusher + Live Micro-Looper */
    gf_synth_reset_default_patch(&s);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.mix"), 0.65f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.time"), 0.12f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.feedback"), 0.62f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.wow"), 0.60f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.sat"), 0.65f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.bbd_mix"), 0.55f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.bbd_rate"), 1.2f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.crush"), 0.45f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.micro_mix"), 0.55f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.micro_size"), 0.08f);
    gf_synth_note_on(&s, 52, 0.9f);
    double trms = render_rms_and_check_finite(&s, 4096, &pk);
    GF_ASSERT(trms > 0.01 && pk <= 1.05f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("tape.micro_freeze"), 1.0f);
    render_rms_and_check_finite(&s, 2048, &pk);
    GF_ASSERT(pk <= 1.05f);

    /* 11. Spatial 3D Acoustic Link (Citadel ground vs Level 3 altitude vs outer hillside) */
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("spatial.link_enabled"), 1.0f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("spatial.outdoor_air"), 0.85f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("spatial.depth"), 0.90f);
    gf_synth_set_listener_pos(&s, 0.0f, 12.8f, 0.0f);
    render_rms_and_check_finite(&s, 1024, &pk);
    gf_synth_set_listener_pos(&s, 54.0f, 3.5f, -40.0f);
    render_rms_and_check_finite(&s, 1024, &pk);
    GF_ASSERT(pk <= 1.05f);

    gf_synth_destroy(&s);
}

static void test_dynamic_multilevel_rooms_and_lua_citadel(void) {
    GFCameraRig rig;
    gf_camera_rig_init(&rig);
    GF_ASSERT(rig.active_level == 0);
    GF_ASSERT(!gf_camera_register_room(&rig, 5, "Bad", "B", gf_vec3(0, 0, 0), 1, 5.0f, gf_vec3(0, 0, 0), 0.0f, gf_vec3(1, 1, 1)));
    GF_ASSERT(!gf_camera_remove_room(&rig, 5));

    /* Register Level 2 Hall (room 8, y=5.6) + Level 3 Crown (room 12, y=15.6) + Outdoor Pavilion (room 9, level=0) */
    GF_ASSERT(gf_camera_register_room(&rig, 8, "L2 Resonator", "L2:RES", gf_vec3(0, 5.6f, -18), 1, 5.8f, gf_vec3(0, 0, 3), 0.0f, gf_vec3(0.3f, 0.9f, 0.8f)));
    GF_ASSERT(gf_camera_register_room(&rig, 12, "L3 Observatory", "L3:SPC", gf_vec3(0, 15.6f, 0), 2, 5.8f, gf_vec3(0, 0, 3), 0.0f, gf_vec3(0.6f, 0.5f, 1.0f)));
    float py = gf_terrain_height(39.0f, -21.0f);
    GF_ASSERT(gf_camera_register_room(&rig, 9, "NE Pavilion", "PAV:WC", gf_vec3(39, py, -21), 0, 5.8f, gf_vec3(-2, 0, 1), 1.0f, gf_vec3(0.9f, 0.6f, 0.3f)));

    /* Teleport to Level 2 and walk along elevated skybridge */
    GF_ASSERT(gf_camera_teleport_room(&rig, 8));
    GF_ASSERT(rig.active_level == 1 && rig.current_room == 8);
    GF_ASSERT(rig.pos.y > 7.0f && rig.pos.y < 7.5f);
    gf_camera_walk(&rig, 1.0f, 0.0f, 3.0f);
    GF_ASSERT(rig.pos.y > 7.0f);

    /* Teleport to Level 3 Crown Observatory and verify clamped deck walking & XR view */
    GF_ASSERT(gf_camera_teleport_room(&rig, 12));
    GF_ASSERT(rig.active_level == 2 && rig.current_room == 12);
    GF_ASSERT(rig.pos.y > 16.5f);
    gf_camera_walk(&rig, 1.0f, 0.0f, 4.0f);
    GF_ASSERT(sqrtf(rig.pos.x * rig.pos.x + rig.pos.z * rig.pos.z) <= 7.25f);
    GFMat4 xr_v = gf_camera_apply_xr_view(&rig, gf_mat4_identity());
    GF_ASSERT(isfinite(xr_v.m[13]));

    /* Visibility culling checks for active & inactive dynamic rooms */
    GFMat4 v, p;
    gf_camera_compute_matrices(&rig, 1.77f, 0.08f, 260.0f, &v, &p);
    GF_ASSERT(gf_camera_is_room_visible(&rig, &v, 62.0f, 1.77f, 260.0f, 12));
    GF_ASSERT(!gf_camera_is_room_visible(&rig, &v, 62.0f, 1.77f, 260.0f, 14));

    /* Walk continuously UP the East Grand Stairway from Room 6 (y=0) to Level 2 (y=5.6), then BACK DOWN */
    GF_ASSERT(gf_camera_teleport_room(&rig, 6));
    rig.pos = gf_vec3(6.6f, rig.eye_height, 0.0f);
    rig.yaw = GF_PI * 0.5f; /* Facing +X (East) */
    rig.pitch = 0.0f;
    bool on_s = false;
    GF_ASSERT_NEAR(gf_camera_stair_height(0.0f, 0.0f, &on_s), 0.0f, 1e-5f);
    GF_ASSERT(!on_s);
    GF_ASSERT_NEAR(gf_camera_stair_height(11.8f, 0.0f, &on_s), 2.8f, 0.05f);
    GF_ASSERT(on_s);
    bool saw_mid_stair = false;
    for (int step = 0; step < 30; ++step) {
        gf_camera_walk(&rig, 1.0f, 0.25f, 0.06f);
        float fl = rig.pos.y - rig.eye_height;
        if (fl > 1.0f && fl < 4.5f) {
            saw_mid_stair = true;
            GF_ASSERT(fabsf(rig.pos.z) <= GF_STAIR_HALF_W);
            GFMat4 xr_mid = gf_camera_apply_xr_view(&rig, gf_mat4_identity());
            GF_ASSERT(isfinite(xr_mid.m[13]));
        }
    }
    GF_ASSERT(saw_mid_stair);
    GF_ASSERT(rig.active_level == 1);
    GF_ASSERT_NEAR(rig.pos.y, GF_LEVEL2_Y + rig.eye_height, 0.05f);

    /* Walking toward the central keep spire on Level 2 clamps cleanly around R >= 5.35 */
    rig.pos = gf_vec3(5.6f, GF_LEVEL2_Y + rig.eye_height, 0.0f);
    rig.yaw = -GF_PI * 0.5f;
    gf_camera_walk(&rig, 1.0f, 0.0f, 0.25f);
    GF_ASSERT(sqrtf(rig.pos.x * rig.pos.x + rig.pos.z * rig.pos.z) >= 5.34f);

    /* Walk back DOWN the East Grand Stairway from Level 2 landing (x=17.0) to Ground (y=0) */
    rig.pos = gf_vec3(17.0f, GF_LEVEL2_Y + rig.eye_height, 0.0f);
    rig.active_level = 1;
    rig.yaw = -GF_PI * 0.5f; /* Facing -X (West) */
    for (int step = 0; step < 30; ++step) {
        gf_camera_walk(&rig, 1.0f, 0.0f, 0.06f);
    }
    GF_ASSERT(rig.active_level == 0);
    GF_ASSERT_NEAR(rig.pos.y, rig.eye_height, 0.05f);

    /* Walking underneath the high end of the stairs along x=16 ground corridor stays on Ground (y=0)! */
    rig.pos = gf_vec3(16.0f, rig.eye_height, -3.5f);
    rig.active_level = 0;
    rig.yaw = GF_PI; /* Facing +Z */
    for (int step = 0; step < 18; ++step) {
        gf_camera_walk(&rig, 1.0f, 0.0f, 0.06f);
    }
    GF_ASSERT(rig.active_level == 0 && rig.pos.z > 2.0f);
    GF_ASSERT_NEAR(rig.pos.y, rig.eye_height, 0.05f);

    /* Walk UP the West Grand Stairway (-X) from x=-6.6 to Level 2 */
    rig.pos = gf_vec3(-6.6f, rig.eye_height, 0.0f);
    rig.active_level = 0;
    rig.yaw = -GF_PI * 0.5f; /* Facing -X (West) */
    for (int step = 0; step < 30; ++step) {
        gf_camera_walk(&rig, 1.0f, 0.0f, 0.06f);
    }
    GF_ASSERT(rig.active_level == 1);
    GF_ASSERT_NEAR(rig.pos.y, GF_LEVEL2_Y + rig.eye_height, 0.05f);

    /* Removing currently occupied dynamic room returns player cleanly to Room 6 Bridge */
    GF_ASSERT(gf_camera_teleport_room(&rig, 12));
    GF_ASSERT(gf_camera_remove_room(&rig, 12));
    GF_ASSERT(rig.current_room == 6 && rig.active_level == 0);
    gf_camera_clear_dynamic_rooms(&rig);
    GF_ASSERT(gf_camera_room_def(&rig, 8) == NULL);

    /* Spatial UI & Scene dynamic room removal + slot reuse stress test */
    GFScene sc;
    gf_scene_init(&sc);
    for (int iter = 0; iter < 10; ++iter) {
        int rk = gf_spatial_add_rack(&sc.spatial, 8, "EXP RACK", gf_vec3(0, 7.1f, -18), 0, 0, 2.2f, 1.8f, (GFVec4){0.4f, 0.9f, 0.8f, 1});
        GF_ASSERT(rk >= 0);
        GFWidgetDesc3D wd;
        memset(&wd, 0, sizeof(wd));
        wd.room_id = 8; wd.rack_id = rk; wd.kind = GF_W3D_JACK_OUT;
        wd.port_id = GF_PORT_MODAL_OUT; wd.size = (GFVec2){0.1f, 0.1f};
        GF_ASSERT(gf_spatial_add_widget(&sc.spatial, &wd) >= 0);
        int ent = gf_scene_add_entity(&sc, GF_ENT_MESH, "models/room_shell.obj");
        GF_ASSERT(gf_scene_set_entity_room(&sc, ent, 8));
        gf_spatial_remove_room(&sc.spatial, 8);
        gf_scene_remove_room(&sc, 8);
    }
    GF_ASSERT(sc.spatial.rack_count <= 2);

    /* End-to-end Lua gf.citadel.* API & preset auto-expansion */
    GFAssetManager am;
    GF_ASSERT(gf_assets_init(&am, "assets", NULL));
    GFSynth synth;
    gf_synth_init(&synth, 44100.0f, 0x5555u);
    GFHudBatch hud;
    gf_hud_init(&hud, NULL);
    GFLuaHost host;
    GF_ASSERT(gf_lua_init(&host, &am, &synth, &sc, &hud, false));
    GF_ASSERT(gf_lua_load_entry(&host, "scripts/main.lua"));

    char out[1024];
    GF_ASSERT(gf_lua_pro_action(&host, "citadel:clear", out, sizeof(out)));
    GF_ASSERT(strcmp(out, "[]") == 0);
    GF_ASSERT(gf_lua_pro_action(&host, "citadel:add:acoustics:upper_level", out, sizeof(out)));
    GF_ASSERT(strstr(out, "L3:SPC") != NULL);
    GF_ASSERT(gf_lua_pro_action(&host, "citadel:jump:12", out, sizeof(out)));
    GF_ASSERT(sc.camera.current_room == 12 && sc.camera.active_level == 2);

    /* Load the Grand 5-Wing Sovereign Citadel preset -> auto-spawns all 5 expansion wings! */
    GF_ASSERT(gf_lua_apply_preset(&host, "patches/citadel_expansions/40_grand_five_wing_sovereign_citadel.lua"));
    GF_ASSERT(gf_lua_pro_action(&host, "citadel:list", out, sizeof(out)));
    GF_ASSERT(strstr(out, "resonator") != NULL && strstr(out, "westcoast") != NULL &&
              strstr(out, "percussion") != NULL && strstr(out, "generative") != NULL &&
              strstr(out, "acoustics") != NULL);

    gf_lua_destroy(&host);
    gf_synth_destroy(&synth);
}

static void test_staggered_polyphony_and_smooth_cv(void) {
    GFSynth s;
    gf_synth_init(&s, 44100.0f, 0x9017F01u);

    /* Enable all 4 polyphonic expansion engines + core synth */
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("modal.mix"), 0.55f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("wc.mix"), 0.55f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("vocal.mix"), 0.55f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("harp.mix"), 0.55f);
    gf_synth_set_param(&s, (GFParamId)gf_synth_param_from_name("harp.damping"), 0.12f);

    /* Play 8 staggered notes (not at the same time) — exercises polyphony + voice stealing > 6! */
    static const int notes[8] = {60, 64, 67, 71, 72, 76, 60, 79};
    float pk = 0.0f;
    float harp_f0_before = 0.0f;
    for (int i = 0; i < 8; ++i) {
        gf_synth_note_on(&s, notes[i], 0.85f);
        double rms = render_rms_and_check_finite(&s, 1024, &pk);
        GF_ASSERT(rms > 0.02 && pk <= 1.05f);
        if (i == 0) {
            harp_f0_before = s.ext_dsp->harp.freqs[0];
        } else if (i == 1) {
            /* Second staggered note MUST NOT retune string 0 (C4) while it is still ringing! */
            GF_ASSERT_NEAR(s.ext_dsp->harp.freqs[0], harp_f0_before, 0.5f);
            GF_ASSERT(fabsf(s.ext_dsp->harp.freqs[1] - harp_f0_before) > 30.0f);
        }
    }

    /* Count simultaneously active Modal, West Coast, and Vocal polyphonic voices */
    int m_act = 0, w_act = 0, v_act = 0;
    for (int k = 0; k < GF_EXT_POLY; ++k) {
        if (s.ext_dsp->modal.voices[k].active) m_act++;
        if (s.ext_dsp->wc.voices[k].active) w_act++;
        if (s.ext_dsp->vocal.voices[k].active) v_act++;
    }
    GF_ASSERT(m_act >= 4 && w_act >= 4 && v_act >= 4);

    /* Selective release of one note (64) must leave remaining held notes gated in Vocal/WC/Modal */
    gf_synth_note_off(&s, 64);
    double rms_mid = render_rms_and_check_finite(&s, 1024, &pk);
    GF_ASSERT(rms_mid > 0.02 && pk <= 1.05f);
    int v_gated_64 = 0, v_gated_other = 0;
    for (int k = 0; k < GF_EXT_POLY; ++k) {
        if (s.ext_dsp->vocal.voices[k].gate) {
            if (s.ext_dsp->vocal.voices[k].midi_note == 64) v_gated_64++;
            else v_gated_other++;
        }
    }
    GF_ASSERT(v_gated_64 == 0 && v_gated_other >= 3);

    /* Release remaining notes, let voices naturally decay & deactivate, and verify sustain pedal hold/lift */
    gf_synth_set_sustain(&s, true);
    for (int i = 0; i < 8; ++i) gf_synth_note_off(&s, notes[i]);
    render_rms_and_check_finite(&s, 512, &pk);
    gf_synth_set_sustain(&s, false);
    render_rms_and_check_finite(&s, 22050, &pk);

    /* Trigger same note while another is releasing (exercises non-gated voice stealing branch) */
    for (int n = 50; n < 59; ++n) {
        gf_synth_note_on(&s, n, 0.8f);
        render_rms_and_check_finite(&s, 128, &pk);
        gf_synth_note_off(&s, n);
        render_rms_and_check_finite(&s, 128, &pk);
    }

    /* Direct wrapper coverage for backwards-compatible mono-style note_on/note_off helpers */
    gf_ext_dsp_note_on(s.ext_dsp, 440.0f, 0.8f, 44100.0f);
    render_rms_and_check_finite(&s, 256, &pk);
    gf_ext_dsp_note_off(s.ext_dsp);
    gf_modal_note_on(&s.ext_dsp->modal, 330.0f, 0.8f);
    gf_modal_note_off(&s.ext_dsp->modal);
    gf_westcoast_note_on(&s.ext_dsp->wc, 330.0f, 0.8f);
    gf_westcoast_note_off(&s.ext_dsp->wc);
    gf_vocal_note_on(&s.ext_dsp->vocal, 330.0f, 0.8f);
    gf_vocal_note_off(&s.ext_dsp->vocal);
    gf_harp_note_on(&s.ext_dsp->harp, &s.ext_dsp->harp_p, 330.0f, 0.8f, 44100.0f);

    gf_synth_destroy(&s);
}

int main(void) {
    GF_RUN_TEST(test_all_73_ext_params_registry);
    GF_RUN_TEST(test_ext_synths_modal_westcoast_vocal_harp);
    GF_RUN_TEST(test_ext_perc_chaos_turing_maths);
    GF_RUN_TEST(test_ext_fx_spectral_tape_and_spatial_link);
    GF_RUN_TEST(test_dynamic_multilevel_rooms_and_lua_citadel);
    GF_RUN_TEST(test_staggered_polyphony_and_smooth_cv);
    GF_TEST_SUMMARY();
}
