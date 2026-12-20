-- Angry Birds Stella 1.1.5's score bar (menus/ScoreBar.lua) in the level, for Classic 1.6.2.
-- Three stars at the top right: the first fills as the pigs go, the second and third as the score nears the level's silver and gold limits
-- (starLimits.lua). A click on the bar opens it downwards and shows, beside each star, how many pigs are left and how many points are still
-- needed for the silver and gold star; a check mark replaces the number once a star is earned. Another click closes it; a click elsewhere
-- closes it too. It opens by itself when the last pig is gone and then stays open. The stars of the level's best score are drawn gold.
-- Stella's own layouts (ScoreBar.layout.lua, ScoreBarExpanded.layout.lua), sprites (MENU_ELEMENTS_1, BUTTONS_SHEET_1, MENU_GATE_LEVELS),
-- font (FONT_NUMBERS_WHITE), star sounds (star_1 .. star_3) and star burst (particles/starBuff, INGAME_PARTICLES_1) are in data/extra_stella.
-- While it shows, this game's "Score:" line is not drawn (the bar has the score); the best score's line stays, and the bar sits under it when
-- the level has one, at Stella's own place at the top when it has not. stellaScoreBar.offsetY (pixels of a 768-high screen) sets the place
-- by hand; stellaScoreBar.enabled = false hides the bar and gives the "Score:" line back.
stellaScoreBar = { enabled = true, offsetY = nil, speed = 5, particleUnit = 10, hopHeight = 8 }   -- speed: ScoreBar.lua's opening speed (stateProgress per second)

local SB = stellaScoreBar
local folder = "extra_stella"
local loaded = false
local state

local function countKeys(t) local n = 0 for _ in _G.pairs(t or {}) do n = n + 1 end return n end

local function loadAssets()
	if loaded then return end
	loaded = true
	for _, f in _G.ipairs({ "MENU_ELEMENTS_1.dat", "BUTTONS_SHEET_1.dat", "MENU_GATE_LEVELS.dat", "INGAME_PARTICLES_1.dat" }) do
		_G.pcall(_G.res.createSpriteSheet, folder .. "/images/" .. f)
	end
	_G.pcall(_G.res.createBitmapFont, folder .. "/fonts/FONT_NUMBERS_WHITE.dat")
	for i = 1, 3 do _G.pcall(_G.res.createAudio, folder .. "/audio/star_" .. i .. ".mp3", "stella_scorebar_star_" .. i) end
	loadLuaFileToObject(folder .. "/scripts/ScoreBar.layout.lua", SB, "originalLayout")
	loadLuaFileToObject(folder .. "/scripts/ScoreBarExpanded.layout.lua", SB, "expandedLayout")
	local p = {}
	loadLuaFileToObject(folder .. "/scripts/particles/starBuff.lua", p, "starBuff")
	SB.particle = p.starBuff
end

engine.on("levelLoaded", function()
	if not SB.enabled then state = nil return end
	loadAssets()
	local defs = _G.type(particleTable) == "table" and (particleTable.particles or particleTable) or nil
	if defs ~= nil and SB.particle ~= nil then defs.stellaScoreBarStarBuff = SB.particle end
	local limits = starTable ~= nil and starTable[levelName] or nil
	local hs = highscores ~= nil and highscores[levelName] ~= nil and highscores[levelName].score or nil
	if hs ~= nil and hs <= 0 then hs = nil end
	state = {
		pigsTotal = _G.math.max(1, countKeys(levelGoals)),
		silverScore = limits and limits.silverScore or 1, goldScore = limits and limits.goldScore or 1,
		opened = true, stateProgress = 0, starAnimationTimer = 0, score = 0, achieved = {}, checks = {}, texts = { true, true, true }, pigFill = true,
		image = {},
	}
	-- ScoreBar:init: a star of the best score is drawn with SCORE_EMPTY_GOLD_STAR
	state.image[1] = hs ~= nil and "SCORE_EMPTY_GOLD_STAR" or "SCORE_EMPTY_STAR"
	state.image[2] = hs ~= nil and hs >= state.silverScore and "SCORE_EMPTY_GOLD_STAR" or "SCORE_EMPTY_STAR"
	state.image[3] = hs ~= nil and hs >= state.goldScore and "SCORE_EMPTY_GOLD_STAR" or "SCORE_EMPTY_STAR"
end)

-- ScoreBar.lua's two tables: how full each star is, and the text beside it
local fills = {
	function(s) return 1 - countKeys(levelGoals) / s.pigsTotal end,
	function(s) return _G.math.min(1, _G.math.max(0, s.score / s.silverScore)) end,
	function(s) return _G.math.min(1, _G.math.max(0, s.score / s.goldScore)) end,
}
local texts = {
	function(s) return _G.tostring(countKeys(levelGoals)) end,
	function(s) return _G.tostring(_G.math.max(0, s.silverScore - s.score)) end,
	function(s) return _G.tostring(_G.math.max(0, s.goldScore - s.score)) end,
}

-- an element's place now: between the closed and the open layout (Stella's 0.5 - 0.5 cos easing), aligned right and top on a 1024 x 768 reference
local function place(name)
	local o = SB.originalLayout.layout.elements[name]
	local e = SB.expandedLayout.layout.elements[name]
	local t = 0.5 - 0.5 * _G.math.cos(state.stateProgress * _G.math.pi)
	local k = screenHeight / 768
	local x = o.position.x + (e.position.x - o.position.x) * t
	local y = o.position.y + (e.position.y - o.position.y) * t
	local sx = o.scale.x + (e.scale.x - o.scale.x) * t
	local sy = o.scale.y + (e.scale.y - o.scale.y) * t
	return screenWidth - (1024 - x) * k, (y + (state.offsetY or 0)) * k, sx * k, sy * k, o
end

local function spriteBox(name, x, y, sx, sy)
	local w, h = _G.res.getSpriteBounds("", name)
	local px, py = _G.res.getSpritePivot("", name)
	return x - px * sx, y - py * sy, w * sx, h * sy
end

local function bounds()
	local x, y, sx, sy = place("background")
	local l, t, w, h = spriteBox("SCORE_BAR_BG", x, y, sx, sy)
	local ex, ey, esx, esy = place("extensionBg")
	local _, et, _, eh = spriteBox("SCORE_BAR_EXTENSION", ex, ey, esx, esy)
	return l, _G.math.max(t + h, et + eh), y, t   -- ScoreBar:draw clips the extension at the background's own position (its pivot), not its top
end

-- drawn while playing and under the pause page (which draws the game behind it), as the game's own HUD is
local function shown()
	return state ~= nil and SB.enabled and SB.originalLayout ~= nil and (currentGameMode == updateGame or (pausePage ~= nil and currentMenuPage == pausePage))
end

-- the best score's line: where the bar goes. drawGame draws "High score: n" on the first line when the level has a best score, and
-- "Score: n" under it; the bar takes the second line's place
local function bestScoreShown()
	return highscores ~= nil and levelName ~= nil and highscores[levelName] ~= nil and (highscores[levelName].score or 0) > 0 and eagleBaitLaunched ~= true
end

-- drawGame's "Score:" label and the number after it are left out while the bar shows (it has the score)
local drawString = _G.res.drawString
local skipNext = false
_G.res.drawString = function(group, text, x, y, v, h, ...)
	if shown() and group == "TEXTS_BASIC" and h == "RIGHT" and v == "TOP" then
		if skipNext then skipNext = false return end
		if text == _G.res.getString("TEXTS_BASIC", "MI_SCORE") .. " " then skipNext = true return end
	end
	return drawString(group, text, x, y, v, h, ...)
end

-- (4.9.2) whether a point is on the bar (for other scripts: a click there is the bar's)
function SB.over(x, y)
	if not shown() then return false end
	local left, bottom, _, top = bounds()
	return x > left and y < bottom and y > top
end

local function open() state.opened = true end         -- Stella plays "score_bar_opened", a sound its data does not have
local function close() state.opened = false end

engine.on("update", function(dt)
	if state == nil or not SB.enabled or currentGameMode ~= updateGame then return end
	state.score = _G.math.floor((score or 0) * 0.1) * 10
	state.starAnimationTimer = (state.starAnimationTimer + dt * 2) % 1
	if state.opened then state.stateProgress = _G.math.min(1, state.stateProgress + dt * SB.speed)
	else state.stateProgress = _G.math.max(0, state.stateProgress - dt * SB.speed) end
	-- EID_LEVEL_GOALS_CLEARED: the bar opens and stays open
	if not state.goalsCleared and countKeys(levelGoals) == 0 then
		state.goalsCleared, state.disableToggle = true, true
		open()
	end
	for i = 1, 3 do
		if fills[i](state) >= 1 and not state.achieved[i] and (i == 1 or state.achieved[1]) then
			state.achieved[i] = true
			local x, y, sx, sy = place("starFill" .. i)
			-- putMenuParticles: the definition's sizes and speeds times getUIScale() (0.8 at 768); this game draws screen particles in
			-- pixels, Stella's menu layer in units of SB.particleUnit pixels
			if _G.particles ~= nil and _G.particles.addParticlesWithId ~= nil then
				local ws = SB.particleUnit * 0.8 * screenHeight / 768
				_G.particles.addParticlesWithId("stellaScoreBarStarBuff", SB.particle and SB.particle.amount or 25, x / ws, y / ws, 0, 0, 0, true, "stellaScoreBar", true)
			end
			state.checks[i], state.texts[i] = true, false
			if i == 1 then state.pigFill = false end
			_G.pcall(playAudio, "stella_scorebar_star_" .. i, 0.7, false)
		end
	end
	-- onPointerEvent: a press on the bar opens or closes it and goes no further ("BLOCK"); a press elsewhere closes it.
	-- This script is loaded first, so the press, the hold and the release of a click on the bar are taken away before the game or any
	-- other script (a bird's ability, the Stella abilities, the power-ups) sees them
	if keyPressed ~= nil and keyPressed.LBUTTON and cursor ~= nil then
		local left, bottom, _, top = bounds()
		if cursor.x > left and cursor.y < bottom and cursor.y > top then
			if not state.disableToggle then if state.opened then close() else open() end end
			state.barClick = true
		elseif state.opened and not state.disableToggle then
			close()
		end
	end
	if state.barClick then
		local released = keyReleased ~= nil and keyReleased.LBUTTON
		if keyPressed ~= nil then keyPressed.LBUTTON = nil end
		if keyHold ~= nil then keyHold.LBUTTON = nil end
		if keyReleased ~= nil then keyReleased.LBUTTON = nil end
		if touchcount ~= nil then touchcount = 0 end   -- the engine also reports the mouse as a touch
		if released then state.barClick = false end
	end
end)

local function drawElement(name, o)
	local x, y, sx, sy = place(name)
	local i = _G.tonumber(_G.string.match(name, "%d$"))
	local sprite = o.sprite
	if name:match("^star%d") then sprite = state.image[i] end
	if name:match("^checkStar") and not state.checks[i] then return end
	if name:match("^textStar") and not state.texts[i] then return end
	if name == "pigFill" and not state.pigFill then return end
	-- an earned star breathes (ScoreBar.lua: 1 -/+ 0.1 sin)
	if (name:match("^starFill") or name:match("^star%d")) and state.achieved[i] then
		local a = 0.1 * _G.math.sin(state.starAnimationTimer * _G.math.pi)   -- 0 .. 0.1 .. 0, twice a second: an absolute-value sine
		sx, sy = sx * (1 - a), sy * (1 + a)
		-- and it hops up with the same curve. The height of the hop is not in Stella's scripts (its layout positions go through its
		-- built-in Align): stellaScoreBar.hopHeight, in pixels of a 768-high screen at the top of the hop
		y = y - SB.hopHeight * (a / 0.1) * screenHeight / 768
	end
	if o.type == "Text" then
		local text = name == "textScore" and _G.tostring(state.score) or texts[i](state)
		sx, sy = sx * 0.5, sy * 0.5   -- Stella's Text: the layout's scale times getFontScale() / getUIScale(), which is 0.5 (scripts_common/gamelogic.lua)
		setFont("FONT_NUMBERS_WHITE")
		setRenderState(0, 0, sx, sy, 0)   -- this game's render state scales the drawing position too
		local h = o.parameters and o.parameters.hanchor or "HCENTER"
		_G.res.drawString("", text, x / sx, y / sy, "VCENTER", h)
		setRenderState(0, 0, 1, 1, 0)
		return
	end
	if not spriteExists(sprite) then return end
	local l, t, w, h = spriteBox(sprite, x, y, sx, sy)
	local clipped = false
	if name:match("^starFill") then   -- filled from the bottom up to how full the star is
		local f = fills[i](state)
		_G.res.setClipRect(0, t + h - h * f, screenWidth, h * f)
		clipped = true
	end
	local px, py = _G.res.getSpritePivot("", sprite)
	setRenderState(0, 0, sx, sy, 0)
	_G.res.drawSprite("", sprite, x / sx - px, y / sy - py, "TOP", "LEFT")
	setRenderState(0, 0, 1, 1, 0)
	if clipped then _G.res.setClipRect(0, 0, screenWidth, screenHeight) end
end

engine.on("drawGame", function()
	if not shown() then return end
	if SB.offsetY ~= nil then state.offsetY = SB.offsetY
	elseif bestScoreShown() then
		setFont(fontBasic)
		state.offsetY = (_G.res.getFontLeading() + 1) / (screenHeight / 768)   -- one line of drawGame's text
	else state.offsetY = 0 end
	-- the power-up bar of 23_powerups.lua, when it is open across the top, would lie over the bar's place (its "+" is at the right): the
	-- bar then goes below it
	local pb = powerupHud ~= nil and powerupHud.getChild ~= nil and powerupHud:getChild("powerup_button") or nil
	if SB.offsetY == nil and pb ~= nil and pb.visible ~= false and (pb.extend_state or 0) > 0 then
		local right = (powerupHud.x or 0) + pb.x + pb.extend_state + (pb.child_size or 0) / 2
		local bx = place("background")
		if right > bx - 100 * screenHeight / 768 then
			state.offsetY = _G.math.max(state.offsetY, ((powerupHud.y or 0) + pb.y + (pb.height or 0) / 2) / (screenHeight / 768))
		end
	end
	local list = {}
	for name, o in _G.pairs(SB.originalLayout.layout.elements) do list[#list + 1] = { name, o } end
	_G.table.sort(list, function(a, b) return a[2].z_order < b[2].z_order end)
	-- ScoreBar:draw: the extension (its parts marked isExtension) only below the bar's top, then the rest
	local _, _, top = bounds()
	for pass = 1, 2 do
		if pass == 1 then _G.res.setClipRect(0, top, screenWidth, screenHeight - top) end
		for _, e in _G.ipairs(list) do
			local ext = e[2].parameters ~= nil and e[2].parameters.isExtension == true
			if (pass == 1) == ext then drawElement(e[1], e[2]) end
		end
		if pass == 1 then _G.res.setClipRect(0, 0, screenWidth, screenHeight) end
	end
	if drawScreenParticlesWithId ~= nil then drawScreenParticlesWithId("stellaScoreBar", nil, SB.particleUnit * 0.8 * screenHeight / 768) end
end)
