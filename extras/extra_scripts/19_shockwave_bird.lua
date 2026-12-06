-- Part of extras/extra_scripts.lua (loaded by it, in the order of its list; delete this file or its line there to leave it out).
-- 19. Shockwave Black Bird (4.8)
-- The electric black bird of Angry Birds Seasons and Time Travel (BlackBird_Shockwave), for the Classic games, as Time Travel's scripts make it
-- (subsystems/blackbird/BlackBirdAbility.lua and ElectricShockwave.lua): a tap in flight, or 1.5 seconds after its first hit (its fuse frames
-- spriteSpecial2 and 3 in the last second and half second), sends out the shockwave. The bird is gone; the world slows down (0.8, then 0.6 once
-- the wave starts) and darkens; after a 0.4 second charge the wave grows to radius 15 over 1.9 seconds. Every block it reaches takes, once,
-- damage of 35% (at the centre) to 25% (at the edge) of its full strength less its defence, with the floating score; every block inside is pushed
-- out with a force of 470, falling to 25 after the first 10% of the wave. Every pig it reaches is electrocuted: invulnerable, it flickers between
-- its own picture and its shock picture with lightning on it for 2 seconds, and then dies. In flight the bird crackles with electricity.
-- The bird is in 18_bird_lineup.lua (BlackBird_Shockwave); its pictures are the Seasons sheets there, its sounds those below in extra_birds/seasons.

shockwaveBird = shockwaveBird or {
	-- Time Travel, blocks.lua BlackBird_Shockwave.shockwaveAbility
	duration = 1.9, radius = 15, force = 470, minimumForce = 25, forceDropOffPoint = 0.1, damage = 0.35, minimumDamage = 0.25,
	damageBasedOnMaxStrength = true, delay = 0.4, initialRadius = 0, visualScale = 1, explosionTimer = 1.5,
	electrocutionDuration = 2,
	electricity = {
		speed = 2, minDelay = 0.5, maxDelay = 3,
		sprites = { offset = { default = { x = 0.25, y = -2.3 }, BIRD_GREY_BLUE_FLYING = { x = -0.9, y = -1.9 } },
			"BLACK_ELECTRO_TOP_1", "BLACK_ELECTRO_TOP_2", "BLACK_ELECTRO_TOP_3", "BLACK_ELECTRO_TOP_4", "BLACK_ELECTRO_TOP_5" },
		sprites2 = { offset = { default = { x = 0, y = 0 } }, scale = 0.6,
			"ELECTRIC_BUGALOO_1", "ELECTRIC_BUGALOO_2", "ELECTRIC_BUGALOO_3", "ELECTRIC_BUGALOO_4", "ELECTRIC_BUGALOO_5", "ELECTRIC_BUGALOO_6" },
	},
	-- each pig's shock picture (Time Travel's list, by Classic's pig definitions)
	-- Seasons 6.6.2's map (BlackBirdAbility.lua). 6.6.2 and Time Travel ship no PIG_SHOCK_STACHE, ELECTROCUTED_HELMET_PIG or ELECTROCUTED_KING,
	-- so the Helmet, Grandpa and King pigs use the large pig's shocked sprite
	pigSprites = { SmallPiglette = "PIG_SHOCK_SMALL", MediumPiglette = "PIG_SHOCK_MED", LargePiglette = "PIG_SHOCK_LARGE", HelmetPiglette = "PIG_SHOCK_LARGE",
		GrandpaPiglette = "PIG_SHOCK_LARGE", KingPiglette = "PIG_SHOCK_LARGE" },
	sounds = { birds_bomb_shockwave_02 = "birds_bomb_shockwave_02.ogg", pigs_electrocuted_01 = "pigs_electrocuted_01.ogg", pigs_electrocuted_02 = "pigs_electrocuted_02.ogg",
		pigs_electrocuted_03 = "pigs_electrocuted_03.ogg", pigs_electrocuted_04 = "pigs_electrocuted_04.ogg", pigs_electrocuted_05 = "pigs_electrocuted_05.ogg" },
}

do
	local pairs, ipairs, type, math = _G.pairs, _G.ipairs, _G.type, _G.math
	local C = shockwaveBird
	local BIRD = "BlackBird_Shockwave"
	local shockwaves, electrocutions, flames, fuses, overlay = {}, {}, {}, {}, nil
	local soundsLoaded = false
	local shockedPattern = { false, true, false, true, true }      -- the pig's own picture or its shock picture, in turn
	local birdFrames = { "BIRD_GREY_BLUE", "BIRD_GREY_BLUE", "BOMB_BIRD_SHOCK_6", "BIRD_GREY_BLUE", "BOMB_BIRD_SHOCK_6", "BIRD_GREY_BLUE" }

	-- Time Travel's drawGameSprite (utils.lua): a sprite at a point of the world (physics units), its scale and angle about its pivot, and an alpha
	local function drawGameSprite(sprite, x, y, scale, angle, alpha)
		scale, angle, alpha = scale or 1, angle or 0, alpha or 1
		local w, h = _G.res.getSpriteBounds(sprite)
		local px, py = _G.res.getSpritePivot(sprite)
		setRenderState(-screen.left, -screen.top, worldScale, worldScale, angle, px * scale, py * scale, alpha)
		_G.res.drawSprite(sprite, x / physicsScale - px * scale, y / physicsScale - py * scale, "LEFT", "TOP", w * scale, h * scale)
		setRenderState(0, 0, 1, 1, 0, 0, 0, 1)
	end
	local function clampAngle(a, limit)
		a = math.fmod(a, limit)
		while a < 0 do a = a + limit end
		return a
	end
	local function loadSounds()
		if soundsLoaded then return end
		soundsLoaded = true
		for id, f in pairs(C.sounds) do _G.res.createAudio(birdLineup.folder .. "/seasons/" .. f, id) end
		audioGroups.pigs_electrocute = { "pigs_electrocuted_01", "pigs_electrocuted_02", "pigs_electrocuted_03", "pigs_electrocuted_04", "pigs_electrocuted_05" }
	end

	-- the ring of lightning (ElectricShockwave.lua): a wiggle that eases each part's angle towards a new random target
	local function newWave(bird)
		local wave = { name = bird.name, x = bird.x, y = bird.y, time = C.duration, delayTimer = C.delay, t = 0, birdAngle = bird.angle or 0,
			birdScale = getScale(bird.name) or 1, outerAngle = 0, innerAngle = 0, lightningAngle = 0, birdSpriteIndex = 1, birdVisible = true,
			outerTimer = 0, innerTimer = 0, lightningTimer = 0, offsetX = 0, offsetY = 0, scaleOffset = 0, alphaOffset = 0,
			wiggle = { values = {}, velocities = {}, targets = { outer = 0, inner = 0, lightning1 = 0, lightning2 = 0, lightning3 = 0 } } }
		return wave
	end
	local function wiggle(w, dt)
		local t = math.min(1, 5 * dt)
		for k, target in pairs(w.targets) do
			local v = w.values[k] or 0
			w.velocities[k] = (w.velocities[k] or 0) + (target - v) * t
			w.values[k] = v + w.velocities[k] * dt
		end
	end
	local function updateRing(wave, dt)
		wave.wiggle.targets = { outer = math.random(-10, 10) * 30, inner = math.random(-2, 2) * 90, lightning1 = math.random(-3, 3) * 90,
			lightning2 = math.random(-2, 2) * 90, lightning3 = math.random(-4, 4) * 90, lightning4 = math.random(-4, 4) * 90 }
		wave.outerTimer, wave.innerTimer, wave.lightningTimer = wave.outerTimer - dt, wave.innerTimer - dt, wave.lightningTimer - dt
		wiggle(wave.wiggle, dt)
		wave.offsetX, wave.offsetY = (math.random() - 0.5) * 1.1, (math.random() - 0.5) * 1.1
		wave.scaleOffset = (math.random() - 0.5) * 0.15
		wave.alphaOffset = math.random(0, 10) * 0.05
		if wave.t > 0.9 and wave.birdVisible then
			local x, y = physicsToWorldTransform(wave.x, wave.y)
			_G.particles.addParticles("smokeBuff", 1, x, y, 0, 0, 0, true)
			_G.particles.addParticles("blackBuff", 10, x, y, 0, 0, 0, false)
			wave.birdVisible = false
		end
	end
	local function updateCharging(wave)
		wave.particles = wave.particles or {}
		local t = 1 - math.max(0, (wave.delayTimer or 0) / C.delay)
		for i = 1, 10 do
			local a = 2 * math.pi * i / 10
			local dx, dy = math.cos(a), math.sin(a)
			local dist = (1 - t) * 10
			wave.particles[i] = { x = wave.x + dx * dist + dy * (math.random() - 0.5) * 10, y = wave.y + dy * dist - dx * (math.random() - 0.5) * 10,
				scale = 0.1 * C.visualScale + (math.random() - 0.5), rotation = math.random() * math.pi, alpha = 1 - math.random() * 0.75 }
		end
	end
	local function drawWave(wave)
		if wave.delayTimer then
			drawGameSprite("BIRD_GREY_BLUE_2", wave.x, wave.y, wave.birdScale, wave.birdAngle, 1)
			for _, v in ipairs(wave.particles or {}) do drawGameSprite("LIGHTNING_EXPLOSION_0", v.x, v.y, v.scale * 2, v.rotation, v.alpha) end
			return
		end
		local W = wave.wiggle.values
		local alpha = 1
		if wave.t > 0.6 then alpha = 1 - (wave.t - 0.6) / 0.4 end
		if wave.outerTimer <= 0 then wave.outerTimer, wave.outerAngle = math.random() * 0.075 + 0.025, math.random(0, 7) * 45 end
		drawGameSprite("LIGHTNING_EXPLOSION_3", wave.x, wave.y, wave.t * 2.8 * C.visualScale, math.rad(wave.outerAngle + (W.outer or 0)), alpha)
		local tSq = wave.t * wave.t + 0.1
		if wave.innerTimer <= 0 then wave.innerTimer, wave.innerAngle = math.random() * 0.1 + 0.01, math.random(-2, 2) * 90 end
		drawGameSprite("LIGHTNING_EXPLOSION_2", wave.x + wave.offsetX, wave.y + wave.offsetY, tSq * 2 * C.visualScale + wave.scaleOffset, math.rad(wave.innerAngle + (W.inner or 0)), 1 - tSq)
		if wave.lightningTimer <= 0 then
			wave.lightningTimer, wave.lightningAngle = math.random() * 0.1 + 0.01, math.random(-4, 4) * 45
			wave.birdSpriteIndex = wave.birdSpriteIndex % #birdFrames + 1
		end
		local a1 = clampAngle(math.rad(wave.lightningAngle + (W.lightning1 or 0)), math.pi * 2)
		local a2 = clampAngle(math.rad(wave.lightningAngle + (W.lightning2 or 0) + 45), math.pi * 2)
		if math.abs(a2 - a1) < math.pi * 0.5 then a2 = a2 + math.pi * 0.5 end
		local a3 = clampAngle(math.rad(wave.lightningAngle + (W.lightning3 or 0) + 90), math.pi * 2)
		while math.abs(a3 - a2) < math.pi * 0.5 or math.abs(a3 - a1) < math.pi * 0.5 do a3 = a3 + math.pi * 0.5 end
		local a4 = clampAngle(math.rad(wave.lightningAngle + (W.lightning4 or 0) + 135), math.pi * 2)
		while math.abs(a4 - a3) < math.pi * 0.5 or math.abs(a4 - a2) < math.pi * 0.5 or math.abs(a4 - a1) < math.pi * 0.5 do a4 = a4 + math.pi * 0.5 end
		local sprite = birdFrames[wave.birdSpriteIndex]
		local la = alpha
		if wave.t < 0.8 then la = la + wave.alphaOffset elseif wave.t > 0.98 then sprite = "BIRD_GREY_BLUE" end
		local cx, cy = wave.x + wave.offsetX, wave.y + wave.offsetY
		drawGameSprite("LIGHTNING_EXPLOSION_1", cx, cy, wave.t * 1.8 * C.visualScale + wave.scaleOffset, a2, la * 0.4)
		drawGameSprite("LIGHTNING_EXPLOSION_1", cx, cy, tSq * 2 * C.visualScale + wave.scaleOffset * 5, a1, la * 0.6)
		drawGameSprite("LIGHTNING_EXPLOSION_1", cx, cy, wave.t * 1.5 * C.visualScale + wave.scaleOffset * 5, a3, (1 - tSq) * 0.8)
		drawGameSprite("LIGHTNING_EXPLOSION_1", cx, cy, wave.t * 1.7 * C.visualScale + wave.scaleOffset, a4, la * 0.4)
		if wave.birdVisible then drawGameSprite(sprite, wave.x, wave.y, wave.birdScale, wave.birdAngle, 1) end
	end

	-- electrocuted pigs (BlackBirdAbility.lua electrocutePig): invulnerable, flickering, with lightning on them; dead after electrocutionDuration
	local function electrocute(pig)
		if electrocutions[pig.name] then return end
		_G.res.playAudio(getAudioName("pigs_electrocute"), 1, false)
		pig.ignoreAllDamage = true
		electrocutions[pig.name] = { pig = pig, timer = C.electrocutionDuration, spriteTimer = (math.random() + 0.5) * 0.07, index = 0,
			offsetX = 0, offsetY = 0, offsetScale = 0, offsetAngle = 0, angle = 0, angleTimer = 0, normal = pig.sprite }
	end
	local function updateElectrocution(e, dt)
		local pig = e.pig
		e.timer, e.spriteTimer = e.timer - dt, e.spriteTimer - dt
		e.offsetX, e.offsetY = (math.random() - 0.5) * 0.5, (math.random() - 0.5) * 0.5
		e.offsetScale, e.offsetAngle = (math.random() - 0.5) * 0.1, (math.random() - 0.5) * 0.1
		e.angleTimer = e.angleTimer - dt
		if e.angleTimer <= 0 then e.angleTimer, e.angle = math.random() * 0.1 + 0.05, math.rad(math.random(1, 36) * 10) end
		if e.spriteTimer <= 0 then
			e.spriteTimer = (math.random() + 0.5) * 0.07
			e.index = e.index % #shockedPattern + 1
			local shock = C.pigSprites[pig.definition]
			if shockedPattern[e.index] and shock ~= nil and spriteExists(shock) then setSprite(pig.name, shock) else setSprite(pig.name, pig.damageSprite or e.normal) end
		end
		if e.timer <= 0 then
			pig.ignoreAllDamage = nil
			pig.strength = -1      -- the game's own destruction (score, puff) takes the pig
			return true
		end
	end

	-- one block inside the wave (affectBlock): damage once, a push every frame while the force is at least 1
	local function affectBlock(v, wave, t)
		local def = blockTable.blocks[v.definition]
		if def == nil or v.controllable then return end
		local dx, dy = v.x - wave.x, v.y - wave.y
		if v.damagedByShockwave ~= wave.name then
			v.damagedByShockwave = wave.name
			local mult = C.minimumDamage + (1 - t) * (C.damage - C.minimumDamage)
			local damage = mult * (C.damageBasedOnMaxStrength and def.strength or v.strength or 0) - (def.defence or 0)
			if damage > 0 and v.strength ~= nil then
				v.strength = v.strength - damage
				local sprites = getDamageSprite(v, blockTable.blocks)
				v.damageSprite, v.blinkSprite, v.smileSprite = sprites.sprite, sprites.blink, sprites.smile
				local particle = def.particles or (blockTable.materials[def.material] or {}).particles
				if particle and not v.levelGoal then
					local limits = def.particlesAmountLimits
					addParticles(v.name, particle, limits and math.random(limits[1], limits[2]) or math.random(12, 20))
				end
				local score = math.floor(damage) * 10      -- the exe's getScoreToAddForDamaging
				scoreTable.blocks.score = scoreTable.blocks.score + score
				_G.table.insert(floatingScores, { x = v.x, y = v.y, text = "" .. score, score = score, time = 0, lifetime = 0.6, maxScale = 0.25 + score / 3000, xs = 0 })
			end
		end
		if wave.forceToApply >= 1 and (v.mass or 0) > 0 then applyForce(v.name, dx * wave.forceToApply, dy * wave.forceToApply, v.x, v.y) end
	end

	-- the wave (blackBirdShockwaveUpdate): returns true when it is over
	local function updateWave(wave, dt)
		overlay = nil
		if wave.delayTimer then
			updateCharging(wave)
			wave.delayTimer = wave.delayTimer - dt
			overlay = math.sin(math.pi * math.max(0, (C.duration + wave.delayTimer) / (C.duration + C.delay))) * 0.7
			if wave.delayTimer <= 0 then wave.delayTimer = nil end
			return false
		end
		updateRing(wave, dt)
		physicsSpeedFactor = 0.6
		overlay = math.sin(math.pi * math.max(0, wave.time / (C.duration + C.delay))) * 0.7
		local linearT = math.max(0, wave.time / C.duration)
		local t = math.cos(math.pi * linearT * 0.5)
		local radius = C.initialRadius + t * (C.radius - C.initialRadius)
		wave.t = t
		if 1 - linearT < C.forceDropOffPoint then wave.forceToApply = C.force
		else wave.forceToApply = C.force + (1 - linearT / (1 - C.forceDropOffPoint)) * (C.minimumForce - C.force) end
		local r2 = radius * radius
		for name, v in pairs(objects.world) do
			if v.x ~= nil then
				local dx, dy = v.x - wave.x, v.y - wave.y
				local d2 = dx * dx + dy * dy
				if v.levelGoal and d2 < math.min(C.radius * C.radius, r2 * 1.2) then electrocute(v) end
				if d2 < r2 and not v.levelGoal then affectBlock(v, wave, t) end
			end
		end
		wave.time = wave.time - dt
		if wave.time <= 0 then
			physicsSpeedFactor = 1
			overlay = nil
			return true
		end
		return false
	end

	-- triggerBlackBirdSpecialtyShockwave: the bird is gone and its wave begins
	local function trigger(bird)
		if bird.shockwaveTriggered then return end
		bird.shockwaveTriggered = true
		loadSounds()
		shockwaves[bird.name] = newWave(bird)
		physicsSpeedFactor = 0.8
		_G.res.playAudio(getAudioName(blockTable.blocks[BIRD].specialSound), 1, false)
		removeBird(bird)
	end

	-- the electricity on the bird in flight (updateBlackBirdFlame / drawBlackBirdFlame)
	local function delay() return C.electricity.minDelay + math.random() * (C.electricity.maxDelay - C.electricity.minDelay) end
	local function updateFlame(bird, f, dt)
		f.appearTimer = f.appearTimer - dt
		if f.appearTimer <= 0 then
			f.appearTimer = delay()
			f.show = true
			f.angleOffset = math.rad(math.random(1, 36) * 10)
			f.set = math.random(1, 2) == 1 and C.electricity.sprites or C.electricity.sprites2
		end
		if f.show then
			f.timer = f.timer + dt * C.electricity.speed
			if f.timer >= 1 then f.timer, f.show = 0, false end
		end
		f.offset = f.set.offset[bird.sprite or ""] or f.set.offset.default
		f.sprite = f.set[math.floor(f.timer * #f.set) + 1]
	end

	engine.on("levelLoaded", function()
		shockwaves, electrocutions, flames, fuses, overlay = {}, {}, {}, {}, nil
	end)

	engine.on("contact", function(a, b)
		if objects.world == nil then return end
		for _, pair in ipairs({ { a, b }, { b, a } }) do
			local o, other = objects.world[pair[1]], objects.world[pair[2]]
			if o ~= nil and o.definition == BIRD and o.shot and other ~= nil and other.definition ~= nil and not other.isSensor and fuses[o.name] == nil and not o.shockwaveTriggered then
				fuses[o.name] = C.explosionTimer      -- flyingBlackBirdCollided -> triggerSpecialtyDelayed
			end
		end
	end)

	engine.on("update", function(dt)
		if objects.world == nil or currentGameMode ~= updateGame then return end
		dt = dt or 0
		-- the tap in flight (before or after a hit: specialtyAvailableAfterCollision)
		local down = (keyPressed ~= nil and keyPressed["LBUTTON"]) or (touchcount ~= nil and touchcount > 0)
		if down and not C.wasDown and flyingBird ~= nil and flyingBird.definition == BIRD and objects.world[flyingBird.name] ~= nil then trigger(flyingBird) end
		C.wasDown = down and true or false
		-- the fuse after a hit (doAfterDelayUpdate)
		for name, left in pairs(fuses) do
			local b = objects.world[name]
			if b == nil or b.shockwaveTriggered then fuses[name] = nil else
				left = left - dt
				fuses[name] = left
				local def = blockTable.blocks[BIRD]
				if left < 0.5 then b.damageSprite = def.spriteSpecial3 setSprite(name, b.damageSprite)
				elseif left < 1 then b.damageSprite = def.spriteSpecial2 setSprite(name, b.damageSprite) end
				if left <= 0 then fuses[name] = nil trigger(b) end
			end
		end
		-- the electricity on the birds in flight
		for name, b in pairs(birds or {}) do
			if b.definition == BIRD and objects.world[name] ~= nil and not b.shockwaveTriggered then
				flames[name] = flames[name] or { timer = 0, appearTimer = delay(), show = false, set = C.electricity.sprites }
				updateFlame(b, flames[name], dt)
			else flames[name] = nil end
		end
		for name, wave in pairs(shockwaves) do if updateWave(wave, dt) then shockwaves[name] = nil end end
		for name, e in pairs(electrocutions) do
			if objects.world[name] == nil or updateElectrocution(e, dt) then electrocutions[name] = nil end
		end
	end)

	engine.on("drawGame", function()
		if objects.world == nil then return end
		if overlay ~= nil and overlay > 0 then drawRect(0, 0.15, 0.2, overlay, 0, 0, screenWidth, screenHeight, false) end
		for name, f in pairs(flames) do
			local b = objects.world[name]
			if b ~= nil and f.show and f.sprite ~= nil and spriteExists(f.sprite) then
				local s = (getScale(name) or 1) * (f.set.scale or 1)
				local ca, sa = math.cos(b.angle or 0), math.sin(b.angle or 0)
				local ox, oy = f.offset.x * s, f.offset.y * s
				drawGameSprite(f.sprite, b.x + ox * ca - oy * sa, b.y + ox * sa + oy * ca, s, f.angleOffset)
			end
		end
		for _, wave in pairs(shockwaves) do drawWave(wave) end
		for _, e in pairs(electrocutions) do
			local p = e.pig
			drawGameSprite("LIGHTNING_EXPLOSION_0", p.x + e.offsetX, p.y + e.offsetY, 2 * (0.5 + e.offsetScale), e.angle + e.offsetAngle, 1)
			drawGameSprite("LIGHTNING_EXPLOSION_0", p.x + e.offsetX * 5, p.y + e.offsetY * 5, 2 * (0.2 + e.offsetScale * 0.2), e.offsetAngle * 50, 1)
		end
	end)
end
