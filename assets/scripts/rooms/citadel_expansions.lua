-- Green Fairy: Dynamic Multi-Room & Multi-Level Citadel Expansion System
-- Builds 5 Modular Synthesizer Wings (11 DSP engines) as either:
--   "upper_level" -> Stacked Citadel Level 2 (y=5.6m) & Level 3 Crown Observatory (y=15.6m)
--   "pavilion"    -> Outer Valley Landscape Pavilions (R=44m, y=terrain_height)

local RB = require("rooms.rack_builder")

local Expansions = {
    active = {},      -- wing_key -> { wing, mode, room_id, level, tag, name, x, y, z, theme }
    order = {"resonator", "westcoast", "percussion", "generative", "acoustics"},
    wisps = {},
}

local WINGS = {
    resonator = {
        id = 8,
        name = "Resonance + Strings Hall",
        short = "RES",
        theme = {0.28, 0.96, 0.88},
        upper = { x =   0.0, y =  5.6, z = -18.0, level = 1, yaw =  0.00, sx =  0.0, sz =  3.1, bridge = {  0.0, 5.6, -9.0,  0.00 } },
        pav   = { x =  12.0, y =  0.0, z = -42.5, level = 0, yaw =  0.22, sx = -0.8, sz =  3.0 },
    },
    westcoast = {
        id = 9,
        name = "West Coast + Vocal Hall",
        short = "WC",
        theme = {0.98, 0.62, 0.28},
        upper = { x =  16.0, y =  5.6, z = -10.0, level = 1, yaw =  1.05, sx = -2.5, sz =  1.7, bridge = {  8.0, 5.6, -5.0,  1.01 } },
        pav   = { x =  39.0, y =  0.0, z = -21.0, level = 0, yaw =  1.05, sx = -2.4, sz =  1.6 },
    },
    percussion = {
        id = 10,
        name = "Euclidean Drum + Chaos Forge",
        short = "DRM",
        theme = {0.98, 0.36, 0.56},
        upper = { x =   0.0, y =  5.6, z =  18.0, level = 1, yaw =  3.14, sx =  0.0, sz = -3.1, bridge = {  0.0, 5.6,  9.0,  0.00 } },
        pav   = { x =  38.0, y =  0.0, z =  22.0, level = 0, yaw =  2.09, sx = -2.4, sz = -1.6 },
    },
    generative = {
        id = 11,
        name = "Turing + Maths Spire",
        short = "GEN",
        theme = {0.92, 0.84, 0.28},
        upper = { x = -16.0, y =  5.6, z =  10.0, level = 1, yaw = -2.09, sx =  2.5, sz = -1.7, bridge = { -8.0, 5.6,  5.0,  1.01 } },
        pav   = { x = -38.0, y =  0.0, z =  22.0, level = 0, yaw = -2.09, sx =  2.4, sz = -1.6 },
    },
    acoustics = {
        id = 12,
        name = "Spectral + Tape Observatory",
        short = "SPC",
        theme = {0.66, 0.48, 1.00},
        upper = { x =   0.0, y = 15.6, z =   0.0, level = 2, yaw =  0.00, sx =  0.0, sz =  3.2, bridge = {  0.0, 11.6, 0.0,  0.00 } },
        pav   = { x = -39.0, y =  0.0, z = -21.0, level = 0, yaw = -1.05, sx =  2.4, sz =  1.6 },
    },
}

local function build_architecture(room_id, cx, cy, cz, level, mode, th, spec)
    -- Vaulted octagonal chamber shell perched on upper Citadel level or outdoor hillside
    local shell = gf.scene.add_mesh("models/room_shell.obj", room_id)
    gf.scene.set_transform(shell, cx, cy, cz, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0)
    gf.scene.set_tint(shell, 0.28 + th[1] * 0.28, 0.30 + th[2] * 0.28, 0.34 + th[3] * 0.28, 1.0)

    -- Decorative corner buttress pillars grounding upper towers & outdoor pavilions
    local pillar_r = 5.4
    for i = 0, 3 do
        local ang = (i * 0.5 + 0.25) * math.pi
        local px = cx + math.cos(ang) * pillar_r
        local pz = cz + math.sin(ang) * pillar_r
        local p = gf.scene.add_mesh("models/env_ruin_pillar.obj", room_id)
        if level == 2 then
            gf.scene.set_transform(p, px, cy - 4.4, pz, 0.0, ang, 0.0, 0.44, 1.25, 0.44)
        elseif level == 1 then
            gf.scene.set_transform(p, px, cy - 2.6, pz, 0.0, ang, 0.0, 0.46, 0.92, 0.46)
        else
            gf.scene.set_transform(p, px, cy - 0.5, pz, 0.0, ang, 0.0, 0.44, 0.86, 0.44)
        end
        gf.scene.set_tint(p, 0.34 + th[1] * 0.16, 0.36 + th[2] * 0.16, 0.40 + th[3] * 0.16, 1.0)
    end

    -- Elevated skybridge conduit for Level 2/3 OR grand stone gateway arch for Outer Pavilions
    if mode == "upper_level" and spec.bridge then
        local br = spec.bridge
        local arch = gf.scene.add_mesh("models/archway_conduit.obj", room_id)
        if level == 2 then
            -- Crown pedestal vault resting neatly underneath the Level 3 floor (top 15.35m < 15.6m)
            gf.scene.set_transform(arch, 0.0, 11.6, 0.0, 0.0, 0.0, 0.0, 1.32, 1.00, 1.32)
        else
            gf.scene.set_transform(arch, br[1], br[2], br[3], 0.0, br[4], 0.0, 1.0, 1.0, 1.95)
        end
        gf.scene.set_tint(arch, 0.42 + th[1] * 0.35, 0.44 + th[2] * 0.35, 0.48 + th[3] * 0.35, 1.0)
    elseif mode == "pavilion" then
        local yaw = math.atan(-cx, -cz)
        local gate = gf.scene.add_mesh("models/citadel_gatehouse.obj", room_id)
        gf.scene.set_transform(gate, cx + math.sin(yaw) * 6.4, cy - 0.1, cz + math.cos(yaw) * 6.4, 0.0, yaw, 0.0, 0.56, 0.62, 0.56)
        gf.scene.set_tint(gate, 0.42 + th[1] * 0.22, 0.44 + th[2] * 0.22, 0.48 + th[3] * 0.22, 1.0)
    end

    -- Voxel spire & floating luminous crown wisp
    local sp = gf.scene.add_voxel("voxels/fairy_spire.gfvox", room_id)
    gf.scene.set_transform(sp, cx - 3.8, cy + 0.05, cz - 3.8, 0.0, 0.4, 0.0, 0.85, 0.85, 0.85)
    gf.scene.set_tint(sp, th[1], th[2], th[3], 1.0)

    local w = gf.scene.add_sprite("sprites/fairy_wisp.tga", room_id)
    gf.scene.set_transform(w, cx, cy + 3.1, cz, 0, 0, 0, 1, 1, 1)
    gf.scene.set_sprite_anim(w, 0.80, 0.80, 4, room_id % 4)
    gf.scene.set_tint(w, th[1], th[2], th[3], 0.94)
    Expansions.wisps[room_id] = { id = w, cx = cx, cy = cy + 3.1, cz = cz, phase = room_id * 0.8 }
end

local function build_wing_racks(wing, room_id, cx, cy, cz, yaw, th)
    -- Place 2 angled 3D hardware racks facing the room spawn vantage
    local fx = math.sin(yaw)
    local fz = -math.cos(yaw)
    local rx = math.cos(yaw)
    local rz = math.sin(yaw)

    local function rack_pose(side)
        local x = cx + fx * 2.55 + rx * (side * 1.95)
        local z = cz + fz * 2.55 + rz * (side * 1.95)
        local r_yaw = math.atan(cx - x, cz - z)
        return x, cy + 1.52, z, r_yaw
    end

    local ax, ay, az, ayaw = rack_pose(-1.0)
    local bx, by, bz, byaw = rack_pose( 1.0)
    local col4 = {th[1], th[2], th[3], 1.0}

    if wing == "resonator" then
        local rk1 = RB.add_rack(room_id, "MODAL RESONATOR (12-MODE BANK)", ax, ay, az, ayaw, 2.38, 1.88, col4)
        RB.add_controls(room_id, rk1, {
            {kind="knob",      x=-0.78, y= 0.48, w=0.12,           min=0,    max=1,    param="modal.mix",        label="MIX"},
            {kind="knob",      x=-0.26, y= 0.48, w=0.12,           min=0,    max=1,    param="modal.structure",  label="STRUCT"},
            {kind="knob",      x= 0.26, y= 0.48, w=0.12,           min=0,    max=1,    param="modal.brightness", label="BRIGHT"},
            {kind="knob",      x= 0.78, y= 0.48, w=0.12,           min=0,    max=1,    param="modal.damping",    label="DAMPING"},
            {kind="knob",      x=-0.45, y= 0.04, w=0.12,           min=0.05, max=0.95, param="modal.position",   label="STRIKE POS"},
            {kind="step_dial", x= 0.45, y= 0.04, w=0.12, steps=4,  min=0,    max=3,    param="modal.exciter",    label="EXCITER", color=RB.COLOR_DIAL},
            {kind="button",    x= 0.00, y=-0.34, w=1.18, h=0.13,                       label="< CITADEL BRIDGE", action="citadel:bridge", color=RB.COLOR_BUTTON},
        })
        RB.add_jack_strip(room_id, rk1, -0.68, {
            {"modal.in",       false, "EXT IN",  "audio"},
            {"modal.pitch_cv", false, "PITCH",   "cv"},
            {"modal.out",      true,  "MOD OUT", "audio"},
        })

        local rk2 = RB.add_rack(room_id, "SYMPATHETIC 6-STRING HARP", bx, by, bz, byaw, 2.38, 1.88, {0.36, 0.94, 1.0, 1.0})
        RB.add_controls(room_id, rk2, {
            {kind="knob",   x=-0.78, y= 0.48, w=0.12, min=0,    max=1,    param="harp.mix",       label="MIX"},
            {kind="knob",   x=-0.26, y= 0.48, w=0.12, min=0.05, max=0.95, param="harp.pick_pos",  label="PICK POS"},
            {kind="knob",   x= 0.26, y= 0.48, w=0.12, min=0,    max=0.85, param="harp.stiffness", label="STIFF"},
            {kind="knob",   x= 0.78, y= 0.48, w=0.12, min=0.02, max=0.95, param="harp.damping",   label="DAMP"},
            {kind="knob",   x= 0.00, y= 0.02, w=0.13, min=0,    max=0.45, param="harp.sympathy",  label="SYMPATHY"},
            {kind="button", x= 0.00, y=-0.34, w=1.18, h=0.13,             label="REMOVE WING",    action="citadel:remove:resonator", color={0.92, 0.44, 0.42, 1.0}},
        })
        RB.add_jack_strip(room_id, rk2, -0.68, {
            {"harp.out", true, "HARP OUT", "audio"},
        })

    elseif wing == "westcoast" then
        local rk1 = RB.add_rack(room_id, "WEST COAST WAVEFOLDER + VACTROL LPG", ax, ay, az, ayaw, 2.46, 1.92, col4)
        RB.add_controls(room_id, rk1, {
            {kind="knob",      x=-0.84, y= 0.50, w=0.11,          min=0,    max=1,    param="wc.mix",         label="MIX"},
            {kind="knob",      x=-0.28, y= 0.50, w=0.11,          min=0.25, max=8.0,  param="wc.ratio",       label="MOD RATIO"},
            {kind="knob",      x= 0.28, y= 0.50, w=0.11,          min=0,    max=4.0,  param="wc.tzfm",        label="TZFM"},
            {kind="knob",      x= 0.84, y= 0.50, w=0.11,          min=0,    max=1.0,  param="wc.fold",        label="WAVEFOLD"},
            {kind="knob",      x=-0.84, y= 0.06, w=0.11,          min=-0.6, max=0.6,  param="wc.symmetry",    label="SYMMETRY"},
            {kind="knob",      x=-0.28, y= 0.06, w=0.11,          min=0.05, max=2.5,  param="wc.lpg_decay",   label="LPG DECAY"},
            {kind="step_dial", x= 0.28, y= 0.06, w=0.11, steps=4, min=0,    max=3,    param="wc.lpg_mode",    label="LPG MODE", color=RB.COLOR_DIAL},
            {kind="knob",      x= 0.84, y= 0.06, w=0.11,          min=0.1,  max=16.0, param="wc.uncert_rate", label="UNCERT HZ"},
        })
        RB.add_jack_strip(room_id, rk1, -0.68, {
            {"wc.trig_in",    false, "LPG PING", "trig"},
            {"wc.pitch_cv",   false, "PITCH",    "cv"},
            {"wc.out",        true,  "WC OUT",   "audio"},
            {"wc.uncert_out", true,  "UNCERT",   "cv"},
        })

        local rk2 = RB.add_rack(room_id, "VOCAL TRACT / CHOIR FORMANT SYNTH", bx, by, bz, byaw, 2.38, 1.88, {0.98, 0.78, 0.44, 1.0})
        RB.add_controls(room_id, rk2, {
            {kind="knob",   x=-0.78, y= 0.48, w=0.12, min=0,   max=1,  param="vocal.mix",     label="MIX"},
            {kind="knob",   x=-0.26, y= 0.48, w=0.12, min=0,   max=1,  param="vocal.vowel",   label="VOWEL"},
            {kind="knob",   x= 0.26, y= 0.48, w=0.12, min=-12, max=12, param="vocal.shift",   label="FORMANT"},
            {kind="knob",   x= 0.78, y= 0.48, w=0.12, min=0,   max=1,  param="vocal.breath",  label="BREATH"},
            {kind="knob",   x= 0.00, y= 0.04, w=0.12, min=0,   max=1,  param="vocal.vibrato", label="VIBRATO"},
            {kind="button", x=-0.56, y=-0.34, w=0.92, h=0.13,          label="< BRIDGE",      action="citadel:bridge", color=RB.COLOR_BUTTON},
            {kind="button", x= 0.56, y=-0.34, w=0.92, h=0.13,          label="REMOVE WING",   action="citadel:remove:westcoast", color={0.92, 0.44, 0.42, 1.0}},
        })
        RB.add_jack_strip(room_id, rk2, -0.68, {
            {"vocal.pitch_cv", false, "PITCH",   "cv"},
            {"vocal.out",      true,  "VOC OUT", "audio"},
        })

    elseif wing == "percussion" then
        local rk1 = RB.add_rack(room_id, "EUCLIDEAN 4-LANE DRUM FORGE", ax, ay, az, ayaw, 2.52, 1.96, col4)
        RB.add_controls(room_id, rk1, {
            {kind="switch", x=-0.92, y= 0.52, w=0.10, min=0, max=1,  param="drums.enabled",      label="RUN",     color=RB.COLOR_SWITCH},
            {kind="knob",   x=-0.46, y= 0.52, w=0.11, min=0, max=1,  param="drums.mix",          label="MIX"},
            {kind="knob",   x= 0.00, y= 0.52, w=0.11, min=0, max=1,  param="drums.tone",         label="TONE"},
            {kind="knob",   x= 0.46, y= 0.52, w=0.11, min=0, max=15, param="drums.rot",          label="ROTATE"},
            {kind="knob",   x= 0.92, y= 0.52, w=0.11, min=1, max=16, param="drums.kick_steps",   label="KD STEP"},
            {kind="knob",   x=-0.92, y= 0.06, w=0.11, min=0, max=16, param="drums.kick_pulses",  label="KD HIT"},
            {kind="knob",   x=-0.46, y= 0.06, w=0.11, min=0, max=16, param="drums.snare_pulses", label="SN HIT"},
            {kind="knob",   x= 0.00, y= 0.06, w=0.11, min=0, max=16, param="drums.hat_pulses",   label="HH HIT"},
            {kind="knob",   x= 0.46, y= 0.06, w=0.11, min=0, max=16, param="drums.tom_pulses",   label="TM HIT"},
            {kind="knob",   x= 0.92, y= 0.06, w=0.11, min=1, max=16, param="drums.tom_steps",    label="TM STEP"},
        })
        RB.add_jack_strip(room_id, rk1, -0.68, {
            {"drums.out",      true, "DRUM OUT", "audio"},
            {"drums.trig_out", true, "TRIG OUT", "trig"},
        })

        local rk2 = RB.add_rack(room_id, "CHAOS STRANGE ATTRACTOR", bx, by, bz, byaw, 2.38, 1.88, {1.0, 0.54, 0.36, 1.0})
        RB.add_controls(room_id, rk2, {
            {kind="step_dial", x=-0.76, y= 0.48, w=0.12, steps=3, min=0, max=2, param="chaos.model",     label="SYSTEM", color=RB.COLOR_DIAL},
            {kind="knob",      x=-0.25, y= 0.48, w=0.12,          min=0, max=1, param="chaos.rate",      label="RATE"},
            {kind="knob",      x= 0.25, y= 0.48, w=0.12,          min=0, max=1, param="chaos.rho",       label="BIFURC"},
            {kind="knob",      x= 0.76, y= 0.48, w=0.12,          min=0, max=1, param="chaos.audio_mix", label="AUD MIX"},
            {kind="knob",      x= 0.00, y= 0.04, w=0.12,          min=0, max=1, param="chaos.cv_depth",  label="CV DEPTH"},
            {kind="button",    x=-0.56, y=-0.34, w=0.92, h=0.13,                label="< BRIDGE",        action="citadel:bridge", color=RB.COLOR_BUTTON},
            {kind="button",    x= 0.56, y=-0.34, w=0.92, h=0.13,                label="REMOVE WING",     action="citadel:remove:percussion", color={0.92, 0.44, 0.42, 1.0}},
        })
        RB.add_jack_strip(room_id, rk2, -0.68, {
            {"chaos.audio_out", true, "AUD OUT", "audio"},
            {"chaos.cv_out",    true, "CV OUT",  "cv"},
        })

    elseif wing == "generative" then
        local rk1 = RB.add_rack(room_id, "TURING MACHINE + QUANTIZER + LOGIC", ax, ay, az, ayaw, 2.42, 1.90, col4)
        RB.add_controls(room_id, rk1, {
            {kind="switch",    x=-0.80, y= 0.50, w=0.10,          min=0, max=1,  param="turing.enabled",    label="RUN",   color=RB.COLOR_SWITCH},
            {kind="knob",      x=-0.26, y= 0.50, w=0.12,          min=0, max=1,  param="turing.lock",       label="LOCK"},
            {kind="knob",      x= 0.26, y= 0.50, w=0.12,          min=2, max=16, param="turing.length",     label="BITS"},
            {kind="step_dial", x= 0.80, y= 0.50, w=0.12, steps=6, min=0, max=5,  param="turing.scale",      label="SCALE", color=RB.COLOR_DIAL},
            {kind="knob",      x=-0.42, y= 0.04, w=0.12,          min=1, max=8,  param="turing.clock_div",  label="CLK DIV"},
            {kind="step_dial", x= 0.42, y= 0.04, w=0.12, steps=4, min=0, max=3,  param="turing.logic_mode", label="LOGIC", color=RB.COLOR_DIAL},
        })
        RB.add_jack_strip(room_id, rk1, -0.68, {
            {"turing.pitch_cv",  true, "PITCH",  "cv"},
            {"turing.gate_out",  true, "GATE",   "trig"},
            {"turing.logic_out", true, "LOGIC",  "trig"},
        })

        local rk2 = RB.add_rack(room_id, "DUAL FUNCTION GENERATOR (MATHS)", bx, by, bz, byaw, 2.42, 1.90, {0.42, 0.96, 0.72, 1.0})
        RB.add_controls(room_id, rk2, {
            {kind="knob",   x=-0.82, y= 0.50, w=0.11, min=0.004, max=3.0, param="maths.rise1",     label="RISE 1"},
            {kind="knob",   x=-0.28, y= 0.50, w=0.11, min=0.004, max=3.0, param="maths.fall1",     label="FALL 1"},
            {kind="switch", x= 0.28, y= 0.50, w=0.10, min=0,     max=1,   param="maths.cycle1",    label="CYC 1", color=RB.COLOR_SWITCH},
            {kind="knob",   x= 0.82, y= 0.50, w=0.11, min=0,     max=1,   param="maths.exp_curve", label="EXP"},
            {kind="knob",   x=-0.56, y= 0.06, w=0.11, min=0.004, max=3.0, param="maths.rise2",     label="RISE 2"},
            {kind="knob",   x= 0.00, y= 0.06, w=0.11, min=0.004, max=3.0, param="maths.fall2",     label="FALL 2"},
            {kind="switch", x= 0.56, y= 0.06, w=0.10, min=0,     max=1,   param="maths.cycle2",    label="CYC 2", color=RB.COLOR_SWITCH},
            {kind="button", x=-0.56, y=-0.32, w=0.92, h=0.13,             label="< BRIDGE",        action="citadel:bridge", color=RB.COLOR_BUTTON},
            {kind="button", x= 0.56, y=-0.32, w=0.92, h=0.13,             label="REMOVE WING",     action="citadel:remove:generative", color={0.92, 0.44, 0.42, 1.0}},
        })
        RB.add_jack_strip(room_id, rk2, -0.68, {
            {"maths.in1",     false, "IN 1",  "cv"},
            {"maths.in2",     false, "IN 2",  "cv"},
            {"maths.out1",    true,  "OUT 1", "cv"},
            {"maths.out2",    true,  "OUT 2", "cv"},
            {"maths.eor_out", true,  "EOR",   "trig"},
        })

    elseif wing == "acoustics" then
        local rk1 = RB.add_rack(room_id, "SPECTRAL FREEZE + 3D SPATIAL LINK", ax, ay, az, ayaw, 2.46, 1.92, col4)
        RB.add_controls(room_id, rk1, {
            {kind="knob",   x=-0.84, y= 0.50, w=0.11, min=0,   max=1,  param="spectral.mix",         label="SPC MIX"},
            {kind="switch", x=-0.28, y= 0.50, w=0.10, min=0,   max=1,  param="spectral.freeze",      label="FREEZE", color=RB.COLOR_SWITCH},
            {kind="knob",   x= 0.28, y= 0.50, w=0.11, min=0,   max=1,  param="spectral.blur",        label="BLUR"},
            {kind="knob",   x= 0.84, y= 0.50, w=0.11, min=-12, max=12, param="spectral.shift",       label="SHIFT"},
            {kind="knob",   x=-0.84, y= 0.06, w=0.11, min=-1,  max=1,  param="spectral.tilt",        label="TILT"},
            {kind="switch", x=-0.28, y= 0.06, w=0.10, min=0,   max=1,  param="spatial.link_enabled", label="3D LINK", color=RB.COLOR_SWITCH},
            {kind="knob",   x= 0.28, y= 0.06, w=0.11, min=0,   max=1,  param="spatial.outdoor_air",  label="SKY AIR"},
            {kind="knob",   x= 0.84, y= 0.06, w=0.11, min=0,   max=1,  param="spatial.depth",        label="3D WIDE"},
        })
        RB.add_jack_strip(room_id, rk1, -0.68, {
            {"spectral.in",  false, "SPC IN",  "audio"},
            {"spectral.out", true,  "SPC OUT", "audio"},
        })

        local rk2 = RB.add_rack(room_id, "TAPE ECHO, BBD CHORUS + MICRO-LOOPER", bx, by, bz, byaw, 2.52, 1.96, {0.42, 0.86, 1.0, 1.0})
        RB.add_controls(room_id, rk2, {
            {kind="knob",   x=-0.92, y= 0.54, w=0.105, min=0,    max=1,    param="tape.mix",          label="TAPE"},
            {kind="knob",   x=-0.46, y= 0.54, w=0.105, min=0.04, max=1.1,  param="tape.time",         label="TIME"},
            {kind="knob",   x= 0.00, y= 0.54, w=0.105, min=0,    max=0.90, param="tape.feedback",     label="FDBK"},
            {kind="knob",   x= 0.46, y= 0.54, w=0.105, min=0,    max=1,    param="tape.wow",          label="WOW"},
            {kind="knob",   x= 0.92, y= 0.54, w=0.105, min=0,    max=1,    param="tape.sat",          label="SAT"},
            {kind="knob",   x=-0.92, y= 0.08, w=0.105, min=0,    max=1,    param="tape.bbd_mix",      label="BBD MIX"},
            {kind="knob",   x=-0.46, y= 0.08, w=0.105, min=0.1,  max=6.0,  param="tape.bbd_rate",     label="BBD HZ"},
            {kind="knob",   x= 0.00, y= 0.08, w=0.105, min=0,    max=1,    param="tape.crush",        label="CRUSH"},
            {kind="switch", x= 0.46, y= 0.08, w=0.095, min=0,    max=1,    param="tape.micro_freeze", label="M-FRZ", color=RB.COLOR_SWITCH},
            {kind="knob",   x= 0.92, y= 0.08, w=0.105, min=0,    max=1,    param="tape.micro_mix",    label="MICRO"},
            {kind="button", x=-0.56, y=-0.30, w=0.92, h=0.12,              label="< BRIDGE",          action="citadel:bridge", color=RB.COLOR_BUTTON},
            {kind="button", x= 0.56, y=-0.30, w=0.92, h=0.12,              label="REMOVE WING",       action="citadel:remove:acoustics", color={0.92, 0.44, 0.42, 1.0}},
        })
        RB.add_jack_strip(room_id, rk2, -0.68, {
            {"tape.in",  false, "TAPE IN",  "audio"},
            {"tape.out", true,  "TAPE OUT", "audio"},
        })
    end
end

function Expansions.add_wing(wing_key, mode)
    local wdef = WINGS[wing_key]
    if not wdef then return false end
    local m = (mode == "pavilion") and "pavilion" or "upper_level"
    local cur = Expansions.active[wing_key]
    if cur and cur.mode == m then
        gf.spatial.sync_widgets()
        return true
    end
    if cur then
        Expansions.remove_wing(wing_key)
    end

    local spec = (m == "pavilion") and wdef.pav or wdef.upper
    local cy = (m == "pavilion") and gf.spatial.terrain_height(spec.x, spec.z) or spec.y
    local prefix = (m == "pavilion") and "PAV:" or (spec.level == 2 and "L3:" or "L2:")
    local tag = prefix .. wdef.short
    local th = wdef.theme

    if not gf.citadel or not gf.citadel.add_room then return false end
    local ok = gf.citadel.add_room(
        wdef.id, wdef.name, tag,
        spec.x, cy, spec.z,
        spec.level, 5.8,
        spec.sx, spec.sz, spec.yaw,
        th[1], th[2], th[3]
    )
    if not ok then return false end

    build_architecture(wdef.id, spec.x, cy, spec.z, spec.level, m, th, spec)
    build_wing_racks(wing_key, wdef.id, spec.x, cy, spec.z, spec.yaw, th)
    gf.spatial.sync_widgets()

    Expansions.active[wing_key] = {
        wing = wing_key,
        mode = m,
        room_id = wdef.id,
        level = spec.level,
        tag = tag,
        name = wdef.name,
        x = spec.x,
        y = cy,
        z = spec.z,
        theme = th,
    }
    return true
end

function Expansions.remove_wing(wing_key)
    local cur = Expansions.active[wing_key]
    if not cur then return false end
    if gf.citadel and gf.citadel.remove_room then
        gf.citadel.remove_room(cur.room_id)
    end
    Expansions.wisps[cur.room_id] = nil
    Expansions.active[wing_key] = nil
    return true
end

function Expansions.clear_all()
    if gf.citadel and gf.citadel.clear_rooms then
        gf.citadel.clear_rooms()
    end
    Expansions.active = {}
    Expansions.wisps = {}
end

function Expansions.list_active()
    local out = {}
    for _, key in ipairs(Expansions.order) do
        local info = Expansions.active[key]
        if info then out[#out + 1] = info end
    end
    return out
end

function Expansions.summary_json()
    local parts = {}
    for _, info in ipairs(Expansions.list_active()) do
        parts[#parts + 1] = string.format(
            "{\"wing\":\"%s\",\"mode\":\"%s\",\"room\":%d,\"level\":%d,\"tag\":\"%s\",\"name\":\"%s\"}",
            info.wing, info.mode, info.room_id, info.level, info.tag, info.name
        )
    end
    return "[" .. table.concat(parts, ",") .. "]"
end

function Expansions.apply_preset_expansions(exp_list)
    if type(exp_list) ~= "table" then return end
    local wanted = {}
    for _, item in ipairs(exp_list) do
        if type(item) == "table" and item.wing then
            wanted[item.wing] = (item.mode == "pavilion") and "pavilion" or "upper_level"
        elseif type(item) == "string" then
            wanted[item] = "upper_level"
        end
    end
    for _, key in ipairs(Expansions.order) do
        if not wanted[key] and Expansions.active[key] then
            Expansions.remove_wing(key)
        end
    end
    for _, key in ipairs(Expansions.order) do
        if wanted[key] then
            Expansions.add_wing(key, wanted[key])
        end
    end
end

function Expansions.animate(dt, energy, t, motion)
    local step = dt or 0.016
    local spd = (motion and motion.speed) or 0.45
    local amp = (motion and motion.amp) or 0.55
    local play_spd = (motion and motion.play_speed) or 0.0
    Expansions.anim_phase = (Expansions.anim_phase or (t or 0.0)) + step * (0.28 + play_spd * 0.42) * spd
    local ph = Expansions.anim_phase
    for rid, w in pairs(Expansions.wisps) do
        local bob = math.sin(ph * 1.2 + w.phase) * 0.16 * amp
        local sc = 0.94 + (energy or 0.0) * 0.22 * amp
        gf.scene.set_transform(w.id, w.cx, w.cy + bob, w.cz, 0, 0, 0, sc, sc, sc)
        gf.scene.set_sprite_anim(w.id, 0.80, 0.80, 4, math.floor(ph * 4.0 + rid) % 4)
    end
end

function Expansions.on_action(act)
    if not act or not act:match("^citadel:") then return false end
    if act == "citadel:clear" then
        Expansions.clear_all()
        return Expansions.summary_json()
    elseif act == "citadel:bridge" then
        gf.spatial.teleport_room(6)
        return true
    elseif act == "citadel:list" then
        return Expansions.summary_json()
    end
    local w_add, mode = act:match("^citadel:add:([a-z_]+):([a-z_]+)$")
    if w_add and mode then
        Expansions.add_wing(w_add, mode)
        return Expansions.summary_json()
    end
    local w_rem = act:match("^citadel:remove:([a-z_]+)$")
    if w_rem then
        Expansions.remove_wing(w_rem)
        return Expansions.summary_json()
    end
    local rid = act:match("^citadel:jump:(%d+)$")
    if rid then
        return gf.spatial.teleport_room(tonumber(rid))
    end
    return false
end

return Expansions
