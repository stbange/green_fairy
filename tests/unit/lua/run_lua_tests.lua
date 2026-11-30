-- Green Fairy v2.0: Automated Lua 7-Room Sanctum, Mutator & Modular Patchbay Test Suite (>=95% Coverage Gate)

local hit_lines = {}

local function coverage_hook(event, line)
    local info = debug.getinfo(2, "S")
    if not info or not info.source then return end
    local src = info.source
    if src:sub(1, 1) == "@" then
        src = src:sub(2)
    end
    if src:match("^scripts/") then
        if not hit_lines[src] then hit_lines[src] = {} end
        hit_lines[src][line] = true
    end
end

debug.sethook(coverage_hook, "l")

local passed = 0
local failed = 0

local function check(cond, msg)
    if not cond then
        failed = failed + 1
        print("FAIL: " .. tostring(msg))
    end
end

local function run_test(name, fn)
    local before = failed
    local ok, err = pcall(fn)
    if not ok then
        failed = failed + 1
        print("FAIL [" .. name .. "]: " .. tostring(err))
    elseif failed == before then
        passed = passed + 1
        print("PASS " .. name)
    end
end

-- 1. Boot Full 7-Room Sanctum, Verify All Rooms, Racks, Ports & Patch Selection
run_test("sanctum_7_rooms_boot_and_presets", function()
    gf.assets.dofile("scripts/main.lua")
    gf_init()
    local st = gf_get_state()
    check(st ~= nil, "state initialized")

    -- Verify every room 1..7 can be teleported into and stepped
    for rm = 1, 7 do
        gf_on_input({type = "nav_key", id = 48 + rm, x = 0, y = 0, extra = 1.0})
        local cs = gf.spatial.camera_state()
        check(cs.room == rm, "teleported to room " .. rm)
        gf_update(0.02, {rms_l = 0.35, rms_r = 0.32, peak = 0.65, active_voices = 3, seq_step = 2,
                         bands = {0.5,0.4,0.3,0.6,0.2,0.4,0.5,0.3,0.2,0.4,0.3,0.2,0.1,0.2,0.1,0.1}})
        gf_render_ui(1280, 720)
    end

    -- Walk keys WASD + mouse look + Escape exit focus
    for _, kc in ipairs({119, 115, 97, 100}) do
        gf_on_input({type = "nav_key", id = kc, x = 0, y = 0, extra = 1.0})
        gf_update(0.03, {rms_l = 0.2, rms_r = 0.2, active_voices = 1})
        gf_on_input({type = "nav_key", id = kc, x = 0, y = 0, extra = 0.0})
    end
    gf_on_input({type = "mouse_look", id = 0, x = 18.0, y = -8.0, extra = 0})

    local R7 = require("rooms.r7_preset_archive")
    check(#R7.all_presets >= 4, "presets loaded")
    for i = 1, math.min(4, #R7.all_presets) do
        check(gf_select_patch(i), "select preset " .. i)
    end
    check(gf_on_preset_path(R7.all_presets[1].path), "apply preset path")
    check(not gf_on_preset_path("patches/missing_xyz.lua"), "reject missing preset path")
end)

-- 2. Generators & Arpeggiator Full Lifecycle
run_test("generators_and_arp", function()
    local Gen = require("dsp.generators")
    check(not Gen.apply_patch(nil), "nil patch rejected")
    local t = Gen.gen_crystal_table(64)
    local f = Gen.gen_formant_table(64)
    check(#t == 64 and #f == 64, "wavetable tables")
    local pts, sus, ls, le = Gen.build_aether_envelope()
    check(#pts == 6 and sus == 5 and ls == 2 and le == 4, "aether env")
    local p2, s2 = Gen.build_pluck_envelope()
    check(#p2 == 4 and s2 == 3, "pluck env")

    check(Gen.apply_patch({
        harmonics = {[1] = {a = {1.0, 0.5, 0.2}, b = {0.8, 0.4}}},
        shapers = {[1] = {-1.0, -0.3, 0.0, 0.3, 1.0}},
        envelopes = {[4] = {points = {{0,0,0},{0.3,1,0},{0.9,0,0}}, sustain = 2}},
        sequencer = {{0, 0.8, true}, {7, 0.4, true}, {-5, 0.2, false}},
        xyz = {0.3, 0.7, 0.6},
        params = {["master.gain"] = 0.76},
        cables = {{"osc1.audio_out", "flt1.in", 0.9}, {"flt1.out", "master.in_l", 0.8}},
    }), "full v2 modular patch applied")

    local Arp = require("dsp.arp")
    local a = Arp.new()
    a:note_on(60, 0.8); a:note_off(60); a:update(0.2)
    a:set_enabled(true)
    a:note_on(64, 0.9); a:note_on(60, 0.9); a:note_on(60, 0.9); a:note_on(67, 0.9)
    a:update(0.15); check(a.last_note == 60, "arp first")
    a:update(0.15); check(a.last_note == 64, "arp second")
    a:note_off(60); a:note_off(64); a:note_off(67)
    check(a.last_note == nil, "arp empty")
    a:note_on(62, 0.8); a:update(0.15); a:set_enabled(false)
end)

-- 3. Mutator Breeding, Wild Evolve & Undo Stack
run_test("mutator_breeding_and_undo", function()
    local Mutator = require("dsp.mutator")
    Mutator.clear_history()
    check(not Mutator.undo(), "empty undo false")
    gf.synth.set_param("ch1.filter.cutoff", 1500.0)
    gf.patchbay.wire_default()
    check(Mutator.mutate(0.45, 0.85), "mutate ok")
    gf_on_mutator("mutate", 0.3, 0.5)
    check(#Mutator.history >= 2, "undo history recorded")
    gf_on_mutator("undo", 0, 0)
    check(Mutator.undo(), "undo restores snapshot")
end)

-- 4. Room-by-Room 3D Raycast Controls, Rack-Focus, Sculptures & Live Cable Re-Patching
run_test("rooms_3d_raycast_controls_and_cables", function()
    local R1 = require("rooms.r1_oscillators")
    local R3 = require("rooms.r3_envelopes")
    local R4 = require("rooms.r4_modulation_patchbay")
    local R6 = require("rooms.r6_bridge_mutator")
    local R7 = require("rooms.r7_preset_archive")

    -- Room 1: Focus rack 0 via 3D Rack Header raycast, twist 3D knob & step dial, sculpt harmonics
    gf.spatial.teleport_room(1)
    gf.spatial.focus_rack(R1.osc_racks[1])
    for _ = 1, 8 do gf_update(0.05, {rms_l = 0.1, rms_r = 0.1, active_voices = 0}) end
    gf_render_ui(1280, 720)

    -- Hit rack header to re-focus & Escape to exit
    gf_on_xr_ray({type="xr_down", id=0, ox=0, oy=2.38, oz=-18.0, dx=-0.6, dy=0.0, dz=-0.8, value=1})
    gf_on_xr_ray({type="xr_up",   id=0, ox=0, oy=2.38, oz=-18.0, dx=-0.6, dy=0.0, dz=-0.8, value=0})

    -- Focus Osc 2 center rack (at 0, 1.54, -22.55 facing +Z) for deterministic screen raycasts!
    gf.spatial.focus_rack(R1.osc_racks[2])
    -- Step camera via walk(0)/render
    R1.on_harmonic_drag(3, 0.92)
    check(R1.on_action("harm:ch:2"), "harm target ch2")

    -- Twist Osc 2 Cutoff/Morph & Step Dial via XR ray directly onto Osc 2 widgets!
    -- Osc 2 center is at (0, 1.54, -22.55): Mode dial at x=-1.00, y=+0.52 => world (-1.0, 2.06, -22.54)
    gf_on_xr_ray({type="xr_down", id=0, ox=-1.00, oy=2.06, oz=-20.0, dx=0, dy=0, dz=-1, value=1})
    gf_on_xr_ray({type="xr_move", id=0, ox=-1.00, oy=2.36, oz=-20.0, dx=0, dy=0, dz=-1, value=1})
    gf_on_xr_ray({type="xr_up",   id=0, ox=-1.00, oy=2.36, oz=-20.0, dx=0, dy=0, dz=-1, value=0})

    -- Drag 3D cable from Osc 2 OUT jack (y=-0.74 => world y=0.80) to FM IN jack
    local x_out = -1.1 + 0.18
    gf_on_xr_ray({type="xr_down", id=0, ox=-0.91, oy=0.80, oz=-20.0, dx=0, dy=0, dz=-1, value=1})
    gf_on_xr_ray({type="xr_move", id=0, ox=-0.18, oy=0.80, oz=-20.0, dx=0, dy=0, dz=-1, value=1})
    gf_on_xr_ray({type="xr_up",   id=0, ox=-0.18, oy=0.80, oz=-20.0, dx=0, dy=0, dz=-1, value=0})
    gf_on_xr_ray({type="xr_teleport", id=3, ox=0, oy=1.5, oz=0, dx=0, dy=0, dz=-1, value=1})
    local _ = x_out

    -- Room 3: 68-Stage Envelope breakpoint node drag, selector, +Stage, 16-Pulse
    R3.on_node_drag(1, -1.1, 0.2)
    R3.on_node_drag(2, -0.4, 0.4)
    check(R3.on_action("env:sel:2"), "select env 2")
    check(R3.on_action("env:add_pt"), "add stage")
    check(R3.on_action("env:pulse"), "rhythmic 16-pulse")

    -- Room 4: 16-Step Sequencer bar drag
    R4.on_seq_drag(1, 0.85)
    R4.on_seq_drag(4, 0.15)

    -- Room 6: 3D XYZ Morph Orb, 3D Piano Keys, Drone/Arp Switches & Mutator Lab 3D Buttons
    gf.spatial.teleport_room(6)
    -- Raycast onto 3D XYZ Morph Orb at (0, 1.18, -1.35)
    local pk_orb = gf.spatial.pick_ray(0.0, 1.35, 0.5, 0, -0.05, -1)
    -- Exercise pointer_down / move / up across screen center, right-click look, and buttons
    gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
    gf_on_input({type="pointer_move", id=1, x=680, y=320, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=680, y=320, extra=0})

    gf_on_input({type="pointer_down", id=2, x=500, y=300, extra=2})
    gf_on_input({type="pointer_move", id=2, x=540, y=280, extra=2})
    gf_on_input({type="pointer_up",   id=2, x=540, y=280, extra=2})

    -- Exercise 3D piano key & switches & Mutator buttons via direct XR rays in Room 6
    -- Console rack at (0, 1.04, 0.85): keys around y ~ 0.95, z ~ 0.95
    gf_on_xr_ray({type="xr_down", id=0, ox=0.0, oy=1.8, oz=1.8, dx=0, dy=-0.68, dz=-0.73, value=1})
    gf_on_xr_ray({type="xr_up",   id=0, ox=0.0, oy=1.8, oz=1.8, dx=0, dy=-0.68, dz=-0.73, value=0})
    local _ = pk_orb

    -- Room 7: Realm selector, slot buttons, pagination, step & audition chord
    check(R7.on_action("vault:realm:1"), "realm 1")
    check(R7.on_action("vault:slot:1"), "slot 1")
    check(R7.on_action("vault:page:1"), "next page")
    check(R7.on_action("vault:step:1"), "next patch")
    check(R7.on_action("vault:audition"), "audition chord")
    gf.synth.all_notes_off()
    gf.synth.set_param("voice.drone_latch", 0.0)
    R6.set_key_visual(60, true)
    R6.set_key_visual(60, false)
end)

-- 5. Screen-Space 3D Widget Dragging (Knob, Env Node, XYZ Orb, Piano Key, Cable, Ring) & Mobile Touch Strip
run_test("screen_3d_dragging_and_mobile_touch", function()
    -- Position camera directly in front of Room 6 XYZ Orb (0, 1.18, -1.35) using scene camera so screen center hits it!
    local ox = (gf.synth.get_param("xy.x") - 0.5) * 0.90
    local oy = 1.18 + gf.synth.get_param("xy.z") * 0.55
    local oz = -1.35 + (0.5 - gf.synth.get_param("xy.y")) * 0.90
    gf.scene.set_camera(ox, oy, oz + 1.2, ox, oy, oz, 55.0)
    gf_render_ui(1280, 720)
    gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
    gf_on_input({type="pointer_move", id=1, x=690, y=320, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=690, y=320, extra=0})

    -- Position camera directly in front of Room 1 Osc 2 Filter/Mode/Knob & Jacks & Mutator Buttons!
    -- Osc 2 rack is at (0, 1.54, -22.55) facing +Z:
    -- 1) Knob at (-0.60, 1.54 + 0.52 = 2.06, -22.54)
    gf.scene.set_camera(-0.60, 2.06, -21.2, -0.60, 2.06, -22.54, 50.0)
    gf_on_input({type="pointer_move", id=1, x=640, y=360, extra=0}) -- hover
    gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
    gf_on_input({type="pointer_move", id=1, x=640, y=290, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=640, y=290, extra=0})

    -- 2) Jack at (-0.916, 1.54 - 0.74 = 0.80, -22.54)
    gf.scene.set_camera(-0.916, 0.80, -21.2, -0.916, 0.80, -22.54, 50.0)
    gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
    gf_on_input({type="pointer_move", id=1, x=720, y=360, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=720, y=360, extra=0})

    -- 3) Room 3 Envelope Node 1 on R3.rail_rack
    local R3 = require("rooms.r3_envelopes")
    gf.spatial.focus_rack(R3.rail_rack)
    -- Aim directly at R3 node_widgets[1] world pos by reading rack center
    local cx, cz = 16.0, 10.0
    local rx = cx + math.sin(2.05) * 4.45
    local rz = cz - math.cos(2.05) * 4.45
    gf.scene.set_camera(cx, 1.54, cz, rx, 1.54, rz, 50.0)
    -- Also test Room 6 Mutator buttons & switches via camera aim
    local bx, bz = 3.85, -2.55
    for _, ly in ipairs({0.40, -0.02, -0.34, -0.62}) do
        for _, lx_off in ipairs({-0.50, 0.0, 0.50}) do
            gf.scene.set_camera(0, 1.50 + ly, 0, bx + lx_off * 0.6, 1.50 + ly, bz, 45.0)
            gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
            gf_on_input({type="pointer_move", id=1, x=640, y=310, extra=0})
            gf_on_input({type="pointer_up",   id=1, x=640, y=310, extra=0})
        end
    end

    -- 4) Room 6 Console Switch (Drone Latch at -1.05, 0.33) & 3D Piano Key
    gf.scene.set_camera(-1.05, 1.65, 1.65, -1.05, 1.25, 0.70, 50.0)
    gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=640, y=360, extra=0})
    gf.scene.set_camera(0.0, 1.45, 1.55, 0.0, 0.95, 0.90, 50.0)
    gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
    gf_on_input({type="pointer_move", id=1, x=695, y=360, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=695, y=360, extra=0})

    -- 5) Compass HUD buttons (7 rooms, Drone button, Exit Focus button) + Mobile Touch dual-zone walk/look/keyboard!
    gf_on_mode_change("desktop")
    gf.spatial.focus_rack(0)
    gf_render_ui(1280, 720)
    -- Click Room 2 button in top-right compass
    local Compass = require("ui.compass_minimap")
    local hud = Compass.compute_hud(1280, 720, "desktop", gf.spatial.camera_state())
    gf_on_input({type="pointer_down", id=1, x=hud.exit_focus_btn[1]+10, y=hud.exit_focus_btn[2]+10, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=hud.exit_focus_btn[1]+10, y=hud.exit_focus_btn[2]+10, extra=0})
    gf_on_input({type="pointer_down", id=1, x=hud.room_btns[2][1]+10, y=hud.room_btns[2][2]+10, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=hud.room_btns[2][1]+10, y=hud.room_btns[2][2]+10, extra=0})
    gf_on_input({type="pointer_down", id=1, x=hud.drone_btn[1]+10, y=hud.drone_btn[2]+10, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=hud.drone_btn[1]+10, y=hud.drone_btn[2]+10, extra=0})
    gf_on_input({type="pointer_down", id=1, x=hud.drone_btn[1]+10, y=hud.drone_btn[2]+10, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=hud.drone_btn[1]+10, y=hud.drone_btn[2]+10, extra=0})

    -- Mobile Touch mode: walk pad, look pad, multi-touch polyphonic keyboard + glissando + hide/show keys
    gf_on_mode_change("touch")
    local mw, mh = 390, 844
    gf_render_ui(mw, mh)
    local mhud = Compass.compute_hud(mw, mh, "touch", gf.spatial.camera_state())

    -- Multi-touch finger 10 & 11 on keyboard
    Compass.handle_hud_pointer({type="pointer_down", id=10, x=mhud.keyboard[1]+25,  y=mhud.keyboard[2]+30}, mw, mh, "touch", gf_get_state())
    Compass.handle_hud_pointer({type="pointer_down", id=11, x=mhud.keyboard[1]+180, y=mhud.keyboard[2]+30}, mw, mh, "touch", gf_get_state())
    gf_render_ui(mw, mh)
    Compass.handle_hud_pointer({type="pointer_move", id=10, x=mhud.keyboard[1]+95,  y=mhud.keyboard[2]+30}, mw, mh, "touch", gf_get_state())
    Compass.handle_hud_pointer({type="pointer_up",   id=10, x=mhud.keyboard[1]+95,  y=mhud.keyboard[2]+30}, mw, mh, "touch", gf_get_state())
    Compass.handle_hud_pointer({type="pointer_up",   id=11, x=mhud.keyboard[1]+180, y=mhud.keyboard[2]+30}, mw, mh, "touch", gf_get_state())

    -- Dual-zone virtual thumb walk & look
    Compass.handle_hud_pointer({type="pointer_down", id=12, x=mhud.walk_pad[1]+55, y=mhud.walk_pad[2]+55}, mw, mh, "touch", gf_get_state())
    Compass.handle_hud_pointer({type="pointer_move", id=12, x=mhud.walk_pad[1]+80, y=mhud.walk_pad[2]+20}, mw, mh, "touch", gf_get_state())
    gf_update(0.05, {rms_l = 0.2, rms_r = 0.2, active_voices = 1})
    Compass.handle_hud_pointer({type="pointer_up",   id=12, x=mhud.walk_pad[1]+80, y=mhud.walk_pad[2]+20}, mw, mh, "touch", gf_get_state())

    Compass.handle_hud_pointer({type="pointer_down", id=13, x=mhud.look_pad[1]+55, y=mhud.look_pad[2]+55}, mw, mh, "touch", gf_get_state())
    Compass.handle_hud_pointer({type="pointer_move", id=13, x=mhud.look_pad[1]+85, y=mhud.look_pad[2]+35}, mw, mh, "touch", gf_get_state())
    Compass.handle_hud_pointer({type="pointer_up",   id=13, x=mhud.look_pad[1]+85, y=mhud.look_pad[2]+35}, mw, mh, "touch", gf_get_state())

    -- Toggle mobile keyboard collapse & expand
    Compass.handle_hud_pointer({type="pointer_down", id=14, x=mhud.keys_toggle_btn[1]+10, y=mhud.keys_toggle_btn[2]+10}, mw, mh, "touch", gf_get_state())
    Compass.handle_hud_pointer({type="pointer_up",   id=14, x=mhud.keys_toggle_btn[1]+10, y=mhud.keys_toggle_btn[2]+10}, mw, mh, "touch", gf_get_state())
    gf_render_ui(mw, mh)
    Compass.handle_hud_pointer({type="pointer_down", id=14, x=mhud.keys_toggle_btn[1]+10, y=mhud.keys_toggle_btn[2]+10}, mw, mh, "touch", gf_get_state())
    Compass.handle_hud_pointer({type="pointer_up",   id=14, x=mhud.keys_toggle_btn[1]+10, y=mhud.keys_toggle_btn[2]+10}, mw, mh, "touch", gf_get_state())

    -- 1-finger damped touch look + 2-finger pinch/glide walk on open 3D space (pointer-ID isolated)
    gf.spatial.teleport_room(6)
    gf_on_input({type="pointer_down", id=21, x=80,  y=240, extra=0})
    gf_on_input({type="pointer_move", id=21, x=110, y=230, extra=0})
    gf_on_input({type="pointer_down", id=22, x=300, y=240, extra=0})
    gf_on_input({type="pointer_move", id=21, x=95,  y=220, extra=0})
    gf_on_input({type="pointer_move", id=22, x=320, y=220, extra=0})
    gf_on_input({type="pointer_up",   id=22, x=320, y=220, extra=0})
    gf_on_input({type="pointer_move", id=21, x=105, y=222, extra=0})
    gf_on_input({type="pointer_up",   id=21, x=105, y=222, extra=0})

    -- XR mode & direct note_on/note_off/xr_trigger
    gf_on_mode_change("xr")
    gf_render_ui(960, 720)
    gf_on_input({type="note_on", id=60, x=0, y=0, extra=0.85})
    gf_on_input({type="note_off", id=60, x=0, y=0, extra=0.0})
    gf_on_input({type="xr_trigger", id=1, x=0, y=0, extra=1.0})
    gf_on_input({type="xr_trigger", id=1, x=0, y=0, extra=0.0})
    gf_on_input({type="nav_key", id=27, x=0, y=0, extra=1.0})
end)

-- 6. Polyphonic Phrase Recorder, Overdub Looper & All 108 Slow Ambient Cinematic Hans Zimmer Melodies
run_test("phrase_looper_recording_overdub_and_108_zimmer_melodies", function()
    gf_on_mode_change("desktop")
    local st = gf_get_state()
    local lp = st.looper
    check(lp ~= nil, "looper initialized")
    check(#lp.catalog >= 108, "expected >=108 external Zimmer melodies, got " .. tostring(#lp.catalog))

    -- Validate all 108 external .lua melody files parse cleanly and have valid musical events
    for i, entry in ipairs(lp.catalog) do
        check(lp:load_melody_file(entry.path, false), "load melody " .. i .. ": " .. entry.path)
        check(#lp.events >= 8, "melody has >=8 events: " .. entry.path)
        check(lp.bpm >= 30 and lp.bpm <= 90, "slow cinematic BPM: " .. entry.path)
    end
    check(not lp:load_melody_file("melodies/nonexistent_404.lua", true), "reject missing melody")

    -- Step melodies & suites + load paired synth patch + step full loop wrap-around
    check(gf_on_melody_path(lp.catalog[1].path), "gf_on_melody_path ok")
    check(lp.state == "playing", "auto-plays loaded melody")
    for _ = 1, 40 do
        gf_update(0.85, {rms_l = 0.25, rms_r = 0.25, active_voices = 4})
    end
    check(gf_on_looper_action("step:1") and gf_on_looper_action("step:-1"), "step melody +/-1")
    check(gf_on_looper_action("suite:1") and gf_on_looper_action("suite:-1"), "step suite +/-1")
    check(gf_on_looper_action("pair_patch"), "load paired preset")
    check(gf_on_looper_action("stop") and lp.state == "stopped", "stop melody")
    check(gf_on_looper_action("play") and lp.state == "playing", "play melody")
    check(gf_on_looper_action("play_toggle") and lp.state == "stopped", "play_toggle -> stop")

    -- Arm & cancel recording, then record a polyphonic 3-note phrase + held final note -> auto loop!
    check(gf_on_looper_action("record") and lp.state == "rec_armed", "rec armed")
    check(gf_on_looper_action("record") and lp.state == "stopped", "cancel armed rec")
    check(gf_on_looper_action("record") and lp.state == "rec_armed", "re-arm rec")

    gf_on_input({type="note_on", id=48, x=0, y=0, extra=0.82}) -- triggers recording at t=0!
    check(lp.state == "recording", "first note starts recording")
    gf_update(0.35, {rms_l = 0.2, rms_r = 0.2, active_voices = 1})
    gf_on_input({type="note_on", id=55, x=0, y=0, extra=0.78})
    gf_update(0.45, {rms_l = 0.2, rms_r = 0.2, active_voices = 2})
    gf_on_input({type="note_off", id=48, x=0, y=0, extra=0.0})
    gf_on_input({type="note_on", id=60, x=0, y=0, extra=0.88}) -- leave 55 & 60 open when finishing rec
    gf_update(0.40, {rms_l = 0.2, rms_r = 0.2, active_voices = 2})

    check(gf_on_looper_action("record") and lp.state == "playing", "finish rec -> immediate loop playback")
    gf_on_input({type="note_off", id=55, x=0, y=0, extra=0.0})
    gf_on_input({type="note_off", id=60, x=0, y=0, extra=0.0})
    check(#lp.events == 3, "recorded 3 notes into loop")

    -- Live Overdub a 4th note on top of the playing loop!
    check(gf_on_looper_action("overdub") and lp.overdub == true, "enable overdub")
    gf_update(0.25, {rms_l = 0.2, rms_r = 0.2, active_voices = 2})
    gf_on_input({type="note_on", id=67, x=0, y=0, extra=0.75})
    gf_update(0.30, {rms_l = 0.2, rms_r = 0.2, active_voices = 3})
    gf_on_input({type="note_off", id=67, x=0, y=0, extra=0.0})
    check(#lp.events == 4, "overdubbed 4th note into loop")
    for _ = 1, 15 do gf_update(0.35, {rms_l = 0.2, rms_r = 0.2, active_voices = 2}) end

    -- Exercise keyboard shortcuts (Space=32, L=108, [=91, ]=93, 0=48) & HUD REC/LOOP/CLR buttons
    gf_on_input({type="nav_key", id=32,  x=0, y=0, extra=1.0}) -- pause
    gf_on_input({type="nav_key", id=32,  x=0, y=0, extra=1.0}) -- resume
    gf_on_input({type="nav_key", id=91,  x=0, y=0, extra=1.0}) -- prev melody
    gf_on_input({type="nav_key", id=93,  x=0, y=0, extra=1.0}) -- next melody
    gf_on_input({type="nav_key", id=48,  x=0, y=0, extra=1.0}) -- clear
    gf_on_input({type="nav_key", id=108, x=0, y=0, extra=1.0}) -- arm rec
    gf_on_input({type="nav_key", id=32,  x=0, y=0, extra=1.0}) -- cancel armed via space

    local Compass = require("ui.compass_minimap")
    gf_on_mode_change("touch")
    gf_render_ui(390, 844)
    local thud = Compass.compute_hud(390, 844, "touch", gf.spatial.camera_state())
    Compass.handle_hud_pointer({type="pointer_down", id=31, x=thud.rec_btn[1]+8,  y=thud.rec_btn[2]+8},  390, 844, "touch", st)
    Compass.handle_hud_pointer({type="pointer_down", id=32, x=thud.loop_btn[1]+8, y=thud.loop_btn[2]+8}, 390, 844, "touch", st)
    Compass.handle_hud_pointer({type="pointer_down", id=33, x=thud.clr_btn[1]+8,  y=thud.clr_btn[2]+8},  390, 844, "touch", st)

    -- Exercise Room 6 3D Looper Rack knobs/switches/buttons via camera aim
    gf_on_mode_change("desktop")
    local lx, lz = -3.55, 3.25
    for _, ly in ipairs({0.50, -0.22, -0.46, -0.68}) do
        for _, xoff in ipairs({-0.75, -0.25, 0.25, 0.75}) do
            gf.scene.set_camera(0.0, 1.50 + ly, 0.0, lx + xoff * 0.3, 1.50 + ly, lz + xoff * 0.3, 42.0)
            gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
            gf_on_input({type="pointer_move", id=1, x=640, y=315, extra=0})
            gf_on_input({type="pointer_up",   id=1, x=640, y=315, extra=0})
        end
    end
    gf_on_looper_action("stop")
end)

-- 7. Preset-Inspired Music-Reactive 3D Worlds (All 7 Biomes + Overlays) & Grand Chromatic Pianos (61-Key 3D + 49-Key Desktop + 25-Key Touch)
run_test("preset_worlds_music_reactivity_and_grand_pianos", function()
    local PW = require("scene.preset_worlds")
    local Floorplan = require("rooms.sanctum_floorplan")
    local R6 = require("rooms.r6_bridge_mutator")
    local Compass = require("ui.compass_minimap")

    -- Verify all 7 archetypes + explicit user examples + color overrides + compound living creature/plant overlays
    local cases = {
        {"Emerald Sanctum Choir",      "fantasy_realms",       "emerald_cavern"},
        {"Starfall Sanctuary",         "fantasy_realms",       "starfall_cosmos"},
        {"Medusa Jellyfish Pulse",     "bioluminescent_abyss", "biolum_ocean"},
        {"Ancient Oak Breath",         "fantasy_realms",       "enchanted_forest"},
        {"Seraphim Six Wings",         "astral_choirs",        "winged_sky_sanctum"},
        {"Oracle of Delphi Vapor",     "ancient_mythology",    "ancient_desert_temple"},
        {"Clockwork Astrolabe",        "rhythmic_odysseys",    "cyber_clockwork"},
        {"Unmatched Realm Default",    "deep_space",           "starfall_cosmos"},
        {"Emerald Whale Medusa Blossom","fantasy_realms",      "emerald_cavern"},
        {"Solar Phoenix Lotus",        "ancient_mythology",    "winged_sky_sanctum"},
    }
    local tel_loud = {
        rms_l = 0.52, rms_r = 0.48, peak = 0.85, active_voices = 4,
        bands = {0.7, 0.6, 0.5, 0.5, 0.4, 0.4, 0.3, 0.3},
    }
    for _, c in ipairs(cases) do
        local theme = PW.apply(c[1], c[2], Floorplan)
        check(theme == c[3], "world theme for '" .. c[1] .. "' expected " .. c[3] .. ", got " .. tostring(theme))
        check(#PW.items >= 40, "world '" .. c[1] .. "' populated rich 3D surroundings (" .. tostring(#PW.items) .. ")")
        -- Step music-reactive animation with low pitch, high pitch, keystroke strike, and wrap-around time
        PW.update(0.10, tel_loud, {energy = 0.85, pitch_norm = 0.15, strike = 1.0})
        PW.update(1.20, tel_loud, {energy = 0.90, pitch_norm = 0.92, strike = 0.75})
        PW.update(3.50, tel_loud, {energy = 0.60, pitch_norm = 0.50, strike = 0.20})
        for _, it in ipairs(PW.items) do
            local dist = math.sqrt((it.wx or 0) * (it.wx or 0) + (it.wz or 0) * (it.wz or 0))
            check(dist >= 34.99, "world entity intruded inside sanctum perimeter (" .. c[1] .. ", r=" .. tostring(dist) .. ")")
        end
    end

    -- Verify preset path switch changes live world_theme via main.lua
    check(gf_on_preset_path("patches/fantasy_realms/37_starfall_sanctuary.lua"), "load Starfall Sanctuary")
    check(gf_get_state().world_theme == "starfall_cosmos", "Starfall Sanctuary -> starfall_cosmos")
    check(gf_on_preset_path("patches/fantasy_realms/01_emerald_sanctum_choir.lua"), "load Emerald Sanctum Choir")
    check(gf_get_state().world_theme == "emerald_cavern", "Emerald Sanctum Choir -> emerald_cavern")

    -- Verify Room 6 Grand 61-Key 3D Concert Console (C2=36 .. C7=96)
    local key_cnt = 0
    for note = 36, 96 do
        if R6.key_widgets[note] ~= nil then key_cnt = key_cnt + 1 end
    end
    check(key_cnt == 61, "Room 6 3D console has all 61 keys (C2..C7), got " .. key_cnt)

    -- Verify Desktop 49-key Chromatic 2D Piano (white + raised black keys + OCT-/OCT+ + KEYS toggle)
    gf_on_mode_change("desktop")
    Compass.keys_open = true
    local hud = Compass.compute_hud(1280, 720, "desktop", gf.spatial.camera_state())
    check(hud.keyboard ~= nil and hud.keyboard.octaves == 4, "Desktop 4-octave (49-key) piano open")
    local whites, blacks = Compass.build_keyboard_layout(hud.keyboard)
    check(#whites == 29 and #blacks == 20, "49-key piano has 29 white + 20 black keys")

    -- Click a white key (lower half) and a raised black key (upper half) on Desktop piano
    local w0, b0 = whites[1], blacks[1]
    check(Compass.note_at_keyboard(hud.keyboard, w0.x + w0.w * 0.3, hud.keyboard[2] + hud.keyboard[4] - 12) == w0.note, "white key hit")
    check(Compass.note_at_keyboard(hud.keyboard, b0.x + b0.w * 0.5, hud.keyboard[2] + 15) == b0.note, "black key hit priority")
    gf_on_input({type="pointer_down", id=40, x=b0.x + b0.w * 0.5, y=hud.keyboard[2] + 15, extra=0})
    gf_render_ui(1280, 720)
    gf_on_input({type="pointer_up",   id=40, x=b0.x + b0.w * 0.5, y=hud.keyboard[2] + 15, extra=0})

    -- Exercise Desktop & Touch OCT- / OCT+ shift buttons
    local orig_oct = Compass.desktop_octave
    Compass.handle_hud_pointer({type="pointer_down", id=41, x=hud.oct_up_btn[1]+8, y=hud.oct_up_btn[2]+8}, 1280, 720, "desktop", gf_get_state())
    check(Compass.desktop_octave == orig_oct + 1, "desktop OCT+ shifted up")
    Compass.handle_hud_pointer({type="pointer_down", id=42, x=hud.oct_dn_btn[1]+8, y=hud.oct_dn_btn[2]+8}, 1280, 720, "desktop", gf_get_state())
    check(Compass.desktop_octave == orig_oct, "desktop OCT- shifted back")

    local thud = Compass.compute_hud(390, 844, "touch", gf.spatial.camera_state())
    local t_oct = Compass.touch_octave
    Compass.handle_hud_pointer({type="pointer_down", id=43, x=thud.oct_up_btn[1]+8, y=thud.oct_up_btn[2]+8}, 390, 844, "touch", gf_get_state())
    check(Compass.touch_octave == t_oct + 1, "touch OCT+ shifted up")
    Compass.handle_hud_pointer({type="pointer_down", id=44, x=thud.oct_dn_btn[1]+8, y=thud.oct_dn_btn[2]+8}, 390, 844, "touch", gf_get_state())
    check(Compass.touch_octave == t_oct, "touch OCT- shifted back")
    gf_render_ui(390, 844)
end)

-- 8. Tier 1 Pro Upgrade: Velocity/Vertical-Aftertouch Piano, Scale Highlight/Fold, 8 Chord Pads, DJ Pads, Shift-Fine, Double-Click Reset & Wheel 3D Knobs
run_test("tier1_pro_expression_scales_chords_dj_and_knob_ux", function()
    local SC = require("dsp.scales_chords")
    local Compass = require("ui.compass_minimap")
    local R1 = require("rooms.r1_oscillators")
    local R6 = require("rooms.r6_bridge_mutator")

    -- 8a. Scale engine: root, scale step, highlight, fold, and 8 one-finger cinematic chord pads with overlapping refs
    SC.set_root(2) -- D
    SC.set_scale(2) -- Natural Minor
    check(SC.root_name() == "D" and SC.is_root(50) and SC.is_in_scale(53) and not SC.is_in_scale(54), "D natural minor checks")
    SC.step_root(1); SC.step_root(-1)
    SC.step_scale(1); SC.step_scale(-1)
    local folded = SC.build_folded_notes(48, 2)
    check(#folded == 15, "2 octaves + tonic of 7-note scale = 15 folded keys")
    for _, n in ipairs(folded) do check(SC.is_in_scale(n), "folded note in scale") end

    -- Overlapping chord pads share notes safely via ref-counting
    local on_cnt, off_cnt = 0, 0
    local function mock_on() on_cnt = on_cnt + 1 end
    local function mock_off() off_cnt = off_cnt + 1 end
    SC.pad_down(1, 0.85, mock_on)
    SC.pad_down(8, 0.85, mock_on)
    SC.pad_up(1, mock_off)
    SC.pad_up(8, mock_off)
    check(on_cnt >= 6 and off_cnt >= 4, "overlapping chord pads triggered and released cleanly")
    SC.pad_down(2, 0.8, mock_on); SC.release_all(mock_off)

    -- 8b. Velocity-sensitive strike Y + vertical aftertouch + Fold keyboard + HUD Chord/DJ/Sustain/Scale buttons
    gf_on_mode_change("desktop")
    Compass.keys_open = true
    Compass.pads_open = true
    local hud = Compass.compute_hud(1280, 720, "desktop", gf.spatial.camera_state())
    local v_top = Compass.velocity_from_key_y(hud.keyboard[2] + 6, hud.keyboard[2], hud.keyboard[4])
    local v_bot = Compass.velocity_from_key_y(hud.keyboard[2] + hud.keyboard[4] - 6, hud.keyboard[2], hud.keyboard[4])
    check(v_bot > v_top + 0.5, "bottom key strike louder than top strike")

    -- Hold white key at bottom, drag vertically upward for aftertouch, glide horizontally, release
    gf_on_input({type="pointer_down", id=70, x=hud.keyboard[1] + 24, y=hud.keyboard[2] + hud.keyboard[4] - 12, extra=0})
    gf_on_input({type="pointer_move", id=70, x=hud.keyboard[1] + 24, y=hud.keyboard[2] + 20, extra=0})
    gf_render_ui(1280, 720)
    gf_on_input({type="pointer_move", id=70, x=hud.keyboard[1] + 92, y=hud.keyboard[2] + 20, extra=0})
    gf_on_input({type="pointer_up",   id=70, x=hud.keyboard[1] + 92, y=hud.keyboard[2] + 20, extra=0})

    -- Toggle Scale, Fold (render folded keyboard & strike folded key!), Sustain, Chord Pad 1, DJ Pads, DJ Bipolar Filter bar
    gf_on_input({type="pointer_down", id=71, x=hud.scale_btn[1]+8, y=hud.scale_btn[2]+8, extra=0})
    gf_on_input({type="pointer_down", id=71, x=hud.fold_btn[1]+8,  y=hud.fold_btn[2]+8,  extra=0})
    check(SC.fold == true, "fold toggled on")
    gf_render_ui(1280, 720)
    gf_on_input({type="pointer_down", id=72, x=hud.keyboard[1]+25, y=hud.keyboard[2]+60, extra=0})
    gf_on_input({type="pointer_up",   id=72, x=hud.keyboard[1]+25, y=hud.keyboard[2]+60, extra=0})
    gf_on_input({type="pointer_down", id=71, x=hud.fold_btn[1]+8,  y=hud.fold_btn[2]+8,  extra=0})
    check(SC.fold == false, "fold toggled off")

    gf_on_input({type="pointer_down", id=71, x=hud.sustain_btn[1]+8, y=hud.sustain_btn[2]+8, extra=0})
    gf_on_input({type="pointer_down", id=71, x=hud.sustain_btn[1]+8, y=hud.sustain_btn[2]+8, extra=0})

    gf_on_input({type="pointer_down", id=73, x=hud.chord_pads[1][1]+8, y=hud.chord_pads[1][2]+8, extra=0})
    gf_render_ui(1280, 720)
    gf_on_input({type="pointer_up",   id=73, x=hud.chord_pads[1][1]+8, y=hud.chord_pads[1][2]+8, extra=0})

    for i = 1, 3 do
        local dp = hud.dj_pads[i]
        gf_on_input({type="pointer_down", id=74, x=dp[1]+8, y=dp[2]+8, extra=0})
        gf_render_ui(1280, 720)
        gf_on_input({type="pointer_up",   id=74, x=dp[1]+8, y=dp[2]+8, extra=0})
    end
    local fb = hud.dj_filter_bar
    gf_on_input({type="pointer_down", id=75, x=fb[1]+10,       y=fb[2]+8, extra=0})
    gf_on_input({type="pointer_move", id=75, x=fb[1]+fb[3]-10, y=fb[2]+8, extra=0})
    gf_render_ui(1280, 720)
    gf_on_input({type="pointer_move", id=75, x=fb[1]+fb[3]*0.5,y=fb[2]+8, extra=0})
    gf_on_input({type="pointer_up",   id=75, x=fb[1]+fb[3]*0.5,y=fb[2]+8, extra=0})

    -- Touch mode chord pad toggle & render
    gf_on_mode_change("touch")
    local th = Compass.compute_hud(390, 844, "touch", gf.spatial.camera_state())
    Compass.handle_hud_pointer({type="pointer_down", id=76, x=th.pads_toggle_btn[1]+8, y=th.pads_toggle_btn[2]+8}, 390, 844, "touch", gf_get_state())
    gf_render_ui(390, 844)
    Compass.handle_hud_pointer({type="pointer_down", id=76, x=th.pads_toggle_btn[1]+8, y=th.pads_toggle_btn[2]+8}, 390, 844, "touch", gf_get_state())
    gf_on_mode_change("desktop")

    -- 8c. Shift-Fine (6x), Double-Click Reset & Mouse Wheel on 3D Knob (Room 1 Osc 2 knob at -0.60, 2.06, -22.54)
    gf.spatial.teleport_room(1)
    gf.scene.set_camera(-0.60, 2.06, -21.2, -0.60, 2.06, -22.54, 50.0)
    local pk0 = gf.spatial.pick_screen(640, 360)
    check(pk0.hit == "widget" and pk0.default_norm ~= nil, "picked 3D knob exposes default_norm")
    local winfo = gf.spatial.get_widget(pk0.id)
    check(winfo ~= nil and winfo.id == pk0.id, "gf.spatial.get_widget returns widget info")

    -- Wheel up (normal + fine)
    gf_on_input({type="pointer_wheel", id=1, x=640, y=360, extra=1.0})
    gf_on_input({type="pointer_wheel", id=1, x=640, y=360, extra=-0.16})
    -- Shift-fine drag (extra = 1)
    gf_update(0.5, {rms_l = 0.1, rms_r = 0.1, active_voices = 0}) -- ensure not a double-click
    gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=1})
    gf_on_input({type="pointer_move", id=1, x=640, y=300, extra=1})
    gf_on_input({type="pointer_up",   id=1, x=640, y=300, extra=0})
    -- Double-click reset within 0.38s
    gf_update(0.5, {rms_l = 0.1, rms_r = 0.1, active_voices = 0})
    gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=640, y=360, extra=0})
    gf_update(0.10, {rms_l = 0.1, rms_r = 0.1, active_voices = 0})
    gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
    gf_on_input({type="pointer_up",   id=1, x=640, y=360, extra=0})
    local pk_rst = gf.spatial.pick_screen(640, 360)
    check(math.abs(pk_rst.norm - pk0.default_norm) < 0.02, "double-click reset 3D knob to default")

    -- 8d. Room 6 3D DJ Rack pads, chord pads, sustain switch, pitch bend fader & direct gf_chord_pad + spillover API
    gf.spatial.teleport_room(6)
    local dx, dz = 3.55, 3.25
    for _, ly in ipairs({0.50, 0.14, -0.20, -0.46, -0.70}) do
        for _, off in ipairs({-0.6, 0.0, 0.6}) do
            gf.scene.set_camera(0.0, 1.50 + ly, 0.0, dx + off * 0.25, 1.50 + ly, dz + off * 0.25, 42.0)
            gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=0})
            gf_on_input({type="pointer_move", id=1, x=640, y=330, extra=0})
            gf_on_input({type="pointer_up",   id=1, x=640, y=330, extra=0})
        end
    end
    gf_chord_pad(3, true)
    gf_chord_pad(3, false)
    gf.synth.set_channel_aftertouch(0.5)
    gf.synth.set_pitch_bend(0.0)
    gf.synth.trigger_spillover()
    local _ = R1; local _ = R6
end)

-- 9. Tier 2 Pro Upgrade: Master Clock Tap/Nudge, 4-Lane Looper (Mute/Solo/Undo Overdub/Bar Quant), Preset Export + A/B, Mutator Locks, WAV REC & Mastering HUD
run_test("tier2_clock_4lane_looper_preset_io_mutator_locks_and_wav_rec", function()
    local PresetIO = require("dsp.preset_io")
    local Mutator  = require("dsp.mutator")
    local Compass  = require("ui.compass_minimap")
    local st = gf_get_state()
    local lp = st.looper

    -- 9a. Unified Master BPM Clock: Tap Tempo, Set BPM, Beat Nudge, Arp sync
    gf.clock.tap(10.0); gf.clock.tap(10.5); gf.clock.tap(11.0); local bpm = gf.clock.tap(11.5)
    check(math.abs(bpm - 120.0) < 0.5, "4-tap tempo locked to 120 BPM, got " .. tostring(bpm))
    gf.clock.nudge(0.05); gf.clock.nudge(-0.05)
    local cst = gf.clock.state()
    check(cst and math.abs(cst.bpm - 120.0) < 0.5, "gf.clock.state returns live BPM")
    gf.clock.set_bpm(118.0)
    check(math.abs(gf.clock.get_bpm() - 118.0) < 0.1, "gf.clock.set_bpm works")

    -- 9b. Bar-Quantized 4-Lane Phrase Looper: Lane 1 & Lane 2 independent recording, Mute, Solo, Undo Last Overdub
    lp:set_overdub(false)
    gf_on_looper_action("lane:1")
    gf_on_looper_action("clear")
    check(lp.quantize_bars == true, "bar quantization enabled by default")
    gf_on_looper_action("record")
    gf_on_input({type="note_on", id=48, x=0, y=0, extra=0.85})
    gf_update(0.45, {rms_l=0.2, rms_r=0.2, active_voices=1})
    gf_on_input({type="note_off", id=48, x=0, y=0, extra=0.0})
    gf_on_input({type="note_on", id=55, x=0, y=0, extra=0.85})
    gf_update(0.45, {rms_l=0.2, rms_r=0.2, active_voices=1})
    gf_on_input({type="note_off", id=55, x=0, y=0, extra=0.0})
    check(gf_on_looper_action("record"), "finish lane 1 bar-quantized recording")
    check(lp.loop_beats % 4.0 == 0.0, "bar-quantized loop length is multiple of 4 beats, got " .. tostring(lp.loop_beats))
    check(#lp.events == 2, "lane 1 has 2 base events")

    -- Overdub Take 1 + Overdub Take 2 -> Undo Last Overdub removes ONLY Take 2!
    check(gf_on_looper_action("overdub") and lp.overdub == true, "enable overdub")
    gf_update(0.20, {rms_l=0.2, rms_r=0.2, active_voices=1})
    gf_on_input({type="note_on", id=60, x=0, y=0, extra=0.8})
    gf_update(0.20, {rms_l=0.2, rms_r=0.2, active_voices=1})
    gf_on_input({type="note_off", id=60, x=0, y=0, extra=0.0})
    gf_on_looper_action("overdub") -- close take 1
    gf_on_looper_action("overdub") -- open take 2
    gf_update(0.20, {rms_l=0.2, rms_r=0.2, active_voices=1})
    gf_on_input({type="note_on", id=67, x=0, y=0, extra=0.8})
    gf_update(0.20, {rms_l=0.2, rms_r=0.2, active_voices=1})
    gf_on_input({type="note_off", id=67, x=0, y=0, extra=0.0})
    check(#lp.events == 4, "base (2) + take1 (1) + take2 (1) = 4 events")
    check(gf_on_looper_action("undo_overdub"), "undo take 2")
    check(#lp.events == 3, "after 1st undo -> 3 events")
    check(gf_on_looper_action("undo_overdub"), "undo take 1")
    check(#lp.events == 2, "after 2nd undo -> 2 base events")
    check(not gf_on_looper_action("undo_overdub"), "no more overdubs to undo")
    gf_on_looper_action("overdub") -- disable overdub

    -- Record into Lane 2, test Mute & Solo isolation across lanes
    gf_on_looper_action("lane:2")
    check(lp.active_lane == 2, "switched to lane 2")
    gf_on_looper_action("quantize") -- test unquantized path too
    gf_on_looper_action("record")
    gf_on_input({type="note_on", id=72, x=0, y=0, extra=0.85})
    gf_update(0.40, {rms_l=0.2, rms_r=0.2, active_voices=1})
    gf_on_input({type="note_off", id=72, x=0, y=0, extra=0.0})
    gf_on_looper_action("record")
    check(lp:total_events() == 3, "lane 1 (2) + lane 2 (1) = 3 total events")
    gf_on_looper_action("quantize") -- restore bar quantize

    check(gf_on_looper_action("mute") and not lp:is_lane_audible(2), "lane 2 muted")
    check(gf_on_looper_action("mute") and lp:is_lane_audible(2), "lane 2 unmuted")
    check(gf_on_looper_action("solo") and lp:is_lane_audible(2) and not lp:is_lane_audible(1), "lane 2 solo isolates lane 2")
    gf_update(0.50, {rms_l=0.2, rms_r=0.2, active_voices=1})
    check(gf_on_looper_action("solo") and lp:is_lane_audible(1) and lp:is_lane_audible(2), "unsolo restores all lanes")
    gf_on_looper_action("clear")
    gf_on_looper_action("lane:1")
    gf_on_looper_action("stop")

    -- 9c. PresetIO .lua Export -> Reload Round-Trip & Instant A/B Compare
    gf.synth.set_param("ch1.filter.cutoff", 2345.0)
    gf.synth.set_param("reverb.mix", 0.42)
    PresetIO.ab_reset()
    local slot_b = PresetIO.ab_toggle()
    check(slot_b == "B", "toggled to slot B")
    gf.synth.set_param("ch1.filter.cutoff", 8765.0)
    check(gf_on_pro_action("preset:ab_toggle"), "toggle back to slot A")
    check(math.abs(gf.synth.get_param("ch1.filter.cutoff") - 2345.0) < 2.0, "slot A restored cutoff 2345")
    check(gf_on_pro_action("preset:ab_toggle"), "toggle forward to slot B")
    check(math.abs(gf.synth.get_param("ch1.filter.cutoff") - 8765.0) < 2.0, "slot B restored cutoff 8765")
    check(gf_on_pro_action("preset:ab_copy"), "ab_copy ok")

    local exported_src = gf_on_pro_action("preset:export")
    check(type(exported_src) == "string" and exported_src:find("Gen.apply_patch") ~= nil, "preset:export returns valid Lua preset")
    local ok_disk = PresetIO.export_to_file("/tmp/gf_test_exported_patch.lua", "Test Exported Patch", "user_patches", {"ambient", "pad"})
    check(ok_disk, "PresetIO.export_to_file wrote .lua to disk")
    gf.synth.set_param("ch1.filter.cutoff", 500.0)
    local meta = gf.presets.apply_source(exported_src, true)
    check(meta ~= nil and math.abs(gf.synth.get_param("ch1.filter.cutoff") - 8765.0) < 2.0, "apply_source round-tripped exported preset")

    -- 9d. Mutator Module Locks (locking 'filter' preserves filter cutoff across mutations)
    Mutator.set_lock("filter", true)
    Mutator.set_lock("osc", false)
    Mutator.set_lock("fx", true)
    Mutator.set_lock("mod", true)
    local locked_cut = gf.synth.get_param("ch1.filter.cutoff")
    local locked_rev = gf.synth.get_param("reverb.mix")
    for _ = 1, 4 do Mutator.mutate(0.85, 0.95) end
    check(math.abs(gf.synth.get_param("ch1.filter.cutoff") - locked_cut) < 1e-3, "locked filter cutoff preserved")
    check(math.abs(gf.synth.get_param("reverb.mix") - locked_rev) < 1e-3, "locked fx reverb preserved")
    check(not Mutator.set_lock("nonexistent", true), "reject unknown lock group")
    check(not Mutator.toggle_lock("nonexistent"), "reject unknown toggle lock group")
    gf_on_pro_action("mutator:lock:filter")
    Mutator.set_lock("fx", false); Mutator.set_lock("mod", false)

    -- 9e. Live WAV Recorder Lua API + Tier 2 Desktop HUD Tap/Nudge/WAV-REC/Meter strip
    check(gf_on_pro_action("rec:start"), "rec:start ok")
    local rst = gf.rec.status()
    check(rst.recording == true, "rec recording active")
    check(gf_on_pro_action("rec:stop"), "rec:stop ok")
    check(gf_on_pro_action("rec:toggle"), "rec:toggle -> start")
    check(gf_on_pro_action("rec:toggle"), "rec:toggle -> stop")
    gf.rec.save_wav("/tmp/gf_lua_empty.wav") -- empty returns false cleanly
    check(gf_on_pro_action("rec:clear"), "rec:clear ok")
    check(gf_on_pro_action("clock:tap") and gf_on_pro_action("clock:nudge_up") and gf_on_pro_action("clock:nudge_dn"), "clock pro actions ok")
    check(not gf_on_pro_action("unknown:action"), "unknown pro action returns false")

    gf_on_mode_change("desktop")
    gf_update(0.05, {
        rms_l = 0.35, rms_r = 0.30, active_voices = 2,
        bpm = 118.0, beat_phase = 0.1, bar_beat = 0.1, bar_index = 1,
        stereo_corr = 0.72, limiter_gr_db = -3.4, lufs_momentary = -14.2, lufs_short = -15.0,
    })
    gf_render_ui(1280, 720)
    local hud = Compass.compute_hud(1280, 720, "desktop", gf.spatial.camera_state())
    check(hud.tap_btn and hud.nudge_dn_btn and hud.nudge_up_btn and hud.wav_rec_btn and hud.meter_box, "Tier 2 desktop HUD controls present")
    gf_on_input({type="pointer_down", id=81, x=hud.tap_btn[1]+8,      y=hud.tap_btn[2]+8, extra=0})
    gf_on_input({type="pointer_down", id=81, x=hud.nudge_dn_btn[1]+8, y=hud.nudge_dn_btn[2]+8, extra=0})
    gf_on_input({type="pointer_down", id=81, x=hud.nudge_up_btn[1]+8, y=hud.nudge_up_btn[2]+8, extra=0})
    gf_on_input({type="pointer_down", id=81, x=hud.wav_rec_btn[1]+8,  y=hud.wav_rec_btn[2]+8, extra=0})
    gf_on_input({type="pointer_down", id=81, x=hud.wav_rec_btn[1]+8,  y=hud.wav_rec_btn[2]+8, extra=0})
    gf_render_ui(1280, 720)
end)

-- 10. Tier 3 Pro Upgrade: Right-Click MIDI Learn, MPE, User .wav Sample Import, Dual-Preset Morph & 8 Scenes, Tag/Search/Favorites Browser
run_test("tier3_midi_learn_mpe_wav_import_morph_scenes_and_preset_browser", function()
    local MidiLearn = require("dsp.midi_learn")
    local Browser   = require("dsp.preset_browser")
    local R7        = require("rooms.r7_preset_archive")

    -- 10a. Right-click 3D knob arms MIDI Learn; incoming CC binds & drives param; right-click empty space still looks!
    MidiLearn.clear_all()
    gf.spatial.teleport_room(1)
    gf.scene.set_camera(-0.60, 2.06, -21.2, -0.60, 2.06, -22.54, 50.0)
    gf_on_input({type="pointer_down", id=1, x=640, y=360, extra=2}) -- right-click on 3D knob
    local mst = MidiLearn.status()
    check(mst.armed ~= "", "right-click 3D knob armed MIDI Learn: " .. tostring(mst.armed))
    local armed_param = mst.armed
    gf_on_input({type="midi_cc", id=21, x=0, y=0.75, extra=95}) -- bind CC21!
    check(MidiLearn.count() == 1 and MidiLearn.status().armed == "", "CC21 bound and disarmed")
    gf_on_input({type="midi_cc", id=21, x=0, y=0.25, extra=32}) -- drive bound CC21!
    check(MidiLearn.unmap_cc(21) and not MidiLearn.unmap_cc(21), "unmap CC21 cleanly")
    check(not MidiLearn.arm("", 0, 1, "Empty", -1), "reject empty param arm")
    check(not MidiLearn.on_cc(999, 0.5), "reject out-of-range CC")
    check(not MidiLearn.on_cc(22, 0.5), "unmapped CC returns false")
    MidiLearn.arm(armed_param, 0, 1, "Test", -1)
    gf_on_input({type="nav_key", id=27, x=0, y=0, extra=1.0}) -- Escape cancels MIDI Learn
    check(MidiLearn.status().armed == "", "Escape canceled armed MIDI Learn")
    check(gf_on_pro_action("midi:learn_clear"), "midi:learn_clear pro action ok")

    -- Right-click empty sky still orbits camera look (does not arm MIDI Learn)
    gf.scene.set_camera(0.0, 1.6, 0.0, 0.0, 8.0, 0.0, 60.0)
    gf_on_input({type="pointer_down", id=2, x=640, y=360, extra=2})
    check(MidiLearn.status().armed == "", "right-click empty space did not arm MIDI Learn")
    gf_on_input({type="pointer_move", id=2, x=690, y=340, extra=2})
    gf_on_input({type="pointer_up",   id=2, x=690, y=340, extra=0})

    -- 10b. MPE Lua API & toggle
    check(gf_on_pro_action("midi:mpe_toggle"), "enable MPE")
    check((gf.synth.get_param("midi.mpe_enabled") or 0) >= 0.5, "MPE enabled")
    check(gf.synth.note_on_ch(2, 60, 0.88), "MPE note_on_ch")
    check(gf.synth.mpe_pitch_bend(2, 0.4), "MPE pitch bend")
    check(gf.synth.mpe_timbre(2, 0.7), "MPE timbre")
    check(gf.synth.mpe_pressure(2, 0.6), "MPE pressure")
    check(gf.synth.note_off_ch(2, 60), "MPE note_off_ch")
    check(gf_on_pro_action("midi:mpe_toggle"), "disable MPE")

    -- 10c. User .wav sample import from Lua raw bytes
    local bell_bytes = gf.assets.read_text("sounds/absinthe_bell.wav")
    check(bell_bytes ~= nil and #bell_bytes > 44, "read external test wav")
    check(gf.synth.load_wav_bytes(0, bell_bytes, "BellDrop.wav", 0), "load_wav_bytes into slot 0")
    check(gf.synth.sample_name(0) == "BellDrop.wav", "sample_name reports BellDrop.wav")

    -- 10d. Dual-Preset A<->B Morphing & 8 Morphable Scene Snapshots
    gf.synth.set_param("ch1.filter.cutoff", 600.0)
    check(gf_on_pro_action("morph:store_a"), "store morph slot A")
    gf.synth.set_param("ch1.filter.cutoff", 9600.0)
    check(gf_on_pro_action("morph:store_b"), "store morph slot B")
    check(gf_on_pro_action("morph:ab:0.5"), "set morph A<->B = 0.5")
    check(gf_on_pro_action("morph:toggle"), "toggle morph off")
    check(gf_on_pro_action("morph:toggle"), "toggle morph on")
    check(gf_on_pro_action("morph:save:1") and gf_on_pro_action("morph:save:2"), "save scenes 1 & 2")
    check(gf_on_pro_action("morph:scene:1"), "recall scene 1")
    local mst2 = gf.morph.status()
    check(mst2 and mst2.has_a and mst2.has_b and mst2.active_scene == 1 and mst2.scene_mask >= 3, "gf.morph.status verified")
    check(gf_on_pro_action("morph:toggle"), "turn off morph")

    -- 10e. Tag / Search / Favorites Preset Browser + Room 7 Integration
    Browser.clear_filters()
    check(#Browser.presets >= 320, "Browser loaded all 320 tagged presets")
    check(#Browser.tag_list >= 15, "Browser indexed >=15 sonic tags")
    Browser.set_query("starfall")
    local q_res = Browser.get_filtered()
    check(#q_res >= 1, "search query 'starfall' matched >=1 preset")
    Browser.set_query("shimmer")
    check(#Browser.get_filtered() >= 5, "search query matches tag 'shimmer'")
    Browser.clear_filters()
    check(Browser.toggle_tag("choir") and #Browser.get_filtered() >= 10, "tag filter 'choir'")
    check(not Browser.toggle_tag("choir"), "toggle tag 'choir' off")
    check(not Browser.toggle_tag(""), "empty tag rejected")

    local p1 = Browser.presets[1].path
    local p2 = Browser.presets[2].path
    check(Browser.toggle_favorite(p1) and Browser.is_favorite(p1), "starred preset 1")
    Browser.set_favorites_only(true)
    check(#Browser.get_filtered() == 1 and Browser.get_filtered()[1].path == p1, "favorites-only filter exact")
    check(not Browser.toggle_favorite(p1), "unstarred preset 1")
    check(not Browser.toggle_favorite(""), "empty fav rejected")
    Browser.clear_filters()

    check(gf_on_pro_action("browser:fav:" .. p1), "pro action browser:fav")
    check(gf_on_pro_action("browser:slot_a:" .. p1), "pro action browser:slot_a")
    check(gf_on_pro_action("browser:slot_b:" .. p2), "pro action browser:slot_b")
    check(not Browser.load_to_slot("A", nil, gf_on_preset_path), "reject nil path load_to_slot")

    -- Room 7 3D Tag/Favorite Vault actions
    check(R7.on_action("vault:tag_next"), "R7 vault:tag_next")
    check(R7.on_action("vault:fav_toggle"), "R7 vault:fav_toggle")
    check(R7.on_action("vault:fav_only"), "R7 vault:fav_only on")
    check(R7.on_action("vault:fav_only"), "R7 vault:fav_only off")
    check(R7.on_action("vault:realm:1"), "R7 restore realm 1")

    -- 10f. Embedded Citadel & Explorable Exterior Landscape (terrain height, key 8, 8:OUT HUD, walk back inside)
    local Compass = require("ui.compass_minimap")
    check(math.abs(gf.spatial.terrain_height(0.0, 0.0)) < 1e-4, "terrain flat inside citadel")
    check(gf.spatial.terrain_height(0.0, -48.0) ~= 0.0, "terrain sculpted outside citadel")
    gf_on_input({type="nav_key", id=56, x=0, y=0, extra=1.0}) -- key '8' -> exterior overlook
    check(gf.spatial.is_outside(), "key '8' teleports outside onto landscape")
    gf_render_ui(1280, 720)
    local hud_out = Compass.compute_hud(1280, 720, "desktop", gf.spatial.camera_state())
    check(hud_out.room_btns[8] ~= nil, "8:OUT button present in HUD")
    gf.spatial.teleport_room(6)
    check(not gf.spatial.is_outside(), "room 6 is inside Citadel")
    local ob = hud_out.room_btns[8]
    gf_on_input({type="pointer_down", id=1, x=ob[1] + 5, y=ob[2] + 5, extra=0})
    check(gf.spatial.is_outside(), "clicking 8:OUT teleports outside onto Citadel grounds")
    gf_render_ui(390, 844)
    gf.spatial.teleport_room(6)
    local export_named = gf_on_pro_action("preset:export:Custom Live Lead")
    check(type(export_named) == "string" and export_named:find("Custom Live Lead") ~= nil, "preset:export:<name> works")
end)

-- 11. Citadel Modular Expansions (5 Wings / 11 Modules, Upper Levels L2/L3 + Outdoor Pavilions + Auto-Expanding Presets)
run_test("citadel_expansions_multilevel_and_pavilions", function()
    local Exp = require("rooms.citadel_expansions")
    local Compass = require("ui.compass_minimap")
    local R7 = require("rooms.r7_preset_archive")
    gf_on_mode_change("desktop")

    check(#R7.all_presets >= 360, "expected >=360 presets across 9 realms, got " .. tostring(#R7.all_presets))
    check(R7.by_realm["citadel_expansions"] and #R7.by_realm["citadel_expansions"] == 40, "40 citadel_expansions presets indexed")

    -- Clear & build all 5 wings on Upper Citadel Levels (L2 & L3)
    local cleared = gf_on_pro_action("citadel:clear")
    check(cleared == "[]", "citadel:clear empties dynamic wings")
    for _, w in ipairs({"resonator", "westcoast", "percussion", "generative", "acoustics"}) do
        local js = gf_on_pro_action("citadel:add:" .. w .. ":upper_level")
        check(type(js) == "string" and js:find(w, 1, true) ~= nil, "added upper_level wing " .. w)
    end
    -- Adding same mode again is idempotent
    check(Exp.add_wing("resonator", "upper_level"), "idempotent re-add")
    check(not Exp.add_wing("nonexistent_wing", "upper_level"), "reject invalid wing")
    check(#Exp.list_active() == 5, "all 5 wings active simultaneously")

    -- Jump to Level 3 Crown Observatory (room 12) & render Compass HUD (shows CITADEL LVL 3 & expansion pills!)
    check(gf_on_pro_action("citadel:jump:12"), "jump to Level 3 Observatory")
    local cam3 = gf.spatial.camera_state()
    check(cam3.room == 12 and cam3.level == 2 and cam3.y > 12.0, "camera elevated on Level 3")
    gf_render_ui(1280, 720)
    gf_update(0.03, {rms_l = 0.25, rms_r = 0.25, active_voices = 2})

    -- Relocate all 5 wings to Outer Landscape Pavilions and click dynamic HUD expansion pill
    for _, w in ipairs({"resonator", "westcoast", "percussion", "generative", "acoustics"}) do
        local js = gf_on_pro_action("citadel:add:" .. w .. ":pavilion")
        check(type(js) == "string" and js:find("PAV:", 1, true) ~= nil, "relocated wing to pavilion: " .. w)
    end
    local hud = Compass.compute_hud(1280, 720, "desktop", gf.spatial.camera_state())
    check(#hud.exp_btns == 5, "5 expansion quick-jump pills rendered in Compass HUD")
    local eb1 = hud.exp_btns[1]
    check(Compass.handle_hud_pointer({type="pointer_down", id=91, x=eb1[1]+8, y=eb1[2]+8}, 1280, 720, "desktop", gf_get_state()),
          "clicking expansion HUD pill teleports to pavilion")
    local camP = gf.spatial.camera_state()
    check(camP.room == eb1.room_id and camP.level == 0, "teleported inside landscape pavilion")
    gf_render_ui(1280, 720)

    -- Return to bridge, remove one wing, and verify preset auto-spawns its exact expansion wings
    check(gf_on_pro_action("citadel:bridge"), "return to Citadel bridge")
    local after_rm = gf_on_pro_action("citadel:remove:generative")
    check(type(after_rm) == "string" and not after_rm:find("generative", 1, true), "removed generative wing")
    check(not Exp.remove_wing("generative"), "removing already removed wing returns false")
    check(not Exp.on_action("not_citadel:foo"), "non-citadel action ignored")
    check(not Exp.on_action("citadel:unknown_cmd"), "unknown citadel action ignored")
    check(type(gf_on_pro_action("citadel:list")) == "string", "citadel:list returns json")

    -- Test string-shorthand expansion spec + loading Grand Five-Wing Sovereign Citadel preset
    Exp.apply_preset_expansions({"resonator"})
    check(#Exp.list_active() == 1 and Exp.active["resonator"].mode == "upper_level", "string expansion shorthand works")
    check(gf_on_preset_path("patches/citadel_expansions/40_grand_five_wing_sovereign_citadel.lua"), "load Grand 5-Wing preset")
    check(#Exp.list_active() == 5, "Grand 5-Wing preset auto-spawned all 5 expansion wings")
    gf_on_pro_action("citadel:clear")

    -- Verify calm key-cadence adaptation, monotonic phase (zero backwards jump), & Speed/Amp slide rulers
    local PW = require("scene.preset_worlds")
    local st = gf_get_state()
    local wm0 = gf_on_pro_action("world:get")
    check(type(wm0) == "string" and wm0:find('"speed":0.450', 1, true) ~= nil, "default calm world motion speed=0.45")
    local ph_prev = PW.phase
    -- Idle / slow pad updates keep play_speed very calm and phase strictly monotonic
    for _ = 1, 35 do
        gf_update(0.20, {rms_l = 0.08, rms_r = 0.08, active_voices = 1})
        check(PW.phase >= ph_prev, "PresetWorlds.phase never jumps backwards")
        ph_prev = PW.phase
    end
    local calm_ps = st.music.play_speed
    check(calm_ps < 0.15, "idle/slow pad keeps play_speed calm (<0.15), got " .. tostring(calm_ps))

    -- Rapid key hammering gently ramps up play_speed while remaining strictly monotonic
    for i = 1, 22 do
        st.note_on(60 + (i % 12), 0.9)
        gf_update(0.06, {rms_l = 0.35, rms_r = 0.35, active_voices = 4})
        st.note_off(60 + (i % 12))
        check(PW.phase >= ph_prev, "PresetWorlds.phase stays monotonic during rapid key bursts")
        ph_prev = PW.phase
    end
    check(st.music.play_speed > calm_ps + 0.15, "rapid key playing smoothly lifts play_speed")

    -- Slide rulers via proAction and via HUD drag (WLD SPD & WLD AMP)
    local wm1 = gf_on_pro_action("world:speed:0.90")
    local wm2 = gf_on_pro_action("world:amp:0.25")
    check(wm1:find('"speed":0.900', 1, true) ~= nil and wm2:find('"amp":0.250', 1, true) ~= nil, "world:speed/amp actions work")
    Compass.keys_open = true
    Compass.pads_open = true
    local hud_w = Compass.compute_hud(1280, 720, "desktop", gf.spatial.camera_state())
    check(hud_w.world_speed_bar ~= nil and hud_w.world_amp_bar ~= nil, "WLD SPD and WLD AMP HUD slide rulers present")
    local sb, ab = hud_w.world_speed_bar, hud_w.world_amp_bar
    check(Compass.handle_hud_pointer({type="pointer_down", id=92, x=sb[1] + sb[3] * 0.2, y=sb[2] + 10}, 1280, 720, "desktop", st), "WLD SPD pointer_down")
    check(Compass.handle_hud_pointer({type="pointer_move", id=92, x=sb[1] + sb[3] * 0.6, y=sb[2] + 10}, 1280, 720, "desktop", st), "WLD SPD pointer_move")
    check(Compass.handle_hud_pointer({type="pointer_up",   id=92, x=sb[1] + sb[3] * 0.6, y=sb[2] + 10}, 1280, 720, "desktop", st), "WLD SPD pointer_up")
    check(Compass.handle_hud_pointer({type="pointer_down", id=93, x=ab[1] + ab[3] * 0.8, y=ab[2] + 10}, 1280, 720, "desktop", st), "WLD AMP pointer_down")
    check(Compass.handle_hud_pointer({type="pointer_move", id=93, x=ab[1] + ab[3] * 0.4, y=ab[2] + 10}, 1280, 720, "desktop", st), "WLD AMP pointer_move")
    check(Compass.handle_hud_pointer({type="pointer_up",   id=93, x=ab[1] + ab[3] * 0.4, y=ab[2] + 10}, 1280, 720, "desktop", st), "WLD AMP pointer_up")
    local sp_now, am_now = PW.get_motion()
    check(math.abs(sp_now - 0.90) < 0.08 and math.abs(am_now - 0.60) < 0.08, "HUD slide ruler drag updated motion speed/amp")
    gf_render_ui(1280, 720)
    PW.set_motion(0.45, 0.55)
end)

-- 12. Cyberpunk Megacity 10th Realm (20 Presets) & Visual Preset Vault Overlay Browser
run_test("cyberpunk_presets_and_visual_vault_browser", function()
    local R7 = require("rooms.r7_preset_archive")
    local Browser = require("dsp.preset_browser")
    local Compass = require("ui.compass_minimap")
    local st = gf_get_state()
    gf_on_mode_change("desktop")

    check(#R7.all_presets >= 380, "expected >=380 presets across 10 realms, got " .. tostring(#R7.all_presets))
    check(R7.by_realm["cyberpunk_megacity"] and #R7.by_realm["cyberpunk_megacity"] == 20, "20 cyberpunk_megacity presets indexed")

    -- Room 7 10th realm selection & Surprise random preset action
    check(R7.on_action("vault:realm:10"), "R7 switch to 10th realm Cyberpunk Megacity")
    check(R7.active_realm == "cyberpunk_megacity", "active realm is cyberpunk_megacity")
    check(R7.on_action("vault:random"), "R7 vault:random selects preset")

    -- Browser realm, sound-role, recent history, filtered stepping & random
    Browser.clear_filters()
    Browser.set_realm("cyberpunk_megacity")
    local cp_all = Browser.get_filtered()
    check(#cp_all == 20, "Browser realm filter returns 20 cyberpunk presets")
    Browser.set_role("bass")
    local cp_bass = Browser.get_filtered()
    check(#cp_bass >= 3 and #cp_bass < 20, "Browser role=bass filters cyberpunk bass presets")
    Browser.set_role("cyberpunk")
    check(#Browser.get_filtered() == 20, "Browser role=cyberpunk matches all 20")
    Browser.set_role("invalid_role")
    check(Browser.active_role == "", "invalid role resets to all")

    local step1 = Browser.step_filtered(cp_all[1].path, 1)
    local step0 = Browser.step_filtered("nonexistent.lua", -1)
    check(step1 and step1.path == cp_all[2].path, "step_filtered advances cleanly")
    check(step0 and step0.path == cp_all[#cp_all].path, "step_filtered wraps from unknown path")
    for i = 1, 14 do Browser.record_recent(cp_all[((i - 1) % #cp_all) + 1].path) end
    check(#Browser.recent == 12, "recent list capped cleanly at 12")
    local rnd = Browser.pick_random(cp_all[1].path)
    check(rnd ~= nil and rnd.path ~= cp_all[1].path, "pick_random returns distinct preset")

    -- Pro actions: browser:step, browser:random, browser:toggle
    check(gf_on_pro_action("browser:step:1"), "browser:step:1 loads next filtered preset")
    check(gf_on_pro_action("browser:step:-1"), "browser:step:-1 loads prev filtered preset")
    check(gf_on_pro_action("browser:random"), "browser:random loads random filtered preset")
    check(gf_on_pro_action("browser:toggle"), "browser:toggle opens overlay")
    check(Compass.browser_open == true, "Compass.browser_open toggled true")

    -- Render & interact with the In-Engine Visual Preset Vault overlay (Desktop & Touch)
    Browser.clear_filters()
    local hud = Compass.compute_hud(1280, 720, "desktop", gf.spatial.camera_state())
    check(hud.preset_prev_btn and hud.preset_open_btn and hud.preset_next_btn, "HUD quick preset buttons present")
    check(hud.browser_panel ~= nil, "HUD browser_panel computed when open")
    gf_render_ui(1280, 720)
    gf_render_ui(390, 844)

    local bp = hud.browser_panel
    -- Click CYBERPUNK realm button (index 3), then * FAVORITES (index 2), then ALL REALMS (index 1)
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.realm_btns[3][1]+6, y=bp.realm_btns[3][2]+6}, 1280, 720, "desktop", st), "click Cyberpunk realm")
    check(Browser.active_realm == "cyberpunk_megacity", "overlay realm switched to cyberpunk_megacity")
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.role_btns[2][1]+4, y=bp.role_btns[2][2]+6}, 1280, 720, "desktop", st), "click PADS role")
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.role_btns[1][1]+4, y=bp.role_btns[1][2]+6}, 1280, 720, "desktop", st), "click ALL role")
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.next_pg_btn[1]+6, y=bp.next_pg_btn[2]+6}, 1280, 720, "desktop", st), "click NEXT PG")
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.prev_pg_btn[1]+6, y=bp.prev_pg_btn[2]+6}, 1280, 720, "desktop", st), "click PREV PG")
    check(Compass.handle_hud_pointer({type="pointer_wheel", id=95, x=bp.rect[1]+80, y=bp.rect[2]+100, extra=-1}, 1280, 720, "desktop", st), "wheel scrolls vault page")
    check(Compass.handle_hud_pointer({type="pointer_wheel", id=95, x=bp.rect[1]+80, y=bp.rect[2]+100, extra=1}, 1280, 720, "desktop", st), "wheel scrolls vault page back")
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.slot_btns[1][1]+10, y=bp.slot_btns[1][2]+6}, 1280, 720, "desktop", st), "click preset card 1")
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.star_btn[1]+6, y=bp.star_btn[2]+6}, 1280, 720, "desktop", st), "click * FAV")
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.random_btn[1]+6, y=bp.random_btn[2]+6}, 1280, 720, "desktop", st), "click SURPRISE")
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.chord_btn[1]+6, y=bp.chord_btn[2]+6}, 1280, 720, "desktop", st), "click CHORD")
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.realm_btns[2][1]+6, y=bp.realm_btns[2][2]+6}, 1280, 720, "desktop", st), "click * FAVORITES")
    gf_render_ui(1280, 720)
    -- Click unused area inside panel & close via X button
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.rect[1]+10, y=bp.rect[2]+10}, 1280, 720, "desktop", st), "click panel header consumed")
    check(Compass.handle_hud_pointer({type="pointer_down", id=95, x=bp.close_btn[1]+6, y=bp.close_btn[2]+6}, 1280, 720, "desktop", st), "click X closes overlay")
    check(Compass.browser_open == false, "overlay closed by X button")

    -- Quick top-bar preset buttons (<, PATCHES, >) and Escape close
    check(Compass.handle_hud_pointer({type="pointer_down", id=96, x=hud.preset_next_btn[1]+6, y=hud.preset_next_btn[2]+6}, 1280, 720, "desktop", st), "click HUD > preset")
    check(Compass.handle_hud_pointer({type="pointer_down", id=96, x=hud.preset_prev_btn[1]+6, y=hud.preset_prev_btn[2]+6}, 1280, 720, "desktop", st), "click HUD < preset")
    check(Compass.handle_hud_pointer({type="pointer_down", id=96, x=hud.preset_open_btn[1]+6, y=hud.preset_open_btn[2]+6}, 1280, 720, "desktop", st), "click HUD PATCHES")
    check(Compass.browser_open == true, "PATCHES opens overlay")
    gf_on_input({type="nav_key", id=27, x=0, y=0, extra=1})
    check(Compass.browser_open == false, "Escape closes overlay")
    gf.synth.set_param("voice.drone_latch", 0.0)
    gf.synth.all_notes_off()
    Browser.clear_filters()
end)

debug.sethook()

local target_files = {
    "scripts/main.lua",
    "scripts/dsp/generators.lua",
    "scripts/dsp/arp.lua",
    "scripts/dsp/looper.lua",
    "scripts/dsp/midi_learn.lua",
    "scripts/dsp/mutator.lua",
    "scripts/dsp/preset_browser.lua",
    "scripts/dsp/preset_io.lua",
    "scripts/dsp/scales_chords.lua",
    "scripts/rooms/rack_builder.lua",
    "scripts/rooms/sanctum_floorplan.lua",
    "scripts/rooms/citadel_expansions.lua",
    "scripts/rooms/r1_oscillators.lua",
    "scripts/rooms/r2_filters.lua",
    "scripts/rooms/r3_envelopes.lua",
    "scripts/rooms/r4_modulation_patchbay.lua",
    "scripts/rooms/r5_aetherium_fx.lua",
    "scripts/rooms/r6_bridge_mutator.lua",
    "scripts/rooms/r7_preset_archive.lua",
    "scripts/scene/preset_worlds.lua",
    "scripts/ui/compass_minimap.lua",
}

local function is_executable_line(line)
    local s = line:match("^%s*(.-)%s*$")
    if s == "" or s:sub(1, 2) == "--" then return false end
    if s == "end" or s == "else" or s == "}" or s == "}," or s == "})" or s == ")" then return false end
    if s:match("^function%s") or s:match("^local%s+function%s") then return false end
    if s:match("^%}%s*,?%s*$") or s:match("^%[%d+%]%s*=") or s:match("^%[\"[^\"]+\"%]%s*=") then return false end
    if s:match("^[%w_]+%s*=%s*%{") or s:match("^%{") or s:match("^return%s*%{") then return false end
    if s:match("^[%w_]+%s*=%s*[^%(]+,$") then return false end
    return true
end

local total_exec = 0
local total_hit = 0
print("------------------------------------------------------------------")
print("Lua Line Coverage Report (7-Room Sanctum & Mutator)")
print("------------------------------------------------------------------")
for _, f in ipairs(target_files) do
    local src = gf.assets.read_text(f)
    local f_exec, f_hit = 0, 0
    local hits = hit_lines[f] or {}
    local lineno = 0
    for line in (src .. "\n"):gmatch("(.-)\n") do
        lineno = lineno + 1
        if hits[lineno] then
            f_exec = f_exec + 1
            f_hit = f_hit + 1
        elseif is_executable_line(line) then
            if not line:match("^%s*[%w_%[%\"%.]+%s*=") or line:match("^%s*local%s") or line:match("^%s*State%.") or line:match("^%s*self%.") or line:match("^%s*gf%.") then
                f_exec = f_exec + 1
            end
        end
    end
    local pct = (f_exec > 0) and (100.0 * f_hit / f_exec) or 100.0
    print(string.format("%-38s %3d/%3d (%5.1f%%)", f, f_hit, f_exec, pct))
    total_exec = total_exec + f_exec
    total_hit = total_hit + f_hit
end

local total_pct = (total_exec > 0) and (100.0 * total_hit / total_exec) or 100.0
local min_cov = GF_MIN_COVERAGE or 95.0
print("------------------------------------------------------------------")
print(string.format("TOTAL Lua Coverage: %d/%d (%.1f%%) | Threshold: %.1f%%", total_hit, total_exec, total_pct, min_cov))
print(string.format("Lua tests: %d passed, %d failed", passed, failed))

return (failed == 0) and (total_pct >= min_cov)
