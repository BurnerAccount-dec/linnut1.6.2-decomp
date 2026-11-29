-- Part of extras/extra_scripts.lua (loaded by it, in the order of its list; delete this file or its line there to leave it out).
-- 14. the Facebook boomerang (4.6)
-- Angry Birds 4.0.0's gamelogic.lua has a second way for the boomerang bird to fly back, read from the bird's definition as facebookBoomerangMode,
-- which no definition in the game sets. With it the tap sets boomerangTargetXVel to -1.5 times the bird's sideways speed, and every frame after that
-- the sideways speed moves towards it by 100 a second (setVelocity) until it gets there: a sharp turn back at a steady speed, instead of the forces
-- (boomerangHorizontalForce / boomerangVerticalForce, held between -boomerangMaxHorizontalSpeed and boomerangMaxHorizontalSpeed) of the normal throw.
-- The game has to be 4.0.0 (or any game whose gamelogic.lua reads the value); in the other games this file does nothing.
-- To load it in 4.0.0, which has no extra_scripts.lua: loadScripts = { "C:/the/folder/extra_scripts/14_facebook_boomerang.lua" } in config.lua.
--
--   facebookBoomerang.enabled = true        on (default false: the game flies the boomerang as it always did)
--   facebookBoomerang.definitions           the definitions it is set on; nil: every definition whose specialty is "BOOMERANG"

facebookBoomerang = facebookBoomerang or { enabled = false, definitions = nil }

do
	local function apply()
		local blocks = blockTable ~= nil and blockTable.blocks or nil
		if blocks == nil then return end
		local fb = facebookBoomerang
		for name, def in _G.pairs(blocks) do
			if _G.type(def) == "table" then
				local chosen
				if fb.definitions ~= nil then
					chosen = false
					for _, n in _G.ipairs(fb.definitions) do if n == name then chosen = true end end
				else
					chosen = def.specialty == "BOOMERANG"
				end
				if chosen then def.facebookBoomerangMode = fb.enabled and true or nil end
			end
		end
	end
	facebookBoomerang.apply = apply
	if engine ~= nil and engine.on ~= nil then
		engine.on("levelLoaded", apply)
	end
	apply()
end
