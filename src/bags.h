// A whole bag out of the trunk onto the character, and back. Only on the worker script: they wait.
#pragma once
#include <string>
#include "things.h"

namespace kv::bags {
std::string take(const uint64_t bag[2]);   // "": done, else why not
std::string store(const uint64_t bag[2]);
uint32_t carriedFood();                    // a drink or the like that the game lets you carry as a thing (the cup of a menu); 0: none
bool putFoodAway();                        // it goes out of the hand; the one who calls counts it
bool ready();                              // the game's commands for it are where 1.0.2.1 has them
}  // namespace kv::bags
