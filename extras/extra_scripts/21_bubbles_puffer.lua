------------------------------------------------------------------ 21. the Pink Bird's bubbles and the Globe Bird's puff (Angry Birds Time Travel)
-- Time Travel's bubbles.lua, puffer_bird.lua and the BUBBLES part of gamelogic.lua triggerSpecialty and its object update, for the PinkBird and the
-- GlobeBird of the bird line-up (18_bird_lineup.lua).
--   Pink Bird: tap in flight or after a hit; its first hit starts a 1.5 second timer that bursts it on its own. It stops and hovers for the sonicBoom (0.5 s), then bursts: everything within specialtyRadius (7) that is
--   not immovable, ground or a bubble (and shot birds that are not puffers or the bird in flight) is caught in a bubble that floats up for 2 seconds.
--   Globe Bird: tap in flight or after a hit (or wait 1.5 s after a hit): it puffs up to radius 7.5 with a blast, stays big for 1.5 s, then flies
--   about wildly as it shrinks for 1.5 s and is gone.
-- Not ported: destroyBreakableJoints (bubbleJointForce 100), which Classic's levels have no breakable joints for.

bubblesPuffer = {
	-- default_conf.lua
	bubbleAntiGravity = 1.8, bubbleAntiGravityTime = 2, bubbleJointForce = 100, antiGravityMaxVelocity = 10,
}

do
	local pairs, ipairs, type, math, next = _G.pairs, _G.ipairs, _G.type, _G.math, _G.next
	local C = bubblesPuffer
	local PINK, GLOBE = "PinkBird", "GlobeBird"
	local bubbled, pinks, puffers = {}, {}, {}      -- objects in a bubble; Pink Birds with their burst timer; Globe Birds with their timers

	local function def(o) return o ~= nil and _G.rawget(blockTable.blocks, o.definition or "") or nil end
	local function play(id) if id ~= nil then _G.res.playAudio(getAudioName(id), 1, false) end end
	local function gravity() return objects.worldGravity or 20 end

	-- triggerPinkBirdSpecialty
	local function triggerPink(object, radius, bubbleSprites, bubbleSpriteScale)
		bubbleSpriteScale = bubbleSpriteScale or 1
		for k, v in pairs(objects.world) do
			local vDef = def(v)
			if vDef ~= nil and v.x ~= nil then
				local isTrappableBird = v.shot and v.definition ~= GLOBE and (flyingBird == nil or flyingBird.name ~= k)      -- (specialty ~= "PUFFER")
				local m = vDef.material
				local canBeTrapped = m ~= "immovable" and m ~= "staticGround" and m ~= "bubble" and (not vDef.controllable or isTrappableBird)
				local dx, dy = object.x - v.x, object.y - v.y
				if canBeTrapped and radius > math.sqrt(dx * dx + dy * dy) and k ~= object.name then
					v.inBubble = true
					bubbled[k] = v
					v.bubbleSprite = bubbleSprites[math.random(1, #bubbleSprites)]
					v.bubbleSpriteScale = bubbleSpriteScale
					v.bubbleAntiGravityTimer = C.bubbleAntiGravityTime
					v.bubbleAntiGravityFloat = (v.x - object.x) * 1.3
					if (v.density or 1) < 0.1 then
						local _, vx = getVelocity(k)      -- (Classic's getVelocity gives the speed first, then x and y)
						setVelocity(k, vx, 0)
					end
				end
			end
		end
		setVelocity(object.name, 0, 0)
		bubbled[object.name] = object
		object.inBubble = true
		object.bubbleAntiGravityTimer = C.bubbleAntiGravityTime
		object.bubbleSprite = "P_BIRDBUBBLE_" .. math.floor(math.random(1, 3))
	end

	-- applyBubbleForce / updateBubble
	local function applyBubbleForce(obj)
		local _, xVel, yVel = getVelocity(obj.name)      -- (Classic's getVelocity gives the speed first, then x and y; Time Travel's gives x and y)
		if keyHold ~= nil and keyHold.A then
			if math.sqrt(xVel * xVel + yVel * yVel) < C.antiGravityMaxVelocity then
				applyForce(obj.name, (obj.bubbleAntiGravityFloat or 0) * obj.mass, -gravity() * obj.mass * C.bubbleAntiGravity, obj.x, obj.y)
			end
		elseif yVel > -C.antiGravityMaxVelocity then
			applyForce(obj.name, (obj.bubbleAntiGravityFloat or 0) * obj.mass, -gravity() * obj.mass * C.bubbleAntiGravity, obj.x, obj.y)
		end
	end
	local function updateBubble(obj, dt)
		if obj.bubbleAntiGravityTimer > 0 then
			obj.bubbleAntiGravityTimer = obj.bubbleAntiGravityTimer - dt * (physicsSpeedFactor or 1)
			if obj.controllable then obj.isReadyForRemoveTimer = 1.0 end      -- (Classic removes a bird that hangs still; Time Travel's bubble keeps it)
			applyBubbleForce(obj)
			return false
		end
		obj.bubbleAntiGravityTimer, obj.bubbleAntiGravityFloat, obj.inBubble = nil, nil, nil
		addParticles(obj.name, "bubblePop", 1)
		if obj.controllable then removeBird(obj) end
		return true
	end

	-- triggerSpecialty, BUBBLES: the burst timer; the object update (gamelogic.lua) runs it down
	local function tapPink(bird)
		if bird.inBubble or bird.specialtyTriggered then return end
		bird.specialtyTriggered = true      -- (one tap: birdSpecialtyAvailable is false after it)
		pinks[bird.name] = bird
		bird.pinkTimer = particleTable.particles.sonicBoom.lifeTime
	end
	local function updatePink(bird, dt)
		if bird.pinkTimer == nil or bird.disableTimedSpecialty then return true end
		bird.pinkTimer = bird.pinkTimer - dt
		if bird.pinkTimer < particleTable.particles.sonicBoom.lifeTime then
			if not bird.sonicBoom then
				bird.sonicBoom = true
				setObjectParameter(bird.name, 10, 1)      -- from here on she is drawn upright (no rotateWhileFlying)
				setVelocity(bird.name, 0, 0)
				addParticles(bird.name, "sonicBoom", 1)
				play(blockTable.blocks[bird.definition].specialSound)
			end
			applyForce(bird.name, 0, -gravity() * bird.mass + 1, bird.x, bird.y)
			bird.isReadyForRemoveTimer = 1.0
		end
		if bird.pinkTimer < 0 then
			bird.pinkTimer = nil
			birdSpecialtyAvailable = false
			addParticles(bird.name, "bubblePopBig", 1)
			triggerPink(bird, blockTable.blocks[bird.definition].specialtyRadius, { "P_BIRDBUBBLE_1", "P_BIRDBUBBLE_2", "P_BIRDBUBBLE_3" })
			return true
		end
		return false
	end

	-- puffer_bird.lua
	local function triggerPuffer(object)
		if object.isPuffing then return end
		local d = object.pufferDefinition or blockTable.blocks[object.definition]
		object.specialtyTriggered = true
		object.puffDelay = nil
		object.puffTimer = d.puffTime
		setFriction(object.name, d.puffedValues.friction)
		setRestitution(object.name, d.puffedValues.restitution)
		setDensity(object.name, d.puffedValues.density)
		object.damageFactors = d.puffedValues.damageFactors
		object.sprite = d.spriteSpecial
		setSprite(object.name, d.spriteSpecial)
		resizeCircle(object.name, d.puffedValues.radius * ((object.radius or d.radius) / d.radius))
		makeExplosion(object, d, nil)
		play(d.specialSound)
		object.isPuffing = true
		puffers[object.name] = object
	end
	local function updatePuffer(object, dt)
		local d = object.pufferDefinition or blockTable.blocks[object.definition]
		object.isReadyForRemoveTimer = 1.0      -- manuallyRemovedAfterCollision: the game does not take it while it is busy
		if object.puffDelay ~= nil then      -- pufferDelayTimer
			object.puffDelay = object.puffDelay - dt
			if object.puffDelay <= 0 then triggerPuffer(object) end
			return false
		end
		if object.puffTimer ~= nil then      -- pufferTimer
			object.strength = 100000
			object.puffTimer = object.puffTimer - dt
			if object.puffTimer <= 0 then
				object.puffTimer = nil
				object.deathTimer = d.deathTime
				object.directionChangeTimer = d.directionChangeTime
				play(d.removeSound)
			end
			return false
		end
		if object.deathTimer ~= nil then      -- pufferDeath
			object.strength = 100000
			object.directionChangeTimer = object.directionChangeTimer - dt
			if object.directionChangeTimer <= 0 then
				object.xVel = object.xVel + math.random(-d.directionChangeMagnitude, d.directionChangeMagnitude)
				object.yVel = object.yVel + math.random(-d.directionChangeMagnitude, d.directionChangeMagnitude)
				setRotation(object.name, math.atan2(-object.xVel, object.yVel) - math.pi * 0.5)
				setVelocity(object.name, object.xVel, object.yVel)
				object.directionChangeTimer = d.directionChangeTime
			end
			object.deathTimer = object.deathTimer - dt
			if 0 >= object.deathTimer then
				object.deflated = true
				if birds ~= nil and birds[object.name] == object then removeBird(object) else deadBlocks[object.name] = object end
				return true
			end
			local scale = object.deathTimer / d.deathTime
			resizeCircle(object.name, d.puffedValues.radius * scale)
			setScale(object.name, scale, scale)
		end
		return false
	end

	-- drawIngameBubbles (drawn after the blocks)
	local function drawBubbles()
		for _, v in pairs(bubbled) do
			if v.inBubble and not v.dontDrawBubble and (v.bubbleAntiGravityTimer or 0) > 0 and objects.world[v.name] ~= nil and spriteExists(v.bubbleSprite) then
				local lx, ly = physicsToScreenTransform(v.x, v.y)
				local s = 2 * worldScale * (v.bubbleSpriteScale or 1)
				setRenderState(0, 0, s, s, 0)
				_G.res.drawSprite(v.bubbleSprite, lx / s, ly / s)
			end
		end
		setRenderState(0, 0, 1, 1, 0, 0, 0, 1)
	end

	engine.on("levelLoaded", function() bubbled, pinks, puffers = {}, {}, {} end)

	-- onFlyingBirdCollided (flyingPufferCollided): a puff after automaticPuffDelay
	engine.on("contact", function(a, b)
		if objects.world == nil then return end
		for _, pair in ipairs({ { a, b }, { b, a } }) do
			local o, other = objects.world[pair[1]], objects.world[pair[2]]
			if o ~= nil and o.definition == GLOBE and o.shot and other ~= nil and other.definition ~= nil and not other.isSensor then
				o.hitOnce = true
				if not o.specialtyTriggered and o.puffDelay == nil then
					o.puffDelay = blockTable.blocks[GLOBE].automaticPuffDelay
					puffers[o.name] = o
				end
			end
		end
	end)

	engine.on("update", function(dt)
		if objects.world == nil or currentGameMode ~= updateGame then return end
		dt = dt or 0
		-- the tap: the Pink Bird's before a hit, the Globe Bird's before or after one (specialtyAvailableAfterCollision)
		local down = (keyPressed ~= nil and keyPressed["LBUTTON"]) or (touchcount ~= nil and touchcount > 0)
		if flyingBird ~= nil then C.current = flyingBird.name end
		local b = C.current ~= nil and objects.world[C.current] or nil
		if down and not C.wasDown and b ~= nil and b.shot and not b.specialtyTriggered then
			if b.definition == PINK then tapPink(b)
			elseif b.definition == GLOBE then triggerPuffer(b) end
		end
		C.wasDown = down and true or false
		for name, o in pairs(pinks) do if objects.world[name] == nil or updatePink(o, dt) then pinks[name] = nil end end
		for name, o in pairs(puffers) do if objects.world[name] == nil or updatePuffer(o, dt) then puffers[name] = nil end end
		for name, o in pairs(bubbled) do if objects.world[name] == nil or updateBubble(o, dt) then bubbled[name] = nil end end
	end)

	engine.on("contact", function(a, b)
		if objects.world == nil then return end
		for _, pair in ipairs({ { a, b }, { b, a } }) do
			local o, other = objects.world[pair[1]], objects.world[pair[2]]
			-- the first hit sets the bird's own timer (gamelogic.lua, flying bird collision: BUBBLES, pinkTimer = 1.5); a tap before it runs out bursts it sooner
			if o ~= nil and o.definition == PINK and o.shot and other ~= nil and other.definition ~= nil and not other.isSensor
				and not o.inBubble and o.pinkTimer == nil and o.collision ~= true then
				o.pinkTimer = 1.5
				o.collision = true
				pinks[o.name] = o
			end
		end
	end)

	engine.on("drawGame", function()
		if objects.world ~= nil and next(bubbled) ~= nil then drawBubbles() end
	end)
end
