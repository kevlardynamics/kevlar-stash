// The inventory on the screen: what it shows, and what a click or a drag means. It changes nothing itself: it says what is
// wanted to the one who opened it (Host), so that it can be tested without a game.
#pragma once
#include <functional>
#include <string>
#include "input.h"
#include "things.h"

namespace kv::screen {
struct Host {
    std::function<void(uint32_t code)> hand;                    // this in the hand; 0: empty hands
    std::function<void(uint32_t code, uint32_t instead)> take;  // out of the trunk, in place of another one (0: where there is room)
    std::function<void(uint32_t code)> store;                   // into the trunk
    std::function<void(uint32_t code)> use;
    std::function<void()> markLocker;                            // where the player stands is an arms locker
    std::function<void(uint32_t code, bool on)> hide;           // a bought gun: not shown in the trunk, or shown again
    std::function<void(uint32_t code)> wear;                    // on, or off when it is worn
    std::function<void(int n, bool keep)> outfit;               // keep: what is worn becomes outfit n; else it is put on
    std::function<const std::vector<uint32_t>&(int n)> outfitOf;
    std::function<void(const uint64_t id[2])> takeBag, storeBag; // a whole bag: out of the trunk, into it
    std::function<bool()> busy;
    std::function<void(uint32_t code)> drop;                    // onto the ground
};
void opened(const Bag& bag, bool bags = false);               // bags: on the page with the bags of the trunk
bool bagsPage(bool show);                                     // whether it was that page; show: turns to it
void say(const std::string& words, bool bad);
// The menu with KEVLAR's keys, over the game: each line an action, its key, and a word about it. `waiting`: the line whose key is pressed next, -1: none.
struct KeyLine { std::string title, key, note; bool warn = false, optional = true; };
struct KeyAsk { enum { Nothing, Change, Clear, Usual, Close } what = Nothing; int line = 0; };
void keysOpened();
KeyAsk keys(const std::vector<KeyLine>& lines, int waiting, const std::string& words, const input::Now& in);
void bagKey(const std::string& name);                         // how the key of the bags is called on the page
void prompt(const std::string& key, bool two);                          // RANGER, over the game's own EAT and DROP; each frame, while the page is closed
bool frame(const Bag& bag, const input::Now& in, const Host& host);  // false: to be closed
}  // namespace kv::screen
