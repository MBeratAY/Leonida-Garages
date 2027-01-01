-- Leonida Garages v1.1.0 — Multi-Garage Runtime (Auto-generated from garages.json)
vise.log("[LEONIDA] Leonida Garages v1.1.0 yuklendi...")

local GARAGES = {
    {
        idx = 0,
        id = "ocean_beach_garage",
        name = "Ocean Beach Garage",
        prop = 0x25797658,
        loc = 0xB1D2DF12,
        cx = 1646.099, cy = 282.8635, cz = 9.3374,
        vol_cx = 1655.86, vol_cy = 288.17, vol_cz = 9.39,
        vol_sx = 54.15, vol_sy = 48.39, vol_sz = 6.01,
        min_x = 1628.78, min_y = 263.97, min_z = 6.38,
        max_x = 1682.93, max_y = 312.36, max_z = 12.39,
        r_ext = 124, r_prop = 64, r_int = 46,
        z_ref = 8.64, z_tol = 4.5,
        slots = {
            { 1637.2798, 276.3119, 8.6345 },
            { 1640.9218, 274.9622, 8.6348 },
            { 1645.728, 273.4408, 8.6349 },
            { 1649.328, 272.4709, 8.635 },
            { 1666.7211, 275.275, 8.6354 },
            { 1669.17, 284.86, 8.64 },
            { 1669.94, 288.29, 8.64 },
            { 1670.96, 291.61, 8.64 },
            { 1673.69, 300.67, 8.64 },
            { 1674.43, 303.86, 8.64 },
        },
    },
}

-- Luau -> C++ multi-garage sync signals (matched in plugin.cpp)
local SIG_OWNED_BASE  = -28100
local SIG_ZONE_BASE   = -28200
local SIG_CLEAR_BASE  = -28300
local SIG_BLIP_CHAR   = -28002
local SIG_SILENT_DISC = -28004

-- Official vanilla buyable garage discovery sync table (4d8357e43697c761.zmt)
local VANILLA_BUYABLE_GARAGES = {
    { loc = 0xC00677C7, item = 0x4B6DC92F, name = "Store n' Bolt" },
    { loc = 0xB1D2DF11, item = 0x25797657, name = "Atlantic Court" },
    { loc = 0x95D1720A, item = 0x846AE545, name = "Garage_95D1720A" },
    { loc = 0x1A31C7F5, item = 0xD11302F8, name = "Garage_1A31C7F5" },
    { loc = 0x0F5C8469, item = 0x3CE76600, name = "Garage_0F5C8469" },
    { loc = 0x9BA1AEFE, item = 0x7223969A, name = "Garage_9BA1AEFE" },
    { loc = 0x614FD9E8, item = 0x4035403B, name = "Garage_614FD9E8" },
    { loc = 0x9EB155FE, item = 0x1D2920C4, name = "Garage_9EB155FE" },
}

local SPRITE_GARAGE   = 0x79B23F08
local STYLE_FOR_SALE  = 0xE87FC040
local STYLE_OWNED     = 0xFA79D23F
local MOD_ALWAYS_SHOW = 0xC025B281
local MOD_GARAGE_FULL = 0xAAFEF267 -- White car badge (ONLY when N/N slots full)
local VOL_BOX_HASH    = 0x9FDE1AC6 -- (-1612834106) >>> 0
local STYLE_PARKING_SLOT  = 0x9202E88E -- -1845303154 (f_26cc1c native 3D turquoise chevron)
local SPRITE_PARKING_SLOT    = 0x13648A46 --  325356102  (~BLIP_PARKING~)
local SIG_ALLOW_PARKING_BLIP = -28400
local PARKING_BLIP_Z_OFFSET  = 0.65       -- havada duran hiza

local ZERO_HANDLE = string.rep("\0", 16)

local initDone        = false
local lastSentChar: number? = nil
local loggedCoordsErr = false
local tickCounter     = 0
local recentPlayerVeh: string? = nil
local clearedNpcCount = 0

local lastPedHandle: string? = nil
local lastPedInv: number?    = nil
local syncBurstTicks         = 24
local refreshedGarages: { [number]: boolean } = {}

-- Vehicle decorator hashes (from 973ba46b8bfc304b f_4ce175 & f_7923d6)
local DECOR_PVID_CANDS = { 0x45EEBD7D, 0x45EEBD7C, 0x45EEBD7E }
local DECOR_PARKED     = 0x2819DF1C -- 672784156   (bool: vehicle is parked in garage)
local DECOR_TEMP_OK    = 0xEFBEAB71 -- -272716943  (bool: vehicle eligible as temp vehicle)
local DECOR_NO_TEMP    = 0x34482059 -- 877142105   (bool: suppress temp vehicle registration)
local DECOR_SETUP_ID   = 0x89643C71 -- -1989749903 (int: set by f_7923d6 inside SYNC_GET_DATA_BY_HASH)

-- Parked-vehicle ignition & unpark diagnostic state
local activeDiagVeh: string?   = nil
local activeDiagTicks: number  = 0
local activeDiagGasTicks: number = 0
local activeDiagPostLogged     = false
local activeDiagKickLogged     = false
local exitFollowupVeh: string? = nil
local exitFollowupGarage: any  = nil
local exitFollowupTicks: number = 0

-- Native 3D turquoise parking slot marker state is stored per-garage in states[g.idx].slotBlips

type GarageState = {
    blipId: number?,
    blipOwned: boolean?,
    blipFull: boolean?,
    lastOwned: boolean?,
    lastZone: number?,
    genVol: number?,
    scenBlock: number?,
    wasNear150: boolean,
    wasNear75: boolean,
    wasInBay: boolean,
    loggedVolErr: boolean,
    slotOccupied: { [number]: boolean },
    slotBlips: { [number]: number },
    sweepCursor: number,
    sweepBurst: number,
}

local states: { [number]: GarageState } = {}
for _, g in ipairs(GARAGES) do
    states[g.idx] = {
        blipId = nil,
        blipOwned = nil,
        blipFull = nil,
        lastOwned = nil,
        lastZone = nil,
        genVol = nil,
        scenBlock = nil,
        wasNear150 = false,
        wasNear75 = false,
        wasInBay = false,
        loggedVolErr = false,
        slotOccupied = {},
        slotBlips = {},
        sweepCursor = 1,
        sweepBurst = 0,
    }
end

local function try_call(name: string, sig: string, ...)
    local ok, res, r2, r3 = pcall(vise.native.call, name, sig, ...)
    if ok then return true, res, r2, r3 end
    return false, res, nil, nil
end

local function is_valid_h(h: unknown): boolean
    return type(h) == "string" and #(h :: string) == 16 and h ~= ZERO_HANDLE and vise.native.handle_valid(h :: string)
end

local function make_handle_buffer(handle: string): buffer
    local b = buffer.create(16)
    buffer.writestring(b, 0, handle, 16)
    return b
end

local function sync_owned_to_cpp(idx: number, owned: boolean)
    local st = states[idx]
    if st.lastOwned == owned then return end
    st.lastOwned = owned
    try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", SIG_OWNED_BASE - idx, if owned then 1 else 0)
end

local function sync_zone_to_cpp(idx: number, mask: number)
    local st = states[idx]
    if st.lastZone == mask then return end
    st.lastZone = mask
    try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", SIG_ZONE_BASE - idx, mask)
end

local function sync_char_to_cpp(charHash: number)
    if charHash == 0 or lastSentChar == charHash then return end
    lastSentChar = charHash
    try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", SIG_BLIP_CHAR, charHash)
end

local function set_discovered_silent(locHash: number, val: boolean)
    try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", SIG_SILENT_DISC, locHash)
    try_call("MISC::_SET_DISCOVERED_CONTENT_LOCATION", "u32,b->", locHash, val)
    try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", SIG_SILENT_DISC, 0)
end

local function sync_vanilla_buyable_garages()
    local anyBlipReady = false
    for _, g in ipairs(VANILLA_BUYABLE_GARAGES) do
        local okS, sl = try_call("MISC::_GET_ASSIGNED_LOCATION_SLOT_ID", "u32,i32->i32", g.loc, -1)
        if okS and type(sl) == "number" and sl > 0 then
            anyBlipReady = true
            break
        end
    end
    if not anyBlipReady then return end

    for _, g in ipairs(VANILLA_BUYABLE_GARAGES) do
        local okU, isUnl = try_call("UNLOCK::UNLOCK_IS_UNLOCKED", "u32,i32->b", g.item, 0)
        if okU and isUnl == true then
            local okD, isDisc = try_call("MISC::_IS_DISCOVERED_CONTENT_LOCATION", "u32->b", g.loc)
            local okB, blipId = try_call("MISC::_GET_ASSIGNED_LOCATION_SLOT_ID", "u32,i32->i32", g.loc, -1)
            local hasBlip = (okB and type(blipId) == "number" and blipId > 0)

            if okD and isDisc == false then
                set_discovered_silent(g.loc, true)
                vise.log(string.format("[LEONIDA] GARAGE_SYNC %s (0x%08X) -> discovered", g.name, g.loc))
            elseif okD and isDisc == true and not hasBlip and not refreshedGarages[g.loc] then
                refreshedGarages[g.loc] = true
                set_discovered_silent(g.loc, false)
                set_discovered_silent(g.loc, true)
                vise.log(string.format("[LEONIDA] GARAGE_REFRESH %s (0x%08X) -> re-eval", g.name, g.loc))
            end
        end
    end
end

local function read_entity_coords(ent: string): (number?, number?, number?)
    local ok, c1, c2, c3 = try_call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", ent, false)
    if not ok then
        if not loggedCoordsErr then
            loggedCoordsErr = true
            vise.log("[LEONIDA] COORDS HATA: " .. tostring(c1))
        end
        return nil, nil, nil
    end
    if type(c1) == "number" and type(c2) == "number" and type(c3) == "number" then
        return c1, c2, c3
    end
    if c1 ~= nil then
        local okX, vx = pcall(function() return (c1 :: any).x or (c1 :: any).X or (c1 :: any)[1] end)
        local okY, vy = pcall(function() return (c1 :: any).y or (c1 :: any).Y or (c1 :: any)[2] end)
        local okZ, vz = pcall(function() return (c1 :: any).z or (c1 :: any).Z or (c1 :: any)[3] end)
        if okX and okY and okZ and type(vx) == "number" and type(vy) == "number" and type(vz) == "number" then
            return vx, vy, vz
        end
    end
    return nil, nil, nil
end

-- Layer 1: Engine car-generator volume + AABB suppression per garage
local function ensure_npc_veh_block(g: any, clearExisting: boolean)
    local st = states[g.idx]
    if st.genVol and st.genVol > 0 then
        local okEx, exists = try_call("VOLUME::DOES_VOLUME_EXIST", "i32->b", st.genVol)
        if not okEx or exists ~= true then
            st.genVol = nil
        end
    end

    if not st.genVol or st.genVol <= 0 then
        local okV, vol = try_call(
            "VOLUME::_CREATE_VOLUME_BY_HASH",
            "u32,v3,v3,v3->i32",
            VOL_BOX_HASH,
            g.vol_cx, g.vol_cy, g.vol_cz,
            0.0, 0.0, 0.0,
            g.vol_sx, g.vol_sy, g.vol_sz
        )
        if okV and type(vol) == "number" and vol > 0 then
            st.genVol = vol
            clearExisting = true
            vise.log(string.format("[LEONIDA] NPC engel hacmi OK (%s vol=%d)", g.id, vol))
        elseif not st.loggedVolErr then
            st.loggedVolErr = true
            vise.log(string.format("[LEONIDA] UYARI: CREATE_VOLUME_BY_HASH (%s) = %s", g.id, tostring(vol)))
        end
    end

    try_call(
        "VEHICLE::SET_ALL_VEHICLE_GENERATORS_ACTIVE_IN_AREA",
        "v3,v3,b,b->",
        g.min_x, g.min_y, g.min_z,
        g.max_x, g.max_y, g.max_z,
        false, true
    )

    if st.genVol and st.genVol > 0 then
        local maxR = math.max(g.vol_sx, g.vol_sy) * 0.5 + 4.0
        try_call("POPULATION::_SET_AMBIENT_SPAWN_GROUP_ENTRY_IN_AREA_ENABLED", "v3,f32,b->", g.vol_cx, g.vol_cy, g.vol_cz, maxR, false)
        try_call("VEHICLE::_SET_ALL_VEHICLE_GENERATORS_ACTIVE_WITHIN_VOLUME", "i32,b,b->", st.genVol, false, false)
        if not st.scenBlock or st.scenBlock <= 0 then
            local okSc, scH = try_call("PED::_CLEAR_GENERATED_SCENARIOS_IN_VOLUME", "i32,b,i32->i32", st.genVol, false, 71)
            if okSc and type(scH) == "number" and scH > 0 then
                st.scenBlock = scH
                vise.log(string.format("[LEONIDA] NPC scenario engeli OK (%s scen=%d)", g.id, scH))
            end
        end
        if clearExisting then
            try_call("POPULATION::_CLEAR_GENERATED_POPULATION_IN_VOLUME", "i32,i32,i32->", st.genVol, 1, 0)
        end
    end
end

local function has_veh_pvid(vh: string): boolean
    for _, h in ipairs(DECOR_PVID_CANDS) do
        local okEx, ex = try_call("DECORATOR::DECOR_EXIST_ON", "h,u32->b", vh, h)
        if okEx and ex == true then
            local okV, v = try_call("DECORATOR::DECOR_GET_INT", "h,u32->i32", vh, h)
            if okV and type(v) == "number" and v ~= 0 then
                return true
            end
        end
    end
    return false
end

-- Returns true if the ambient NPC vehicle was deleted, false if protected (player/mission/personal/occupied)
local function try_delete_ambient_veh(vh: string, garageId: string, slotIdx: number, curVeh: string?, lastVeh: string?): boolean
    if vh == curVeh or vh == lastVeh or vh == recentPlayerVeh then return false end
    local okEx, ex = try_call("ENTITY::DOES_ENTITY_EXIST", "h->b", vh)
    local okIsV, isV = try_call("ENTITY::IS_ENTITY_A_VEHICLE", "h->b", vh)
    if not (okEx and ex == true and okIsV and isV == true) then return false end

    local okMis, isMission = try_call("ENTITY::IS_ENTITY_A_MISSION_ENTITY", "h->b", vh)
    local okSeat, seatFree = try_call("VEHICLE::IS_VEHICLE_SEAT_FREE", "h,i32->b", vh, -1)
    local okPkEx, pkEx = try_call("DECORATOR::DECOR_EXIST_ON", "h,u32->b", vh, DECOR_PARKED)
    local isParkedDecor = (okPkEx and pkEx == true)
    if okMis and isMission == false and okSeat and seatFree == true and not has_veh_pvid(vh) and not isParkedDecor then
        try_call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", vh, true, true)
        local b = make_handle_buffer(vh)
        try_call("ENTITY::DELETE_ENTITY", "buf->", b)
        clearedNpcCount += 1
        if clearedNpcCount <= 40 then
            vise.log(string.format("[LEONIDA] %s Slot#%d ambient NPC temizlendi (toplam=%d)", garageId, slotIdx, clearedNpcCount))
        end
        return true
    end
    return false
end

local function get_player_protected_vehs(ped: string): (string?, string?)
    local okCur, curVeh = try_call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false)
    local cVeh: string? = nil
    if okCur and is_valid_h(curVeh) then
        cVeh = curVeh :: string
        recentPlayerVeh = cVeh
    end
    local okLast, lastVeh = try_call("PLAYER::GET_PLAYERS_LAST_VEHICLE", "->h")
    local lVeh: string? = nil
    if okLast and is_valid_h(lastVeh) then
        lVeh = lastVeh :: string
    end
    return cVeh, lVeh
end

-- Fast native spatial slot check (<0.05ms, replaces slow pool scan)
local function sweep_single_slot(
    g: any,
    slotIdx: number,
    curVeh: string?,
    lastVeh: string?,
    cvx: number?, cvy: number?, cvz: number?,
    lvx: number?, lvy: number?, lvz: number?
)
    local st = states[g.idx]
    local slot = g.slots[slotIdx]
    if not slot then return end

    local sx, sy, sz = slot[1], slot[2], slot[3]
    local occupied = false

    -- Direct O(1) distance check for active/last player vehicle (covers any flag exclusion)
    if cvx ~= nil and cvy ~= nil and cvz ~= nil then
        local d2 = math.sqrt((cvx - sx)^2 + (cvy - sy)^2)
        if d2 <= 2.75 and math.abs(cvz - sz) <= 2.6 then
            occupied = true
        end
    end
    if not occupied and lvx ~= nil and lvy ~= nil and lvz ~= nil then
        local d2 = math.sqrt((lvx - sx)^2 + (lvy - sy)^2)
        if d2 <= 2.75 and math.abs(lvz - sz) <= 2.6 then
            occupied = true
        end
    end

    -- Fast native RAGE spatial query:
    -- 0x7047 (28743) = PopType 1,5,9,10,11 (parked/ambient/scenario/generator NPC cars)
    -- 0x0047 (71)    = PopType 0,3,7       (mission/personal/patrol cars)
    for _, searchFlags in ipairs({ 28743, 71 }) do
        for _iter = 1, 2 do
            local okF, veh = try_call(
                "VEHICLE::GET_CLOSEST_VEHICLE",
                "v3,f32,u32,i32->h",
                sx, sy, sz,
                3.2, 0, searchFlags
            )
            if not (okF and is_valid_h(veh)) then break end
            local foundVeh = veh :: string
            local deleted = try_delete_ambient_veh(foundVeh, g.id, slotIdx, curVeh, lastVeh)
            if not deleted then
                local vx, vy, vz = read_entity_coords(foundVeh)
                if vx ~= nil and vy ~= nil and vz ~= nil then
                    local d2 = math.sqrt((vx - sx)^2 + (vy - sy)^2)
                    if d2 <= 2.75 and math.abs(vz - sz) <= 2.6 then
                        occupied = true
                    end
                end
                break
            end
        end
    end

    st.slotOccupied[slotIdx] = occupied
end

-- Zero-hitch native spatial sweep
local function clear_ambient_npc_sliced(g: any, ped: string, slotsPerTick: number)
    local st = states[g.idx]
    local total = #g.slots
    if total == 0 then return end
    local curVeh, lastVeh = get_player_protected_vehs(ped)

    local cvx: number?, cvy: number?, cvz: number? = nil, nil, nil
    if curVeh then
        cvx, cvy, cvz = read_entity_coords(curVeh)
    end
    local lvx: number?, lvy: number?, lvz: number? = nil, nil, nil
    if lastVeh and lastVeh ~= curVeh then
        lvx, lvy, lvz = read_entity_coords(lastVeh)
    end

    local n = math.min(total, math.max(1, slotsPerTick))
    for _ = 1, n do
        if st.sweepCursor < 1 or st.sweepCursor > total then
            st.sweepCursor = 1
        end
        sweep_single_slot(g, st.sweepCursor, curVeh, lastVeh, cvx, cvy, cvz, lvx, lvy, lvz)
        st.sweepCursor += 1
        if st.sweepCursor > total then
            st.sweepCursor = 1
        end
    end
end

local function remove_blip(g: any)
    local st = states[g.idx]
    if st.blipId and st.blipId ~= 0 then
        local b = buffer.create(4)
        buffer.writei32(b, 0, st.blipId)
        try_call("MAP::REMOVE_BLIP", "buf->", b)
        try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", SIG_CLEAR_BASE - g.idx, 0)
    end
    st.blipId = nil
    st.blipOwned = nil
    st.blipFull = nil
end

local function update_blip_full_badge(g: any, isFull: boolean)
    local st = states[g.idx]
    if not st.blipId or st.blipId == 0 or st.blipOwned ~= true then return end
    if st.blipFull == isFull then return end
    st.blipFull = isFull
    if isFull then
        try_call("MAP::BLIP_ADD_MODIFIER", "i32,u32->b", st.blipId, MOD_GARAGE_FULL)
    else
        try_call("MAP::BLIP_REMOVE_MODIFIER", "i32,u32->", st.blipId, MOD_GARAGE_FULL)
    end
end

local function ensure_blip(g: any, owned: boolean)
    local st = states[g.idx]
    if st.blipId and st.blipId ~= 0 and st.blipOwned == owned then
        local okEx, exists = try_call("MAP::DOES_BLIP_EXIST", "i32->b", st.blipId)
        if okEx and exists == true then return end
        st.blipId = nil
        st.blipOwned = nil
        st.blipFull = nil
    end

    remove_blip(g)

    local style = if owned then STYLE_OWNED else STYLE_FOR_SALE
    local okAdd, id = try_call("MAP::BLIP_ADD_FOR_COORDS", "u32,v3->i32", style, g.cx, g.cy, g.cz)
    if okAdd and type(id) == "number" and id ~= 0 then
        try_call("MAP::BLIP_ADD_MODIFIER", "i32,u32->b", id, MOD_ALWAYS_SHOW)
        try_call("MAP::SET_BLIP_SPRITE", "i32,u32,b->", id, SPRITE_GARAGE, true)
        try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", id, g.loc)
        st.blipId = id
        st.blipOwned = owned
        st.blipFull = false
        vise.log(string.format("[LEONIDA] BLIP (%s) id=%d | owned=%s", g.id, id, tostring(owned)))
    end
end

local function clear_slot_blips(g: any)
    local st = states[g.idx]
    if not st or not st.slotBlips then return end
    for slotIdx, bId in pairs(st.slotBlips) do
        if type(bId) == "number" and bId ~= 0 then
            local b = buffer.create(4)
            buffer.writei32(b, 0, bId)
            try_call("MAP::REMOVE_BLIP", "buf->", b)
        end
        st.slotBlips[slotIdx] = nil
    end
end

-- Show game's native turquoise parking chevron ONLY on empty slots while inside an owned garage
local function sync_slot_blips(g: any, showMarkers: boolean)
    local st = states[g.idx]
    if not st then return end
    if not showMarkers then
        clear_slot_blips(g)
        return
    end
    for slotIdx, slot in ipairs(g.slots) do
        local occ = (st.slotOccupied[slotIdx] == true)
        local curId = st.slotBlips[slotIdx]
        if occ then
            if curId and curId ~= 0 then
                local b = buffer.create(4)
                buffer.writei32(b, 0, curId)
                try_call("MAP::REMOVE_BLIP", "buf->", b)
                st.slotBlips[slotIdx] = nil
            end
        else
            local alive = false
            if curId and curId ~= 0 then
                local okEx, ex = try_call("MAP::DOES_BLIP_EXIST", "i32->b", curId)
                alive = (okEx and ex == true)
            end
            if not alive then
                try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", SIG_ALLOW_PARKING_BLIP, 1)
                local okAdd, id = try_call(
                    "MAP::BLIP_ADD_FOR_COORDS",
                    "u32,v3->i32",
                    STYLE_PARKING_SLOT,
                    slot[1], slot[2], slot[3] + PARKING_BLIP_Z_OFFSET
                )
                try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", SIG_ALLOW_PARKING_BLIP, 0)
                if okAdd and type(id) == "number" and id ~= 0 then
                    try_call("MAP::SET_BLIP_SPRITE", "i32,u32,b->", id, SPRITE_PARKING_SLOT, false)
                    st.slotBlips[slotIdx] = id
                end
            end
        end
    end
end

local function cleanup_all()
    for _, g in ipairs(GARAGES) do
        clear_slot_blips(g)
        remove_blip(g)
        local st = states[g.idx]
        if st.scenBlock and st.scenBlock > 0 then
            try_call("PED::REMOVE_SCENARIO_BLOCKING_AREA", "i32,b->", st.scenBlock, false)
            st.scenBlock = nil
        end
        if st.genVol and st.genVol > 0 then
            try_call("VOLUME::DELETE_VOLUME", "i32->", st.genVol)
            st.genVol = nil
        end
    end
end

local function read_veh_decors(veh: string): (number, string, string, string, string)
    local pvId = 0
    for _, h in ipairs(DECOR_PVID_CANDS) do
        local okEx, ex = try_call("DECORATOR::DECOR_EXIST_ON", "h,u32->b", veh, h)
        if okEx and ex == true then
            local okV, v = try_call("DECORATOR::DECOR_GET_INT", "h,u32->i32", veh, h)
            if okV and type(v) == "number" then
                pvId = v
                break
            end
        end
    end
    local function read_b(h: number): string
        local okEx, ex = try_call("DECORATOR::DECOR_EXIST_ON", "h,u32->b", veh, h)
        if not okEx or ex ~= true then return "none" end
        local okV, v = try_call("DECORATOR::DECOR_GET_BOOL", "h,u32->b", veh, h)
        return if okV then tostring(v) else "err"
    end
    local function read_i(h: number): string
        local okEx, ex = try_call("DECORATOR::DECOR_EXIST_ON", "h,u32->b", veh, h)
        if not okEx or ex ~= true then return "none" end
        local okV, v = try_call("DECORATOR::DECOR_GET_INT", "h,u32->i32", veh, h)
        return if okV then tostring(v) else "err"
    end
    return pvId, read_b(DECOR_PARKED), read_b(DECOR_TEMP_OK), read_b(DECOR_NO_TEMP), read_i(DECOR_SETUP_ID)
end

local function read_veh_fuel(veh: string): (number, number)
    local bCap = buffer.create(4)
    local bLvl = buffer.create(4)
    local ok = try_call("VEHICLE::_GET_VEHICLE_PETROL_CAPACITY_AND_LEVEL", "h,buf,buf->", veh, bCap, bLvl)
    if not ok then return -1.0, -1.0 end
    return buffer.readf32(bCap, 0), buffer.readf32(bLvl, 0)
end

-- Diagnostic + gas-fallback ignition guard for saved parked vehicles inside custom garages
local function check_parked_vehicle_ignition(ped: string, curVeh: string?, px: number, py: number, pz: number)
    if not curVeh then
        activeDiagVeh = nil
        activeDiagTicks = 0
        activeDiagGasTicks = 0
        activeDiagPostLogged = false
        activeDiagKickLogged = false
        return
    end

    local nearG: any = nil
    for _, g in ipairs(GARAGES) do
        local dx = px - g.cx
        local dy = py - g.cy
        if math.sqrt(dx * dx + dy * dy) <= (g.r_int + 12.0) and math.abs(pz - g.z_ref) <= (g.z_tol + 2.5) then
            nearG = g
            break
        end
    end
    if not nearG then
        activeDiagVeh = nil
        activeDiagTicks = 0
        activeDiagGasTicks = 0
        return
    end

    -- Only act once player is actually seated in the driver seat (-1)
    local okDrv, drvPed = try_call("VEHICLE::GET_PED_IN_VEHICLE_SEAT", "h,i32->h", curVeh, -1)
    if not (okDrv and drvPed == ped) then
        return
    end

    if activeDiagVeh ~= curVeh then
        activeDiagVeh = curVeh
        activeDiagTicks = 0
        activeDiagGasTicks = 0
        activeDiagPostLogged = false
        activeDiagKickLogged = false

        -- 1) Read and log RAW unmodified vehicle & player state FIRST (without mutating vanilla tcf60/pcf683!)
        local okM, mdl       = try_call("ENTITY::GET_ENTITY_MODEL", "h->u32", curVeh)
        local okFrz, frozen  = try_call("ENTITY::_IS_ENTITY_FROZEN", "h->b", curVeh)
        local okEng, engRun  = try_call("VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING", "h->b", curVeh)
        local okDrvOk, drvOk = try_call("VEHICLE::IS_VEHICLE_DRIVEABLE", "h,b,b->b", curVeh, true, false)
        local okHp, engHp    = try_call("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", "h->f32", curVeh)
        local okLock, dLock  = try_call("VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS", "h->i32", curVeh)
        local okKey, keyLock = try_call("VEHICLE::_VEHICLE_IS_KEY_LOCKED", "h->b", curVeh)
        local okHb, hbrake   = try_call("VEHICLE::_IS_VEHICLE_HANDBRAKE_ON", "h->b", curVeh)
        local okT60, tcf60   = try_call("AITRANSPORT::GET_TRANSPORT_CONFIG_FLAG", "h,i32->b", curVeh, 60)
        local okP683, pcf683 = try_call("PED::GET_PED_CONFIG_FLAG", "h,i32->b", ped, 683)
        local okMis, isMis   = try_call("ENTITY::IS_ENTITY_A_MISSION_ENTITY", "h->b", curVeh)
        local pvId, dPark, dTemp, dNoTemp, d896 = read_veh_decors(curVeh)
        local fuelCap, fuelLvl = read_veh_fuel(curVeh)

        vise.log(string.format(
            "[LEONIDA] VEH_DIAG(%s) mdl=0x%08X frz=%s eng=%s drv=%s hp=%.2f fuel=%.1f/%.1f lck=%d key=%s hb=%s t60=%s p683=%s mis=%s | pvId=%d dPark=%s dTemp=%s dNoT=%s d896=%s",
            nearG.id,
            if okM and type(mdl) == "number" then mdl else 0,
            tostring(frozen), tostring(engRun), tostring(drvOk),
            if okHp and type(engHp) == "number" then engHp else -1.0,
            fuelLvl, fuelCap,
            if okLock and type(dLock) == "number" then dLock else -1,
            tostring(keyLock), tostring(hbrake),
            tostring(tcf60), tostring(pcf683), tostring(isMis),
            pvId, dPark, dTemp, dNoTemp, d896
        ))

        -- 2) Only clear genuine lock/freeze defects; keep vanilla garage flags (tcf60/pcf683) intact!
        local cleared: { string } = {}
        if okFrz and frozen == true then
            try_call("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", curVeh, false)
            table.insert(cleared, "frozen")
        end
        if okDrvOk and drvOk == false then
            try_call("VEHICLE::SET_VEHICLE_UNDRIVEABLE", "h,b->", curVeh, false)
            table.insert(cleared, "undriveable")
        end
        if okKey and keyLock == true then
            try_call("VEHICLE::_SET_VEHICLE_NEEDS_KEYS", "h,b->", curVeh, false)
            try_call("VEHICLE::SET_VEHICLE_NEEDS_TO_BE_HOTWIRED", "h,b->", curVeh, false)
            table.insert(cleared, "keyLock")
        end
        if okHb and hbrake == true then
            try_call("VEHICLE::SET_VEHICLE_HANDBRAKE", "h,b->", curVeh, false)
            table.insert(cleared, "handbrake")
        end
        if okHp and type(engHp) == "number" and engHp < 0.25 then
            try_call("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", "h,f32->", curVeh, 1.0)
            table.insert(cleared, "engHP")
        end
        if #cleared > 0 then
            vise.log(string.format("[LEONIDA] VEH_UNBLOCK(%s) cleared=[%s]", nearG.id, table.concat(cleared, ",")))
        end
        return
    end

    activeDiagTicks += 1
    local okEng, engRun = try_call("VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING", "h->b", curVeh)

    local wantDrive = false
    if vise.input then
        if vise.input.is_down and (vise.input.is_down("W") or vise.input.is_down("S")) then
            wantDrive = true
        elseif vise.input.pad_axis then
            local okRt, rt = pcall(vise.input.pad_axis, "RT")
            local okLt, lt = pcall(vise.input.pad_axis, "LT")
            if (okRt and type(rt) == "number" and rt > 0.25) or (okLt and type(lt) == "number" and lt > 0.25) then
                wantDrive = true
            end
        end
    end

    if okEng and engRun == false and wantDrive then
        activeDiagGasTicks += 1
    else
        activeDiagGasTicks = 0
    end

    -- Instant ignition assist when player presses gas inside open-air custom garages (no rolling door callback)
    if activeDiagGasTicks >= 1 then
        try_call("ENTITY::FREEZE_ENTITY_POSITION", "h,b->", curVeh, false)
        try_call("VEHICLE::SET_VEHICLE_UNDRIVEABLE", "h,b->", curVeh, false)
        try_call("VEHICLE::SET_VEHICLE_HANDBRAKE", "h,b->", curVeh, false)
        try_call("VEHICLE::_SET_VEHICLE_NEEDS_KEYS", "h,b->", curVeh, false)
        try_call("VEHICLE::SET_VEHICLE_NEEDS_TO_BE_HOTWIRED", "h,b->", curVeh, false)
        try_call("VEHICLE::_SET_VEHICLE_CAN_START_ENGINE", "h,b->", curVeh, true)
        try_call("VEHICLE::_SET_VEHICLE_OVERRIDE_CONTROL_INPUTS", "h,b->", curVeh, false)
        try_call("AITRANSPORT::SET_TRANSPORT_CONFIG_FLAG", "h,i32,b->", curVeh, 60, false)
        try_call("PED::SET_PED_CONFIG_FLAG", "h,i32,b->", ped, 683, false)
        try_call("VEHICLE::SET_VEHICLE_ENGINE_ON", "h,b,b,b->", curVeh, true, false, false)

        if not activeDiagKickLogged then
            activeDiagKickLogged = true
            local _, runNow = try_call("VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING", "h->b", curVeh)
            vise.log(string.format(
                "[LEONIDA] VEH_ENGINE_KICK(%s) trigger=GAS_FALLBACK engNow=%s",
                nearG.id, tostring(runNow)
            ))
        end
    end

    if activeDiagTicks == 6 and not activeDiagPostLogged then
        activeDiagPostLogged = true
        local _, frzNow = try_call("ENTITY::_IS_ENTITY_FROZEN", "h->b", curVeh)
        local _, engNow = try_call("VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING", "h->b", curVeh)
        local okSpd, spd = try_call("ENTITY::GET_ENTITY_SPEED", "h->f32", curVeh)
        local _, dPark, dTemp, dNoTemp, d896 = read_veh_decors(curVeh)
        vise.log(string.format(
            "[LEONIDA] VEH_POST(%s) eng=%s frz=%s spd=%.2f | dPark=%s dTemp=%s dNoT=%s d896=%s",
            nearG.id, tostring(engNow), tostring(frzNow),
            if okSpd and type(spd) == "number" then spd else -1.0,
            dPark, dTemp, dNoTemp, d896
        ))
    end
end

if type(vise.on_unload) == "function" then
    vise.on_unload(function(_reason)
        cleanup_all()
    end)
elseif type((vise :: any).on_shutdown) == "function" then
    (vise :: any).on_shutdown(function()
        cleanup_all()
    end)
end

vise.on_tick(function(_dt)
    if not vise.native or not vise.native.available() then
        vise.wait(500)
        return
    end

    tickCounter += 1

    if not initDone then
        local okCount = 0
        for _, g in ipairs(GARAGES) do
            local okTxt, r = try_call("VISE::_TEXT_SET", "u32,str->b", g.loc, g.name)
            try_call("MISC::_SET_DISCOVERED_CONTENT_LOCATION", "u32,b->", g.loc, true)
            if okTxt and r then okCount += 1 end
        end
        vise.log(string.format("[LEONIDA] INIT v1.1.0 | garaj=%d | isim_ok=%d/%d", #GARAGES, okCount, #GARAGES))
        initDone = true
    end

    local okPed, ped = pcall(vise.native.call, "PLAYER::PLAYER_PED_ID", "->h")
    if not okPed or not vise.native.handle_valid(ped) then
        vise.wait(500)
        return
    end

    local okCur, curVeh = try_call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false)
    local activeVehH: string? = nil
    if okCur and is_valid_h(curVeh) then
        activeVehH = curVeh :: string
        recentPlayerVeh = activeVehH
    end

    local okIdx, pIdx = try_call("PLAYER::GET_PLAYER_INDEX", "->i32")
    if okIdx and type(pIdx) == "number" then
        local okCh, ch = try_call("PLAYER::_GET_PLAYER_CHARACTER_HASH", "i32->u32", pIdx)
        if okCh and type(ch) == "number" and ch ~= 0 then
            sync_char_to_cpp(ch)
        end
    end

    local px, py, pz = read_entity_coords(ped)
    if px ~= nil and py ~= nil and pz ~= nil then
        check_parked_vehicle_ignition(ped, activeVehH, px, py, pz)
        for _, g in ipairs(GARAGES) do
            local st = states[g.idx]
            local dx = px - g.cx
            local dy = py - g.cy
            local dist2d = math.sqrt(dx * dx + dy * dy)

            local prevMask = st.lastZone or 0
            local mask = 0
            if dist2d <= g.r_ext  then mask += 1 end
            if dist2d <= g.r_prop then mask += 2 end
            if dist2d <= g.r_int and math.abs(pz - g.z_ref) <= g.z_tol then mask += 4 end
            sync_zone_to_cpp(g.idx, mask)


            -- Log vehicle decorators + lot state when driving out of bay (bit 4: 1 -> 0)
            if bit32.band(prevMask, 4) ~= 0 and bit32.band(mask, 4) == 0 and activeVehH then
                local pvId, dPark, dTemp, dNoTemp, d896 = read_veh_decors(activeVehH)
                local okLot, rawLot = try_call("MISC::_GET_LOT_INDEX_OF_ESTATE", "u32,b->u32", g.loc, false)
                local freeSp = if okLot and type(rawLot) == "number" then bit32.band(rawLot, 0xFF) else -1
                vise.log(string.format(
                    "[LEONIDA] VEH_EXIT_BAY(%s) dist=%.1f z=%.2f | pvId=%d dPark=%s dTemp=%s dNoT=%s d896=%s | lotFree=%d",
                    g.id, dist2d, pz, pvId, dPark, dTemp, dNoTemp, d896, freeSp
                ))
                exitFollowupVeh = activeVehH
                exitFollowupGarage = g
                exitFollowupTicks = 6
            end

            local near150 = (dist2d <= 150.0)
            local near75  = (dist2d <= 75.0)
            local inBay   = (bit32.band(mask, 4) ~= 0)
            if (near150 and not st.wasNear150) or (near75 and not st.wasNear75) then
                ensure_npc_veh_block(g, true)
                clear_ambient_npc_sliced(g, ped, #g.slots)
            else
                if near150 and (tickCounter % 16 == 0) then
                    ensure_npc_veh_block(g, true)
                end
                if inBay then
                    local cnt = if not st.wasInBay then #g.slots else math.min(#g.slots, 5)
                    clear_ambient_npc_sliced(g, ped, cnt)
                elseif dist2d <= 95.0 and (tickCounter % 2 == 0) then
                    clear_ambient_npc_sliced(g, ped, math.min(#g.slots, 5))
                end
            end

            sync_slot_blips(g, st.lastOwned == true and inBay)

            st.wasNear150 = near150
            st.wasNear75  = near75
            st.wasInBay   = inBay
        end
        if exitFollowupTicks > 0 then
            exitFollowupTicks -= 1
            if exitFollowupTicks == 0 and exitFollowupVeh and exitFollowupGarage then
                local vh = exitFollowupVeh
                local fg = exitFollowupGarage
                exitFollowupVeh = nil
                exitFollowupGarage = nil
                if is_valid_h(vh) then
                    local pvId, dPark, dTemp, dNoTemp, d896 = read_veh_decors(vh)
                    local okLot, rawLot = try_call("MISC::_GET_LOT_INDEX_OF_ESTATE", "u32,b->u32", fg.loc, false)
                    local freeSp = if okLot and type(rawLot) == "number" then bit32.band(rawLot, 0xFF) else -1
                    vise.log(string.format(
                        "[LEONIDA] VEH_EXIT_POST(%s) pvId=%d dPark=%s dTemp=%s dNoT=%s d896=%s | lotFree=%d",
                        fg.id, pvId, dPark, dTemp, dNoTemp, d896, freeSp
                    ))
                end
            end
        end
    end

    local okInv, pedInv = try_call("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", "h->i32", ped)
    if not okInv or type(pedInv) ~= "number" or pedInv == 0 then
        vise.wait(400)
        return
    end

    if ped ~= lastPedHandle or pedInv ~= lastPedInv then
        lastPedHandle = ped
        lastPedInv = pedInv
        refreshedGarages = {}
        syncBurstTicks = 24
    end

    for _, g in ipairs(GARAGES) do
        local st = states[g.idx]
        local okQ, q = try_call("INVENTORY::_INVENTORY_GET_ITEM_QUANTITY_WITH_ITEMID", "i32,u32,i32->i32", pedInv, g.prop, 0)
        local qty = if okQ and type(q) == "number" then q else -1
        if qty >= 0 then
            local isOwned = (qty > 0)
            if st.lastOwned ~= nil and st.lastOwned ~= isOwned then
                refreshedGarages = {}
                syncBurstTicks = 16
            end
            sync_owned_to_cpp(g.idx, isOwned)
            ensure_blip(g, isOwned)

            if isOwned and (tickCounter % 2 == 0) then
                local okLot, rawLot = try_call("MISC::_GET_LOT_INDEX_OF_ESTATE", "u32,b->u32", g.loc, false)
                if okLot and type(rawLot) == "number" then
                    local freeSp = bit32.band(rawLot, 0xFF)
                    update_blip_full_badge(g, freeSp == 0xFF)
                end
            end
        end
    end

    if syncBurstTicks > 0 then
        syncBurstTicks -= 1
        if (syncBurstTicks % 4) == 0 then
            sync_vanilla_buyable_garages()
        end
    elseif (tickCounter % 20) == 0 then
        sync_vanilla_buyable_garages()
    end

    vise.wait(250)
end)
