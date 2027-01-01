// Everything that changes something in the game, each through the game's own commands. Only on the worker script: they wait.
// "" when it is done, else what stopped it, in words for the player.
#pragma once
#include <string>
#include "things.h"

namespace kv::act {
bool canNow();  // on foot, awake, no cutscene, not in the water, not falling: the inventory may be used
std::string hand(uint32_t code);
std::string take(const Thing& gun, const Thing* instead);  // instead: goes into the trunk for it
std::string store(const Thing& gun);
std::string drop(const Thing& gun);                         // onto the ground, where it can be picked up again
std::string use(const Thing& t);
bool usingThing();                                          // the character eats, drinks or smokes, or has it ready in the hand
uint32_t heldFood();                                        // food or a drink in the hand; 0: none
bool drink(uint32_t code);                                  // it is drunk: thrown away, nothing is left in it
uint32_t foodLike(uint32_t item, uint32_t model);           // the food with this code, or that looks like this; 0: none
bool nothingLeft();                                         // the thing in the hand was drunk up (or eaten up); each time the hand is looked at
std::string letGo();                                        // ends what is being done with the thing in the hand (drinking, smoking)
std::string eat(uint32_t code);                             // the character takes it out and eats or drinks it, as the game does it
void watchHand();                                           // writes to the log what the game says of the thing in the hand, when it changes
std::string wear(uint32_t code);
std::vector<uint32_t> dressed();                            // what is worn now, without hat, glasses, mask, armour and jewellery
std::string outfit(const std::vector<uint32_t>& clothes);    // these instead of what is worn of their kind
std::vector<uint32_t> another(int n);                        // one made of owned clothes that are not worn now; empty: there are too few
void slow(bool on);  // the world around, as the weapon wheel slows it; each frame while it is wanted
}  // namespace kv::act
