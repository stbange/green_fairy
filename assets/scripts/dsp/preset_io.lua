-- Green Fairy Pro: .lua Preset Serializer/Exporter & Instant A/B Compare

local PresetIO = {
    ab_slot = "A",
    snapshots = {A = nil, B = nil},
}

local function esc_str(s)
    return tostring(s or ""):gsub("\\", "\\\\"):gsub('"', '\\"'):gsub("\n", " ")
end

local function fmt_num(v)
    if math.abs(v - math.floor(v + 0.5)) < 1e-4 then
        return tostring(math.floor(v + 0.5))
    end
    return string.format("%.4f", v)
end

function PresetIO.serialize_current(name, realm, tags)
    local p_name = (name and name ~= "") and name or "Custom Sanctum Patch"
    local p_realm = (realm and realm ~= "") and realm or "user_patches"
    local p_tags = tags or {"user", "custom"}

    local out = {}
    out[#out + 1] = string.format("-- Green Fairy Exported Preset: %s (%s)", p_name, p_realm)
    out[#out + 1] = "local Gen = require('dsp.generators')"
    out[#out + 1] = "local patch = {"
    out[#out + 1] = string.format('  name = "%s",', esc_str(p_name))
    out[#out + 1] = string.format('  realm = "%s",', esc_str(p_realm))

    local tparts = {}
    for _, tg in ipairs(p_tags) do tparts[#tparts + 1] = string.format('"%s"', esc_str(tg)) end
    out[#out + 1] = "  tags = { " .. table.concat(tparts, ", ") .. " },"

    -- Envelopes 1..4
    out[#out + 1] = "  envelopes = {"
    for e = 1, 4 do
        local ed = gf.synth.get_envelope(e)
        if ed and ed.points and #ed.points >= 2 then
            local pts = {}
            for _, pt in ipairs(ed.points) do
                pts[#pts + 1] = string.format("{%s, %s, %s}", fmt_num(pt[1]), fmt_num(pt[2]), fmt_num(pt[3] or 0))
            end
            out[#out + 1] = string.format(
                "    [%d] = { points = { %s }, sustain = %d, loop_start = %d, loop_end = %d },",
                e, table.concat(pts, ", "), ed.sustain or 0, ed.loop_start or 0, ed.loop_end or 0
            )
        end
    end
    out[#out + 1] = "  },"

    -- 16-Step Sequencer
    local seq_parts = {}
    for s = 1, 16 do
        local st = gf.synth.get_seq_step(s)
        if st then
            seq_parts[#seq_parts + 1] = string.format("{%s, %s, %s}",
                fmt_num(st.pitch or 0), fmt_num(st.mod or 0), st.gate and "true" or "false")
        end
    end
    out[#out + 1] = "  sequencer = { " .. table.concat(seq_parts, ", ") .. " },"

    -- XYZ Coordinates
    local x = gf.synth.get_param("xy.x") or 0.5
    local y = gf.synth.get_param("xy.y") or 0.5
    local z = gf.synth.get_param("xy.z") or 0.5
    out[#out + 1] = string.format("  xyz = {%s, %s, %s},", fmt_num(x), fmt_num(y), fmt_num(z))

    -- Sorted Synth Parameters (skip transient live DJ momentary pad states)
    local names = gf.synth.param_list() or {}
    table.sort(names)
    out[#out + 1] = "  params = {"
    for _, nm in ipairs(names) do
        if not nm:match("^dj%.") and nm ~= "midi.sustain" and nm ~= "midi.pitch_bend" and nm ~= "midi.aftertouch" then
            local val = gf.synth.get_param(nm)
            if val ~= nil then
                out[#out + 1] = string.format('    ["%s"] = %s,', esc_str(nm), fmt_num(val))
            end
        end
    end
    out[#out + 1] = "  },"

    -- Active Modular Cables
    local cables = gf.patchbay.list_cables() or {}
    out[#out + 1] = "  cables = {"
    for _, c in ipairs(cables) do
        out[#out + 1] = string.format('    {"%s", "%s", %s},', esc_str(c.src), esc_str(c.dst), fmt_num(c.gain or 1.0))
    end
    out[#out + 1] = "  },"

    out[#out + 1] = "}"
    out[#out + 1] = "Gen.apply_patch(patch)"
    out[#out + 1] = "return { name = patch.name, realm = patch.realm, tags = patch.tags }"
    return table.concat(out, "\n") .. "\n"
end

function PresetIO.export_to_file(path, name, realm, tags)
    local code = PresetIO.serialize_current(name, realm, tags)
    local ok = false
    if path and path ~= "" and gf.presets and gf.presets.export_file then
        ok = gf.presets.export_file(path, code)
    end
    return ok, code
end

function PresetIO.ab_reset()
    PresetIO.ab_slot = "A"
    PresetIO.snapshots = {A = gf.mutator.snapshot(), B = nil}
end

function PresetIO.ab_copy()
    local cur = gf.mutator.snapshot()
    PresetIO.snapshots[PresetIO.ab_slot] = cur
    local other = (PresetIO.ab_slot == "A") and "B" or "A"
    PresetIO.snapshots[other] = gf.mutator.snapshot()
    return other
end

function PresetIO.ab_toggle()
    local cur_slot = PresetIO.ab_slot
    local next_slot = (cur_slot == "A") and "B" or "A"
    PresetIO.snapshots[cur_slot] = gf.mutator.snapshot()
    if not PresetIO.snapshots[next_slot] then
        PresetIO.snapshots[next_slot] = gf.mutator.snapshot()
    else
        gf.mutator.restore(PresetIO.snapshots[next_slot])
    end
    PresetIO.ab_slot = next_slot
    return next_slot
end

return PresetIO
