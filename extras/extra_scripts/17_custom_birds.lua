-- Part of extras/extra_scripts.lua (loaded by it, in the order of its list; delete this file or its line there to leave it out).
-- 17. Custom bird abilities (4.8)
-- Six abilities for the Classic birds, each started by a tap while the bird flies (the Ice Bird's by its first hit):
--   ice        the Ice Bird: its first hit freezes what is near it; frozen blocks turn blue and keep only freezeStrength of their strength
--   tele       the Telebird: the bird vanishes and comes back distance units further along its flight, with the same speed
--   shockwave  a ring pushes everything within radius away from the bird, harder the closer it is, and does a little damage
--   saber      a blade spins around the bird for duration seconds, cutting (damage per second) and pushing what it reaches
--   force      a push in front of the bird: everything within range and inside the cone (degrees each side) is thrown forward
--   blaster    shots fired along the flight (spread degrees apart); each one hits the first object on its line
-- Off by default. On: customBirds.enabled = true. Which bird has which ability: customBirds.birds (definition = ability).
-- A bird given an ability here loses Stella's (10_stella_abilities.lua) and its own. Every number is in the table and can be changed from the console
-- (lua customBirds.shockwave.radius = 8).

customBirds = customBirds or {
	enabled = false,
	birds = { RedBird = "saber", SmallBlueBird = "ice", YellowBird = "blaster", BlackBird = "shockwave", BasicBird2 = "tele", RedBigBird = "force" },
	minSpeed = 0.5,      -- the bird must fly at least this fast for a tap to count
	ice = { radius = 4, freezeStrength = 0.25, color = { 0.6, 0.8, 1, 1 } },
	tele = { distance = 8 },
	shockwave = { radius = 6, push = 30, damage = 20 },
	saber = { duration = 0.6, reach = 2.5, damage = 300, push = 8, spin = 1440 },
	force = { range = 10, cone = 35, push = 40 },
	blaster = { shots = 3, spread = 6, range = 30, step = 0.25, damage = 120, push = 15 },
}

do
	local pairs, ipairs, type, math = _G.pairs, _G.ipairs, _G.type, _G.math
	local sqrt, atan2, cos, sin, min, max, abs, pi = math.sqrt, math.atan2, math.cos, math.sin, math.min, math.max, math.abs, math.pi
	local used = {}          -- the birds that have used their ability
	local active = nil       -- the saber while it spins: { bird, left, angle }
	local wasDown = false

	local function size(o) return max(o.width or 0, o.height or 0) * 0.5 + (o.radius or 0) end
	local function kindOf(o) return o ~= nil and customBirds.birds[o.definition or ""] or nil end
	local function hurt(o, amount) if o.strength ~= nil and not o.controllable then o.strength = o.strength - amount end end
	local function push(name, o, vx, vy) if (o.mass or 0) > 0 then applyImpulse(name, vx * o.mass, vy * o.mass, o.x, o.y) end end
	local function direction(o)
		local vx, vy = o.xVel or 0, o.yVel or 0
		local l = sqrt(vx * vx + vy * vy)
		if l < 0.001 then return 1, 0, 0 end
		return vx / l, vy / l, l
	end
	-- every other object within r of (x, y), counting its size, with its distance and the direction from (x, y) to it
	local function near(x, y, r, skip)
		local out = {}
		for name, o in pairs(objects.world) do
			if name ~= skip and o.x ~= nil and not o.controllable then
				local dx, dy = o.x - x, o.y - y
				local d = sqrt(dx * dx + dy * dy)
				if d - size(o) <= r then
					if d < 0.001 then dx, dy = 0, -1 else dx, dy = dx / d, dy / d end
					out[#out + 1] = { name = name, o = o, d = d, dx = dx, dy = dy }
				end
			end
		end
		return out
	end

	local function freeze(bird, o)
		local c = customBirds.ice
		for _, t in ipairs(near(o.x, o.y, c.radius, bird)) do
			if t.o.strength ~= nil and not t.o.frozenByIce then
				t.o.frozenByIce = true
				t.o.strength = t.o.strength * c.freezeStrength
				setObjectColor(t.name, c.color[1], c.color[2], c.color[3], c.color[4], "colorize")
			end
		end
	end

	local abilities = {
		tele = function(bird, o)
			local dx, dy = direction(o)
			local vx, vy = o.xVel, o.yVel
			o.x, o.y = o.x + dx * customBirds.tele.distance, o.y + dy * customBirds.tele.distance
			o.xVel, o.yVel = vx, vy
		end,
		shockwave = function(bird, o)
			local c = customBirds.shockwave
			for _, t in ipairs(near(o.x, o.y, c.radius, bird)) do
				local f = 1 - min(1, t.d / c.radius)
				push(t.name, t.o, t.dx * c.push * f, t.dy * c.push * f)
				hurt(t.o, c.damage * f)
			end
		end,
		saber = function(bird, o)
			active = { bird = bird, left = customBirds.saber.duration, angle = 0 }
		end,
		force = function(bird, o)
			local c = customBirds.force
			local fx, fy = direction(o)
			local limit = cos(c.cone * pi / 180)
			for _, t in ipairs(near(o.x, o.y, c.range, bird)) do
				if t.dx * fx + t.dy * fy >= limit then
					local f = 1 - min(1, t.d / c.range) * 0.5
					push(t.name, t.o, fx * c.push * f, fy * c.push * f)
				end
			end
		end,
		blaster = function(bird, o)
			local c = customBirds.blaster
			local fx, fy = direction(o)
			local a0 = atan2(fy, fx)
			for k = 1, c.shots do
				local a = a0 + (k - (c.shots + 1) / 2) * c.spread * pi / 180
				local ux, uy = cos(a), sin(a)
				local hit = nil
				local s = c.step
				while hit == nil and s <= c.range do
					local px, py = o.x + ux * s, o.y + uy * s
					for name, t in pairs(objects.world) do
						if name ~= bird and t.x ~= nil and not t.controllable and abs(t.x - px) <= max(size(t), 0.2) and abs(t.y - py) <= max(size(t), 0.2) then hit = name break end
					end
					s = s + c.step
				end
				if hit ~= nil then
					local t = objects.world[hit]
					hurt(t, c.damage)
					push(hit, t, ux * c.push, uy * c.push)
				end
			end
		end,
	}

	-- the birds' own abilities (and Stella's) are switched off for the birds given one here
	local function claim()
		local blocks = blockTable ~= nil and blockTable.blocks or nil
		if blocks == nil then return end
		for def, kind in pairs(customBirds.birds) do
			local b = blocks[def]
			if b ~= nil then
				if kind and customBirds.enabled then
					if b.specialty ~= "CUSTOM" then b.customOldSpecialty = b.specialty b.specialty = "CUSTOM" end
					if stellaMod ~= nil and stellaMod.birds ~= nil and stellaMod.birds[def] then b.customOldStella = stellaMod.birds[def] stellaMod.birds[def] = false end
				elseif b.customOldSpecialty ~= nil then
					b.specialty, b.customOldSpecialty = b.customOldSpecialty, nil
					if b.customOldStella ~= nil and stellaMod ~= nil then stellaMod.birds[def], b.customOldStella = b.customOldStella, nil end
				end
			end
		end
	end

	engine.on("levelLoaded", function()
		used, active, wasDown = {}, nil, false
		claim()
	end)

	engine.on("contact", function(a, b)
		if not customBirds.enabled or objects.world == nil then return end
		for _, name in ipairs({ a, b }) do
			local o = objects.world[name]
			if kindOf(o) == "ice" and not used[name] then
				used[name] = true
				freeze(name, o)
			end
		end
	end)

	engine.on("update", function(dt)
		local down = (keyPressed ~= nil and (keyPressed["LBUTTON"] or keyPressed["SPACE"])) or (keyHold ~= nil and (keyHold["LBUTTON"] or keyHold["SPACE"])) or (touchcount ~= nil and touchcount > 0)
		local pressed = down and not wasDown
		wasDown = down and true or false
		if not customBirds.enabled or objects.world == nil or currentGameMode ~= updateGame then return end
		claim()
		if active ~= nil then
			local o = objects.world[active.bird]
			if o == nil then active = nil else
				local c = customBirds.saber
				active.left = active.left - dt
				active.angle = active.angle + c.spin * pi / 180 * dt
				setRotation(active.bird, active.angle)
				for _, t in ipairs(near(o.x, o.y, c.reach, active.bird)) do
					hurt(t.o, c.damage * dt)
					push(t.name, t.o, t.dx * c.push * dt * 10, t.dy * c.push * dt * 10)
				end
				if active.left <= 0 then active = nil end
			end
		end
		if not pressed or flyingBird == nil or flyingBird.name == nil then return end
		local name = flyingBird.name
		local o = objects.world[name]
		local kind = kindOf(o)
		if kind == nil or kind == "ice" or used[name] then return end
		local _, _, speed = direction(o)
		if speed < customBirds.minSpeed then return end
		used[name] = true
		abilities[kind](name, o)
	end)

	-- the saber's blade, a line from the bird's centre that turns with it
	engine.on("drawGame", function()
		if active == nil or objects.world == nil then return end
		local o = objects.world[active.bird]
		if o == nil or drawLine2D == nil then return end
		local function toScreen(x, y)
			if type(physicsToScreenTransform) == "function" then return physicsToScreenTransform(x, y) end
			local camX, camY, ws = getCamera()
			return (x * 20 - camX) * ws, (y * 20 - camY) * ws
		end
		local r = customBirds.saber.reach
		local x1, y1 = toScreen(o.x, o.y)
		local x2, y2 = toScreen(o.x + cos(active.angle) * r, o.y + sin(active.angle) * r)
		drawLine2D(x1, y1, x2, y2, 6, 120, 255, 120, 255)
	end)
end
