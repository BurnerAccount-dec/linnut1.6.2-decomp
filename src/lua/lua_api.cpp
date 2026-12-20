#ifdef _WIN32
#define NOMINMAX
#include <cstdlib>
#include <winsock2.h>
#include <iphlpapi.h>
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#endif
#include <algorithm>
#include <ctime>
#include <chrono>
#include <fstream>
#include <iterator>
#include <vector>
#include <memory>
#include <thread>
#include <mutex>
#include <map>
#include "lua/aes.h"
#include "lua/dec_folder.h"
#include "physics/b2_polygon_decompose.h"
#include <cstring>
#include "lua/lua_api.h"

#include <cmath>
#include <limits>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <set>
#include <string>
#include <vector>

extern "C" {
#include "lauxlib.h"
#include "lualib.h"

}

namespace ab {
extern const unsigned char kSeasons6NativesLua[];   // (4.9) for installSeasons6Natives
extern const unsigned int kSeasons6NativesLuaSize;
extern const unsigned char kPiggyBankPng[];          // the picture of the purchase window (piggybank.png)
extern const unsigned int kPiggyBankPngSize;
extern const unsigned char kCompoImageLua[];
extern const unsigned int kCompoImageLuaSize;
extern const unsigned char kEditorJointPageLua[];
extern const unsigned int kEditorJointPageLuaSize;
extern const unsigned char kOverlayPageLua[];
extern const unsigned int kOverlayPageLuaSize;
extern const unsigned char kPageLua[];
extern const unsigned int kPageLuaSize;
extern const unsigned char kItemLua[];
extern const unsigned int kItemLuaSize;
extern const unsigned char kInvisibleButtonLua[];
extern const unsigned int kInvisibleButtonLuaSize;
bool LoadTableFile(lua_State* L, const char* name, const std::string& path, std::string* error, bool append);
void SyncWorldZ(lua_State* L, const std::string& name, float z);     // v2.2.3, defined at the end
namespace {

Platform* P(lua_State* L) { return static_cast<Platform*>(lua_touserdata(L, lua_upvalueindex(1))); }
float N(lua_State* L, int i) { return (float)luaL_checknumber(L, i); }
float NOpt(lua_State* L, int i, float def) { return (float)luaL_optnumber(L, i, def); }
std::string S(lua_State* L, int i) { return lua_isnoneornil(L, i) ? std::string() : std::string(luaL_checkstring(L, i)); }   // a nil name is an empty one
bool B(lua_State* L, int i) { return lua_toboolean(L, i) != 0; }
// The script environment table (registry["ab.env"]); engine functions and values live there.
void PushEnv(lua_State* L) { lua_getfield(L, LUA_REGISTRYINDEX, "ab.env"); }

// ---- table field readers (for createJoint / setJointParameters)
bool Has(lua_State* L, int t, const char* k) {
    lua_getfield(L, t, k);
    bool has = !lua_isnil(L, -1);
    lua_pop(L, 1);
    return has;
}
float FieldN(lua_State* L, int t, const char* k) {
    lua_getfield(L, t, k);
    float v = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : 0.0f;
    lua_pop(L, 1);
    return v;
}
bool FieldB(lua_State* L, int t, const char* k) {
    lua_getfield(L, t, k);
    bool v = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return v;
}
std::string FieldS(lua_State* L, int t, const char* k) {
    lua_getfield(L, t, k);
    std::string v = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
    lua_pop(L, 1);
    return v;
}

// ---- window / system
int l_requestExit(lua_State* L) { P(L)->RequestExit(); return 0; }
int l_printWarning(lua_State* L) { std::string m = lua_isstring(L, 1) ? lua_tostring(L, 1) : ""; P(L)->Print("* WARNING " + m); return 0; }   // 3.x EventManager: printWarning(text)
int l_compile(lua_State*) { return 0; }   // Angry Birds 1.0: R in a level calls compile() (the developers' script reload); nothing to reload here
int l_print(lua_State* L) {
    std::string out;
    int n = lua_gettop(L);
    for (int i = 1; i <= n; i++) {
        if (i > 1) out += "\t";
        if (lua_isstring(L, i)) out += lua_tostring(L, i);
        else if (lua_isboolean(L, i)) out += lua_toboolean(L, i) ? "true" : "false";
        else out += luaL_typename(L, i);
    }
    // (4.6) a script that prints the same line every frame (8.0.3's ground textures: "texture: GROUNDS_...") slowed the game down with console
    // output: a line the same as the one before is counted instead, and the count is printed when another line comes
    static std::string last;
    static long repeats = 0;
    if (out == last) { repeats++; return 0; }
    if (repeats > 0) P(L)->Print("(the line above came " + std::to_string(repeats) + " more times)");
    last = out; repeats = 0;
    P(L)->Print(out);
    return 0;
}
int l_printGlobals(lua_State* L) {
    PushEnv(L);
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        if (lua_type(L, -2) == LUA_TSTRING) P(L)->Print(std::string(lua_tostring(L, -2)) + " (" + luaL_typename(L, -1) + ")");
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return 0;
}
int l_setBGColor(lua_State* L) { P(L)->SetBGColor(N(L, 1), N(L, 2), N(L, 3)); return 0; }
int l_captureMouse(lua_State* L) { P(L)->CaptureMouse(B(L, 1)); return 0; }
int l_isMouseCaptured(lua_State* L) { lua_pushboolean(L, P(L)->IsMouseCaptured()); return 1; }
int l_setFullScreenMode(lua_State* L) { P(L)->SetFullScreen(B(L, 1)); return 0; }
int l_isInFullScreenMode(lua_State* L) { lua_pushboolean(L, P(L)->IsFullScreen()); return 1; }
int l_setResolution(lua_State* L) { P(L)->SetResolution(N(L, 1), N(L, 2)); return 0; }
int l_setIsMultitouchMouseWheelSimulationEnabled(lua_State* L) { P(L)->SetMouseWheelSimulation(B(L, 1)); return 0; }
int l_doesMouseClickSetsTouchCount(lua_State* L) { lua_pushboolean(L, P(L)->MouseClickSetsTouchCount()); return 1; }
int l_setEditing(lua_State* L) { P(L)->SetEditing(B(L, 1)); return 0; }
// (4.6) isEditing(): whether the level editor is on, as the game last set it with setEditing. Registered by the games but never used by them
// (it answered false before); scripts use it to tell the editor from play, which currentGameMode cannot do once updateEditor is wrapped
int l_isEditing(lua_State* L) { lua_pushboolean(L, P(L)->IsEditing()); return 1; }
int l_setGameOn(lua_State* L) { P(L)->SetGameOn(B(L, 1)); return 0; }

// createThemeSprite(name, sprite, x, y, scaleX, scaleY, angle, speedX, layer) and friends
bool RioMode(lua_State* L);
bool IsSpaceData(lua_State* L);
void WriteWorldEntry(lua_State* L, const BodyDef& d, const char* type, float mass);
bool HasNum(lua_State* L, int t, const char* k);
bool BoolOr(lua_State* L, int t, const char* k, bool def);
float NumOr(lua_State* L, int t, const char* k, float def);
int l_createThemeSprite(lua_State* L) {
    if (!RioMode(L) && IsSpaceData(L)) {
        P(L)->CreateThemeSpriteSpace(S(L, 1), S(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), (int)N(L, 8), N(L, 9), B(L, 10), lua_isnumber(L, 11) ? (float)lua_tonumber(L, 11) : 0.0f, lua_isnumber(L, 12) ? (float)lua_tonumber(L, 12) : 0.0f);
        return 0;
    }
    if (RioMode(L) || IsSpaceData(L)) {      // Rio and Space: ..., angle, layer, angleVel (Space calls it scaleSpeed), flipped [, velX, velY in Space]
        P(L)->CreateThemeSpriteRio(S(L, 1), S(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), (int)N(L, 8), N(L, 9), B(L, 10));
        return 0;
    }
    P(L)->CreateThemeSprite(S(L, 1), S(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), N(L, 8), (int)N(L, 9));
    return 0;
}
// createThemeAnimation(table) (0x484cc0): layer, x, y, scaleX, scaleY, angle, name, spriteName, velX, velY, scaleSpeed, startAnimTimer, animDelay,
// startingDelay, isAnimation, bLoop and animation (a list of the frames' sprite names)
int l_createThemeAnimation(lua_State* L) {
    if (!lua_istable(L, 1)) return 0;
    Platform::ThemeAnimation a;
    a.layer = (int)NumOr(L, 1, "layer", 0); a.x = NumOr(L, 1, "x", 0); a.y = NumOr(L, 1, "y", 0);
    a.scaleX = NumOr(L, 1, "scaleX", 1); a.scaleY = NumOr(L, 1, "scaleY", 1); a.angle = NumOr(L, 1, "angle", 0);
    if (Has(L, 1, "name")) a.name = FieldS(L, 1, "name");
    if (Has(L, 1, "spriteName")) a.sprite = FieldS(L, 1, "spriteName");
    a.velX = NumOr(L, 1, "velX", 0); a.velY = NumOr(L, 1, "velY", 0); a.scaleSpeed = NumOr(L, 1, "scaleSpeed", 0);
    a.animTimer = NumOr(L, 1, "startAnimTimer", 0);
    a.animDelay = NumOr(L, 1, "animDelay", 0);
    a.startingDelay = HasNum(L, 1, "startingDelay") ? FieldN(L, 1, "startingDelay") : a.animDelay;   // 0x484fe5: the delay starts as animDelay unless given
    a.loop = BoolOr(L, 1, "bLoop", false);
    lua_getfield(L, 1, "animation");
    if (lua_istable(L, -1))
        for (int i = 1;; i++) {
            lua_rawgeti(L, -1, i);
            if (!lua_isstring(L, -1)) { lua_pop(L, 1); break; }
            a.frames.push_back(lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    lua_pop(L, 1);
    P(L)->CreateThemeAnimation(a);
    return 0;
}
int l_modifyThemeSprite(lua_State* L) {
    P(L)->ModifyThemeSprite(S(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), (int)N(L, 7));
    return 0;
}
int l_removeThemeSprite(lua_State* L) { P(L)->RemoveThemeSprite(S(L, 1), (int)N(L, 2)); return 0; }
int l_updateThemeSprite(lua_State* L) { P(L)->UpdateThemeSprites(N(L, 1)); return 0; }
int l_setThemeSprite(lua_State* L) { P(L)->SetThemeSprite(S(L, 1), S(L, 2), (int)N(L, 3)); return 0; }
int l_rotateThemeSprites(lua_State* L) { P(L)->RotateThemeSprites(N(L, 1)); return 0; }
int l_updateBackgroundAndForegroundScrollingNative(lua_State* L) { P(L)->ScrollThemeLayers(N(L, 1), B(L, 2)); return 0; }

// Seasons: loadLevelFile(path, date) asked a server for a level of that date and getLoadStatus() reported
// {status = ...} until the answer came. Levels are local here, so the answer is ready at once (status 1).
int l_getLoadStatus(lua_State* L) {
    lua_newtable(L);
    lua_pushnumber(L, 1);
    lua_setfield(L, -2, "status");
    return 1;
}

int l_throwException(lua_State* L) { P(L)->Print("script exception: " + S(L, 1)); return 0; }

// requireFile(name): Seasons 4.x. Runs script file `name` once (a second call with the same name does nothing), looked up in the game's script folder
// first and then in the common one (config.lua scriptPath / commonScriptPath); the file runs in the script environment like the main scripts.
int l_requireFile(lua_State* L) {
    const std::string name = S(L, 1);
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.required");
    if (!lua_istable(L, -1)) { lua_pop(L, 1); lua_newtable(L); lua_pushvalue(L, -1); lua_setfield(L, LUA_REGISTRYINDEX, "ab.required"); }
    lua_getfield(L, -1, name.c_str());
    if (lua_toboolean(L, -1)) return 0;
    lua_pop(L, 2);
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
    std::string dirs[2];
    lua_getfield(L, -1, "scriptPath");       if (lua_isstring(L, -1)) dirs[0] = lua_tostring(L, -1); lua_pop(L, 1);
    lua_getfield(L, -1, "commonScriptPath"); if (lua_isstring(L, -1)) dirs[1] = lua_tostring(L, -1); lua_pop(L, 1);
    lua_pop(L, 1);
    std::vector<uint8_t> bytes;
    std::string path;
    for (const std::string& d : dirs) {
        if (d.empty()) continue;
        path = d + "/" + name;
        if (ab::ReadLuaFile(path, bytes) && !bytes.empty()) break;
        // (4.9) a folder named from the data folder (extra_powerups/40/scripts_common), as loadLuaFileToObject finds it
        std::string alt = P(L)->ResolveDataFile(path);
        if (alt != path && ab::ReadLuaFile(alt, bytes) && !bytes.empty()) break;
        bytes.clear();
    }
    if (bytes.empty()) return luaL_error(L, "requireFile: cannot find %s", name.c_str());
    // (4.9) the file counts as loaded once it is found: a name not found (scriptPath / commonScriptPath pointing elsewhere at the time) can be asked for again
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.required");
    lua_pushboolean(L, 1); lua_setfield(L, -2, name.c_str());
    lua_pop(L, 1);
    if (luaL_loadbuffer(L, (const char*)bytes.data(), bytes.size(), ("@" + path).c_str()) != 0) return lua_error(L);
    // v3.1: on the phone the game's globals are Lua's own, and Seasons 4.1.0 reads what these files make as _G.name (`Scaling = _G.Scaling`,
    // _G.platform.Profiles): every global a required file adds is put in the real global table too
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
    int env = lua_gettop(L);
    lua_newtable(L);                                   // the names there were before
    int before = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, env)) { lua_pop(L, 1); lua_pushvalue(L, -1); lua_pushboolean(L, 1); lua_rawset(L, before); }
    lua_pushvalue(L, env);
    lua_setfenv(L, before - 2);                        // the chunk is below the two tables
    lua_pushvalue(L, before - 2);
    lua_call(L, 0, 0);
    lua_pushnil(L);
    while (lua_next(L, env)) {
        lua_pushvalue(L, -2); lua_rawget(L, before);
        bool old = !lua_isnil(L, -1);
        lua_pop(L, 1);
        if (!old && lua_type(L, -2) == LUA_TSTRING) {
            lua_pushvalue(L, -2); lua_rawget(L, LUA_GLOBALSINDEX);
            bool taken = !lua_isnil(L, -1);
            lua_pop(L, 1);
            if (!taken) { lua_pushvalue(L, -2); lua_pushvalue(L, -2); lua_rawset(L, LUA_GLOBALSINDEX); }
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 3);
    return 0;
}

// v3.1: Angry Birds Friends 2.0.0 (the newer Rovio framework) loads its files through the `native` table:
// native.loadLuaTable(path [, ...]) runs a data file (an asset load list, a level) in a fresh table and returns that table,
// or nil and the error; native.loadLuaScript(name) runs a script from the script folder like requireFile and returns nil,
// or the error as a string (the game's own requireFile asserts on it).
int l_nativeLoadLuaTable(lua_State* L) {
    const std::string path = S(L, 1);
    std::vector<uint8_t> bytes;
    bool found = ab::ReadLuaFile(path, bytes) && !bytes.empty();
    std::string used = path;
    if (!found) { used = P(L)->ResolveDataFile(path); if (used != path) found = ab::ReadLuaFile(used, bytes) && !bytes.empty(); }
    if (!found) { lua_pushnil(L); lua_pushstring(L, ("cannot open " + path).c_str()); return 2; }
    if (luaL_loadbuffer(L, (const char*)bytes.data(), bytes.size(), ("@" + used).c_str()) != 0) { lua_pushnil(L); lua_insert(L, -2); return 2; }
    lua_newtable(L);                       // the file's globals land here; it can still read the game's (math, string ...)
    lua_newtable(L);
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_pushvalue(L, -1);
    lua_setfenv(L, -3);
    lua_insert(L, -2);                     // table below the function
    if (lua_pcall(L, 0, 0, 0) != 0) { lua_pushnil(L); lua_insert(L, -2); return 2; }
    lua_pushnil(L);                        // a plain table for the game (pairs over it skips nothing)
    lua_setmetatable(L, -2);
    if (lua_istable(L, 2)) {               // (4.6) Angry Birds 8.0.3: loadLuaTable(path, t, ...) puts what the file defines into t (AdventureMode builds blockTable so)
        lua_pushnil(L);
        while (lua_next(L, -2)) { lua_pushvalue(L, -2); lua_insert(L, -2); lua_settable(L, 2); }
    }
    return 1;
}
int l_requireFile(lua_State* L);
// abListFolder(path) -> the names in a folder (folders end in "/"), for the Friends 2.0.0 stand-in server's tournament levels
// v3.1: abReadJson(path): a JSON file of the game's data (encrypted like the scripts or plain) as a Lua table, nil when it cannot be read.
// Angry Birds Stella keeps its Flash animations (.anim.json) and their skins (.skins.json) this way.
namespace {
struct JsonToLua {
    lua_State* L; const char* p; const char* e;
    void ws() { while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
    bool str() {
        if (p >= e || *p != '"') return false;
        p++;
        std::string out;
        while (p < e && *p != '"') {
            if (*p == '\\' && p + 1 < e) {
                p++;
                char c = *p++;
                if (c == 'n') out += '\n'; else if (c == 't') out += '\t'; else if (c == 'r') out += '\r'; else if (c == 'b') out += '\b'; else if (c == 'f') out += '\f';
                else if (c == 'u' && p + 4 <= e) {
                    unsigned v = (unsigned)std::strtoul(std::string(p, 4).c_str(), nullptr, 16); p += 4;
                    if (v < 0x80) out += (char)v; else if (v < 0x800) { out += (char)(0xC0 | (v >> 6)); out += (char)(0x80 | (v & 0x3F)); }
                    else { out += (char)(0xE0 | (v >> 12)); out += (char)(0x80 | ((v >> 6) & 0x3F)); out += (char)(0x80 | (v & 0x3F)); }
                } else out += c;
            } else out += *p++;
        }
        if (p < e) p++;
        lua_pushlstring(L, out.data(), out.size());
        return true;
    }
    bool value(int depth) {
        ws();
        if (p >= e || depth > 200) return false;
        lua_checkstack(L, 4);
        if (*p == '{') {
            p++; lua_newtable(L); ws();
            if (p < e && *p == '}') { p++; return true; }
            while (p < e) {
                ws(); if (!str()) return false;
                ws(); if (p >= e || *p != ':') return false; p++;
                if (!value(depth + 1)) return false;
                lua_rawset(L, -3);
                ws(); if (p < e && *p == ',') { p++; continue; }
                if (p < e && *p == '}') { p++; return true; }
                return false;
            }
            return false;
        }
        if (*p == '[') {
            p++; lua_newtable(L); ws();
            int i = 1;
            if (p < e && *p == ']') { p++; return true; }
            while (p < e) {
                if (!value(depth + 1)) return false;
                lua_rawseti(L, -2, i++);
                ws(); if (p < e && *p == ',') { p++; continue; }
                if (p < e && *p == ']') { p++; return true; }
                return false;
            }
            return false;
        }
        if (*p == '"') return str();
        if (e - p >= 4 && std::strncmp(p, "true", 4) == 0) { p += 4; lua_pushboolean(L, 1); return true; }
        if (e - p >= 5 && std::strncmp(p, "false", 5) == 0) { p += 5; lua_pushboolean(L, 0); return true; }
        if (e - p >= 4 && std::strncmp(p, "null", 4) == 0) { p += 4; lua_pushboolean(L, 0); return true; }   // (a nil cannot be a table value)
        char* end = nullptr;
        double d = std::strtod(p, &end);
        if (end == p) return false;
        p = end; lua_pushnumber(L, d);
        return true;
    }
};
}  // namespace

int l_abReadJson(lua_State* L) {
    std::string file = S(L, 1);
    std::vector<uint8_t> bytes;
    ab::ReadLuaFile(P(L)->ResolveDataFile(file), bytes);
    if (bytes.empty()) { lua_pushnil(L); return 1; }
    int top = lua_gettop(L);
    JsonToLua j{L, (const char*)bytes.data(), (const char*)bytes.data() + bytes.size()};
    if (!j.value(0)) { lua_settop(L, top); P(L)->Print("abReadJson: could not read " + file); lua_pushnil(L); return 1; }
    return 1;
}

int l_abListFolder(lua_State* L) {
    std::vector<std::string> names = ab::ListFolder(S(L, 1));
    lua_newtable(L);
    for (size_t i = 0; i < names.size(); i++) { lua_pushstring(L, names[i].c_str()); lua_rawseti(L, -2, (int)i + 1); }
    return 1;
}
int l_nativeLoadLuaScript(lua_State* L) {
    lua_pushcfunction(L, l_requireFile);
    lua_pushvalue(L, 1);
    if (lua_pcall(L, 1, 0, 0) != 0) return 1;      // the error message
    return 0;
}

int l_loadLuaFileToObject(lua_State* L) {
    // loadLuaFileToObject(path, object, name): runs the file in a table of its own that falls back to
    // `object` for names it does not define, then stores that table as object[name]
    std::string path = S(L, 1);
    {   // v3.1: Seasons 4.1.0's dynamic assets need the phone's asset handler (createDynamicHandler): without it the game loads its images the usual way
        const char* dyn = "/dynamicassets.lua";
        size_t n = std::strlen(dyn);
        if (path.size() >= n && path.compare(path.size() - n, n, dyn) == 0) {
            PushEnv(L);
            lua_getfield(L, -1, "createDynamicHandler");
            bool none = lua_isnil(L, -1);
            lua_pop(L, 1);
            if (none) { lua_pushboolean(L, 0); lua_setfield(L, -2, "useDynamicAssets"); }
            lua_pop(L, 1);
            if (none) return 0;
        }
    }
    bool toObject = lua_istable(L, 2) && lua_isstring(L, 3);
    bool spaceBlocks = false;
    std::vector<uint8_t> bytes;
    int rc = 1;
    // Angry Birds Island HD (Hatchery) names its files from the data folder ("hatchery/scripts/..."); try that when the path does not exist as written
    bool found = ab::ReadLuaFile(path, bytes);
    if (!found) { std::string alt = P(L)->ResolveDataFile(path); if (alt != path) found = ab::ReadLuaFile(alt, bytes); }
    // the two ui components the Hatchery needs that 2.0.0's PC scripts do not have (CompoImage, InvisibleButton) are built in
    if (!found) {
        const struct { const char* file; const unsigned char* data; unsigned size; } builtIn[] = {
            {"ui_components/CompoImage.lua", kCompoImageLua, kCompoImageLuaSize},
            {"menus/editorjointPage.lua", kEditorJointPageLua, kEditorJointPageLuaSize},   // v3.1: Seasons 2.3.0's joint window, for the 1.6.x editors without one (joint_page.lua)
            {"menus/overlayPage.lua", kOverlayPageLua, kOverlayPageLuaSize},
            {"menus/page.lua", kPageLua, kPageLuaSize},
            {"menus/item.lua", kItemLua, kItemLuaSize},
            {"ui_components/InvisibleButton.lua", kInvisibleButtonLua, kInvisibleButtonLuaSize}};
        for (const auto& b : builtIn) {
            size_t n = std::strlen(b.file);
            if (path.size() >= n && path.compare(path.size() - n, n, b.file) == 0) { bytes.assign(b.data, b.data + b.size); found = true; }
        }
    }
    if (found) rc = luaL_loadbuffer(L, (const char*)bytes.data(), bytes.size(), ("@" + path).c_str());
    else lua_pushstring(L, ("cannot open " + path).c_str());
    if (rc == 0) {
        if (toObject) {
            if (*lua_tostring(L, 3) == 0) {
                lua_pushvalue(L, 2);                    // 2.0.0, name "": the file runs in the object itself
            } else {
                lua_newtable(L);                        // the file's table
                lua_newtable(L);                        // its metatable { __index = object }
                lua_pushvalue(L, 2);
                lua_setfield(L, -2, "__index");
                {   // v3.1: in Seasons 4.1.0 `this` is the object a file is loaded into (BlockScriptManager.lua loads BlockEvents.lua "into this" as
                    // `events`: falling back to the game's `this` replaced the game's own events table, and every level stopped at its first event)
                    PushEnv(L);
                    lua_getfield(L, -1, "abObjectThis");
                    const bool own = lua_toboolean(L, -1) != 0;
                    lua_pop(L, 2);
                    if (own) { lua_pushvalue(L, -2); lua_setfield(L, -3, "this"); }
                }
                if (std::strcmp(lua_tostring(L, 3), "Hatchery") == 0) {
                    // hatchery.lua loads the rest of the Hatchery (its UI files, ui components, events) "into this": for this file `this` is the
                    // file's own table, so everything it defines (hatchery, hatcheryEventManager, ui ...) is shared by those files and stays
                    // out of the game's globals
                    lua_pushvalue(L, -2);
                    lua_setfield(L, -3, "this");
                    // and the Hatchery is written for the iPad (its sheets, context menu and panels pick their layout from gamelua.deviceModel):
                    // its `gamelua` reads everything from the game's, except that the device is an iPad
                    luaL_loadstring(L, "local env = ...; return setmetatable({deviceModel = \"ipad\"}, {__index = env, __newindex = env})");
                    lua_pushvalue(L, 2);
                    lua_call(L, 1, 1);
                    lua_setfield(L, -3, "gamelua");
                }
                lua_setmetatable(L, -2);
                // an object without a metatable of its own falls back to the globals, so the menu files
                // (Angry Birds Rio) also find `gamelua`, `res` and the engine functions by bare name
                if (!lua_getmetatable(L, 2)) {
                    PushEnv(L);
                    if (!lua_rawequal(L, -1, 2)) {
                        lua_newtable(L);
                        lua_pushvalue(L, -2);
                        lua_setfield(L, -2, "__index");
                        lua_setmetatable(L, 2);
                    }
                    lua_pop(L, 1);
                } else lua_pop(L, 1);
                lua_pushvalue(L, -1);
                lua_setfield(L, 2, lua_tostring(L, 3)); // object[name] = the file's table
            }
            lua_setfenv(L, -2);
        } else if (lua_isstring(L, 2) && *lua_tostring(L, 2)) {
            // loadLuaFile(path, name): the file runs in a table of its own (names it does not define come from
            // the globals) and that table becomes the global `name`, e.g. cutscenes
            // Angry Birds Space loads each block file with loadLuaFile(path, "blockTable"): the definitions it lists are filed
            // under blockTable.blocks[definition] (as the Rio loader does); materials, damage factors, themes and groups also
            // become fields of blockTable
            const bool isBlocks = std::strcmp(lua_tostring(L, 2), "blockTable") == 0;
            PushEnv(L);                                 // the globals
            lua_newtable(L);                            // the file's table
            lua_newtable(L);
            lua_pushvalue(L, -3);
            lua_setfield(L, -2, "__index");
            lua_setmetatable(L, -2);
            if (!isBlocks) {
                lua_pushvalue(L, -1);
                lua_setfield(L, -3, lua_tostring(L, 2));    // globals[name] = the file's table
                static const char* kNested[] = {"materials", "damageFactors", "themes", "groups", "staticGroundCollisionSounds"};   // (the last: Stella reads blockTable.staticGroundCollisionSounds)
                for (const char* nn : kNested) if (std::strcmp(lua_tostring(L, 2), nn) == 0) {
                    lua_getfield(L, -2, "blockTable");
                    if (!lua_istable(L, -1)) {
                        lua_pop(L, 1);
                        lua_newtable(L);
                        lua_pushvalue(L, -1);
                        lua_setfield(L, -4, "blockTable");
                    }
                    lua_pushvalue(L, -2);
                    lua_setfield(L, -2, nn);
                    lua_pop(L, 1);
                }
            } else {
                lua_getfield(L, -2, "blockTable");
                if (!lua_istable(L, -1)) {
                    lua_pop(L, 1);
                    lua_newtable(L);
                    lua_pushvalue(L, -1);
                    lua_setfield(L, -4, "blockTable");
                }
                lua_getfield(L, -1, "blocks");
                if (!lua_istable(L, -1)) { lua_pop(L, 1); lua_newtable(L); lua_pushvalue(L, -1); lua_setfield(L, -3, "blocks"); }
                lua_pop(L, 2);
                // remember the file's table to file it after the run
                lua_pushvalue(L, -1);
                lua_setfield(L, LUA_REGISTRYINDEX, "ab.blockfile");
            }
            lua_remove(L, -2);
            lua_setfenv(L, -2);
            spaceBlocks = isBlocks;
        } else {
            PushEnv(L);
            lua_setfenv(L, -2);
        }
        rc = lua_pcall(L, 0, 0, 0);
        if (rc == 0 && toObject && *lua_tostring(L, 3) == 0 && path.size() >= 10 && path.compare(path.size() - 10, 10, "themes.lua") == 0) {
            // v3.1: Star Wars 1.0 (iPhone) writes filename = "themes.lua" into the themes table, and its editor start (createAssets with showEditor)
            // walks every entry as a theme; the plain string is not a theme
            lua_getfield(L, 2, "filename");
            bool str = lua_type(L, -1) == LUA_TSTRING;
            lua_pop(L, 1);
            if (str) { lua_pushnil(L); lua_setfield(L, 2, "filename"); }
        }
        if (rc == 0 && !std::getenv("AB_NOPOWERUPS") && path.size() >= 14 && path.compare(path.size() - 14, 14, "/game_conf.lua") == 0) {
            // v4.5: Classic 4.0.0 (PC) has the power-ups (PowerupManager, the in-game power-up bar, 5 of each to start with) but its
            // game_conf.lua leaves g_powerups_enabled off, as the PC build had no shop to buy them from: they are switched on here
            PushEnv(L);
            lua_getfield(L, -1, "g_powerups_enabled");
            const bool off = lua_isboolean(L, -1) && !lua_toboolean(L, -1);
            lua_pop(L, 1);
            lua_getfield(L, -1, "commonScriptPath");
            std::string common = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
            lua_pop(L, 1);
            std::vector<uint8_t> pm;
            if (off && !common.empty() && ab::ReadLuaFile(common + "/powerups/PowerupManager.lua", pm) && !pm.empty()) {
                lua_pushboolean(L, 1);
                lua_setfield(L, -2, "g_powerups_enabled");
                // (4.5) the store: with the power-ups on, the shop buttons open the game's own power-up shop (menus/shop), which needs the game's store code,
                // iap_new.lua, that gamelogic only loads with hasIaps. hasIaps is switched on and the store natives the mobile builds have are stood in for:
                // _G.Payment (iapInitPaymentProviders, getIapProducts, iapBuyItem, iapRestoreItems, iapHasPaymentProvider) and isIapEnabled(). There is
                // no payment: a purchase goes through at once, as a successful one does (PAYMENT_SUCCEEDED, 0), and the items are given.
                // AB_NOSHOP leaves hasIaps off; then a store that does nothing stands in for iap (initializeMenu calls iap.init()).
                std::vector<uint8_t> iapNew;
                const bool shop = !std::getenv("AB_NOSHOP") && ab::ReadLuaFile(common + "/iap_new.lua", iapNew) && !iapNew.empty();
                if (shop) {
                    static const char* payment =
                        "local env = ...\n"
                        "if env.isIapEnabled == nil then env.isIapEnabled = function() return env.iapEnabled == true end end\n"
                        "if _G.Payment ~= nil then return end\n"
                        "local P = {abStandIn = true}\n"
                        // (4.6) the store answers only with a network connection (isNetworkConnected, a real check): offline there is no store and a purchase fails, as on a phone without one
                        "local function online() return _G.type(env.isNetworkConnected) ~= 'function' or env.isNetworkConnected() == true end\n"
                        "P.iapInitPaymentProviders = function() if P.onPaymentProviderSelected and online() then P.onPaymentProviderSelected('store') end end\n"
                        "P.iapHasPaymentProvider = function() return online() end\n"
                        "P.getIapProducts = function()\n"
                        "  local t = {}\n"
                        "  for id, info in _G.pairs(_G.type(env.g_iap_item_info) == 'table' and env.g_iap_item_info or {}) do\n"
                        "    local usd = _G.type(info) == 'table' and _G.type(info.price) == 'table' and info.price.usd\n"
                        "    t[id] = {id = id, price = usd and _G.string.format('$%.2f', usd) or ''}\n"
                        "  end\n"
                        "  return t\n"
                        "end\n"
                        "P.iapBuyItem = function(id) if P.onPurchaseStatusChanged then P.onPurchaseStatusChanged(id, online() and 0 or 1) end end\n"
                        "P.iapRestoreItems = function() if P.onRestoreDone then P.onRestoreDone(true) end end\n"
                        "_G.Payment = P\n";
                    lua_pushboolean(L, 1);
                    lua_setfield(L, -2, "hasIaps");
                    if (luaL_loadstring(L, payment) == 0) {
                        lua_pushvalue(L, -2);
                        if (lua_pcall(L, 1, 0, 0) != 0) lua_pop(L, 1);
                    } else lua_pop(L, 1);
                } else {
                    lua_getfield(L, -1, "iap");
                    const bool noIap = lua_isnil(L, -1);
                    lua_pop(L, 1);
                    if (noIap && luaL_loadstring(L, "return setmetatable({abStandIn = true}, {__index = function() return function() end end})") == 0) {
                        if (lua_pcall(L, 0, 1, 0) == 0) lua_setfield(L, -2, "iap"); else lua_pop(L, 1);
                    }
                }
            }
            lua_pop(L, 1);
        }
        if (rc == 0 && spaceBlocks) {
            const char* filer =
                "local T, bt, env = ...\nlocal pairs, ipairs, type = _G.pairs, _G.ipairs, _G.type\n"
                "for k, v in pairs(T) do\n"
                "  if type(v) == 'number' then env[k] = v\n"
                "  elseif type(v) == 'table' then\n"
                "    for _, e in ipairs(v) do\n"
                "      if type(e) == 'table' and type(e.definition) == 'string' then bt.blocks[e.definition] = e end\n"
                "    end\n"
                "  end\n"
                "end\n"
                "if not bt.blocks.Ground then bt.blocks.Ground = {definition = 'Ground', type = 'box', sprite = '', texture = '', material = 'immovable'} end\n";
            if (luaL_loadstring(L, filer) == 0) {
                lua_getfield(L, LUA_REGISTRYINDEX, "ab.blockfile");
                PushEnv(L);
                lua_getfield(L, -1, "blockTable");
                lua_insert(L, -2);                      // T, blockTable, env
                if (lua_pcall(L, 3, 0, 0) != 0) { P(L)->Print(std::string("blockTable: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
            } else lua_pop(L, 1);
        }
        if (rc == 0) {
            // debug build: MainMenu.init / MainMenu.layout run with releaseBuild false (shows the 2.0.0 EDITOR button)
            lua_getfield(L, LUA_REGISTRYINDEX, "ab.view");
            PushEnv(L);
            lua_getfield(L, -1, "MainMenu");
            if (lua_istable(L, -1) && lua_istable(L, -3)) {
                for (const char* name : {"init", "layout"}) {
                    lua_pushstring(L, name);
                    lua_rawget(L, -2);
                    if (lua_isfunction(L, -1)) { lua_pushvalue(L, -4); lua_setfenv(L, -2); }
                    lua_pop(L, 1);
                }
            }
            lua_pop(L, 3);
            // debug build: the iPad scripts keep the star coins and stars, and the Hatchery state, in settingsWrapper; 2.0.0's PC copy lacks them
            const std::string sw = "settingsWrapper.lua";
            if (!std::getenv("AB_NODEBUGKEYS") && path.size() >= sw.size() && path.compare(path.size() - sw.size(), sw.size(), sw) == 0) {
                const char* wrapper =
                    "local sw = settingsWrapper or SettingsWrapper\n"
                    "if sw == nil then return end\n"
                    "if sw.getAvailableStarCoins == nil then\n"
                    "    function sw:getAvailableStarCoins() return settings.starCoins or 1000 end\n"
                    "    function sw:setAvailableStarCoins(val) settings.starCoins = val end\n"
                    "    function sw:getAvailableStars() return settings.stars or 1000 end\n"
                    "    function sw:setAvailableStars(val) settings.stars = val end\n"
                    "end\n"
                    "for _, name in _G.ipairs({\"setHatcheryLocalTime\", \"setHatcheryState\", \"setHatcheryLastSavedServerTime\"}) do\n"
                    "    if sw[name] == nil then\n"
                    "        local key = \"hatchery\" .. _G.string.sub(name, 12)\n"
                    "        sw[name] = function(self, value) settings[key] = value end\n"
                    "    end\n"
                    "end\n";
                if (luaL_loadstring(L, wrapper) == 0) {
                    PushEnv(L);
                    lua_setfenv(L, -2);
                    if (lua_pcall(L, 0, 0, 0) != 0) { P(L)->Print(std::string("settingsWrapper additions: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
                } else { P(L)->Print(std::string("settingsWrapper additions: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
            }
            // debug build: this copy of hatchery.lua has the WORLD_VIEW link commented out in init, but enter() still goes there
            const std::string hl = "hatchery/hatchery.lua";
            if (!std::getenv("AB_NODEBUGKEYS") && path.size() >= hl.size() && path.compare(path.size() - hl.size(), hl.size(), hl) == 0) {
                const char* link =
                    "local H = Hatchery\n"
                    "local init = H.init\n"
                    "function H.init(...)\n"
                    "    init(...)\n"
                    "    if H.hatchery:getLink(\"WORLD_VIEW\") == nil then\n"
                    "        H.hatchery:addLink(\"WORLD_VIEW\", H.WorldView:new())\n"
                    "        H.hatchery:getLink(\"WORLD_VIEW\"):setHatchery(H.hatchery)\n"
                    "    end\n"
                    "end\n";
                if (luaL_loadstring(L, link) == 0) {
                    PushEnv(L);
                    lua_setfenv(L, -2);
                    if (lua_pcall(L, 0, 0, 0) != 0) { P(L)->Print(std::string("hatchery link: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
                } else { P(L)->Print(std::string("hatchery link: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
            }
            // debug build: the Hatchery's shop log is drawn for the iPad's 1024 pixel wide screen; on a wider window its buttons are centred on the log
            const std::string wsp = "hatchery/scripts/UI/WorldSelectionPanel.lua";
            if (!std::getenv("AB_NODEBUGKEYS") && path.size() >= wsp.size() && path.compare(path.size() - wsp.size(), wsp.size(), wsp) == 0) {
                const char* shop =
                    "local relocate, layout = WorldSelectionPanel.relocateItemButtons, WorldSelectionPanel.layout\n"
                    "function WorldSelectionPanel:relocateItemButtons()\n"
                    "    relocate(self)\n"
                    "    local shift = (gamelua.screenWidth - 1024) * 0.5\n"
                    "    for _, button in _G.ipairs(self.objectButtons) do button.x = button.x - shift end\n"
                    "end\n"
                    "function WorldSelectionPanel:layout()\n"
                    "    layout(self)\n"
                    "    self:getChild(\"purchaseButton\").x = gamelua.screenWidth * 0.5 - 512 + 0.08 * 1024\n"
                    "end\n";
                if (luaL_loadstring(L, shop) == 0) {
                    lua_pushvalue(L, 2);
                    lua_setfenv(L, -2);
                    if (lua_pcall(L, 0, 0, 0) != 0) { P(L)->Print(std::string("shop layout: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
                } else { P(L)->Print(std::string("shop layout: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
            }
            // debug build: the iPad's in-game bird selector hangs its button at the screen's corner with an iPad-only sprite; here it sits after the
            // pause button (and the restart button next to it) and is only there while the pause button is
            const std::string bs = "hatchery/scripts/UI/BirdSelector.lua";
            if (!std::getenv("AB_NODEBUGKEYS") && path.size() >= bs.size() && path.compare(path.size() - bs.size(), bs.size(), bs) == 0) {
                const char* selector =
                    "local init, layout, update, draw = BirdSelector.init, BirdSelector.layout, BirdSelector.update, BirdSelector.draw\n"
                    "function BirdSelector:init()\n"
                    "    init(self)\n"
                    "    local button = self:getChild(\"button\")\n"
                    "    self.hiddenYPos = -250\n"
                    "    if self.state == \"HIDDEN\" then self.y = self.hiddenYPos end\n"
                    "    if _G.res.getSpriteBounds(\"\", button.image) == 0 then button:setImage(\"H_GAME_OBJECT_EGG_1\") end\n"
                    "    button.scaleX = 0.75\n"
                    "    button.scaleY = 0.75\n"
                    "end\n"
                    "function BirdSelector:layout()\n"
                    "    layout(self)\n"
                    "    local button = self:getChild(\"button\")\n"
                    "    local hud = gamelua.menuManager.currentRoot\n"
                    "    local pause = hud and hud.name == \"gameHud\" and hud:getChild(\"pauseButton\")\n"
                    "    local restart = pause and hud:getChild(\"restart_button\")\n"
                    "    local x, y = 113, -53\n"
                    "    if pause then\n"
                    "        y = pause.y\n"
                    "        x = pause.x + 2 * ((restart and restart.x or pause.x + 104) - pause.x)\n"
                    "    end\n"
                    "    button.x = x - self.x\n"
                    "    button.y = y - self.y + 50\n"
                    "end\n"
                    "function BirdSelector:draw(x, y)\n"
                    "    draw(self, x, y)\n"
                    "end\n"
                    "local addDot = gamelua.addToTrajectory\n"
                    "function gamelua.addToTrajectory(i, x, y)   -- the first dot of a Hatchery bird's shot sets that bird's trail, as the iPad's launch code does\n"
                    "    local bird = i == 1 and gamelua.flyingBird or (gamelua.otherBirds and gamelua.otherBirds[i - 1] and gamelua.objects.world[gamelua.otherBirds[i - 1]])\n"
                    "    if bird and bird.hatcheryBird and bird.hatcheryBird.getTrajectorySprites then\n"
                    "        setCustomTrajectorySprites(bird.hatcheryBird:getTrajectorySprites())\n"
                    "    end\n"
                    "    addDot(i, x, y)\n"
                    "end\n"
                    "local eagle = gamelua.startMightyEagleFromHatchery\n"
                    "function gamelua.startMightyEagleFromHatchery()\n"
                    "    if gamelua.eagleBaitLaunched == true or gamelua.eagleUsedInCurrentLevel == true then return end   -- the eagle comes once per level, like retail\n"
                    "    -- the bench's eagle button works on the PC build (isEagleEnabled is false there) and without the eagle having been bought\n"
                    "    for name, fill in _G.pairs({\n"
                    "        MightyEagleBird = {sprite = \"BIRD_MIGHTY_EAGLE_MOTION\", spriteFlying = \"BIRD_MIGHTY_EAGLE_RADIAL\", spriteScore = \"BIRD_MIGHTY_EAGLE_RADIAL\",\n"
                    "                           type = \"circle\", friction = 0.1, allowRoll = true, density = 100, strength = 60000},\n"
                    "        BaitSardine = {sprite = \"BAIT_SARDINE\", spriteScore = \"BAIT_SARDINE\", allowRoll = true, density = 1, strength = 1}}) do\n"
                    "        local block = gamelua.blockTable.blocks[name]   -- the PC data's blocks lack what the iPad's blocks.lua gives the eagle and the sardine\n"
                    "        for field, value in _G.pairs(fill) do if block[field] == nil then block[field] = value end end\n"
                    "    end\n"
                    "    local enabled = gamelua.isEagleEnabled\n"
                    "    gamelua.isEagleEnabled = function() return true end\n"
                    "    eagle()\n"
                    "    gamelua.isEagleEnabled = enabled\n"
                    "end\n"
                    "function BirdSelector:update(dt, time)\n"
                    "    update(self, dt, time)\n"
                    "    if self.state == \"HIDDEN\" then\n"
                    "        local hud = gamelua.menuManager.currentRoot\n"
                    "        local pause = hud and hud.name == \"gameHud\" and hud:getChild(\"pauseButton\")\n"
                    "        self:getChild(\"button\").visible = pause ~= nil and pause ~= false and pause.visible == true and gamelua.eagleBaitLaunched ~= true\n"
                    "    end\n"
                    "    local hud = gamelua.menuManager.currentRoot\n"
                    "    local restart = hud and hud.name == \"gameHud\" and hud:getChild(\"restart_button\")\n"
                    "    if restart then   -- the restart button sits between the pause button and this one\n"
                    "        local pause = hud:getChild(\"pauseButton\")\n"
                    "        restart.x, restart.y = pause.x + 164.5, pause.y + 62\n"
                    "    end\n"
                    "end\n";
                if (luaL_loadstring(L, selector) == 0) {
                    lua_pushvalue(L, 2);
                    lua_setfenv(L, -2);
                    if (lua_pcall(L, 0, 0, 0) != 0) { P(L)->Print(std::string("bird selector: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
                } else { P(L)->Print(std::string("bird selector: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
            }
            // debug build: the iPad's ChallengePage.lua calls ChallengeFrame:storeViewedChallenges() on entry, but the function is inside a comment there
            const std::string cp = "challenges/ChallengePage.lua";
            if (!std::getenv("AB_NODEBUGKEYS") && path.size() >= cp.size() && path.compare(path.size() - cp.size(), cp.size(), cp) == 0) {
                const char* store = "if ChallengeFrame and ChallengeFrame.storeViewedChallenges == nil then function ChallengeFrame:storeViewedChallenges() end end\n";
                if (luaL_loadstring(L, store) == 0) {
                    PushEnv(L);
                    lua_setfenv(L, -2);
                    if (lua_pcall(L, 0, 0, 0) != 0) { P(L)->Print(std::string("challenge page: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
                } else { P(L)->Print(std::string("challenge page: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
            }
            // debug build: the Challenges badge and the Hatchery button of the episode selection are drawn with the iPad's (larger) sprites; they are
            // made smaller and moved apart so they do not overlap each other or the first episode
            const std::string es = "menus/episode_selection.lua";
            if (!std::getenv("AB_NODEBUGKEYS") && path.size() >= es.size() && path.compare(path.size() - es.size(), es.size(), es) == 0) {
                const char* episodes =
                    "local layout = EpisodeScrollFrame.layout\n"
                    "function EpisodeScrollFrame:layout()\n"
                    "    layout(self)\n"
                    "    local challenge, hatchery = self:getChild(\"challengeButton\"), self:getChild(\"hatcheryButton\")\n"
                    "    if challenge then challenge.scaleX = 0.75; challenge.scaleY = 0.75; challenge.x = challenge.x + 20 end\n"
                    "    if hatchery then hatchery.scaleX = 0.65; hatchery.scaleY = 0.65; hatchery.x = hatchery.x + 35 end\n"
                    "end\n";
                if (luaL_loadstring(L, episodes) == 0) {
                    PushEnv(L);
                    lua_setfenv(L, -2);
                    if (lua_pcall(L, 0, 0, 0) != 0) { P(L)->Print(std::string("episode selection: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
                } else { P(L)->Print(std::string("episode selection: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
            }
            // debug build: the buttons of the iPad's BuyStarsDialog are empty planks (the amounts were drawn by the App Store layer); the amounts are written on them
            const std::string bsd = "UI/BuyStarsDialog.lua";
            if (!std::getenv("AB_NODEBUGKEYS") && path.size() >= bsd.size() && path.compare(path.size() - bsd.size(), bsd.size(), bsd) == 0) {
                const char* amounts =
                    "local init, layout = BuyStarsDialog.init, BuyStarsDialog.layout\n"
                    "function BuyStarsDialog:init()\n"
                    "    init(self)\n"
                    "    for _, v in _G.pairs(self.packages) do\n"
                    "        local amount = ui.Text:new()\n"
                    "        amount.name = \"amount\" .. v\n"
                    "        amount.hanchor = \"HCENTER\"\n"
                    "        amount.vanchor = \"VCENTER\"\n"
                    "        amount.text = \"\" .. v\n"
                    "        self:addChild(amount)\n"
                    "    end\n"
                    "end\n"
                    "function BuyStarsDialog:layout()\n"
                    "    layout(self)\n"
                    "    for _, v in _G.pairs(self.packages) do\n"
                    "        local button, amount = self:getChild(\"packageButton\" .. v), self:getChild(\"amount\" .. v)\n"
                    "        amount.x, amount.y = button.x, button.y\n"
                    "    end\n"
                    "end\n";
                if (luaL_loadstring(L, amounts) == 0) {
                    lua_pushvalue(L, 2);
                    lua_setfenv(L, -2);
                    if (lua_pcall(L, 0, 0, 0) != 0) { P(L)->Print(std::string("buy stars: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
                } else { P(L)->Print(std::string("buy stars: ") + lua_tostring(L, -1)); lua_pop(L, 1); }
            }
            // debug build: options.lua has just switched Hatchery and Challenges off; they come back on when their scripts are in the data
            // folder (hatchery/hatchery.lua and scripts/challenges/challenges.lua, taken from the iPad version)
            const std::string opt = "options.lua";
            if (path.size() >= opt.size() && path.compare(path.size() - opt.size(), opt.size(), opt) == 0) {
                bool debug = !std::getenv("AB_NODEBUGKEYS");   // the same switch as the debug keys (script_host.cpp)
                std::vector<uint8_t> probe;
                std::string dir = path.substr(0, path.size() - opt.size());
                const char* flags[] = {"g_hatcheryEnabled", "g_challengesEnabled"};
                std::string files[] = {"hatchery/hatchery.lua", dir + "challenges/challenges.lua"};
                for (int i = 0; i < 2 && debug; i++) {
                    bool have = ab::ReadLuaFile(files[i], probe);
                    if (!have) { std::string alt = P(L)->ResolveDataFile(files[i]); have = alt != files[i] && ab::ReadLuaFile(alt, probe); }
                    if (!have) continue;
                    PushEnv(L);
                    lua_pushboolean(L, 1);
                    lua_setfield(L, -2, flags[i]);
                    lua_pop(L, 1);
                    if (i == 0) {   // the iPad gamelogic switches the in-game bird selector on next to g_hatcheryEnabled
                        PushEnv(L);
                        lua_pushboolean(L, 1);
                        lua_setfield(L, -2, "g_hatcheryEnableBirdSelector");
                        lua_pop(L, 1);
                    }
                    P(L)->Print(std::string("debug build: ") + flags[i] + " on");
                }
            }
        }
    }
    if (rc != 0) {
        static std::set<std::string> told;      // v3.1: a file the game asks for again and again (the QA page of Space on the iPhone, which the retail game does not ship) is reported once; QAPage.lua only on request
        if (told.insert(path).second && path.find("QAPage.lua") == std::string::npos)
            P(L)->Print("loadLuaFileToObject failed: " + path + ": " + std::string(lua_tostring(L, -1)));
        lua_pop(L, 1);
    }
    return 0;
}

// ---- files
// blocks.lua / particles.lua are re-read on every loadLevel so the tables start fresh
void ReloadTable(lua_State* L, const char* name, const char* file) {
    PushEnv(L);
    lua_getfield(L, -1, "scriptPath");
    std::string path = std::string(lua_isstring(L, -1) ? lua_tostring(L, -1) : "scripts") + file;
    lua_pop(L, 2);
    std::string err;
    if (!ab::LoadTableFile(L, name, path, &err, false)) P(L)->Print("loadLevel: " + err);
}

// Angry Birds Rio has no blocks.lua: the exe's loadLevel reads materials, damage factors, pigs, level goals, score
// objects, birds and the blocks_*.lua files, the last ones all into blockTable, then themes and groups.
bool HasSingleBlocksFile(lua_State* L) {
    PushEnv(L);
    lua_getfield(L, -1, "scriptPath");
    std::string path = std::string(lua_isstring(L, -1) ? lua_tostring(L, -1) : "scripts") + "/blocks.lua";
    lua_pop(L, 2);
    std::vector<uint8_t> bytes;
    return ab::ReadLuaFile(path, bytes) && !bytes.empty();
}

// Angry Birds Space (PC): its scripts load the block files themselves (loadBlockData -> loadLuaFile), so the engine keeps its hands off
bool IsSpaceData(lua_State* L) {
    PushEnv(L);
    lua_getfield(L, -1, "scriptPath");
    std::string path = std::string(lua_isstring(L, -1) ? lua_tostring(L, -1) : "scripts") + "/blocks_planets.lua";
    lua_pop(L, 2);
    std::vector<uint8_t> bytes;
    return ab::ReadLuaFile(path, bytes) && !bytes.empty();
}

void ReloadAllTables(lua_State* L) {
    if (IsSpaceData(L)) return;
    {   // (4.6) Angry Birds 8.0.3 builds blockTable itself for each mode (ModeSystem: AdventureMode, MuseumMode), so the engine leaves it alone
        PushEnv(L);
        lua_getfield(L, -1, "ModeSystem");
        const bool modes = lua_istable(L, -1);
        lua_pop(L, 2);
        if (modes) return;
    }
    {   // v3.1: Angry Birds Stella loads its own block, material and theme files (scripts/definitions/, game_init.lua)
        PushEnv(L);
        lua_getfield(L, -1, "scriptPath");
        std::string path = std::string(lua_isstring(L, -1) ? lua_tostring(L, -1) : "scripts") + "/definitions/worldAttributes.lua";
        lua_pop(L, 2);
        std::vector<uint8_t> bytes;
        if (ab::ReadLuaFile(path, bytes) && !bytes.empty()) return;
    }
    if (HasSingleBlocksFile(L)) {
        ReloadTable(L, "blockTable", "/blocks.lua");
        ReloadTable(L, "particleTable", "/particles.lua");
        return;
    }
    ab::LoadRioTables(L);
}


// loadLevel(file) (0x40d2c0): the level file runs in a fresh, empty environment table; that table
// becomes the global `loadedObjects`. A level that cannot be read leaves loadedObjects nil, which
// the scripts handle ("level was not found").
void ResetSavedObjectColors(lua_State* L);
int l_loadLevel(lua_State* L) {
    ResetSavedObjectColors(L);   // object colours belong to the level's objects: a new level (or a restart, same names) starts without them
    std::string file = S(L, 1);
    P(L)->BeginLevelLoad();
    ReloadAllTables(L);

    bool ok = false;
    lua_newtable(L);                                    // the level's environment
    if (file.size() < 4 || file.compare(file.size() - 4, 4, ".lua") != 0) file += ".lua";   // the scripts leave it off
    std::string path = P(L)->ResolveDataFile(file);
    // The exe decrypts the file (AES-256-CBC) before running it; a plain-text level is used as it is.
    std::vector<uint8_t> bytes;
    int loaded = 1;
    std::string loadError = "No such file or directory";
    if (file.find(".temp") == std::string::npos || !P(L)->FindSavedLevel(file, bytes)) ab::ReadLuaFile(path, bytes);   // the editor's TAB copy comes from memory
    if (bytes.empty() && file.find(".temp") == std::string::npos) {
        // v3.0: the level is not in the folder that was asked for (the editor lists the Lite levels under levels/pack1, the iPhone Lite game keeps them in
        // levels/packLite): the other level folders beside it are tried with the same file name
        size_t cut = file.find_last_of("/\\");
        size_t cut2 = cut == std::string::npos || cut == 0 ? std::string::npos : file.find_last_of("/\\", cut - 1);
        if (cut != std::string::npos && cut2 != std::string::npos) {
            const std::string root = file.substr(0, cut2 + 1), name = file.substr(cut + 1);
            for (const char* pack : {"packLite", "pack1", "pack2", "pack3", "pack4", "pack5", "pack6", "pack7", "pack8", "pack9", "packFull", "packSeasons", "pack"}) {
                std::string alt = P(L)->ResolveDataFile(root + pack + "/" + name);
                if (alt == path) continue;
                ab::ReadLuaFile(alt, bytes);
                if (!bytes.empty()) { path = alt; break; }
            }
        }
    }
    if (const char* dump = std::getenv("AB_DUMPLEVEL")) { if (FILE* f = std::fopen((std::string(dump) + "." + file.substr(file.find_last_of("/\\") + 1)).c_str(), "wb")) { std::fwrite(bytes.data(), 1, bytes.size(), f); std::fclose(f); } }   // debug: the decrypted level text
    if (!bytes.empty()) {
        loaded = luaL_loadbuffer(L, (const char*)bytes.data(), bytes.size(), path.c_str());
        if (loaded != 0) { loadError = lua_tostring(L, -1); lua_pop(L, 1); }
    }
    if (loaded == 0) {
        lua_pushvalue(L, -2);
        lua_setfenv(L, -2);
        // Seasons 4.x data files (blocks.lua) read the game's `gamelua` table; reading it does not add it to the table the file fills
        if (!lua_getmetatable(L, -2)) {
            lua_newtable(L);
            luaL_loadstring(L, "local g = ...; return function(t, k) if k == 'gamelua' then return g end end");
            lua_getfield(L, LUA_REGISTRYINDEX, "ab.env"); lua_getfield(L, -1, "gamelua"); lua_remove(L, -2);
            lua_call(L, 1, 1);
            lua_setfield(L, -2, "__index");
            lua_setmetatable(L, -3);
        } else lua_pop(L, 1);
        if (lua_pcall(L, 0, 0, 0) == 0) ok = true;
        else { P(L)->Print("loadLevel: " + std::string(lua_tostring(L, -1))); lua_pop(L, 1); }
    } else {
        P(L)->Print("loadLevel: cannot read " + path + ": " + loadError);
    }
    if (!ok) { lua_pop(L, 1); lua_pushnil(L); }
    else {
        // Space (0x486b00 / 0x486c50): the gravity force multiplier of the world is the level's own `gravityForceMultiplier` when the file has one
        // (1 in some levels), otherwise the global `defaultGravityForceMultiplier` of worldAttributes.lua (4). Without this every level pulled with 4.
        float gm = 0; bool haveGm = false;
        lua_getfield(L, -1, "gravityForceMultiplier");
        if (lua_isnumber(L, -1)) { gm = (float)lua_tonumber(L, -1); haveGm = true; }
        lua_pop(L, 1);
        if (!haveGm) {
            PushEnv(L);
            lua_getfield(L, -1, "defaultGravityForceMultiplier");
            if (lua_isnumber(L, -1)) { gm = (float)lua_tonumber(L, -1); haveGm = true; }
            lua_pop(L, 2);
        }
        if (haveGm) { float r = 0; P(L)->BodyCommand("", 8, gm, r); }
        // v3.1: a level's own `worldGravity` (the editor's G keys write it) is the world gravity the level plays with, in the games whose scripts do not read it themselves
        lua_getfield(L, -1, "worldGravity");
        if (lua_isnumber(L, -1)) P(L)->SetWorldGravity(0, (float)lua_tonumber(L, -1));
        lua_pop(L, 1);
        // The scripts empty loadedObjects once they have taken what they use. The editor's saveLevel writes back what the file
        // held that no script keeps (trainCarts, weather...), so the top-level entries stay in the registry.
        lua_newtable(L);
        lua_pushnil(L);
        while (lua_next(L, -3)) {
            lua_pushvalue(L, -2);
            lua_pushvalue(L, -2);
            lua_settable(L, -5);
            lua_pop(L, 1);
        }
        lua_setfield(L, LUA_REGISTRYINDEX, "ab.lastLevel");
    }
    PushEnv(L);
    lua_pushvalue(L, -2);
    lua_setfield(L, -2, "loadedObjects");
    lua_pop(L, 2);
    P(L)->EndLevelLoad();
    lua_pushboolean(L, ok);
    SaveStatesLevelLoaded(L, file);
    EmitHook(L, "levelLoaded", file.c_str());
    return 1;
}
// loadLevelEditor(file) (Seasons, 0x40db30): the editor asks for the plain-text copy of a level before it runs loadLevelInternal.
// ReadLuaFile already takes plain and encrypted levels alike, so all that is left is to report a level that is missing.
int l_loadLevelEditor(lua_State* L) {
    std::string file = S(L, 1);
    if (file.size() < 4 || file.compare(file.size() - 4, 4, ".lua") != 0) file += ".lua";
    std::vector<uint8_t> bytes;
    ab::ReadLuaFile(P(L)->ResolveDataFile(file), bytes);
    if (bytes.empty()) P(L)->Print("loadLevelEditor: cannot read " + P(L)->ResolveDataFile(file));
    lua_pushboolean(L, !bytes.empty());
    return 1;
}
int l_saveLevel(lua_State* L) { P(L)->SaveLevel(S(L, 1)); return 0; }
// saveLevelForReload(name) (Space, 0x46b850): the level as it is now (live positions and angles, what the player has destroyed) is saved under `name` and kept as
// objects.previousLevel, the table loadLevelInternal takes as the level when the player comes back from an eggsteroid or a bonus level (it is `loadedObjects` then).
int l_saveLevelForReload(lua_State* L) {
    std::string name = S(L, 1);
    P(L)->SaveLevel(name);
    std::string file = name;
    if (file.size() < 4 || file.compare(file.size() - 4, 4, ".lua") != 0) file += ".lua";
    std::vector<uint8_t> bytes;
    PushEnv(L);
    lua_getfield(L, -1, "objects");
    int objects = lua_gettop(L);
    if (lua_istable(L, objects) && P(L)->FindSavedLevel(file, bytes) && !bytes.empty()) {
        lua_newtable(L);                                    // the level's environment, as loadLevel makes it
        if (luaL_loadbuffer(L, (const char*)bytes.data(), bytes.size(), file.c_str()) == 0) {
            lua_pushvalue(L, -2);
            lua_setfenv(L, -2);
            if (lua_pcall(L, 0, 0, 0) != 0) { P(L)->Print("saveLevelForReload: " + std::string(lua_tostring(L, -1))); lua_pop(L, 1); lua_newtable(L); lua_replace(L, -2); }
        } else { P(L)->Print("saveLevelForReload: " + std::string(lua_tostring(L, -1))); lua_pop(L, 1); }
        // The saved text holds what the physics knows (name, definition, position, angle). What the script keeps about an object (the radius, size and
        // vertices it was created with, a planet's forces and filters) is put back from the live table, so the level loads again as it was made.
        {
            int prev = lua_gettop(L);
            lua_getfield(L, prev, "world");
            lua_getfield(L, objects, "world");
            int live = lua_gettop(L), saved = live - 1;
            static const char* keep[] = {"radius", "width", "height", "scaleX", "scaleY", "scale", "vertices", "gravitationMinForce", "gravitationMaxForce",
                                         "forceAngle", "gravityCollisionMask", "gravityFilterCategory"};
            if (lua_istable(L, saved) && lua_istable(L, live)) {
                lua_pushnil(L);
                while (lua_next(L, saved)) {
                    if (lua_istable(L, -1) && lua_type(L, -2) == LUA_TSTRING) {
                        int entry = lua_gettop(L);
                        lua_pushvalue(L, entry - 1);
                        lua_gettable(L, live);
                        if (lua_istable(L, -1)) {
                            int src = lua_gettop(L);
                            for (const char* k : keep) {
                                lua_getfield(L, entry, k);
                                bool missing = lua_isnil(L, -1);
                                lua_pop(L, 1);
                                if (!missing) continue;
                                lua_getfield(L, src, k);
                                if (lua_isnumber(L, -1) || lua_istable(L, -1) || lua_isstring(L, -1)) lua_setfield(L, entry, k); else lua_pop(L, 1);
                            }
                        }
                        lua_pop(L, 1);
                    }
                    lua_pop(L, 1);
                }
            }
            lua_settop(L, prev);
        }
        lua_setfield(L, objects, "previousLevel");
    } else if (lua_istable(L, objects)) {
        lua_newtable(L);
        lua_setfield(L, objects, "previousLevel");
    }
    lua_settop(L, 0);
    return 0;
}
int l_createDirectory(lua_State* L) { P(L)->CreateDirectory(S(L, 1)); return 0; }
int l_checkDirectory(lua_State* L) { lua_pushboolean(L, P(L)->CheckDirectory(S(L, 1))); return 1; }
int l_checkForLuaFile(lua_State* L) { lua_pushboolean(L, P(L)->CheckForLuaFile(S(L, 1))); return 1; }

// Writes `value` (on top of the stack) as Lua source.
void Serialize(lua_State* L, std::string& out, int depth) {
    switch (lua_type(L, -1)) {
        case LUA_TNUMBER: {   // NaN is saved as nil (Windows prints it as -nan(ind), which made the whole file unreadable: Friends 2.0.0 lost its progress); infinity as 1e999
            double v = (double)lua_tonumber(L, -1);
            if (v != v) { out += "nil"; break; }
            if (v > 1e308 || v < -1e308) { out += v > 0 ? "1e999" : "-1e999"; break; }
            char b[64]; std::snprintf(b, sizeof b, "%.9g", v); out += b; break; }
        case LUA_TBOOLEAN: out += lua_toboolean(L, -1) ? "true" : "false"; break;
        case LUA_TSTRING: {
            size_t len; const char* s = lua_tolstring(L, -1, &len);
            out += '"';
            for (size_t i = 0; i < len; i++) {
                unsigned char c = (unsigned char)s[i];
                if (c == '"' || c == '\\') { out += '\\'; out += (char)c; }
                else if (c == '\n') out += "\\n";
                else if (c == '\r') out += "\\r";
                else if (c < 32) { char b[8]; std::snprintf(b, sizeof b, "\\%03d", c); out += b; }
                else out += (char)c;
            }
            out += '"';
            break;
        }
        case LUA_TTABLE: {
            if (depth > 32) { out += "nil"; break; }
            out += "{";
            lua_pushnil(L);
            while (lua_next(L, -2) != 0) {
                int kt = lua_type(L, -2), vt = lua_type(L, -1);
                if ((kt == LUA_TSTRING || (kt == LUA_TNUMBER && lua_tonumber(L, -2) == lua_tonumber(L, -2))) &&
                    (vt == LUA_TNUMBER || vt == LUA_TBOOLEAN || vt == LUA_TSTRING || vt == LUA_TTABLE)) {
                    out += "[";
                    lua_pushvalue(L, -2);          // copy the key so lua_next keeps working
                    Serialize(L, out, depth + 1);
                    lua_pop(L, 1);
                    out += "]=";
                    Serialize(L, out, depth + 1);
                    out += ",";
                }
                lua_pop(L, 1);
            }
            out += "}";
            break;
        }
        default: out += "nil"; break;
    }
}

bool IsSpaceData(lua_State* L);
// saveLuaFile(fileName, tableName, appData): writes `tableName = <global tableName>` to fileName
int SaveLuaFileImpl(lua_State* L, const std::string& file, const std::string& name, bool appData) {
    PushEnv(L);
    lua_getfield(L, -1, name.c_str());
    lua_remove(L, -2);
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return 0; }
    std::string path = P(L)->ResolveUserFile(file, appData);
    // an existing original file stays in its format: one `key = value` line per entry, encrypted if it was
    // (some originals are not encrypted: their text starts with an entry, not with `tableName = {`)
    std::string old;
    bool encrypted = false;
    const char* saveKey = ab::kSaveKey;
    ab::SetSaveFamilySpace(IsSpaceData(L));
    ab::ReadSaveFile(path, old, encrypted, &saveKey);   // 1.x, Seasons and Space saves have their own keys
    static int isSpace = -1, isStarWars = -1;
    if (isSpace < 0) {
        isSpace = IsSpaceData(L) ? 1 : 0;
        std::vector<uint8_t> probe;      // the Star Wars scripts have blocks_tatooine.lua; its save files have a key of their own
        PushEnv(L); lua_getfield(L, -1, "scriptPath");
        std::string sp = std::string(lua_isstring(L, -1) ? lua_tostring(L, -1) : "scripts") + "/blocks_tatooine.lua";
        lua_pop(L, 2);
        isStarWars = (ab::ReadLuaFile(sp, probe) && !probe.empty()) ? 1 : 0;
    }
    // Angry Birds Space and Star Wars: every save is encrypted with the game's own key (0x496180 in Space); the table is written one entry per line, which for settings is `root = {...}`
    if (isSpace) { encrypted = true; saveKey = isStarWars ? ab::kStarWarsSaveKey : ab::kSpaceSaveKey; }
    size_t start = old.find_first_not_of(" \t\r\n");
    bool original = encrypted || (start != std::string::npos && old.compare(start, name.size() + 3, name + " = ") != 0);
    std::string text;
    lua_getfield(L, -1, "root");
    bool hasRoot = isSpace && lua_istable(L, -1);
    if (!hasRoot) lua_pop(L, 1);
    if (hasRoot) {                                      // Space: settings.root and friends are the whole file, written as `root = {...}`
        text = "root = ";
        Serialize(L, text, 0);
        text += "\n";
        lua_pop(L, 1);
    } else if (original) {
        lua_pushnil(L);
        while (lua_next(L, -2)) {
            if (lua_type(L, -2) == LUA_TSTRING) {
                text += lua_tostring(L, -2);
                text += " = ";
                Serialize(L, text, 0);
                text += "\n";
            }
            lua_pop(L, 1);
        }
    } else {
        text = name + " = ";
        Serialize(L, text, 0);
        text += "\n";
    }
    lua_pop(L, 1);
    std::vector<uint8_t> bytes(text.begin(), text.end());
    if (original) {
        std::string backup = path + ".original-backup";        // the first overwrite keeps the file the game wrote
        if (FILE* b = std::fopen(backup.c_str(), "rb")) std::fclose(b);
        else if (FILE* in = std::fopen(path.c_str(), "rb")) {
            if (FILE* b = std::fopen(backup.c_str(), "wb")) {
                int c;
                while ((c = std::fgetc(in)) != EOF) std::fputc(c, b);
                std::fclose(b);
            }
            std::fclose(in);
        }
        if (encrypted) {
            std::vector<uint8_t> enc;
            ab::AesEncryptCbc((const uint8_t*)saveKey, bytes, enc);
            bytes = enc;
        }
    }
    if (!ab::WriteFileSafely(path, bytes)) P(L)->Print("saveLuaFile: cannot write " + path);
    return 0;
}
int l_saveLuaFile(lua_State* L) { return SaveLuaFileImpl(L, S(L, 1), S(L, 2), B(L, 3)); }
// savePersistentLuaFile(fileName, tableName): the same file in the user data (highscores.lua, bi_data.lua)
int l_savePersistentLuaFile(lua_State* L) { return SaveLuaFileImpl(L, S(L, 1), S(L, 2), true); }

// Hatchery: the saved world (tileMapSave.lua) and egg sprite list (savedEggSprites.lua) are files in the user data written by saveLuaFile
int l_checkForPersistentFile(lua_State* L) {
    std::string path = P(L)->ResolveUserFile(S(L, 1), true);
    FILE* f = std::fopen(path.c_str(), "rb");
    if (f) std::fclose(f);
    lua_pushboolean(L, f != nullptr);
    return 1;
}
// returns the table the file defines (`name = { ... }`)
int l_loadPersistentFileWrapper(lua_State* L) {
    std::string path = P(L)->ResolveUserFile(S(L, 1), true), text;
    bool encrypted = false;
    const char* key = ab::kSaveKey;
    if (!ab::ReadSaveFile(path, text, encrypted, &key) || luaL_loadbuffer(L, text.data(), text.size(), ("@" + path).c_str()) != 0) {
        if (lua_gettop(L) > 1 && lua_isstring(L, -1)) P(L)->Print("loadPersistentFileWrapper: " + std::string(lua_tostring(L, -1)));
        lua_settop(L, 0);
        lua_pushnil(L);
        return 1;
    }
    lua_newtable(L);                                   // the file's own globals
    lua_pushvalue(L, -1);
    lua_setfenv(L, -3);
    int fenv = lua_gettop(L);
    lua_pushvalue(L, 2);
    if (lua_pcall(L, 0, 0, 0) != 0) {
        lua_settop(L, 0);
        lua_pushnil(L);
        return 1;
    }
    lua_pushnil(L);
    while (lua_next(L, fenv)) {
        if (lua_istable(L, -1)) { lua_remove(L, -2); lua_remove(L, fenv); return 1; }
        lua_pop(L, 1);
    }
    lua_pushnil(L);
    return 1;
}

// Hatchery egg painter canvas
int l_initializePainter(lua_State* L) { P(L)->CanvasInit((int)N(L, 2), (int)N(L, 3)); return 0; }
int l_clearCanvas(lua_State* L) { P(L)->CanvasClear(N(L, 1), N(L, 2), N(L, 3), N(L, 4)); return 0; }
int l_paintToCanvas(lua_State* L) { P(L)->CanvasPaint(S(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5)); return 0; }
int l_drawCanvasWithMask(lua_State* L) { P(L)->CanvasDraw(S(L, 3)); return 0; }
int l_getDominantCanvasColors(lua_State* L) {
    std::string first, second;
    P(L)->CanvasDominant(first, second);
    lua_pushstring(L, first.c_str());
    lua_pushstring(L, second.c_str());
    return 2;
}
int l_createSpriteFromCanvas(lua_State* L) { lua_pushboolean(L, P(L)->CanvasMakeSprite(S(L, 1), (int)N(L, 2), (int)N(L, 3), (int)N(L, 4), (int)N(L, 5), B(L, 6), S(L, 7))); return 1; }
// setupCompoObject(name, items, scale): items = { {sprite=, x=, y=, scale=, angle=}, ... }
int l_setupCompoObject(lua_State* L) {
    std::vector<Platform::CompoItem> items;
    if (lua_istable(L, 2)) {
        int n = (int)lua_objlen(L, 2);
        for (int i = 1; i <= n; i++) {
            lua_rawgeti(L, 2, i);
            if (lua_istable(L, -1)) {
                Platform::CompoItem item;
                lua_getfield(L, -1, "sprite"); if (lua_isstring(L, -1)) item.sprite = lua_tostring(L, -1); lua_pop(L, 1);
                lua_getfield(L, -1, "x"); if (lua_isnumber(L, -1)) item.x = (float)lua_tonumber(L, -1); lua_pop(L, 1);
                lua_getfield(L, -1, "y"); if (lua_isnumber(L, -1)) item.y = (float)lua_tonumber(L, -1); lua_pop(L, 1);
                lua_getfield(L, -1, "scale"); if (lua_isnumber(L, -1)) item.scale = (float)lua_tonumber(L, -1); lua_pop(L, 1);
                lua_getfield(L, -1, "angle"); if (lua_isnumber(L, -1)) item.angle = (float)lua_tonumber(L, -1); lua_pop(L, 1);
                items.push_back(item);
            }
            lua_pop(L, 1);
        }
    }
    P(L)->SetupCompoObject(S(L, 1), items, lua_isnumber(L, 3) ? (float)lua_tonumber(L, 3) : 1.0f);
    return 0;
}
// createSilhouette(newName, sourceSprite, r, g, b, a [, outlineWidth]) -> number of pixels in the shape, or nil
//   Makes a new sprite called newName from the shape of an existing sprite: every pixel that sourceSprite draws (its alpha is not 0) is painted in one
//   colour, and everything it leaves clear stays clear, so a pig becomes a flat pig-shaped patch, a bird a bird-shaped shadow. The source can be any
//   sprite a sheet knows, with its pivot, and it keeps its size; use the new name anywhere a sprite name goes (setSprite, drawSprite, an object's
//   sprite, a compo part). Calling it again with the same newName replaces the earlier sprite.
//   r, g, b, a is the colour (r below 0: the main colour of the source sprite is taken). Give each as 0 to 1 (1, 1, 1 white; 0, 0, 0 black), or as 0 to 255 when any value is above 1. The pixel's own alpha is
//   multiplied by a, so soft edges of the source stay soft and a = 0.5 makes a half-see-through shadow. A colour left out is 1.
//   outlineWidth (optional, default 0): 0 fills the whole shape. A number of pixels above 0 keeps only the border of the shape, that many pixels wide,
//   measured inwards from every edge (including the edges of holes), which gives an outline sprite to draw behind or over the original for a glow or a
//   selection frame.
//   Returns how many pixels the shape has (it does not change with the outline width), or nil when the source sprite cannot be found. The sprite is
//   made when the call runs: a sheet that is released later still leaves the silhouette in place.
int l_createSilhouette(lua_State* L) {
    int n = P(L)->CreateSilhouette(S(L, 1), S(L, 2), lua_isnoneornil(L, 3) ? 1.0f : N(L, 3), lua_isnoneornil(L, 4) ? 1.0f : N(L, 4),
                                   lua_isnoneornil(L, 5) ? 1.0f : N(L, 5), lua_isnoneornil(L, 6) ? 1.0f : N(L, 6), lua_isnoneornil(L, 7) ? 0 : (int)N(L, 7));
    if (n < 0) lua_pushnil(L); else lua_pushinteger(L, n);
    return 1;
}
// (4.6) addOutline(newName, sourceSprite, width [, r, g, b, a]) -> number of outline pixels, or nil
//   Makes a new sprite called newName: sourceSprite with an outline `width` pixels wide round its shape, outside it, in one colour (r, g, b, a as for
//   createSilhouette, 0 to 1 or 0 to 255; black and solid when left out). The sprite grows by `width` on every side and its pivot moves with it, so it is drawn
//   in the same place as the source. The source can be any sprite a sheet knows or one made at run time (createSilhouette, addOutline, captureSprite is not).
//   (4.6) mode, the 8th argument: "outside" (the default) draws the outline only round the shape, the sprite's own pixels untouched; "behind" is a
//   fattened copy laid under the sprite, which also shows through every see-through pixel of it.
//   Calling it again with the same newName replaces the earlier sprite.
int l_addOutline(lua_State* L) {
    int n = P(L)->AddOutline(S(L, 1), S(L, 2), (int)N(L, 3), lua_isnoneornil(L, 4) ? 0.0f : N(L, 4), lua_isnoneornil(L, 5) ? 0.0f : N(L, 5),
                             lua_isnoneornil(L, 6) ? 0.0f : N(L, 6), lua_isnoneornil(L, 7) ? 1.0f : N(L, 7),
                             lua_type(L, 8) == LUA_TSTRING && std::string(lua_tostring(L, 8)) == "behind");
    if (n < 0) lua_pushnil(L); else lua_pushinteger(L, n);
    return 1;
}
// ---- shapes with holes (3.6)
// A shape spec is a table: { type = "box", x =, y =, w =, h =, angle = } (also "square" with `size`), { type = "circle", x =, y =, radius =, segments = } or
// { type = "polygon", points = { {x =, y =}, ... }, x =, y = } (a bare list of points is a polygon). The result is a point list (x, y pairs, counter-clockwise).
bool ReadShapePoly(lua_State* L, int idx, float defX, float defY, int defSegments, std::vector<float>& out) {
    out.clear();
    if (!lua_istable(L, idx)) return false;
    idx = idx < 0 ? lua_gettop(L) + idx + 1 : idx;
    lua_getfield(L, idx, "type");
    std::string t = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
    lua_pop(L, 1);
    if (t.empty()) t = lua_objlen(L, idx) >= 3 ? "polygon" : (HasNum(L, idx, "radius") || HasNum(L, idx, "r")) ? "circle" : "box";
    const float cx = NumOr(L, idx, "x", t == "polygon" ? 0.0f : defX), cy = NumOr(L, idx, "y", t == "polygon" ? 0.0f : defY);
    const float pi = 3.14159265358979f;
    if (t == "circle") {
        float r = HasNum(L, idx, "radius") ? NumOr(L, idx, "radius", 0) : NumOr(L, idx, "r", 0);
        int seg = std::max(6, std::min(64, (int)NumOr(L, idx, "segments", (float)defSegments)));
        for (int i = 0; i < seg; i++) { float a = 2 * pi * i / seg; out.push_back(cx + r * std::cos(a)); out.push_back(cy + r * std::sin(a)); }
    } else if (t == "polygon") {
        int tbl = idx;
        lua_getfield(L, idx, "points");
        if (lua_istable(L, -1)) tbl = lua_gettop(L);
        int n = (int)lua_objlen(L, tbl);
        for (int k = 1; k <= n; k++) {
            lua_rawgeti(L, tbl, k);
            if (lua_istable(L, -1)) {
                int e = lua_gettop(L);
                float x = HasNum(L, e, "x") ? NumOr(L, e, "x", 0) : 0, y = HasNum(L, e, "y") ? NumOr(L, e, "y", 0) : 0;
                if (!HasNum(L, e, "x")) { lua_rawgeti(L, e, 1); lua_rawgeti(L, e, 2); x = (float)lua_tonumber(L, -2); y = (float)lua_tonumber(L, -1); lua_pop(L, 2); }
                out.push_back(cx + x); out.push_back(cy + y);
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    } else {        // a box
        float w = NumOr(L, idx, "w", NumOr(L, idx, "width", NumOr(L, idx, "size", 0))), h = NumOr(L, idx, "h", NumOr(L, idx, "height", NumOr(L, idx, "size", 0)));
        float ang = NumOr(L, idx, "angle", 0), c = std::cos(ang), s = std::sin(ang);
        const float cxs[4] = {-0.5f, 0.5f, 0.5f, -0.5f}, cys[4] = {-0.5f, -0.5f, 0.5f, 0.5f};
        for (int i = 0; i < 4; i++) { float x = cxs[i] * w, y = cys[i] * h; out.push_back(cx + c * x - s * y); out.push_back(cy + s * x + c * y); }
    }
    return out.size() >= 6;
}
// every table in the list at idx as a point list
void ReadShapeList(lua_State* L, int idx, float defX, float defY, int defSegments, std::vector<std::vector<float>>& out) {
    out.clear();
    if (!lua_istable(L, idx)) return;
    idx = idx < 0 ? lua_gettop(L) + idx + 1 : idx;
    // a single spec instead of a list
    lua_getfield(L, idx, "type");
    bool single = lua_isstring(L, -1) != 0;
    lua_pop(L, 1);
    std::vector<float> pts;
    if (single) { if (ReadShapePoly(L, idx, defX, defY, defSegments, pts)) out.push_back(pts); return; }
    int n = (int)lua_objlen(L, idx);
    for (int k = 1; k <= n; k++) {
        lua_rawgeti(L, idx, k);
        if (ReadShapePoly(L, lua_gettop(L), defX, defY, defSegments, pts)) out.push_back(pts);
        lua_pop(L, 1);
    }
}
// registerHoles(sprite, holes [, vertices]): a block whose first sprite is `sprite` gets these holes (shapes in 0..1 over the block, like `vertices`)
// whenever createBox, createCircle or createPolygon makes it, so level files and createObject need nothing else. `vertices` (0..1) tells a polygon block how its
// outline maps to the points it is made from.
int l_registerHoles(lua_State* L) {
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.holes");
    if (!lua_istable(L, -1)) { lua_pop(L, 1); lua_newtable(L); lua_pushvalue(L, -1); lua_setfield(L, LUA_REGISTRYINDEX, "ab.holes"); }
    lua_newtable(L);
    lua_pushvalue(L, 2); lua_setfield(L, -2, "holes");
    if (lua_istable(L, 3)) { lua_pushvalue(L, 3); lua_setfield(L, -2, "vertices"); }
    lua_setfield(L, -2, S(L, 1).c_str());
    lua_pop(L, 1);
    return 0;
}
// The holes registered for this sprite, in the block's own 0..1 space (outline: the normalized outline, empty = the whole square)
bool RegisteredHoles(lua_State* L, const std::string& sprite, std::vector<std::vector<float>>& holes, std::vector<float>& normVerts) {
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.holes");
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return false; }
    lua_getfield(L, -1, sprite.c_str());
    if (!lua_istable(L, -1)) { lua_pop(L, 2); return false; }
    int e = lua_gettop(L);
    lua_getfield(L, e, "holes");
    ReadShapeList(L, lua_gettop(L), 0.5f, 0.5f, 16, holes);
    lua_pop(L, 1);
    normVerts.clear();
    lua_getfield(L, e, "vertices");
    if (lua_istable(L, -1)) { std::vector<float> v; if (ReadShapePoly(L, lua_gettop(L), 0, 0, 16, v)) normVerts = v; }
    lua_pop(L, 3);
    return !holes.empty();
}
// Makes the body with the holes of a registered block; the outline is given in world units about the body (x, y pairs), `bx0..by1` its bounds
float CreateRegisteredHoled(lua_State* L, const BodyDef& d, const std::vector<float>& outline, std::vector<std::vector<float>>& holes, const std::vector<float>& normVerts) {
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (size_t i = 0; i + 1 < outline.size(); i += 2) { x0 = std::min(x0, outline[i]); x1 = std::max(x1, outline[i]); y0 = std::min(y0, outline[i + 1]); y1 = std::max(y1, outline[i + 1]); }
    float nx0 = 0, nx1 = 1, ny0 = 0, ny1 = 1;
    if (normVerts.size() >= 6) {
        nx0 = 1e9f; nx1 = -1e9f; ny0 = 1e9f; ny1 = -1e9f;
        for (size_t i = 0; i + 1 < normVerts.size(); i += 2) { nx0 = std::min(nx0, normVerts[i]); nx1 = std::max(nx1, normVerts[i]); ny0 = std::min(ny0, normVerts[i + 1]); ny1 = std::max(ny1, normVerts[i + 1]); }
    }
    const float sx = nx1 > nx0 ? (x1 - x0) / (nx1 - nx0) : 1, sy = ny1 > ny0 ? (y1 - y0) / (ny1 - ny0) : 1;
    for (auto& h : holes) for (size_t i = 0; i + 1 < h.size(); i += 2) { h[i] = x0 + (h[i] - nx0) * sx; h[i + 1] = y0 + (h[i + 1] - ny0) * sy; }
    (void)L;
    return P(L)->CreateWithHoles(d, outline, holes);
}
// 3.6: a table after the usual arguments of createBox / createCircle / createPolygon is a list of holes (shape specs in world units about the body's origin)
bool TrailingHoles(lua_State* L, std::vector<std::vector<float>>& holes) {
    for (int k = lua_gettop(L); k >= 12; k--) if (lua_istable(L, k)) { ReadShapeList(L, k, 0, 0, 16, holes); return !holes.empty(); }
    return false;
}
// createShapeWithHoles(name, sprite, x, y, outline, holes, density, friction, restitution, collision, controllable, zOrder)
//   outline: a shape spec in world units about the body's origin; holes: a list of shape specs (any shape, any position, each about the body's origin).
int l_createShapeWithHoles(lua_State* L) {
    BodyDef d;
    d.name = S(L, 1); d.sprite = S(L, 2); d.x = N(L, 3); d.y = N(L, 4);
    std::vector<float> outline;
    if (!ReadShapePoly(L, 5, 0, 0, 32, outline)) return luaL_error(L, "createShapeWithHoles: the outline needs a shape ({type = \"box\", w =, h =}, {type = \"circle\", radius =} or {type = \"polygon\", points = {...}})");
    std::vector<std::vector<float>> holes;
    ReadShapeList(L, 6, 0, 0, 16, holes);
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (size_t i = 0; i + 1 < outline.size(); i += 2) { x0 = std::min(x0, outline[i]); x1 = std::max(x1, outline[i]); y0 = std::min(y0, outline[i + 1]); y1 = std::max(y1, outline[i + 1]); }
    d.w = x1 - x0; d.h = y1 - y0;
    d.density = N(L, 7); d.friction = N(L, 8); d.restitution = N(L, 9);
    d.collision = lua_isnoneornil(L, 10) ? true : B(L, 10); d.controllable = B(L, 11); d.zOrder = N(L, 12);
    WriteWorldEntry(L, d, "polygon", P(L)->CreateWithHoles(d, outline, holes));
    EmitHook(L, "objectCreated", d.name.c_str(), "polygon");
    return 0;
}
// createPolygonSprite(newName, sourceSprite, {{x=, y=}, ...} [, outlineWidth [, darken [, fill [, holes]]]]) -> pixels inside, or nil
//   A copy of sourceSprite cut to a polygon, for the sprite of a polygon block that is not a box: the points are 0..1 over the sprite (what a block's
//   `vertices` hold), any outline works, concave too. outlineWidth (pixels, default 0) darkens the edge by `darken` (default 0.55) so the cut has an edge. fill = true fills the holes of the source (the wood square is a frame) with its average colour.
int l_createPolygonSprite(lua_State* L) {
    std::vector<float> v;
    if (lua_istable(L, 3)) {
        int n = (int)lua_objlen(L, 3);
        for (int i = 1; i <= n; i++) {
            lua_rawgeti(L, 3, i);
            if (lua_istable(L, -1)) {
                lua_getfield(L, -1, "x"); lua_rawgeti(L, -2, 1); float x = lua_isnumber(L, -2) ? (float)lua_tonumber(L, -2) : (float)lua_tonumber(L, -1); lua_pop(L, 2);
                lua_getfield(L, -1, "y"); lua_rawgeti(L, -2, 2); float y = lua_isnumber(L, -2) ? (float)lua_tonumber(L, -2) : (float)lua_tonumber(L, -1); lua_pop(L, 2);
                v.push_back(x); v.push_back(y);
            }
            lua_pop(L, 1);
        }
    }
    std::vector<std::vector<float>> holes;
    ReadShapeList(L, 7, 0.5f, 0.5f, 16, holes);      // 3.6: the holes (shapes in 0..1 over the sprite) are left clear
    int n = P(L)->CreatePolygonSprite(S(L, 1), S(L, 2), v, lua_isnoneornil(L, 4) ? 0 : (int)N(L, 4), lua_isnoneornil(L, 5) ? 0.0f : N(L, 5), lua_toboolean(L, 6) != 0, holes);
    if (n < 0) lua_pushnil(L); else lua_pushinteger(L, n);
    return 1;
}
// loadPiggyBank(name): the green dollar piggy bank of Angry Birds Social (the purchase window's picture) as a sprite called `name` (224 x 200, pivot at the top left corner)
int l_loadPiggyBank(lua_State* L) { lua_pushboolean(L, P(L)->CanvasLoadSpriteFromMemory(S(L, 1), kPiggyBankPng, kPiggyBankPngSize)); return 1; }
int l_loadCanvasSprite(lua_State* L) { lua_pushboolean(L, P(L)->CanvasLoadSprite(S(L, 1), S(L, 2), (int)N(L, 3), (int)N(L, 4))); return 1; }

// ---- physics
// objects.world / objects.joints (the exe keeps these tables as `Game+0x1a4`'s fields)
bool PushObjectsTable(lua_State* L, const char* which) {
    PushEnv(L);
    lua_getfield(L, -1, "objects");
    lua_remove(L, -2);
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return false; }
    lua_getfield(L, -1, which);
    lua_remove(L, -2);
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return false; }
    return true;
}
void SetNum(lua_State* L, const char* k, float v) { lua_pushnumber(L, v); lua_setfield(L, -2, k); }
void SetBool(lua_State* L, const char* k, bool v) { lua_pushboolean(L, v); lua_setfield(L, -2, k); }
void SetStr(lua_State* L, const char* k, const std::string& v) { lua_pushlstring(L, v.data(), v.size()); lua_setfield(L, -2, k); }

// (4.1.2) A plain write from a script to an entry of objects.world[name] reaches the body. The entry is a "watched" table (lua_setwatched in the bundled Lua): an assignment
// made by Lua code, also to a key that is already there, goes to this __newindex; the engine's own writes (C code) do not, so nothing is checked per frame and
// nothing is slowed down. It sets the value in the entry (a value of nil removes the key, a key that is new is added) and, for the keys that name a property of
// the body, changes the body: x, y, angle, xVel, yVel, density, friction, restitution, radius (circles), z_order, collisionEnabled. A value that is already
// there is not applied again. Any other key is only a record.
// Off by default, as in the retail exes (there these fields are only a record): a game that writes v.x / v.angle / v.xVel for its own bookkeeping
// would otherwise move its bodies. Three switches turn it on, any one is enough:
//   setObjectWritesMoveBodies(true)          every object (native)
//   objectWritesMoveBodies = true            every object (a plain Lua global, read at each write)
//   setObjectWritesMoveBody(name, true) / objects.world[name].writesMoveBody = true   one object
static bool g_entryWritesMove = false;
int l_setObjectWritesMoveBodies(lua_State* L) { g_entryWritesMove = lua_toboolean(L, 1) != 0; return 0; }
bool EntryWritesMove(lua_State* L) {
    if (g_entryWritesMove) return true;
    lua_pushstring(L, "writesMoveBody"); lua_rawget(L, 1);
    bool on = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
    if (on) return true;
    PushEnv(L); lua_getfield(L, -1, "objectWritesMoveBodies");
    on = lua_toboolean(L, -1) != 0; lua_pop(L, 2);
    return on;
}
int l_setObjectWritesMoveBody(lua_State* L) {
    if (!PushObjectsTable(L, "world")) return 0;
    lua_getfield(L, -1, S(L, 1).c_str());
    if (lua_istable(L, -1)) { lua_pushstring(L, "writesMoveBody"); lua_pushboolean(L, lua_toboolean(L, 2)); lua_rawset(L, -3); }
    lua_pop(L, 2);
    return 0;
}
int EntryNewIndex(lua_State* L) {            // (entry, key, value)
    if (lua_type(L, 2) == LUA_TSTRING && EntryWritesMove(L)) {
        const char* k = lua_tostring(L, 2);
        lua_pushstring(L, "name"); lua_rawget(L, 1);
        std::string name = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "";
        lua_pop(L, 1);
        lua_pushvalue(L, 2); lua_rawget(L, 1);
        bool same = lua_rawequal(L, -1, 3) != 0;
        lua_pop(L, 1);
        auto other = [&](const char* key, float def) { lua_pushstring(L, key); lua_rawget(L, 1); float v = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : def; lua_pop(L, 1); return v; };
        if (!name.empty() && !same) {
            if (lua_isnumber(L, 3)) {
                float v = (float)lua_tonumber(L, 3);
                if (!std::strcmp(k, "density")) P(L)->SetObjectDensity(name, v);
                else if (!std::strcmp(k, "friction")) P(L)->SetObjectFriction(name, v);
                else if (!std::strcmp(k, "restitution")) P(L)->SetObjectRestitution(name, v);
                else if (!std::strcmp(k, "x")) P(L)->SetPosition(name, v, other("y", 0));
                else if (!std::strcmp(k, "y")) P(L)->SetPosition(name, other("x", 0), v);
                else if (!std::strcmp(k, "angle")) { float a = v; if (P(L)->SetRotation(name, v, a)) { lua_pushvalue(L, 2); lua_pushnumber(L, a); lua_rawset(L, 1); return 0; } }
                else if (!std::strcmp(k, "xVel")) P(L)->SetVelocity(name, v, other("yVel", 0));
                else if (!std::strcmp(k, "yVel")) P(L)->SetVelocity(name, other("xVel", 0), v);
                else if (!std::strcmp(k, "radius")) P(L)->ResizeObjectCircle(name, v);
                else if (!std::strcmp(k, "z_order")) P(L)->SetObjectZOrder(name, v);
            } else if (lua_isboolean(L, 3) && !std::strcmp(k, "collisionEnabled")) {
                P(L)->SetCollisionEnabled(name, lua_toboolean(L, 3) != 0);
            }
        }
    }
    lua_pushvalue(L, 2); lua_pushvalue(L, 3); lua_rawset(L, 1);
    return 0;
}
// the entry on the top of the stack gets the shared metatable and is watched
void MakeMaterialsWritable(lua_State* L) {
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.entrymeta");
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushlightuserdata(L, P(L)); lua_pushcclosure(L, EntryNewIndex, 1); lua_setfield(L, -2, "__newindex");   // P(L) reads the platform from the closure
        lua_pushvalue(L, -1); lua_setfield(L, LUA_REGISTRYINDEX, "ab.entrymeta");
    }
    lua_setmetatable(L, -2);
    lua_setwatched(L, -1, 1);
}

// objects.world[name] = { name, sprite, type, x, y, width, height | radius, angle, density, friction,
//                         restitution, mass, xVel, yVel, z_order }   (key order of the exe's helper)
void WriteWorldEntry(lua_State* L, const BodyDef& d, const char* type, float mass) {
    if (!PushObjectsTable(L, "world")) return;
    lua_newtable(L);
    SetStr(L, "name", d.name);
    SetStr(L, "sprite", d.sprite);
    SetStr(L, "type", type);
    SetNum(L, "x", d.x);
    SetNum(L, "y", d.y);
    if (std::string(type) == "circle") {
        SetNum(L, "radius", d.w);
    } else {
        SetNum(L, "width", d.w);
        SetNum(L, "height", d.h);
    }
    SetNum(L, "angle", 0);
    SetNum(L, "density", d.density);
    SetNum(L, "friction", d.friction);
    SetNum(L, "restitution", d.restitution);
    SetNum(L, "mass", mass);
    SetNum(L, "xVel", 0);
    SetNum(L, "yVel", 0);
    SetNum(L, "z_order", d.zOrder);
    // whether the body collides (Stella's raycast() keeps only the objects with collisionEnabled: its bubble jump and the blocks it lights up)
    SetBool(L, "collisionEnabled", d.collision);
    // Angry Birds Rio's entries also carry the animation counters (the scripts count them down)
    SetNum(L, "animTimer", 0);
    SetNum(L, "animFrame", 0);
    SetNum(L, "animThresholdTimer", 0);
    MakeMaterialsWritable(L);
    lua_setfield(L, -2, d.name.c_str());
    lua_pop(L, 1);
}

BodyDef ReadBody(lua_State* L, bool circle) {
    BodyDef d;
    d.name = S(L, 1);
    d.sprite = S(L, 2);
    d.x = N(L, 3);
    d.y = N(L, 4);
    int i = 5;
    d.w = N(L, i++);
    if (!circle) d.h = N(L, i++);
    d.density = N(L, i++);
    d.friction = N(L, i++);
    d.restitution = N(L, i++);
    // Angry Birds Rio's circles take the collision flag as well (a boolean followed by the controllable boolean)
    // Angry Birds Friends 2.0.0: createCircle(name, sprite, x, y, radius, density, friction, restitution, controllable, zOrder, 0) has no collision flag (abCircleNoCollision)
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env"); lua_getfield(L, -1, "abCircleNoCollision"); const bool noCollisionFlag = circle && lua_toboolean(L, -1) != 0; lua_pop(L, 2);
    if (noCollisionFlag) d.collision = true;
    else if (!circle || lua_gettop(L) >= i + 2 || (lua_type(L, i) == LUA_TBOOLEAN && lua_type(L, i + 1) == LUA_TBOOLEAN)) d.collision = B(L, i++);   // Space's createCircle always has 11 arguments (the collision flag may be a sprite name: any non-nil value is true)
    d.controllable = B(L, i++);
    d.zOrder = lua_gettop(L) >= i ? N(L, i++) : 0;   // Angry Birds 1.0: createCircle / createBox have no z order argument
    return d;
}
int l_createBox(lua_State* L) {
    BodyDef d = ReadBody(L, false);
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env"); lua_getfield(L, -1, "abBoxHalfExtents"); 
    bool halfExt = lua_toboolean(L, -1) != 0; lua_pop(L, 2);
    BodyDef shape = d;
    if (halfExt) { shape.w *= 2.0f; shape.h *= 2.0f; }      // Angry Birds 1.0: createBox takes the half sizes
    {
        std::vector<std::vector<float>> holes; std::vector<float> nv;
        const bool given = TrailingHoles(L, holes);
        if (given || RegisteredHoles(L, d.sprite, holes, nv)) {
            const float hw = shape.w * 0.5f, hh = shape.h * 0.5f;
            std::vector<float> outline = {-hw, -hh, hw, -hh, hw, hh, -hw, hh};
            if (given) WriteWorldEntry(L, d, "box", P(L)->CreateWithHoles(shape, outline, holes));
            else WriteWorldEntry(L, d, "box", CreateRegisteredHoled(L, shape, outline, holes, std::vector<float>()));
            EmitHook(L, "objectCreated", d.name.c_str(), "box");
            return 0;
        }
    }
    WriteWorldEntry(L, d, "box", P(L)->CreateBox(shape));
    EmitHook(L, "objectCreated", d.name.c_str(), "box");
    return 0;
}
int l_createCircle(lua_State* L) {
    BodyDef d = ReadBody(L, true);
    {
        std::vector<std::vector<float>> holes; std::vector<float> nv;
        const bool given = TrailingHoles(L, holes);
        if (given || RegisteredHoles(L, d.sprite, holes, nv)) {
            std::vector<float> outline;
            for (int i = 0; i < 32; i++) { float a = 6.28318530718f * i / 32; outline.push_back(d.w * std::cos(a)); outline.push_back(d.w * std::sin(a)); }
            if (given) WriteWorldEntry(L, d, "circle", P(L)->CreateWithHoles(d, outline, holes));
            else WriteWorldEntry(L, d, "circle", CreateRegisteredHoled(L, d, outline, holes, std::vector<float>()));
            EmitHook(L, "objectCreated", d.name.c_str(), "circle");
            return 0;
        }
    }
    WriteWorldEntry(L, d, "circle", P(L)->CreateCircle(d));
    EmitHook(L, "objectCreated", d.name.c_str(), "circle");
    return 0;
}
int l_createPolygon(lua_State* L) {
    BodyDef d;
    if (lua_istable(L, 5)) {   // 3.3.0: createPolygon(name, sprite, x, y, {{x=,y=},...}, density, friction, restitution, collision, controllable, zOrder)
        d.name = S(L, 1); d.sprite = S(L, 2); d.x = N(L, 3); d.y = N(L, 4);
        P(L)->ClearVertices();
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        int cnt = (int)lua_objlen(L, 5);
        for (int k = 1; k <= cnt; k++) {
            lua_rawgeti(L, 5, k);
            float vx = NumOr(L, lua_gettop(L), "x", 0), vy = NumOr(L, lua_gettop(L), "y", 0);
            lua_pop(L, 1);
            P(L)->AddVertex(vx, vy);
            x0 = std::min(x0, vx); x1 = std::max(x1, vx); y0 = std::min(y0, vy); y1 = std::max(y1, vy);
        }
        d.w = cnt ? x1 - x0 : 0; d.h = cnt ? y1 - y0 : 0;
        d.density = N(L, 6); d.friction = N(L, 7); d.restitution = N(L, 8);
        d.collision = B(L, 9); d.controllable = B(L, 10); d.zOrder = N(L, 11);
    } else d = ReadBody(L, false);
    {
        std::vector<std::vector<float>> holes; std::vector<float> nv;
        const bool given = TrailingHoles(L, holes);
        if (given || RegisteredHoles(L, d.sprite, holes, nv)) {
            if (given) WriteWorldEntry(L, d, "polygon", P(L)->CreateWithHoles(d, P(L)->Vertices(), holes));
            else WriteWorldEntry(L, d, "polygon", CreateRegisteredHoled(L, d, P(L)->Vertices(), holes, nv));
            EmitHook(L, "objectCreated", d.name.c_str(), "polygon");
            return 0;
        }
    }
    WriteWorldEntry(L, d, "polygon", P(L)->CreatePolygon(d, P(L)->Vertices()));
    EmitHook(L, "objectCreated", d.name.c_str(), "polygon");
    return 0;
}
// createLineShape (Star Wars): the same arguments as createPolygon; the vertices from addVertex become a chain of edges (0x439640)
int l_createLineShape(lua_State* L) {
    BodyDef d = ReadBody(L, false);
    WriteWorldEntry(L, d, "line", P(L)->CreateLine(d, P(L)->Vertices()));
    return 0;
}
// ---- Angry Birds Space compound bodies: the scripts clear the list, add one entry per part, then createCompoundObject makes the body
std::vector<CompoundShape> g_compoundShapes;
float g_compoundDamping = 0;
std::vector<std::pair<int, float>> g_compoundParams;   // setCompoundShapeParameter(shapes, id, value): applied to the object when createCompoundObject makes it
int CompoundAdd(lua_State* L, int kind, Platform* p) {
    CompoundShape cs;
    cs.kind = kind;
    cs.sprite = lua_isstring(L, 1) ? lua_tostring(L, 1) : "";
    cs.x = N(L, 2); cs.y = N(L, 3); cs.angle = N(L, 4);
    if (kind == 3) cs.w = N(L, 5);
    else { cs.w = N(L, 5); cs.h = N(L, 6); }
    if (kind == 1) cs.verts = p->Vertices();
    g_compoundShapes.push_back(cs);
    return 0;
}
int l_clearShapesArray(lua_State*) { g_compoundShapes.clear(); g_compoundParams.clear(); g_compoundDamping = 0; return 0; }
int l_addBoxToCompoundList(lua_State* L) { return CompoundAdd(L, 0, P(L)); }
int l_addPolygonToCompoundList(lua_State* L) { return CompoundAdd(L, 1, P(L)); }
int l_addLineToCompoundList(lua_State* L) { return CompoundAdd(L, 2, P(L)); }
int l_addCircleToCompoundList(lua_State* L) { return CompoundAdd(L, 3, P(L)); }
int l_setCompoundShapeLinearDamping(lua_State* L) { g_compoundDamping = N(L, 2); return 0; }
// setCompoundShapeParameter(shapes, id, value): the same ids as setObjectParameter (the scripts pass 5, the scale, and 15, disableImmovable). The parameter
// belongs to the compound that is being built, so it is kept until createCompoundObject has made the body and is then set on it, as the exe does.
int l_setCompoundShapeParameter(lua_State* L) { g_compoundParams.push_back({(int)N(L, 2), N(L, 3)}); return 0; }
// createCompoundObject(name, x, y, _, density, friction, restitution, collision, controllable, z_order)
int l_createCompoundObject(lua_State* L) {
    BodyDef d;
    d.name = S(L, 1); d.x = N(L, 2); d.y = N(L, 3);
    d.density = N(L, 5); d.friction = N(L, 6); d.restitution = N(L, 7);
    d.collision = lua_isnoneornil(L, 8) ? true : B(L, 8);
    d.controllable = B(L, 9); d.zOrder = N(L, 10);
    d.sprite = g_compoundShapes.empty() ? "" : g_compoundShapes[0].sprite;
    float mass = P(L)->CreateCompound(d, g_compoundShapes, g_compoundDamping);
    for (const auto& pr : g_compoundParams) P(L)->SetObjectParameter(d.name, pr.first, pr.second);
    WriteWorldEntry(L, d, "compound", mass);
    return 0;
}
int l_finalizeCompoundObject(lua_State*) { return 0; }
int l_clearVertices(lua_State* L) { P(L)->ClearVertices(); return 0; }
int l_addVertex(lua_State* L) { P(L)->AddVertex(N(L, 1), N(L, 2)); return 0; }

// The exe reads optional numbers only if the field is a number or a string, and optional flags only
// if the field is a real boolean (so `collideConnected = 0` counts as absent).
bool HasNum(lua_State* L, int t, const char* k) {
    lua_getfield(L, t, k);
    bool has = lua_type(L, -1) == LUA_TNUMBER || lua_type(L, -1) == LUA_TSTRING;
    lua_pop(L, 1);
    return has;
}
bool BoolOr(lua_State* L, int t, const char* k, bool def) {
    lua_getfield(L, t, k);
    bool v = lua_type(L, -1) == LUA_TBOOLEAN ? lua_toboolean(L, -1) != 0 : def;
    lua_pop(L, 1);
    return v;
}
float NumOr(lua_State* L, int t, const char* k, float def) { return HasNum(L, t, k) ? FieldN(L, t, k) : def; }

// Angry Birds Space: createCompoundBodyFromTable(t) (0x48a690), the form gamelogic.lua uses for a compound it has assembled: name, x, y, angle, z_order,
// material (a table with density, friction and restitution) and children, one table per part with x, y, angle, blockData (type box / circle / polygon,
// width, height, radius, sprite) and, for a polygon, worldVertices. It builds its own part list, so the list of the add...ToCompoundList natives is not touched.
int l_createCompoundBodyFromTable(lua_State* L) {
    if (!lua_istable(L, 1)) return 0;
    BodyDef d;
    d.name = FieldS(L, 1, "name");
    d.x = NumOr(L, 1, "x", 0); d.y = NumOr(L, 1, "y", 0);
    d.zOrder = NumOr(L, 1, "z_order", 0);
    d.density = 1; d.friction = 0.5f; d.restitution = 0.2f; d.collision = true; d.controllable = false;
    lua_getfield(L, 1, "material");
    if (lua_istable(L, -1)) {
        int m = lua_gettop(L);
        d.density = NumOr(L, m, "density", d.density); d.friction = NumOr(L, m, "friction", d.friction); d.restitution = NumOr(L, m, "restitution", d.restitution);
    }
    lua_pop(L, 1);
    std::vector<CompoundShape> shapes;
    lua_getfield(L, 1, "children");
    if (lua_istable(L, -1)) {
        for (int i = 1;; i++) {
            lua_rawgeti(L, -1, i);
            if (!lua_istable(L, -1)) { lua_pop(L, 1); break; }
            int c = lua_gettop(L);
            CompoundShape cs;
            cs.x = NumOr(L, c, "x", 0); cs.y = NumOr(L, c, "y", 0); cs.angle = NumOr(L, c, "angle", 0);
            lua_getfield(L, c, "blockData");
            if (lua_istable(L, -1)) {
                int b = lua_gettop(L);
                std::string type = Has(L, b, "type") ? FieldS(L, b, "type") : "";
                if (Has(L, b, "sprite")) cs.sprite = FieldS(L, b, "sprite");
                bool ok = true;
                if (type == "box") { cs.kind = 0; cs.w = NumOr(L, b, "width", 0); cs.h = NumOr(L, b, "height", 0); }
                else if (type == "circle") { cs.kind = 3; cs.w = NumOr(L, b, "radius", 0); }
                else if (type == "polygon") {
                    cs.kind = 1;
                    P(L)->ClearVertices();
                    lua_getfield(L, c, "worldVertices");
                    if (lua_istable(L, -1))
                        for (int k = 1;; k++) {
                            lua_rawgeti(L, -1, k);
                            if (!lua_istable(L, -1)) { lua_pop(L, 1); break; }
                            P(L)->AddVertex(NumOr(L, lua_gettop(L), "x", 0), NumOr(L, lua_gettop(L), "y", 0));
                            lua_pop(L, 1);
                        }
                    lua_pop(L, 1);
                    cs.verts = P(L)->Vertices();
                } else ok = false;
                if (ok) shapes.push_back(cs);
            }
            lua_pop(L, 2);      // blockData, child
        }
    }
    lua_pop(L, 1);
    if (shapes.empty()) return 0;
    d.sprite = shapes[0].sprite;
    float mass = P(L)->CreateCompound(d, shapes, 0);
    WriteWorldEntry(L, d, "compound", mass);
    return 0;
}


// Angry Birds Space (0x47d8b8, the tail of its createJoint): the loader links the two world entries of a joint. A sensor and the body it is tied to link
// each other (linkedObject); an object with a levelGoal field joined to a bubble gets linkedBubble, and the bubble lists it in linkedPigs; any other partner is linkedObject
void SpaceLinkJoint(lua_State* L, const std::string& e1, const std::string& e2) {
    static int isSpace = -1;
    if (isSpace < 0) isSpace = IsSpaceData(L) ? 1 : 0;
    if (!isSpace || !PushObjectsTable(L, "world")) return;
    int w = lua_gettop(L);
    lua_getfield(L, w, e1.c_str()); int a = lua_gettop(L);
    lua_getfield(L, w, e2.c_str()); int b = lua_gettop(L);
    if (lua_istable(L, a) && lua_istable(L, b)) {
        auto setName = [&](int t, const char* k, const std::string& v) { lua_pushlstring(L, v.data(), v.size()); lua_setfield(L, t, k); };
        if (Has(L, a, "sensorType") || Has(L, b, "sensorType")) { setName(a, "linkedObject", e2); setName(b, "linkedObject", e1); }
        for (int pass = 0; pass < 2; pass++) {
            int x = pass ? b : a, y = pass ? a : b;
            const std::string& xn = pass ? e2 : e1; const std::string& yn = pass ? e1 : e2;
            if (!Has(L, x, "levelGoal")) continue;
            bool bubble = false;
            lua_getfield(L, y, "definition");
            if (lua_isstring(L, -1)) {
                PushEnv(L);
                lua_getfield(L, -1, "blockTable");
                if (lua_istable(L, -1)) {
                    lua_getfield(L, -1, "blocks");
                    if (lua_istable(L, -1)) {
                        lua_pushvalue(L, -4);
                        lua_gettable(L, -2);
                        if (lua_istable(L, -1)) {
                            lua_getfield(L, -1, "material");
                            if (lua_isstring(L, -1)) bubble = strncmp(lua_tostring(L, -1), "bubble", 6) == 0;
                            lua_pop(L, 1);
                        }
                        lua_pop(L, 1);
                    }
                    lua_pop(L, 1);
                }
                lua_pop(L, 2);
            }
            lua_pop(L, 1);
            if (bubble) {
                setName(x, "linkedBubble", yn);
                lua_getfield(L, y, "linkedPigs");
                if (!lua_istable(L, -1)) { lua_pop(L, 1); lua_newtable(L); lua_pushvalue(L, -1); lua_setfield(L, y, "linkedPigs"); }
                lua_pushlstring(L, xn.data(), xn.size());
                lua_rawseti(L, -2, (int)lua_objlen(L, -2) + 1);
                lua_pop(L, 1);
            } else setName(x, "linkedObject", yn);
        }
    }
    lua_settop(L, w - 1);
}

// createJoint{ name, end1, end2, type, coordType, x1, y1, x2, y2, ... } (0x40ecd0)
int l_createJoint(lua_State* L) {
    // the joint system before 1.6.0 (1.3.5 and the Free iPhone version): createJoint(name, end1, end2, type, coordType, x1, y1, x2, y2), the same fields in a row
    if (lua_type(L, 1) == LUA_TSTRING) {
        static const char* const fields[] = {"name", "end1", "end2", "type", "coordType", "x1", "y1", "x2", "y2"};
        lua_newtable(L);
        for (int i = 0; i < 9; i++) { lua_pushvalue(L, i + 1); lua_setfield(L, -2, fields[i]); }
        // 3.6: a table after the nine values has the fields of the joint types that came later (pulley, gear, mouse, line / wheel, friction, rope: groundX1, ratio, joint1,
        // targetX, maxLength, ...), so the two ways of calling it work side by side in every game and a level can have both kinds of joints
        if (lua_istable(L, 10)) {
            lua_pushnil(L);
            while (lua_next(L, 10) != 0) { lua_pushvalue(L, -2); lua_pushvalue(L, -2); lua_settable(L, -5); lua_pop(L, 1); }
        }
        lua_replace(L, 1);
        lua_settop(L, 1);
    }
    luaL_checktype(L, 1, LUA_TTABLE);
    JointDef d;
    d.name = FieldS(L, 1, "name");
    d.end1 = FieldS(L, 1, "end1");
    d.end2 = FieldS(L, 1, "end2");
    d.type = (int)FieldN(L, 1, "type");
    d.coordType = HasNum(L, 1, "coordType") ? (int)std::floor(FieldN(L, 1, "coordType") + 0.5f) : 0;
    d.x1 = FieldN(L, 1, "x1"); d.y1 = FieldN(L, 1, "y1");
    d.x2 = FieldN(L, 1, "x2"); d.y2 = FieldN(L, 1, "y2");
    d.collideConnected = BoolOr(L, 1, "collideConnected", false);
    switch (d.type) {
    case 1:
        d.frequency = NumOr(L, 1, "frequency", 4.0f);
        d.dampingRatio = NumOr(L, 1, "dampingRatio", 0.5f);
        break;
    case 3:
        d.motor = BoolOr(L, 1, "motor", false);
        d.motorSpeed = NumOr(L, 1, "motorSpeed", 0.0f);
        d.maxTorque = NumOr(L, 1, "maxTorque", 10000.0f);
        d.limit = BoolOr(L, 1, "limit", false);
        d.lowerLimit = NumOr(L, 1, "lowerLimit", 0.0f);
        d.upperLimit = NumOr(L, 1, "upperLimit", 3.1415927f);
        d.backAndForth = BoolOr(L, 1, "backAndForth", false);
        break;
    case 4:
        d.worldAxisX = NumOr(L, 1, "worldAxisX", 0.0f);
        d.worldAxisY = NumOr(L, 1, "worldAxisY", 0.0f);
        d.limit = BoolOr(L, 1, "limit", true);
        d.lowerLimit = NumOr(L, 1, "lowerLimit", 0.0f);
        d.upperLimit = NumOr(L, 1, "upperLimit", 5.0f);
        d.motor = BoolOr(L, 1, "motor", true);
        d.motorSpeed = NumOr(L, 1, "motorSpeed", 0.0f);
        d.maxTorque = NumOr(L, 1, "maxTorque", 10000.0f);
        d.backAndForth = BoolOr(L, 1, "backAndForth", true);
        break;
    case 5:
        d.destroyTimer = NumOr(L, 1, "destroyTimer", 1.0f);
        break;
    case 6: {   // pulley: x1,y1 / x2,y2 are the anchors on end1 / end2; groundX1..groundY2 the fixed points above them
        const float nan = std::numeric_limits<float>::quiet_NaN();
        d.groundX1 = NumOr(L, 1, "groundX1", nan); d.groundY1 = NumOr(L, 1, "groundY1", nan);
        d.groundX2 = NumOr(L, 1, "groundX2", nan); d.groundY2 = NumOr(L, 1, "groundY2", nan);
        d.ratio = NumOr(L, 1, "ratio", 1.0f);
        break;
    }
    case 7:     // gear: couples two joints made earlier with createJoint (revolute and/or prismatic)
        d.joint1 = FieldS(L, 1, "joint1");
        d.joint2 = FieldS(L, 1, "joint2");
        d.ratio = NumOr(L, 1, "ratio", 1.0f);
        break;
    case 8: {   // mouse: pulls end1 towards targetX,targetY
        const float nan = std::numeric_limits<float>::quiet_NaN();
        d.targetX = NumOr(L, 1, "targetX", nan); d.targetY = NumOr(L, 1, "targetY", nan);
        d.maxForce = NumOr(L, 1, "maxForce", -1.0f);              // negative: 1000 x the body's mass
        d.frequency = NumOr(L, 1, "frequency", 5.0f);
        d.dampingRatio = NumOr(L, 1, "dampingRatio", 0.7f);
        break;
    }
    case 9:     // line (2.1) / wheel (2.2)
        d.worldAxisX = NumOr(L, 1, "worldAxisX", 0.0f);
        d.worldAxisY = NumOr(L, 1, "worldAxisY", 1.0f);
        d.limit = BoolOr(L, 1, "limit", false);
        d.lowerLimit = NumOr(L, 1, "lowerLimit", 0.0f);
        d.upperLimit = NumOr(L, 1, "upperLimit", 1.0f);
        d.motor = BoolOr(L, 1, "motor", false);
        d.motorSpeed = NumOr(L, 1, "motorSpeed", 0.0f);
        d.maxTorque = NumOr(L, 1, "maxTorque", 10000.0f);
        d.frequency = NumOr(L, 1, "frequency", 2.0f);             // wheel only (suspension); 0 = rigid
        d.dampingRatio = NumOr(L, 1, "dampingRatio", 0.7f);
        d.backAndForth = BoolOr(L, 1, "backAndForth", false);
        break;
    case 10:    // friction
        d.maxForce = NumOr(L, 1, "maxForce", 10.0f);
        d.maxTorque = NumOr(L, 1, "maxTorque", 10.0f);
        break;
    case 11:    // rope (2.2 only)
        d.maxLength = NumOr(L, 1, "maxLength", std::numeric_limits<float>::quiet_NaN());
        break;
    default:
        break;
    }
    if (!P(L)->CreateJoint(d)) return 0;

    // objects.joints[name] = a new table with the effective values
    if (!PushObjectsTable(L, "joints")) return 0;
    lua_newtable(L);
    SetStr(L, "name", d.name);
    SetStr(L, "end1", d.end1);
    SetStr(L, "end2", d.end2);
    SetNum(L, "type", (float)d.type);
    SetNum(L, "coordType", (float)d.coordType);
    SetNum(L, "x1", d.x1); SetNum(L, "y1", d.y1);
    SetNum(L, "x2", d.x2); SetNum(L, "y2", d.y2);
    switch (d.type) {
    case 1:
        SetNum(L, "frequency", d.frequency);
        SetNum(L, "dampingRatio", d.dampingRatio);
        SetBool(L, "collideConnected", d.collideConnected);
        break;
    case 2:
        SetBool(L, "collideConnected", d.collideConnected);
        break;
    case 3:
        SetBool(L, "motor", d.motor);
        SetNum(L, "motorSpeed", d.motorSpeed);
        SetNum(L, "maxTorque", d.maxTorque);
        SetBool(L, "limit", d.limit);
        SetNum(L, "lowerLimit", d.lowerLimit);
        SetNum(L, "upperLimit", d.upperLimit);
        SetBool(L, "backAndForth", d.backAndForth);
        SetBool(L, "collideConnected", d.collideConnected);
        break;
    case 4:
        SetBool(L, "limit", d.limit);
        SetNum(L, "lowerLimit", d.lowerLimit);
        SetNum(L, "upperLimit", d.upperLimit);
        SetBool(L, "motor", d.motor);
        SetNum(L, "motorSpeed", d.motorSpeed);
        SetNum(L, "maxTorque", d.maxTorque);
        SetBool(L, "collideConnected", d.collideConnected);
        SetNum(L, "worldAxisX", d.worldAxisX);
        SetNum(L, "worldAxisY", d.worldAxisY);
        SetBool(L, "backAndForth", d.backAndForth);
        break;
    case 5:
        SetNum(L, "destroyTimer", d.destroyTimer);
        break;
    case 6:
        SetNum(L, "groundX1", d.groundX1); SetNum(L, "groundY1", d.groundY1);
        SetNum(L, "groundX2", d.groundX2); SetNum(L, "groundY2", d.groundY2);
        SetNum(L, "ratio", d.ratio);
        SetBool(L, "collideConnected", d.collideConnected);
        break;
    case 7:
        SetStr(L, "joint1", d.joint1);
        SetStr(L, "joint2", d.joint2);
        SetNum(L, "ratio", d.ratio);
        SetBool(L, "collideConnected", d.collideConnected);
        break;
    case 8:
        SetNum(L, "targetX", d.targetX); SetNum(L, "targetY", d.targetY);
        SetNum(L, "maxForce", d.maxForce);
        SetNum(L, "frequency", d.frequency);
        SetNum(L, "dampingRatio", d.dampingRatio);
        break;
    case 9:
        SetNum(L, "worldAxisX", d.worldAxisX); SetNum(L, "worldAxisY", d.worldAxisY);
        SetBool(L, "limit", d.limit);
        SetNum(L, "lowerLimit", d.lowerLimit);
        SetNum(L, "upperLimit", d.upperLimit);
        SetBool(L, "motor", d.motor);
        SetNum(L, "motorSpeed", d.motorSpeed);
        SetNum(L, "maxTorque", d.maxTorque);
        SetNum(L, "frequency", d.frequency);
        SetNum(L, "dampingRatio", d.dampingRatio);
        SetBool(L, "backAndForth", d.backAndForth);
        SetBool(L, "collideConnected", d.collideConnected);
        break;
    case 10:
        SetNum(L, "maxForce", d.maxForce);
        SetNum(L, "maxTorque", d.maxTorque);
        SetBool(L, "collideConnected", d.collideConnected);
        break;
    case 11:
        SetNum(L, "maxLength", d.maxLength);
        SetBool(L, "collideConnected", d.collideConnected);
        break;
    default:
        break;
    }
    // Rio: a joint the level marks `recreate` (rebuilt after it breaks) keeps the flag, so the editor writes it back
    lua_getfield(L, 1, "recreate");
    if (lua_isboolean(L, -1)) { lua_pushvalue(L, -1); lua_setfield(L, -3, "recreate"); }
    lua_pop(L, 1);
    // Star Wars: the level's own joint fields that the scripts read later stay on the table (gamescene.lua draws a joint whose
    // `isDrawn` is set (vines, ropes), levelGoalsLogic.lua tests `breakable`, the breaking force and the draw position ride along)
    for (const char* extra : {"breakable", "breakForce", "isDrawn", "jointPosX", "jointPosY"}) {
        lua_getfield(L, 1, extra);
        if (!lua_isnil(L, -1)) lua_setfield(L, -2, extra); else lua_pop(L, 1);
    }
    lua_setfield(L, -2, d.name.c_str());
    lua_pop(L, 1);
    SpaceLinkJoint(L, d.end1, d.end2);
    return 0;
}
// createJoints(list) (Angry Birds Rio): creates every joint of a level's joint table; a joint without a name takes its key
int l_createJoints(lua_State* L) {
    if (std::getenv("AB_JOINTDBG")) {
        int n = 0;
        if (lua_istable(L, 1)) { lua_pushnil(L); while (lua_next(L, 1)) { ++n; lua_pop(L, 1); } }
        std::fprintf(stderr, "createJoints: %s, %d entries\n", lua_istable(L, 1) ? "table" : "not a table", n);
    }
    if (!lua_istable(L, 1)) return 0;
    lua_pushnil(L);
    while (lua_next(L, 1)) {
        if (lua_istable(L, -1)) {
            lua_getfield(L, -1, "name");
            bool named = lua_isstring(L, -1);
            lua_pop(L, 1);
            if (!named && lua_type(L, -2) == LUA_TSTRING) {
                lua_pushvalue(L, -2);
                lua_setfield(L, -2, "name");
            }
            lua_pushvalue(L, lua_upvalueindex(1));        // the platform
            lua_pushcclosure(L, l_createJoint, 1);
            lua_pushvalue(L, -2);
            lua_call(L, 1, 0);
        }
        lua_pop(L, 1);
    }
    return 0;
}
int l_setJointParameters(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    JointParams p;
    p.name = FieldS(L, 1, "name");
    if ((p.hasMotor = Has(L, 1, "motor"))) p.motor = FieldB(L, 1, "motor");
    if ((p.hasMotorSpeed = Has(L, 1, "motorSpeed"))) p.motorSpeed = FieldN(L, 1, "motorSpeed");
    if ((p.hasMaxTorque = Has(L, 1, "maxTorque"))) p.maxTorque = FieldN(L, 1, "maxTorque");
    if ((p.hasLimit = Has(L, 1, "limit"))) p.limit = FieldB(L, 1, "limit");
    if ((p.hasLowerLimit = Has(L, 1, "lowerLimit"))) p.lowerLimit = FieldN(L, 1, "lowerLimit");
    if ((p.hasUpperLimit = Has(L, 1, "upperLimit"))) p.upperLimit = FieldN(L, 1, "upperLimit");
    if ((p.hasFrequency = Has(L, 1, "frequency"))) p.frequency = FieldN(L, 1, "frequency");
    if ((p.hasDampingRatio = Has(L, 1, "dampingRatio"))) p.dampingRatio = FieldN(L, 1, "dampingRatio");
    if ((p.hasRatio = Has(L, 1, "ratio"))) p.ratio = FieldN(L, 1, "ratio");
    if ((p.hasMaxForce = Has(L, 1, "maxForce"))) p.maxForce = FieldN(L, 1, "maxForce");
    if ((p.hasTarget = Has(L, 1, "targetX") || Has(L, 1, "targetY"))) {
        p.targetX = NumOr(L, 1, "targetX", std::numeric_limits<float>::quiet_NaN());   // a missing half keeps its current value
        p.targetY = NumOr(L, 1, "targetY", std::numeric_limits<float>::quiet_NaN());
    }
    P(L)->SetJointParameters(p);
    if (PushObjectsTable(L, "joints")) {            // the joint's table follows
        lua_getfield(L, -1, p.name.c_str());
        if (lua_istable(L, -1)) {
            if (p.hasMotor) SetBool(L, "motor", p.motor);
            if (p.hasMotorSpeed) SetNum(L, "motorSpeed", p.motorSpeed);
            if (p.hasMaxTorque) SetNum(L, "maxTorque", p.maxTorque);
            if (p.hasLimit) SetBool(L, "limit", p.limit);
            if (p.hasLowerLimit) SetNum(L, "lowerLimit", p.lowerLimit);
            if (p.hasUpperLimit) SetNum(L, "upperLimit", p.upperLimit);
            if (p.hasFrequency) SetNum(L, "frequency", p.frequency);
            if (p.hasDampingRatio) SetNum(L, "dampingRatio", p.dampingRatio);
            if (p.hasRatio) SetNum(L, "ratio", p.ratio);
            if (p.hasMaxForce) SetNum(L, "maxForce", p.maxForce);
            if (p.hasTarget) {
                if (!std::isnan(p.targetX)) SetNum(L, "targetX", p.targetX);
                if (!std::isnan(p.targetY)) SetNum(L, "targetY", p.targetY);
            }
        }
        lua_pop(L, 2);
    }
    return 0;
}
int l_checkJointLimits(lua_State* L) { P(L)->CheckJointLimits(S(L, 1)); return 0; }
int l_handleJointLimits(lua_State* L) { P(L)->CheckJointLimits(S(L, 1), B(L, 2)); return 0; }
int l_destroyJoint(lua_State* L) {
    std::string n = S(L, 1);
    P(L)->DestroyJoint(n);
    if (PushObjectsTable(L, "joints")) {              // joints[name] = nil (0x410e60)
        lua_pushnil(L);
        lua_setfield(L, -2, n.c_str());
        lua_pop(L, 1);
    }
    return 0;
}
bool RioMode(lua_State* L);
int l_removeObject(lua_State* L) {
    EmitHook(L, "objectRemoved", S(L, 1).c_str());
    std::vector<std::string> fired = P(L)->RemoveObject(S(L, 1));
    if (!fired.empty() && PushObjectsTable(L, "joints")) {
        for (size_t i = 0; i < fired.size(); i++) {
            lua_pushnil(L);
            lua_setfield(L, -2, fired[i].c_str());
        }
        lua_pop(L, 1);
    }
    bool commonScripts = false;   // the 3.x games (scripts_common): same cleanup
    { PushEnv(L); lua_getfield(L, -1, "commonScriptPath"); commonScripts = lua_isstring(L, -1) && lua_objlen(L, -1) > 0; lua_pop(L, 2); }
    if ((RioMode(L) || IsSpaceData(L) || commonScripts) && PushObjectsTable(L, "joints")) {      // Rio and Space/Star Wars: a joint whose object is gone does not stay in objects.joints (removeBird would follow it to a missing object)
        std::string gone = S(L, 1);
        std::vector<std::string> stale;
        lua_pushnil(L);
        while (lua_next(L, -2)) {
            if (lua_type(L, -2) == LUA_TSTRING && lua_istable(L, -1)) {
                bool match = false;
                for (const char* end : {"end1", "end2"}) {
                    lua_getfield(L, -1, end);
                    if (lua_isstring(L, -1) && gone == lua_tostring(L, -1)) match = true;
                    lua_pop(L, 1);
                }
                if (match) stale.push_back(lua_tostring(L, -2));
            }
            lua_pop(L, 1);
        }
        for (const std::string& k : stale) { lua_pushnil(L); lua_setfield(L, -2, k.c_str()); }
        lua_pop(L, 1);
    }
    return 0;
}
// the 3.x scripts call applyImpulse(name, ix, iy) and applyForce(name, fx, fy) without a point: the body's own position
static void BodyPoint(lua_State* L, int argx, float& px, float& py) {
    if (lua_isnumber(L, argx) && lua_isnumber(L, argx + 1)) { px = (float)lua_tonumber(L, argx); py = (float)lua_tonumber(L, argx + 1); return; }
    px = py = 0;
    std::string n = S(L, 1);
    if (PushObjectsTable(L, "world")) {
        lua_getfield(L, -1, n.c_str());
        if (lua_istable(L, -1)) { px = NumOr(L, lua_gettop(L), "x", 0); py = NumOr(L, lua_gettop(L), "y", 0); }
        lua_pop(L, 2);
    }
}
// (4.9.2) a push, speed or place that is not a number (NaN, infinite) is left out: Box2D cannot undo it, and a body at NaN made every
// later physics step search for a time of impact without end (the game froze, then Windows closed it). It came from the game's own
// makeExplosion, which divides by the distance to each block: 0 when the Telebird drops a TNT box exactly onto another object
static bool Finite(float a, float b, float c = 0, float d = 0) { return std::isfinite(a) && std::isfinite(b) && std::isfinite(c) && std::isfinite(d); }
int l_applyImpulse(lua_State* L) { float px, py; BodyPoint(L, 4, px, py); if (!Finite(N(L, 2), N(L, 3), px, py)) return 0; P(L)->ApplyImpulse(S(L, 1), N(L, 2), N(L, 3), px, py); return 0; }
int l_applyForce(lua_State* L) { float px, py; BodyPoint(L, 4, px, py); if (!Finite(N(L, 2), N(L, 3), px, py)) return 0; P(L)->ApplyForce(S(L, 1), N(L, 2), N(L, 3), px, py); return 0; }
// the exe also writes x / y (angle for setRotation) into objects.world[name]
void SetWorldField(lua_State* L, const std::string& name, const char* k1, float v1, const char* k2 = nullptr, float v2 = 0) {
    if (!PushObjectsTable(L, "world")) return;
    lua_getfield(L, -1, name.c_str());
    if (lua_istable(L, -1)) {
        SetNum(L, k1, v1);
        if (k2) SetNum(L, k2, v2);
    }
    lua_pop(L, 2);
}
int l_setPosition(lua_State* L) {
    std::string n = S(L, 1);
    float x = N(L, 2), y = N(L, 3);
    if (!Finite(x, y)) return 0;
    if (P(L)->SetPosition(n, x, y)) SetWorldField(L, n, "x", x, "y", y);
    return 0;
}
int l_setRotation(lua_State* L) {
    std::string n = S(L, 1);
    float a = N(L, 2);
    if (P(L)->SetRotation(n, a, a)) SetWorldField(L, n, "angle", a);
    return 0;
}
// setRecordVelocity(name, on): Space (0x47a5f0). Flags the object so the frame update keeps objects.world[name].xVel / yVel / angle current for it
int l_setRecordVelocity(lua_State* L) { P(L)->SetRecordVelocity(S(L, 1), lua_toboolean(L, 2) != 0); return 0; }
int l_setVelocity(lua_State* L) { if (!Finite(N(L, 2), N(L, 3))) return 0; P(L)->SetVelocity(S(L, 1), N(L, 2), N(L, 3)); return 0; }
// Angry Birds Space: body properties (0x4... setLinearDamping, setAngularDamping, setFixedRotation, setActive, multiplyVelocity, getAngularVelocity, setAsSensor)
int BodyCmd(lua_State* L, int cmd, bool boolArg = false) {
    float r = 0, a = boolArg ? (lua_toboolean(L, 2) ? 1.0f : 0.0f) : N(L, 2);
    P(L)->BodyCommand(S(L, 1), cmd, a, r);
    return 0;
}
int l_enableAimingAid(lua_State* L) { float r = 0; P(L)->BodyCommand("", 20, lua_toboolean(L, 1) ? 1.0f : 0.0f, r); return 0; }
int l_setAimingAidSprite(lua_State* L) { float r = 0; P(L)->BodyCommand(lua_isstring(L, 1) ? lua_tostring(L, 1) : "", 21, lua_isnumber(L, 2) ? (float)lua_tonumber(L, 2) : 0.0f, r); return 0; }
int l_populateAimingAid(lua_State* L) { float r = 0; P(L)->BodyCommand("", 22, 0, r); return 0; }
int l_clearAimingAid(lua_State* L) { float r = 0; P(L)->BodyCommand("", 23, 0, r); return 0; }
int l_updateBirdTrajectoryTable(lua_State* L) { float r = 0; P(L)->BodyCommand(lua_isstring(L, 1) ? lua_tostring(L, 1) : "BirdSimulation", 24, 0, r); return 0; }
int l_spriteExists(lua_State* L) { lua_pushboolean(L, P(L)->SpriteExists(S(L, 1))); return 1; }
// (4.9) installSeasons6Natives(g, env): runs the engine's Angry Birds Seasons 6.6.2 natives (seasons6_natives.lua) with g as its _G and env as the game
// table, so a script can give Seasons code it loads into its own tables (extras/extra_scripts/23_powerups.lua) the natives the Seasons games get at start-up
int l_installSeasons6Natives(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE); luaL_checktype(L, 2, LUA_TTABLE);
    if (luaL_loadbuffer(L, (const char*)kSeasons6NativesLua, kSeasons6NativesLuaSize, "seasons6_natives.lua") != 0) return lua_error(L);
    lua_newtable(L);                                   /* the chunk's globals: _G is g, everything else the real globals */
    lua_pushvalue(L, 1); lua_setfield(L, -2, "_G");
    lua_newtable(L); lua_pushvalue(L, LUA_GLOBALSINDEX); lua_setfield(L, -2, "__index"); lua_setmetatable(L, -2);
    lua_setfenv(L, -2);
    lua_pushvalue(L, 2);
    lua_call(L, 1, 0);
    return 0;
}
// (4.5) getAimingAidPoints() -> {{x=, y=}, ...} (metres), scale, sprite, speed, spawnTime, on (new dots are being made): what the engine's aiming aid draws its dots along
int l_getAimingAidPoints(lua_State* L) {
    std::vector<float> xy; float scale, speed, spawn; std::string sprite; bool on;
    P(L)->AimingAidPoints(xy, scale, sprite, speed, spawn, on);
    lua_newtable(L);
    for (size_t i = 0; i + 1 < xy.size(); i += 2) {
        lua_newtable(L);
        lua_pushnumber(L, xy[i]); lua_setfield(L, -2, "x");
        lua_pushnumber(L, xy[i + 1]); lua_setfield(L, -2, "y");
        lua_rawseti(L, -2, (int)(i / 2) + 1);
    }
    lua_pushnumber(L, scale); lua_pushstring(L, sprite.c_str()); lua_pushnumber(L, speed); lua_pushnumber(L, spawn); lua_pushboolean(L, on);
    return 6;
}
int l_simulateAimingAid(lua_State* L) { float st[2] = {(float)luaL_optnumber(L, 5, 0), (float)luaL_optnumber(L, 6, 0)}, fo[2] = {(float)luaL_optnumber(L, 7, 0), (float)luaL_optnumber(L, 8, 0)}; lua_pushboolean(L, P(L)->AimSimulate(lua_isstring(L, 1) ? lua_tostring(L, 1) : "", N(L, 2), N(L, 3), lua_isnumber(L, 4) ? (int)lua_tonumber(L, 4) : 120, lua_isnumber(L, 5) && lua_isnumber(L, 6) ? st : nullptr, lua_isnumber(L, 7) || lua_isnumber(L, 8) ? fo : nullptr)); return 1; }
int l_setSensorGravityMask(lua_State* L) { return BodyCmd(L, 10); }
int l_setFilterMask(lua_State* L) { return BodyCmd(L, 30); }
int l_setFilterCategory(lua_State* L) { return BodyCmd(L, 31); }
int l_setStatic(lua_State* L) { float r = 0; P(L)->BodyCommand(S(L, 1), 96, B(L, 2) ? 1.0f : 0.0f, r); return 0; }
int l_setRevertGravity(lua_State* L) { float r = 0; P(L)->BodyCommand(S(L, 1), 14, B(L, 2) ? 1.0f : 0.0f, r); return 0; }
int l_setRevertGravityWithMultiplier(lua_State* L) { float r = 0; P(L)->BodyCommand(S(L, 1), 15, B(L, 2) ? 1.0f : 0.0f, r); P(L)->BodyCommand(S(L, 1), 16, NOpt(L, 3, 0), r); P(L)->BodyCommand(S(L, 1), 17, NOpt(L, 4, 0), r); return 0; }
int l_setObjectGravityCategory(lua_State* L) { return BodyCmd(L, 11); }
int l_setSensorMinimumAndMaximumForces(lua_State* L) { float r = 0; P(L)->BodyCommand(S(L, 1), 12, N(L, 2), r); P(L)->BodyCommand(S(L, 1), 13, N(L, 3), r); return 0; }
int l_setGravityForceMultiplier(lua_State* L) { float r = 0; P(L)->BodyCommand("", 8, N(L, 1), r); return 0; }
int l_getGravityForceMultiplier(lua_State* L) { float r = 1; P(L)->BodyCommand("", 9, 0, r); lua_pushnumber(L, r); return 1; }
int l_setLinearDamping(lua_State* L) { return BodyCmd(L, 1); }
int l_setAngularDamping(lua_State* L) { return BodyCmd(L, 2); }
int l_setFixedRotation(lua_State* L) { return BodyCmd(L, 3, true); }
int l_setActive(lua_State* L) { return BodyCmd(L, 4, true); }
int l_multiplyVelocity(lua_State* L) { return BodyCmd(L, 5); }
int l_setAsSensor(lua_State* L) { return BodyCmd(L, 7, true); }
int l_getAngularVelocity(lua_State* L) { float r = 0; P(L)->BodyCommand(S(L, 1), 6, 0, r); lua_pushnumber(L, r); return 1; }
int l_setAngularVelocity(lua_State* L) { P(L)->SetAngularVelocity(S(L, 1), N(L, 2)); return 0; }
int l_setSleeping(lua_State* L) { P(L)->SetSleeping(S(L, 1), B(L, 2)); return 0; }
int l_getAngle(lua_State* L) { lua_pushnumber(L, P(L)->GetAngle(S(L, 1))); return 1; }
int l_getWorldPoint(lua_State* L) {
    float wx, wy;
    P(L)->GetWorldPoint(S(L, 1), N(L, 2), N(L, 3), wx, wy);
    lua_pushnumber(L, wx);
    lua_pushnumber(L, wy);
    return 2;
}
// getVelocity(name) -> speed, vx, vy   (every game; Rio's own native returns the speed only, and a script that takes one value still gets exactly that)
//   The speed of the object's body in world units per second (0 for an unknown object), then the two components of its velocity, x to the right and y
//   downwards, as the body has them right now, whatever kind of object it is. A body that sleeps has no velocity (0, 0, 0).
int l_getVelocity(lua_State* L) {
    float vx = 0, vy = 0;
    P(L)->GetVelocity(S(L, 1), vx, vy);
    lua_pushnumber(L, P(L)->GetSpeed(S(L, 1)));
    lua_pushnumber(L, vx);
    lua_pushnumber(L, vy);
    return 3;
}
// Angry Birds Space: getLinearVelocity(name) -> vx, vy (0x47e870) and getBGColor() -> r, g, b in 0..255 (0x4626a0)
int l_getLinearVelocity(lua_State* L) {
    float vx = 0, vy = 0;
    P(L)->GetVelocity(S(L, 1), vx, vy);
    lua_pushnumber(L, vx);
    lua_pushnumber(L, vy);
    return 2;
}
// getRayCastedObjects({x1 =, y1 =, x2 =, y2 =}) -> a flat list with six entries per object the segment crosses: name, hit x, hit y, normal x, normal y, fraction (0x46f3f0)
int l_getRayCastedObjects(lua_State* L) {
    std::vector<Platform::RayCastHit> hits;
    if (lua_istable(L, 1)) P(L)->RayCastObjects(FieldN(L, 1, "x1"), FieldN(L, 1, "y1"), FieldN(L, 1, "x2"), FieldN(L, 1, "y2"), hits);
    lua_newtable(L);
    int i = 1;
    for (const auto& h : hits) {
        lua_pushlstring(L, h.name.data(), h.name.size()); lua_rawseti(L, -2, i++);
        lua_pushnumber(L, h.px); lua_rawseti(L, -2, i++);
        lua_pushnumber(L, h.py); lua_rawseti(L, -2, i++);
        lua_pushnumber(L, h.nx); lua_rawseti(L, -2, i++);
        lua_pushnumber(L, h.ny); lua_rawseti(L, -2, i++);
        lua_pushnumber(L, h.fraction); lua_rawseti(L, -2, i++);
    }
    return 1;
}
int l_getBGColor(lua_State* L) {
    float r, g, b;
    P(L)->GetBGColor(r, g, b);
    lua_pushnumber(L, r); lua_pushnumber(L, g); lua_pushnumber(L, b);
    return 3;
}
int l_hasMovingObjects(lua_State* L) { lua_pushboolean(L, P(L)->HasMovingObjects(0.5f)); return 1; }
int l_hasMovingObjectsZeroTolerance(lua_State* L) { lua_pushboolean(L, P(L)->HasMovingObjects(0.001f)); return 1; }
int l_getLocalPoint(lua_State* L) {
    float lx, ly;
    P(L)->GetLocalPoint(S(L, 1), N(L, 2), N(L, 3), lx, ly);
    lua_pushnumber(L, lx);
    lua_pushnumber(L, ly);
    return 2;
}
int l_setCollisionEnabled(lua_State* L) {
    P(L)->SetCollisionEnabled(S(L, 1), B(L, 2));
    if (PushObjectsTable(L, "world")) {          // objects.world[name].collisionEnabled follows it
        lua_getfield(L, -1, S(L, 1).c_str());
        if (lua_istable(L, -1)) SetBool(L, "collisionEnabled", B(L, 2));
        lua_pop(L, 2);
    }
    return 0;
}
// setColliderType(name, type) / getColliderType(name) -> type (-1: no such object); setColliderRule(typeA, typeB, collides) / getColliderRule(typeA, typeB)
int l_setColliderType(lua_State* L) { P(L)->SetColliderType(S(L, 1), (int)N(L, 2)); return 0; }
int l_getColliderType(lua_State* L) { lua_pushnumber(L, P(L)->ColliderType(S(L, 1))); return 1; }
// setObjectAlpha(name, alpha) / getObjectAlpha(name): transparency of one object when drawGameNative draws it (0 invisible .. 1 solid; -1: no such object)
// Space (0x47a1e0, 0x47a2e0, 0x47b8f0): per-object sprite settings; the exe also writes them into objects.world[name]
int l_setSpriteRotation(lua_State* L) {
    P(L)->SetSpriteLook(S(L, 1), 0, N(L, 2), 0);
    SetWorldField(L, S(L, 1), "spriteAngle", P(L)->GetSpriteAngle(S(L, 1)));
    return 0;
}
int l_setPivotOffset(lua_State* L) {
    P(L)->SetSpriteLook(S(L, 1), 1, N(L, 2), N(L, 3));
    SetWorldField(L, S(L, 1), "pivotOffsetX", N(L, 2), "pivotOffsetY", N(L, 3));
    return 0;
}
int l_setTextureScale(lua_State* L) { P(L)->SetSpriteLook(S(L, 1), 2, N(L, 2), 0); return 0; }
int l_setNormalTrailSprite(lua_State* L) { P(L)->SetTrailSprite(false, lua_isstring(L, 1) ? lua_tostring(L, 1) : ""); return 0; }
int l_setSpecialTrailSprite(lua_State* L) { P(L)->SetTrailSprite(true, lua_isstring(L, 1) ? lua_tostring(L, 1) : ""); return 0; }
// setObjectDecoration(name, sprite, amount, angleIncrement, scale): the engine half of Space's setDecorationObjects (0x479fb0, see space_natives.lua)
int l_setObjectDecoration(lua_State* L) { P(L)->SetDecoration(S(L, 1), S(L, 2), (int)N(L, 3), N(L, 4), N(L, 5)); return 0; }
int l_setObjectAlpha(lua_State* L) { P(L)->SetObjectAlpha(S(L, 1), N(L, 2)); return 0; }
int l_getObjectAlpha(lua_State* L) { lua_pushnumber(L, P(L)->ObjectAlpha(S(L, 1))); return 1; }
// setObjectZOrder(name, z) / getObjectZOrder(name): the draw order of one object in drawGameNative (the z_order of createBlock; higher = in front)
// v2.2.3: objects.world[name].z_order always shows the current z (a script that reads it sees what setObjectZOrder, bringObjectToFront or the console set)
int l_setObjectZOrder(lua_State* L) {
    P(L)->SetObjectZOrder(S(L, 1), N(L, 2));
    SyncWorldZ(L, S(L, 1), P(L)->ObjectZOrder(S(L, 1)));
    return 0;
}
// nil for an object that does not exist (before: -1e9)
int l_getObjectZOrder(lua_State* L) {
    float z = P(L)->ObjectZOrder(S(L, 1));
    if (z <= -1e8f) lua_pushnil(L); else lua_pushnumber(L, z);
    return 1;
}
// bringObjectToFront(name) / sendObjectToBack(name) -> the new z_order: in front of / behind every other object
int l_moveObjectZ(lua_State* L, bool front) {
    float z = P(L)->MoveObjectZ(S(L, 1), front);
    if (z <= -1e8f) { lua_pushnil(L); return 1; }
    SyncWorldZ(L, S(L, 1), z);
    lua_pushnumber(L, z);
    return 1;
}
int l_bringObjectToFront(lua_State* L) { return l_moveObjectZ(L, true); }
int l_sendObjectToBack(lua_State* L) { return l_moveObjectZ(L, false); }
// getObjectDrawOrder() -> { name, ... } the objects of drawGameNative from the back to the front
int l_getObjectDrawOrder(lua_State* L) {
    std::vector<std::string> names = P(L)->GameDrawOrder();
    lua_createtable(L, (int)names.size(), 0);
    for (size_t i = 0; i < names.size(); i++) { lua_pushlstring(L, names[i].data(), names[i].size()); lua_rawseti(L, -2, (int)i + 1); }
    return 1;
}
// getRenderZ(): the z of the render state (setRenderZ(z) sets it alone)
int l_getRenderZ(lua_State* L) { lua_pushnumber(L, P(L)->RenderZ()); return 1; }
int l_setColliderRule(lua_State* L) { P(L)->SetColliderRule((int)N(L, 1), (int)N(L, 2), B(L, 3)); return 0; }
int l_getColliderRule(lua_State* L) { lua_pushboolean(L, P(L)->ColliderRule((int)N(L, 1), (int)N(L, 2))); return 1; }
// setPolygonRadius(r) / getPolygonRadius(): the skin of the boxes and polygons that are created afterwards (Angry Birds Rio's Box2D 2.2)
int l_setPolygonRadius(lua_State* L) { P(L)->SetPolygonRadius(N(L, 1)); return 0; }
int l_getPolygonRadius(lua_State* L) { lua_pushnumber(L, P(L)->PolygonRadius()); return 1; }
int l_removeJointsFromObject(lua_State* L) { P(L)->RemoveJointsFromObject(S(L, 1)); return 0; }
// getIntersectingObjects{ x, y, left, right, down, up } -> { name, name, ... } (the scripts read the names as the values)
bool RioMode(lua_State* L);
// predictCollision(nameA, nameB [, restitution]) -> table
//   Works out what would happen if two objects met, from where they are and how they move right now. Nothing is simulated and nothing is changed, so a
//   script can ask before a bird is launched or every frame. Both arguments are object names (the names objects.world uses). A name that is not an
//   object is not an error: the table is { valid = false, collides = false, filtered = false } and nothing else.
//   The hit is Box2D's single-contact resolution on the real shapes: the closest points of the bodies' fixtures give the contact point (contactX,
//   contactY) and the normal (nx, ny, from A to B); a normal impulse gives the bounce, a friction impulse along the tangent (ny, -nx), limited to
//   friction * normal impulse, gives the slide, and both act at the contact point so the bodies' inertia and spin (aAngVel / bAngVel) take part.
//   Optional arguments 4 to 7 (aVx, aVy, bVx, bVy) replace the bodies' present velocities for the estimate; nil or left out keeps the present one.
//   restitution is optional: left out, the larger of the fixtures' restitutions is used (as Box2D does), and Box2D's velocity threshold of 1 applies.
//   Fields: valid, filtered, collides, exactShapes, distance, gap, contactX, contactY, nx, ny, relVx, relVy, normalSpeed, tangentSpeed, closingSpeed,
//   timeToContact, massA, massB, restitution, friction, impulse, tangentImpulse, aVx, aVy, bVx, bVy, aAngVel, bAngVel, energyLost (see the README).
//   Box2D 2.1 worlds do not query the shapes: exactShapes is false and the contact is taken on the line between the centres, without spin.
//   Angles are not returned because they follow from the velocities: math.atan2(vy, vx) for a direction, math.atan2(ny, nx) for the contact.
// applySensorForces(sensor, object) (Stella's native_applySensorForces, 0x55ac4): the pull of one gravitation (or water) sensor on one object, applied
// once now; true when a force was applied (the retail native returns nothing)
int l_applySensorForces(lua_State* L) { lua_pushboolean(L, P(L)->ApplySensorForces(S(L, 1), S(L, 2))); return 1; }

// Stella's polygon natives. A point list is {{x = , y = }, ...} counted from 1 (a missing x or y reads 0, as the game's getfield does).
static void ReadPointList(lua_State* L, int idx, std::vector<float>& out) {
    out.clear();
    if (!lua_istable(L, idx)) return;
    int n = (int)lua_objlen(L, idx);
    for (int i = 1; i <= n; i++) {
        lua_rawgeti(L, idx, i);
        float x = 0, y = 0;
        if (lua_istable(L, -1)) {
            lua_getfield(L, -1, "x"); x = (float)lua_tonumber(L, -1); lua_pop(L, 1);
            lua_getfield(L, -1, "y"); y = (float)lua_tonumber(L, -1); lua_pop(L, 1);
        }
        lua_pop(L, 1);
        out.push_back(x); out.push_back(y);
    }
}
static void PushPointList(lua_State* L, const std::vector<float>& pts) {
    lua_createtable(L, (int)(pts.size() / 2), 0);
    for (size_t i = 0; i + 1 < pts.size(); i += 2) {
        lua_createtable(L, 0, 2);
        lua_pushnumber(L, pts[i]); lua_setfield(L, -2, "x");
        lua_pushnumber(L, pts[i + 1]); lua_setfield(L, -2, "y");
        lua_rawseti(L, -2, (int)(i / 2) + 1);
    }
}
// getObjectVertices(name) (0x54df4): one point list per fixture, in the body's fixture order; each vertex is the object's
// position plus the local vertex (the body's angle is left out, as in the game). A circle gives an empty list; no object, {}
int l_getObjectVertices(lua_State* L) {
    std::vector<std::vector<float>> polys;
    P(L)->ObjectVertices(S(L, 1), polys);
    lua_createtable(L, (int)polys.size(), 0);
    for (size_t i = 0; i < polys.size(); i++) { PushPointList(L, polys[i]); lua_rawseti(L, -2, (int)i + 1); }
    return 1;
}
// decomposePolygon(points) (0x392fc): the convex pieces (at most 8 points each) of Box2D's contributed DecomposeConvex, see
// physics/b2_polygon_decompose.h; fewer than 3 points or no triangle gives {}
int l_decomposePolygon(lua_State* L) {
    std::vector<float> pts;
    ReadPointList(L, 1, pts);
    std::vector<std::vector<float>> pieces;
    int n = b2poly::DecomposeConvex(pts, pieces);
    lua_createtable(L, n > 0 ? n : 0, 0);
    for (int i = 0; i < n && i < (int)pieces.size(); i++) { PushPointList(L, pieces[(size_t)i]); lua_rawseti(L, -2, i + 1); }
    return 1;
}
// objectAndTrackOverlap(name, track) (0x3e5e4): does the object's first fixture touch the open line through track.points (metres)?
int l_objectAndTrackOverlap(lua_State* L) {
    std::vector<float> pts;
    if (lua_istable(L, 2)) { lua_getfield(L, 2, "points"); ReadPointList(L, lua_gettop(L), pts); lua_pop(L, 1); }
    lua_pushboolean(L, P(L)->ObjectTrackOverlap(S(L, 1), pts));
    return 1;
}
// drawPolygon(points, x, y, r, g, b, a) (0x43cf8): the polygon filled, moved by (x, y), in the world's view (metres), colour 0 to 1
int l_drawPolygon(lua_State* L) {
    std::vector<float> pts;
    ReadPointList(L, 1, pts);
    P(L)->DrawWorldPolygon(pts, (float)lua_tonumber(L, 2), (float)lua_tonumber(L, 3), (float)lua_tonumber(L, 4), (float)lua_tonumber(L, 5),
                           (float)lua_tonumber(L, 6), (float)lua_tonumber(L, 7));
    return 0;
}
// shareScreenShot() (Stella native_shareScreenShot, 0x552dc): the frame being drawn is saved as Stella_Screenshot<n>.png in the save folder
int l_shareScreenShot(lua_State* L) { (void)L; P(L)->ShareScreenShot(); return 0; }

// ---- Classic 4.0 (PC) natives, matched against its AngryBirds.exe (GameLua)
// getRadius(name) (0x42eed0): the object's +0x110: createCircle's radius (or resizeCircle's), -1 for a polygon, 0 for a box; nil for no object
int l_getRadius(lua_State* L) { float r = 0; if (!P(L)->ObjectRadiusField(S(L, 1), r)) { lua_pushnil(L); return 1; } lua_pushnumber(L, r); return 1; }
// useAsBackgroundMask(name) (0x4293f0): sets +0x128; the object is drawn as a textured polygon in the batch drawn before the other textured blocks
int l_useAsBackgroundMask(lua_State* L) { P(L)->SetObjectBackgroundMask(S(L, 1)); return 0; }
// setGravityEnabled(name, on) / isGravityEnabled(name) (0x429320 / 0x429380): the byte at +0x29, true from the start; nothing else in the game reads it
int l_setGravityEnabled(lua_State* L) { P(L)->SetObjectGravityEnabled(S(L, 1), lua_toboolean(L, 2) != 0); return 0; }
int l_isGravityEnabled(lua_State* L) { bool on = true; P(L)->ObjectGravityEnabled(S(L, 1), on); lua_pushboolean(L, on); return 1; }
// getJointList(name) (0x424830): the names of the joints whose end1 or end2 is the object, in the order they were made, from 1
int l_getJointList(lua_State* L) {
    std::vector<std::string> j = P(L)->ObjectJoints(S(L, 1));
    lua_createtable(L, (int)j.size(), 0);
    for (size_t i = 0; i < j.size(); i++) { lua_pushstring(L, j[i].c_str()); lua_rawseti(L, -2, (int)i + 1); }
    return 1;
}
// toNewTimeFormat(t) (0x41baf0): {year, month} of today (local time) with day / hour / minutes / seconds taken from t.d / t.h / t.m / t.s
int l_toNewTimeFormat(lua_State* L) {
    std::time_t now = std::time(nullptr);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    auto field = [&](const char* k) { float v = 0; if (lua_istable(L, 1)) { lua_getfield(L, 1, k); v = (float)lua_tonumber(L, -1); lua_pop(L, 1); } return v; };
    lua_createtable(L, 0, 6);
    lua_pushnumber(L, (float)(tmv.tm_year + 1900)); lua_setfield(L, -2, "year");
    lua_pushnumber(L, (float)(tmv.tm_mon + 1)); lua_setfield(L, -2, "month");
    lua_pushnumber(L, field("d")); lua_setfield(L, -2, "day");
    lua_pushnumber(L, field("h")); lua_setfield(L, -2, "hour");
    lua_pushnumber(L, field("m")); lua_setfield(L, -2, "minutes");
    lua_pushnumber(L, field("s")); lua_setfield(L, -2, "seconds");
    return 1;
}
// native_sumLuaIntegerTableToString(t) (0x42b0b0): t[1] + t[2] + ... (each rounded down, as a 64-bit whole number) as a string
int l_sumLuaIntegerTableToString(lua_State* L) {
    long long sum = 0;
    if (lua_istable(L, 1)) {
        for (int i = 1;; i++) {
            lua_rawgeti(L, 1, i);
            if (lua_isnil(L, -1)) { lua_pop(L, 1); break; }
            sum += (long long)std::floor((float)lua_tonumber(L, -1));
            lua_pop(L, 1);
        }
    }
    lua_pushstring(L, std::to_string(sum).c_str());
    return 1;
}
// SHA-1 of a byte string, as lowercase hex
static std::string Sha1Hex(const std::string& msg) {
    uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    std::string m = msg;
    uint64_t bits = (uint64_t)msg.size() * 8;
    m.push_back((char)0x80);
    while (m.size() % 64 != 56) m.push_back('\0');
    for (int i = 7; i >= 0; i--) m.push_back((char)((bits >> (i * 8)) & 0xff));
    auto rol = [](uint32_t v, int s) { return (v << s) | (v >> (32 - s)); };
    for (size_t off = 0; off < m.size(); off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++) w[i] = ((uint32_t)(uint8_t)m[off + i * 4] << 24) | ((uint32_t)(uint8_t)m[off + i * 4 + 1] << 16) | ((uint32_t)(uint8_t)m[off + i * 4 + 2] << 8) | (uint32_t)(uint8_t)m[off + i * 4 + 3];
        for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999u; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1u; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
            else { f = b ^ c ^ d; k = 0xCA62C1D6u; }
            uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol(b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }
    char out[41];
    for (int i = 0; i < 5; i++) std::snprintf(out + i * 8, 9, "%08x", h[i]);
    return std::string(out, 40);
}
// native_getUnlockRequestChecksum(a, b) (0x42a0b0): lowercase hex SHA-1 of (last argument .. "ShameOnYouHacker" .. the one before it)
int l_getUnlockRequestChecksum(lua_State* L) {
    int n = lua_gettop(L);
    std::string last = n >= 1 && lua_isstring(L, n) ? lua_tostring(L, n) : "";
    std::string before = n >= 2 && lua_isstring(L, n - 1) ? lua_tostring(L, n - 1) : "";
    lua_pushstring(L, Sha1Hex(last + "ShameOnYouHacker" + before).c_str());
    return 1;
}
// captureScreen(file) (0x424ad0): the frame being drawn is written to that file (save folder, .png added) once it is finished
int l_captureScreen(lua_State* L) { P(L)->CaptureScreen(S(L, 1)); return 0; }
// setMousePosition(x, y) (0x41aca0): the system cursor moves to that point of the screen
int l_setMousePosition(lua_State* L) { P(L)->SetMousePosition(N(L, 1), N(L, 2)); return 0; }
// removeTemporaryLevel(name) (0x430ec0): deletes the editor's play-test level file (name must contain "temp")
int l_removeTemporaryLevel(lua_State* L) { P(L)->RemoveTemporaryLevel(S(L, 1)); return 0; }
// Text input fields (createTextInputField(name) 0x42de70, removeTextInputField 0x42df40, activateTextInputField 0x423de0, deactivateTextInputField 0x423f80):
// what is typed while a field is active goes into the global textInputFields[name]
static void TextFieldTable(lua_State* L) {
    PushEnv(L);
    lua_getfield(L, -1, "textInputFields");
    if (!lua_istable(L, -1)) { lua_pop(L, 1); lua_newtable(L); lua_pushvalue(L, -1); lua_setfield(L, -3, "textInputFields"); }
    lua_remove(L, -2);
}
int l_createTextInputField(lua_State* L) {
    std::string n = S(L, 1);
    TextFieldTable(L);
    lua_getfield(L, -1, n.c_str());
    bool had = lua_isstring(L, -1) != 0;
    lua_pop(L, 1);
    if (!had) { lua_pushstring(L, ""); lua_setfield(L, -2, n.c_str()); }
    lua_pop(L, 1);
    return 0;
}
static bool TextFieldExists(lua_State* L, const std::string& name) {
    TextFieldTable(L);
    lua_getfield(L, -1, name.c_str());
    bool ok = !lua_isnil(L, -1);
    lua_pop(L, 2);
    if (!ok) P(L)->Print("Tried to access non-existant text input field!");   // the game's own message
    return ok;
}
int l_removeTextInputField(lua_State* L) {
    std::string n = S(L, 1);
    TextFieldTable(L); lua_pushnil(L); lua_setfield(L, -2, n.c_str()); lua_pop(L, 1);
    P(L)->SetActiveTextField("");
    return 0;
}
int l_activateTextInputField(lua_State* L) { std::string n = S(L, 1); if (TextFieldExists(L, n)) P(L)->SetActiveTextField(n); return 0; }
int l_deactivateTextInputField(lua_State* L) { if (TextFieldExists(L, S(L, 1))) P(L)->SetActiveTextField(""); return 0; }
// setThemeTintColour(r, g, b) (0x41b8a0), setThemeRectColour(i, r, g, b, a) (0x41b7f0), setThemeLayerTintColour(i, r, g, b, a) (0x41b860):
// colours 0 to 255 (the game keeps bytes); i counts the theme's background layers from 0
static float Byte(lua_State* L, int i) { return (float)((int)N(L, i) & 255); }
int l_setThemeTintColour(lua_State* L) { P(L)->SetThemeTint(Byte(L, 1), Byte(L, 2), Byte(L, 3)); return 0; }
int l_setThemeRectColour(lua_State* L) { P(L)->SetThemeLayerColour((int)N(L, 1), Byte(L, 2), Byte(L, 3), Byte(L, 4), Byte(L, 5), false); return 0; }
int l_setThemeLayerTintColour(lua_State* L) { P(L)->SetThemeLayerColour((int)N(L, 1), Byte(L, 2), Byte(L, 3), Byte(L, 4), Byte(L, 5), true); return 0; }
// res.getCompoSpriteData(name) (0x452470): {{sprite, x, y}, ...} for every part, from 1
int r_getCompoSpriteData(lua_State* L) {
    std::string c = S(L, 1);
    int n = P(L)->CompoEntryCount(c);
    lua_newtable(L);
    for (int i = 0; i < n; i++) {
        Platform::CompoEntryInfo e;
        if (!P(L)->GetCompoEntry(c, i, e)) continue;
        lua_createtable(L, 3, 0);
        lua_pushstring(L, e.sprite.c_str()); lua_rawseti(L, -2, 1);
        lua_pushnumber(L, e.x); lua_rawseti(L, -2, 2);
        lua_pushnumber(L, e.y); lua_rawseti(L, -2, 3);
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}
static int CompoIndexArg(lua_State* L, const std::string& c, int idx) {
    if (lua_type(L, idx) == LUA_TNUMBER) return (int)lua_tonumber(L, idx);   // counted from 0, as in the game
    return P(L)->CompoEntryIndex(c, lua_isstring(L, idx) ? lua_tostring(L, idx) : "");
}
// res.getCompoSpriteEntry(name, part) (0x4526f0): {name, x, y, scaleX, scaleY, angle, flipX, flipY, visible}; part is a number from 0 or a sprite name
int r_getCompoSpriteEntry(lua_State* L) {
    std::string c = S(L, 1);
    Platform::CompoEntryInfo e;
    if (P(L)->CompoEntryCount(c) < 0) { P(L)->Print("Could not find composprite (for get): " + c); lua_pushnil(L); return 1; }
    if (!P(L)->GetCompoEntry(c, CompoIndexArg(L, c, 2), e)) { lua_pushnil(L); return 1; }
    lua_createtable(L, 0, 9);
    lua_pushstring(L, e.sprite.c_str()); lua_setfield(L, -2, "name");
    lua_pushnumber(L, e.x); lua_setfield(L, -2, "x");
    lua_pushnumber(L, e.y); lua_setfield(L, -2, "y");
    lua_pushnumber(L, e.scaleX); lua_setfield(L, -2, "scaleX");
    lua_pushnumber(L, e.scaleY); lua_setfield(L, -2, "scaleY");
    lua_pushnumber(L, e.angle); lua_setfield(L, -2, "angle");
    lua_pushboolean(L, e.flipX); lua_setfield(L, -2, "flipX");
    lua_pushboolean(L, e.flipY); lua_setfield(L, -2, "flipY");
    lua_pushboolean(L, e.visible); lua_setfield(L, -2, "visible");
    return 1;
}
// res.setCompoSpriteEntry(name, part, t) (0x452a90): the fields of t that are given replace the part's
int r_setCompoSpriteEntry(lua_State* L) {
    std::string c = S(L, 1);
    if (P(L)->CompoEntryCount(c) < 0) { P(L)->Print("Could not find composprite (for set): " + c); return 0; }
    int i = CompoIndexArg(L, c, 2);
    Platform::CompoEntryInfo e;
    if (!P(L)->GetCompoEntry(c, i, e) || !lua_istable(L, 3)) return 0;
    lua_getfield(L, 3, "name"); if (lua_isstring(L, -1)) e.sprite = lua_tostring(L, -1); lua_pop(L, 1);
    auto num = [&](const char* k, float& v) { lua_getfield(L, 3, k); if (lua_isnumber(L, -1)) v = (float)lua_tonumber(L, -1); lua_pop(L, 1); };
    auto flag = [&](const char* k, bool& v) { lua_getfield(L, 3, k); if (lua_isboolean(L, -1)) v = lua_toboolean(L, -1) != 0; lua_pop(L, 1); };
    num("x", e.x); num("y", e.y); num("scaleX", e.scaleX); num("scaleY", e.scaleY); num("angle", e.angle);
    flag("flipX", e.flipX); flag("flipY", e.flipY); flag("visible", e.visible);
    P(L)->SetCompoEntry(c, i, e);
    return 0;
}
// Stella's simulation natives: getSimulationTrajectoryPoints() (0x34e9c) is the points updateBirdTrajectoryTable stored, {x = , y = } in metres from
// index 1; ClearSimulationTrajectory() (0x34e90) empties that list; native_drawSimulationTrajectory() (0x49bb8) draws the aiming aid when it is on;
// native_setAdditionalBirdGravity(g) (0x34e88) is a downward force of g times the bird's mass in the simulation only (0 or less: none, -1 at start)
int l_getSimulationTrajectoryPoints(lua_State* L) {
    std::vector<std::pair<float, float>> pts;
    P(L)->SimulationTrajectory(pts);
    lua_createtable(L, (int)pts.size(), 0);
    for (size_t i = 0; i < pts.size(); i++) {
        lua_createtable(L, 0, 2);
        lua_pushnumber(L, pts[i].first); lua_setfield(L, -2, "x");
        lua_pushnumber(L, pts[i].second); lua_setfield(L, -2, "y");
        lua_rawseti(L, -2, (int)i + 1);
    }
    return 1;
}
int l_ClearSimulationTrajectory(lua_State* L) { float r = 0; P(L)->BodyCommand("", 25, 0, r); return 0; }
int l_drawSimulationTrajectory(lua_State* L) { float r = 0; P(L)->BodyCommand("", 26, 0, r); return 0; }
int l_setAdditionalBirdGravity(lua_State* L) { float r = 0; P(L)->BodyCommand("", 27, N(L, 1), r); return 0; }

// setThemeForegroundOffsetY(layer, y) (Classic 3.x, GameLua::setThemeForegroundOffsetY: the float at +0x38 of foreground record `layer`, counted from 0): the
// layer's y offset in world pixels; the Waves level effect moves the sea and the foam with it
int l_setThemeForegroundOffsetY(lua_State* L) { P(L)->SetThemeForegroundOffsetY((int)N(L, 1), N(L, 2)); return 0; }

int l_predictCollision(lua_State* L) {
    // optional arguments 4 to 7: the velocities to test with, A's x and y then B's x and y; nil or left out keeps the body's present velocity
    float vel[4];
    for (int i = 0; i < 4; i++) vel[i] = lua_isnoneornil(L, 4 + i) ? std::nanf("") : N(L, 4 + i);
    CollisionPrediction c = P(L)->PredictCollision(S(L, 1), S(L, 2), lua_isnoneornil(L, 3) ? -1.0f : N(L, 3), vel);
    lua_newtable(L);
    auto num = [&](const char* k, float v) { lua_pushnumber(L, v); lua_setfield(L, -2, k); };
    auto flag = [&](const char* k, bool v) { lua_pushboolean(L, v); lua_setfield(L, -2, k); };
    flag("valid", c.valid); flag("collides", c.collides); flag("filtered", c.filtered);
    if (!c.valid) return 1;
    num("distance", c.distance); num("gap", c.gap); num("nx", c.nx); num("ny", c.ny);
    num("relVx", c.relVx); num("relVy", c.relVy); num("closingSpeed", c.closingSpeed); num("timeToContact", c.timeToContact);
    num("impulse", c.impulse); num("restitution", c.restitution); num("massA", c.massA); num("massB", c.massB);
    num("aVx", c.aVx); num("aVy", c.aVy); num("bVx", c.bVx); num("bVy", c.bVy); num("energyLost", c.energyLost);
    flag("exactShapes", c.exactShapes); num("contactX", c.contactX); num("contactY", c.contactY);
    num("normalSpeed", c.normalSpeed); num("tangentSpeed", c.tangentSpeed); num("friction", c.friction); num("tangentImpulse", c.tangentImpulse);
    num("aAngVel", c.aAngVel); num("bAngVel", c.bAngVel);
    return 1;
}
// ---- gravity of a single object, independent of the world's ----------------------------------------------------------------------------------------
// setObjectGravity(name, gx, gy) -> true, or false when there is no such object.
//   Gives the object a gravity of its own: from now on it accelerates by (gx, gy) world units per second squared instead of by the world's gravity.
//   The axes are the world's, the ones getVelocity / setVelocity / setPosition use, so (0, 0) is weightless, the world's own value changes nothing, and
//   the opposite of the world's value turns the world upside down for this one object: the ground becomes the sky and it falls the other way, while
//   everything else still falls the usual way. Any other direction works the same: (gx, 0) is a wall that pulls sideways. Gravitation sensors still
//   act on the object on top of this, as they do on any body. A sleeping object is woken so it starts to move at once. Static bodies are not affected
//   (they do not move), and the call is remembered until resetObjectGravity.
int l_setObjectGravity(lua_State* L) { lua_pushboolean(L, P(L)->SetOwnGravityVector(S(L, 1), N(L, 2), N(L, 3))); return 1; }
// setObjectGravityScale(name, scale) -> true, or false when there is no such object.
//   Gives the object the world's gravity times `scale`, whatever the world's gravity is (it follows the world if that changes, for example in a
//   level that sets its own). 1 is normal, 0 is weightless, 0.2 a floaty moon-like object, 3 a heavy one, and -1 turns it round exactly: the
//   object falls upwards as fast as everything else falls down. The factor multiplies the world's gravity, so in a world whose gravity is 0 (Angry Birds
//   Space) it changes nothing: use setObjectGravity there.
int l_setObjectGravityScale(lua_State* L) { lua_pushboolean(L, P(L)->SetOwnGravityScale(S(L, 1), N(L, 2))); return 1; }
// resetObjectGravity(name) -> true, or false when there is no such object.
//   Takes the object back to the world's gravity (and undoes setObjectGravity and setObjectGravityScale). Its speed stays as it is.
int l_resetObjectGravity(lua_State* L) { lua_pushboolean(L, P(L)->ResetOwnGravity(S(L, 1))); return 1; }
// getObjectGravity(name) -> gx, gy, mode, scale; nil when there is no such object.
//   The acceleration the object has from gravity now (its own, or the world's times its factor, or the world's), and where it comes from: mode is
//   "world", "vector" (setObjectGravity) or "scale" (setObjectGravityScale); scale is the factor of the last one (1 otherwise).
int l_getObjectGravity(lua_State* L) {
    int mode; float gx, gy, scale;
    if (!P(L)->GetOwnGravity(S(L, 1), mode, gx, gy, scale)) { lua_pushnil(L); return 1; }
    lua_pushnumber(L, gx); lua_pushnumber(L, gy); lua_pushstring(L, mode == 1 ? "vector" : mode == 2 ? "scale" : "world"); lua_pushnumber(L, scale);
    return 4;
}
int l_getIntersectingObjects(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    // Seasons passes the sizes of the four sides; Rio passes signed offsets (left and down are negative)
    // Space (game.lua makeExplosion) passes left = -R, right = R, down = -R, up = R as well
    static int isSpace = -1;
    if (isSpace < 0) isSpace = IsSpaceData(L) ? 1 : 0;
    float sideSign = (RioMode(L) || isSpace) ? -1.0f : 1.0f;
    std::vector<std::string> names = P(L)->IntersectingObjects(FieldN(L, 1, "x"), FieldN(L, 1, "y"), sideSign * FieldN(L, 1, "left"),
                                                               FieldN(L, 1, "right"), sideSign * FieldN(L, 1, "down"), FieldN(L, 1, "up"));
    lua_newtable(L);
    bool haveWorld = PushObjectsTable(L, "world");     // only objects the scripts still know (they index objects.world[name])
    int n = 0;
    for (const std::string& name : names) {
        if (haveWorld) {
            lua_getfield(L, -1, name.c_str());
            bool known = lua_istable(L, -1);
            lua_pop(L, 1);
            if (!known) continue;
        }
        lua_pushlstring(L, name.data(), name.size());
        lua_rawseti(L, haveWorld ? -3 : -2, ++n);
    }
    if (haveWorld) lua_pop(L, 1);
    return 1;
}
// setBodyType(name, "static" | "dynamic" | "kinematic") (Friends 2.0.0: the Christmas slingshot and the Halloween pigs move objects that
// forces do not push, then let them fall again)
// getBodyType(name): "static", "dynamic" or "kinematic" (3.7.1; what setBodyType and setObjectParameter(name, 2, ...) set)
int l_getBodyType(lua_State* L) {
    float t = 1;
    if (!P(L)->BodyCommand(S(L, 1), 95, 0, t)) { lua_pushnil(L); return 1; }
    lua_pushstring(L, (int)t == 0 ? "static" : (int)t == 2 ? "kinematic" : "dynamic");
    return 1;
}
int l_setBodyType(lua_State* L) {
    std::string t = lua_isstring(L, 2) ? lua_tostring(L, 2) : "dynamic";
    P(L)->SetObjectParameter(S(L, 1), 9000, t == "static" ? 0.0f : t == "kinematic" ? 2.0f : 1.0f);
    return 0;
}

int l_setObjectParameter(lua_State* L) {
    int id = (int)N(L, 2);
    float value = N(L, 3);
    PushEnv(L);
    lua_getfield(L, -1, "rioMode");
    bool rio = lua_toboolean(L, -1) != 0;
    lua_pop(L, 2);
    // Angry Birds Rio: 6 and 7 are bounce multipliers, not Seasons' "use the scale", and a scale of its own applies as is
    if (rio && (id == 6 || id == 7)) { P(L)->SetObjectParameter(S(L, 1), id + 100, value); return 0; }
    P(L)->SetObjectParameter(S(L, 1), id, value);
    if (rio && id == 5) P(L)->SetObjectParameter(S(L, 1), 6, value != 1.0f ? 1.0f : 0.0f);
    return 0;
}
// ---- v2.4 natives, every game
// setScale(name, sx [, sy]) / getScale(name) -> sx, sy: the scale the sprite of an object is drawn with (what setObjectParameter(name, 5, v) sets; a missing sy
// means sy = sx). Turns scaled drawing on in the games that need it. It scales the picture only: the shape stays as it is (resizeCircle changes the shape).
// (4.1) setRenderScale(sx [, sy [, cx, cy]]) / getRenderScale() -> sx, sy, cx, cy: the scale of everything drawn after it, grown from the point (cx, cy) (the middle of the
// screen when they are left out), so the pictures stay where their positions say. setRenderState scales from the corner (0, 0): positions then have to be divided by the scale.
// setRenderScale replaces the translation of the render state; a later setRenderState replaces the scale. setScale(sx, ...) and getScale() with numbers or nothing do the same.
int l_setRenderScale(lua_State* L) {
    float sx = N(L, 1), sy = lua_isnumber(L, 2) ? N(L, 2) : sx, cx, cy;
    if (lua_isnumber(L, 3) && lua_isnumber(L, 4)) { cx = N(L, 3); cy = N(L, 4); }
    else {
        lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
        lua_getfield(L, -1, "screenWidth"); cx = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) * 0.5f : 0; lua_pop(L, 1);
        lua_getfield(L, -1, "screenHeight"); cy = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) * 0.5f : 0; lua_pop(L, 2);
    }
    P(L)->SetRenderScaleAround(sx, sy, cx, cy);
    return 0;
}
int l_getRenderScale(lua_State* L) {
    float sx, sy, cx, cy;
    P(L)->GetRenderScaleAround(sx, sy, cx, cy);
    lua_pushnumber(L, sx); lua_pushnumber(L, sy); lua_pushnumber(L, cx); lua_pushnumber(L, cy);
    return 4;
}
int l_setScale(lua_State* L) {
    if (lua_isnumber(L, 1)) return l_setRenderScale(L);          // setScale(2): the whole render state, around the middle of the screen
    float sx = N(L, 2), sy = lua_isnumber(L, 3) ? N(L, 3) : sx;
    P(L)->SetObjectScale(S(L, 1), sx, sy);
    return 0;
}
int l_getScale(lua_State* L) {
    if (lua_gettop(L) == 0 || lua_isnumber(L, 1)) return l_getRenderScale(L);
    float sx = 1, sy = 1;
    if (!P(L)->GetObjectScale(S(L, 1), sx, sy)) { lua_pushnil(L); return 1; }
    lua_pushnumber(L, sx); lua_pushnumber(L, sy);
    return 2;
}
// (4.6) scaleObject(name, factor [, factorY]): the object's picture and its body grow together (setScale only changes the picture). A single polygon fixture
// has its points scaled about the body's position, a circle its radius; an object of several fixtures only gets the picture. Returns the new scale x, y
int l_scaleObject(lua_State* L) {
    const std::string n = S(L, 1);
    const float fx = N(L, 2), fy = lua_isnumber(L, 3) ? N(L, 3) : fx;
    float sx = 1, sy = 1;
    if (!P(L)->GetObjectScale(n, sx, sy)) { lua_pushnil(L); return 1; }
    P(L)->SetObjectScale(n, sx * fx, sy * fy);
    std::vector<std::vector<float>> polys;
    float ox = 0, oy = 0;
    if (PushObjectsTable(L, "world")) {
        lua_getfield(L, -1, n.c_str());
        if (lua_istable(L, -1)) { lua_getfield(L, -1, "x"); ox = (float)lua_tonumber(L, -1); lua_pop(L, 1); lua_getfield(L, -1, "y"); oy = (float)lua_tonumber(L, -1); lua_pop(L, 1); }
        lua_pop(L, 2);
    }
    if (P(L)->ObjectVertices(n, polys) && polys.size() == 1 && polys[0].size() >= 6) {
        std::vector<float> xy(polys[0].size());
        for (size_t i = 0; i + 1 < xy.size(); i += 2) { xy[i] = (polys[0][i] - ox) * fx; xy[i + 1] = (polys[0][i + 1] - oy) * fy; }
        P(L)->ResizeObjectPolygon(n, xy);
    } else {
        float r = 0;
        if (P(L)->ObjectRadiusField(n, r) && r > 0) P(L)->ResizeObjectCircle(n, r * fx);
    }
    lua_pushnumber(L, sx * fx); lua_pushnumber(L, sy * fy);
    return 2;
}
// setSpeedCap(name, maxSpeed [, maxVx, maxVy]) / getSpeedCap(name) -> maxSpeed, maxVx, maxVy / clearSpeedCap(name): the object's velocity is brought back under the
// limits after every physics step (0 or nil: no limit on that one). Only this object; the global setMaxTranslation is not touched.
int l_setSpeedCap(lua_State* L) { P(L)->SetSpeedCap(S(L, 1), NOpt(L, 2, 0), NOpt(L, 3, 0), NOpt(L, 4, 0)); return 0; }
int l_clearSpeedCap(lua_State* L) { P(L)->SetSpeedCap(S(L, 1), 0, 0, 0); return 0; }
int l_getSpeedCap(lua_State* L) {
    float a = 0, b = 0, c = 0;
    if (!P(L)->GetSpeedCap(S(L, 1), a, b, c)) { lua_pushnil(L); return 1; }
    lua_pushnumber(L, a); lua_pushnumber(L, b); lua_pushnumber(L, c);
    return 3;
}
// getTouchingObjects(name) -> { names }: every object the body touches right now (its contact list, this very step; sensors and disabled contacts included)
int l_getTouchingObjects(lua_State* L) {
    std::vector<std::string> names = P(L)->TouchingObjects(S(L, 1));
    lua_newtable(L);
    for (size_t i = 0; i < names.size(); i++) { lua_pushlstring(L, names[i].data(), names[i].size()); lua_rawseti(L, -2, (int)i + 1); }
    return 1;
}
// rayCast(x1, y1, x2, y2 [, all [, shape]]) with Box2D's own ray cast. Without `all`: name, hitX, hitY, normalX, normalY, fraction, centreX, centreY of the nearest object (nil if none).
// With all = true: a table of { name, x, y, nx, ny, fraction, cx, cy } for every object the segment crosses, nearest first.
// `shape` (a table) turns the ray into a shape cast: the shape is swept along the segment (Box2D time of impact) and cx, cy are where its centre is when it touches.
//   { radius = r }                    circle
//   { sides = n, radius = r }         regular polygon (n 3..8; 8 = octagon), radius = centre to corner
//   { w = w, h = h }                  box (full width / height)
//   { points = {x1, y1, x2, y2, ...} } convex polygon around the centre (3..8 points)
//   angle = a rotates the shape; skip = "name" leaves that object out (the caster)
int l_rayCast(lua_State* L) {
    std::vector<Platform::RayCastHit> hits;
    Platform::CastShapeSpec spec;
    std::string skip;
    if (lua_istable(L, 6)) {
        auto num = [&](const char* k, float d) { lua_getfield(L, 6, k); float v = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : d; lua_pop(L, 1); return v; };
        float r = num("radius", 0), sides = num("sides", 0), w = num("w", 0), h = num("h", 0);
        spec.angle = num("angle", 0);
        lua_getfield(L, 6, "skip"); if (lua_isstring(L, -1)) skip = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getfield(L, 6, "points");
        if (lua_istable(L, -1)) {
            int n = (int)lua_objlen(L, -1);
            for (int i = 1; i <= n; i++) { lua_rawgeti(L, -1, i); spec.pts.push_back((float)lua_tonumber(L, -1)); lua_pop(L, 1); }
            if (spec.pts.size() >= 6) spec.kind = 2;
        }
        lua_pop(L, 1);
        if (spec.kind == 0 && sides >= 3 && r > 0) {
            int n = sides > 128 ? 128 : (int)sides;
            for (int i = 0; i < n; i++) { float a = 6.2831853f * i / n; spec.pts.push_back(r * std::cos(a)); spec.pts.push_back(r * std::sin(a)); }
            spec.kind = 2;
        } else if (spec.kind == 0 && w > 0 && h > 0) {
            spec.pts = {-w / 2, -h / 2, w / 2, -h / 2, w / 2, h / 2, -w / 2, h / 2};
            spec.kind = 2;
        } else if (spec.kind == 0 && r > 0) { spec.kind = 1; spec.radius = r; }
    }
    if (spec.kind != 0) P(L)->ShapeCastObjects(N(L, 1), N(L, 2), N(L, 3), N(L, 4), spec, skip, hits);
    else P(L)->RayCastObjects(N(L, 1), N(L, 2), N(L, 3), N(L, 4), hits);
    std::stable_sort(hits.begin(), hits.end(), [](const Platform::RayCastHit& a, const Platform::RayCastHit& b) { return a.fraction < b.fraction; });
    if (lua_toboolean(L, 5)) {
        lua_newtable(L);
        int i = 1;
        for (const auto& h : hits) {
            lua_newtable(L);
            lua_pushlstring(L, h.name.data(), h.name.size()); lua_setfield(L, -2, "name");
            lua_pushnumber(L, h.px); lua_setfield(L, -2, "x");
            lua_pushnumber(L, h.py); lua_setfield(L, -2, "y");
            lua_pushnumber(L, h.nx); lua_setfield(L, -2, "nx");
            lua_pushnumber(L, h.ny); lua_setfield(L, -2, "ny");
            lua_pushnumber(L, h.fraction); lua_setfield(L, -2, "fraction");
            lua_pushnumber(L, spec.kind ? h.cx : h.px); lua_setfield(L, -2, "cx");
            lua_pushnumber(L, spec.kind ? h.cy : h.py); lua_setfield(L, -2, "cy");
            lua_rawseti(L, -2, i++);
        }
        return 1;
    }
    if (hits.empty()) { lua_pushnil(L); return 1; }
    const auto& h = hits[0];
    lua_pushlstring(L, h.name.data(), h.name.size());
    lua_pushnumber(L, h.px); lua_pushnumber(L, h.py); lua_pushnumber(L, h.nx); lua_pushnumber(L, h.ny); lua_pushnumber(L, h.fraction);
    lua_pushnumber(L, spec.kind ? h.cx : h.px); lua_pushnumber(L, spec.kind ? h.cy : h.py);
    return 8;
}
// fileExists(path) -> bool: a file of the game folder (relative to where the game runs) or of the user data (saves), nothing is opened for reading by the game
int l_fileExists(lua_State* L) {
    std::string name = S(L, 1);
    for (int pass = 0; pass < 3; pass++) {
        std::string path = pass == 0 ? name : P(L)->ResolveUserFile(name, pass == 1);
        if (path.empty()) continue;
        if (FILE* f = std::fopen(path.c_str(), "rb")) { std::fclose(f); lua_pushboolean(L, 1); return 1; }
    }
    lua_pushboolean(L, 0);
    return 1;
}
int l_setPhysicsSimulationScale(lua_State* L) { P(L)->SetPhysicsSimulationScale(N(L, 1)); return 0; }
int l_setStartingCameraValue(lua_State* L) { P(L)->SetStartingCameraValue(B(L, 1)); return 0; }
int l_setThemeOffsetY(lua_State* L) { P(L)->SetThemeOffsetY(N(L, 2)); return 0; }
int l_setPhysicsEnabled(lua_State* L) { P(L)->SetPhysicsEnabled(B(L, 1)); return 0; }
int l_isPhysicsEnabled(lua_State* L) { lua_pushboolean(L, P(L)->IsPhysicsEnabled()); return 1; }
int l_setLevelLimits(lua_State* L) { P(L)->SetLevelLimits(N(L, 1), N(L, 2), N(L, 3), N(L, 4)); return 0; }

// ---- camera
// getCamera() -> x, y, worldScale, screenWidth, screenHeight: the world position of the screen's top left corner, the zoom (pixels per world unit) and the window size
// clearParticleCache(): forget the particle definitions the engine has read; the next particle reads its definition from particleTable.particles again
// getGroundColor() -> r, g, b (0..255): the colour the old-style foreground fills below the ground strip. setGroundColor(r, g, b) changes it.
int l_getGroundColor(lua_State* L) { float r, g, b; P(L)->GroundColor(false, r, g, b); lua_pushnumber(L, r); lua_pushnumber(L, g); lua_pushnumber(L, b); return 3; }
int l_setGroundColor(lua_State* L) { float r = N(L, 1), g = N(L, 2), b = N(L, 3); P(L)->GroundColor(true, r, g, b); return 0; }
int l_clearParticleCache(lua_State* L) { P(L)->ClearParticleCache(); return 0; }
int l_getCamera(lua_State* L) {
    float x, y, ws; int w, h;
    P(L)->GetCamera(x, y, ws, w, h);
    lua_pushnumber(L, x); lua_pushnumber(L, y); lua_pushnumber(L, ws); lua_pushnumber(L, w); lua_pushnumber(L, h);
    return 5;
}
// getThemeLayers([which]) -> { {index=1, sprite=, speed=, scale=, scaleX=, scaleY=, offset=, offX=, offY=, dx=, dy=, velX=, velY=, angle=, looping=, hidden=}, ... }
// which 0 (default) is the background, 1 the foreground of the new theme system. Changes go back with setThemeLayer(index, fields [, which]).
int l_getThemeLayers(lua_State* L) {
    int which = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : 0;
    int n = P(L)->ThemeLayerCount(which);
    lua_newtable(L);
    for (int i = 0; i < n; i++) {
        Platform::ThemeLayerInfo t;
        if (!P(L)->GetThemeLayer(which, i, t)) continue;
        lua_newtable(L);
        auto num = [&](const char* k, double v) { lua_pushnumber(L, v); lua_setfield(L, -2, k); };
        num("index", i + 1);
        lua_pushstring(L, t.sprite.c_str()); lua_setfield(L, -2, "sprite");
        num("speed", t.speed); num("scale", t.scale); num("scaleX", t.scaleX); num("scaleY", t.scaleY); num("offset", t.offset);
        num("offX", t.offX); num("offY", t.offY); num("posX", t.posX); num("posY", t.posY); num("dx", t.dx); num("dy", t.dy); num("velX", t.velX); num("velY", t.velY); num("angle", t.angle);
        lua_pushboolean(L, t.looping); lua_setfield(L, -2, "looping");
        lua_pushboolean(L, t.hidden); lua_setfield(L, -2, "hidden");
        lua_pushboolean(L, t.fixedX); lua_setfield(L, -2, "fixedX");
        lua_pushboolean(L, t.special); lua_setfield(L, -2, "special");
        lua_rawseti(L, -2, i + 1);
    }
    return 1;
}
// setThemeLayer(index, fields [, which]): changes the named fields of layer `index` (1 is the first); fields that are not in the table stay as they are.
// dx / dy move the layer by that many screen pixels on top of its parallax, so setting dy = sin(time) * 20 every frame makes it bob.
int l_setThemeLayer(lua_State* L) {
    int idx = (int)luaL_checknumber(L, 1) - 1;
    int which = lua_isnumber(L, 3) ? (int)lua_tonumber(L, 3) : 0;
    luaL_checktype(L, 2, LUA_TTABLE);
    Platform::ThemeLayerInfo t;
    if (!P(L)->GetThemeLayer(which, idx, t)) return 0;
    auto num = [&](const char* k, float& v) { lua_getfield(L, 2, k); if (lua_isnumber(L, -1)) v = (float)lua_tonumber(L, -1); lua_pop(L, 1); };
    auto flag = [&](const char* k, bool& v) { lua_getfield(L, 2, k); if (lua_isboolean(L, -1)) v = lua_toboolean(L, -1) != 0; lua_pop(L, 1); };
    lua_getfield(L, 2, "sprite"); if (lua_isstring(L, -1)) t.sprite = lua_tostring(L, -1); lua_pop(L, 1);
    num("speed", t.speed); num("scale", t.scale); num("scaleX", t.scaleX); num("scaleY", t.scaleY); num("offset", t.offset);
    num("offX", t.offX); num("offY", t.offY); num("posX", t.posX); num("posY", t.posY); num("dx", t.dx); num("dy", t.dy); num("velX", t.velX); num("velY", t.velY); num("angle", t.angle);
    flag("looping", t.looping); flag("hidden", t.hidden);
    P(L)->SetThemeLayer(which, idx, t);
    return 0;
}

// getBackgroundSprites() / getForegroundSprites() -> { {layer=1, tile=-3, sprite="NAME", x=, y=, w=, h=}, ... }: every repeat of a layer's sprite drawn in the last frame
// (x, y: where the sprite's bottom left sits on the screen, w, h: its size in screen pixels). tile counts the repeats along the level and keeps its number when the view scrolls.
// setBackgroundSprite(layer, tile, {dx=, dy=, scaleX=, scaleY=, angle=, alpha=, hidden=}) / setForegroundSprite(...): changes that one repeat (dx, dy in screen pixels,
// angle in radians); a nil or a missing table puts it back. getTrailSprites() / setTrailSprite(layer, index, changes) do the same for the dots (layers 1 to 6, the six lists) and puffs (7 to 12) of the trajectory. clearSpriteChanges() puts back all of them. Layers of the new theme system (Stella, Space) are not covered.
int PushSpriteInstances(lua_State* L, int which) {
    std::vector<Platform::SpriteInstInfo> v;
    P(L)->SpriteInstances(which, v);
    lua_newtable(L);
    int n = 0;
    for (const auto& i : v) {
        lua_newtable(L);
        auto num = [&](const char* k, double d) { lua_pushnumber(L, d); lua_setfield(L, -2, k); };
        num("layer", i.layer); num("tile", (double)i.tile); num("x", i.x); num("y", i.y); num("w", i.w); num("h", i.h);
        lua_pushstring(L, i.sprite.c_str()); lua_setfield(L, -2, "sprite");
        lua_rawseti(L, -2, ++n);
    }
    return 1;
}
int l_getBackgroundSprites(lua_State* L) { return PushSpriteInstances(L, 0); }
int l_getForegroundSprites(lua_State* L) { return PushSpriteInstances(L, 1); }
int SetSpriteInstanceFrom(lua_State* L, int which) {
    int layer = (int)luaL_checknumber(L, 1);
    long tile = (long)luaL_checknumber(L, 2);
    if (!lua_istable(L, 3)) { P(L)->SetSpriteInstance(which, layer, tile, nullptr); return 0; }
    Platform::SpriteInstChange c;
    auto num = [&](const char* k, float& v) { lua_getfield(L, 3, k); if (lua_isnumber(L, -1)) v = (float)lua_tonumber(L, -1); lua_pop(L, 1); };
    num("dx", c.dx); num("dy", c.dy); num("scaleX", c.scaleX); num("scaleY", c.scaleY); num("angle", c.angle); num("alpha", c.alpha);
    lua_getfield(L, 3, "scale"); if (lua_isnumber(L, -1)) c.scaleX = c.scaleY = (float)lua_tonumber(L, -1); lua_pop(L, 1);
    lua_getfield(L, 3, "hidden"); if (lua_isboolean(L, -1)) c.hidden = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
    P(L)->SetSpriteInstance(which, layer, tile, &c);
    return 0;
}
int l_setBackgroundSprite(lua_State* L) { return SetSpriteInstanceFrom(L, 0); }
int l_setForegroundSprite(lua_State* L) { return SetSpriteInstanceFrom(L, 1); }
int l_getTrailSprites(lua_State* L) { return PushSpriteInstances(L, 2); }
int l_setTrailSprite(lua_State* L) { return SetSpriteInstanceFrom(L, 2); }
int l_clearSpriteChanges(lua_State* L) { P(L)->ClearSpriteInstances(); return 0; }
int l_setTopLeft(lua_State* L) { P(L)->SetTopLeft(N(L, 1), N(L, 2)); return 0; }
int l_setWorldScale(lua_State* L) { P(L)->SetWorldScale(N(L, 1)); return 0; }
int l_setMaxWorldScale(lua_State* L) { P(L)->SetMaxWorldScale(N(L, 1)); return 0; }
int l_resetMouseWheelScale(lua_State* L) { P(L)->ResetMouseWheelScale(N(L, 1)); return 0; }
int l_setMaxTranslation(lua_State* L) { P(L)->SetMaxTranslation(N(L, 1)); return 0; }

// ---- drawing
int BlendFrom(lua_State* L, int i);
int ShaderFrom(lua_State* L, int i);
int l_setRenderState(lua_State* L) {
    // tx, ty, sx, sy, angle, pivotX, pivotY, alpha, skewX, skewY, bendX, bendY, z, bendFunction (a tween function: f(t, 0, 1, 1) is the bend's shape)
    float a[22] = {0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0};
    int argc = lua_gettop(L);
    for (int i = 0; i < argc && i < 13; i++) a[i] = N(L, i + 1);
    int count = argc < 13 ? argc : 13;
    if (argc >= 14 && lua_isfunction(L, 14)) {
        for (int i = 0; i < 9; i++) {
            lua_pushvalue(L, 14);
            lua_pushnumber(L, i / 8.0); lua_pushnumber(L, 0); lua_pushnumber(L, 1); lua_pushnumber(L, 1);
            if (lua_pcall(L, 4, 1, 0) == 0) a[13 + i] = (float)lua_tonumber(L, -1);
            else a[13 + i] = i / 8.0f;
            lua_pop(L, 1);
        }
        count = 22;
    }
    P(L)->SetRenderState(count, a);
    if (argc >= 17) P(L)->SetTint(N(L, 15), N(L, 16), N(L, 17));      // v2.2: setRenderState(..., z, bendFunction, tintR, tintG, tintB)
    if (argc >= 18) P(L)->SetRenderExtras(3, N(L, 18), 0);     // ... tintR, tintG, tintB, blur, pixelate
    if (argc >= 19) P(L)->SetRenderExtras(4, N(L, 19), 0);
    if (argc >= 20 && lua_type(L, 20) != LUA_TNIL) P(L)->SetBlendMode(BlendFrom(L, 20));      // v2.4: ... pixelate, blend mode, shader
    if (argc >= 21 && lua_type(L, 21) != LUA_TNIL) P(L)->SetShaderEffect(ShaderFrom(L, 21));
    return 0;
}
// the optional pivot arguments (x, y) of the drawing functions: both numbers = the scale of the render state grows from that point; either one nil or missing = as before
struct ScalePivot {
    lua_State* L; bool on;
    ScalePivot(lua_State* l, int ix, int iy) : L(l), on(lua_isnumber(l, ix) && lua_isnumber(l, iy)) { if (on) P(L)->SetScalePivot(true, (float)lua_tonumber(L, ix), (float)lua_tonumber(L, iy)); }
    ~ScalePivot() { if (on) P(L)->SetScalePivot(false, 0, 0); }
};
int l_drawRect(lua_State* L) {
    ScalePivot pivot(L, 10, 11);
    P(L)->DrawRect(N(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), N(L, 8), B(L, 9));
    return 0;
}
int l_drawLine2D(lua_State* L) {
    ScalePivot pivot(L, 10, 11);
    P(L)->DrawLine2D(N(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), N(L, 8), N(L, 9));
    return 0;
}
// drawRoundRect(left, top, right, bottom, radius, r, g, b, a): a filled rectangle with round corners (colours 0 to 1 as in drawRect). Cut into strips as tall as a pixel
// or two so that nothing overlaps (a translucent panel keeps one even shade); a radius of half the shorter side makes a pill or a circle.
int l_drawRoundRect(lua_State* L) {
    float x1 = N(L, 1), y1 = N(L, 2), x2 = N(L, 3), y2 = N(L, 4), rad = N(L, 5), r = N(L, 6), g = N(L, 7), b = N(L, 8), a = N(L, 9);
    if (x2 < x1) std::swap(x1, x2);
    if (y2 < y1) std::swap(y1, y2);
    rad = std::max(0.0f, std::min(rad, std::min(x2 - x1, y2 - y1) * 0.5f));
    if (rad < 1.0f) { P(L)->DrawRect(r, g, b, a, x1, y1, x2, y2, false); return 0; }
    float step = rad > 40.0f ? 2.0f : 1.0f;
    P(L)->DrawRect(r, g, b, a, x1, y1 + rad, x2, y2 - rad, false);                      // the middle band
    for (float d = 0; d < rad; d += step) {                                              // rows of the two round ends: d is the distance from the straight part
        float h = std::min(step, rad - d);
        float yc = d + h * 0.5f;                                                         // the row's middle, measured up from the corner circle's centre
        float inset = rad - std::sqrt(std::max(0.0f, rad * rad - yc * yc));
        P(L)->DrawRect(r, g, b, a, x1 + inset, y1 + rad - d - h, x2 - inset, y1 + rad - d, false);
        P(L)->DrawRect(r, g, b, a, x1 + inset, y2 - rad + d, x2 - inset, y2 - rad + d + h, false);
    }
    return 0;
}
// drawRectLines(left, top, right, bottom, width, r, g, b, a): the four edges of a rectangle
int l_drawRectLines(lua_State* L) {
    float x1 = N(L, 1), y1 = N(L, 2), x2 = N(L, 3), y2 = N(L, 4), w = N(L, 5), r = N(L, 6), g = N(L, 7), b = N(L, 8), a = N(L, 9);
    P(L)->DrawLine2D(x1, y1, x2, y1, w, r, g, b, a);
    P(L)->DrawLine2D(x2, y1, x2, y2, w, r, g, b, a);
    P(L)->DrawLine2D(x2, y2, x1, y2, w, r, g, b, a);
    P(L)->DrawLine2D(x1, y2, x1, y1, w, r, g, b, a);
    return 0;
}
// 2.0.0 asks the device about itself and has an ads / notification layer this engine does not have
int l_osName(lua_State* L) { lua_pushstring(L, "Windows"); return 1; }
int l_osVersion(lua_State* L) { lua_pushstring(L, "6.1"); return 1; }
int l_deviceModel(lua_State* L) { lua_pushstring(L, "PC"); return 1; }
int l_deviceManufacturer(lua_State* L) { lua_pushstring(L, "PC"); return 1; }
int l_currentLocale(lua_State* L) { std::string l = P(L)->ResGetLocale(); lua_pushstring(L, l == "en_US" ? "en" : l.substr(0, 2).c_str()); return 1; }   // the short name ("en", "fr")

// ---- 2.0.0 additions
// drawBoxNative(components, x, y, width, height, hanchor, vanchor): a 3x3 (or 3x1) box of sprites. The
// corners keep their size, the edges and the middle stretch to fill the rest.
void ParseAnchor(const char* word, int& v, int& h);
int l_drawBoxNative(lua_State* L) {
    if (!lua_istable(L, 1)) return 0;
    auto comp = [&](const char* key) -> std::string {
        lua_getfield(L, 1, key);
        std::string v = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
        lua_pop(L, 1);
        return v;
    };
    float x = N(L, 2), y = N(L, 3), w = N(L, 4), h = N(L, 5);
    int v = 0, hh = 0;
    if (lua_isstring(L, 6)) ParseAnchor(lua_tostring(L, 6), v, hh);
    if (lua_isstring(L, 7)) ParseAnchor(lua_tostring(L, 7), v, hh);
    float left = hh == 1 ? x - w / 2 : hh == 2 ? x - w : x;
    float top = v == 1 ? y - h / 2 : v == 2 ? y - h : y;
    auto bounds = [&](const std::string& n, float& bw, float& bh) {
        bw = bh = 0;
        if (!n.empty()) P(L)->ResGetSpriteBounds("", n, bw, bh);
    };
    auto draw = [&](const std::string& n, float dx, float dy, float dw, float dh) {
        if (n.empty() || dw <= 0 || dh <= 0) return;
        P(L)->ResDrawSprite(n, dx, dy, 0, 0, true, dw, dh);
    };
    std::string tl = comp("topLeft"), tm = comp("topMiddle"), tr = comp("topRight");
    std::string l = comp("left"), c = comp("center"), r = comp("right");
    std::string bl = comp("bottomLeft"), bm = comp("bottomMiddle"), br = comp("bottomRight");
    float lw, rw, unused;
    bounds(l, lw, unused); bounds(r, rw, unused);
    if (tl.empty() && tm.empty() && tr.empty() && bl.empty() && bm.empty() && br.empty()) {
        // three pieces in a row
        // a bar with only a right end (Friends 2.0.0's power-up bar: center + right) is as wide as the middle, and its end comes after it; the
        // slider's width ends at the last icon's slot, so the end piece inside that width left the last icon sticking out of the bar
        if (l.empty() && !r.empty() && !c.empty()) { draw(c, left, top, w, h); draw(r, left + w, top, rw, h); return 0; }
        float cw = w - lw - rw;
        draw(l, left, top, lw, h);
        draw(c, left + lw, top, cw, h);
        draw(r, left + w - rw, top, rw, h);
        return 0;
    }
    // nine pieces round an inner rectangle (x, y, width, height): every piece's pivot is the point of that rectangle it joins (a top-left
    // corner's pivot is its bottom-right corner, SLINGSHOT_TAB_TOP_LEFT 90x131 with its pivot at (89, 130), so the slingshot menu's tab
    // reaches up to its button); the edges and the middle stretch along the rectangle, the corners keep their size. The script passes the
    // inner size (BackgroundBox: width - 2 * borderWidth), so the frame lies outside it
    // where a piece lies when it keeps its size: its pivot on the point (ax, ay); false when it is missing
    auto place = [&](const std::string& n, float ax, float ay, float& x0, float& y0, float& x1, float& y1) {
        if (n.empty()) return false;
        float pw, ph, px = 0, py = 0;
        bounds(n, pw, ph);
        if (pw <= 0 || ph <= 0) return false;
        P(L)->ResGetSpritePivot("", n, px, py);
        x0 = ax - px; y0 = ay - py; x1 = x0 + pw; y1 = y0 + ph;
        return true;
    };
    float right = left + w, bottom = top + h;
    float a0, b0, a1, b1, c0, d0, c1, d1;
    // the stretched pieces reach from one neighbour to the next (TUTORIAL_RIGHT's pivot is (-2, 0), so it starts two pixels past the
    // rectangle and the middle has to reach it, or the background shows through a thin line)
    float cx0 = place(l, left, top, a0, b0, a1, b1) ? a1 : left, cx1 = place(r, right, top, a0, b0, a1, b1) ? a0 : right;
    float cy0 = place(tm, left, top, a0, b0, a1, b1) ? b1 : top, cy1 = place(bm, left, bottom, a0, b0, a1, b1) ? b0 : bottom;
    draw(c, cx0, cy0, cx1 - cx0, cy1 - cy0);
    auto hEdge = [&](const std::string& n, const std::string& cl, const std::string& cr, float ay) {
        if (!place(n, left, ay, a0, b0, a1, b1)) return;
        float x0 = place(cl, left, ay, c0, d0, c1, d1) ? c1 : left, x1 = place(cr, right, ay, c0, d0, c1, d1) ? c0 : right;
        draw(n, x0, b0, x1 - x0, b1 - b0);
    };
    auto vEdge = [&](const std::string& n, const std::string& ct, const std::string& cb, float ax) {
        if (!place(n, ax, top, a0, b0, a1, b1)) return;
        float y0 = place(ct, ax, top, c0, d0, c1, d1) ? d1 : top, y1 = place(cb, ax, bottom, c0, d0, c1, d1) ? d0 : bottom;
        draw(n, a0, y0, a1 - a0, y1 - y0);
    };
    hEdge(tm, tl, tr, top);
    hEdge(bm, bl, br, bottom);
    vEdge(l, tl, bl, left);
    vEdge(r, tr, br, right);
    auto corner = [&](const std::string& n, float ax, float ay) { if (place(n, ax, ay, a0, b0, a1, b1)) draw(n, a0, b0, a1 - a0, b1 - b0); };
    corner(tl, left, top);
    corner(tr, right, top);
    corner(bl, left, bottom);
    corner(br, right, bottom);
    return 0;
}
// getCurrentTime() -> {year, month, day, hour, min, sec}; getTimeDifference(a, b) -> {days, hours, minutes, seconds}
// where a is the later time
// v3.1: rewind([frames]) puts the physics objects back that many frames (1 when left out or nil); returns the frames gone back
// getRewindDepth() -> frames that can be gone back; getRewindState(back) -> { name = {x, y, angle, vx, vy, w, awake} } for that many frames ago (nil when there is no such frame);
// setRewindLimit(frames) -> how many frames are kept (default 600, 0 turns the history off)
int l_getRewindDepth(lua_State* L) { lua_pushinteger(L, P(L)->RewindDepth()); return 1; }
int l_setRewindLimit(lua_State* L) { P(L)->SetRewindLimit((int)N(L, 1)); return 0; }
int l_getRewindState(lua_State* L) {
    std::vector<Platform::RewindInfo> list;
    if (!P(L)->RewindFrame((int)N(L, 1), list)) { lua_pushnil(L); return 1; }
    lua_createtable(L, 0, (int)list.size());
    for (const auto& r : list) {
        lua_createtable(L, 0, 7);
        lua_pushnumber(L, r.x); lua_setfield(L, -2, "x");
        lua_pushnumber(L, r.y); lua_setfield(L, -2, "y");
        lua_pushnumber(L, r.a); lua_setfield(L, -2, "angle");
        lua_pushnumber(L, r.vx); lua_setfield(L, -2, "vx");
        lua_pushnumber(L, r.vy); lua_setfield(L, -2, "vy");
        lua_pushnumber(L, r.w); lua_setfield(L, -2, "w");
        lua_pushboolean(L, r.awake); lua_setfield(L, -2, "awake");
        lua_setfield(L, -2, r.name.c_str());
    }
    return 1;
}
int l_rewind(lua_State* L) { int n = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : 1; lua_pushinteger(L, P(L)->Rewind(n)); return 1; }

int l_getCurrentTime(lua_State* L) {
    time_t t = time(nullptr);
    struct tm* m = localtime(&t);
    lua_newtable(L);
    auto set = [&](const char* k, int v) { lua_pushinteger(L, v); lua_setfield(L, -2, k); };
    set("year", m->tm_year + 1900); set("month", m->tm_mon + 1); set("day", m->tm_mday);
    set("hour", m->tm_hour); set("minutes", m->tm_min); set("seconds", m->tm_sec);
    return 1;
}
int l_getTimeDifference(lua_State* L) {
    auto toTime = [&](int idx) -> double {
        struct tm m = {};
        auto get = [&](const char* k, int def) { lua_getfield(L, idx, k); int v = lua_isnumber(L, -1) ? (int)lua_tonumber(L, -1) : def; lua_pop(L, 1); return v; };
        if (!lua_istable(L, idx)) return 0;
        m.tm_year = get("year", 1970) - 1900; m.tm_mon = get("month", 1) - 1; m.tm_mday = get("day", 1);
        m.tm_hour = get("hour", 0); m.tm_min = get("minutes", 0); m.tm_sec = get("seconds", 0); m.tm_isdst = -1;
        return (double)mktime(&m);
    };
    // 0x420c30: the absolute difference split into days, hours, minutes and seconds
    long total = (long)std::fabs(toTime(1) - toTime(2));
    lua_newtable(L);
    auto set = [&](const char* k, long v) { lua_pushnumber(L, (double)v); lua_setfield(L, -2, k); };
    set("days", total / 86400); set("hours", total / 3600 % 24);
    set("minutes", total / 60 % 60); set("seconds", total % 60);
    return 1;
}
// ---- graphics settings. Every one takes a TARGET as its last argument (a string): an object's name, a sprite or composite sprite name, or "background" /
// "foreground" / "trajectory" / "particles". Without a target it changes the render state, exactly as before (a convenience for one value of setRenderState).
std::string TargetArg(lua_State* L, int i) { return lua_type(L, i) == LUA_TSTRING ? std::string(lua_tostring(L, i)) : std::string(); }
int GfxNumbers(lua_State* L) { int n = lua_gettop(L); return (n > 0 && lua_type(L, n) == LUA_TSTRING) ? n - 1 : n; }   // how many arguments are not the target
int l_setDrawZRange(lua_State* L) { P(L)->SetDrawZRange((int)N(L, 1), (int)N(L, 2)); return 0; }
int l_setAlpha(lua_State* L) {
    std::string t = TargetArg(L, 2);
    if (t.empty()) P(L)->SetAlpha(N(L, 1));
    else if (P(L)->HasObject(t)) P(L)->SetObjectAlpha(t, N(L, 1));       // an object: the same alpha setObjectAlpha sets (the override of its name)
    else P(L)->SetRenderOverride(t, 0, N(L, 1), 0, 0);
    return 0;
}
// v2.2 dedicated functions for the single values of setRenderState, which then stay as they are
int l_setTint(lua_State* L) {   // setTint(grey [, target]) or setTint(r, g, b [, target]): 0..1, above 1 brightens
    int n = GfxNumbers(L);
    float r = N(L, 1), g = n >= 2 ? N(L, 2) : r, b = n >= 3 ? N(L, 3) : r;
    std::string t = TargetArg(L, n + 1);
    if (t.empty()) P(L)->SetTint(r, g, b); else P(L)->SetRenderOverride(t, 1, r, g, b);
    return 0;
}
int l_getTint(lua_State* L) {
    float r, g, b;
    std::string t = TargetArg(L, 1);
    if (t.empty() || !P(L)->GetRenderOverride(t, 1, r, g, b)) { if (t.empty()) P(L)->GetTint(r, g, b); else r = g = b = 1; }
    lua_pushnumber(L, r); lua_pushnumber(L, g); lua_pushnumber(L, b);
    return 3;
}
int l_resetTint(lua_State* L) { std::string t = TargetArg(L, 1); if (t.empty()) P(L)->SetTint(1, 1, 1); else P(L)->SetRenderOverride(t, 1, 1, 1, 1); return 0; }
int l_setSkew(lua_State* L) { std::string t = TargetArg(L, 3); if (t.empty()) P(L)->SetRenderExtras(0, N(L, 1), N(L, 2)); else P(L)->SetRenderOverride(t, 2, N(L, 1), N(L, 2), 0); return 0; }
int l_setBend(lua_State* L) { std::string t = TargetArg(L, 3); if (t.empty()) P(L)->SetRenderExtras(1, N(L, 1), N(L, 2)); else P(L)->SetRenderOverride(t, 3, N(L, 1), N(L, 2), 0); return 0; }
int l_setRenderZ(lua_State* L) { std::string t = TargetArg(L, 2); if (t.empty()) P(L)->SetRenderExtras(2, N(L, 1), 0); else P(L)->SetRenderOverride(t, 4, N(L, 1), 0, 0); return 0; }
int l_setBlur(lua_State* L) { std::string t = TargetArg(L, 2); if (t.empty()) P(L)->SetRenderExtras(3, N(L, 1), 0); else P(L)->SetRenderOverride(t, 5, N(L, 1), 0, 0); return 0; }       // setBlur(pixels): sprites are smeared over this many pixels; 0 = sharp
int l_setPixelate(lua_State* L) { std::string t = TargetArg(L, 2); if (t.empty()) P(L)->SetRenderExtras(4, N(L, 1), 0); else P(L)->SetRenderOverride(t, 6, N(L, 1), 0, 0); return 0; }   // setPixelate(size): blocks of size x size sprite pixels; 0 = off
int l_resetBlur(lua_State* L) { std::string t = TargetArg(L, 1); if (t.empty()) P(L)->SetRenderExtras(3, 0, 0); else P(L)->SetRenderOverride(t, 5, 0, 0, 0); return 0; }
int l_resetPixelate(lua_State* L) { std::string t = TargetArg(L, 1); if (t.empty()) P(L)->SetRenderExtras(4, 0, 0); else P(L)->SetRenderOverride(t, 6, 0, 0, 0); return 0; }
// v2.4: setBlendMode(mode [, target]): "normal", "add", "multiply" or "screen" (or 0..3). getBlendMode() is not kept; the mode stays until it is set again.
int BlendFrom(lua_State* L, int i) {
    if (lua_isnumber(L, i)) return (int)lua_tonumber(L, i);
    std::string s = lua_type(L, i) == LUA_TSTRING ? lua_tostring(L, i) : "";
    if (s == "add" || s == "additive") return 1;
    if (s == "multiply") return 2;
    if (s == "screen") return 3;
    return 0;
}
int l_setBlendMode(lua_State* L) {
    int m = BlendFrom(L, 1);
    std::string t = TargetArg(L, 2);
    if (t.empty()) P(L)->SetBlendMode(m); else P(L)->SetRenderOverride(t, 7, (float)m, 0, 0);
    return 0;
}
// v2.4: setShader(name [, target]): "none", "grayscale", "sepia", "invert", "chromatic" (colour fringes) or "glow" (0..5). The renderer is fixed-function OpenGL 1.x,
// so these are built in rather than programs you write.
int ShaderFrom(lua_State* L, int i) {
    if (lua_isnumber(L, i)) return (int)lua_tonumber(L, i);
    std::string s = lua_type(L, i) == LUA_TSTRING ? lua_tostring(L, i) : "";
    if (s != "none" && !s.empty()) { const int custom = P(L)->ShaderByName(s); if (custom >= 6) return custom; }     // v3.3: a shader of that name (a file shaders/<name>.frag, or createShader)
    static const char* names[] = {"none", "grayscale", "sepia", "invert", "chromatic", "glow"};
    for (int k = 0; k < 6; k++) if (s == names[k]) return k;
    if (s == "greyscale" || s == "gray" || s == "grey") return 1;
    return 0;
}
int l_setShader(lua_State* L) {
    int m = ShaderFrom(L, 1);
    std::string t = TargetArg(L, 2);
    if (t.empty()) P(L)->SetShaderEffect(m); else P(L)->SetRenderOverride(t, 8, (float)m, 0, 0);
    return 0;
}
// v3.3: shaders written in GLSL (docs/SCRIPTING.md, "Shaders"):
//   createShader(name, source) -> true | false, errors     compiles a fragment shader from text; setShader(name [, target]) then uses it
//   setShaderParam(name, slot, x [, y, z, w])               the shader's vec4 uniform u_param<slot> (slot 0..3)
//   getShaderError(name) -> "" when it compiled, else the compiler's messages
//   listShaders() -> table of names (the files of the shaders folder and the created ones)
int l_createShader(lua_State* L) {
    std::string error;
    const bool ok = P(L)->CreateShaderFromSource(S(L, 1), S(L, 2), error);
    lua_pushboolean(L, ok);
    lua_pushstring(L, error.c_str());
    return 2;
}
int l_setShaderParam(lua_State* L) { P(L)->SetShaderParam(S(L, 1), (int)N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6)); return 0; }
int l_getShaderError(lua_State* L) { lua_pushstring(L, P(L)->ShaderError(S(L, 1)).c_str()); return 1; }
int l_listShaders(lua_State* L) {
    std::vector<std::string> names;
    P(L)->ShaderNames(names);
    lua_newtable(L);
    for (size_t i = 0; i < names.size(); i++) { lua_pushstring(L, names[i].c_str()); lua_rawseti(L, -2, (int)i + 1); }
    return 1;
}
// v2.4: setTintChannel("r" | "g" | "b" | "a", value [, target]): one channel of the tint (or the alpha) and nothing else. Values above 1 brighten.
int l_setTintChannel(lua_State* L) {
    std::string c = lua_type(L, 1) == LUA_TSTRING ? lua_tostring(L, 1) : "";
    int ch = (c == "r" || c == "R" || c == "red") ? 0 : (c == "g" || c == "G" || c == "green") ? 1 : (c == "b" || c == "B" || c == "blue") ? 2 : 3;
    float v = N(L, 2);
    std::string t = TargetArg(L, 3);
    if (!t.empty()) { if (ch == 3 && P(L)->HasObject(t)) P(L)->SetObjectAlpha(t, v); else P(L)->SetRenderOverride(t, 10, (float)ch, v, 0); return 0; }
    float r, g, b;
    P(L)->GetTint(r, g, b);
    if (ch == 0) r = v; else if (ch == 1) g = v; else if (ch == 2) b = v;
    if (ch == 3) P(L)->SetAlpha(v); else P(L)->SetTint(r, g, b);
    return 0;
}
// v2.4: setVisualRotation(radians [, target]): turns what is drawn and nothing else. For an object it is setSpriteRotation (the body is not touched); for a
// sprite or group it is added to the angle of what is drawn; without a target it is the render state's angle (setRenderState's fifth value).
int l_setVisualRotation(lua_State* L) {
    std::string t = TargetArg(L, 2);
    if (t.empty()) P(L)->SetRenderExtras(5, N(L, 1), 0);
    else if (P(L)->HasObject(t)) { P(L)->SetSpriteLook(t, 0, N(L, 1), 0); }
    else P(L)->SetRenderOverride(t, 9, N(L, 1), 0, 0);
    return 0;
}
// v3.3: the layout of a target (a game object, a sprite or sprite group, or "background" / "foreground" / "trajectory" / "particles"), in the pixels the target is drawn in:
//   setOffset(dx, dy, target)                 moves everything of the target by (dx, dy)
//   setLayoutScale(sx [, sy] [, px, py], target)   scales it: about each sprite's own centre, or (with px, py) about that point shared by everything of the target
//   setMirror(on, target)                     mirrors the sprites left to right
//   getOffset(target) -> dx, dy
// resetRenderOverrides(target) puts the layout back as well. A target is required: without one nothing is changed.
int l_setOffset(lua_State* L) { std::string t = TargetArg(L, 3); if (!t.empty()) P(L)->SetRenderOverride(t, 12, N(L, 1), N(L, 2), 0); return 0; }
int l_getOffset(lua_State* L) { float a, b, c; if (!P(L)->GetRenderOverride(S(L, 1), 12, a, b, c)) a = b = 0; lua_pushnumber(L, a); lua_pushnumber(L, b); return 2; }
int l_setLayoutScale(lua_State* L) {
    const int n = GfxNumbers(L);
    std::string t = TargetArg(L, n + 1);
    if (t.empty()) return 0;
    const float sx = N(L, 1), sy = n >= 2 ? N(L, 2) : sx;
    P(L)->SetRenderOverride(t, 13, sx, sy, 0);
    if (n >= 4) P(L)->SetRenderOverride(t, 14, N(L, 3), N(L, 4), 0); else P(L)->SetRenderOverride(t, 15, 0, 0, 0);
    return 0;
}
int l_setMirror(lua_State* L) { std::string t = TargetArg(L, 2); bool on = lua_isboolean(L, 1) ? lua_toboolean(L, 1) != 0 : N(L, 1) != 0; if (!t.empty()) P(L)->SetRenderOverride(t, 16, on ? 1.0f : 0.0f, 0, 0); return 0; }
// v2.4: resetRenderOverrides(target): forgets every graphics setting made for that target
int l_resetRenderOverrides(lua_State* L) { P(L)->SetRenderOverride(S(L, 1), 11, 0, 0, 0); return 0; }
// res.getSpritePixel(sprite, x, y) -> r, g, b, a (0..255) of the pixel x pixels right and y pixels down from the sprite's top left corner, or nil
int r_getSpritePixel(lua_State* L) {
    int r, g, b, a;
    if (!P(L)->ResGetSpritePixel(S(L, 1), (int)N(L, 2), (int)N(L, 3), r, g, b, a)) { lua_pushnil(L); return 1; }
    lua_pushnumber(L, r); lua_pushnumber(L, g); lua_pushnumber(L, b); lua_pushnumber(L, a);
    return 4;
}
// res.getCompoSprites(name [, which]): "current" (default) -> { { sprite =, x =, y =, scale =, angle = }, ... } the parts the composite sprite (or the object drawn as one)
// is made of now, in drawing order; "all" -> { names } every different sprite it uses. nil if there is no such composite.
int r_getCompoSprites(lua_State* L) {
    std::vector<Platform::CompoPartInfo> parts;
    if (!P(L)->ResGetCompoParts(S(L, 1), parts)) { lua_pushnil(L); return 1; }
    bool all = lua_type(L, 2) == LUA_TSTRING && std::string(lua_tostring(L, 2)) == "all";
    lua_newtable(L);
    int i = 1;
    std::vector<std::string> seen;
    for (const auto& p : parts) {
        if (all) {
            if (std::find(seen.begin(), seen.end(), p.sprite) != seen.end()) continue;
            seen.push_back(p.sprite);
            lua_pushlstring(L, p.sprite.data(), p.sprite.size());
        } else {
            lua_newtable(L);
            lua_pushlstring(L, p.sprite.data(), p.sprite.size()); lua_setfield(L, -2, "sprite");
            lua_pushnumber(L, p.x); lua_setfield(L, -2, "x");
            lua_pushnumber(L, p.y); lua_setfield(L, -2, "y");
            lua_pushnumber(L, p.scale); lua_setfield(L, -2, "scale");
            lua_pushnumber(L, p.angle); lua_setfield(L, -2, "angle");
        }
        lua_rawseti(L, -2, i++);
    }
    return 1;
}

// drawUITextNative(text, x, y [, scaleX, scaleY [, angle [, scale]]]) is Text.draw (0x41adf0). A clipped text
// calls draw on each of its lines; any other text sets the font and the render state and draws its string.
int l_drawUITextNative(lua_State* L) {
    if (!lua_istable(L, 1)) return 0;
    auto num = [&](const char* k, float def) { lua_getfield(L, 1, k); float v = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : def; lua_pop(L, 1); return v; };
    auto flag = [&](const char* k) { lua_getfield(L, 1, k); bool v = lua_toboolean(L, -1) != 0; lua_pop(L, 1); return v; };
    auto str = [&](const char* k, const char* def) { lua_getfield(L, 1, k); std::string v = lua_isstring(L, -1) ? lua_tostring(L, -1) : def; lua_pop(L, 1); return v; };
    int argc = lua_gettop(L);
    float ox = N(L, 2), oy = N(L, 3);
    float sx = argc >= 5 ? N(L, 4) : 1.0f, sy = argc >= 5 ? N(L, 5) : 1.0f;
    float angle = argc >= 6 ? N(L, 6) : 0.0f;
    // Space and Star Wars (0x4167f0): the seventh argument is the text's alpha, not a scale (the retail scripts pass self.alpha); a scale there
    // made every fading text grow and shift its pivot.
    static int spaceData = -1;   // the scripts do not change during a run
    if (spaceData < 0) spaceData = IsSpaceData(L) ? 1 : 0;
    bool alphaArg = spaceData == 1;
    float scale = (argc >= 7 && !alphaArg) ? N(L, 7) : 1.0f;
    float argAlpha = (argc >= 7 && alphaArg) ? N(L, 7) : 1.0f;
    if (!flag("visible")) return 0;
    sx *= num("scaleX", 1) * scale;
    sy *= num("scaleY", 1) * scale;
    float x = num("x", 0) * scale + ox, y = num("y", 0) * scale + oy;
    if (flag("clipped")) {
        lua_getfield(L, 1, "lines");
        int n = (int)lua_objlen(L, -1);
        for (int i = 1; i <= n; i++) {
            lua_rawgeti(L, -1, i);
            lua_getfield(L, -1, "draw");
            lua_pushvalue(L, -2);
            lua_pushnumber(L, x); lua_pushnumber(L, y); lua_pushnumber(L, sx); lua_pushnumber(L, sy); lua_pushnumber(L, angle);
            if (lua_pcall(L, 6, 0, 0) != 0) { lua_pop(L, 1); }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
        return 0;
    }
    P(L)->ResUseFont(str("font", "FONT_BASIC"));
    float pivotX = 0, pivotY = 0;
    lua_getfield(L, 1, "rotationPivotX"); lua_getfield(L, 1, "rotationPivotY");
    if (lua_isnumber(L, -2) && lua_isnumber(L, -1)) { pivotX = (float)lua_tonumber(L, -2); pivotY = (float)lua_tonumber(L, -1); }
    lua_pop(L, 2);
    // Space and Star Wars (0x4167f0) only set the scale, angle and pivot of the render state: the translation the caller set stays,
    // which is how a button or bubble puts its text onto itself
    float keepX = 0, keepY = 0;
    if (alphaArg) P(L)->GetRenderTranslation(keepX, keepY);
    float a[8] = {keepX, keepY, sx, sy, angle, pivotX, pivotY, 1};
    lua_getfield(L, 1, "alpha");
    if (lua_isnumber(L, -1) && lua_tonumber(L, -1) < 1.0) a[7] = (float)lua_tonumber(L, -1);
    lua_pop(L, 1);
    if (argAlpha < 1.0f) a[7] = argAlpha;
    P(L)->SetRenderState(8, a);
    x /= sx; y /= sy;
    if (flag("floorCoordinates")) { x = std::floor(x); y = std::floor(y); }
    P(L)->ResDrawString(str("group", ""), str("text", ""), x, y, str("hanchor", "LEFT"), str("vanchor", "TOP"));
    float reset[8] = {keepX, keepY, 1, 1, 0, 0, 0, 1};
    P(L)->SetRenderState(8, reset);
    return 0;
}
int l_emptyString(lua_State* L) { lua_pushstring(L, ""); return 1; }
int l_getTimeDifferenceInSeconds(lua_State* L) {
    lua_pushcfunction(L, l_getTimeDifference);   // the native itself: the script global lives in the game environment, not in _G
    lua_pushvalue(L, 1); lua_pushvalue(L, 2);
    lua_call(L, 2, 1);
    double total = 0;
    const char* keys[4] = {"days", "hours", "minutes", "seconds"};
    const double mult[4] = {86400, 3600, 60, 1};
    for (int i = 0; i < 4; i++) { lua_getfield(L, -1, keys[i]); total += lua_tonumber(L, -1) * mult[i]; lua_pop(L, 1); }
    lua_pushnumber(L, total);
    return 1;
}
int l_drawLevelParticlesNative(lua_State* L) { P(L)->DrawLevelParticles((int)N(L, 1)); return 0; }
int l_noop(lua_State*) { return 0; }   // setAlpha, drawLevelParticlesNative (the game view already draws its particles)
int l_setWorldGravity(lua_State* L) { P(L)->SetWorldGravity(N(L, 1), N(L, 2)); return 0; }
// v3.1: Rio HD 2.0.0: loadDATFileToTable(path, name) reads a sprite sheet (.dat) and makes the global `name` a table of its sprites:
// [sprite] = {x, y, width, height, pivotX, pivotY} (the game builds its block sizes from these)
int l_loadParticleFile(lua_State* L) {      // v3.1: Angry Birds Friends: loadParticleFile() reads the game's particles.lua into particleTable (the older games' exe does it at start)
    PushEnv(L); lua_getfield(L, -1, "scriptPath"); std::string base = lua_isstring(L, -1) ? lua_tostring(L, -1) : "scripts"; lua_pop(L, 2);
    std::string path = luaL_optstring(L, 1, (base + "/particles.lua").c_str()), err;
    if (!LoadTableFile(L, "particleTable", path, &err)) P(L)->Print("loadParticleFile: " + err);
    return 0;
}
int l_getGameTimerMillis(lua_State* L) {      // v3.1: Rio HD 2.0.0: milliseconds since the game started
    static const auto start = std::chrono::steady_clock::now();
    lua_pushnumber(L, (lua_Number)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
    return 1;
}
int l_loadDATFileToTable(lua_State* L) {
    std::string path = S(L, 1), name = luaL_optstring(L, 2, "temp");
    std::vector<Platform::DatSprite> sprites;
    std::string err;
    lua_newtable(L);
    if (P(L)->ReadDatSprites(path, sprites, &err)) {
        for (const Platform::DatSprite& sp : sprites) {
            lua_newtable(L);
            SetNum(L, "x", (float)sp.x); SetNum(L, "y", (float)sp.y); SetNum(L, "width", (float)sp.w); SetNum(L, "height", (float)sp.h);
            SetNum(L, "pivotX", (float)sp.pivotX); SetNum(L, "pivotY", (float)sp.pivotY);
            lua_setfield(L, -2, sp.name.c_str());
        }
    } else P(L)->Print("loadDATFileToTable: cannot read " + path + (err.empty() ? std::string() : ": " + err));
    PushEnv(L);
    lua_pushvalue(L, -2);
    lua_setfield(L, -2, name.c_str());
    lua_pop(L, 2);
    return 0;
}
// v3.1: Angry Birds Star Wars 1.0 (and later): setDeltaTimeMultiplier(m) / getDeltaTimeMultiplier(), the speed of the game's clock (bullet time of the lightsabre / Force powers); the script's update gets dt * m
int l_setDeltaTimeMultiplier(lua_State* L) { lua_getfield(L, LUA_REGISTRYINDEX, "ab.env"); lua_pushnumber(L, luaL_optnumber(L, 1, 1.0)); lua_setfield(L, -2, "g_deltaTimeMultiplier"); lua_pop(L, 1); return 0; }      // the frame loop scales the time step by g_deltaTimeMultiplier
int l_getDeltaTimeMultiplier(lua_State* L) { lua_getfield(L, LUA_REGISTRYINDEX, "ab.env"); lua_getfield(L, -1, "g_deltaTimeMultiplier"); lua_remove(L, -2); if (!lua_isnumber(L, -1)) { lua_pop(L, 1); lua_pushnumber(L, 1.0); } return 1; }
int l_getWorldGravity(lua_State* L) { float x = 0, y = 0; P(L)->GetWorldGravity(x, y); lua_pushnumber(L, x); lua_pushnumber(L, y); return 2; }
int l_clearParticlesNative(lua_State* L) { P(L)->ClearParticles(); return 0; }
int l_drawGameNative(lua_State* L) { P(L)->DrawGame(); return 0; }
int l_drawBackgroundNative(lua_State* L) { P(L)->DrawBackground(); return 0; }
int l_drawForegroundNative(lua_State* L) { P(L)->DrawForeground(); return 0; }
int l_drawParticlesNative(lua_State* L) { P(L)->DrawParticles(false); return 0; }
int l_drawMenuParticlesInAdvance(lua_State* L) { P(L)->DrawMenuParticlesInAdvance(); (void)L; return 0; }
int l_setSprite(lua_State* L) { P(L)->SetSprite(S(L, 1), S(L, 2)); return 0; }
int l_setMaterial(lua_State* L) { P(L)->SetMaterial(S(L, 1), S(L, 2)); return 0; }

// (3.9) httpGet(url [, seconds]) -> the body of a plain http:// page, or nil and a reason. One blocking request (HTTP/1.0, the server closes the connection),
// for the stand-in servers of the games that went offline (the Social levels list of the extra scripts). https is not supported.
#ifdef _WIN32
typedef SOCKET HttpSocket;
static void HttpClose(HttpSocket s) { closesocket(s); }
static const HttpSocket kNoSocket = INVALID_SOCKET;
#else
typedef int HttpSocket;
static void HttpClose(HttpSocket s) { close(s); }
static const HttpSocket kNoSocket = -1;
#endif
static bool HttpGetText(const std::string& url, double seconds, std::string& body, std::string& error) {
    if (url.compare(0, 7, "http://") != 0) { error = "only http:// addresses"; return false; }
    std::string rest = url.substr(7), host, path = "/", port = "80";
    size_t slash = rest.find('/');
    if (slash != std::string::npos) { path = rest.substr(slash); rest = rest.substr(0, slash); }
    host = rest;
    size_t colon = rest.rfind(':');
    if (colon != std::string::npos) { host = rest.substr(0, colon); port = rest.substr(colon + 1); }
    if (host.empty()) { error = "no host"; return false; }
#ifdef _WIN32
    static const bool started = [] { WSADATA wsa; return WSAStartup(MAKEWORD(2, 2), &wsa) == 0; }();   // once, and safe from the threads of httpGetAsync
    if (!started) { error = "network not available"; return false; }
#endif
    addrinfo hints; std::memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC; hints.ai_socktype = SOCK_STREAM;
    addrinfo* list = nullptr;
    if (getaddrinfo(host.c_str(), port.c_str(), &hints, &list) != 0 || !list) { error = "cannot find " + host; return false; }
    HttpSocket sock = kNoSocket;
    for (addrinfo* a = list; a && sock == kNoSocket; a = a->ai_next) {
        HttpSocket s = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (s == kNoSocket) continue;
#ifdef _WIN32
        u_long nonBlocking = 1; ioctlsocket(s, FIONBIO, &nonBlocking);
#else
        fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
        int r = connect(s, a->ai_addr, (int)a->ai_addrlen);
        bool ok = r == 0;
        if (!ok) {
            fd_set w; FD_ZERO(&w); FD_SET(s, &w);
            timeval tv; tv.tv_sec = (long)seconds; tv.tv_usec = (long)((seconds - (long)seconds) * 1e6);
            if (select((int)s + 1, nullptr, &w, nullptr, &tv) > 0) {
                int err = 0;
#ifdef _WIN32
                int len = sizeof err; getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&err, &len);
#else
                socklen_t len = sizeof err; getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &len);
#endif
                ok = err == 0;
            }
        }
        if (!ok) { HttpClose(s); continue; }
#ifdef _WIN32
        nonBlocking = 0; ioctlsocket(s, FIONBIO, &nonBlocking);
        DWORD ms = (DWORD)(seconds * 1000); setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&ms, sizeof ms); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char*)&ms, sizeof ms);
#else
        fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) & ~O_NONBLOCK);
        timeval tv; tv.tv_sec = (long)seconds; tv.tv_usec = (long)((seconds - (long)seconds) * 1e6);
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
#endif
        sock = s;
    }
    freeaddrinfo(list);
    if (sock == kNoSocket) { error = "cannot connect to " + host + ":" + port; return false; }
    std::string request = "GET " + path + " HTTP/1.0\r\nHost: " + host + "\r\nConnection: close\r\n\r\n";
    if (send(sock, request.data(), (int)request.size(), 0) != (int)request.size()) { HttpClose(sock); error = "send failed"; return false; }
    std::string reply;
    char buf[8192];
    for (;;) {
        int n = (int)recv(sock, buf, sizeof buf, 0);
        if (n <= 0) break;
        reply.append(buf, (size_t)n);
        if (reply.size() > 64u * 1024 * 1024) break;
    }
    HttpClose(sock);
    size_t headEnd = reply.find("\r\n\r\n");
    if (reply.compare(0, 5, "HTTP/") != 0 || headEnd == std::string::npos) { error = "no answer"; return false; }
    int status = std::atoi(reply.c_str() + reply.find(' ') + 1);
    if (status != 200) { error = "status " + std::to_string(status); return false; }
    body = reply.substr(headEnd + 4);
    return true;
}
// (4.1.1) isNetworkConnected() -> true and this computer's address when the internet can be reached. Having an address is not enough (a switched-off Wi-Fi often leaves a
// virtual adapter, a VPN or a cable with a route that leads nowhere), so a connection to a public address (1.1.1.1 port 443, then 8.8.8.8 port 53) is really tried, at most
// about a second each; no data is sent. A computer with no network answers false at once.
static bool TcpReachable(const char* ip, int port, double seconds, std::string& mine) {
    HttpSocket s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == kNoSocket) return false;
#ifdef _WIN32
    u_long nonBlocking = 1; ioctlsocket(s, FIONBIO, &nonBlocking);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
    sockaddr_in to; std::memset(&to, 0, sizeof to);
    to.sin_family = AF_INET; to.sin_port = htons((unsigned short)port); to.sin_addr.s_addr = inet_addr(ip);
    bool ok = connect(s, (const sockaddr*)&to, sizeof to) == 0;
#ifdef _WIN32
    bool pending = !ok && WSAGetLastError() == WSAEWOULDBLOCK;
#else
    bool pending = !ok && errno == EINPROGRESS;          // any other error (no route, network unreachable) is the answer already
#endif
    if (pending) {
        fd_set w, e; FD_ZERO(&w); FD_ZERO(&e); FD_SET(s, &w); FD_SET(s, &e);   // Windows reports a failed connection in the third set
        timeval tv; tv.tv_sec = (long)seconds; tv.tv_usec = (long)((seconds - (long)seconds) * 1e6);
        if (select((int)s + 1, nullptr, &w, &e, &tv) > 0 && FD_ISSET(s, &w)) {
            int err = 0;
#ifdef _WIN32
            int len = sizeof err; getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&err, &len);
#else
            socklen_t len = sizeof err; getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &len);
#endif
            ok = err == 0;
        }
    }
    if (ok) {
        sockaddr_in me; std::memset(&me, 0, sizeof me);
#ifdef _WIN32
        int len = sizeof me;
#else
        socklen_t len = sizeof me;
#endif
        if (getsockname(s, (sockaddr*)&me, &len) == 0) mine = inet_ntoa(me.sin_addr);
    }
    HttpClose(s);
    return ok;
}
int l_isNetworkConnected(lua_State* L) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) { lua_pushboolean(L, 0); return 1; }
#endif
    std::string address;
    bool connected = TcpReachable("1.1.1.1", 443, 0.9, address) || TcpReachable("8.8.8.8", 53, 0.9, address);
#ifdef _WIN32
    WSACleanup();
#endif
    lua_pushboolean(L, connected);
    if (connected) { lua_pushstring(L, address.c_str()); return 2; }
    return 1;
}

// (4.1.2) math.sin, math.cos and math.tan the way the retail PC exes give them. Their Lua calls the C library, which on 32-bit Windows runs the x87 instructions fsin, fcos and
// fptan. Those reduce the argument with an approximation of pi that has only 66 bits (pi truncated, short by 4.04e-21), so near a multiple of pi / 2 the answer differs
// from the correctly rounded one: math.sin(math.pi) is 1.2246063538223773e-16 there (1.2246467991473532e-16 elsewhere) and math.cos(math.pi / 2) is 6.123031769111886e-17
// (6.123233995736766e-17). Away from those points the two agree to the last digit. The reduction is done in double-double arithmetic here; the angle itself is then
// handled by the host's own sin and cos. Arguments of 2^63 and beyond are left as the x87 leaves them (unreduced, C2 set): they go to the host's functions.
namespace {
const double kHalfPiHi = 1.5707963267948966, kHalfPiLo = 6.123031769111886e-17;   // pi truncated to 66 bits, halved
void X87Reduce(double x, long long& quadrant, double& rHi, double& rLo) {
    double n = std::nearbyint(x * 0.63661977236758134);
    double p = n * kHalfPiHi, e = std::fma(n, kHalfPiHi, -p);
    double t = x - p;                                    // exact: p is within a bit of x
    double lo = -e - n * kHalfPiLo;
    double s = t + lo, err = lo - (s - t);
    rHi = s; rLo = err;
    quadrant = (long long)n & 3;
}
bool X87Usable(double x) { return std::isfinite(x) && std::fabs(x) < 9.2233720368547758e18; }
void X87SinCos(double x, double& sn, double& cs) {
    long long q; double rh, rl;
    X87Reduce(x, q, rh, rl);
    double sr = std::sin(rh) + std::cos(rh) * rl, cr = std::cos(rh) - std::sin(rh) * rl;
    switch (q) {
        case 0: sn = sr; cs = cr; break;
        case 1: sn = cr; cs = -sr; break;
        case 2: sn = -sr; cs = -cr; break;
        default: sn = -cr; cs = sr; break;
    }
}
int m_sin(lua_State* L) { double x = luaL_checknumber(L, 1), s, c; if (!X87Usable(x)) { lua_pushnumber(L, std::sin(x)); return 1; } X87SinCos(x, s, c); lua_pushnumber(L, s); return 1; }
int m_cos(lua_State* L) { double x = luaL_checknumber(L, 1), s, c; if (!X87Usable(x)) { lua_pushnumber(L, std::cos(x)); return 1; } X87SinCos(x, s, c); lua_pushnumber(L, c); return 1; }
int m_tan(lua_State* L) { double x = luaL_checknumber(L, 1), s, c; if (!X87Usable(x)) { lua_pushnumber(L, std::tan(x)); return 1; } X87SinCos(x, s, c); lua_pushnumber(L, s / c); return 1; }
}  // namespace
void InstallX87TrigImpl(lua_State* L) {
    lua_getglobal(L, "math");
    if (lua_istable(L, -1)) {
        lua_pushcfunction(L, m_sin); lua_setfield(L, -2, "sin");
        lua_pushcfunction(L, m_cos); lua_setfield(L, -2, "cos");
        lua_pushcfunction(L, m_tan); lua_setfield(L, -2, "tan");
    }
    lua_pop(L, 1);
}


// (4.1.2) The names of the `tuning` table with the engine's own values: listTuning() -> { name = default, ... }, getTuning(name) -> the value in use, the default
// (nil for a name the engine does not know). The solver names have no single default (each game has its own), so they are not listed here.
struct TuningName { const char* name; float def; };
const TuningName kTuningNames[] = {
    {"classic.birdForceDivisor", 10.0f}, {"classic.blockForce", 0.1f}, {"classic.blockScore", 10.0f}, {"classic.legacyVelocityFactor", 1.75f},
    {"classic.sameMaterialDamage", 4.0f}, {"classic.sameMaterialVelocityLight", 1.9f},
    {"sw.forceDivisor", 10.0f}, {"sw.homingDamage", 0.2f}, {"sw.wobbleFactor", 0.02f}, {"sw.wobbleMax", 0.1f}, {"sw.removeLimit", 0.88f},
    {"rio.wobbleFactor", 0.02f}, {"rio.wobbleMax", 0.1f},
    {"wobble.duration", 1.0f}, {"wobble.maxScale", 4.0f}, {"wobble.cutoff", 0.01f}, {"wobble.frequency", 100.0f}, {"wobble.baseFrequency", 5.0f},
    {"flip.speed", 3.0f}, {"moving.tolerance", 0.5f}, {"moving.zeroTolerance", 0.001f}, {"moving.speed", 3.0f}, {"moving.angularSpeed", 0.1f},
    {"frozen.maxY", 20.0f}, {"roll.volumeDivisor", 400.0f},
    {"getup.speed", 2.0f}, {"getup.angularSpeed", 0.1f}, {"getup.minAngle", 0.7853982f}, {"getup.time", 3.0f}, {"getup.turnSpeed", 2.0f}, {"getup.uprightAngle", 0.1f},
    {"gravity.birdDecay", 1.3f}, {"gravity.revertFactor", -0.1f}, {"gravity.forceScale", 0.1f}, {"gravity.phoneDecay", 2.0f},
    {"water.buoyancy", 0.1f}, {"water.band", 1.5f}, {"water.keepOrientationOffset", 0.25f}, {"water.boxPushFactor", 0.25f}, {"water.pushSpeedLimit", 15.0f},
    {"solver.velocityThreshold", 1.0f}, {"solver.maxLinearCorrection", 0.2f}, {"solver.baumgarte", 0.2f}, {"solver.maxRotation", 1.5707964f}, {"solver.angularSleepTolerance", 0.034906585f},
    {"zoom.stepIn", 0.2f}, {"zoom.stepOut", 0.1f}, {"zoom.duration", 0.5f}, {"zoom.min", 0.6f}, {"speed.min", 0.25f}, {"speed.max", 8.0f},
    {"particle.amountScale", 1.0f}, {"particle.lifeScale", 1.0f}, {"particle.sizeScale", 1.0f}, {"particle.speedScale", 1.0f},
};
int l_listTuning(lua_State* L) {
    lua_newtable(L);
    for (const TuningName& t : kTuningNames) { lua_pushnumber(L, t.def); lua_setfield(L, -2, t.name); }
    return 1;
}
int l_getTuning(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    for (const TuningName& t : kTuningNames) {
        if (std::strcmp(t.name, name) != 0) continue;
        PushEnv(L);
        lua_getfield(L, -1, "tuning");
        float v = t.def;
        if (lua_istable(L, -1)) { lua_getfield(L, -1, name); if (lua_isnumber(L, -1)) v = (float)lua_tonumber(L, -1); }
        lua_pushnumber(L, v); lua_pushnumber(L, t.def);
        return 2;
    }
    lua_pushnil(L);
    return 1;
}
int l_httpGet(lua_State* L) {
    std::string body, error;
    double seconds = lua_isnumber(L, 2) ? lua_tonumber(L, 2) : 3.0;
    if (HttpGetText(S(L, 1), seconds, body, error)) { lua_pushlstring(L, body.data(), body.size()); return 1; }
    lua_pushnil(L); lua_pushstring(L, error.c_str());
    return 2;
}
// (4.1.2.1) httpGetAsync(url [, seconds]) -> id and httpPoll(id) -> nothing while the answer is on its way, then body, or nil and the reason. The request runs on its own thread,
// so a server that does not answer cannot hold the game still (httpGet waits for up to the given time, with the frame). Scripts that ask often use this one.
namespace {
struct AsyncGet { bool done = false; bool ok = false; std::string body, error; };
std::mutex g_asyncMutex;
std::map<int, std::shared_ptr<AsyncGet>> g_asyncGets;
int g_asyncNext = 1;
}
int l_httpGetAsync(lua_State* L) {
    std::string url = S(L, 1);
    double seconds = lua_isnumber(L, 2) ? lua_tonumber(L, 2) : 3.0;
    bool forget = lua_toboolean(L, 3) != 0;      // nobody will ask for the answer: it is dropped when it comes
    auto job = std::make_shared<AsyncGet>();
    int id;
    {
        std::lock_guard<std::mutex> lock(g_asyncMutex);
        id = g_asyncNext++;
        g_asyncGets[id] = job;
    }
    std::thread([job, url, seconds, forget, id] {
        std::string body, error;
        bool ok = HttpGetText(url, seconds, body, error);
        std::lock_guard<std::mutex> lock(g_asyncMutex);
        job->ok = ok; job->body = std::move(body); job->error = std::move(error); job->done = true;
        if (forget) g_asyncGets.erase(id);
    }).detach();
    lua_pushinteger(L, id);
    return 1;
}
int l_httpPoll(lua_State* L) {
    int id = (int)lua_tointeger(L, 1);
    std::shared_ptr<AsyncGet> job;
    {
        std::lock_guard<std::mutex> lock(g_asyncMutex);
        auto it = g_asyncGets.find(id);
        if (it == g_asyncGets.end()) { lua_pushnil(L); lua_pushstring(L, "no such request"); return 2; }
        if (!it->second->done) return 0;
        job = it->second;
        g_asyncGets.erase(it);
    }
    if (job->ok) { lua_pushlstring(L, job->body.data(), job->body.size()); return 1; }
    lua_pushnil(L); lua_pushstring(L, job->error.c_str());
    return 2;
}
// playLevelText(text): starts a level given as the text of a level file, like a level file dropped on the window; false when the game has no level loader
int l_playLevelText(lua_State* L) { lua_pushboolean(L, P(L)->PlayLevelText(S(L, 1))); return 1; }
int l_setTexture(lua_State* L) { P(L)->SetTexture(S(L, 1), S(L, 2)); return 0; }
int l_setTheme(lua_State* L) { P(L)->SetTheme(S(L, 1)); return 0; }
int l_startNewTrajectory(lua_State* L) { P(L)->StartNewTrajectory(); return 0; }
int l_addToTrajectory(lua_State* L) { P(L)->AddToTrajectory(N(L, 1), N(L, 2), N(L, 3)); return 0; }
int l_setCustomTrajectorySprites(lua_State* L) {
    auto S = [&](int i) { const char* v = lua_tostring(L, i); return std::string(v ? v : ""); };
    P(L)->SetCustomTrajectorySprites(S(1), S(2), S(3), S(4));
    return 0;
}
int l_addPuffToTrajectory(lua_State* L) { P(L)->AddPuffToTrajectory(N(L, 1), N(L, 2), N(L, 3)); return 0; }

int l_clipText(lua_State* L) {
    float widest = 0;
    std::vector<std::string> lines = P(L)->ClipText(S(L, 1), S(L, 2), N(L, 3), widest);
    PushEnv(L);
    lua_getfield(L, -1, "clippedText");
    lua_remove(L, -2);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        PushEnv(L);
        lua_pushvalue(L, -2);
        lua_setfield(L, -2, "clippedText");
        lua_pop(L, 1);
    }
    lua_newtable(L);
    for (size_t i = 0; i < lines.size(); i++) {
        lua_pushlstring(L, lines[i].data(), lines[i].size());
        lua_rawseti(L, -2, (int)i + 1);
    }
    lua_setfield(L, -2, "lines");
    lua_pushnumber(L, widest);
    lua_setfield(L, -2, "widestLine");
    lua_pop(L, 1);
    return 0;
}

// ---- platform services that a new engine answers with constants
int l_nothing(lua_State*) { return 0; }
int l_playVideo(lua_State* L) { P(L)->PlayVideo(S(L, 1)); return 0; }
int l_stopVideo(lua_State* L) { P(L)->StopVideo(); return 0; }
int l_isVideoPlaying(lua_State* L) { lua_pushboolean(L, P(L)->IsVideoPlaying()); return 1; }
int l_false(lua_State* L) { lua_pushboolean(L, 0); return 1; }
// The exe's device id (0x499860): the MAC address of each network adapter as AA-BB-CC-DD-EE-FF, joined by ';'.
// The registration the game keeps in its save file is tied to this id, so it has to be the same text.
std::string DeviceId() {
    std::string id;
#ifdef _WIN32
    ULONG size = 0;
    GetAdaptersInfo(nullptr, &size);
    if (size == 0) return "ab-device-0";
    std::vector<unsigned char> buf(size);
    IP_ADAPTER_INFO* a = (IP_ADAPTER_INFO*)buf.data();
    if (GetAdaptersInfo(a, &size) != NO_ERROR) return "ab-device-0";
    for (; a; a = a->Next) {
        static const char* hex = "0123456789ABCDEF";
        if (!id.empty() || a != (IP_ADAPTER_INFO*)buf.data()) id += ';';
        for (UINT i = 0; i < a->AddressLength; i++) {
            id += hex[a->Address[i] >> 4];
            id += hex[a->Address[i] & 15];
            if (i + 1 < a->AddressLength) id += '-';
        }
    }
#else
    id = "ab-device-0";
#endif
    return id;
}
// getHardwareModel(): the model string of the device (a PC build answers with its deviceModel, "windows" unless config.lua says otherwise)
int l_getHardwareModel(lua_State* L) {
    PushEnv(L);
    lua_getfield(L, -1, "deviceModel");
    if (lua_isstring(L, -1)) lua_pushstring(L, lua_tostring(L, -1)); else lua_pushstring(L, "windows");
    lua_remove(L, -2); lua_remove(L, -2);
    return 1;
}
int l_getDeviceID(lua_State* L) { lua_pushstring(L, DeviceId().c_str()); return 1; }
int l_areDeviceIDsEqual(lua_State* L) {
    const char* a = lua_tostring(L, 1);
    const char* b = lua_tostring(L, 2);
    lua_pushboolean(L, a && b && std::string(a) == b);
    return 1;
}

// 2.0.0 (0x499ac0): the id the save file kept matches when any one of its adapters is also one of this machine's
int l_verifyDeviceID(lua_State* L) {
    const char* kept = lua_tostring(L, 1);
    bool match = false;
    if (kept && *kept) {
        auto split = [](const std::string& s) { std::vector<std::string> v; size_t p = 0; while (p <= s.size()) { size_t q = s.find(';', p); if (q == std::string::npos) q = s.size(); if (q > p) v.push_back(s.substr(p, q - p)); p = q + 1; } return v; };
        std::vector<std::string> a = split(kept), b = split(DeviceId());
        for (const std::string& x : a) for (const std::string& y : b) if (x == y) match = true;
    }
    lua_pushboolean(L, match);
    return 1;
}

// ---- res.*
int r_setPath(lua_State* L) { P(L)->ResSetPath(S(L, 1)); return 0; }
int r_createSpriteSheet(lua_State* L) { P(L)->ResCreateSpriteSheet(S(L, 1)); return 0; }
// abPeekSprite(sheetFile, sprite): w, h, pivotX, pivotY from a sheet file that is not loaded (nothing when the sheet has no such sprite)
int r_abPeekSprite(lua_State* L) {
    float w, h, px, py;
    if (!P(L)->ResPeekSprite(S(L, 1), S(L, 2), w, h, px, py)) return 0;
    lua_pushnumber(L, w); lua_pushnumber(L, h); lua_pushnumber(L, px); lua_pushnumber(L, py);
    return 4;
}
int r_releaseSpriteSheet(lua_State* L) { P(L)->ResReleaseSpriteSheet(S(L, 1)); return 0; }
int r_createCompoSpriteSet(lua_State* L) { P(L)->ResCreateCompoSpriteSet(S(L, 1)); return 0; }
int r_releaseCompoSpriteSet(lua_State* L) { P(L)->ResReleaseCompoSpriteSet(S(L, 1)); return 0; }
int r_createBitmapFont(lua_State* L) { P(L)->ResCreateBitmapFont(S(L, 1)); return 0; }
int r_useFont(lua_State* L) { P(L)->ResUseFont(S(L, 1)); return 0; }
int r_createTextGroupSet(lua_State* L) { P(L)->ResCreateTextGroupSet(S(L, 1)); return 0; }
int r_addTextGroupSet(lua_State* L) { P(L)->ResAddTextGroupSet(S(L, 1)); return 0; }   // (4.9.2)
int r_loadLocale(lua_State* L) { P(L)->ResLoadLocale(S(L, 1), S(L, 2)); return 0; }
int r_nothing3(lua_State*) { return 0; }   // res.releaseFont(file) / res.releaseAudio(name): the PC engine keeps what it loaded
int r_getLocale(lua_State* L) { lua_pushstring(L, P(L)->ResGetLocale().c_str()); return 1; }   // res.getLocale(): the 3.x scripts read the country from characters 4 and 5
int r_useLocale(lua_State* L) { P(L)->ResUseLocale(S(L, 1)); return 0; }
int r_getLocales(lua_State* L) {     // res.getLocales(): the languages the text files have
    std::vector<std::string> n = P(L)->ResLocaleNames();
    lua_newtable(L);
    for (size_t i = 0; i < n.size(); i++) { lua_pushstring(L, n[i].c_str()); lua_rawseti(L, -2, (int)i + 1); }
    return 1;
}
int r_getString(lua_State* L) { lua_pushstring(L, P(L)->ResGetString(S(L, 1), S(L, 2)).c_str()); return 1; }
// An anchor word sets the vertical or the horizontal anchor, whichever it names (game::parseAnchorString, 0x43b4b0).
void ParseAnchor(const char* word, int& v, int& h) {
    static const char* vertical[] = {"TOP", "VCENTER", "BOTTOM", "BASELINE", "VPIVOT"};
    static const char* horizontal[] = {"LEFT", "HCENTER", "RIGHT", "HPIVOT"};
    for (int i = 0; i < 5; i++) if (std::strcmp(word, vertical[i]) == 0) v = i;
    for (int i = 0; i < 4; i++) if (std::strcmp(word, horizontal[i]) == 0) h = i;
}
int r_drawSprite(lua_State* L) {
    // drawSprite(sprite, x, y [, vAnchor, hAnchor [, width, height]]) or, with a sheet name in front,
    // drawSprite(sheet, sprite, x, y, ...): a string as the second argument means the sheet form ("" = any sheet)
    if (lua_isnil(L, 1) && lua_type(L, 2) == LUA_TSTRING) { lua_pushstring(L, ""); lua_replace(L, 1); }   // a nil sheet means any sheet
    int o = lua_type(L, 2) == LUA_TSTRING ? 1 : 0;
    int argc = lua_gettop(L) - o;
    int v = 4, h = 3;                       // default: draw so that the sprite's pivot is at (x, y)
    if (argc > 3) ParseAnchor(luaL_checkstring(L, 4 + o), v, h);
    if (argc > 4) ParseAnchor(luaL_checkstring(L, 5 + o), v, h);
    bool sized = argc >= 7;
    ScalePivot pivot(L, 8 + o, 9 + o);
    P(L)->ResDrawSprite(S(L, 1 + o), N(L, 2 + o), N(L, 3 + o), v, h, sized, sized ? N(L, 6 + o) : 0.0f, sized ? N(L, 7 + o) : 0.0f);
    return 0;
}
// drawCompoSprite is drawSprite (0x4307f0); the name is looked up among the sprites and the composites
// drawTexturedLine2D(sprite, x1, y1, x2, y2, width [, r, g, b, a])   colour 0 to 255, 255 when left out
int r_drawTexturedLine2D(lua_State* L) {
    ScalePivot pivot(L, 11, 12);
    P(L)->DrawTexturedLine2D(S(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6),
        lua_isnoneornil(L, 7) ? 255.0f : N(L, 7), lua_isnoneornil(L, 8) ? 255.0f : N(L, 8), lua_isnoneornil(L, 9) ? 255.0f : N(L, 9), lua_isnoneornil(L, 10) ? 255.0f : N(L, 10));
    return 0;
}
int r_drawCompoSprite(lua_State* L) { return r_drawSprite(L); }
int r_drawString(lua_State* L) {
    ScalePivot pivot(L, 7, 8);
    P(L)->ResDrawString(S(L, 1), S(L, 2), N(L, 3), N(L, 4), S(L, 5), S(L, 6));
    return 0;
}
int r_getClipRect(lua_State* L) { float x, y, w, h; P(L)->ResGetClipRect(x, y, w, h); lua_pushnumber(L, x); lua_pushnumber(L, y); lua_pushnumber(L, w); lua_pushnumber(L, h); return 4; }
int r_setClipRect(lua_State* L) { P(L)->ResSetClipRect(N(L, 1), N(L, 2), N(L, 3), N(L, 4)); return 0; }
// getSpriteBounds(sheet, sprite) or getSpriteBounds(sprite): "" as the sheet means any sheet
int r_getSpriteBounds(lua_State* L) {
    if (lua_isnil(L, 1) && lua_gettop(L) >= 2) { lua_pushstring(L, ""); lua_replace(L, 1); }   // a nil sheet means any sheet
    float w, h;
    if (lua_gettop(L) >= 2) P(L)->ResGetSpriteBounds(S(L, 1), S(L, 2), w, h);
    else P(L)->ResGetSpriteBounds("", S(L, 1), w, h);
    lua_pushnumber(L, w);
    lua_pushnumber(L, h);
    return 2;
}
int r_getSpritePivot(lua_State* L) {
    if (lua_isnil(L, 1) && lua_gettop(L) >= 2) { lua_pushstring(L, ""); lua_replace(L, 1); }   // a nil sheet means any sheet
    float x, y;
    if (lua_gettop(L) >= 2) P(L)->ResGetSpritePivot(S(L, 1), S(L, 2), x, y);
    else P(L)->ResGetSpritePivot("", S(L, 1), x, y);
    lua_pushnumber(L, x);
    lua_pushnumber(L, y);
    return 2;
}
int r_getCompoSpriteBounds(lua_State* L) {
    if (lua_isnil(L, 1) && lua_gettop(L) >= 2) { lua_pushstring(L, ""); lua_replace(L, 1); }   // a nil sheet means any sheet
    float x1, y1, x2, y2;
    if (lua_gettop(L) >= 2) P(L)->ResGetCompoSpriteBounds(S(L, 1), S(L, 2), x1, y1, x2, y2);
    else P(L)->ResGetCompoSpriteBounds("", S(L, 1), x1, y1, x2, y2);
    lua_pushnumber(L, x1);
    lua_pushnumber(L, y1);
    lua_pushnumber(L, x2);
    lua_pushnumber(L, y2);
    return 4;
}
int r_getStringWidth(lua_State* L) { lua_pushnumber(L, P(L)->ResGetStringWidth(S(L, 1))); return 1; }
int r_createSystemFont(lua_State* L) { P(L)->ResAliasFont(S(L, 1), (float)luaL_optnumber(L, 3, 16)); return 0; }      // v3.1: Angry Birds Friends' TrueType fonts are drawn with the game's closest bitmap font
int r_getAvailableSystemFonts(lua_State* L) {
    const char* names[] = {"Arial", "Arial Rounded MT Bold", "ArialRoundedMTBold", "Helvetica", "Helvetica-Bold", "AngryBirdsText-Regular", "OpenSans-Regular", "OpenSans-CondBold"};
    lua_newtable(L);
    for (int i = 0; i < 8; i++) { lua_pushstring(L, names[i]); lua_rawseti(L, -2, i + 1); }
    return 1;
}
int r_getFontHeight(lua_State* L) { lua_pushnumber(L, P(L)->ResGetFontHeight()); return 1; }
int r_getFontTracking(lua_State* L) { lua_pushnumber(L, P(L)->ResGetFontTracking()); return 1; }
int r_getFontLeading(lua_State* L) { lua_pushnumber(L, P(L)->ResGetFontLeading()); return 1; }
int r_getFontMaxAscending(lua_State* L) { lua_pushnumber(L, P(L)->ResGetFontMaxAscending()); return 1; }
int r_getFontMaxDescending(lua_State* L) { lua_pushnumber(L, P(L)->ResGetFontMaxDescending()); return 1; }
int r_createAudioOutput(lua_State* L) { P(L)->ResCreateAudioOutput(N(L, 1), N(L, 2), N(L, 3)); return 0; }
int r_startAudioOutput(lua_State* L) { P(L)->ResStartAudioOutput(); return 0; }
int r_stopAudioOutput(lua_State* L) { P(L)->ResStopAudioOutput(); return 0; }
int r_createAudio(lua_State* L) { P(L)->ResCreateAudio(S(L, 1), S(L, 2)); return 0; }
int r_playAudio(lua_State* L) { P(L)->ResPlayAudio(S(L, 1), NOpt(L, 2, 1), B(L, 3), (int)NOpt(L, 4, 0)); return 0; }
int r_stopAudio(lua_State* L) { P(L)->ResStopAudio(S(L, 1)); return 0; }
int r_stopAllAudio(lua_State* L) { P(L)->ResStopAllAudio(); return 0; }
int r_isAudioPlaying(lua_State* L) { lua_pushboolean(L, P(L)->ResIsAudioPlaying(S(L, 1))); return 1; }
// note the order: setTrackVolume(volume, track)
int r_setTrackVolume(lua_State* L) { P(L)->ResSetTrackVolume(N(L, 1), (int)N(L, 2)); return 0; }
int r_getTrackVolume(lua_State* L) { lua_pushnumber(L, P(L)->ResGetTrackVolume((int)N(L, 1))); return 1; }
// v2.2: setAudioSpeed(speed [, track]) / getAudioSpeed([track]), pauseAudio([track]) / resumeAudio([track]) / isAudioPaused([track]),
// setMasterVolume(v) / getMasterVolume(), setAudioClipVolume(name, v), setAudioClipSpeed(name, speed). Without a track (or -1) they act on everything.
int r_setAudioSpeed(lua_State* L) { P(L)->ResSetAudioSpeed(N(L, 1), lua_isnumber(L, 2) ? (int)N(L, 2) : -1); return 0; }
int r_getAudioSpeed(lua_State* L) { lua_pushnumber(L, P(L)->ResGetAudioSpeed(lua_isnumber(L, 1) ? (int)N(L, 1) : -1)); return 1; }
int r_pauseAudio(lua_State* L) { P(L)->ResPauseAudio(true, lua_isnumber(L, 1) ? (int)N(L, 1) : -1); return 0; }
int r_resumeAudio(lua_State* L) { P(L)->ResPauseAudio(false, lua_isnumber(L, 1) ? (int)N(L, 1) : -1); return 0; }
int r_isAudioPaused(lua_State* L) { lua_pushboolean(L, P(L)->ResIsAudioPaused(lua_isnumber(L, 1) ? (int)N(L, 1) : -1)); return 1; }
int r_setMasterVolume(lua_State* L) { P(L)->ResSetMasterVolume(N(L, 1)); return 0; }
int r_getMasterVolume(lua_State* L) { lua_pushnumber(L, P(L)->ResGetMasterVolume()); return 1; }
int r_setAudioClipVolume(lua_State* L) { P(L)->ResSetAudioClipVolume(S(L, 1), N(L, 2)); return 0; }
int r_setAudioClipSpeed(lua_State* L) { P(L)->ResSetAudioClipSpeed(S(L, 1), N(L, 2)); return 0; }
// v2.4: setAudioClipPitch(name, p) (speed and pitch together), setAudioClipTempo(name, t) (speed alone), setAudioClipPan(name, -1..1), resetAudioClipEffects(name),
// seekAudioClip(name, seconds) -> true if a voice of it plays, getAudioClipTime(name) -> seconds or -1, getAudioClipLength(name) -> seconds or -1.
// All of them also work before the clip is played: the setting is kept for the name and every later play of it starts with it.
// res.setString(group, key, text): sets one text of a text group (the group is made when it is new), so scripts and the console can inject wholly new text; res.getString reads it back
int r_setString(lua_State* L) { P(L)->ResSetString(S(L, 1), S(L, 2), S(L, 3)); return 0; }
int r_setAudioClipPitch(lua_State* L) { P(L)->ResSetAudioClipPitch(S(L, 1), N(L, 2)); return 0; }
int r_setAudioClipTempo(lua_State* L) { P(L)->ResSetAudioClipTempo(S(L, 1), N(L, 2)); return 0; }
int r_setAudioClipPan(lua_State* L) { P(L)->ResSetAudioClipPan(S(L, 1), N(L, 2)); return 0; }
int r_resetAudioClipEffects(lua_State* L) { P(L)->ResResetAudioClipEffects(S(L, 1)); return 0; }
int r_seekAudioClip(lua_State* L) { lua_pushboolean(L, P(L)->ResSeekAudioClip(S(L, 1), N(L, 2))); return 1; }
int r_getAudioClipTime(lua_State* L) { lua_pushnumber(L, P(L)->ResAudioClipTime(S(L, 1))); return 1; }
int r_getAudioClipLength(lua_State* L) { lua_pushnumber(L, P(L)->ResAudioClipLength(S(L, 1))); return 1; }
int r_openURL(lua_State* L) { P(L)->ResOpenURL(S(L, 1)); return 0; }

// ---- particles.*
bool RioMode(lua_State* L) {
    PushEnv(L);
    lua_getfield(L, -1, "rioMode");
    bool rio = lua_toboolean(L, -1) != 0;
    lua_pop(L, 2);
    return rio;
}
int p_clear(lua_State* L) { if (lua_isstring(L, 1) && S(L, 1) == "menu") P(L)->ClearMenuParticles(); else P(L)->ClearParticles(); return 0; }   // particles.clear("menu"): the tutorial calls it on exit
int p_addParticles(lua_State* L) {
    // Angry Birds Rio: the background confetti is the one emitter that ignores the limits, and it is drawn in the level's
    // two layers (drawLevelParticlesNative), so it goes to the level list, which the limits do not count
    if (RioMode(L) && lua_toboolean(L, 8) != 0) {
        P(L)->AddLevelParticles(S(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), true);
        return 0;
    }
    // Angry Birds Rio: a bird or crate landing on the ground puffs one dust particle to the left and one to the right
    // (the script's default amount of 10 would make a cloud)
    float amount = N(L, 2);
    if (RioMode(L)) {
        std::string type = S(L, 1);
        if (type.compare(0, 10, "groundDust") == 0 || type.compare(0, 15, "groundCrateDust") == 0) amount = 1;
    }
    // Seasons adds two booleans: ignore the particle limits, and put the particles in the second list
    P(L)->AddParticles(S(L, 1), amount, N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), lua_toboolean(L, 8) != 0, lua_toboolean(L, 9) != 0);
    return 0;
}
// 0x42cae0: addLevelParticles(type, amount, x, y, w, h, angle, ignoreLimits) -> first list
int p_addLevelParticles(lua_State* L) {
    P(L)->AddLevelParticles(S(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), lua_toboolean(L, 8) != 0);
    return 0;
}
// Angry Birds Space: addParticlesWithScale(type, amount, x, y, w, h, angle, scaleBegin, scaleEnd) and addParticlesWithProperties(type, amount, x, y, w, h, angle, minVel, maxVel, minEmitterAngle, maxEmitterAngle)
// (0x494900, 0x493280): the call's values replace those of the particle definition
int p_addParticlesWithScale(lua_State* L) {            // (type, amount, x, y, w, h, angle, scaleBegin, scaleEnd)
    Platform::ParticleOverride ov; ov.kind = 1; ov.a = N(L, 8); ov.b = N(L, 9);
    P(L)->AddParticlesOverride(S(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), ov);
    return 0;
}
int p_addParticlesWithProperties(lua_State* L) {       // (type, amount, x, y, w, h, angle, minVel, maxVel, minEmitterAngle, maxEmitterAngle in radians)
    Platform::ParticleOverride ov; ov.kind = 2; ov.a = N(L, 8); ov.b = N(L, 9); ov.c = N(L, 10); ov.d = N(L, 11);
    P(L)->AddParticlesOverride(S(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), ov);
    return 0;
}
// (4.9) Angry Birds Seasons 6.6.2: particles.addParticlesWithId(type, amount, x, y, w, h, angle, ignoreLimits, id, ...): particles drawn only by
// drawWorldParticlesWithId(id)
int p_addParticlesWithId(lua_State* L) {
    P(L)->AddParticlesWithId(S(L, 1), N(L, 2), N(L, 3), N(L, 4), N(L, 5), N(L, 6), N(L, 7), lua_toboolean(L, 8) != 0, lua_isstring(L, 9) ? lua_tostring(L, 9) : "", lua_toboolean(L, 10) != 0);
    return 0;
}
int l_drawWorldParticlesWithId(lua_State* L) { if (lua_isstring(L, 1)) P(L)->DrawParticlesWithId(lua_tostring(L, 1)); return 0; }
// (4.9) Seasons 6.6.2: drawScreenParticlesWithId(id, _, scale)
int l_drawScreenParticlesWithId(lua_State* L) { if (lua_isstring(L, 1)) P(L)->DrawScreenParticlesWithId(lua_tostring(L, 1), (float)luaL_optnumber(L, 3, 0)); return 0; }
// Star Wars: particles.native_addParticlesWithMode({definitionName, amount, x, y, w, h, angle, mode})
int p_addParticlesWithMode(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    auto field = [L](const char* key) { lua_getfield(L, 1, key); float v = (float)lua_tonumber(L, -1); lua_pop(L, 1); return v; };
    lua_getfield(L, 1, "definitionName");
    std::string type = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
    lua_pop(L, 1);
    if (type.empty()) return 0;
    P(L)->AddParticlesMode(type, field("amount"), field("x"), field("y"), field("w"), field("h"), field("angle"), (int)field("mode"));
    return 0;
}
// readDataFile(path) -> the file as a string (decrypted and unpacked like the scripts), or nil: the Star Wars animation files are encrypted JSON
int l_readDataFile(lua_State* L) {
    std::string path = S(L, 1);
    std::vector<uint8_t> bytes;
    bool found = ab::ReadLuaFile(path, bytes);
    if (!found) { std::string alt = P(L)->ResolveDataFile(path); found = alt != path && ab::ReadLuaFile(alt, bytes); }
    if (!found || bytes.empty()) { lua_pushnil(L); return 1; }
    lua_pushlstring(L, (const char*)bytes.data(), bytes.size());
    return 1;
}
// listDataFolder(path) -> { {name = "Level1.lua", dir = false}, {name = "pack2", dir = true}, ... } sorted by name, or nil when there is no such folder (3.8)
int l_listDataFolder(lua_State* L) {
    std::string path = S(L, 1);
    while (!path.empty() && (path.back() == '/' || path.back() == '\\')) path.pop_back();
    std::vector<std::pair<std::string, bool>> names;
    if (!P(L)->ListDataFolder(path, names) && !P(L)->ListDataFolder(P(L)->ResolveDataFile(path), names)) { lua_pushnil(L); return 1; }
    lua_newtable(L);
    int i = 0;
    for (const auto& n : names) {
        lua_newtable(L);
        lua_pushstring(L, n.first.c_str()); lua_setfield(L, -2, "name");
        lua_pushboolean(L, n.second); lua_setfield(L, -2, "dir");
        lua_rawseti(L, -2, ++i);
    }
    return 1;
}
int l_drawParticlesFiltered(lua_State* L) { P(L)->DrawParticlesFiltered((int)N(L, 1)); return 0; }
int l_setRestitution(lua_State* L) { P(L)->SetObjectRestitution(S(L, 1), N(L, 2)); return 0; }
int l_getFullScreenWidth(lua_State* L) { lua_getfield(L, LUA_REGISTRYINDEX, "ab.env"); lua_getfield(L, -1, "screenWidth"); lua_remove(L, -2); if (!lua_isnumber(L, -1)) { lua_pop(L, 1); lua_pushnumber(L, 0); } return 1; }
int l_getFullScreenHeight(lua_State* L) { lua_getfield(L, LUA_REGISTRYINDEX, "ab.env"); lua_getfield(L, -1, "screenHeight"); lua_remove(L, -2); if (!lua_isnumber(L, -1)) { lua_pop(L, 1); lua_pushnumber(L, 0); } return 1; }
int l_performBitwiseOr(lua_State* L) { lua_pushnumber(L, (double)((int)N(L, 1) | (int)N(L, 2))); return 1; }   // 0x40dcb0
// Retail natives (names from the registration table in AngryBirdsStarWars.exe)
int l_setWaterForceMultiplier(lua_State* L) { float r = 0; P(L)->BodyCommand("", 90, (float)N(L, 1), r); return 0; }   // 0x40d490 (game +0x3cc, 2 until set)
int l_getWaterForceMultiplier(lua_State* L) { float r = 2; P(L)->BodyCommand("", 91, 0, r); lua_pushnumber(L, r); return 1; }   // 0x40d4a0
int l_setBirdWaterDrag(lua_State* L) { float r = 0; P(L)->BodyCommand("", 92, (float)N(L, 1), r); return 0; }       // 0x40d4b0 (+0x3d0, 0.4 until set)
int l_setObjectWaterDrag(lua_State* L) { float r = 0; P(L)->BodyCommand("", 93, (float)N(L, 1), r); return 0; }   // 0x40d4c0 (+0x3d4, 0 until set)
int l_fileExistsInAppData(lua_State* L) {   // 0x421ee0
    std::vector<uint8_t> bytes;
    lua_pushboolean(L, ab::ReadLuaFile(S(L, 1), bytes) && !bytes.empty());
    return 1;
}
int l_loadTextFileToString(lua_State* L) {   // 0x419560
    std::vector<uint8_t> bytes;
    std::string path = S(L, 1);
    bool found = ab::ReadLuaFile(path, bytes);
    if (!found) { std::string alt = P(L)->ResolveDataFile(path); found = alt != path && ab::ReadLuaFile(alt, bytes); }
    if (!found) { lua_pushnil(L); return 1; }
    lua_pushlstring(L, (const char*)bytes.data(), bytes.size());
    return 1;
}
int l_isGameOverlayActive(lua_State* L) { lua_pushboolean(L, 0); return 1; }   // 0x40d450 stub in retail
int l_retailNoop(lua_State*) { return 0; }
int l_setOffsetedViewport(lua_State* L) { P(L)->SetViewportOffset((float)luaL_optnumber(L, 1, 0), (float)luaL_optnumber(L, 2, 0)); return 0; }   // clearScreen, refreshCurrentLocale, recoverRenderObjects, ...

// ---- Angry Birds Seasons 6.6.2 (iPhone exe, 0x56dec .. 0x51a78), the natives the older games do not have ----
int l_setAngleRAD(lua_State* L) { P(L)->SetAngle(N(L, 1)); return 0; }                               // 0x56e5c: the draw state's angle, radians
int l_setAngleDEG(lua_State* L) { P(L)->SetAngle(N(L, 1) * 0.017453292f); return 0; }                  // 0x56dec: the same, degrees
// setObjectColor(name, r, g, b, a [, mode]) (0x5182c): colours the object's sprite. mode "colorize" (1) tints it, "colorizeAdditive" (3) adds the colour over it, anything else passes the picture
// through (0). The colour it had is kept for resetObjectColor (0x519e4), which puts it back.
struct SavedObjectColor { bool had = false; float r = 1, g = 1, b = 1, a = 1; bool blend = false; int blendV = 0; };
static std::map<std::string, SavedObjectColor> g_savedObjectColors;
int l_setObjectColor(lua_State* L) {
    const std::string n = S(L, 1);
    if (!P(L)->HasObject(n)) return 0;
    float r = N(L, 2), g = N(L, 3), b = N(L, 4), a = N(L, 5);
    // the games pass 0..255 (Seasons 6.6.2: setObjectColor(name, 247, 121, 255, 255, "colorizeAdditive")); 0..1 is kept for scripts that pass that
    if (r > 1 || g > 1 || b > 1 || a > 1) { r /= 255; g /= 255; b /= 255; a /= 255; }
    const std::string mode = lua_isstring(L, 6) ? lua_tostring(L, 6) : "";
    if (!g_savedObjectColors.count(n)) {
        SavedObjectColor s; float x, y, z;
        s.had = P(L)->GetRenderOverride(n, 1, s.r, s.g, s.b);
        float al; if (P(L)->GetRenderOverride(n, 0, al, y, z)) s.a = al;
        float bv; s.blend = P(L)->GetRenderOverride(n, 7, bv, x, y); s.blendV = (int)bv;
        g_savedObjectColors[n] = s;
    }
    if (mode == "colorizeAdditive") {          // the colour (times a) is added over the sprite, which keeps its own pixels
        P(L)->SetRenderOverride(n, 18, r * a, g * a, b * a);
    } else if (mode == "colorize") {
        P(L)->SetRenderOverride(n, 18, 0, 0, 0);
        P(L)->SetRenderOverride(n, 1, r, g, b);
        P(L)->SetRenderOverride(n, 10, 3, a, 0);
    } else {
        P(L)->SetRenderOverride(n, 18, 0, 0, 0);
        P(L)->SetRenderOverride(n, 1, 1, 1, 1);
        P(L)->SetRenderOverride(n, 10, 3, 1, 0);
    }
    return 0;
}
int l_resetObjectColor(lua_State* L) {
    const std::string n = S(L, 1);
    auto it = g_savedObjectColors.find(n);
    if (it == g_savedObjectColors.end()) return 0;
    const SavedObjectColor s = it->second;
    g_savedObjectColors.erase(it);
    if (s.had) P(L)->SetRenderOverride(n, 1, s.r, s.g, s.b); else P(L)->SetRenderOverride(n, 1, 1, 1, 1);   // no colour of its own: its picture as it is
    P(L)->SetRenderOverride(n, 10, 3, s.a, 0);
    P(L)->SetRenderOverride(n, 7, s.blend ? (float)s.blendV : 0.0f, 0, 0);
    P(L)->SetRenderOverride(n, 18, 0, 0, 0);
    return 0;
}
void ResetSavedObjectColors(lua_State* L) {
    for (const auto& kv : g_savedObjectColors) {
        const SavedObjectColor& s = kv.second;
        if (s.had) P(L)->SetRenderOverride(kv.first, 1, s.r, s.g, s.b); else P(L)->SetRenderOverride(kv.first, 1, 1, 1, 1);
        P(L)->SetRenderOverride(kv.first, 10, 3, s.a, 0);
        P(L)->SetRenderOverride(kv.first, 7, s.blend ? (float)s.blendV : 0.0f, 0, 0);
        P(L)->SetRenderOverride(kv.first, 18, 0, 0, 0);
    }
    g_savedObjectColors.clear();
}
int l_useAdditiveBlendingForObject(lua_State* L) {   // 0x55854: the object is drawn with additive blending (or normally again)
    if (P(L)->HasObject(S(L, 1))) P(L)->SetRenderOverride(S(L, 1), 7, lua_toboolean(L, 2) ? 1.0f : 0.0f, 0, 0);
    return 0;
}
int l_doesFileExist(lua_State* L) {   // 0x665d4: a file of the game's data, or of the saved files
    std::vector<uint8_t> bytes;
    std::string path = S(L, 1);
    bool found = ab::ReadLuaFile(path, bytes);
    if (!found) { std::string alt = P(L)->ResolveDataFile(path); found = alt != path && ab::ReadLuaFile(alt, bytes); }
    lua_pushboolean(L, found && !bytes.empty());
    return 1;
}
int l_hasBody(lua_State* L) { lua_pushboolean(L, P(L)->HasObject(S(L, 1))); return 1; }   // 0x558fc: the object has a physics body
int l_getSystemTimeStamp(lua_State* L) {   // 0x5181e: milliseconds since the machine started (the exe asks sysctl kern.boottime)
    using namespace std::chrono;
    lua_pushnumber(L, (double)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
    return 1;
}
int l_setPhysicsIterations(lua_State* L) {   // 0x51a78: the velocity and position iterations of every step (the same as tuning["solver.velocityIterations"] / ["solver.positionIterations"])
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
    lua_getfield(L, -1, "tuning");
    if (lua_istable(L, -1)) {
        lua_pushnumber(L, N(L, 1)); lua_setfield(L, -2, "solver.velocityIterations");
        lua_pushnumber(L, N(L, 2)); lua_setfield(L, -2, "solver.positionIterations");
    }
    lua_pop(L, 2);
    return 0;
}
int l_setPhysicsEnabledNative(lua_State* L) { P(L)->SetPhysicsEnabled(B(L, 1)); return 0; }   // 0x558ec
int l_setFilterGroup(lua_State* L) { P(L)->SetObjectParameter(S(L, 1), 36, N(L, 2)); return 0; }   // 0x51a30 (the object's +0xf4, the group of every fixture)
int l_setFriction(lua_State* L) { P(L)->SetObjectFriction(S(L, 1), N(L, 2)); return 0; }
int l_resizeBox(lua_State* L) { P(L)->ResizeObjectBox(S(L, 1), N(L, 2), N(L, 3)); return 0; }
// resizePolygon(name, points): the points are {x1, y1, x2, y2 ...} or {{x1, y1}, {x2, y2} ...}
int l_resizePolygon(lua_State* L) {
    std::vector<float> xy;
    if (lua_istable(L, 2)) {
        const int n = (int)lua_objlen(L, 2);
        for (int i = 1; i <= n; i++) {
            lua_rawgeti(L, 2, i);
            if (lua_istable(L, -1)) {
                lua_rawgeti(L, -1, 1); lua_rawgeti(L, -2, 2);
                xy.push_back((float)lua_tonumber(L, -2)); xy.push_back((float)lua_tonumber(L, -1));
                lua_pop(L, 2);
            } else xy.push_back((float)lua_tonumber(L, -1));
            lua_pop(L, 1);
        }
    }
    P(L)->ResizeObjectPolygon(S(L, 1), xy);
    return 0;
}
int l_resizeCircle(lua_State* L) { P(L)->ResizeObjectCircle(S(L, 1), N(L, 2)); return 0; }
int l_setVisible(lua_State* L) { P(L)->SetObjectAlpha(S(L, 1), lua_toboolean(L, 2) ? 1.0f : 0.0f); return 0; }
// isVisible(name): Friends 2.0.0 asks whether an object is drawn (setVisible keeps it as the object's alpha); an object without one is visible
int l_isVisible(lua_State* L) { float a = P(L)->ObjectAlpha(S(L, 1)); lua_pushboolean(L, a != 0.0f); return 1; }
int l_setObjectDensity(lua_State* L) { P(L)->SetObjectDensity(S(L, 1), N(L, 2)); return 0; }
int r_keepLastFrame(lua_State* L) { P(L)->ResKeepLastFrame(lua_toboolean(L, 1) != 0); return 0; }
int r_spawnFGLayerParticles(lua_State* L) { P(L)->SpawnFGLayerParticles((int)lua_tonumber(L, 1)); return 0; }
int r_captureSprite(lua_State* L) { P(L)->ResCaptureSprite(S(L, 1)); return 0; }
int p_setSoftLimit(lua_State* L) { P(L)->SetParticleSoftLimit(N(L, 1), N(L, 2)); return 0; }
int p_setHardLimit(lua_State* L) { P(L)->SetParticleHardLimit(N(L, 1)); return 0; }

struct Entry { const char* name; lua_CFunction fn; };

// table == 0 registers into the script environment, otherwise into the table at that stack index.
void Register(lua_State* L, Platform* p, int table, const Entry* entries, size_t count) {
    bool pushedEnv = (table == 0);
    if (pushedEnv) { PushEnv(L); table = lua_gettop(L); }
    for (size_t i = 0; i < count; i++) {
        lua_pushlightuserdata(L, p);
        lua_pushcclosure(L, entries[i].fn, 1);
        lua_setfield(L, table, entries[i].name);
    }
    if (pushedEnv) lua_pop(L, 1);
}

// The Rio level editor files every block under `group` / `index` (blockTable.groups names the ten groups, with their keys).
// The shipped definition files carry neither for most blocks (the list a block was defined in is all that is left), so the editor's
// palette is built from the list: a block belongs to the group named like its list, at its position in it. Only the editor reads
// the two fields.
void FileInEditorPalette(lua_State* L, int key, int entry, int position) {
    static const char* const groups[] = {"staticBlocks", "staticFragile", "glassBlocks", "woodBlocks", "stoneBlocks",
                                         "miscBlocks", "birds", "levelGoals", "decorationBlocks", "scoreObjects"};
    if (lua_type(L, key) != LUA_TSTRING) return;
    std::string list = lua_tostring(L, key);
    lua_getfield(L, entry, "group");
    std::string own = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
    lua_pop(L, 1);
    auto known = [&](const std::string& name) { for (const char* g : groups) if (name == g) return true; return false; };
    if (own.empty() || (!known(own) && known(list))) {
        lua_pushstring(L, list.c_str());
        lua_setfield(L, entry, "group");
    }
    lua_pushnumber(L, position);
    lua_setfield(L, entry, "index");
}

}  // namespace

void RegisterApi(lua_State* L, Platform* p) {
    static const Entry globals[] = {
        {"requestExit", l_requestExit}, {"print", l_print}, {"printWarning", l_printWarning}, {"compile", l_compile}, {"printGlobals", l_printGlobals},
        {"setBGColor", l_setBGColor}, {"captureMouse", l_captureMouse}, {"isMouseCaptured", l_isMouseCaptured},
        {"setFullScreenMode", l_setFullScreenMode}, {"isInFullScreenMode", l_isInFullScreenMode},
        {"setResolution", l_setResolution},
        {"setIsMultitouchMouseWheelSimulationEnabled", l_setIsMultitouchMouseWheelSimulationEnabled},
        {"doesMouseClickSetsTouchCount", l_doesMouseClickSetsTouchCount},
        {"setEditing", l_setEditing}, {"setGameOn", l_setGameOn},
        {"abNativeLoadLuaTable", l_nativeLoadLuaTable}, {"abNativeLoadLuaScript", l_nativeLoadLuaScript}, {"abListFolder", l_abListFolder}, {"abReadJson", l_abReadJson},   // native.loadLuaTable / loadLuaScript (Friends 2.0.0), put in place by script_host.cpp
        {"requireFile", l_requireFile}, {"loadLuaFileToObject", l_loadLuaFileToObject}, {"loadLuaFile", l_loadLuaFileToObject},   // 2.0.0: the same without an object
        {"loadLevel", l_loadLevel}, {"loadLevelEditor", l_loadLevelEditor}, {"saveLevel", l_saveLevel}, {"saveLevelForReload", l_saveLevelForReload}, {"saveLuaFile", l_saveLuaFile}, {"checkForPersistentFile", l_checkForPersistentFile}, {"loadPersistentFileWrapper", l_loadPersistentFileWrapper},
        {"initializePainter", l_initializePainter}, {"clearCanvas", l_clearCanvas}, {"paintToCanvas", l_paintToCanvas}, {"drawCanvasWithMask", l_drawCanvasWithMask},
        {"getDominantCanvasColors", l_getDominantCanvasColors}, {"createSpriteFromCanvas", l_createSpriteFromCanvas}, {"loadCanvasSprite", l_loadCanvasSprite}, {"loadPiggyBank", l_loadPiggyBank}, {"createSilhouette", l_createSilhouette}, {"addOutline", l_addOutline}, {"createPolygonSprite", l_createPolygonSprite}, {"createShapeWithHoles", l_createShapeWithHoles}, {"registerHoles", l_registerHoles}, {"predictCollision", l_predictCollision}, {"applySensorForces", l_applySensorForces}, {"getObjectVertices", l_getObjectVertices}, {"decomposePolygon", l_decomposePolygon}, {"objectAndTrackOverlap", l_objectAndTrackOverlap}, {"drawPolygon", l_drawPolygon}, {"shareScreenShot", l_shareScreenShot},
        {"getRadius", l_getRadius}, {"useAsBackgroundMask", l_useAsBackgroundMask}, {"setGravityEnabled", l_setGravityEnabled}, {"isGravityEnabled", l_isGravityEnabled}, {"getJointList", l_getJointList}, {"toNewTimeFormat", l_toNewTimeFormat}, {"native_sumLuaIntegerTableToString", l_sumLuaIntegerTableToString}, {"native_getUnlockRequestChecksum", l_getUnlockRequestChecksum}, {"captureScreen", l_captureScreen}, {"setMousePosition", l_setMousePosition}, {"removeTemporaryLevel", l_removeTemporaryLevel}, {"createTextInputField", l_createTextInputField}, {"removeTextInputField", l_removeTextInputField}, {"activateTextInputField", l_activateTextInputField}, {"deactivateTextInputField", l_deactivateTextInputField}, {"setThemeTintColour", l_setThemeTintColour}, {"setThemeRectColour", l_setThemeRectColour}, {"setThemeLayerTintColour", l_setThemeLayerTintColour},
        {"getSimulationTrajectoryPoints", l_getSimulationTrajectoryPoints}, {"ClearSimulationTrajectory", l_ClearSimulationTrajectory}, {"drawSimulationTrajectory", l_drawSimulationTrajectory}, {"setAdditionalBirdGravity", l_setAdditionalBirdGravity}, {"setThemeForegroundOffsetY", l_setThemeForegroundOffsetY}, {"setObjectGravity", l_setObjectGravity}, {"setObjectGravityScale", l_setObjectGravityScale}, {"resetObjectGravity", l_resetObjectGravity}, {"getObjectGravity", l_getObjectGravity}, {"setupCompoObject", l_setupCompoObject},
        {"createDirectory", l_createDirectory}, {"checkDirectory", l_checkDirectory}, {"checkForLuaFile", l_checkForLuaFile},
        {"createBox", l_createBox}, {"createCircle", l_createCircle}, {"createPolygon", l_createPolygon}, {"createLineShape", l_createLineShape},
        {"clearVertices", l_clearVertices}, {"addVertex", l_addVertex},
        {"getVelocity", l_getVelocity}, {"createCompoundBodyFromTable", l_createCompoundBodyFromTable}, {"getLinearVelocity", l_getLinearVelocity}, {"getRayCastedObjects", l_getRayCastedObjects}, {"getBGColor", l_getBGColor}, {"hasMovingObjects", l_hasMovingObjects},
        {"hasMovingObjectsZeroTolerance", l_hasMovingObjectsZeroTolerance}, {"getLocalPoint", l_getLocalPoint},
        {"setCollisionEnabled", l_setCollisionEnabled},
        {"setObjectAlpha", l_setObjectAlpha}, {"getObjectAlpha", l_getObjectAlpha}, {"setObjectZOrder", l_setObjectZOrder}, {"getObjectZOrder", l_getObjectZOrder},
        {"bringObjectToFront", l_bringObjectToFront}, {"sendObjectToBack", l_sendObjectToBack}, {"getObjectDrawOrder", l_getObjectDrawOrder},
        {"getRenderZ", l_getRenderZ}, {"setColliderType", l_setColliderType}, {"getColliderType", l_getColliderType}, {"setColliderRule", l_setColliderRule}, {"getColliderRule", l_getColliderRule},
        {"setPolygonRadius", l_setPolygonRadius}, {"getPolygonRadius", l_getPolygonRadius}, {"removeJointsFromObject", l_removeJointsFromObject},
        {"getIntersectingObjects", l_getIntersectingObjects},
        {"setParticleSystemLimits", l_nothing}, {"clearParticleCache", l_clearParticleCache}, {"getGroundColor", l_getGroundColor}, {"setGroundColor", l_setGroundColor},
        {"updateBackgroundAndForegroundScrollingNative", l_updateBackgroundAndForegroundScrollingNative}, {"rotateThemeSprites", l_rotateThemeSprites},
        {"setThemeSprite", l_setThemeSprite}, {"drawMenuParticlesNative", l_drawParticlesNative}, {"updateMenuParticlesNative", l_retailNoop},
        {"createJoint", l_createJoint}, {"createJoints", l_createJoints}, {"setJointParameters", l_setJointParameters},
        {"checkJointLimits", l_checkJointLimits}, {"destroyJoint", l_destroyJoint},
        {"removeObject", l_removeObject}, {"savePersistentLuaFile", l_savePersistentLuaFile}, {"applyImpulse", l_applyImpulse}, {"applyForce", l_applyForce}, {"applyForceNative", l_applyForce}, {"setObjectDecoration", l_setObjectDecoration}, {"setNormalTrailSprite", l_setNormalTrailSprite}, {"setSpecialTrailSprite", l_setSpecialTrailSprite}, {"setSpriteRotation", l_setSpriteRotation}, {"setPivotOffset", l_setPivotOffset}, {"setTextureScale", l_setTextureScale}, {"setRecordVelocity", l_setRecordVelocity},
        {"setPosition", l_setPosition}, {"setObjectWritesMoveBodies", l_setObjectWritesMoveBodies}, {"setObjectWritesMoveBody", l_setObjectWritesMoveBody}, {"setStatic", l_setStatic}, {"setRotation", l_setRotation}, {"setVelocity", l_setVelocity},
        {"setAngularVelocity", l_setAngularVelocity}, {"setLinearDamping", l_setLinearDamping}, {"clearShapesArray", l_clearShapesArray}, {"addBoxToCompoundList", l_addBoxToCompoundList}, {"addPolygonToCompoundList", l_addPolygonToCompoundList}, {"addLineToCompoundList", l_addLineToCompoundList}, {"addCircleToCompoundList", l_addCircleToCompoundList}, {"setCompoundShapeLinearDamping", l_setCompoundShapeLinearDamping}, {"setCompoundShapeParameter", l_setCompoundShapeParameter}, {"createCompoundObject", l_createCompoundObject}, {"finalizeCompoundObject", l_finalizeCompoundObject}, {"enableAimingAid", l_enableAimingAid}, {"setAimingAidSprite", l_setAimingAidSprite}, {"clearAimingAid", l_clearAimingAid}, {"populateAimingAid", l_populateAimingAid}, {"updateBirdTrajectoryTable", l_updateBirdTrajectoryTable}, {"simulateAimingAid", l_simulateAimingAid}, {"spriteExists", l_spriteExists}, {"installSeasons6Natives", l_installSeasons6Natives}, {"drawWorldParticlesWithId", l_drawWorldParticlesWithId}, {"drawScreenParticlesWithId", l_drawScreenParticlesWithId}, {"setSensorGravityMask", l_setSensorGravityMask}, {"setRevertGravity", l_setRevertGravity}, {"setRevertGravityWithMultiplier", l_setRevertGravityWithMultiplier}, {"setObjectGravityCategory", l_setObjectGravityCategory},
        {"setSensorMinimumAndMaximumForces", l_setSensorMinimumAndMaximumForces}, {"setGravityForceMultiplier", l_setGravityForceMultiplier},
        {"getGravityForceMultiplier", l_getGravityForceMultiplier}, {"setAngularDamping", l_setAngularDamping},
        {"setFixedRotation", l_setFixedRotation}, {"setActive", l_setActive}, {"multiplyVelocity", l_multiplyVelocity}, {"setAsSensor", l_setAsSensor}, {"setSensor", l_setAsSensor}, {"setFilterMask", l_setFilterMask}, {"setFilterCategory", l_setFilterCategory},
        {"getAngularVelocity", l_getAngularVelocity}, {"setSleeping", l_setSleeping},
        {"getAngle", l_getAngle}, {"getWorldPoint", l_getWorldPoint}, {"setObjectParameter", l_setObjectParameter}, {"setBodyType", l_setBodyType}, {"getBodyType", l_getBodyType}, {"setScale", l_setScale}, {"setRenderScale", l_setRenderScale}, {"getRenderScale", l_getRenderScale}, {"getScale", l_getScale}, {"scaleObject", l_scaleObject}, {"setSpeedCap", l_setSpeedCap}, {"getSpeedCap", l_getSpeedCap}, {"clearSpeedCap", l_clearSpeedCap}, {"getTouchingObjects", l_getTouchingObjects}, {"rayCast", l_rayCast}, {"fileExists", l_fileExists},
        {"setPhysicsSimulationScale", l_setPhysicsSimulationScale}, {"setPhysicsEnabled", l_setPhysicsEnabled}, {"setThemeOffsetY", l_setThemeOffsetY}, {"setStartingCameraValue", l_setStartingCameraValue},
        {"isPhysicsEnabled", l_isPhysicsEnabled}, {"setLevelLimits", l_setLevelLimits},
        {"setTopLeft", l_setTopLeft}, {"getCamera", l_getCamera}, {"getThemeLayers", l_getThemeLayers}, {"getAimingAidPoints", l_getAimingAidPoints}, {"getBackgroundSprites", l_getBackgroundSprites}, {"getForegroundSprites", l_getForegroundSprites}, {"setBackgroundSprite", l_setBackgroundSprite}, {"setForegroundSprite", l_setForegroundSprite}, {"clearSpriteChanges", l_clearSpriteChanges}, {"getTrailSprites", l_getTrailSprites}, {"setTrailSprite", l_setTrailSprite}, {"setThemeLayer", l_setThemeLayer}, {"setWorldScale", l_setWorldScale}, {"setMaxWorldScale", l_setMaxWorldScale}, {"resetMouseWheelScale", l_resetMouseWheelScale},
        {"setMaxTranslation", l_setMaxTranslation},
        {"setRenderState", l_setRenderState}, {"drawRect", l_drawRect}, {"drawLine2D", l_drawLine2D},
        {"drawTexturedRect", l_nothing}, {"drawSome", l_nothing},
        {"drawGameNative", l_drawGameNative}, {"drawBackgroundNative", l_drawBackgroundNative},
        {"drawForegroundNative", l_drawForegroundNative}, {"drawParticlesFiltered", l_drawParticlesFiltered}, {"readDataFile", l_readDataFile}, {"listDataFolder", l_listDataFolder}, {"setObjectDensity", l_setObjectDensity}, {"setDensity", l_setObjectDensity}, {"setAngleRAD", l_setAngleRAD}, {"setAngleDEG", l_setAngleDEG}, {"setObjectColor", l_setObjectColor}, {"resetObjectColor", l_resetObjectColor}, {"useAdditiveBlendingForObject", l_useAdditiveBlendingForObject}, {"doesFileExist", l_doesFileExist}, {"hasBody", l_hasBody}, {"getSystemTimeStamp", l_getSystemTimeStamp}, {"setPhysicsIterations", l_setPhysicsIterations}, {"setPhysicsEnabledNative", l_setPhysicsEnabledNative}, {"setFilterGroup", l_setFilterGroup}, {"setFriction", l_setFriction}, {"resizeCircle", l_resizeCircle}, {"resizeBox", l_resizeBox}, {"resizePolygon", l_resizePolygon}, {"setVisible", l_setVisible}, {"isVisible", l_isVisible}, {"inheritTeleportation", l_retailNoop}, {"setRestitution", l_setRestitution}, {"handleJointLimits", l_handleJointLimits}, {"getFullScreenWidth", l_getFullScreenWidth}, {"getFullScreenHeight", l_getFullScreenHeight}, {"performBitwiseOr", l_performBitwiseOr}, {"setWaterForceMultiplier", l_setWaterForceMultiplier}, {"getWaterForceMultiplier", l_getWaterForceMultiplier}, {"setBirdWaterDrag", l_setBirdWaterDrag}, {"setObjectWaterDrag", l_setObjectWaterDrag}, {"fileExistsInAppData", l_fileExistsInAppData}, {"loadTextFileToString", l_loadTextFileToString}, {"isGameOverlayActive", l_isGameOverlayActive}, {"clearScreen", l_retailNoop}, {"isEditing", l_isEditing}, {"setRollingSound", l_retailNoop}, {"setRovioShelfAllowed", l_retailNoop}, {"setChannelCountLimit", l_retailNoop}, {"setOffsetedViewport", l_setOffsetedViewport}, {"refreshCurrentLocale", l_retailNoop}, {"recoverRenderObjects", l_retailNoop}, {"drawParticlesNative", l_drawParticlesNative}, {"drawMenuParticlesInAdvance", l_drawMenuParticlesInAdvance},
        {"setSprite", l_setSprite}, {"setMaterial", l_setMaterial}, {"setTexture", l_setTexture}, {"httpGet", l_httpGet}, {"httpGetAsync", l_httpGetAsync}, {"httpPoll", l_httpPoll}, {"listTuning", l_listTuning}, {"getTuning", l_getTuning}, {"isNetworkConnected", l_isNetworkConnected}, {"playLevelText", l_playLevelText}, {"setTheme", l_setTheme},
        {"clipText", l_clipText},
        {"startNewTrajectory", l_startNewTrajectory}, {"addToTrajectory", l_addToTrajectory},
        {"addPuffToTrajectory", l_addPuffToTrajectory}, {"setCustomTrajectorySprites", l_setCustomTrajectorySprites},
        // platform services
        {"openRegistrationDialog", l_nothing}, {"registerKey", l_nothing}, {"getDeviceID", l_getDeviceID}, {"getHardwareModel", l_getHardwareModel}, {"verifyDeviceID", l_verifyDeviceID}, {"areDeviceIDsEqual", l_areDeviceIDsEqual},
        {"requestLatestVersionNumber", l_nothing}, {"checkForUpdates", l_nothing}, {"callVersionUpdater", l_nothing},
        {"goToTaskSwitcherLua", l_nothing}, {"activateCrystalUI", l_nothing}, {"activateCrystalUIAtProfile", l_nothing},
        {"deactivateCrystalUI", l_nothing}, {"showCrystalSplash", l_nothing}, {"isCrystalSplashShowing", l_false},
        {"isCrystalUIShowing", l_false}, {"userEnabledCrystal", l_false}, {"avoidCrystalBackgroundActivity", l_nothing},
        {"initGameCenter", l_nothing}, {"getLeaderboardScoresForPlayers", l_nothing},
        {"getLeaderboardScoresForRange", l_nothing}, {"showLeaderboards", l_nothing}, {"showAchievements", l_nothing},
        {"postHighscore", l_nothing}, {"unlockAchievement", l_nothing},
        {"logFlurryEvent", l_nothing}, {"logFlurryEventWithParam", l_nothing}, {"logFlurryEventWithParams", l_nothing},
        {"playVideo", l_playVideo}, {"stopVideo", l_stopVideo}, {"isVideoPlaying", l_isVideoPlaying},
        // Angry Birds Seasons additions (not implemented yet)
        {"clearParticlesNative", l_clearParticlesNative}, {"loadLevelFile", l_nothing}, {"getLoadStatus", l_getLoadStatus},
        {"createThemeSprite", l_createThemeSprite}, {"createThemeAnimation", l_createThemeAnimation},
        {"modifyThemeSprite", l_modifyThemeSprite},
        {"removeThemeSprite", l_removeThemeSprite},
        {"updateThemeSprite", l_updateThemeSprite},
        {"drawLayer", l_nothing},
        {"drawRectLines", l_drawRectLines}, {"drawRoundRect", l_drawRoundRect}, {"drawBoxNative", l_drawBoxNative}, {"getCurrentTime", l_getCurrentTime}, {"rewind", l_rewind}, {"getRewindDepth", l_getRewindDepth}, {"getRewindState", l_getRewindState}, {"setRewindLimit", l_setRewindLimit},
        {"getTimeDifference", l_getTimeDifference}, {"setAlpha", l_setAlpha}, {"setDrawZRange", l_setDrawZRange}, {"setBlendMode", l_setBlendMode}, {"setShader", l_setShader}, {"setTintChannel", l_setTintChannel}, {"setVisualRotation", l_setVisualRotation}, {"setOffset", l_setOffset}, {"getOffset", l_getOffset}, {"setLayoutScale", l_setLayoutScale}, {"setMirror", l_setMirror}, {"createShader", l_createShader}, {"setShaderParam", l_setShaderParam}, {"getShaderError", l_getShaderError}, {"listShaders", l_listShaders}, {"resetRenderOverrides", l_resetRenderOverrides}, {"setTint", l_setTint}, {"getTint", l_getTint}, {"resetTint", l_resetTint}, {"setSkew", l_setSkew}, {"setBend", l_setBend}, {"setRenderZ", l_setRenderZ}, {"setBlur", l_setBlur}, {"setPixelate", l_setPixelate}, {"resetBlur", l_resetBlur}, {"resetPixelate", l_resetPixelate}, {"drawUITextNative", l_drawUITextNative},
        {"getTImeDifferenceInSeconds", l_getTimeDifferenceInSeconds}, {"getTimeDifferenceInSeconds", l_getTimeDifferenceInSeconds}, {"checkRegistrationResult", l_false}, {"getClipboardText", l_emptyString},
        {"canOpenProgram", l_false}, {"openProgram", l_nothing}, {"hasLocationCapability", l_false}, {"drawLevelParticlesNative", l_drawLevelParticlesNative},
        {"loadDATFileToTable", l_loadDATFileToTable}, {"getGameTimerMillis", l_getGameTimerMillis}, {"loadParticleFile", l_loadParticleFile}, {"setDeltaTimeMultiplier", l_setDeltaTimeMultiplier}, {"getDeltaTimeMultiplier", l_getDeltaTimeMultiplier}, {"setWorldGravity", l_setWorldGravity}, {"getWorldGravity", l_getWorldGravity},
        {"getOSName", l_osName}, {"getOSVersion", l_osVersion}, {"getModel", l_deviceModel},
        {"getManufacturer", l_deviceManufacturer}, {"getCurrentLocale", l_currentLocale},
        {"initLocales", l_nothing}, {"setRetinaResolution", l_nothing},
        // Angry Birds Rio: ads, analytics and the NFC eagle are not there on the PC
        {"flushMedioEvents", l_nothing}, {"logMedioAnonymousIDtoFlurry", l_nothing}, {"logMedioEvent", l_nothing},
        {"hideBannerAd", l_nothing}, {"showBannerAd", l_nothing}, {"requestBannerAd", l_nothing},
        {"requestInterstitialAd", l_nothing}, {"isInterstitialAdReady", l_false}, {"checkMainMenuAd", l_nothing}, {"isExpandableAdReady", l_false}, {"isVideoAdReady", l_false}, {"isRewardedAdReady", l_false}, {"isAdReady", l_false}, {"isBannerAdVisible", l_false}, {"isExpandableAdVisible", l_false}, {"isInterstitialAdVisible", l_false}, {"isVideoAdLoaded", l_false}, {"isExpandableAdLoaded", l_false}, {"isAdVisible", l_false}, {"isAdShowing", l_false}, {"isAdLoaded", l_false}, {"hideExpandableAd", l_nothing}, {"hideInterstitialAd", l_nothing}, {"requestRewardedAd", l_nothing}, {"showRewardedAd", l_nothing}, {"hideVideoAd", l_nothing}, {"isInterstitialReady", l_false}, {"isInterstitialAdLoaded", l_false}, {"isBannerAdReady", l_false}, {"requestAndShowInterstitialAd", l_nothing}, {"showInterstitialAd", l_nothing},
        {"toggleNFC", l_nothing}, {"enableSmoothZooming", l_nothing}, {"setGameParameters", l_nothing},
        {"throwException", l_throwException}, {"setNotificationCallback", l_nothing}, {"requestAd", l_nothing}, {"showAd", l_nothing}, {"hideAd", l_nothing},
        {"requestExpandableAd", l_nothing}, {"showExpandableAd", l_nothing}, {"stopAds", l_nothing},
        {"clearParticles", l_clearParticlesNative},
        {"iapBuyItem", l_nothing},
        {"iapGetItemAt", l_nothing},
        {"iapGetItemCount", l_nothing},
        {"iapInitItemPurchase", l_nothing},
        {"iapInitTimeOut", l_nothing},
        {"requestAd", l_nothing},
        {"showAdvertisement", l_nothing},
        {"hideAdvertisement", l_nothing},
        {"requestInterstitial", l_nothing},
        {"showInterstitial", l_nothing},
        {"requestVideoAd", l_nothing},
        {"requestAndShowVideo", l_nothing},
        {"showVideoAdvertisement", l_nothing},
        {"enableiAds", l_nothing},
        {"disableiAds", l_nothing},
        {"addNotificationAfter", l_nothing},
        {"removeNotification", l_nothing},
        {"isWebViewLoading", l_false},
        {"videoReady", l_false},
        {"iAdsSupported", l_false},
    };
    Register(L, p, 0, globals, sizeof(globals) / sizeof(globals[0]));
    RegisterSaveStates(L, p);
    // Seasons 4.x calls requireFile as `_G.requireFile(...)` (createStartUpAssets, loadFonts): the real global table gets it too
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env"); lua_getfield(L, -1, "requireFile"); lua_setfield(L, LUA_GLOBALSINDEX, "requireFile"); lua_pop(L, 1);

    static const Entry res[] = {
        {"setPath", r_setPath}, {"createSpriteSheet", r_createSpriteSheet}, {"abPeekSprite", r_abPeekSprite}, {"releaseSpriteSheet", r_releaseSpriteSheet},
        {"createCompoSpriteSet", r_createCompoSpriteSet}, {"releaseCompoSpriteSet", r_releaseCompoSpriteSet},
        {"createBitmapFont", r_createBitmapFont}, {"useFont", r_useFont},
        {"createTextGroupSet", r_createTextGroupSet}, {"addTextGroupSet", r_addTextGroupSet}, {"loadLocale", r_loadLocale}, {"useLocale", r_useLocale}, {"getLocales", r_getLocales}, {"getLocale", r_getLocale}, {"releaseFont", r_nothing3}, {"releaseAudio", r_nothing3},
        {"getString", r_getString}, {"drawSprite", r_drawSprite}, {"drawCompoSprite", r_drawCompoSprite}, {"drawTexturedLine2D", r_drawTexturedLine2D},
        {"drawString", r_drawString}, {"setClipRect", r_setClipRect}, {"getClipRect", r_getClipRect},
        {"getSpriteBounds", r_getSpriteBounds}, {"getSpritePivot", r_getSpritePivot}, {"getCompoSpriteData", r_getCompoSpriteData}, {"getCompoSpriteEntry", r_getCompoSpriteEntry}, {"setCompoSpriteEntry", r_setCompoSpriteEntry},
        {"getCompoSpriteBounds", r_getCompoSpriteBounds}, {"getSpritePixel", r_getSpritePixel}, {"getCompoSprites", r_getCompoSprites},
        {"getStringWidth", r_getStringWidth}, {"getFontHeight", r_getFontHeight}, {"createSystemFont", r_createSystemFont}, {"getAvailableSystemFonts", r_getAvailableSystemFonts}, {"getFontLeading", r_getFontLeading}, {"getFontTracking", r_getFontTracking},
        {"getFontMaxAscending", r_getFontMaxAscending}, {"getFontMaxDescending", r_getFontMaxDescending},
        {"createAudioOutput", r_createAudioOutput}, {"startAudioOutput", r_startAudioOutput},
        {"stopAudioOutput", r_stopAudioOutput}, {"createAudio", r_createAudio}, {"captureSprite", r_captureSprite}, {"keepLastFrame", r_keepLastFrame}, {"playAudio", r_playAudio},
        {"stopAudio", r_stopAudio}, {"stopAllAudio", r_stopAllAudio}, {"isAudioPlaying", r_isAudioPlaying},
        {"setTrackVolume", r_setTrackVolume}, {"getTrackVolume", r_getTrackVolume}, {"setAudioSpeed", r_setAudioSpeed}, {"getAudioSpeed", r_getAudioSpeed}, {"pauseAudio", r_pauseAudio}, {"resumeAudio", r_resumeAudio}, {"isAudioPaused", r_isAudioPaused}, {"setMasterVolume", r_setMasterVolume}, {"getMasterVolume", r_getMasterVolume}, {"setAudioClipVolume", r_setAudioClipVolume}, {"setAudioClipSpeed", r_setAudioClipSpeed}, {"setString", r_setString}, {"setAudioClipPitch", r_setAudioClipPitch}, {"setAudioClipTempo", r_setAudioClipTempo}, {"setAudioClipPan", r_setAudioClipPan}, {"resetAudioClipEffects", r_resetAudioClipEffects}, {"seekAudioClip", r_seekAudioClip}, {"getAudioClipTime", r_getAudioClipTime}, {"getAudioClipLength", r_getAudioClipLength}, {"openURL", r_openURL},
    };
    lua_newtable(L);
    Register(L, p, lua_gettop(L), res, sizeof(res) / sizeof(res[0]));
    lua_setglobal(L, "res");
    {   // native table of the Star Wars exe
        static const Entry themeSystem[] = {{"spawnFGLayerParticles", r_spawnFGLayerParticles}};
        lua_newtable(L);
        Register(L, p, lua_gettop(L), themeSystem, 1);
        lua_setglobal(L, "themeSystem");
    }

    static const Entry particles[] = {
        {"clear", p_clear}, {"addParticles", p_addParticles}, {"addLevelParticles", p_addLevelParticles}, {"setSoftLimit", p_setSoftLimit}, {"setHardLimit", p_setHardLimit},
        {"native_addParticlesWithMode", p_addParticlesWithMode}, {"addParticlesWithId", p_addParticlesWithId}, {"addParticlesWithScale", p_addParticlesWithScale}, {"addParticlesWithProperties", p_addParticlesWithProperties},
        {"clearMenuParticlesNative", p_clear}, {"clearGameParticlesNative", p_clear}, {"clearParticleCache", l_clearParticleCache},      // v3.1: Rio HD 2.0.0 calls these through _G.particles
    };
    lua_newtable(L);
    Register(L, p, lua_gettop(L), particles, sizeof(particles) / sizeof(particles[0]));
    lua_setglobal(L, "particles");
}

// Runs a data file in a fresh, empty environment table and registers that table as the script
// global `name` (the exe's load_lua_file, 0x40ae20: blocks.lua -> blockTable, particles.lua -> particleTable).
bool LoadTableFile(lua_State* L, const char* name, const std::string& path, std::string* error, bool append) {
    // append: the file runs in the table that already is the global `name` (Rio fills blockTable from many files)
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
    lua_getfield(L, -1, name);
    if (append && lua_istable(L, -1)) lua_remove(L, -2);
    else { lua_pop(L, 2); lua_newtable(L); }
    bool ok = false;
    // The exe decrypts the file (AES-256-CBC) before running it; a plain-text level is used as it is.
    std::vector<uint8_t> bytes;
    int loaded = 1;
    std::string loadError = "No such file or directory";
    ab::ReadLuaFile(path, bytes);
    if (bytes.empty() && path.size() > 14 && path.compare(path.size() - 14, 14, "/particles.lua") == 0) {
        // v3.0: Angry Birds 3.3.0 keeps one file per particle effect in scripts/particles/<name>.lua instead of one particles.lua; each file runs in a table of its
        // own and becomes particleTable.particles[<name>]
        const std::string dir = path.substr(0, path.size() - 4);
        std::vector<std::string> names = ab::ListFolder(dir);
        bool any = false;
        lua_newtable(L);                                    // particleTable.particles
        for (const std::string& n : names) {
            if (n.size() < 5 || n.compare(n.size() - 4, 4, ".lua") != 0) continue;
            std::vector<uint8_t> fb;
            ab::ReadLuaFile(dir + "/" + n, fb);
            if (fb.empty() || luaL_loadbuffer(L, (const char*)fb.data(), fb.size(), (dir + "/" + n).c_str()) != 0) { if (!fb.empty()) lua_pop(L, 1); continue; }
            lua_newtable(L);                                // the effect's own table
            lua_pushvalue(L, -1);
            lua_setfenv(L, -3);
            lua_insert(L, -2);                              // the function on top, the effect's table below it
            if (lua_pcall(L, 0, 0, 0) == 0) { lua_setfield(L, -2, n.substr(0, n.size() - 4).c_str()); any = true; }
            else lua_pop(L, 2);
        }
        if (any) {
            lua_setfield(L, -2, "particles");               // into the new table that is at -2
            lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
            lua_pushvalue(L, -2);
            lua_setfield(L, -2, name);
            lua_pop(L, 2);
            return true;
        }
        lua_pop(L, 1);
    }
    if (!bytes.empty()) {
        loaded = luaL_loadbuffer(L, (const char*)bytes.data(), bytes.size(), path.c_str());
        if (loaded != 0) { loadError = lua_tostring(L, -1); lua_pop(L, 1); }
    }
    if (loaded == 0) {
        // v3.1: the newer Seasons builds (PC, and 4.1.0 on the iPhone) run code in blocks.lua that reads gamelua and _G: the data table answers those two names
        // through a metatable (so they never show up when the game walks the table); 4.1.0's `this` is the table itself (its blocks/*.lua files are loaded into it)
        if (!lua_getmetatable(L, -2)) {
            luaL_loadstring(L, "local env, G = ...; return {__index = function(t, k) if k == 'gamelua' then return env.gamelua or env elseif k == '_G' then return G elseif k == 'this' then return t end end}");
            lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
            lua_pushvalue(L, LUA_GLOBALSINDEX);
            lua_call(L, 2, 1);
            lua_setmetatable(L, -3);
        } else lua_pop(L, 1);
        lua_pushvalue(L, -2);
        lua_setfenv(L, -2);
        if (lua_pcall(L, 0, 0, 0) == 0) ok = true;
    }
    if (!ok) {
        if (error) *error = path + ": " + (lua_isstring(L, -1) ? lua_tostring(L, -1) : "error");
        lua_pop(L, 2);
        return false;
    }
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
    lua_pushvalue(L, -2);
    lua_setfield(L, -2, name);
    lua_pop(L, 2);
    return true;
}

// Angry Birds Rio (1.4.x): the data comes in many files instead of blocks.lua (the exe's loadLevel, strings
// "Loading materials..." to "Loading particles...").
bool LoadRioTables(lua_State* L) {
    std::string base;
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
    lua_getfield(L, -1, "scriptPath");
    base = lua_isstring(L, -1) ? lua_tostring(L, -1) : "scripts";
    lua_pop(L, 2);
    std::string err;
    auto load = [&](const char* name, const char* file, bool append) {
        if (!LoadTableFile(L, name, base + file, &err, append)) {
            lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
            lua_pop(L, 1);
            std::fprintf(stderr, "loadLevel: %s\n", err.c_str());
            return false;
        }
        return true;
    };
    bool ok = true;
    // A new blockTable. Each file builds lists of definitions (pigs, birds, woodBlocks...); the exe files every
    // definition under blockTable.blocks[definition]. Plain numbers a file defines (monkeyIdleTimeIntervalMin...)
    // stay globals.
    PushEnv(L);
    lua_newtable(L);
    lua_newtable(L);
    lua_setfield(L, -2, "blocks");
    lua_setfield(L, -2, "blockTable");
    lua_pop(L, 1);
    const char* blockFiles[] = {"/pigs.lua", "/levelgoals.lua", "/scoreobjects.lua", "/birds.lua", "/blocks_hazard.lua",
                                "/blocks_wood.lua", "/blocks_stone.lua", "/blocks_glass.lua", "/blocks_misc.lua",
                                "/blocks_static.lua", "/blocks_staticfragile.lua", "/blocks_decorations.lua"};
    // v3.1: Rio HD 2.0.0 has more block files (blocks_misc2.lua, blocks_misc3.lua, blocks_rocks.lua, blocks_pyrotechnics.lua ...): every other blocks_*.lua of the folder is read too
    std::vector<std::string> files(std::begin(blockFiles), std::end(blockFiles));
    for (const std::string& n : ab::ListFolder(base)) {
        if (n.size() > 11 && n.compare(0, 7, "blocks_") == 0 && n.compare(n.size() - 4, 4, ".lua") == 0 && std::find(files.begin(), files.end(), "/" + n) == files.end()) files.push_back("/" + n);
    }
    for (const std::string& fs : files) {
        const char* f = fs.c_str();
        std::vector<uint8_t> bytes;
        ab::ReadLuaFile(base + f, bytes);
        if (bytes.empty() || luaL_loadbuffer(L, (const char*)bytes.data(), bytes.size(), f) != 0) {
            std::fprintf(stderr, "loadLevel: cannot load %s%s\n", f, bytes.empty() ? "" : (std::string(": ") + lua_tostring(L, -1)).c_str());
            if (!bytes.empty()) lua_pop(L, 1);
            ok = false;
            continue;
        }
        lua_newtable(L);                                // the file's own globals: [chunk, T]
        lua_newtable(L);
        PushEnv(L);
        lua_setfield(L, -2, "__index");
        lua_setmetatable(L, -2);
        lua_pushvalue(L, -1);
        lua_setfenv(L, -3);
        lua_pushvalue(L, -2);
        if (lua_pcall(L, 0, 0, 0) != 0) {
            std::fprintf(stderr, "loadLevel: %s: %s\n", f, lua_tostring(L, -1));
            lua_pop(L, 3);
            ok = false;
            continue;
        }
        lua_remove(L, -2);                              // [T]
        PushEnv(L);
        lua_insert(L, -2);                              // [env, T]
        lua_getfield(L, -2, "blockTable");
        lua_getfield(L, -1, "blocks");                  // [env, T, blockTable, blocks]
        lua_pushnil(L);
        while (lua_next(L, -4)) {                       // T's key, value
            if (lua_isnumber(L, -1) && lua_type(L, -2) == LUA_TSTRING) {
                lua_pushvalue(L, -2);
                lua_pushvalue(L, -2);
                lua_settable(L, -8);                    // env[key] = number
            } else if (lua_istable(L, -1)) {
                int n = (int)lua_objlen(L, -1);
                for (int i = 1; i <= n; i++) {
                    lua_rawgeti(L, -1, i);
                    lua_getfield(L, -1, "definition");
                    if (lua_isstring(L, -1)) {
                        FileInEditorPalette(L, lua_gettop(L) - 3, lua_gettop(L) - 1, i);
                        lua_pushvalue(L, -1);
                        lua_pushvalue(L, -3);
                        lua_settable(L, -7);            // blocks[definition] = entry
                    }
                    lua_pop(L, 2);
                }
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 4);
    }
    // the exe adds the ground itself: an immovable box
    PushEnv(L);
    lua_getfield(L, -1, "blockTable");
    lua_getfield(L, -1, "blocks");
    lua_newtable(L);
    lua_pushstring(L, "Ground"); lua_setfield(L, -2, "definition");
    lua_pushstring(L, "box"); lua_setfield(L, -2, "type");
    lua_pushstring(L, ""); lua_setfield(L, -2, "sprite");
    lua_pushstring(L, ""); lua_setfield(L, -2, "texture");
    lua_pushstring(L, "immovable"); lua_setfield(L, -2, "material");
    lua_setfield(L, -2, "Ground");
    lua_pop(L, 3);
    // materials, damage factors, themes and groups each fill a table of their own, which the scripts read
    // as blockTable.materials, blockTable.damageFactors, blockTable.themes and blockTable.groups
    struct Nested { const char* name; const char* file; };
    const Nested nested[] = {{"materials", "/materials.lua"}, {"damageFactors", "/damagefactors.lua"},
                             {"themes", "/themes.lua"}, {"groups", "/groups.lua"}};
    for (const Nested& n : nested) {
        ok = load(n.name, n.file, false) && ok;
        lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
        lua_getfield(L, -1, "blockTable");
        lua_getfield(L, -2, n.name);
        if (lua_istable(L, -2)) lua_setfield(L, -2, n.name); else lua_pop(L, 1);
        lua_pop(L, 2);
    }
    ok = load("particleTable", "/particles.lua", false) && ok;
    return ok;
}

// v2.2.3: objects.world[name].z_order = z, when the scripts still know the object
void SyncWorldZ(lua_State* L, const std::string& name, float z) {
    if (!PushObjectsTable(L, "world")) return;
    lua_getfield(L, -1, name.c_str());
    if (lua_istable(L, -1)) { lua_pushnumber(L, z); lua_setfield(L, -2, "z_order"); }
    lua_pop(L, 2);
}


// engine.on(event, fn) handlers (see engine_table in script_host.cpp). `engine.hookCount` is the number of handlers registered, so an unused hook is one lookup.
void EmitHook(lua_State* L, const char* event, const char* s1, const char* s2, int numbers, double a, double b) {
    const int top = lua_gettop(L);
    lua_getfield(L, LUA_REGISTRYINDEX, "ab.env");
    lua_getfield(L, -1, "engine");
    if (lua_istable(L, -1)) {
        lua_getfield(L, -1, "hookCount");
        const bool any = lua_tonumber(L, -1) > 0;
        lua_pop(L, 1);
        if (any) {
            lua_getfield(L, -1, "emit");
            if (lua_isfunction(L, -1)) {
                int n = 1;
                lua_pushstring(L, event);
                if (s1) { lua_pushstring(L, s1); n++; }
                if (s2) { lua_pushstring(L, s2); n++; }
                if (numbers > 0) { lua_pushnumber(L, a); n++; }
                if (numbers > 1) { lua_pushnumber(L, b); n++; }
                if (lua_pcall(L, n, 0, 0) != 0) { std::fprintf(stderr, "engine hook %s: %s\n", event, lua_tostring(L, -1)); lua_pop(L, 1); }
            }
        }
    }
    lua_settop(L, top);
}

void InstallX87Trig(lua_State* L) { InstallX87TrigImpl(L); }
}  // namespace ab
