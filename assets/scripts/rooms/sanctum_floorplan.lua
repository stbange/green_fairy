-- Seven-Room Retro-3D Synth Sanctum Architectural Floorplan, Embedded Citadel & Explorable Grounds

local Floorplan = {
    wisps = {},
    spires = {},
    shells = {},
    arches = {},
    gatehouses = {},
    waymarkers = {},
    trail_wisps = {},
    stairways = {},
    level2_ring = -1,
    landscape = -1,
    bastion = -1,
    pedestal = -1,
    time = 0.0,
}

local CORRIDOR_LINKS = {
    {6, 1}, {6, 2}, {6, 3}, {6, 4}, {6, 5}, {6, 7},
    {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 7}, {7, 1},
}

local OUTER_GATE_ROOMS = {1, 2, 3, 4, 5, 7}

function Floorplan.build_architecture()
    Floorplan.wisps = {}
    Floorplan.spires = {}
    Floorplan.shells = {}
    Floorplan.arches = {}
    Floorplan.gatehouses = {}
    Floorplan.waymarkers = {}
    Floorplan.trail_wisps = {}
    Floorplan.stairways = {}
    Floorplan.level2_ring = -1

    -- Continuous surrounding landscape terrain (R=23.5..132m) & fortified Citadel Bastion foundation
    Floorplan.landscape = gf.scene.add_mesh("models/citadel_landscape.obj", 0)
    gf.scene.set_transform(Floorplan.landscape, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    gf.scene.set_tint(Floorplan.landscape, 0.24, 0.44, 0.40, 1.0)

    Floorplan.bastion = gf.scene.add_mesh("models/citadel_bastion.obj", 0)
    gf.scene.set_transform(Floorplan.bastion, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    gf.scene.set_tint(Floorplan.bastion, 0.34, 0.42, 0.46, 1.0)

    -- Twin East (+X) & West (-X) Citadel Grand Stairways rising from Room 6 arches up to Level 2 (y=5.6m)
    for si, syaw in ipairs({0.0, math.pi}) do
        local st = gf.scene.add_mesh("models/citadel_stairway.obj", 0)
        gf.scene.set_transform(st, 0.0, 0.0, 0.0, 0.0, syaw, 0.0, 1.0, 1.0, 1.0)
        gf.scene.set_tint(st, 0.56, 0.68, 0.72, 1.0)
        Floorplan.stairways[#Floorplan.stairways + 1] = st

        local sdir = (si == 1) and 1.0 or -1.0
        for _, end_pt in ipairs({{6.92, 2.05}, {16.65, 7.65}}) do
            for _, zsign in ipairs({-1.0, 1.0}) do
                local tw = gf.scene.add_sprite("sprites/fairy_wisp.tga", 0)
                local lx, ly, lz = sdir * end_pt[1], end_pt[2], zsign * 1.90
                gf.scene.set_transform(tw, lx, ly, lz, 0, 0, 0, 1, 1, 1)
                gf.scene.set_sprite_anim(tw, 0.56, 0.56, 4, (si + (zsign > 0 and 1 or 0)) % 4)
                gf.scene.set_tint(tw, 0.44, 0.98, 0.86, 0.94)
                Floorplan.trail_wisps[#Floorplan.trail_wisps + 1] = {
                    id = tw, x = lx, y = ly, z = lz, phase = si * 1.4 + zsign * 0.6 + end_pt[1] * 0.1,
                }
            end
        end
    end

    -- Walkable Level 2 Hexagonal Skywalk Gallery Ring & Central Keep Balcony (y=5.6m)
    Floorplan.level2_ring = gf.scene.add_mesh("models/citadel_level2_ring.obj", 0)
    gf.scene.set_transform(Floorplan.level2_ring, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    gf.scene.set_tint(Floorplan.level2_ring, 0.52, 0.62, 0.68, 1.0)

    local rooms = gf.spatial.rooms()
    for _, rm in ipairs(rooms) do
        local th = rm.theme
        -- Vaulted octagonal room shell
        local shell = gf.scene.add_mesh("models/room_shell.obj", rm.id)
        gf.scene.set_transform(shell, rm.x, 0.0, rm.z, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
        gf.scene.set_tint(shell, 0.45 + th[1] * 0.55, 0.45 + th[2] * 0.55, 0.45 + th[3] * 0.55, 1.0)
        Floorplan.shells[#Floorplan.shells + 1] = { id = shell, theme = th }

        -- Optional decorative voxel sanctum spires flanking the rear archway
        local sp = gf.scene.add_voxel("voxels/fairy_spire.gfvox", rm.id)
        gf.scene.set_transform(sp, rm.x - 4.2, 0.05, rm.z - 4.2, 0.0, 0.4, 0.0, 0.9, 0.9, 0.9)
        gf.scene.set_tint(sp, th[1], th[2], th[3], 1.0)
        Floorplan.spires[#Floorplan.spires + 1] = sp

        -- Audio-reactive floating Green Fairy light wisp per room crown
        local w = gf.scene.add_sprite("sprites/fairy_wisp.tga", rm.id)
        gf.scene.set_transform(w, rm.x, 3.1, rm.z, 0, 0, 0, 1, 1, 1)
        gf.scene.set_sprite_anim(w, 0.72, 0.72, 4, 0)
        gf.scene.set_tint(w, th[1], th[2], th[3], 0.92)
        Floorplan.wisps[#Floorplan.wisps + 1] = { id = w, cx = rm.x, cz = rm.z, phase = rm.id * 0.9 }
    end

    -- 6 Twin-Tower Citadel Gatehouses & Exterior Trail Lanterns opening onto the surrounding landscape
    for gi, rid in ipairs(OUTER_GATE_ROOMS) do
        local rm = rooms[rid]
        local d = math.sqrt(rm.x * rm.x + rm.z * rm.z)
        local dx, dz = rm.x / d, rm.z / d
        local tx, tz = -dz, dx
        local yaw = math.atan(dx, dz)

        local gh = gf.scene.add_mesh("models/citadel_gatehouse.obj", 0)
        gf.scene.set_transform(gh, dx * 25.4, 0.0, dz * 25.4, 0.0, yaw, 0.0, 1.0, 1.0, 1.0)
        gf.scene.set_tint(gh, 0.40, 0.48, 0.52, 1.0)
        Floorplan.gatehouses[#Floorplan.gatehouses + 1] = gh

        -- Stone waymarker lanterns flanking each stone causeway exit into the valley
        for _, side in ipairs({-1.0, 1.0}) do
            local wx = dx * 40.0 + tx * (side * 3.4)
            local wz = dz * 40.0 + tz * (side * 3.4)
            local wy = gf.spatial.terrain_height(wx, wz)
            local wm = gf.scene.add_mesh("models/env_ruin_pillar.obj", 0)
            gf.scene.set_transform(wm, wx, wy - 0.15, wz, 0.0, yaw, 0.0, 0.34, 0.62, 0.34)
            gf.scene.set_tint(wm, 0.42, 0.50, 0.54, 1.0)
            Floorplan.waymarkers[#Floorplan.waymarkers + 1] = wm

            local tw = gf.scene.add_sprite("sprites/fairy_wisp.tga", 0)
            gf.scene.set_transform(tw, wx, wy + 2.35, wz, 0, 0, 0, 1, 1, 1)
            gf.scene.set_sprite_anim(tw, 0.78, 0.78, 4, (gi + (side > 0 and 1 or 0)) % 4)
            gf.scene.set_tint(tw, 0.55, 0.98, 0.84, 0.92)
            Floorplan.trail_wisps[#Floorplan.trail_wisps + 1] = {
                id = tw, x = wx, y = wy + 2.35, z = wz, phase = gi * 1.1 + side * 0.5,
            }
        end
    end

    -- 12 Inter-room corridor bridges & overhead cable conduit arches
    for _, link in ipairs(CORRIDOR_LINKS) do
        local ra = rooms[link[1]]
        local rb = rooms[link[2]]
        local mx = (ra.x + rb.x) * 0.5
        local mz = (ra.z + rb.z) * 0.5
        local dx = rb.x - ra.x
        local dz = rb.z - ra.z
        local dist = math.sqrt(dx * dx + dz * dz)
        local yaw = math.atan(dx, dz)
        local arch = gf.scene.add_mesh("models/archway_conduit.obj", 0)
        gf.scene.set_transform(arch, mx, 0.0, mz, 0.0, yaw, 0.0, 1.0, 1.0, math.max(1.0, (dist - 10.5) / 4.0))
        gf.scene.set_tint(arch, 0.55, 0.92, 0.82, 1.0)
        Floorplan.arches[#Floorplan.arches + 1] = arch
    end

    -- Central Room 6 Holographic XYZ Morph Pedestal
    Floorplan.pedestal = gf.scene.add_mesh("models/morph_pedestal.obj", 6)
    gf.scene.set_transform(Floorplan.pedestal, 0.0, 0.0, -1.35, 0.0, 0.0, 0.0, 1.15, 1.05, 1.15)
    gf.scene.set_tint(Floorplan.pedestal, 0.45, 1.0, 0.84, 1.0)
end

function Floorplan.apply_world_tint(r, g, b, land_rgb, acc_rgb)
    -- Keep foreground sanctum & Citadel masonry in stately dark basalt/gunmetal slate
    -- with refined ambient bounce reflection so it stands out sharply against the biome terrain.
    for _, sh in ipairs(Floorplan.shells) do
        local th = sh.theme
        gf.scene.set_tint(sh.id,
            0.22 + th[1] * 0.07 + r * 0.09,
            0.24 + th[2] * 0.07 + g * 0.09,
            0.28 + th[3] * 0.07 + b * 0.09, 1.0)
    end
    for _, arch in ipairs(Floorplan.arches) do
        gf.scene.set_tint(arch, 0.30 + r * 0.12, 0.32 + g * 0.12, 0.36 + b * 0.12, 1.0)
    end
    for _, sp in ipairs(Floorplan.spires) do
        gf.scene.set_tint(sp, 0.28 + r * 0.26, 0.30 + g * 0.26, 0.34 + b * 0.26, 1.0)
    end
    if Floorplan.bastion and Floorplan.bastion > 0 then
        gf.scene.set_tint(Floorplan.bastion, 0.50 + r * 0.28, 0.52 + g * 0.28, 0.56 + b * 0.28, 1.0)
    end
    for _, st in ipairs(Floorplan.stairways) do
        gf.scene.set_tint(st, 0.58 + r * 0.28, 0.62 + g * 0.28, 0.66 + b * 0.28, 1.0)
    end
    if Floorplan.level2_ring and Floorplan.level2_ring > 0 then
        gf.scene.set_tint(Floorplan.level2_ring, 0.52 + r * 0.26, 0.56 + g * 0.26, 0.62 + b * 0.26, 1.0)
    end
    for _, gh in ipairs(Floorplan.gatehouses) do
        gf.scene.set_tint(gh, 0.54 + r * 0.30, 0.56 + g * 0.30, 0.60 + b * 0.30, 1.0)
    end
    for _, wm in ipairs(Floorplan.waymarkers) do
        gf.scene.set_tint(wm, 0.36 + r * 0.26, 0.38 + g * 0.26, 0.42 + b * 0.26, 1.0)
    end
    local lr = land_rgb and land_rgb[1] or (0.24 + r * 0.55)
    local lg = land_rgb and land_rgb[2] or (0.32 + g * 0.55)
    local lb = land_rgb and land_rgb[3] or (0.30 + b * 0.55)
    if Floorplan.landscape and Floorplan.landscape > 0 then
        gf.scene.set_tint(Floorplan.landscape, lr, lg, lb, 1.0)
    end
    local ar = acc_rgb and acc_rgb[1] or 0.55
    local ag = acc_rgb and acc_rgb[2] or 0.98
    local ab = acc_rgb and acc_rgb[3] or 0.84
    for _, tw in ipairs(Floorplan.trail_wisps) do
        gf.scene.set_tint(tw.id, ar, ag, ab, 0.94)
    end
    if Floorplan.pedestal and Floorplan.pedestal > 0 then
        gf.scene.set_tint(Floorplan.pedestal, 0.32 + r * 0.24, 0.35 + g * 0.24, 0.38 + b * 0.24, 1.0)
    end
end

function Floorplan.update(dt, tel, motion)
    local step = dt or 0.016
    local spd = (motion and motion.speed) or 0.45
    local amp = (motion and motion.amp) or 0.55
    local play_spd = (motion and motion.play_speed) or 0.0
    local pace = (0.28 + play_spd * 0.42) * spd
    Floorplan.time = Floorplan.time + step * pace
    local t = Floorplan.time
    local energy = tel and ((tel.rms_l or 0) + (tel.rms_r or 0)) * 0.5 or 0.0
    local frame = math.floor(t * 4.5) % 4

    for _, w in ipairs(Floorplan.wisps) do
        local ang = t * 0.55 + w.phase
        local orbit_r = 1.6 * (0.35 + amp * 0.65)
        local wx = w.cx + math.cos(ang) * orbit_r
        local wz = w.cz + math.sin(ang) * orbit_r
        local wy = 3.05 + (math.sin(ang * 1.5) * 0.14 + energy * 0.18) * amp
        local sc = 0.96 + energy * 0.24 * amp
        gf.scene.set_transform(w.id, wx, wy, wz, 0, 0, 0, sc, sc, 1.0)
        gf.scene.set_sprite_anim(w.id, 0.70, 0.70, 4, frame)
    end
    for _, tw in ipairs(Floorplan.trail_wisps) do
        local bob = (math.sin(t * 1.1 + tw.phase) * 0.12 + energy * 0.14) * amp
        local sc = 0.96 + energy * 0.20 * amp
        gf.scene.set_transform(tw.id, tw.x, tw.y + bob, tw.z, 0, 0, 0, sc, sc, 1.0)
        gf.scene.set_sprite_anim(tw.id, 0.80, 0.80, 4, (frame + math.floor(tw.phase)) % 4)
    end
end

return Floorplan
