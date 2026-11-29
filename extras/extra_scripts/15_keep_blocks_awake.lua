-- Part of extras/extra_scripts.lua (loaded by it, in the order of its list; delete this file or its line there to leave it out).
-- 15. blocks that stay asleep (4.6)
-- The retail games let Box2D put a body to sleep once it has been still for a moment, and a sleeping body only wakes when something touches it.
-- When what a sleeping block rests on is destroyed (popped by the game, not knocked away) the block can stay asleep and hang in the air until
-- something else hits it. The engine keeps this, as every retail exe has it; this file is the fix for those who want it.
--
--   keepBlocksAwake.enabled = true     on (default false: the blocks sleep as in the retail game)
--   keepBlocksAwake.radius = 3         when an object is removed, every object whose centre is this close (physics units) is woken; 0: every object in the level
--   keepBlocksAwake.never = false      true: no body sleeps at all (costs more time with many blocks)

keepBlocksAwake = keepBlocksAwake or { enabled = false, radius = 3, never = false }

do
	local last = {}
	local function wake(x, y)
		local k = keepBlocksAwake
		if objects == nil or objects.world == nil or _G.type(setSleeping) ~= "function" then return end
		local r2 = (k.radius or 0) * (k.radius or 0)
		for name, t in _G.pairs(objects.world) do
			if (t.mass or 0) > 0 and t.x ~= nil then
				local dx, dy = t.x - (x or t.x), t.y - (y or t.y)
				if r2 <= 0 or x == nil or dx * dx + dy * dy <= r2 then setSleeping(name, false) end
			end
		end
	end
	keepBlocksAwake.wake = wake
	if engine ~= nil and engine.on ~= nil then
		engine.on("levelLoaded", function() last = {} end)
		engine.on("update", function()
			local k = keepBlocksAwake
			if not k.enabled or objects == nil or objects.world == nil then return end
			if k.never then wake() return end
			for name, t in _G.pairs(objects.world) do last[name] = last[name] or {} last[name].x, last[name].y = t.x, t.y end
		end)
		engine.on("objectRemoved", function(name)
			local k = keepBlocksAwake
			local p = last[name]
			last[name] = nil
			if k.enabled and p ~= nil then wake(p.x, p.y) end
		end)
	end
end
