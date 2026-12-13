-- Angry Birds Seasons 6.6.2 (iPhone .ipa): the native services its scripts use that the older games do not have (NativePlatformScore, NativeCloudAssets,
-- NativeCloudPayment, NativeLocalDate, NativeLocalization). Matched against the iPhone exe; the online parts answer "not available".
local env = ...
local _G = _G
local none = function() end

local function module(fields)
    return setmetatable(fields or {}, {__index = function(_, k) return none end})
end
local function global(name, t)
    if rawget(_G, name) == nil then rawset(_G, name, t) end
    if rawget(env, name) == nil then rawset(env, name, rawget(_G, name)) end
end

-- 0x9db28 / 0x9db46: the numbers the exe computes from the device (the constructor stores 2 as the performance score)
global("NativePlatformScore", module({
    getPerformanceScore = function() return 2 end,
    getMemoryScore = function() return 2 end,
}))

-- the iPhone package has one script folder: the "common" one is the same
if rawget(env, "commonScriptPath") == nil then rawset(env, "commonScriptPath", rawget(env, "scriptPath")) end

-- 0x66258 readJSONToLuaTable(path): a JSON file of the data folder (config/quests/BirdJournalPages.json ...) as a table, nil when it is missing
global("readJSONToLuaTable", function(path, name)
    local t = env.abReadJson and env.abReadJson(path) or nil
    if t == nil and env.abReadJson and rawget(env, "scriptPath") then
        t = env.abReadJson(tostring(env.scriptPath):gsub("[/\\]*scripts[/\\]*$", "") .. "/" .. path)
    end
    if name then
        local g = rawget(env, "gamelua") or rawget(_G, "gamelua") or env
        g[name] = t
        if g ~= env then rawset(env, name, t) end
    end
    return t
end)
-- Localization: the strings table of the game is not read yet, the key stands in for the text.
global("NativeLocalization", module({ getString = function(key) return tostring(key) end }))
global("NativeLocalDate", module({}))
global("NativeCloudAssets", module({ isPackAccessible = function() return false end,
    getCloudDataVersionString = function() return "Cloud data: built-in" end }))   -- the credits page shows it under the version (no cloud packs here)
-- Payments: nothing can be bought here; the callbacks the game fills in are left alone.
global("NativeCloudPayment", module({
    PURCHASE_ERROR_NOT_ALLOWED = 1, PURCHASE_ERROR_UNKNOWN = 2, VOUCHER_ALREADY_HANDLED = 3,
    isInitialized = function() return true end, ready = function() return true end,
    hasAutomaticRestore = function() return false end, isPurchaseInProgress = function() return false end,
    isProductAvailableForPurchase = function() return false end, userHasNonConsumable = function() return false end,
    getAvailableProducts = function() return {} end, getLocalizedPrices = function() return {} end,
    getProductDatas = function() return {} end, getProductDescriptions = function() return {} end,
}))
-- the scripts of the game reach each other through "gamelua", the table of gamelogic.lua
if rawget(_G, "gamelua") == nil then rawset(_G, "gamelua", env) end
if rawget(env, "gamelua") == nil then rawset(env, "gamelua", rawget(_G, "gamelua")) end
-- Dynamic asset loading: load / release take the name of a load group (or a list of them) and open or close its sheets through the game's loadImages / releaseImages.
local function groupNames(names) if type(names) == "string" then return { names } end return names or {} end
global("dynamic", module({ totalmemory = function() return 0 end, getRequirements = function() return {} end,
    load = function(names) if type(env.loadImages) == "function" then env.loadImages(groupNames(names)) end end,
    release = function(names) if type(env.releaseImages) == "function" then env.releaseImages(groupNames(names)) end end }))
-- loadLoadList(resolution): the sheet list of images/<resolution>/loadlist.json becomes the global loadlist
local global_loadLoadList
global("loadLoadList", function(res)
    local root = tostring(env.scriptPath or ""):gsub("[/\\\\]*scripts[/\\\\]*$", "")
    local all = rawget(env, "loadlist")
    if type(all) ~= "table" then all = {}; rawset(env, "loadlist", all) end
    rawset(_G, "loadlist", all)
    local t = env.abReadJson and (env.abReadJson("images/" .. tostring(res) .. "/loadlist.json") or env.abReadJson(root .. "/images/" .. tostring(res) .. "/loadlist.json"))
    if type(t) == "table" then
        -- the game reads each entry as {file, type} (loadlist.lua); the json file names them
        for _, groups in pairs(t) do
            for _, items in pairs(groups) do
                for i, item in ipairs(items) do
                    -- type 2 marks a pixel-stream sheet: the exe opens those itself (the script's loop does nothing for them), so here they load like any sheet
                    if type(item) == "table" and item.filename ~= nil then
                        items[i] = { item.filename, item.type == 2 and (item.filename:find("%.compo%.json$") and 1 or 0) or item.type }
                    end
                end
            end
        end
        -- config/loadgroups/loadgroups.json names sets of groups (a theme's menu, "mainMenu"); a name a list lacks is read from there
        local sets = env.abReadJson and (env.abReadJson("config/loadgroups/loadgroups.json") or env.abReadJson(root .. "/config/loadgroups/loadgroups.json"))
        for _, groups in pairs(t) do
            setmetatable(groups, {__index = function(tbl, name)
                local out = {}
                local members = type(sets) == "table" and sets[name]
                if type(members) == "table" then
                    for _, member in ipairs(members) do
                        local items = rawget(tbl, member)
                        if type(items) == "table" then for _, item in ipairs(items) do out[#out + 1] = item end
                        else
                            -- the sheets shared by every picture size (THEME_*, INGAME_*, GROUNDS_*) are listed in images/common and read from there
                            local shared = rawget(all, "common")
                            if type(shared) ~= "table" and tostring(res) ~= "common" then global_loadLoadList("common"); shared = rawget(all, "common") end
                            items = type(shared) == "table" and tbl ~= shared and rawget(shared, member)
                            if type(items) == "table" then for _, item in ipairs(items) do out[#out + 1] = { "../common/" .. tostring(item[1]), item[2] } end end
                        end
                    end
                end
                return out
            end})
        end
        for k, v in pairs(t) do all[k] = v end
    end
    -- the cloud packs (<profile>_cloud) are downloaded in the retail game; their sheets that the data has are read from the profile's own folder (the sprite loaders below)
    local base = type(all[tostring(res):gsub("_cloud$", "")]) == "table" and all[tostring(res):gsub("_cloud$", "")]
    if base and rawget(all, tostring(res):gsub("_cloud$", "") .. "_cloud") == nil then
        local cloud = {}
        setmetatable(cloud, {__index = function(_, name)
            local out = {}
            for _, item in ipairs(base[name] or {}) do out[#out + 1] = item end
            return out
        end})
        rawset(all, tostring(res):gsub("_cloud$", "") .. "_cloud", cloud)
    end
    -- a cloud pack that was never downloaded has no list: nothing to load from it
    if getmetatable(all) == nil then setmetatable(all, {__index = function() return {} end}) end
    return all
end)
global_loadLoadList = env.loadLoadList
-- The Flash animations of the game (.anim files): loading, playing and drawing them is not done yet, so they answer "loaded" and show nothing.
-- (4.9) The flash animations (animation/FlashAnimation.lua): animations/<name>.anim.json played under a tag. Each file has a node tree (children) and
-- per action (comps[1].data.actions.<action>.clips) keyframed tracks per node: LinearFloat / LinearFloat2 are interpolated, the Discrete ones hold
-- their value until the next key; times are in seconds. A tag is drawn at the point, rotation and scale of flashAnimationSetAnimationParameters.
local flash = {}
local function flashFile(name)
    local root = tostring(rawget(env, "scriptPath") or ""):gsub("[/\\]*scripts[/\\]*$", "")
    local function read(n)
        local path = "animations/" .. n .. ".anim.json"
        return env.abReadJson and (env.abReadJson(path) or env.abReadJson(root .. "/" .. path)) or nil
    end
    -- FlashAnimation passes the animation's name (TELEPORTING_ANIMATION); its file is the name in lower case (teleporting_animation)
    return read(tostring(name)) or read(string.lower(tostring(name)))
end
local function flashTrack(tr, time)
    if tr == nil then return nil end
    local keys = tr.keyframes
    local prev = keys[1]
    for i = 2, #keys do
        local k = keys[i]
        if k[1] > time then
            if tr.type == "LinearFloat" then return prev[2] + (k[2] - prev[2]) * (time - prev[1]) / (k[1] - prev[1])
            elseif tr.type == "LinearFloat2" then
                local f = (time - prev[1]) / (k[1] - prev[1])
                return { prev[2][1] + (k[2][1] - prev[2][1]) * f, prev[2][2] + (k[2][2] - prev[2][2]) * f }
            end
            return prev[2]
        end
        prev = k
    end
    return prev and prev[2]
end
global("flashAnimationPreLoad", function(name) flashFile(name) end)
global("flashAnimationLoad", function(tag, name)
    local t = flashFile(name)
    if type(t) ~= "table" or t.children == nil or t.comps == nil then flash[tag] = nil return 0 end
    flash[tag] = { data = t, time = 0, speed = 1, playing = false, x = 0, y = 0, rotation = 0, sx = 1, sy = 1 }
    return 1
end)
global("flashAnimationStart", function(tag, action, mode)
    local a = flash[tag]
    if a == nil then return 0 end
    local act = a.data.comps[1].data.actions[action or "start"]
    if act == nil then return 0 end
    local clip
    for _, c in pairs(act.clips) do clip = c end
    local length = 0
    for _, tracks in pairs(clip.targets) do
        for _, tr in pairs(tracks) do for _, k in ipairs(tr.keyframes) do if k[1] > length then length = k[1] end end end
    end
    a.targets, a.length, a.time, a.mode, a.playing = clip.targets, length, 0, mode, true
    return length
end)
global("flashAnimationSeek", function(tag, time) local a = flash[tag] if a then a.time = time or 0 end end)
global("flashAnimationSetSpeed", function(tag, speed) local a = flash[tag] if a then a.speed = speed or 1 end end)
global("flashAnimationPauseToLast", function(tag) local a = flash[tag] if a then a.time, a.playing = a.length or 0, false end end)
global("flashAnimationStop", function(tag) local a = flash[tag] if a then a.playing = false end end)
global("flashAnimationStopAll", function() for _, a in pairs(flash) do a.playing = false end end)
global("flashAnimationClose", function(tag) flash[tag] = nil end)
global("flashAnimationCloseAll", function() flash = {} end)
global("flashAnimationSetShader", function(tag, shader) local a = flash[tag] if a then a.shader = shader end end)
global("flashAnimationSetTranslation", function(tag, x, y) local a = flash[tag] if a then a.x, a.y = x, y end end)
global("flashAnimationSetRotation", function(tag, r) local a = flash[tag] if a then a.rotation = r end end)
global("flashAnimationSetScale", function(tag, sx, sy) local a = flash[tag] if a then a.sx, a.sy = sx, sy or sx end end)
global("flashAnimationSetAnimationParameters", function(tag, x, y, r, sx, sy)
    local a = flash[tag]
    if a then a.x, a.y, a.rotation, a.sx, a.sy = x, y, r or 0, sx or 1, sy or sx or 1 end
end)
global("flashAnimationReplaceImage", function(tag, from, to)
    local a = flash[tag]
    if a then a.images = a.images or {} a.images[from] = to end
end)
global("updateFlashAnimation", function(dt)
    for _, a in pairs(flash) do
        if a.playing and a.length then
            a.time = a.time + (dt or 0) * a.speed
            if a.time >= a.length then
                if a.mode == "loop" and a.length > 0 then a.time = a.time % a.length else a.time, a.playing = a.length, false end
            end
        end
    end
end)
global("drawFlashAnimation", function(tag)
    local a = flash[tag]
    if a == nil or a.targets == nil then return end
    local res = rawget(_G, "res") or env.res
    local function node(name)
        local tr = a.targets[name] or {}
        local p, s = flashTrack(tr.translation, a.time) or { 0, 0 }, flashTrack(tr.scale, a.time) or { 1, 1 }
        return p[1], p[2], s[1], s[2], flashTrack(tr.rotation, a.time) or 0, flashTrack(tr.alpha, a.time) or 1, flashTrack(tr.sprite, a.time)
    end
    local function drawNode(n, px0, py0, psx, psy, pr, pa)
        local x, y, sx, sy, r, al, sprite = node(n.name)
        local c, s = math.cos(pr), math.sin(pr)
        local nx, ny = px0 + (x * psx) * c - (y * psy) * s, py0 + (x * psx) * s + (y * psy) * c
        local fsx, fsy, fr, fa = psx * sx, psy * sy, pr + r, pa * al
        sprite = sprite and a.images and a.images[sprite] or sprite
        if sprite and env.spriteExists and env.spriteExists(sprite) then
            local w, h = res.getSpriteBounds(sprite)
            local pvx, pvy = res.getSpritePivot(sprite)
            -- setRenderState turns about the point it is given, measured from where the sprite is drawn: the part's own pivot
            env.setRenderState(nx, ny, 1, 1, fr, pvx * fsx, pvy * fsy, fa)
            res.drawSprite(sprite, -pvx * fsx, -pvy * fsy, "LEFT", "TOP", w * fsx, h * fsy)
        end
        for _, ch in ipairs(n.children or {}) do drawNode(ch, nx, ny, fsx, fsy, fr, fa) end
    end
    if a.shader == "additiveBlending" and env.setBlendMode then env.setBlendMode("additive") end
    for _, root in ipairs(a.data.children) do drawNode(root, a.x, a.y, a.sx, a.sy, a.rotation, 1) end
    if a.shader == "additiveBlending" and env.setBlendMode then env.setBlendMode("normal") end
    env.setRenderState(0, 0, 1, 1, 0, 0, 0, 1)
end)
-- addFlashAnimation(animation, tag): the game's own scripts draw the animation (gamelogic.lua drawGame: animation:draw)
global("addFlashAnimation", function() return 0 end)
-- (4.6) 8.0.3's Flash animation player (AnimationWrapperNative): the animations load as empty ones that are never playing and draw nothing (like the placeholder above)
global("AnimationWrapperNative", module({
    loadFromBundle = function() return {} end, loadFromAppData = function() return {} end,
    isPlaying = function() return false end, containsEntity = function() return false end, getActions = function() return {} end,
    getEntityWorldBounds = function() return 0, 0, 0, 0 end, getEntityWorldTransform = function() return 0, 0, 0, 1, 1 end, playtimeCounter = function() return 0 end,
}))
-- config files the exe reads into globals before the scripts run
local dataRoot = tostring(rawget(env, "scriptPath") or ""):gsub("[/\\]*scripts[/\\]*$", "")
local function config(path) return env.abReadJson and (env.abReadJson("config/" .. path) or env.abReadJson(dataRoot .. "/config/" .. path)) end
global("g_new_achievements", config("quests/Achievements.json") or {})
-- native.* : the server time (not available offline, so the game falls back to the device clock), the Rovio shelf and the app rater
do
    local add = {
    TimeStamp = module({
        isTimeStampAvailable = function() return false end,
        getCurrentYear = function() return tonumber(os.date("%Y")) end,
        getCurrentMonth = function() return tonumber(os.date("%m")) end,
        getCurrentDay = function() return tonumber(os.date("%d")) end,
        getCurrentSecondsToNext = function() return 0 end,
        getSecondsToDate = function() return 0 end,
        checkIfDatePassed = function() return false end,
        getCurrentDate = function() return os.date("*t") end,
    }),
    RovioShelf = module({ isCapturingInput = function() return false end }),
    apprater = module({}),
    -- (4.6) Angry Birds 8.0.3 (same engine family): the files of the game folder, the Rovio account (nobody logged in), saved tables, the ads and
    -- the online services (offline answers)
    FileSystem = module({
        exists = function(path)
            if env.fileExists ~= nil and env.fileExists(path) == true then return true end
            return env.readDataFile ~= nil and env.readDataFile(path) ~= nil   -- a path from the data folder ("fonts/1024x768/FONT_BASIC.dat")
        end,
        TYPE_FILE = 1, TYPE_DIRECTORY = 2,
        -- enumerate(root, prefix, type, recursive) -> { [path] = true }: the files (or folders) under root, by their path from root with prefix in front
        enumerate = function(root, prefix, kind, recursive)
            local out = {}
            local function walk(dir, rel)
                for _, e in ipairs(env.listDataFolder and env.listDataFolder(dir) or {}) do
                    local p = (rel == "" and "" or rel .. "/") .. e.name
                    if (e.dir and kind == 2) or (not e.dir and kind ~= 2) then out[(prefix or "") .. p] = true end
                    if e.dir and recursive then walk(dir .. "/" .. e.name, p) end
                end
            end
            if type(root) == "string" and root:sub(1, 1) == "/" then root = dataRoot .. root end   -- "/blocks/categories": from the data folder
            walk(root, "")
            return out
        end,
    }),
    Account = module({ isLoggedIn = function() return false end, hasNickname = function() return false end, getAccountId = function() return "" end }),
    Storage = module({
        getLuaTable = function(name)
            local ok, t = pcall(function() return env.loadPersistentFileWrapper and env.loadPersistentFileWrapper(name .. ".lua") end)
            if ok and type(t) == "table" then return t[name] or t end
        end,
        setLuaTable = function(name, t)
            rawset(env, "__abStorage_" .. name, t)
            if env.savePersistentLuaFile then env.savePersistentLuaFile(name .. ".lua", "__abStorage_" .. name) end
        end,
    }),
    MathUtils = module({ isPointInRect = function(px, py, x, y, w, h)
        if type(px) == "table" then   -- isPointInRect({x, y}, {x, y, w, h, angle}): the 8.0.3 scripts give the rectangle by its centre (ImageButton.hitTest)
            local r = py or {}
            local dx, dy = px.x - (r.x or 0), px.y - (r.y or 0)
            local a = -(r.angle or 0)
            if a ~= 0 then dx, dy = dx * math.cos(a) - dy * math.sin(a), dx * math.sin(a) + dy * math.cos(a) end
            local hw, hh = (r.w or r.width or 0) / 2, (r.h or r.height or 0) / 2
            return dx >= -hw and dx <= hw and dy >= -hh and dy <= hh
        end
        return px >= x and px <= x + w and py >= y and py <= y + h
    end }),
    Ads = module({}),
    ModernLeague = module({ isLoggedIn = function() return false end, getTimeStamp = function() return os.time() end,
        getBoosterTimeLeft = function() return { seconds = 0, minutes = 0, hours = 0, days = 0 } end,
        timeToMidnight = function()   -- the time left in the league's day (UTC midnight), {hours, minutes, seconds}
            local t = os.time(); local left = 86400 - (t % 86400)
            return { hours = math.floor(left / 3600), minutes = math.floor(left % 3600 / 60), seconds = left % 60 }
        end,
        getTimeDiffSeconds = function(a, b) return (a or 0) - (b or 0) end, isConnectedToFacebook = function() return false end, getAccountId = function() return "" end,
        getServerEnvironment = function() return "offline" end }),   -- (4.7) the QA page shows it as "Server: ..."; there is no league server here
    -- (4.6) the gems, coins, power-ups and boosters the player holds. The exe keeps them in its own store; here they are kept in the
    -- game's saved settings (settings.abIGC / settings.abBoosters), so a free sample or a reward is still there next time
    IngameCurrency = module((function()
        local function store(key)
            local st = rawget(env, "settings")
            if type(st) ~= "table" then st = {} rawset(env, "abIGCFallback", rawget(env, "abIGCFallback") or st) st = env.abIGCFallback end
            if type(st[key]) ~= "table" then st[key] = {} end
            return st[key]
        end
        return {
            getIGCValue = function(name) return tonumber(store("abIGC")[tostring(name)]) or 0 end,
            addIGCValue = function(name, amount) local t = store("abIGC") name = tostring(name) t[name] = math.max(0, (tonumber(t[name]) or 0) + (tonumber(amount) or 0)) return t[name] end,
            getBoosterValue = function(name) return tonumber(store("abBoosters")[tostring(name)]) or 0 end,
            addBoosterValue = function(name, amount) local t = store("abBoosters") name = tostring(name) t[name] = math.max(0, (tonumber(t[name]) or 0) + (tonumber(amount) or 0)) return t[name] end,
            isEmblemUnlocked = function(name) return store("abEmblems")[tostring(name)] == true end,
            unlockEmblem = function(name) store("abEmblems")[tostring(name)] = true end,
            justSync = function() end,
        }
    end)()),
    SpecialOffer = module({}), RovioChannel = module({}), Payment = module({}), GamerServices = module({}), Notifications = module({}),
    Cloud = module({}), AssetDownloader = module({}), Analytics = module({}), DailyChallenge = module({}), UniformBSplineManager = module({}),
    RenderableObjects = module({}), ProductSource = module({}),
}
    local n = rawget(_G, "native") or rawget(env, "native")
    if type(n) ~= "table" then n = {}; rawset(_G, "native", n); rawset(env, "native", n) end
    for k, v in pairs(add) do if rawget(n, k) == nil then rawset(n, k, v) end end
    -- (4.6) 8.0.3: the plain functions of native, and an empty service for any other name (its calls do nothing)
    if rawget(n, "loadLuaScript") == nil then rawset(n, "loadLuaScript", function(path) return env.loadLuaFile and env.loadLuaFile(path) end) end
    if rawget(n, "logInfo") == nil then rawset(n, "logInfo", none) end
    if rawget(n, "getTimeStamp") == nil then rawset(n, "getTimeStamp", function() return os.time() end) end
    if getmetatable(n) == nil then setmetatable(n, {__index = function(t, k) local m = module({}) rawset(t, k, m) return m end}) end
end
-- Natives of the exe that draw or manage things this engine does not have yet answer "nothing to do" (drawing) or the offline answer.
for _, name in ipairs({"changeObjectZLayer", "drawGameWorldSprite", "drawPigDaysVignette", "drawScreenParticlesWithId", "drawSpriteColoured", "drawSpriteCut",
        "setSpotlightDim", "setSpotlightLimits", "setSpotlightPosition", "setThemeLayerTags",
        "printAutomation", "logVerbose", "showAlert", "setLoadingScreenActive", "startLoading", "postLoadLevel",
        "printloaded", "releaseTextGroup", "handleVersionUpdate", "cancelOperations", "cancelPackOperation", "syncInstallPack", "packStep",
        "refreshRovioCloudManager", "openPrivacyPage", "resetGameSettings", "resetUserData", "registerProductReferencePrice", "native_stopURLThread",
        "validateProductDatas", "releaseInGame"}) do
    global(name, none)
end
-- createNonPhysical(name, sprite, x, y, width, height, zOrder): a picture that sits in the world without taking part in the physics
global("createNonPhysical", function(name, sprite, x, y, w, h, z)
    env.createBox(name, sprite, x, y, w, h, 0, 0, 0, false, false, z or 0)
    if type(env.setStatic) == "function" then env.setStatic(name, true) end
end)
global("getThemesLayerTags", function() return {} end)
global("setThemeWithCrossFade", function(...) if rawget(_G, "setTheme") then return _G.setTheme(...) end end)
global("hasCloudDirForPack", function() return false end)
global("isDownloading", function() return false end)
global("isLoadgroupLoaded", function() return true end)
global("isPackInstalled", function() return true end)
global("getPackProgress", function() return 1 end)
global("hasUnlockDates", function() return false end)
global("isUsingCheatTime", function() return false end)
global("native_isURLThreadRunning", function() return false end)
global("getEpoch", function() return os.time() end)
global("getDateAfterSeconds", function(s) return os.date("*t", os.time() + (s or 0)) end)
global("checkForFile", function(path) return rawget(_G, "doesFileExist") ~= nil and _G.doesFileExist(path) or false end)
global("compareVersions", function(a, b)
    local function parts(v) local t = {} for n in tostring(v or ""):gmatch("%d+") do t[#t + 1] = tonumber(n) end return t end
    local x, y = parts(a), parts(b)
    for i = 1, math.max(#x, #y) do
        local p, q = x[i] or 0, y[i] or 0
        if p ~= q then return p < q and -1 or 1 end
    end
    return 0
end)
global("loadTextGroup", function() return true end)
-- a few menu scripts use the basic functions by their bare names
for _, name in ipairs({"setmetatable", "getmetatable", "pairs", "ipairs", "next", "type", "tostring", "tonumber", "rawget", "rawset", "rawequal",
        "select", "unpack", "pcall", "xpcall", "error", "assert", "math", "string", "table", "os"}) do
    if rawget(env, name) == nil and rawget(_G, name) ~= nil then rawset(env, name, rawget(_G, name)) end
end
-- the game's iOS profile of the iPhone data (480x320 and 1024x768 images, 960x640 fonts)
rawset(env, "deviceModel", "iphone")
-- setTheme takes the theme's table in this game (blockTable.themes.themeNN); the engine's native wants its name
do
    local original = rawget(env, "setTheme") or rawget(_G, "setTheme")
    if original then
        local function nameOf(t)
            local themes = rawget(env, "blockTable") and env.blockTable.themes
            if type(themes) == "table" then for k, v in pairs(themes) do if v == t then return k end end end
            return t.name or t.themeName
        end
        local function wrapped(t, ...)
            if type(t) == "table" then t = nameOf(t) or "" end
            -- (4.6) the theme's layer pictures are opened first: a theme whose load list names a sheet that is not in the data
            -- (THEME_ML_EXTRA: THEME_MIGHTYLEAGUE_EXTRA_PNG_1) had none of its layers made, and the level showed its plain colour
            local themes = rawget(env, "blockTable") and env.blockTable.themes
            local th = type(themes) == "table" and themes[t]
            if type(th) == "table" and type(env.res) == "table" and env.res.getSpriteBounds then
                for _, key in ipairs({"bgLayers", "fgLayers", "layers"}) do
                    for _, layer in pairs(type(th[key]) == "table" and th[key] or {}) do
                        if type(layer) == "table" and type(layer[2]) == "string" then pcall(env.res.getSpriteBounds, "", layer[2]) end
                    end
                end
            end
            return original(t, ...)
        end
        rawset(env, "setTheme", wrapped)
        rawset(_G, "setTheme", wrapped)
    end
end
-- the graphics groups of the theme that is loaded (the exe starts with none)
global("currentGFXSet", {})
-- createAudioFromLua(path, stream, clipName): the engine's res.createAudio(file, name) does the same
global("createAudioFromLua", function(path, stream, name)
    local r = rawget(env, "res") or rawget(_G, "res")
    if r and r.createAudio then pcall(r.createAudio, path, name) end
end)

-- the iPhone data keeps its images directly under images/<profile> and fonts under fonts/
rawset(env, "imagePath", "images")
rawset(env, "fontPath", "fonts")

-- images/<profile>_cloud/<file>: the cloud folder is not in the data, so the file is read from images/<profile>/
do
    local r = rawget(env, "res") or rawget(_G, "res")
    if type(r) == "table" then
        for _, fn in ipairs({"createSpriteSheet", "createCompoSpriteSet"}) do
            local original = r[fn]
            if type(original) == "function" then
                r[fn] = function(path, ...) return original((tostring(path):gsub("(/[^/]+)_cloud/", "%1/")), ...) end
            end
        end
    end
end

-- loadLevel(file, ""): the levels of this game are JSON files (encrypted like its scripts); the table they hold becomes the global loadedObjects the scripts build the level from
do
    local nativeLoadLevel = rawget(env, "loadLevel") or rawget(_G, "loadLevel")
    rawset(env, "loadLevel", function(file, ...)
        local name = tostring(file)
        if not name:find("%.json$") then name = name .. ".json" end
        local level = env.abReadJson and env.abReadJson((name:gsub("^/", "")))
        if type(level) ~= "table" then return nativeLoadLevel and nativeLoadLevel(file, ...) or false end
        rawset(env, "loadedObjects", level)
        -- the exe opens the in-game sheet groups and the level's theme while it loads a level
        if type(env.loadImages) == "function" then
            local groups = { "ingame", "ingameMasks", "questItemsAndHats" }
            if type(level.theme) == "string" then groups[#groups + 1] = level.theme end
            env.loadImages(groups)
        end
        return true
    end)
end

-- (4.6) Angry Birds 8.0.3: the exe reads three config archives at start (0x10009d7f4) into globals: ShopLayoutTable (layout_config's shopLayouts),
-- IGCItemInfo (igc_config's IGCItemInfo) with IGCKeyNames (its item names in the file's order), and EmblemConfig (emblem_config)
if env.abReadJson then
    local function cfgJson(name) return env.abReadJson("config/" .. name) or env.abReadJson(dataRoot .. "/config/" .. name) end
    local layout, igc, emblem = cfgJson("layout_config.zip"), cfgJson("igc_config.zip"), cfgJson("emblem_config.zip")
    if type(layout) == "table" then global("ShopLayoutTable", layout.shopLayouts) end
    if type(emblem) == "table" then global("EmblemConfig", emblem) end
    if type(igc) == "table" and type(igc.IGCItemInfo) == "table" then
        global("IGCItemInfo", igc.IGCItemInfo)
        -- the names in the order the file gives them: the keys two levels deep in the text
        local names, text = {}, env.readDataFile and (env.readDataFile("config/igc_config.zip") or env.readDataFile(dataRoot .. "/config/igc_config.zip"))
        if text then
            local depth, i, n = 0, 1, #text
            while i <= n do
                local c = text:sub(i, i)
                if c == '"' then
                    local j = text:find('"', i + 1, true)
                    if not j then break end
                    if depth == 2 and text:find("^%s*:", j + 1) then names[#names + 1] = text:sub(i + 1, j - 1) end
                    i = j
                elseif c == "{" or c == "[" then depth = depth + 1
                elseif c == "}" or c == "]" then depth = depth - 1 end
                i = i + 1
            end
        end
        if #names == 0 then for k in pairs(igc.IGCItemInfo) do names[#names + 1] = k end table.sort(names) end
        global("IGCKeyNames", names)
    end
end
-- (4.6) 8.0.3: the exe reads starTable from scripts/starLimits.lua (one global per level: silverScore, goldScore, eagleScore) before gamelogic.lua
-- gives it Statistics.getDefaultStarLimit as its __index. Without it every finished level counted stars against a missing entry.
if rawget(env, "starTable") == nil then
    local t = {}
    local base = rawget(env, "commonScriptPath") or rawget(_G, "commonScriptPath")
    local load = rawget(_G, "abNativeLoadLuaTable") or rawget(env, "abNativeLoadLuaTable")
    if base and load then pcall(load, base .. "/starLimits.lua", t) end
    rawset(env, "starTable", t)
end
-- (4.6) 8.0.3: the remote configuration's default copy (config/remote_configuration_default.zip), which AppConfigHandler (0x10002d000 ...) gives the scripts as
-- remoteConfigTable, with the names the scripts read (video_rewards as videoRewardConfiguration), and newPlayerRules = { enableEpisodes = true }
if env.abReadJson and rawget(env, "remoteConfigTable") == nil then
    local rc = env.abReadJson("config/remote_configuration_default.zip") or env.abReadJson(dataRoot .. "/config/remote_configuration_default.zip")
    if type(rc) == "table" then
        rc.videoRewardConfiguration = rc.videoRewardConfiguration or rc.video_rewards
        rc.VariousRules = rc.VariousRules or {}
        global("remoteConfigTable", rc)
    end
end
if rawget(env, "newPlayerRules") == nil then rawset(env, "newPlayerRules", { enableEpisodes = true }) end
-- (4.6) 8.0.3's theme and camera services (ThemeSystem, CameraNative): the engine's own theme and camera calls
local function call(name, ...) local f = rawget(env, name) or rawget(_G, name) if type(f) == "function" then return f(...) end end
-- (4.8) addSecondsToTime(time, seconds): the time table (year, month, day, hour, minutes, seconds; as getCurrentTime gives) that many seconds later,
-- a new table (the 6.6.2 exe registers it beside getTimeDifference; quests, power-up timers and the event dates use it)
if rawget(env, "addSecondsToTime") == nil then
    global("addSecondsToTime", function(t, s)
        t = type(t) == "table" and t or {}
        local n = os.time({ year = t.year or 1970, month = t.month or 1, day = t.day or 1, hour = t.hour or 0, min = t.minutes or 0, sec = t.seconds or 0 }) + (tonumber(s) or 0)
        local d = os.date("*t", n)
        return { year = d.year, month = d.month, day = d.day, hour = d.hour, minutes = d.min, seconds = d.sec }
    end)
end
-- (4.8) Payment: the exe's global table that the store script (5.x iap_new.lua) hangs its callbacks on (_G.Payment.onPaymentProviderSelected ...); nothing calls them offline
if rawget(env, "Payment") == nil then global("Payment", {}) end
-- (4.8) ServerTime: 5.x's server clock (offers, events); offline it is not available and every time is the device's
if rawget(env, "ServerTime") == nil then global("ServerTime", module({
    isServerTimeAvailable = function() return false end, isAvailable = function() return false end,
    getServerTime = function() return os.time() end, getTime = function() return os.time() end, getCurrentTime = function() return os.time() end,
    getTimeZoneOffset = function() return 0 end,
})) end
-- (4.8) RovioAccount: 5.x reads the Rovio account from the global table (_G.RovioAccount) in its save wrapper; nobody is logged in, as with native.Account
if rawget(env, "RovioAccount") == nil then global("RovioAccount", rawget(rawget(env, "native") or {}, "Account") or module({ isLoggedIn = function() return false end })) end
local layerOffsets = {}
global("ThemeSystem", module({
    setTheme = function(...) return call("setTheme", ...) end,
    drawBackground = function(...) return call("drawBackgroundNative", ...) end,
    drawForeground = function(...) return call("drawForegroundNative", ...) end,
    setThemeLayerColour = function(...) return call("setThemeLayerTintColour", ...) end,
    -- (4.8) getThemeLayerOffset(index, isBg) returns { x, y }, the offset setThemeLayerOffset(index, isBg, x, y) last gave that layer (0, 0 at first);
    -- the level effects keep it as the layer's originalOffset and move the water and foam of a theme from it
    getThemeLayerOffset = function(i, bg) local o = layerOffsets[(bg and "b" or "f") .. tostring(i)] return { x = o and o.x or 0, y = o and o.y or 0 } end,
    setThemeLayerOffset = function(i, bg, x, y) layerOffsets[(bg and "b" or "f") .. tostring(i)] = { x = x or 0, y = y or 0 } end,
    -- createThemeSprite(name, sprite, x, y, speedX, scaleX, scaleY, angle, layer): 8.0.3 gives speedX before the scale; the engine's takes it after the angle
    createThemeSprite = function(name, sprite, x, y, speedX, sx, sy, angle, layer) return call("createThemeSprite", name, sprite, x, y, sx or 1, sy or 1, angle or 0, speedX or 0, layer or 0) end,
    modifyThemeSprite = function(...) return call("modifyThemeSprite", ...) end,
    removeThemeSprite = function(...) return call("removeThemeSprite", ...) end,
}))
-- (4.6) 8.0.3: drawSpriteWithShader(sprite, x, y, shaderName [, r, g, b, a]): a UI picture through one of the exe's GL shaders (the grey of a
-- locked league tile, a colour shade). The engine has no such shaders: the picture is drawn plainly, where the caller's render state puts it.
global("drawSpriteWithShader", function(sprite)
    if type(env.res) == "table" and env.res.drawSprite then env.res.drawSprite("", sprite, 0, 0, "HPIVOT", "VPIVOT") end
end)
-- (4.6) 8.0.3: shortenString(text, maxCharacters): a player name cut to maxCharacters (UTF-8 characters) with "..." after it when longer
global("shortenString", function(text, n)
    text = tostring(text or ""); n = tonumber(n) or 0
    local chars = {}
    for c in text:gmatch("[%z\1-\127\194-\244][\128-\191]*") do chars[#chars + 1] = c end
    if #chars <= n then return text end
    return table.concat(chars, "", 1, n) .. "..."
end)
-- (4.6) 8.0.3: raycast(x1, y1, x2, y2) -> hit, name, px, py: the first object on the line from the first point to the second (physics units),
-- as PhysicsQueries.predictBirdImpactPosition steps a shot bird's path with it. Objects that touch nothing (collider type 9, the decorations) are not hit.
global("raycast", function(x1, y1, x2, y2)
    local r = type(env.getRayCastedObjects) == "function" and env.getRayCastedObjects({x1 = x1, y1 = y1, x2 = x2, y2 = y2}) or {}
    local best
    for i = 1, #r, 6 do
        local t = type(env.getColliderType) == "function" and env.getColliderType(r[i]) or 0
        if t ~= 9 and (best == nil or r[i + 5] < r[best + 5]) then best = i end
    end
    if best == nil then return false, nil, x2, y2 end
    return true, r[best], r[best + 1], r[best + 2]
end)
-- (4.6) 8.0.3: createLuaAssetRenderer(owner, sprite, z) -> id: a sprite in the world that the scripts move by hand (the white puffs of a shot
-- bird's trajectory, LuaAssetAnimation's frames). owner.luaAssetRenderer gets the renderer: position (world pixels), angle, visible, alpha,
-- scaleX / scaleY and setSprite(name). They are drawn before the world's objects (under the birds and blocks), the lowest z first; disposeLuaAssetRenderer(id) removes one.
local assetRenderers, nextAssetRenderer = {}, 0
global("createLuaAssetRenderer", function(owner, sprite, z)
    nextAssetRenderer = nextAssetRenderer + 1
    local r = {position = {x = 0, y = 0}, angle = 0, visible = true, alpha = 1, scaleX = 1, scaleY = 1, sprite = sprite, z = tonumber(z) or 0, id = nextAssetRenderer}
    r.setSprite = function(name) r.sprite = name end
    if type(owner) == "table" then owner.luaAssetRenderer = r end
    assetRenderers[nextAssetRenderer] = r
    return nextAssetRenderer
end)
global("disposeLuaAssetRenderer", function(id) if type(id) == "table" then id = id.id end if id then assetRenderers[id] = nil end end)
global("initLuaAssetRenderer", none)
do
    local engine = env.engine or _G.engine
    if engine and engine.on then
        engine.on("drawGameBefore", function()   -- under the world's objects: the puffs pass behind the bird and the blocks
            local cs = rawget(env, "cameraSystem")
            if type(cs) ~= "table" or type(env.res) ~= "table" or type(env.res.drawSprite) ~= "function" or next(assetRenderers) == nil then return end
            local list = {}
            for _, r in pairs(assetRenderers) do if r.visible ~= false and r.sprite and r.position then list[#list + 1] = r end end
            table.sort(list, function(a, b) if a.z ~= b.z then return a.z < b.z end return a.id < b.id end)
            local left, top, zoom = cs:getScreenLeftForRendering(), cs:getScreenTopForRendering(), cs:getZoomScale()
            for _, r in ipairs(list) do
                local x, y = tonumber(r.position.x) or 0, tonumber(r.position.y) or 0
                env.setRenderState(-left, -top, zoom, zoom, tonumber(r.angle) or 0, x, y, tonumber(r.alpha) or 1)
                env.res.drawSprite(r.sprite, x, y)
            end
            env.setRenderState(0, 0, 1, 1, 0, 0, 0, 1)
        end)
    end
end
-- (4.6) 8.0.3: a ground block's texture is the name in its objects.world entry (dynamicassets.lua gives the static ground the theme's
-- GROUNDS_THEME_..._1); the exe reads it from there. Its levels are built by ModeSystem, not the engine's level loader, so the entries are
-- looked at each frame: one not passed on yet gets setTexture once.
do
    local engine = env.engine or _G.engine
    if engine and engine.on then
        local done, world = {}, nil
        local setObjectScale = rawget(env, "setScale") or rawget(_G, "setScale")   -- the engine's setScale(name, sx, sy), kept before the scripts load
        engine.on("update", function()
            if type(rawget(env, "ModeSystem")) ~= "table" or type(rawget(env, "objects")) ~= "table" or type(env.setTexture) ~= "function" then return end
            local w = env.objects.world
            if type(w) ~= "table" then return end
            if w ~= world then world = w done = {} end
            for name, o in pairs(w) do
                if type(o) == "table" and done[name] == nil then
                    done[name] = true
                    if type(o.texture) == "string" and o.texture ~= "" then pcall(env.setTexture, name, o.texture) end
                    -- the level's scaleX / scaleY are the picture's size too (a cast shadow squashed to a small blob, a grass tuft made
                    -- shorter): the exe draws every object at them
                    if tonumber(o.z_order) and type(env.setObjectZOrder) == "function" then pcall(env.setObjectZOrder, name, tonumber(o.z_order)) end
                    local sx, sy = tonumber(o.scaleX), tonumber(o.scaleY)
                    if (sx or sy) and setObjectScale then pcall(setObjectScale, name, sx or 1, sy or sx or 1) end
                end
            end
        end)
    end
end
-- (4.6) 8.0.3's options.lua turns on g_touchScreenGestures (the phone's two-finger zoom). The same scripts have a mouse handler
-- (PCCameraInputHandler: drag to pan, the wheel zooms, the arrow keys jump between views) that CameraSystem uses when it is off
do
    local engine = env.engine or _G.engine
    if engine and engine.on then
        engine.on("update", function()
            if rawget(env, "g_touchScreenGestures") and type(rawget(env, "ModeSystem")) == "table" then rawset(env, "g_touchScreenGestures", false) end
        end)
    end
end
global("CameraNative", module({
    setCameraTopLeft = function(x, y) return call("setTopLeft", x, y) end,
    setCameraZoomScale = function(s) return call("setWorldScale", s) end,
    drawGame = function(...) return call("drawGameNative", ...) end,   -- the world: blocks, birds and pigs (the engine's drawGameNative)
}))
-- (4.6) 8.0.3: the coordinate conversions are the exe's in this game (the older games define them in gamelogic.lua, with the same arithmetic)
local function p2w() return tonumber(rawget(env, "physicsToWorld")) or 20 end
-- the camera: 8.0.3 keeps it in the exe (CameraNative), so the engine's own camera is read (getCamera: left, top, zoom)
local function scr()
    if type(env.getCamera) == "function" then local x, y = env.getCamera() if x then return {left = x, top = y} end end
    local s = rawget(env, "screen") return type(s) == "table" and s or {left = 0, top = 0}
end
local function ws()
    if type(env.getCamera) == "function" then local _, _, z = env.getCamera() if tonumber(z) and z > 0 then return z end end
    return tonumber(rawget(env, "worldScale")) or 1
end
global("worldToPhysicsTransform", function(x, y) local k = 1 / p2w() return x * k, y * k end)
global("physicsToWorldTransform", function(x, y) local k = p2w() return x * k, y * k end)
global("worldToScreenTransform", function(x, y) local s = scr() return (x - (s.left or 0)) * ws(), (y - (s.top or 0)) * ws() end)
global("screenToWorldTransform", function(x, y) local s = scr() return x / ws() + (s.left or 0), y / ws() + (s.top or 0) end)
global("physicsToScreenTransform", function(x, y) return env.worldToScreenTransform(env.physicsToWorldTransform(x, y)) end)
global("screenToPhysicsTransform", function(x, y) return env.worldToPhysicsTransform(env.screenToWorldTransform(x, y)) end)
-- (4.6) 8.0.3 gives each object a renderer of its own; the engine draws the objects' sprites itself, so making one is nothing to do
global("createRendererForGameObject", none)
global("createMaskRenderer", none)   -- the masked ground pieces: drawn by the engine from their sprites like any object
-- each takes one distance or an x and a y (DragHandler: screenToWorldDistance(dx, dy) -> dx, dy)
local function both(k, a, b) if b == nil then return a * k end return a * k, b * k end
global("screenToWorldDistance", function(a, b) return both(1 / ws(), a, b) end)
global("worldToScreenDistance", function(a, b) return both(ws(), a, b) end)
global("physicsToWorldDistance", function(a, b) return both(p2w(), a, b) end)
global("worldToPhysicsDistance", function(a, b) return both(1 / p2w(), a, b) end)
global("setObjectBodyStatic", function(name) return call("setStatic", name, true) end)
global("setObjectBodyDynamic", function(name) return call("setStatic", name, false) end)
-- (4.6) 8.0.3's dynamic assets: createDynamicHandler("dynamic") makes the handler that dynamicassets.lua and the menus ask for sprite groups by
-- key (dynamic/default.lua gives each key its groups through addreq: "ingame" is INGAME with INGAME_MASKS, INGAME_GROUNDS and the rest). The
-- exe's handler streams them; here a key's groups are loaded with the game's own loadAssets (kept from before dynamicassets.lua replaces it)
-- the first time it is asked for, and stay loaded (releasing is not needed with the memory of a computer).
global("createDynamicHandler", function(name)
    local loadGroups = rawget(env, "loadAssets")
    local D = { sets = {}, queued = {}, loaded = {} }
    local function groupsOf(key)
        if type(key) == "table" then local out = {} for _, k in ipairs(key) do for _, g in ipairs(groupsOf(k)) do out[#out + 1] = g end end return out end
        local s = D.sets[key]
        if type(s) == "table" then return s end
        return { key }      -- a group's own name
    end
    -- a name that is no group of the image folders' load lists is a sprite: the exe streams such sprites one by one from their sheets; here
    -- the sheets of the in-game folder (AssetGroup.base: INGAME, INGAME_MASKS, INGAME_GROUNDS ...) are loaded instead, which hold them all
    local function isGroup(g)
        local ll = type(rawget(env, "this")) == "table" and env.this.loadlist
        if type(ll) ~= "table" then return true end
        for _, folder in pairs(ll) do if type(folder) == "table" and rawget(folder, g) ~= nil then return true end end
        return false
    end
    -- which sheet holds a sprite: read once from every .sheet.json of the image folders (their frames' names)
    local spriteSheet
    function D.sheetOfSprite(sprite)
        if spriteSheet == nil then
            spriteSheet = {}
            local root = tostring(env.imagePath or "images")
            for _, dir in ipairs(env.listDataFolder and env.listDataFolder(root) or {}) do
                if dir.dir then
                    for _, f in ipairs(env.listDataFolder(root .. "/" .. dir.name) or {}) do
                        if not f.dir and f.name:find("%.sheet%.json$") then
                            local path = root .. "/" .. dir.name .. "/" .. f.name
                            local j = env.abReadJson(path)
                            for _, fr in ipairs(type(j) == "table" and type(j.frames) == "table" and j.frames or {}) do
                                if type(fr) == "table" and fr.filename and spriteSheet[fr.filename] == nil then spriteSheet[fr.filename] = path end
                            end
                        end
                    end
                end
            end
        end
        return spriteSheet[sprite]
    end
    local sheetsLoaded = {}
    function D.filesNamed(file)
        local out, root = {}, tostring(env.imagePath or "images")
        for _, dir in ipairs(env.listDataFolder and env.listDataFolder(root) or {}) do
            if dir.dir then
                for _, f in ipairs(env.listDataFolder(root .. "/" .. dir.name) or {}) do
                    if not f.dir and f.name == file then out[#out + 1] = root .. "/" .. dir.name .. "/" .. f.name end
                end
            end
        end
        return out
    end
    function D.sheetsOfGroup(group)
        D.sheetOfSprite("")   -- reads the folders once
        local out, root = {}, tostring(env.imagePath or "images")
        for _, dir in ipairs(env.listDataFolder and env.listDataFolder(root) or {}) do
            if dir.dir then
                for _, f in ipairs(env.listDataFolder(root .. "/" .. dir.name) or {}) do
                    if not f.dir and f.name:sub(1, #group + 1) == group .. "_" and f.name:find("%.sheet%.json$") then out[#out + 1] = root .. "/" .. dir.name .. "/" .. f.name end
                end
            end
        end
        return out
    end
    -- a compo sprite file and the sheets of the pictures its compo sprites are made of (BTN_EP2 is BTN_EP2_BACKGROUND from the episode
    -- cards' sheet plus BTN_EP2_TEXT, the title, from LEVELSELECTION_SHEET_2): the exe loads a compo sprite's parts with it
    local function loadCompo(path)
        if sheetsLoaded[path] or not (env.res and env.res.createCompoSpriteSet) then return false end
        sheetsLoaded[path] = true
        local ok, j = pcall(env.abReadJson, path)
        local function walk(t)
            if type(t) ~= "table" then return end
            if type(t.sprites) == "table" then
                for _, part in ipairs(t.sprites) do
                    local sheet = type(part) == "table" and part.name and D.sheetOfSprite(part.name)
                    if sheet and not sheetsLoaded[sheet] and env.res.createSpriteSheet then sheetsLoaded[sheet] = true pcall(env.res.createSpriteSheet, sheet) end
                end
            else
                for _, v in pairs(t) do walk(v) end
            end
        end
        if ok then walk(j) end
        pcall(env.res.createCompoSpriteSet, path)   -- after its parts' sheets: a compo sprite takes its parts as they are when it is made
        return true
    end
    local function loadList(list)
        local todo = {}
        for _, g in ipairs(list) do
            if type(g) == "string" and g:find("%.sheet%.json$") then
                -- a sheet asked for by its file (dynamicassets.lua queues the theme's ground texture so: GROUNDS_THEME_..._1.sheet.json)
                for _, path in ipairs(D.loaded[g] and {} or D.filesNamed(g)) do
                    if not sheetsLoaded[path] and env.res and env.res.createSpriteSheet then sheetsLoaded[path] = true pcall(env.res.createSpriteSheet, path) end
                end
                D.loaded[g] = true
            elseif type(g) == "string" and not isGroup(g) then
                local sheet = D.sheetOfSprite(g)
                if sheet and not sheetsLoaded[sheet] and env.res and env.res.createSpriteSheet then sheetsLoaded[sheet] = true pcall(env.res.createSpriteSheet, sheet) end
                -- not a sprite either: a group of the 1024x768 folder, which has no load list the game reads here; its sheets are the files named
                -- after it (BUTTONS: BUTTONS_SHEET_1_1.sheet.json)
                local byName = not sheet and D.sheetsOfGroup(g) or {}
                -- a compo sprite group (THEME_23_COMPOSPRITES), or a group with compo sprites: its NAME.compo.json
                local compo = not sheet and (g:match("^(.-)_COMPOSPRITES$") or g)   -- a group with a NAME.compo.json (THEME_23) gets its compo sprites too
                if compo and env.res and env.res.createCompoSpriteSet then
                    for _, path in ipairs(D.filesNamed(compo .. ".compo.json")) do
                        if loadCompo(path) then byName[#byName + 1] = path end
                    end
                end
                for _, s in ipairs(byName) do if not sheetsLoaded[s] and env.res and env.res.createSpriteSheet then sheetsLoaded[s] = true pcall(env.res.createSpriteSheet, s) end end
                local base = (sheet or #byName > 0) and {} or (type(rawget(env, "AssetGroup")) == "table" and env.AssetGroup.base or {})
                for _, b in ipairs(base) do if not D.loaded[b] then D.loaded[b] = true todo[#todo + 1] = b end end
            elseif type(g) == "string" and not D.loaded[g] then
                D.loaded[g] = true todo[#todo + 1] = g
                -- the group's compo sprites (THEME_23.compo.json), which its load list does not name
                if env.res and env.res.createCompoSpriteSet then
                    for _, path in ipairs(D.filesNamed(g .. ".compo.json")) do loadCompo(path) end
                end
            end
        end
        if #todo > 0 and type(loadGroups) == "function" then pcall(loadGroups, todo) end
    end
    function D.addreq(t) if type(t) == "table" then for k, v in pairs(t) do D.sets[k] = v end end end
    function D.queueInGame(list) for _, g in ipairs(type(list) == "table" and list or {list}) do D.queued[#D.queued + 1] = g end end
    D.queue, D.queueAssets = D.queueInGame, D.queueInGame
    function D.load(key)
        if key ~= nil then loadList(groupsOf(key)) end
        if #D.queued > 0 then local q = D.queued D.queued = {} loadList(groupsOf(q)) end
    end
    function D.loadAssetGroup(key) loadList(groupsOf(key)) end
    D.releaseAssetGroup, D.releaseInGame, D.delayrelease = none, none, none
    -- (4.7) totalmemory(): bytes in use, for 8.0.3's debug overlay (F shows it next to the fps); here the Lua heap, the one figure the engine has
    function D.totalmemory() return collectgarbage("count") * 1024 end
    setmetatable(D, {__index = function() return none end})   -- the handler's other calls (release, ...) have nothing to do here
    -- (4.6) a picture the scripts draw or measure before any load list opened its sheet (the cutscenes' frames, the shop's pictures, a
    -- pop-up's art): the exe streams such sprites in when first asked for; here the sheet that holds it (or the compo file that makes it)
    -- is opened then. A name found nowhere is remembered, so it is looked up once.
    if not rawget(env, "abLazySprites") and type(env.res) == "table" then
        rawset(env, "abLazySprites", true)
        local compoOf
        local function compoFile(sprite)
            if compoOf == nil then
                compoOf = {}
                local root = tostring(env.imagePath or "images")
                for _, dir in ipairs(env.listDataFolder and env.listDataFolder(root) or {}) do
                    if dir.dir then
                        for _, f in ipairs(env.listDataFolder(root .. "/" .. dir.name) or {}) do
                            if not f.dir and f.name:find("%.compo%.json$") then
                                local path = root .. "/" .. dir.name .. "/" .. f.name
                                local ok, j = pcall(env.abReadJson, path)
                                for _, c in ipairs(ok and type(j) == "table" and type(j.compo) == "table" and j.compo or {}) do
                                    if type(c) == "table" and c.name and compoOf[c.name] == nil then compoOf[c.name] = path end
                                end
                            end
                        end
                    end
                end
            end
            return compoOf[sprite]
        end
        local tried = {}
        local bounds, compoBounds = env.res.getSpriteBounds, env.res.getCompoSpriteBounds
        local function ensure(sprite)
            if type(sprite) ~= "string" or sprite == "" or tried[sprite] or type(bounds) ~= "function" then return end
            local w = bounds("", sprite)
            if w and w > 0 then return end
            local cw = compoBounds and compoBounds("", sprite)
            if cw and cw > 0 then return end   -- a compo sprite that is already made
            tried[sprite] = true
            local sheet = D.sheetOfSprite(sprite)
            if sheet and not sheetsLoaded[sheet] and env.res.createSpriteSheet then sheetsLoaded[sheet] = true pcall(env.res.createSpriteSheet, sheet) return end
            local compo = compoFile(sprite)
            if compo then loadCompo(compo) end
        end
        for _, fn in ipairs({"drawSprite", "getSpriteBounds", "getSpritePivot", "getCompoSpriteBounds"}) do
            local original = env.res[fn]
            if type(original) == "function" then
                -- (sheet, sprite, ...) or (sprite, ...): the arguments go on exactly as given, as the natives count them
                env.res[fn] = function(...) local a, b = ... ensure(type(b) == "string" and b or a) return original(...) end
            end
        end
    end
    rawset(env, name or "dynamic", D)
    return D
end)
-- particles.addParticlesWithId(type, amount, x, y, w, h, angle, id, secondList): the level's emitters (6.6.2's ambient snow and sparkles) name
-- their particles after the object; drawn like particles.addParticles, the id is kept nowhere yet
do
    local p = rawget(_G, "particles")
    if type(p) == "table" and p.addParticlesWithId == nil and p.addParticles then
        p.addParticlesWithId = function(kind, amount, x, y, w, h, angle, id, second) return p.addParticles(kind, amount, x, y, w, h, angle, false, second) end
    end
end
-- (4.7) 8.0.3: setShaderToGameObject(name, shader) puts one of newShader's shaders on a level object. The Mighty League's coloured blocks
-- use "composite-colorize" and then give the colour with setObjectColor, which this engine draws as the object's tint; the shader is kept
-- on the object (objects.world[name].shader) for scripts that read it back. Without it, loading such a level stopped half-way and the
-- league started loading it again every frame.
global("setShaderToGameObject", function(name, shader)
    local o = env.objects and env.objects.world and env.objects.world[name]
    if o then o.shader = shader end
end)
-- (4.7) 8.0.3: more of the exe's natives that its scripts call (ObjectCreation.lua, TrailRenderer.lua, AdventureMode.lua, IngameCurrencySystem.lua).
-- setObjectAsGhostBlock(name, on) and setObjectAsForceAdder(name, on) set a flag on the object in the exe (bytes +0x15c and +0x153 of its
-- body data); here the flag is kept on the object (objects.world[name].ghostBlock / .forceAdder) for the scripts that read it.
global("setObjectAsGhostBlock", function(name, on)
    local o = env.objects and env.objects.world and env.objects.world[name]
    if o then o.ghostBlock = on and true or false end
end)
global("setObjectAsForceAdder", function(name, on)
    local o = env.objects and env.objects.world and env.objects.world[name]
    if o then o.forceAdder = on and true or false end
end)
-- getHash(text): a number made from the text (the currency checks compare it with one they made the same way)
global("getHash", function(s)
    local h = 5381
    s = tostring(s or "")
    for i = 1, #s do h = (h * 33 + s:byte(i)) % 4294967296 end
    return h
end)
-- exportLuaTableAsJSON(table): the table as JSON text
local function toJSON(v, seen)
    local t = type(v)
    if t == "number" then return (v ~= v or v == math.huge or v == -math.huge) and "null" or tostring(v) end
    if t == "boolean" then return tostring(v) end
    if t == "string" then return '"' .. v:gsub('[%c"\\]', function(c) return string.format("\\u%04x", c:byte()) end) .. '"' end
    if t ~= "table" or seen[v] then return "null" end
    seen[v] = true
    local out, n = {}, #v
    if n > 0 then
        for i = 1, n do out[i] = toJSON(v[i], seen) end
        seen[v] = nil
        return "[" .. table.concat(out, ",") .. "]"
    end
    for k, x in pairs(v) do out[#out + 1] = toJSON(tostring(k), seen) .. ":" .. toJSON(x, seen) end
    seen[v] = nil
    return "{" .. table.concat(out, ",") .. "}"
end
global("exportLuaTableAsJSON", function(t) return toJSON(t, {}) end)
-- loadTableFromFile(fileName, tableName): reads a saved Lua table (settings, highscores) back into the global of that name
global("loadTableFromFile", function(file, name)
    if type(env.loadLuaFile) == "function" then pcall(env.loadLuaFile, file, name) end
end)
-- clearWorld(): removes every object of the level
global("clearWorld", function()
    local w = env.objects and env.objects.world
    if not w then return end
    local names = {}
    for n in pairs(w) do names[#names + 1] = n end
    for _, n in ipairs(names) do pcall(env.removeObject, n) end
end)
-- The trail renderer's drawable polygons and GFX effects: kept by name so hasDrawablePolygon answers; they are not drawn yet
local polygons = {}
global("updateDrawablePolygonWithVerticesAndUWCoordinates", function(name, ...) polygons[name] = {...} end)
global("hasDrawablePolygon", function(name) return polygons[name] ~= nil end)
global("removeDrawablePolygon", function(name) polygons[name] = nil end)
global("addGFXEffectTrailToGameObject", function(name, effect)
    local o = env.objects and env.objects.world and env.objects.world[name]
    if o then o.gfxEffect = effect or true end
end)
global("removeGFXEffectFromGameObject", function(name)
    local o = env.objects and env.objects.world and env.objects.world[name]
    if o then o.gfxEffect = nil end
end)
global("registerStoreStatusListener", none)
-- (4.7) 8.0.3: its debug keys (debugUtils.lua with its DebugConsole) are switched on like the other games' debug tools. The real
-- cheatsEnabled stays off: with it on, the achievement processor starts with tiny test limits and the tutorial flow takes other turns.
-- debugUtils.update / draw run every frame in a view where cheatsEnabled reads true (gamelogic calls them only when it is on).
-- AB_NODEBUGKEYS=1 (the engine's switch for every game) leaves them off.
do
    local engine = env.engine or _G.engine
    if engine and engine.on then
        local du, view
        local function ready()
            if rawget(env, "abNoDebugKeys") or rawget(env, "ModeSystem") == nil then return false end   -- 8.0.3 only (its levels run in ModeSystem)
            if du then return true end
            if rawget(env, "achievementProcessor") == nil or type(env.loadLuaFile) ~= "function" then return false end   -- after the game has started
            view = setmetatable({cheatsEnabled = true}, {__index = env, __newindex = env})
            local path = env.commonScriptPath or env.scriptPath   -- as gamelogic.lua does it
            if rawget(env, "DebugConsole") == nil and type(env.loadLuaFileToObject) == "function" then pcall(env.loadLuaFileToObject, path .. "/menus/DebugConsole.lua", env.this, "DebugConsole") end
            if rawget(env, "debugUtils") == nil then pcall(env.loadLuaFile, path .. "/debugUtils.lua", "") end
            du = rawget(env, "debugUtils")
            if type(du) ~= "table" then du = {} end
            for _, f in pairs(du) do if type(f) == "function" then setfenv(f, view) end end   -- update calls updateKeys, draw its helpers
            return true
        end
        -- the main menu's QA button (it opens QAPopup.lua, the cheat page) is made in MainMenu:init when cheatsEnabled is on, and its layout
        -- expects it from then on: so MainMenu's functions read a view of their own from the moment main_menu.lua has defined the class,
        -- before the first main menu is built (the loaders are watched for it)
        local mmDone = false
        local function wrapMainMenu()
            if mmDone or rawget(env, "abNoDebugKeys") or rawget(env, "ModeSystem") == nil then return end
            local mm = rawget(env, "MainMenu")   -- main_menu.lua's page class (MainMenuRoot is its background)
            if type(mm) ~= "table" or type(rawget(mm, "init")) ~= "function" then return end
            mmDone = true
            local mmView = setmetatable({cheatsEnabled = true}, {__index = env, __newindex = env})
            for _, f in pairs(mm) do if type(f) == "function" then setfenv(f, mmView) end end
            -- the page the QA button opens: gamelogic loads menus/QAPopup.lua only when cheatsEnabled is on at start-up
            local ui = rawget(env, "ui")
            if not (type(ui) == "table" and ui.QAPopup) and type(env.loadLuaFile) == "function" and env.scriptPath then pcall(env.loadLuaFile, env.scriptPath .. "/menus/QAPopup.lua", "") end
        end
        -- menu_flow.lua builds the first main menu in createMenuLinks, at start-up: that function is wrapped as the script defines it
        local mt = getmetatable(env)
        if type(mt) == "table" then
            local set = mt.__newindex
            mt.__newindex = function(t, k, v)
                if k == "createMenuLinks" and type(v) == "function" then local f = v v = function(...) wrapMainMenu() return f(...) end end
                if type(set) == "function" then return set(t, k, v) elseif type(set) == "table" then set[k] = v else rawset(t, k, v) end
            end
        end
        engine.on("update", function(dt) if ready() and type(du.update) == "function" then local d = tonumber(dt) or rawget(env, "abFrameDt") or 1 / 60 du.update(d, rawget(env, "abFrameDt") or d) end end)   -- update(dt, realDt) as gamelogic calls it
        engine.on("drawFrame", function() if du and type(du.draw) == "function" then du.draw() end end)
    end
end
-- (4.7) 8.0.3: what its QA page (menus/QAPopup.lua) shows: native.Device.getDeviceId() / getAdvertisementId() and
-- native.InstallData.firstInstallDate(). The device id is the engine's own (getDeviceID); there is no advertising id.
do
    local n = rawget(env, "native") or rawget(_G, "native")
    if type(n) == "table" then
        local dev, inst = n.Device, n.InstallData
        if type(dev) == "table" then
            if rawget(dev, "getDeviceId") == nil then rawset(dev, "getDeviceId", function() local f = rawget(env, "getDeviceID") return tostring(type(f) == "function" and f() or "pc") end) end
            if rawget(dev, "getAdvertisementId") == nil then rawset(dev, "getAdvertisementId", function() return "" end) end
        end
        if type(inst) == "table" and rawget(inst, "firstInstallDate") == nil then
            rawset(inst, "firstInstallDate", function()   -- {day, month, year} of the first start the save remembers (settings.abFirstStart, kept from now on)
                local st = rawget(env, "settings")
                local t = os.time()
                if type(st) == "table" then st.abFirstStart = st.abFirstStart or t t = st.abFirstStart end
                return os.date("*t", t)
            end)
        end
    end
end
