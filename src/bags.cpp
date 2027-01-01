// How a bag changes its place was found and tried in the game by Smart Trunk (jnsdias, MIT, third_party/smarttrunk), with the request for a new
// bag from Real Garages VI (korpsicle, MIT) and the bag on the back from ViceNET (trevaun23, MIT). Written anew here, one step after another.
// The game has no command that moves a bag: a new, empty one is asked for where it shall be, the loot goes over piece by piece, and the game
// takes the empty one away itself. Nothing is ever deleted but the picture of an empty bag, and after every step the records are read again.
#include "bags.h"

#include <windows.h>
#include <algorithm>
#include <cstring>

#include "act.h"
#include "main.h"
#include "nativecaller.h"
#include "read.h"

namespace util { void log(const char* f, ...); }
namespace kv::bags {
namespace {
enum Use : uint64_t {
    PLAYER_PED = 0x6471F11FF69D8A77ull, EXISTS = 0xD1F0E9882BD42914ull, INVENTORY_OF = 0x5C09919CEC2DCB5Dull, FIND = 0xE7A37576779202C1ull, GET = 0x3B546F7668FF1710ull,
    CHILD = 0xD4C7C4BB3265B7A0ull, WHERE = 0x6C660BB25792A0F9ull,
    TRANSFER = 0x7145869C1D7EF209ull, ADD = 0x89A26B655BE4EE2Cull, LINK = 0x9B10D2F10DC7C11Eull, LINKED_TO = 0x55B7A478431ADA8Full, CARRYING = 0xB0D3D66927F932D5ull,
    HOW_MANY_CARRIED = 0x0A39FD3BB0CC7794ull, DELETE_IT = 0x42E65B68B32C7387ull, KEEP = 0xF7D1A79123E63D77ull, ASK_WAY = 0xB91E61D3008BA4FCull, WAY_THERE = 0x7B5833A6470AD5C0ull,
    CARRY = 0x0CA3380A0F4B08A6ull, MODEL = 0x6DEF2C9A2589560Cull,
};
constexpr uint32_t kLoot = 0xE2F17C38u, kTrunk = 0x23C538BEu, kPlainBag = 0x8C703474u, kCharacter = 0x4F31C2D3u, kCarried = 0xADD53A2Du, kCarriedSlot = 0x5E21B84Fu;
constexpr uint32_t kCarrySlots[] = {0x2A0DE6F6u, 0x42ED18B0u}, kPeople[] = {0xD07C7F8Du, 0xDEA71BFAu};
constexpr uint32_t kSpaces[] = {0x4161789Eu, 0x334BDC73u, 0x56FC23D3u, 0x487186BEu, 0x7A26EA28u, 0x69D54985u, 0x0082F6E2u, 0xF2B8DB4Eu, 0xA4F5BFC9u, 0xB566E0ABu};
constexpr uint32_t kRooms[][2] = {{0x37055C7Cu, 2}, {0x53511513u, 4}, {0xD9F82267u, 6}, {0x151E18AEu, 8}, {0xC6986959u, 10}};
constexpr uint64_t kAddNumberAt = 0x3EAE9ED, kAddNumber = 0xD21B3990DF027728ull;  // in the command's own code: what kind of request it takes
constexpr uint64_t kModel = 0xCC8B2EC5037E818Dull;
constexpr uint32_t kWay = 0xF381087Cu, kOnBody[] = {0x831E3BE5u, 0xC9843C43u};    // the back, the left hand

struct Id {
    alignas(16) uint64_t v[4] = {};
    Id() = default;
    Id(uint64_t a, uint64_t b) { v[0] = a; v[1] = b; }
    bool operator==(const Id& o) const { return v[0] == o.v[0] && v[1] == o.v[1]; }
    explicit operator bool() const { return v[0] || v[1]; }
};
struct Record {
    alignas(16) uint8_t b[256] = {};
    uint32_t at(int o) const { uint32_t x; memcpy(&x, b + o, 4); return x; }
    Id id() const { Id i; memcpy(i.v, b, 16); return i; }
    Id parent() const { Id i; memcpy(i.v, b + 0x14, 16); return i; }
    uint32_t item() const { return at(0x10); }
    uint32_t slot() const { return at(0x24); }
    int count() const { return int(at(0x30)); }
    uint32_t kids() const { return std::min(at(0x38), 64u); }
};
Ped me() { return vh::invoke<Ped>(PLAYER_PED); }
int inventory() { return vh::invoke<int>(INVENTORY_OF, me()); }
bool get(int inv, Id id, Record* r) { *r = Record{}; return vh::invoke<BOOL>(GET, inv, id.v, r->b, FALSE) != FALSE && r->id() == id; }
std::vector<Record> inside(int inv, Id id) {
    std::vector<Record> v;
    Record r, c;
    if (!get(inv, id, &r)) return v;
    for (uint32_t i = 0; i < r.kids(); ++i) {
        c = Record{};
        if (vh::invoke<BOOL>(CHILD, inv, id.v, int(i), c.b) && c.id()) v.push_back(c);
    }
    return v;
}
// Where the one who is played carries bags. Both characters' places are asked for; there must be just one, as the game has it while you play.
Id holder(int inv) {
    Id found;
    for (const uint32_t slot : kPeople) {
        Id none, who, at;
        if (!vh::invoke<BOOL>(FIND, inv, none.v, kCharacter, slot, who.v) || !who) continue;
        if (!vh::invoke<BOOL>(FIND, inv, who.v, kCarried, kCarriedSlot, at.v) || !at || at == found) continue;
        if (found) return {};
        found = at;
    }
    return found;
}
Entity onBody() { return vh::invoke<Entity>(CARRYING, me()); }
bool there(const Entity& e) { return e.valid() && vh::invoke<BOOL>(EXISTS, e); }
Id linked(const Entity& e) {
    alignas(16) uint64_t inv[2] = {};
    Id id;
    vh::invoke<void>(LINKED_TO, e, inv, id.v);
    return id;
}
void remove(Entity e) {
    vh::invoke<void>(KEEP, e, TRUE, TRUE);
    alignas(16) Entity handle[2] = {e, {}};  // the game writes to it
    vh::invoke<void>(DELETE_IT, &handle[0]);
}
// An empty bag at a place, or nothing. The game answers a little later.
Id newBag(int inv, Id place, uint32_t slot, uint32_t item) {
    const uint64_t kind = reinterpret_cast<uint64_t>(getGameBase()) + kAddNumberAt - 0x10;
    for (const uint32_t what : {item, kPlainBag}) {
        const std::vector<Record> before = inside(inv, place);
        alignas(16) uint8_t r[0x50] = {};
        const uint32_t why = 0x9E01FDABu, one = 1;
        memcpy(r, &kind, 8);
        memcpy(r + 0x08, &why, 4);
        memcpy(r + 0x24, &what, 4);
        memcpy(r + 0x28, &one, 4);
        memcpy(r + 0x2C, place.v, 16);
        memcpy(r + 0x3C, &slot, 4);
        vh::invoke<uint32_t>(ADD, inv, r);
        for (int i = 0; i < 60; ++i) {
            WAIT(50);
            if (inventory() != inv) return {};
            for (const Record& c : inside(inv, place))
                if (std::none_of(before.begin(), before.end(), [&](const Record& b) { return b.id() == c.id(); })) return c.id();
        }
    }
    return {};
}
// All the loot of one bag into another. false: something is still where it was.
bool empty(int inv, Id from, Id to) {
    for (int round = 0; round < 64; ++round) {
        const std::vector<Record> loot = inside(inv, from);
        if (loot.empty()) return true;
        const Record& l = loot.front();
        Record target;
        if (inventory() != inv || l.slot() != kLoot || !(l.parent() == from) || l.count() < 1 || !get(inv, to, &target)) return false;
        Id what = l.id(), where = to, out;
        if (!vh::invoke<BOOL>(TRANSFER, inv, inv, what.v, int64_t(l.count()), where.v, kLoot, out.v)) return false;
        bool gone = false;
        for (int i = 0; i < 30 && !gone; ++i) {
            WAIT(50);
            Record now;
            gone = !get(inv, l.id(), &now) || !(now.parent() == from) || now.count() < l.count();
        }
        if (!gone) return false;
    }
    return false;
}
// The bag as a thing on the body, tied to its record.
bool show(int inv, Id bag) {
    const Ped p = me();
    Vector3 at = vh::invoke<Vector3>(WHERE, p, FALSE);
    at.z += 1.2f;
    const int had = vh::invoke<int>(HOW_MANY_CARRIED, p);
    const bool back = there(onBody());
    Entity thing{};
    if (!spawnObject(kModel, at, &thing) || !there(thing)) { util::log("bags: the bag could not be made"); return false; }
    vh::invoke<void>(KEEP, thing, TRUE, TRUE);
    vh::invoke<void>(ASK_WAY, kWay, p);
    for (int i = 0; i < 50 && !vh::invoke<BOOL>(WAY_THERE, kWay, p); ++i) WAIT(100);
    for (int n = back; n < back + 4; ++n) {
        vh::invoke<void>(CARRY, thing, kWay, p, kOnBody[n % 2], 0);
        for (int i = 0; i < 30; ++i) {
            WAIT(50);
            if (!(onBody() == thing) && vh::invoke<int>(HOW_MANY_CARRIED, p) <= had) continue;
            Id id = bag;
            vh::invoke<void>(LINK, inv, thing, id.v);
            return true;
        }
    }
    util::log("bags: the bag is not carried");
    remove(thing);
    return false;
}
uint32_t freeSpace(int inv, Id trunk) {
    Record t;
    if (!get(inv, trunk, &t) || t.slot() != kTrunk) return 0;
    uint32_t rooms = 2;
    for (const auto& [item, n] : kRooms) if (t.item() == item) rooms = n;
    const std::vector<Record> all = inside(inv, trunk);
    for (uint32_t i = 0; i < rooms; ++i)
        if (std::none_of(all.begin(), all.end(), [&](const Record& r) { return r.slot() == kSpaces[i]; })) return kSpaces[i];
    return 0;
}
// Only loot in it, and something in it: everything else the game itself has to move.
bool plain(int inv, Id bag, Record* r) {
    if (!get(inv, bag, r) || r->at(0x38) > 64) return false;
    const std::vector<Record> all = inside(inv, bag);
    return !all.empty() && std::all_of(all.begin(), all.end(), [](const Record& c) { return c.slot() == kLoot; });
}
std::string may(int* inv) {
    *inv = inventory();
    if (*inv == -1 || !ready()) return "Pas possible maintenant.";
    return uint32_t(*inv) - 0xC0000006u < 3u ? "Pas pendant une mission." : "";
}
}  // namespace

bool ready() {
    const uint8_t* at = static_cast<const uint8_t*>(getGameBase());
    uint64_t n = 0;
    MEMORY_BASIC_INFORMATION mi;
    if (!at || !VirtualQuery(at + kAddNumberAt, &mi, sizeof mi) || mi.State != MEM_COMMIT) return false;
    memcpy(&n, at + kAddNumberAt, 8);
    if (n != kAddNumber) return false;
    for (const Use u : {TRANSFER, ADD, LINK, LINKED_TO, CARRYING, HOW_MANY_CARRIED, DELETE_IT, KEEP, ASK_WAY, WAY_THERE, CARRY}) if (!nativeExists(u)) return false;
    return true;
}
std::string take(const uint64_t which[2]) {
    int inv;
    if (std::string s = may(&inv); !s.empty()) return s;
    const Id bag(which[0], which[1]), at = holder(inv);
    Record r;
    if (!at) return "Pas possible maintenant.";
    if (!plain(inv, bag, &r)) return "Ce sac ne se prend qu'avec le bouton du jeu.";
    const Id trunk = r.parent();
    const std::vector<Record> mine = inside(inv, at);
    if (mine.size() >= 2) return "Vous portez déjà deux sacs.";
    const Entity held = onBody();
    if (there(held) && mine.empty()) return "Posez d'abord ce que vous portez.";  // an animal, a person
    const uint32_t slot = std::any_of(mine.begin(), mine.end(), [](const Record& c) { return c.slot() == kCarrySlots[0]; }) ? kCarrySlots[1] : kCarrySlots[0];
    const Id fresh = newBag(inv, at, slot, r.item());
    if (!fresh) return "Le jeu n'a pas donné de sac.";
    const bool all = empty(inv, bag, fresh);
    if (inside(inv, fresh).empty()) return "Le butin n'a pas pu être déplacé.";
    if (show(inv, fresh)) {
        util::log("bags: taken out of the trunk, %s", all ? "whole" : "a part stays there");
        return all ? "" : "Une partie du butin est restée dans le coffre.";
    }
    // Nobody can see it: the loot goes back, into the old bag or a new one in its place.
    Record old;
    Id home = get(inv, bag, &old) ? bag : Id();
    if (!home) if (const uint32_t space = freeSpace(inv, trunk)) home = newBag(inv, trunk, space, r.item());
    const bool safe = home && empty(inv, fresh, home);
    util::log("bags: not taken, the loot %s", safe ? "is back in the trunk" : "is in a bag on the character that cannot be seen");
    return safe ? "Le sac n'a pas pu être pris. Le butin est dans le coffre." : "Le butin est sur vous, mais le sac ne se voit pas.";
}
// The cup of a menu is no food to the game while it is carried: a thing like a bag, and all it offers is to drop it (seen in game).
uint32_t carriedFood() {
    const Entity e = onBody();
    if (!there(e)) return 0;
    const uint32_t model = vh::invoke<uint32_t>(MODEL, e);
    Record r;
    const int inv = inventory();
    const Id id = linked(e);
    const uint32_t item = inv != -1 && id && get(inv, id, &r) ? r.item() : 0;
    const uint32_t food = act::foodLike(item, model);
    static uint32_t was = 0;
    if (model != was) util::log("hand: carries a thing, model %08X, item %08X, food %08X", was = model, item, food);
    return food;
}
bool putFoodAway() {
    const Entity e = onBody();
    if (!carriedFood()) return false;
    remove(e);
    const auto gone = [&] { return !there(e) || !(onBody() == e); };
    for (int i = 0; i < 30; ++i) { if (gone()) return true; WAIT(50); }
    return gone();
}
std::string store(const uint64_t which[2]) {
    int inv;
    if (std::string s = may(&inv); !s.empty()) return s;
    const Id bag(which[0], which[1]), at = holder(inv);
    Record r;
    if (!at || !plain(inv, bag, &r) || !(r.parent() == at)) return "Ce sac ne se range qu'avec le bouton du jeu.";
    uint64_t t[2];
    if (!trunkAt(t)) return "Le coffre est fermé.";
    const Id trunk(t[0], t[1]);
    const uint32_t space = freeSpace(inv, trunk);
    if (!space) return "Le coffre est plein.";
    const Id fresh = newBag(inv, trunk, space, r.item());
    if (!fresh) return "Le jeu n'a pas fait de place.";
    if (!empty(inv, bag, fresh)) return "Une partie du butin est restée dans votre sac.";
    WAIT(300);
    // The empty bag still hangs there. Only one that belongs to this record is taken off.
    for (int i = 0; i < 3; ++i) {
        const Entity e = onBody();
        if (there(e) && linked(e) == bag) { remove(e); break; }
        WAIT(200);
    }
    util::log("bags: put into the trunk");
    return "";
}
}  // namespace kv::bags
