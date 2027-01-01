// Stands in for ViceHook.dll and the game, on Windows or Wine: KEVLAR.asi itself is loaded and played with.
#include <windows.h>
#include "types.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>
static std::vector<std::string> g_log;
static void say(const char* f, ...) { char b[600]; va_list v; va_start(v, f); vsnprintf(b, sizeof b, f, v); va_end(v); g_log.push_back(b); printf("  game: %s\n", b); fflush(stdout); }
static uint32_t joaat(const char* s) { uint32_t h = 0; for (; *s; ++s) { h += uint8_t(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s); h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static const std::set<uint32_t> g_guns = {0x63701876u, 0x298D4E30u, 0x13A8DC79u, 0xF238661Cu};
static void moved(uint64_t list);
struct Node { uint32_t item, slot; int count; bool on; std::vector<int> kids; int parent = -1; };
static std::vector<Node> g_tree;
static std::set<uint32_t> g_carried;
static std::set<uint64_t> g_used;
static float g_lid = 0, g_far = 2;
static bool g_foot = true;
static int g_lidAsked = -1;
static float g_speed = 1;
static int g_tapped = 0;
static uint32_t g_hand = 0, g_version = 1794606036u;
typedef void (*KeyboardHandler_)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
static float g_side = 0, g_back = 2;  // where you stand, from the middle of the car
static int g_hudOn = 1, g_mission = 0;
static bool g_stuck = false;  // the game puts no gun into the trunk
static int g_cash = 12345;
static uint32_t g_state = 0; static int g_left = 0;  // how it is drunk, and what is left
static uint32_t g_drink = 0;  // in the hand, from a shop
static int g_onBody = 0, g_made = 0, g_linked[4] = {-1, -1, -1, -1};  // things on the body: 701, 702
static bool g_refuses = false;
static uint64_t g_missing = 0, g_id, g_ret[16];
static std::vector<uint64_t> g_args;

static int add(int parent, uint32_t item, uint32_t slot, int count = 1, bool on = false) {
    g_tree.push_back({item, slot, count, on, {}, parent});
    const int me = int(g_tree.size()) - 1;
    if (parent >= 0) g_tree[size_t(parent)].kids.push_back(me);
    return me;
}
static void drop(int i) { auto& k = g_tree[size_t(g_tree[size_t(i)].parent)].kids; k.erase(std::remove(k.begin(), k.end(), i), k.end()); g_tree[size_t(i)].item = 0; }
static void guid(uint8_t* to, int i) { memset(to, 0, 16); if (i >= 0) { const uint32_t v[4] = {0x80000000u, 0, 0xABC00000u + uint32_t(i), 7}; memcpy(to, v, 16); } }
static int from(uint64_t p) { uint32_t a; memcpy(&a, reinterpret_cast<uint8_t*>(p) + 8, 4); return a >= 0xABC00000u && a < 0xABC00000u + g_tree.size() ? int(a - 0xABC00000u) : -1; }
static bool record(int i, uint64_t to) {
    if (i < 0 || !g_tree[size_t(i)].item) return false;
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
static uint8_t* g_image_ = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0xB100000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
struct Image { uint8_t* data() { return g_image_; } } g_image;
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
#define OUT extern "C" __declspec(dllexport)
OUT void* getGameBase() { return g_image.data(); }
OUT void nativeInit(uint64_t id) { g_id = id; g_args.clear(); }
OUT void nativePush64(uint64_t c) { g_args.push_back(c); }
OUT BOOL nativeExists(uint64_t id) { return id != g_missing; }
OUT uint32_t getGameVersion() { return g_version; }
OUT uint64_t* nativeCall() {
    g_used.insert(g_id);
    memset(g_ret, 0, sizeof g_ret);
    const auto& a = g_args;
    switch (g_id) {
        case 0x6471F11FF69D8A77ull: g_ret[0] = 1; break;                       // the player: Jason's body
        case 0xD1F0E9882BD42914ull: g_ret[0] = 1; break;
        case 0xCFF4391AEED220A9ull: g_ret[0] = a[0] == 0x072B3FF4u ? 100 : 200; break;
        case 0x9351E011CE38F58Eull: g_ret[0] = a[0] == 100 ? 1 : 2; break;
        case 0x5C09919CEC2DCB5Dull: g_ret[0] = g_mission ? 0xC0000006u : 5; break;
        case 0xE7A37576779202C1ull:
            for (size_t i = 0; i < g_tree.size(); ++i) if (g_tree[i].item == uint32_t(a[2]) && g_tree[i].slot == uint32_t(a[3])) { guid(reinterpret_cast<uint8_t*>(a[4]), int(i)); g_ret[0] = 1; break; }
            break;
        case 0x3B546F7668FF1710ull: g_ret[0] = record(from(a[1]), a[2]); break;
        case 0xD4C7C4BB3265B7A0ull: { const int p = from(a[1]); g_ret[0] = p >= 0 && a[2] < g_tree[size_t(p)].kids.size() && record(g_tree[size_t(p)].kids[a[2]], a[3]); break; }
        case 0x0368842118780FA2ull: g_ret[0] = uint64_t(g_cash); break;
        case 0x465FE2ABC5781BB4ull: { const uint64_t h = g_hand; memcpy(reinterpret_cast<void*>(a[2]), &h, 8); g_ret[0] = 1; break; }
        case 0x2BD74AAD0D65E791ull: g_ret[0] = g_carried.count(uint32_t(a[2])); break;
        case 0xA30CCB4C6C838EE9ull: g_ret[0] = g_guns.count(uint32_t(a[0])) || uint32_t(a[0]) == 0xCCCA787Du; break;
        case 0xAE6600DA1235EB35ull: g_ret[0] = joaat(uint32_t(a[0]) == 0x63701876u ? "GROUP_PISTOL" : "GROUP_RIFLE"); break;
        case 0xAB6883F352096D4Dull: g_hand = uint32_t(a[2]); say("hand %08X", g_hand); break;
        case 0x1AFD2C98310B39A2ull: say("dropped %08X", g_hand); g_carried.erase(g_hand); g_hand = 0; g_ret[0] = 1234; break;
        case 0xAF7AB7A9697D509Full: memcpy(&g_speed, &a[0], 4); break;
        case 0xFC28595CA0088AF6ull: moved(a[4]); g_ret[0] = 1; break;
        case 0x09D93418D2E643B2ull: g_ret[0] = 1; break;
        case 0xABA16E88DDC31078ull: { uint32_t it; memcpy(&it, reinterpret_cast<void*>(a[2]), 4); if (it == 0x3F9C09B6u || it == 0x891444F2u || it == 0x55BACA9Fu || it == 0x367DE062u) { g_drink = it; if (it == 0x55BACA9Fu) g_onBody = 800; say("drinks"); } g_ret[0] = 1; break; }
        case 0x442FF77C7FBBDA3Bull: g_ret[0] = g_drink; break;
        case 0x390A1492955C235Dull: g_ret[0] = g_drink ? g_state : 0; break;
        case 0x8E62ADF720093A6Eull: g_ret[0] = uint64_t(g_drink ? g_left : 0); break;
        case 0x31226DE2E6DC2476ull: g_ret[0] = 3; break;
        case 0x0742F4121381B7F0ull: g_ret[0] = g_drink != 0; break;
        case 0x6DEF2C9A2589560Cull: g_ret[0] = a[0] == 800 ? 0xA81F0DCAu : 1; break;  // the cup of a menu
        case 0x4023EC4D016F5443ull: { const uint64_t model = uint32_t(a[0]) == 0x55BACA9Fu ? 0xA81F0DCAu : 0; memcpy(reinterpret_cast<uint8_t*>(a[1]) + 16, &model, 8); g_ret[0] = 1; break; }
        case 0xE9500D321E10C3EDull: if (g_drink == 0x55BACA9Fu) g_onBody = 0; g_drink = 0; say("stops"); break;
        case 0x57630A15EAAA0AC4ull: { const int i = from(a[1] + 0x18); if (i >= 0) { --g_tree[size_t(i)].count; say("used, %d left", g_tree[size_t(i)].count); } break; }
        case 0xCD94608B80152C74ull: g_ret[0] = uint32_t(a[2]) == 0x63701876u ? 77 : 0; break;
        case 0xAA86B93EC62DDFCEull: g_ret[0] = a[2] == 77 ? 64 : 0; break;
        case 0x4C80A64DFE011982ull: g_ret[0] = g_foot; break;
        case 0x6C660BB25792A0F9ull: { const float v[3] = {a[0] == 1 ? g_side : a[0] == 900 ? 0.f : 300.f, a[0] == 1 ? -g_back : 0.f, 0}; memcpy(g_ret, v, 12); break; }
        case 0x4F1ED7B7E7660CD7ull: { float off[2]; memcpy(off, &a[2], 8); const float v[3] = {a[0] == 900 ? off[0] : 300.f, off[1], 0}; memcpy(g_ret, v, 12); break; }
        case 0x098A5D55219FEBD4ull: g_lidAsked = int(a[2]); memcpy(g_ret, &g_lid, 4); break;
        case 0x82CBE33BD59EF411ull: {  // what it is for: one tag, an action
            static uint8_t tags[0x40]; const uint32_t n = 1, action = 0x1234, kind = 0xC76BC07Du; memcpy(tags + 8, &n, 4); memcpy(tags + 0x28, &action, 4); memcpy(tags + 0x2C, &kind, 4);
            const uint64_t at = reinterpret_cast<uint64_t>(tags); memcpy(reinterpret_cast<void*>(a[1] + 40), &at, 8); g_ret[0] = 1; break; }
        case 0x89A26B655BE4EE2Cull: {  // an item, asked for by where it shall be
            const uint8_t* q = reinterpret_cast<const uint8_t*>(a[1]);
            uint64_t kind, n; uint32_t why, item, slot; memcpy(&kind, q, 8); memcpy(&why, q + 8, 4); memcpy(&item, q + 0x24, 4); memcpy(&slot, q + 0x3C, 4); memcpy(&n, reinterpret_cast<void*>(kind + 0x10), 8);
            const int at = from(reinterpret_cast<uint64_t>(q + 0x2C));
            if (n != 0xD21B3990DF027728ull || why != 0x9E01FDABu || at < 0) { say("a request the game would not take"); break; }
            add(at, item, slot); say("a new %08X at %08X", item, slot); break; }
        case 0x7145869C1D7EF209ull: {
            const int loot = from(a[2]), to = from(a[4]);
            if (loot < 0 || to < 0 || uint32_t(a[5]) != 0xE2F17C38u) { say("a move the game would not make"); break; }
            const int old = g_tree[size_t(loot)].parent;
            const uint32_t item = g_tree[size_t(loot)].item;
            drop(loot); add(to, item, 0xE2F17C38u, int(a[3]));
            if (g_tree[size_t(old)].kids.empty()) drop(old);  // the game takes the empty bag away
            say("moved %d", int(a[3])); g_ret[0] = 1; break; }
        case 0x158C3F087DC97878ull: g_ret[0] = 150; break;
        case 0x92E8F3C3EA28A89Full: g_ret[0] = 200; break;
        case 0xF6740262543ACD06ull: g_ret[0] = 2; break;
        case 0xE51744387071BD00ull: g_hudOn = int(a[0]); break;
        case 0xB0D3D66927F932D5ull: g_ret[0] = uint64_t(g_onBody); g_ret[1] = 0; break;
        case 0x0A39FD3BB0CC7794ull: g_ret[0] = g_onBody != 0; break;
        case 0x7B5833A6470AD5C0ull: g_ret[0] = 1; break;
        case 0x0CA3380A0F4B08A6ull: if (!g_refuses) { g_onBody = int(a[0]); say("on the body"); } break;
        case 0x9B10D2F10DC7C11Eull: g_linked[0] = from(a[a.size() - 1]); say("linked"); break;
        case 0x55B7A478431ADA8Full: guid(reinterpret_cast<uint8_t*>(a[a.size() - 1]), g_linked[0]); break;
        case 0x42E65B68B32C7387ull: say("the thing of the bag goes"); g_onBody = 0; break;
        default: break;
    }
    return g_ret;
}
static void moved(uint64_t list) {
    uint32_t n; memcpy(&n, reinterpret_cast<void*>(list + 8), 4);
    for (uint32_t i = 0; i < n; ++i) {
        uint64_t e; memcpy(&e, reinterpret_cast<void*>(list + 0x28 + 8 * i), 8);
        int way; memcpy(&way, reinterpret_cast<void*>(e + 0x1C), 4);
        uint8_t id[16]; memcpy(id, reinterpret_cast<void*>(e + 0x0C), 16);
        const int k = from(reinterpret_cast<uint64_t>(id));
        if (k < 0) { say("a gun that is not there"); continue; }
        const uint32_t item = g_tree[size_t(k)].item;
        if (g_drink) { say("the hands are full"); continue; }
        if (way == 1 && g_stuck) { say("stays on the body"); continue; }
        if (way == 2) g_carried.insert(item); else g_carried.erase(item);
        say("%s %08X", way == 2 ? "out of the trunk" : "into the trunk", item);
    }
}
// ---- ViceHook -------------------------------------------------------------------------------------------------------
struct Script { void (*main)(); void* fiber; ULONGLONG at; };
static std::vector<Script> g_scripts;
static void* g_home;
static std::vector<std::string> g_words;
OUT void scriptRegister(HMODULE, void (*m)()) { g_scripts.push_back({m, nullptr, 0}); }
OUT void scriptUnregister(HMODULE) { g_scripts.clear(); }
static Script* g_now;
OUT void scriptWait(DWORD ms) { g_now->at = GetTickCount64() + ms; SwitchToFiber(g_home); }
OUT BOOL spawnObject(uint64_t, Vector3, Object* out) { ++g_made; uint64_t h[2] = {700u + uint64_t(g_made), 0}; memcpy(out, h, sizeof *out); return TRUE; }
static KeyboardHandler_ g_keys;
OUT void keyboardHandlerRegister(KeyboardHandler_ f) { g_keys = f; }
OUT void keyboardHandlerUnregister(KeyboardHandler_) { g_keys = nullptr; }
OUT void logLine(const char* s) { say("log %s", s); }
OUT void showNotification(const char* s) { say("note %s", s); }
static float g_x = 0, g_y = 0;  // the last thing drawn is the foot of the pointer
OUT void drawRect(float x, float y, float, float, uint32_t) { g_x = x * 1280; g_y = y * 720 - 14 * 1.15f; }
OUT void drawText(const char* s, float, float, float, uint32_t, int) { g_words.push_back(s); }
OUT int createTexture(const wchar_t*) { return -1; }
OUT void drawImage(int, float, float, float, float, float, float, float, uint32_t) {}
static void CALLBACK begin(void* p) { reinterpret_cast<Script*>(p)->main(); }
static void frames(int ms) {
    for (const ULONGLONG end = GetTickCount64() + ms; GetTickCount64() < end; Sleep(8)) {
        g_words.clear();
        { static bool was = false; const bool is = GetAsyncKeyState('A') < 0; if (is && !was) ++g_tapped; was = is; }
        for (size_t i = 0; i < g_scripts.size(); ++i) {
            Script& s = g_scripts[i];
            if (s.at > GetTickCount64()) continue;
            if (!s.fiber) s.fiber = CreateFiber(1 << 20, begin, &s);
            g_now = &s;
            SwitchToFiber(s.fiber);
        }
    }
}
static void key(WORD vk, bool up) { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = vk; i.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0; SendInput(1, &i, sizeof i); }
static void mouse(DWORD f, int dx = 0, int dy = 0) { INPUT i{}; i.type = INPUT_MOUSE; i.mi.dwFlags = f; i.mi.dx = dx; i.mi.dy = dy; SendInput(1, &i, sizeof i); Sleep(15); }
static bool said(const char* s) { for (const auto& l : g_log) if (l.find(s) != std::string::npos) { g_log.clear(); return true; } return false; }
static bool shows(const char* s) { for (const auto& w : g_words) if (w.find(s) != std::string::npos) return true; return false; }
static int g_bad = 0, g_all = 0;
#define CHECK(x) do { ++g_all; if (!(x)) { ++g_bad; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static void point(float x, float y) {
    for (int k = 0; k < 400 && (std::abs(g_x - x) > 2 || std::abs(g_y - y) > 2); ++k) {
        const float dx = std::max(-30.f, std::min(30.f, x - g_x)), dy = std::max(-30.f, std::min(30.f, y - g_y));
        SetCursorPos(400, 300);
        mouse(MOUSEEVENTF_MOVE, int(dx), int(dy));
        frames(12);
    }
}
static void click() { mouse(MOUSEEVENTF_LEFTDOWN); frames(40); mouse(MOUSEEVENTF_LEFTUP); frames(200); }

OUT int play(const char* asi) {
    constexpr uint32_t kGuns = 0x7A78C04Du, kStored = 0xB0D77466u, kPockets = 0xDFB35A06u, kTools = 0xC4DE1C03u, pistol = 0x63701876u, rifle = 0x298D4E30u, sniper = 0x13A8DC79u, pump = 0xF238661Cu;
    g_home = ConvertThreadToFiber(nullptr);
    const uint8_t unlock[] = {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A};
    memcpy(g_image_ + 0x4D9DAB0, unlock, 8);
    const int root = add(-1, 0x48C58E62u, 0), jason = add(root, 0x4F31C2D3u, 0xD07C7F8Du);
    const int wardrobe = add(jason, 0x350BCC77u, 0x3DABBFA7u), locker = add(jason, 0x7A2BBA25u, 1);
    add(wardrobe, 0x28B9713Fu, 1); add(wardrobe, 0x01E19206u, 0xA037E99Fu, 1, true); add(wardrobe, 0x02329F04u, 0xA037E99Fu);
    for (const uint32_t g : {pistol, rifle, pump}) add(add(add(locker, g, kGuns), g ^ 1, 2, 1, true), g ^ 2, 3, 1, true);  // bought: with their parts
    add(locker, sniper, kStored);
    add(jason, 0xCCCA787Du, kTools); add(jason, 0x2D06662Eu, kPockets, 5);
    const int cars = add(root, 0x87C367A9u, 3), car = add(cars, 0xCA500001u, 1), other = add(cars, 0xCA500002u, 2), place = add(car, 0x53511513u, 0x23C538BEu);
    add(add(place, 0x970D49AEu, 0x4161789Eu), 0xE60D02F5u, 0xE2F17C38u, 2);
    const int holder = add(jason, 0xADD53A2Du, 0x5E21B84Fu);
    { const uint64_t n = 0xD21B3990DF027728ull; memcpy(g_image_ + 0x3EAE9ED, &n, 8); }
    cardsReady(car, other);
    g_carried = {pistol, rifle, pump};
    SetEnvironmentVariableA("LARP_DATA_DIR", "C:\\kvtest\\data");
    SetEnvironmentVariableA("LARP_MNK_BINDINGS", "C:\\kvtest\\bindings.ini");
    CreateDirectoryA("C:\\kvtest", nullptr); CreateDirectoryA("C:\\kvtest\\data", nullptr); CreateDirectoryA("C:\\kvtest\\data\\7952987A", nullptr); CreateDirectoryA("C:\\kvtest\\data\\7952987A\\saves", nullptr);
    if (FILE* f = fopen("C:\\kvtest\\data\\7952987A\\saves\\one", "wb")) { fputs("a saved game", f); fclose(f); }
    if (FILE* f = fopen("C:\\kvtest\\bindings.ini", "wb")) { fputs("MoveLeft = Q\r\nLB = A\r\n", f); fclose(f); }
    const HMODULE m = LoadLibraryA(asi);
    printf("loaded: %p, error %lu\n", (void*)m, m ? 0 : GetLastError());
    CHECK(m && g_scripts.size() == 2);
    if (!m) return 1;
    frames(5000);
    CHECK(said("maintenez A"));
    frames(300);
    CHECK(!shows("KEVLAR"));
    key('A', false); frames(900);
    CHECK(shows("KEVLAR") && shows("Jason") && !shows("Coffre"));
    CHECK(GetAsyncKeyState('A') >= 0 && !g_tapped && g_speed < 0.5f);   // the game saw nothing of it, and the world goes slowly
    key('A', true); frames(200);
    CHECK(!shows("KEVLAR") && !g_tapped && g_speed == 1);     // let go: closed, as the wheel
    key('A', false); frames(60); key('A', true); frames(300);
    CHECK(!shows("KEVLAR") && g_tapped == 1 && GetAsyncKeyState('A') >= 0);  // a short press is the game's: it takes the gun
    key('A', false); frames(400); CHECK(shows("KEVLAR"));
    point(100, 120); click(); CHECK(said("hand 298D4E30"));
    point(100, 350); click(); CHECK(said("hand 63701876"));
    point(600, 480); click(); CHECK(said("hand 5595784F"));
    point(100, 650); click(); frames(400); CHECK(said("used, 4 left"));
    CHECK(GetFileAttributesA("C:\\kvtest\\KEVLAR\\sauvegardes") != INVALID_FILE_ATTRIBUTES);
    g_lid = 1; frames(1300); CHECK(shows("Coffre"));
    g_log.clear();
    point(880, 120); mouse(MOUSEEVENTF_LEFTDOWN); frames(40); point(100, 120); mouse(MOUSEEVENTF_LEFTUP); frames(900);
    { bool in = false, out = false; for (const auto& l : g_log) { in |= l == "into the trunk 298D4E30"; out |= l == "out of the trunk 13A8DC79"; } CHECK(in && out); }
    CHECK(g_hand == sniper && g_carried.count(sniper) && !g_carried.count(rifle));
    g_log.clear();
    point(100, 350); mouse(MOUSEEVENTF_RIGHTDOWN); mouse(MOUSEEVENTF_RIGHTUP); frames(900); CHECK(said("into the trunk 63701876"));
    point(1140, 38); click(); point(830, 140); click(); CHECK(shows("Retour"));
    point(1100, 120); click(); frames(900); CHECK(shows("KEVLAR"));  // this game has no dressing: it says so and goes on
    key(VK_ESCAPE, false); key(VK_ESCAPE, true); frames(100); key(VK_ESCAPE, false); key(VK_ESCAPE, true); frames(400);
    CHECK(!shows("KEVLAR") && g_speed == 1);                  // and it stays closed although the key is still held
    key('A', true); frames(200); key('A', false); frames(400); CHECK(shows("KEVLAR")); g_lid = 0; frames(1300); CHECK(!shows("Coffre") && !shows("TEMENTS")); key('A', true); frames(200); CHECK(!shows("KEVLAR"));
    g_foot = false; frames(300); key('A', false); frames(100); CHECK(GetAsyncKeyState('A') < 0 && !shows("KEVLAR")); key('A', true);  // in a car: the game's own wheel
    // F at an open trunk: the bags, which are dragged out and back in. Away from a trunk F is the game's.
    g_foot = true; g_lid = 0; frames(1300);
    key('F', false); frames(60); CHECK(GetAsyncKeyState('F') < 0); key('F', true); frames(200); CHECK(!shows("KEVLAR"));
    g_lid = 1; frames(300); key('A', false); frames(600); key('A', true); frames(300);  // reads the trunk
    key('F', false); frames(60); CHECK(GetAsyncKeyState('F') >= 0); key('F', true); frames(600);
    CHECK(shows("Sacs de butin") && shows("Sac 1") && g_speed < 0.5f);
    g_log.clear();
    const auto pull = [](float x, float y, float x2, float y2) { point(x, y); mouse(MOUSEEVENTF_LEFTDOWN); frames(40); point(x2, y2); mouse(MOUSEEVENTF_LEFTUP); frames(2500); };
    const auto logged = [](const char* w) { for (const auto& l : g_log) if (l.find(w) != std::string::npos) return true; return false; };
    pull(880, 200, 600, 550);
    CHECK(logged("a new 970D49AE at 2A0DE6F6") && logged("moved 2") && logged("on the body") && logged("linked") && g_onBody == 701);
    CHECK(g_tree[size_t(holder)].kids.size() == 1 && g_tree[size_t(place)].kids.empty());
    g_log.clear();
    pull(600, 550, 900, 300);
    CHECK(logged("a new 970D49AE at 4161789E") && logged("moved 2") && logged("the thing of the bag goes") && !g_onBody);
    CHECK(g_tree[size_t(holder)].kids.empty() && g_tree[size_t(place)].kids.size() == 1);
    g_log.clear(); g_refuses = true;  // the body does not take it: everything goes back into the trunk
    pull(880, 200, 600, 550); frames(7000);
    CHECK(g_tree[size_t(holder)].kids.empty() && g_tree[size_t(place)].kids.size() == 1 && logged("back in the trunk") && logged("the thing of the bag goes"));
    { int loot = 0; for (const auto& n : g_tree) if (n.item == 0xE60D02F5u) loot += n.count; CHECK(loot == 2); }
    key('F', false); frames(60); key('F', true); frames(300); CHECK(!shows("KEVLAR") && g_speed == 1);
    CHECK(GetFileAttributesA("C:\\kvtest\\KEVLAR\\coffre.txt") != INVALID_FILE_ATTRIBUTES);
    // At a door of the same car, the trunk open: F is the game's own (getting in)
    g_side = 2.2f; g_back = 0.3f; frames(400); key('F', false); frames(60); CHECK(GetAsyncKeyState('F') < 0); key('F', true); frames(300); CHECK(!shows("KEVLAR"));
    g_side = 0; g_back = 2.4f; frames(400); key('F', false); frames(60); CHECK(GetAsyncKeyState('F') >= 0); key('F', true); frames(500); CHECK(shows("Sacs de butin"));
    key('F', false); frames(60); key('F', true); frames(300); CHECK(!shows("KEVLAR") && !shows("VIE"));
    // A drink from a shop: kept, drunk later; and with one in the hand a gun still goes into the trunk.
    const auto file = [] { char b[256] = {}; if (FILE* f = fopen("C:\\kvtest\\KEVLAR\\nourriture.txt", "rb")) { fread(b, 1, 255, f); fclose(f); } return std::string(b); };
    g_lid = 0; g_drink = 0x3F9C09B6u; frames(1300); g_log.clear();
    key('A', false); frames(600); CHECK(shows("KEVLAR"));
    point(545, 150); click(); frames(2500); CHECK(!g_drink && logged("stops") && file() == "0 3F9C09B6 1\n");
    g_log.clear(); point(545, 150); click(); frames(1500); CHECK(g_drink && logged("drinks") && file().empty());
    key('A', true); frames(300);
    g_lid = 1; g_carried.insert(pistol); frames(1300); key('A', false); frames(600); g_log.clear();
    point(100, 350); mouse(MOUSEEVENTF_RIGHTDOWN); mouse(MOUSEEVENTF_RIGHTUP); frames(3500);
    CHECK(logged("into the trunk 63701876") && !logged("the hands are full") && !g_drink && file() == "0 3F9C09B6 1\n");
    // A gun that will not go into the trunk: then the other one does not come out, so that none is thrown away.
    g_stuck = true; g_carried = {sniper, pump}; frames(1300); g_log.clear();
    for (auto& n : g_tree) if (n.item == rifle) n.slot = kStored;
    frames(2500);
    pull(1140, 120, 100, 120); frames(6000);
    CHECK(logged("stays on the body") && !logged("out of the trunk"));
    g_stuck = false;
    key('A', true); frames(300);
    // A bar out of a machine, which no list knows: RANGER shows, and its key puts it into the pockets.
    g_lid = 0; g_drink = 0; frames(600); CHECK(!shows("RANGER"));
    g_drink = 0x891444F2u; frames(600); CHECK(shows("RANGER") && !shows("KEVLAR"));
    g_log.clear(); key('R', false); frames(60); CHECK(GetAsyncKeyState('R') >= 0); key('R', true); frames(2500);
    CHECK(!g_drink && logged("stops") && logged("dans les poches") && file().find("0 891444F2 1") != std::string::npos && !shows("RANGER"));
    key('R', false); frames(60); CHECK(GetAsyncKeyState('R') < 0); key('R', true);
    // A menu: the sandwich is food, the cup a thing that is carried. R for the one; the cup is a drink then, and R again for it.
    g_drink = 0x75207F7Au; g_onBody = 800; frames(700); CHECK(shows("RANGER"));
    g_log.clear(); key('R', false); frames(60); key('R', true); frames(11000);
    { int n = 0; for (const auto& l : g_log) n += l == "drinks"; CHECK(n == 1); }  // once
    CHECK(g_drink == 0x55BACA9Fu && file().find("0 75207F7A 1") != std::string::npos && file().find("55BACA9F") == std::string::npos && shows("RANGER"));
    key('R', false); frames(60); key('R', true); frames(2500);
    CHECK(!g_drink && file().find("0 55BACA9F 1") != std::string::npos && !shows("RANGER"));
    g_onBody = 801; frames(700); CHECK(!shows("RANGER")); g_onBody = 0;  // an animal: nothing to do with it
    // A drink that is thrown away and picked up again is empty.
    g_drink = 0x55BACA9Fu; frames(700); CHECK(shows("RANGER")); frames(2500); g_drink = 0; frames(600); g_drink = 0x55BACA9Fu; frames(600); CHECK(!shows("RANGER")); g_drink = 0; frames(600);
    // A drink that is drunk up is not kept. First by the way it is drunk, then by what the game counts; a new one can be kept again.
    g_drink = 0; frames(3000); g_cash -= 9; g_state = 0x866A1A18u; frames(2500); g_drink = 0x55BACA9Fu; frames(700); CHECK(shows("RANGER"));
    g_state = 0xD71EB0EFu; frames(700); g_state = 0x866A1A18u; frames(700); CHECK(shows("RANGER"));  // standing up is not drinking
    g_log.clear(); g_state = joaat("drink_fastfoodcup_chug"); frames(900); g_state = 0x866A1A18u; frames(700); CHECK(!shows("RANGER") && logged("is empty, by the way"));
    { const std::string was = file(); key('R', false); frames(60); key('R', true); frames(2500); CHECK(g_drink && file() == was); }
    g_drink = 0; frames(3000); g_cash -= 9; g_left = 3; frames(2500); g_drink = 0x55BACA9Fu; frames(700); CHECK(shows("RANGER"));
    g_state = joaat("drink_fastfoodcup_chug"); frames(500); g_left = 1; frames(300); g_state = 0x866A1A18u; frames(700); CHECK(shows("RANGER"));  // some is left
    g_log.clear(); g_left = 0; frames(900); CHECK(!shows("RANGER") && logged("is empty, by the game's count"));
    g_drink = 0; frames(3000); g_cash -= 9; g_left = 3; frames(2500); g_drink = 0x55BACA9Fu; frames(700); CHECK(shows("RANGER")); g_drink = 0; g_left = 0; g_state = 0; frames(3000);
    // As the game really counts: up, from 0 of 3.
    g_drink = 0; g_left = 0; frames(3000); g_cash -= 9; g_state = 0x866A1A18u; frames(600); g_drink = 0x55BACA9Fu; frames(700); CHECK(shows("RANGER"));
    g_left = 2; frames(700); CHECK(shows("RANGER")); g_left = 3; frames(900); CHECK(!shows("RANGER")); g_drink = 0; g_left = 0; g_state = 0; frames(3000);
    // A pack of six: kept whole, and a click takes one beer out of it. Six times, then it is gone.
    { g_cash -= 9; g_drink = 0x0C6E5DB4u; frames(900); CHECK(shows("RANGER")); key('R', false); frames(60); key('R', true); frames(2500); CHECK(!g_drink && file().find("0 0C6E5DB4 1") != std::string::npos);
      key('A', false); frames(700); float at = 0;
      for (float x = 545; x < 760 && !at; x += 60) { point(x, 150); frames(200); if (shows("prendre une bi")) at = x; }
      CHECK(at > 0); g_log.clear(); point(at, 150); click(); frames(2000); CHECK(g_drink == 0x367DE062u && logged("out of the pack") && file().find("10 0C6E5DB4 5") != std::string::npos && file().find("0 0C6E5DB4 1") != std::string::npos);
      key('A', true); frames(300); g_drink = 0; frames(3000); }
    // A gun goes onto the ground: the right click asks, JETER does it.
    g_carried = {pistol, rifle, pump}; for (auto& n : g_tree) if (n.item == rifle) n.slot = kGuns;
    g_lid = 0; frames(1300); key('A', false); frames(700); g_log.clear(); point(100, 120); mouse(MOUSEEVENTF_RIGHTDOWN); mouse(MOUSEEVENTF_RIGHTUP); frames(300); CHECK(shows("JETER") && !logged("dropped"));
    { const size_t had = g_carried.size(); point(182, 152); click(); frames(3500); CHECK(logged("dropped") && g_carried.size() == had - 1 && logged("par terre")); }
    key('A', true); frames(300);
    // An arms locker, shown once: from then on the key opens it there, and only there.
    g_lid = 0; g_stuck = false; frames(1300); key('A', false); frames(700); CHECK(!shows("CASIER")); point(1050, 658); click(); frames(2500); CHECK(shows("CASIER") && shows("KEVLAR"));
    key('A', true); frames(300); g_back = 30; frames(1300); key('A', false); frames(700); CHECK(shows("KEVLAR") && !shows("CASIER")); key('A', true); frames(300);
    CHECK(GetFileAttributesA("C:\\kvtest\\KEVLAR\\casiers.txt") != INVALID_FILE_ATTRIBUTES);
    // The menu with the keys: another key for the inventory, a button of the mouse for the bags, a refusal, and back to what it was.
    const auto press = [](WORD k) { key(k, false); frames(60); key(k, true); frames(200); };
    const auto line = [](const char* is) { char b[64]; GetPrivateProfileStringA("kevlar", is, "", b, 64, "C:\\kvtest\\KEVLAR\\kevlar.ini"); return std::string(b); };
    press(VK_F2); CHECK(shows("Touches de l'inventaire") && shows("Sacs de butin") && !shows("Photos") && g_speed == 1);
    key('Z', false); frames(60); CHECK(GetAsyncKeyState('Z') >= 0); key('Z', true); frames(60);  // the game gets no key meanwhile
    press(VK_F2); CHECK(!shows("Touches de l'inventaire"));
    press(VK_F2); press(VK_RETURN); CHECK(shows("Appuyez..."));
    press('R'); CHECK(shows("sert d") && shows("Appuyez..."));
    press(VK_F7); CHECK(shows("F7 est d") && line("touche") == "auto");
    press('K'); CHECK(!shows("Appuyez...") && line("touche") == "K");
    press(VK_DOWN); press(VK_RETURN); mouse(MOUSEEVENTF_MIDDLEDOWN); frames(60); mouse(MOUSEEVENTF_MIDDLEUP); frames(200); CHECK(line("coffre2") == "Mouse3" && shows("Clic molette"));
    press(VK_ESCAPE); CHECK(!shows("Touches de l'inventaire"));
    g_back = 30; frames(1300);
    key('K', false); frames(700); CHECK(shows("KEVLAR") && GetAsyncKeyState('K') >= 0); key('K', true); frames(300); CHECK(!shows("KEVLAR"));
    key('A', false); frames(600); CHECK(!shows("KEVLAR") && GetAsyncKeyState('A') < 0); key('A', true); frames(100);  // the game's again
    g_lid = 1; g_back = 2.4f; frames(1300); mouse(MOUSEEVENTF_MIDDLEDOWN); frames(60); CHECK(GetAsyncKeyState(VK_MBUTTON) >= 0); mouse(MOUSEEVENTF_MIDDLEUP); frames(500); CHECK(shows("KEVLAR") && shows("SAC (Clic molette)"));
    mouse(MOUSEEVENTF_MIDDLEDOWN); frames(60); mouse(MOUSEEVENTF_MIDDLEUP); frames(300); CHECK(!shows("KEVLAR"));
    g_back = 30; frames(600); mouse(MOUSEEVENTF_MIDDLEDOWN); frames(60); CHECK(GetAsyncKeyState(VK_MBUTTON) < 0); mouse(MOUSEEVENTF_MIDDLEUP); frames(100);  // not at the trunk: the game's
    press(VK_F2); for (int i = 0; i < 4; ++i) press(VK_DOWN);
    press(VK_RETURN); CHECK(shows("Inventory keys") && shows("English") && line("langue") == "en"); press(VK_RETURN); CHECK(shows("Teclas del inventario") && line("langue") == "es");
    press(VK_RETURN); CHECK(shows("Touches de l'inventaire") && line("langue") == "fr"); press(VK_ESCAPE);
    press(VK_F2); press(VK_UP); press(VK_UP); press(VK_RETURN); CHECK(shows("sont remises") && line("touche") == "auto" && line("coffre2") == "F");
    press(VK_ESCAPE);
    printf("%d checks with the plugin itself, %d failed\n", g_all, g_bad);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), g_bad != 0);
    return 0;
}
