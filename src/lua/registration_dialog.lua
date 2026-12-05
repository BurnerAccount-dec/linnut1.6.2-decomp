-- The registration window of the Windows releases (openRegistrationDialog(title, validationURL, registrationURL, keyType), the exe's "Registration" window of 1.6.x).
-- Run by the engine inside the game's environment (script_host.cpp), after coins_language.lua. The games call it only when their options.lua turns
-- g_registrationEnabled on (Angry Birds 1.6.2 ships it off).
--
-- As in the exe: step 1 "Go to Rovio Shop..." opens the shop page in the browser, step 2 is the key, step 3 "Register". Register sends the key nowhere:
-- without a network connection it shows the exe's failure text, with one it asks to activate in the retail game. The call returns "" at once (the
-- exe's window stopped the game until it was closed), so the game stays locked as it was.

local env = ...
if env.abRegistration then return end

local shopURL = "http://www.angrybirds.com/redirect.php?device=pc&product=angrybirds&variant=free&type=originalfullpc"
local failed = "Registration failed. Make sure you entered the code correctly and you are connected to internet."
local legal = "To avert legal trouble from Rovio Mobile LTD., please activate in the retail game instead."
local dlg = {open = false}
env.abRegistration = dlg


env.openRegistrationDialog = function(title, validationURL, registrationURL, keyType)
    dlg.open, dlg.title = true, title or "Registration"
    dlg.validationURL, dlg.registrationURL, dlg.keyType = validationURL or "", registrationURL or "", keyType or ""
    dlg.status = nil
    if env.createTextInputField then
        env.createTextInputField("abRegistrationKey")
        env.textInputFields["abRegistrationKey"] = ""
        env.activateTextInputField("abRegistrationKey")
    end
    return ""
end

local function close()
    dlg.open = false
    if env.removeTextInputField then env.removeTextInputField("abRegistrationKey") end
end

-- Register: without a network connection the exe's failure text; with one, the key is not sent anywhere: the window asks to activate in the retail game
local function register()
    local online = env.isNetworkConnected == nil or env.isNetworkConnected() == true
    dlg.status = online and legal or failed
end

local function geometry()
    local sw, sh = env.screenWidth or 1024, env.screenHeight or 768
    local w, h = math.min(sw * 0.92, 840), math.min(sh * 0.86, 520)
    local x, y = (sw - w) / 2, (sh - h) / 2
    return x, y, w, h
end
local function buttons()
    local x, y, w, h = geometry()
    local bh = h * 0.1
    return {
        shop = {x + w * 0.58, y + h * 0.17, x + w * 0.95, y + h * 0.17 + bh},
        key = {x + w * 0.05, y + h * 0.41, x + w * 0.95, y + h * 0.41 + bh},
        register = {x + w * 0.58, y + h * 0.57, x + w * 0.95, y + h * 0.57 + bh},
        cancel = {x + w * 0.70, y + h * 0.87, x + w * 0.95, y + h * 0.87 + bh},
    }
end
local function inside(b, cx, cy) return b and cx >= b[1] and cx <= b[3] and cy >= b[2] and cy <= b[4] end

local input = env.abAchievementInput
env.abAchievementInput = function(...)
    if not dlg.open then return input and input(...) end
    local kp, kr, kh = env.keyPressed, env.keyReleased, env.keyHold
    local c = env.cursor or {}
    local b = buttons()
    if type(kp) == "table" then
        if kp.ESCAPE then close()
        elseif kp.RETURN then register() end
        if kp.LBUTTON then
            local cx, cy = c.x or 0, c.y or 0
            if inside(b.cancel, cx, cy) then close()
            elseif inside(b.shop, cx, cy) then if env.res and env.res.openURL then env.res.openURL(shopURL) end
            elseif inside(b.register, cx, cy) then register() end
        end
    end
    -- the game sees no key or click while the window is open (or on the frame it closes)
    for _, t in ipairs({kp, kr, kh, env.touches}) do if type(t) == "table" then for k in pairs(t) do t[k] = nil end end end
    if c.wheelTriggered ~= nil then c.wheelTriggered = false c.wheel = 0 end
    if env.touchcount then env.touchcount = 0 end
end

local drawAch = env.abDrawAchievements
env.abDrawAchievements = function(...)
    if drawAch then drawAch(...) end
    if not dlg.open then return end
    local x, y, w, h = geometry()
    local sw, sh = env.screenWidth or 1024, env.screenHeight or 768
    local r = env.res
    if env.setRenderState then env.setRenderState(0, 0, 1, 1, 0, 0, 0, 1) end
    if env.drawRect then env.drawRect(0, 0, 0, 0.5, 0, 0, sw, sh, false) end
    env.drawRoundRect(x - 2, y - 2, x + w + 2, y + h + 2, 14, 0.55, 0.6, 0.7, 1)
    env.drawRoundRect(x, y, x + w, y + h, 12, 0.94, 0.94, 0.94, 1)
    env.drawRoundRect(x, y, x + w, y + h * 0.12, 12, 0.2, 0.36, 0.66, 1)
    if not r or not r.drawString then return end
    if env.fontBasic ~= nil then pcall(r.useFont, env.fontBasic) else pcall(r.useFont, "FONT_BASIC") end
    local function text(s, tx, ty, h2) r.drawString("", s, tx, ty, "VCENTER", h2 or "LEFT") end
    local function button(bx, label)
        if not bx then return end
        env.drawRoundRect(bx[1], bx[2], bx[3], bx[4], 6, 0.3, 0.45, 0.75, 1)
        text(label, (bx[1] + bx[3]) / 2, (bx[2] + bx[4]) / 2, "HCENTER")
    end
    local b = buttons()
    text(dlg.title or "Registration", x + w * 0.04, y + h * 0.06)
    do
        if env.drawRoundRect then env.drawRoundRect(x + w * 0.03, y + h * 0.14, x + w * 0.97, y + h * 0.70, 8, 0.25, 0.3, 0.4, 1) end
        text("Step 1: Get an activation key", x + w * 0.05, y + h * 0.19)
        text("(if you don't have one)", x + w * 0.05, y + h * 0.25)
        button(b.shop, "Go to Rovio Shop...")
        text("Step 2:  Enter the key", x + w * 0.05, y + h * 0.36)
        env.drawRoundRect(b.key[1], b.key[2], b.key[3], b.key[4], 4, 1, 1, 1, 1)
        env.drawRoundRect(b.key[1] + 2, b.key[2] + 2, b.key[3] - 2, b.key[4] - 2, 3, 0.12, 0.14, 0.2, 1)
        local typed = env.textInputFields and env.textInputFields["abRegistrationKey"] or ""
        text(typed .. ((math.floor((env.abFrameClock or os.clock()) * 2) % 2 == 0) and "_" or ""), b.key[1] + w * 0.02, (b.key[2] + b.key[4]) / 2)
        text("Step 3:  Register the key", x + w * 0.05, y + h * 0.62)
        button(b.register, "Register")
    end
    if dlg.status then
        -- the long failure text goes on two lines inside the window
        -- the long failure text goes on as many lines as it needs inside the window
        local line, ly = "", y + h * 0.74
        for word in dlg.status:gmatch("%S+") do
            if #line + #word + 1 > 30 and line ~= "" then text(line, x + w * 0.04, ly) ly = ly + h * 0.05 line = word
            else line = (line == "" and word) or (line .. " " .. word) end
        end
        if line ~= "" then text(line, x + w * 0.04, ly) end
    end
    button(b.cancel, "Cancel")
end
