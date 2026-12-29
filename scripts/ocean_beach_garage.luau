-- Ocean Beach Garage v1.0.2: Harita/Lejand Blip + 5-Slot Durum + Takilmasiz NPC Temizleyici + Kesif Senkronu
vise.log("[GARAJ28] Ocean Beach Garage v1.0.2 yuklendi...")

local GX, GY, GZ = 1646.0990, 282.8635, 9.3374
local PROP_ATLANTIC = 0x25797657
local PROP_OCEAN    = 0x25797658
local LOC_OCEAN     = 0xB1D2DF12

local SIG_OWNED_FALSE  = 0xB1D2DF1D
local SIG_OWNED_TRUE   = 0xB1D2DF1E
local SIG_BLIP_ZONE    = -28001
local SIG_BLIP_CHAR    = -28002
local SIG_BLIP_CLEAR   = -28003
local SIG_SILENT_DISC  = -28004

-- 4d8357e43697c761.zmt resmi satilik garaj kesif eslesmeleri
-- Yalnizca oyun tarafindan kilidi acilmis (UNLOCK_IS_UNLOCKED == true) garajlar senkronize edilir.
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
local STYLE_OWNED     = 0xFA79D23F -- Tam turkuaz garaj taban stili
local MOD_ALWAYS_SHOW = 0xC025B281 -- Her zoom seviyesinde ve harita filtresinde gorunur tutar
local MOD_GARAGE_FULL = 0xAAFEF267 -- Garaj tam doluyken (5/5 arac, bit 12) sag ust beyaz arac rozeti

-- Ocean Beach Mall 1. kat 5 slot + surus koridoru (alt/ust katlara tasmaz)
-- (-1612834106) >>> 0 = 0x9FDE1AC6 (kutu hacmi)
local VOL_BOX_HASH = 0x9FDE1AC6
local VOL_CX, VOL_CY, VOL_CZ = 1652.0, 276.5, 9.0
local VOL_SX, VOL_SY, VOL_SZ = 44.0, 24.0, 5.5
local MIN_X, MIN_Y, MIN_Z = 1630.0, 264.5, 6.25
local MAX_X, MAX_Y, MAX_Z = 1674.0, 288.5, 11.75

local ZERO_HANDLE = string.rep("\0", 16)

-- 5 park slotu koordinatlari (realestate_data.zmt ile birebir)
local GARAGE_SLOTS = {
    { 1637.2798, 276.3119, 8.6345 },
    { 1640.9218, 274.9622, 8.6348 },
    { 1645.7280, 273.4408, 8.6349 },
    { 1649.3280, 272.4709, 8.6350 },
    { 1666.7211, 275.2750, 8.6354 },
}

local initDone  = false
local lastState = ""
local lastSentOwned: boolean? = nil
local lastSentZone: number?   = nil
local lastSentChar: number?   = nil
local loggedCoordsOnce        = false

local activeBlipId: number?       = nil
local activeBlipOwned: boolean?   = nil
local activeBlipIsFull: boolean?  = nil

local genBlockVol: number? = nil
local loggedVolErrOnce     = false
local wasNear150 = false
local wasNear75  = false
local tickCounter = 0

local recentPlayerVeh: string? = nil
local clearedNpcCount = 0

local lastPedHandle: string? = nil
local lastPedInv: number?    = nil
local syncBurstTicks = 24
local refreshedGarages: { [number]: boolean } = {}

local function try_call(name, sig, ...)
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

local function sync_owned_to_cpp(owned: boolean)
    if lastSentOwned == owned then return end
    lastSentOwned = owned
    try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", 0, if owned then SIG_OWNED_TRUE else SIG_OWNED_FALSE)
end

local function sync_zone_to_cpp(mask: number)
    if lastSentZone == mask then return end
    lastSentZone = mask
    try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", SIG_BLIP_ZONE, mask)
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

-- Save yuklemesi sonrasinda kilidi acilmis satilik garajlarin (orn. Store n' Bolt) harita/lejand kesfini senkronize eder
local function sync_vanilla_buyable_garages()
    local anyBlipReady = false
    for _, g in ipairs(VANILLA_BUYABLE_GARAGES) do
        local okS, sl = try_call("MISC::_GET_ASSIGNED_LOCATION_SLOT_ID", "u32,i32->i32", g.loc, -1)
        if okS and type(sl) == "number" and sl > 0 then
            anyBlipReady = true
            break
        end
    end

    if not anyBlipReady then
        return
    end

    for _, g in ipairs(VANILLA_BUYABLE_GARAGES) do
        local okU, isUnl = try_call("UNLOCK::UNLOCK_IS_UNLOCKED", "u32,i32->b", g.item, 0)
        if okU and isUnl == true then
            local okD, isDisc = try_call("MISC::_IS_DISCOVERED_CONTENT_LOCATION", "u32->b", g.loc)
            local okB, blipId = try_call("MISC::_GET_ASSIGNED_LOCATION_SLOT_ID", "u32,i32->i32", g.loc, -1)
            local hasBlip = (okB and type(blipId) == "number" and blipId > 0)

            if okD and isDisc == false then
                set_discovered_silent(g.loc, true)
                vise.log(string.format("[GARAJ28] GARAGE_SYNC %s (0x%08X) -> discovered", g.name, g.loc))
            elseif okD and isDisc == true and not hasBlip and not refreshedGarages[g.loc] then
                refreshedGarages[g.loc] = true
                set_discovered_silent(g.loc, false)
                set_discovered_silent(g.loc, true)
                vise.log(string.format("[GARAJ28] GARAGE_REFRESH %s (0x%08X) -> re-eval", g.name, g.loc))
            end
        end
    end
end

local function read_ped_coords(ped)
    local ok, c1, c2, c3 = try_call("ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, false)
    if not ok then
        if not loggedCoordsOnce then
            loggedCoordsOnce = true
            vise.log("[GARAJ28] COORDS HATA: " .. tostring(c1))
        end
        return nil, nil, nil
    end
    if type(c1) == "number" and type(c2) == "number" and type(c3) == "number" then
        return c1, c2, c3
    end
    if c1 ~= nil then
        local okX, vx = pcall(function() return c1.x or c1.X or c1[1] end)
        local okY, vy = pcall(function() return c1.y or c1.Y or c1[2] end)
        local okZ, vz = pcall(function() return c1.z or c1.Z or c1[3] end)
        if okX and okY and okZ and type(vx) == "number" and type(vy) == "number" and type(vz) == "number" then
            return vx, vy, vz
        end
    end
    if not loggedCoordsOnce then
        loggedCoordsOnce = true
        vise.log("[GARAJ28] COORDS TIPI: " .. type(c1) .. " -> " .. tostring(c1))
    end
    return nil, nil, nil
end

-- Katman 1: Motor car-generator hacim + AABB engelleme
local function ensure_npc_veh_block(clearExisting: boolean)
    if genBlockVol and genBlockVol > 0 then
        local okEx, exists = try_call("VOLUME::DOES_VOLUME_EXIST", "i32->b", genBlockVol)
        if not okEx or exists ~= true then
            genBlockVol = nil
        end
    end

    if not genBlockVol or genBlockVol <= 0 then
        local okV, vol = try_call(
            "VOLUME::_CREATE_VOLUME_BY_HASH",
            "u32,v3,v3,v3->i32",
            VOL_BOX_HASH,
            VOL_CX, VOL_CY, VOL_CZ,
            0.0, 0.0, 0.0,
            VOL_SX, VOL_SY, VOL_SZ
        )
        if okV and type(vol) == "number" and vol > 0 then
            genBlockVol = vol
            clearExisting = true
            vise.log("[GARAJ28] NPC arac engel hacmi OK vol=" .. tostring(vol))
        elseif not loggedVolErrOnce then
            loggedVolErrOnce = true
            vise.log("[GARAJ28] UYARI: CREATE_VOLUME_BY_HASH donus=" .. tostring(vol))
        end
    end

    try_call(
        "VEHICLE::SET_ALL_VEHICLE_GENERATORS_ACTIVE_IN_AREA",
        "v3,v3,b->",
        MIN_X, MIN_Y, MIN_Z,
        MAX_X, MAX_Y, MAX_Z,
        false
    )

    if genBlockVol and genBlockVol > 0 then
        try_call("VEHICLE::_SET_ALL_VEHICLE_GENERATORS_ACTIVE_WITHIN_VOLUME", "i32,b,b->", genBlockVol, false, false)
        if clearExisting then
            try_call("VEHICLE::_REMOVE_VEHICLES_FROM_GENERATORS_IN_VOLUME", "i32->", genBlockVol)
        end
    end
end

-- Tek bir aday araci guvenle kontrol edip yalnizca sahipsiz ambient NPC araciysa siler
local function try_delete_ambient_veh(vh: string, idx: number, curVeh: string?, lastVeh: string?)
    if vh == curVeh or vh == lastVeh or vh == recentPlayerVeh then return end
    local okEx, ex = try_call("ENTITY::DOES_ENTITY_EXIST", "h->b", vh)
    local okIsV, isV = try_call("ENTITY::IS_ENTITY_A_VEHICLE", "h->b", vh)
    if not (okEx and ex == true and okIsV and isV == true) then return end

    local okMis, isMission = try_call("ENTITY::IS_ENTITY_A_MISSION_ENTITY", "h->b", vh)
    local okSeat, seatFree = try_call("VEHICLE::IS_VEHICLE_SEAT_FREE", "h,i32->b", vh, -1)
    if okMis and isMission == false and okSeat and seatFree == true then
        try_call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "h,b,b->", vh, true, true)
        local b = make_handle_buffer(vh)
        try_call("ENTITY::DELETE_ENTITY", "buf->", b)
        clearedNpcCount += 1
        if clearedNpcCount <= 20 then
            vise.log(string.format("[GARAJ28] Slot#%d ambient NPC arac temizlendi (toplam=%d)", idx, clearedNpcCount))
        end
    end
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

-- Katman 2 (Hizli / sifir takilma): Native VEHICLE::GET_CLOSEST_VEHICLE ile 5 slotu tara
local function clear_ambient_npc_fast(ped: string)
    local curVeh, lastVeh = get_player_protected_vehs(ped)
    for idx, slot in ipairs(GARAGE_SLOTS) do
        local okF, veh = try_call(
            "VEHICLE::GET_CLOSEST_VEHICLE",
            "v3,f32,u32,i32->h",
            slot[1], slot[2], slot[3],
            3.2, 0, 71
        )
        if okF and is_valid_h(veh) then
            try_delete_ambient_veh(veh :: string, idx, curVeh, lastVeh)
        end
    end
end

local function cleanup_npc_veh_block()
    if genBlockVol and genBlockVol > 0 then
        try_call("VOLUME::DELETE_VOLUME", "i32->", genBlockVol)
        genBlockVol = nil
    end
end

local function remove_blip()
    if activeBlipId and activeBlipId ~= 0 then
        local b = buffer.create(4)
        buffer.writei32(b, 0, activeBlipId)
        try_call("MAP::REMOVE_BLIP", "buf->", b)
        try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", SIG_BLIP_CLEAR, 0)
        vise.log("[GARAJ28] BLIP silindi id=" .. tostring(activeBlipId))
    end
    activeBlipId = nil
    activeBlipOwned = nil
    activeBlipIsFull = nil
end

local function update_blip_full_badge(isFull: boolean)
    if not activeBlipId or activeBlipId == 0 or activeBlipOwned ~= true then return end
    if activeBlipIsFull == isFull then return end
    activeBlipIsFull = isFull
    if isFull then
        try_call("MAP::BLIP_ADD_MODIFIER", "i32,u32->b", activeBlipId, MOD_GARAGE_FULL)
    else
        try_call("MAP::BLIP_REMOVE_MODIFIER", "i32,u32->", activeBlipId, MOD_GARAGE_FULL)
    end
end

local function ensure_blip(owned: boolean)
    if activeBlipId and activeBlipId ~= 0 and activeBlipOwned == owned then
        local okEx, exists = try_call("MAP::DOES_BLIP_EXIST", "i32->b", activeBlipId)
        if okEx and exists == true then
            return
        end
        activeBlipId = nil
        activeBlipOwned = nil
        activeBlipIsFull = nil
    end

    remove_blip()

    local style = if owned then STYLE_OWNED else STYLE_FOR_SALE
    local okAdd, id = try_call("MAP::BLIP_ADD_FOR_COORDS", "u32,v3->i32", style, GX, GY, GZ)
    if okAdd and type(id) == "number" and id ~= 0 then
        -- Hem satilik hem sahiplenilmis durumda Pause Map + tum zoom seviyelerinde her zaman gorunur tut
        try_call("MAP::BLIP_ADD_MODIFIER", "i32,u32->b", id, MOD_ALWAYS_SHOW)
        -- 3 argumanli resmi imza (arg3=true aninda sprite'i render durumuna baglar)
        try_call("MAP::SET_BLIP_SPRITE", "i32,u32,b->", id, SPRITE_GARAGE, true)
        try_call("MAP::_BLIP_SET_TEXT_BY_HASH", "i32,u32->", id, LOC_OCEAN)
        activeBlipId = id
        activeBlipOwned = owned
        activeBlipIsFull = false
        vise.log(string.format(
            "[GARAJ28] BLIP olusturuldu id=%d | owned=%s | style=0x%08X",
            id, tostring(owned), style
        ))
    end
end

if type(vise.on_shutdown) == "function" then
    vise.on_shutdown(function()
        remove_blip()
        cleanup_npc_veh_block()
    end)
end

vise.on_tick(function(_dt)
    if not vise.native or not vise.native.available() then
        vise.wait(500)
        return
    end

    tickCounter += 1

    if not initDone then
        local okTxt, r = try_call("VISE::_TEXT_SET", "u32,str->b", LOC_OCEAN, "Ocean Beach Garage")
        try_call("MISC::_SET_DISCOVERED_CONTENT_LOCATION", "u32,b->", LOC_OCEAN, true)
        ensure_npc_veh_block(true)
        vise.log("[GARAJ28] INIT v1.0.2 | ISIM=" .. tostring(okTxt and r))
        initDone = true
    end

    local okPed, ped = pcall(vise.native.call, "PLAYER::PLAYER_PED_ID", "->h")
    if not okPed or not vise.native.handle_valid(ped) then
        vise.wait(500)
        return
    end

    -- Oyuncunun bindigi araci her tick takip et (calinip garaja getirilen araci korumak icin)
    local okCur, curVeh = try_call("PED::GET_VEHICLE_PED_IS_USING", "h,b->h", ped, false)
    if okCur and is_valid_h(curVeh) then
        recentPlayerVeh = curVeh :: string
    end

    local okIdx, pIdx = try_call("PLAYER::GET_PLAYER_INDEX", "->i32")
    if okIdx and type(pIdx) == "number" then
        local okCh, ch = try_call("PLAYER::_GET_PLAYER_CHARACTER_HASH", "i32->u32", pIdx)
        if okCh and type(ch) == "number" and ch ~= 0 then
            sync_char_to_cpp(ch)
        end
    end

    local px, py, pz = read_ped_coords(ped)
    if px ~= nil then
        local dx = px - GX
        local dy = py - GY
        local dist2d = math.sqrt(dx * dx + dy * dy)
        local mask = 0
        if dist2d <= 110.0 then mask = mask + 1 end
        if dist2d <= 50.0  then mask = mask + 2 end
        if dist2d <= 32.0 and math.abs(pz - 8.8) <= 4.5 then mask = mask + 4 end
        sync_zone_to_cpp(mask)

        local near150 = (dist2d <= 150.0)
        local near75  = (dist2d <= 75.0)
        if (near150 and not wasNear150) or (near75 and not wasNear75) then
            ensure_npc_veh_block(true)
            clear_ambient_npc_fast(ped)
        elseif near150 and (tickCounter % 16 == 0) then
            ensure_npc_veh_block(true)
        elseif dist2d <= 95.0 and (tickCounter % 4 == 0) then
            -- Surekli koruma yalnizca hizli native GET_CLOSEST_VEHICLE ile (takilmasiz)
            clear_ambient_npc_fast(ped)
        end

        wasNear150 = near150
        wasNear75  = near75

        if not loggedCoordsOnce then
            loggedCoordsOnce = true
            vise.log(string.format("[GARAJ28] COORDS OK (%.1f, %.1f, %.1f) dist=%.1f mask=%d", px, py, pz, dist2d, mask))
        end
    end

    local okInv, pedInv = try_call("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", "h->i32", ped)
    if not okInv or type(pedInv) ~= "number" or pedInv == 0 then
        vise.wait(400)
        return
    end

    -- Save degisimi / yeniden yukleme algilama
    if ped ~= lastPedHandle or pedInv ~= lastPedInv then
        lastPedHandle = ped
        lastPedInv = pedInv
        refreshedGarages = {}
        syncBurstTicks = 24
    end

    local ok27, q27 = try_call("INVENTORY::_INVENTORY_GET_ITEM_QUANTITY_WITH_ITEMID", "i32,u32,i32->i32", pedInv, PROP_ATLANTIC, 0)
    local ok28, q28 = try_call("INVENTORY::_INVENTORY_GET_ITEM_QUANTITY_WITH_ITEMID", "i32,u32,i32->i32", pedInv, PROP_OCEAN, 0)

    local n28 = if ok28 and type(q28) == "number" then q28 else -1
    if n28 >= 0 then
        local isOwned = (n28 > 0)
        if lastSentOwned ~= nil and lastSentOwned ~= isOwned then
            refreshedGarages = {}
            syncBurstTicks = 16
        end
        sync_owned_to_cpp(isOwned)
        ensure_blip(isOwned)

        -- Satilik garajlarin (Store n' Bolt vb.) harita ve lejand kesfini senkronize tut
        if syncBurstTicks > 0 then
            syncBurstTicks -= 1
            if (syncBurstTicks % 4) == 0 then
                sync_vanilla_buyable_garages()
            end
        elseif (tickCounter % 20) == 0 then
            sync_vanilla_buyable_garages()
        end

        -- Otopark Dolu (bit 12) ve tam dolu garaj rozeti (0xAAFEF267: yalnizca 5/5 arac parkliyken / 0 bos yer)
        if isOwned and (tickCounter % 2 == 0) then
            local okLot, rawLot = try_call("MISC::_GET_LOT_INDEX_OF_ESTATE", "u32,b->u32", LOC_OCEAN, false)
            if okLot and type(rawLot) == "number" then
                local freeSp = bit32.band(rawLot, 0xFF)
                local isFull = (freeSp == 0xFF)
                update_blip_full_badge(isFull)
            end
        end

        local st = string.format("PropQty(27=%s, 28=%d)", tostring(q27), n28)
        if st ~= lastState then
            lastState = st
            vise.log("[GARAJ28] DURUM | " .. st)
        end
    end

    vise.wait(250)
end)
