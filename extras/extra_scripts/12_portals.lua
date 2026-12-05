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
-- (4.6) Portals placed in the level editor (the last block of the "extras" palette) or with O while playing are paired by name order (abPortal_1 with
-- abPortal_2, abPortal_3 with abPortal_4 ...). To link them your own way, per level (it is kept when the level is saved, as it goes by names):
--     portals.levels["Level1"] = {
--         abPortal_1 = { target = "abPortal_3", oneWay = true, delay = 0.5, minSpeedOut = 8 },   -- in at 1, out at 3, not back
--         abPortal_3 = { target = "abPortal_1", colour = "orange" },                              -- a way back, drawn orange
--     }
-- Put it in a file of its own loaded with loadScripts in config.lua, or at the end of this one.
-- Or in the level editor: select one portal and its page (top right) sets these with the mouse; they are saved in the user data (portal_links.lua).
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
	levels = {},          -- (4.6) levels[levelName][portalName] = { target =, oneWay =, delay =, minSpeedOut =, colour = } (see pairPlaced)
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
		-- (4.6) each link remembers the object it was made for: a reload (the editor's playtest) makes new objects under the same names
		for _, n in ipairs({ a, b }) do if P.list[n] ~= nil then P.list[n].obj = entry(n) end end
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
		-- (4.6) every mode but the level editor itself: the editor's playtest (Shift+P) does not run under updateGame
		if not P.enabled or objects.world == nil then return end
		if type(isEditing) == "function" and isEditing() then return end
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
				local _, vx, vy = getVelocity(oname)   -- (4.6) getVelocity gives the speed first, then x and y: the speed was taken for x before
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

	-- (4.6) placing portals while playing: portals.key (O) puts a portal at the cursor; the next press puts its partner and links the two.
	-- portals.place(x, y [, angle]) does the same from a script and returns the new portal's name. portals.size = { width, height } in physics units.
	P.key = P.key or "O"
	P.size = P.size or { 0.6, 2.4 }
	local pending = nil
	function P.ensureDef()   -- (4.6) the definition of placed portals (abPortal); also used when a saved level holds them
		if blockTable == nil or blockTable.blocks == nil then return false end
		if P.sheetLoaded == nil then
			P.sheetLoaded = _G.pcall(_G.res.createSpriteSheet, "portals/INGAME_PORTAL_ASSETS_1.sheet.json") and (type(spriteExists) ~= "function" or spriteExists("BLUEPORTAL_1"))
		end
		if blockTable.blocks.abPortal == nil or blockTable.blocks.abPortal.type == nil then   -- (the blocks table can hand out an empty table for a name it lacks)
			local mat
			for _, m in ipairs({ "immovable", "static", "rock", "stone", "wood" }) do if blockTable.materials ~= nil and blockTable.materials[m] ~= nil then mat = m break end end
			-- the game sizes a box by its sprite: Seasons' portal picture when it is there, else the first block picture of the game's own
			local sprite = P.sheetLoaded and "BLUEPORTAL_1" or nil
			if sprite == nil then for _, b in pairs(blockTable.blocks) do if b.type == "box" and b.sprite ~= nil and b.material == "wood" then sprite = b.sprite break end end end
			blockTable.blocks.abPortal = { type = "box", width = P.size[1], height = P.size[2], material = mat, z_order = 20, sprite = sprite }
		end
		return true
	end
	function P.place(x, y, angle)
		if not P.ensureDef() then return nil end
		local ok, name = _G.pcall(createObject, blockTable, "abPortal", nil, x, y)
		if not ok or name == nil or objects.world[name] == nil then return nil end
		if type(setBodyType) == "function" then setBodyType(name, "static") end
		if angle then setRotation(name, angle) end
		if pending ~= nil and objects.world[pending] ~= nil then
			-- (4.6) the partner faces the other way, as the game's own portal pairs do: what goes into one comes out of the other moving on, not
			-- thrown back (portals that face the same way send it back the way it came, as in Seasons)
			if angle == nil then setRotation(name, ((objects.world[pending] or {}).angle or 0) + pi) end
			P.link(pending, name)
			pending = nil
		else
			pending = name
			if P.sheetLoaded then setSprite(name, "BLUEPORTAL_1") end
		end
		return name
	end
	-- (4.6) the level editor: the portal is the last block of the "extras" palette. Portals placed there (or saved in a level) are linked in pairs
	-- by name order: the first with the second, the third with the fourth ... The game makes a new block table when a level loads, so the portal
	-- is put into each new one
	local regTable = nil
	function P.addToPalette()
		if blockTable == nil or blockTable.groups == nil or blockTable.groups.extras == nil or not P.ensureDef() then return end
		regTable = blockTable
		local g, b = blockTable.groups.extras, blockTable.blocks.abPortal
		if b.group ~= "extras" then
			b.group = "extras"
			b.groupIndex = (g.lastIndex or 0) + 1
			g.lastIndex = b.groupIndex
		end
	end
	local function pairPlaced()
		if P.loadLinks then P.loadLinks() end   -- the links saved from the editor's portal page apply in play too
		local free = {}
		for name, e in pairs(objects.world) do
			if type(e) == "table" and e.definition == "abPortal" and P.list[name] == nil and name ~= pending then free[#free + 1] = name end
		end
		-- (4.6) portals.levels[levelName][portalName] = { target =, oneWay =, delay =, minSpeedOut =, colour = "blue" or "orange" }: a level's own links,
		-- by the names the editor gave the portals (abPortal_1, abPortal_2 ...). Portals named there are linked that way; the rest are paired by name order
		local custom = P.levels ~= nil and levelName ~= nil and P.levels[levelName] or nil
		if custom ~= nil then
			local rest = {}
			local targets = {}
			for _, c in pairs(custom) do if c.target ~= nil then targets[c.target] = true end end
			for _, n in ipairs(free) do
				local c = custom[n]
				if c ~= nil and c.target ~= nil and objects.world[c.target] ~= nil then
					if type(setBodyType) == "function" then setBodyType(n, "static") setBodyType(c.target, "static") end
					P.link(n, c.target, { oneWay = c.oneWay, delay = c.delay, minSpeedOut = c.minSpeedOut })
					if P.sheetLoaded then setSprite(n, c.colour == "orange" and "ORANGEPORTAL_1" or "BLUEPORTAL_1") end
				elseif c == nil and not targets[n] then   -- a portal named only as a target is left for its link, not paired with another
					rest[#rest + 1] = n
				end
			end
			free = rest
		end
		if #free < 2 then return end
		_G.table.sort(free)
		for k = 1, #free - 1, 2 do
			for _, n in ipairs({ free[k], free[k + 1] }) do if type(setBodyType) == "function" then setBodyType(n, "static") end end
			local a1, a2 = objects.world[free[k]].angle or 0, objects.world[free[k + 1]].angle or 0
			if _G.math.abs(a1 - a2) < 0.01 then setRotation(free[k + 1], a1 + pi) end   -- placed facing the same way: the second is turned to face the first (see place)
			P.link(free[k], free[k + 1])
			if P.sheetLoaded then setSprite(free[k], "BLUEPORTAL_1") setSprite(free[k + 1], "ORANGEPORTAL_1") end   -- the pair's colours, also after a reload (playtest)
		end
	end
	engine.on("update", function()
		if regTable ~= blockTable then P.addToPalette() end
		-- links whose object was replaced (same name, new object) are dropped, so the new portals are paired, made static and coloured again
		if objects ~= nil and objects.world ~= nil then
			for n, l in pairs(P.list) do if l.obj ~= nil and objects.world[n] ~= l.obj then P.list[n] = nil end end
		end
		if objects ~= nil and objects.world ~= nil then pairPlaced() end
	end)
	engine.on("update", function()
		if keyPressed == nil or not keyPressed[P.key] or currentGameMode ~= updateGame then return end
		if cursor == nil then return end
		local x, y
		if type(screenToPhysicsTransform) == "function" then x, y = screenToPhysicsTransform(cursor.x, cursor.y) else return end
		P.place(x, y)
	end)

	-- (4.6) the portal page of the level editor, as the joint page: select one placed portal and the page shows its link. Click the buttons to choose
	-- where it leads (< and >: the other portals of the level, or "paired by name"), one way or both, the delay, the least exit speed and its colour.
	-- The choices are portals.levels[levelName] (see pairPlaced) and are saved in the user data (portal_links.lua), so they stay with the level.
	local linksFile = "portal_links.lua"
	local function loadLinks()
		if P.linksLoaded then return end
		P.linksLoaded = true
		if type(checkForPersistentFile) == "function" and checkForPersistentFile(linksFile) and type(loadPersistentFileWrapper) == "function" then
			local ok, t = _G.pcall(loadPersistentFileWrapper, linksFile)
			if ok and type(t) == "table" and type(t.abPortalLinks) == "table" then t = t.abPortalLinks end   -- the file's table, or the one it defines
			if ok and type(t) == "table" then for lv, links in pairs(t) do if P.levels[lv] == nil then P.levels[lv] = links end end end
		end
	end
	P.loadLinks = loadLinks
	local function saveLinks()
		abPortalLinks = P.levels   -- a global of the game (savePersistentLuaFile reads the game's globals)
		if type(savePersistentLuaFile) == "function" then _G.pcall(savePersistentLuaFile, linksFile, "abPortalLinks") end
	end
	local page = { buttons = {} }
	local function selectedPortal()
		if type(isEditing) ~= "function" or not isEditing() or selectedObjects == nil or #selectedObjects ~= 1 then return nil end
		local o = selectedObjects[1]
		if o ~= nil and o.definition == "abPortal" and objects.world[o.name] ~= nil then return o.name end
		return nil
	end
	local function others(name)
		local list = {}
		for n, e in pairs(objects.world) do if type(e) == "table" and e.definition == "abPortal" and n ~= name then list[#list + 1] = n end end
		_G.table.sort(list)
		return list
	end
	local function setting(name)
		P.levels[levelName] = P.levels[levelName] or {}
		return P.levels[levelName][name]
	end
	local function change(name, f)
		P.levels[levelName] = P.levels[levelName] or {}
		local c = P.levels[levelName][name] or { delay = P.delay, minSpeedOut = P.minSpeedOut }
		f(c)
		P.levels[levelName][name] = c.target ~= nil and c or nil
		P.list = {}            -- everything is paired again on the next frame, with the new links
		saveLinks()
		levelSaved = false
	end
	local function clickOn(b, x, y) return x >= b[1] and x <= b[3] and y >= b[2] and y <= b[4] end
	-- returns true when the click was the page's (the editor then ignores it)
	function P.editorUpdate(dt)
		loadLinks()
		local name = selectedPortal()
		page.name = name
		if name == nil or keyPressed == nil or not (keyPressed["LBUTTON"] or keyReleased["LBUTTON"] or (keyHold and keyHold["LBUTTON"])) then return false end
		local x, y = cursor.x, cursor.y
		if page.box == nil or not clickOn(page.box, x, y) then return false end
		if keyPressed["LBUTTON"] then
			for id, b in pairs(page.buttons) do
				if clickOn(b, x, y) then
					local list = others(name)
					if id == "prev" or id == "next" then
						change(name, function(c)
							local i = 0
							for k, n in ipairs(list) do if n == c.target then i = k end end
							i = i + (id == "next" and 1 or -1)
							if i > #list then i = 0 elseif i < 0 then i = #list end
							c.target = list[i]
						end)
					elseif id == "oneWay" then change(name, function(c) c.oneWay = not c.oneWay or nil end)
					elseif id == "delayDown" then change(name, function(c) c.delay = _G.math.max(0, (c.delay or P.delay) - 0.1) end)
					elseif id == "delayUp" then change(name, function(c) c.delay = (c.delay or P.delay) + 0.1 end)
					elseif id == "speedDown" then change(name, function(c) c.minSpeedOut = _G.math.max(0, (c.minSpeedOut or P.minSpeedOut) - 1) end)
					elseif id == "speedUp" then change(name, function(c) c.minSpeedOut = (c.minSpeedOut or P.minSpeedOut) + 1 end)
					elseif id == "colour" then change(name, function(c) c.colour = c.colour ~= "orange" and "orange" or "blue" end)
					end
				end
			end
		end
		return true
	end
	function P.editorDraw()
		local name = page.name
		if name == nil then page.box = nil return end
		local w, h = screenWidth, screenHeight
		local pw, rowH = w * 0.3, h * 0.055
		local x1, y1 = w - pw - w * 0.02, h * 0.12
		local rows = 6
		local x2, y2 = x1 + pw, y1 + rowH * (rows + 0.5)
		page.box, page.buttons = { x1, y1, x2, y2 }, {}
		setRenderState(0, 0, 1, 1, 0, 0, 0, 1)
		-- a rounded panel: the border colour a little larger, the panel over it
		local rad = rowH * 0.45
		drawRoundRect(x1 - 2, y1 - 2, x2 + 2, y2 + 2, rad + 2, 0.47, 0.7, 1, 1)
		drawRoundRect(x1, y1, x2, y2, rad, 0.08, 0.1, 0.16, 0.92)
		-- the game's own small font (1.6.2 loads FONT_BASIC from data/fonts/pc_build; fontBasic is the variable of later games)
		if fontBasic ~= nil then _G.res.useFont(fontBasic) else _G.pcall(_G.res.useFont, "FONT_BASIC") end
		local c = setting(name) or {}
		local function row(i, label, value, minus, plus)
			local ry = y1 + rowH * (i - 0.5)
			_G.res.drawString("", label, x1 + w * 0.01, ry, "VCENTER", "LEFT")
			if value ~= nil then _G.res.drawString("", value, x1 + pw * 0.66, ry, "VCENTER", "HCENTER") end
			local bw = rowH * 0.8
			if minus then
				local b = { x1 + pw * 0.43, ry - bw / 2, x1 + pw * 0.43 + bw, ry + bw / 2 }
				page.buttons[minus] = b
				drawRoundRect(b[1], b[2], b[3], b[4], bw * 0.25, 0.25, 0.3, 0.45, 1)
				_G.res.drawString("", "<", (b[1] + b[3]) / 2, ry, "VCENTER", "HCENTER")
			end
			if plus then
				local b = { x2 - w * 0.01 - bw, ry - bw / 2, x2 - w * 0.01, ry + bw / 2 }
				page.buttons[plus] = b
				drawRoundRect(b[1], b[2], b[3], b[4], bw * 0.25, 0.25, 0.3, 0.45, 1)
				_G.res.drawString("", ">", (b[1] + b[3]) / 2, ry, "VCENTER", "HCENTER")
			end
		end
		row(1, "Portal " .. name)
		row(2, "Exit", c.target and ("no. " .. (c.target:match("_(%d+)$") or c.target)) or "auto", "prev", "next")   -- short, to fit between the arrows
		row(3, "One way", c.oneWay and "yes" or "no", nil, "oneWay")
		row(4, "Delay", _G.string.format("%.1f", c.delay or P.delay), "delayDown", "delayUp")
		row(5, "Min speed", _G.string.format("%d", c.minSpeedOut or P.minSpeedOut), "speedDown", "speedUp")
		row(6, "Colour", c.colour or "blue", nil, "colour")
	end
	editorPages = editorPages or {}   -- read by the engine's editor (editor_classic.lua): update first, draw on top
	_G.table.insert(editorPages, { update = P.editorUpdate, draw = P.editorDraw })

	engine.on("levelLoaded", function() transfers = {}; exited = {}; pending = nil; P.scan() end)
	engine.on("objectRemoved", function(name) transfers[name] = nil; exited[name] = nil; P.list[name] = nil end)
end
