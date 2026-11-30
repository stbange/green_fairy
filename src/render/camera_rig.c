#include "render/camera_rig.h"

#include <stdio.h>
#include <string.h>

static const GFRoomDef k_rooms[GF_SANCTUM_ROOM_COUNT] = {
    {1, "Oscillator Conservatory",      "R1 OSC",  {  0.0f, 0.0f, -18.0f}, 6.1f, { 0.0f, 0.0f,  3.2f},  0.00f, {0.25f, 0.98f, 0.72f}},
    {2, "Filter & Shaper Foundry",      "R2 FLT",  { 16.0f, 0.0f, -10.0f}, 6.1f, {-2.6f, 0.0f,  1.8f},  1.05f, {0.98f, 0.65f, 0.24f}},
    {3, "68-Stage Envelope Observatory","R3 ENV",  { 16.0f, 0.0f,  10.0f}, 6.1f, {-2.6f, 0.0f, -1.8f},  2.09f, {0.30f, 0.84f, 1.00f}},
    {4, "Clockwork Mod & Patchbay",     "R4 MOD",  {  0.0f, 0.0f,  18.0f}, 6.1f, { 0.0f, 0.0f, -3.2f},  3.14159f, {0.95f, 0.86f, 0.32f}},
    {5, "Aetherium & Acoustics",        "R5 FX",   {-16.0f, 0.0f,  10.0f}, 6.1f, { 2.6f, 0.0f, -1.8f}, -2.09f, {0.78f, 0.44f, 1.00f}},
    {6, "Performance Bridge & Mutator", "R6 BRDG", {  0.0f, 0.0f,   0.0f}, 6.4f, { 0.0f, 0.0f,  3.4f},  0.00f, {0.35f, 1.00f, 0.82f}},
    {7, "Astral Preset Archive",        "R7 VAULT",{-16.0f, 0.0f, -10.0f}, 6.1f, { 2.6f, 0.0f,  1.8f}, -1.05f, {0.48f, 0.68f, 1.00f}},
};

static const GFCorridorDef k_corridors[GF_SANCTUM_CORRIDOR_COUNT] = {
    /* 6 Radial spokes from Central Bridge (Room 6) */
    {6, 1, 1.50f},
    {6, 2, 1.50f},
    {6, 3, 1.50f},
    {6, 4, 1.50f},
    {6, 5, 1.50f},
    {6, 7, 1.50f},
    /* 6 Outer hexagonal ring corridors */
    {1, 2, 1.45f},
    {2, 3, 1.45f},
    {3, 4, 1.45f},
    {4, 5, 1.45f},
    {5, 7, 1.45f},
    {7, 1, 1.45f},
};

const GFRoomDef *gf_sanctum_room_def(int room_id) {
    if (room_id < 1 || room_id > GF_SANCTUM_ROOM_COUNT) return NULL;
    return &k_rooms[room_id - 1];
}

const GFCorridorDef *gf_sanctum_corridor_def(int idx) {
    if (idx < 0 || idx >= GF_SANCTUM_CORRIDOR_COUNT) return NULL;
    return &k_corridors[idx];
}

bool gf_camera_register_room(GFCameraRig *rig, int room_id, const char *name, const char *tag,
                             GFVec3 center, int level, float walk_radius,
                             GFVec3 spawn_offset, float spawn_yaw, GFVec3 theme_rgb) {
    if (!rig || room_id <= GF_SANCTUM_ROOM_COUNT || room_id >= GF_MAX_ROOMS) return false;
    GFDynamicRoom *dr = &rig->dyn_rooms[room_id];
    memset(dr, 0, sizeof(*dr));
    dr->active = true;
    dr->id = room_id;
    dr->level = (level < 0) ? 0 : (level > 2 ? 2 : level);
    snprintf(dr->name, sizeof(dr->name), "%s", (name && name[0]) ? name : "Expansion Hall");
    snprintf(dr->short_tag, sizeof(dr->short_tag), "%s", (tag && tag[0]) ? tag : "EXP");
    dr->def.id = room_id;
    dr->def.name = dr->name;
    dr->def.short_tag = dr->short_tag;
    dr->def.center = center;
    dr->def.walk_radius = walk_radius > 2.0f ? walk_radius : 5.8f;
    dr->def.spawn_offset = spawn_offset;
    dr->def.spawn_yaw = spawn_yaw;
    dr->def.theme_rgb = theme_rgb;
    return true;
}

bool gf_camera_remove_room(GFCameraRig *rig, int room_id) {
    if (!rig || room_id <= GF_SANCTUM_ROOM_COUNT || room_id >= GF_MAX_ROOMS) return false;
    bool was = rig->dyn_rooms[room_id].active;
    rig->dyn_rooms[room_id].active = false;
    if (rig->current_room == room_id) {
        gf_camera_teleport_room(rig, 6);
    }
    return was;
}

void gf_camera_clear_dynamic_rooms(GFCameraRig *rig) {
    if (!rig) return;
    bool on_dyn = (rig->current_room > GF_SANCTUM_ROOM_COUNT);
    for (int i = GF_SANCTUM_ROOM_COUNT + 1; i < GF_MAX_ROOMS; ++i) {
        rig->dyn_rooms[i].active = false;
    }
    if (on_dyn) {
        gf_camera_teleport_room(rig, 6);
    }
}

const GFRoomDef *gf_camera_room_def(const GFCameraRig *rig, int room_id) {
    if (room_id >= 1 && room_id <= GF_SANCTUM_ROOM_COUNT) {
        return &k_rooms[room_id - 1];
    }
    if (rig && room_id > GF_SANCTUM_ROOM_COUNT && room_id < GF_MAX_ROOMS && rig->dyn_rooms[room_id].active) {
        return &rig->dyn_rooms[room_id].def;
    }
    return NULL;
}

static GFVec3 dir_from_yaw_pitch(float yaw, float pitch) {
    float cp = cosf(pitch);
    return gf_vec3_normalize(gf_vec3(sinf(yaw) * cp, sinf(pitch), -cosf(yaw) * cp));
}

GFVec3 gf_camera_forward(const GFCameraRig *rig) {
    if (!rig) return gf_vec3(0.0f, 0.0f, -1.0f);
    if (rig->mode == GF_CAM_RACK_FOCUS || rig->animating) {
        GFVec3 d = gf_vec3_sub(rig->target, rig->pos);
        if (gf_vec3_len(d) > 1e-5f) return gf_vec3_normalize(d);
    }
    return dir_from_yaw_pitch(rig->yaw, rig->pitch);
}

GFVec3 gf_camera_right(const GFCameraRig *rig) {
    GFVec3 f = gf_camera_forward(rig);
    GFVec3 r = gf_vec3_cross(f, gf_vec3(0.0f, 1.0f, 0.0f));
    if (gf_vec3_len(r) <= 1e-5f) return gf_vec3(1.0f, 0.0f, 0.0f);
    return gf_vec3_normalize(r);
}

int gf_camera_detect_room(GFVec3 pos) {
    int best_id = 6;
    float best_d2 = 1e30f;
    for (int i = 0; i < GF_SANCTUM_ROOM_COUNT; ++i) {
        float dx = pos.x - k_rooms[i].center.x;
        float dz = pos.z - k_rooms[i].center.z;
        float d2 = dx * dx + dz * dz;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_id = k_rooms[i].id;
        }
    }
    return best_id;
}

int gf_camera_detect_room_rig(const GFCameraRig *rig, GFVec3 pos) {
    if (!rig) return gf_camera_detect_room(pos);
    float floor_y = pos.y - rig->eye_height;
    int best_id = 6;
    float best_d2 = 1e30f;
    for (int i = 0; i < GF_SANCTUM_ROOM_COUNT; ++i) {
        float dx = pos.x - k_rooms[i].center.x;
        float dy = (floor_y - k_rooms[i].center.y) * 3.0f;
        float dz = pos.z - k_rooms[i].center.z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_id = k_rooms[i].id;
        }
    }
    for (int i = GF_SANCTUM_ROOM_COUNT + 1; i < GF_MAX_ROOMS; ++i) {
        if (!rig->dyn_rooms[i].active) continue;
        const GFRoomDef *rm = &rig->dyn_rooms[i].def;
        float dx = pos.x - rm->center.x;
        float dy = (floor_y - rm->center.y) * 3.0f;
        float dz = pos.z - rm->center.z;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_id = rm->id;
        }
    }
    return best_id;
}

static float smoothstepf(float e0, float e1, float x) {
    float t = gf_clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

static float angle_abs_diff(float a, float b) {
    float d = a - b;
    while (d > GF_PI) d -= GF_TAU;
    while (d < -GF_PI) d += GF_TAU;
    return fabsf(d);
}

float gf_terrain_height(float x, float z) {
    float r = sqrtf(x * x + z * z);
    if (r <= 25.0f) return 0.0f;

    float hills = -2.35f
                + 2.05f * sinf(0.052f * x + 0.031f * z) * cosf(0.044f * z - 0.026f * x)
                + 1.10f * sinf(0.095f * x - 0.072f * z)
                + 0.50f * cosf(0.135f * x + 0.105f * z);
    float overlook = 2.60f * smoothstepf(42.0f, 76.0f, r);
    float ang = atan2f(z, x);
    float rim_t = smoothstepf(78.0f, 128.0f, r);
    float rim = (rim_t * rim_t) * (21.0f + 8.5f * sinf(5.0f * ang + 0.7f) + 4.5f * cosf(9.0f * ang - 1.1f));
    float land_y = hills + overlook + rim;
    float blend = smoothstepf(25.0f, 37.0f, r);
    return land_y * blend;
}

float gf_camera_stair_height(float x, float z, bool *on_stair) {
    float ax = fabsf(x);
    bool in_fp = (fabsf(z) <= GF_STAIR_HALF_W) && (ax >= GF_STAIR_X_START) && (ax <= GF_STAIR_X_END);
    if (on_stair) *on_stair = in_fp;
    if (!in_fp) return 0.0f;
    float t = (ax - GF_STAIR_X_START) / (GF_STAIR_X_END - GF_STAIR_X_START);
    return gf_clampf(t, 0.0f, 1.0f) * GF_LEVEL2_Y;
}

bool gf_camera_is_outside(GFVec3 pos) {
    return (pos.x * pos.x + pos.z * pos.z) > (GF_CITADEL_RADIUS * GF_CITADEL_RADIUS);
}

static bool angle_in_citadel_gateway(float ang) {
    static const int k_outer_ids[6] = {1, 2, 3, 4, 5, 7};
    for (int i = 0; i < 6; ++i) {
        const GFRoomDef *rm = gf_sanctum_room_def(k_outer_ids[i]);
        float ga = atan2f(rm->center.z, rm->center.x);
        if (angle_abs_diff(ang, ga) < 0.165f) return true;
    }
    return false;
}

GFVec3 gf_camera_clamp_walkable(GFVec3 pos) {
    float r2 = pos.x * pos.x + pos.z * pos.z;
    float r = sqrtf(r2);

    /* Keep within encircling mountain rim */
    if (r > GF_LANDSCAPE_WALK_RADIUS) {
        float s = GF_LANDSCAPE_WALK_RADIUS / r;
        pos.x *= s;
        pos.z *= s;
        return pos;
    }

    /* Slide smoothly along solid citadel battlement walls while allowing free passage through all 6 Gatehouses */
    if (r > 25.05f && r < 26.85f) {
        float ang = atan2f(pos.z, pos.x);
        if (!angle_in_citadel_gateway(ang)) {
            float target_r = (r < 25.95f) ? 25.05f : 26.85f;
            float s = target_r / r;
            pos.x *= s;
            pos.z *= s;
        }
    }
    return pos;
}

void gf_camera_rig_init(GFCameraRig *rig) {
    if (!rig) return;
    memset(rig, 0, sizeof(*rig));
    rig->mode = GF_CAM_FREE_WALK;
    rig->eye_height = 1.62f;
    rig->move_speed = 6.5f;
    rig->fov_deg = 62.0f;
    rig->focused_rack_id = -1;
    rig->active_level = 0;
    gf_camera_teleport_room(rig, 6);
}

bool gf_camera_teleport_room(GFCameraRig *rig, int room_id) {
    if (!rig) return false;
    const GFRoomDef *rm = gf_camera_room_def(rig, room_id);
    if (!rm) return false;

    rig->mode = GF_CAM_FREE_WALK;
    rig->animating = false;
    rig->focused_rack_id = -1;
    rig->fov_deg = 62.0f;
    rig->active_level = (room_id > GF_SANCTUM_ROOM_COUNT) ? rig->dyn_rooms[room_id].level : 0;

    rig->pos = gf_vec3(rm->center.x + rm->spawn_offset.x,
                       rm->center.y + rig->eye_height,
                       rm->center.z + rm->spawn_offset.z);
    if (rig->active_level == 0) {
        rig->pos = gf_camera_clamp_walkable(rig->pos);
        rig->pos.y = gf_terrain_height(rig->pos.x, rig->pos.z) + rig->eye_height;
    }
    rig->yaw = rm->spawn_yaw;
    rig->pitch = -0.06f;
    rig->current_room = room_id;
    rig->target = gf_vec3_add(rig->pos, dir_from_yaw_pitch(rig->yaw, rig->pitch));
    rig->saved_walk_pos = rig->pos;
    rig->saved_walk_yaw = rig->yaw;
    rig->saved_walk_pitch = rig->pitch;
    return true;
}

bool gf_camera_teleport_outside(GFCameraRig *rig) {
    if (!rig) return false;
    rig->mode = GF_CAM_FREE_WALK;
    rig->animating = false;
    rig->focused_rack_id = -1;
    rig->active_level = 0;
    rig->fov_deg = 64.0f;
    /* Scenic northern valley overlook facing south across the stone causeway at the Citadel & Central Keep */
    float ox = 4.6f;
    float oz = -52.0f;
    rig->pos = gf_vec3(ox, gf_terrain_height(ox, oz) + rig->eye_height, oz);
    rig->yaw = GF_PI + 0.09f;
    rig->pitch = 0.06f;
    rig->current_room = gf_camera_detect_room_rig(rig, rig->pos);
    rig->target = gf_vec3_add(rig->pos, dir_from_yaw_pitch(rig->yaw, rig->pitch));
    rig->saved_walk_pos = rig->pos;
    rig->saved_walk_yaw = rig->yaw;
    rig->saved_walk_pitch = rig->pitch;
    return true;
}

void gf_camera_walk(GFCameraRig *rig, float forward_input, float right_input, float dt) {
    if (!rig || dt <= 0.0f) return;
    if (fabsf(forward_input) < 1e-4f && fabsf(right_input) < 1e-4f) return;

    if (rig->mode == GF_CAM_RACK_FOCUS) {
        /* Stepping away cancels Rack-Focus smoothly */
        gf_camera_exit_focus(rig);
    }

    GFVec3 fwd = gf_vec3(sinf(rig->yaw), 0.0f, -cosf(rig->yaw));
    GFVec3 rgt = gf_vec3(cosf(rig->yaw), 0.0f,  sinf(rig->yaw));
    GFVec3 wish = gf_vec3_add(gf_vec3_scale(fwd, forward_input), gf_vec3_scale(rgt, right_input));
    float len = gf_vec3_len(wish);
    if (len > 1.0f) wish = gf_vec3_scale(wish, 1.0f / len);

    /* Brisker exploration stride outdoors across the surrounding landscape */
    float r_now = sqrtf(rig->pos.x * rig->pos.x + rig->pos.z * rig->pos.z);
    float cur_floor = rig->pos.y - rig->eye_height;
    float speed = rig->move_speed + ((rig->active_level == 0 && cur_floor < 0.25f) ? 4.0f * smoothstepf(26.0f, 36.0f, r_now) : 0.8f);

    GFVec3 next = gf_vec3_add(rig->pos, gf_vec3_scale(wish, speed * dt));

    /* Twin East/West Citadel Grand Stairways connect Ground (y=0.0) <-> Level 2 Skywalk (y=5.6) */
    if (rig->active_level <= 1) {
        bool was_mid_stair = (cur_floor > 0.12f && cur_floor < GF_LEVEL2_Y - 0.12f);
        if (was_mid_stair) {
            /* Stone stair balustrades gently guide lateral movement while on the steps */
            next.z = gf_clampf(next.z, -(GF_STAIR_HALF_W - 0.20f), GF_STAIR_HALF_W - 0.20f);
        }
        bool in_stair = false;
        float sy = gf_camera_stair_height(next.x, next.z, &in_stair);
        if (in_stair && (was_mid_stair || fabsf(sy - cur_floor) <= 0.95f)) {
            next.y = sy + rig->eye_height;
            rig->active_level = (sy >= GF_LEVEL2_Y * 0.5f) ? 1 : 0;
            rig->pos = next;
            rig->current_room = gf_camera_detect_room_rig(rig, rig->pos);
            rig->target = gf_vec3_add(rig->pos, dir_from_yaw_pitch(rig->yaw, rig->pitch));
            return;
        }
        /* Clean exit off the top or bottom of the stairs onto the destination floor */
        if (was_mid_stair) {
            float ax = fabsf(next.x);
            if (ax >= GF_STAIR_X_END) {
                rig->active_level = 1;
            } else if (ax <= GF_STAIR_X_START) {
                rig->active_level = 0;
            }
        }
    }

    if (rig->active_level == 0) {
        next = gf_camera_clamp_walkable(next);
        next.y = gf_terrain_height(next.x, next.z) + rig->eye_height;
    } else {
        float max_r = (rig->active_level == 1) ? 24.4f : 7.2f;
        float nr = sqrtf(next.x * next.x + next.z * next.z);
        if (nr > max_r) {
            float sc = max_r / nr;
            next.x *= sc;
            next.z *= sc;
        }
        if (rig->active_level == 1 && nr < 5.35f) {
            if (nr < 1e-4f) {
                next.x = 5.35f;
                next.z = 0.0f;
            } else {
                float sc = 5.35f / nr;
                next.x *= sc;
                next.z *= sc;
            }
        }
        float level_y = (rig->active_level == 1) ? GF_LEVEL2_Y : GF_LEVEL3_Y;
        next.y = level_y + rig->eye_height;
    }
    rig->pos = next;
    rig->current_room = gf_camera_detect_room_rig(rig, rig->pos);
    rig->target = gf_vec3_add(rig->pos, dir_from_yaw_pitch(rig->yaw, rig->pitch));
}

void gf_camera_look(GFCameraRig *rig, float delta_yaw_rad, float delta_pitch_rad) {
    if (!rig) return;
    if (rig->mode == GF_CAM_RACK_FOCUS) return; /* Locked cleanly onto focused rack */
    rig->yaw += delta_yaw_rad;
    while (rig->yaw > GF_PI) rig->yaw -= GF_TAU;
    while (rig->yaw < -GF_PI) rig->yaw += GF_TAU;
    rig->pitch = gf_clampf(rig->pitch + delta_pitch_rad, -1.22f, 1.22f);
    rig->target = gf_vec3_add(rig->pos, dir_from_yaw_pitch(rig->yaw, rig->pitch));
}

static float effective_fov_deg_for_aspect(float base_fov_deg, float aspect) {
    float fov = base_fov_deg > 5.0f ? base_fov_deg : 60.0f;
    if (aspect >= 1.0f || aspect <= 0.05f) return fov;
    /* Preserve comfortable horizontal FOV on portrait mobile viewports (Hor+ scaling) */
    float half_rad = (fov * (GF_PI / 180.0f)) * 0.5f;
    float clamped_aspect = gf_clampf(aspect, 0.50f, 1.0f);
    float tan_v = tanf(half_rad) / clamped_aspect;
    float out_deg = (2.0f * atanf(tan_v)) * (180.0f / GF_PI);
    return gf_clampf(out_deg, fov, 98.0f);
}

void gf_camera_focus_rack(GFCameraRig *rig, int rack_id, GFVec3 rack_center,
                          GFVec3 rack_normal, float rack_w, float rack_h, float aspect) {
    if (!rig) return;
    if (rig->mode == GF_CAM_FREE_WALK && !rig->animating) {
        rig->saved_walk_pos = rig->pos;
        rig->saved_walk_yaw = rig->yaw;
        rig->saved_walk_pitch = rig->pitch;
    }

    float focus_fov = 48.0f;
    float safe_aspect = aspect > 0.25f ? aspect : 1.0f;
    float eff_fov = effective_fov_deg_for_aspect(focus_fov, safe_aspect);
    float half_v = tanf((eff_fov * GF_PI / 180.0f) * 0.5f);
    float half_h = half_v * safe_aspect;

    float dist_v = (rack_h * 0.62f) / half_v;
    float dist_h = (rack_w * 0.60f) / half_h;
    float dist = dist_v > dist_h ? dist_v : dist_h;
    dist = gf_clampf(dist, 0.95f, 4.65f);

    GFVec3 nrm = gf_vec3_normalize(rack_normal);
    if (gf_vec3_len(nrm) < 1e-4f) nrm = gf_vec3(0.0f, 0.0f, 1.0f);

    rig->anim_from_pos = rig->pos;
    rig->anim_from_target = rig->target;
    rig->anim_from_fov = rig->fov_deg;

    rig->anim_to_pos = gf_vec3_add(rack_center, gf_vec3_scale(nrm, dist));
    rig->anim_to_target = rack_center;
    rig->anim_to_fov = focus_fov;

    rig->mode = GF_CAM_RACK_FOCUS;
    rig->focused_rack_id = rack_id;
    rig->animating = true;
    rig->anim_to_walk = false;
    rig->anim_t = 0.0f;
    rig->anim_duration = 0.30f;
}

void gf_camera_exit_focus(GFCameraRig *rig) {
    if (!rig || (rig->mode == GF_CAM_FREE_WALK && !rig->animating)) return;
    rig->anim_from_pos = rig->pos;
    rig->anim_from_target = rig->target;
    rig->anim_from_fov = rig->fov_deg;

    rig->yaw = rig->saved_walk_yaw;
    rig->pitch = rig->saved_walk_pitch;
    rig->anim_to_pos = rig->saved_walk_pos;
    rig->anim_to_target = gf_vec3_add(rig->saved_walk_pos, dir_from_yaw_pitch(rig->yaw, rig->pitch));
    rig->anim_to_fov = 62.0f;

    rig->mode = GF_CAM_FREE_WALK;
    rig->focused_rack_id = -1;
    rig->animating = true;
    rig->anim_to_walk = true;
    rig->anim_t = 0.0f;
    rig->anim_duration = 0.26f;
}

void gf_camera_step(GFCameraRig *rig, float dt) {
    if (!rig) return;
    if (rig->animating) {
        float dur = rig->anim_duration > 0.01f ? rig->anim_duration : 0.25f;
        rig->anim_t += (dt > 0.0f ? dt : 0.0f) / dur;
        if (rig->anim_t >= 1.0f) {
            rig->anim_t = 1.0f;
            rig->animating = false;
        }
        /* Smooth cubic ease-out: 1 - (1 - t)^3 */
        float inv = 1.0f - rig->anim_t;
        float ease = 1.0f - inv * inv * inv;
        rig->pos = gf_vec3_lerp(rig->anim_from_pos, rig->anim_to_pos, ease);
        rig->target = gf_vec3_lerp(rig->anim_from_target, rig->anim_to_target, ease);
        rig->fov_deg = gf_lerpf(rig->anim_from_fov, rig->anim_to_fov, ease);
    } else if (rig->mode == GF_CAM_FREE_WALK) {
        rig->target = gf_vec3_add(rig->pos, dir_from_yaw_pitch(rig->yaw, rig->pitch));
    }
    rig->current_room = gf_camera_detect_room_rig(rig, rig->pos);
}

void gf_camera_compute_matrices(const GFCameraRig *rig, float aspect, float near_z, float far_z,
                                GFMat4 *out_view, GFMat4 *out_proj) {
    if (!rig || !out_view || !out_proj) return;
    GFVec3 up = gf_vec3(0.0f, 1.0f, 0.0f);
    GFVec3 dir = gf_vec3_normalize(gf_vec3_sub(rig->target, rig->pos));
    if (fabsf(dir.y) > 0.99f) {
        up = gf_vec3(0.0f, 0.0f, dir.y > 0.0f ? 1.0f : -1.0f);
    }
    float safe_aspect = aspect > 0.05f ? aspect : 1.0f;
    float eff_fov = effective_fov_deg_for_aspect(rig->fov_deg, safe_aspect);
    *out_view = gf_mat4_look_at(rig->pos, rig->target, up);
    *out_proj = gf_mat4_perspective(eff_fov * (GF_PI / 180.0f),
                                    safe_aspect,
                                    near_z > 0.01f ? near_z : 0.05f,
                                    far_z > 1.0f ? far_z : 80.0f);
}

GFMat4 gf_camera_apply_xr_view(const GFCameraRig *rig, GFMat4 xr_eye_view) {
    if (!rig) return xr_eye_view;
    /* Translate & rotate world into XR stage origin anchored at the active room, stairway, upper level, or terrain floor */
    float cur_floor = rig->pos.y - rig->eye_height;
    float floor_y = (rig->active_level > 0 || cur_floor > 0.05f) ? cur_floor : gf_terrain_height(rig->pos.x, rig->pos.z);
    GFVec3 stage_origin = gf_vec3(rig->pos.x, floor_y, rig->pos.z);
    GFMat4 inv_rot = gf_mat4_rotate_y(-rig->yaw);
    GFMat4 inv_trans = gf_mat4_translate(gf_vec3(-stage_origin.x, -stage_origin.y, -stage_origin.z));
    return gf_mat4_mul(xr_eye_view, gf_mat4_mul(inv_rot, inv_trans));
}

bool gf_camera_is_room_visible(const GFCameraRig *rig, const GFMat4 *view,
                               float fov_deg, float aspect, float far_z, int room_id) {
    if (room_id <= 0 || room_id >= GF_MAX_ROOMS) return true;
    const GFRoomDef *rm = gf_camera_room_def(rig, room_id);
    if (!rm) return false;
    if (rig && room_id == rig->current_room && (!gf_camera_is_outside(rig->pos) || room_id > GF_SANCTUM_ROOM_COUNT)) {
        return true;
    }
    if (!view) return true;

    /* When settled in close-up Rack-Focus, distant rooms behind/across the sanctum are culled */
    if (rig && rig->mode == GF_CAM_RACK_FOCUS && !rig->animating) {
        float dx = rm->center.x - rig->pos.x;
        float dy = (rm->center.y + 1.5f) - rig->pos.y;
        float dz = rm->center.z - rig->pos.z;
        if (dx * dx + dy * dy + dz * dz > 22.0f * 22.0f) return false;
    }

    /* Bounding sphere of vaulted room shell: center (cx, cy + 2.4, cz), radius 9.6m */
    GFVec4 sc_world = {rm->center.x, rm->center.y + 2.4f, rm->center.z, 1.0f};
    GFVec4 sc_view = gf_mat4_mul_vec4(*view, sc_world);
    float radius = 9.6f;

    /* View space looks down -Z: depth = -sc_view.z */
    float depth = -sc_view.z;
    if (depth + radius < 0.05f) return false;   /* Completely behind camera */
    if (depth - radius > far_z) return false;   /* Beyond far plane */

    float safe_aspect = aspect > 0.1f ? aspect : 1.0f;
    float eff_fov = effective_fov_deg_for_aspect(fov_deg, safe_aspect);
    float half_v_rad = eff_fov * (GF_PI / 180.0f) * 0.5f;
    float tan_v = tanf(half_v_rad);
    float tan_h = tan_v * safe_aspect;
    float sec_v = sqrtf(1.0f + tan_v * tan_v);
    float sec_h = sqrtf(1.0f + tan_h * tan_h);

    float max_y = (depth > 0.0f ? depth : 0.0f) * tan_v + radius * sec_v;
    float max_x = (depth > 0.0f ? depth : 0.0f) * tan_h + radius * sec_h;
    if (fabsf(sc_view.y) > max_y) return false;
    if (fabsf(sc_view.x) > max_x) return false;

    return true;
}
