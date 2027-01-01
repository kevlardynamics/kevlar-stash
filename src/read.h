// Reads what Jason and Lucia own, from the save the game is playing. Script fiber only. Nothing is ever changed.
#pragma once
#include <string>
#include <cstdint>
#include "things.h"

namespace kv {
inline constexpr uint32_t kBuild = 1794606036u;  // 1.0.2.1
bool ready(std::string* why);  // the build it was made for, and every command it needs
bool playing();                // there is a character, and no loading screen
bool read(Bag* out, const Bag* clothesOf = nullptr);           // false: nothing to read right now
long long cash();               // what the character has in the wallet right now
std::string explore(std::string (*name)(uint32_t));  // everything in and on the car at whose open trunk you stand, and what no list knows, as text
bool trunkAt(uint64_t id[2]);  // the record of the trunk you stand at
bool behindOpenTrunk();        // at the lid, not at a door
bool atOpenTrunk();            // cheap: asked before the whole is read again
uint64_t pictureOf(uint32_t code);  // the game's own small picture; 0: none
}  // namespace kv
