-- Green Fairy Pro: Musical Scale Highlight/Fold Engine & 8 One-Finger Cinematic Chord Pads

local ScalesChords = {
    roots = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"},
    scales = {
        {name = "CHROMATIC",  intervals = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}},
        {name = "NAT MINOR",  intervals = {0, 2, 3, 5, 7, 8, 10}},
        {name = "DORIAN",     intervals = {0, 2, 3, 5, 7, 9, 10}},
        {name = "PHRYGIAN",   intervals = {0, 1, 3, 5, 7, 8, 10}},
        {name = "LYDIAN",     intervals = {0, 2, 4, 6, 7, 9, 11}},
        {name = "MAJOR",      intervals = {0, 2, 4, 5, 7, 9, 11}},
        {name = "HARM MINOR", intervals = {0, 2, 3, 5, 7, 8, 11}},
        {name = "PENT MINOR", intervals = {0, 3, 5, 7, 10}},
        {name = "HIRAJOSHI",  intervals = {0, 2, 3, 7, 8}},
    },
    root = 2,          -- D (Hans Zimmer cinematic default)
    scale_idx = 2,     -- Natural Minor
    highlight = true,
    fold = false,
    pad_octave = 3,    -- Base octave for cinematic chord pads (D3 = 50)
    active_pads = {},  -- pad_idx -> {notes = {...}}
    note_refs = {},    -- midi_note -> ref_count
}

local PAD_TEMPLATES = {
    {label = "I9",   deg = 1, steps = {0, 4, 7, 8}},   -- Tonic bass + 5th + oct + 9th
    {label = "VI",   deg = 6, steps = {0, 2, 4, 7}},   -- Epic submediant
    {label = "VII",  deg = 7, steps = {0, 2, 4, 7}},   -- Heroic cadence
    {label = "IV9",  deg = 4, steps = {0, 2, 4, 8}},   -- Elegiac subdominant
    {label = "V7",   deg = 5, steps = {0, 2, 4, 6}},   -- Dark dominant
    {label = "III",  deg = 3, steps = {0, 2, 4, 7}},   -- Celestial mediant
    {label = "IIs",  deg = 2, steps = {0, 3, 4, 7}},   -- Suspended horizon
    {label = "I11",  deg = 1, steps = {0, 4, 8, 10}},  -- Cathedral finale
}

function ScalesChords.current_scale()
    return ScalesChords.scales[ScalesChords.scale_idx] or ScalesChords.scales[1]
end

function ScalesChords.root_name()
    return ScalesChords.roots[(ScalesChords.root % 12) + 1] or "C"
end

function ScalesChords.scale_tag()
    local sc = ScalesChords.current_scale()
    return ScalesChords.root_name() .. " " .. sc.name
end

function ScalesChords.set_root(r)
    ScalesChords.root = ((math.floor(r or 0) % 12) + 12) % 12
end

function ScalesChords.step_root(delta)
    ScalesChords.set_root(ScalesChords.root + (delta or 1))
end

function ScalesChords.set_scale(idx)
    local n = #ScalesChords.scales
    ScalesChords.scale_idx = (((math.floor(idx or 1) - 1) % n) + n) % n + 1
end

function ScalesChords.step_scale(delta)
    ScalesChords.set_scale(ScalesChords.scale_idx + (delta or 1))
end

function ScalesChords.toggle_fold()
    ScalesChords.fold = not ScalesChords.fold
    if ScalesChords.fold and ScalesChords.scale_idx == 1 then
        ScalesChords.scale_idx = 2
    end
    return ScalesChords.fold
end

function ScalesChords.is_root(midi_note)
    return (midi_note % 12) == (ScalesChords.root % 12)
end

function ScalesChords.is_in_scale(midi_note)
    local sc = ScalesChords.current_scale()
    if #sc.intervals >= 12 then return true end
    local pc = ((midi_note - ScalesChords.root) % 12 + 12) % 12
    for _, iv in ipairs(sc.intervals) do
        if iv == pc then return true end
    end
    return false
end

function ScalesChords.build_folded_notes(base_note, octaves)
    local sc = ScalesChords.current_scale()
    local ivs = sc.intervals
    local base_oct = math.floor((base_note or 48) / 12)
    local start_root = base_oct * 12 + ScalesChords.root
    if start_root < 24 then start_root = start_root + 12 end
    local notes = {}
    local octs = math.max(1, octaves or 2)
    for o = 0, octs - 1 do
        for _, iv in ipairs(ivs) do
            local n = start_root + o * 12 + iv
            if n <= 108 then notes[#notes + 1] = n end
        end
    end
    -- Include top closing tonic
    local top_n = start_root + octs * 12
    if top_n <= 108 then notes[#notes + 1] = top_n end
    return notes
end

local function scale_degree_to_midi(deg_zero, base_root_midi, ivs)
    local len = #ivs
    local oct = math.floor(deg_zero / len)
    local idx = (deg_zero % len) + 1
    local n = base_root_midi + oct * 12 + ivs[idx]
    if n < 24 then n = 24 elseif n > 96 then n = 96 end
    return n
end

function ScalesChords.get_pad_info(pad_idx)
    local tpl = PAD_TEMPLATES[pad_idx] or PAD_TEMPLATES[1]
    local sc = ScalesChords.current_scale()
    local ivs = (#sc.intervals >= 12) and ScalesChords.scales[2].intervals or sc.intervals
    local base_midi = (ScalesChords.pad_octave + 1) * 12 + ScalesChords.root
    local deg0 = (tpl.deg - 1) % #ivs
    local notes = {}
    local seen = {}
    for _, st in ipairs(tpl.steps) do
        local n = scale_degree_to_midi(deg0 + st, base_midi, ivs)
        if not seen[n] then
            seen[n] = true
            notes[#notes + 1] = n
        end
    end
    return {
        index = pad_idx,
        label = tpl.label,
        notes = notes,
    }
end

function ScalesChords.pad_down(pad_idx, vel, note_on_fn)
    if ScalesChords.active_pads[pad_idx] then return ScalesChords.active_pads[pad_idx].notes end
    local info = ScalesChords.get_pad_info(pad_idx)
    local v = vel or 0.84
    ScalesChords.active_pads[pad_idx] = info
    for i, n in ipairs(info.notes) do
        local prev = ScalesChords.note_refs[n] or 0
        ScalesChords.note_refs[n] = prev + 1
        -- Slight bass weight & shimmer balance across chord voices
        local nv = math.max(0.25, math.min(1.0, v * (i == 1 and 1.0 or (0.94 - i * 0.04))))
        if note_on_fn then note_on_fn(n, nv) end
    end
    return info.notes
end

function ScalesChords.pad_up(pad_idx, note_off_fn)
    local info = ScalesChords.active_pads[pad_idx]
    if not info then return false end
    ScalesChords.active_pads[pad_idx] = nil
    for _, n in ipairs(info.notes) do
        local ref = (ScalesChords.note_refs[n] or 1) - 1
        if ref <= 0 then
            ScalesChords.note_refs[n] = nil
            if note_off_fn then note_off_fn(n) end
        else
            ScalesChords.note_refs[n] = ref
        end
    end
    return true
end

function ScalesChords.release_all(note_off_fn)
    for pid in pairs(ScalesChords.active_pads) do
        ScalesChords.pad_up(pid, note_off_fn)
    end
end

return ScalesChords
