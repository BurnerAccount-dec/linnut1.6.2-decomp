------------------------------------------------------------------ 22. Tony, Big Brother Finn (Angry Birds Seasons 6.6.2)
-- Seasons 6.6.2's subsystems/finnBird/FinnBirdAbility.lua for the FinnBigBird of the bird line-up (18_bird_lineup.lua).
-- Tap in flight: Tony brakes and hangs in the air, puffs feathers, squashes, then drops straight down (tony_drop). When he has landed and slowed
-- down, the landing sends a shock along the ground (tony_shock): what is beside him is pushed sideways and damaged, its joints break, and he
-- harrumphs. The two animations are Seasons' own Flash exports (extra_birds/seasons/tony_drop.anim.json, tony_shock.anim.json), played from
-- their keyframes (AnimationDefinitions.lua: 200 x 200, scaleMultiplier 1.5, once).
-- Classic has no breakable joints (destroyBreakableJoints) and no inflictDamage: the damage is taken off the strength the way Classic's own
-- explosions do it (makeExplosion), which then destroys the object with its score.

tonyBird = {}

do
	local pairs, ipairs, type, math, table = _G.pairs, _G.ipairs, _G.type, _G.math, _G.table
	local T = tonyBird
	local BIRD = "FinnBigBird"
	local SETTLE_SPEED, SHOCK_SPEED = 20, 30      -- FinnBirdAbility.lua's locals
	local triggered = false                        -- (its upvalue: one Tony at a time, reset when a bird is shot)
	local drops, shocks = {}, {}                   -- birds in their drop and in their landing
	local anims = {}                               -- animations playing: { kind, t, x, y, rotation, bird }

	local function play(id) if id ~= nil then _G.res.playAudio(getAudioName(id), 1, false) end end
	local function velocity(name) local _, vx, vy = getVelocity(name) return vx or 0, vy or 0 end      -- (Classic: speed, x, y)

	-- the Flash exports (teleporting_animation in 20_teleport_bird.lua is played the same way)
	local files = {}
	local function loadAnim(file)
		if files[file] ~= nil then return files[file] end
		files[file] = false
		local t = abReadJson ~= nil and abReadJson(birdLineup.folder .. "/seasons/" .. file .. ".anim.json") or nil
		if type(t) ~= "table" or t.children == nil or t.comps == nil then return false end
		local clip
		for _, c in pairs(t.comps[1].data.actions.start.clips) do clip = c end
		local length = 0
		for _, tracks in pairs(clip.targets) do
			for _, tr in pairs(tracks) do for _, k in ipairs(tr.keyframes) do if k[1] > length then length = k[1] end end end
		end
		files[file] = { roots = t.children, targets = clip.targets, length = length }
		return files[file]
	end
	local function track(tr, time)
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
		return prev[2]
	end
	local ANIM_SCALE = 1.5
	-- each node's translation, scale, rotation and alpha are in its parent's space; the sprite of a node is drawn about its pivot
	local function drawNode(A, node, t, px, py, sx, sy, rot, alpha, wx, wy)
		local tr = A.targets[node.name] or {}
		local p, s = track(tr.translation, t) or { 0, 0 }, track(tr.scale, t) or { 1, 1 }
		local c, sn = math.cos(rot), math.sin(rot)
		local nx, ny = px + (p[1] * sx) * c - (p[2] * sy) * sn, py + (p[1] * sx) * sn + (p[2] * sy) * c
		local nsx, nsy, nrot = sx * s[1], sy * s[2], rot + (track(tr.rotation, t) or 0)
		local nalpha = alpha * (track(tr.alpha, t) or 1)
		local sprite = track(tr.sprite, t)
		if sprite and spriteExists(sprite) then
			local w, h = _G.res.getSpriteBounds(sprite)
			local pvx, pvy = _G.res.getSpritePivot(sprite)
			setRenderState(-screen.left, -screen.top, worldScale, worldScale, nrot, pvx * nsx, pvy * nsy, nalpha)
			_G.res.drawSprite(sprite, wx + nx - pvx * nsx, wy + ny - pvy * nsy, "LEFT", "TOP", w * nsx, h * nsy)
		end
		for _, child in ipairs(node.children or {}) do drawNode(A, child, t, nx, ny, nsx, nsy, nrot, nalpha, wx, wy) end
	end
	local function drawAnim(a)
		local A = files[a.file]
		if not A then return end
		for _, root in ipairs(A.roots) do
			drawNode(A, root, a.t, 0, 0, ANIM_SCALE, ANIM_SCALE, a.rotation or 0, 1, a.x / physicsScale, a.y / physicsScale)
		end
		setRenderState(0, 0, 1, 1, 0, 0, 0, 1)
	end
	local function startAnim(kind, file, bird)
		if not loadAnim(file) then return nil end
		local a = { kind = kind, file = file, t = 0, x = bird.x, y = bird.y, bird = bird.name, playing = true }
		anims[#anims + 1] = a
		return a
	end
	local function animOf(kind, bird) for _, a in ipairs(anims) do if a.kind == kind and a.bird == bird.name then return a end end end

	-- resetFinnBird (onBirdShot)
	local function reset(bird) triggered = false bird.finnTimer = 0 end

	-- triggerFinnBirdSpecialty
	local function trigger(bird)
		if triggered then return end
		triggered = true
		setObjectParameter(bird.name, 10, 1)      -- from here on he is drawn upright (no rotateWhileFlying)
		bird.finnTimer = 0
		setVelocity(bird.name, 0, 0.04)
		play("braking_01")
		bird.originalScale = bird.radius / blockTable.blocks[bird.definition].radius
		drops[bird.name] = bird
	end

	-- updateFinnBirdDrop
	local function updateDrop(bird, dt)
		if not triggered then return true end
		bird.isReadyForRemoveTimer = 1.0
		setVelocity(bird.name, 0, 0.04)
		bird.finnTimer = bird.finnTimer + dt
		bird.finnTimerCharge = bird.finnTimer - 0.4
		bird.finnTimerFall = bird.finnTimer + 0.3
		local def = getObjectDefinition(bird.name)
		local rx = math.random(-100, 100) * def.radius / 100
		local ry = math.random(-50, 50) * def.radius / 100
		local wx, wy = physicsToWorldTransform(bird.x + rx, bird.y + ry)
		if bird.finnTimer < 0.1 then
			_G.particles.addParticles("finnBuff", 4, wx, wy, 0, 0, 0, false, false)
		elseif bird.finnTimer > 0.7 then
			local f = bird.finnTimerFall
			setScale(bird.name, bird.originalScale, bird.originalScale * f * f * f)
			setVelocity(bird.name, 0, 1000)
			bird.finnTimer = 0
			shocks[bird.name] = bird
			local a = startAnim("drop", "tony_drop", bird)
			if a ~= nil then
				play("bomb_drop_01")
				setSprite(bird.name, def.spriteSpecial1)
			end
			return true
		elseif bird.finnTimer > 0.3 then
			setScale(bird.name, bird.originalScale, bird.originalScale * (1 - bird.finnTimerCharge))
			local t = bird.finnTimer
			setVelocity(bird.name, 0, -1.2 * (t / t / t / t / t))
		end
		return false
	end

	-- updateFinnShock
	local function updateShock(bird, dt)
		local vx, vy = velocity(bird.name)
		local speed = math.sqrt(vx * vx + vy * vy)
		local previous = bird.previousVelocity or 0
		bird.previousVelocity = (speed + previous * 7) / 8
		bird.isReadyForRemoveTimer = 1.0
		local def = getObjectDefinition(bird.name)
		local drop = animOf("drop", bird)
		if drop ~= nil and drop.playing then
			drop.x, drop.y = bird.x, bird.y
			drop.rotation = speed > 0 and math.acos(vy / speed) or 0
			if 0 < vx then drop.rotation = -drop.rotation end
			if SETTLE_SPEED < speed then setRotation(bird.name, drop.rotation) end
		end
		if not bird.hasCollided or not (speed < SETTLE_SPEED) then return false end
		setScale(bird.name, bird.originalScale, bird.originalScale)
		bird.finnTimer = bird.finnTimer + dt
		if bird.finnTimer > def.finnShockTime then
			local shock = animOf("shock", bird)
			if shock ~= nil and shock.started then
				shock.playing = false
				play("birds_tony_harrumph_01")
			else
				setSprite(bird.name, def.sprite)
			end
			return true
		end
		if drop ~= nil and drop.playing then
			drop.playing = false
			setSprite(bird.name, def.sprite)
		end
		local shock = animOf("shock", bird)
		if shock ~= nil and shock.playing then shock.x, shock.y = bird.x, bird.y end
		if SHOCK_SPEED < previous then
			if shock == nil then
				shock = startAnim("shock", "tony_shock", bird)
				if shock ~= nil then
					shock.started = true
					play("megablast_01")
					setSprite(bird.name, def.spriteSpecial2)
				end
			end
			setVelocity(bird.name, 0, 0)
			for name, o in pairs(objects.world) do
				if o.x ~= nil and (o.mass or 0) > 0 and not o.controllable and o ~= bird and not o.ghost and not o.ignoreExplosion then
					local dx, dy = o.x - bird.x, o.y - bird.y
					local d = math.sqrt(dx * dx + (dy * 2.5) * (dy * 2.5))
					if d < def.finnShockRadius then
						local l = math.sqrt(dx * dx + dy * dy)
						local nx = l > 0 and dx / l or 0
						local imp = physicsScale * def.finnShockForce / math.max(d, 1)
						applyImpulse(name, nx * imp, 0, o.x, o.y)
					end
					if def.finnShockJointDestructionRadius and d < def.finnShockJointDestructionRadius then
						for _, j in pairs(objects.joints or {}) do
							if j.end1 == name or j.end2 == name then destroyJoint(j.name) end
						end
					end
					if d < def.finnShockDamageRadius then
						local damage = def.finnShockDamage / math.max(d, 1) - (o.defence or 0)
						if 0 < damage then
							o.strength = o.strength - damage
							local sprites = getDamageSprite(o, blockTable.blocks)
							o.damageSprite, o.blinkSprite, o.smileSprite = sprites.sprite, sprites.blink, sprites.smile
						end
					end
				end
			end
		end
		return false
	end

	engine.on("levelLoaded", function() triggered, drops, shocks, anims = false, {}, {}, {} end)

	engine.on("contact", function(a, b)
		if objects.world == nil then return end
		for _, pair in ipairs({ { a, b }, { b, a } }) do
			local o, other = objects.world[pair[1]], objects.world[pair[2]]
			if o ~= nil and o.definition == BIRD and o.shot and other ~= nil and other.definition ~= nil and not other.isSensor then
				if triggered and not o.hasCollided then setObjectParameter(o.name, 10, 0) end      -- he turns with his body again once he hits something
				o.hasCollided = true
				-- flyingFinnBirdCollided
				if triggered and not o.collidedOnce then
					o.collidedOnce = true
					play(blockTable.blocks[BIRD].specialSound)
					birdSpecialtyAvailable = false
				end
			end
		end
	end)

	engine.on("update", function(dt)
		if objects.world == nil or currentGameMode ~= updateGame then return end
		dt = dt or 0
		if flyingBird ~= nil and flyingBird.definition == BIRD and T.current ~= flyingBird.name then
			T.current = flyingBird.name
			reset(objects.world[flyingBird.name] or flyingBird)      -- onBirdShot
		end
		local down = (keyPressed ~= nil and keyPressed["LBUTTON"]) or (touchcount ~= nil and touchcount > 0)
		local b = T.current ~= nil and objects.world[T.current] or nil
		if down and not T.wasDown and b ~= nil and b.shot and not b.hasCollided then trigger(b) end
		T.wasDown = down and true or false
		for name, o in pairs(drops) do if objects.world[name] == nil or updateDrop(o, dt) then drops[name] = nil end end
		for name, o in pairs(shocks) do if objects.world[name] == nil or updateShock(o, dt) then shocks[name] = nil end end
		for i = #anims, 1, -1 do
			local a = anims[i]
			a.t = a.t + dt
			if not a.playing or a.t >= files[a.file].length then table.remove(anims, i) end
		end
	end)

	engine.on("drawGame", function()
		for _, a in ipairs(anims) do drawAnim(a) end
	end)
end
