// Runs the real scripts with the software renderer and writes frames as PNG files, so the output of
// the drawing code can be looked at without a window.
// Usage: ab_render_test <scripts folder> <data folder> <output prefix> <frame> [<frame> ...]
// Every frame advances the game by 1/30 s; a PNG is written after each listed frame number.
#include <cstdio>
#include <cstdlib>
#include <set>
#include <vector>
#include <string>

#include "engine/game_platform.h"
#include "engine/input.h"

using namespace ab;

int main(int argc, char** argv) {
    if (argc < 5) { std::printf("usage: %s <scripts> <data> <output prefix> <frame>...\n", argv[0]); return 2; }
    BootConfig cfg;
    cfg.scriptPath = argv[1];
    cfg.imagePath = "images/pc_build";
    cfg.fontPath = "fonts/pc_build";
    // a game with scripts_common (Space, Star Wars, Stella, Classic 4.0, Seasons 4.x): RT_COMMON=<scripts_common folder>, RT_IMAGES / RT_FONTS for its asset profile,
    // RT_SEASONS4=1 for Classic 4.0 and Seasons 4.x; AB_EXEC_FRAME / AB_EXEC run a snippet on a frame
    if (const char* v = std::getenv("RT_COMMON")) cfg.commonScriptPath = v;
    if (const char* v = std::getenv("RT_IMAGES")) cfg.imagePath = v;
    if (const char* v = std::getenv("RT_FONTS")) cfg.fontPath = v;
    if (std::getenv("RT_SEASONS4")) cfg.seasons4 = true;
    if (const char* v = std::getenv("RT_W")) cfg.screenWidth = (float)std::atof(v);          // a window of another size (a wide one shows the borders of a restricted aspect ratio)
    if (const char* v = std::getenv("RT_H")) cfg.screenHeight = (float)std::atof(v);
    GamePlatform platform(argv[2]);
    SoftwareBackend backend;
    platform.SetBackend(&backend, (int)cfg.screenWidth, (int)cfg.screenHeight);
    ScriptHost scripts(platform, cfg);
    platform.Attach(scripts);
    if (!scripts.LoadScripts()) { std::printf("LOAD FAILED: %s\n", scripts.LastError().c_str()); return 1; }
    if (!scripts.CreateStartUpAssets()) { std::printf("createStartUpAssets FAILED: %s\n", scripts.LastError().c_str()); return 1; }
    std::set<int> wanted;
    int last = 0;
    for (int i = 4; i < argc; i++) { wanted.insert(std::atoi(argv[i])); last = std::max(last, std::atoi(argv[i])); }
    // RT_CLICK="frame:x:y,frame:x:y": a click (the button goes down on that frame and up three frames later) at the given screen position
    InputBridge input;
    struct Click { int frame; float x, y; };
    std::vector<Click> clicks;
    if (const char* v = std::getenv("RT_CLICK")) {
        std::string t = v;
        size_t pos = 0;
        while (pos < t.size()) {
            size_t e = t.find(',', pos); if (e == std::string::npos) e = t.size();
            Click c; if (std::sscanf(t.substr(pos, e - pos).c_str(), "%d:%f:%f", &c.frame, &c.x, &c.y) == 3) clicks.push_back(c);
            pos = e + 1;
        }
    }
    const int lbutton = KeyIndex("LBUTTON");
    for (int frame = 1; frame <= last; frame++) {
        for (const Click& c : clicks) {
            if (c.frame == frame) { input.MouseMove(c.x, c.y); input.KeyDown(lbutton); }
            if (c.frame + 3 == frame) input.KeyUp(lbutton);
        }
        if (!clicks.empty()) input.Apply(scripts.State());
        platform.BeginFrame();
        platform.RunFrame(1.0f / 30.0f);
        platform.EndFrame();
        if (!clicks.empty()) input.EndFrame();
        if (!scripts.LastError().empty()) { std::printf("frame %d: %s\n", frame, scripts.LastError().c_str()); return 1; }
        if (wanted.count(frame)) {
            char name[512];
            std::snprintf(name, sizeof name, "%s_%04d.png", argv[3], frame);
            backend.WritePng(name);
            std::printf("wrote %s\n", name);
        }
    }
    return 0;
}
