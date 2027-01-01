// KEVLAR: the inventory in the place of the weapon wheel of GTA VI, story mode, build 1.0.2.1.
#include <windows.h>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <chrono>
#include <map>
#include <set>
#include <string>

#include "../third_party/deeppockets/db.h"
#include "../third_party/kerosene/kerosene.h"
#include "act.h"
#include "bags.h"
#include "guard.h"
#include "icon.h"
#include "main.h"
#include "input.h"
#include "lang.h"
#include "read.h"
#include "screen.h"
#include "photo.h"

namespace fs = std::filesystem;

namespace {
std::wstring g_dir;  // plugins\KEVLAR

// ---- What takes its time: one thing after another, on a script of its own --------------------------------------------------
std::deque<std::function<std::string()>> g_jobs;
bool g_working = false, g_done = false;
std::string g_said;
void worker() {
    for (;; WAIT(0)) {
        if (g_jobs.empty()) continue;
        g_working = true;
        const auto job = std::move(g_jobs.front());
        g_jobs.pop_front();
        if (std::string s = job(); !s.empty()) { util::log("%s", s.c_str()); g_said = std::move(s); }
        g_working = false;
        g_done = true;
    }
}
bool busy() { return g_working || !g_jobs.empty(); }

// ---- Files ------------------------------------------------------------------------------------------------------------------
std::string slurp(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
std::wstring variable(const wchar_t* name) {
    wchar_t b[1024];
    const DWORD n = GetEnvironmentVariableW(name, b, 1024);
    return n && n < 1024 ? std::wstring(b, n) : std::wstring();
}
bool save(const wchar_t* name, const std::string& text) {  // whole or not at all: the page may be reading it
    const fs::path to = fs::path(g_dir) / name, part = to.wstring() + L".new";
    { std::ofstream f(part, std::ios::binary | std::ios::trunc); f << text; if (!f.flush()) return false; }
    return MoveFileExW(part.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING);
}
// A copy of the saved games before anything is changed, once each time the game is started; the last five are kept.
// Nothing is ever written where the saves themselves are.
bool keepSaves() {
    static int done = -1;
    if (done >= 0) return done;
    done = 0;
    std::error_code e;
    const std::wstring data = variable(L"LARP_DATA_DIR");
    const fs::path from = fs::path(data) / L"7952987A" / L"saves", all = fs::path(g_dir) / L"sauvegardes";
    if (data.empty() || !fs::is_directory(from, e)) { util::log("no copy of the saves: their folder wasn't found"); return false; }
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t name[32];
    swprintf(name, 32, L"%04d-%02d-%02d_%02d-%02d-%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    fs::create_directories(all, e);
    fs::copy(from, all / name, fs::copy_options::recursive, e);
    if (e) { util::log("no copy of the saves: %s", e.message().c_str()); return false; }
    std::vector<fs::path> kept;
    for (const auto& d : fs::directory_iterator(all, e)) if (d.is_directory() && d.path().filename().wstring().rfind(L"20", 0) == 0) kept.push_back(d.path());
    std::sort(kept.begin(), kept.end());
    for (size_t i = 0; i + 5 < kept.size(); ++i) fs::remove_all(kept[i], e);
    util::log("the saves are copied to KEVLAR\\sauvegardes");
    done = 1;
    return true;
}
// kevlar.ini: [kevlar] touche = auto (the keys of the weapon wheel), a key's name, or non (the wheel stays as it is).
std::vector<int> wheelKeys() {
    const std::wstring ini = g_dir + L"\\kevlar.ini";
    wchar_t k[32] = {};
    GetPrivateProfileStringW(L"kevlar", L"touche", L"", k, 32, ini.c_str());
    std::string is;
    for (const wchar_t* c = k; *c; ++c) is += char(*c);
    if (is.empty()) { WritePrivateProfileStringW(L"kevlar", L"key", nullptr, ini.c_str()); WritePrivateProfileStringW(L"kevlar", L"touche", L"auto", ini.c_str()); is = "auto"; }
    if (is == "non") return {};
    if (is != "auto") {
        if (const int vk = input::anyKey(is)) return {vk};
        util::log("kevlar.ini: the key %s isn't known, auto is used", is.c_str());
    }
    std::vector<fs::path> files;
    if (const std::wstring f = variable(L"LARP_MNK_BINDINGS"); !f.empty()) files.push_back(f);
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    files.push_back(fs::path(exe).parent_path() / L"bindings.ini");
    for (const fs::path& f : files)
        if (const auto keys = input::wheelKeysIn(slurp(f)); !keys.empty()) return keys;
    return {VK_TAB};
}

// KEVLAR's keys, each a line of kevlar.ini: a key's name, a button of the mouse, or non. They are changed in the menu (F2).
struct Action { const wchar_t* line; const char *usual, *title, *note; int key; };
enum { Open, Bags, Keep, Menu, Photo, Actions, Shown = Photo };
Action g_actions[Actions] = {
    {L"touche", "auto", "Ouvrir l'inventaire", "À maintenir", 0},
    {L"coffre2", "F", "Sacs de butin", "Derrière un coffre ouvert", 0},
    {L"ranger", "R", "Ranger la nourriture", "Avec un produit en main", 0},
    {L"menu", "F2", "Ouvrir ce menu", "", 0},
    {L"photo", "F8", "Photos", "Une toutes les 2 secondes", 0},  // not in the menu: only in kevlar.ini
};
std::string setting(const wchar_t* line) {
    wchar_t k[32] = {};
    GetPrivateProfileStringW(L"kevlar", line, L"", k, 32, (g_dir + L"\\kevlar.ini").c_str());
    std::string is;
    for (const wchar_t* c = k; *c; ++c) is += char(*c);
    return is;
}
void set(const wchar_t* line, const std::string& is) { WritePrivateProfileStringW(L"kevlar", line, std::wstring(is.begin(), is.end()).c_str(), (g_dir + L"\\kevlar.ini").c_str()); }
void useKeys();
std::string words(int vk) {  // the signs of a French keyboard as they are printed on it
    if (vk >= 0xBA && vk <= 0xE2) if (const UINT c = MapVirtualKeyW(UINT(vk), MAPVK_VK_TO_CHAR) & 0x7FFF; c > 32 && c < 0x800) {
        const wchar_t w = wchar_t(c);
        char b[8] = {};
        if (WideCharToMultiByte(CP_UTF8, 0, &w, 1, b, 7, nullptr, nullptr) > 0) return b;
    }
    return kv::lang::key(input::keyWords(vk));
}
// "langue" in kevlar.ini: fr, en or es. Nothing there yet: that of Windows, and English for those KEVLAR does not speak.
void useLanguage() {
    kv::lang::Lang l = kv::lang::En;
    if (!kv::lang::from(setting(L"langue"), &l)) { const int w = GetUserDefaultUILanguage() & 0x3FF; l = w == LANG_FRENCH ? kv::lang::Fr : w == LANG_SPANISH ? kv::lang::Es : kv::lang::En; }
    kv::lang::use(l);
}
void nextLanguage() {
    kv::lang::use(kv::lang::Lang((kv::lang::now() + 1) % kv::lang::Langs));
    set(L"langue", kv::lang::code(kv::lang::now()));
    useKeys();  // the names of the keys on the page
    util::log("language: %s", kv::lang::code(kv::lang::now()));
}
bool g_auto = true;
std::vector<int> g_wheel;
void useKeys() {  // reads the file and takes them
    for (Action& a : g_actions) {
        std::string is = setting(a.line);
        if (is.empty()) set(a.line, is = a.usual);
        a.key = is == "non" || is == "auto" ? 0 : input::anyKey(is);
    }
    if (!g_actions[Menu].key) g_actions[Menu].key = VK_F2;  // without it the others could not be changed any more
    g_auto = setting(L"touche") == "auto";
    g_wheel = wheelKeys();
    // A key that two of them have is the first one's.
    for (int i = Bags; i < Actions; ++i) for (int k = Open; k < i; ++k) if (k == Open ? std::find(g_wheel.begin(), g_wheel.end(), g_actions[i].key) != g_wheel.end() : g_actions[i].key == g_actions[k].key) g_actions[i].key = 0;
    input::wheelKeys(g_wheel);
    input::second(g_actions[Bags].key);
    input::keep(g_actions[Keep].key);
    input::photo(g_actions[Photo].key);
    input::menu(g_actions[Menu].key);
    kv::screen::bagKey(g_actions[Bags].key ? words(g_actions[Bags].key) : "");
}
std::string wheelWords() { std::string n; for (const int k : g_wheel) n += (n.empty() ? "" : ", ") + words(k); return n; }
std::string gameKeys() {
    if (const std::wstring f = variable(L"LARP_MNK_BINDINGS"); !f.empty()) if (const std::string t = slurp(f); !t.empty()) return t;
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    return slurp(fs::path(exe).parent_path() / L"bindings.ini");
}
std::string changeKey(int action, int vk) {  // "" or why not
    if (input::keyTaken(vk)) return words(vk) + " est déjà prise par le moteur, un mod ou Windows.";
    for (int i = 0; i < Actions; ++i) {
        const bool same = i == Open ? std::find(g_wheel.begin(), g_wheel.end(), vk) != g_wheel.end() : g_actions[i].key == vk;
        if (same && i != action) return words(vk) + " sert déjà à : " + g_actions[i].title + ".";
    }
    set(g_actions[action].line, input::keyName(vk));
    useKeys();
    util::log("keys: %s is %s now", g_actions[action].title, input::keyName(vk).c_str());
    return "";
}
std::vector<kv::screen::KeyLine> keyLines(const std::string& game) {
    std::vector<kv::screen::KeyLine> v;
    for (int i = 0; i < Shown; ++i) {
        kv::screen::KeyLine l{g_actions[i].title, i == Open ? (g_wheel.empty() ? "Aucune" : wheelWords()) : words(g_actions[i].key), g_actions[i].note, false, i != Menu};
        if (i == Open && g_auto) l.note += ". Comme la roue du jeu";
        else if (const int k = i == Open ? (g_wheel.empty() ? 0 : g_wheel[0]) : g_actions[i].key; k && !input::usedBy(game, k).empty()) l.note += l.note.empty() ? "Sert aussi au jeu" : ". Sert aussi au jeu";
        v.push_back(l);
    }
    v.push_back({"Langue", kv::lang::name(kv::lang::now()), "Clic : langue suivante", false, false});  // the line after the keys
    return v;
}

// Four outfits for each of the two, in KEVLAR\tenues.txt: "0 1 CODE CODE ..." is Jason's second.
std::vector<uint32_t> g_outfits[2][4];
void loadOutfits() {
    std::ifstream f(fs::path(g_dir) / L"tenues.txt");
    for (std::string line; std::getline(f, line);) {
        int who = -1, n = -1, at = 0;
        if (sscanf(line.c_str(), "%d %d%n", &who, &n, &at) != 2 || who < 0 || who > 1 || n < 0 || n > 3) continue;
        auto& o = g_outfits[who][n];
        o.clear();
        for (const char* c = line.c_str() + at; *c && o.size() < 32;) {
            char* end;
            const unsigned long v = strtoul(c, &end, 16);
            if (end == c) break;
            o.push_back(uint32_t(v));
            c = end;
        }
    }
}
bool saveOutfits() {
    std::string s;
    for (int w = 0; w < 2; ++w) for (int n = 0; n < 4; ++n) {
        if (g_outfits[w][n].empty()) continue;
        s += std::to_string(w) + " " + std::to_string(n);
        for (const uint32_t c : g_outfits[w][n]) { char b[12]; snprintf(b, sizeof b, " %08X", unsigned(c)); s += b; }
        s += "\n";
    }
    return save(L"tenues.txt", s);
}
bool sameClothes(std::vector<uint32_t> a, std::vector<uint32_t> b) { std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end()); return a == b; }
// Outfits kept twice are one outfit: putting them on changes nothing. The later ones become others, of clothes that are owned.
void partOutfits(int who) {
    bool changed = false;
    for (int n = 1; n < 4; ++n) for (int m = 0; m < n; ++m) {
        if (g_outfits[who][n].empty() || !sameClothes(g_outfits[who][n], g_outfits[who][m])) continue;
        g_outfits[who][n] = kv::act::another(n);
        changed = true;
        util::log("clothes: outfit %d was the same as %d: now one of %d other pieces", n + 1, m + 1, int(g_outfits[who][n].size()));
        break;
    }
    if (changed) saveOutfits();
}
// Every bought gun lies in the trunk of every car, but for those the player hid at a gun shop. Where the game keeps that is not known yet,
// so KEVLAR has a list of its own, the same for both characters: KEVLAR\\coffre-caches.txt, a code in each line.
std::set<uint32_t> g_hidden;
void loadHidden() {
    std::ifstream f(fs::path(g_dir) / L"coffre-caches.txt");
    for (std::string c; f >> c;) if (const uint32_t code = uint32_t(strtoul(c.c_str(), nullptr, 16))) g_hidden.insert(code);
}
void hide(uint32_t code, bool on) {
    if (!code || (on ? !g_hidden.insert(code).second : !g_hidden.erase(code))) return;
    std::string s;
    for (const uint32_t c : g_hidden) { char b[12]; snprintf(b, sizeof b, "%08X\n", unsigned(c)); s += b; }
    save(L"coffre-caches.txt", s);
}
// Arms lockers. The game does not say where they are, so the player shows each one once: KEVLAR\\casiers.txt, "X Y Z" in each line.
struct Spot { float x, y, z; };
std::vector<Spot> g_lockers;
bool standsAt(Spot* at) {
    const Vector3 p = vh::invoke<Vector3>(0x6C660BB25792A0F9ull, vh::invoke<Ped>(0x6471F11FF69D8A77ull), TRUE);
    *at = {p.x, p.y, p.z};
    return p.x != 0 || p.y != 0;
}
bool atLocker() {
    Spot p;
    if (g_lockers.empty() || !standsAt(&p)) return false;
    return std::any_of(g_lockers.begin(), g_lockers.end(), [&](const Spot& l) { const float x = p.x - l.x, y = p.y - l.y, z = p.z - l.z; return x * x + y * y < 2.2f * 2.2f && z * z < 2.25f; });
}
void loadLockers() {
    std::ifstream f(fs::path(g_dir) / L"casiers.txt");
    for (Spot l; f >> l.x >> l.y >> l.z;) g_lockers.push_back(l);
}
void markLocker() {
    Spot p;
    if (!standsAt(&p) || atLocker()) return;
    g_lockers.push_back(p);
    std::string s;
    for (const Spot& l : g_lockers) { char b[64]; snprintf(b, sizeof b, "%.2f %.2f %.2f\n", double(l.x), double(l.y), double(l.z)); s += b; }
    save(L"casiers.txt", s);
    util::log("locker: marked at %.2f %.2f %.2f", double(p.x), double(p.y), double(p.z));
}
bool atStore() { return kv::atOpenTrunk() || atLocker(); }
// A drink that was thrown away and picked up again is empty, though the game calls it the same (seen in game). One that was bought meanwhile
// costs money.
struct { uint32_t code = 0, was = 0, empty = 0; ULONGLONG at = 0, ours = 0; long long cash = 0; } g_thrown;
void watchDrink(uint32_t held, long long cash, bool working) {
    const ULONGLONG t = GetTickCount64();
    if (working) { g_thrown.ours = t; g_thrown.code = 0; }
    const bool ours = t - g_thrown.ours < 2500;
    if (held != g_thrown.was) {
        if (held != g_thrown.empty) g_thrown.empty = 0;
        if (!ours && g_thrown.was && !held && kv::act::drink(g_thrown.was)) { g_thrown.code = g_thrown.was; g_thrown.at = t; g_thrown.cash = cash; }
        else if (!ours && held && held == g_thrown.code && t - g_thrown.at < 120000 && cash == g_thrown.cash) { g_thrown.empty = held; util::log("food: %08X was thrown away before, so it is empty", held); }
        g_thrown.was = held;
    }
    if (const bool gone = kv::act::nothingLeft(); gone && held && !working) g_thrown.empty = held;  // drunk up: it cannot be kept and be full again
}
// Food and drinks kept for later. The game has no place for them in the pockets, so KEVLAR counts them: KEVLAR\\nourriture.txt,
// "0 CODE COUNT" for Jason's. Nothing of it goes into the game's saves.
std::map<uint32_t, int> g_food[2];
std::map<uint32_t, int> g_open[2];  // of a pack of six that was opened: how many beers are left in it. In the file as "10 CODE LEFT" and "11 CODE LEFT"
constexpr int kPack = 6;
std::string nameOf(uint32_t code);
uint32_t beerIn(uint32_t code) {  // by the game's own name, or the one of the lists
    const kv::Info* i = kv::info(code);  // these have the brand first: "Patriot 6-Pack"; in French it is "Pack de 6 de ..."
    const uint32_t b = i ? kv::photo::beerOf(i->name) : 0;
    return b ? b : kv::photo::beerOf(nameOf(code));
}
constexpr int kFoodMost = 10;  // of a kind
void loadFood() {
    std::ifstream f(fs::path(g_dir) / L"nourriture.txt");
    int w, n;
    std::string c;
    while (f >> w >> c >> n) if (w == 10 || w == 11) { if (n > 0 && n < kPack) g_open[w - 10][uint32_t(strtoul(c.c_str(), nullptr, 16))] = n; } else if (w >= 0 && w < 2 && n > 0) if (const uint32_t code = uint32_t(strtoul(c.c_str(), nullptr, 16))) g_food[w][code] = std::min(n, kFoodMost);
}
void saveFood() {
    std::string s;
    for (int w = 0; w < 2; ++w) for (const auto& [code, n] : g_food[w]) { char b[32]; snprintf(b, sizeof b, "%d %08X %d\n", w, unsigned(code), n); s += b; }
    for (int w = 0; w < 2; ++w) for (const auto& [code, n] : g_open[w]) if (g_food[w].count(code)) { char b[32]; snprintf(b, sizeof b, "%d %08X %d\n", w + 10, unsigned(code), n); s += b; }
    save(L"nourriture.txt", s);
}
std::string keepFood(int who, uint32_t code) {
    if (who < 0 || who > 1) return "Pas possible maintenant.";
    if (code == g_thrown.empty) return kv::act::drink(code) ? "Cette boisson est vide." : "Il n'en reste rien.";
    if (g_food[who][code] >= kFoodMost) return "Vous en avez déjà " + std::to_string(kFoodMost) + ".";
    if (const std::string s = kv::act::letGo(); !s.empty()) { if (!g_food[who][code]) g_food[who].erase(code); return s; }
    ++g_food[who][code];
    saveFood();
    return "";
}
std::string eatFood(int who, uint32_t code) {
    if (who < 0 || who > 1 || !g_food[who].count(code)) return "Il n'en reste plus.";
    if (const uint32_t beer = beerIn(code)) {  // nobody eats a pack of six: one beer comes out, ready to be drunk or kept
        if (const std::string s = kv::act::eat(beer); !s.empty()) return s;
        const auto it = g_open[who].find(code);
        const int left = (it == g_open[who].end() ? kPack : it->second) - 1;
        if (left > 0) g_open[who][code] = left;
        else { g_open[who].erase(code); if (--g_food[who][code] < 1) g_food[who].erase(code); }
        saveFood();
        util::log("food: a beer %08X out of the pack %08X, %d left in it", beer, code, left);
        return "";
    }
    const std::string s = kv::act::eat(code);
    if (!s.empty()) return s;
    if (--g_food[who][code] < 1) g_food[who].erase(code);
    saveFood();
    return "";
}
// What the other hand still carries once the first thing is gone: the game only lets it be dropped then. It is taken as if out of the
// pockets, and the game's own EAT or DRINK is there again. Should that fail, it lies in the pockets and nothing is lost.
std::string nextHand(int who) {
    // A cup that is being drunk counts as carried too: then there is nothing to do (it went round and round, seen in game).
    const uint32_t f = kv::act::usingThing() ? 0 : kv::bags::carriedFood();
    if (!f || who < 0 || who > 1 || (g_food[who].count(f) && g_food[who][f] >= kFoodMost) || !kv::bags::putFoodAway()) return "";
    const std::string s = kv::act::eat(f);
    util::log("food: %08X from the other hand: %s", f, s.empty() ? "in use" : s.c_str());
    if (s.empty()) return "";
    ++g_food[who][f];
    saveFood();
    return "L'autre produit est dans les poches.";
}
// The hands must be free for the trunk: a drink goes into the pockets first.
std::string freeHands(int who) {
    for (int i = 0; i < 2; ++i) {  // a menu: one in each hand
        const uint32_t f = kv::act::heldFood();
        const bool room = f && f != g_thrown.empty && who >= 0 && who < 2 && (!g_food[who].count(f) || g_food[who][f] < kFoodMost);
        if (const std::string s = room ? keepFood(who, f) : kv::act::letGo(); !s.empty()) return s;
    }
    return "";
}
std::string nameOf(uint32_t code) { return dp::db::of(code).name; }
// F8 begins a series, F8 again ends it: every two seconds the game's picture goes into KEVLAR\photos, for the guns as the gun shop shows
// them. ViceHook takes each with the next frame. A new series takes the place of the one before.
void photograph() {
    static bool on = false;
    static int asked = 0, count = 0, failed = 0;
    static ULONGLONG next = 0;
    static const HMODULE vice = GetModuleHandleW(L"ViceHook.dll");
    static const auto take = vice ? reinterpret_cast<int (*)(const char*, BOOL)>(GetProcAddress(vice, "captureScreen")) : nullptr;
    static const auto state = vice ? reinterpret_cast<int (*)(int)>(GetProcAddress(vice, "captureScreenState")) : nullptr;
    const fs::path to = fs::path(g_dir) / L"photos";
    const ULONGLONG t = GetTickCount64();
    const auto stop = [&](const std::string& words) { on = false; util::log("photos: %d taken, %d failed", count, failed); showNotification(("KEVLAR : " + words).c_str()); };
    if (asked) {
        const int is = state(asked);
        if (is) { asked = 0; ++(is > 0 ? count : failed); if (is > 0 && count == 1) showNotification("KEVLAR : la première photo est prise, faites défiler les armes"); }
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (input::photoPresses() > 0 && pid == GetCurrentProcessId()) {
        const std::string key = words(g_actions[Photo].key);
        if (!take || !state) showNotification("KEVLAR : les photos ne sont pas possibles ici");
        else if (on) stop(std::to_string(count) + " photos prises. C'est fini.");
        else {
            std::error_code e;
            fs::create_directories(to, e);
            for (const auto& f : fs::directory_iterator(to, e)) if (std::error_code no; f.path().extension() == L".png" && fs::file_time_type::clock::now() - f.last_write_time(no) > std::chrono::hours(1)) {  // the series of this hour stay together
                std::error_code ignored; fs::remove(f.path(), ignored); }
            on = true;
            count = failed = 0;
            next = t;
            showNotification(("KEVLAR : photos en marche, une toutes les 2 secondes. " + key + " pour arrêter.").c_str());
        }
    }
    if (!on || asked || t < next || pid != GetCurrentProcessId()) return;
    if (failed >= 3) return stop("les photos n'ont pas pu être prises");
    if (count >= 120) return stop("120 photos prises, c'est le maximum.");
    next = t + 2000;
    SYSTEMTIME now;
    GetLocalTime(&now);
    wchar_t name[40];
    swprintf(name, 40, L"%02d-%02d-%02d-%03d.png", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
    const auto path = (to / name).u8string();
    asked = take(reinterpret_cast<const char*>(path.c_str()), FALSE);
    if (asked <= 0) { asked = 0; ++failed; }
}
constexpr unsigned kHold = 200;  // milliseconds
const kv::Thing* find(const kv::Bag& bag, uint32_t code) {
    for (const auto& t : bag.people[bag.who].things) if (t.code == code && t.where != kv::Where::Worn && t.where != kv::Where::Wardrobe) return &t;
    return nullptr;
}

void script() {
    while (!kv::playing()) WAIT(1000);
    std::string why;
    if (!kv::ready(&why) || !dp::db::ready(&why)) {
        util::log("off: %s", why.c_str());
        for (;;) WAIT(60000);
    }
    useLanguage();
    useKeys();
    const std::string names = g_wheel.empty() ? "" : " " + wheelWords();
    input::start(g_wheel);
    loadOutfits();
    loadHidden();
    loadLockers();
    loadFood();
    util::log("ready, the wheel's keys:%s; the camera %s while it is open", names.empty() ? " none" : names.c_str(), input::cameraHeld() ? "stays still" : "may still turn");

    kv::Bag bag, now;
    bool have = false, told = false, open = false, closed = false, explored = false;
    ULONGLONG whole = GetTickCount64() + 3000, quick = 0;
    const auto reread = [&](bool clothes) {
        LARGE_INTEGER a, b, f;
        QueryPerformanceFrequency(&f);
        QueryPerformanceCounter(&a);
        const bool ok = kv::read(&now, clothes || !have ? nullptr : &bag);
        QueryPerformanceCounter(&b);
        const double ms = double(b.QuadPart - a.QuadPart) * 1000 / double(f.QuadPart);
        const ULONGLONG t = GetTickCount64();
        quick = t + 1000;
        if (clothes) whole = t + (ms > 4 ? 60000 : 15000);
        if (!ok) { have = false; return; }
        for (int w = 0; w < 2; ++w) for (auto& t : now.people[w].things)
            if (t.where == kv::Where::Other && t.slot == kv::kOwned && !g_hidden.count(t.code)) t.where = kv::Where::Stored;
        if (!now.trunk.open && atLocker()) now.trunk.open = now.locker = true;
        for (int w = 0; w < 2; ++w) {
            const uint32_t held = w == now.who ? kv::act::heldFood() : 0;
            std::vector<kv::Thing> food;
            if (held) { kv::Thing t; t.code = held; t.slot = kv::kFoodSlot; t.where = kv::Where::Hand; const auto it = g_food[w].find(held); t.count = 1 + (it == g_food[w].end() ? 0 : it->second); food.push_back(t); }
            for (const auto& [code, n] : g_food[w]) if (code != held && n > 0) { kv::Thing t; t.code = code; t.slot = kv::kFoodSlot; t.where = kv::Where::Pockets; t.count = n; if (beerIn(code)) { const auto o = g_open[w].find(code); t.ammo = o == g_open[w].end() ? kPack : o->second; } food.push_back(t); }
            auto& all = now.people[w].things;
            all.insert(all.begin(), food.begin(), food.end());
        }
        if (have && kv::same(now, bag)) { bag = now; return; }
        bag = now;
        have = true;
        const bool saved = save(L"game.js", kv::toScript(bag));
        if (told) return;
        told = true;
        util::log("read in %.1f ms: Jason %d things and %d bags, Lucia %d and %d; %s", ms, int(bag.people[0].things.size()), int(bag.people[0].sacks.size()), int(bag.people[1].things.size()),
                  int(bag.people[1].sacks.size()), saved ? "game.js written" : "game.js could NOT be written");
        showNotification(kv::lang::tr(names.empty() ? "KEVLAR est prêt. Touches : " + words(g_actions[Menu].key) : "KEVLAR est prêt : maintenez" + names + " pour l'inventaire, touches : " + words(g_actions[Menu].key)).c_str());
    };
    // Each thing is looked up again when its turn comes: the list on the screen may be older.
    const auto job = [&](std::function<std::string()> what) { g_jobs.push_back([what] { keepSaves(); return kv::act::canNow() ? what() : std::string("Pas possible maintenant."); }); };
    const kv::screen::Host host{
        [&](uint32_t c) { job([c] { return kv::act::hand(c); }); },
        [&](uint32_t c, uint32_t instead) {
            const kv::Thing* gun = find(bag, c);
            const kv::Thing* out = instead ? find(bag, instead) : nullptr;
            if (!gun) return;
            if (!out) {  // two long ones and two short ones at most: then the one that is not in the hand makes room
                const auto isLong = [](const kv::Thing& t) { const auto* i = kv::info(t.code); return i && !strcmp(i->kind, "long_gun"); };
                int n = 0;
                for (const auto& t : bag.people[bag.who].things) {
                    const auto* i = kv::info(t.code);
                    if (!i || (strcmp(i->kind, "long_gun") && strcmp(i->kind, "handgun")) || isLong(t) != isLong(*gun) || (t.where != kv::Where::Hand && t.where != kv::Where::Carried)) continue;
                    ++n;
                    if (t.where == kv::Where::Carried) out = &t;
                }
                if (n < 2) out = nullptr;
            }
            const kv::Thing a = *gun, b = out ? *out : kv::Thing{};
            job([a, b, who = bag.who] {
                if (!atStore()) return std::string("Le coffre est fermé.");
                std::string s = freeHands(who);
                if (s.empty()) s = kv::act::take(a, b.code ? &b : nullptr);
                if (s.empty()) hide(b.code, false);
                return s;
            });
        },
        [&](uint32_t c) { if (const kv::Thing* g = find(bag, c)) job([a = *g, who = bag.who] {
            if (!atStore()) return std::string("Le coffre est fermé.");
            std::string s = freeHands(who);
            if (s.empty()) s = kv::act::store(a);
            if (s.empty()) hide(a.code, false);
            return s;
        }); },
        [&](uint32_t c) { if (const kv::Thing* g = find(bag, c)) job([a = *g, who = bag.who] {
            if (a.slot != kv::kFoodSlot) return kv::act::use(a);
            return kv::act::heldFood() == a.code ? keepFood(who, a.code) : eatFood(who, a.code);
        }); },
        [&] { markLocker(); whole = quick = 0; },
        [&](uint32_t c, bool on) { hide(c, on); whole = quick = 0; },
        [&](uint32_t c) { job([c] { return kv::act::wear(c); }); },
        [&](int n, bool keep) {
            const int who = bag.who;
            if (who < 0 || n < 0 || n > 3) return;
            if (keep) job([who, n] {
                auto now = kv::act::dressed();
                if (now.empty()) return std::string("Rien à garder.");
                for (int m = 0; m < 4; ++m) if (m != n && sameClothes(now, g_outfits[who][m])) return "C'est déjà la tenue " + std::to_string(m + 1) + " : changez d'abord de vêtements.";
                g_outfits[who][n] = std::move(now);
                return saveOutfits() ? "Tenue " + std::to_string(n + 1) + " gardée." : std::string("La tenue n'a pas pu être gardée.");
            });
            else job([o = g_outfits[who][n], n] {
                if (sameClothes(o, kv::act::dressed())) return "Vous portez déjà la tenue " + std::to_string(n + 1) + ".";
                const std::string s = kv::act::outfit(o);
                return s;
            });
        },
        [&](int n) -> const std::vector<uint32_t>& { return g_outfits[bag.who == 1][n & 3]; },
        [&](const uint64_t id[2]) { job([a = id[0], b = id[1]] { const uint64_t i[2] = {a, b}; return kv::atOpenTrunk() ? kv::bags::take(i) : std::string("Le coffre est fermé."); }); },
        [&](const uint64_t id[2]) { job([a = id[0], b = id[1]] { const uint64_t i[2] = {a, b}; return kv::atOpenTrunk() ? kv::bags::store(i) : std::string("Le coffre est fermé."); }); },
        busy,
        [&](uint32_t c) { if (const kv::Thing* g = find(bag, c)) job([a = *g, who = bag.who] {
            std::string s = freeHands(who);
            if (s.empty()) s = kv::act::drop(a);
            return s.empty() ? nameOf(a.code) + " : par terre." : s;
        }); }};
    bool stays = false;  // opened with the key of the bags: until it is pressed again
    bool menu = false;   // the one with the keys
    int waiting = -1;
    std::string told2, game;
    for (;; WAIT(0)) {
        photograph();
        if (static ULONGLONG next = 0; GetTickCount64() >= next) { next = GetTickCount64() + 250; if (kv::playing()) kv::act::watchHand(); }
        if (have && bag.trunk.open != explored) {  // once at each trunk: what lies there, for what KEVLAR does not know yet
            explored = bag.trunk.open;
            if (explored) { save(L"coffre.txt", kv::explore(nameOf)); if (bag.who == 0 || bag.who == 1) partOutfits(bag.who); }
        }
        const bool can = kv::playing() && kv::act::canNow();
        input::ready(can && have);
        const input::Key key = input::wheel();
        static ULONGLONG looked = 0;
        static bool behind = false;
        if (const ULONGLONG t = GetTickCount64(); t >= looked) { looked = t + 150; behind = can && have && kv::behindOpenTrunk(); }
        input::secondReady(behind);
        input::menuReady(kv::playing() && !open);
        const bool asked = input::menuPresses() > 0;
        const bool second = input::secondPresses() > 0;
        static ULONGLONG fed = 0;
        static uint32_t inHand = 0;
        if (const ULONGLONG t = GetTickCount64(); t >= fed) { fed = t + 200; inHand = can && have ? kv::act::heldFood() : 0; if (can && have) watchDrink(inHand, kv::cash(), busy()); }
        {   // only the carried one is left: soon after something was put away, else when the game has had time to do it by itself
            static ULONGLONG alone = 0, kept = 0;
            static bool done = false;  // once, until the hands are empty
            if (can && have && !inHand && !busy()) done = false;
            const ULONGLONG t = GetTickCount64();
            if (busy()) kept = t;
            if (!can || !have || open || busy() || done || !inHand || inHand == g_thrown.empty || kv::act::usingThing() || inHand != kv::bags::carriedFood()) alone = 0;
            else if (!alone) alone = t;
            else if (t - alone > (t - alone + 1500 > t - kept ? 900u : 4000u)) { alone = 0; done = true; job([who = bag.who] { return nextHand(who); }); }
        }
        const bool keeps = g_actions[Keep].key && !menu && inHand && inHand != g_thrown.empty && !open && !busy();
        input::keepReady(keeps);
        if (input::keepPresses() > 0 && keeps) {
            job([f = inHand, who = bag.who] {
                if (kv::act::heldFood() != f) return std::string("Plus rien en main.");
                const std::string s = keepFood(who, f);
                const std::string n = nameOf(f);
                return s.empty() ? (n.empty() || n == "No name" ? std::string("Rangé") : n) + " : dans les poches." : s;
            });
            inHand = 0;
        } else if (keeps) kv::screen::prompt(words(g_actions[Keep].key), kv::bags::carriedFood() && kv::bags::carriedFood() != inHand);
        // The menu with the keys: over the game, which goes on. Its own key closes it too.
        if (menu) {
            const input::Now in = input::look();
            if (waiting >= 0) {
                if (in.escape || in.clicks > 0) waiting = -1;
                else if (in.key) { told2 = changeKey(waiting, in.key); if (told2.empty()) { waiting = -1; told2 = ""; } }
            } else if (asked || !kv::playing()) menu = false;
            kv::screen::KeyAsk ask;
            if (menu) {
                input::Now shown = in;
                if (waiting >= 0 || in.key == g_actions[Menu].key) shown.key = 0;
                ask = kv::screen::keys(keyLines(game), waiting, told2, shown);
            }
            using A = kv::screen::KeyAsk;
            if (ask.what != A::Nothing) told2.clear();
            if (ask.what == A::Change && ask.line == Shown) nextLanguage();
            else if (ask.what == A::Change) waiting = ask.line;
            if (ask.what == A::Clear && ask.line != Menu) { set(g_actions[ask.line].line, ask.line == Open ? "auto" : "non"); useKeys(); if (ask.line == Open) told2 = "L'inventaire suit la touche de la roue du jeu."; }
            if (ask.what == A::Usual) { for (const Action& a : g_actions) set(a.line, a.usual); useKeys(); told2 = "Les touches d'origine sont remises."; }
            if (ask.what == A::Close) menu = false;
            if (!menu) { input::open(false); waiting = -1; }
            input::wheel();
            input::secondPresses();
            continue;
        }
        if (asked && !open && kv::playing()) { menu = true; waiting = -1; told2.clear(); game = gameKeys(); kv::screen::keysOpened(); input::open(true); continue; }
        const ULONGLONG t = GetTickCount64();
        // While something is being done time runs as always: the game's own steps for it take their time in the game.
        kv::act::slow(open && can && !busy());
        if (!open && !g_said.empty()) { showNotification(kv::lang::tr("KEVLAR : " + g_said).c_str()); g_said.clear(); }
        if (!can) {
            if (open) input::open(open = false);
            stays = false;
            continue;
        }
        if (!open) {
            stays = false;
            if (second && have && behind) {
                reread(true);
                if (!have || !bag.trunk.open) continue;
                open = stays = true;
                kv::screen::opened(bag, true);
                input::open(true);
                continue;
            }
            // Short: the game gets its key, and takes out or puts away the gun as it always did. Held: the inventory.
            if (key.lets && key.heldFor < kHold) input::tap();
            else if (key.held && key.heldFor >= kHold && !closed && have) {
                reread(true);
                if (!have) continue;
                open = true;
                kv::screen::opened(bag);
                input::open(true);
            } else if (t >= whole) reread(true);
            if (!key.held) closed = false;
        } else if (second) {
            if (!behind || !bag.trunk.open) {}  // only at the trunk
            else if (kv::screen::bagsPage(!stays) && stays) input::open(open = false);
            else kv::screen::bagsPage(true);
        } else if (!key.held && !stays) input::open(open = false);  // let go: closed, as the wheel
        if (!open) continue;
        if (g_done && !busy()) { g_done = false; reread(true); }
        else if (t >= quick && !busy()) reread(false);
        if (!have) { input::open(open = false); continue; }
        if (!g_said.empty()) { kv::screen::say(g_said, true); g_said.clear(); }
        if (!kv::screen::frame(bag, input::look(), host)) { input::open(open = false); closed = true; }  // by Escape: not again before the key is let go
    }
}
}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID ending) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        wchar_t p[MAX_PATH] = {};
        GetModuleFileNameW(module, p, MAX_PATH);
        g_dir = p;
        g_dir = g_dir.substr(0, g_dir.find_last_of(L'\\')) + L"\\KEVLAR";
        CreateDirectoryW(g_dir.c_str(), nullptr);
        kv::photo::folder(fs::path(g_dir) / L"images");
        guard::start();
        icon::start(module);
        scriptRegister(module, script);
        scriptRegister(module, worker);
    } else if (reason == DLL_PROCESS_DETACH && !ending) {
        input::stop();
        icon::stop();
        scriptUnregister(module);
        guard::stop();
    }
    return TRUE;
}
