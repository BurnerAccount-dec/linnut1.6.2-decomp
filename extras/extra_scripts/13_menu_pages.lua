-- Part of extras/extra_scripts.lua (loaded by it, in the order of its list; delete this file or its line there to leave it out).
-- 13. menu pages (4.6)
-- Menu pages of the Classic 1.6.x menu system made from the template the game's own comments describe (gamelogic.lua, "Possible menu item values"),
-- with every value given its default, plus a few things for mods: a fill meter for any item, tweens of any item value, and opening a page.
--
-- Item values (all optional):
--   updateFunction   the function set as the game mode when the item is chosen (updateGame, updateMenu ...)
--   page             the menu page to go to when the item is chosen
--   action           the action sent to the game when the item is chosen (-1: none)
--   visible          drawn or not (default true)
--   selectable       can be chosen (default true)
--   sprite / text    what is drawn (text is a text id such as "TID_NONE"); textBoxSize: the width the text is cut to (default 200)
--   x, y             position; hanchor ("LEFT", "HCENTER", "RIGHT") and vanchor ("TOP", "VCENTER", "BOTTOM"), default centred
--   font, sound      the font of the item and the sound played when it is chosen
--   itemDrawFunction function(page, item, x, y, drawSprites, drawText) that draws the item instead (menuPages.fillDraw is one)
--   fill, fillDirection, fillEase   for menuPages.fillDraw: 0..100 shown, "right" / "left" / "up" / "down" / "center" / "vertical", an easing name
-- Page values (all optional): titleText, titleFont, titleSprite, backgroundSprite, backgroundOverlaySprite, backgroundDrawFunction, popup (default false),
-- font, state (default "READY": ready for input), sound, name, bgColor = {red, green, blue}.
--
--   local page = menuPages.page({ name = "myPage", titleText = "TID_NONE", items = {
--       { text = "TID_NONE", x = 400, y = 300, updateFunction = updateGame },
--       { sprite = "EAGLE_METER_FILL", x = 400, y = 400, selectable = false, fill = 0, itemDrawFunction = menuPages.fillDraw },
--   } })
--   menuPages.tween(page.items[2], "fill", 100, 1.5, "outCubic")   -- the meter fills in a second and a half
--   menuPages.open(page)

menuPages = {
	itemDefaults = { action = -1, visible = true, selectable = true, textBoxSize = 200, x = 0, y = 0, hanchor = "HCENTER", vanchor = "VCENTER" },
	pageDefaults = { popup = false, state = "READY" },
	tweens = {},
}

do
	local M = menuPages
	local pairs, ipairs, type = _G.pairs, _G.ipairs, _G.type

	-- an item from the template: the values it leaves out get their defaults
	function M.item(def)
		local it = def or {}
		for k, v in pairs(M.itemDefaults) do if it[k] == nil then it[k] = v end end
		return it
	end

	-- a page from the template: its items are made with M.item
	function M.page(def)
		local p = def or {}
		for k, v in pairs(M.pageDefaults) do if p[k] == nil then p[k] = v end end
		p.items = p.items or {}
		for i, it in ipairs(p.items) do p.items[i] = M.item(it) end
		return p
	end

	-- shows the page (the menu runs while it is up)
	function M.open(page, prepare)
		if updateMenu ~= nil then setGameMode(updateMenu) end
		setActiveMenuPage(page, prepare ~= false)
	end

	-- the eagle feather meter of 1.6.2 (eagleFeatherFillDraw) for any item: the item's sprite, of which only item.fill percent is shown
	function M.fillDraw(page, item, x, y, drawSprites, drawText)
		local sprite = item.sprite or "EAGLE_METER_FILL"
		local w, h = _G.res.getSpriteBounds("", sprite)
		local px, py = _G.res.getSpritePivot("", sprite)
		_G.res.clipFill(x - px, y - py, w, h, (item.fill or 0) / 100, item.fillDirection, item.fillEase)
		_G.res.drawSprite(sprite, item.x, item.y)
		_G.res.resetClipRect()
	end

	-- moves t[key] from its value now to `to` in `seconds` along an easing curve (res.easings), then calls done(t) when given
	function M.tween(t, key, to, seconds, ease, done)
		M.tweens[#M.tweens + 1] = { t = t, key = key, from = t[key] or 0, to = to, time = 0, seconds = seconds or 1, ease = ease, done = done }
	end

	engine.on("update", function(dt)
		local i = 1
		while i <= #M.tweens do
			local w = M.tweens[i]
			w.time = w.time + dt
			local k = _G.res.ease(w.ease, w.time / w.seconds)
			w.t[w.key] = w.from + (w.to - w.from) * k
			if w.time >= w.seconds then
				_G.table.remove(M.tweens, i)
				if w.done then w.done(w.t) end
			else
				i = i + 1
			end
		end
	end)
end
