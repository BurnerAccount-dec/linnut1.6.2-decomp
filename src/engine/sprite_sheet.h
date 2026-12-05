// Sprite sheet (.dat, "KA3D") reader. Original: game::SpriteSheet::load (0x439e00), and the lookups
// game::Resources::spriteQuery a/b/c/d (0x435260 / 0x435360 / 0x435460 / 0x435560), which return the
// raw signed 16-bit width, height, pivotX, pivotY of a sprite found by name (across all loaded sheets).
//
// File layout (all numbers big endian):
//   "KA3D"  u32 length (file size - 8)
//   "SPRT"  u32 chunk size
//   u16 imageCount (1), per image: u16 nameLength, name           e.g. "INGAME_BLOCKS_1.png"
//   u16 spriteCount, per sprite: u16 nameLength, name, then s16 x, y, w, h, pivotX, pivotY
#pragma once
#include <cstdint>
#include <map>
#include <unordered_map>
#include <utility>
#include <string>
#include <vector>

#include "engine/png_decoder.h"

namespace ab {

struct Sprite {
    std::string name;
    int x = 0, y = 0, w = 0, h = 0, pivotX = 0, pivotY = 0;
};

struct SpriteSheet {
    std::string image;                 // the png this sheet cuts from
    std::string directory;             // the folder the .dat was loaded from (the png is beside it)
    std::vector<Sprite> sprites;
    int order = 0;                     // load order: when two sheets have a sprite of one name, the later one wins
};

// One composite sprite (a "COMP" entry of a *_composprites.dat file): sprites placed relative to one
// origin. The size and origin are computed from the parts' sprites (0x43af10).
struct CompoPart { std::string sprite; int x = 0, y = 0; float fx = 0, fy = 0, scale = 1, angle = 0; bool exact = false; float scaleY = 0; bool flipX = false; bool flipY = false, hidden = false; };   // flipY / hidden: Classic 4.0 setCompoSpriteEntry (flipY, visible)   // scaleY 0: the same as scale; flipX: RVIO flag 0x100   // exact: made by setupCompoObject, placed at (fx, fy) with its own scale and angle
struct CompoSprite {
    std::string name;
    std::vector<CompoPart> parts;
    bool topFirst = false;   // (4.6) a .compo.json (Seasons 6.6.2, 8.0.3) lists its top part first (BUTTON_SFX_OFF: the cross, then the button), so it is drawn from the last part up
};

// Parses a *_composprites.dat file image.
bool ParseCompoSpriteSet(const std::vector<uint8_t>& bytes, std::vector<CompoSprite>& out, std::string* error);

// v4.6: Seasons 6.6.2 keeps its sheets as pixel streams (NAME.stream.7z beside NAME.sheet.json): an LZMA 7z holding one record per
// sprite (40 byte header, then the pixels with their extruded border). Loading the sheet's json builds the atlas; this returns it
// for the path "<folder>/<meta image>" (nullptr when that file is not a stream sheet).
const Image* StreamAtlas(const std::string& path);
// Reads a NAME.sheet.json (and, for a stream sheet, decodes its atlas).
bool ParseSheetJson(const std::string& file, SpriteSheet& out, std::string* error);

// Parses a .dat file image. Returns false (with a reason in *error) if it is malformed.
bool ParseSpriteSheet(const std::vector<uint8_t>& bytes, SpriteSheet& out, std::string* error);

// All loaded sheets, looked up by sprite name like the exe's hashtable.
class SpriteLibrary {
public:
    bool Load(const std::string& key, const std::string& file, std::string* error);
    void Release(const std::string& key);
    // A sheet made at run time (the Hatchery's painted eggs); the png it cuts from is looked up by the platform
    void Add(const std::string& key, SpriteSheet sheet) { sheet.order = ++loaded_; cache_.clear(); sheets_[key] = std::move(sheet); }
    const SpriteSheet* Sheet(const std::string& key) const { auto it = sheets_.find(key); return it == sheets_.end() ? nullptr : &it->second; }
    const Sprite* Find(const std::string& sprite) const;
    // Same, and also the sheet it belongs to.
    const Sprite* Find(const std::string& sprite, const SpriteSheet** sheet) const;

    // Composite sprites, looked up by name in the loaded sets.
    bool LoadCompoSet(const std::string& key, const std::string& file, std::string* error);
    void ReleaseCompoSet(const std::string& key) { compoCache_.clear(); compoSets_.erase(key); compoOrder_.erase(key); }
    const CompoSprite* FindCompo(const std::string& name) const;
    // a composite made while the game runs (setupCompoObject); a name used again replaces the earlier one
    void AddCompo(const CompoSprite& c);
    // Size and origin of a composite: the union of its parts' rectangles (each part's sprite is placed
    // at (x, y) minus its pivot). width/height are the extent, originX/originY the distance of the
    // composite's (0, 0) from the top left corner.
    void CompoExtent(const CompoSprite& c, int& width, int& height, int& originX, int& originY) const;
private:
    std::map<std::string, SpriteSheet> sheets_;
    int loaded_ = 0;
    // name -> sprite and sheet, filled by Find, cleared whenever a sheet is loaded or released
    mutable std::unordered_map<std::string, std::pair<const Sprite*, const SpriteSheet*>> cache_;
    std::map<std::string, std::vector<CompoSprite>> compoSets_;
    mutable std::unordered_map<std::string, const CompoSprite*> compoCache_;   // name -> composite (or none), cleared whenever a set changes
    std::map<std::string, int> compoOrder_;   // load order of each set, the latest wins like the sheets
};

}  // namespace ab
