-- Green Fairy v2.0: Seven-Room Retro-3D Modular Sanctum Entry Orchestrator

local Arp          = require("dsp.arp")
local Looper       = require("dsp.looper")
local MidiLearn    = require("dsp.midi_learn")
local Mutator      = require("dsp.mutator")
local PresetBrowser = require("dsp.preset_browser")
local PresetIO     = require("dsp.preset_io")
local ScalesChords = require("dsp.scales_chords")
local Floorplan    = require("rooms.sanctum_floorplan")
local Expansions   = require("rooms.citadel_expansions")
local PresetWorlds = require("scene.preset_worlds")
local R1           = require("rooms.r1_oscillators")
local R2           = require("rooms.r2_filters")
local R3           = require("rooms.r3_envelopes")
local R4           = require("rooms.r4_modulation_patchbay")
local R5           = require("rooms.r5_aetherium_fx")
local R6           = require("rooms.r6_bridge_mutator")
local R7           = require("rooms.r7_preset_archive")
local Compass      = require("ui.compass_minimap")

local State = {
    mode = "desktop",
    preset_name = "Emerald Aether",
    world_theme = "emerald_cavern",
    voices = 0,
    elapsed_time = 0.0,
    last_tel = nil,
    arp = Arp.new(),
    looper = nil,
    pressed_notes = {},
    note_aftertouch = {},
    music = {energy = 0.0, pitch_norm = 0.5, target_pitch = 0.5, strike = 0.0, play_speed = 0.0, key_times = {}},
    walk_keys = {w = false, s = false, a = false, d = false},
    drag = nil, -- Active 3D pointer/XR drag interaction (bound to pointer id)
    last_click = {id = -1, cable_id = -1, time = -10.0},
    scene_touches = {}, -- pointer_id -> {x = ..., y = ...} for 1-finger look & 2-finger pinch/walk
    pinch_prev = nil,
}

local function pulse_music_note(note, vel)
    local p = (note - 36.0) / 60.0
    if p < 0.0 then p = 0.0 elseif p > 1.0 then p = 1.0 end
    State.music.target_pitch = p
    State.music.strike = math.min(1.0, math.max(State.music.strike, 0.24 + (vel or 0.85) * 0.18))
    State.music.energy = math.min(1.0, State.music.energy + 0.08)
    local kt = State.music.key_times
    kt[#kt + 1] = State.elapsed_time
    if #kt > 48 then table.remove(kt, 1) end
end

local function apply_world_for_preset(name, realm)
    State.world_theme = PresetWorlds.apply(name, realm, Floorplan)
end

local function on_looper_key_visual(note, down)
    if down then
        State.pressed_notes[note] = true
        pulse_music_note(note, 0.82)
    else
        State.pressed_notes[note] = nil
    end
    R6.set_key_visual(note, down)
end

function State.note_on(note, vel)
    local v = vel or 0.85
    State.pressed_notes[note] = true
    pulse_music_note(note, v)
    R6.set_key_visual(note, true)
    if State.looper then State.looper:on_live_note_on(note, v) end
    State.arp:note_on(note, v)
end

function State.note_off(note)
    State.pressed_notes[note] = nil
    R6.set_key_visual(note, false)
    if State.looper then State.looper:on_live_note_off(note) end
    State.arp:note_off(note)
end

function State.looper_action(act)
    if not State.looper then return false end
    local ok = false
    local lane_i = act and act:match("^lane:(%d+)$")
    if lane_i then
        State.looper:select_lane(tonumber(lane_i))
        ok = true
    elseif act == "record" then
        ok = State.looper:record_toggle(on_looper_key_visual)
    elseif act == "play_toggle" then
        ok = State.looper:play_toggle(on_looper_key_visual)
    elseif act == "play" then
        ok = State.looper:play(on_looper_key_visual)
    elseif act == "stop" then
        ok = State.looper:stop(on_looper_key_visual)
    elseif act == "clear" then
        ok = State.looper:clear(on_looper_key_visual)
    elseif act == "overdub" then
        State.looper:set_overdub(not State.looper.overdub)
        ok = true
    elseif act == "mute" then
        State.looper:toggle_mute(nil, on_looper_key_visual)
        ok = true
    elseif act == "solo" then
        State.looper:toggle_solo(nil, on_looper_key_visual)
        ok = true
    elseif act == "undo_overdub" then
        ok = State.looper:undo_overdub(nil, on_looper_key_visual)
    elseif act == "quantize" then
        State.looper:toggle_quantize()
        ok = true
    elseif act == "next" or act == "step:1" then
        ok = State.looper:step_melody(1, on_looper_key_visual)
    elseif act == "prev" or act == "step:-1" then
        ok = State.looper:step_melody(-1, on_looper_key_visual)
    elseif act == "suite:1" then
        ok = State.looper:step_suite(1, on_looper_key_visual)
    elseif act == "suite:-1" then
        ok = State.looper:step_suite(-1, on_looper_key_visual)
    elseif act == "pair_patch" then
        if State.looper.recommended_patch then
            ok = gf_on_preset_path(State.looper.recommended_patch)
        end
    end
    R6.refresh_looper_curve(State.looper)
    return ok
end

local function clamp01(v)
    if v < 0.0 then return 0.0 end
    if v > 1.0 then return 1.0 end
    return v
end

local function apply_widget_norm(w_info, norm)
    norm = clamp01(norm)
    gf.spatial.set_widget_state(w_info.id, norm)
    local real_v = w_info.min + norm * (w_info.max - w_info.min)
    if w_info.kind == "step_dial" and w_info.steps and w_info.steps > 1 then
        local st = math.floor(norm * (w_info.steps - 1) + 0.5)
        real_v = w_info.min + (st / (w_info.steps - 1)) * (w_info.max - w_info.min)
    end
    if w_info.param then
        gf.synth.set_param(w_info.param, real_v)
        if w_info.param:find("filter") then R2.refresh_curves() end
    elseif w_info.action == "mutator:depth" then
        Mutator.depth = real_v
    elseif w_info.action == "mutator:rand" then
        Mutator.randomness = real_v
    elseif w_info.action == "looper:speed" and State.looper then
        State.looper.speed = real_v
    elseif w_info.action == "looper:transpose" and State.looper then
        State.looper.transpose = math.floor(real_v + 0.5)
    elseif w_info.action == "looper:vel" and State.looper then
        State.looper.vel_scale = real_v
    elseif w_info.action == "harm:bar" then
        R1.on_harmonic_drag(w_info.aux, norm)
    elseif w_info.action == "seq:step" then
        R4.on_seq_drag(w_info.aux, norm)
    end
    gf.spatial.set_tooltip(true, string.format("%s: %.2f", w_info.label ~= "" and w_info.label or "VAL", real_v), w_info.id)
end

local function dispatch_button_action(act)
    if not act or act == "" then return false end
    local prev_name = R7.active_name
    if R1.on_action(act) or R3.on_action(act) or R7.on_action(act) then
        State.preset_name = R7.active_name
        if R7.active_name ~= prev_name then
            apply_world_for_preset(R7.active_name, R7.active_realm)
            PresetIO.ab_reset()
        elseif act == "vault:audition" then
            pulse_music_note(62, 0.88)
        end
        return true
    end
    local cit_res = Expansions.on_action(act)
    if cit_res ~= false then
        return cit_res
    end
    local lp_cmd = act:match("^looper:(.+)$")
    if lp_cmd then
        return State.looper_action(lp_cmd)
    end
    local lk_mod = act:match("^mutator:lock:(.+)$")
    if lk_mod then
        Mutator.toggle_lock(lk_mod)
        return true
    end
    if act == "mutator:mutate" then
        Mutator.mutate(Mutator.depth, Mutator.randomness)
        R1.refresh_curves(); R2.refresh_curves(); R3.sync_rail()
        return true
    elseif act == "mutator:wild" then
        Mutator.mutate(math.min(1.0, Mutator.depth * 1.85), math.min(1.0, Mutator.randomness * 1.75))
        R1.refresh_curves(); R2.refresh_curves(); R3.sync_rail()
        return true
    elseif act == "mutator:undo" then
        Mutator.undo()
        R1.refresh_curves(); R2.refresh_curves(); R3.sync_rail()
        return true
    elseif act == "mutator:reset_init" then
        Mutator.push_undo()
        gf.synth.reset_default()
        gf.spatial.sync_widgets()
        R1.refresh_curves(); R2.refresh_curves(); R3.sync_rail()
        return true
    elseif act == "preset:ab_toggle" then
        PresetIO.ab_toggle()
        R1.refresh_curves(); R2.refresh_curves(); R3.sync_rail()
        return true
    elseif act == "preset:ab_copy" then
        PresetIO.ab_copy()
        return true
    elseif act == "preset:export" or act:match("^preset:export:") then
        local custom_nm = act:match("^preset:export:(.+)$")
        return PresetIO.serialize_current(custom_nm or State.preset_name, R7.active_realm)
    elseif act == "morph:store_a" then
        return gf.morph.store_a(State.preset_name)
    elseif act == "morph:store_b" then
        return gf.morph.store_b(State.preset_name)
    elseif act == "morph:toggle" then
        local on = (gf.synth.get_param("morph.ab_enabled") or 0) >= 0.5
        gf.morph.set_enabled(not on)
        gf.spatial.sync_widgets()
        return true
    elseif act:match("^morph:ab:") then
        local v = tonumber(act:match("^morph:ab:(.+)$")) or 0.0
        gf.morph.set_ab(v)
        gf.spatial.sync_widgets()
        return true
    elseif act:match("^morph:save:(%d+)$") then
        local si = tonumber(act:match("^morph:save:(%d+)$"))
        return gf.morph.store_scene(si, "Scene " .. si)
    elseif act:match("^morph:scene:(%d+)$") then
        local si = tonumber(act:match("^morph:scene:(%d+)$"))
        local ok = gf.morph.recall_scene(si)
        if ok then R1.refresh_curves(); R2.refresh_curves(); R3.sync_rail() end
        return ok
    elseif act:match("^browser:slot_a:(.+)$") then
        return PresetBrowser.load_to_slot("A", act:match("^browser:slot_a:(.+)$"), gf_on_preset_path)
    elseif act:match("^browser:slot_b:(.+)$") then
        return PresetBrowser.load_to_slot("B", act:match("^browser:slot_b:(.+)$"), gf_on_preset_path)
    elseif act:match("^browser:fav:(.+)$") then
        PresetBrowser.toggle_favorite(act:match("^browser:fav:(.+)$"))
        R7.refresh_labels()
        return true
    elseif act:match("^browser:step:([%-]?%d+)$") then
        local d = tonumber(act:match("^browser:step:([%-]?%d+)$")) or 1
        local entry = PresetBrowser.step_filtered(R7.active_path, d)
        return entry ~= nil and gf_on_preset_path(entry.path)
    elseif act == "browser:random" then
        local entry = PresetBrowser.pick_random(R7.active_path)
        return entry ~= nil and gf_on_preset_path(entry.path)
    elseif act == "browser:toggle" then
        Compass.browser_open = not Compass.browser_open
        return true
    elseif act == "midi:learn_clear" then
        MidiLearn.clear_all()
        return true
    elseif act == "midi:mpe_toggle" then
        local on = (gf.synth.get_param("midi.mpe_enabled") or 0) >= 0.5
        gf.synth.set_param("midi.mpe_enabled", on and 0.0 or 1.0)
        gf.spatial.sync_widgets()
        return true
    elseif act == "clock:tap" then
        gf.clock.tap(State.elapsed_time)
        return true
    elseif act == "clock:nudge_up" then
        gf.clock.nudge(0.05)
        return true
    elseif act == "clock:nudge_dn" then
        gf.clock.nudge(-0.05)
        return true
    elseif act == "rec:toggle" then
        local st = gf.rec.status()
        if st.recording then gf.rec.stop() else gf.rec.start(60) end
        return true
    elseif act == "rec:start" then
        return gf.rec.start(60)
    elseif act == "rec:stop" then
        gf.rec.stop()
        return true
    elseif act == "rec:clear" then
        gf.rec.clear()
        return true
    elseif act == "scene:voxels" then
        gf.scene.set_voxels_enabled(not gf.scene.get_voxels_enabled())
        return true
    elseif act == "scale:next" then
        ScalesChords.step_scale(1)
        return true
    elseif act == "scale:root" then
        ScalesChords.step_root(1)
        return true
    elseif act == "scale:fold" then
        ScalesChords.toggle_fold()
        return true
    elseif act == "world:get" then
        local sp, am = PresetWorlds.get_motion()
        return string.format("{\"speed\":%.3f,\"amp\":%.3f,\"playSpeed\":%.3f}", sp, am, State.music.play_speed or 0.0)
    elseif act:match("^world:speed:([%d%.%-]+)$") then
        local v = tonumber(act:match("^world:speed:([%d%.%-]+)$"))
        local sp, am = PresetWorlds.set_motion(v, nil)
        return string.format("{\"speed\":%.3f,\"amp\":%.3f,\"playSpeed\":%.3f}", sp, am, State.music.play_speed or 0.0)
    elseif act:match("^world:amp:([%d%.%-]+)$") then
        local v = tonumber(act:match("^world:amp:([%d%.%-]+)$"))
        local sp, am = PresetWorlds.set_motion(nil, v)
        return string.format("{\"speed\":%.3f,\"amp\":%.3f,\"playSpeed\":%.3f}", sp, am, State.music.play_speed or 0.0)
    end
    return false
end

State.pro_action = dispatch_button_action

local function is_shift_extra(extra)
    return extra == 1 or extra == 3
end

local function begin_3d_pick(pk, x, y, stack_mod)
    local now = State.elapsed_time
    if pk.hit == "ring" then
        if not stack_mod and State.last_click.cable_id == pk.cable_id and (now - State.last_click.time) <= 0.38 then
            gf.patchbay.set_gain(pk.cable_id, 1.0)
            State.last_click = {id = -1, cable_id = -1, time = -10.0}
            return true
        end
        State.last_click = {id = -1, cable_id = pk.cable_id, time = now}
        gf.spatial.set_ring_hover(pk.cable_id, pk.cable_id)
        State.drag = {kind = "ring", cable_id = pk.cable_id, prev_y = y, cur_gain = pk.gain or 0.75}
        return true
    end
    if pk.hit ~= "widget" then return false end

    gf.spatial.set_hover(pk.id, pk.id)
    local k = pk.kind
    if k == "rack_header" then
        gf.spatial.focus_rack(pk.rack)
        return true
    elseif k == "jack_out" or k == "jack_in" then
        gf.spatial.cable_begin(pk.port_id, stack_mod == true)
        State.drag = {kind = "cable", dist = pk.dist or 2.0}
        return true
    elseif k == "switch" then
        local nxt = (pk.norm < 0.5) and 1.0 or 0.0
        gf.spatial.set_widget_state(pk.id, nxt)
        if pk.param then
            if pk.param == "midi.sustain" then
                gf.synth.set_sustain(nxt >= 0.5)
            else
                gf.synth.set_param(pk.param, nxt >= 0.5 and pk.max or pk.min)
            end
            if pk.param == "voice.drone_latch" and nxt < 0.5 then gf.synth.all_notes_off() end
        elseif pk.action == "arp:toggle" then
            State.arp:set_enabled(nxt >= 0.5)
        elseif pk.action == "looper:overdub" and State.looper then
            State.looper:set_overdub(nxt >= 0.5)
        else
            local lk_mod = pk.action and pk.action:match("^mutator:lock:(.+)$")
            if lk_mod then Mutator.set_lock(lk_mod, nxt >= 0.5) end
        end
        return true
    elseif k == "button" then
        local dj_pad = pk.action and pk.action:match("^dj:(.+)$")
        if dj_pad then
            local p = "dj." .. dj_pad
            gf.synth.set_param(p, 1.0)
            gf.spatial.set_widget_state(pk.id, 1.0)
            State.drag = {kind = "dj_pad", wid = pk.id, param = p}
            return true
        end
        local chord_i = pk.action and pk.action:match("^chord:(%d+)$")
        if chord_i then
            local ci = tonumber(chord_i)
            gf.spatial.set_widget_state(pk.id, 1.0)
            ScalesChords.pad_down(ci, 0.86, State.note_on)
            State.drag = {kind = "chord_pad", wid = pk.id, pad_idx = ci}
            return true
        end
        dispatch_button_action(pk.action)
        return true
    elseif k == "piano_key" then
        local vel = 0.86
        local _, ly = gf.spatial.ray_to_rack(pk.rack, x, y)
        if ly then
            local t = clamp01((0.15 - ly) / 0.50)
            vel = 0.28 + t * 0.72
        end
        State.note_aftertouch[pk.aux] = 0.0
        State.note_on(pk.aux, vel)
        State.drag = {kind = "piano_key", note = pk.aux, start_y = y, vel = vel}
        return true
    elseif k == "env_node" then
        State.drag = {kind = "env_node", rack = pk.rack, aux = pk.aux}
        return true
    elseif k == "xyz_orb" then
        State.drag = {
            kind = "xyz_orb", start_x = x, start_y = y,
            ox = gf.synth.get_param("xy.x") or 0.5,
            oy = gf.synth.get_param("xy.y") or 0.5,
            oz = gf.synth.get_param("xy.z") or 0.5,
        }
        return true
    else
        -- Rotary knob, fader, step_dial, harmonic_bar: double-click resets to default_norm!
        if not stack_mod and State.last_click.id == pk.id and (now - State.last_click.time) <= 0.38 then
            local dnorm = pk.default_norm ~= nil and pk.default_norm or 0.5
            apply_widget_norm(pk, dnorm)
            gf.spatial.set_tooltip(true, "RESET " .. (pk.label ~= "" and pk.label or "VAL"), pk.id)
            State.last_click = {id = -1, cable_id = -1, time = -10.0}
            return true
        end
        State.last_click = {id = pk.id, cable_id = -1, time = now}
        State.drag = {
            kind = "value", info = pk, prev_y = y, start_y = y,
            cur_norm = pk.norm or 0.5, start_norm = pk.norm or 0.5,
        }
        return true
    end
end

function gf_init()
    State.mode = gf.ui.input_mode()
    gf.scene.clear()
    gf.spatial.clear()
    Expansions.clear_all()
    PresetWorlds.items = {}

    Floorplan.build_architecture()
    R1.build()
    R2.build()
    R3.build()
    R4.build()
    R5.build()
    R6.build()
    R7.build()

    State.looper = Looper.new()
    if #State.looper.catalog > 0 then
        State.looper:select_index(1, false, on_looper_key_visual)
    end
    R6.refresh_looper_curve(State.looper)

    if #R7.all_presets > 0 then
        R7.select_global(1)
        State.preset_name = R7.active_name
    end
    gf.spatial.teleport_room(6)
    apply_world_for_preset(State.preset_name, R7.active_realm)
    gf.spatial.sync_widgets()
    Mutator.clear_history()
    PresetIO.ab_reset()
    gf.log(string.format("Green Fairy 7-Room Sanctum initialized (%d presets, %d melodies, world=%s, mode=%s)",
                         #R7.all_presets, #State.looper.catalog, State.world_theme, State.mode))
end

function gf_on_preset_path(rel_path)
    local meta = gf.presets.apply_file(rel_path, true)
    if not meta then return false end
    R7.active_path = rel_path
    R7.active_name = meta.name or rel_path
    R7.active_realm = meta.realm or R7.active_realm or "fantasy_realms"
    PresetBrowser.record_recent(rel_path)
    State.preset_name = R7.active_name
    gf.presets.set_active_meta(R7.active_name, R7.active_realm)
    apply_world_for_preset(R7.active_name, R7.active_realm)
    R1.refresh_curves()
    R2.refresh_curves()
    R3.sync_rail()
    R7.refresh_labels()
    Mutator.clear_history()
    PresetIO.ab_reset()
    return true
end

function gf_on_melody_path(rel_path)
    if not State.looper then return false end
    local ok = State.looper:load_melody_file(rel_path, true, on_looper_key_visual)
    R6.refresh_looper_curve(State.looper)
    return ok
end

function gf_on_looper_action(action)
    return State.looper_action(action)
end

function gf_on_mutator(action, amount, randomness)
    if action == "undo" then
        Mutator.undo()
    else
        Mutator.mutate(amount, randomness)
    end
    R1.refresh_curves(); R2.refresh_curves(); R3.sync_rail()
end

function gf_update(dt, tel)
    State.elapsed_time = State.elapsed_time + (dt or 0.016)
    State.last_tel = tel
    State.voices = tel and tel.active_voices or 0
    local fwd = (State.walk_keys.w and 1 or 0) - (State.walk_keys.s and 1 or 0)
    local rgt = (State.walk_keys.d and 1 or 0) - (State.walk_keys.a and 1 or 0)
    if fwd ~= 0 or rgt ~= 0 then
        gf.spatial.walk(fwd, rgt, dt)
    end
    Compass.step_touch_walk(dt)
    R5.update_spectrum(tel)
    if State.looper then
        State.looper:update(dt, on_looper_key_visual)
        if State.looper.state == "playing" or State.looper.state == "recording" then
            R6.refresh_looper_curve(State.looper)
        end
    end
    State.arp:update(dt)

    -- Live music-reactive telemetry: slow, pad-like smoothing that gently speeds up only
    -- when multiple keys are pressed rapidly in succession (rolling 3.0s cadence window).
    local step = dt or 0.016
    local sum_n, cnt_n = 0, 0
    for note, held in pairs(State.pressed_notes) do
        if held then sum_n = sum_n + note; cnt_n = cnt_n + 1 end
    end
    if cnt_n > 0 then
        State.music.target_pitch = clamp01(((sum_n / cnt_n) - 36.0) / 60.0)
    end
    local kt = State.music.key_times
    local cutoff = State.elapsed_time - 3.0
    local w_idx = 1
    for i = 1, #kt do
        if kt[i] >= cutoff then
            kt[w_idx] = kt[i]
            w_idx = w_idx + 1
        end
    end
    for i = w_idx, #kt do kt[i] = nil end
    local kps = #kt / 3.0
    local rate_tgt = (kps <= 1.5) and ((kps / 1.5) * 0.08) or (0.08 + clamp01((kps - 1.5) / 7.5) * 0.92)
    local cur_ps = State.music.play_speed or 0.0
    local ps_alpha = math.min(1.0, step * ((rate_tgt > cur_ps) and 1.15 or 0.40))
    State.music.play_speed = cur_ps + (rate_tgt - cur_ps) * ps_alpha

    local rms = tel and ((tel.rms_l or 0) + (tel.rms_r or 0)) * 0.5 or 0.0
    local target_e = clamp01(rms * 1.6 + math.min(0.32, cnt_n * 0.09) + State.music.strike * 0.18)
    State.music.energy = State.music.energy + (target_e - State.music.energy) * math.min(1.0, step * 1.4)
    State.music.pitch_norm = State.music.pitch_norm + (State.music.target_pitch - State.music.pitch_norm) * math.min(1.0, step * 0.85)
    State.music.strike = math.max(0.0, State.music.strike - step * 0.55)

    local w_spd, w_amp = PresetWorlds.get_motion()
    local motion = {speed = w_spd, amp = w_amp, play_speed = State.music.play_speed}
    Floorplan.update(step, tel, motion)
    PresetWorlds.update(step, tel, State.music)
    Expansions.animate(step, State.music.energy, State.elapsed_time, motion)
end

function gf_render_ui(vp_w, vp_h)
    Compass.render(vp_w, vp_h, State.mode, State)
end

function gf_on_mode_change(new_mode)
    State.mode = new_mode
    gf.log("Input mode changed to: " .. new_mode)
end

function gf_on_input(ev)
    local vw, vh = gf.ui.viewport()
    if ev.type == "note_on" then
        State.note_on(ev.id, ev.extra > 0 and ev.extra or 0.85)
        return
    elseif ev.type == "note_off" then
        State.note_off(ev.id)
        return
    elseif ev.type == "midi_cc" then
        MidiLearn.on_cc(ev.id, ev.y)
        return
    elseif ev.type == "nav_key" then
        local down = (ev.extra > 0.5)
        local kc = ev.id
        if kc == 119 then State.walk_keys.w = down
        elseif kc == 115 then State.walk_keys.s = down
        elseif kc == 97  then State.walk_keys.a = down
        elseif kc == 100 then State.walk_keys.d = down
        elseif down and kc >= 49 and kc <= 55 then
            gf.spatial.teleport_room(kc - 48)
        elseif down and kc == 56 then
            gf.spatial.teleport_outside()
        elseif down and kc == 27 then
            Compass.browser_open = false
            MidiLearn.cancel()
            gf.spatial.exit_focus()
        elseif down and kc == 32 then
            State.looper_action("play_toggle")
        elseif down and kc == 108 then
            State.looper_action("record")
        elseif down and kc == 91 then
            State.looper_action("prev")
        elseif down and kc == 93 then
            State.looper_action("next")
        elseif down and kc == 48 then
            State.looper_action("clear")
        end
        return
    elseif ev.type == "mouse_look" then
        gf.spatial.look(ev.x * 0.0045, -ev.y * 0.0038)
        return
    elseif ev.type == "xr_trigger" then
        if ev.extra > 0.5 then State.note_on(60 + (ev.id % 4) * 4, ev.extra)
        else State.note_off(60 + (ev.id % 4) * 4) end
        return
    end

    -- 1. Check minimal Compass / Mobile Touch Strip HUD first
    if Compass.handle_hud_pointer(ev, vw, vh, State.mode, State) then
        return
    end

    -- 2. 3D World-Space Raycast Interaction & Multi-Finger Navigation across all 7 rooms
    local pid = ev.id or 0

    local function scene_touch_pair()
        local a, b, cnt = nil, nil, 0
        for _, pt in pairs(State.scene_touches) do
            cnt = cnt + 1
            if cnt == 1 then a = pt elseif cnt == 2 then b = pt end
        end
        return cnt, a, b
    end

    local function sync_pinch_anchor()
        local cnt, a, b = scene_touch_pair()
        if cnt >= 2 and a and b then
            local dx, dy = b.x - a.x, b.y - a.y
            State.pinch_prev = {
                mx = (a.x + b.x) * 0.5,
                my = (a.y + b.y) * 0.5,
                dist = math.sqrt(dx * dx + dy * dy),
            }
        else
            State.pinch_prev = nil
        end
    end

    if ev.type == "pointer_wheel" then
        local pk = gf.spatial.pick_screen(ev.x, ev.y)
        local dir = (ev.extra > 0) and 1.0 or -1.0
        local fine = math.abs(ev.extra) < 0.5
        if pk.hit == "ring" then
            local step = fine and 0.02 or 0.08
            local ng = math.max(-2.0, math.min(2.0, (pk.gain or 0.75) + dir * step))
            gf.patchbay.set_gain(pk.cable_id, ng)
            return
        elseif pk.hit == "widget" and (pk.kind == "knob" or pk.kind == "fader" or pk.kind == "step_dial" or pk.kind == "harmonic_bar") then
            local step = fine and 0.008 or 0.045
            if pk.kind == "step_dial" and pk.steps and pk.steps > 1 then
                step = 1.0 / (pk.steps - 1)
            end
            apply_widget_norm(pk, (pk.norm or 0.5) + dir * step)
            return
        end
        return
    elseif ev.type == "pointer_down" then
        if ev.extra == 2 or ev.extra == 3 then
            local pk = gf.spatial.pick_screen(ev.x, ev.y)
            if pk.hit == "widget" and pk.param and pk.param ~= "" then
                MidiLearn.arm(pk.param, pk.min, pk.max, pk.label, pk.id)
                return
            end
            State.scene_touches[pid] = {x = ev.x, y = ev.y}
            sync_pinch_anchor()
            return
        end
        if not State.drag then
            local pk = gf.spatial.pick_screen(ev.x, ev.y)
            if begin_3d_pick(pk, ev.x, ev.y, is_shift_extra(ev.extra)) then
                if State.drag then State.drag.id = pid end
                return
            end
        end
        -- Open 3D space touch/drag: 1 finger smoothly orbits look; 2 fingers pinch/glide to walk
        State.scene_touches[pid] = {x = ev.x, y = ev.y}
        sync_pinch_anchor()
    elseif ev.type == "pointer_move" then
        if State.drag and (State.drag.id == nil or State.drag.id == pid) then
            local pk = gf.spatial.pick_screen(ev.x, ev.y)
            local dr = State.drag
            local fine_mult = is_shift_extra(ev.extra) and (1.0 / 6.0) or 1.0
            if dr.kind == "cable" then
                gf.spatial.cable_update_screen(ev.x, ev.y, pk.hit == "widget" and pk.id or -1, dr.dist)
            elseif dr.kind == "ring" then
                local dy = (dr.prev_y or ev.y) - ev.y
                dr.prev_y = ev.y
                dr.cur_gain = math.max(-2.0, math.min(2.0, (dr.cur_gain or 0.75) + (dy / 95.0) * fine_mult))
                gf.patchbay.set_gain(dr.cable_id, dr.cur_gain)
            elseif dr.kind == "value" then
                local dy = (dr.prev_y or dr.start_y or ev.y) - ev.y
                dr.prev_y = ev.y
                dr.cur_norm = clamp01((dr.cur_norm or dr.start_norm or 0.5) + (dy / 140.0) * fine_mult)
                apply_widget_norm(dr.info, dr.cur_norm)
                if fine_mult < 0.5 then
                    local rv = dr.info.min + dr.cur_norm * (dr.info.max - dr.info.min)
                    gf.spatial.set_tooltip(true, string.format("[FINE] %s: %.3f", dr.info.label or "VAL", rv), dr.info.id)
                end
            elseif dr.kind == "env_node" then
                local lx, ly = gf.spatial.ray_to_rack(dr.rack, ev.x, ev.y)
                if lx and ly then R3.on_node_drag(dr.aux, lx, ly) end
            elseif dr.kind == "xyz_orb" then
                local nx = clamp01(dr.ox + (ev.x - dr.start_x) / 180.0)
                local ny = clamp01(dr.oy + (dr.start_y - ev.y) / 180.0)
                local nz = clamp01(dr.oz + (dr.start_y - ev.y) * 0.5 / 180.0)
                gf.synth.set_xyz(nx, ny, nz)
                gf.spatial.sync_widgets()
            elseif dr.kind == "piano_key" then
                if pk.hit == "widget" and pk.kind == "piano_key" and pk.aux ~= dr.note then
                    State.note_aftertouch[dr.note] = nil
                    gf.synth.set_note_aftertouch(dr.note, 0.0)
                    State.note_off(dr.note)
                    dr.note = pk.aux
                    dr.start_y = ev.y
                    State.note_on(dr.note, dr.vel or 0.86)
                end
                local at = clamp01(((dr.start_y or ev.y) - ev.y) / 70.0)
                State.note_aftertouch[dr.note] = at
                gf.synth.set_note_aftertouch(dr.note, at)
            end
            return
        end

        local st = State.scene_touches[pid]
        if st then
            local prev_x, prev_y = st.x, st.y
            st.x, st.y = ev.x, ev.y
            local cnt, a, b = scene_touch_pair()
            if cnt == 1 then
                local sx = (State.mode == "touch") and (1.55 / math.max(320.0, vw)) or 0.0042
                local sy = (State.mode == "touch") and (1.25 / math.max(320.0, vh)) or 0.0035
                local dx = math.max(-0.11, math.min(0.11, (ev.x - prev_x) * sx))
                local dy = math.max(-0.10, math.min(0.10, -(ev.y - prev_y) * sy))
                gf.spatial.look(dx, dy)
            elseif cnt >= 2 and a and b then
                local ddx, ddy = b.x - a.x, b.y - a.y
                local mx, my = (a.x + b.x) * 0.5, (a.y + b.y) * 0.5
                local dist = math.sqrt(ddx * ddx + ddy * ddy)
                if State.pinch_prev then
                    local pinch_d = dist - State.pinch_prev.dist
                    local pan_x = mx - State.pinch_prev.mx
                    local pan_y = State.pinch_prev.my - my
                    local fwd = math.max(-0.35, math.min(0.35, pinch_d * 0.015 + pan_y * 0.009))
                    local rgt = math.max(-0.30, math.min(0.30, pan_x * 0.008))
                    if math.abs(fwd) > 1e-4 or math.abs(rgt) > 1e-4 then
                        gf.spatial.walk(fwd, rgt, 0.16)
                    end
                end
                State.pinch_prev = {mx = mx, my = my, dist = dist}
            end
            return
        end

        if not State.drag and State.mode ~= "touch" then
            local pk = gf.spatial.pick_screen(ev.x, ev.y)
            gf.spatial.set_hover(pk.hit == "widget" and pk.id or -1, -1)
            gf.spatial.set_ring_hover(pk.hit == "ring" and pk.cable_id or -1, -1)
        end
    elseif ev.type == "pointer_up" then
        if State.scene_touches[pid] then
            State.scene_touches[pid] = nil
            sync_pinch_anchor()
        end
        if State.drag and (State.drag.id == nil or State.drag.id == pid) then
            local dr = State.drag
            if dr.kind == "cable" then
                gf.spatial.cable_finish()
            elseif dr.kind == "piano_key" then
                State.note_aftertouch[dr.note] = nil
                gf.synth.set_note_aftertouch(dr.note, 0.0)
                State.note_off(dr.note)
            elseif dr.kind == "dj_pad" then
                gf.synth.set_param(dr.param, 0.0)
                gf.spatial.set_widget_state(dr.wid, 0.0)
            elseif dr.kind == "chord_pad" then
                ScalesChords.pad_up(dr.pad_idx, State.note_off)
                gf.spatial.set_widget_state(dr.wid, 0.0)
            elseif dr.kind == "value" and dr.info and dr.info.param == "midi.pitch_bend" then
                gf.synth.set_pitch_bend(0.0)
                gf.spatial.set_widget_state(dr.info.id, 0.5)
            end
            State.drag = nil
            gf.spatial.set_hover(-1, -1)
            gf.spatial.set_ring_hover(-1, -1)
            gf.spatial.set_tooltip(false)
        end
    end
end

function gf_on_xr_ray(ev)
    local pk = gf.spatial.pick_ray(ev.ox, ev.oy, ev.oz, ev.dx, ev.dy, ev.dz)
    local hit_d = pk.dist or 3.0
    gf.scene.set_xr_laser(true, ev.ox, ev.oy, ev.oz,
                          ev.ox + ev.dx * hit_d, ev.oy + ev.dy * hit_d, ev.oz + ev.dz * hit_d)

    if ev.type == "xr_down" then
        begin_3d_pick(pk, ev.ox * 200.0, -ev.oy * 200.0, false)
    elseif ev.type == "xr_move" and State.drag then
        if State.drag.kind == "cable" then
            gf.spatial.cable_update_ray(ev.ox, ev.oy, ev.oz, ev.dx, ev.dy, ev.dz,
                                        pk.hit == "widget" and pk.id or -1, State.drag.dist)
        elseif State.drag.kind == "value" then
            local n = State.drag.start_norm + ((-ev.oy * 200.0) - State.drag.start_y) * -0.01
            apply_widget_norm(State.drag.info, n)
        end
    elseif ev.type == "xr_up" and State.drag then
        if State.drag.kind == "cable" then gf.spatial.cable_finish() end
        if State.drag.kind == "piano_key" then State.note_off(State.drag.note) end
        if State.drag.kind == "dj_pad" then
            gf.synth.set_param(State.drag.param, 0.0)
            gf.spatial.set_widget_state(State.drag.wid, 0.0)
        end
        if State.drag.kind == "chord_pad" then
            ScalesChords.pad_up(State.drag.pad_idx, State.note_off)
            gf.spatial.set_widget_state(State.drag.wid, 0.0)
        end
        State.drag = nil
        gf.spatial.set_tooltip(false)
    elseif ev.type == "xr_teleport" then
        local next_rm = ((gf.spatial.camera_state().room) % 7) + 1
        gf.spatial.teleport_room(ev.id >= 1 and ev.id <= 7 and ev.id or next_rm)
    end
end

function gf_chord_pad(idx, down)
    if down then
        ScalesChords.pad_down(idx, 0.86, State.note_on)
    else
        ScalesChords.pad_up(idx, State.note_off)
    end
end

function gf_select_patch(idx)
    local ok = R7.select_global(idx)
    if ok then
        State.preset_name = R7.active_name
        apply_world_for_preset(R7.active_name, R7.active_realm)
        R1.refresh_curves(); R2.refresh_curves(); R3.sync_rail()
    end
    return ok
end

function gf_on_pro_action(action)
    return dispatch_button_action(action)
end

function gf_get_state()
    return State
end
