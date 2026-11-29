-- Green Fairy Pro: Right-Click MIDI Learn CC Mapping Engine

local MidiLearn = {
    armed = nil,     -- {param=..., min=..., max=..., label=..., wid=...}
    mappings = {},   -- cc (0..127) -> {param=..., min=..., max=..., label=..., wid=...}
}

local function clamp01(v)
    if v < 0.0 then return 0.0 end
    if v > 1.0 then return 1.0 end
    return v
end

function MidiLearn.arm(param, min_v, max_v, label, wid)
    if not param or param == "" then return false end
    MidiLearn.armed = {
        param = param,
        min = min_v or 0.0,
        max = max_v or 1.0,
        label = (label and label ~= "") and label or param,
        wid = wid or -1,
    }
    if gf and gf.spatial and gf.spatial.set_tooltip then
        gf.spatial.set_tooltip(true, "MIDI LEARN: MOVE CC FOR " .. MidiLearn.armed.label, MidiLearn.armed.wid)
    end
    return true
end

function MidiLearn.cancel()
    MidiLearn.armed = nil
    if gf and gf.spatial and gf.spatial.set_tooltip then
        gf.spatial.set_tooltip(false)
    end
end

function MidiLearn.on_cc(cc, norm_val)
    local c = math.floor(cc or -1)
    if c < 0 or c > 127 then return false end
    local n = clamp01(norm_val or 0.0)
    if MidiLearn.armed then
        MidiLearn.mappings[c] = MidiLearn.armed
        local lbl = MidiLearn.armed.label
        local wid = MidiLearn.armed.wid
        MidiLearn.armed = nil
        if gf and gf.spatial and gf.spatial.set_tooltip then
            gf.spatial.set_tooltip(true, string.format("MAPPED CC%d -> %s", c, lbl), wid)
        end
    end
    local m = MidiLearn.mappings[c]
    if not m then return false end
    local real_v = m.min + n * (m.max - m.min)
    gf.synth.set_param(m.param, real_v)
    gf.spatial.sync_widgets()
    return true
end

function MidiLearn.unmap_cc(cc)
    local c = math.floor(cc or -1)
    if MidiLearn.mappings[c] then
        MidiLearn.mappings[c] = nil
        return true
    end
    return false
end

function MidiLearn.clear_all()
    MidiLearn.armed = nil
    MidiLearn.mappings = {}
end

function MidiLearn.count()
    local n = 0
    for _ in pairs(MidiLearn.mappings) do n = n + 1 end
    return n
end

function MidiLearn.status()
    return {
        armed = MidiLearn.armed and MidiLearn.armed.param or "",
        count = MidiLearn.count(),
    }
end

return MidiLearn
