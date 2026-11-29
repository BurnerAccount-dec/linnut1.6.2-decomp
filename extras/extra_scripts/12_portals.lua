-- Part of extras/extra_scripts.lua (loaded by it, in the order of its list; delete this file or its line there to leave it out).
-- 12. portals (4.6)
-- The portals of Angry Birds Seasons 4.1.0, written in Lua so they can be changed. The engine does the same for Seasons 4.x on its own (natively); this file
-- gives every other game (Classic 1.6.2 / 1.6.3.1, 2.x, 3.x ...) the same portals, following the exe's maths step by step.
--
-- Make a pair of portals (any two blocks, they stop colliding with anything) and link them:
--     portals.link("PortalA", "PortalB")                          -- both ways; PortalA's name is the object's name in objects.world
--     portals.link("PortalA", "PortalB", { delay = 0.2, minSpeedOut = 5, oneWay = false })
-- or give a block the table in its definition / entry:   objects.world.PortalA.portal = { target = "PortalB", delay = 0.2, minSpeedOut = 5 }   then portals.scan()
-- portals.unlink(name) removes a portal. portals.enabled = false switches them off.
--
-- A portal's front is the side its angle points to, plus a half turn (the exe's "entry angle"). An object that touches a portal and moves into it is taken
-- through once it has passed the portal's hole point (0.3 of its width in front of the centre): it comes out of the partner at the same distance and angle
-- (mirrored when the two portals face each other), its speed turned the same way (the entry axis mirrored when they face each other, the heading turned when
-- they face the same way) and raised to minSpeedOut. It stays hidden and out of the simulation for `delay` seconds first. The functions of the game
-- birdTravellingThroughPortal(name), objectExitingThroughPortal(name) and objectTeleportationAborted(name) are called when they exist.
-- "Touching" is the distance between the two centres against their sizes (a circle's radius, half a box's longer side); it is not the exact outline.

portals = {
	enabled = true,
	delay = 0.2,          -- seconds hidden at the exit (the material's portalDelay)
	minSpeedOut = 5,      -- the least speed at the exit (the material's portalMinSpeedOut)
	list = {},            -- name = { target =, delay =, minSpeedOut = }
}

do
	local P = portals
	local pairs, ipairs, type, cos, sin, atan2, acos, sqrt, pi, min, max = _G.pairs, _G.ipairs, _G.type, _G.math.cos, _G.math.sin, _G.math.atan2, _G.math.acos, _G.math.sqrt, _G.math.pi, _G.math.min, _G.math.max
	local transfers = {}          -- traveller = { portal, target, hole, exit, velocity, waiting, timer }
	local exited = {}             -- traveller = the portal it came out of, until it has left it

	local function entry(name) return objects.world ~= nil and objects.world[name] or nil end
	local function size(e) return max(e.width or 0, e.height or 0) * 0.5 + (e.radius or 0) end
	local function call(fn, name) if type(_G[fn]) == "function" then _G.pcall(_G[fn], name) end end
	local function acosc(c) return acos(max(-1, min(1, c))) end

	function P.link(a, b, options)
		options = options or {}
		P.list[a] = { target = b, delay = options.delay or P.delay, minSpeedOut = options.minSpeedOut or P.minSpeedOut }
		if not options.oneWay then P.list[b] = { target = a, delay = options.delay or P.delay, minSpeedOut = options.minSpeedOut or P.minSpeedOut } end
		for _, n in ipairs({ a, b }) do local e = entry(n); if e then e.collisionEnabled = false end end
		-- (4.6) Seasons 4.1.0's portal pictures when the game has them: data/portals/INGAME_PORTAL_ASSETS_1.sheet.json and .pvr (from Seasons 4.1.0's
		-- data/images/common_ios); the first portal is blue, the second orange. options.sprites = false (or portals.sprites = false) keeps the blocks' own pictures
		if options.sprites ~= false and P.sprites ~= false then
			if P.sheetLoaded == nil then
				P.sheetLoaded = _G.pcall(_G.res.createSpriteSheet, "portals/INGAME_PORTAL_ASSETS_1.sheet.json") and (type(spriteExists) ~= "function" or spriteExists("BLUEPORTAL_1"))
			end
			if P.sheetLoaded then
				if entry(a) then setSprite(a, "BLUEPORTAL_1") end
				if entry(b) then setSprite(b, "ORANGEPORTAL_1") end
			end
		end
	end

	function P.unlink(name) P.list[name] = nil end

	function P.scan()
		if objects.world == nil then return end
		for name, e in pairs(objects.world) do
			if type(e) == "table" and type(e.portal) == "table" and e.portal.target and P.list[name] == nil then
				P.list[name] = { target = e.portal.target, delay = e.portal.delay or P.delay, minSpeedOut = e.portal.minSpeedOut or P.minSpeedOut }
				e.collisionEnabled = false
			end
		end
	end

	-- 0x43d110: the velocity the traveller leaves with
	local function exitVelocity(t, vx, vy)
		local speed = sqrt(vx * vx + vy * vy)
		local delta = acosc(sin(t.targetAngle) * sin(t.entryAngle) + cos(t.targetAngle) * cos(t.entryAngle))
		local ex, ey
		if delta > pi / 2 then
			local a = atan2(vy, vx) + pi - (t.entryAngle - t.targetAngle)
			ex, ey = cos(a) * speed, sin(a) * speed
		else
			local cE, sE = cos(t.entryAngle), sin(t.entryAngle)
			local d2 = (vx * cE + vy * sE) * 2
			local rx, ry = vx - d2 * cE, vy - d2 * sE
			local rho = delta
			if t.entryAngle <= t.targetAngle or (t.entryAngle - t.targetAngle) >= pi then rho = -delta end
			ex, ey = cos(rho) * rx + sin(rho) * ry, cos(rho) * ry - sin(rho) * rx
		end
		if t.minSpeedOut > speed and speed > 0 then local k = t.minSpeedOut / speed; ex, ey = ex * k, ey * k end
		return ex, ey
	end

	-- 0x42f7f5: an object touches a portal
	local function begin(portalName, p, o)
		local pe, te = entry(portalName), entry(p.target)
		if pe == nil or te == nil then return end
		local t = { portal = portalName, target = p.target, delay = p.delay, minSpeedOut = p.minSpeedOut }
		t.entryAngle = (pe.angle or 0) + pi
		t.targetAngle = (te.angle or 0) + pi
		t.cosE, t.sinE = cos(t.entryAngle), sin(t.entryAngle)
		local hole = (pe.width or 0) * 0.3
		t.holeX, t.holeY = pe.x + hole * t.cosE, pe.y + hole * t.sinE
		local dx, dy = o.x - pe.x, o.y - pe.y
		local len = sqrt(dx * dx + dy * dy)
		local delta = acosc(sin(t.targetAngle) * t.sinE + cos(t.targetAngle) * t.cosE)
		t.exitX, t.exitY = te.x, te.y
		if len > 0 then
			local phi = atan2(dx * t.sinE - dy * t.cosE, dx * t.cosE + dy * t.sinE)
			if delta > pi / 2 then phi = -phi end
			t.exitX, t.exitY = t.exitX + len * cos(t.targetAngle - phi), t.exitY + len * sin(t.targetAngle - phi)
		end
		t.exitAngle = o.angle or 0
		t.recompute = true
		return t
	end

	local function finish(name, t)
		setActive(name, true)
		setVisible(name, true)
		call("objectExitingThroughPortal", name)
		transfers[name] = nil
	end

	engine.on("update", function(dt)
		if not P.enabled or objects.world == nil or currentGameMode ~= updateGame then return end
		-- objects that touch a portal
		for pname, p in pairs(P.list) do
			local pe = entry(pname)
			if pe ~= nil then
				local pr = size(pe)
				for oname, o in pairs(objects.world) do
					if type(o) == "table" and oname ~= pname and P.list[oname] == nil and o.x ~= nil and o.static ~= true then
						local dx, dy = o.x - pe.x, o.y - pe.y
						local touching = sqrt(dx * dx + dy * dy) <= pr + size(o)
						if not touching and exited[oname] == pname then exited[oname] = nil end
						if touching and transfers[oname] == nil and exited[oname] ~= pname then
							local t = begin(pname, p, o)
							if t then
								transfers[oname] = t
								if string.find(oname, "BIRD") then call("birdTravellingThroughPortal", oname) end
							end
						elseif not touching and transfers[oname] ~= nil and transfers[oname].portal == pname and not transfers[oname].waiting then
							transfers[oname] = nil                                  -- 0x430000: left before it had crossed
							call("objectTeleportationAborted", oname)
						end
					end
				end
			end
		end
		-- 0x43de40: the transfers
		for oname, t in pairs(transfers) do
			local o = entry(oname)
			if o == nil then
				transfers[oname] = nil
			elseif t.waiting then
				t.timer = t.timer - dt
				if t.timer <= 0 then finish(oname, t) end
			else
				local vx, vy = getVelocity(oname)
				vx, vy = vx or 0, vy or 0
				local speed = sqrt(vx * vx + vy * vy)
				local go = false
				if speed > 0 and acosc((t.cosE * vx + t.sinE * vy) / speed) > pi / 2 then
					if t.recompute then t.exitVX, t.exitVY = exitVelocity(t, vx, vy); t.recompute = false end
					local dx, dy = o.x - t.holeX, o.y - t.holeY
					local len = sqrt(dx * dx + dy * dy)
					if len > 0 and not (acosc((t.cosE * dx + t.sinE * dy) / len) < pi / 2) then go = true end
				else
					t.recompute = true
				end
				if go then
					setPosition(oname, t.exitX, t.exitY)
					setRotation(oname, t.exitAngle)
					setVelocity(oname, t.exitVX, t.exitVY)
					exited[oname] = t.target
					if t.delay > 0 then
						setActive(oname, false)
						setVisible(oname, false)
						t.waiting, t.timer = true, t.delay
					else
						finish(oname, t)
					end
				end
			end
		end
	end)

	engine.on("levelLoaded", function() transfers = {}; exited = {}; P.scan() end)
	engine.on("objectRemoved", function(name) transfers[name] = nil; exited[name] = nil; P.list[name] = nil end)
end
