-- Part of extras/extra_scripts.lua (loaded by it, in the order of its list; delete this file or its line there to leave it out).
-- 16. marmosets (4.6)
-- Angry Birds Rio's marmosets for the other games. Nothing of Rio is in this file: it reads Rio's own files from a folder named marmosets in the game's
-- data folder, copied from an Angry Birds Rio 1.4.2 (PC) install:
--   data/images/PC/INGAME_MONKEYS_1.dat, INGAME_MONKEYS_1.png, INGAME_composprites.dat    the pictures
--   data/scripts/levelgoals.lua                                                             the marmosets' definitions (sizes, strength, animations, triggers)
--   data/audio/sfx/monkey *.wav                                                            the sounds, into marmosets/sfx
-- The definitions are used as Rio has them, and they are played the way Rio 1.4.2 plays them:
--  * every frame the first animation whose triggers all hold is chosen: speed between minVel and maxVel, angular speed between minAngle and maxAngle, the
--    strength left (percent of the definition's) between minStrength and maxStrength, `jointed` only while the object has a joint; none: the default one;
--  * a new animation waits for its thresholdTime (a random time in the range) and only starts if it is still the one chosen then;
--  * starting one: the default animation starts on its first sprite list with an idleTimer from idleTime, any other on a random one of its lists; the frame time
--    comes from frameTime; disableRotation stops the object turning (setObjectParameter 10); `fatal` drops the strength to 0.1; destroyJoints removes the
--    object's joints; the animation's own sound starts (the one playing before stops);
--  * the frames go by at that frame time; at the end of a list: a default animation whose idle time has run out plays one of its other lists (2 .. n) and that
--    list's sound, else it goes back to list 1 with a new idle time; a looped sound starts again when it has ended.
-- marmosets.enabled = false switches it off. Destroyed marmosets count in settings.marmosetsDestroyed (Rio's marmoset achievements).
-- In the level editor Rio's marmosets are a block palette on marmosets.paletteKeys (L / D: the next / previous one).

marmosets = marmosets or { enabled = true, rioScale = 0.5, deathTime = 4, paletteKeys = { up = "L", down = "D" }, folder = "marmosets", list = {} }

do
	local M = marmosets
	local random, floor = _G.math.random, _G.math.floor
	local defs = {}            -- Rio's definitions by name
	-- the sound groups the definitions name, and the files of each (Rio 1.4.2's audio folder)
	local groups = {
		monkey_idle_1_2 = { "monkey idle a1", "monkey idle a2" },
		monkey_idle_3_4 = { "monkey idle a3", "monkey idle a4" },
		monkey_idle_5_6 = { "monkey idle a5", "monkey idle a6" },
		monkey_destroyed = { "monkey dies a1", "monkey dies a2" },
		monkey_near_falling = { "monkey near falling a1", "monkey near falling a2", "monkey near falling a3", "monkey near falling a4" },
		monkey_falling = { "monkey falling a1" },
	}
	local haveSound = {}

	local function rnd(range) -- Rio: math.random(a * 100, b * 100) / 100
		if _G.type(range) ~= "table" then return range or 0 end
		local a, b = floor((range[1] or 0) * 100), floor((range[2] or range[1] or 0) * 100)
		if b < a then a, b = b, a end
		return random(a, b) / 100
	end

	local function soundName(group)
		local g = groups[group]
		if g == nil then return haveSound[group] and group or nil end
		local list = {}
		for _, n in _G.ipairs(g) do if haveSound[n] then list[#list + 1] = n end end
		if #list == 0 then return nil end
		return list[random(1, #list)]
	end
	local function playSound(group, volume)
		local s = soundName(group)
		if s ~= nil then _G.res.playAudio(s, volume or 1, false, 5) end
		return s
	end

	function M.loadRio()
		if M.rioLoaded ~= nil then return M.rioLoaded end
		M.rioLoaded = false
		if blockTable == nil or blockTable.blocks == nil then return false end
		local f = M.folder
		if not _G.pcall(_G.res.createSpriteSheet, f .. "/INGAME_MONKEYS_1.dat") or (_G.type(spriteExists) == "function" and not spriteExists("MONKEY_STAND_BODY_IDLE_1")) then return false end
		_G.pcall(_G.res.createCompoSpriteSet, f .. "/INGAME_composprites.dat")
		-- Rio's definitions, read into a table of their own
		local env = _G.setmetatable({}, { __index = _G })
		local ok = _G.pcall(loadLuaFileToObject, scriptPath .. "/../" .. f .. "/levelgoals.lua", env, "")
		if not ok or _G.type(env.levelGoals) ~= "table" then return false end
		for _, d in _G.ipairs(env.levelGoals) do
			if d.material == "monkey" or d.material == "monkeyHanging" then defs[d.definition] = d end
		end
		-- the animations flagged deathAnim, laughAnim and laughJointedAnim, by index (as Rio finds them when it makes the object)
		for _, d in _G.pairs(defs) do
			for i, an in _G.ipairs(d.animations or {}) do
				if an.deathAnim then d._death = i end
				if an.laughAnim then d._laugh = i end
				if an.laughJointedAnim then d._laughJointed = i end
			end
		end
		for _, list in _G.pairs(groups) do
			for _, n in _G.ipairs(list) do
				local file = f .. "/sfx/" .. n .. ".wav"
				if _G.pcall(_G.res.createAudio, file, n) then haveSound[n] = true end
			end
		end
		-- the materials (Rio's materials.lua) and the blocks
		local mats = blockTable.materials
		if mats ~= nil then
			mats.monkey = mats.monkey or { strength = 10, defence = 0.2, friction = 0.7, restitution = 0.05, density = 0.5, controllable = false, z_order = 14 }
			mats.monkeyHanging = mats.monkeyHanging or { strength = 10, defence = 0.2, friction = 0.7, restitution = 0.05, density = 0.5, controllable = false, z_order = 14 }
		end
		local names = {}
		for name in _G.pairs(defs) do names[#names + 1] = name end
		_G.table.sort(names)
		for i, name in _G.ipairs(names) do
			local d = defs[name]
			local b = {}
			for k, v in _G.pairs(d) do b[k] = v end
			if b.width then b.width = b.width * M.rioScale end
			if b.height then b.height = b.height * M.rioScale end
			if b.radius then b.radius = b.radius * M.rioScale end
			b.marmoset, b.group, b.groupIndex, b.z_order = true, "marmosets", i, b.z_order or 14
			b.flipX = b.enableFlipping and _G.string.find(name, "_flipped") ~= nil or nil
			blockTable.blocks[name] = b
		end
		if blockTable.groups ~= nil and #names > 0 then
			blockTable.groups.marmosets = { keyUp = M.paletteKeys.up, keyDown = M.paletteKeys.down, firstIndex = 1, lastIndex = #names }
		end
		M.rioLoaded = #names > 0
		return M.rioLoaded
	end

	-- starting animation index `a` of definition d on state s (Rio: the first one when the object is made, a chosen one later)
	local function start(name, d, s, a)
		local an = d.animations[a]
		s.current, s.next = a, nil
		if an.defaultAnim then
			s.sub = 1
			if an.idleTime ~= nil then s.idleTimer = rnd(an.idleTime) end
		else
			s.sub = random(1, #an.sprites)
		end
		s.frame, s.frameTime = 1, rnd(an.frameTime)
		s.timer = s.frameTime
		if _G.type(setObjectParameter) == "function" then setObjectParameter(name, 10, an.disableRotation and 1 or 0) end
		if s.sound ~= nil then _G.pcall(_G.res.stopAudio, s.sound) s.sound = nil end
		if an.sound ~= nil and an.sound.name ~= nil then s.sound = playSound(an.sound.name) end
	end

	local function spriteOf(an, s)
		local list = an.sprites[s.sub]
		if list == nil then return nil end
		return list[s.frame]
	end

	local function make(name)
		local t = objects.world[name]
		local d = t and defs[t.definition]
		if d == nil or _G.type(d.animations) ~= "table" or d.animations[1] == nil then return end
		local s = { strength0 = d.strength or t.strength or 1, def = d }
		if d.horFlip and _G.type(setObjectParameter) == "function" then setObjectParameter(name, 8, 1) end   -- drawn mirrored (Rio's _flipped definitions)
		if d.scale ~= nil and d.scale ~= 1 then setScale(name, d.scale, d.scale) end                         -- Rio's draw scale of the smaller ones
		M.list[name] = s
		start(name, d, s, 1)
		local sp = spriteOf(d.animations[1], s)
		if sp ~= nil then setSprite(name, sp) end
	end
	M.make = make

	function M.scan()
		M.list = {}
		if objects == nil or objects.world == nil then return end
		for name, t in _G.pairs(objects.world) do
			if defs[t.definition] ~= nil then make(name) end
		end
	end

	local function hasJoint(name)
		if _G.type(getJointList) == "function" then local j = getJointList(name) return j ~= nil and #j > 0 end
		if objects.joints == nil then return false end
		for _, j in _G.pairs(objects.joints) do if j.end1 == name or j.end2 == name then return true end end
		return false
	end

	-- the animation the triggers ask for now (nil: none, the current one stays)
	local function choose(name, t, d, s, speed, spin)
		local pct = (t.strength or s.strength0) / (d.strength or s.strength0) * 100
		for i, an in _G.ipairs(d.animations) do
			for _, tr in _G.pairs(an.triggers or {}) do
				if (tr.minVel == nil or tr.minVel <= speed) and (tr.maxVel == nil or speed <= tr.maxVel)
					and (tr.minAngle == nil or tr.minAngle <= spin) and (tr.maxAngle == nil or spin <= tr.maxAngle)
					and (tr.minStrength == nil or tr.minStrength <= pct) and (tr.maxStrength == nil or pct <= tr.maxStrength)
					and (not tr.jointed or hasJoint(name)) then
					return i
				end
			end
		end
		return nil
	end

	local function step(name, t, d, s, dt)
		-- which animation
		local speed = 0
		local _, vx, vy = getVelocity(name)
		if vx ~= nil then speed = _G.math.sqrt(vx * vx + vy * vy) end
		local spin = _G.math.abs(_G.type(getAngularVelocity) == "function" and (getAngularVelocity(name) or 0) or 0)
		local a = nil
		if not s.laughing and not s.dying then a = choose(name, t, d, s, speed, spin) end   -- a laughing or dying marmoset keeps its animation
		if a ~= nil and a ~= s.current then
			if s.next ~= a then
				s.next = a
				s.threshold = rnd(d.animations[a].thresholdTime)
			else
				s.threshold = (s.threshold or 0) - dt
				if s.threshold <= 0 then
					start(name, d, s, a)
					local an = d.animations[a]
					if an.fatal then t.strength = 0.1 end
					if an.destroyJoints and _G.type(removeJointsFromObject) == "function" then removeJointsFromObject(name) end
				end
			end
		end
		-- the frames
		local an = d.animations[s.current]
		s.timer = s.timer - dt
		if s.idleTimer ~= nil then s.idleTimer = s.idleTimer - dt end
		if s.timer < 0 then
			s.frame = s.frame + 1
			s.timer = s.frameTime
			if s.frame > #(an.sprites[s.sub] or {}) then
				s.frame = 1
				if s.idleTimer ~= nil and s.idleTimer < 0 and s.sub == 1 and an.defaultAnim and #an.sprites > 1 then
					s.sub = random(2, #an.sprites)
					local snd = an.sprites[s.sub].sound
					if snd ~= nil then playSound(snd, 0.6) end
				elseif s.sub > 1 then
					s.sub = 1
					if an.idleTime ~= nil then s.idleTimer = rnd(an.idleTime) end
				end
			end
			local sp = spriteOf(an, s)
			if sp ~= nil then setSprite(name, sp) end
			if s.sound ~= nil and an.sound ~= nil and an.sound.loop and not _G.res.isAudioPlaying(s.sound) then
				s.sound = playSound(an.sound.name)
			end
		end
	end

	if engine ~= nil and engine.on ~= nil then
		engine.on("levelLoaded", function() if M.rioLoaded then M.scan() end end)
		engine.on("update", function(dt)
			if M.rioLoaded == nil and currentGameMode ~= nil and (currentGameMode == updateGame or currentGameMode == updateEditor) then
				if M.loadRio() then M.scan() end     -- in a level only: loading pictures while the menus start stopped the game's pause page from being made
			end
			if not M.enabled or not M.rioLoaded or objects == nil or objects.world == nil then return end
			for name, t in _G.pairs(objects.world) do
				if M.list[name] == nil and defs[t.definition] ~= nil then make(name) end   -- one placed in the editor or made by a script
			end
			-- the level is lost: every marmoset left laughs (Rio: laughJointedAnim while it hangs on a joint, else laughAnim), and keeps laughing
			local lost = levelFailed == true
			for name, s in _G.pairs(M.list) do
				local t = objects.world[name]
				if t == nil then
					M.list[name] = nil
				else
					s.x, s.y, s.angle = t.x, t.y, t.angle
					step(name, t, defs[t.definition], s, dt)
					if s.dying then
						s.life = s.life - dt
						if s.life <= 0 or t.y > s.y0 + 40 then _G.pcall(removeObject, name) end
					end
				end
			end
			if lost then
				for name, s in _G.pairs(M.list) do
					local t = objects.world[name]
					local d = t and defs[t.definition]
					if d ~= nil and not s.laughing and not s.dying then
						local a = (d._laughJointed ~= nil and hasJoint(name)) and d._laughJointed or d._laugh
						if a ~= nil then start(name, d, s, a) s.laughing = true end
					end
				end
			end
		end)
		engine.on("objectRemoved", function(name)
			local s = M.list[name]
			if s == nil then return end
			M.list[name] = nil
			if s.sound ~= nil then _G.pcall(_G.res.stopAudio, s.sound) end
			if s.dying then return end     -- a death stand-in leaving
			if not M.enabled then return end
			playSound("monkey_destroyed")
			if settings ~= nil then settings.marmosetsDestroyed = (_G.tonumber(settings.marmosetsDestroyed) or 0) + 1 end
			-- Rio (altDestroyedAnim = 1): the marmoset is not taken away at once; its joints go, it stops colliding, jumps up (an impulse of -30 times its mass),
			-- is no longer a level goal and plays its death animation as it falls out of the level. The game here has already removed it, so a stand-in
			-- of the same definition does this where it was, and goes when it is below the level or after marmosets.deathTime seconds
			local d = s.def
			if d ~= nil and d.altDestroyedAnim == 1 and d._death ~= nil and s.x ~= nil and not s.dying then
				local ok, n = _G.pcall(createObject, blockTable, d.definition, nil, s.x, s.y)
				local o = ok and n and objects.world[n] or nil
				if o ~= nil then
					o.levelGoal = false
					if s.angle then setRotation(n, s.angle) end
					setCollisionEnabled(n, false)
					applyImpulse(n, 0, -30 * (o.mass or 1), o.x, o.y)
					local ds = { strength0 = d.strength or 1, def = d, dying = true, life = M.deathTime or 4, y0 = s.y }
					M.list[n] = ds
					if d.horFlip and _G.type(setObjectParameter) == "function" then setObjectParameter(n, 8, 1) end
					if d.scale ~= nil and d.scale ~= 1 then setScale(n, d.scale, d.scale) end
					start(n, d, ds, d._death)
				end
			end
		end)
	end
end
