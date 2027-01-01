// The commands, and the lists they want, were found and tried in the game by Deep Pockets and Kerosene (MIT, third_party).
// That the trunk's list gives the same with and without a car was read in the game's own code (1.0.2.1, RVA 0x44EF440).
#include "act.h"
#include "bags.h"
#include "photo.h"

#include <windows.h>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <map>

#include "../third_party/deeppockets/act.h"
#include "../third_party/deeppockets/db.h"
#include "../third_party/deeppockets/game.h"
#include "main.h"
#include "nativecaller.h"

namespace kv::act {
namespace {
using namespace dp;
Ped me() { return game_::me(); }
// What the trunk hands the game: what goes in (1) and what comes out (2). The game reads it a little later too, so each list stays a while.
bool move(const std::vector<std::pair<const Thing*, int>>& what, uint32_t toHand, std::string* why) {
    struct Entry { uint64_t head; int32_t inventory; uint8_t guid[16]; int32_t way; uint8_t hand, rest[3]; int32_t swapWith; uint8_t more[8]; };
    static_assert(sizeof(Entry) == 0x30 && offsetof(Entry, guid) == 0x0C && offsetof(Entry, way) == 0x1C && offsetof(Entry, hand) == 0x20 && offsetof(Entry, swapWith) == 0x24);
    struct List { uint64_t head; uint32_t count, room, stride, one; uint64_t spare[2]; Entry* at[4]; Entry entries[4]; };
    static_assert(offsetof(List, count) == 8 && offsetof(List, stride) == 0x10 && offsetof(List, at) == 0x28);
    static List lists[8];
    static int turn = 0;
    List& l = lists[turn++ % 8];
    memset(static_cast<void*>(&l), 0, sizeof l);
    l.stride = 8;
    l.one = 1;
    const Ped p = me();
    const int inv = vh::invoke<int>(0x5C09919CEC2DCB5Dull, p);
    if (inv == -1) { *why = "Pas possible maintenant."; return false; }
    // In a mission the character has another inventory, lent for that time: nothing of it is moved.
    if (uint32_t(inv) - 0xC0000006u < 3u) { *why = "Pas pendant une mission."; return false; }
    for (const auto& [t, way] : what) {
        // The record must still be the gun that was on the screen.
        alignas(16) uint64_t g[2] = {t->id[0], t->id[1]};
        alignas(16) uint8_t r[256] = {};
        uint32_t item = 0;
        if (vh::invoke<BOOL>(0x3B546F7668FF1710ull, inv, g, r, FALSE)) memcpy(&item, r + 0x10, 4);
        if (item != t->code || l.count >= 4) { *why = "L'inventaire a changé, réessayez."; return false; }
        Entry& e = l.entries[l.count];
        e.inventory = inv;
        memcpy(e.guid, t->id, 16);
        e.way = way;
        e.hand = way == 2 && t->code == toHand;
        l.at[l.count++] = &e;
    }
    l.room = l.count;
    if (!vh::invoke<BOOL>(0xFC28595CA0088AF6ull, p, Entity{}, reinterpret_cast<uint64_t>(&l))) { *why = "Le jeu a refusé."; return false; }
    for (int i = 0; i < 100; ++i) {  // the game plays the gesture first
        WAIT(50);
        if (me() != p) { *why = "Vous avez changé de personnage."; return false; }
        if (std::all_of(what.begin(), what.end(), [&](const auto& w) { return game_::carries(p, w.first->code) == (w.second == 2); })) return true;
    }
    for (const auto& [t, way] : what)
        util::log("trunk: %08X %s, filed under %08X: after 5 s %s", t->code, way == 2 ? "out" : "in", t->slot, game_::carries(p, t->code) ? "on the body" : "not on the body");
    *why = "Le jeu n'a pas déplacé l'arme.";
    return false;
}
}  // namespace

bool canNow() {
    const Ped p = me();
    return game_::there(p) && !game_::busy(p) && !game_::danger(p, false) && vh::invoke<BOOL>(0x4C80A64DFE011982ull, p);
}
std::string hand(uint32_t code) {
    const Ped p = me();
    if (code && !game_::carries(p, code)) {
        // Binoculars, the camera and the like lie with the tools: the game takes them out when they are asked for.
        game_::draw(p, code);
        for (int i = 0; i < 20; ++i) { WAIT(50); if (game_::inHand(p) == code) return ""; }
        return "Cet objet ne se prend pas en main ici.";
    }
    game_::draw(p, code);
    return "";
}
std::string take(const Thing& gun, const Thing* instead) {
    const Ped p = me();
    std::string why;
    // First the one that leaves, and only when it is really gone the other: with no room on the body the game throws a gun away (seen in game).
    if (instead) if (const std::string no = store(*instead); !no.empty()) return no;
    if (!move({{&gun, 2}}, gun.code, &why)) return why;
    if (game_::inHand(p) != gun.code) game_::draw(p, gun.code);
    return "";
}
std::string store(const Thing& gun) {
    std::string why;
    if (move({{&gun, 1}}, 0, &why)) return "";
    return gun.slot == 0x7A78C04Du ? "Arme cachée au casier : le jeu la refuse au coffre." : why;
}
// The game drops what is in the hand (0x1AFD2C98310B39A2, as Kerosene's "Drop Current Weapon" and ViceFixes' empty can use it), so it is
// taken there first. Nothing is taken out of the records here: the game does that itself.
std::string drop(const Thing& gun) {
    const Ped p = me();
    if (uint32_t(vh::invoke<int>(0x5C09919CEC2DCB5Dull, p)) - 0xC0000006u < 3u) return "Pas pendant une mission.";
    if (!game_::carries(p, gun.code)) return "Cette arme n'est pas sur vous.";
    if (game_::inHand(p) != gun.code) {
        if (usingThing()) if (const std::string s = letGo(); !s.empty()) return s;
        game_::draw(p, gun.code);
        for (int i = 0; i < 60 && game_::inHand(p) != gun.code; ++i) WAIT(50);
        WAIT(400);  // the gesture ends
        if (me() != p || game_::inHand(p) != gun.code) return "L'arme n'est pas venue en main, réessayez.";
    }
    const Entity thing = vh::invoke<Entity>(0x1AFD2C98310B39A2ull, p, TRUE, 0, FALSE, FALSE);
    for (int i = 0; i < 40 && game_::carries(p, gun.code); ++i) WAIT(50);
    const bool still = game_::carries(p, gun.code);
    util::log("drop: %08X, a thing on the ground: %s, still on the body: %s", gun.code, ::game::exists(thing) ? "yes" : "no", still ? "yes" : "no");
    return still ? "Le jeu garde cette arme." : "";
}
std::string use(const Thing& t) {
    bag::Thing b{t.code, t.count, {t.id[0], t.id[1]}, true};
    const std::string s = dp::act::use(me(), b);
    if (s.empty()) return "";
    if (s.find("nothing to do") != std::string::npos) return "Cet objet ne s'utilise pas d'ici.";
    return s.find("none left") != std::string::npos ? "Il n'en reste plus." : "Pas possible maintenant.";
}
// What the character is busy with in the hand: a bottle, a snack, a cigarette.
namespace {
uint32_t handled(const Ped& p) {
    const uint32_t a = vh::invoke<uint32_t>(0x442FF77C7FBBDA3Bull, p, TRUE);
    return a ? a : vh::invoke<uint32_t>(0x442FF77C7FBBDA3Bull, p, FALSE);
}
bool handling(const Ped& p) { return vh::invoke<BOOL>(0x0742F4121381B7F0ull, p, TRUE) || handled(p); }
bool isFood(uint32_t code) { const Info* i = info(code); return i && !strcmp(i->kind, "consumable"); }
// What shops and machines give has codes of its own, which no list knows (seen in game: 891444F2, a cereal bar).
bool mayBeFood(uint32_t code) { return code && !smoked(code) && (isFood(code) || !info(code)) && !vh::invoke<BOOL>(0xA30CCB4C6C838EE9ull, code); }
std::map<uint32_t, dp::db::Use> g_eaten;
// How it is eaten: by its own action, else by that of the same thing in the lists, else like a bar.
dp::db::Use eaten(uint32_t code) {
    if (const auto it = g_eaten.find(code); it != g_eaten.end()) return it->second;
    dp::db::Use u = dp::db::use(code);
    const std::string name = dp::db::of(code).name;
    const char* how = "its own";
    if (!u.action) {
        const uint64_t model = u.model;
        how = "the same by name";
        if (!name.empty() && name != "No name") for (const uint32_t c : foods()) if (!u.action && dp::db::of(c).name == name) u = dp::db::use(c);
        if (!u.action) { const bool liquid = photo::drinkName(name); how = liquid ? "like a can" : "like a bar"; u = dp::db::use(liquid ? 0x3F9C09B6u : 0x9ACF60DCu); if (model) u.model = model; }
    }
    util::log("food: %08X %s, action %08X (%s), model %08X", code, name.c_str(), u.action, u.action ? how : "none", uint32_t(u.model));
    return g_eaten[code] = u;
}
}  // namespace
bool usingThing() { return handling(me()); }
uint32_t heldFood() {
    const Ped p = me();
    const uint32_t h = handled(p), w = game_::inHand(p);
    return mayBeFood(h) && eaten(h).action ? h : isFood(w) ? w : bags::carriedFood();
}
bool drink(uint32_t code) {
    static std::vector<uint32_t> ways;  // how the drinks of the lists are used
    if (ways.empty())
        for (const uint32_t c : foods()) {
            const std::string n = info(c)->name;
            for (const char* w : {"Soda", "Water", "Smoothie", "Shake", "Coffee", "Cappuccino"}) if (n.find(w) != std::string::npos && n != "Coffee Grounds") if (const dp::db::Use u = dp::db::use(c); u.action) { ways.push_back(u.action); break; }
        }
    return code == 0x55BACA9Fu || std::find(ways.begin(), ways.end(), eaten(code).action) != ways.end();
}
uint32_t foodLike(uint32_t item, uint32_t model) {
    if (isFood(item)) return item;
    static std::map<uint32_t, uint32_t> looks;  // model, food. The first ones were seen in the hand in the game
    if (looks.empty()) {
        std::vector<uint32_t> all = {0x55BACA9Fu, 0x75207F7Au, 0x3E18C39Au, 0x891444F2u};
        for (const uint32_t c : foods()) all.push_back(c);
        for (const uint32_t c : all) if (const dp::db::Use u = dp::db::use(c); u.action && uint32_t(u.model)) looks.emplace(uint32_t(u.model), c);
        util::log("food: %d looks known", int(looks.size()));
    }
    for (const auto& k : g_eaten) if (k.second.action && uint32_t(k.second.model)) looks.emplace(uint32_t(k.second.model), k.first);
    const auto it = looks.find(model);
    return it == looks.end() ? 0 : it->second;
}
void watchHand() {
    static uint32_t was[6] = {};
    static int lines = 0;
    const Ped p = me();
    if (lines >= 150 || !game_::there(p)) return;
    const uint32_t now[6] = {handled(p), vh::invoke<uint32_t>(0x390A1492955C235Dull, p), uint32_t(vh::invoke<BOOL>(0x0742F4121381B7F0ull, p, TRUE) != FALSE), game_::inHand(p), vh::invoke<uint32_t>(0x442FF77C7FBBDA3Bull, p, FALSE),
        // what is held, by the two names the games of this engine give it
        uint32_t(::game::exists(vh::invoke<Entity>(0x58EB2497FA5FEFF1ull, p, util::joaat("PrimaryItem")))) | uint32_t(::game::exists(vh::invoke<Entity>(0x58EB2497FA5FEFF1ull, p, util::joaat("SecondaryItem")))) << 1};
    if (!memcmp(was, now, sizeof now)) return;
    if (now[0] || now[2] || was[0] || was[2]) { ++lines; util::log("hand: thing %08X, state %08X, busy with it: %s, held as a tool or gun: %08X, second %08X, objects %u", now[0], now[1], now[2] ? "yes" : "no", now[3], now[4], now[5]); }
    memcpy(was, now, sizeof now);
}
// How much of it is gone, as the game counts it: a new sandwich is "0 of 5" (0x8E62ADF720093A6E, 0x31226DE2E6DC2476; seen in game). Which way
// the count goes is taken from the way it changes, so that the other way round is understood too.
// Should it never change, the movement tells it: a drink is emptied in one go, "..._chug" (names found by their hashes, seen in game).
bool nothingLeft() {
    static uint32_t code = 0;
    static int last = -1, ends = 0, way = 0;  // way: 1 up, -1 down
    static bool moved = false, chugs = false, emptied = false;
    static const std::vector<uint32_t> chug = [] {
        std::vector<uint32_t> v;
        for (const char* n : {"fastfoodcup", "can", "bottle", "glassbottle", "beerbottle", "beercan", "sodacan", "sodabottle", "waterbottle", "plasticbottle", "cup", "coffeecup", "papercup", "plasticcup", "glass", "mug", "carton", "flask", "energydrink", "energycan"})
            v.push_back(util::joaat((std::string("drink_") + n + "_chug").c_str()));
        return v;
    }();
    const Ped p = me();
    const bool first = vh::invoke<uint32_t>(0x442FF77C7FBBDA3Bull, p, TRUE) != 0;
    const uint32_t now = handled(p);
    if (now != code) { code = now; ends = way = 0; last = -1; moved = chugs = emptied = false; }
    if (!code || !mayBeFood(code)) return false;
    static const bool counts = nativeExists(0x8E62ADF720093A6Eull) && nativeExists(0x31226DE2E6DC2476ull);
    const uint32_t state = vh::invoke<uint32_t>(0x390A1492955C235Dull, p);
    if (!state) return emptied;  // not in use yet, or just being put down: no count to trust
    if (counts) {
        const int left = vh::invoke<int>(0x8E62ADF720093A6Eull, p, first ? TRUE : FALSE);
        const int all = vh::invoke<int>(0x31226DE2E6DC2476ull, p, first ? TRUE : FALSE);
        if (all < 1) return emptied;  // "0 of 0": it is being thrown away
        if (left != last) { util::log("hand: %08X, the count is %d of %d", code, left, all); if (last >= 0) { moved = true; way = left > last ? 1 : -1; } last = left; }
        ends = way > 0 && all > 0 && left >= all ? ends + 1 : way < 0 && left <= 0 ? ends + 1 : 0;
    }
    const bool in = std::find(chug.begin(), chug.end(), state) != chug.end();
    const bool was = emptied;
    if (moved) emptied = ends > 1;
    else if (chugs && !in) emptied = true;
    chugs |= in;
    if (emptied && !was) util::log("hand: %08X is empty, by %s", code, moved ? "the game's count" : "the way it was drunk");
    return emptied;
}
std::string letGo() {
    const Ped p = me();
    const auto busy = [&] { return handling(p) || isFood(game_::inHand(p)); };
    if (!busy()) {
        if (!bags::carriedFood()) return "";
        const bool gone = bags::putFoodAway();
        util::log("hand: the carried food is %s", gone ? "away" : "still there");
        return gone ? "" : "Le jeu garde l'objet en main.";
    }
    const auto gone = [&](int ms) { for (int i = 0; i < ms / 50; ++i) { if (!busy()) return true; WAIT(50); } return false; };
    game_::draw(p, 0);
    if (gone(1200)) { util::log("hand: empty, by putting it away"); return ""; }
    vh::invoke<void>(0xE9500D321E10C3EDull, p, TRUE, TRUE);
    if (gone(2000)) { util::log("hand: empty, by ending what was being done"); return ""; }
    util::log("hand: %08X stays in the hand", handled(p));
    return "Le jeu garde l'objet en main.";
}
std::string eat(uint32_t code) {
    const Ped p = me();
    if (uint32_t(vh::invoke<int>(0x5C09919CEC2DCB5Dull, p)) - 0xC0000006u < 3u) return "Pas pendant une mission.";
    const dp::db::Use u = eaten(code);
    if (!u.action) return "Le jeu ne sait pas quoi en faire ici.";
    if (handling(p)) if (const std::string s = letGo(); !s.empty()) return s;  // a cup that is carried stays where it is
    // As Deep Pockets starts it (third_party/deeppockets/act.cpp, use()), without the record: KEVLAR counts these itself.
    struct alignas(16) Start { uint32_t item, zero, none, action, pad[2]; uint64_t model; uint32_t more[3]; float speed; uint32_t end[2]; uint32_t a, b, c; uint32_t rest[47]; } s{};
    static_assert(offsetof(Start, model) == 24 && offsetof(Start, speed) == 44 && offsetof(Start, a) == 56);
    s.item = code;
    s.none = 0xFFFFFFFFu;
    s.action = u.action;
    s.model = u.model;
    s.speed = -1;
    s.a = 0x01000000u;
    s.b = 0x00010001u;
    s.c = 1;
    const bool can = vh::invoke<BOOL>(0x09D93418D2E643B2ull, p, &s), did = can && vh::invoke<BOOL>(0xABA16E88DDC31078ull, p, &s);
    util::log("food: %s", did ? "begun" : can ? "allowed, not begun" : "not allowed");
    return did ? "" : "Pas possible maintenant.";
}
std::string wear(uint32_t code) {
    const Ped p = me();
    const int who = game_::who(p);
    if (who < 0) return "Pas possible maintenant.";
    const auto owned = game_::wardrobe(p, who);
    const auto it = std::find_if(owned.begin(), owned.end(), [&](const auto& g) { return g.item == code; });
    if (it == owned.end()) return "Ce vêtement n'est plus dans votre garde-robe.";
    if (it->worn && !dp::canGoBare(it->slot)) return "Choisissez plutôt un autre bas.";
    const bool on = !it->worn;
    const auto isOn = [&] { const auto l = dp::act::look(p); return std::find(l.begin(), l.end(), code) != l.end(); };
    const std::vector<uint32_t> before = dp::act::look(p);
    const std::string first = dp::act::wearOne(p, who, code);
    util::log("clothes: %08X %s, the game's own way: %s; on the body: %s", code, on ? "on" : "off", first.empty() ? "done" : first.c_str(), isOn() ? "yes" : "no");
    if (first.empty() && (isOn() == on || before.empty())) return "";
    // The second way: the body as it was, with this piece in place of what lies on the same layer. Piece by piece, by its own key.
    std::vector<uint32_t> want;
    for (uint32_t x : before) {
        const auto o = std::find_if(owned.begin(), owned.end(), [&](const auto& g) { return g.item == x; });
        if (x != code && !(on && o != owned.end() && dp::layerOf(o->slot) == dp::layerOf(it->slot))) want.push_back(x);
    }
    if (on) want.push_back(code);
    const std::string second = dp::act::dressAs(p, who, want);
    util::log("clothes: %08X, piece by piece: %s; on the body: %s", code, second.empty() ? "done" : second.c_str(), isOn() ? "yes" : "no");
    if (second.empty() || isOn() == on) return "";
    return on ? "Le jeu a refusé ce vêtement." : "Le jeu a gardé ce vêtement.";
}
namespace {
// What makes an outfit: everything from the shoulders to the shoes. The rest is changed piece by piece and stays as it is.
bool ofOutfit(uint32_t slot) {
    for (const uint32_t s : {0x106D71BAu, 0x022BD537u, 0x025DD593u, 0xF3C4B861u, 0xF3D6B88Du, 0x7B3AF719u, 0x85FC2386u, 0x74B680FBu, 0x3EDC3C10u, 0x75EB6957u, 0x69705384u}) if (s == slot) return true;
    return false;
}
}  // namespace
std::vector<uint32_t> dressed() {
    std::vector<uint32_t> v;
    const Ped p = me();
    for (const auto& g : game_::wardrobe(p, game_::who(p))) if (g.worn && ofOutfit(g.slot)) v.push_back(g.item);
    return v;
}
std::string outfit(const std::vector<uint32_t>& clothes) {
    const Ped p = me();
    const int who = game_::who(p);
    if (who < 0) return "Pas possible maintenant.";
    std::vector<uint32_t> want;
    bool legs = false;
    for (const auto& g : game_::wardrobe(p, who)) {
        const bool mine = ofOutfit(g.slot) && std::find(clothes.begin(), clothes.end(), g.item) != clothes.end();
        if (mine || (g.worn && !ofOutfit(g.slot))) want.push_back(g.item);
        legs |= mine && g.slot == 0x7B3AF719u;
    }
    if (!legs) return "Il manque le bas de cette tenue.";  // sold: nobody is left without
    std::vector<uint32_t> body = dp::act::look(p);  // before: for the second way
    const auto missing = [&] {
        const auto now = dp::act::look(p);
        return int(std::count_if(want.begin(), want.end(), [&](uint32_t c) { return std::find(clothes.begin(), clothes.end(), c) != clothes.end() && std::find(now.begin(), now.end(), c) == now.end(); }));
    };
    const std::string s = dp::act::wear(p, who, want);
    const int left = missing();
    util::log("clothes: an outfit of %d pieces: %s; not on the body: %d", int(clothes.size()), s.empty() ? "done" : s.c_str(), left);
    if (s.empty() && (!left || body.empty())) return "";
    // The second way, as for one piece: the body as it was without its clothes, and these on it, each by its own key.
    const auto owned = game_::wardrobe(p, who);
    std::erase_if(body, [&](uint32_t c) { return std::any_of(owned.begin(), owned.end(), [&](const auto& g) { return g.item == c && ofOutfit(g.slot); }); });
    for (const uint32_t c : want) if (std::find(clothes.begin(), clothes.end(), c) != clothes.end()) body.push_back(c);
    const std::string second = dp::act::dressAs(p, who, body);
    const int still = missing();
    util::log("clothes: the outfit piece by piece: %s; not on the body: %d", second.empty() ? "done" : second.c_str(), still);
    return still ? "Le jeu a refusé une partie de cette tenue." : "";
}
std::vector<uint32_t> another(int n) {
    const Ped p = me();
    const int who = game_::who(p);
    std::vector<uint32_t> v;
    if (who < 0) return v;
    const auto owned = game_::wardrobe(p, who);
    for (const uint32_t slot : {0x025DD593u, 0x7B3AF719u, 0x85FC2386u}) {  // a top, a pair of trousers, shoes
        std::vector<uint32_t> of;
        for (const auto& g : owned) if (g.slot == slot && !g.worn && kv::info(g.item)) of.push_back(g.item);
        if (of.empty()) return {};
        v.push_back(of[size_t(n * 7 + 2) % of.size()]);
    }
    return v;
}
void slow(bool on) {
    static bool was = false;
    if (on || was) vh::invoke<void>(0xAF7AB7A9697D509Full, on ? 0.12f : 1.0f);
    was = on;
}
}  // namespace kv::act
