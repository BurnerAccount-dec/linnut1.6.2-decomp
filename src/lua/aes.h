// AES-256 decryption in CBC mode with a zero IV and PKCS#7 padding: the cipher the exe uses for
// its level files (and the *_1.lua scripts). Key: the 32 characters the Game constructor writes at
// this+0x2c4 (0x4058d2..0x405a43), see kLevelKey. Decrypted levels are Lua 5.1 bytecode.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <functional>
#include <utility>

namespace ab {

extern const char kLevelKey[33];
// Key of the save files (settings.lua, highscores.lua written with saveLuaFile(..., appData = true)):
// the string the Game constructor writes at this+0x2b8.
extern const char kSaveKey[33];
// Script key of Angry Birds Seasons.
extern const char kSeasonsKey[33];
// Script key of Angry Birds Space.
extern const char kSpaceKey[33];
extern const char kSeasonsSaveKey[33];
// Script keys of Angry Birds Star Wars and Star Wars II (the decrypted file is a 7z archive).
extern const char kStarWarsKey[33];
extern const char kStarWars2Key[33];
// Script key of Angry Birds Friends (same container: AES, then 7z).
extern const char kFriendsKey[33];
// Save key of Angry Birds Space (settings.lua, highscores.lua, bi_data.lua, ...): built by the exe at 0x496180 next to the script key at 0x4960a0.
extern const char kSpaceSaveKey[33];
extern const char kStarWarsSaveKey[33];

// Returns false when the size is not a multiple of 16 or the padding is wrong.
bool AesDecryptCbc(const uint8_t key[32], const std::vector<uint8_t>& in, std::vector<uint8_t>& out);

// Encrypts with the same cipher (zero IV, PKCS#7 padding added here).
void AesEncryptCbc(const uint8_t key[32], const std::vector<uint8_t>& in, std::vector<uint8_t>& out);

// Reads a save file. `encrypted` tells whether it was an original encrypted one (decrypts with kSaveKey
// to text); otherwise the text is the file as it is. Returns false when the file cannot be opened.
void SetSaveDeviceTables(bool on);   // Classic 4.0 / Seasons 4.x scripts read the per-device tables of a save
void SetSaveFamilySpace(bool space);   // Space and Star Wars saves are read only by those games
// Writes a save file so that a crash or a closed window cannot leave half a file: the bytes go to <path>.tmp first, the previous file is kept as <path>.bak, then the new file replaces the old one in one step
bool WriteFileSafely(const std::string& path, const std::vector<uint8_t>& bytes);
bool ReadSaveFile(const std::string& path, std::string& text, bool& encrypted, const char** keyUsed = nullptr);

// Reads a Lua file. If it is an encrypted one (it decrypts with kLevelKey to Lua bytecode or to plain
// Lua text) the decrypted content is returned, otherwise the file as it is (plain text or plain
// bytecode). Returns false when the file cannot be opened.
bool ReadLuaFile(const std::string& path, std::vector<uint8_t>& bytes);

// (4.6) every file ReadLuaFile reads can be swapped or changed. SetFileReplacements: (end of path, file to read instead) pairs from config.lua's replaceFiles.
// SetReadFileHook: called with the path asked for, the bytes read (decrypted) and whether the file was there; it returns -1 (no such file), 0 (as read)
// or 1 (bytes were replaced). The scripts' engine.on("readFile") handlers are behind it.
void SetFileReplacements(const std::vector<std::pair<std::string, std::string>>& list);
void SetReadFileHook(std::function<int(const std::string&, std::vector<uint8_t>&, bool)> hook);

}  // namespace ab
