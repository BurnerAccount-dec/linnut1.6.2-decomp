-- Angry Birds 2.0.0 (PC)'s level end pages for Classic 1.6.2: the level cleared page (its stars, score count, best score stars, new highscore
-- badge, Mighty Eagle feather and star bank), the level failed page (with its Mighty Eagle button) and the Mighty Eagle's results page
-- (its meter). 2.0.0's own scripts run them: its gamelogic, ui_components and menus/level_end.lua are loaded into a table of their own
-- (ab200), so they replace nothing of this game's, and its MenuManager and EventManager show them and take their clicks.
--
-- The data goes in data/extra_200 (copied from Angry Birds 2.0.0 PC's data folder):
--   scripts/gamelogic.lua, events.lua, EventManager.lua, options.lua, settingsWrapper.lua, particles.lua, ui_components/*.lua,
--   menus/level_end.lua, menus/MightyEagleButton.lua, menus/ProcessManager.lua
--   images/MENU_RESULT_SCREEN_1, MENU_ELEMENTS_1, MENU_ELEMENTS_2, BUTTONS_SHEET_1 (.dat and .png)
--   fonts/FONT_BIRDS_LEFT, FONT_CHALLENGE_SCORE, FONT_CURRENT_HIGHSCORE (.dat and their textures)
--   localization/TEXTS_BASIC.dat, audio/sfx/gamescorescreen_score_count_loop.wav, star_1-3.wav, highscore.mp3
--
-- This game decides everything as before (scores, stars, unlocking, the Mighty Eagle): the 2.0.0 pages show the result, and their buttons
-- press this game's own buttons of its level complete / level failed page (menu, restart, next level, cutscene, Mighty Eagle).
-- The star bank is 2.0.0's (settings.hatcheryStars, counted by 2.0.0's own EID_STARS_GAINED handler, at most 9 a level); 2.0.0 PC
-- hides it (g_hatcheryCurrencyEnabled is never set there), here it is shown.
--
-- Settings: levelEnd200.enabled (default true). The episode completion pages stay this game's.

levelEnd200 = levelEnd200 or { enabled = true }

local env = _G.getfenv(1)
local ab200
local active = false        -- a 2.0.0 page is showing
local snapshot = nil        -- what the level end started from (taken before this game saves the new highscore)
local endPage = nil         -- this game's page the 2.0.0 page stands for (its buttons are pressed)

local scriptFiles = { "events", "EventManager", "options", "settingsWrapper", "menus/level_end", "menus/MightyEagleButton", "menus/ProcessManager",
	"ui_components/Frame", "ui_components/Text", "ui_components/TextButton", "ui_components/Image", "ui_components/BGBox",
	"ui_components/ImageButton", "ui_components/ScallableButton", "ui_components/StaticButton", "ui_components/ProgressBar",
	"ui_components/ToggleButton", "ui_components/GridFrame", "ui_components/SliderFrame", "ui_components/scrollframe",
	"ui_components/InvisibleButton", "ui_components/MenuManager" }

-- the page's level as 2.0.0 looks it up (getLevelById): one episode of one page holding this level. clear_cutscene when this game's page
-- shows a cutscene button for it
local function episodeFor(level, page)
	local cutscene = false
	for i = 1, 17 do
		local b = page and getItemByName(page.items, "buttonCutscene" .. i)
		if b and b.visible then cutscene = true end
	end
	local next = page and getItemByName(page.items, "buttonNextLevel")
	local entry = { name = level, clear_cutscene = cutscene or nil, disable_next_level_button = not (next and next.visible) or nil }
	ab200.g_episodes = { { pages = { { levels = { entry } } } } }
	-- the next level button takes this game's own next level (its button is pressed): 2.0.0's lookup of the level after this one is only
	-- passed along in the event, so it is this level here
	ab200.getNextLevel = function() return level end
end

local function setup()
	if ab200 then return true end
	if loadLuaFileToObject == nil then return false end
	-- 2.0.0 names that this game also has but 2.0.0 leaves unset (boxRight: PiggyBank adds the global boxRight as a child, nil in 2.0.0, an
	-- item of this game's menus here) read as nil
	local unset = { boxRight = true }
	-- and 2.0.0's settingsWrapper keeps its settings and purchases in this game's settings table (as 2.0.0 does without ABID): always the
	-- table in use, as this game replaces it when it loads its saves
	local current = { purchases = true, localSettings = true }
	ab200 = _G.setmetatable({}, { __index = function(_, k) if unset[k] then return nil elseif current[k] then return env.settings end return env[k] end })
	ab200.this, ab200.gamelua = ab200, ab200
	ab200.subsystems = {}          -- 2.0.0's EventManager goes here, not into this game's subsystems
	local have = {}
	for _, f in _G.ipairs(scriptFiles) do have["extra_200/scripts/" .. f .. ".lua"] = true end
	ab200.loadLuaFileToObject = function(path, object, name)
		if not have[path] then return end      -- the rest of 2.0.0 (its menus, hatchery, subsystems ...) is not needed here
		if _G.type(object) == "table" and object ~= ab200 and _G.getmetatable(object) == nil then _G.setmetatable(object, { __index = ab200 }) end
		return loadLuaFileToObject(path, object, name)
	end
	ab200.loadLuaFile = function(path, name) return ab200.loadLuaFileToObject(path, ab200, name) end
	ab200.scriptPath = "extra_200/scripts"
	loadLuaFileToObject("extra_200/scripts/gamelogic.lua", ab200, "")
	ab200.loadLuaFile("extra_200/scripts/menus/level_end.lua", "")
	ab200.purchases, ab200.localSettings = nil, nil
	-- this game's state (highscores, starTable, settings, score, screen size, input ...) is read from this game: 2.0.0's gamelogic sets none of
	-- these when it loads (the few names it sets that this game also has, such as gameluaMenuListener or notificationsFrame, stay 2.0.0's here)
	levelEnd200.ab200 = ab200          -- 2.0.0's scripts as loaded here, for mods
	ab200.drawGame = env.drawGame             -- LevelEndRoot draws the level behind the page: this game's level
	ab200.g_hatcheryCurrencyEnabled = true    -- the star bank
	ab200.eventManager = ab200.subsystems.EventManager:new()
	ab200.menuManager = ab200.MenuManager.MenuManager:new()
	ab200.eventManager:addEventListener(ab200.events.EID_PUSH_FRAME, ab200.menuManager)
	ab200.eventManager:addEventListener(ab200.events.EID_POP_FRAME, ab200.menuManager)
	ab200.eventManager:addEventListener(ab200.events.EID_STARS_GAINED, ab200.gameluaMenuListener)
	-- the buttons: this game's button for each 2.0.0 action
	local buttons = { name = "levelEnd200Buttons" }
	local restarted = false
	function buttons.eventTriggered(_, e)
		local ev = ab200.events
		local press
		if e.id == ev.EID_CHANGE_SCENE then press = "buttonMenu"
		elseif e.id == ev.EID_LEVEL_RESTARTED or e.id == ev.EID_GE_LEVEL_RESTARTED then restarted = true return
		elseif e.id == ev.EID_CHANGE_LEVEL then press = restarted and "buttonRestart" or "buttonNextLevel" restarted = false
		elseif e.id == ev.EID_LOAD_END_CUTSCENE then
			for i = 1, 17 do
				local b = getItemByName(endPage.items, "buttonCutscene" .. i)
				if b and b.visible then press = "buttonCutscene" .. i end
			end
		elseif e.id == ev.EID_MIGHTY_EAGLE_BUTTON_CLICKED then press = "buttonEagle"
		end
		if press == nil or endPage == nil then return end
		for i, item in _G.ipairs(endPage.items) do
			if item.name == press then
				active = false
				ab200.menuManager:changeRoot(nil, true)
				simulatePageItemPress(endPage, i)
				return
			end
		end
	end
	for _, id in _G.ipairs({ "EID_CHANGE_SCENE", "EID_LEVEL_RESTARTED", "EID_GE_LEVEL_RESTARTED", "EID_CHANGE_LEVEL", "EID_LOAD_END_CUTSCENE", "EID_MIGHTY_EAGLE_BUTTON_CLICKED" }) do
		if ab200.events[id] then ab200.eventManager:addEventListener(ab200.events[id], buttons) end
	end
	-- 2.0.0's pictures, fonts, texts, sounds and particles
	for _, f in _G.ipairs({ "MENU_RESULT_SCREEN_1.dat", "MENU_ELEMENTS_1.dat", "MENU_ELEMENTS_2.dat", "BUTTONS_SHEET_1.dat" }) do _G.res.createSpriteSheet("extra_200/images/" .. f) end
	for _, f in _G.ipairs({ "FONT_BIRDS_LEFT", "FONT_CHALLENGE_SCORE", "FONT_CURRENT_HIGHSCORE" }) do _G.res.createBitmapFont("extra_200/fonts/" .. f .. ".dat") end
	_G.res.addTextGroupSet("extra_200/localization/TEXTS_BASIC.dat")
	ab200.setupFonts()
	_G.res.createAudio("extra_200/audio/sfx/gamescorescreen_score_count_loop.wav", "score_count")
	for i = 1, 3 do _G.res.createAudio("extra_200/audio/sfx/star_" .. i .. ".wav", "star_" .. i) end
	_G.res.createAudio("extra_200/audio/sfx/highscore.mp3", "new_highscore")
	local p200 = {}
	loadLuaFileToObject("extra_200/scripts/particles.lua", p200, "")
	local defs = _G.type(particleTable) == "table" and (particleTable.particles or particleTable) or nil
	if defs ~= nil and p200.particles then for name, d in _G.pairs(p200.particles) do if defs[name] == nil then defs[name] = d end end end
	return true
end

-- the level end begins (this game's levelCompleteTimer starts): what the 2.0.0 page compares with is taken now, before this game saves
local function takeSnapshot()
	local hs = highscores[levelName] or {}
	snapshot = {
		level = levelName,
		completedBefore = (hs.score or 0) > 0,
		oldScore = hs.score or 0,
		oldEagleScore = hs.eagleScore or 0,
		eagle = eagleBaitLaunched == true,
	}
end

local function starsFor(s)
	local st = starTable[levelName]
	if st == nil then return 1 end
	if s >= st.goldScore then return 3 elseif s >= st.silverScore then return 2 end
	return 1
end

local function showPage(page)
	endPage = page
	episodeFor(levelName, page)
	local s = snapshot
	local frame
	if page.name == "levelComplete" then
		if s.eagle then
			frame = ab200.EagleScore:new(nil, levelName, not s.completedBefore, mightyEagleScore or 100, s.oldEagleScore)
		else
			local stars = starsFor(score)
			local hs = highscores[levelName]
			hs.hatcheryStars = hs.hatcheryStars or 0
			local oldBank, oldLevel = ab200.settingsWrapper:getHatcheryStars(), hs.hatcheryStars
			ab200.eventManager:notify({ id = ab200.events.EID_STARS_GAINED, level = levelName, stars = stars })
			frame = ab200.LevelComplete:new(nil, levelName, not s.completedBefore, stars, score, s.oldScore, oldBank,
				ab200.settingsWrapper:getHatcheryStars(), oldLevel, ab200.isEagleUnavailableForShot())
		end
	else
		frame = ab200.LevelFailed:new(levelName, not ab200.isEagleUnavailableForShot(), s.completedBefore)
	end
	ab200.menuManager:changeRoot(ab200.LevelEndRoot:new(), true)
	ab200.eventManager:notify({ id = ab200.events.EID_PUSH_FRAME, target = frame })
	active = true
end

-- while a 2.0.0 page shows, this game's level end page is neither updated (its buttons) nor drawn: the 2.0.0 page is drawn instead,
-- over the level as 2.0.0's LevelEndRoot draws it
local updateMenuPage0, drawMenu0
local function hookMenus()
	if updateMenuPage0 then return end
	updateMenuPage0, drawMenu0 = env.updateMenuPage, env.drawMenu
	env.updateMenuPage = function(page, dt)
		if active and page == endPage then return end
		return updateMenuPage0(page, dt)
	end
	env.drawMenu = function(...)
		if active and currentMenuPage == endPage then
			ab200.menuManager:draw()
			return
		end
		return drawMenu0(...)
	end
end

engine.on("update", function(dt, time)
	if not levelEnd200.enabled then active = false return end
	if currentGameMode == updateGame then
		if (levelCompleteTimer or 0) > 0 and snapshot == nil then takeSnapshot() end
		if (levelCompleteTimer or 0) <= 0 and not levelCompleted then snapshot = nil end
		active = false
		return
	end
	if active then
		if currentMenuPage ~= endPage then active = false snapshot = nil return end
		ab200.menuManager:update(dt or 0, time)
		ab200.menuManager:delegateClicks()
		ab200.eventManager:tick()
		return
	end
	if snapshot ~= nil and currentGameMode == updateMenu and currentMenuPage ~= nil
		and (currentMenuPage.name == "levelComplete" or currentMenuPage.name == "levelFailed") then
		if setup() then
			hookMenus()
			showPage(currentMenuPage)
		end
	end
end)
