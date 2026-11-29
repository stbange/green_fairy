-- Green Fairy Pro: Tag / Search / Favorites Preset Browser Engine

local Browser = {
    presets = {},      -- {{path, name, realm, tags={...}, tag_set={...}}, ...}
    favorites = {},    -- path -> true
    query = "",
    active_tags = {},  -- tag -> true
    favorites_only = false,
    tag_list = {},
    tag_cursor = 0,    -- 0 = ALL, 1..#tag_list = single tag filter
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

function Browser.get_filtered()
    local out = {}
    local q = Browser.query
    for _, p in ipairs(Browser.presets) do
        local ok = true
        if Browser.favorites_only and not Browser.favorites[p.path] then
            ok = false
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

function Browser.load_to_slot(slot_letter, rel_path, apply_fn)
    if not rel_path or not apply_fn then return false end
    if not apply_fn(rel_path) then return false end
    if slot_letter == "B" then
        return gf.morph.store_b(rel_path)
    end
    return gf.morph.store_a(rel_path)
end

return Browser
