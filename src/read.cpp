// The layout of the records, and what each command answers, were found by Kerosene and Deep Pockets (MIT, third_party).
#include "read.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

#include "main.h"
#include "nativecaller.h"

namespace kv {
namespace {
// Every command of the game this file may use. All of them only answer. tests/only_reads.py checks that no other is here.
enum Ask : uint64_t {
    PLAYER_PED = 0x6471F11FF69D8A77ull,
    EXISTS = 0xD1F0E9882BD42914ull,
    LOADING = 0x6F9A64F38E2B40A7ull,
    BLACK = 0x20D007B80AB8D37Full,
    CHARACTER = 0xCFF4391AEED220A9ull,
    CHARACTER_PED = 0x9351E011CE38F58Eull,
    INVENTORY_OF = 0x5C09919CEC2DCB5Dull,
    FIND = 0xE7A37576779202C1ull,
    GET = 0x3B546F7668FF1710ull,
    CHILD = 0xD4C7C4BB3265B7A0ull,
    HOW_MANY = 0x0368842118780FA2ull,
    IN_HAND = 0x465FE2ABC5781BB4ull,
    CARRIES = 0x2BD74AAD0D65E791ull,
    WEAPON_VALID = 0xA30CCB4C6C838EE9ull,
    AMMO_TYPE = 0xCD94608B80152C74ull,
    AMMO = 0xAA86B93EC62DDFCEull,
    PICTURES = 0x2398539F4790833Dull,
    ON_FOOT = 0x4C80A64DFE011982ull,
    WHERE = 0x6C660BB25792A0F9ull,
    BESIDE = 0x4F1ED7B7E7660CD7ull,
    LID = 0x098A5D55219FEBD4ull,
};
constexpr Ask kAll[] = {PLAYER_PED, EXISTS, LOADING, BLACK, CHARACTER, CHARACTER_PED, INVENTORY_OF, FIND, GET, CHILD, HOW_MANY, IN_HAND, CARRIES, WEAPON_VALID, AMMO_TYPE, AMMO, PICTURES, ON_FOOT, WHERE, LID, BESIDE};

constexpr uint32_t kPeople[2] = {0x072B3FF4u, 0xD058819Fu}, kNodeSlot[2] = {0xD07C7F8Du, 0xDEA71BFAu}, kNode = 0x4F31C2D3u, kWardrobe = 0x350BCC77u,
                   kWardrobeSlot = 0x3DABBFA7u, kLocker = 0x7A2BBA25u, kOnBody = 0x1D2757A5u, kStored = 0xB0D77466u, kPockets = 0xDFB35A06u, kTools = 0xC4DE1C03u, kAmmoSlot = 0xB0117842u,
                   kCash = 0x7C407083u, kUnarmed = 0x5595784Fu, kMale = 0x28B9713Fu, kFemale = 0xF31883A7u;
// Bags and trunks, found by Smart Trunk and Merge Da Bags (MIT).
constexpr uint32_t kCarried = 0xADD53A2Du, kLoot = 0xE2F17C38u, kTrunk = 0x23C538BEu, kBagItem = 0x970D49AEu, kPlainBag = 0x8C703474u;
constexpr uint32_t kStock = 0x2E49AB82u, kArmourSlot = 0x9FD13851u;  // three places for armour, one for parachutes
constexpr uint32_t kPlaces[][2] = {{0x37055C7Cu, 2}, {0x53511513u, 4}, {0xD9F82267u, 6}, {0x151E18AEu, 8}, {0xC6986959u, 10}};
// The body itself: hair, beard, make-up.
constexpr uint32_t kBody[] = {0xC428C925u, 0x68146FBFu, 0x1EEEB258u, 0x104DDB0Au, 0xDA736954u, 0xD1845892u, 0x20F5CBCBu, 0x6E6BA5FEu, 0x2D09B655u};

#include "../third_party/deeppockets/data/slots.inc"
struct Record {
    alignas(16) uint8_t b[256] = {};
    uint32_t at(int o) const { uint32_t v; memcpy(&v, b + o, 4); return v; }
    uint32_t item() const { return at(0x10); }
    uint32_t slot() const { return at(0x24); }
    Thing thing(int count, Where where) const { Thing t{item(), slot(), count, where, -1}; memcpy(t.id, b, 16); return t; }
    bool on() const { return b[0x28] != 0; }
    int count() const { return int(at(0x30)); }
    uint32_t children(uint32_t most) const { return std::min(at(0x38), most); }
    bool hasParent() const { return at(0x14) | at(0x18) | at(0x1C) | at(0x20); }
};
bool get(int inv, const uint8_t* id, Record* r) {
    alignas(16) uint8_t g[32] = {};
    memcpy(g, id, 16);
    return vh::invoke<BOOL>(GET, inv, g, r->b, FALSE) != FALSE;
}
bool child(int inv, const Record& of, uint32_t i, Record* r) {
    alignas(16) uint8_t g[32] = {};
    memcpy(g, of.b, 16);
    *r = Record{};
    return vh::invoke<BOOL>(CHILD, inv, g, int(i), r->b) != FALSE;
}
bool root(int inv, Record* r) {
    alignas(16) uint8_t nothing[32] = {}, id[32] = {};
    if (!vh::invoke<BOOL>(FIND, inv, nothing, kWardrobe, kWardrobeSlot, id) || !get(inv, id, r)) return false;
    for (int up = 0; up < 8 && r->hasParent(); ++up) {
        memcpy(id, r->b + 0x14, 16);
        *r = Record{};
        if (!get(inv, id, r)) return false;
    }
    return !r->hasParent();
}
bool readable(uint64_t p, size_t n) {
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION mi;
    if (p < 0x10000 || p >= 1ull << 47 || !VirtualQuery(reinterpret_cast<void*>(p), &mi, sizeof mi) || mi.State != MEM_COMMIT || (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
    return p + n <= reinterpret_cast<uint64_t>(mi.BaseAddress) + mi.RegionSize;
#else
    return p >= 0x10000 && n;
#endif
}
template <typename T>
bool peek(uint64_t at, T* out) {
    if (!readable(at, sizeof(T))) return false;
    memcpy(out, reinterpret_cast<const void*>(at), sizeof(T));
    return true;
}
// What is fitted on a gun, two levels down: an attachment can hold parts of its own. The looks and the plain parts are left out.
void fitted(int inv, const Record& of, int depth, std::vector<Part>* out) {
    for (uint32_t i = 0, n = of.children(128); i < n && out->size() < 8; ++i) {
        Record k;
        if (!child(inv, of, i, &k)) continue;
        if (k.on()) for (const auto& s : kPartSlots) {
            if (s.slot != k.slot()) continue;
            const char kind = !strcmp(s.name, "Optic") ? 'o' : !strcmp(s.name, "Muzzle") ? 'm' : !strcmp(s.name, "Light / Laser") ? 'l' : !strcmp(s.name, "Foregrip") ? 'f' : !strcmp(s.name, "Magazine") ? 'c' : 0;
            if (kind) out->push_back({k.item(), kind});
            break;
        }
        if (depth < 2 && k.children(1)) fitted(inv, k, depth + 1, out);
    }
}
bool sack(int inv, const Record& r, Sack* out) {
    if (r.item() != kBagItem && r.item() != kPlainBag && !r.children(1)) return false;  // an animal, an outfit: no bag
    *out = {r.item(), 0, {}};
    memcpy(out->id, r.b, 16);
    bool loot = r.item() == kBagItem || r.item() == kPlainBag;
    for (uint32_t i = 0, n = r.children(64); i < n; ++i) {
        Record g;
        if (!child(inv, r, i, &g) || g.slot() != kLoot) continue;
        loot = true;
        const auto it = std::find_if(out->loot.begin(), out->loot.end(), [&](const Thing& t) { return t.code == g.item(); });
        if (it != out->loot.end()) it->count += g.count();
        else out->loot.push_back({g.item(), g.slot(), g.count(), Where::Other, -1});
    }
    out->full = fullness(out->loot);
    return loot;
}
struct Car { alignas(16) uint8_t id[16]; Entity car; };
// The game's own cards of the cars in use: which car in the world has which trunk. Only looked at, and only in the build
// these places are of (ready()); everything on the way is checked before it is followed.
std::vector<Car> cars() {
    std::vector<Car> out;
    uint64_t p = reinterpret_cast<uint64_t>(getGameBase());
    for (const uint64_t step : {0x98C17E0, 0x28, 0x58, 0x18, 0x10}) if (!p || !peek(p + step, &p)) return out;
    uint32_t size[2];
    if (!p || !peek(p + 8, &size)) return out;
    const uint32_t n = std::max(size[0], size[1]);
    for (uint32_t i = 0; n <= 64 && i < n; ++i) {
        struct { uint32_t key, a, again, b; uint64_t card; } e;
        if (!peek(p + 0x28 + 0x18ull * i, &e) || !(e.key & 0x7FFFFFFFu) || (e.key ^ e.again) & 0x7FFFFFFFu || e.card % 8) continue;
        Car c{};
        uint32_t id[4];
        static_assert(sizeof(Entity) == 16);
        if (!peek(e.card + 0xB8, &id) || id[0] != 0x80000000u || id[1] || !peek(e.card + 0xF8, &c.car)) continue;
        memcpy(c.id, id, 16);
        if (c.car.valid() && vh::invoke<BOOL>(EXISTS, c.car)) out.push_back(c);
    }
    return out;
}
// The lid is up and you stand at the car. The fifth door is the trunk, as in every GTA.
bool atTrunk(const Ped& me, const Entity& car) {
    if (vh::invoke<float>(LID, car, 5) < 0.3f) return false;
    const Vector3 a = vh::invoke<Vector3>(WHERE, me, TRUE), b = vh::invoke<Vector3>(WHERE, car, TRUE);
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y < 25 && z * z < 6.25f;
}
void trunk(int inv, const Ped& me, Trunk* out) {
    if (!vh::invoke<BOOL>(ON_FOOT, me)) return;
    for (const Car& c : cars()) {
        Record car, place;
        if (!atTrunk(me, c.car) || !get(inv, c.id, &car) || memcmp(car.b, c.id, 16)) continue;
        for (uint32_t i = 0, n = car.children(64); i < n; ++i) {
            if (!child(inv, car, i, &place) || place.slot() != kTrunk) continue;
            out->open = true;
            for (const auto& [item, many] : kPlaces) if (place.item() == item) out->places = int(many);
            for (uint32_t k = 0, m = place.children(64); k < m; ++k) {
                Record r;
                Sack s;
                if (!child(inv, place, k, &r)) continue;
                if (sack(inv, r, &s)) out->sacks.push_back(std::move(s));
                else if (r.count() > 0 || r.children(1)) out->extra.push_back(r.thing(std::max(1, r.count()), Where::Other));
            }
            return;
        }
    }
}
}  // namespace

bool ready(std::string* why) {
    if (getGameVersion() != kBuild) { *why = "another version of the game, it needs 1.0.2.1"; return false; }
    for (const Ask a : kAll)
        if (!nativeExists(a)) { *why = "one of the game's commands is missing"; return false; }
    return true;
}
bool playing() {
    const Ped me = vh::invoke<Ped>(PLAYER_PED);
    return me.valid() && vh::invoke<BOOL>(EXISTS, me) && !vh::invoke<BOOL>(LOADING) && !vh::invoke<BOOL>(BLACK);
}

namespace {
void tell(int inv, const Record& r, int depth, std::string (*name)(uint32_t), std::string* out, int* left) {
    if (--*left < 0) return;
    char b[120];
    snprintf(b, sizeof b, "%*s%08X in %08X x%d%s, %u inside  ", depth * 2, "", unsigned(r.item()), unsigned(r.slot()), r.count(), r.on() ? " on" : "", unsigned(r.at(0x38)));
    *out += b + name(r.item()) + "\n";
    if (depth > 5 || r.item() == kWardrobe || r.item() == kLocker) return;
    for (uint32_t i = 0, n = r.children(64); i < n; ++i) {
        Record c;
        if (child(inv, r, i, &c)) tell(inv, c, depth + 1, name, out, left);
    }
}
}  // namespace
std::string explore(std::string (*name)(uint32_t)) {
    const Ped me = vh::invoke<Ped>(PLAYER_PED);
    const int inv = vh::invoke<int>(INVENTORY_OF, me);
    std::string out;
    int left = 1500;
    if (inv == -1) return out;
    for (const Car& c : cars()) {
        Record car;
        if (!atTrunk(me, c.car) || !get(inv, c.id, &car)) continue;
        out += "The car at the open trunk\n";
        tell(inv, car, 0, name, &out, &left);
    }
    Record top;
    if (!root(inv, &top)) return out;
    out += "\nBeside the characters and the cars\n";
    for (uint32_t i = 0, n = top.children(256); i < n; ++i) {
        Record r;
        if (!child(inv, top, i, &r)) continue;
        if (r.item() != kNode) { if (r.item() != 0x87C367A9u) tell(inv, r, 0, name, &out, &left); continue; }
        out += "\nOn a character\n";
        // The guns with the whole of their records: what tells a hidden one from the others is looked for there.
        for (uint32_t k = 0, m = r.children(1024); k < m; ++k) {
            Record e, g;
            if (!child(inv, r, k, &e) || e.item() != kLocker) continue;
            for (uint32_t q = 0, t = e.children(200); q < t; ++q) {
                if (!child(inv, e, q, &g)) continue;
                char b[24];
                snprintf(b, sizeof b, "  gun %08X ", unsigned(g.item()));
                out += b + name(g.item()) + (vh::invoke<BOOL>(CARRIES, me, g.item()) ? ", carried" : "") + "\n   ";
                for (int p = 0; p < 3; ++p) {  // nothing in the records tells a hidden one: what the game answers about it then
                    snprintf(b, sizeof b, " v%d u%d", int(vh::invoke<BOOL>(0x8A50F6947A775EB4ull, g.item(), p) != FALSE), int(vh::invoke<BOOL>(0x49FBF18A3B499F38ull, g.item(), p) != FALSE));
                    out += b;
                }
                for (int o = 0x24; o < 0x100; o += 4) { snprintf(b, sizeof b, " %08X", unsigned(g.at(o))); out += b; }
                out += "\n";
                for (uint32_t z = 0, y = g.children(24); z < y; ++z) {
                    Record c;
                    if (!child(inv, g, z, &c)) continue;
                    snprintf(b, sizeof b, "      %08X", unsigned(c.item()));
                    out += b;
                    snprintf(b, sizeof b, " in %08X x%d", unsigned(c.slot()), c.count());
                    out += std::string(b) + (c.on() ? " on" : "") + "\n";
                    out += "       ";
                    for (int o = 0x24; o < 0x100; o += 4) if (c.at(o)) { snprintf(b, sizeof b, " %02X:%08X", o, unsigned(c.at(o))); out += b; }
                    out += "\n";
                    for (uint32_t w = 0, v = c.children(16); w < v; ++w) if (Record d; child(inv, c, w, &d)) { snprintf(b, sizeof b, "        %08X", unsigned(d.item())); out += b; snprintf(b, sizeof b, " in %08X", unsigned(d.slot())); out += std::string(b) + (d.on() ? " on" : ""); }
                    out += "\n";
                }
            }
        }
        for (uint32_t k = 0, m = r.children(1024); k < m; ++k) {
            Record e;
            if (child(inv, r, k, &e) && e.slot() != kPockets && e.slot() != kTools && e.slot() != kAmmoSlot) tell(inv, e, 1, name, &out, &left);
        }
    }
    return out;
}

bool trunkAt(uint64_t id[2]) {
    const Ped me = vh::invoke<Ped>(PLAYER_PED);
    const int inv = vh::invoke<int>(INVENTORY_OF, me);
    for (const Car& c : cars()) {
        Record car, place;
        if (inv == -1 || !atTrunk(me, c.car) || !get(inv, c.id, &car)) continue;
        for (uint32_t i = 0, n = car.children(64); i < n; ++i)
            if (child(inv, car, i, &place) && place.slot() == kTrunk) { memcpy(id, place.b, 16); return true; }
    }
    return false;
}
// Right behind the car, at the lid itself: at a door the key is the game's. As Smart Trunk does it (MIT), a little wider.
bool behindOpenTrunk() {
    const Ped me = vh::invoke<Ped>(PLAYER_PED);
    if (!vh::invoke<BOOL>(ON_FOOT, me)) return false;
    const Vector3 p = vh::invoke<Vector3>(WHERE, me, TRUE);
    for (const Car& c : cars()) {
        if (!atTrunk(me, c.car)) continue;
        Vector3 back;
        back.y = -1;
        const Vector3 mid = vh::invoke<Vector3>(BESIDE, c.car, Vector3{}), b = vh::invoke<Vector3>(BESIDE, c.car, back);
        const float dx = p.x - mid.x, dy = p.y - mid.y, bx = b.x - mid.x, by = b.y - mid.y, along = dx * bx + dy * by, side = dx * by - dy * bx;
        if (along > 1.3f && along < 4.8f && side > -1.5f && side < 1.5f) return true;
    }
    return false;
}
bool atOpenTrunk() {
    const Ped me = vh::invoke<Ped>(PLAYER_PED);
    if (!vh::invoke<BOOL>(ON_FOOT, me)) return false;
    const auto all = cars();
    return std::any_of(all.begin(), all.end(), [&](const Car& c) { return atTrunk(me, c.car); });
}

// With `clothesOf` the wardrobe, by far the largest part, is taken from that earlier look.
bool read(Bag* out, const Bag* clothesOf) {
    *out = {};
    const Ped me = vh::invoke<Ped>(PLAYER_PED);
    for (int i = 0; i < 2; ++i) {
        const Entity c = vh::invoke<Entity>(CHARACTER, kPeople[i]);
        if (c.valid() && vh::invoke<Ped>(CHARACTER_PED, c) == me) out->who = i;
    }
    const int inv = vh::invoke<int>(INVENTORY_OF, me);
    Record top;
    if (out->who < 0 || inv == -1 || !root(inv, &top)) return false;
    alignas(16) uint64_t held[2] = {};
    vh::invoke<BOOL>(IN_HAND, me, held, 0, FALSE);
    const uint32_t hand = uint32_t(held[0]);

    for (uint32_t i = 0, n = top.children(256); i < n; ++i) {
        Record node;
        if (!child(inv, top, i, &node) || node.item() != kNode) continue;
        const int who = node.slot() == kNodeSlot[0] ? 0 : node.slot() == kNodeSlot[1] ? 1 : -1;
        if (who < 0) continue;
        const bool mine = who == out->who;
        Person& p = out->people[who];
        p.there = true;
        // The game itself says what is in the hand and on the body; that holds for guns and for the rod or the binoculars alike.
        // A found gun has a record of its own on the body, beside that of the same gun in the shop's list. Only the first is the one that is
        // carried: the trunk moves nothing for the other (an AK that could not be put away, seen in game).
        std::vector<uint32_t> found;
        const auto weapon = [&](Thing t) {
            if (mine && !(t.slot == kOwned && std::count(found.begin(), found.end(), t.code)) && vh::invoke<BOOL>(WEAPON_VALID, t.code)) {
                if (t.code == hand) t.where = Where::Hand;
                else if (t.where != Where::Stored && vh::invoke<BOOL>(CARRIES, me, t.code)) t.where = Where::Carried;
                const uint32_t type = vh::invoke<uint32_t>(AMMO_TYPE, me, t.code);
                if (type) t.ammo = std::max(0, vh::invoke<int>(AMMO, me, type));
            }
            // One entry for a gun: the nearer one counts.
            const auto it = std::find_if(p.things.begin(), p.things.end(), [&](const Thing& x) { return x.code == t.code; });
            if (it == p.things.end()) p.things.push_back(t);
            else if (int(t.where) < int(it->where)) *it = t;
        };
        for (uint32_t k = 0, m = node.children(1024); k < m; ++k) {
            Record e;
            if (!child(inv, node, k, &e)) continue;
            if (e.item() == kWardrobe && clothesOf) {
                for (const Thing& t : clothesOf->people[who].things) if (t.where == Where::Worn || t.where == Where::Wardrobe) p.things.push_back(t);
            } else if (e.item() == kWardrobe) {
                for (uint32_t q = 0, t = e.children(20000); q < t; ++q) {
                    Record g;
                    if (!child(inv, e, q, &g) || g.item() == kMale || g.item() == kFemale || std::count(std::begin(kBody), std::end(kBody), g.slot())) continue;
                    p.things.push_back(g.thing(1, g.on() ? Where::Worn : Where::Wardrobe));
                }
            } else if (e.item() == kLocker) {
                for (uint32_t q = 0, t = e.children(1024); q < t; ++q) if (Record g; child(inv, e, q, &g) && g.slot() == kOnBody) found.push_back(g.item());
                for (uint32_t q = 0, t = e.children(1024); q < t; ++q) {
                    Record g;
                    if (!child(inv, e, q, &g) || g.item() == kUnarmed) continue;
                    Thing gun = g.thing(std::max(1, g.count()), g.slot() == kStored ? Where::Stored : Where::Other);
                    if (mine && g.children(1)) fitted(inv, g, 0, &gun.parts);
                    weapon(std::move(gun));
                }
            } else if (e.item() == kCarried) {
                for (uint32_t q = 0, t = e.children(8); q < t; ++q) {
                    Record g;
                    Sack s;
                    if (child(inv, e, q, &g) && sack(inv, g, &s)) p.sacks.push_back(std::move(s));
                }
            } else if (e.item() == kStock) {
                for (uint32_t q = 0, t = e.children(16); q < t; ++q) {
                    Record g;
                    if (!child(inv, e, q, &g) || g.count() < 1) continue;
                    const auto it = std::find_if(p.stock.begin(), p.stock.end(), [&](const Thing& x) { return x.code == g.item(); });
                    if (it != p.stock.end()) { it->count += g.count(); continue; }
                    Thing s = g.thing(g.count(), Where::Other);
                    const Info* i = info(s.code);
                    if (i && !strcmp(i->picture, "vest")) { s.slot = kArmourSlot; s.where = Where::Wardrobe; }  // it is put on like one of the wardrobe
                    p.stock.push_back(s);
                }
            } else if (e.item() != kCash && e.slot() != kAmmoSlot && e.count() > 0) {
                // Tools, pockets, and any place no list knows: shown as well, so that nothing of the wheel goes missing without a word.
                weapon(e.thing(e.count(), e.slot() == kPockets ? Where::Pockets : e.slot() == kTools ? Where::Tools : Where::Other));
            }
        }
    }
    trunk(inv, me, &out->trunk);
    out->cash = vh::invoke<long long>(HOW_MANY, inv, kCash, FALSE);
    return out->people[out->who].there;
}

uint64_t pictureOf(uint32_t code) {
    static std::map<uint32_t, uint64_t> known;
    if (const auto it = known.find(code); it != known.end()) return it->second;
    alignas(16) uint64_t b[64] = {};
    uint64_t small = 0, large = 0;
    const uint64_t list = vh::invoke<int>(PICTURES, code, b, 0) ? b[1] : 0;
    uint32_t n = 0;
    if (list && readable(list, 0x10)) memcpy(&n, reinterpret_cast<const void*>(list + 0x0C), 4);
    for (uint32_t i = 0; i < n && i < 16; ++i) {
        const uint64_t e = list + 0x28 + 24ull * i;
        if (!readable(e, 24)) break;
        uint64_t key;
        uint32_t kind;
        memcpy(&key, reinterpret_cast<const void*>(e), 8);
        memcpy(&kind, reinterpret_cast<const void*>(e + 20), 4);
        if (kind == 0xAB4B056Du) small = key;
        if (kind == 0x0C7D4B6Du) large = key;
    }
    if (!small && !large) {
        static constexpr struct { uint32_t code; uint64_t key; } kLootPictures[] = {
#include "../third_party/smarttrunk/pictures.inc"
        };
        for (const auto& l : kLootPictures) if (l.code == code) large = l.key;
    }
    return known[code] = large ? large : small;
}
long long cash() { return vh::invoke<long long>(HOW_MANY, vh::invoke<int>(INVENTORY_OF, vh::invoke<Ped>(PLAYER_PED)), kCash, FALSE); }
}  // namespace kv
