#include "engine/input.h"

extern "C" {
#include "lauxlib.h"
}

namespace ab {

// The order of the exe's table (0x5049d8)
const char* const kKeyNames[kKeyCount] = {
    "NONE", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V",
    "W", "X", "Y", "Z", "PAGEDOWN", "PAGEUP", "HOME", "END", "INSERT", "DELETE", "RETURN", "SHIFT", "CONTROL", "TAB",
    "SPACE", "BACKSPACE", "PAUSE", "ESCAPE", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
    "LEFT", "RIGHT", "UP", "DOWN", "LBUTTON", "MBUTTON", "RBUTTON", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    "MULTIPLY", "ADD", "SUBTRACT", "DIVIDE", "LEFTSOFT", "RIGHTSOFT", "MIDDLE", "ASTERISK", "HASH", "CLEAR", "EDIT",
    "SEND", "VOLUME_UP", "VOLUME_DOWN", "KEY_GAMING_A", "KEY_GAMING_B", "KEY_BACK", "KEY_MENU", "KEY_ALT"};

int KeyIndex(const std::string& name) {
    for (int i = 0; i < kKeyCount; i++)
        if (name == kKeyNames[i]) return i;
    return -1;
}

void InputBridge::KeyDown(int key) {
    if (key < 0 || key >= kKeyCount || held_[key]) return;
    held_[key] = true;
    pressed_[key] = true;
}

void InputBridge::KeyUp(int key) {
    if (key < 0 || key >= kKeyCount || !held_[key]) return;
    held_[key] = false;
    released_[key] = true;
}

void InputBridge::ReleaseAll() {
    for (int i = 0; i < kKeyCount; i++) KeyUp(i);
}

namespace {

void FillKeyTable(lua_State* L, const char* table, const bool* values) {
    lua_getfield(L, -1, table);
    if (lua_istable(L, -1)) {
        for (int i = 0; i < kKeyCount; i++) {
            lua_pushboolean(L, values[i]);
            lua_setfield(L, -2, kKeyNames[i]);
        }
    }
    lua_pop(L, 1);
}

}  // namespace

void InputBridge::Apply(lua_State* L) {
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
    // 3.6: while a script has a pop-up open (the global `modalOpen` is true) the game gets no input; the pop-up reads it from the table `modalInput`
    // ({pressed = {KEY = true}, down = left button held, clicked = left button went down this frame, x =, y =})
    lua_getfield(L, -1, "modalOpen");
    const bool modal = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    static bool wasDown = false;
    const bool down0 = held_[KeyIndex("LBUTTON")];
    if (modal) {
        lua_newtable(L);
        lua_newtable(L);
        for (int i = 0; i < kKeyCount; i++) if (pressed_[i]) { lua_pushboolean(L, 1); lua_setfield(L, -2, kKeyNames[i]); }
        lua_setfield(L, -2, "pressed");
        lua_pushboolean(L, down0); lua_setfield(L, -2, "down");
        lua_pushboolean(L, down0 && !wasDown); lua_setfield(L, -2, "clicked");
        lua_pushnumber(L, cursorX_); lua_setfield(L, -2, "x");
        lua_pushnumber(L, cursorY_); lua_setfield(L, -2, "y");
        lua_setfield(L, -2, "modalInput");
    }
    wasDown = down0;
    // (4.2) a press that a pop-up took (the button went down while one was open) is the pop-up's alone: the game does not see it, nor the rest of it (the hold, the
    // release) after the pop-up has closed, so a button of the pop-up cannot also press the one that lies under it
    static bool swallowing = false;
    const int lb = KeyIndex("LBUTTON");
    if (modal && down0) swallowing = true;
    bool hidePressed[kKeyCount], hideReleased[kKeyCount], hideHeld[kKeyCount];
    for (int i = 0; i < kKeyCount; i++) { hidePressed[i] = pressed_[i]; hideReleased[i] = released_[i]; hideHeld[i] = held_[i]; }
    bool mouseHidden = false;
    if (!modal && swallowing && lb >= 0) {
        hidePressed[lb] = false; hideReleased[lb] = false; hideHeld[lb] = false; mouseHidden = true;
        if (!down0) swallowing = false;
    }
    static const bool none[kKeyCount] = {};
    FillKeyTable(L, "keyPressed", modal ? none : hidePressed);
    FillKeyTable(L, "keyReleased", modal ? none : hideReleased);
    FillKeyTable(L, "keyHold", modal ? none : hideHeld);

    // (4.6) Classic 4.0 / Seasons 4.x: a game in a restricted aspect ratio (Red's Mighty Feathers Egg Defender) is drawn inside black borders, and the exe
    // adds g_touchesOffsetX / Y (minus the border) to every cursor and touch position, so the game's own coordinates start at the corner of its picture
    float offX = 0, offY = 0;
    lua_getfield(L, -1, "g_touchesOffsetX"); if (lua_isnumber(L, -1)) offX = (float)lua_tonumber(L, -1); lua_pop(L, 1);
    lua_getfield(L, -1, "g_touchesOffsetY"); if (lua_isnumber(L, -1)) offY = (float)lua_tonumber(L, -1); lua_pop(L, 1);
    const float curX = cursorX_ + offX, curY = cursorY_ + offY;
    lua_getfield(L, -1, "cursor");
    if (lua_istable(L, -1)) {
        lua_pushnumber(L, curX); lua_setfield(L, -2, "x");
        lua_pushnumber(L, curY); lua_setfield(L, -2, "y");
        // both fields are reset every frame: 2.0.0's menus only clear wheelTriggered in the editor, so a flag left
        // true kept sending WHEEL events (the credits page, then every page after it, scrolled by itself)
        // (4.6) 8.0.3 (ModeSystem): its camera's wheel zoom starts on the frame of the notch and reads cursor.wheel on the next one, so there
        // the value stays until the next notch and wheelTriggered is not left on
        lua_getfield(L, -2, "ModeSystem");
        const bool keepWheel = lua_istable(L, -1);
        lua_pop(L, 1);
        if (wheel_ != 0 || !keepWheel) { lua_pushnumber(L, wheel_); lua_setfield(L, -2, "wheel"); }
        // there wheelTriggered stays for the frame after the notch as well: the zoom state that the notch starts zooms on its own next update
        const bool trig = wheel_ != 0 || (keepWheel && wheelTriggered_);
        wheelTriggered_ = wheel_ != 0;
        lua_pushboolean(L, trig); lua_setfield(L, -2, "wheelTriggered");   // true for the one frame of the notch
    }
    lua_pop(L, 1);

    // one fake touch while the left button is down
    bool down = !modal && !mouseHidden && held_[KeyIndex("LBUTTON")];
    lua_pushnumber(L, down ? 1 : 0);
    lua_setfield(L, -2, "touchcount");
    lua_getfield(L, -1, "touches");
    if (lua_isnumber(L, -1)) {         // Angry Birds 1.0: touches is the finger count
        lua_pop(L, 1);
        lua_pushnumber(L, down ? 1 : 0); lua_setfield(L, -2, "touches");
        lua_pop(L, 1);
        wheel_ = 0;
        return;
    }
    if (lua_istable(L, -1)) {
        if (down) {
            lua_newtable(L);
            lua_pushnumber(L, curX); lua_setfield(L, -2, "x");
            lua_pushnumber(L, curY); lua_setfield(L, -2, "y");
            lua_rawseti(L, -2, 1);
        } else {
            lua_pushnil(L);
            lua_rawseti(L, -2, 1);
        }
    }
    lua_pop(L, 2);
    wheel_ = 0;
}

void InputBridge::EndFrame() {
    for (int i = 0; i < kKeyCount; i++) pressed_[i] = released_[i] = false;
}

}  // namespace ab
