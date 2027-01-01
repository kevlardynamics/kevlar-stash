// A made-up game answers the same commands as the real one, from a made-up save. What is read from it must be what is in it.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include "main.h"
#include "read.h"

#define CHECK(x) do { ++g_checks; if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static int g_checks = 0;

struct Node { uint32_t item, slot; int count; bool on; std::vector<int> kids; int parent = -1; };
static std::vector<Node> g_tree;
static std::set<uint32_t> g_carried;
static std::set<uint64_t> g_used;
static float g_lid = 0, g_far = 2;
static bool g_foot = true;
static int g_lidAsked = -1;
static uint32_t g_hand = 0, g_version = kv::kBuild;
static uint64_t g_missing = 0, g_id, g_ret[16];
static std::vector<uint64_t> g_args;

static int add(int parent, uint32_t item, uint32_t slot, int count = 1, bool on = false) {
    g_tree.push_back({item, slot, count, on, {}, parent});
    const int me = int(g_tree.size()) - 1;
    if (parent >= 0) g_tree[size_t(parent)].kids.push_back(me);
    return me;
}
static void guid(uint8_t* to, int i) { memset(to, 0, 16); if (i >= 0) { const uint32_t v[4] = {0x80000000u, 0, 0xABC00000u + uint32_t(i), 7}; memcpy(to, v, 16); } }
static int from(uint64_t p) { uint32_t a; memcpy(&a, reinterpret_cast<uint8_t*>(p) + 8, 4); return a >= 0xABC00000u && a < 0xABC00000u + g_tree.size() ? int(a - 0xABC00000u) : -1; }
static bool record(int i, uint64_t to) {
    if (i < 0) return false;
    uint8_t* b = reinterpret_cast<uint8_t*>(to);
    const Node& n = g_tree[size_t(i)];
    memset(b, 0, 128);
    guid(b, i);
    memcpy(b + 0x10, &n.item, 4);
    guid(b + 0x14, n.parent);
    memcpy(b + 0x24, &n.slot, 4);
    b[0x28] = n.on;
    memcpy(b + 0x30, &n.count, 4);
    const uint32_t k = uint32_t(n.kids.size());
    memcpy(b + 0x38, &k, 4);
    return true;
}
// The way to the cards of the cars, as it lies in the game: a pointer in the image, three more, a table, two cards.
static std::vector<uint8_t> g_image(0x98C17E8);
alignas(16) static uint8_t g_way[4][256], g_cards[2][512];
static void cardsReady(int car, int other) {
    const auto set = [](uint8_t* at, auto v) { memcpy(at, &v, sizeof v); };
    const auto at = [](const void* p) { return reinterpret_cast<uint64_t>(p); };
    set(g_image.data() + 0x98C17E0, at(g_way[0]));
    set(g_way[0] + 0x28, at(g_way[1])); set(g_way[1] + 0x58, at(g_way[2])); set(g_way[2] + 0x18, at(g_way[3] + 128));
    static uint8_t table[0x28 + 3 * 0x18 + 64];
    set(g_way[3] + 128 + 0x10, at(table));
    set(table + 8, 2u); set(table + 12, 3u);
    for (int i = 0; i < 2; ++i) {
        uint8_t* e = table + 0x28 + 0x18 * i;
        set(e, 5u + unsigned(i)); set(e + 8, (5u + unsigned(i)) | 0x80000000u); set(e + 16, at(g_cards[i]));
        const uint32_t id[4] = {0x80000000u, 0, 0xABC00000u + uint32_t(i ? other : car), 7};
        memcpy(g_cards[i] + 0xB8, id, 16);
        set(g_cards[i] + 0xF8, uint64_t(i ? 901 : 900));
    }
}
extern "C" {
void* getGameBase() { return g_image.data(); }
void nativeInit(uint64_t id) { g_id = id; g_args.clear(); }
void nativePush64(uint64_t c) { g_args.push_back(c); }
BOOL nativeExists(uint64_t id) { return id != g_missing; }
uint32_t getGameVersion() { return g_version; }
uint64_t* nativeCall() {
    g_used.insert(g_id);
    memset(g_ret, 0, sizeof g_ret);
    const auto& a = g_args;
    switch (g_id) {
        case 0x6471F11FF69D8A77ull: g_ret[0] = 1; break;                       // the player: Jason's body
        case 0xD1F0E9882BD42914ull: g_ret[0] = 1; break;
        case 0xCFF4391AEED220A9ull: g_ret[0] = a[0] == 0x072B3FF4u ? 100 : 200; break;
        case 0x9351E011CE38F58Eull: g_ret[0] = a[0] == 100 ? 1 : 2; break;
        case 0x5C09919CEC2DCB5Dull: g_ret[0] = 5; break;
        case 0xE7A37576779202C1ull:
            for (size_t i = 0; i < g_tree.size(); ++i) if (g_tree[i].item == uint32_t(a[2]) && g_tree[i].slot == uint32_t(a[3])) { guid(reinterpret_cast<uint8_t*>(a[4]), int(i)); g_ret[0] = 1; break; }
            break;
        case 0x3B546F7668FF1710ull: g_ret[0] = record(from(a[1]), a[2]); break;
        case 0xD4C7C4BB3265B7A0ull: { const int p = from(a[1]); g_ret[0] = p >= 0 && a[2] < g_tree[size_t(p)].kids.size() && record(g_tree[size_t(p)].kids[a[2]], a[3]); break; }
        case 0x0368842118780FA2ull: g_ret[0] = 12345; break;
        case 0x465FE2ABC5781BB4ull: { const uint64_t h = g_hand; memcpy(reinterpret_cast<void*>(a[2]), &h, 8); g_ret[0] = 1; break; }
        case 0x2BD74AAD0D65E791ull: g_ret[0] = g_carried.count(uint32_t(a[2])); break;
        case 0xA30CCB4C6C838EE9ull: { const kv::Info* i = kv::info(uint32_t(a[0])); g_ret[0] = i && (!strcmp(i->kind, "long_gun") || !strcmp(i->kind, "handgun") || !strcmp(i->kind, "melee") || !strcmp(i->kind, "throwable") || uint32_t(a[0]) == 0xCCCA787Du || uint32_t(a[0]) == 0x9B1C613Cu); break; }
        case 0xCD94608B80152C74ull: g_ret[0] = uint32_t(a[2]) == 0x63701876u ? 77 : 0; break;
        case 0xAA86B93EC62DDFCEull: g_ret[0] = a[2] == 77 ? 64 : 0; break;
        case 0x4C80A64DFE011982ull: g_ret[0] = g_foot; break;
        case 0x6C660BB25792A0F9ull: { const float v[3] = {a[0] == 1 ? 0.f : a[0] == 900 ? g_far : 300.f, 0, 0}; memcpy(g_ret, v, 12); break; }
        case 0x098A5D55219FEBD4ull: g_lidAsked = int(a[2]); memcpy(g_ret, &g_lid, 4); break;
        default: break;
    }
    return g_ret;
}
}

static const kv::Thing* find(const kv::Person& p, uint32_t code) {
    const kv::Thing* f = nullptr;
    for (const auto& t : p.things) if (t.code == code) { CHECK(!f); f = &t; }
    return f;
}

int main(int argc, char** argv) {
    using kv::Where;
    constexpr uint32_t kGuns = 0x7A78C04Du, kThrown = 0x1D2757A5u, kStored = 0xB0D77466u, kPockets = 0xDFB35A06u, kTools = 0xC4DE1C03u;
    constexpr uint32_t pistol = 0x63701876u, rod = 0xCCCA787Du, binoculars = 0x9B1C613Cu, parachute = 0x02874CE7u, zombix = 0x2D06662Eu, frag = 0xC24E18BFu, bat = 0x29E48687u, rifle = 0xA13BCF8Eu, mystery = 0x12345678u;
    std::string why;
    CHECK(kv::ready(&why));
    g_version = 1;
    CHECK(!kv::ready(&why) && !why.empty());
    g_version = kv::kBuild;
    g_missing = 0xD4C7C4BB3265B7A0ull;
    CHECK(!kv::ready(&why));
    g_missing = 0;

    kv::Bag bag;
    CHECK(!kv::read(&bag));  // no save loaded: no tree
    const int root = add(-1, 0x48C58E62u, 0);
    add(root, 0xDEADBEEFu, 0xB0B67F6Bu);  // a membership: no character
    const int jason = add(root, 0x4F31C2D3u, 0xD07C7F8Du), lucia = add(root, 0x4F31C2D3u, 0xDEA71BFAu);
    const int wardrobe = add(jason, 0x350BCC77u, 0x3DABBFA7u), locker = add(jason, 0x7A2BBA25u, 1);
    add(wardrobe, 0x28B9713Fu, 1);                      // which body: no garment
    add(wardrobe, 0x5A25A67Eu, 0x3EDC3C10u, 1, true);   // worn
    add(wardrobe, 0xC04C0DECu, 0x3EDC3C10u);            // not worn
    add(wardrobe, 0x11111111u, 0x68146FBFu, 1, true);   // hair
    add(locker, 0x5595784Fu, kGuns);                    // bare hands
    {  // with a sight that is on, a muzzle that lies beside it, and a lamp on the sight
        const int g = add(locker, pistol, kGuns), sight = add(g, 0x33330001u, 0x0C099F66u, 1, true);
        add(g, 0x33330002u, 0x0AB2AC21u); add(sight, 0x33330003u, 0x0F1FD519u, 1, true); add(g, 0x33330004u, 0x01690B77u, 1, true);
    }
    add(locker, bat, kGuns);
    add(locker, rifle, kStored);
    add(locker, frag, kThrown, 4);
    add(jason, rod, kTools);
    {  // what was bought for the trunk: armour in three places, parachutes in one
        const int stock = add(jason, 0x2E49AB82u, 0x1DD52122u);
        for (const uint32_t place : {0x1D9BC810u, 0xF4C2765Eu, 0xC2CD9275u}) add(stock, 0xAA9DECEFu, place);
        add(stock, 0x916416E4u, 0x24E16D9Bu, 2);
    }
    add(jason, binoculars, kTools);
    add(jason, parachute, kTools);
    add(jason, zombix, kPockets, 5);
    add(jason, mystery, 0x99999999u);
    add(jason, 0x7C407083u, kPockets, 20000);           // cash
    add(jason, 0x22222222u, 0xB0117842u, 90);           // rounds: shown with the gun
    add(jason, 0x01AC89A4u, kPockets, 0);               // used up
    const int hers = add(lucia, 0x7A2BBA25u, 1);
    add(hers, pistol, kGuns);
    g_carried = {pistol, rod, frag};
    g_hand = rod;

    CHECK(kv::playing());
    const std::vector<Node> before = g_tree;
    CHECK(kv::read(&bag));
    CHECK(bag.who == 0 && bag.cash == 12345 && bag.people[0].there && bag.people[1].there);
    const kv::Person& j = bag.people[0];
    CHECK(j.things.size() == 11);
    CHECK(j.stock.size() == 2 && j.stock[0].code == 0xAA9DECEFu && j.stock[0].count == 3 && j.stock[0].where == Where::Wardrobe && j.stock[1].count == 2 && !find(j, 0x916416E4u) && !find(j, 0x2E49AB82u));
    CHECK(find(j, pistol)->where == Where::Carried && find(j, pistol)->ammo == 64);
    { const auto& on = find(j, pistol)->parts; CHECK(on.size() == 2 && on[0].code == 0x33330001u && on[0].kind == 'o' && on[1].code == 0x33330003u && on[1].kind == 'l'); }  // not the one that lies beside it, no colour
    CHECK(find(j, rod)->where == Where::Hand);           // the fishing rod, in the hand
    CHECK(find(j, binoculars)->where == Where::Tools);
    CHECK(find(j, parachute)->where == Where::Tools);
    CHECK(find(j, rifle)->where == Where::Stored);
    CHECK(find(j, frag)->where == Where::Carried && find(j, frag)->count == 4);
    CHECK(find(j, bat)->where == Where::Other);
    CHECK(find(j, zombix)->where == Where::Pockets && find(j, zombix)->count == 5);
    CHECK(find(j, mystery)->where == Where::Other);      // unknown, and still shown
    CHECK(find(j, 0x5A25A67Eu)->where == Where::Worn && find(j, 0xC04C0DECu)->where == Where::Wardrobe);
    CHECK(!find(j, 0x5595784Fu) && !find(j, 0x7C407083u) && !find(j, 0x11111111u) && !find(j, 0x22222222u) && !find(j, 0x01AC89A4u));
    CHECK(bag.people[1].things.size() == 1 && bag.people[1].things[0].ammo == -1);  // not the one being played: nothing is claimed
    CHECK(before.size() == g_tree.size() && !memcmp(&before[3].item, &g_tree[3].item, 8));

    kv::Bag again;
    CHECK(kv::read(&again) && kv::same(bag, again));
    g_tree[size_t(wardrobe) + 2].on = false;
    g_hand = pistol;
    CHECK(kv::read(&again) && !kv::same(bag, again));

    // A bag on the back, and a car with two bags, an animal and no gun of its own.
    constexpr uint32_t bagItem = 0x970D49AEu, loot = 0xE2F17C38u, bills = 0x0E75D177u, coke = 0xE60D02F5u, gems = 0xB705AF17u;
    const int mine = add(add(jason, 0xADD53A2Du, 0x5E21B84Fu), bagItem, 0x2A0DE6F6u);
    add(mine, bills, loot, 6); add(mine, bills, loot, 4);
    const int cars = add(root, 0x87C367A9u, 3), car = add(cars, 0xCA500001u, 1), far = add(cars, 0xCA500002u, 2);
    const int place = add(car, 0x53511513u, 0x23C538BEu);
    const int b1 = add(place, bagItem, 0x4161789Eu), b2 = add(place, bagItem, 0x334BDC73u);
    add(place, 0x0008A1AEu, 0x56FC23D3u);
    add(b1, coke, loot, 2); add(b2, gems, loot, 3);
    add(add(add(far, 0x37055C7Cu, 0x23C538BEu), bagItem, 0x4161789Eu), coke, loot, 8);
    CHECK(!kv::atOpenTrunk());                           // no cards yet
    cardsReady(car, far);
    CHECK(!kv::atOpenTrunk() && kv::read(&bag) && !bag.trunk.open && bag.trunk.sacks.empty());  // the lid is down
    CHECK(bag.people[0].sacks.size() == 1 && bag.people[0].sacks[0].loot.size() == 1 && bag.people[0].sacks[0].loot[0].count == 10 && bag.people[0].sacks[0].full == 50);
    CHECK(!find(bag.people[0], 0xADD53A2Du));
    g_lid = 1;
    CHECK(kv::atOpenTrunk());
    CHECK(g_lidAsked == 5);
    CHECK(kv::read(&bag) && bag.trunk.open);
    CHECK(bag.trunk.places == 4);
    CHECK(bag.trunk.sacks.size() == 2 && bag.trunk.sacks[0].full == 25 && bag.trunk.sacks[1].full == -1 && bag.trunk.sacks[1].loot[0].count == 3);
    g_far = 9; CHECK(!kv::atOpenTrunk());
    g_far = 2; g_foot = false; CHECK(!kv::atOpenTrunk());
    g_foot = true;
    memset(g_cards[0] + 0xB8, 0, 4);                     // a card that is not one
    CHECK(!kv::atOpenTrunk());
    cardsReady(car, far);
    kv::Bag fast;                                        // without the wardrobe: the same, from the earlier look
    CHECK(kv::read(&fast, &bag) && kv::same(fast, bag));
    CHECK(kv::usable({zombix}) && kv::usable({binoculars}) && !kv::usable({bills}) && !kv::usable({mystery}));

    {   // As seen in game: a gun of the locker, bought or found, keeps its place. And a found gun that is carried has a
        // record of its own beside that of the same gun in the list: that is the one the trunk must be given.
        constexpr uint32_t ak = 0x5DD5E66Du, known = 0xF238661Cu, mini = 0x77080F3Eu, duke = 0x298D4E30u;
        const auto shop = [&](uint32_t c, bool parts) { const int g = add(locker, c, kGuns), v = add(g, c ^ 1, 0x055BAF0Cu, 1, true); if (parts) add(v, c ^ 2, 0x01u, 1, true); };
        shop(ak, true); const int own = add(locker, ak, kThrown); shop(known, false); shop(mini, true); shop(duke, false); add(locker, duke, kStored);
        g_carried.insert(ak);
        kv::Bag b;
        CHECK(kv::read(&b));
        const kv::Person& p = b.people[0];
        const auto* a = find(p, ak);
        uint32_t id = 0;
        if (a) memcpy(&id, reinterpret_cast<const uint8_t*>(a->id) + 8, 4);
        CHECK(a && a->where == Where::Carried && a->slot == kThrown && id == 0xABC00000u + uint32_t(own));
        CHECK(find(p, known)->where == Where::Other && find(p, known)->slot == kGuns);
        CHECK(find(p, mini)->where == Where::Other && find(p, mini)->slot == kGuns);
        CHECK(find(p, duke)->where == Where::Stored && find(p, duke)->slot == kStored);
        g_carried.erase(ak);
    }
    // Every weapon and tool of the wheel has a name and a size that lies on its side.
    for (const uint32_t c : {rod, binoculars, parachute, zombix, frag, bat, pistol, 0xEBA4BBDEu, 0xD17E2826u, 0xA6023444u, 0xA2FB1CAEu, 0x11B52F05u}) CHECK(kv::info(c) && kv::cellsAcross(c) >= kv::cellsDown(c));
    CHECK(!kv::info(mystery) && !kv::info(0) && !kv::info(0xFFFFFFFFu));

    std::vector<int> all;
    for (int i = 0; i < int(j.things.size()); ++i) all.push_back(i);
    for (const int columns : {2, 5, 14}) {
        const auto spots = kv::pack(j.things, all, columns);
        CHECK(spots.size() == all.size());
        std::set<std::pair<int, int>> cells;
        for (const auto& s : spots) {
            CHECK(s.x >= 0 && s.x + s.w <= columns);
            for (int y = 0; y < s.h; ++y) for (int x = 0; x < s.w; ++x) CHECK(cells.insert({s.x + x, s.y + y}).second);
        }
    }
    printf("%d checks passed, %zu different commands used\n", g_checks, g_used.size());
    if (argc > 1) {
        FILE* f = fopen(argv[1], "wb");
        const std::string s = kv::toScript(bag);
        fwrite(s.data(), 1, s.size(), f);
        fclose(f);
    }
}
