-- Room 6: Performance Bridge, 3D Keyboard, XYZ Morph Orb & Mutator Lab (0, 0, 0)

local RB = require("rooms.rack_builder")

local R6 = {
    console_rack = -1,
    macro_rack = -1,
    mutator_rack = -1,
    key_widgets = {},
    orb_widget = -1,
    arp_switch = -1,
}

function R6.build()
    R6.key_widgets = {}

    -- 1. Floating 3D Holographic XYZ Morph Orb hovering above central Morph Pedestal (0, 1.18, -1.35)
    R6.orb_widget = gf.spatial.add_widget({
        room = 6, rack = -1, kind = "xyz_orb",
        pos = {0.0, 1.18, -1.35}, size = {0.26, 0.26, 0},
        min = 0.0, max = 1.0, default = 0.5,
        color = {0.42, 1.0, 0.84, 1.0},
        label = "XYZ MORPH ORB",
        action = "xyz:orb",
    })

    -- 2. Grand Tilted 61-Key (5-Octave) 3D Concert Synthesizer Console in front of player
    R6.console_rack = RB.add_rack(6, "61-KEY 3D CONCERT KEYBOARD & TUNING", 0.0, 1.04, 0.85, 0.0, 4.25, 1.38,
                                  {0.20, 0.42, 0.44, 1.0}, -0.72)

    -- 61 Playable 3D Chromatic Synthesizer Keys (C2 = 36 .. C7 = 96: 36 white + 25 raised black)
    local white_step = 0.112
    local x_start = -((36 - 1) * white_step) * 0.5
    local w_idx = 0
    for note = 36, 96 do
        local pc = note % 12
        local is_black = (pc == 1 or pc == 3 or pc == 6 or pc == 8 or pc == 10)
        local lx, ly, lz, kw, kh, col
        if is_black then
            lx = x_start + (w_idx - 0.5) * white_step
            ly = 0.02
            lz = 0.044
            kw, kh = 0.064, 0.30
            col = {0.14, 0.34, 0.34, 1.0}
        else
            w_idx = w_idx + 1
            lx = x_start + (w_idx - 1) * white_step
            ly = -0.10
            lz = 0.015
            kw, kh = 0.104, 0.50
            col = (pc == 0) and {0.78, 0.98, 0.90, 1.0} or {0.88, 0.98, 0.95, 1.0}
        end
        R6.key_widgets[note] = gf.spatial.add_widget({
            room = 6, rack = R6.console_rack, kind = "piano_key",
            pos = {lx, ly, lz},
            size = {kw, kh, 0},
            aux = note, min = 0.0, max = 1.0, default = 0.0,
            color = col,
            action = "key:3d",
        })
    end

    local c_ids = RB.add_controls(6, R6.console_rack, {
        {kind="switch",    x=-1.60, y=0.44, w=0.10,           min=0, max=1,   param="voice.drone_latch", label="DRONE",   color=RB.COLOR_SWITCH},
        {kind="switch",    x=-0.96, y=0.44, w=0.10,           min=0, max=1,   default=0,                 label="ARP ON",  action="arp:toggle", color=RB.COLOR_SWITCH},
        {kind="step_dial", x=-0.32, y=0.44, w=0.10, steps=8,  min=0, max=7,   param="tuning.scale",      label="SCALE",   color=RB.COLOR_DIAL},
        {kind="knob",      x= 0.32, y=0.44, w=0.10,           min=415,max=466,param="tuning.a4",         label="A4 HZ"},
        {kind="knob",      x= 0.96, y=0.44, w=0.10,           min=0, max=0.6, param="voice.glide",       label="GLIDE"},
        {kind="switch",    x= 1.60, y=0.44, w=0.10,           min=0, max=1,   param="xy.enabled",        label="XYZ ON",  color=RB.COLOR_SWITCH},
    })
    R6.arp_switch = c_ids[2]

    RB.add_jack_strip(6, R6.console_rack, -0.54, {
        {"midi.pitch_cv",      true, "KEY CV",  "cv"},
        {"midi.gate_out",      true, "GATE",    "trig"},
        {"midi.vel_out",       true, "VEL CV",  "cv"},
        {"midi.aftertouch_out",true, "AT CV",   "cv"},
        {"xyz.x_out",          true, "XYZ X",   "cv"},
        {"xyz.y_out",          true, "XYZ Y",   "cv"},
        {"xyz.z_out",          true, "XYZ Z",   "cv"},
    })

    -- 3. 8-Macro Performance & CV Output Rack (NW, clear of West Grand Stairway)
    local mx, mz = -3.55, -3.25
    R6.macro_rack = RB.add_rack(6, "8X PERFORMANCE MACROS & CV", mx, 1.50, mz, math.atan(-mx, -mz), 2.30, 1.72,
                                {0.32, 0.92, 0.82, 1.0})
    local m_knobs, m_jacks = {}, {}
    for m = 1, 8 do
        local col = (m - 1) % 4
        local row = math.floor((m - 1) / 4)
        m_knobs[m] = {
            kind = "knob", x = -0.75 + col * 0.50, y = 0.42 - row * 0.36, w = 0.115,
            min = 0.0, max = 1.0, param = "macro" .. m, label = "MACRO " .. m,
        }
        m_jacks[m] = {"macro" .. m .. ".out", true, "M" .. m .. " OUT", "cv"}
    end
    RB.add_controls(6, R6.macro_rack, m_knobs)
    RB.add_jack_strip(6, R6.macro_rack, -0.66, m_jacks)

    -- 4. Absynth Sound-Breeding Mutator Lab, Module Locks, A/B Compare & Preset Export Rack (NE, clear of East Grand Stairway)
    local bx, bz = 3.55, -3.25
    R6.mutator_rack = RB.add_rack(6, "ABSYNTH MUTATOR LAB & PRESET A/B", bx, 1.52, bz, math.atan(-bx, -bz), 2.36, 1.94,
                                  {0.48, 1.0, 0.72, 1.0})
    RB.add_controls(6, R6.mutator_rack, {
        {kind="knob",   x=-0.50, y= 0.56, w=0.12, min=0.05,max=1.0, default=0.28, label="MUT DEPTH", action="mutator:depth"},
        {kind="knob",   x= 0.50, y= 0.56, w=0.12, min=0.05,max=1.0, default=0.35, label="RANDOM",    action="mutator:rand"},
        {kind="switch", x=-0.78, y= 0.24, w=0.09, min=0, max=1, default=0, label="LK OSC", action="mutator:lock:osc",    color=RB.COLOR_SWITCH},
        {kind="switch", x=-0.26, y= 0.24, w=0.09, min=0, max=1, default=0, label="LK FLT", action="mutator:lock:filter", color=RB.COLOR_SWITCH},
        {kind="switch", x= 0.26, y= 0.24, w=0.09, min=0, max=1, default=0, label="LK FX",  action="mutator:lock:fx",     color=RB.COLOR_SWITCH},
        {kind="switch", x= 0.78, y= 0.24, w=0.09, min=0, max=1, default=0, label="LK MOD", action="mutator:lock:mod",    color=RB.COLOR_SWITCH},
        {kind="button", x=-0.54, y=-0.04, w=0.82, h=0.15, label="BREED MUTATION", action="mutator:mutate",    color={0.30, 1.0, 0.72, 1.0}},
        {kind="button", x= 0.54, y=-0.04, w=0.82, h=0.15, label="WILD EVOLVE",    action="mutator:wild",      color=RB.COLOR_DIAL},
        {kind="button", x=-0.54, y=-0.28, w=0.82, h=0.14, label="UNDO MUTATION",  action="mutator:undo",      color=RB.COLOR_SWITCH},
        {kind="button", x= 0.54, y=-0.28, w=0.82, h=0.14, label="A/B COMPARE",    action="preset:ab_toggle",  color={0.36, 0.88, 1.0, 1.0}},
        {kind="button", x=-0.54, y=-0.52, w=0.82, h=0.14, label="EXPORT .LUA",    action="preset:export",     color={0.96, 0.76, 0.30, 1.0}},
        {kind="button", x= 0.54, y=-0.52, w=0.82, h=0.14, label="VOXELS TOGGLE",  action="scene:voxels",      color=RB.COLOR_BUTTON},
        {kind="button", x= 0.00, y=-0.76, w=0.98, h=0.13, label="INIT DEFAULT",   action="mutator:reset_init",color={0.9, 0.55, 0.45, 1.0}},
    })

    -- 5. Bar-Quantized 4-Lane Phrase Looper & Score Vault Rack (SW, leaving West Grand Stairway wide open)
    local lx, lz = -3.55, 3.25
    R6.looper_rack = RB.add_rack(6, "4-LANE PHRASE LOOPER & ZIMMER VAULT", lx, 1.52, lz,
                                 math.atan(0.0 - lx, 0.0 - lz), 2.52, 1.98, {0.96, 0.78, 0.36, 1.0})
    RB.add_controls(6, R6.looper_rack, {
        {kind="knob",      x=-0.84, y= 0.60, w=0.11,           min=0.4, max=2.0, default=1.0, label="SPEED",     action="looper:speed"},
        {kind="step_dial", x=-0.28, y= 0.60, w=0.11, steps=25, min=-12, max=12,  default=0.0, label="TRANSPOSE", action="looper:transpose", color=RB.COLOR_DIAL},
        {kind="knob",      x= 0.28, y= 0.60, w=0.11,           min=0.3, max=1.4, default=1.0, label="DYNAMICS",  action="looper:vel"},
        {kind="switch",    x= 0.84, y= 0.60, w=0.10,           min=0,   max=1,   default=0.0, label="OVERDUB",   action="looper:overdub",   color=RB.COLOR_SWITCH},

        {kind="button",    x=-0.84, y=-0.04, w=0.48, h=0.13, label="LANE 1",     action="looper:lane:1",      color={0.34, 0.94, 0.76, 1.0}},
        {kind="button",    x=-0.28, y=-0.04, w=0.48, h=0.13, label="LANE 2",     action="looper:lane:2",      color={0.38, 0.84, 0.98, 1.0}},
        {kind="button",    x= 0.28, y=-0.04, w=0.48, h=0.13, label="LANE 3",     action="looper:lane:3",      color={0.78, 0.62, 1.00, 1.0}},
        {kind="button",    x= 0.84, y=-0.04, w=0.48, h=0.13, label="LANE 4",     action="looper:lane:4",      color={0.98, 0.62, 0.44, 1.0}},

        {kind="button",    x=-0.84, y=-0.22, w=0.48, h=0.13, label="MUTE LN",    action="looper:mute",        color=RB.COLOR_SWITCH},
        {kind="button",    x=-0.28, y=-0.22, w=0.48, h=0.13, label="SOLO LN",    action="looper:solo",        color={0.98, 0.82, 0.24, 1.0}},
        {kind="button",    x= 0.28, y=-0.22, w=0.48, h=0.13, label="UNDO OVD",   action="looper:undo_overdub",color={0.96, 0.50, 0.46, 1.0}},
        {kind="button",    x= 0.84, y=-0.22, w=0.48, h=0.13, label="BAR QNT",    action="looper:quantize",    color=RB.COLOR_BUTTON},

        {kind="button",    x=-0.74, y=-0.42, w=0.62, h=0.14, label="REC PHRASE", action="looper:record",      color={0.98, 0.40, 0.36, 1.0}},
        {kind="button",    x= 0.00, y=-0.42, w=0.62, h=0.14, label="PLAY / STOP",action="looper:play_toggle", color={0.32, 1.00, 0.76, 1.0}},
        {kind="button",    x= 0.74, y=-0.42, w=0.62, h=0.14, label="CLEAR LANE", action="looper:clear",       color=RB.COLOR_SWITCH},

        {kind="button",    x=-0.84, y=-0.62, w=0.48, h=0.13, label="- MELODY",   action="looper:step:-1",     color=RB.COLOR_DIAL},
        {kind="button",    x=-0.28, y=-0.62, w=0.48, h=0.13, label="MELODY +",   action="looper:step:1",      color=RB.COLOR_DIAL},
        {kind="button",    x= 0.28, y=-0.62, w=0.48, h=0.13, label="- SUITE",    action="looper:suite:-1",    color=RB.COLOR_BUTTON},
        {kind="button",    x= 0.84, y=-0.62, w=0.48, h=0.13, label="SUITE +",    action="looper:suite:1",     color=RB.COLOR_BUTTON},

        {kind="button",    x= 0.00, y=-0.82, w=1.30, h=0.12, label="LOAD PAIRED PATCH", action="looper:pair_patch", color={0.55, 0.86, 1.0, 1.0}},
    })

    -- 6. DJ Pro Stage FX, Bipolar Filter, Master Clock Tap/Nudge, WAV REC & 8 Chord Pads Rack (SE, leaving East Grand Stairway wide open)
    local dx, dz = 3.55, 3.25
    R6.dj_rack = RB.add_rack(6, "STAGE FX, CLOCK + CHORD PADS", dx, 1.52, dz,
                             math.atan(0.0 - dx, 0.0 - dz), 2.54, 1.98, {0.98, 0.42, 0.72, 1.0})
    RB.add_controls(6, R6.dj_rack, {
        {kind="knob",      x=-0.94, y= 0.58, w=0.12,          min=-1.0, max=1.0, default=0.0,  param="dj.filter",      label="SWEEP FLT"},
        {kind="knob",      x=-0.47, y= 0.58, w=0.11,          min=0.0,  max=0.9, default=0.25, param="dj.filter_res",  label="FLT RES"},
        {kind="step_dial", x= 0.00, y= 0.58, w=0.11, steps=4, min=0.0,  max=3.0, default=2.0,  param="dj.stutter_div", label="STUT DIV", color=RB.COLOR_DIAL},
        {kind="switch",    x= 0.47, y= 0.58, w=0.10,          min=0.0,  max=1.0, default=0.0,  param="midi.sustain",   label="SUSTAIN",  color=RB.COLOR_SWITCH},
        {kind="fader",     x= 0.94, y= 0.52, w=0.10,          min=-1.0, max=1.0, default=0.0,  param="midi.pitch_bend",label="BEND",     track_len=0.26},

        {kind="button",    x=-0.78, y= 0.22, w=0.68, h=0.15, label="FREEZE PAD",  action="dj:freeze",  color={0.28, 0.88, 1.00, 1.0}},
        {kind="button",    x= 0.00, y= 0.22, w=0.68, h=0.15, label="STUTTER PAD", action="dj:stutter", color={1.00, 0.48, 0.64, 1.0}},
        {kind="button",    x= 0.78, y= 0.22, w=0.68, h=0.15, label="WASHOUT PAD", action="dj:washout", color={0.96, 0.78, 0.30, 1.0}},

        {kind="button",    x=-0.84, y=-0.08, w=0.50, h=0.15, label="PAD 1 I9",  action="chord:1", color={0.26, 0.92, 0.74, 1.0}},
        {kind="button",    x=-0.28, y=-0.08, w=0.50, h=0.15, label="PAD 2 VI",  action="chord:2", color={0.34, 0.86, 0.96, 1.0}},
        {kind="button",    x= 0.28, y=-0.08, w=0.50, h=0.15, label="PAD 3 VII", action="chord:3", color={0.56, 0.78, 1.00, 1.0}},
        {kind="button",    x= 0.84, y=-0.08, w=0.50, h=0.15, label="PAD 4 IV9", action="chord:4", color={0.78, 0.62, 1.00, 1.0}},

        {kind="button",    x=-0.84, y=-0.34, w=0.50, h=0.15, label="PAD 5 V7",  action="chord:5", color={0.96, 0.56, 0.78, 1.0}},
        {kind="button",    x=-0.28, y=-0.34, w=0.50, h=0.15, label="PAD 6 III", action="chord:6", color={0.98, 0.72, 0.44, 1.0}},
        {kind="button",    x= 0.28, y=-0.34, w=0.50, h=0.15, label="PAD 7 IIs", action="chord:7", color={0.68, 0.96, 0.54, 1.0}},
        {kind="button",    x= 0.84, y=-0.34, w=0.50, h=0.15, label="PAD 8 I11", action="chord:8", color={0.44, 1.00, 0.88, 1.0}},

        {kind="button",    x=-0.84, y=-0.58, w=0.50, h=0.13, label="TAP BPM",   action="clock:tap",      color={0.36, 0.96, 0.86, 1.0}},
        {kind="button",    x=-0.28, y=-0.58, w=0.50, h=0.13, label="NUDGE -",   action="clock:nudge_dn", color=RB.COLOR_BUTTON},
        {kind="button",    x= 0.28, y=-0.58, w=0.50, h=0.13, label="NUDGE +",   action="clock:nudge_up", color=RB.COLOR_BUTTON},
        {kind="button",    x= 0.84, y=-0.58, w=0.50, h=0.13, label="WAV REC",   action="rec:toggle",     color={0.98, 0.34, 0.34, 1.0}},

        {kind="button",    x=-0.56, y=-0.80, w=0.95, h=0.12, label="SCALE NEXT", action="scale:next", color=RB.COLOR_DIAL},
        {kind="button",    x= 0.56, y=-0.80, w=0.95, h=0.12, label="FOLD KEYS",  action="scale:fold", color=RB.COLOR_SWITCH},
    })

    -- 7. Dual-Preset A-B Morph, 8 Morphable Scene Snapshots & MPE Rack (North, 0.0, 1.52, -4.35)
    R6.morph_rack = RB.add_rack(6, "DUAL-PRESET A/B MORPH + 8 SCENES", 0.0, 1.52, -4.35, 0.0, 2.54, 1.94,
                                {0.42, 0.88, 1.0, 1.0})
    RB.add_controls(6, R6.morph_rack, {
        {kind="knob",   x=-0.92, y= 0.54, w=0.12, min=0.0, max=1.0, default=0.0,  param="morph.ab",          label="MORPH A/B"},
        {kind="switch", x=-0.46, y= 0.54, w=0.10, min=0.0, max=1.0, default=0.0,  param="morph.ab_enabled",  label="MORPH ON",  color=RB.COLOR_SWITCH},
        {kind="knob",   x= 0.00, y= 0.54, w=0.11, min=0.02,max=4.0, default=0.35, param="morph.scene_time",  label="GLIDE SEC"},
        {kind="switch", x= 0.46, y= 0.54, w=0.10, min=0.0, max=1.0, default=0.0,  param="midi.mpe_enabled",  label="MPE MODE",  color=RB.COLOR_SWITCH},
        {kind="button", x= 0.92, y= 0.62, w=0.46, h=0.13, label="STORE A", action="morph:store_a", color={0.28, 0.94, 0.78, 1.0}},
        {kind="button", x= 0.92, y= 0.44, w=0.46, h=0.13, label="STORE B", action="morph:store_b", color={0.96, 0.54, 0.78, 1.0}},

        {kind="button", x=-0.84, y= 0.12, w=0.48, h=0.15, label="SCENE 1", action="morph:scene:1", color={0.28, 0.92, 0.76, 1.0}},
        {kind="button", x=-0.28, y= 0.12, w=0.48, h=0.15, label="SCENE 2", action="morph:scene:2", color={0.34, 0.86, 0.98, 1.0}},
        {kind="button", x= 0.28, y= 0.12, w=0.48, h=0.15, label="SCENE 3", action="morph:scene:3", color={0.56, 0.78, 1.00, 1.0}},
        {kind="button", x= 0.84, y= 0.12, w=0.48, h=0.15, label="SCENE 4", action="morph:scene:4", color={0.78, 0.62, 1.00, 1.0}},

        {kind="button", x=-0.84, y=-0.12, w=0.48, h=0.15, label="SCENE 5", action="morph:scene:5", color={0.96, 0.56, 0.78, 1.0}},
        {kind="button", x=-0.28, y=-0.12, w=0.48, h=0.15, label="SCENE 6", action="morph:scene:6", color={0.98, 0.72, 0.44, 1.0}},
        {kind="button", x= 0.28, y=-0.12, w=0.48, h=0.15, label="SCENE 7", action="morph:scene:7", color={0.68, 0.96, 0.54, 1.0}},
        {kind="button", x= 0.84, y=-0.12, w=0.48, h=0.15, label="SCENE 8", action="morph:scene:8", color={0.44, 1.00, 0.88, 1.0}},

        {kind="button", x=-0.84, y=-0.42, w=0.48, h=0.12, label="SAVE S1", action="morph:save:1", color=RB.COLOR_BUTTON},
        {kind="button", x=-0.28, y=-0.42, w=0.48, h=0.12, label="SAVE S2", action="morph:save:2", color=RB.COLOR_BUTTON},
        {kind="button", x= 0.28, y=-0.42, w=0.48, h=0.12, label="SAVE S3", action="morph:save:3", color=RB.COLOR_BUTTON},
        {kind="button", x= 0.84, y=-0.42, w=0.48, h=0.12, label="SAVE S4", action="morph:save:4", color=RB.COLOR_BUTTON},

        {kind="button", x=-0.84, y=-0.62, w=0.48, h=0.12, label="SAVE S5", action="morph:save:5", color=RB.COLOR_BUTTON},
        {kind="button", x=-0.28, y=-0.62, w=0.48, h=0.12, label="SAVE S6", action="morph:save:6", color=RB.COLOR_BUTTON},
        {kind="button", x= 0.28, y=-0.62, w=0.48, h=0.12, label="SAVE S7", action="morph:save:7", color=RB.COLOR_BUTTON},
        {kind="button", x= 0.84, y=-0.62, w=0.48, h=0.12, label="SAVE S8", action="morph:save:8", color=RB.COLOR_BUTTON},

        {kind="button", x= 0.00, y=-0.80, w=1.20, h=0.12, label="CLEAR MIDI LEARN", action="midi:learn_clear", color=RB.COLOR_SWITCH},
    })

    -- 8. 3D Citadel Architect Rack: Dynamically construct Upper Citadel Levels or Outer Landscape Pavilions (South, behind spawn)
    local ax, az = 0.0, 5.15
    R6.architect_rack = RB.add_rack(6, "CITADEL ARCHITECT: ADD ROOMS + LEVELS", ax, 1.52, az,
                                    math.pi, 2.54, 1.98, {0.36, 0.98, 0.86, 1.0})
    RB.add_controls(6, R6.architect_rack, {
        {kind="button", x=-0.62, y= 0.56, w=1.08, h=0.15, label="+L2 RESONATOR",  action="citadel:add:resonator:upper_level",  color={0.28, 0.96, 0.88, 1.0}},
        {kind="button", x= 0.62, y= 0.56, w=1.08, h=0.15, label="+PAV RESONATOR", action="citadel:add:resonator:pavilion",     color={0.22, 0.72, 0.72, 1.0}},
        {kind="button", x=-0.62, y= 0.30, w=1.08, h=0.15, label="+L2 WESTCOAST",  action="citadel:add:westcoast:upper_level",  color={0.98, 0.62, 0.28, 1.0}},
        {kind="button", x= 0.62, y= 0.30, w=1.08, h=0.15, label="+PAV WESTCOAST", action="citadel:add:westcoast:pavilion",     color={0.76, 0.48, 0.24, 1.0}},
        {kind="button", x=-0.62, y= 0.04, w=1.08, h=0.15, label="+L2 DRUM/CHAOS", action="citadel:add:percussion:upper_level", color={0.98, 0.36, 0.56, 1.0}},
        {kind="button", x= 0.62, y= 0.04, w=1.08, h=0.15, label="+PAV DRUM/CHAOS",action="citadel:add:percussion:pavilion",    color={0.76, 0.28, 0.44, 1.0}},
        {kind="button", x=-0.62, y=-0.22, w=1.08, h=0.15, label="+L2 TURING/MTH", action="citadel:add:generative:upper_level", color={0.92, 0.84, 0.28, 1.0}},
        {kind="button", x= 0.62, y=-0.22, w=1.08, h=0.15, label="+PAV TURING/MTH",action="citadel:add:generative:pavilion",    color={0.70, 0.64, 0.24, 1.0}},
        {kind="button", x=-0.62, y=-0.48, w=1.08, h=0.15, label="+L3 SPEC/TAPE",  action="citadel:add:acoustics:upper_level",  color={0.66, 0.48, 1.00, 1.0}},
        {kind="button", x= 0.62, y=-0.48, w=1.08, h=0.15, label="+PAV SPEC/TAPE", action="citadel:add:acoustics:pavilion",     color={0.50, 0.38, 0.78, 1.0}},
        {kind="button", x= 0.00, y=-0.76, w=1.40, h=0.14, label="CLEAR ADDED ROOMS", action="citadel:clear",                   color={0.92, 0.42, 0.42, 1.0}},
    })
end

function R6.refresh_looper_curve(looper)
    if R6.looper_rack and R6.looper_rack >= 0 and looper then
        local ys = looper:build_curve(40)
        local is_rec = (looper.state == "recording" or looper.state == "rec_armed")
        gf.spatial.set_curve(9, R6.looper_rack, 0.0, 0.24, 2.08, 0.24, nil, ys, true,
                             is_rec and 1.0 or 0.96, is_rec and 0.38 or 0.82, is_rec and 0.35 or 0.34, 0.95)
    end
end

function R6.set_key_visual(note, pressed)
    local wid = R6.key_widgets[note]
    if wid then
        gf.spatial.set_widget_state(wid, pressed and 1.0 or 0.0)
    end
end

return R6
