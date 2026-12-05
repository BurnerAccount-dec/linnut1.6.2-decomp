-- updateEditor of Angry Birds 1.6.2 (data/scripts/gamelogic.lua). Angry Birds 1.6.3.1 ships the same editor with this one function emptied,
-- so the engine runs this copy when a game's own updateEditor is only a stub (script_host.cpp, EnsureClassicEditor).
-- Everything it calls (cursor, selectedObjects, createObject, saveLevel ...) is defined by the game's own scripts.
-- (4.6) joints stack: a new joint between two objects that already have one gets the next free name (a .. b, then a .. b .. "_2", "_3" ...) instead of replacing it
local function freeJointName(base)
	if objects == nil or objects.joints == nil or objects.joints[base] == nil then return base end
	local n = 2
	while objects.joints[base .. "_" .. n] ~= nil do n = n + 1 end
	return base .. "_" .. n
end
-- (4.6) a level's own editor zoom limits (editorZoom in the level file) come with it when it loads
if engine ~= nil and engine.on ~= nil then
	engine.on("levelLoaded", function()
		if objects ~= nil and _G.type(loadedObjects) == "table" then objects.editorZoom = loadedObjects.editorZoom end
	end)
end

function updateEditor(dt, time)
	-- an empty slot of the editor's level list has no file: the game's loadLevelInternal then returns early and never clears this flag, so the next level you pick would never load
	if loadingPageDrawn then loadingPageDrawn = false end
-- editor can be preprocessed out by defining "STRIP_EDITOR"
--#ifndef STRIP_EDITOR

	-- the joint page of the Seasons / 1.6.x editors (menus/editorjointPage.lua), when the game ships it: J and F1 to F5 open it with a new joint
	if EditorJointPage and not editorJointPage then
		if editor == nil then editor = { drawOneLayer = false, currentLayer = 0 } end   -- the window reads it while it is made
		editorJointPage = EditorJointPage:new()
		editorJointPage:onEntry()
	end
	if editorJointPage and editor == nil then
		editor = { drawOneLayer = false, currentLayer = 0 }
	end

	-- (4.6) typed joint values: with the joint window open, Return starts typing a value for the first field it shows (Speed, MaxTorque, Lower,
	-- Upper, Frequency, Damping, the timer, the anchors); Up / Down pick another field, Return sets it, Escape leaves it as it was
	local jointValueFields = { {"motorSpeed", "motorSpeed", "Speed: "}, {"maxTorque", "maxTorque", "MaxTorque: "}, {"lowerLimit", "lowerLimit", "Lower: "},
		{"upperLimit", "upperLimit", "Upper: "}, {"frequency", "frequency", "Frequency: "}, {"damping", "dampingRatio", "Damping: "},
		{"destroyTimer", "destroyTimer", "Annihilation(!) timer: "}, {"anchorX1", "x1", "x: "}, {"anchorY1", "y1", "y: "}, {"anchorX2", "x2", "x: "}, {"anchorY2", "y2", "y: "} }
	if editorJointPage then
		local j = editorJointPage.selectedJoint or editor.newJoint
		local fields = {}
		if j ~= nil then
			for _, f in _G.ipairs(jointValueFields) do
				if editorJointPage.items[f[1]] ~= nil and editorJointPage.items[f[1]].visible then fields[#fields + 1] = f end
			end
		end
		-- leaving a field gives it back its own text (with the value typed, when Return set one)
		if typedJoint ~= nil and typedJoint.field ~= nil and (typedJoint.joint ~= j or #fields == 0 or keyPressed["UP"] or keyPressed["DOWN"] or keyPressed["RETURN"] or keyPressed["ESCAPE"]) then
			local item, f = editorJointPage.items[typedJoint.field[1]], typedJoint.field
			local n = keyPressed["RETURN"] and _G.tonumber(textInputFields["jointValue"]) or nil
			if n ~= nil and typedJoint.joint == j then
				j[f[2]] = n
				if j == editorJointPage.selectedJoint and j.name ~= nil and f[2] ~= "destroyTimer" and f[2]:sub(1, 1) ~= "x" and f[2]:sub(1, 1) ~= "y" then
					setJointParameters({ name = j.name, [f[2]] = n })
				end
				levelSaved = false
				if item ~= nil then item.text = f[3] .. n end
			elseif item ~= nil then
				item.text = typedJoint.oldText
			end
			textInputFields["jointValue"] = ""
			typedJoint.field = nil
			if typedJoint.joint ~= j or #fields == 0 or keyPressed["RETURN"] or keyPressed["ESCAPE"] then
				removeTextInputField("jointValue")
				typedJoint = nil
				jointValueEscape = keyPressed["ESCAPE"]     -- the Escape that ends typing does not close the window when it is let go
				keyPressed["RETURN"], keyPressed["ESCAPE"] = nil, nil
			end
		end
		if jointValueEscape and keyReleased["ESCAPE"] then keyReleased["ESCAPE"] = nil jointValueEscape = nil end
		if typedJoint == nil and j ~= nil and #fields > 0 and keyPressed["RETURN"] then
			typedJoint = { joint = j, at = 1 }
			createTextInputField("jointValue")
			textInputFields["jointValue"] = ""
			activateTextInputField("jointValue")
			keyPressed["RETURN"] = nil
		end
		if typedJoint ~= nil then
			if keyPressed["DOWN"] then typedJoint.at = typedJoint.at % #fields + 1 end
			if keyPressed["UP"] then typedJoint.at = (typedJoint.at - 2) % #fields + 1 end
			if typedJoint.at > #fields then typedJoint.at = 1 end
			if typedJoint.field == nil then
				typedJoint.field = fields[typedJoint.at]
				typedJoint.oldText = editorJointPage.items[typedJoint.field[1]].text
			end
			-- the keys typed go to the field only: the editor's own keys (the numbers, Delete, Escape...) are not used meanwhile
			for k, _ in _G.pairs(keyPressed) do if k ~= "LBUTTON" and k ~= "RBUTTON" then keyPressed[k] = nil end end
			for k, _ in _G.pairs(keyReleased) do if k ~= "LBUTTON" and k ~= "RBUTTON" then keyReleased[k] = nil end end
		end
	end

	-- (4.6) the editor's zoom limits, kept in the level (objects.editorZoom = { min = ..., max = ... }, saved with it): Page Up makes the zoom you see the
	-- closest the editor zooms in, Page Down the farthest it zooms out; Shift + Page Up / Page Down takes that limit off again.
	-- Without them tuning["editor.zoomMin"] / ["editor.zoomMax"] are used; the editor never zooms out past 0.05 (below 0 the level turned inside out)
	if objects ~= nil and (keyPressed["PAGEUP"] or keyPressed["PAGEDOWN"]) then
		objects.editorZoom = objects.editorZoom or {}
		local key = keyPressed["PAGEUP"] and "max" or "min"
		if keyHold["SHIFT"] then objects.editorZoom[key] = nil else objects.editorZoom[key] = worldScale end
		if objects.editorZoom.min ~= nil and objects.editorZoom.max ~= nil and objects.editorZoom.min > objects.editorZoom.max then
			objects.editorZoom.min, objects.editorZoom.max = objects.editorZoom.max, objects.editorZoom.min
		end
		-- (with both off it stays an empty table: nothing is written, and the limits the file had are not written back either)
		levelSaved = false
	end
	if oldZoomLevel ~= zoomLevel then
		worldScale = worldScale + zoomLevel - oldZoomLevel
		local lz = objects ~= nil and _G.type(objects.editorZoom) == "table" and objects.editorZoom or {}
		local zmin = _G.tonumber(lz.min) or (tuning and _G.tonumber(tuning["editor.zoomMin"])) or 0.05
		local zmax = _G.tonumber(lz.max) or (tuning and _G.tonumber(tuning["editor.zoomMax"])) or nil
		if zmin < 0.05 then zmin = 0.05 end
		if worldScale < zmin then worldScale = zmin end
		if zmax ~= nil and worldScale > zmax then worldScale = zmax end
		setWorldScale(worldScale)
		oldZoomLevel = zoomLevel
	end

	updateScale()
	cursorPhysics.x, cursorPhysics.y = screenToPhysicsTransform(cursor.x, cursor.y)
	cursorWorld.x, cursorWorld.y = screenToWorldTransform(cursor.x, cursor.y)

	-- (4.6) pages of extra scripts (the portal page of 12_portals.lua): a click a page takes is not seen by the rest of the editor
	if editorPages then
		for _, p in _G.ipairs(editorPages) do
			if p.update and p.update(dt) then keyPressed["LBUTTON"], keyReleased["LBUTTON"] = nil, nil if keyHold then keyHold["LBUTTON"] = nil end end
		end
	end

	--print("cp.x_ " .. cursorPhysics.x .. " - cp.y: " .. cursorPhysics.y .. "\n")
	--print("cw.x_ " .. cursorWorld.x .. " - cw.y: " .. cursorWorld.y .. "\n")

	-- Handle input
	-- Escape is taken on release: the menu page the editor hands over to reads the release of the same key as "back" and would go on to the title screen
	-- Escape with the joint window open only closes the window (the game's own editor does the same); a second Escape leaves the editor
	local jointPageOpen = editorJointPage and (editor.newJoint ~= nil or editorJointPage.selectedJoint ~= nil)
	if keyReleased["ESCAPE"] and jointPageOpen then
		editorJointPage.disableSelectedJoint = true
		keyReleased["ESCAPE"] = nil
	end
	-- with the joint page F1 is the distance joint of two selected objects, Escape is the only way out
	if keyReleased["ESCAPE"] or (keyPressed["F1"] and not (editorJointPage and selectedObjects ~= nil and #selectedObjects == 2)) then
		setGameMode(updateMenu)
		setPhysicsEnabled(false)
		physicsEnabled = false
		setActiveMenuPage(levelSelectionEdit[currentThemeNumber])
		if editorJointPage then
			editorJointPage:onExit()
			editorJointPage = nil
			return
		end
	end

	if keyHold["CONTROL"] and keyPressed["S"] then
		checkDirectories()
		saveLevel(levelFolder .. levelName)
		saveLevel(levelFolder .. "temp/" .. levelName .. ".temp")
		levelSaved = true
	end

	if not keyHold["CONTROL"] and keyHold["SHIFT"] and keyPressed["C"] then
		if objects.castleCameraData == nil then
			objects.castleCameraData = {}
		end
		
		objects.castleCameraData.version = "0.02"
		objects.castleCameraData[deviceModel] = { px = screen.x,
												  py = screen.y,
												  sx = worldScale,
												  sy = worldScale,
												  screenWidth = screenWidth,
												  screenHeight = screenHeight }
		levelSaved = false
	end

	if not keyHold["CONTROL"] and keyHold["SHIFT"] and keyPressed["B"] then
		if objects.birdCameraData == nil then
			objects.birdCameraData = {}
		end
		
		objects.birdCameraData.version = "0.02"
		objects.birdCameraData[deviceModel] = { px = screen.x,
												py = screen.y,
												sx = worldScale,
												sy = worldScale,
												screenWidth = screenWidth,
												screenHeight = screenHeight }
		levelSaved = false
	end
	
	--debug camera
	
	if keyHold["CONTROL"] and keyHold["SHIFT"] and keyPressed["SPACE"] then 
		 
		if g_debugCameras == nil then
			g_debugCameras = true
		else 
			g_debugCameras = not g_debugCameras	
			g_cameraToDraw	= nil
		end								
		
	end
	
	-- the cameras list belongs to the games that define it (g_camerasList); where it is missing the click does nothing instead of stopping the script
	if g_debugCameras and g_camerasList ~= nil and keyPressed["LBUTTON"] then								
		for i = 1, #g_camerasList, 1 do
			local t_initialX = 20
			local t_initialY = 150
			
			local t_offsetY = 50
			
			if checkTextBounds("TEXTS_BASIC", g_camerasList[i], "LEFT", "BOTTOM", t_initialX, t_initialY + (t_offsetY * (i-1)), cursor.x, cursor.y) then
				g_cameraToDraw = g_camerasList[i]
				break
			end
		end
	end

	if keyHold["SHIFT"] and keyPressed["P"] then
		setEditing(false)
		setPhysicsEnabled(false)
		local name = "temp/" .. levelName .. ".temp.playtest"
		checkDirectories()
		saveLevel(levelFolder .. name)
		loadLevelInternal(levelFolder .. name)
		startedFromEditor = true
		setGameMode(updateGame)
		levelSelectionPageNumber = currentThemeNumber
		currentThemeNumber = currentThemeIndex
	end

	if keyPressed["TAB"] then
		physicsEnabled = not physicsEnabled
		if physicsEnabled then
			checkDirectories()
			saveLevel(levelFolder .. "temp/" .. levelName .. ".temp")
		else
			loadLevelInternal(levelFolder .. "temp/" .. levelName .. ".temp")
		end
		setPhysicsEnabled(physicsEnabled)
	end

	if keyPressed["MBUTTON"] then
		if keyPressed["SHIFT"] then
			setWorldScale(1)
			worldScale = 1
		else
			setWorldScale(1)
			worldScale = 1
			screen.x = 0
			screen.y = 0
		end
	end

	-- world gravity (v3.1): Shift+G raises it by 1, Ctrl+G lowers it by 1 (Shift+Ctrl+G sets it back to 20), as the editor of Seasons 2.4.1 does; the value is saved in the level as worldGravity
	if keyPressed["G"] and (keyHold["SHIFT"] or keyHold["CONTROL"]) then
		if objects.worldGravity == nil then
			local _, gy = getWorldGravity()
			objects.worldGravity = gy or 20
		end
		if keyHold["SHIFT"] and keyHold["CONTROL"] then
			objects.worldGravity = 20
		elseif keyHold["SHIFT"] then
			objects.worldGravity = objects.worldGravity + 1
		else
			objects.worldGravity = objects.worldGravity - 1
		end
		setWorldGravity(0, objects.worldGravity)
		levelSaved = false
		print("world gravity: " .. objects.worldGravity .. "\n")
	end

	-- set active theme
	if keyHold["SHIFT"] and keyPressed[blockTable.themes.settings.keyCode] then
		currentThemeIndex = currentThemeIndex + 1
		if currentThemeIndex > blockTable.themes.settings.themeAmount then
			currentThemeIndex = 1
		end

		for k0, v0 in _G.pairs(blockTable.themes) do
			if v0.index ~= nil and v0.index == currentThemeIndex then
				currentTheme = k0
				setTheme(currentTheme)
				-- replace all blocks that are theme dependent
				for k1, v1 in _G.pairs(objects.world) do
					v1def = blockTable.blocks[v1.definition]
					if v1def.theme ~= nil and v1def.theme ~= currentTheme then
						-- go through all block definitions to find the correct block to replace this one
						for k2, v2 in _G.pairs(blockTable.blocks) do
							-- if this block definition's group is the same as the one on the current block and the group indexes match then check the theme
							if v2.group == v1def.group and v2.groupIndex == v1def.groupIndex then
								-- does the theme match to the current theme requirements
								if v2.theme == nil or v2.theme == currentTheme then
									-- we found a replacement, update values accordingly
									v1.definition = k2
									v1.sprite = v2.sprite
									v1.damageSprite = v1.sprite
									setSprite(k1, v1.sprite)
									levelSaved = false
								end
							end
						end
					end
				end

				-- update the cursor object
				if objectToAdd ~= nil then
					updateCursorObjectAccordingToTheme()
				end
				-- replace level defines
				objects.theme = currentTheme

			end
		end
	end

	birdSelected = false
	if selectedObjects[1] ~= nil then
		if selectedObjects[1].controllable then
			birdSelected = true
			for i = 1, #numberKeys do
				if keyPressed[numberKeys[i]] then
					selectedObjects[1].startNumber = i
				end
			end
		end
	end


	-- create blocks from the blocks.lua definitions
	if keyHold["CONTROL"] == false and keyHold["SHIFT"] == false and birdSelected == false then
		for k, v in _G.pairs(blockTable.groups) do
			local groupDataUpdate = false
			if keyPressed[v.keyUp] then
				-- update group information
				if currentGroup == k then
					currentGroupIndex = currentGroupIndex + 1
				else
					currentGroup = k
				end
				groupDataUpdate = true
			end
			if keyPressed[v.keyDown] then
				-- update group information
				if currentGroup == k then
					currentGroupIndex = currentGroupIndex - 1
				else
					currentGroup = k
				end
				groupDataUpdate = true
			end
			-- find the next object to add based on group information
			if groupDataUpdate then
				if currentGroupIndex > blockTable.groups[currentGroup].lastIndex then
					currentGroupIndex = blockTable.groups[currentGroup].firstIndex
				end
				if currentGroupIndex < blockTable.groups[currentGroup].firstIndex then
					currentGroupIndex = blockTable.groups[currentGroup].lastIndex
				end

				--print("Searching for group " .. currentGroup .. " " .. currentGroupIndex .. "\n")
				updateCursorObjectAccordingToTheme()
			end
		end
	end

	if keyPressed["RBUTTON"] then
		if copiedObjects ~= nil then
			copiedObjects = nil
		end
		
		if objectToAdd ~= nil then
			objectToAdd = nil
		else
			if not keyHold["SHIFT"] and not keyHold["ALT"] then
				selectedObjects = { }
			end
			selectedObjectPos.x = 0
			selectedObjectPos.y = 0

			draggingStartPosWorld.x = cursorWorld.x
			draggingStartPosWorld.y = cursorWorld.y

			--find object that was clicked
			for k, v in _G.pairs(objects.world) do
				object = v
				if object.type == "polygon" then
					x = object.x
					y = object.y
					--print(object.name .. " ")
					if checkPolygonObjectBounds(x, y, object.width, object.height, object.angle, getObjectDefinition(k).vertices, cursorPhysics.x, cursorPhysics.y) then
						addObjectToSelection(object, true)
					end
				end
				if object.type == "box" then
					x = object.x
					y = object.y
					--print(object.name .. " ")
					if checkObjectBounds(x, y, object.width, object.height, object.angle, cursorPhysics.x, cursorPhysics.y) then
						addObjectToSelection(object, true)
					end
				end
				if object.type == "circle" then
					if distance(object.x, object.y, cursorPhysics.x, cursorPhysics.y) < object.radius then
						addObjectToSelection(object, true)
					end
				end
			end
		end
	end

	if keyHold["RBUTTON"] then
		selectionRectActive = true
	end

	-- this is here so that the dragging position is not set on this frame if LBUTTON is released
	if keyReleased["RBUTTON"] then
		if objectToAdd ~= nil and selectedObjects == nil or #selectedObjects < 1 then
			selectedObjects = getObjectsInsideRect(draggingStartPosWorld.x, draggingStartPosWorld.y, cursorWorld.x, cursorWorld.y)
		else
			if keyHold["SHIFT"] then
				local tempObjects = getObjectsInsideRect(draggingStartPosWorld.x, draggingStartPosWorld.y, cursorWorld.x, cursorWorld.y)
				for k, v in _G.pairs(tempObjects) do
					addObjectToSelection(object, false)
				end
			end
			if keyHold["ALT"] then
				local tempObjects = getObjectsInsideRect(draggingStartPosWorld.x, draggingStartPosWorld.y, cursorWorld.x, cursorWorld.y)
				for k, v in _G.pairs(tempObjects) do
					for soi = 1, #selectedObjects do
						if selectedObjects[soi] == v then
							_G.table.remove(selectedObjects, soi)
							soi = #selectedObjects
						end
					end
				end				
			end
		end
		selectionRectActive = false
	end

	if keyPressed["LBUTTON"] then
		oldCursor.x = cursor.x
		oldCursor.y = cursor.y
		if not keyHold["SPACE"] then
			if objectToAdd ~= nil then
				local name = createObject(blockTable, objectToAdd, nil, cursorPhysics.x, cursorPhysics.y)
				setRotation(name, objectToAddAngle)
				selectedObjects = {}
				_G.table.insert(selectedObjects, objects.world[name])
				levelSaved = false
			end
			if copiedObjects ~= nil then
				for k, v in _G.pairs(copiedObjects) do
					local name = createObject(blockTable, v.definition, nil, cursorPhysics.x + v.x, cursorPhysics.y + v.y)
					setRotation(name, v.angle)
				end
			end
		end
	end

	if keyHold["LBUTTON"] then
		if keyHold["SPACE"] then
			screen.x = screen.x - (cursorWorld.x - draggingStartPosWorld.x) * 0.5
			screen.y = screen.y - (cursorWorld.y - draggingStartPosWorld.y) * 0.5
		else
			if objectToAdd ~= nil then
				-- do not allow object selection if object to add is active
			elseif selectedObjects ~= nil and #selectedObjects > 0 then
				for k, v in _G.pairs(selectedObjects) do
					object = v
					x, y = worldToPhysicsTransform(cursor.x - oldCursor.x, cursor.y - oldCursor.y)
					x = x / worldScale
					y = y / worldScale
					setSleeping(object.name, false)
					if keyHold["CONTROL"] then
						setRotation(object.name, object.angle + (cursor.x - oldCursor.x)/180 * _G.math.pi )
					else
						setPosition(object.name, x + object.x, y + object.y)
					end
				end
				levelSaved = false
			end
		end
	end

	if not keyHold["LBUTTON"] and not keyHold["RBUTTON"] then
		draggingStartPosWorld.x = cursorWorld.x
		draggingStartPosWorld.y = cursorWorld.y
	end

	-- handle key input
	if selectedObjects ~= nil and #selectedObjects > 0 then
		local moveAmount = 1
		if keyHold["SHIFT"] then
			moveAmount = 10
		end	
		if keyHold["SHIFT"] and keyHold["CONTROL"] then
			moveAmount = 100
		end
		if not keyHold["SHIFT"] and keyHold["CONTROL"] then
			-- remove movement if only control pressed
			moveAmount = 0
		end
		
		if keyReleased["DELETE"] then
			for k, v in _G.pairs(selectedObjects) do
				if editorJointPage then
					for key, value in _G.pairs(objects.joints) do
						if value.end1 == v.name or value.end2 == v.name then
							editorJointPage:removeItem(value.name)
							editorJointPage:removeItem(value.name .. "_ANCHOR_1")
							editorJointPage:removeItem(value.name .. "_ANCHOR_2")
						end
					end
				end
				local name = v.name
				objects.world[name] = nil
				removeObject(name)
			end
			selectedObjects = {}
			levelSaved = false
		end
		
		local moveKeyDown = false

		if keyHold["LEFT"] or keyHold["RIGHT"] or keyHold["UP"] or keyHold["DOWN"] then
			moveKeyDown = true
		end
		
		if blockMoveTimer == 0 or blockMoveTimer > 0.3 then
			if keyHold["LEFT"] then
				setPositions(-moveAmount, 0)
			end
			if keyHold["RIGHT"] then
				setPositions(moveAmount, 0)
			end
			if keyHold["UP"] then
				setPositions(0, -moveAmount)
			end
			if keyHold["DOWN"] then
				setPositions(0, moveAmount)
			end
		end
		
		if moveKeyDown then
			blockMoveTimer = blockMoveTimer + dt
		else
			blockMoveTimer = 0
		end
	end

	if keyHold["SHIFT"] then
		if keyPressed["R"] then
			if copiedObjects ~= nil then
				local px, py, w, h = getObjectListBounds(copiedObjects)
				for k, v in _G.pairs(copiedObjects) do
					local angle = _G.math.pi/4
					v.angle = v.angle + angle
					
					-- move to origin
					local cx = v.x - px
					local cy = v.y - py
					
					-- rotate around origin
					local tcx = cx * _G.math.cos(angle) - cy * _G.math.sin(angle)
					local tcy = cx * _G.math.sin(angle) + cy * _G.math.cos(angle)
	
					-- move back
					v.x = tcx + px
					v.y = tcy + py
					--print("Rotating copied object: " .. k .. "\n")
				end
			else
				if objectToAdd ~= nil then
					objectToAddAngle = objectToAddAngle + _G.math.pi/4
				else
					if selectedObjects ~= nil and #selectedObjects > 0 then
						for k, v in _G.pairs(selectedObjects) do
							setRotation(v.name, v.angle + _G.math.pi/4)
						end
						levelSaved = false
					end
				end
			end
		end
		
		if keyPressed["J"] then
			if #selectedObjects == 2 then
				if editorJointPage then
					-- the joint page: pick the type, the anchors and the motor / limits there, the joint is made when you click away
					editor.newJoint = { name = freeJointName(selectedObjects[1].name .. selectedObjects[2].name),
									end1 = selectedObjects[1].name, end2 = selectedObjects[2].name, type = 1,
									coordType = 2, x1 = 0, y1 = 0, x2 = 0, y2 = 0, collideConnected = false }
					editorJointPage.newJoint = true
				else
					createJoint(freeJointName(selectedObjects[1].name .. selectedObjects[2].name), selectedObjects[1].name, selectedObjects[2].name, 1, 2, 0, 0, 0, 0)
				end
				levelSaved = false
			elseif #selectedObjects > 2 then
				-- (4.6) three or more selected: each one is jointed to the next, in the order they were selected (a chain)
				for i = 1, #selectedObjects - 1 do
					local a, b = selectedObjects[i].name, selectedObjects[i + 1].name
					createJoint(freeJointName(a .. b), a, b, 1, 2, 0, 0, 0, 0)
				end
				levelSaved = false
			end
		end
	end

	if editorJointPage and #selectedObjects == 2 then
		local jointType = (keyPressed["F1"] and 1) or (keyPressed["F2"] and 2) or (keyPressed["F3"] and 3) or (keyPressed["F4"] and 4) or (keyPressed["F5"] and 5) or (keyPressed["F6"] and 6) or (keyPressed["F7"] and 7) or (keyPressed["F8"] and 8) or (keyPressed["F9"] and 9) or (keyPressed["F10"] and 10) or (keyPressed["F11"] and 11)
		if jointType then      -- F1 distance, F2 weld, F3 revolute, F4 prismatic, F5 "destroy attached", F6 pulley, F7 gear, F8 mouse, F9 line / wheel, F10 friction, F11 rope
			editor.newJoint = { name = freeJointName(selectedObjects[1].name .. selectedObjects[2].name),
								end1 = selectedObjects[1].name, end2 = selectedObjects[2].name, type = jointType,
								coordType = 2, x1 = 0, y1 = 0, x2 = 0, y2 = 0 }
			if jointType == 4 then
				editorJointPage.items.x.visible = true
				editorJointPage.items.y.visible = true
				editorJointPage.items.x.text = editorJointPage.xTexts[1]
				editorJointPage.items.y.text = editorJointPage.yTexts[1]
			end
			editorJointPage.newJoint = true
		end
	end
	-- (4.6) the same keys with three or more selected: a chain of that joint, each object to the next in the order they were selected, with the anchors at the
	-- centres (the joint window edits one joint at a time; select two to set anchors, motors and limits)
	if editorJointPage and selectedObjects ~= nil and #selectedObjects > 2 then
		local jointType = (keyPressed["F1"] and 1) or (keyPressed["F2"] and 2) or (keyPressed["F3"] and 3) or (keyPressed["F5"] and 5) or (keyPressed["F11"] and 11)
		if jointType then
			for i = 1, #selectedObjects - 1 do
				local a, b = selectedObjects[i].name, selectedObjects[i + 1].name
				createJoint(freeJointName(a .. b), a, b, jointType, 2, 0, 0, 0, 0)
			end
			levelSaved = false
		end
	end
		
	-- (4.6) as in the 8.0.3 editor: the draw order, the size and the collision of the selected objects
	--   8 / 7: one step in front / behind (Shift: in front of / behind everything); 0 / 9: 10 % bigger / smaller; Shift + 0: collision on / off
	--   (number keys: the block palettes of groups.lua use letters, Rio's nearly all of them; with a bird selected the numbers set its place in the line-up instead)
	if selectedObjects ~= nil and #selectedObjects > 0 and not (selectedObjects[1] ~= nil and selectedObjects[1].controllable) and (keyPressed["7"] or keyPressed["8"] or keyPressed["9"] or keyPressed["0"]) then
		for k, v in _G.pairs(selectedObjects) do
			local o = objects.world[v.name]
			-- Rio's marmosets come in fixed sizes and facings (their own definitions): 16_marmosets.lua swaps those on 0 / 9 and Shift + 9
			if o ~= nil and o.definition ~= nil and _G.string.find(o.definition, "^Monkey") ~= nil and marmosets ~= nil and (keyPressed["9"] or (keyPressed["0"] and not keyHold["SHIFT"])) then o = nil end
			if o ~= nil then
				if keyPressed["0"] and keyHold["SHIFT"] then
					setCollisionEnabled(v.name, o.collisionEnabled == false)
				elseif keyPressed["9"] or keyPressed["0"] then
					local f = keyPressed["0"] and 1.1 or 1 / 1.1
					local s = (o.scale or 1) * f
					setScale(v.name, s, s)
					o.scale = s
					-- the body grows with the picture: a polygon's points (getObjectVertices gives the object's position plus each point) or a circle's radius
					local polys = getObjectVertices(v.name)
					if polys ~= nil and #polys == 1 and #polys[1] >= 3 then
						local pts = {}
						for i, p in _G.ipairs(polys[1]) do pts[i] = { (p.x - o.x) * f, (p.y - o.y) * f } end
						resizePolygon(v.name, pts)
					else
						local r = getRadius(v.name)
						if r ~= nil and r > 0 then resizeCircle(v.name, r * f) end
					end
				elseif keyHold["SHIFT"] then
					if keyPressed["8"] then bringObjectToFront(v.name) else sendObjectToBack(v.name) end
				else
					setObjectZOrder(v.name, getObjectZOrder(v.name) + (keyPressed["8"] and 1 or -1))
				end
			end
		end
		levelSaved = false
	end

	if not keyHold["SHIFT"] and keyHold["CONTROL"] then
		if keyPressed["LEFT"] or keyPressed["RIGHT"] then
			if selectedObjects ~= nil and #selectedObjects > 0 then
				local px, py, w, h = getObjectListBounds(selectedObjects)
								
				for k, v in _G.pairs(selectedObjects) do
					setPosition(v.name, px + (px - v.x), v.y)
				end
				levelSaved = false
			end			
		end
	
		if keyPressed["UP"] or keyPressed["DOWN"] then
			if selectedObjects ~= nil and #selectedObjects > 0 then
				local px, py, w, h = getObjectListBounds(selectedObjects)
								
				for k, v in _G.pairs(selectedObjects) do
					setPosition(v.name, v.x, py + (py - v.y))
				end
				levelSaved = false
			end
		end
	end
	
	if keyHold["SHIFT"] and keyHold["CONTROL"] and (keyPressed["B"] or keyPressed["HOME"]) then
		if objects.birdCameraData and objects.birdCameraData[deviceModel] ~= nil then
			screen.x = objects.birdCameraData[deviceModel].px
			screen.y = objects.birdCameraData[deviceModel].py
			worldScale = objects.birdCameraData[deviceModel].sx
			setWorldScale(worldScale)
			oldScale = worldScale
		end
	end
	
	if keyHold["SHIFT"] and keyHold["CONTROL"] and (keyPressed["C"] or keyPressed["END"]) then
		if objects.castleCameraData ~= nil and objects.castleCameraData[deviceModel]then
			screen.x = objects.castleCameraData[deviceModel].px
			screen.y = objects.castleCameraData[deviceModel].py
			worldScale = objects.castleCameraData[deviceModel].sx
			setWorldScale(worldScale)
			oldScale = worldScale
		end
	end
	
	if not keyHold["SHIFT"] and not keyHold["CONTROL"] and keyPressed["END"] then
		if objects.doNotWaitForMovingObjects ~= nil then
			objects.doNotWaitForMovingObjects = nil
		else
			objects.doNotWaitForMovingObjects = true
		end
	end
	
	if not keyHold["SHIFT"] and keyHold["CONTROL"] and keyPressed["C"] then
		copiedObjects = {}
		local x, y, w, h = getObjectListBounds(selectedObjects)
		for k, v in _G.pairs(selectedObjects) do
			--print("Adding to copied objects: " .. v.name .. "\n")
			copiedObjects[v.name] = { name = v.name, definition = v.definition, x = v.x - x, y = v.y - y, angle = v.angle }
			if v.width == nil then
				copiedObjects[v.name].width = v.radius
				copiedObjects[v.name].height = v.radius
			else
				copiedObjects[v.name].width = v.width
				copiedObjects[v.name].height = v.height
			end
		end
		selectedObjects = {}
	end
	
	defaultCamera(dt)

	oldCursor.x = cursor.x
	oldCursor.y = cursor.y	
	
	if editorJointPage then editorJointPage:update(dt) end
	if typedJoint ~= nil and typedJoint.field ~= nil then     -- the field being typed shows what is typed
		local item = editorJointPage.items[typedJoint.field[1]]
		if item ~= nil then item.text = "> " .. typedJoint.field[3] .. (textInputFields["jointValue"] or "") .. "_" end
	end
	drawGame()
	if editorJointPage and not drawEditor then editorJointPage:draw() end   -- games with an exe-called drawEditor use __abDrawEditorPage below
	if editorPages and not drawEditor then for _, p in _G.ipairs(editorPages) do if p.draw then p.draw() end end end
--#endif
end

-- called by the engine after drawEditor() (Seasons and later), which repaints the whole game: the joint page must go on top of that
function __abDrawEditorPage()
	if editorJointPage then editorJointPage:draw() end
	if editorPages then for _, p in _G.ipairs(editorPages) do if p.draw then p.draw() end end end
end
