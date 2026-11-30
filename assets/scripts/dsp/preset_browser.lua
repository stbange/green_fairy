-- Green Fairy: Realm / Sound-Role / Tag / Search / Favorites / Recent Preset Browser Engine

local ROLE_TAGS = {
    pad       = {pad = true, ambient = true, shimmer = true, brass = true, synthwave = true},
    bass      = {bass = true, reese = true, acid = true, sub = true},
    lead      = {lead = true, synthwave = true, fm = true, bright = true},
    pluck     = {pluck = true, harp = true, keys = true, modal = true, bell = true},
    vocal     = {vocal = true, choir = true},
    rhythm    = {drums = true, rhythmic = true, arp = true, euclidean = true, turing = true},
    drone     = {drone = true, dark = true, chaos = true, spectral = true, granular = true, tape = true},
    cyberpunk = {cyberpunk = true},
}

local Browser = {
    presets = {},      -- {{path, name, realm, tags={...}, tag_set={...}}, ...}
    favorites = {},    -- path -> true
    recent = {},       -- newest-first array of paths (max 12)
    query = "",
    active_realm = "", -- "" = all realms
    active_role = "",  -- "" = all roles, else key in ROLE_TAGS
    active_tags = {},  -- tag -> true
    favorites_only = false,
    tag_list = {},
    tag_cursor = 0,    -- 0 = ALL, 1..#tag_list = single tag filter
    rand_seed = 4219,
}

function Browser.load()
    Browser.presets = {}
    local seen_tags = {}
    local raw = gf.assets.read_text("patches/catalog.json")
    if raw then
        for obj in raw:gmatch("%{(.-)%}") do
            local path  = obj:match('"path"%s*:%s*"([^"]+)"')
            local name  = obj:match('"name"%s*:%s*"([^"]+)"')
            local realm = obj:match('"realm"%s*:%s*"([^"]+)"')
            if path and name and realm then
                local tags, tset = {}, {}
                local tblock = obj:match('"tags"%s*:%s*%[(.-)%]')
                if tblock then
                    for tg in tblock:gmatch('"([^"]+)"') do
                        tags[#tags + 1] = tg
                        tset[tg] = true
                        seen_tags[tg] = true
                    end
                end
                Browser.presets[#Browser.presets + 1] = {
                    path = path, name = name, realm = realm,
                    lname = name:lower(), lrealm = realm:lower(),
                    tags = tags, tag_set = tset,
                }
            end
        end
    end
    Browser.tag_list = {}
    for tg in pairs(seen_tags) do Browser.tag_list[#Browser.tag_list + 1] = tg end
    table.sort(Browser.tag_list)
    return #Browser.presets
end

function Browser.set_query(q)
    Browser.query = (q or ""):lower()
end

function Browser.set_realm(realm_slug)
    Browser.active_realm = realm_slug or ""
    return Browser.active_realm
end

function Browser.set_role(role_key)
    if role_key and ROLE_TAGS[role_key] then
        Browser.active_role = role_key
    else
        Browser.active_role = ""
    end
    return Browser.active_role
end

function Browser.toggle_tag(tag)
    if not tag or tag == "" then return false end
    if Browser.active_tags[tag] then
        Browser.active_tags[tag] = nil
        return false
    end
    Browser.active_tags[tag] = true
    return true
end

function Browser.clear_filters()
    Browser.query = ""
    Browser.active_realm = ""
    Browser.active_role = ""
    Browser.active_tags = {}
    Browser.favorites_only = false
    Browser.tag_cursor = 0
end

function Browser.step_tag(delta)
    local n = #Browser.tag_list
    if n == 0 then return "ALL" end
    Browser.tag_cursor = (Browser.tag_cursor + (delta or 1)) % (n + 1)
    Browser.active_tags = {}
    if Browser.tag_cursor > 0 then
        local tg = Browser.tag_list[Browser.tag_cursor]
        Browser.active_tags[tg] = true
        return tg
    end
    return "ALL"
end

function Browser.toggle_favorite(path)
    if not path or path == "" then return false end
    if Browser.favorites[path] then
        Browser.favorites[path] = nil
        return false
    end
    Browser.favorites[path] = true
    return true
end

function Browser.is_favorite(path)
    return path ~= nil and Browser.favorites[path] == true
end

function Browser.set_favorites_only(flag)
    Browser.favorites_only = flag and true or false
    return Browser.favorites_only
end

function Browser.record_recent(path)
    if not path or path == "" then return end
    for i = #Browser.recent, 1, -1 do
        if Browser.recent[i] == path then table.remove(Browser.recent, i) end
    end
    table.insert(Browser.recent, 1, path)
    while #Browser.recent > 12 do table.remove(Browser.recent) end
end

function Browser.get_filtered()
    local out = {}
    local q = Browser.query
    local rlm = Browser.active_realm
    local role_map = (Browser.active_role ~= "") and ROLE_TAGS[Browser.active_role] or nil
    for _, p in ipairs(Browser.presets) do
        local ok = true
        if rlm ~= "" and p.realm ~= rlm then
            ok = false
        end
        if ok and Browser.favorites_only and not Browser.favorites[p.path] then
            ok = false
        end
        if ok and role_map then
            local rhit = (Browser.active_role == "cyberpunk" and p.realm == "cyberpunk_megacity")
            if not rhit then
                for _, tg in ipairs(p.tags) do
                    if role_map[tg] then rhit = true; break end
                end
            end
            if not rhit then ok = false end
        end
        if ok and q ~= "" then
            local hit = p.lname:find(q, 1, true) ~= nil or p.lrealm:find(q, 1, true) ~= nil
            if not hit then
                for _, tg in ipairs(p.tags) do
                    if tg:find(q, 1, true) ~= nil then hit = true; break end
                end
            end
            if not hit then ok = false end
        end
        if ok then
            for tg in pairs(Browser.active_tags) do
                if not p.tag_set[tg] then ok = false; break end
            end
        end
        if ok then out[#out + 1] = p end
    end
    return out
end

function Browser.step_filtered(current_path, delta)
    local list = Browser.get_filtered()
    if #list == 0 then list = Browser.presets end
    if #list == 0 then return nil end
    local cur_i = 0
    for i, p in ipairs(list) do
        if p.path == current_path then cur_i = i; break end
    end
    local d = delta or 1
    if cur_i == 0 then
        return (d < 0) and list[#list] or list[1]
    end
    local nxt = ((cur_i - 1 + d) % #list) + 1
    return list[nxt]
end

function Browser.pick_random(current_path)
    local list = Browser.get_filtered()
    if #list == 0 then list = Browser.presets end
    if #list == 0 then return nil end
    Browser.rand_seed = (Browser.rand_seed * 48271) % 2147483647
    local idx = (Browser.rand_seed % #list) + 1
    if #list > 1 and list[idx].path == current_path then
        idx = (idx % #list) + 1
    end
    return list[idx]
end

function Browser.load_to_slot(slot_letter, rel_path, apply_fn)
    if not rel_path or not apply_fn then return false end
    if not apply_fn(rel_path) then return false end
    if slot_letter == "B" then
        return gf.morph.store_b(rel_path)
    end
    return gf.morph.store_a(rel_path)
end

return Browser
