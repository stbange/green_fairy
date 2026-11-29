-- Green Fairy Pro: Bar-Quantized 4-Lane Phrase Looper (Mute/Solo/Undo Last Overdub) & 108-Melody Hans Zimmer Score Engine

local Looper = {}
Looper.__index = Looper

local NUM_LANES = 4

local SUITE_ORDER = {
    {slug = "organ_cathedrals",    title = "ORGAN CATHEDRALS"},
    {slug = "desert_prophecies",   title = "DESERT PROPHECIES"},
    {slug = "neon_dystopia",       title = "NEON DYSTOPIA"},
    {slug = "dream_architectures", title = "DREAM ARCHITECTURES"},
    {slug = "elegiac_hymns",       title = "ELEGIAC HYMNS"},
    {slug = "deep_cosmos",         title = "DEEP COSMOS"},
}

local function clamp(v, lo, hi)
    if v < lo then return lo end
    if v > hi then return hi end
    return v
end

local function make_lane(idx)
    return {
        id = idx,
        name = "Lane " .. idx,
        events = {},       -- {{beat, dur, note, vel, take_id}, ...}
        loop_beats = 16.0,
        playhead = 0.0,
        muted = false,
        solo = false,
        take_seq = 0,
        take_history = {}, -- ordered list of overdub take IDs for Undo Last Overdub
        overdub_take = nil,
    }
end

function Looper.new()
    local lanes = {}
    for i = 1, NUM_LANES do lanes[i] = make_lane(i) end
    local self = setmetatable({
        suites = SUITE_ORDER,
        catalog = {},
        by_suite = {},
        active_idx = 1,
        active_suite_idx = 1,
        state = "stopped", -- "stopped" | "rec_armed" | "recording" | "playing"
        overdub = false,
        quantize_bars = true,
        melody_name = "None",
        recommended_patch = nil,
        bpm = 54.0,
        speed = 1.0,
        transpose = 0,
        vel_scale = 1.0,
        lanes = lanes,
        active_lane = 1,
        loop_beats = 16.0,
        playhead = 0.0,
        events = lanes[1].events,
        rec_elapsed = 0.0,
        rec_open = {},   -- note -> {t_sec = ..., beat = ..., vel = ...}
        rec_raw = {},    -- {{t_sec = ..., dur_sec = ..., note = ..., vel = ...}, ...}
        sounding = {},   -- {{played_note = ..., rem_beats = ..., lane = ...}, ...}
        live_held = {},  -- note -> true
    }, Looper)
    self:load_catalog()
    self:sync_status()
    return self
end

function Looper:lane(idx)
    local i = clamp(math.floor(idx or self.active_lane), 1, NUM_LANES)
    return self.lanes[i], i
end

function Looper:sync_active_fields()
    local ln = self.lanes[self.active_lane]
    self.events = ln.events
    self.loop_beats = ln.loop_beats
    self.playhead = ln.playhead
end

function Looper:total_events()
    local n = 0
    for i = 1, NUM_LANES do n = n + #self.lanes[i].events end
    return n
end

function Looper:has_any_solo()
    for i = 1, NUM_LANES do
        if self.lanes[i].solo then return true end
    end
    return false
end

function Looper:is_lane_audible(idx)
    local ln = self.lanes[idx]
    if not ln or ln.muted then return false end
    if self:has_any_solo() then return ln.solo end
    return true
end

function Looper:sync_status()
    self:sync_active_fields()
    if gf and gf.ui and gf.ui.set_looper_status then
        gf.ui.set_looper_status(self.state, self.melody_name, self:total_events())
    end
end

function Looper:load_catalog()
    self.catalog = {}
    self.by_suite = {}
    for _, s in ipairs(self.suites) do
        self.by_suite[s.slug] = {}
    end

    local raw = gf.assets.read_text("melodies/catalog.json")
    if raw then
        for obj in raw:gmatch("%{(.-)%}") do
            local path  = obj:match('"path"%s*:%s*"([^"]+)"')
            local name  = obj:match('"name"%s*:%s*"([^"]+)"')
            local suite = obj:match('"suite"%s*:%s*"([^"]+)"')
            local patch = obj:match('"recommendedPatch"%s*:%s*"([^"]+)"')
            if path and name and suite then
                local entry = {path = path, name = name, suite = suite, recommended_patch = patch}
                self.catalog[#self.catalog + 1] = entry
                if not self.by_suite[suite] then self.by_suite[suite] = {} end
                local sl = self.by_suite[suite]
                sl[#sl + 1] = entry
            end
        end
    end
end

function Looper:is_note_still_sounding(played_note, ignore_idx)
    if self.live_held[played_note] then return true end
    for i, s in ipairs(self.sounding) do
        if i ~= ignore_idx and s.played_note == played_note and s.rem_beats > 0.0 then
            return true
        end
    end
    return false
end

function Looper:release_lane_sounding(lane_idx, visual_cb)
    for i = #self.sounding, 1, -1 do
        local s = self.sounding[i]
        if not lane_idx or s.lane == lane_idx then
            local n = s.played_note
            table.remove(self.sounding, i)
            if not self:is_note_still_sounding(n, 0) then
                gf.synth.note_off(n)
                if visual_cb then visual_cb(n, false) end
            end
        end
    end
end

function Looper:release_all_sounding(visual_cb)
    self:release_lane_sounding(nil, visual_cb)
end

function Looper:select_lane(idx)
    local _, i = self:lane(idx)
    self.lanes[self.active_lane].overdub_take = nil
    self.active_lane = i
    self:sync_status()
    return i
end

function Looper:set_overdub(on)
    self.overdub = on and true or false
    if not self.overdub then
        self.lanes[self.active_lane].overdub_take = nil
    end
    return self.overdub
end

function Looper:toggle_mute(idx, visual_cb)
    local ln, i = self:lane(idx)
    ln.muted = not ln.muted
    if not self:is_lane_audible(i) then
        self:release_lane_sounding(i, visual_cb)
    end
    return ln.muted
end

function Looper:toggle_solo(idx, visual_cb)
    local ln = self:lane(idx)
    ln.solo = not ln.solo
    for i = 1, NUM_LANES do
        if not self:is_lane_audible(i) then
            self:release_lane_sounding(i, visual_cb)
        end
    end
    return ln.solo
end

function Looper:toggle_quantize()
    self.quantize_bars = not self.quantize_bars
    return self.quantize_bars
end

function Looper:undo_overdub(idx, visual_cb)
    local ln, i = self:lane(idx)
    if #ln.take_history == 0 then return false end
    local last_take = table.remove(ln.take_history)
    ln.overdub_take = nil
    for ei = #ln.events, 1, -1 do
        if ln.events[ei][5] == last_take then
            table.remove(ln.events, ei)
        end
    end
    self:release_lane_sounding(i, visual_cb)
    self:sync_status()
    return true
end

function Looper:stop(visual_cb)
    if self.state == "recording" then
        return self:finish_recording(visual_cb)
    end
    self:release_all_sounding(visual_cb)
    self.rec_open = {}
    self.state = "stopped"
    for i = 1, NUM_LANES do
        self.lanes[i].playhead = 0.0
        self.lanes[i].overdub_take = nil
    end
    self:sync_status()
    return true
end

function Looper:play(visual_cb)
    if self.state == "recording" then
        return self:finish_recording(visual_cb)
    end
    if self:total_events() == 0 and #self.catalog > 0 then
        return self:select_index(self.active_idx, true, visual_cb)
    end
    if self:total_events() == 0 then return false end
    self:release_all_sounding(visual_cb)
    for i = 1, NUM_LANES do self.lanes[i].playhead = 0.0 end
    self.state = "playing"
    self:sync_status()
    return true
end

function Looper:play_toggle(visual_cb)
    if self.state == "playing" then
        return self:stop(visual_cb)
    elseif self.state == "recording" then
        return self:finish_recording(visual_cb)
    elseif self.state == "rec_armed" then
        self.state = "stopped"
        self:sync_status()
        return true
    end
    return self:play(visual_cb)
end

function Looper:clear_lane(idx, visual_cb)
    local ln, i = self:lane(idx)
    self:release_lane_sounding(i, visual_cb)
    ln.events = {}
    ln.playhead = 0.0
    ln.take_seq = 0
    ln.take_history = {}
    ln.overdub_take = nil
    if i == self.active_lane then
        self.rec_raw = {}
        self.rec_open = {}
        self.rec_elapsed = 0.0
        self.melody_name = "Empty Loop"
        self.recommended_patch = nil
    end
    if self:total_events() == 0 then
        self.state = "stopped"
    end
    self:sync_status()
    return true
end

function Looper:clear(visual_cb)
    return self:clear_lane(self.active_lane, visual_cb)
end

function Looper:record_toggle(visual_cb)
    if self.state == "recording" then
        return self:finish_recording(visual_cb)
    elseif self.state == "rec_armed" then
        self.state = "stopped"
        self:sync_status()
        return true
    end
    local ln, i = self:lane(self.active_lane)
    self:release_lane_sounding(i, visual_cb)
    ln.events = {}
    ln.playhead = 0.0
    ln.take_seq = 0
    ln.take_history = {}
    ln.overdub_take = nil
    self.rec_raw = {}
    self.rec_open = {}
    self.rec_elapsed = 0.0
    self.melody_name = "Recorded Lane " .. i
    self.recommended_patch = nil
    self.state = "rec_armed"
    self:sync_status()
    return true
end

function Looper:finish_recording(visual_cb)
    for note, o in pairs(self.rec_open) do
        if o.t_sec ~= nil then
            self.rec_raw[#self.rec_raw + 1] = {
                t_sec = o.t_sec,
                dur_sec = math.max(0.15, self.rec_elapsed - o.t_sec),
                note = note,
                vel = o.vel,
            }
        end
    end
    self.rec_open = {}

    if #self.rec_raw == 0 then
        self.state = (self:total_events() > 0) and "playing" or "stopped"
        self:sync_status()
        return false
    end

    local master_bpm = (gf and gf.clock and gf.clock.get_bpm) and gf.clock.get_bpm() or self.bpm
    self.bpm = master_bpm
    local eff_bpm = math.max(30.0, self.bpm * self.speed)
    local bps = eff_bpm / 60.0
    local span_sec = math.max(0.5, self.rec_elapsed)
    for _, r in ipairs(self.rec_raw) do
        local end_s = r.t_sec + r.dur_sec
        if end_s > span_sec then span_sec = end_s end
    end

    local ln, i = self:lane(self.active_lane)
    local raw_beats = span_sec * bps
    if self.quantize_bars then
        local bars = math.max(1, math.floor((raw_beats + 2.8) / 4.0))
        ln.loop_beats = bars * 4.0
    else
        ln.loop_beats = math.max(2.0, math.floor(raw_beats * 2.0 + 0.85) * 0.5)
    end

    ln.events = {}
    ln.take_seq = 0
    ln.take_history = {}
    ln.overdub_take = nil
    for idx, r in ipairs(self.rec_raw) do
        local bt = clamp(r.t_sec * bps, 0.0, ln.loop_beats - 0.05)
        local du = math.max(0.15, math.min(ln.loop_beats - 0.05, r.dur_sec * bps))
        ln.events[idx] = {bt, du, r.note, r.vel, 0}
    end
    table.sort(ln.events, function(a, b) return a[1] < b[1] end)

    self:release_all_sounding(visual_cb)
    for li = 1, NUM_LANES do self.lanes[li].playhead = 0.0 end
    self.state = "playing"
    self.melody_name = "Recorded Lane " .. i
    self:sync_status()
    return true
end

function Looper:on_live_note_on(note, vel)
    local v = clamp(vel or 0.85, 0.1, 1.0)
    self.live_held[note] = true
    if self.state == "rec_armed" then
        self.state = "recording"
        self.rec_elapsed = 0.0
        self.rec_open[note] = {t_sec = 0.0, vel = v}
        self:sync_status()
    elseif self.state == "recording" then
        self.rec_open[note] = {t_sec = self.rec_elapsed, vel = v}
    elseif self.state == "playing" and self.overdub then
        local ln = self.lanes[self.active_lane]
        self.rec_open[note] = {beat = ln.playhead, vel = v}
    end
end

function Looper:on_live_note_off(note)
    self.live_held[note] = nil
    local o = self.rec_open[note]
    if not o then return end
    self.rec_open[note] = nil

    if self.state == "recording" and o.t_sec ~= nil then
        self.rec_raw[#self.rec_raw + 1] = {
            t_sec = o.t_sec,
            dur_sec = math.max(0.14, self.rec_elapsed - o.t_sec),
            note = note,
            vel = o.vel,
        }
    elseif self.state == "playing" and self.overdub and o.beat ~= nil then
        local ln = self.lanes[self.active_lane]
        if not ln.overdub_take then
            ln.take_seq = ln.take_seq + 1
            ln.overdub_take = ln.take_seq
            ln.take_history[#ln.take_history + 1] = ln.overdub_take
        end
        local d = ln.playhead - o.beat
        if d <= 0.02 then d = d + ln.loop_beats end
        ln.events[#ln.events + 1] = {
            clamp(o.beat, 0.0, ln.loop_beats - 0.02),
            clamp(d, 0.16, ln.loop_beats - 0.05),
            note,
            o.vel,
            ln.overdub_take,
        }
        table.sort(ln.events, function(a, b) return a[1] < b[1] end)
        self:sync_status()
    end
end

function Looper:load_melody_file(rel_path, auto_play, visual_cb)
    if not rel_path or rel_path == "" then return false end
    local ok, tbl = pcall(gf.assets.dofile, rel_path)
    if not ok or type(tbl) ~= "table" or type(tbl.events) ~= "table" or #tbl.events == 0 then
        return false
    end

    local ln, li = self:lane(self.active_lane)
    self:release_lane_sounding(li, visual_cb)
    self.rec_open = {}
    self.rec_raw = {}
    ln.events = {}
    ln.take_seq = 0
    ln.take_history = {}
    ln.overdub_take = nil
    for i, ev in ipairs(tbl.events) do
        ln.events[i] = {
            tonumber(ev[1]) or 0.0,
            math.max(0.12, tonumber(ev[2]) or 1.0),
            math.floor(tonumber(ev[3]) or 60),
            clamp(tonumber(ev[4]) or 0.75, 0.1, 1.0),
            0,
        }
    end
    table.sort(ln.events, function(a, b) return a[1] < b[1] end)

    self.bpm = clamp(tonumber(tbl.bpm) or 54.0, 30.0, 240.0)
    if auto_play ~= false and gf and gf.clock and gf.clock.set_bpm then
        gf.clock.set_bpm(self.bpm)
    end
    ln.loop_beats = math.max(2.0, tonumber(tbl.beats) or 16.0)
    ln.playhead = 0.0
    self.melody_name = tbl.name or rel_path
    self.recommended_patch = tbl.recommended_patch

    for idx, it in ipairs(self.catalog) do
        if it.path == rel_path then
            self.active_idx = idx
            for si, s in ipairs(self.suites) do
                if s.slug == it.suite then self.active_suite_idx = si; break end
            end
            break
        end
    end

    self.state = (auto_play ~= false) and "playing" or "stopped"
    self:sync_status()
    return true
end

function Looper:select_index(idx, auto_play, visual_cb)
    if #self.catalog == 0 then return false end
    local n = #self.catalog
    local wrapped = ((idx - 1) % n) + 1
    for attempt = 0, n - 1 do
        local cand = ((wrapped - 1 + attempt) % n) + 1
        local entry = self.catalog[cand]
        if entry and self:load_melody_file(entry.path, auto_play, visual_cb) then
            return true
        end
    end
    return false
end

function Looper:step_melody(delta, visual_cb)
    return self:select_index(self.active_idx + (delta or 1), true, visual_cb)
end

function Looper:step_suite(delta, visual_cb)
    local ns = #self.suites
    if ns == 0 then return false end
    self.active_suite_idx = ((self.active_suite_idx - 1 + (delta or 1)) % ns) + 1
    local target_slug = self.suites[self.active_suite_idx].slug
    for i, it in ipairs(self.catalog) do
        if it.suite == target_slug then
            return self:select_index(i, true, visual_cb)
        end
    end
    return false
end

function Looper:trigger_window(lane_idx, lo, hi, visual_cb)
    if not self:is_lane_audible(lane_idx) then return end
    local ln = self.lanes[lane_idx]
    for _, ev in ipairs(ln.events) do
        local bt = ev[1]
        if bt >= lo and bt < hi then
            local played = clamp(math.floor(ev[3] + self.transpose + 0.5), 24, 96)
            local vel = clamp(ev[4] * self.vel_scale, 0.10, 1.0)
            gf.synth.note_on(played, vel)
            if visual_cb then visual_cb(played, true) end
            self.sounding[#self.sounding + 1] = {
                played_note = played,
                rem_beats = math.max(0.12, ev[2]),
                lane = lane_idx,
            }
        end
    end
end

function Looper:update(dt, visual_cb)
    if dt <= 0 then return end
    if self.state == "recording" then
        self.rec_elapsed = self.rec_elapsed + dt
        if self.rec_elapsed >= 64.0 then
            self:finish_recording(visual_cb)
        end
        return
    end

    if self.state ~= "playing" or self:total_events() == 0 then return end

    if gf and gf.clock and gf.clock.get_bpm then
        self.bpm = gf.clock.get_bpm()
    end
    local eff_bpm = math.max(24.0, self.bpm * self.speed)
    local d_beats_raw = dt * (eff_bpm / 60.0)

    for i = #self.sounding, 1, -1 do
        local s = self.sounding[i]
        s.rem_beats = s.rem_beats - d_beats_raw
        if s.rem_beats <= 0.0 then
            local n = s.played_note
            table.remove(self.sounding, i)
            if not self:is_note_still_sounding(n, 0) then
                gf.synth.note_off(n)
                if visual_cb then visual_cb(n, false) end
            end
        end
    end

    for li = 1, NUM_LANES do
        local ln = self.lanes[li]
        if #ln.events > 0 then
            local d_beats = math.min(d_beats_raw, ln.loop_beats * 0.5)
            local b0 = ln.playhead
            local b1 = b0 + d_beats
            if b1 < ln.loop_beats then
                self:trigger_window(li, b0, b1, visual_cb)
                ln.playhead = b1
            else
                self:trigger_window(li, b0, ln.loop_beats, visual_cb)
                local wrapped = b1 % ln.loop_beats
                self:trigger_window(li, 0.0, wrapped, visual_cb)
                ln.playhead = wrapped
            end
        end
    end
    self:sync_active_fields()
end

function Looper:build_curve(num_pts)
    local n = num_pts or 40
    local ys = {}
    local ln = self.lanes[self.active_lane]
    local lb = math.max(1.0, ln.loop_beats)
    local ph_bin = (self.state == "playing") and (math.floor((ln.playhead / lb) * (n - 1)) + 1) or -1

    for i = 1, n do
        local b_lo = ((i - 1) / n) * lb
        local b_hi = (i / n) * lb
        local top_n = nil
        for _, ev in ipairs(ln.events) do
            local e0, e1 = ev[1], ev[1] + ev[2]
            if e0 < b_hi and e1 > b_lo then
                if not top_n or ev[3] > top_n then top_n = ev[3] end
            end
        end
        local v = top_n and clamp((top_n - 32.0) / 56.0, 0.08, 0.92) or 0.04
        if i == ph_bin then v = math.min(1.0, v + 0.22) end
        ys[i] = v
    end
    return ys
end

return Looper
