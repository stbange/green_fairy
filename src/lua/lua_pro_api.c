#include "lua/lua_host_internal.h"

#include "assets/loaders.h"
#include "core/math3d.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------- Tier 1: Expressive MIDI, Aftertouch, Sustain, Pitch Bend & FX Spillover ---------------- */

static int l_synth_set_sustain(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    bool down = lua_toboolean(L, 1) != 0;
    lua_pushboolean(L, gf_synth_set_sustain(h->synth, down));
    return 1;
}

static int l_synth_set_pitch_bend(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    float bend = (float)luaL_checknumber(L, 1);
    lua_pushboolean(L, gf_synth_set_pitch_bend(h->synth, bend));
    return 1;
}

static int l_synth_set_note_aftertouch(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int note = (int)luaL_checkinteger(L, 1);
    float pressure = (float)luaL_checknumber(L, 2);
    lua_pushboolean(L, gf_synth_set_note_aftertouch(h->synth, note, pressure));
    return 1;
}

static int l_synth_set_channel_aftertouch(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    float pressure = (float)luaL_checknumber(L, 1);
    lua_pushboolean(L, gf_synth_set_channel_aftertouch(h->synth, pressure));
    return 1;
}

static int l_synth_trigger_spillover(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    lua_pushboolean(L, gf_synth_trigger_spillover(h->synth));
    return 1;
}

static int l_spatial_get_widget(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int wid = (int)luaL_checkinteger(L, 1);
    const GFWidget3D *w = gf_spatial_get_widget_const(&h->scene->spatial, wid);
    if (!w) { lua_pushnil(L); return 1; }
    lua_newtable(L);
    lua_pushinteger(L, w->id);          lua_setfield(L, -2, "id");
    lua_pushnumber(L, w->norm_val);     lua_setfield(L, -2, "norm");
    lua_pushnumber(L, w->min_val);      lua_setfield(L, -2, "min");
    lua_pushnumber(L, w->max_val);      lua_setfield(L, -2, "max");
    lua_pushnumber(L, w->default_val);  lua_setfield(L, -2, "default_val");
    float span = w->max_val - w->min_val;
    float dnorm = (span > 1e-8f) ? gf_clampf((w->default_val - w->min_val) / span, 0.0f, 1.0f) : 0.0f;
    lua_pushnumber(L, dnorm);           lua_setfield(L, -2, "default_norm");
    lua_pushstring(L, w->label);        lua_setfield(L, -2, "label");
    lua_pushstring(L, w->action_tag);   lua_setfield(L, -2, "action");
    if (w->param_id >= 0) {
        const char *pn = gf_synth_param_name((GFParamId)w->param_id);
        if (pn && pn[0]) { lua_pushstring(L, pn); lua_setfield(L, -2, "param"); }
    }
    return 1;
}

/* ---------------- Tier 2: Unified Master BPM Clock (Tap Tempo & Beat Nudge) ---------------- */

static int l_clock_get_bpm(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    lua_pushnumber(L, h->synth->clock.bpm);
    return 1;
}

static int l_clock_set_bpm(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    float bpm = (float)luaL_checknumber(L, 1);
    gf_clock_set_bpm(&h->synth->clock, bpm);
    h->synth->sequencer.bpm = h->synth->clock.bpm;
    h->synth->param_mirror_dirty[GF_P_CLOCK_BPM] = 0;
    h->synth->param_mirror_dirty[GF_P_SEQ_BPM] = 0;
    lua_pushnumber(L, h->synth->clock.bpm);
    return 1;
}

static int l_clock_tap(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    double t = (double)luaL_checknumber(L, 1);
    float bpm = gf_clock_tap(&h->synth->clock, t);
    h->synth->sequencer.bpm = bpm;
    h->synth->param_mirror_dirty[GF_P_CLOCK_BPM] = 0;
    h->synth->param_mirror_dirty[GF_P_SEQ_BPM] = 0;
    lua_pushnumber(L, bpm);
    return 1;
}

static int l_clock_nudge(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    float delta = (float)luaL_checknumber(L, 1);
    gf_clock_nudge(&h->synth->clock, delta);
    return 0;
}

static int l_clock_state(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    float bpm = 112.0f, bp = 0.0f, bb = 0.0f;
    int bar = 0;
    gf_clock_get_info(&h->synth->clock, &bpm, &bp, &bb, &bar);
    lua_newtable(L);
    lua_pushnumber(L, bpm); lua_setfield(L, -2, "bpm");
    lua_pushnumber(L, bp);  lua_setfield(L, -2, "beat_phase");
    lua_pushnumber(L, bb);  lua_setfield(L, -2, "bar_beat");
    lua_pushinteger(L, bar);lua_setfield(L, -2, "bar_index");
    return 1;
}

/* ---------------- Tier 2: Lock-Free Live Stereo WAV Stem Recorder ---------------- */

static int l_rec_start(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    uint32_t max_sec = (uint32_t)luaL_optinteger(L, 1, 60);
    bool ok = gf_wav_rec_start(&h->synth->wav_rec, (uint32_t)h->synth->sample_rate, max_sec);
    lua_pushboolean(L, ok);
    return 1;
}

static int l_rec_stop(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    gf_wav_rec_stop(&h->synth->wav_rec);
    lua_pushinteger(L, (lua_Integer)gf_wav_rec_frames(&h->synth->wav_rec));
    return 1;
}

static int l_rec_clear(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    gf_wav_rec_clear(&h->synth->wav_rec);
    return 0;
}

static int l_rec_status(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    lua_newtable(L);
    lua_pushboolean(L, gf_wav_rec_is_recording(&h->synth->wav_rec)); lua_setfield(L, -2, "recording");
    lua_pushinteger(L, (lua_Integer)gf_wav_rec_frames(&h->synth->wav_rec)); lua_setfield(L, -2, "frames");
    lua_pushnumber(L, gf_wav_rec_seconds(&h->synth->wav_rec)); lua_setfield(L, -2, "seconds");
    return 1;
}

static int l_rec_save_wav(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    const char *path = luaL_checkstring(L, 1);
    lua_pushboolean(L, gf_wav_rec_save_file(&h->synth->wav_rec, path));
    return 1;
}

/* ---------------- Tier 2: Preset .lua Export to Disk / Virtual FS ---------------- */

static int l_presets_export_file(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
    size_t len = 0;
    const char *code = luaL_checklstring(L, 2, &len);
    if (!path || path[0] == '\0' || strstr(path, "..") != NULL) {
        lua_pushboolean(L, 0);
        return 1;
    }
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        lua_pushboolean(L, 0);
        return 1;
    }
    bool ok = (fwrite(code, 1, len, fp) == len);
    fclose(fp);
    lua_pushboolean(L, ok);
    return 1;
}

static int l_presets_apply_source(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    size_t len = 0;
    const char *src = luaL_checklstring(L, 1, &len);
    bool reset_first = lua_isnoneornil(L, 2) ? true : (lua_toboolean(L, 2) != 0);
    if (reset_first) {
        gf_synth_trigger_spillover(h->synth);
        gf_synth_reset_default_patch(h->synth);
    }
    if (luaL_loadbuffer(L, src, len, "@exported_preset.lua") != LUA_OK) {
        lua_pushnil(L);
        lua_insert(L, -2);
        return 2;
    }
    if (lua_pcall(L, 0, 1, 0) != LUA_OK) {
        lua_pushnil(L);
        lua_insert(L, -2);
        return 2;
    }
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, "name");
        if (lua_isstring(L, -1)) snprintf(h->active_preset_name, sizeof(h->active_preset_name), "%s", lua_tostring(L, -1));
        lua_pop(L, 1);
        lua_getfield(L, -1, "realm");
        if (lua_isstring(L, -1)) snprintf(h->active_preset_realm, sizeof(h->active_preset_realm), "%s", lua_tostring(L, -1));
        lua_pop(L, 1);
    }
    gf_spatial_sync_from_synth(&h->scene->spatial, h->synth);
    return 1;
}

/* ---------------- Tier 3: MPE, User .wav Sample Import & Dual-Preset / 8-Scene Morph Bank ---------------- */

static int l_synth_note_on_ch(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int ch = (int)luaL_checkinteger(L, 1);
    int note = (int)luaL_checkinteger(L, 2);
    float vel = (float)luaL_optnumber(L, 3, 0.85);
    lua_pushboolean(L, gf_synth_note_on_ch(h->synth, ch, note, vel));
    return 1;
}

static int l_synth_note_off_ch(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int ch = (int)luaL_checkinteger(L, 1);
    int note = (int)luaL_checkinteger(L, 2);
    lua_pushboolean(L, gf_synth_note_off_ch(h->synth, ch, note));
    return 1;
}

static int l_synth_mpe_pitch_bend(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int ch = (int)luaL_checkinteger(L, 1);
    float bend = (float)luaL_checknumber(L, 2);
    lua_pushboolean(L, gf_synth_mpe_pitch_bend(h->synth, ch, bend));
    return 1;
}

static int l_synth_mpe_timbre(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int ch = (int)luaL_checkinteger(L, 1);
    float val = (float)luaL_checknumber(L, 2);
    lua_pushboolean(L, gf_synth_mpe_timbre(h->synth, ch, val));
    return 1;
}

static int l_synth_mpe_pressure(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int ch = (int)luaL_checkinteger(L, 1);
    float val = (float)luaL_checknumber(L, 2);
    lua_pushboolean(L, gf_synth_mpe_pressure(h->synth, ch, val));
    return 1;
}

static int l_synth_load_wav_bytes(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int slot = (int)luaL_checkinteger(L, 1);
    size_t len = 0;
    const char *raw = luaL_checklstring(L, 2, &len);
    const char *name = luaL_optstring(L, 3, "User Sample");
    int auto_ch = (int)luaL_optinteger(L, 4, -1);
    bool ok = gf_synth_load_wav_memory(h->synth, slot, (const uint8_t *)raw, len, name, auto_ch);
    if (ok) gf_spatial_sync_from_synth(&h->scene->spatial, h->synth);
    lua_pushboolean(L, ok);
    return 1;
}

static int l_synth_sample_name(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int slot = (int)luaL_checkinteger(L, 1);
    lua_pushstring(L, gf_synth_sample_name(h->synth, slot));
    return 1;
}

static int l_morph_store_a(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    const char *name = luaL_optstring(L, 1, h->active_preset_name);
    lua_pushboolean(L, gf_synth_morph_store_a(h->synth, name));
    return 1;
}

static int l_morph_store_b(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    const char *name = luaL_optstring(L, 1, h->active_preset_name);
    lua_pushboolean(L, gf_synth_morph_store_b(h->synth, name));
    return 1;
}

static int l_morph_set_ab(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    float pos = (float)luaL_checknumber(L, 1);
    gf_synth_set_param(h->synth, GF_P_MORPH_AB_ENABLED, 1.0f);
    gf_synth_set_param(h->synth, GF_P_MORPH_AB, pos);
    lua_pushboolean(L, 1);
    return 1;
}

static int l_morph_set_enabled(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    bool en = lua_toboolean(L, 1) != 0;
    gf_synth_set_param(h->synth, GF_P_MORPH_AB_ENABLED, en ? 1.0f : 0.0f);
    lua_pushboolean(L, en ? 1 : 0);
    return 1;
}

static int l_morph_store_scene(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int idx = (int)luaL_checkinteger(L, 1) - 1;
    const char *name = luaL_optstring(L, 2, "Scene");
    lua_pushboolean(L, gf_synth_morph_store_scene(h->synth, idx, name));
    return 1;
}

static int l_morph_recall_scene(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int idx = (int)luaL_checkinteger(L, 1) - 1;
    float glide = (float)luaL_optnumber(L, 2, (double)gf_synth_get_param(h->synth, GF_P_MORPH_SCENE_TIME));
    bool ok = gf_synth_morph_recall_scene(h->synth, idx, glide);
    if (ok) gf_spatial_sync_from_synth(&h->scene->spatial, h->synth);
    lua_pushboolean(L, ok);
    return 1;
}

static int l_morph_status(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    bool ab_en = false, has_a = false, has_b = false;
    float ab_pos = 0.0f;
    int active_scene = -1;
    uint8_t mask = 0;
    gf_synth_morph_get_info(h->synth, &ab_en, &ab_pos, &has_a, &has_b, &active_scene, &mask);
    lua_newtable(L);
    lua_pushboolean(L, ab_en); lua_setfield(L, -2, "ab_enabled");
    lua_pushnumber(L, ab_pos); lua_setfield(L, -2, "ab_pos");
    lua_pushboolean(L, has_a); lua_setfield(L, -2, "has_a");
    lua_pushboolean(L, has_b); lua_setfield(L, -2, "has_b");
    lua_pushinteger(L, active_scene >= 0 ? active_scene + 1 : 0); lua_setfield(L, -2, "active_scene");
    lua_pushinteger(L, (lua_Integer)mask); lua_setfield(L, -2, "scene_mask");
    return 1;
}

static const luaL_Reg g_pro_synth_ext[] = {
    {"set_sustain", l_synth_set_sustain},
    {"set_pitch_bend", l_synth_set_pitch_bend},
    {"set_note_aftertouch", l_synth_set_note_aftertouch},
    {"set_channel_aftertouch", l_synth_set_channel_aftertouch},
    {"trigger_spillover", l_synth_trigger_spillover},
    {"note_on_ch", l_synth_note_on_ch},
    {"note_off_ch", l_synth_note_off_ch},
    {"mpe_pitch_bend", l_synth_mpe_pitch_bend},
    {"mpe_timbre", l_synth_mpe_timbre},
    {"mpe_pressure", l_synth_mpe_pressure},
    {"load_wav_bytes", l_synth_load_wav_bytes},
    {"sample_name", l_synth_sample_name},
    {NULL, NULL}
};

static int l_spatial_terrain_height(lua_State *L) {
    float x = (float)luaL_checknumber(L, 1);
    float z = (float)luaL_checknumber(L, 2);
    lua_pushnumber(L, gf_terrain_height(x, z));
    return 1;
}

static int l_spatial_is_outside(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    lua_pushboolean(L, gf_camera_is_outside(h->scene->camera.pos) ? 1 : 0);
    return 1;
}

static int l_spatial_teleport_outside(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    bool ok = gf_camera_teleport_outside(&h->scene->camera);
    gf_scene_step_camera(h->scene, 0.0f);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

static const luaL_Reg g_pro_spatial_ext[] = {
    {"get_widget", l_spatial_get_widget},
    {"terrain_height", l_spatial_terrain_height},
    {"is_outside", l_spatial_is_outside},
    {"teleport_outside", l_spatial_teleport_outside},
    {NULL, NULL}
};

static const luaL_Reg g_pro_presets_ext[] = {
    {"export_file", l_presets_export_file},
    {"apply_source", l_presets_apply_source},
    {NULL, NULL}
};

static const luaL_Reg g_clock_lib[] = {
    {"get_bpm", l_clock_get_bpm},
    {"set_bpm", l_clock_set_bpm},
    {"tap", l_clock_tap},
    {"nudge", l_clock_nudge},
    {"state", l_clock_state},
    {NULL, NULL}
};

static const luaL_Reg g_rec_lib[] = {
    {"start", l_rec_start},
    {"stop", l_rec_stop},
    {"clear", l_rec_clear},
    {"status", l_rec_status},
    {"save_wav", l_rec_save_wav},
    {NULL, NULL}
};

static const luaL_Reg g_morph_lib[] = {
    {"store_a", l_morph_store_a},
    {"store_b", l_morph_store_b},
    {"set_ab", l_morph_set_ab},
    {"set_enabled", l_morph_set_enabled},
    {"store_scene", l_morph_store_scene},
    {"recall_scene", l_morph_recall_scene},
    {"status", l_morph_status},
    {NULL, NULL}
};

static int l_citadel_add_room(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int id = (int)luaL_checkinteger(L, 1);
    const char *name = luaL_checkstring(L, 2);
    const char *tag  = luaL_checkstring(L, 3);
    float x = (float)luaL_checknumber(L, 4);
    float y = (float)luaL_checknumber(L, 5);
    float z = (float)luaL_checknumber(L, 6);
    int level = (int)luaL_optinteger(L, 7, 0);
    float walk_r = (float)luaL_optnumber(L, 8, 5.8);
    float sx = (float)luaL_optnumber(L, 9, 0.0);
    float sz = (float)luaL_optnumber(L, 10, 3.0);
    float yaw = (float)luaL_optnumber(L, 11, 0.0);
    float r = (float)luaL_optnumber(L, 12, 0.40);
    float g = (float)luaL_optnumber(L, 13, 0.95);
    float b = (float)luaL_optnumber(L, 14, 0.80);
    bool ok = gf_camera_register_room(&h->scene->camera, id, name, tag,
                                      gf_vec3(x, y, z), level, walk_r,
                                      gf_vec3(sx, 0.0f, sz), yaw, gf_vec3(r, g, b));
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

static int l_citadel_remove_room(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    int id = (int)luaL_checkinteger(L, 1);
    if (id <= GF_SANCTUM_ROOM_COUNT || id >= GF_MAX_ROOMS) {
        lua_pushboolean(L, 0);
        return 1;
    }
    gf_spatial_remove_room(&h->scene->spatial, id);
    gf_scene_remove_room(h->scene, id);
    bool ok = gf_camera_remove_room(&h->scene->camera, id);
    gf_scene_step_camera(h->scene, 0.0f);
    lua_pushboolean(L, ok ? 1 : 0);
    return 1;
}

static int l_citadel_clear_rooms(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    for (int id = GF_SANCTUM_ROOM_COUNT + 1; id < GF_MAX_ROOMS; ++id) {
        gf_spatial_remove_room(&h->scene->spatial, id);
        gf_scene_remove_room(h->scene, id);
    }
    gf_camera_clear_dynamic_rooms(&h->scene->camera);
    gf_scene_step_camera(h->scene, 0.0f);
    return 0;
}

static int l_citadel_rooms(lua_State *L) {
    GFLuaHost *h = gf_lua_get_host(L);
    lua_newtable(L);
    int out_i = 1;
    for (int id = GF_SANCTUM_ROOM_COUNT + 1; id < GF_MAX_ROOMS; ++id) {
        const GFDynamicRoom *dr = &h->scene->camera.dyn_rooms[id];
        if (!dr->active) continue;
        lua_newtable(L);
        lua_pushinteger(L, dr->id);          lua_setfield(L, -2, "id");
        lua_pushstring(L, dr->name);         lua_setfield(L, -2, "name");
        lua_pushstring(L, dr->short_tag);    lua_setfield(L, -2, "tag");
        lua_pushinteger(L, dr->level);       lua_setfield(L, -2, "level");
        lua_pushnumber(L, dr->def.center.x); lua_setfield(L, -2, "x");
        lua_pushnumber(L, dr->def.center.y); lua_setfield(L, -2, "y");
        lua_pushnumber(L, dr->def.center.z); lua_setfield(L, -2, "z");
        lua_rawseti(L, -2, out_i++);
    }
    return 1;
}

static const luaL_Reg g_citadel_lib[] = {
    {"add_room", l_citadel_add_room},
    {"remove_room", l_citadel_remove_room},
    {"clear_rooms", l_citadel_clear_rooms},
    {"rooms", l_citadel_rooms},
    {NULL, NULL}
};

void gf_lua_register_pro_libs(lua_State *L) {
    /* Top of stack is `gf` table */
    lua_getfield(L, -1, "synth");
    if (lua_istable(L, -1)) luaL_setfuncs(L, g_pro_synth_ext, 0);
    lua_pop(L, 1);

    lua_getfield(L, -1, "spatial");
    if (lua_istable(L, -1)) luaL_setfuncs(L, g_pro_spatial_ext, 0);
    lua_pop(L, 1);

    lua_getfield(L, -1, "presets");
    if (lua_istable(L, -1)) luaL_setfuncs(L, g_pro_presets_ext, 0);
    lua_pop(L, 1);

    luaL_newlib(L, g_clock_lib);   lua_setfield(L, -2, "clock");
    luaL_newlib(L, g_rec_lib);     lua_setfield(L, -2, "rec");
    luaL_newlib(L, g_morph_lib);   lua_setfield(L, -2, "morph");
    luaL_newlib(L, g_citadel_lib); lua_setfield(L, -2, "citadel");
}

void gf_lua_push_pro_telemetry(lua_State *L, const GFAudioTelemetry *tel) {
    if (!tel) return;
    lua_pushnumber(L, tel->master_meters.stereo_corr);    lua_setfield(L, -2, "stereo_corr");
    lua_pushnumber(L, tel->master_meters.lufs_momentary); lua_setfield(L, -2, "lufs_momentary");
    lua_pushnumber(L, tel->master_meters.lufs_short);     lua_setfield(L, -2, "lufs_short");
    lua_pushnumber(L, tel->master_meters.limiter_gr_db);  lua_setfield(L, -2, "limiter_gr_db");
    lua_pushnumber(L, tel->master_meters.true_peak_db);   lua_setfield(L, -2, "true_peak_db");
    lua_pushboolean(L, tel->spillover_active ? 1 : 0);    lua_setfield(L, -2, "spillover_active");
    lua_pushnumber(L, tel->bpm);                          lua_setfield(L, -2, "bpm");
    lua_pushnumber(L, tel->beat_phase);                   lua_setfield(L, -2, "beat_phase");
    lua_pushnumber(L, tel->bar_beat);                     lua_setfield(L, -2, "bar_beat");
    lua_pushinteger(L, tel->bar_index);                   lua_setfield(L, -2, "bar_index");
}

bool gf_lua_pro_action(GFLuaHost *h, const char *action, char *out_buf, size_t out_cap) {
    if (out_buf && out_cap > 0) out_buf[0] = '\0';
    if (!h || !h->L || !action) return false;
    lua_getglobal(h->L, "gf_on_pro_action");
    if (!lua_isfunction(h->L, -1)) {
        lua_pop(h->L, 1);
        return false;
    }
    lua_pushstring(h->L, action);
    if (lua_pcall(h->L, 1, 1, 0) != LUA_OK) {
        const char *err = lua_tostring(h->L, -1);
        snprintf(h->last_error, sizeof(h->last_error), "%s", err ? err : "pro_action error");
        lua_pop(h->L, 1);
        return false;
    }
    bool ok = false;
    if (lua_isstring(h->L, -1)) {
        size_t len = 0;
        const char *s = lua_tolstring(h->L, -1, &len);
        if (out_buf && out_cap > 1) {
            size_t cp = len < (out_cap - 1) ? len : (out_cap - 1);
            memcpy(out_buf, s, cp);
            out_buf[cp] = '\0';
        }
        ok = true;
    } else {
        ok = lua_toboolean(h->L, -1) != 0;
    }
    lua_pop(h->L, 1);
    return ok;
}
