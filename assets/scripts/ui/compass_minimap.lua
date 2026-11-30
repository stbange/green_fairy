-- Minimal Diegetic Sanctum Compass, 7-Room Quick-Jump Map, Expressive Velocity/Aftertouch Piano, Scale Highlight/Fold, 8 Chord Pads & DJ Stage Strip

local ScalesChords = require("dsp.scales_chords")
local PresetWorlds = require("scene.preset_worlds")
local PresetBrowser = require("dsp.preset_browser")

local Compass = {
    keys_open = true,
    pads_open = true,    -- On desktop shows compact Chord + FX + World Motion strip above keyboard
    touch_pads_open = false,
    browser_open = false,
    browser_page = 0,
    desktop_octave = 2,  -- C2 (36) .. C6 (84) = 49 keys (4 full octaves)
    touch_octave = 3,    -- C3 (48) .. C5 (72) = 25 keys (2 full octaves)
    active_touches = {}, -- pointer_id -> {role="walk"|"look"|"key"|"chord"|"dj_pad"|"dj_filter"|"world_speed"|"world_amp", ...}
}

local ROOM_TAGS = {"1:OSC", "2:FLT", "3:ENV", "4:MOD", "5:FX", "6:BRG", "7:VLT", "8:OUT"}
local BROWSER_REALMS = {
    {slug = "",                     label = "ALL REALMS"},
    {slug = "__favs__",             label = "FAVORITES"},
    {slug = "cyberpunk_megacity",   label = "CYBERPUNK"},
    {slug = "citadel_expansions",   label = "EXPANSIONS"},
    {slug = "fantasy_realms",       label = "FANTASY"},
    {slug = "deep_space",           label = "DEEP SPACE"},
    {slug = "bioluminescent_abyss", label = "BIOLUM ABYSS"},
    {slug = "crystalline_sanctum",  label = "CRYSTAL"},
    {slug = "ancient_mythology",    label = "MYTHOLOGY"},
    {slug = "cybernetic_ruins",     label = "CYBER RUINS"},
    {slug = "astral_choirs",        label = "ASTRAL CHOIR"},
    {slug = "rhythmic_odysseys",    label = "RHYTHMIC"},
}
local BROWSER_ROLES = {
    {key = "",       label = "ALL"},
    {key = "pad",    label = "PADS"},
    {key = "bass",   label = "BASS"},
    {key = "lead",   label = "LEADS"},
    {key = "pluck",  label = "PLUCK"},
    {key = "vocal",  label = "VOCAL"},
    {key = "rhythm", label = "DRUM/ARP"},
    {key = "drone",  label = "DRONE/FX"},
}
local WHITE_OFFSETS = {0, 2, 4, 5, 7, 9, 11}
local BLACK_AFTER = {[0] = 1, [2] = 3, [5] = 6, [7] = 8, [9] = 10}
local QWERTY_HINTS = {
    [48] = "Z", [50] = "X", [52] = "C", [53] = "V", [55] = "B", [57] = "N", [59] = "M",
    [60] = "Q", [62] = "E", [64] = "R", [65] = "T", [67] = "Y", [69] = "U", [71] = "I",
    [72] = "O", [74] = "P",
}
local NOTE_NAMES = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}

local function clamp(v, lo, hi)
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end

local function point_in_rect(px, py, r)
    return r and px >= r[1] and px <= (r[1] + r[3]) and py >= r[2] and py <= (r[2] + r[4])
end

function Compass.velocity_from_key_y(py, key_top, key_h)
    local t = (py - key_top) / math.max(12.0, key_h)
    return clamp(0.24 + clamp(t, 0.0, 1.0) * 0.76, 0.20, 1.0)
end

function Compass.build_keyboard_layout(kb)
    local octaves = kb.octaves or 2
    local base_note = kb.base_note or 48
    if ScalesChords.fold then
        local notes = ScalesChords.build_folded_notes(base_note, octaves)
        local n = math.max(1, #notes)
        local kw = kb[3] / n
        local whites = {}
        for i = 1, n do
            local note = notes[i]
            whites[i] = {
                note = note,
                x = kb[1] + (i - 1) * kw,
                y = kb[2],
                w = kw,
                h = kb[4],
                is_c = (note % 12 == 0),
                is_root = ScalesChords.is_root(note),
                in_scale = true,
                oct_num = math.floor(note / 12) - 1,
                folded = true,
            }
        end
        return whites, {}
    end

    local num_white = octaves * 7 + 1
    local kw = kb[3] / num_white
    local bh = math.floor(kb[4] * 0.58)
    local bw = kw * 0.62
    local whites, blacks = {}, {}

    for i = 0, num_white - 1 do
        local oct = math.floor(i / 7)
        local deg = (i % 7) + 1
        local semi = WHITE_OFFSETS[deg]
        local note = base_note + oct * 12 + semi
        local kx = kb[1] + i * kw
        whites[#whites + 1] = {
            note = note, x = kx, y = kb[2], w = kw, h = kb[4],
            is_c = (semi == 0), is_root = ScalesChords.is_root(note),
            in_scale = ScalesChords.is_in_scale(note),
            oct_num = math.floor(note / 12) - 1,
        }
        local b_semi = BLACK_AFTER[semi]
        if b_semi and i < num_white - 1 then
            local b_note = base_note + oct * 12 + b_semi
            blacks[#blacks + 1] = {
                note = b_note, x = kx + kw - bw * 0.5, y = kb[2], w = bw, h = bh,
                is_root = ScalesChords.is_root(b_note),
                in_scale = ScalesChords.is_in_scale(b_note),
            }
        end
    end
    return whites, blacks
end

function Compass.key_hit_at(kb, px, py)
    if not point_in_rect(px, py, kb) then return nil end
    local whites, blacks = Compass.build_keyboard_layout(kb)
    for _, b in ipairs(blacks) do
        if px >= b.x and px <= (b.x + b.w) and py >= b.y and py <= (b.y + b.h) then
            return b
        end
    end
    for _, wt in ipairs(whites) do
        if px >= wt.x and px <= (wt.x + wt.w) then
            return wt
        end
    end
    return whites[#whites]
end

function Compass.note_at_keyboard(kb, px, py)
    local hit = Compass.key_hit_at(kb, px, py)
    return hit and hit.note or nil
end

function Compass.compute_hud(w, h, mode, cam)
    local is_touch = (mode == "touch")
    local bar_h = is_touch and 34 or 32
    local gap = is_touch and 3 or 4
    local bw = is_touch and math.max(34, math.min(46, math.floor((w - 20 - 7 * gap) / 8))) or 44
    local total_rw = 8 * bw + 7 * gap
    local rx = is_touch and math.max(10, math.floor((w - total_rw) * 0.5)) or math.max(12, w - total_rw - 12)
    local ry = is_touch and 46 or 8

    local preset_strip_w = (not is_touch and w >= 780) and 138 or 0
    local top_w = is_touch and math.min(w - 20, 760) or math.max(220, math.min(720, rx - 18 - preset_strip_w))

    local hud = {
        top_bar = {10, 8, top_w, bar_h},
        preset_prev_btn = nil,
        preset_open_btn = nil,
        preset_next_btn = nil,
        room_btns = {},
        exp_btns = {},
        browser_panel = nil,
        exit_focus_btn = nil,
        rec_btn = nil,
        loop_btn = nil,
        clr_btn = nil,
        oct_dn_btn = nil,
        oct_up_btn = nil,
        drone_btn = nil,
        keys_toggle_btn = nil,
        pads_toggle_btn = nil,
        sustain_btn = nil,
        scale_btn = nil,
        fold_btn = nil,
        tap_btn = nil,
        nudge_dn_btn = nil,
        nudge_up_btn = nil,
        wav_rec_btn = nil,
        meter_box = nil,
        dj_filter_bar = nil,
        world_speed_bar = nil,
        world_amp_bar = nil,
        dj_pads = {},
        chord_pads = {},
        keyboard = nil,
        walk_pad = nil,
        look_pad = nil,
    }

    if preset_strip_w > 0 then
        local px = 10 + top_w + 6
        hud.preset_prev_btn = {px,       8, 26, bar_h}
        hud.preset_open_btn = {px + 30,  8, 74, bar_h}
        hud.preset_next_btn = {px + 108, 8, 26, bar_h}
    end

    for r = 1, 8 do
        hud.room_btns[r] = {rx + (r - 1) * (bw + gap), ry, bw, bar_h}
    end

    local row3_y = ry + bar_h + 6
    local row3_h = is_touch and 34 or 28
    hud.drone_btn = {w - 102, row3_y, 92, row3_h}

    if Compass.browser_open then
        local pw = math.min(w - 24, is_touch and (w - 16) or 780)
        local ph = math.min(h - 230, is_touch and 340 or 382)
        if ph < 220 then ph = math.max(180, h - 130) end
        local px0 = math.floor((w - pw) * 0.5)
        local py0 = is_touch and 122 or 88
        local side_w = is_touch and 104 or 148
        local main_x = px0 + side_w + 10
        local main_w = pw - side_w - 18

        local bp = {
            rect = {px0, py0, pw, ph},
            realm_btns = {},
            role_btns = {},
            slot_btns = {},
            prev_pg_btn = {main_x,                   py0 + ph - 32, 68, 24},
            next_pg_btn = {main_x + 72,              py0 + ph - 32, 68, 24},
            random_btn  = {main_x + 146,             py0 + ph - 32, 82, 24},
            chord_btn   = {main_x + 232,             py0 + ph - 32, 74, 24},
            star_btn    = {main_x + 310,             py0 + ph - 32, 72, 24},
            close_btn   = {px0 + pw - 34,            py0 + 6,       26, 24},
        }
        local rh = math.max(18, math.floor((ph - 44) / #BROWSER_REALMS) - 2)
        for i, rm in ipairs(BROWSER_REALMS) do
            bp.realm_btns[i] = {px0 + 8, py0 + 34 + (i - 1) * (rh + 2), side_w - 8, rh, slug = rm.slug, label = rm.label}
        end
        local rw = math.floor((main_w - (#BROWSER_ROLES - 1) * 4) / #BROWSER_ROLES)
        for i, rl in ipairs(BROWSER_ROLES) do
            bp.role_btns[i] = {main_x + (i - 1) * (rw + 4), py0 + 34, rw, 22, key = rl.key, label = rl.label}
        end
        local cols = is_touch and 1 or 2
        local rows = is_touch and 6 or 8
        local grid_y = py0 + 62
        local grid_h = ph - 102
        local cw = math.floor((main_w - (cols - 1) * 6) / cols)
        local ch = math.max(20, math.floor((grid_h - (rows - 1) * 4) / rows))
        for s = 1, cols * rows do
            local c = (s - 1) % cols
            local r = math.floor((s - 1) / cols)
            bp.slot_btns[s] = {main_x + c * (cw + 6), grid_y + r * (ch + 4), cw, ch}
        end
        bp.per_page = cols * rows
        hud.browser_panel = bp
    end

    -- Dynamic added expansion rooms / upper Citadel levels quick-jump pills
    local dyn_rooms = (gf.citadel and gf.citadel.rooms) and gf.citadel.rooms() or {}
    if #dyn_rooms > 0 then
        local ebw = is_touch and 56 or 66
        local ebh = is_touch and 24 or 24
        local egap = 4
        local total_ew = #dyn_rooms * ebw + (#dyn_rooms - 1) * egap
        local ex = is_touch and math.max(10, math.floor((w - total_ew) * 0.5)) or math.max(12, w - total_ew - 12)
        local ey = is_touch and (row3_y + row3_h + 36) or (row3_y + row3_h + 6)
        for i, dr in ipairs(dyn_rooms) do
            hud.exp_btns[i] = {
                ex + (i - 1) * (ebw + egap), ey, ebw, ebh,
                room_id = dr.id, tag = dr.tag or ("E" .. dr.id), level = dr.level or 0,
            }
        end
    end

    if is_touch then
        hud.keys_toggle_btn = {w - 186, row3_y, 80, row3_h}
        if cam and cam.mode == "focus" then
            hud.exit_focus_btn = {10, row3_y, 82, row3_h}
            hud.rec_btn  = {96,  row3_y, 46, row3_h}
            hud.loop_btn = {146, row3_y, 50, row3_h}
        else
            hud.rec_btn  = {10,  row3_y, 50, row3_h}
            hud.loop_btn = {64,  row3_y, 58, row3_h}
            hud.clr_btn  = {126, row3_y, 44, row3_h}
        end
        local kb_h = Compass.keys_open and math.min(158, math.floor(h * 0.21)) or 0
        if kb_h > 0 then
            hud.keyboard = {
                8, h - kb_h - 6, w - 16, kb_h,
                octaves = 2, base_note = (Compass.touch_octave + 1) * 12,
            }
            hud.oct_dn_btn      = {math.floor(w * 0.5) - 54, h - kb_h - 36, 50, 26}
            hud.oct_up_btn      = {math.floor(w * 0.5) + 4,  h - kb_h - 36, 50, 26}
            hud.pads_toggle_btn = {math.floor(w * 0.5) - 54, h - kb_h - 66, 50, 24}
            hud.fold_btn        = {math.floor(w * 0.5) + 4,  h - kb_h - 66, 50, 24}
        end
        if not cam or cam.mode ~= "focus" then
            local pad_y = h - kb_h - 118
            hud.walk_pad = {14, pad_y, 108, 108}
            hud.look_pad = {w - 122, pad_y, 108, 108}
        end
        if Compass.touch_pads_open then
            local sy = h - kb_h - 156
            local cw = math.floor((w - 20 - 7 * 3) / 8)
            for i = 1, 8 do
                hud.chord_pads[i] = {10 + (i - 1) * (cw + 3), sy, cw, 30}
            end
        end
    else
        if cam and cam.mode == "focus" then
            hud.exit_focus_btn = {10, row3_y + 72, 148, row3_h}
        end
        hud.keys_toggle_btn = {w - 168, row3_y, 62, row3_h}
        hud.oct_up_btn      = {w - 216, row3_y, 44, row3_h}
        hud.oct_dn_btn      = {w - 264, row3_y, 44, row3_h}
        hud.clr_btn         = {w - 318, row3_y, 50, row3_h}
        hud.loop_btn        = {w - 388, row3_y, 66, row3_h}
        hud.rec_btn         = {w - 448, row3_y, 56, row3_h}
        hud.sustain_btn     = {w - 504, row3_y, 52, row3_h}
        hud.fold_btn        = {w - 560, row3_y, 52, row3_h}
        hud.scale_btn       = {w - 654, row3_y, 90, row3_h}
        if w >= 1120 then
            local row4_y = row3_y + 38
            hud.tap_btn      = {10,  row4_y, 64, row3_h}
            hud.nudge_dn_btn = {78,  row4_y, 34, row3_h}
            hud.nudge_up_btn = {116, row4_y, 34, row3_h}
            hud.wav_rec_btn  = {154, row4_y, 64, row3_h}
            hud.meter_box    = {222, row4_y, 260, row3_h}
        end

        if Compass.keys_open and mode ~= "xr" then
            local kb_h = math.max(128, math.min(168, math.floor(h * 0.21)))
            local octs = (w >= 900) and 4 or 2
            local base_oct = (w >= 900) and Compass.desktop_octave or Compass.touch_octave
            hud.keyboard = {
                12, h - kb_h - 8, w - 24, kb_h,
                octaves = octs, base_note = (base_oct + 1) * 12,
            }
            if Compass.pads_open and w >= 720 then
                local sy = h - kb_h - 40
                local sh = 26
                local left_x = 12
                local chord_w = math.floor(math.min(580, (w - 24) * 0.48))
                local pw = math.floor((chord_w - 7 * 4) / 8)
                for i = 1, 8 do
                    hud.chord_pads[i] = {left_x + (i - 1) * (pw + 4), sy, pw, sh}
                end
                local dj_x = left_x + 8 * (pw + 4) + 10
                local dj_names = {"FRZ", "STT", "WSH"}
                local dj_acts  = {"dj.freeze", "dj.stutter", "dj.washout"}
                for i = 1, 3 do
                    hud.dj_pads[i] = {dj_x + (i - 1) * 56, sy, 52, sh, label = dj_names[i], param = dj_acts[i]}
                end
                local fx_x = dj_x + 3 * 56 + 6
                local fx_w = math.min(164, (w - 12) - fx_x)
                if fx_w >= 80 then
                    hud.dj_filter_bar = {fx_x, sy, fx_w, sh}
                    local wx = fx_x + fx_w + 8
                    local rem_w = (w - 12) - wx
                    if rem_w >= 176 then
                        local sw = math.floor((rem_w - 6) * 0.5)
                        hud.world_speed_bar = {wx, sy, sw, sh}
                        hud.world_amp_bar   = {wx + sw + 6, sy, sw, sh}
                    end
                end
            end
        end
    end
    return hud
end

local function render_chromatic_keyboard(kb, state, narrow)
    gf.ui.rect(kb[1] - 2, kb[2] - 3, kb[3] + 4, kb[4] + 6, 0.02, 0.06, 0.08, 0.94)
    local whites, blacks = Compass.build_keyboard_layout(kb)
    local use_hi = ScalesChords.highlight and ScalesChords.scale_idx ~= 1
    local at_map = state.note_aftertouch or {}

    -- Pass 1: White / Folded keys
    for _, wt in ipairs(whites) do
        local held = state.pressed_notes[wt.note] == true
        local at = at_map[wt.note] or 0.0
        local r, g, b
        if held then
            r, g, b = 0.24 + at * 0.55, 1.00, 0.72 - at * 0.35
        elseif wt.folded then
            r = wt.is_root and 0.62 or 0.84
            g = wt.is_root and 0.96 or 0.95
            b = wt.is_root and 0.76 or 0.92
        elseif use_hi and not wt.in_scale then
            r, g, b = 0.52, 0.58, 0.60
        elseif use_hi and wt.is_root then
            r, g, b = 0.74, 0.98, 0.82
        else
            r = wt.is_c and 0.80 or 0.88
            g = wt.is_c and 0.96 or 0.97
            b = wt.is_c and 0.90 or 0.94
        end
        gf.ui.rect(wt.x + 1, wt.y + 2, math.max(2, wt.w - 2), wt.h - 4, r, g, b, 0.96)
        if use_hi and wt.in_scale and not held then
            gf.ui.rect(wt.x + 2, wt.y + wt.h - 7, math.max(2, wt.w - 4), 4,
                       wt.is_root and 0.96 or 0.16, wt.is_root and 0.78 or 0.84, wt.is_root and 0.24 or 0.64, 0.92)
        end
        if held and at > 0.02 then
            local bh = math.max(4, math.floor((wt.h - 8) * at))
            gf.ui.rect(wt.x + 2, wt.y + wt.h - 4 - bh, math.max(2, wt.w - 4), bh, 1.0, 0.84, 0.28, 0.68)
        end
        local bottom_y = wt.y + wt.h - (narrow and 22 or 26)
        if wt.folded then
            local nm = NOTE_NAMES[(wt.note % 12) + 1] .. (wt.is_root and tostring(wt.oct_num) or "")
            gf.ui.text(wt.x + 3, bottom_y, narrow and 0.82 or 0.95, nm, 0.06, 0.24, 0.20, 0.95)
        elseif wt.is_c then
            gf.ui.text(wt.x + 3, bottom_y, narrow and 0.85 or 1.05, "C" .. wt.oct_num,
                       held and 0.02 or 0.08, held and 0.14 or 0.34, held and 0.10 or 0.30, 0.95)
        elseif not narrow and QWERTY_HINTS[wt.note] then
            gf.ui.text(wt.x + math.max(3, wt.w * 0.28), bottom_y, 0.92, QWERTY_HINTS[wt.note],
                       0.14, 0.38, 0.34, 0.65)
        end
    end

    -- Pass 2: Raised black chromatic keys
    for _, bk in ipairs(blacks) do
        local held = state.pressed_notes[bk.note] == true
        local at = at_map[bk.note] or 0.0
        gf.ui.rect(bk.x - 1, bk.y + 2, bk.w + 2, bk.h + 2, 0.02, 0.04, 0.06, 0.98)
        local r = held and (0.18 + at * 0.72) or (use_hi and bk.in_scale and (bk.is_root and 0.34 or 0.12) or 0.06)
        local g = held and 0.96 or (use_hi and bk.in_scale and (bk.is_root and 0.62 or 0.32) or 0.14)
        local b = held and (0.86 - at * 0.45) or (use_hi and bk.in_scale and 0.34 or 0.17)
        gf.ui.rect(bk.x, bk.y + 2, bk.w, bk.h - 2, r, g, b, 0.98)
        if use_hi and bk.in_scale and not held then
            gf.ui.rect(bk.x + 2, bk.y + bk.h - 6, math.max(2, bk.w - 4), 3,
                       bk.is_root and 0.98 or 0.28, bk.is_root and 0.80 or 0.92, bk.is_root and 0.24 or 0.74, 0.92)
        end
    end
end

function Compass.render(w, h, mode, state)
    local cam = gf.spatial.camera_state()
    local hud = Compass.compute_hud(w, h, mode, cam)
    local narrow = (w < 540) or (mode == "touch")
    local lp_state = state.looper and state.looper.state or "stopped"

    -- 1. Sleek Top-Left Room / Citadel Grounds, Preset, Voices & Live Meter Readout
    local tb = hud.top_bar
    gf.ui.rect(tb[1], tb[2], tb[3], tb[4], 0.03, 0.07, 0.09, 0.84)
    local is_out = (gf.spatial and gf.spatial.is_outside) and gf.spatial.is_outside() or false
    local p_name = (state.preset_name or "Sanctum"):sub(1, narrow and 14 or 22):upper()
    local r_name = (cam.room_name or "BRIDGE"):sub(1, narrow and 9 or 16):upper()
    local lp_tag = (lp_state == "playing") and " [LOOP]" or ((lp_state == "recording" or lp_state == "rec_armed") and " [REC]" or "")
    local lufs_tag = ""
    if not narrow and state.last_tel and state.last_tel.lufs_short then
        lufs_tag = string.format(" %.1fLUFS", state.last_tel.lufs_short)
    end
    local loc_prefix
    local lvl = cam.level or 0
    if lvl >= 1 then
        loc_prefix = narrow and string.format("L%d %s", lvl + 1, r_name) or string.format("CITADEL LVL %d - %s", lvl + 1, r_name)
    elseif cam.room and cam.room > 7 then
        loc_prefix = narrow and string.format("PAV %s", r_name) or string.format("PAVILION - %s", r_name)
    elseif is_out then
        local dist_m = math.floor(math.sqrt((cam.x or 0) * (cam.x or 0) + (cam.z or 0) * (cam.z or 0)) + 0.5)
        loc_prefix = narrow and string.format("OUT %dM", dist_m) or string.format("CITADEL GROUNDS (%dM)", dist_m)
    else
        loc_prefix = string.format("R%d %s", cam.room, r_name)
    end
    local nav_hint = (mode == "desktop") and (cam.mode == "focus" and "[ESC:WALK]" or ((is_out or lvl >= 1) and "[1-7:CITADEL]" or "[8:EXPLORE OUT]")) or ""
    local line = narrow
        and string.format("%s - %s - V:%d%s", loc_prefix, p_name, state.voices or 0, lp_tag)
        or  string.format("%s - %s - V:%d%s%s %s", loc_prefix, p_name, state.voices or 0, lp_tag, lufs_tag, nav_hint)
    gf.ui.text(tb[1] + 8, tb[2] + 8, narrow and 1.02 or 1.18, line, 0.52, 1.0, 0.84, 1.0)

    if hud.preset_prev_btn and hud.preset_open_btn and hud.preset_next_btn then
        local pb, ob, nb = hud.preset_prev_btn, hud.preset_open_btn, hud.preset_next_btn
        gf.ui.rect(pb[1], pb[2], pb[3], pb[4], 0.05, 0.16, 0.22, 0.90)
        gf.ui.text(pb[1] + 8, pb[2] + 9, 1.15, "-", 0.78, 1.0, 0.92, 1.0)
        gf.ui.rect(ob[1], ob[2], ob[3], ob[4],
                   Compass.browser_open and 0.18 or 0.07,
                   Compass.browser_open and 0.56 or 0.22,
                   Compass.browser_open and 0.48 or 0.30, 0.92)
        gf.ui.text(ob[1] + 6, ob[2] + 9, 1.05, "PATCHES", 0.94, 1.0, 0.92, 1.0)
        gf.ui.rect(nb[1], nb[2], nb[3], nb[4], 0.05, 0.16, 0.22, 0.90)
        gf.ui.text(nb[1] + 8, nb[2] + 9, 1.15, "+", 0.78, 1.0, 0.92, 1.0)
    end

    -- 2. 7-Room + 8:OUT Quick-Teleport Compass Nodes + Dynamic Expansion Room/Level Pills
    for r = 1, 8 do
        local b = hud.room_btns[r]
        local cur = (r == 8 and is_out and cam.room <= 7) or (r <= 7 and (not is_out) and lvl == 0 and cam.room == r)
        gf.ui.rect(b[1], b[2], b[3], b[4], cur and 0.16 or 0.04, cur and 0.52 or 0.12, cur and 0.42 or 0.16, 0.88)
        gf.ui.text(b[1] + 4, b[2] + 9, narrow and 0.92 or 1.12, ROOM_TAGS[r], cur and 1.0 or 0.68, 1.0, cur and 0.88 or 0.80, 1.0)
    end
    for _, eb in ipairs(hud.exp_btns) do
        local cur = (cam.room == eb.room_id)
        local is_up = (eb.level >= 1)
        gf.ui.rect(eb[1], eb[2], eb[3], eb[4],
                   cur and 0.28 or (is_up and 0.12 or 0.06),
                   cur and 0.62 or (is_up and 0.18 or 0.22),
                   cur and 0.84 or (is_up and 0.40 or 0.28), 0.90)
        gf.ui.text(eb[1] + 4, eb[2] + 6, 0.92, eb.tag, cur and 1.0 or 0.82, 0.98, 1.0, 1.0)
    end

    -- 3. Master Clock Tap/Nudge, WAV REC, Live Stereo/LUFS/GR Meter, Looper, Scale/Fold/Sustain & Drone
    if hud.tap_btn then
        local tb2 = hud.tap_btn
        local bpm = (gf.clock and gf.clock.get_bpm) and gf.clock.get_bpm() or 112.0
        local bp = (state.last_tel and state.last_tel.beat_phase) or 0.0
        local flash = (bp < 0.22)
        gf.ui.rect(tb2[1], tb2[2], tb2[3], tb2[4], flash and 0.16 or 0.06, flash and 0.56 or 0.22, flash and 0.48 or 0.26, 0.90)
        gf.ui.text(tb2[1] + 5, tb2[2] + 8, 0.92, string.format("%.0fBPM", bpm), 0.92, 1.0, 0.92, 1.0)
    end
    if hud.nudge_dn_btn then
        local nb = hud.nudge_dn_btn
        gf.ui.rect(nb[1], nb[2], nb[3], nb[4], 0.07, 0.16, 0.24, 0.90)
        gf.ui.text(nb[1] + 6, nb[2] + 8, 0.95, "N-", 0.80, 0.94, 1.0, 1.0)
    end
    if hud.nudge_up_btn then
        local nb = hud.nudge_up_btn
        gf.ui.rect(nb[1], nb[2], nb[3], nb[4], 0.07, 0.16, 0.24, 0.90)
        gf.ui.text(nb[1] + 6, nb[2] + 8, 0.95, "N+", 0.80, 0.94, 1.0, 1.0)
    end
    if hud.wav_rec_btn then
        local wb = hud.wav_rec_btn
        local rec_st = (gf.rec and gf.rec.status) and gf.rec.status() or {recording = false}
        local ron = rec_st.recording == true
        gf.ui.rect(wb[1], wb[2], wb[3], wb[4], ron and 0.84 or 0.22, ron and 0.16 or 0.08, ron and 0.16 or 0.14, 0.92)
        gf.ui.text(wb[1] + 5, wb[2] + 8, 0.94, ron and "WAV*" or "WREC", 1.0, 0.90, 0.88, 1.0)
    end
    if hud.meter_box then
        local mb = hud.meter_box
        local tel = state.last_tel or {}
        local corr = clamp(tel.stereo_corr or 1.0, -1.0, 1.0)
        local gr = math.min(0.0, tel.limiter_gr_db or 0.0)
        local lufs = tel.lufs_momentary or -70.0
        gf.ui.rect(mb[1], mb[2], mb[3], mb[4], 0.03, 0.08, 0.11, 0.88)
        -- Stereo correlation bar (-1..+1)
        local cx0 = mb[1] + 6
        local cw0 = 56
        gf.ui.rect(cx0, mb[2] + 18, cw0, 6, 0.08, 0.14, 0.18, 0.95)
        local cmid = cx0 + cw0 * 0.5
        local cfill = math.abs(corr) * (cw0 * 0.48)
        gf.ui.rect(corr >= 0 and cmid or (cmid - cfill), mb[2] + 18, cfill, 6,
                   corr >= 0 and 0.24 or 0.96, corr >= 0 and 0.94 or 0.34, corr >= 0 and 0.68 or 0.34, 0.95)
        -- Limiter GR bar
        local gx0 = mb[1] + 68
        local gw0 = 44
        gf.ui.rect(gx0, mb[2] + 18, gw0, 6, 0.10, 0.12, 0.16, 0.95)
        local gr_w = clamp((-gr) / 18.0, 0.0, 1.0) * gw0
        if gr_w > 0.5 then
            gf.ui.rect(gx0 + gw0 - gr_w, mb[2] + 18, gr_w, 6, 1.0, 0.58, 0.20, 0.95)
        end
        gf.ui.text(mb[1] + 6, mb[2] + 5, 0.88, string.format("COR:%+.1f GR:%.1f %.1fLUFS", corr, gr, lufs), 0.72, 0.98, 0.90, 1.0)
    end
    if hud.scale_btn then
        local sb = hud.scale_btn
        gf.ui.rect(sb[1], sb[2], sb[3], sb[4], 0.08, 0.22, 0.28, 0.90)
        gf.ui.text(sb[1] + 4, sb[2] + 8, 0.95, ScalesChords.scale_tag():sub(1, 10), 0.72, 1.0, 0.88, 1.0)
    end
    if hud.fold_btn then
        local fb = hud.fold_btn
        gf.ui.rect(fb[1], fb[2], fb[3], fb[4], ScalesChords.fold and 0.20 or 0.06, ScalesChords.fold and 0.56 or 0.16, 0.34, 0.90)
        gf.ui.text(fb[1] + 5, fb[2] + 7, 0.98, "FOLD", 0.92, 1.0, 0.88, 1.0)
    end
    if hud.sustain_btn then
        local sb = hud.sustain_btn
        local sus_on = (gf.synth.get_param("midi.sustain") or 0) >= 0.5
        gf.ui.rect(sb[1], sb[2], sb[3], sb[4], sus_on and 0.65 or 0.08, sus_on and 0.52 or 0.18, sus_on and 0.16 or 0.24, 0.90)
        gf.ui.text(sb[1] + 6, sb[2] + 8, 1.0, "SUS", 1.0, 0.96, 0.82, 1.0)
    end
    if hud.pads_toggle_btn then
        local pb = hud.pads_toggle_btn
        gf.ui.rect(pb[1], pb[2], pb[3], pb[4], Compass.touch_pads_open and 0.22 or 0.08, Compass.touch_pads_open and 0.54 or 0.18, 0.36, 0.90)
        gf.ui.text(pb[1] + 5, pb[2] + 6, 0.95, "PADS", 0.90, 1.0, 0.92, 1.0)
    end
    if hud.rec_btn then
        local rb = hud.rec_btn
        local is_rec = (lp_state == "recording" or lp_state == "rec_armed")
        gf.ui.rect(rb[1], rb[2], rb[3], rb[4], is_rec and 0.72 or 0.18, is_rec and 0.18 or 0.08, 0.12, 0.90)
        gf.ui.text(rb[1] + 6, rb[2] + 8, narrow and 1.0 or 1.15, is_rec and "REC*" or "REC", 1.0, 0.88, 0.84, 1.0)
    end
    if hud.loop_btn then
        local lb = hud.loop_btn
        local is_play = (lp_state == "playing")
        gf.ui.rect(lb[1], lb[2], lb[3], lb[4], is_play and 0.14 or 0.06, is_play and 0.62 or 0.22, is_play and 0.42 or 0.26, 0.90)
        gf.ui.text(lb[1] + 6, lb[2] + 8, narrow and 1.0 or 1.15, is_play and "STOP" or "LOOP", 0.92, 1.0, 0.92, 1.0)
    end
    if hud.clr_btn then
        local cb = hud.clr_btn
        gf.ui.rect(cb[1], cb[2], cb[3], cb[4], 0.10, 0.16, 0.22, 0.88)
        gf.ui.text(cb[1] + 7, cb[2] + 8, narrow and 1.0 or 1.15, "CLR", 0.85, 0.92, 1.0, 1.0)
    end
    if hud.oct_dn_btn then
        local od = hud.oct_dn_btn
        gf.ui.rect(od[1], od[2], od[3], od[4], 0.06, 0.18, 0.24, 0.88)
        gf.ui.text(od[1] + 5, od[2] + 7, 1.0, "OCT-", 0.78, 0.96, 1.0, 1.0)
    end
    if hud.oct_up_btn then
        local ou = hud.oct_up_btn
        gf.ui.rect(ou[1], ou[2], ou[3], ou[4], 0.06, 0.18, 0.24, 0.88)
        gf.ui.text(ou[1] + 5, ou[2] + 7, 1.0, "OCT+", 0.78, 0.96, 1.0, 1.0)
    end
    if hud.keys_toggle_btn then
        local kt = hud.keys_toggle_btn
        gf.ui.rect(kt[1], kt[2], kt[3], kt[4], Compass.keys_open and 0.12 or 0.06, Compass.keys_open and 0.36 or 0.16, 0.34, 0.88)
        gf.ui.text(kt[1] + 6, kt[2] + 8, narrow and 1.0 or 1.10, Compass.keys_open and "KEYS" or "KEYS+", 0.76, 1.0, 0.92, 1.0)
    end

    local db = hud.drone_btn
    local drone_on = (gf.synth.get_param("voice.drone_latch") or 0) >= 0.5
    gf.ui.rect(db[1], db[2], db[3], db[4], drone_on and 0.22 or 0.05, drone_on and 0.62 or 0.14, 0.35, 0.88)
    gf.ui.text(db[1] + 6, db[2] + 8, narrow and 1.0 or 1.15, drone_on and "DRONE:ON" or "DRONE", 0.95, 1.0, 0.9, 1.0)

    if hud.exit_focus_btn then
        local eb = hud.exit_focus_btn
        gf.ui.rect(eb[1], eb[2], eb[3], eb[4], 0.18, 0.45, 0.52, 0.92)
        gf.ui.text(eb[1] + 6, eb[2] + 8, narrow and 1.0 or 1.20, narrow and "< ROOM" or "< BACK TO ROOM", 1.0, 1.0, 0.85, 1.0)
    end

    -- 4. 8 One-Finger Cinematic Chord Pads & Momentary DJ Stage FX Strip
    for i, cp in ipairs(hud.chord_pads) do
        local info = ScalesChords.get_pad_info(i)
        local active = ScalesChords.active_pads[i] ~= nil
        gf.ui.rect(cp[1], cp[2], cp[3], cp[4], active and 0.24 or 0.06, active and 0.78 or 0.22, active and 0.62 or 0.28, 0.92)
        gf.ui.text(cp[1] + 5, cp[2] + 7, 0.95, info.label, active and 0.04 or 0.84, active and 0.12 or 1.0, active and 0.08 or 0.92, 1.0)
    end
    for _, dp in ipairs(hud.dj_pads) do
        local on = (gf.synth.get_param(dp.param) or 0) >= 0.5
        gf.ui.rect(dp[1], dp[2], dp[3], dp[4], on and 0.88 or 0.22, on and 0.26 or 0.10, on and 0.48 or 0.22, 0.92)
        gf.ui.text(dp[1] + 8, dp[2] + 7, 0.98, dp.label, 1.0, 0.94, 0.96, 1.0)
    end
    if hud.dj_filter_bar then
        local fb = hud.dj_filter_bar
        local djv = gf.synth.get_param("dj.filter") or 0.0
        gf.ui.rect(fb[1], fb[2], fb[3], fb[4], 0.05, 0.11, 0.15, 0.92)
        local mid = fb[1] + fb[3] * 0.5
        local fill_w = math.abs(djv) * (fb[3] * 0.48)
        if djv < -0.01 then
            gf.ui.rect(mid - fill_w, fb[2] + 2, fill_w, fb[4] - 4, 0.18, 0.78, 0.96, 0.85)
        elseif djv > 0.01 then
            gf.ui.rect(mid, fb[2] + 2, fill_w, fb[4] - 4, 0.98, 0.46, 0.62, 0.85)
        end
        gf.ui.rect(mid - 1, fb[2] + 1, 2, fb[4] - 2, 0.85, 1.0, 0.92, 0.9)
        gf.ui.text(fb[1] + 6, fb[2] + 7, 0.90, string.format("LP/HP %+.2f", djv), 0.88, 1.0, 0.96, 1.0)
    end
    if hud.world_speed_bar and hud.world_amp_bar then
        local w_spd, w_amp = PresetWorlds.get_motion()
        local rulers = {
            {bar = hud.world_speed_bar, val = w_spd, label = string.format("WLD SPD %.2f", w_spd), col = {0.22, 0.86, 0.72}},
            {bar = hud.world_amp_bar,   val = w_amp, label = string.format("WLD AMP %.2f", w_amp), col = {0.42, 0.74, 0.98}},
        }
        for _, rl in ipairs(rulers) do
            local b = rl.bar
            local norm = clamp(rl.val / 1.5, 0.0, 1.0)
            gf.ui.rect(b[1], b[2], b[3], b[4], 0.05, 0.11, 0.14, 0.92)
            -- Graduated ruler tick marks along bottom edge
            for ti = 1, 5 do
                local tx = b[1] + math.floor(b[3] * (ti / 6.0))
                gf.ui.rect(tx, b[2] + b[4] - 5, 1, 4, 0.45, 0.72, 0.68, 0.55)
            end
            local fw = math.floor(norm * (b[3] - 4))
            if fw > 0 then
                gf.ui.rect(b[1] + 2, b[2] + 2, fw, b[4] - 4, rl.col[1], rl.col[2], rl.col[3], 0.62)
            end
            local thumb_x = b[1] + 2 + fw
            gf.ui.rect(thumb_x - 1, b[2] + 1, 3, b[4] - 2, 0.90, 1.0, 0.95, 0.95)
            gf.ui.text(b[1] + 6, b[2] + 7, 0.88, rl.label, 0.90, 1.0, 0.96, 1.0)
        end
    end

    -- 5. Mobile Touch Walk/Look Pads
    if mode == "touch" and hud.walk_pad then
        local wp, lp = hud.walk_pad, hud.look_pad
        gf.ui.rect(wp[1], wp[2], wp[3], wp[4], 0.04, 0.18, 0.16, 0.50)
        gf.ui.text(wp[1] + 24, wp[2] + 46, 1.25, "WALK", 0.55, 1.0, 0.82, 0.85)
        gf.ui.rect(lp[1], lp[2], lp[3], lp[4], 0.04, 0.16, 0.22, 0.50)
        gf.ui.text(lp[1] + 24, lp[2] + 46, 1.25, "LOOK", 0.55, 0.9, 1.0, 0.85)
    end

    -- 6. Grand On-Screen Expressive Piano (Desktop 49-key / Mobile 25-key / Folded Scale)
    if hud.keyboard then
        render_chromatic_keyboard(hud.keyboard, state, narrow)
    end

    -- 7. In-Engine Visual Preset Vault Overlay (Realm Sidebar + Sound Roles + 16-Slot Paged Grid)
    if hud.browser_panel then
        local bp = hud.browser_panel
        local r = bp.rect
        local list = PresetBrowser.get_filtered()
        local total = #list
        local per_pg = bp.per_page or 16
        local max_pg = math.max(0, math.floor((math.max(1, total) - 1) / per_pg))
        if Compass.browser_page > max_pg then Compass.browser_page = max_pg end
        local base = Compass.browser_page * per_pg

        gf.ui.rect(r[1] - 2, r[2] - 2, r[3] + 4, r[4] + 4, 0.22, 0.84, 0.66, 0.92)
        gf.ui.rect(r[1], r[2], r[3], r[4], 0.02, 0.06, 0.09, 0.95)
        local hdr = string.format("PRESET VAULT (%d/%d) - PG %d/%d - %s",
                                  total, #PresetBrowser.presets, Compass.browser_page + 1, max_pg + 1,
                                  (state.preset_name or ""):sub(1, 24):upper())
        gf.ui.text(r[1] + 10, r[2] + 9, 1.05, hdr, 0.56, 1.0, 0.88, 1.0)

        local cb = bp.close_btn
        gf.ui.rect(cb[1], cb[2], cb[3], cb[4], 0.52, 0.14, 0.18, 0.92)
        gf.ui.text(cb[1] + 8, cb[2] + 6, 1.05, "X", 1.0, 0.92, 0.92, 1.0)

        for _, rb in ipairs(bp.realm_btns) do
            local is_cur = (rb.slug == "__favs__" and PresetBrowser.favorites_only)
                        or (rb.slug ~= "__favs__" and not PresetBrowser.favorites_only and PresetBrowser.active_realm == rb.slug)
            local is_cp = (rb.slug == "cyberpunk_megacity")
            gf.ui.rect(rb[1], rb[2], rb[3], rb[4],
                       is_cur and (is_cp and 0.62 or 0.16) or (is_cp and 0.24 or 0.05),
                       is_cur and (is_cp and 0.20 or 0.50) or (is_cp and 0.09 or 0.13),
                       is_cur and (is_cp and 0.52 or 0.44) or (is_cp and 0.24 or 0.18), 0.92)
            gf.ui.text(rb[1] + 5, rb[2] + 4, 0.88, rb.label, 0.90, 1.0, is_cp and 0.92 or 0.90, 1.0)
        end

        for _, rlb in ipairs(bp.role_btns) do
            local on = (PresetBrowser.active_role == rlb.key)
            gf.ui.rect(rlb[1], rlb[2], rlb[3], rlb[4],
                       on and 0.18 or 0.05, on and 0.52 or 0.13, on and 0.58 or 0.20, 0.92)
            gf.ui.text(rlb[1] + 4, rlb[2] + 5, 0.85, rlb.label, 0.88, 1.0, 0.96, 1.0)
        end

        for s, sb in ipairs(bp.slot_btns) do
            local entry = list[base + s]
            if entry then
                local act = (entry.name == state.preset_name)
                local fav = PresetBrowser.is_favorite(entry.path)
                gf.ui.rect(sb[1], sb[2], sb[3], sb[4],
                           act and 0.16 or 0.05, act and 0.50 or 0.12, act and 0.42 or 0.17, 0.94)
                local lbl = ((fav and "[F] " or "") .. entry.name):sub(1, 26):upper()
                gf.ui.text(sb[1] + 6, sb[2] + 6, 0.90, lbl,
                           act and 1.0 or (fav and 1.0 or 0.80),
                           act and 1.0 or (fav and 0.90 or 0.98),
                           act and 0.90 or (fav and 0.55 or 0.92), 1.0)
            else
                gf.ui.rect(sb[1], sb[2], sb[3], sb[4], 0.03, 0.07, 0.10, 0.45)
            end
        end

        local foot_btns = {
            {bp.prev_pg_btn, "- PREV",  {0.07, 0.20, 0.26}},
            {bp.next_pg_btn, "NEXT +",  {0.07, 0.20, 0.26}},
            {bp.random_btn,  "SURPRISE",{0.26, 0.18, 0.46}},
            {bp.chord_btn,   "CHORD",   {0.10, 0.34, 0.32}},
            {bp.star_btn,    "FAV+",    {0.42, 0.32, 0.10}},
        }
        for _, fb in ipairs(foot_btns) do
            local b, txt, c = fb[1], fb[2], fb[3]
            gf.ui.rect(b[1], b[2], b[3], b[4], c[1], c[2], c[3], 0.92)
            gf.ui.text(b[1] + 6, b[2] + 6, 0.90, txt, 0.94, 1.0, 0.94, 1.0)
        end
    end
end

function Compass.shift_octave(delta, mode)
    if mode == "touch" then
        Compass.touch_octave = math.max(1, math.min(5, Compass.touch_octave + delta))
    else
        Compass.desktop_octave = math.max(1, math.min(4, Compass.desktop_octave + delta))
    end
end

function Compass.handle_hud_pointer(ev, w, h, mode, state)
    local cam = gf.spatial.camera_state()
    local hud = Compass.compute_hud(w, h, mode, cam)
    local pid = ev.id or 0

    if ev.type == "pointer_wheel" and hud.browser_panel and point_in_rect(ev.x, ev.y, hud.browser_panel.rect) then
        local list = PresetBrowser.get_filtered()
        local per_pg = hud.browser_panel.per_page or 16
        local max_pg = math.max(0, math.floor((math.max(1, #list) - 1) / per_pg))
        local dir = (ev.extra and ev.extra > 0) and -1 or 1
        Compass.browser_page = (Compass.browser_page + dir) % (max_pg + 1)
        return true
    end

    if ev.type == "pointer_down" then
        if hud.browser_panel and point_in_rect(ev.x, ev.y, hud.browser_panel.rect) then
            local bp = hud.browser_panel
            if point_in_rect(ev.x, ev.y, bp.close_btn) then
                Compass.browser_open = false
                return true
            end
            for _, rb in ipairs(bp.realm_btns) do
                if point_in_rect(ev.x, ev.y, rb) then
                    if rb.slug == "__favs__" then
                        PresetBrowser.set_realm("")
                        PresetBrowser.set_favorites_only(true)
                    else
                        PresetBrowser.set_favorites_only(false)
                        PresetBrowser.set_realm(rb.slug)
                    end
                    Compass.browser_page = 0
                    return true
                end
            end
            for _, rlb in ipairs(bp.role_btns) do
                if point_in_rect(ev.x, ev.y, rlb) then
                    PresetBrowser.set_role(rlb.key)
                    Compass.browser_page = 0
                    return true
                end
            end
            local list = PresetBrowser.get_filtered()
            local per_pg = bp.per_page or 16
            local max_pg = math.max(0, math.floor((math.max(1, #list) - 1) / per_pg))
            if point_in_rect(ev.x, ev.y, bp.prev_pg_btn) then
                Compass.browser_page = (Compass.browser_page - 1) % (max_pg + 1)
                return true
            end
            if point_in_rect(ev.x, ev.y, bp.next_pg_btn) then
                Compass.browser_page = (Compass.browser_page + 1) % (max_pg + 1)
                return true
            end
            if point_in_rect(ev.x, ev.y, bp.random_btn) and state.pro_action then
                state.pro_action("browser:random")
                return true
            end
            if point_in_rect(ev.x, ev.y, bp.chord_btn) and state.pro_action then
                state.pro_action("vault:audition")
                return true
            end
            if point_in_rect(ev.x, ev.y, bp.star_btn) and state.pro_action then
                state.pro_action("vault:fav_toggle")
                return true
            end
            local base = Compass.browser_page * per_pg
            for s, sb in ipairs(bp.slot_btns) do
                if point_in_rect(ev.x, ev.y, sb) then
                    local entry = list[base + s]
                    if entry and gf_on_preset_path then
                        gf_on_preset_path(entry.path)
                    end
                    return true
                end
            end
            return true
        end

        if point_in_rect(ev.x, ev.y, hud.preset_prev_btn) and state.pro_action then
            state.pro_action("browser:step:-1")
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.preset_open_btn) then
            Compass.browser_open = not Compass.browser_open
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.preset_next_btn) and state.pro_action then
            state.pro_action("browser:step:1")
            return true
        end

        for r = 1, 8 do
            if point_in_rect(ev.x, ev.y, hud.room_btns[r]) then
                if r == 8 then gf.spatial.teleport_outside() else gf.spatial.teleport_room(r) end
                return true
            end
        end
        for _, eb in ipairs(hud.exp_btns) do
            if point_in_rect(ev.x, ev.y, eb) then
                gf.spatial.teleport_room(eb.room_id)
                return true
            end
        end
        if point_in_rect(ev.x, ev.y, hud.exit_focus_btn) then
            gf.spatial.exit_focus()
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.tap_btn) and state.pro_action then
            state.pro_action("clock:tap")
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.nudge_dn_btn) and state.pro_action then
            state.pro_action("clock:nudge_dn")
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.nudge_up_btn) and state.pro_action then
            state.pro_action("clock:nudge_up")
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.wav_rec_btn) and state.pro_action then
            state.pro_action("rec:toggle")
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.scale_btn) then
            ScalesChords.step_scale(1)
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.fold_btn) then
            ScalesChords.toggle_fold()
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.sustain_btn) then
            local cur = (gf.synth.get_param("midi.sustain") or 0) >= 0.5
            gf.synth.set_sustain(not cur)
            gf.spatial.sync_widgets()
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.pads_toggle_btn) then
            Compass.touch_pads_open = not Compass.touch_pads_open
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.rec_btn) and state.looper_action then
            state.looper_action("record")
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.loop_btn) and state.looper_action then
            state.looper_action("play_toggle")
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.clr_btn) and state.looper_action then
            state.looper_action("clear")
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.oct_dn_btn) then
            Compass.shift_octave(-1, mode)
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.oct_up_btn) then
            Compass.shift_octave(1, mode)
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.drone_btn) then
            local cur = (gf.synth.get_param("voice.drone_latch") or 0) >= 0.5
            gf.synth.set_param("voice.drone_latch", cur and 0.0 or 1.0)
            if cur then gf.synth.all_notes_off() end
            gf.spatial.sync_widgets()
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.keys_toggle_btn) then
            Compass.keys_open = not Compass.keys_open
            return true
        end
        for i, cp in ipairs(hud.chord_pads) do
            if point_in_rect(ev.x, ev.y, cp) then
                local vel = Compass.velocity_from_key_y(ev.y, cp[2], cp[4])
                Compass.active_touches[pid] = {role = "chord", pad_idx = i}
                ScalesChords.pad_down(i, vel, state.note_on)
                return true
            end
        end
        for _, dp in ipairs(hud.dj_pads) do
            if point_in_rect(ev.x, ev.y, dp) then
                Compass.active_touches[pid] = {role = "dj_pad", param = dp.param}
                gf.synth.set_param(dp.param, 1.0)
                gf.spatial.sync_widgets()
                return true
            end
        end
        if point_in_rect(ev.x, ev.y, hud.dj_filter_bar) then
            local fb = hud.dj_filter_bar
            local norm = clamp(((ev.x - fb[1]) / math.max(1.0, fb[3])) * 2.0 - 1.0, -1.0, 1.0)
            if math.abs(norm) < 0.07 then norm = 0.0 end
            Compass.active_touches[pid] = {role = "dj_filter", bar = fb}
            gf.synth.set_param("dj.filter", norm)
            gf.spatial.sync_widgets()
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.world_speed_bar) then
            local b = hud.world_speed_bar
            local val = clamp(((ev.x - b[1]) / math.max(1.0, b[3])) * 1.5, 0.0, 1.5)
            Compass.active_touches[pid] = {role = "world_speed", bar = b}
            PresetWorlds.set_motion(val, nil)
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.world_amp_bar) then
            local b = hud.world_amp_bar
            local val = clamp(((ev.x - b[1]) / math.max(1.0, b[3])) * 1.5, 0.0, 1.5)
            Compass.active_touches[pid] = {role = "world_amp", bar = b}
            PresetWorlds.set_motion(nil, val)
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.keyboard) then
            local hit = Compass.key_hit_at(hud.keyboard, ev.x, ev.y)
            if hit then
                local vel = Compass.velocity_from_key_y(ev.y, hit.y, hit.h)
                Compass.active_touches[pid] = {
                    role = "key", note = hit.note, start_y = ev.y, key_h = hit.h, vel = vel,
                }
                if state.note_aftertouch then state.note_aftertouch[hit.note] = 0.0 end
                state.note_on(hit.note, vel)
            end
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.walk_pad) then
            Compass.active_touches[pid] = {role = "walk", start_x = ev.x, start_y = ev.y, dx = 0, dy = 0}
            return true
        end
        if point_in_rect(ev.x, ev.y, hud.look_pad) then
            Compass.active_touches[pid] = {role = "look", last_x = ev.x, last_y = ev.y}
            return true
        end
        return false
    end

    local tr = Compass.active_touches[pid]
    if not tr then return false end

    if ev.type == "pointer_move" then
        if tr.role == "key" and hud.keyboard then
            local hit = Compass.key_hit_at(hud.keyboard, ev.x, ev.y)
            local nn = hit and hit.note or nil
            if nn and nn ~= tr.note then
                if state.note_aftertouch then state.note_aftertouch[tr.note] = nil end
                gf.synth.set_note_aftertouch(tr.note, 0.0)
                state.note_off(tr.note)
                tr.note = nn
                tr.start_y = ev.y
                tr.key_h = hit.h
                state.note_on(nn, tr.vel or 0.85)
            end
            -- Vertical drag on held piano key drives continuous aftertouch expression!
            local at = clamp((tr.start_y - ev.y) / math.max(28.0, (tr.key_h or 100) * 0.60), 0.0, 1.0)
            if state.note_aftertouch then state.note_aftertouch[tr.note] = at end
            gf.synth.set_note_aftertouch(tr.note, at)
        elseif tr.role == "dj_filter" and tr.bar then
            local fb = tr.bar
            local norm = clamp(((ev.x - fb[1]) / math.max(1.0, fb[3])) * 2.0 - 1.0, -1.0, 1.0)
            if math.abs(norm) < 0.06 then norm = 0.0 end
            gf.synth.set_param("dj.filter", norm)
            gf.spatial.sync_widgets()
        elseif tr.role == "world_speed" and tr.bar then
            local b = tr.bar
            local val = clamp(((ev.x - b[1]) / math.max(1.0, b[3])) * 1.5, 0.0, 1.5)
            PresetWorlds.set_motion(val, nil)
        elseif tr.role == "world_amp" and tr.bar then
            local b = tr.bar
            local val = clamp(((ev.x - b[1]) / math.max(1.0, b[3])) * 1.5, 0.0, 1.5)
            PresetWorlds.set_motion(nil, val)
        elseif tr.role == "walk" then
            tr.dx = math.max(-1.0, math.min(1.0, (ev.x - tr.start_x) / 42.0))
            tr.dy = math.max(-1.0, math.min(1.0, (tr.start_y - ev.y) / 42.0))
        elseif tr.role == "look" then
            local raw_dx = math.max(-36.0, math.min(36.0, ev.x - tr.last_x))
            local raw_dy = math.max(-36.0, math.min(36.0, ev.y - tr.last_y))
            tr.last_x, tr.last_y = ev.x, ev.y
            gf.spatial.look(raw_dx * 0.0036, -raw_dy * 0.0030)
        end
        return true
    elseif ev.type == "pointer_up" then
        if tr.role == "key" and tr.note then
            if state.note_aftertouch then state.note_aftertouch[tr.note] = nil end
            gf.synth.set_note_aftertouch(tr.note, 0.0)
            state.note_off(tr.note)
        elseif tr.role == "chord" and tr.pad_idx then
            ScalesChords.pad_up(tr.pad_idx, state.note_off)
        elseif tr.role == "dj_pad" and tr.param then
            gf.synth.set_param(tr.param, 0.0)
            gf.spatial.sync_widgets()
        end
        Compass.active_touches[pid] = nil
        return true
    end
    return false
end

function Compass.step_touch_walk(dt)
    for _, tr in pairs(Compass.active_touches) do
        if tr.role == "walk" and (math.abs(tr.dx or 0) > 0.05 or math.abs(tr.dy or 0) > 0.05) then
            gf.spatial.walk(tr.dy, tr.dx, dt)
        end
    end
end

return Compass
