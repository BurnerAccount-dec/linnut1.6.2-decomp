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
global("NativeCloudAssets", module({ isPackAccessible = function() return false end }))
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
for _, name in ipairs({"flashAnimationPreLoad", "flashAnimationClose", "flashAnimationCloseAll", "flashAnimationPauseToLast", "flashAnimationReplaceImage",
        "flashAnimationSeek", "flashAnimationSetAnimationParameters", "flashAnimationSetRotation", "flashAnimationSetScale", "flashAnimationSetShader",
        "flashAnimationSetSpeed", "flashAnimationSetTranslation", "flashAnimationStop", "flashAnimationStopAll",
        "updateFlashAnimation", "drawFlashAnimation"}) do
    global(name, none)
end
-- flashAnimationStart returns the length of the animation in seconds (the placeholder has none to play)
global("flashAnimationStart", function() return 0 end)
global("flashAnimationLoad", function() return 0 end)
global("addFlashAnimation", function() return 0 end)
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
}
    local n = rawget(_G, "native") or rawget(env, "native")
    if type(n) ~= "table" then n = {}; rawset(_G, "native", n); rawset(env, "native", n) end
    for k, v in pairs(add) do if rawget(n, k) == nil then rawset(n, k, v) end end
end
-- Natives of the exe that draw or manage things this engine does not have yet answer "nothing to do" (drawing) or the offline answer.
for _, name in ipairs({"changeObjectZLayer", "drawGameWorldSprite", "drawPigDaysVignette", "drawScreenParticlesWithId", "drawSpriteColoured", "drawSpriteCut",
        "drawWorldParticlesWithId", "addParticlesWithId", "setSpotlightDim", "setSpotlightLimits", "setSpotlightPosition", "setThemeLayerTags",
        "printAutomation", "logVerbose", "showAlert", "setLoadingScreenActive", "startLoading", "postLoadLevel",
        "printloaded", "releaseTextGroup", "handleVersionUpdate", "cancelOperations", "cancelPackOperation", "syncInstallPack", "packStep",
        "refreshRovioCloudManager", "openPrivacyPage", "resetGameSettings", "resetUserData", "registerProductReferencePrice", "native_stopURLThread"}) do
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
