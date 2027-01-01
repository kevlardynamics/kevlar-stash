// Photographs in the place of the game's pictures: PNG files in KEVLAR\images, one for each kind of thing.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace kv::photo {
// The names of the files that may stand for a thing, the best first. None: it keeps the picture of the game.
std::vector<std::string> names(uint32_t code, uint32_t slot, bool woman = false);
std::string foodName(const std::string& called);  // the picture for food with this name; "": none
bool drinkName(const std::string& called);        // it is drunk, not eaten
uint32_t beerOf(const std::string& called);       // a pack of six: the code of one of its beers; 0: no pack
void of(bool woman);  // whose clothes are shown: hers are cut for her
void folder(const std::filesystem::path& images);
bool show(const char* name, float x, float y, float w, float h);  // one by its name
bool bag(float x, float y, float w, float h);
bool draw(uint32_t code, uint32_t slot, float x, float y, float w, float h);  // as large as fits, in the middle; false: there is none
}  // namespace kv::photo
