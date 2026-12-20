// angrybirds: the game in a window. SDL2 gives the window, the GL context, the events and the clock.
// Usage: angrybirds --scripts <scripts folder> --data <data folder> [--screenshot <png> <frames>]
// --click <frame> <x> <y> and --drag <frame> <x> <y> <x2> <y2> (repeatable, with --screenshot) press the left button at that frame for testing.
// --screenshot runs that many frames at a fixed 1/30 s step, saves the last one and exits.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_syswm.h>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <io.h>
#include <direct.h>
#include <dbghelp.h>
#include <crtdbg.h>
#pragma comment(lib, "dbghelp.lib")
#else
#include <unistd.h>
#endif

#include <cmath>
#include <cstdio>
#include <csignal>
#include <exception>
#include <iostream>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <string>
#include <vector>

extern "C" {
#include "lua.h"
#include "lauxlib.h"
}

#include "engine/game_platform.h"
#include "lua/aes.h"
#include "lua/dec_folder.h"
#include "engine/apk_extract.h"
#include "engine/level_writer.h"
#include "engine/input.h"
#include "engine/png_decoder.h"
#include "window/gl_backend.h"
#include "window/exe_replace.h"

// ---- the console: lines typed into the command prompt window are read on a thread and run on the main thread, once per frame
static SDL_mutex* g_consoleLock = nullptr;
static std::vector<std::string> g_consoleLines;
static int ConsoleReader(void*) {
    char buf[1024];
    while (std::fgets(buf, sizeof buf, stdin)) {
        SDL_LockMutex(g_consoleLock);
        g_consoleLines.push_back(buf);
        SDL_UnlockMutex(g_consoleLock);
    }
    return 0;
}
static void StartConsole() {
    g_consoleLock = SDL_CreateMutex();
    if (SDL_Thread* t = SDL_CreateThread(ConsoleReader, "console", nullptr)) SDL_DetachThread(t);
    std::printf("Console: type help and press Enter in this window for commands (box2d 21, lua ..., polyradius ...)\n");
}
static std::vector<std::string> TakeConsoleLines() {
    std::vector<std::string> out;
    if (!g_consoleLock) return out;
    SDL_LockMutex(g_consoleLock);
    out.swap(g_consoleLines);
    SDL_UnlockMutex(g_consoleLock);
    return out;
}

using namespace ab;

static int MapKey(SDL_Keycode k) {
    if (k >= SDLK_a && k <= SDLK_z) return KeyIndex(std::string(1, (char)('A' + (k - SDLK_a))));
    if (k >= SDLK_0 && k <= SDLK_9) return KeyIndex(std::string(1, (char)('0' + (k - SDLK_0))));
    if (k >= SDLK_F1 && k <= SDLK_F12) return KeyIndex("F" + std::to_string(k - SDLK_F1 + 1));
    switch (k) {
        case SDLK_PAGEDOWN: return KeyIndex("PAGEDOWN");
        case SDLK_PAGEUP: return KeyIndex("PAGEUP");
        case SDLK_HOME: return KeyIndex("HOME");
        case SDLK_END: return KeyIndex("END");
        case SDLK_INSERT: return KeyIndex("INSERT");
        case SDLK_DELETE: return KeyIndex("DELETE");
        case SDLK_RETURN: return KeyIndex("RETURN");
        case SDLK_LSHIFT: case SDLK_RSHIFT: return KeyIndex("SHIFT");
        case SDLK_LCTRL: case SDLK_RCTRL: return KeyIndex("CONTROL");
        case SDLK_LALT: case SDLK_RALT: return KeyIndex("KEY_ALT");
        case SDLK_TAB: return KeyIndex("TAB");
        case SDLK_SPACE: return KeyIndex("SPACE");
        case SDLK_BACKSPACE: return KeyIndex("BACKSPACE");
        case SDLK_PAUSE: return KeyIndex("PAUSE");
        case SDLK_ESCAPE: return KeyIndex("ESCAPE");
        case SDLK_LEFT: return KeyIndex("LEFT");
        case SDLK_RIGHT: return KeyIndex("RIGHT");
        case SDLK_UP: return KeyIndex("UP");
        case SDLK_DOWN: return KeyIndex("DOWN");
        case SDLK_KP_MULTIPLY: return KeyIndex("MULTIPLY");
        case SDLK_KP_PLUS: return KeyIndex("ADD");
        case SDLK_KP_MINUS: return KeyIndex("SUBTRACT");
        case SDLK_KP_DIVIDE: return KeyIndex("DIVIDE");
        case SDLK_CLEAR: return KeyIndex("CLEAR");
        case SDLK_AC_BACK: return KeyIndex("KEY_BACK");
        case SDLK_MENU: return KeyIndex("KEY_MENU");
        default: return -1;
    }
}

// config.lua (the exe reads it from beside itself): the keys the window uses are name, width, height,
// fullscreen and showCursor.
struct WindowConfig {
    std::string name = "Angry Birds";
    std::string imagePath = "images/pc_build", fontPath = "fonts/pc_build";   // Seasons: "images", "fonts"
    std::string videoPath = "videos";               // v2.2: config.lua videoPath; the Lua global videoPath is playVideo(videoPath .. "/" .. name)
    std::string dataPath = "data";                  // config.lua datapath: Seasons uses "data_new"
    std::string product = "Angry Birds";          // names the save folder %APPDATA%\\<publisher>\\<product>
    std::string publisher = "Rovio";
    int width = 1280, height = 720;
    bool fullscreen = false, showCursor = true;
    bool debugTools = true;                         // 3.9: config.lua debugTools = false: no command prompt, no debug keys, no Ctrl + minus / plus speed keys (the game as the retail exe plays)
    std::string floatingScoreFont = "FONT_SCORE";   // 3.9: config.lua floatingScoreFont (see GamePlatform::ResUseFont)
    bool console = true;                            // 3.7.1: config.lua console = false closes the command prompt window the exe opens (Windows)
    std::string deviceModel = "windows";            // v2.5: config.lua deviceModel / isLiteVersion pick the asset folder in the scripts (for example "meego" + lite = 864x480_lite)
    bool isLiteVersion = false, isBetaVersion = false;
    std::string audioPath = "audio", localizationPath = "localization", levelPath = "levels";
    int box2d = 0;                                  // v2.2.1: config.lua box2d = 21 or 22 forces the physics library (0 = the game's own)
};

static void ReadConfigLua(const std::string& path, WindowConfig& out) {
    lua_State* L = luaL_newstate();
    if (luaL_loadfile(L, path.c_str()) == 0 && lua_pcall(L, 0, 0, 0) == 0) {
        lua_getglobal(L, "name"); if (lua_isstring(L, -1)) out.name = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "imagePath"); if (lua_isstring(L, -1)) out.imagePath = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "fontPath"); if (lua_isstring(L, -1)) out.fontPath = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "deviceModel"); if (lua_isstring(L, -1)) out.deviceModel = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "audioPath"); if (lua_isstring(L, -1)) out.audioPath = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "localizationPath"); if (lua_isstring(L, -1)) out.localizationPath = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "levelPath"); if (lua_isstring(L, -1)) out.levelPath = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "isLiteVersion"); if (lua_isboolean(L, -1)) out.isLiteVersion = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
        lua_getglobal(L, "isBetaVersion"); if (lua_isboolean(L, -1)) out.isBetaVersion = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
        lua_getglobal(L, "datapath"); if (lua_isstring(L, -1)) out.dataPath = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "videoPath"); if (lua_isstring(L, -1)) out.videoPath = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "product"); if (lua_isstring(L, -1)) out.product = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "publisher"); if (lua_isstring(L, -1)) out.publisher = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "width"); if (lua_isnumber(L, -1)) out.width = (int)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "height"); if (lua_isnumber(L, -1)) out.height = (int)lua_tonumber(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "fullscreen"); if (lua_isboolean(L, -1)) out.fullscreen = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
        lua_getglobal(L, "showCursor"); if (lua_isboolean(L, -1)) out.showCursor = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
        lua_getglobal(L, "debugTools"); if (lua_isboolean(L, -1)) out.debugTools = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
        lua_getglobal(L, "floatingScoreFont"); if (lua_isstring(L, -1)) out.floatingScoreFont = lua_tostring(L, -1); lua_pop(L, 1);
        lua_getglobal(L, "console"); if (lua_isboolean(L, -1)) out.console = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
        lua_getglobal(L, "box2d");                  // 21, 22, "2.1.1", "2.2.0" ...
        if (lua_isstring(L, -1)) {
            std::string v = lua_tostring(L, -1);
            if (v == "21" || v.compare(0, 3, "2.1") == 0) out.box2d = 21;
            else if (v == "22" || v.compare(0, 3, "2.2") == 0) out.box2d = 22;
            else std::printf("config: box2d = %s is not 21 or 22, ignored\n", v.c_str());
        }
        lua_pop(L, 1);
        std::printf("config: %s (window %dx%d, fullscreen %d, showCursor %d)\n", path.c_str(), out.width, out.height, out.fullscreen, out.showCursor);
    }
    lua_close(L);
}

#ifdef _WIN32
// 3.9: the exe is a window program, so a command prompt only exists when one is asked for. It joins the prompt the exe was started from, else opens its own and
// connects the C streams to it (unless the output is redirected to a file or a pipe, which is left alone).
static void EnsureConsole() {
    static bool done = false;
    if (done) return;
    done = true;
    // Redirected output (a file, a pipe) is left alone. The check is made before the console exists: AllocConsole gives the process console handles,
    // but the C streams of a window program are not connected to anything until they are reopened here.
    HANDLE out0 = GetStdHandle(STD_OUTPUT_HANDLE), in0 = GetStdHandle(STD_INPUT_HANDLE);
    const bool outRedirected = out0 && out0 != INVALID_HANDLE_VALUE && GetFileType(out0) != FILE_TYPE_UNKNOWN;
    const bool inRedirected = in0 && in0 != INVALID_HANDLE_VALUE && GetFileType(in0) != FILE_TYPE_UNKNOWN;
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
        if (!AllocConsole()) return;
        SetConsoleTitleA("Angry Birds engine");
    }
    FILE* f = nullptr;
    if (!outRedirected) { freopen_s(&f, "CONOUT$", "w", stdout); freopen_s(&f, "CONOUT$", "w", stderr); }
    if (!inRedirected) freopen_s(&f, "CONIN$", "r", stdin);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    std::ios::sync_with_stdio();
}

// config.lua beside the exe says console = false or debugTools = false: no prompt is opened at all (a quick look at the text, the real reading comes later)
static bool ConfigWantsNoConsole() {
    const std::string self = ab::SelfExePath();
    size_t cut = self.find_last_of("/\\");
    FILE* f = std::fopen(((cut == std::string::npos ? std::string() : self.substr(0, cut + 1)) + "config.lua").c_str(), "rb");
    if (!f) return false;
    std::string text; char buf[4096]; size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
    std::fclose(f);
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos); if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos); pos = end + 1;
        size_t b = line.find_first_not_of(" \t"); if (b == std::string::npos) continue;
        line = line.substr(b);
        for (const char* key : {"console", "debugTools"}) {
            const size_t k = std::strlen(key);
            if (line.compare(0, k, key) != 0) continue;
            size_t e = line.find_first_not_of(" \t", k);
            if (e == std::string::npos || line[e] != '=') continue;
            e = line.find_first_not_of(" \t", e + 1);
            if (e != std::string::npos && line.compare(e, 5, "false") == 0) return true;
        }
    }
    return false;
}

// The title bar and the taskbar show the icon of the game's own exe (AngryBirds.exe / AngryBirdsSeasons.exe
// in the game folder; nothing is shipped with the engine). The icon is built from the exe's icon group at
// the exact size the title bar (small) and the taskbar (big) ask for.
static BOOL CALLBACK FirstIconGroup(HMODULE, LPCSTR, LPSTR name, LONG_PTR param) {
    *(LPSTR*)param = name;
    return FALSE;                                    // the first one is the game's icon
}
static HICON IconOfSize(HMODULE module, LPSTR group, int size) {
    HRSRC g = FindResourceA(module, group, MAKEINTRESOURCEA(14));
    if (!g) return nullptr;
    BYTE* dir = (BYTE*)LockResource(LoadResource(module, g));
    int id = dir ? LookupIconIdFromDirectoryEx(dir, TRUE, size, size, LR_DEFAULTCOLOR) : 0;
    HRSRC r = id ? FindResourceA(module, MAKEINTRESOURCEA(id), MAKEINTRESOURCEA(3)) : nullptr;
    if (!r) return nullptr;
    BYTE* bits = (BYTE*)LockResource(LoadResource(module, r));
    return bits ? CreateIconFromResourceEx(bits, SizeofResource(module, r), TRUE, 0x00030000, size, size, LR_DEFAULTCOLOR) : nullptr;
}
static void SetGameIcon(SDL_Window* window, const std::string& gameName) {
    std::string name;
    for (char c : gameName) if (c != ' ') name += c;
    // the engine's own exe first (after a replacement it carries the icon of the exe it replaced), then the saved originals and the game's exes
    const std::string candidates[] = {ab::SelfExePath(), name + ".exe.original", "AngryBirds.exe.original", name + ".exe", "AngryBirds.exe", "AngryBirdsSeasons.exe"};
    HICON large = nullptr, small = nullptr;
    for (const std::string& file : candidates) {
        if (file.empty()) continue;
        HMODULE module = LoadLibraryExA(file.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
        if (!module) continue;
        LPSTR group = nullptr;
        EnumResourceNamesA(module, MAKEINTRESOURCEA(14), FirstIconGroup, (LONG_PTR)&group);
        if (group) {
            large = IconOfSize(module, group, GetSystemMetrics(SM_CXICON));
            small = IconOfSize(module, group, GetSystemMetrics(SM_CXSMICON));
        }
        FreeLibrary(module);                         // the icons are copies, the module is not needed
        if (!large && !small) ExtractIconExA(file.c_str(), 0, &large, &small, 1);   // the shell's own way as a fallback
        std::printf("icon: %s -> %s\n", file.c_str(), (large || small) ? "found" : "no icon");
        if (large || small) break;
    }
    if (!large && !small) { std::printf("icon: none of the game exes was found in the working folder\n"); return; }
    if (!small) small = large;
    if (!large) large = small;
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(window, &info)) { std::printf("icon: no window handle\n"); return; }
    HWND hwnd = info.info.win.window;
    SendMessageA(hwnd, WM_SETICON, ICON_BIG, (LPARAM)large);
    SendMessageA(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)small);
    SetClassLongPtr(hwnd, GCLP_HICON, (LONG_PTR)large);
    SetClassLongPtr(hwnd, GCLP_HICONSM, (LONG_PTR)small);
    // a window that was created fullscreen can come back to windowed without the system menu, and then
    // the title bar has no place to draw the icon
    LONG_PTR style = GetWindowLongPtr(hwnd, GWL_STYLE);
    if ((style & WS_CAPTION) == WS_CAPTION) {
        if (!(style & WS_SYSMENU)) SetWindowLongPtr(hwnd, GWL_STYLE, style | WS_SYSMENU);
        // the title bar was laid out before the icon existed (and while the window was fullscreen): lay it out again
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        RedrawWindow(hwnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW);
    }
    // SDL's own way too: the icon's pixels go through SDL_SetWindowIcon, which sets the window's icons itself
    ICONINFO ii;
    if (GetIconInfo(large, &ii)) {
        BITMAP bm;
        if (ii.hbmColor && GetObject(ii.hbmColor, sizeof bm, &bm) && bm.bmWidth > 0 && bm.bmHeight > 0) {
            std::vector<uint32_t> px((size_t)bm.bmWidth * bm.bmHeight);
            BITMAPINFO bi = {};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = bm.bmWidth;
            bi.bmiHeader.biHeight = -bm.bmHeight;                 // top-down
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            HDC dc = GetDC(nullptr);
            if (GetDIBits(dc, ii.hbmColor, 0, bm.bmHeight, px.data(), &bi, DIB_RGB_COLORS)) {
                SDL_Surface* surface = SDL_CreateRGBSurfaceFrom(px.data(), bm.bmWidth, bm.bmHeight, 32, bm.bmWidth * 4,
                                                                0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000);
                if (surface) { SDL_SetWindowIcon(window, surface); SDL_FreeSurface(surface); }
            }
            ReleaseDC(nullptr, dc);
        }
        if (ii.hbmColor) DeleteObject(ii.hbmColor);
        if (ii.hbmMask) DeleteObject(ii.hbmMask);
    }
    std::printf("icon: set (style 0x%08lx, ex style 0x%08lx, small icon %p, big icon %p, read back %p / %p)\n",
                (unsigned long)GetWindowLongPtr(hwnd, GWL_STYLE), (unsigned long)GetWindowLongPtr(hwnd, GWL_EXSTYLE),
                (void*)small, (void*)large, (void*)SendMessageA(hwnd, WM_GETICON, ICON_SMALL, 0), (void*)SendMessageA(hwnd, WM_GETICON, ICON_BIG, 0));
}
#endif

static int strcasecmp_ab(const char* a, const char* b) {
    for (; *a && *b; a++, b++) { int x = std::tolower((unsigned char)*a), y = std::tolower((unsigned char)*b); if (x != y) return x - y; }
    return std::tolower((unsigned char)*a) - std::tolower((unsigned char)*b);
}

static int GameMain(int argc, char** argv) {
    if (const char* logFile = std::getenv("AB_LOGFILE")) {       // 3.9: everything the engine prints goes to this file (no command prompt needed)
        std::freopen(logFile, "w", stdout);
        std::freopen(logFile, "a", stderr);
        std::setvbuf(stdout, nullptr, _IONBF, 0);
    }
    std::string scripts, data, shot, configPath, userData;
    int shotFrames = 0; int testW = 0, testH = 0;
    bool retinaOn = false, decryptOnly = false, useDec = false;      // --decrypt / --use-dec: the dec folder (see lua/dec_folder.h)
    std::string decFolder;
    std::string apkPath;                  // v3.0: an Android .apk or iPhone .ipa named on the command line (dragged onto the exe, or opened with it)
    std::string audioOut;                 // test: write the mixed sound of the --screenshot run to this .wav
    struct Click { int frame; float x, y, x2, y2; int length; };   // length 3 is a click, more is a drag to (x2, y2)
    std::vector<Click> clicks;
    std::vector<std::pair<int, int>> wheels;     // test: --wheel <frame> <notches>
    std::vector<std::pair<int, std::string>> keys;   // test: --key <frame> <name>, a key press of 3 frames
    std::vector<std::pair<int, std::string>> typed;  // test: --type <frame> <text>, the text typed (as the keyboard's text input gives it)
    std::vector<std::string> extraLua;            // v3.0: .lua files named on the command line (dragged onto the exe with an .apk / .ipa / the game): loaded like extra_scripts.lua
    std::vector<std::string> exeTargets;           // v3.3: .exe files named on the command line (dragged onto the engine): the engine takes their place (--restore-exe: gives them back)
    bool restoreExe = false, askNo = false;
    int debugToolsAsk = -1;                        // 3.9: --debug-tools on|off for --replace-exe: the config.lua of the replaced exe gets debugTools = true / false (-1: ask)
    std::vector<std::string> startupCmds;          // v2.2: --cmd "<command>" (repeatable), --startup <file> (one command per line), --prompt (type them before the game starts)
    std::vector<std::pair<int, std::string>> timedCmds;
    struct TimedResize { int frame, w, h; };
    std::vector<TimedResize> resizes;                   // --resize-at <frame> <w> <h>: the window changes size then (for testing)
    bool promptFirst = std::getenv("AB_PROMPT") != nullptr;
    int startFps = -1, startVsync = -1;
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--scripts") && i + 1 < argc) scripts = argv[++i];
        else if (!std::strcmp(argv[i], "--data") && i + 1 < argc) data = argv[++i];
        else if (!std::strcmp(argv[i], "--retina")) retinaOn = true;      // v3.1: use the "retina" picture set of an .ipa (2048x1536 / 960x640); off by default
        else if (!std::strcmp(argv[i], "--userdata") && i + 1 < argc) userData = argv[++i];
        else if (!std::strcmp(argv[i], "--config") && i + 1 < argc) configPath = argv[++i];
        else if (!std::strcmp(argv[i], "--decrypt")) { decryptOnly = true; if (i + 1 < argc && argv[i + 1][0] != '-') decFolder = argv[++i]; }
        else if (!std::strcmp(argv[i], "--use-dec")) { useDec = true; if (i + 1 < argc && argv[i + 1][0] != '-') decFolder = argv[++i]; }
        else if (!std::strcmp(argv[i], "--key") && i + 2 < argc) { keys.push_back({std::atoi(argv[i + 1]), argv[i + 2]}); i += 2; }
        else if (!std::strcmp(argv[i], "--type") && i + 2 < argc) { typed.push_back({std::atoi(argv[i + 1]), argv[i + 2]}); i += 2; }
        else if (!std::strcmp(argv[i], "--wheel") && i + 2 < argc) { wheels.push_back({std::atoi(argv[i + 1]), std::atoi(argv[i + 2])}); i += 2; }
        else if (!std::strcmp(argv[i], "--click") && i + 3 < argc) { float x = (float)std::atof(argv[i + 2]), y = (float)std::atof(argv[i + 3]); clicks.push_back({std::atoi(argv[i + 1]), x, y, x, y, 3}); i += 3; }
        else if (!std::strcmp(argv[i], "--drag") && i + 5 < argc) { clicks.push_back({std::atoi(argv[i + 1]), (float)std::atof(argv[i + 2]), (float)std::atof(argv[i + 3]), (float)std::atof(argv[i + 4]), (float)std::atof(argv[i + 5]), 30}); i += 5; }
        else if (!std::strcmp(argv[i], "--hold") && i + 6 < argc) { clicks.push_back({std::atoi(argv[i + 1]), (float)std::atof(argv[i + 2]), (float)std::atof(argv[i + 3]), (float)std::atof(argv[i + 4]), (float)std::atof(argv[i + 5]), std::atoi(argv[i + 6])}); i += 6; }   // (4.9.2) --hold <frame> x1 y1 x2 y2 <frames>: a press held that long (for testing)
        else if (!std::strcmp(argv[i], "--cmd") && i + 1 < argc) startupCmds.push_back(argv[++i]);
        else if (!std::strcmp(argv[i], "--cmd-at") && i + 2 < argc) { timedCmds.push_back({std::atoi(argv[i + 1]), argv[i + 2]}); i += 2; }   // v3.0: --cmd-at <frame> "<command>" (a console command at that frame, for testing)
        else if (!std::strcmp(argv[i], "--startup") && i + 1 < argc) {
            if (std::FILE* sf = std::fopen(argv[++i], "r")) { char b[1024]; while (std::fgets(b, sizeof b, sf)) startupCmds.push_back(b); std::fclose(sf); }
            else std::printf("--startup: cannot open %s\n", argv[i]);
        }
        else if (!std::strcmp(argv[i], "--prompt")) promptFirst = true;
        else if (!std::strcmp(argv[i], "--replace-exe") && i + 1 < argc) exeTargets.push_back(argv[++i]);
        else if (!std::strcmp(argv[i], "--restore-exe") && i + 1 < argc) { exeTargets.push_back(argv[++i]); restoreExe = true; }
        else if (!std::strcmp(argv[i], "--yes")) askNo = true;           // no questions asked (for --replace-exe / --restore-exe)
        else if (argv[i][0] != '-' && std::strlen(argv[i]) > 4 && !strcasecmp_ab(argv[i] + std::strlen(argv[i]) - 4, ".exe")) exeTargets.push_back(argv[i]);
        else if (argv[i][0] != '-' && std::strlen(argv[i]) > 13 && (!strcasecmp_ab(argv[i] + std::strlen(argv[i]) - 13, ".apk.original") || !strcasecmp_ab(argv[i] + std::strlen(argv[i]) - 13, ".ipa.original"))) { exeTargets.push_back(std::string(argv[i], std::strlen(argv[i]) - 9)); restoreExe = true; }
        else if (argv[i][0] != '-' && std::strlen(argv[i]) > 13 && !strcasecmp_ab(argv[i] + std::strlen(argv[i]) - 13, ".exe.original")) { exeTargets.push_back(std::string(argv[i], std::strlen(argv[i]) - 9)); restoreExe = true; }   // 3.9: the saved original dropped on the engine puts itself back
        else if (!std::strcmp(argv[i], "--debug-tools") && i + 1 < argc) { const char* v = argv[++i]; debugToolsAsk = (!std::strcmp(v, "on") || !std::strcmp(v, "1") || !std::strcmp(v, "yes")) ? 1 : 0; }
        else if (argv[i][0] != '-' && std::strlen(argv[i]) > 4 && !strcasecmp_ab(argv[i] + std::strlen(argv[i]) - 4, ".lua")) extraLua.push_back(argv[i]);
        else if (argv[i][0] != '-' && std::strlen(argv[i]) > 4 && (!strcasecmp_ab(argv[i] + std::strlen(argv[i]) - 4, ".apk") || !strcasecmp_ab(argv[i] + std::strlen(argv[i]) - 4, ".ipa"))) apkPath = argv[i];
        else if (!std::strcmp(argv[i], "--fps") && i + 1 < argc) startFps = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--vsync")) startVsync = 1;
        else if (!std::strcmp(argv[i], "--audio-out") && i + 1 < argc) audioOut = argv[++i];
        else if (!std::strcmp(argv[i], "--screenshot") && i + 2 < argc) { shot = argv[++i]; shotFrames = std::atoi(argv[++i]); }
        else if (!std::strcmp(argv[i], "--resize-at") && i + 3 < argc) { resizes.push_back({std::atoi(argv[i + 1]), std::atoi(argv[i + 2]), std::atoi(argv[i + 3])}); i += 3; }
        else if (!std::strcmp(argv[i], "--size") && i + 2 < argc) { testW = std::atoi(argv[++i]); testH = std::atoi(argv[++i]); }
    }
    if (!apkPath.empty() && !askNo && shot.empty() && exeTargets.empty()) {      // 3.9: a package dropped on the engine: play it, or let the engine take its place (the same question as for an .exe)
        const int what = ab::AskPackageAction(apkPath);
        if (what == 2) return 0;
        if (what == 1) { const int r = restoreExe ? 0 : ab::ReplaceOrRestoreExe(apkPath, true, -1); return r == 2 ? 2 : 0; }
    }
    if (!exeTargets.empty()) {       // v3.3: an .exe was dragged onto the engine (or named with --replace-exe / --restore-exe): the engine takes its place, or gives it back, and ends
        int worst = 0;
        for (const std::string& target : exeTargets) {
            int r = restoreExe ? ab::RestoreExe(target, !askNo) : ab::ReplaceOrRestoreExe(target, !askNo, debugToolsAsk);
            if (r == 2) worst = 2; else if (r == 1 && worst == 0) worst = 1;
        }
        return worst == 2 ? 2 : 0;
    }
#ifdef _WIN32
    // 3.9: the prompt is opened first, so every line prints, unless config.lua says it is not wanted (or the output goes to AB_LOGFILE / a --screenshot test)
    if (!std::getenv("AB_LOGFILE") && !ConfigWantsNoConsole()) { bool test = false; for (int i = 1; i < argc; i++) if (!std::strcmp(argv[i], "--screenshot")) test = true; if (!test) EnsureConsole(); }
#endif
    // 3.9: started from another folder (a prompt that was opened elsewhere, a shortcut without a "start in" folder, the replaced exe run by its full path): the game's
    // files are looked for beside the exe, so the working folder is changed to it when the game is not found where the exe was started
    if (scripts.empty() && data.empty() && apkPath.empty()) {
        auto has = [](const char* f) { FILE* t = std::fopen(f, "rb"); if (t) std::fclose(t); return t != nullptr; };
        const bool here = has("data/scripts/gamelogic.lua") || has("data/scripts_common/gamelogic.lua") || has("data/gamelogic.lua") || has("scripts/gamelogic.lua");
        const std::string self = ab::SelfExePath();
        const size_t cut = self.find_last_of("/\\");
        if (!here && cut != std::string::npos) {
#ifdef _WIN32
            if (_chdir(self.substr(0, cut).c_str()) == 0) std::printf("working folder: %s (where the exe is)\n", self.substr(0, cut).c_str());
#else
            if (chdir(self.substr(0, cut).c_str()) == 0) std::printf("working folder: %s (where the exe is)\n", self.substr(0, cut).c_str());
#endif
        }
    }

    if (promptFirst && !shotFrames) {        // v2.2: the commands are typed before the game starts; they run on the first frame, when the scripts are loaded
        std::printf("Startup prompt: type console commands (help lists them); an empty line or start runs the game.\n");
        char b[1024];
        for (;;) {
            std::printf("> "); std::fflush(stdout);
            if (!std::fgets(b, sizeof b, stdin)) break;
            std::string l = b;
            while (!l.empty() && (l.back() == 10 || l.back() == 13 || l.back() == 32)) l.pop_back();
            if (l.empty() || l == "start" || l == "go") break;
            startupCmds.push_back(l);
        }
    }
    if (!apkPath.empty()) {          // v3.0: open an Android .apk or iPhone .ipa: unpack assets/data once into a cache folder and run the game from there
        std::string stem = apkPath;
        size_t cut = stem.find_last_of("/\\");
        if (cut != std::string::npos) stem = stem.substr(cut + 1);
        const bool isIpa = !strcasecmp_ab(stem.c_str() + stem.size() - 4, ".ipa");
        stem = stem.substr(0, stem.size() - 4);
        std::string base;
        if (const char* la = std::getenv("LOCALAPPDATA")) base = std::string(la) + "\\AngryBirdsEngine\\apk";
        else if (const char* h = std::getenv("HOME")) base = std::string(h) + "/.cache/AngryBirdsEngine/apk";
        else base = "apk_cache";
        const std::string dir = base + "/" + stem;
        std::string err;
        std::printf("%s: %s\n", isIpa ? "ipa" : "apk", apkPath.c_str());
        if (!ab::ExtractApk(apkPath, dir, &err)) {
            std::printf("%s: %s\n", isIpa ? "ipa" : "apk", err.c_str());
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Angry Birds engine", err.c_str(), nullptr);
            return 2;
        }
        std::printf("%s: data is in %s\\data\n", isIpa ? "ipa" : "apk", dir.c_str());
        // Friends 2.0.0 (the .apk ships no tournament levels): Friends 1.0.0's tournament levels (its levels/pack57) are copied to
        // data/levels/friends_1.0.0, from a Friends 1.0.0 .ipa this engine has unpacked or one lying beside the .apk. The game uses
        // them while data/levels/tournament holds no Level<code>.lua of its own (files put there replace them)
        {
            auto has = [](const std::string& path) { FILE* f = std::fopen(path.c_str(), "rb"); if (f) std::fclose(f); return f != nullptr; };
            const std::string own = dir + "/data/levels/friends_1.0.0";
            if (has(dir + "/data/levels/practice/LevelPractice1.lua") && has(dir + "/data/scripts/TutorialMode.lua") && ab::ListFolder(own).empty()) {
                std::string from;
                auto pick = [&](const std::string& root) {
                    if (!from.empty()) return;
                    for (const std::string& n : ab::ListFolder(root + "/data/levels/pack57"))
                        if (n.size() > 9 && n.compare(0, 9, "Level2000") == 0) { from = root + "/data/levels/pack57"; return; }
                };
                for (const std::string& sub : ab::ListFolder(base)) if (!sub.empty() && sub.back() == '/' && sub != stem + "/") pick(base + "/" + sub.substr(0, sub.size() - 1));
                if (from.empty()) {                                  // an .ipa of Friends 1.0.0 beside the .apk: unpacked like any other
                    std::string folder = apkPath.substr(0, apkPath.size() - stem.size() - 4);
                    for (const std::string& n : ab::ListFolder(folder.empty() ? "." : folder)) {
                        if (n.size() < 5 || strcasecmp_ab(n.c_str() + n.size() - 4, ".ipa") || n.find("Friends") == std::string::npos) continue;
                        const std::string other = base + "/" + n.substr(0, n.size() - 4);
                        std::string e2;
                        if (ab::ExtractApk(folder + n, other, &e2)) pick(other);
                        if (!from.empty()) break;
                    }
                }
                if (!from.empty()) {
                    int copied = 0;
                    for (const std::string& n : ab::ListFolder(from)) {
                        if (n.empty() || n.back() == '/') continue;
                        FILE* in = std::fopen((from + "/" + n).c_str(), "rb");
                        if (!in) continue;
                        std::vector<char> bytes;
                        char buf[65536]; size_t got;
                        while ((got = std::fread(buf, 1, sizeof buf, in)) > 0) bytes.insert(bytes.end(), buf, buf + got);
                        std::fclose(in);
                        ab::MakeDirectory(own);
                        FILE* out = std::fopen((own + "/" + n).c_str(), "wb");
                        if (out) { if (!bytes.empty()) std::fwrite(bytes.data(), 1, bytes.size(), out); std::fclose(out); copied++; }
                    }
                    std::printf("apk: %d Friends 1.0.0 tournament levels copied from %s\n", copied, from.c_str());
                }
            }
        }
        if (data.empty()) data = dir + "/data";
        bool flatData = false;      // the first Angry Birds (1.0): scripts, pictures, fonts, levels and sounds all lie in one data folder
        {   // (v3.1: a data folder with scripts_common, Friends and Seasons 4.1.0, is not flat either, even if an older build left a gamelogic.lua beside it)
            FILE* g1 = std::fopen((data + "/scripts/gamelogic.lua").c_str(), "rb");
            if (!g1) g1 = std::fopen((data + "/scripts_common/gamelogic.lua").c_str(), "rb");
            if (g1) std::fclose(g1); else if ((g1 = std::fopen((data + "/gamelogic.lua").c_str(), "rb"))) { std::fclose(g1); flatData = true; }
        }
        if (scripts.empty()) scripts = flatData ? data : data + "/scripts";
        if (configPath.empty()) {
            configPath = dir + "/config.lua";
            FILE* cf = std::fopen(configPath.c_str(), "rb");
            if (cf) {      // a config written for the other retina setting is written again
                char buf[4096]; size_t n = std::fread(buf, 1, sizeof buf - 1, cf); buf[n] = 0; std::fclose(cf);
                bool wasRetina = std::strstr(buf, "retina = true") != nullptr, hasMark = std::strstr(buf, "retina = ") != nullptr;
                bool wasFlat = std::strstr(buf, "scriptPath = \".\"") != nullptr;      // and one written for the wrong layout (a flat folder or not)
                if (isIpa && (wasRetina != retinaOn || !hasMark || wasFlat != flatData)) { std::remove(configPath.c_str()); cf = nullptr; }
                else cf = (FILE*)1;
            }
            if (cf) {}
            else if ((cf = std::fopen(configPath.c_str(), "wb"))) {     // the Android game's own settings, as the scripts expect them from config.lua
                // an iPhone .ipa: a 480x320 screen, and the Lite game keeps its pictures in images/480x320_lite
                bool lite = false;
                if (isIpa) { std::string probeLite = dir + "/data/images/480x320_lite/INGAME_BIRDS_1.dat"; FILE* lp = std::fopen(probeLite.c_str(), "rb"); if (lp) { lite = true; std::fclose(lp); } }
                int cfgW = isIpa ? 480 : 800, cfgH = isIpa ? 320 : 480;
                if (isIpa) {                       // the picture size of the data folder the .ipa carries (fonts/<w>x<h>), when it is not the iPhone 480x320
                    static const int sizes[][2] = {{480, 320}, {960, 640}, {1024, 768}, {2048, 1536}, {1136, 640}, {1280, 720}};
                    for (const auto& sz : sizes) {
                        if (!retinaOn && ((sz[0] == 960 && sz[1] == 640) || (sz[0] == 2048 && sz[1] == 1536))) continue;      // the retina sets stay off unless --retina
                        char fp[600]; std::snprintf(fp, sizeof fp, "%s/data/fonts/%dx%d/FONT_BASIC.dat", dir.c_str(), sz[0], sz[1]);
                        if (FILE* ff = std::fopen(fp, "rb")) { std::fclose(ff); cfgW = sz[0]; cfgH = sz[1]; break; }
                    }
                    if (cfgW == 480) { FILE* ip = std::fopen((dir + "/data_ipad.txt").c_str(), "rb"); if (ip) { std::fclose(ip); cfgW = 1024; cfgH = 768; } }   // v3.1: Angry Birds HD keeps one picture set for the iPad (no size folders): 1024x768, not the iPhone's 480x320
                }
                std::fprintf(cf, "product = \"Angry Birds (%s)\"\npublisher = \"Rovio\"\nname = \"Angry Birds\"\nwidth = %d\nheight = %d\ndatapath = \"data\"\nisLiteVersion = %s\n"
                                 "imagePath = \"%s\"\nfontPath = \"%s\"\naudioPath = \"%s\"\nlocalizationPath = \"%s\"\nlevelPath = \"%s\"\n"
                                 "scriptPath = \"%s\"\ndeviceModel = \"%s\"\nfullscreen = false\nshowCursor = true\nretina = %s\n", stem.c_str(), cfgW, cfgH, lite ? "true" : "false", flatData ? "." : "images", flatData ? "." : "fonts", flatData ? "." : "audio", flatData ? "." : "localization", flatData ? "." : "levels", flatData ? "." : "scripts", isIpa ? (cfgW >= 1024 ? "ipad" : "iphone") : "android", retinaOn ? "true" : "false");
                std::fclose(cf);
            }
        }
    }
    // without arguments the exe works like the original: put it next to the game's data folder
    if (data.empty()) {
        WindowConfig beside;                          // the game's own config.lua, next to the exe, names its data folder
        ReadConfigLua("config.lua", beside);
        data = beside.dataPath;
    }
    if (scripts.empty()) scripts = data + "/scripts";
    FILE* probe = std::fopen((scripts + "/gamelogic.lua").c_str(), "rb");
    std::string commonScripts;
    if (!probe) {                                    // Angry Birds Space keeps gamelogic.lua in scripts_common
        commonScripts = data + "/scripts_common";
        probe = std::fopen((commonScripts + "/gamelogic.lua").c_str(), "rb");
        if (!probe) commonScripts.clear();
    }
    if (!probe) {
        std::string msg = "Could not find " + scripts + "/gamelogic.lua.\n\nPut this exe next to the game's data folder (beside the original AngryBirds.exe) and start it from there.";
        std::printf("%s\nOr run: %s --scripts <scripts folder> --data <data folder>\n", msg.c_str(), argv[0]);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Angry Birds engine", msg.c_str(), nullptr);
        return 2;
    }
    std::fclose(probe);

    // the dec folder: next to the exe unless a folder was named
    if (decryptOnly || useDec) {
        if (decFolder.empty()) {
            char* base = SDL_GetBasePath();
            decFolder = std::string(base ? base : "./") + "dec";
            if (base) SDL_free(base);
        }
        if (decryptOnly) {
            // the dec folder holds plain-text Lua only: compiled files (1.6.3.1, 2.0.0, Seasons, Rio, the iOS .ipa) are decompiled with
            // unluac, which needs Java (java.exe on the PATH) and tools\unluac.jar beside the exe
            char* base2 = SDL_GetBasePath();
            std::vector<std::string> jars = ab::FindUnluac(base2 ? base2 : "./");
            if (base2) SDL_free(base2);
            for (const std::string& j : jars) std::printf("dec: unluac: %s\n", j.c_str());
            if (jars.empty()) std::printf("dec: unluac.jar not found (put it in a tools folder beside the exe, or set AB_UNLUAC)\n");
            ab::DecStats stats;
            int n = ab::DecryptTree(data, decFolder, jars, stats);
            std::printf("dec: wrote %d plain-text Lua files to %s (%d of them decompiled from bytecode)\n", n, decFolder.c_str(), stats.fromBytecode);
            if (stats.failed) {
                std::printf("dec: %d files are compiled and could not be turned into text, so they are NOT in the dec folder (the game keeps using its own copy):\n", stats.failed);
                for (size_t i = 0; i < stats.failedFiles.size() && i < 20; i++) std::printf("       %s\n", stats.failedFiles[i].c_str());
                if (jars.empty() || stats.fromBytecode == 0) std::printf("dec: is Java installed? Try: java -version\n");
            }
            if (n == 0) std::printf("dec: nothing found below %s\n", data.c_str());
            return n > 0 ? 0 : 3;
        }
        ab::UseDecFolder(data, decFolder);
        std::printf("dec: reading scripts and levels from %s first\n", decFolder.c_str());
    } else {
        // (4.6) no flag needed: a "mods" folder beside the game's data folder (mods\scripts\gamelogic.lua replaces data\scripts\gamelogic.lua) is read first
        // whenever it exists. Fill it once with --decrypt <game folder>\mods (or copy single files in as plain text), edit the copies, start as usual.
        std::string d = data;
        while (!d.empty() && (d.back() == '/' || d.back() == '\\')) d.pop_back();
        size_t cut = d.find_last_of("/\\");
        std::string mods = (cut == std::string::npos ? std::string() : d.substr(0, cut + 1)) + "mods";
        const std::string root = !ab::ListFolder(mods).empty() ? mods : std::string();
        if (!root.empty()) {
            ab::UseDecFolder(data, root);
            std::printf("mods: reading scripts and levels from %s first (delete or rename the folder to play the game's own)\n", root.c_str());
        }
    }

    // config.lua: --config, else the folder that holds the data folder (where the original exe sits), else the working folder
    WindowConfig wc;
    if (configPath.empty()) {
        std::string d = data;
        while (!d.empty() && (d.back() == '/' || d.back() == '\\')) d.pop_back();
        size_t cut = d.find_last_of("/\\");
        std::string beside = (cut == std::string::npos ? std::string() : d.substr(0, cut + 1)) + "config.lua";
        FILE* f = std::fopen(beside.c_str(), "r");
        if (f) { std::fclose(f); configPath = beside; } else configPath = "config.lua";
    }
    ReadConfigLua(configPath, wc);
    if (!wc.debugTools) {              // 3.9: the developers' tools are off: no command prompt, no debug keys (the same switch as AB_NODEBUGKEYS)
        wc.console = false;
#ifdef _WIN32
        _putenv_s("AB_NODEBUGKEYS", "1");
#else
        setenv("AB_NODEBUGKEYS", "1", 1);
#endif
    }
#ifdef _WIN32
    // 3.9: the exe has no console of its own (it is a window program, so nothing flashes up when the prompt is off). config.lua console = true (the default) opens one now;
    // it is not opened when the exe was started from a prompt (the output goes there) or when the output is redirected.
    if ((wc.console || promptFirst) && !std::getenv("AB_LOGFILE")) EnsureConsole();
#endif
    if (shotFrames) { WindowConfig keep = wc; wc = WindowConfig(); if (testW > 0) { wc.width = testW; wc.height = testH; } wc.product = keep.product; wc.imagePath = keep.imagePath; wc.fontPath = keep.fontPath; wc.deviceModel = keep.deviceModel; wc.isLiteVersion = keep.isLiteVersion; wc.isBetaVersion = keep.isBetaVersion; wc.audioPath = keep.audioPath; wc.localizationPath = keep.localizationPath; wc.levelPath = keep.levelPath; wc.showCursor = keep.showCursor; wc.box2d = keep.box2d; }   // test runs use the default window

    BootConfig cfg;
    cfg.scriptPath = scripts;
    cfg.commonScriptPath = commonScripts;
    const bool packageIsIpa = apkPath.size() > 4 && !strcasecmp_ab(apkPath.c_str() + apkPath.size() - 4, ".ipa");
    // (4.2) Which engine line a game with a scripts_common folder belongs to is decided by files only that line has, not by what it is not: the Space line (Star Wars, Stella:
    // blocks_planets.lua, blocks_tatooine.lua, PolaroidMode.lua) keeps the Space natives; every other game with scripts_common (Seasons 4.x, Friends 1.0.0, the 3.3.0 apk, a game
    // this engine has not seen) takes the Seasons 4.x line.
    auto hasScript = [&](const char* name) { FILE* f = std::fopen((scripts + "/" + name).c_str(), "rb"); if (f) std::fclose(f); return f != nullptr; };
    const bool spaceLine = hasScript("blocks_planets.lua") || hasScript("blocks_tatooine.lua") || hasScript("PolaroidMode.lua");
    // (4.8) Angry Birds 5.x (5.1.0 apk) is the 8.0.3 engine with its scripts split into scripts and scripts_common: ClassicEvents.lua with the subsystems api in common
    auto hasCommon = [&](const char* name) { if (commonScripts.empty()) return false; FILE* f = std::fopen((commonScripts + "/" + name).c_str(), "rb"); if (f) std::fclose(f); return f != nullptr; };
    const bool classic5 = hasScript("ClassicEvents.lua") && hasCommon("subsystemsapi.lua") && hasCommon("EventManager.lua");
    cfg.seasons4 = !commonScripts.empty() && !spaceLine && !classic5;
    cfg.classic8 = (commonScripts.empty() || classic5) && hasScript("ClassicEvents.lua");
    cfg.seasonsProduct = wc.product.find("Seasons") != std::string::npos;
    const bool friendsWheelSplit = wc.product.find("Friends") != std::string::npos;
    cfg.imagePath = wc.imagePath;
    cfg.fontPath = wc.fontPath;
    cfg.deviceModel = wc.deviceModel; cfg.isLiteVersion = wc.isLiteVersion; cfg.isBetaVersion = wc.isBetaVersion;
    cfg.audioPath = wc.audioPath; cfg.localizationPath = wc.localizationPath; cfg.levelPath = wc.levelPath;
    cfg.showCursor = wc.showCursor;

#ifdef _WIN32
    // like the exes (dpiAware in their manifest): a 125% / 150% desktop gets the real pixel size, not a smaller
    // window that Windows stretches. Per-monitor v2 first (the newest call wins over the compatibility settings), then the old call.
    {
        typedef BOOL (WINAPI *SetCtxFn)(HANDLE);
        SetCtxFn setCtx = (SetCtxFn)GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDpiAwarenessContext");
        bool ok = setCtx && setCtx((HANDLE)-4);            // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        if (!ok) ok = SetProcessDPIAware() != 0;
        std::printf("dpi awareness: %s\n", ok ? "on" : "not set (already fixed by the system or the exe's compatibility settings)");
        {   // (4.6) the time the exe itself was written: __DATE__ / __TIME__ only changed when this file was compiled again, so a rebuild of
            // any other part kept showing an older time
            char exePath[MAX_PATH] = {0};
            GetModuleFileNameA(nullptr, exePath, MAX_PATH);
            WIN32_FILE_ATTRIBUTE_DATA fa;
            SYSTEMTIME st;
            if (GetFileAttributesExA(exePath, GetFileExInfoStandard, &fa)) {
                FILETIME lt;
                FileTimeToLocalFileTime(&fa.ftLastWriteTime, &lt);
                FileTimeToSystemTime(&lt, &st);
                std::printf("engine build: %04d-%02d-%02d %02d:%02d:%02d\n", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
            } else {
                std::printf("engine build: %s %s\n", __DATE__, __TIME__);
            }
        }
        SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "permonitorv2");
        SDL_SetHint("SDL_WINDOWS_DPI_SCALING", "0");
    }
#endif
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { std::printf("SDL_Init: %s\n", SDL_GetError()); return 1; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_Window* window = SDL_CreateWindow(wc.name.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          wc.width, wc.height,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI |
                                          (wc.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (!window) { std::printf("SDL_CreateWindow: %s\n", SDL_GetError()); return 1; }
#ifdef _WIN32
    SetGameIcon(window, wc.name);
#endif
    SDL_SetWindowMinimumSize(window, wc.width < 1024 ? wc.width : 1024, wc.height < 600 ? wc.height : 600);   // v3.1: a game whose pictures are 480x320 (the iPhone .ipa games) is not forced to a bigger window
    SDL_ShowCursor(wc.showCursor ? SDL_ENABLE : SDL_DISABLE);   // the game draws its own hand cursor
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (!context) { std::printf("SDL_GL_CreateContext: %s\n", SDL_GetError()); return 1; }
    SDL_GL_SetSwapInterval(0);                 // v2.2: not synchronised to the display (the console command vsync on turns it on)

    GlBackend backend;
    if (!backend.Init()) { std::printf("OpenGL 1.x functions not found\n"); return 1; }
    int pw, ph;
    SDL_GL_GetDrawableSize(window, &pw, &ph);
    backend.SetWindowSize(pw, ph);

    cfg.screenWidth = (float)pw;
    cfg.screenHeight = (float)ph;
    GamePlatform platform(data);
    platform.extraScriptFiles = extraLua;
    {   // (4.6) config.lua can take over what the exe loads, with no other file: loadScripts = { "data/scripts/my_mod.lua", ... } are loaded at every start once
        // the game's own scripts are up, in order (like a .lua file dragged onto the exe); replaceFiles = { ["scripts/gamelogic.lua"] = "mods/gamelogic.lua" } makes
        // every read of a file whose path ends that way read the other file instead (scripts, levels, anything ReadLuaFile opens). Paths are from the game's folder.
        std::string folder = configPath;
        size_t cut = folder.find_last_of("/\\");
        folder = cut == std::string::npos ? std::string() : folder.substr(0, cut + 1);
        const std::string autoload = configPath;
        if (FILE* af = std::fopen(autoload.c_str(), "rb")) {
            std::fclose(af);
            lua_State* A = luaL_newstate();
            if (luaL_loadfile(A, autoload.c_str()) == 0 && lua_pcall(A, 0, 0, 0) == 0) {
                lua_getglobal(A, "replaceFiles");
                if (lua_istable(A, -1)) {
                    std::vector<std::pair<std::string, std::string>> list;
                    for (lua_pushnil(A); lua_next(A, -2); lua_pop(A, 1)) {
                        if (lua_type(A, -2) != LUA_TSTRING || lua_type(A, -1) != LUA_TSTRING) continue;
                        std::string key = lua_tostring(A, -2), to = lua_tostring(A, -1);
                        for (char& c : key) if (c == '\\') c = '/';
                        const bool abs = (!to.empty() && (to[0] == '/' || to[0] == '\\')) || (to.size() > 1 && to[1] == ':');
                        list.push_back({key, abs ? to : folder + to});
                        std::printf("replaceFiles: %s -> %s\n", key.c_str(), list.back().second.c_str());
                    }
                    ab::SetFileReplacements(list);
                }
                lua_pop(A, 1);
                lua_getglobal(A, "loadScripts");
                if (lua_istable(A, -1)) {
                    for (int i = 1; ; i++) {
                        lua_rawgeti(A, -1, i);
                        if (!lua_isstring(A, -1)) { lua_pop(A, 1); break; }
                        std::string p = lua_tostring(A, -1);
                        lua_pop(A, 1);
                        const bool absolute = (!p.empty() && (p[0] == '/' || p[0] == '\\')) || (p.size() > 1 && p[1] == ':');
                        const std::string path = absolute ? p : folder + p;
                        if (FILE* sf = std::fopen(path.c_str(), "rb")) { std::fclose(sf); platform.extraScriptFiles.push_back(path); std::printf("loadScripts: %s\n", path.c_str()); }
                        else std::printf("loadScripts: %s not found\n", path.c_str());
                    }
                }
            }
            lua_close(A);
        }
    }
    platform.floatingScoreFont = wc.floatingScoreFont;
    // playVideo and openURL: the system opens the file or address (the default video player, the browser)
    platform.openExternal = [](const std::string& target) {
        std::string url = target;
        if (url.find("://") == std::string::npos) {                      // a file: make a full file:// address of it
            char full[4096];
#ifdef _WIN32
            if (_fullpath(full, target.c_str(), sizeof full)) url = full;
#else
            if (realpath(target.c_str(), full)) url = full;
#endif
            std::string enc;
            for (char c : url) { if (c == '\\') enc += '/'; else if (c == ' ') enc += "%20"; else enc += c; }
            url = std::string("file:///") + (!enc.empty() && enc[0] == '/' ? enc.substr(1) : enc);
        }
        if (SDL_OpenURL(url.c_str()) != 0) std::printf("could not open %s: %s\n", url.c_str(), SDL_GetError());
    };
    if ((!shotFrames || std::getenv("AB_CONSOLE")) && wc.debugTools && wc.console) StartConsole();   // AB_CONSOLE=1 also in a --screenshot run (tests)
    // --userdata <folder> keeps settings.lua / highscores.lua there; "original" is the folder the game itself
    // uses, %APPDATA%\Rovio\<product>, whose encrypted files are read and written in their own format
    if (userData.empty() && !shotFrames) userData = "original";     // like the game itself; --userdata . keeps saves in the working folder
    if (userData == "original") {
        const char* appData = std::getenv("APPDATA");
        if (appData) userData = std::string(appData) + "\\" + wc.publisher + "\\" + wc.product;
        else { std::printf("--userdata original: APPDATA is not set, using the working folder\n"); userData.clear(); }
    }
    if (!userData.empty()) ab::MakeDirectory(userData);      // v3.0: the save folder (%APPDATA%\\Rovio\\<product>) is made when it is missing, so settings.lua and highscores.lua can be written
    platform.SetUserDir(userData);
    std::printf("saves: %s\n", userData.empty() ? "(working folder)" : userData.c_str());

    // The sound device. The exe mixes in software and plays through DirectSound; here the same mixer
    // (platform.Audio()) is asked for blocks by SDL's audio thread.
    SDL_AudioDeviceID audioDevice = 0;
    if (audioOut.empty()) {
        SDL_AudioSpec want, have;
        bool audioOk = SDL_InitSubSystem(SDL_INIT_AUDIO) == 0;     // a machine without a sound device just plays silently
        SDL_zero(want);
        want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024;
        want.userdata = &platform;
        want.callback = [](void* user, Uint8* stream, int len) {
            ((GamePlatform*)user)->Audio().MixStereo((int16_t*)stream, len / 4, 44100);
        };
        audioDevice = audioOk ? SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0) : 0;
        if (audioDevice) {
            SDL_PauseAudioDevice(audioDevice, 0);
            std::printf("sound: %s, %d Hz, %d channels\n", SDL_GetCurrentAudioDriver(), have.freq, have.channels);
        }
        else std::printf("no sound: %s\n", SDL_GetError());
    }
    // the audio thread uses the platform: the device is closed before the platform goes, on every way out
    struct AudioCloser { SDL_AudioDeviceID id; ~AudioCloser() { if (id) SDL_CloseAudioDevice(id); } } audioCloser{audioDevice};
    std::vector<int16_t> audioCapture;
    platform.SetBackend(&backend, pw, ph);
    ScriptHost host(platform, cfg);
    platform.Attach(host);
    if (wc.box2d) {
        platform.requestedBox2D_ = wc.box2d;
        std::printf("config: Box2D %s forced by config.lua\n", wc.box2d == 21 ? "2.1.1" : "2.2.0");
    }
    host.RunString(("videoPath = \"" + wc.videoPath + "\"").c_str());       // v2.2: a script (or config.lua) can change it; playVideo(videoPath .. "/" .. name)
    if (!host.LoadScripts()) { std::printf("LOAD FAILED: %s\n", host.LastError().c_str()); return 1; }
    if (std::getenv("AB_MISSING")) host.TraceMissingGlobals(true);      // debug: at the end the names the scripts read that do not exist are listed
    if (!host.CreateStartUpAssets()) { std::printf("createStartUpAssets FAILED: %s\n", host.LastError().c_str()); return 1; }

    InputBridge input;
    // v2.2: playVideo plays inside the engine and returns when the video is over. Here are the frames of that wait: the game stands still,
    // the video is drawn, a click, Space, Return or Escape skips it, closing the window ends it.
    if (shotFrames && std::getenv("AB_VIDEO_SHOT")) platform.videoPump = [&]() {     // test: AB_VIDEO_FRAMES frames at 1/30 s, then a picture is saved to AB_VIDEO_SHOT
        int n = std::getenv("AB_VIDEO_FRAMES") ? std::atoi(std::getenv("AB_VIDEO_FRAMES")) : 30;
        for (int i = 0; i < n && platform.IsVideoPlaying(); i++) platform.VideoFrame(1.0 / 30.0);
        std::vector<unsigned char> pixels; int w, h;
        backend.ReadPixels(pixels, w, h);
        WritePngFile(std::getenv("AB_VIDEO_SHOT"), w, h, pixels.data());
        std::printf("wrote video frame %s\n", std::getenv("AB_VIDEO_SHOT"));
        platform.StopVideo();
    };
    if (!shotFrames) platform.videoPump = [&]() {
        Uint64 t0 = SDL_GetPerformanceCounter();
        while (platform.IsVideoPlaying()) {
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) { platform.RequestExit(); platform.StopVideo(); }
                else if (ev.type == SDL_MOUSEBUTTONDOWN || (ev.type == SDL_KEYDOWN && (ev.key.keysym.sym == SDLK_SPACE || ev.key.keysym.sym == SDLK_RETURN || ev.key.keysym.sym == SDLK_ESCAPE))) platform.StopVideo();
            }
            Uint64 t1 = SDL_GetPerformanceCounter();
            double dt = (double)(t1 - t0) / (double)SDL_GetPerformanceFrequency();
            t0 = t1;
            int vw, vh;
            SDL_GL_GetDrawableSize(window, &vw, &vh);
            backend.SetWindowSize(vw, vh);
            platform.VideoFrame(dt > 0.1 ? 0.1 : dt);
            SDL_GL_SwapWindow(window);
            SDL_Delay(1);
        }
        input.ReleaseAll();
    };
    if (startFps >= 0) platform.fpsLimit = startFps;
    // (4.6) 8.0.3 moves much of its menus by a fixed step a frame (the Daily Challenge shine turns 0.01 a frame), made for the phone's 60 frames a second:
    // it runs at 60 unless --fps or the fps console command says otherwise
    else if (host.IsClassic8()) platform.fpsLimit = 60;
    if (startVsync == 1) platform.vsync = true;
    bool startupDone = false;
    Uint64 limiterLast = SDL_GetPerformanceCounter();
    bool running = true, inactive = false;
    int titleW = -1, titleH = -1;
    int frame = 0;
    Uint64 last = SDL_GetPerformanceCounter();
    // (4.9) while Windows moves or sizes the window, the loop below waits inside SDL's event pump and draws nothing: the part of the
    // window that was off the screen stayed black until the move ended. The exe draws its whole window whatever covers it; here the
    // window is drawn again at once whenever it is shown again, moved or resized (SDL_WINDOWEVENT_EXPOSED / MOVED / SIZE_CHANGED, sent
    // from inside that wait), the game not moving on (dt 0)
    struct Redraw { SDL_Window* window; ab::GamePlatform* game; ab::GlBackend* gl; bool busy; } redraw{window, &platform, &backend, false};
    SDL_AddEventWatch([](void* data, SDL_Event* ev) -> int {
        Redraw* r = (Redraw*)data;
        if (ev->type != SDL_WINDOWEVENT || r->busy) return 1;
        if (ev->window.event != SDL_WINDOWEVENT_EXPOSED && ev->window.event != SDL_WINDOWEVENT_MOVED && ev->window.event != SDL_WINDOWEVENT_SIZE_CHANGED) return 1;
        r->busy = true;
        int w = 0, h = 0;
        SDL_GL_GetDrawableSize(r->window, &w, &h);
        r->gl->SetWindowSize(w, h);
        r->game->BeginFrame();
        r->game->RunFrame(0.0f);
        r->game->EndFrame();
        SDL_GL_SwapWindow(r->window);
        r->busy = false;
        return 1;
    }, &redraw);
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            // window pixels -> the game's screen units
            auto toScreen = [&](int x, int y) {
                int ww, wh;                                   // window points -> drawable pixels = screen units
                SDL_GetWindowSize(window, &ww, &wh);
                input.MouseMove(x * (float)pw / ww, y * (float)ph / wh);
            };
            switch (e.type) {
                case SDL_QUIT: running = false; break;
                case SDL_DROPFILE:      // v3.1: a file dropped on the window (as in the later PC exes): the scripts' onFileDropped, else a level or a script is loaded
                    if (e.drop.file) { platform.FileDropped(e.drop.file); SDL_free(e.drop.file); }
                    break;
                case SDL_KEYDOWN:
                    // Alt+Enter switches between the window and full screen, like the original exes
                    if (e.key.keysym.sym == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT)) {
                        if (!e.key.repeat) platform.SetFullScreen(!platform.IsFullScreen());
                        break;
                    }
                    // Ctrl+minus / Ctrl+plus slow down / speed up the game until it is closed
                    if ((e.key.keysym.mod & KMOD_CTRL) && wc.debugTools) {
                        SDL_Keycode k = e.key.keysym.sym;
                        if (k == SDLK_MINUS || k == SDLK_KP_MINUS) platform.AddSpeed(-0.25f);
                        else if (k == SDLK_EQUALS || k == SDLK_PLUS || k == SDLK_KP_PLUS) platform.AddSpeed(0.25f);
                    }
                    if (e.key.keysym.sym == SDLK_BACKSPACE) platform.TextBackspace();   // Classic 4.0 text input fields
                    input.KeyDown(MapKey(e.key.keysym.sym));
                    break;
                case SDL_TEXTINPUT: platform.TextTyped(e.text.text); break;
                case SDL_KEYUP: input.KeyUp(MapKey(e.key.keysym.sym)); break;
                case SDL_MOUSEMOTION: toScreen(e.motion.x, e.motion.y); break;
                case SDL_MOUSEBUTTONDOWN:
                case SDL_MOUSEBUTTONUP: {
                    toScreen(e.button.x, e.button.y);
                    const char* name = e.button.button == SDL_BUTTON_LEFT ? "LBUTTON"
                                     : e.button.button == SDL_BUTTON_RIGHT ? "RBUTTON" : "MBUTTON";
                    if (e.type == SDL_MOUSEBUTTONDOWN) input.KeyDown(KeyIndex(name)); else input.KeyUp(KeyIndex(name));
                    break;
                }
                case SDL_MOUSEWHEEL: {
                    // (4.2) Angry Birds Friends: the wheel over the profile / scores panel on the right only scrolls it, over the game it only zooms
                    bool overProfile = false;
                    if (friendsWheelSplit) {
                        int mx = 0, my = 0, ww2 = 1, wh2 = 1;
                        SDL_GetMouseState(&mx, &my); SDL_GetWindowSize(window, &ww2, &wh2);
                        overProfile = ww2 > 0 && (float)mx / (float)ww2 >= 0.77f;
                    }
                    // (4.6) 8.0.3 zooms with the scripts' own camera (5% a notch); Shift makes it a quarter of that, as Shift slows the other games' wheel zoom
                    const float notch = (host.IsClassic8() && (SDL_GetModState() & KMOD_SHIFT)) ? 0.25f : 1.0f;
                    if (!friendsWheelSplit || overProfile) input.Wheel((float)e.wheel.y * notch);
                    if (!overProfile) { platform.SetWheelFine((SDL_GetModState() & KMOD_SHIFT) != 0); platform.Wheel(e.wheel.y); }
                    break;
                }
                case SDL_WINDOWEVENT:
                    if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) input.ReleaseAll();
                    // the scripts pause the game when the window is left (gamePaused) and get gameResumed back
                    if ((e.window.event == SDL_WINDOWEVENT_FOCUS_LOST || e.window.event == SDL_WINDOWEVENT_MINIMIZED) && !inactive) {
                        inactive = true;
                        if (audioDevice) SDL_PauseAudioDevice(audioDevice, 1);     // no sound while the window is not the one in use
                        host.GamePaused();
                    } else if ((e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED || e.window.event == SDL_WINDOWEVENT_RESTORED) && inactive) {
                        inactive = false;
                        if (audioDevice) SDL_PauseAudioDevice(audioDevice, 0);
                        host.GameResumed();
                    }
                    break;
                default: break;
            }
        }

        Uint64 now = SDL_GetPerformanceCounter();
        static const char* testDt = std::getenv("AB_TESTDT");   // test runs: seconds per frame (default 1/30)
        float dt = shotFrames ? (testDt ? (float)std::atof(testDt) : 1.0f / 30.0f) : (float)((now - last) / (double)SDL_GetPerformanceFrequency());
        last = now;
        if (dt > 0.1f) dt = 0.1f;                    // after a stall, do not jump ahead
        // Frame times from the timer jitter by a millisecond or two even when the display is steady, which shows as
        // stutter in the motion. Short frames are averaged over the last four; a real stall is passed on as it is.
        if (!shotFrames) {
            static float recent[4] = {0, 0, 0, 0};
            static int recentAt = 0, recentCount = 0;
            if (dt < 0.05f) {
                recent[recentAt] = dt; recentAt = (recentAt + 1) % 4; if (recentCount < 4) recentCount++;
                float sum = 0; for (int i = 0; i < recentCount; i++) sum += recent[i];
                dt = sum / recentCount;
            } else recentCount = 0;
        }
        Uint64 frameStart = now;

        int rw, rh;
        if (platform.TakeResolutionRequest(rw, rh)) SDL_SetWindowSize(window, rw, rh);
        bool wantFull;
        if (platform.TakeFullScreenRequest(wantFull)) {
            SDL_SetWindowFullscreen(window, wantFull ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
#ifdef _WIN32
            SetGameIcon(window, wc.name);           // the title bar exists again now: give it its icon
#endif
        }
        float warpX, warpY;
        if (platform.TakeMouseWarp(warpX, warpY)) {   // Classic 4.0 setMousePosition: screen units -> window points
            int ww = 1, wh = 1, dw = 1, dh = 1;
            SDL_GetWindowSize(window, &ww, &wh);
            SDL_GL_GetDrawableSize(window, &dw, &dh);
            if (dw <= 0 || dh <= 0) { dw = ww; dh = wh; }
            SDL_WarpMouseInWindow(window, (int)(warpX * ww / dw), (int)(warpY * wh / dh));
        }
        if (platform.ExitRequested()) running = false;
        for (size_t i = 0; i < wheels.size(); i++)
            if (wheels[i].first == frame) { input.Wheel((float)wheels[i].second); platform.Wheel(wheels[i].second); }
        for (size_t i = 0; i < typed.size(); i++) if (typed[i].first == frame) platform.TextTyped(typed[i].second);
        for (size_t i = 0; i < keys.size(); i++) {
            // (4.6) --key <frame> SHIFT+9: the keys of a combination go down together (in the order given) and up together three frames later
            if (keys[i].first == frame || keys[i].first + 3 == frame) {
                const std::string& combo = keys[i].second;
                size_t start = 0;
                while (start <= combo.size()) {
                    size_t plus = combo.find('+', start);
                    if (plus == start) plus = combo.find('+', start + 1);   // a lone "+" key
                    std::string part = combo.substr(start, plus == std::string::npos ? std::string::npos : plus - start);
                    if (keys[i].first == frame) input.KeyDown(KeyIndex(part)); else input.KeyUp(KeyIndex(part));
                    if (plus == std::string::npos) break;
                    start = plus + 1;
                }
            }
        }
        for (size_t i = 0; i < clicks.size(); i++) {
            const Click& c = clicks[i];
            if (c.frame == frame) { input.MouseMove(c.x, c.y); input.KeyDown(KeyIndex("LBUTTON")); }
            if (c.length > 3 && frame > c.frame && frame <= c.frame + 20) {
                float t = (frame - c.frame) / 20.0f;
                input.MouseMove(c.x + (c.x2 - c.x) * t, c.y + (c.y2 - c.y) * t);
            }
            if (c.frame + c.length == frame) input.KeyUp(KeyIndex("LBUTTON"));
        }
        static int forcedW = 0, forcedH = 0;            // test: the offscreen surface keeps its size, so the new size is reported to the game and the backend directly
        for (const TimedResize& r : resizes) if (r.frame == frame) { forcedW = r.w; forcedH = r.h; }
        SDL_GL_GetDrawableSize(window, &pw, &ph);
        if (forcedW > 0) { pw = forcedW; ph = forcedH; }
        if (pw != titleW || ph != titleH) {              // the title ends with the size of the game: "Angry Birds (1024x600)"
            titleW = pw; titleH = ph;
            std::string title = wc.name + " (" + std::to_string(pw) + "x" + std::to_string(ph) + ")";
            SDL_SetWindowTitle(window, title.c_str());
        }
        backend.SetWindowSize(pw, ph);
        platform.Resize(pw, ph);                        // the screen is the window
        input.Apply(host.State());
        if (!startupDone) { startupDone = true; for (const std::string& l : startupCmds) platform.ConsoleCommand(l); }
        for (const auto& tc : timedCmds) if (tc.first == frame) platform.ConsoleCommand(tc.second);
        for (const std::string& l : TakeConsoleLines()) platform.ConsoleCommand(l);
        { bool v; if (platform.TakeVsyncChange(v)) SDL_GL_SetSwapInterval(v ? 1 : 0); }
        platform.BeginFrame();
        platform.SetSpeedBoost(wc.debugTools && (SDL_GetModState() & KMOD_ALT) != 0);     // holding Alt doubles the speed (Shift is the games' own zoom / editor key)
        platform.RunFrame(dt);
        SDL_ShowCursor((wc.showCursor || platform.NeedsSystemCursor()) ? SDL_ENABLE : SDL_DISABLE);   // editors whose scripts draw no hand cursor
        platform.EndFrame();
        input.EndFrame();
        if (!audioOut.empty()) {                          // test mode: one frame is 1/30 s of sound
            size_t at = audioCapture.size();
            audioCapture.resize(at + 1470 * 2);
            platform.Audio().MixStereo(&audioCapture[at], 1470, 44100);
        }
        if (!host.LastError().empty()) { std::printf("script error: %s\n", host.LastError().c_str()); return 1; }
        frame++;

        if (shotFrames && frame >= shotFrames) {
            std::vector<unsigned char> pixels;
            int w, h;
            backend.ReadPixels(pixels, w, h);
            WritePngFile(shot.c_str(), w, h, pixels.data());
            std::printf("wrote %s (%dx%d)\n", shot.c_str(), w, h);
            if (std::getenv("AB_MISSING")) { std::printf("missing globals:"); for (const std::string& m : host.MissingGlobals()) std::printf(" %s", m.c_str()); std::printf("\n"); }
            if (!audioOut.empty()) {
                uint32_t bytes = (uint32_t)(audioCapture.size() * 2);
                unsigned char head[44] = {'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xAC,0,0,0x10,0xB1,2,0,4,0,16,0,'d','a','t','a'};
                uint32_t riff = bytes + 36;
                std::memcpy(head + 4, &riff, 4); std::memcpy(head + 40, &bytes, 4);
                FILE* wf = std::fopen(audioOut.c_str(), "wb");
                if (wf) { std::fwrite(head, 1, 44, wf); std::fwrite(audioCapture.data(), 1, bytes, wf); std::fclose(wf); }
                std::printf("wrote %s\n", audioOut.c_str());
            }
            break;
        }
        Uint64 beforeSwap = SDL_GetPerformanceCounter();
        SDL_GL_SwapWindow(window);
        if ((!shotFrames || startFps > 0) && platform.fpsLimit > 0) {              // fps N: wait out the rest of the frame (sleep while there is time, then spin)
            Uint64 freq = SDL_GetPerformanceFrequency(), target = freq / (Uint64)platform.fpsLimit;
            for (;;) {
                Uint64 t = SDL_GetPerformanceCounter();
                if (t - limiterLast >= target) { limiterLast = (t - limiterLast > target * 2) ? t : limiterLast + target; break; }
                if ((target - (t - limiterLast)) * 1000 / freq > 2) SDL_Delay(1);
            }
        } else limiterLast = SDL_GetPerformanceCounter();
        if (!shotFrames && std::getenv("AB_SLOWFRAMES")) {       // set AB_SLOWFRAMES=1 to list frames that took long and where the time went
            double f = (double)SDL_GetPerformanceFrequency(), end = (double)SDL_GetPerformanceCounter();
            double total = (end - frameStart) / f * 1000.0;
            if (total > (std::getenv("AB_SLOWMS") ? std::atof(std::getenv("AB_SLOWMS")) : 25.0)) std::printf("slow frame %d: %.1f ms (game %.1f, swap %.1f)\n", frame, total, (beforeSwap - frameStart) / f * 1000.0, (end - beforeSwap) / f * 1000.0);
        }
    }
    // v3.1: closing the window is the phone being sent to the background: gamePaused saves settings.lua there (Friends 2.0.0 keeps the
    // finished tutorial only in memory until then, so it was lost when the window was closed)
    if (!inactive && !shotFrames) host.GamePaused();
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

// A crash must not close the console window before the message can be read: after an unhandled exception,
// an uncaught C++ exception or a failed start the console waits for Enter.
static void WaitForEnter() {
#ifdef _WIN32
    if (!_isatty(_fileno(stdin))) return;                     // output is redirected: nobody is there to press Enter
#else
    if (!isatty(0)) return;
#endif
    std::printf("\nPress Enter to close this window.\n");
    std::fflush(stdout);
    int c;
    while ((c = std::getchar()) != '\n' && c != EOF) {}
}
#ifdef _WIN32
// Prints the calling functions (needs the .pdb next to the exe, which a Debug build has)
static void PrintStack() {
    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(proc, nullptr, TRUE);
    void* frames[48];
    int n = CaptureStackBackTrace(0, 48, frames, nullptr);
    std::printf("Stack:\n");
    for (int i = 0; i < n; i++) {
        char buf[sizeof(SYMBOL_INFO) + 256] = {};
        SYMBOL_INFO* sym = (SYMBOL_INFO*)buf;
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 255;
        DWORD64 addr = (DWORD64)frames[i], disp = 0;
        DWORD lineDisp = 0;
        IMAGEHLP_LINE64 line = {};
        line.SizeOfStruct = sizeof(line);
        if (SymFromAddr(proc, addr, &disp, sym)) {
            if (SymGetLineFromAddr64(proc, addr, &lineDisp, &line)) std::printf("  %s  (%s:%lu)\n", sym->Name, line.FileName, line.LineNumber);
            else std::printf("  %s\n", sym->Name);
        } else std::printf("  %p\n", frames[i]);
    }
    std::fflush(stdout);
}
static int OnCrtReport(int type, char* message, int* returnValue) {
    std::printf("\n%s\n", message);
    PrintStack();
    WaitForEnter();
    std::exit(3);
    (void)type; (void)returnValue;
    return TRUE;
}
static LONG WINAPI OnCrash(EXCEPTION_POINTERS* info) {
    std::printf("\nThe game crashed: exception 0x%08lx at %p\n", (unsigned long)info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress);
    if (FILE* f = std::fopen("crash.txt", "w")) {   // (4.9.2) also in a file, in case the console window goes with the game
        std::fprintf(f, "exception 0x%08lx at %p\n", (unsigned long)info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress);
        std::fclose(f);
    }
    PrintStack();
    WaitForEnter();
    return EXCEPTION_EXECUTE_HANDLER;
}
// (4.9.2) the ends that skipped OnCrash and closed the game without a word: a stack overflow (the handler had no stack left to run on), abort(),
// an invalid argument to the C runtime and std::terminate. A vectored handler sees a stack overflow first, on the stack kept back for it
static LONG WINAPI OnFirstChance(EXCEPTION_POINTERS* info) {
    if (info->ExceptionRecord->ExceptionCode == EXCEPTION_STACK_OVERFLOW) {
        std::printf("\nThe game crashed: stack overflow at %p (a function calling itself without end)\n", info->ExceptionRecord->ExceptionAddress);
        if (FILE* f = std::fopen("crash.txt", "w")) { std::fprintf(f, "stack overflow at %p\n", info->ExceptionRecord->ExceptionAddress); std::fclose(f); }
        PrintStack();
        WaitForEnter();
        ExitProcess(3);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
static void OnAbort(int) { std::printf("\nThe game stopped: abort()\n"); PrintStack(); WaitForEnter(); ExitProcess(3); }
static void OnTerminate() { std::printf("\nThe game stopped: std::terminate\n"); PrintStack(); WaitForEnter(); ExitProcess(3); }
static void OnInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned, uintptr_t) {
    std::printf("\nThe game stopped: an invalid argument to the C runtime\n"); PrintStack(); WaitForEnter(); ExitProcess(3);
}
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    SetUnhandledExceptionFilter(OnCrash);
    { ULONG keep = 64 * 1024; SetThreadStackGuarantee(&keep); }
    AddVectoredExceptionHandler(1, OnFirstChance);
    std::signal(SIGABRT, OnAbort);
    std::set_terminate(OnTerminate);
    _set_invalid_parameter_handler(OnInvalidParameter);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#ifdef _DEBUG
    _CrtSetReportHook2(_CRT_RPTHOOK_INSTALL, OnCrtReport);
#endif
#endif
    int result = 1;
    try {
        result = GameMain(argc, argv);
    } catch (const std::exception& e) {
        std::printf("\nThe game stopped: %s\n", e.what());
    } catch (...) {
        std::printf("\nThe game stopped with an unknown error.\n");
    }
    if (result != 0) WaitForEnter();
    else {                                     // closed normally: leave at once, so the console window closes too (a thread waiting for console input must not hold the process)
        std::fflush(stdout); std::fflush(stderr);
#ifdef _WIN32
        ExitProcess(0);
#else
        _exit(0);
#endif
    }
    return result;
}
