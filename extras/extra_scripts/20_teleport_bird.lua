------------------------------------------------------------------ 20. the Telebird (Angry Birds Seasons 6.6.2)
-- Seasons 6.6.2's TeleportBirdAbility.lua for the TeleportBird of the bird line-up (18_bird_lineup.lua). Press while the bird flies: the game slows down
-- and the crosshair and the bird's reach show. Hold to aim, release (or keep holding a second after a hit) and the bird warps: blocks close to it are
-- taken along, blocks farther in its reach are pulled in, and everything comes out at the crosshair with the bird.
-- While a Telebird aims, gamelogic.lua's game drawing fades in the TELEPORT_FIELD grid over the background (g_drawTeleportBackground, g_teleportBackgroundFade).
-- The TELEPORTING_ANIMATION over the warp (AnimationDefinitions.lua: teleporting_animation, 100 x 100, scaleMultiplier 2, once, additive) is
-- Seasons' own Flash export (extra_birds/seasons/teleporting_animation.anim.json), played here from its keyframes.

teleportBird = {
	-- g_PowerupUpgrades.teleport (PowerupUpgrades.lua), levels 1 to 20; level picks the row. 15 is g_unlimitedPowerupLevel, the level Seasons gives
	-- a level with unlimited power-ups; a bird of an ordinary level has the player's own upgrade level (1 when never upgraded).
	level = 15,
	upgrades = { { 400, 6 }, { 450, 7 }, { 480, 8 }, { 510, 9 }, { 540, 10 }, { 570, 11 }, { 600, 12 }, { 630, 13 }, { 660, 14 }, { 690, 15 },
		{ 720, 15 }, { 750, 16 }, { 780, 16 }, { 810, 17 }, { 840, 17 }, { 870, 18 }, { 900, 18 }, { 930, 19 }, { 960, 19 }, { 990, 20 } },   -- { force, radius }, blastFactor 10
	sounds = { telebird_target = "telebird_target.ogg", telebird_warpin = "telebird_warpin.ogg", telebird_zap = "telebird_zap.ogg",
		telebird_warpout = "telebird_warpout.ogg" },
}

do
	local pairs, ipairs, type, math, next, table = _G.pairs, _G.ipairs, _G.type, _G.math, _G.next, _G.table
	local T = teleportBird
	local BIRD = "TeleportBird"
	local BACKGROUND_TIME, TELEPORT_TIME, SWOOSH_TIME = 0.2, 1.5, 0.25      -- TeleportBirdAbility.lua's locals
	local VORTEX_SIZE, SLOWDOWN = 15, 0.96
	local radius = 1.5
	local active = {}          -- the birds with a teleport going on: name = bird
	local soundsLoaded = false
	local drawTeleportBackground, teleportBackgroundFade = nil, nil      -- gamelogic.lua's g_drawTeleportBackground, g_teleportBackgroundFade

	local function drawGameSprite(sprite, x, y, scale, angle, alpha)      -- utils.lua drawGameSprite: a sprite at a point of the physics world
		scale, angle, alpha = scale or 1, angle or 0, alpha or 1
		local w, h = _G.res.getSpriteBounds(sprite)
		local px, py = _G.res.getSpritePivot(sprite)
		setRenderState(-screen.left, -screen.top, worldScale, worldScale, angle, px * scale, py * scale, alpha)
		_G.res.drawSprite(sprite, x / physicsScale - px * scale, y / physicsScale - py * scale, "LEFT", "TOP", w * scale, h * scale)
		setRenderState(0, 0, 1, 1, 0, 0, 0, 1)
	end
	-- teleporting_animation.anim.json: one clip whose targets are the node TELEPORT and its children, each with keyframed tracks
	-- (LinearFloat / LinearFloat2 are interpolated, Discrete* hold their value until the next key); times are in seconds
	local anim = nil
	local function loadAnim()
		if anim ~= nil then return anim end
		anim = false
		local t = abReadJson ~= nil and abReadJson(birdLineup.folder .. "/seasons/teleporting_animation.anim.json") or nil
		if type(t) ~= "table" or t.children == nil or t.comps == nil then return anim end
		local clip
		for _, c in pairs(t.comps[1].data.actions.start.clips) do clip = c end
		local root = t.children[1]
		local order = {}
		for _, c in ipairs(root.children or {}) do order[#order + 1] = c.name end
		local length = 0
		for _, tracks in pairs(clip.targets) do
			for _, tr in pairs(tracks) do for _, k in ipairs(tr.keyframes) do if k[1] > length then length = k[1] end end end
		end
		anim = { root = root.name, order = order, targets = clip.targets, length = length }
		return anim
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
	local function node(name, time)
		local tr = anim.targets[name] or {}
		local p, s = track(tr.translation, time) or { 0, 0 }, track(tr.scale, time) or { 1, 1 }
		return p[1], p[2], s[1], s[2], track(tr.rotation, time) or 0, track(tr.alpha, time) or 1, track(tr.sprite, time)
	end
	local ANIM_SCALE = 2      -- AnimationDefinitions.lua TELEPORTING_ANIMATION scaleMultiplier
	local function drawAnim(a)
		local rx, ry, rsx, rsy, rr, ra = node(anim.root, a.t)
		local wx, wy = a.x / physicsScale, a.y / physicsScale
		setBlendMode("additive")
		for _, name in ipairs(anim.order) do
			local x, y, sx, sy, r, al, sprite = node(name, a.t)
			if sprite and spriteExists(sprite) then
				local cr, sr = math.cos(rr), math.sin(rr)
				local px, py = rx + (x * rsx) * cr - (y * rsy) * sr, ry + (x * rsx) * sr + (y * rsy) * cr
				local fsx, fsy = rsx * sx * ANIM_SCALE, rsy * sy * ANIM_SCALE
				local w, h = _G.res.getSpriteBounds(sprite)
				local pvx, pvy = _G.res.getSpritePivot(sprite)
				setRenderState(-screen.left, -screen.top, worldScale, worldScale, rr + r, pvx * fsx, pvy * fsy, ra * al)
				_G.res.drawSprite(sprite, wx + px * ANIM_SCALE - pvx * fsx, wy + py * ANIM_SCALE - pvy * fsy, "LEFT", "TOP", w * fsx, h * fsy)
			end
		end
		setRenderState(0, 0, 1, 1, 0, 0, 0, 1)
		setBlendMode("normal")
	end
	local anims = {}      -- the animations playing: { t, x, y }

	local function upgrade()
		local u = T.upgrades[math.max(1, math.min(#T.upgrades, T.level or 1))]
		return { force = u[1], radius = u[2], blastFactor = 10 }
	end
	local function play(id) _G.res.playAudio(getAudioName(id), 1, false) end
	local function isBird(o)
		local d = _G.rawget(blockTable.blocks, o.definition or "")
		return o.controllable or (d ~= nil and d.controllable)
	end
	local function dynamic(o) return o.x ~= nil and (o.mass or 0) > 0 end      -- objects.dynamic: the bodies with a density (Classic keeps it in the definition)

	-- the slow-down while aiming (updateTeleportBackgroundEffectFadeIn / FadeOut)
	local function speedFromFactor(b)
		physicsSpeedFactor = 1 - SLOWDOWN * b.backgroundFactor
		if physicsSpeedFactor < 0.04 then physicsSpeedFactor = 0.04 elseif physicsSpeedFactor > 1 then physicsSpeedFactor = 1 end
	end
	local function fadeIn(b, dt)
		b.backgroundTimer = b.backgroundTimer - dt
		if b.backgroundTimer < 0 then b.backgroundTimer = 0 end
		b.backgroundFactor = 1 - b.backgroundTimer / BACKGROUND_TIME
		speedFromFactor(b)
	end
	local function fadeOut(b, dt)
		b.backgroundTimer = b.backgroundTimer + dt
		if b.backgroundTimer > BACKGROUND_TIME then
			b.backgroundTimer = BACKGROUND_TIME
			b.updateFunction = nil
			b.specialtyTriggered = true
			b.collideTimer = nil
			b.drawBackground = nil
			drawTeleportBackground = drawTeleportBackground - 1
			active[b.name] = nil
		end
		speedFromFactor(b)
	end

	-- onTouchStart (startTeleportSpecialty)
	local function start(b)
		if b.specialtyTriggered or b.collided then return end
		b.specialityStarted = true
		if b.drawBackground then return end
		radius = upgrade().radius
		b.drawBackground = true
		drawTeleportBackground = (drawTeleportBackground or 0) + 1
		b.backgroundTimer = BACKGROUND_TIME
		play("telebird_target")
		b.crossHairX, b.crossHairY = screenToPhysicsTransform(cursor.x, cursor.y)
		b.updateFunction = fadeIn
		active[b.name] = b
	end

	-- the blocks in the bird's reach glow while aiming (updateAffectedBlocks)
	local function updateAffectedBlocks(b)
		local r2 = upgrade().radius * upgrade().radius
		for name, o in pairs(objects.world) do
			if name ~= b.name and dynamic(o) and not isBird(o) then
				local dx, dy = o.x - b.x, o.y - b.y
				if dx * dx + dy * dy <= r2 then
					setObjectColor(name, 247, 121, 255, 255, "colorizeAdditive")
					o.colorChanged = true
				elseif o.colorChanged then
					resetObjectColor(name)
					o.colorChanged = nil
				end
			end
		end
	end

	-- onTouchReleased (triggerTeleportSpecialty)
	local function trigger(b)
		if b.specialtyTriggered or not b.backgroundTimer then b.drawRadius = nil return end
		b.specialityStarted = nil
		b.drawRadius = nil
		setFilterGroup(b.name, -420)
		b.teleportedObjects = {}
		radius = upgrade().radius
		b.forceToApply = upgrade().force / 10
		if b.updateFunction == fadeIn then b.updateFunction = nil end
		b.teleportTargetX, b.teleportTargetY = screenToPhysicsTransform(cursor.x, cursor.y)
		b.teleportVelX, b.teleportVelY = b.xVel, b.yVel
		b.teleportEffectX, b.teleportEffectY = b.x, b.y
		setVisible(b.name, false)
		b.backgroundFactor = 1
		b.blastFactor = upgrade().blastFactor or 5
		b.teleportPhase = "start"
		physicsSpeedFactor = 1
		if b.updateFunction ~= fadeOut then b.updateFunction = "teleport" end
		b.specialtyTriggered = true
	end

	-- onTouchHold (holdTeleportSpecialty)
	local function hold(b, dt)
		if b.specialtyTriggered then b.drawRadius = nil return end
		b.crossHairX, b.crossHairY = screenToPhysicsTransform(cursor.x, cursor.y)
		if b.collided then
			b.collideTimer = (b.collideTimer or 0) + 1      -- Seasons counts the holds after the collision, not seconds: the second one triggers
			if b.collideTimer > 1 then
				if b.updateFunction == fadeIn or b.updateFunction == fadeOut then b.updateFunction = nil end
				trigger(b)
			end
		else
			b.drawRadius = true
			updateAffectedBlocks(b)
		end
	end

	-- destroyAffectedJoint (4.9.2: as Seasons has it: a joint that is not of type 5 is destroyed when either end is pulled; a type 5 joint marks
	-- its first end dead. The two cases were the wrong way round, so a pulled block kept its weld and the block at its other end was killed)
	local function destroyAffectedJoint(o)
		if o == nil then return end
		for _, j in pairs(objects.joints or {}) do
			if j.type ~= 5 then
				if j.end1 == o.name or j.end2 == o.name then destroyJoint(j.name) end
			elseif j.end1 == o.name then
				deadBlocks[o.name] = o
				score = o.strength
			end
		end
	end

	-- the teleport's pull on one object (the local function of updateTeleportFunction)
	local function teleportObject(o, b)
		if isBird(o) then return end
		local dx, dy = b.teleportEffectX - o.x, b.teleportEffectY - o.y
		if b.teleportedObjects[o.name] then return end
		if dx * dx + dy * dy < radius * radius * 0.25 * 0.25 then
			b.teleportedObjects[o.name] = o
			o.teleportVelX, o.teleportVelY = dx, dy
			setFilterGroup(o.name, -420)
			setSensor(o.name, true)
			setObjectParameter(o.name, 2, 0)
			setVisible(o.name, false)
			setPosition(o.name, b.teleportEffectX, b.teleportEffectY)
			setVelocity(o.name, 0, 0)
			resetObjectColor(o.name)
		elseif b.forceToApply > 1 then
			o.teleportAffected = true
			setFilterGroup(o.name, -420)
			destroyAffectedJoint(o)
			applyForce(o.name, b.forceToApply / dx * math.abs(dx), b.forceToApply / dy * math.abs(dy) - (objects.worldGravity or 20) * o.mass, o.x, o.y)
			setObjectColor(o.name, 247, 121, 255, 255, "colorizeAdditive")
		end
	end

	-- updateTeleportFunction
	local function updateTeleport(b, dt)
		if b.teleportPhase == "start" then
			b.teleportTimer = TELEPORT_TIME
			b.teleportEffectRadius = radius
			b.teleportEffectAngle = 0
			b.teleportPhase = "implosion"
			if loadAnim() then anims[#anims + 1] = { t = 0, x = b.teleportEffectX, y = b.teleportEffectY } end      -- teleBirdAnimation
			play("telebird_warpin")
		end
		if b.teleportPhase == "implosion" then
			b.drawImplosion = true
			b.teleportTimer = b.teleportTimer - dt
			b.teleportEffectAngle = (b.teleportEffectAngle or 0) + 10 * dt
			b.teleportEffectRadius = radius * b.teleportTimer / TELEPORT_TIME
			local r2 = radius * radius
			for _, o in pairs(objects.world) do
				if dynamic(o) and not o.portal and not o.controllable then
					local dx, dy = o.x - b.teleportEffectX, o.y - b.teleportEffectY
					if dx * dx + dy * dy < r2 then teleportObject(o, b) end
				end
			end
			if b.teleportTimer <= 0 then
				b.teleportPhase = "swoosh"
				play("telebird_zap")
				b.teleportTimer = SWOOSH_TIME
				b.drawImplosion = nil
			end
		end
		if b.teleportPhase == "swoosh" then
			b.teleportTimer = b.teleportTimer - dt
			b.drawSwoosh = true
			if b.teleportTimer <= 0 then
				b.teleportPhase = "explosion"
				play("telebird_warpout")
				b.drawSwoosh = nil
				b.teleportTimer, b.teleportEffectRadius, b.teleportEffectAngle = 0, 0, 0
			end
		end
		if b.teleportPhase == "explosion" then
			b.drawExplosion = true
			b.backgroundTimer = (b.backgroundTimer or BACKGROUND_TIME) + dt
			if b.backgroundTimer > BACKGROUND_TIME then b.backgroundTimer = BACKGROUND_TIME end
			b.backgroundFactor = 1 - b.backgroundTimer / BACKGROUND_TIME
			b.teleportTimer = b.teleportTimer + dt
			b.teleportEffectAngle = (b.teleportEffectAngle or 0) - 5 * dt
			b.teleportEffectRadius = radius * b.teleportTimer / TELEPORT_TIME
			if b.teleportTimer >= 0.1 * TELEPORT_TIME and not b.teleportDone then
				for _, o in pairs(b.teleportedObjects) do
					if objects.world[o.name] ~= nil then
						setVisible(o.name, true)
						setSensor(o.name, false)
						setObjectParameter(o.name, 2, 1)
						resetObjectColor(o.name)
						setPosition(o.name, b.teleportTargetX, b.teleportTargetY)
						setVelocity(o.name, -b.blastFactor * o.teleportVelX, -b.blastFactor * o.teleportVelY)
					end
				end
				local r2 = radius * radius
				for name, o in pairs(objects.world) do
					if not b.teleportedObjects[name] and dynamic(o) and not o.portal and not o.controllable then
						local dx, dy = o.x - b.teleportEffectX, o.y - b.teleportEffectY
						if dx * dx + dy * dy < r2 and name ~= b.name then
							setVelocity(name, 0, 0)
							setFilterGroup(name, o.filterGroup or 0)
							setSensor(name, false)
							resetObjectColor(name)
						end
						if o.teleportAffected then
							resetObjectColor(name)
							setFilterGroup(name, o.filterGroup or 0)
							setSensor(name, false)
						end
					end
				end
				b.teleportDone = true
				setVelocity(b.name, b.blastFactor * b.teleportVelX, b.blastFactor * b.teleportVelY)
				setPosition(b.name, b.teleportTargetX, b.teleportTargetY)
				setVisible(b.name, true)
			end
			if b.teleportTimer >= 0.35 * TELEPORT_TIME and b.teleportedObjects then
				for _, o in pairs(b.teleportedObjects) do
					if objects.world[o.name] ~= nil then setFilterGroup(o.name, o.filterGroup or 0) end
				end
				b.teleportedObjects = nil
			end
			if b.teleportTimer >= TELEPORT_TIME then
				b.teleportTimer, b.teleportPhase, b.teleportDone, b.teleportEffectRadius, b.teleportEffectAngle = nil, nil, nil, nil, nil
				b.teleportEffectX, b.teleportEffectY, b.teleportTargetX, b.teleportTargetY, b.teleportVelX, b.teleportVelY = nil, nil, nil, nil, nil, nil
				b.drawExplosion = nil
				b.updateFunction = fadeOut
				return
			end
		end
		if not b.teleportDone then setPosition(b.name, b.teleportEffectX, b.teleportEffectY) end
	end

	-- drawTeleportSwoosh: drawSpriteColoured in screen space, additive
	local function drawSwoosh(b)
		local dx, dy = b.teleportTargetX - b.teleportEffectX, b.teleportTargetY - b.teleportEffectY
		local angle = math.atan2(dy, dx)
		local k = b.teleportTimer / SWOOSH_TIME
		local sx, sy = physicsToScreenTransform(b.teleportTargetX - dx * k, b.teleportTargetY - dy * k)
		local scaleX = 0.1 + 20 * (1 - k) * (1 - k)
		local scaleY = 0.1 + 30 * k * k * k * k * k
		local w, h = _G.res.getSpriteBounds("TELEPORT_SWOOSH")
		local px, py = _G.res.getSpritePivot("TELEPORT_SWOOSH")
		setBlendMode("additive")
		setRenderState(0, 0, 1, 1, angle, px * scaleX, py * scaleY, 1)
		_G.res.drawSprite("TELEPORT_SWOOSH", sx - px * scaleX, sy - py * scaleY, "LEFT", "TOP", w * scaleX, h * scaleY)
		setRenderState(0, 0, 1, 1, 0, 0, 0, 1)
		setBlendMode("normal")
	end

	-- teleportBackground: the reach and the crosshair while aiming
	local function drawBackground(b)
		local w, h = worldToPhysicsTransform(_G.res.getSpriteBounds("TELEPORT_CROSSHAIR"))
		local fade = 1 - (b.backgroundFactor or 0)
		if fade <= 0 then fade = 0 end
		w, h = w * 1.5, h * 1.5
		local show = true
		if b.teleportPhase then
			b.triggerCounter = (b.triggerCounter or 0) - b.lastDt
			if b.triggerCounter >= 0 then show = true elseif b.triggerCounter < 0 then show = false end
			if b.triggerCounter < -0.2 then b.triggerCounter = 0.2 end
		end
		if b.drawRadius then
			local rw = worldToPhysicsTransform(_G.res.getSpriteBounds("TELEPORT_RADIUS"))
			drawGameSprite("TELEPORT_RADIUS", b.x, b.y, 2 * radius / rw, 0, teleportBackgroundFade or 1)
		end
		if show and b.crossHairX then
			local cx, cy = b.crossHairX, b.crossHairY
			drawGameSprite("TELEPORT_CROSSHAIR", cx + h * 0.55 + fade * 100, cy - h * 0.25 - fade * 50, 1.5 + fade * 5, -math.pi / 5.4, 1 - fade)
			drawGameSprite("TELEPORT_CROSSHAIR", cx - h * 0.55 - fade * 100, cy - h * 0.25 - fade * 50, 1.5 + fade * 5, math.pi / 5.4, 1 - fade)
			drawGameSprite("TELEPORT_CROSSHAIR", cx, cy + h * 0.92 - h * 0.25 + fade * 75, 1.5 + fade * 5, math.pi / 2, 1 - fade)
		end
	end

	-- drawTeleportEffect: the vortex where the bird went in, then where it comes out
	local function drawEffect(b)
		if not (b.teleportEffectAngle and b.teleportEffectX and b.teleportEffectY and b.teleportEffectRadius) then return end
		local x, y, alpha = b.teleportEffectX, b.teleportEffectY, b.teleportTimer / TELEPORT_TIME
		if b.teleportPhase == "explosion" then x, y, alpha = b.teleportTargetX, b.teleportTargetY, 1 - b.teleportTimer / TELEPORT_TIME end
		drawGameSprite("TELEPORT_VORTEX", x, y, b.teleportEffectRadius * 2.8 / VORTEX_SIZE, b.teleportEffectAngle, alpha)
	end

	engine.on("levelLoaded", function()
		if next(active) ~= nil then physicsSpeedFactor = 1 end
		T.current = nil
		active, anims, drawTeleportBackground, teleportBackgroundFade = {}, {}, nil, nil
	end)

	-- the grid behind the level while aiming (gamelogic.lua, game drawing)
	local function updateField(dt)
		if drawTeleportBackground == nil then return end
		teleportBackgroundFade = teleportBackgroundFade or 0
		if drawTeleportBackground > 0 and teleportBackgroundFade < 1 then
			teleportBackgroundFade = teleportBackgroundFade + 5 * dt
			if teleportBackgroundFade > 1 then teleportBackgroundFade = 1 end
		elseif drawTeleportBackground == 0 and teleportBackgroundFade > 0 then
			teleportBackgroundFade = teleportBackgroundFade - 5 * dt
			if teleportBackgroundFade < 0 then teleportBackgroundFade = 0 end
		end
	end
	engine.on("drawBackground", function()
		if drawTeleportBackground == nil or not spriteExists("TELEPORT_FIELD") then return end
		setRenderState(0, 0, 1, 1, 0, 0, 0, (teleportBackgroundFade or 0) * 0.5)
		_G.res.drawSprite("TELEPORT_FIELD", 0, 0, "LEFT", "TOP", screenWidth, screenHeight)
		setRenderState(0, 0, 1, 1, 0, 0, 0, 1)
	end)

	-- onFlyingBirdCollided (flyingTeleportCollided)
	engine.on("contact", function(a, b)
		if objects.world == nil then return end
		for _, pair in ipairs({ { a, b }, { b, a } }) do
			local o, other = objects.world[pair[1]], objects.world[pair[2]]
			if o ~= nil and o.definition == BIRD and o.shot and other ~= nil and other.definition ~= nil and not other.isSensor
				and not o.specialtyTriggered and not o.collided then o.collided = true end
		end
	end)

	engine.on("update", function(dt)
		if objects.world == nil or currentGameMode ~= updateGame then return end
		dt = dt or 0
		if not soundsLoaded then
			soundsLoaded = true
			for id, f in pairs(T.sounds) do _G.res.createAudio(birdLineup.folder .. "/seasons/" .. f, id) end
		end
		local down = (keyPressed ~= nil and keyPressed["LBUTTON"]) or (touchcount ~= nil and touchcount > 0)
		-- the Telebird in flight (Classic clears flyingBird at the first hit; the touch still works on it afterwards, as in Seasons)
		if flyingBird ~= nil and flyingBird.definition == BIRD then T.current = flyingBird.name end
		local b = T.current ~= nil and objects.world[T.current] or nil
		if b ~= nil and (b.definition ~= BIRD or not b.shot or (b.specialtyTriggered and not b.specialityStarted)) then b = nil end
		if b ~= nil then
			if down and not T.wasDown then start(b) end
			if down and b.specialityStarted then hold(b, dt) end
			if not down and T.wasDown and b.specialityStarted then trigger(b) end
		end
		T.wasDown = down and true or false
		updateField(dt)
		for i = #anims, 1, -1 do
			anims[i].t = anims[i].t + dt
			if anims[i].t >= anim.length then table.remove(anims, i) end
		end
		for name, t in pairs(active) do
			t.lastDt = dt
			if objects.world[name] == nil then
				active[name] = nil
				if t.drawBackground then drawTeleportBackground = drawTeleportBackground - 1 end
				physicsSpeedFactor = 1
			elseif t.updateFunction == "teleport" then
				t.isReadyForRemoveTimer = 1.0      -- Classic removes a bird that has stood still for a second; the warp holds it still for longer
				updateTeleport(t, dt)
			elseif t.updateFunction ~= nil then t.updateFunction(t, dt) end
		end
	end)

	engine.on("drawGame", function()
		if objects.world == nil then return end
		for _, b in pairs(active) do
			if b.drawBackground then drawBackground(b) end
			if b.drawImplosion or b.drawExplosion then drawEffect(b) end
			if b.drawSwoosh then drawSwoosh(b) end
		end
		for _, a in ipairs(anims) do drawAnim(a) end
	end)
end
