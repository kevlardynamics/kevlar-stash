// What a thing is, and where things lie in a grid. No game calls: tested on any computer.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace kv {
struct Info { uint32_t code; const char* name; const char* kind; uint8_t w, h; const char* picture; };
const Info* info(uint32_t code);  // nullptr: not in the lists

enum class Where { Hand, Carried, Stored, Worn, Wardrobe, Pockets, Tools, Other };
const char* whereName(Where w);
struct Part { uint32_t code = 0; char kind = 0; };  // on a gun; kind: o sight, m muzzle, l lamp or laser, f foregrip, c magazine
struct Thing { uint32_t code = 0, slot = 0; int count = 1; Where where = Where::Other; int ammo = -1; uint64_t id[2] = {}; std::vector<Part> parts = {}; };  // id: its own record in the save
// A stash bag of the game, and the loot in it. `full` in percent; -1: the size of something in it is not known.
struct Sack { uint32_t code = 0; int full = -1; std::vector<Thing> loot; uint64_t id[2] = {}; };
// `stock`: what was bought for the trunk (armour, parachutes). The game keeps it with the character: it is in every car.
struct Person { bool there = false; std::vector<Thing> things; std::vector<Sack> sacks; std::vector<Thing> stock = {}; };
// The car whose open trunk you stand at. Without one `open` is false and nothing of it is shown.
// `extra`: what lies there and is no bag.
struct Trunk { bool open = false; int places = 0; std::vector<Sack> sacks; std::vector<Thing> extra; };
// `locker`: the open "trunk" is an arms locker; every gun lies there, the hidden ones too.
struct Bag { bool locker = false; int who = -1; long long cash = 0; Person people[2]; Trunk trunk; };  // 0 Jason, 1 Lucia
int fullness(const std::vector<Thing>& loot);
bool same(const Bag& a, const Bag& b);

// For the page of the prototype: one script file it can load from the disk.
std::string toScript(const Bag& bag);
const char* partKind(char kind);  // "Viseur"

struct Spot { int thing, x, y, w, h; };
constexpr uint32_t kFoodSlot = 0xF00D0001u;  // KEVLAR's own place: food and drinks it keeps, or that are in the hand
constexpr uint32_t kOwned = 0x7A78C04Du;     // the game's place for bought guns
std::vector<uint32_t> foods();               // those the lists know
bool smoked(uint32_t code);   // a cigarette and the like
bool helmet(uint32_t code);
bool usable(const Thing& t);  // in the pockets: a thing that does something when it is used
// Largest first, row by row, first free place. Nothing is turned: the game's pictures lie on their side already.
std::vector<Spot> pack(const std::vector<Thing>& things, const std::vector<int>& which, int columns);
int cellsAcross(uint32_t code);
int cellsDown(uint32_t code);
}  // namespace kv
