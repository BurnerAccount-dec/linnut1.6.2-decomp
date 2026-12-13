-- Part of extras/extra_scripts.lua (loaded by it, in the order of its list; delete this file or its line there to leave it out).
-- 18. Bird line-up (4.8)
-- Swap the bird waiting on the slingshot for another one: birdLineup.key (Tab) moves it to the next bird of birdLineup.birds, round and round.
-- The new bird keeps its place in the line (the birds behind it stay as they are) and counts for the end-of-level bonus like any other.
-- Birds from other games, with their own pictures and definitions, can join the list. Their pictures are those games' own sheets: copy them into
-- a folder named extra_birds in the game's data folder (beside scripts), one folder per game:
--   extra_birds/space/INGAME_BIRDS_1.dat and INGAME_BIRDS_1.pvr   from Angry Birds Space 1.1.0 (iPhone): Payload/AngryBirdsSpace-iPhone.app/data_iphone/images/480x320/
-- A bird whose pictures are missing is left out of the list. Its definition comes from its own game (Space: scripts/birds.lua), in Classic's names.
--   IceBird (Space): its blast freezes, as in Space: what it reaches turns to glass with icicles and, after birdLineup.ice.thawTime seconds, bursts and is pushed away.
--
--   birdLineup.enabled = false        off
--   birdLineup.key = "SPACE"          Space instead of Tab (with the debug keys on, Space also changes the mouse cursor's look in 1.6.2)
--   birdLineup.birds = { ... }        the list, by definition name

birdLineup = birdLineup or {
	enabled = true,
	key = "TAB",
	birds = { "RedBird", "SmallBlueBird", "YellowBird", "BlackBird", "BasicBird2", "BoomerangBird", "RedBigBird", "IceBird",
		"TeleportBird", "BlackBird_Shockwave", "PinkBird", "GlobeBird", "FinnBigBird" },
	folder = "extra_birds",
	ice = { thawTime = 5.95 },   -- Space (gamelogic.lua makeExplosion, freezingObjects.timer): frozen blocks are light blocks for thawTime seconds, then shatter
}

do
	local pairs, ipairs, type, math = _G.pairs, _G.ipairs, _G.type, _G.math
	local L = birdLineup
	local loaded = nil          -- the block table the extra birds were added to (the game makes a new one on every level load)
	local sheetsLoaded = {}      -- the sheet files already loaded (they stay loaded between levels)

	-- Angry Birds Seasons 6.6.2's sheets the Seasons birds need (copied into extra_birds/seasons), and Classic's own sheets loaded again after them
	local seasonsSheets = { "seasons/INGAME_BIRDS_1.sheet.json",
		"seasons/INGAME_INGAME_FINN_1.sheet.json",
		"seasons/INGAME_POWERUPS_TELEPORT_1.sheet.json",
		"seasons/INGAME_POWERUPS_TELEPORT_PNG_1.sheet.json",
		"seasons/INGAME_POWERUPS_SHOCKWAVE_1.sheet.json",
		"seasons/INGAME_POWERUPS_BIRDS_1_1.sheet.json" }
	local seasonsRestore = { "INGAME_BIRDS_1.dat", "INGAME_BIRDS_2.dat" }

	-- the definitions of the birds from other games, in Classic's names; each needs its sheet and the sprite named in check
	local extra = {
		IceBird = {
			-- the sheets of Space it needs (its particles sheet shares names with Classic's: Classic's own is loaded again after it, so only the ice pictures stay)
			sheets = { "space/INGAME_BIRDS_1.dat", "space/INGAME_SCORES_1.dat", "space/INGAME_PARTICLES_1.dat" },
			restore = { "INGAME_PARTICLES_1.dat" },
			check = "BIRD_SPACE_ICE_NORMAL",
			sounds = { ice_launch = "IceLaunch.mp3", ice_special = "IceSpecial.mp3", ice_collision_1 = "IceCollision01.mp3", ice_collision_2 = "IceCollision02.mp3",
				ice_collision_3 = "IceCollision03.mp3", ice_collision_4 = "IceCollision04.mp3", ice_collision_5 = "IceCollision05.mp3" },
			audioGroups = { ice_collision = { "ice_collision_1", "ice_collision_2", "ice_collision_3", "ice_collision_4", "ice_collision_5" } },
			-- Space's own (scripts/particles.lua): the ice blast and its snowballs; the shards the bird leaves when it is destroyed
			particles = {
				iceExplosion = { sprites = { "EXPLOSION_ICE" }, minVel = 0, maxVel = 0, minAngleVel = 3, maxAngleVel = 5, minScaleBegin = 3.5, maxScaleBegin = 3.5,
					minScaleEnd = 0, maxScaleEnd = 0, lifeTime = 0.25, gravityX = 0, gravityY = 0 },
				iceExplosionBuff = { sprites = { "P_SNOWBALL_1", "P_SNOWBALL_2" }, minVel = 1000, maxVel = 1500, minAngleVel = 1, maxAngleVel = 5,
					minScaleBegin = 0.5, maxScaleBegin = 1, minScaleEnd = 0.05, maxScaleEnd = 0.05, lifeTime = 0.2, gravityX = 0, gravityY = 0 },
				iceShards = { sprites = { "ICE_PARTICLE_1" }, minVel = -120, maxVel = 120, minAngleVel = -8, maxAngleVel = 8, minScaleBegin = 1.2, maxScaleBegin = 2,
					minScaleEnd = 0.3, maxScaleEnd = 0.5, lifeTime = 1.2, gravityX = 0, gravityY = 120 },
				steamBuff = { sprites = { "P_STEAM_1", "P_STEAM_2", "P_STEAM_3" }, minVel = -100, maxVel = 100, amount = 5, minAngleEmitter = -180, maxAngleEmitter = 180,
					minAngleVel = -0.7, maxAngleVel = 0.7, minScaleBegin = 1, maxScaleBegin = 1.5, minScaleEnd = 0.8, maxScaleEnd = 1, lifeTime = 2, gravityX = 0, gravityY = 0 },
			},
			def = {   -- Angry Birds Space 1.1.0, scripts/birds.lua (IceBird), in Classic's names
				type = "circle", radius = 1, friction = 0, restitution = 0, density = 3, controllable = true, material = "rock", strength = 20,
				sprite = "BIRD_SPACE_ICE_NORMAL", spriteFlying = "BIRD_SPACE_ICE_FLY_1", spriteCollision = "BIRD_SPACE_ICE_COLLIDED",
				spriteYell = "BIRD_SPACE_ICE_SCREAM", spriteBlink = "BIRD_SPACE_ICE_BLINK", spriteAction = "HUD_ICON_EXPLOSION", spriteScore = "SCORE_10K_ICE",
				damageFactors = "BlackBirdDamageFactors", group = "birds", groupIndex = 5, particles = "iceShards", particlesAmountLimits = { 12, 20 },
				particlesTrail = "bombBirdTrail", collisionSound = "ice_collision", launchSound = "ice_launch", specialSound = "ice_special",
				selectionSound = "bird_04_select", unselectionSound = "bird_04_unselect",
				-- Space: freezeBomb, explosionRadius 11, explosionForce 2000, explosionDamageRadius 8, explosionDamage 200, ignoreParticles; its tap (useBombSpecialty),
				-- its hit (blackBirdCollided) and its fuse (sprites.timer, specialParticles) are this file's ports, so Classic's own specialty is switched off
				specialty = "CUSTOM", freezeBomb = true, explosionRadius = 11, explosionForce = 2000, explosionDamageRadius = 8, explosionDamage = 200, ignoreParticles = true,
				timerSprites = { "BIRD_SPACE_ICE_BLOW_1", "BIRD_SPACE_ICE_BLOW_2", "BIRD_SPACE_ICE_BLOW_3" }, specialParticles = { "steamBuff", "iceExplosionBuff", "iceExplosion" },
				useLegacyCollisionPath = true,
			},
		},
		-- Angry Birds Seasons 6.6.2 (iPhone), blocks/birds.lua; Classic's names (material, not materialName). Their sheets share names with Classic's
		-- bird sheets: Classic's own are loaded again after them, so only the Seasons pictures stay. Their tap abilities are not ported yet
		TeleportBird = {
			sheets = seasonsSheets, restore = seasonsRestore,
			 check = "TELEPORT_BIRD",
			def = { type = "circle", radius = 1, friction = 0.3, restitution = 0.03, density = 6, controllable = true, material = "rock", strength = 60,
				sprite = "TELEPORT_BIRD", spriteFlying = "TELEPORT_BIRD_FLYING", spriteCollision = "TELEPORT_BIRD_COLLISION", spriteYell = "TELEPORT_BIRD_YELL",
				spriteBlink = "TELEPORT_BIRD_BLINK", spriteScore = "10K_PINK", damageFactors = "TeleportBirdDamageFactors", particles = "blackBuff",
				collisionSound = "bird_04_collision", launchSound = "bird_04_flying", specialSound = "birds_bomb_shockwave_02", selectionSound = "bird_04_select",
				unselectionSound = "bird_04_unselect", useLegacyCollisionPath = true, floatability = 1, specialty = "CUSTOM" },
			-- 6.6.2 blockConstants.lua; its ability is 20_teleport_bird.lua
			damageFactorTables = { TeleportBirdDamageFactors = { damageMultiplier = { wood = 3, rock = 3, light = 3, immovable = 0, staticGround = 0 },
				velocityMultiplier = { wood = 1.8, rock = 1.8, light = 1.8, immovable = 1 } } },
		},
		BlackBird_Shockwave = {
			-- Time Travel's PARTICLES_1 holds the wave's BLACK_ELECTRO_TOP sprites; Classic's particles are loaded again after it
			sheets = { "seasons/INGAME_BIRDS_1.sheet.json", "seasons/INGAME_INGAME_FINN_1.sheet.json", "seasons/INGAME_POWERUPS_TELEPORT_1.sheet.json",
				"seasons/INGAME_POWERUPS_TELEPORT_PNG_1.sheet.json", "seasons/INGAME_POWERUPS_SHOCKWAVE_1.sheet.json", "seasons/INGAME_POWERUPS_BIRDS_1_1.sheet.json",
				"timetravel/PARTICLES_1.sheet.json" },
			restore = { "INGAME_BIRDS_1.dat", "INGAME_BIRDS_2.dat", "INGAME_PARTICLES_1.dat" },
			check = "BIRD_GREY_BLUE",
			-- Time Travel (blocks.lua BlackBird_Shockwave); its shockwave is 19_shockwave_bird.lua (onTriggerSpecialty = triggerBlackBirdSpecialtyShockwave)
			def = { type = "circle", radius = 1, friction = 0.3, restitution = 0.03, density = 6, controllable = true, material = "rock", strength = 60,
				sprite = "BIRD_GREY_BLUE", spriteFlying = "BIRD_GREY_BLUE_FLYING", spriteCollision = "BIRD_GREY_BLUE_FLYING", spriteYell = "BIRD_GREY_BLUE_YELL",
				spriteBlink = "BIRD_GREY_BLUE_BLINK", spriteAction = "HUD_ICON_EXPLOSION", spriteScore = "10K_BLACK",
				spriteSpecial1 = "BIRD_GREY_BLUE_1", spriteSpecial2 = "BIRD_GREY_BLUE_2", spriteSpecial3 = "BIRD_GREY_BLUE_3", damageFactors = "BlackBirdDamageFactors",
				particles = "blackBuff", particlesTrail = "bombBirdTrail", collisionSound = "bird_04_collision", launchSound = "bird_04_flying",
				specialSound = "birds_bomb_shockwave_02", selectionSound = "bird_04_select", unselectionSound = "bird_04_unselect",
				explosionRadius = 5, explosionForce = 40000, explosionDamageRadius = 5, explosionDamage = 150, explosionBoostForce = 500,
				useLegacyCollisionPath = true, specialty = "CUSTOM", z_order = 5 },
		},
		-- Pink Bird and Globe (Puffer) Bird: Angry Birds Time Travel's blocks.lua, in Classic's names (material for materialName; its particle table's
		-- collision feathers as the particles name). Their abilities are 21_bubbles_puffer.lua
		PinkBird = {
			sheets = seasonsSheets, restore = seasonsRestore,
			check = "BIRD_PINK",
			sounds = { pink_collision_01 = "pink_collision_01.ogg", pink_collision_02 = "pink_collision_02.ogg", pink_collision_03 = "pink_collision_03.ogg",
				pink_collision_04 = "pink_collision_04.ogg", pink_collision_05 = "pink_collision_05.ogg", pink_activate_01 = "pink_activate_01.ogg",
				pink_activate_02 = "pink_activate_02.ogg", pink_activate_03 = "pink_activate_03.ogg", pink_launch_01 = "pink_launch_01.ogg",
				pink_launch_02 = "pink_launch_02.ogg", pink_launch_03 = "pink_launch_03.ogg", pink_special_01 = "pink_special_01.ogg",
				pink_special_02 = "pink_special_02.ogg", pink_special_03 = "pink_special_03.ogg" },
			soundDir = "seasons",
			audioGroups = { pink_bird_collision = { "pink_collision_01", "pink_collision_02", "pink_collision_03", "pink_collision_04", "pink_collision_05" },
				pink_bird_activate = { "pink_activate_01", "pink_activate_02", "pink_activate_03" },
				pink_bird_launch = { "pink_launch_01", "pink_launch_02", "pink_launch_03" },
				pink_bird_special = { "pink_special_01", "pink_special_02", "pink_special_03" } },
			-- Time Travel scripts/particles (pinkBuff, sonicBoom, bubblePop, bubblePopBig), without their sheet names
			particles = {
				pinkBuff = { minScaleBegin = 1, maxScaleBegin = 2.7, gravityY = -10, sprites = { "PINK_FEATHER_1", "PINK_FEATHER_2", "PINK_FEATHER_3", "PINK_FEATHER_1",
					"PINK_FEATHER_2", "PINK_FEATHER_3", "SMOKE_BUFF_1", "SMOKE_BUFF_2" }, emitter_box = { maxVelY = 50, minVelY = -50, minVelX = -50, maxVelX = 50 },
					maxAngleVel = 5, maxScaleEnd = 1, minScaleEnd = 0.2, gravityX = 0, minAngleVel = -5, lifeTime = 1 },
				sonicBoom = { maxScaleEnd = 3.75, maxScaleBegin = 0.75, sprites = { "P_BIRDBUBBLE_3" }, gravityY = 0,
					emitter_box = { maxVelY = 0, minVelX = 0, minVelY = 0, maxVelX = 0 }, minAngleVel = 0, minScaleEnd = 3.75, minScaleBegin = 0.75, gravityX = 0,
					maxAngleVel = 0, lifeTime = 0.5 },
				bubblePop = { minScaleBegin = 1, maxScaleBegin = 1, animation = "lifeTime", sprites = { "P_BUBBLE_POP_1", "P_BUBBLE_POP_2", "P_BUBBLE_POP_3" },
					gravityY = 0, emitter_box = { maxVelY = 0, minVelX = 0, minVelY = 0, maxVelX = 0 }, minAngleVel = 0, minScaleEnd = 1, maxScaleEnd = 1,
					gravityX = 0, maxAngleVel = 0, lifeTime = 0.2 },
				bubblePopBig = { minScaleBegin = 3.75, maxScaleBegin = 3.75, animation = "lifeTime", sprites = { "P_BUBBLE_POP_1", "P_BUBBLE_POP_2", "P_BUBBLE_POP_3" },
					gravityY = 0, emitter_box = { maxVelY = 0, minVelX = 0, minVelY = 0, maxVelX = 0 }, minAngleVel = 0, minScaleEnd = 3.75, maxScaleEnd = 3.75,
					gravityX = 0, maxAngleVel = 0, lifeTime = 0.05 },
			},
			damageFactorTables = { PinkBirdDamageFactors = { damageMultiplier = { wood = 0.5, rock = 0.5, light = 0.5, immovable = 0, staticGround = 0, snowStaticFragile = 1, vial = 0.1 },
				velocityMultiplier = { wood = 1, rock = 1, light = 1, immovable = 1 } } },
			def = { type = "circle", radius = 0.85, friction = 0.3, restitution = 0.43, allowRoll = true, density = 6, damageFactors = "PinkBirdDamageFactors",
				controllable = true, material = "wood", strength = 60, group = "birds", specialty = "CUSTOM", tutorialInfo = "TUTORIAL_10", floatability = 1,
				specialtyRadius = 7, specialtyDuration = 3, specialtyDisabledInsideSucker = true,
				sprite = "BIRD_PINK", spriteFlying = "BIRD_PINK", spriteCollision = "BIRD_PINK", spriteAction = "HUD_ICON_NOTE", spriteScore = "10K_PINK",
				spriteYell = "BIRD_PINK", spriteSpecial = "BIRD_PINK_RELEASE", spriteBlink = "BIRD_PINK_BLINK", spriteBurp = "BIRD_PINK_RELEASE",
				particles = "pinkBuff", particlesTrail = "redBirdTrail", collisionSound = "pink_bird_collision", launchSound = "pink_bird_launch",
				specialSound = "pink_bird_special", selectionSound = "pink_bird_activate", unselectionSound = "bird_01_unselect", useLegacyCollisionPath = true },
		},
		GlobeBird = {
			sheets = seasonsSheets, restore = seasonsRestore,
			check = "BIRD_PUFFER_1",
			sounds = { Globe_Bird_Hit_1 = "Globe_Bird_Hit_1.ogg", Globe_Bird_Hit_2 = "Globe_Bird_Hit_2.ogg", Globe_Bird_Hit_3 = "Globe_Bird_Hit_3.ogg",
				Globe_Bird_Hit_4 = "Globe_Bird_Hit_4.ogg", Globe_Bird_Special_Activation_1 = "Globe_Bird_Special_Activation_1.ogg",
				Globe_Bird_Special_Activation_2 = "Globe_Bird_Special_Activation_2.ogg", Globe_Bird_Special_Activation_3 = "Globe_Bird_Special_Activation_3.ogg",
				Globe_Bird_Launch_3 = "Globe_Bird_Launch_3.ogg", Globe_Bird_Selection_1 = "Globe_Bird_Selection_1.ogg",
				Globe_Bird_Death_remove_1 = "Globe_Bird_Death_remove_1.ogg" },
			soundDir = "seasons",
			audioGroups = { globe_hit = { "Globe_Bird_Hit_1", "Globe_Bird_Hit_2", "Globe_Bird_Hit_3", "Globe_Bird_Hit_4" },
				globe_special = { "Globe_Bird_Special_Activation_1", "Globe_Bird_Special_Activation_2", "Globe_Bird_Special_Activation_3" } },
			particles = {
				orangeBuff = { minScaleBegin = 1, maxScaleBegin = 2.7, gravityY = -10, sprites = { "ORANGE_FEATHER_1", "ORANGE_FEATHER_2", "ORANGE_FEATHER_3",
					"ORANGE_FEATHER_1", "ORANGE_FEATHER_2", "ORANGE_FEATHER_3" }, emitter_box = { maxVelY = 50, minVelY = -50, minVelX = -50, maxVelX = 50 },
					maxAngleVel = 5, maxScaleEnd = 1, minScaleEnd = 0.2, gravityX = 0, minAngleVel = -5, lifeTime = 1 },
			},
			damageFactorTables = {
				GlobeBirdDamageFactors = { damageMultiplier = { wood = 3, rock = 1.5, light = 3, immovable = 0, staticGround = 0, snowStaticFragile = 5, vial = 0.1 },
					velocityMultiplier = { wood = 4, rock = 4, light = 4, immovable = 1 } },
				GlobeBirdBigDamageFactors = { damageMultiplier = { wood = 0, rock = 0, light = 0, immovable = 0, staticGround = 0, snowStaticFragile = 0, vial = 0 },
					velocityMultiplier = { wood = 2, rock = 2, light = 2, immovable = 1 } } },
			def = { type = "circle", scale = 0.3, radius = 0.85, friction = 0.3, restitution = 0.25, density = 5, allowRoll = true, group = "birds",
				damageFactors = "GlobeBirdDamageFactors", controllable = true, material = "rock", strength = 60, particles = "orangeBuff", particlesTrail = "redBirdTrail",
				tutorialInfo = "TUTORIAL_9", hasExtraTutorial = true, useLegacyCollisionPath = true, rotateWhileFlying = true, z_order = 2, specialty = "CUSTOM",
				specialtyAvailableAfterCollision = true, specialtyDestroysSucker = true, specialtyDestroysBubble = true, canBeTrappedBySuckerAfterSpecialty = false,
				automaticPuffDelay = 1.5, directionChangeTime = 0.05, directionChangeMagnitude = 50, puffTime = 1.5, deathTime = 1.5,
				manuallyRemovedAfterCollision = true, explosionRadius = 8, explosionForce = 45000, explosionDamageRadius = 5, explosionDamage = 0,
				sprite = "BIRD_PUFFER_1", spriteFlying = "BIRD_PUFFER_1", spriteYell = "BIRD_PUFFER_YELL", spriteAction = "BIRD_PUFFER_1", spriteScore = "10K_ORANGE",
				spriteBlink = "BIRD_PUFFER_BLINK", spriteSpecial = "BIRD_PUFFER_2",
				puffedValues = { radius = 7.5, friction = 0.5, restitution = 0, density = 0.1, damageFactors = "GlobeBirdBigDamageFactors" },
				collisionSound = "globe_hit", launchSound = "Globe_Bird_Launch_3", specialSound = "globe_special", selectionSound = "Globe_Bird_Selection_1",
				unselectionSound = "bird_03_unselect", removeSound = "Globe_Bird_Death_remove_1" },
		},
		-- Tony (Big Brother Finn): Seasons 6.6.2, blocks/birds.lua FinnBigBird; his drop and landing shock are 22_tony.lua
		FinnBigBird = {
			sheets = { "seasons/INGAME_BIRDS_1.sheet.json", "seasons/INGAME_INGAME_FINN_1.sheet.json", "seasons/INGAME_POWERUPS_TELEPORT_1.sheet.json",
				"seasons/INGAME_POWERUPS_TELEPORT_PNG_1.sheet.json", "seasons/INGAME_POWERUPS_SHOCKWAVE_1.sheet.json", "seasons/INGAME_POWERUPS_BIRDS_1_1.sheet.json",
				"seasons/ANIMATION_FINN_TONY_1.sheet.json" },
			restore = seasonsRestore,
			check = "BIRD_BIG_BROTHER_FINN",
			sounds = { braking_01 = "braking_01.ogg", bomb_drop_01 = "bomb_drop_01.ogg", megablast_01 = "megablast_01.ogg",
				birds_tony_harrumph_01 = "birds_tony_harrumph_01.ogg" },
			soundDir = "seasons",
			-- Seasons 6.6.2 particles/finnBuff.lua
			particles = {
				finnBuff = { minScaleBegin = 1.5, maxScaleBegin = 2, sprites = { "BLUE_FEATHER_1", "BLUE_FEATHER_2", "BLUE_FEATHER_3" },
					emitter_box = { minVelY = -1000, maxVelY = 1000, minVelX = -1000, maxVelX = 1000 }, minScaleEnd = 1.7, maxScaleEnd = 2.3,
					gravityX = 0, gravityY = 0, acceleration = -6, minAngleVel = -8, maxAngleVel = 8, lifeTime = 1 },
			},
			def = { type = "circle", radius = 1.8, friction = 0.3, restitution = 0.01, density = 10, allowRoll = true, controllable = true, material = "red",
				strength = 100, damageFactors = "RedBigBirdDamageFactors",
				sprite = "BIRD_BIG_BROTHER_FINN", spriteFlying = "BIRD_BIG_BROTHER_FINN", spriteSpecial1 = "BIRD_BIG_BROTHER_DROP_FINN",
				spriteSpecial2 = "BIRD_BIG_BROTHER_FLUFF_FINN", spriteAction = "HUD_ICON_NOTE", spriteScore = "10K_BLUE", spriteYell = "BIRD_BIG_BROTHER_YELL_FINN",
				spriteBlink = "BIRD_BIG_BROTHER_BLINK_FINN",
				finnShockTime = 0.5, finnShockForce = 10000, finnShockRadius = 6, finnShockJointDestructionRadius = 7, finnShockDamage = 6, finnShockDamageRadius = 13,
				particles = "blueBuff", particlesAmountLimits = { 12, 20 }, particlesTrail = "redBirdTrail", collisionSound = "big_brother_collision",
				launchSound = "big_brother_flying", specialSound = "big_brother_special", selectionSound = "big_brother_select",
				unselectionSound = "bird_01_unselect", tutorialInfo = "TUTORIAL_16", floatability = 1, specialty = "CUSTOM", useLegacyCollisionPath = true },
		},
	}

	local function addExtraBirds()
		if blockTable == nil or blockTable.blocks == nil or loaded == blockTable then return end
		loaded = blockTable
		for name, e in pairs(extra) do
			if _G.rawget(blockTable.blocks, name) == nil then
				local new = false   -- birds share sheets: each file is loaded once, and a bird with a file not loaded yet loads it (a missing file only leaves the bird out, or a picture, a sound)
				for _, f in ipairs(e.sheets) do
					if not sheetsLoaded[f] then sheetsLoaded[f] = true new = true _G.res.createSpriteSheet(L.folder .. "/" .. f) end
				end
				if new then
					for _, f in ipairs(e.restore or {}) do _G.res.createSpriteSheet(imagePath .. "/" .. f) end
				end
				if not e.soundsLoaded then
					e.soundsLoaded = true
					for id, f in pairs(e.sounds or {}) do _G.res.createAudio(L.folder .. "/" .. (e.soundDir or "space") .. "/" .. f, id) end
				end
				for g, list in pairs(e.audioGroups or {}) do audioGroups[g] = list end
				if blockTable.damageFactors ~= nil then for n, t in pairs(e.damageFactorTables or {}) do blockTable.damageFactors[n] = t end end
				-- particle definitions are read from particleTable.particles (the global particles is the engine's particle functions); the engine keeps the ones it has read
				local defs = type(particleTable) == "table" and (particleTable.particles or particleTable) or nil
				if defs ~= nil then
					for p, t in pairs(e.particles or {}) do defs[p] = t end
					if type(clearParticleCache) == "function" then clearParticleCache() end
				end
				if spriteExists(e.check) then
					local d = {}
					for k, v in pairs(e.def) do d[k] = v end
					blockTable.blocks[name] = d
				end
			end
		end
	end

	-- the next definition of the list after def that the game has
	local function nextBird(def)
		local list, at = L.birds, 0
		for i, n in ipairs(list) do if n == def then at = i end end
		for step = 1, #list do
			local n = list[(at + step - 1) % #list + 1]
			if _G.rawget(blockTable.blocks, n) ~= nil and n ~= def then return n end
		end
		return nil
	end

	-- the bird on the slingshot becomes def: the same object takes the new definition (the game reads the specialty, sounds and pictures from it),
	-- and its body the new size, weight and bounce
	local function swap(def)
		local name = currentBirdName
		local o = name ~= nil and objects.world[name] or nil
		local d = _G.rawget(blockTable.blocks, def)
		if o == nil or d == nil or o.shot or (flyingBird ~= nil and flyingBird.name == name) then return false end
		local m = blockTable.materials[d.material] or {}
		o.definition = def
		o.material = d.material
		o.strength = d.strength or m.strength or o.strength
		o.damageFactors = d.damageFactors
		o.radius = d.radius
		o.density = d.density or m.density
		o.friction = d.friction or m.friction
		o.restitution = d.restitution or m.restitution
		if d.type == "circle" then o.mass = math.pi * d.radius * d.radius * o.density end   -- the launch impulse is mass times defaultForce: the mass of the new body
		setMaterial(name, o.material)
		o.sprite = d.sprite
		setSprite(name, d.sprite)
		local sprites = getDamageSprite(o, blockTable.blocks)
		o.damageSprite, o.blinkSprite, o.smileSprite = sprites.sprite, sprites.blink, sprites.smile
		_G.res.playAudio(getAudioName(d.selectionSound or "bird_01_select"), 1, false)
		return true
	end
	L.swap = swap

	-- the Ice Bird's freeze, as Space 1.1.0 does it (gamelogic.lua makeExplosion with freezeBomb, freezeObjects): the blast pushes nothing. Every block
	-- within explosionDamageRadius that has a frozen definition becomes it (Space's definitionFrozen; in Classic a wood or stone block's frozen
	-- definition is the light block of its shape, LightBlockN): its strength keeps its share of the new definition's, it takes that definition's
	-- picture, material and defence, and gets 1 to 3 of Space's icicles. After thawTime the frozen blocks shatter: lightBuff, a push away from the blast
	-- (physicsScale * explosionForce * (1 - distance / explosionRadius)) and they are destroyed.
	local freezing = nil      -- { timer, x, y, objects = { name = { force, dx, dy, icicles } } }
	local function size(o) return math.max(o.width or 0, o.height or 0) * 0.5 + (o.radius or 0) end
	local function frozenDefinition(def)
		local n = def and (def:match("^WoodBlock(%d+)$") or def:match("^StoneBlock(%d+)$"))
		return n and _G.rawget(blockTable.blocks, "LightBlock" .. n) ~= nil and "LightBlock" .. n or nil
	end
	local function freezeObjects(object, definition)
		freezing = freezing or { timer = L.ice.thawTime, x = object.x, y = object.y, objects = {} }
		for name, t in pairs(objects.world) do
			local frozen = frozenDefinition(t.definition)
			if t ~= object and t.x ~= nil and not t.controllable and frozen ~= nil and freezing.objects[name] == nil then
				local dx, dy = t.x - object.x, t.y - object.y
				local d = math.max(math.sqrt(dx * dx + dy * dy) - size(t), 0)
				if d < definition.explosionDamageRadius then
					local old, new = blockTable.blocks[t.definition], blockTable.blocks[frozen]
					t.strength = t.strength / old.strength * new.strength
					t.definition, t.sprite, t.material = frozen, new.sprite, new.material
					t.defence = new.defence or blockTable.materials[new.material].defence
					setMaterial(name, "light")
					setSprite(name, t.sprite)
					local l = math.sqrt(dx * dx + dy * dy)
					if l > 0 then dx, dy = dx / l, dy / l else dx, dy = 0, -1 end
					-- Space's icicles: 1 to 5, each a random P_ICICLE_1..3 at dm (a random place along the block) on one side of it (always the same side for polygons)
					local icicles = {}
					for i = 1, math.random(1, 5) do
						icicles[i] = { sprite = "P_ICICLE_" .. math.random(1, 3), dm = math.random() * 0.4 - math.random() * 0.4,
							side = blockTable.blocks[t.definition].type == "polygon" or math.random() > 0.5 }
					end
					freezing.objects[name] = { force = physicsScale * definition.explosionForce * (1 - d / definition.explosionRadius), dx = dx, dy = dy, icicles = icicles }
				end
			end
		end
	end
	local function thaw()
		for name, f in pairs(freezing.objects) do
			local t = objects.world[name]
			if t ~= nil then
				addParticles(name, "lightBuff", 5)
				applyImpulse(name, f.dx * f.force, f.dy * f.force, t.x, t.y)
				t.strength = -1      -- the game's own destruction (score, debris) takes it on its next frame
			end
		end
		freezing = nil
	end

	-- Space 1.1.0's makeExplosion for a freezeBomb: the sound, Space's ice particles (unless ignoreParticles) and the freeze; no push, no damage
	local function iceExplosion(object, definition, sound)
		if sound ~= nil then _G.res.playAudio(sound, 1, false, 1) end
		if not definition.ignoreParticles then
			addParticles(object.name, "iceExplosionBuff", 60)
			addParticles(object.name, "iceExplosion", 1)
			addParticles(object.name, "steamBuff", 3)
		end
		freezeObjects(object, definition)
	end
	-- useBombSpecialty: the tap
	local function iceTap(o, d)
		local sound = getAudioName(d.specialSound)
		_G.res.playAudio(sound, 1, false, 4)
		iceExplosion(o, d, sound)
		removeBird(o)
	end
	-- blackBirdCollided: the first hit lights the 1.5 second fuse; every hit freezes what the bird touches (a small freeze bomb: radius 2, no force)
	local function iceHit(o, d)
		if not o.ignoreBomb then
			o.ignoreBomb = true
			o.iceBombTimer = 1.5
			setSprite(o.name, o.sprite)
			birdSpecialtyAvailable = true
		end
		iceExplosion(o, { explosionRadius = 2, explosionDamageRadius = 2, ignoreParticles = true, freezeBomb = true, explosionForce = 0, explosionDamage = 0 }, getAudioName(d.specialSound))
	end
	-- Space's bomb timer (gamelogic.lua update): the bird's timer pictures in its last 0.2 seconds, then its specialParticles, the explosion, and it is gone
	local function iceFuse(o, d, dt)
		o.iceBombTimer = o.iceBombTimer - dt
		if o.iceBombTimer < 0 then
			for _, p in ipairs(d.specialParticles) do addParticles(o.name, p, particleTable.particles[p] and particleTable.particles[p].amount or 1) end
			iceExplosion(o, d, getAudioName(d.specialSound))
			removeBird(o)
		elseif o.iceBombTimer < 0.07 then o.damageSprite = d.timerSprites[3] setSprite(o.name, o.damageSprite)
		elseif o.iceBombTimer < 0.12 then o.damageSprite = d.timerSprites[2] setSprite(o.name, o.damageSprite)
		elseif o.iceBombTimer < 0.2 then o.damageSprite = d.timerSprites[1] setSprite(o.name, o.damageSprite)
		end
	end

	engine.on("contact", function(a, b)
		if objects.world == nil then return end
		for _, pair in ipairs({ { a, b }, { b, a } }) do
			local o, other = objects.world[pair[1]], objects.world[pair[2]]
			if o ~= nil and o.definition == "IceBird" and o.shot and other ~= nil and other.definition ~= nil and not other.isSensor then iceHit(o, blockTable.blocks.IceBird) end   -- a sensor (a level's zone, which has no definition) is no hit
		end
	end)

	-- the icicles, drawn as Space draws them (gamelogic.lua drawGame): along the block, on one side of it, at twice the world scale and turned with it
	engine.on("drawGame", function()
		if freezing == nil or objects.world == nil then return end
		local scale = worldScale * 2
		for name, f in pairs(freezing.objects) do
			local obj = objects.world[name]
			if obj ~= nil then
				for _, vv in ipairs(f.icicles) do
					local w, h = worldToPhysicsTransform(_G.res.getSpriteBounds(obj.sprite))
					local def = blockTable.blocks[obj.definition]
					if def.type == "circle" and def.radius ~= nil then w, h = def.radius, def.radius end
					local x = w * vv.dm * math.cos(obj.angle) + h * 0.5 * math.sin(obj.angle)
					local y = -h * 0.5 * math.cos(obj.angle) + w * vv.dm * math.sin(obj.angle)
					if vv.side then
						local sx, sy = physicsToScreenTransform(obj.x - x, obj.y - y)
						setRenderState(sx / scale, sy / scale, scale, scale, obj.angle - math.pi, _G.res.getSpritePivot(vv.sprite))
					else
						local sx, sy = physicsToScreenTransform(obj.x + x, obj.y + y)
						setRenderState(sx / scale, sy / scale, scale, scale, obj.angle, _G.res.getSpritePivot(vv.sprite))
					end
					_G.res.drawSprite(vv.sprite, 0, 0)
				end
			end
		end
		setRenderState(-screen.left, -screen.top, worldScale, worldScale, 0, 0, 0)
	end)

	engine.on("levelLoaded", function()
		freezing = nil
		addExtraBirds()
	end)

	engine.on("update", function(dt)
		if not L.enabled or objects.world == nil or currentGameMode ~= updateGame then return end
		addExtraBirds()
		for name, b in pairs(birds or {}) do
			if b.definition == "IceBird" and b.iceBombTimer ~= nil and objects.world[name] ~= nil then iceFuse(b, blockTable.blocks.IceBird, dt or 0) end
		end
		-- the tap: Classic's own specialty is off for the Ice Bird (CUSTOM), so useBombSpecialty runs here
		local down = (keyPressed ~= nil and keyPressed["LBUTTON"]) or (touchcount ~= nil and touchcount > 0)
		if down and not L.wasDown and flyingBird ~= nil and flyingBird.definition == "IceBird" and objects.world[flyingBird.name] ~= nil and not flyingBird.iceTapped then
			flyingBird.iceTapped = true      -- (Classic's own tap has already cleared birdSpecialtyAvailable for a specialty it does not know)
			iceTap(flyingBird, blockTable.blocks.IceBird)
		end
		L.wasDown = down and true or false
		if freezing ~= nil then
			freezing.timer = freezing.timer - (dt or 0)
			if freezing.timer <= 0 then thaw() end
		end
		if keyPressed ~= nil and keyPressed[L.key] and currentBirdName ~= nil and objects.world[currentBirdName] ~= nil then
			local def = nextBird(objects.world[currentBirdName].definition)
			if def ~= nil then swap(def) end
		end
	end)
end
