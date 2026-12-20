-- Part of extras/extra_scripts.lua (loaded by it, in the order of its list; delete this file or its line there to leave it out).
-- 23. power-ups of Angry Birds 4.0.0 (PC)
-- The power-up scripts of 4.0.0 (extra_powerups/40, the game's own files) run unchanged. 4.0.0's gamelogic is loaded into a table of its own
-- (ab40) so it replaces nothing of this game; the names this game does not have are taken from it. What 4.0.0's gamelogic does for the
-- power-ups and this game's gamelogic does not (the slingshot's power, sprites and rubber colour, slingShotBasePosition, g_dt, the update
-- function lists, the Super Seed's growth) is done here, as 4.0.0 does it.
-- Seasons 6.6.2's Telebird power-up runs from Seasons' own scripts (extra_powerups/s66) the same way, and the game's own Mighty Eagle is turned on.

-- 4.0.0's update function lists (addUpdateFunction, addGameUpdateFunction, addObjectUpdateFunction, addObjectCreateFunction) live in locals of
-- its gamelogic: they are reached through the functions that use them (the debug library), and are run here as 4.0.0's update and
-- updateGame run them
local function upvalue(f, i) return _G.select(2, _G.debug.getupvalue(f, i)) end


-- The Homing Hat (Seasons 6.6.2's script) steers the bird with setVelocity(direction * vLengthsq(xVel, yVel)): its speed squared, which Box2D's
-- largest step (b2_maxTranslation) brings back down when the physics steps. Seasons steps the physics every frame; this game steps it every
-- 1/30 s and publishes xVel / yVel every frame (AngryBirds.exe 1.6.2 0x4099aa, after the step loop), so on a frame without a step the script
-- would square a speed that was never brought down. After it steers, its update waits for the physics to step (the bird no longer shows the
-- velocity it was given) and is then given all the time that went by. Its radar turns 0.04 a drawn frame, made for Seasons'
-- 60 frames a second: it turns 0.04 every 1/60 s here, however fast this game draws
local homingWaiting, homingSpinTime, homingSpin, homingRadarWrapped = 0, 0, nil, false
local homingAsked = nil   -- the velocity the steering last gave the bird
local function homingOnSteps(update)
	return function(dt)
		homingWaiting = homingWaiting + (dt or 0)
		-- a frame without a step still shows the bird the velocity the steering gave it: the steering waits for the step
		local bird = objects.world.HomingBird
		if homingAsked ~= nil and bird ~= nil and bird.xVel == homingAsked.x and bird.yVel == homingAsked.y then return end
		homingAsked = nil
		local set = setVelocity
		setVelocity = function(name, x, y)
			if name == "HomingBird" then homingAsked = { x = x, y = y } end
			return set(name, x, y)
		end
		local waited = homingWaiting
		homingWaiting = 0
		local ok, e = _G.pcall(update, waited)
		setVelocity = set
		if not ok then _G.error(e, 0) end
	end
end
local function homingRadarAt60(draw)
	return function(...)
		local _, spin = _G.debug.getupvalue(draw, 3)   -- the radar's angle (drawHoming adds 0.04 to it each call)
		if homingSpin == nil or _G.math.abs(spin - homingSpin) > 1 then homingSpin = spin end
		local turns = _G.math.floor(homingSpinTime * 60)
		homingSpinTime = homingSpinTime - turns / 60
		_G.debug.setupvalue(draw, 3, homingSpin + 0.04 * turns - 0.04)
		local r = draw(...)
		_, homingSpin = _G.debug.getupvalue(draw, 3)
		return r
	end
end
engine.on("update", function(dt) homingSpinTime = homingSpinTime + (dt or 0) end)

-- The Telebird is activated as Seasons activates an unlimited power-up (activateTeleport(true)): the supply here is unlimited. The
-- function is the one Seasons' file has just set (s66g passes its writes on to the game, so s66g.activateTeleport would be this one)
local function teleportUnlimited(activate)
	return function(unlimited, ...) return activate(true, ...) end
end
-- The Boom Box: Seasons 6.6.2 drops its three crates inside the level's BoomBoxSpawnRect, which this game's levels (and Classic's own) do
-- not have. Here the three drop points are above three of the level's goals picked at random (a level with fewer goals uses them
-- again), each found as Seasons finds its drop points
local function boomBoxAboveGoals(activate)
	return function(...)
		local r = activate(...)
		local _, points = _G.debug.getupvalue(activate, 4)   -- Seasons' list of drop points (filled by activateBoomBox, sorted by x)
		local goals = {}
		for _, goal in _G.pairs(levelGoals) do goals[#goals + 1] = goal end
		if _G.type(points) == "table" and #points == 0 and #goals > 0 then
			-- each point is found by Seasons' own search (activateBoomBox's spawn function: a free place in the area, then down half a
			-- unit at a time until the crate would touch something), in an area that is the goal's column from 20 units above it down to it
			local _, spawn = _G.debug.getupvalue(activate, 3)
			local area = objects.BoomBoxSpawnRect
			for i = 1, 3 do
				local goal = goals[_G.math.random(1, #goals)]
				objects.BoomBoxSpawnRect = { left = goal.x, right = goal.x, top = goal.y - 20, bottom = goal.y }
				points[#points + 1] = spawn()
			end
			objects.BoomBoxSpawnRect = area
			_G.table.sort(points, function(a, b) return a.x < b.x end)
		end
		return r
	end
end

engine.on("levelLoaded", function()
	local env = _G.getfenv(1)
	if ab40 == nil then
		-- 4.0.0's and Seasons' scripts call the particle natives as particles.addParticles, particles.addParticlesWithId ...; this game's
		-- own particles table (its definitions' name) does not have them, so they are looked up in the natives' table
		if _G.type(env.particles) == "table" and env.particles ~= _G.particles and _G.getmetatable(env.particles) == nil then _G.setmetatable(env.particles, { __index = _G.particles }) end
		ab40 = _G.setmetatable({}, { __index = env })
		ab40.this, ab40.gamelua = ab40, ab40
		ab40.loadLuaFileToObject = function(path, object, name)
			if _G.type(object) == "table" and object ~= ab40 and _G.getmetatable(object) == nil then _G.setmetatable(object, { __index = ab40 }) end
			return loadLuaFileToObject(path, object, name)
		end
		ab40.loadLuaFile = function(path, name) return ab40.loadLuaFileToObject(path, ab40, name) end
		ab40.scriptPath = "extra_powerups/40/scripts"
		ab40.commonScriptPath = "extra_powerups/40/scripts_common"
		-- requireFile looks in the game's scriptPath / commonScriptPath: they point at 4.0.0's folders while its files load
		local keepS, keepC = scriptPath, commonScriptPath
		scriptPath, commonScriptPath = ab40.scriptPath, ab40.commonScriptPath
		loadLuaFileToObject("extra_powerups/40/scripts_common/gamelogic.lua", ab40, "")
		for k, v in _G.pairs(ab40) do
			if _G.rawget(env, k) == nil and k ~= "this" and k ~= "gamelua" and k ~= "loadLuaFile" and k ~= "loadLuaFileToObject" and k ~= "scriptPath" and k ~= "commonScriptPath" then env[k] = v end
		end
		-- from now on what 4.0.0's functions set that ab40 does not hold is this game's (birdToSlingshotBirdName, fillInNextBird ...): they share
		-- this game's state, as they read it
		_G.getmetatable(ab40).__newindex = function(_, k, v) env[k] = v end
		eventManager = eventManager or subsystems.EventManager:new()
		-- 4.0.0's sounds for the power-ups (its own files, in extra_powerups/40/audio): its audio.lua and loadAudioAssets are run as 4.0.0
		-- runs them, making only the power-ups' sounds; this game keeps its own sounds for everything else. The Homing Hat's and the Boom
		-- Box's sounds are not in 4.0.0 PC: they are Seasons 6.6.2's (its audio.lua and files, in extra_powerups/s66/audio)
		local own40, own66 = {}, { radar_beep = true, homing_exchange = true, homing_lock = true, telebird_summon = true }
		for _, n in _G.ipairs({ "big_bird", "earthquake", "laser_sight", "pigs_electrocuted_01", "pigs_electrocuted_02", "pigs_electrocuted_03",
				"pigs_electrocuted_04", "pigs_electrocuted_05", "pigs_electricity_zap_01", "pigs_electricity_zap_02", "pigs_electricity_zap_03",
				"pigs_electricity_zap_04", "powerup_awarded", "powerup_awarded2", "powerup_intro", "super_shot", "super_slingshot", "target_change_01",
				"target_lock_01" }) do own40[n] = true end
		for i = 1, 3 do for _, n in _G.ipairs({ "magic_box_appear_0", "magic_box_explode_0", "magic_box_reveal_0" }) do own66[n .. i] = true end end
		audioData = audioData or { sounds = {}, channelVolume = {} }
		ab40.audioData, ab40.audioPath = audioData, "extra_powerups/40/audio"
		local createAudio, own = _G.res.createAudio, own40
		_G.res.createAudio = function(path, clip, ...)
			if not own[clip] then return end
			if own == own66 then path = "extra_powerups/s66/audio/sfx/" .. _G.string.match(path, "([^/]+)%.[^./]+$") .. ".ogg" end
			return createAudio(path, clip, ...)
		end
		ab40.loadLuaFile(ab40.scriptPath .. "/audio.lua", "")
		ab40.loadAudioAssets()
		own = own66
		local seasonsAudio = _G.setmetatable({ settingsWrapper = { getCurrentEpisode = function() end } }, { __index = ab40 })
		loadLuaFileToObject("extra_powerups/s66/scripts/audio.lua", seasonsAudio, "audio66")
		seasonsAudio.audio66.loadAudioAssetsForEpisode = function() end   -- the episode's own sounds are not wanted (nothing but the power-ups' sounds is made)
		seasonsAudio.audio66.loadAudioAssetsStartUp()   -- Seasons' loader of its game's sounds
		_G.res.createAudio = createAudio

		-- 4.0.0's collider types: its blocks.lua keeps them in blockTable.collider_types, which its createObject reads (given to this game's
		-- blockTable with each level, below)
		ab40.loadLuaFileToObject(ab40.scriptPath .. "/blocks.lua", ab40, "blocks40")

		-- 4.0.0's block scripts (the blocks namespace its createObject hands each new object to)
		abObjectThis = true   -- `this` in these files is the table they are loaded into (the files of blocks/ are loaded into blocks)
		ab40.loadLuaFileToObject(ab40.commonScriptPath .. "/blocks/BlockScriptManager.lua", ab40, "blocks")
		abObjectThis = nil
		blocks = ab40.blocks

		s66blocks = {}
		local seasons = _G.setmetatable({ addBlockToBlockTable = function(name, def) if name == "MagicBox" or name == "MagicBoxProtected" then s66blocks[name] = def end end }, { __index = env })
		seasons.collider_types = ab40.blocks40.collider_types   -- the same names and numbers in both games
		loadLuaFileToObject("extra_powerups/s66/scripts/blocks/doNotUse.lua", seasons, "doNotUse")
		-- Seasons 6.6.2's blocks.lua, blocks.Parachute, as it stands there (that file also loads every Seasons theme, so it is not run here)
		s66blocks.Parachute = { sprite = "PARACHUTE", type = "circle", controllable = false, materialName = "cardboard", destroyedScoreInc = 300,
			particles = "smokeBuff", strength = 1, defence = 1000, density = 0.090000003576279 }
		-- the crate's material is Seasons' "extras" (blocks/blockConstants.lua), which is not this game's "extras": its values go into the
		-- crate's own definition, where this game's createObject reads them before the material's
		loadLuaFileToObject("extra_powerups/s66/scripts/blocks/blockConstants.lua", seasons, "blockConstants")
		for _, name in _G.ipairs({ "MagicBox", "MagicBoxProtected" }) do
			for key, value in _G.pairs(seasons.blockConstants.materials.extras) do
				if s66blocks[name][key] == nil then s66blocks[name][key] = value end
			end
		end
		-- the damage factors the Homing Hat and the Super Seed give their birds (HomingDamageFactors, HomingSeedDamageFactors): 4.0.0 PC's
		-- blocks.lua has none, Seasons 6.6.2's blockConstants.lua has them
		s66damage = {}
		for _, name in _G.ipairs({ "HomingDamageFactors", "HomingSeedDamageFactors" }) do s66damage[name] = seasons.blockConstants.damageFactors[name] end
		-- the crate's particles: Seasons 6.6.2's (its particles/). (The parachute's material, cardboard, is defined nowhere in Seasons either.)
		s66particles = {}
		for _, n in _G.ipairs({ "magicBoxExplosionBuff", "blueStarBuff", "greenStarBuff", "redStarBuff", "smokeBuff", "TeleBirdParticle" }) do
			loadLuaFileToObject("extra_powerups/s66/scripts/particles/" .. n .. ".lua", s66particles, n)
		end
		-- the power-ups' own particles (the intro's burst, buff and smoke, the Super Seed's, the King Sling's, the Bird Quake's, the
		-- Shockwave's, the shop's, the Shockwave's sparks (suctionAirFlowStarting)): 4.0.0 PC's (its scripts/particles/), which this game does not have
		for _, n in _G.ipairs({ "powerupBuff", "powerupBurst", "powerupSmokeBuff", "superSeedActivation", "superSeedActivationBurst", "superSlingActivation",
			"superSlingBurst", "superSlingTrail", "quake", "quake_smoke", "shockwaveBuff", "sonicBoom", "shopPowerupReceived", "suctionAirFlowStarting", "suctionAirFlow" }) do
			loadLuaFileToObject("extra_powerups/40/scripts/particles/" .. n .. ".lua", s66particles, n)
		end
		loadLuaFileToObject("extra_powerups/boombox_rects.lua", ab40, "rects51")   -- the Boom Box's TNT drop areas

		-- 4.0.0's particle subsystem (the Shockwave's sparks): its drawing goes into g_extra_draw_functions, drawn below as 4.0.0's drawGame draws it
		g_extra_draw_functions = g_extra_draw_functions or {}
		particleSystem = subsystems.ParticleSystem:new()
		particleSystem:init()
		-- 4.0.0's pictures for the power-ups (its own sheets, in extra_powerups/40/images). Some of their names are Classic's too: Classic's
		-- own sheets are loaded again after them, so only 4.0.0's new pictures stay
		for _, f in _G.ipairs({ "INGAME_BIRDS_2.dat", "INGAME_TRANSPARENCY.dat", "INGAME_POWERUP_1.dat", "HUD_INGAME_1.dat", "BUTTONS_SHEET_1.dat" }) do _G.res.createSpriteSheet("extra_powerups/40/images/" .. f) end
		_G.res.createCompoSpriteSet("extra_powerups/40/images/INGAME_COMPOSPRITES.dat")
		-- the Mighty Eagle's results (the level complete page's feather, its glow and meter: EAGLE_METER_*, EAGLE_FEATHER_*, RESULT_ME_FEATHER_*)
		-- are in Angry Birds 1.6.3's MENU_ELEMENTS_3, which this game's page names but does not have
		_G.res.createSpriteSheet("extra_powerups/163/images/MENU_ELEMENTS_3.dat")
		-- the Homing Hat's and the Boom Box's pictures: 4.0.0 PC ships none, so they are Seasons 6.6.2's (its own sheets, in extra_powerups/s66/images)
		for _, f in _G.ipairs({ "POWERUP_ICONS_ITEMS_BIG_1", "POWERUP_ICONS_ITEMS_BIG_PNG_1", "INGAME_POWERUPS_HOMINGHAT_1", "INGAME_BASIC_BLOCKS_1", "INGAME_EXPLOSION_1_1", "SHOP_NEW_SHOP_UI_COMMON_1" }) do
			_G.res.createSpriteSheet("extra_powerups/s66/images/" .. f .. ".sheet.json")
		end
		_G.res.createCompoSpriteSet("extra_powerups/s66/images/POWERUP_ICONS_ITEMS_BIG.compo.json")
		_G.res.createCompoSpriteSet("extra_powerups/s66/images/INGAME_POWERUPS.compo.json")
		for _, f in _G.ipairs({ "INGAME_BIRDS_1.dat", "INGAME_BIRDS_2.dat", "INGAME_BLOCKS_1.dat", "INGAME_BLOCKS_2.dat", "BUTTONS_SHEET_1.dat", "BUTTONS_SHEET_2.dat" }) do _G.res.createSpriteSheet(imagePath .. "/" .. f) end
		_G.res.createBitmapFont("extra_powerups/40/fonts/FONT_POWERUP_AMOUNT.dat")   -- the bar's counters
		-- the screen profiles (_G.platform.Profiles) the Shockwave button's electricity is sized by: 4.0.0 names them but does not ship them
		-- (platform/<device>/<device>.lua is missing for every device), so they are Seasons 6.6.2's, from its own scripts (extra_powerups/s66)
		scriptPath, commonScriptPath = "extra_powerups/s66/scripts", "extra_powerups/s66/scripts"
		_G.requireFile("platform/Profiles.lua")
		scriptPath, commonScriptPath = ab40.scriptPath, ab40.commonScriptPath
		loadLuaFile(commonScriptPath .. "/powerups/PowerupManager.lua", "")
		scriptPath, commonScriptPath = keepS, keepC

		-- The Telebird power-up is not in 4.0.0: it is Seasons 6.6.2's (powerups/Powerup_Teleport.lua), which uses Seasons' gamelogic
		-- (addGameWorldAnimation, cancelLevelEnding ...) and its flash animations. Seasons' gamelogic is loaded into a table of its own (s66g),
		-- given the Seasons natives the engine has (installSeasons6Natives, with its own _G); afterwards s66g keeps only the names neither this
		-- game nor 4.0.0 has, so Seasons' functions use this game's objects, birds and camera. Seasons' episodes are not wanted (no
		-- allLocalEpisodeKeys).
		local g66 = _G.setmetatable({}, { __index = _G })
		s66g = _G.setmetatable({ allLocalEpisodeKeys = {}, scriptPath = "extra_powerups/s66/scripts", commonScriptPath = "extra_powerups/s66/scripts" }, { __index = ab40 })
		s66g.this, s66g.gamelua, s66g._G = s66g, s66g, g66
		s66g.loadLuaFileToObject = function(path, object, name)      -- what Seasons loads goes into s66g, as ab40's does into ab40
			if _G.type(object) == "table" and object ~= s66g and _G.getmetatable(object) == nil then _G.setmetatable(object, { __index = s66g }) end
			return loadLuaFileToObject(path, object, name)
		end
		s66g.loadLuaFile = function(path, name) return s66g.loadLuaFileToObject(path, s66g, name) end
		installSeasons6Natives(g66, s66g)
		loadLuaFileToObject("extra_powerups/s66/scripts/gamelogic.lua", s66g, "")
		loadLuaFileToObject("extra_powerups/s66/scripts/animation/FlashAnimation.lua", s66g, "animation")      -- as Seasons' gamelogic loads them
		loadLuaFileToObject("extra_powerups/s66/scripts/animation/AnimationDefinitions.lua", s66g.animation, "")
		for _, k in _G.ipairs((function() local t = {} for k in _G.pairs(s66g) do t[#t + 1] = k end return t end)()) do
			if k ~= "this" and k ~= "gamelua" and k ~= "_G" and k ~= "scriptPath" and k ~= "commonScriptPath" and k ~= "animation" and k ~= "loadLuaFile" and k ~= "loadLuaFileToObject" and ab40[k] ~= nil then s66g[k] = nil end
		end
		-- from now on what Seasons' functions set that s66g does not hold is this game's (birdToSlingshotBirdName, birdFired ...)
		_G.getmetatable(s66g).__newindex = function(_, k, v) env[k] = v end

		-- unlimited power-ups: every power-up of the bar is always there (4.0.0 asks settingsWrapper how many there are and takes one away
		-- when one is used) and the Shockwave is unlocked
		local amount, consumeItem, syncedFlag = settingsWrapper.getItemAmount, settingsWrapper.consumeItem, settingsWrapper.getSyncedFlag
		settingsWrapper.getItemAmount = function(self, name, ...)
			if g_powerupDefinitions[name] ~= nil then return 1 end
			return amount(self, name, ...)
		end
		settingsWrapper.consumeItem = function(self, name, ...)
			if g_powerupDefinitions[name] ~= nil then return end
			return consumeItem(self, name, ...)
		end
		settingsWrapper.getSyncedFlag = function(self, name, ...)
			if name == "shockwavePowerupUnlocked" then return true end
			return syncedFlag(self, name, ...)
		end

		-- the Sling Scope's path: with the aiming aid on (02_aiming_aid.lua) its dots are the path, drawn with the Sling Scope's red dot
		local scopeNative = drawSlingScopeNative
		drawSlingScopeNative = function(...)
			if _G.type(aimingAid) == "table" and aimingAid.enabled then return end
			return scopeNative(...)
		end

		-- 4.0.0's shootSelectedBird: the launch force is multiplied by g_slingshot_power, and a bird shot with more power than 1 leaves its trail faster
		local shoot = shootSelectedBird
		shootSelectedBird = function(...)
			local bird, force = selectedBird, defaultForce
			defaultForce = force * g_slingshot_power
			local ok, e = _G.pcall(shoot, ...)
			defaultForce = force
			if not ok then _G.error(e, 0) end
			if g_slingshot_power > 1 and bird ~= nil then
				bird.particleTimer = 0
				bird.particleTimerLimit = 0.025
			end
		end

		-- 4.0.0's drawGame draws the slingshot with g_slingshot_back / g_slingshot_front and the rubber band in g_rubber_r/g/b; this game's
		-- drawGame names SLING_SHOT_01_BACK / SLING_SHOT_01_FRONT and 48, 23, 8, which are 4.0.0's values when no power-up has changed them
		local drawSprite, line = _G.res.drawSprite, drawLine2D
		local sprites = { SLING_SHOT_01_BACK = "g_slingshot_back", SLING_SHOT_01_FRONT = "g_slingshot_front" }
		_G.res.drawSprite = function(a, ...)
			if sprites[a] and currentGameMode == updateGame and env[sprites[a]] ~= nil then a = env[sprites[a]] end
			return drawSprite(a, ...)
		end
		drawLine2D = function(x1, y1, x2, y2, w, r, g, b, ...)
			if r == 48 and g == 23 and b == 8 and currentGameMode == updateGame and g_rubber_r ~= nil then r, g, b = g_rubber_r, g_rubber_g, g_rubber_b end
			return line(x1, y1, x2, y2, w, r, g, b, ...)
		end
	end

	-- 4.0.0's blocks.lua gives its birds a collider type (collider_types.bird = 3, the Mighty Eagle collider_types.eagle = 1), which the
	-- Super Seed passes on to setColliderType when it makes the bird again; this game's definitions have none
	for _, name in _G.ipairs({ "SmallBlueBird", "RedBird", "YellowBird", "BlackBird", "BasicBird2", "EggGranade", "RedBirdFeather", "RedBigBird",
			"BoomerangBird", "BaitSardine", "GlobeBird", "PinkBird", "BlackBird_Shockwave" }) do
		local def = blockTable.blocks[name]
		if def ~= nil and def.collider == nil then def.collider = 3 end
	end
	if blockTable.blocks.MightyEagleBird ~= nil and blockTable.blocks.MightyEagleBird.collider == nil then blockTable.blocks.MightyEagleBird.collider = 1 end
	collidersGiven = false
	-- 4.0.0's loadLevelInternal takes the level's TNT drop area (BoomBoxSpawnRect) from its level file
	local rect = ab40.rects51.boomBoxSpawnRects[_G.string.gsub(levelFolder, "^levels/", "") .. levelName]
	objects.BoomBoxSpawnRect = rect and { left = rect.left, right = rect.right, top = rect.top, bottom = rect.bottom }
	-- 4.0.0's initLevel makes these lists in objects, which its createObject (used by the power-ups to make birds) fills
	for _, list in _G.ipairs({ "dynamic", "joints", "counts", "themeSprites" }) do if objects[list] == nil then objects[list] = {} end end
	-- the Boom Box's crate (MagicBox, MagicBoxProtected) and parachute (Parachute): 4.0.0's blocks.lua has none of them, so they are
	-- Seasons 6.6.2's (its blocks/doNotUse.lua and blocks.lua)
	for name, def in _G.pairs(s66blocks) do
		if blockTable.blocks[name] == nil then blockTable.blocks[name] = def end
	end
	-- the parachute's material, cardboard, is defined in neither game: it is a material with nothing in it
	if blockTable.materials.cardboard == nil then blockTable.materials.cardboard = {} end
	local defs = _G.type(particleTable) == "table" and (particleTable.particles or particleTable) or nil
	if defs ~= nil then for name, d in _G.pairs(s66particles) do if defs[name] == nil then defs[name] = d end end end
	if blockTable.collider_types == nil then blockTable.collider_types = ab40.blocks40.collider_types end
	for name, d in _G.pairs(s66damage) do if blockTable.damageFactors[name] == nil then blockTable.damageFactors[name] = d end end

	-- 4.0.0's initLevel
	oldRubberBandLength = 0
	g_birdHats = {}
	blockTutorialPopups = {}
	g_last_angle = nil
	g_slingshot_power = 1
	shootMaxLength = rubberBandMaximumLength()   -- 4.0.0 keeps shootRange + 3.2 in this variable, this game works it out in rubberBandMaximumLength
	g_slingshot_back = "SLING_SHOT_01_BACK"
	g_slingshot_front = "SLING_SHOT_01_FRONT"
	g_rubber_r, g_rubber_g, g_rubber_b = 48, 23, 8
	blocks.BlockScriptManager.clear()   -- 4.0.0 empties its block scripts when a level loads
	-- 4.0.0's loadLevelInternal starts its game update, object update and object create lists afresh
	for i = 1, 3 do _G.debug.setupvalue(ab40.loadLevelInternal, i, {}) end
	initDelayedCallbacks()   -- 4.0.0's initLevel: callDelayed's list starts empty with each level

	local keep = commonScriptPath
	commonScriptPath = "extra_powerups/40/scripts_common"
	-- every power-up 4.0.0 has (its own default is the first four)
	g_enabled_powerups = { "superseed", "kingsling", "slingscope", "birdquake", "hominghat", "boombox", "shockwave", "teleport" }   -- and Seasons' Telebird
	_G.rawset(ab40, "g_enabled_powerups", g_enabled_powerups)   -- 4.0.0's HUD reads its own list (gamelua's, which 4.0.0 sets without the Homing Hat and Boom Box)
	-- Seasons 6.6.2's Telebird power-up: its file is Seasons' own (extra_powerups/s66), loaded into s66g
	if powerupManager == nil then
		local load = loadLuaFile
		local seasonsReady = false
		loadLuaFile = function(path, name)
			-- the Telebird (not in 4.0.0), the Homing Hat and the Boom Box (4.0.0 PC ships neither their pictures nor their blocks: they are
			-- Seasons 6.6.2's power-ups) are Seasons 6.6.2's own files, loaded into s66g
			local seasonsFile = _G.string.match(path, "/powerups/(Powerup_Teleport)%.lua$") or _G.string.match(path, "/powerups/(Powerup_HomingHat)%.lua$") or _G.string.match(path, "/powerups/(Powerup_BoomBox)%.lua$")
			if seasonsFile and seasonsReady then
				loadLuaFileToObject("extra_powerups/s66/scripts/powerups/" .. seasonsFile .. ".lua", s66g, "")
				activateHomingHat, updateHomingHat, resetHomingHat = s66g.activateHomingHat or activateHomingHat, s66g.updateHomingHat and homingOnSteps(s66g.updateHomingHat) or updateHomingHat, s66g.resetHomingHat or resetHomingHat
				if _G.rawget(env, "drawHoming") ~= nil and not homingRadarWrapped then homingRadarWrapped = true; drawHoming = homingRadarAt60(drawHoming) end
				activateBoomBox, updateBoomBox, resetBoomBox = s66g.activateBoomBox and boomBoxAboveGoals(s66g.activateBoomBox) or activateBoomBox, s66g.updateBoomBox or updateBoomBox, s66g.resetBoomBox or resetBoomBox
				activateTeleport, updateTeleport, resetTeleport = s66g.activateTeleport and teleportUnlimited(s66g.activateTeleport) or activateTeleport, s66g.updateTeleport or updateTeleport, s66g.resetTeleport or resetTeleport
				return
			end
			if seasonsFile then
				seasonsReady = true
				-- its intro (TeleportPowerupEffect) is made from Seasons' own PowerupEffect, whose particles are a list of emitters, not 4.0.0's:
				-- Seasons' PowerupEffect.lua is loaded into s66g itself (what it sets stays in s66g)
				local meta = _G.getmetatable(s66g)
				local send = meta.__newindex
				meta.__newindex = nil
				loadLuaFileToObject("extra_powerups/s66/scripts/fonts.lua", s66g, "fonts")   -- as Seasons loads it (its getFont (fontSmall is FONT_LS_SMALL, which this game has))
				loadLuaFileToObject("extra_powerups/s66/scripts/powerups/PowerupEffect.lua", s66g, "")
				-- and it asks Seasons' settingsWrapper for the power-up's upgrade level (getPowerupLevel): this game's settingsWrapper is given the
				-- methods of Seasons' it does not have (their own settings table is Seasons' fresh one: level 1, an unlimited power-up uses
				-- g_unlimitedPowerupLevel)
				local seasonsSettings = {}
				s66g.loadLuaFileToObject("extra_powerups/s66/scripts/settingsWrapper.lua", seasonsSettings, "")
				for k, v in _G.pairs(_G.rawget(seasonsSettings, "settingsWrapper") or {}) do
					if settingsWrapper[k] == nil then settingsWrapper[k] = v end
				end
				meta.__newindex = send
				loadLuaFileToObject("extra_powerups/s66/scripts/powerups/" .. seasonsFile .. ".lua", s66g, "")
				activateHomingHat, updateHomingHat, resetHomingHat = s66g.activateHomingHat or activateHomingHat, s66g.updateHomingHat and homingOnSteps(s66g.updateHomingHat) or updateHomingHat, s66g.resetHomingHat or resetHomingHat
				if _G.rawget(env, "drawHoming") ~= nil and not homingRadarWrapped then homingRadarWrapped = true; drawHoming = homingRadarAt60(drawHoming) end
				activateBoomBox, updateBoomBox, resetBoomBox = s66g.activateBoomBox and boomBoxAboveGoals(s66g.activateBoomBox) or activateBoomBox, s66g.updateBoomBox or updateBoomBox, s66g.resetBoomBox or resetBoomBox
				activateTeleport, updateTeleport, resetTeleport = s66g.activateTeleport and teleportUnlimited(s66g.activateTeleport) or activateTeleport, s66g.updateTeleport or updateTeleport, s66g.resetTeleport or resetTeleport
				-- it uses methods of Seasons' PowerupManager (deactivatePassive ...): 4.0.0's manager is given those it does not have
				local seasonsManager = {}
				s66g.loadLuaFileToObject("extra_powerups/s66/scripts/powerups/PowerupManager.lua", seasonsManager, "")
				for k, v in _G.pairs(_G.rawget(seasonsManager, "PowerupManager")) do
					if PowerupManager[k] == nil then PowerupManager[k] = v end
				end
				return
			end
			local r = load(path, name)
			-- PowerupManager's init reads PowerupDefines.lua: Seasons 6.6.2's Telebird power-up is added to it, as Seasons' PowerupDefines.lua has it,
			-- but not upgradeable (Seasons' upgradeable power-ups show their level and experience in their activation picture; this game has no levels for them)
			if _G.string.match(path, "/powerups/PowerupDefines%.lua$") then
				g_powerupDefinitions.teleport = { initFunction = "activateTeleport", updateFunction = "updateTeleport", resetFunction = "resetTeleport", powerupName = "Teleport",
					shopIcon = "SHOP_ELEMENT_TELEPORT", showInPowerupBar = false, upgradeable = false, filePath = "/powerups/Powerup_Teleport.lua", hudIcon = "INGAME_POWERUP_TELEPORT",
					rewardIcon = "REWARD_POWERUP_TELEPORT", uiIcon = "INGAME_POWERUP_TELEPORT", powerupLogo = "SHOP_LOGO_TELEBIRD", allowActivationWhenNoBirdsLeft = true,
					description = "TEXT_SHOP_TELEBIRD_DESCRIPTION", rewardProbabilityWeight = 10, reminderBackground = "INGAME_POPUP_REMINDER_BG" }
			end
			return r
		end
		powerupManager = PowerupManager:new()   -- 4.0.0 makes it once
		loadLuaFile = load
	end
	powerupManager:reset()   -- and resets it at the end of loadLevelInternal
	s66g.gameWorldAnimations = {}   -- Seasons' list of the level's world animations (this game's levels add none; the Telebird adds its own)
	-- The Mighty Eagle: this game has it (its gamelogic: the pause menu's and the failed page's Eagle button, the sardine, createMightyEagle)
	-- behind settings.mightyEagleEnabled, which its own enableMightyEagleFeature turns on, and one Eagle per episode until the level is
	-- cleared with it (settings.eaglesAvailable). Unlimited, as the power-ups: it is on, and every episode always has its Eagle
	if settings.mightyEagleEnabled ~= true then enableMightyEagleFeature() end
	for _, pack in _G.ipairs({ "basic", "extra", "pack3", "pack4" }) do
		if (settings.eaglesAvailable[pack] or 0) < 1 then settings.eaglesAvailable[pack] = 1 end
	end

	-- 4.0.0's in-game HUD with its power-up bar. 4.0.0 PC turns the bar off (g_powerups_enabled); it is on here, with every power-up
	-- always there. Only the bar is shown: this game has its own pause, restart and zoom buttons
	g_powerups_enabled, ab40.g_powerups_enabled = true, true
	-- unlimited: no cap on how many power-ups a level takes (4.0.0's g_max_powerups_per_level, which its HUD checks before opening the bar)
	g_max_powerups_per_level, ab40.g_max_powerups_per_level = _G.math.huge, _G.math.huge
	ab40.levelStartScreenFlow = ab40.levelStartScreenFlow or subsystems.LevelStartScreenFlow:new()
	powerupHud = ui.GameHud:new()
	for _, child in _G.ipairs(powerupHud.children) do
		if child.name ~= "powerup_button" and child.name ~= "powerupHighscoreIndicator" and child.name ~= "blackBirdButton" then
			child:setVisible(false)
			child.abHidden = true   -- kept hidden when the HUD shows its buttons again (drawGame below)
		end
	end
	-- the Homing Hat's and the Boom Box's icons are Seasons 6.6.2's, which has no greyed-out (_INACTIVE) picture: like Seasons' own bar,
	-- they keep their one picture when they cannot be used
	for _, item in _G.ipairs(powerupHud:getChild("powerup_button").children) do
		local off = item.disabledImage
		if off ~= nil and not spriteExists(off) and _G.select(3, _G.res.getCompoSpriteBounds("", off)) == 0 then
			item.disabledImage = item.enabledImage
			if item.image == off then item.image = item.enabledImage end
			-- their composites reach far past the picture (190 and 210 wide): they take clicks in the bar's slot (its child_size), as
			-- 4.0.0's own icons do, so they do not cover their neighbours
			item.abSlotHit = true   -- (placePowerupButton keeps it so every frame: setImage sets the composite's size again)
		end
	end
	-- the counters under the power-ups show a sideways 8, the sign for infinity, in place of the number
	local counters = powerupHud.updatePowerupCounters
	powerupHud.updatePowerupCounters = function(self, ...)
		counters(self, ...)
		local items = { self:getChild("blackBirdButton") }
		for _, item in _G.ipairs(self:getChild("powerup_button").children) do items[#items + 1] = item end
		for _, item in _G.ipairs(items) do
			local counter = item.getChild and item:getChild("counter")
			if counter ~= nil then
				counter.text = "8"
				-- 4.0.0's Text has no rotation: the counter draws its 8 turned a quarter turn about where the number stood
				counter.draw = function(text, x, y)
					setFont(text.font)
					-- turned clockwise, the string's box (its width across, the font's height down) stands on end: its corner goes where that
					-- box stays centred on the number's place
					local w, h = _G.res.getStringWidth(text.text), _G.res.getFontHeight(text.font)
					setRenderState(_G.math.floor(text.x + x + h / 2), _G.math.floor(text.y + y - w / 2), 1, 1, _G.math.pi / 2, 0, 0)
					_G.res.drawString(text.group, text.text, 0, 0, "TOP", "LEFT")
					setRenderState(0, 0, 1, 1, 0, 0, 0)
				end
			end
		end
	end
	powerupHud:updatePowerupCounters()
	eventManager:notify({ id = events.EID_LEVEL_STARTED })   -- 4.0.0's level start, which its particle subsystem waits for
	if notificationsFrame ~= nil and not notificationsFrame.abEntered then notificationsFrame:onEntry() notificationsFrame.abEntered = true end   -- shown, as 4.0.0's MenuManager shows it
	powerupHud:returnToGame()   -- 4.0.0 shows the HUD's buttons (the Shockwave button among them) once the level starts
	powerupHud:layout()
	-- Seasons 6.6.2's Telebird button (its GameHud's teleportButton), in a frame of its own, as 4.0.0's HUD has no row of extra bird
	-- buttons. Seasons' row (layoutExtraBirdButtons) has the Telebird button first, where the row starts, and the Shockwave button one
	-- button's width to its right: the Telebird button takes the place of 4.0.0's Shockwave button, which moves along as in Seasons' row
	teleportHud = ui.Frame:new({ name = "extraBirdButton_parent" })
	local tb = ui.ImageButton:new({ name = "teleportButton", returnValue = "EXTRABIRD_BUTTON_CLICKED",
		meta = { buttonName = "teleportButton", powerupName = "teleport", unlimitedUse = true }, disabledReturnValue = "TOGGLE_POWERUPS_DISABLED" })
	teleportHud:addChild(tb)
	tb:setImage("TELEPORT_BUTTON")
	tb.activateOnRelease = true
	local layout = powerupHud.layout
	powerupHud.layout = function(self, ...)
		layout(self, ...)
		local bb = self:getChild("blackBirdButton")
		-- the button's picture is drawn half the size of its composite's bounds: its width is the step of the row, and its size is where it
		-- takes a click (else it would cover the Shockwave button)
		local x1, y1, x2, y2 = _G.res.getCompoSpriteBounds("", "TELEPORT_BUTTON")
		tb.w, tb.h = (x2 - x1) / 2, (y2 - y1) / 2
		tb.px, tb.py = tb.w / 2, tb.h / 2   -- the composite is drawn about its centre: the click area is centred on it too
		tb.x, tb.y = bb.x, bb.y
		bb.x = bb.x + tb.w
	end
	powerupHud:layout()
	commonScriptPath = keep
end)

-- 4.0.0's MenuManager passes the mouse to the frames it shows: a press, a hold and a release, at the cursor
-- Seasons 6.6.2's GameHud on its Telebird button (EXTRABIRD_BUTTON_CLICKED): the power-up is activated unless a tutorial, a power-up's
-- transition or the level's end is going on
local function teleportPointer(event)
	local value, meta = teleportHud:onPointerEvent(event, cursor.x, cursor.y)
	if value == "EXTRABIRD_BUTTON_CLICKED" and g_tutorialActive == nil and not powerupManager:isTransitioning() and not isLevelEnding() then
		if settingsWrapper:getItemAmount(meta.powerupName) > 0 or meta.unlimitedUse then
			powerupManager:activate(meta.powerupName, "ingame", meta.unlimitedUse)
		end
	end
	return value
end
local function placePowerupButton()
	-- (every frame, as this game's buttons follow the screen) the Mighty Eagle's button (below) stands right of this game's restart button, which this game places and scales by the screen
	-- (0.6 at 1024 wide, 1 at 1920): 4.0.0's power-up button, which keeps its own place, moves right when it would be under the Eagle's,
	-- one gap (the space between this game's pause and restart buttons) after the Eagle's button at its largest
	local pb = powerupHud:getChild("powerup_button")
	for _, item in _G.ipairs(pb and pb.children or {}) do
		if item.abSlotHit and pb.child_size then item.w, item.h, item.px, item.py = pb.child_size, pb.child_size, pb.child_size / 2, pb.child_size / 2 end
	end
	local pause = _G.type(g_ingamePausePage) == "table" and getItemByName(g_ingamePausePage.items, "ingameButtonPause")
	local restart = _G.type(g_ingamePausePage) == "table" and getItemByName(g_ingamePausePage.items, "ingameButtonRestart")
	if pb and pause and restart and spriteExists("BUTTON_USE_EAGLE") then   -- the Eagle is always on here (see levelLoaded)
		local step = restart.x - pause.x
		local gap = step - _G.res.getSpriteBounds("", restart.sprite) * (restart.xs or 1)
		local eagleRight = restart.x + step + _G.res.getSpriteBounds("", "BUTTON_USE_EAGLE") * (restart.xs or 1) / 2
		local left = eagleRight + gap + (pb.height or 0) * (pb.scaleX or 1) / 2
		if pb.x < left then pb.x = left end
	end
end

local hoveredButton = nil
local function hudPointer()
	if powerupHud == nil or cursor == nil then return end
	if teleportHud ~= nil then
		for _, e in _G.ipairs({ { keyPressed, "LPRESS" }, { keyHold, "LHOLD" }, { keyReleased, "LRELEASE" } }) do
			if e[1] ~= nil and e[1].LBUTTON and teleportPointer(e[2]) ~= nil then return end
		end
	end
	-- 4.0.0's buttons grow under the cursor (ImageButton: a "HOVER" pointer event returns the button under the cursor, which is told
	-- onMouseEnter, and the one it left onMouseLeave; its update then tweens hover_scale)
	-- (the event is given to the buttons themselves: 4.0.0's bar takes any event it is given as a touch)
	local hovered = nil
	local pbar = powerupHud:getChild("powerup_button")
	local teleportButton = teleportHud ~= nil and teleportHud:getChild("teleportButton") or nil
	-- (in the coordinates Frame.onPointerEvent gives a child: the point less each parent's x and y)
	for _, button in _G.ipairs(pbar and pbar.children or {}) do
		if hovered == nil and button.handlePointerEvent and button.visible == true and button.active == true then
			hovered = _G.select(3, button:handlePointerEvent("HOVER", cursor.x - powerupHud.x - pbar.x, cursor.y - powerupHud.y - pbar.y))
		end
	end
	if hovered == nil and teleportButton ~= nil and teleportButton.handlePointerEvent and teleportButton.visible == true then
		hovered = _G.select(3, teleportButton:handlePointerEvent("HOVER", cursor.x - teleportHud.x, cursor.y - teleportHud.y))
	end
	-- 4.0.0's power-up button itself is not an ImageButton and has no hover: it is given the ImageButton's (hover_scale up or down by
	-- 6.66 a second, drawn at tweenLinear(hover_scale, 1, 0.1, 1))
	local pb = powerupHud:getChild("powerup_button")
	if pb ~= nil then
		local r = (pb.height or 0) / 2
		local over = (cursor.x - pb.x) ^ 2 + (cursor.y - pb.y) ^ 2 < r * r
		pb.abHoverScale = _G.math.max(0, _G.math.min(1, (pb.abHoverScale or 0) + (over and 6.66 or -6.66) * (g_dt or 0)))
		-- only the button grows: its round background (the toggle button, INGAME_BUTTON_EMPTY) and its lightning bolt (the "slider",
		-- INGAME_BUTTON_POWERUPANIM) together. The power-up button's own picture is the bar's strip, and its scale is also the bar's:
		-- the strip and the icons keep their size and places
		local slider = nil
		for _, child in _G.ipairs(pb.children) do if child.name == "slider" then slider = child end end
		for _, part in _G.ipairs({ pb.toggle_button, slider }) do
			if part.abDrawSelf == nil and part.drawSelf ~= nil then
				part.abDrawSelf = part.drawSelf
				part.drawSelf = function(self, ...)
					local sx, sy = self.scaleX, self.scaleY
					local grow = tweenLinear(pb.abHoverScale or 0, 1, 0.1, 1)
					self.scaleX, self.scaleY = (sx or 1) * grow, (sy or 1) * grow
					local r = self.abDrawSelf(self, ...)
					self.scaleX, self.scaleY = sx, sy
					return r
				end
			end
		end
	end
	if hovered ~= hoveredButton then
		if hoveredButton ~= nil and hoveredButton.onMouseLeave then hoveredButton:onMouseLeave() end
		if hovered ~= nil and hovered.onMouseEnter then hovered:onMouseEnter() end
		hoveredButton = hovered
	end
	if keyPressed.LBUTTON then powerupHud:onPointerEvent("LPRESS", cursor.x, cursor.y) end
	if keyHold ~= nil and keyHold.LBUTTON then powerupHud:onPointerEvent("LHOLD", cursor.x, cursor.y) end
	if keyReleased.LBUTTON then powerupHud:onPointerEvent("LRELEASE", cursor.x, cursor.y) end
end

engine.on("update", function(dt, time)
	if ab40 == nil then return end
	dt = dt or 0
	g_dt = dt
	for _, f in _G.pairs(upvalue(ab40.update, 1)) do f(dt, time) end   -- 4.0.0's update
	if powerupManager == nil or objects.world == nil or currentGameMode ~= updateGame then return end
	-- 4.0.0's objects carry their definition's collider (the Super Seed reads it from the bird); given once the level's objects are made
	if not collidersGiven then
		collidersGiven = true
		-- slingShotBasePosition is where the first bird stands (levelStartPosition is worked out from it the same way in both games; this
		-- game sets levelStartPosition once the level's objects are made, after levelLoaded)
		local first = getNextBird(1)
		local r = first ~= nil and objects.world[first] ~= nil and objects.world[first].radius or 0
		local py = _G.select(2, _G.res.getSpritePivot("", "SLING_SHOT_01_BACK"))
		local sh = _G.select(2, _G.res.getSpriteBounds("", "SLING_SHOT_01_BACK"))
		slingShotBasePosition = { x = levelStartPosition.x, y = levelStartPosition.y + (sh - py) * physicsScale - r - 0.2 }
		birdCount = birdsCounter   -- 4.0.0's initLevel counts the level's birds (objects with controllable = true) into birdCount; this game counts them into birdsCounter
		for _, obj in _G.pairs(objects.world) do
			local def = obj.definition and blockTable.blocks[obj.definition]
			if obj.collider == nil and def ~= nil and def.collider ~= nil then obj.collider = def.collider end
		end
	end
	for _, f in _G.pairs(upvalue(ab40.updateGame, 1)) do f(dt, time) end   -- 4.0.0's updateGame
	powerupManager:update(dt)
	-- Seasons 6.6.2's update for its flash animations and its world's animations (gameWorldAnimations, the Telebird's): an animation follows
	-- its object (the object hidden while it plays, an idle one started again when it ends), and is updated
	local psf = s66g.physicsSpeedFactor or 1
	s66g.updateFlashAnimation(dt * psf)
	for _, list in _G.pairs(s66g.gameWorldAnimations or {}) do
		local stop = false
		for i = 1, #list do
			local a = list[i]
			if a.gameObjectName then
				local o = objects.world[a.gameObjectName]
				if o then
					a.xPos, a.yPos, a.rotation, a.scaleX, a.scaleY = o.x, o.y, o.angle, o.scaleX, o.scaleY
					if a.isAnimationPlaying then s66g.setVisible(a.gameObjectName, false)
					elseif a.animationType == "idleAnimation" and a.animationType ~= "slowDestroyAnimation" and a.animationType ~= "destroyAnimation" then a:startAnimation() end
				elseif a.isAnimationPlaying and a.animationType ~= "destroyOnTouchAnimation" and a.animationType ~= "slowDestroyAnimation"
					and a.animationType ~= "destroyAnimation" and a.animationType ~= "specialAnimation" then
					a:stopAnimation()
					stop = true
				end
			end
			if stop == false and a.isAnimationPlaying then a:update(dt * psf, time) end
		end
	end
	blocks.BlockScriptManager.update(dt, time)
	particleSystem:update(dt)
	if powerupHud ~= nil then
		hudPointer()
		placePowerupButton()
		powerupHud:update(dt)
		-- 4.0.0's notification frame (the power-ups' intro pictures, PowerupEffect): its MenuManager updates and draws it over the HUD
		if notificationsFrame ~= nil then notificationsFrame:update(dt) end
	end
	local objectUpdates = upvalue(ab40.updateGame, 2)
	for name, f in _G.pairs(objectUpdates) do
		if objects.world[name] then f(objects.world[name], dt) else objectUpdates[name] = nil end
	end
	-- 4.0.0's updateGame: the slingshot counts as pulled far enough to shoot once the rubber band is longer than g_restDistance
	if dragStarted then
		g_slingShotStretchedEnoughToShootBird = g_restDistance < distance(levelStartPosition.x, levelStartPosition.y, rubberBandPos.x, rubberBandPos.y)
	else
		g_slingShotStretchedEnoughToShootBird = false
	end
	-- 4.0.0's updateBird: a bird whose bomb timer or Pink Bird timer is not running and that the Super Seed is growing grows a step
	for _, obj in _G.pairs(objects.world) do
		if obj.controllable and obj.superseed_timer
			and not (obj.bombTimer ~= nil and not obj.disableTimedSpecialty) and not (obj.pinkTimer ~= nil and not obj.disableTimedSpecialty) then
			obj.superseed_timer = obj.superseed_timer + dt
			superSeedResizeBird(obj.name, obj, getObjectDefinition(obj.name))
		end
	end
	-- Seasons names a block's material materialName; this game's objects carry it as material (its removeBlocks looks up
	-- blockTable.materials[material]): the Boom Box's crates and parachutes are given theirs
	for name, obj in _G.pairs(objects.world) do
		if obj.material == nil then
			local def = getObjectDefinition(name)
			if def ~= nil and def.materialName ~= nil then obj.material = def.materialName end
		end
	end
	-- 4.0.0's updateBird: a shot bird that is not a superseed bird (nor the Eagle) runs its trail (the King Sling's superSlingTrail, a local
	-- function of 4.0.0's gamelogic: while the bird has not collided and g_slingshot_power > 1, one particle every particleTimerLimit)
	local trail = upvalue(ab40.updateBird, 1)
	for _, obj in _G.pairs(objects.world) do
		if obj.controllable and obj.shot == true and not obj.superseed_timer and not obj.isMightyEagle then trail(obj, dt) end
	end
	-- 4.0.0 multiplies the Boomerang Bird's forces and speed limits by g_slingshot_power when its ability starts
	if flyingBird ~= nil and flyingBird.boomerangActive and not flyingBird.boomerangPowered then
		flyingBird.boomerangPowered = true
		flyingBird.boomerangXForce = flyingBird.boomerangXForce * g_slingshot_power
		flyingBird.boomerangYForce = flyingBird.boomerangYForce * g_slingshot_power
		flyingBird.boomerangMinXVel = flyingBird.boomerangMinXVel * g_slingshot_power
		flyingBird.boomerangMaxXVel = flyingBird.boomerangMaxXVel * g_slingshot_power
	end
end)

-- 4.0.0's drawGame: the extra draw functions marked beforeBlocks are drawn before the blocks, the others after them
local function extraDraws(before)
	for _, e in _G.pairs(g_extra_draw_functions or {}) do
		if not e.z and (e.beforeBlocks and true or false) == before then e.func(e.param) end
	end
end
engine.on("drawBackground", function()
	if powerupManager == nil or objects.world == nil or currentGameMode ~= updateGame then return end
	extraDraws(true)
end)

engine.on("drawGame", function()
	if powerupManager == nil or objects.world == nil then return end
	if currentGameMode == updateGame or currentMenuPage == pausePage then extraDraws(false) end
	powerupManager:draw(worldScale)
	-- Seasons 6.6.2's drawGame: the world's animations that play are drawn, but for an idle one on its object
	if s66g ~= nil and (currentGameMode == updateGame or currentMenuPage == pausePage) then
		for _, list in _G.pairs(s66g.gameWorldAnimations or {}) do
			for i = 1, #list do
				local a = list[i]
				if a.isAnimationPlaying and (not a.gameObjectName or a.animationType ~= "idleAnimation") then a:draw() end
			end
		end
	end
end)

-- the HUD is drawn over the game, as 4.0.0's MenuManager draws its frames (Frame.draw at 0, 0)
engine.on("drawGame", function()
	-- (4.9.2) also under the pause page, as the game's own HUD is (the pause page draws the game behind it)
	if powerupHud == nil or objects.world == nil or (currentGameMode ~= updateGame and currentMenuPage ~= pausePage) then return end
	for _, child in _G.ipairs(powerupHud.children) do if child.abHidden then child.visible = false end end
	setRenderState(0, 0, 1, 1, 0)
	ui.Frame.draw(powerupHud, 0, 0)
	if notificationsFrame ~= nil then setRenderState(0, 0, 1, 1, 0) notificationsFrame:draw(0, 0) end
	if teleportHud ~= nil then ui.Frame.draw(teleportHud, 0, 0) end
end)

-- The Mighty Eagle's button in the level, as Angry Birds 1.6.3 (iPhone) has it: BUTTON_USE_EAGLE beside the game's buttons, swelling and
-- shrinking (its scale cos(timer * 6) * 0.25 + 0.75) once 1.6.3 starts it, shown while the Eagle can be called (not in the extra worlds, not once the sardine
-- is out). 1.6.3 puts it right of its menu button; this game has its restart button there, so it stands right of the restart button, one
-- button's step further (the restart button's distance from the pause button), its top at the screen's top. A press calls the Eagle as
-- 1.6.3's launchEagleBaitInGame does, with this game's launchEagleBait.
local eagleButtonTimer = 0
local eagleLevelCompleteWrapped = false
local function eagleButton()
	if settings == nil or settings.mightyEagleEnabled ~= true or inExtraWorld == true or eagleBaitLaunched == true or (currentGameMode ~= updateGame and currentGameMode ~= updateLevelComplete)
		or _G.type(g_ingamePausePage) ~= "table" or not spriteExists("BUTTON_USE_EAGLE") then return nil end
	local pause = getItemByName(g_ingamePausePage.items, "ingameButtonPause")
	local restart = getItemByName(g_ingamePausePage.items, "ingameButtonRestart")
	if pause == nil or restart == nil or restart.x == nil or pause.x == nil then return nil end
	-- this game draws its buttons' (iPad size) pictures at the buttons' own scale (xs, ys: 0.6 on the PC): the Eagle's button too
	local bw, bh = _G.res.getSpriteBounds("", "BUTTON_USE_EAGLE")
	bw, bh = bw * (restart.xs or 1), bh * (restart.ys or 1)
	return restart.x + (restart.x - pause.x), bh / 2, bw, bh, restart.x - pause.x
end
local function launchEagleBaitInGame()
	rubberBandPos.x = levelStartPosition.x
	rubberBandPos.y = levelStartPosition.y
	rubberBandSpeed = 0
	if currentBirdName ~= nil and objects.world[currentBirdName].shot ~= true then
		removeBird(objects.world[currentBirdName])
	elseif birdToSlingshotBirdName ~= nil then
		removeBird(objects.world[birdToSlingshotBirdName])
		currentBirdIndex = currentBirdIndex + 1
	end
	local nextBirdName = nil
	repeat
		currentBirdIndex = currentBirdIndex + 1
		nextBirdName = getNextBird(currentBirdIndex)
		if nextBirdName ~= nil then
			removeBird(objects.world[nextBirdName])
		end
	until nextBirdName == nil
	currentBirdIndex = currentBirdIndex - 1
	birdToSlingshotBirdName = nil
	currentBirdName = nil
	launchEagleBait(g_dt or 0)
	fillInNextBird = true
end
-- 1.6.3's button state: inGameEagleButtonVisible (set when the level is loaded, cleared when the Eagle is called and when the level is
-- complete while the Eagle can be called) and inGameEagleButtonScale (nil: drawn at its size; set to 1 when a pig dies and one is left,
-- or when the last goal is destroyed; then, while the button is visible, cos(timer * 6) * 0.25 + 0.75, and once it is hidden it
-- shrinks by 3 a second until it is gone)
local eagleButtonVisible, eagleButtonScale, eagleGoalsLeft, eagleHover = false, nil, nil, 0
local eagleLastCompleteTimer = 0
local function eagleUnavailable() return _G.type(isEagleUnavailableForShot) == "function" and isEagleUnavailableForShot() == true end
engine.on("levelLoaded", function()
	eagleButtonTimer, eagleButtonScale, eagleGoalsLeft, eagleHover = 0, nil, nil, 0
	eagleButtonVisible = settings ~= nil and settings.mightyEagleEnabled == true and inExtraWorld ~= true and eagleBaitLaunched ~= true
	-- 1.6.3's initLevelComplete: the button is hidden (and shrinks away) when the Eagle could still be called
	if _G.type(initLevelComplete) == "function" and not eagleLevelCompleteWrapped then
		eagleLevelCompleteWrapped = true
		local complete = initLevelComplete
		initLevelComplete = function(...)
			if not eagleUnavailable() then eagleButtonVisible = false end
			return complete(...)
		end
	end
end)
engine.on("update", function(dt)
	-- (4.9.2) the bird camera (doItAllCamera) springs its zoom from animationWorldScale2, which the game sets only when a bird leaves the
	-- slingshot; a bird that reaches the camera another way (a power-up's bird) before the first shot of the session found it nil
	if animationWorldScale2 == nil and cameraTargetObject ~= nil and worldScale ~= nil then animationWorldScale, animationWorldScale2 = worldScale, worldScale end
	if currentGameMode ~= updateGame then return end
	local left = 0
	for _, goal in _G.pairs(levelGoals or {}) do left = left + 1 end
	if eagleGoalsLeft ~= nil and left < eagleGoalsLeft then
		if left == 1 and eagleButtonVisible and not eagleUnavailable() then eagleButtonScale = 1 end   -- one pig left
		if left == 0 and not eagleUnavailable() then eagleButtonScale = 1 end                       -- the last goal destroyed
	end
	eagleGoalsLeft = left
	-- 1.6.3's initLevelComplete (inGameEagleButtonVisible = false unless the Eagle sleeps) is, in this game, the moment updateGame starts the
	-- level's end: levelCompleteTimer is set when checkLevelComplete() first holds (the birds left are then counted). The button shrinks away
	if (levelCompleteTimer or 0) > 0 and (eagleLastCompleteTimer or 0) <= 0 and _G.type(checkLevelComplete) == "function" and checkLevelComplete()
		and not eagleUnavailable() then
		eagleButtonVisible = false
	end
	eagleLastCompleteTimer = levelCompleteTimer
	if eagleButtonScale ~= nil then
		eagleButtonTimer = eagleButtonTimer + dt * 6
		if eagleButtonVisible then
			eagleButtonScale = _G.math.cos(eagleButtonTimer) * 0.25 + 0.75
		else
			eagleButtonScale = eagleButtonScale - dt * 3
			if eagleButtonScale <= 0 then eagleButtonScale = nil end
		end
	end
	-- it takes a press within half a button's step of its middle, as the pause and restart buttons beside it do
	local x, y, w, h, step = eagleButton()
	-- under the cursor it grows as this game's own buttons do (their mouseStateTargetScale 1.1, reached in mouseStateTargetTime 0.15)
	local over = x ~= nil and eagleButtonVisible and cursor ~= nil and _G.math.abs(cursor.x - x) < step / 2 and _G.math.abs(cursor.y - y) < step / 2
	eagleHover = _G.math.max(0, _G.math.min(0.15, eagleHover + (over and dt or -dt)))
	if over and keyPressed.LBUTTON then
		if eagleUnavailable() then
			eagleInfoTimer = 3.0   -- 1.6.3: the Eagle is sleeping
		else
			eagleButtonVisible = false
			launchEagleBaitInGame()
		end
		skipInput = true
	end
end)
engine.on("drawGame", function()
	if not (eagleButtonVisible or eagleButtonScale ~= nil) then return end
	local x, y, w, h = eagleButton()
	if x == nil then return end
	-- 1.6.3 draws BUTTON_USE_EAGLE_DISABLED while the Eagle cannot be called
	local sprite = eagleUnavailable() and spriteExists("BUTTON_USE_EAGLE_DISABLED") and "BUTTON_USE_EAGLE_DISABLED" or "BUTTON_USE_EAGLE"
	local s = (eagleButtonScale or 1) * (1 + 0.1 * eagleHover / 0.15)
	setRenderState(0, 0, 1, 1, 0)
	_G.res.drawSprite("", sprite, x - w * s / 2, y - h * s / 2, "LEFT", "TOP", w * s, h * s)
end)

-- The bar's "+" (4.0.0: OPEN_SHOP_FROM_PLUS_SIGN, which opens 4.0.0's shop): here it shows what 4.0.0 shows when a bundle has been bought
-- (iap/shop_config.lua onItemPurchaseSucceeded): its PowerupReward pop-up (menus/reward_popups.lua) with g_shop_success_popups.bundle's
-- UI_POWERUPS_BUNDLE and TEXT_POWERUP_RECIEVED_BUNDLE, the amount of one power-up of the bundle (iap_config.lua's bundle_8x, the smallest:
-- 2 of each), initial_shade 0.65, for 2.5 seconds. Nothing is bought: the counters do not change.
powerupBundle = { item = { superseed = 2, kingsling = 2, slingscope = 2, birdquake = 2 } }   -- iap_config.lua bundle_8x.powerup_quantity
local rewardLoaded = false
_G.shop = { openFromGame = function(itemGroup, from)
	if ab40 == nil or notificationsFrame == nil then return end
	if not rewardLoaded then
		rewardLoaded = true
		ab40.loadLuaFileToObject("extra_powerups/40/scripts_common/menus/reward_popups.lua", ab40, "rewardPopups")
		_G.res.addTextGroupSet("extra_powerups/40/localization/TEXTS_BASIC.dat")   -- 4.0.0's texts that this game's TEXTS_BASIC lacks
	end
	local PowerupReward = ab40.rewardPopups and ab40.rewardPopups.PowerupReward
	if PowerupReward == nil then return end
	local amount = 0
	for _, n in _G.pairs(powerupBundle.item) do amount = 0 + n end   -- onItemPurchaseSucceeded: the last of the bundle's quantities
	notificationsFrame:addTimedChild(PowerupReward:new({ image = "UI_POWERUPS_BUNDLE", message = "TEXT_POWERUP_RECIEVED_BUNDLE", amount = amount,
		initial_shade = 0.65 }), 2.5)
end }
-- Not called by anything: what a bundle gives, its quantity of each power-up (settingsWrapper:setItemAmount, as 4.0.0's shop does when a
-- purchase arrives). A mod can call it, for instance from the "+": powerupBundleAddToEach(powerupBundle.item)
function powerupBundleAddToEach(quantities)
	for name, n in _G.pairs(quantities) do
		settingsWrapper:setItemAmount(name, settingsWrapper:getItemAmount(name) + n)
	end
	if powerupHud ~= nil and powerupHud.updatePowerupCounters then powerupHud:updatePowerupCounters() end
end

-- The Boom Box's crates (Seasons 6.6.2's MagicBox and MagicBoxProtected) carry floatability = 0.8 in their definition: Seasons uses it for
-- buoyancy in water only, and they fall like any block. This game's per-step forces take floatability from an object's definition as
-- Classic 3.x / 4.0's bubbles use it (against gravity, at all times), which made the crates fall at a fraction of the gravity. Each crate
-- gets floatability 0 of its own, which those forces read first.
engine.on("update", function()
	if objects == nil or objects.world == nil then return end
	for _, o in _G.pairs(objects.world) do
		if (o.definition == "MagicBox" or o.definition == "MagicBoxProtected") and _G.rawget(o, "floatability") == nil then _G.rawset(o, "floatability", 0) end
	end
end)
