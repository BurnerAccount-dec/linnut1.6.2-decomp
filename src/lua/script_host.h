// Owns the Lua state: sets up the globals and tables the scripts expect, loads the scripts in the
// order the exe does, and calls the engine-to-script callbacks (ENGINE_SPEC.md section 3).
#pragma once
#include <set>
#include <string>
#include <vector>

extern "C" {
#include "lua.h"
}
#include "lua/platform.h"

namespace ab {

struct BootConfig {
    std::string commonScriptPath;             // Angry Birds Space: scripts_common holds gamelogic.lua (config.lua commonScriptPath)
    std::string scriptPath = "scripts";       // folder with gamelogic.lua, blocks.lua, ...
    std::string imagePath = "images/1024X768";   // the script takes the part after the first "/" as the asset profile (keys of loadlist.lua)
    std::string fontPath = "fonts";
    std::string audioPath = "audio";
    std::string localizationPath = "localization";
    std::string levelPath = "levels";
    std::string userPath = ".";               // where settings.lua and highscores.lua live
    std::string deviceModel = "windows";
    float screenWidth = 1024, screenHeight = 768;
    bool isLiteVersion = false;
    bool isBetaVersion = false;
    bool seasonsProduct = false;               // (4.2) the game is an Angry Birds Seasons: its backgrounds follow the camera's height by their parallax speed
    bool classic8 = false;                     // (4.6) Angry Birds 8.x (the iPhone / iPad 8.0.3): one scripts folder, which the exe also gives as commonScriptPath
    bool seasons4 = false;                     // Seasons 4.x: commonScriptPath holds gamelogic.lua like Space / Star Wars, but it is neither of them
    bool showCursor = true;                    // config.lua: false means the game draws its own cursor (Seasons 2.2.0 reads the global showCursor)
};

class ScriptHost {
public:
    ScriptHost(Platform& platform, const BootConfig& config);
    ~ScriptHost();
    ScriptHost(const ScriptHost&) = delete;
    ScriptHost& operator=(const ScriptHost&) = delete;

    // Loads starLimits, loadlist, gamelogic, blocks, particles. False (and lastError) on a Lua error.
    bool LoadScripts();
    // Development aid: remember every global that a script reads and finds nil.
    void TraceMissingGlobals(bool on);
    const std::vector<std::string>& MissingGlobals() const { return missing_; }

    // Callbacks into the scripts. A callback that does not exist is skipped.
    bool CreateStartUpAssets() { return Call("createStartUpAssets"); }
    bool Initialize() { return Call("initialize"); }
    bool Update(float dt, float realDt);
    bool IsStarWars() const { return starWars_; }   // Angry Birds Star Wars: the common script path holds gamelogic.lua
    bool IsSpace() const { return space_; }    // Angry Birds Space: the scripts load their own block files; the exe calls draw() after update()
    bool IsRio() const { return rio_; }        // Angry Birds Rio: data in many files, and the exe calls draw() after update()
    bool IsSeasons4() const { return config_.seasons4; }
    bool IsSeasonsProduct() const { return config_.seasonsProduct; }
    const std::string& ScriptPath() const { return config_.scriptPath; }   // Seasons 4.x (scripts_common/gamelogic.lua, JSON sheets)
    bool IsMobileData() const { return mobileData_; }
    bool IsSeasons6() const { return seasons6_; }   // 6.6.2 (iPhone): the native services of seasons6_natives.lua
    bool IsStella() const { return stella_; }   // an .ipa / .apk game: its scripts move many things by a fixed step per update
    bool IsClassic8() const { return config_.classic8; }   // (4.6) Angry Birds 8.x (8.0.3): its exe has Box2D 2.3 (b2MotorJoint, b2RopeJoint, b2WheelJoint)
    bool IsFirstGame() const { return first_; }   // Angry Birds 1.0: no loadlist.lua, blocks start asleep
    bool Draw() { return Call("draw"); }
    void RunString(const char* code);             // test hook: runs a snippet among the scripts' globals
    bool BirdCollision(const std::string& a, const std::string& b, float force, float damage);
    bool BlockCollision(const std::string& a, const std::string& b, float force, bool wasDamageDone, float damage = 0);
    // Angry Birds Star Wars (0x42f9d0): birdCollision(a, b, force, damage, pointX, pointY, normalX, normalY) and
    // blockCollision(a, b, force, wasDamageDone, false, damage, pointX, pointY, normalX, normalY)
    bool BirdCollisionSW(const std::string& a, const std::string& b, float force, float damage, const float pn[4]);
    bool BlockCollisionSW(const std::string& a, const std::string& b, float force, bool wasDamageDone, float damage, const float pn[4]);
    bool RemoveBlocks() { return Call("removeBlocks"); }
    bool ApplyForcesAtPhysicsStep() { return Call("applyForcesAtPhysicsStep"); }   // 3.x: applyForce(...) queues a function, run before every physics step
    bool ClearLuaForceFunctions() { return Call("clearLuaForceFunctions"); }
    bool PerStepForces() { return Call("__abPerStepForces"); }
    bool GamePaused() { return Call("gamePaused"); }
    bool GameResumed() { return Call("gameResumed"); }
    bool ResolutionChanged(float w, float h);
    bool UpdateValues() { return Call("updateValues"); }
    bool CalculatePlaytime() { return Call("calculatePlaytime"); }

    lua_State* State() { return L_; }
    const std::string& LastError() const { return error_; }

private:
    std::set<std::string> reportedErrors_;      // frame errors already printed (Space builds go on after them)
    bool rio_ = false;
    bool first_ = false;
    bool pausePops_ = false;
    bool iapOff_ = false;
    bool mobileData_ = false;      // an .ipa / .apk game (deviceModel iphone, ipad or android)
    bool nativeDots_ = false;
    bool space_ = false;
    bool friends2_ = false;   // Angry Birds Friends 2.0.0 (scripts/TutorialMode.lua)
    bool stella_ = false;     // Angry Birds Stella 1.0.0 (scripts/PolaroidMode.lua)
    bool seasons6_ = false;   // Angry Birds Seasons 6.6.2 (iPhone)
    bool starWars_ = false;
    bool Call(const char* name);
    bool DrawEditorOverlay();
    bool CallWithArgs(const char* name, int nargs);   // args already pushed after the function slot
    bool RunFile(const std::string& path);
    void SetString(const char* name, const std::string& v);
    void SetEnvField(const char* name);
    void GetEnvField(const char* name);
    int LoadInEnv(const std::string& path);
    void NewGlobalTable(const char* name);
    void LoadPersisted(const char* tableName, const char* fileName, bool onlyIfExists = false);
    bool IsSpaceDataFolder() const;

    Platform& platform_;
    BootConfig config_;
    lua_State* L_;
    std::string error_;
    std::vector<std::string> missing_;
};

}  // namespace ab
