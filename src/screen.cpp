#include "screen.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>

#include "art.h"
#include "db.h"
#include "lang.h"
#include "photo.h"
#include "read.h"

namespace kv::screen {
namespace {
using lang::tr;  // what is drawn goes through here: the words of this file are French
float wide(const std::string& s, float size) { return art::width(tr(s), size); }
std::string fit(const std::string& s, float size, float most) { return art::fitted(tr(s), size, most); }
template <class... More> void put(const std::string& s, More... more) { art::text(tr(s), more...); }
// On a page of 1280 x 720. Dark glass with a touch of olive, thin lines, khaki labels; pink only for what is chosen.
constexpr uint32_t kTile = 0x1F2625F0, kOver = 0x333D3AF0, kEmpty = 0x141918E0, kLine = 0x6A746FB0, kFaint = 0x77827C38, kWhite = 0xE8EBE6FF, kSilver = 0xB4BBB4FF, kDim = 0x879089FF,
                   kBeige = 0xDAD1B6FF, kKhaki = 0x5A5138F0, kPink = 0xFF5F92FF, kPinkDeep = 0x3A1420F0;
constexpr float kCell = 42, kLeft = 27, kWear = 353, kWearW = 150, kMid = 519, kMidW = 240, kPanel = 775, kRight = 790, kCol = 228, kStep = 237, kEnd = kRight + kStep + kCol;
constexpr int kAcross = 4, kDown = 6;  // the pockets
constexpr float kPockW = kMidW / kAcross, kPockH = 54, kPockY = 126, kBagsY = 510;
constexpr uint32_t kUnarmed = 0x5595784Fu;  // the game's own name for bare hands, with a picture of its own
constexpr uint32_t kZombix = 0x2D06662Eu, kAdrenaline = 0x11B52F05u, kTrousers = 0x7B3AF719u, kAmmoPack = 0xBFD0C5C4u, kTorch = 0xEBA4BBDEu, kCigarettes = 0x3C9C3511u;
constexpr uint32_t kHats = 0xA037E99Fu, kGlasses = 0x671DF70Du, kMasks = 0x31EF8D0Cu, kArmours = 0x9FD13851u;
constexpr uint32_t kEmptied = 1;  // a place the player emptied: nothing goes in there by itself

// The places of clothes on the body, in the order they are shown. Two places of the game can be one layer: a shirt and a
// T-shirt are not worn together.
struct Layer { uint32_t slot, other; const char* title; };
constexpr Layer kLayers[] = {
    {0x9FD13851u, 0, "Gilet pare-balles"}, {0xA037E99Fu, 0, "Tête"}, {0x671DF70Du, 0, "Lunettes"}, {0x31EF8D0Cu, 0, "Visage"}, {0xA94CDCC3u, 0, "Collier"},
    {0x106D71BAu, 0x022BD537u, "Veste, sweat"}, {0x025DD593u, 0xF3C4B861u, "Haut"}, {0xF3D6B88Du, 0, "Gilet"},
    {kTrousers, 0, "Bas"}, {0x85FC2386u, 0, "Chaussures"}, {0x74B680FBu, 0, "Chaussettes"}, {0x01ADD2EEu, 0, "Montre"},
    {0x259C49AFu, 0, "Bague"}, {0x0C065C44u, 0, "Bracelet"}, {0x3EDC3C10u, 0, "Sous-vêtement haut"}, {0x75EB6957u, 0, "Sous-vêtement bas"}, {0x69705384u, 0, "Leggings"}};
bool in(const Layer& l, const Thing& t) { return t.slot == l.slot || (l.other && t.slot == l.other); }
bool clothing(const Thing& t) { return t.where == Where::Worn || t.where == Where::Wardrobe; }

enum class What { Nothing, Bare, Gun, Hand, Use, Left, Cloth, Outfit, Worn, Mine, Sack, Extra, Layer, Piece, Back, Clothes, Trunk, Bags, Filter, Area, Hidden, Locker, Throw };
// The places of the left side.
enum Place { None, Long1, Long2, Short1, Short2, Melee, Thrown, Light, Smoke, Heal, Boost, Hat, Eyes, Mask, Helmet, Vest, Outfit, Places };
struct Hot { float x, y, w, h; What what; uint32_t code; Place place, goes; uint64_t id[2]; };  // place: where it lies; goes: where it may go
enum class Page { Trunk, Bags, Clothes };
std::string g_bagKey = "F";
struct State {
    std::vector<Hot> hot;
    Page page = Page::Trunk;
    bool wasTrunk = false, dragging = false, hidden = false;
    int filter = 0, layer = -1, guns = 0, sacks = 0, big = 0, pieces = 0, gear = 0, pocket = 0;  // the rows the lists are at
    uint32_t toDrop = 0;  // the gun whose button JETER is shown
    Hot press{};
    float px = 0, py = 0;
    std::string words;
    int wordsFor = 0;
    bool bad = false;
} S;
uint32_t g_chosen[2][Places] = {};  // what was put where; for as long as the game runs
uint32_t g_vest[2] = {};             // the armour worn last: taken off, this one is in the pockets, the others lie in the trunk
input::Now M;

// The game's own name in the player's language; else the one of KEVLAR's list.
const std::string& nameOf(uint32_t code) {
    static std::map<uint32_t, std::string> known;
    if (const auto it = known.find(code); it != known.end()) return it->second;
    std::string n = dp::db::of(code).name;
    if (n.empty() || n == "No name") {
        char b[24];
        snprintf(b, sizeof b, "Objet %08X", unsigned(code));
        const Info* i = info(code);
        n = i ? i->name : b;
    }
    return known[code] = n;
}
const Hot* at(float x, float y) {
    for (auto h = S.hot.rbegin(); h != S.hot.rend(); ++h) if (x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h) return &*h;
    return nullptr;
}
bool hot(float x, float y, float w, float h, What what, uint32_t code = 0, Place place = None, Place goes = None, const uint64_t* id = nullptr) {
    S.hot.push_back({x, y, w, h, what, code, place, goes, {id ? id[0] : 0, id ? id[1] : 0}});
    return M.x >= x && M.x < x + w && M.y >= y && M.y < y + h;
}
bool is(const Thing& t, const char* kind) { const Info* i = info(t.code); return i && strcmp(i->kind, kind) == 0; }
bool held(uint32_t code, const std::vector<Thing>& all) { return std::any_of(all.begin(), all.end(), [&](const Thing& t) { return t.code == code && t.where == Where::Hand; }); }
bool food(uint32_t code, const std::vector<Thing>& all) { return std::any_of(all.begin(), all.end(), [&](const Thing& t) { return t.code == code && (t.slot == kFoodSlot || is(t, "consumable")); }); }
// The place a thing belongs to. Of the two for guns the first stands for both.
Place goesTo(const Thing& t) {
    if (clothing(t)) {
        if (t.slot == kHats) return helmet(t.code) ? Helmet : Hat;
        return t.slot == kGlasses ? Eyes : t.slot == kMasks ? Mask : t.slot == kArmours ? Vest : None;
    }
    if (is(t, "long_gun")) return Long1;
    if (is(t, "handgun")) return Short1;
    if (is(t, "melee")) return Melee;
    if (is(t, "throwable")) return Thrown;
    if (smoked(t.code)) return Smoke;
    if (is(t, "tool")) return Light;
    return t.code == kZombix ? Heal : t.code == kAdrenaline ? Boost : None;
}
// Tools that are taken in the hand. The others (lures, lock picks, key cloner, scanner) the game uses by itself: they are not shown.
bool handy(uint32_t code) { for (const uint32_t c : {kTorch, 0xCCCA787Du, 0xA120AF7Bu, 0x9B1C613Cu, 0xA6023444u, 0xD17E2826u, 0xA2FB1CAEu}) if (c == code) return true; return false; }
bool fits(const Hot& h, Place p) {
    if (!p || !h.goes || h.what == What::Left) return false;
    return p == h.goes || (p == Long2 && h.goes == Long1) || (p == Short2 && h.goes == Short1);
}
// What a shop hands over has a code of its own and no picture (the crisps, seen in game): then that of the same thing in the lists.
uint32_t twin(uint32_t code) {
    static std::map<uint32_t, uint32_t> known;
    if (const auto it = known.find(code); it != known.end()) return it->second;
    const std::string name = dp::db::of(code).name;
    uint32_t same = 0;
    if (!name.empty() && name != "No name") for (const uint32_t c : foods()) if (c != code && dp::db::of(c).name == name && pictureOf(c)) { same = c; break; }
    return known[code] = same;
}
bool picture(const Thing& t, float x, float y, float w, float h) {  // false: there is none
    if (t.slot != kMasks && photo::draw(t.code, clothing(t) || t.slot == kFoodSlot ? t.slot : 0, x, y, w, h)) return true;
    uint64_t p = pictureOf(t.code);
    if (!p && t.slot == kFoodSlot) if (const uint32_t other = twin(t.code)) p = pictureOf(other);
    if (!p || !art::has(p)) return false;
    art::icon(p, x, y, w, h);
    return true;
}
// The game shows 400 pictures a frame at most, and a filled box is one of them. So lines are ViceHook's, which have no such end.
void lines(float x, float y, float w, float h, uint32_t c, float t = 1) {
    art::sheet(x, y, w, t, c);
    art::sheet(x, y + h - t, w, t, c);
    art::sheet(x, y + t, t, h - 2 * t, c);
    art::sheet(x + w - t, y + t, t, h - 2 * t, c);
}
void corners(float x, float y, float w, float h, uint32_t c) {  // [ ]
    for (const float cx : {x, x + w - 2}) art::sheet(cx, y, 2, h, c);
    for (const float cx : {x, x + w - 9}) for (const float cy : {y, y + h - 2}) art::sheet(cx, cy, 9, 2, c);
}
void dashed(float x, float y, float w, float h) {
    for (float i = 0; i < w; i += 10) for (const float cy : {y, y + h - 1}) art::sheet(x + i, cy, std::min(6.0f, w - i), 1, kLine);
    for (float i = 0; i < h; i += 10) for (const float cx : {x, x + w - 1}) art::sheet(cx, y + i, 1, std::min(6.0f, h - i), kLine);
}
// A light ground for each sort, so that the eye finds it: long guns, hand guns, clothes, gear, what heals.
struct Ground { uint32_t full, over, empty; };
constexpr Ground kPlain{kTile, kOver, kEmpty}, kLongs{0x7D8C2E3Cu, 0x92A43678u, 0x7D8C2E1Cu}, kShorts{0x1F8CA63Cu, 0x28A6C478u, 0x1F8CA61Cu}, kWears{0x7A52BE3Cu, 0x9066DA78u, 0x7A52BE1Cu}, kGears{0xB06F243Cu, 0xCC842E78u, 0xB06F241Cu},
                 kCares{0xBE34343Cu, 0xDA424278u, 0xBE34341Cu};  // a veil: the glass shows through
const Ground& groundOf(const Thing& t) {
    if (t.slot == kFoodSlot) return kGears;
    if (clothing(t)) return kWears;
    if (is(t, "long_gun")) return kLongs;
    if (is(t, "handgun")) return kShorts;
    return is(t, "medical") && !smoked(t.code) && t.code != kAmmoPack ? kCares : kGears;
}
const Ground& groundOf(Place p) { return p == Long1 || p == Long2 ? kLongs : p == Short1 || p == Short2 ? kShorts : p >= Hat ? kWears : p == Heal || p == Boost ? kCares : kGears; }
void tile(float x, float y, float w, float h, bool full, bool over, bool chosen, const Ground& ground = kPlain) {
    art::box(x, y, w, h, over ? ground.over : full ? ground.full : ground.empty);
    for (float i = kCell; i < w - 6; i += kCell) art::sheet(x + i, y + 1, 1, h - 2, kFaint);
    for (float i = kCell; i < h - 6; i += kCell) art::sheet(x + 1, y + i, w - 2, 1, kFaint);
    lines(x, y, w, h, over || chosen ? kPink : kLine, chosen ? 2.0f : 1.0f);
}
// Words over a picture: on a dark strip, so that they can be read whatever lies under them.
void caption(const std::string& words, float x, float y, float size, uint32_t colour) {
    art::sheet(x - 4, y - 9, wide(words, size) + 8, 18, 0x0A0E0DA8u);
    put(words, x, y, size, colour);
}
void heading(const char* words, float x, float w) {
    put(words, x, 78, 15, kWhite);
    art::sheet(x, 90, w, 1, kLine);
}
void rounds(int ammo, float x, float y) {  // a few small cartridges: more of them, more rounds
    for (int i = 0, n = std::clamp((ammo + 39) / 40, 0, 5); i < n; ++i) { art::sheet(x + float(i) * 4, y, 2, 8, kSilver); art::sheet(x + float(i) * 4, y + 6, 2, 2, kDim); }
}
void label(const std::string& words, float x, float y) {
    art::sheet(x, y, wide(words, 11) + 12, 18, kKhaki);
    put(words, x + 6, y + 9, 11, kBeige);
}
// What is on a gun, as the gun shop shows it: a small round sign for each kind, from the right to the left.
void parts(const Thing& t, float right, float y, float left) {
    for (const char kind : {'c', 'f', 'l', 'm', 'o'}) {
        if (std::none_of(t.parts.begin(), t.parts.end(), [&](const Part& p) { return p.kind == kind; })) continue;
        const char sign[] = {'p', 'a', 'r', 't', '-', kind, 0};
        const float w = 20;
        if (right - w < left) return;
        right -= w;
        if (photo::show(sign, right, y, 18, 18)) continue;
        art::sheet(right, y, 18, 18, 0x0A0E0DA8u);
        put(std::string(partKind(kind), 1), right + 9, y + 9, 11, kBeige, 1);
    }
}
void slot(const char* title, const Thing* t, float x, float y, float w, float h, What what, Place place) {
    const bool takes = S.dragging && ((fits(S.press, place) && S.press.place != place) || (S.press.what == What::Bare && t && t->where == Where::Hand));
    const bool over = hot(x, y, w, h, what, t ? t->code : 0, place, t ? goesTo(*t) : None) && (t || S.dragging);
    tile(x, y, w, h, t, over, (t && t->where == Where::Hand) || takes, groundOf(place));
    const float in = place <= Short2 ? w * .07f : t && t->code == kTorch ? w * .17f : 6;  // a gun leaves some room around it, the torch more
    if (t && (!S.dragging || S.press.code != t->code)) picture(*t, x + in, y + 9 + in * .35f, w - 2 * in, h - 15 - in * .7f);
    if (t) caption(fit(nameOf(t->code), 12, w - 14), x + 6, y + 11, 12, kWhite);
    else put(fit(title, 12, w - 14), x + 6, y + 11, 12, kDim);
    if (!t) return;
    if (!t->parts.empty()) parts(*t, x + w - (t->ammo >= 0 ? wide(std::to_string(t->ammo), 13) + 12 : 4), y + h - 21, x + 30);
    if (S.toDrop == t->code && !S.dragging) {  // the right click asked for it
        const float bw = 86, bx = x + (w - bw) / 2, by = y + h / 2 - 13;
        const bool on = hot(bx, by, bw, 30, What::Throw, t->code);
        art::box(bx, by, bw, 30, on ? kPinkDeep : 0x0E1211FFu);
        lines(bx, by, bw, 30, kPink, on ? 2.0f : 1.0f);
        put("JETER", bx + bw / 2, by + 15, 13, kWhite, 1);
    }
    if (t->ammo >= 0) { rounds(t->ammo, x + 6, y + h - 15); put(std::to_string(t->ammo), x + w - 6, y + h - 11, 13, kWhite, 2); }
    else if (t->count > 1) put("x" + std::to_string(t->count), x + w - 6, y + h - 11, 13, kWhite, 2);
}
// A piece that is worn: what the place is for above, what is there below.
void worn(const char* title, const Thing* t, const std::string& name, float y, What what, Place place) {
    const bool takes = S.dragging && S.press.place != place && (fits(S.press, place) || (place == Outfit && S.press.what == What::Outfit));
    const bool over = hot(kWear, y, kWearW, 92, what, t ? t->code : 0, place, place == Outfit ? None : place);
    tile(kWear, y, kWearW, 92, t, over, takes, kWears);
    if (t && (!S.dragging || S.press.place != place)) picture(*t, kWear + 10, y + 7, kWearW - 20, 78);
    if (t) caption(title, kWear + 6, y + 11, 12, kBeige);
    else put(title, kWear + 6, y + 11, 12, kDim);
    if (t) caption(fit(name, 11, kWearW - 12), kWear + 6, y + 81, 11, kWhite);
    else put(fit(name, 11, kWearW - 12), kWear + 6, y + 81, 11, kDim);
}
void button(const char* words, float x, float y, float w, float h, bool on, What what) {
    const bool over = hot(x, y, w, h, what);
    if (on) art::box(x, y, w, h, kPinkDeep);
    corners(x, y, w, h, on || over ? kPink : kLine);
    put(words, x + w / 2, y + h / 2, 13, on ? kPink : over ? kWhite : kSilver, 1);
}
// One bag: its picture, how full it is, and what is in it.
constexpr uint64_t kBagPicture = 0xC3A7C04FCEDDF9DBull;
uint64_t bagPicture(uint32_t code) { const uint64_t own = pictureOf(code); return own ? own : kBagPicture; }
void bagDrawn(uint32_t code, float x, float y, float w, float h) {
    if (photo::bag(x, y, w, h)) return;
    if (const uint64_t p = bagPicture(code); art::has(p)) art::icon(p, x, y, w, h);
}
void sack(const Sack* s, const char* title, float x, float y, float w, float h, What what) {
    if (!s) {
        if (S.dragging && S.press.what == (what == What::Mine ? What::Sack : What::Mine)) lines(x, y, w, h, kPink, 2);
        dashed(x, y, w, h);
        put(title, x + 8, y + 12, 12, kDim);
        return;
    }
    const float half = std::min(112.0f, w * .42f), rowH = 23;
    const size_t rows = size_t((h - 22) / rowH);
    const bool over = hot(x, y, w, h, what, s->code, None, None, s->id);
    art::box(x, y, w, h, over ? kOver : kTile);
    art::sheet(x, y, w, 21, 0x8B968F2Cu);
    lines(x, y, w, h, over ? kPink : kLine);
    art::sheet(x + half, y + 21, 1, h - 22, kLine);
    put(title, x + 6, y + 11, 12, kWhite);
    const bool away = S.dragging && S.press.what == what && S.press.id[0] == s->id[0] && S.press.id[1] == s->id[1];
    if (!away) bagDrawn(s->code, x + 4, y + 23, half - 8, h - (s->full >= 0 ? 43 : 27));
    if (s->full >= 0) label("plein à " + std::to_string(s->full) + " %", x + 1, y + h - 19);
    for (size_t i = 0; i < s->loot.size() && i < rows; ++i) {
        const float ry = y + 22 + float(i) * rowH;
        picture(s->loot[i], x + half + 5, ry + 2, 22, rowH - 4);
        art::sheet(x + half, ry + rowH, w - half, 1, kFaint);
        put(fit(nameOf(s->loot[i].code), 11, w - half - 32 - 26), x + half + 31, ry + rowH / 2, 11, kWhite);
        put(std::to_string(s->loot[i].count), x + w - 6, ry + rowH / 2, 12, kWhite, 2);
    }
    if (s->loot.empty()) put("Vide", x + half + 8, y + 36, 11, kDim);
    if (s->loot.size() > rows) put("et " + std::to_string(s->loot.size() - rows) + (s->loot.size() - rows > 1 ? " autres" : " autre"), x + w - 6, y + 11, 11, kSilver, 2);
}
void scrollbar(float x, float y, float h, int row, int rows, int shown) {
    if (rows <= shown) return;
    art::sheet(x, y, 3, h, kFaint);
    art::sheet(x, y + float(row) / float(rows) * h, 3, float(shown) / float(rows) * h, kSilver);
}
What kindOf(const Thing& t) {
    return clothing(t) ? What::Cloth : t.slot == kFoodSlot || is(t, "medical") || is(t, "consumable") || smoked(t.code) ? What::Use : What::Hand;
}
// One thing in one cell; its name shows under the pointer.
void cell(const Thing& t, float x, float y, float w, float h, What what) {
    const bool over = hot(x, y, w, h, what, t.code, None, goesTo(t));
    art::box(x, y, w, h, over ? groundOf(t).over : groundOf(t).full);
    lines(x, y, w, h, over || t.where == Where::Hand ? kPink : kLine);
    if (!S.dragging || S.press.code != t.code || S.press.place) {
        const float top = t.slot == kFoodSlot ? 13 : 3;  // its name stands above the picture, not on it
        const bool drawn = picture(t, x + 3, y + top, w - 6, h - top - 3);
        if (!drawn || t.slot == kFoodSlot) put(fit(nameOf(t.code), 9, w - 6), x + 3, drawn ? y + 7 : y + h / 2, 9, kWhite);  // no cell looks empty
    }
    if (t.count > 1) put(std::to_string(t.count), x + w - 4, y + h - 9, 12, kWhite, 2);
    if (t.slot == kFoodSlot && t.ammo > 0 && t.ammo < 6) put(std::to_string(t.ammo) + "/6", x + 4, y + h - 9, 11, kBeige);  // an opened pack
}
void pockets(const std::vector<Thing>& all, const std::vector<int>& which) {
    constexpr struct { const char* title; float w; } kTabs[] = {{"Tout", 36}, {"Tête", 40}, {"Lunettes", 62}, {"Outils", 50}, {"Fumer", 52}};
    float tx = kMid;
    for (int i = 0; i < 5; ++i) {
        const bool over = hot(tx, 98, kTabs[i].w, 22, What::Filter, uint32_t(i)), on = S.filter == i;
        art::sheet(tx, 98, kTabs[i].w - 2, 22, on ? kPinkDeep : kEmpty);
        if (on) art::sheet(tx, 118, kTabs[i].w - 2, 2, kPink);
        put(kTabs[i].title, tx + (kTabs[i].w - 2) / 2, 109, 11, on || over ? kWhite : kSilver, 1);
        tx += kTabs[i].w;
    }
    std::vector<int> v;
    for (const int i : which) {
        const Place p = goesTo(all[size_t(i)]);
        if (S.filter == 0 || (S.filter == 1 && (p == Hat || p == Helmet || p == Mask)) || (S.filter == 2 && p == Eyes) || (S.filter == 3 && p == Light) || (S.filter == 4 && p == Smoke)) v.push_back(i);
    }
    const int rows = (int(v.size()) + kAcross - 1) / kAcross;
    S.pocket = std::clamp(S.pocket, 0, std::max(0, rows - kDown));
    hot(kMid - 6, kPockY - 4, kMidW + 12, kPockH * kDown + 8, What::Area);
    art::box(kMid, kPockY, kMidW, kPockH * kDown, kEmpty);
    for (int c = 1; c < kAcross; ++c) art::sheet(kMid + float(c) * kPockW, kPockY, 1, kPockH * kDown, kFaint);
    for (int r = 1; r < kDown; ++r) art::sheet(kMid, kPockY + float(r) * kPockH, kMidW, 1, kFaint);
    lines(kMid, kPockY, kMidW, kPockH * kDown, S.dragging && S.press.place >= Melee ? kPink : kLine);
    for (int i = 0; i < kAcross * kDown; ++i) {
        const size_t n = size_t(S.pocket * kAcross + i);
        if (n >= v.size()) break;
        const Thing& t = all[size_t(v[n])];
        cell(t, kMid + float(i % kAcross) * kPockW, kPockY + float(i / kAcross) * kPockH, kPockW, kPockH, kindOf(t));
    }
    if (v.empty()) put("Rien", kMid + 8, kPockY + 14, 12, kDim);
    scrollbar(kMid + kMidW + 4, kPockY, kPockH * kDown, S.pocket, rows, kDown);
}

// ---- The right side ------------------------------------------------------------------------------------------------
constexpr float kTop = 98;
void clothes(const std::vector<Thing>& all) {
    int n = 0;
    for (int l = 0; l < int(std::size(kLayers)); ++l) {
        const Thing* on = nullptr;
        int owned = 0;
        for (const Thing& t : all) if (clothing(t) && in(kLayers[l], t)) { ++owned; if (t.where == Where::Worn) on = &t; }
        if (!owned) continue;
        const float x = kRight + float(n % 3) * 158, y = kTop + float(n / 3) * 98;
        ++n;
        const bool over = hot(x, y, 149, 92, What::Layer, uint32_t(l));
        tile(x, y, 149, 92, on, over, false, kWears);
        if (on) picture(*on, x + 10, y + 5, 129, 72);
        put(kLayers[l].title, x + 6, y + 11, 12, on ? kBeige : kDim);
        put(fit(on ? nameOf(on->code) : "Rien", 11, 138), x + 6, y + 69, 11, on ? kWhite : kDim);
        put(std::to_string(owned) + (owned > 1 ? " possédés" : " possédé"), x + 6, y + 82, 10, kDim);
    }
}
void pieces(const std::vector<Thing>& all) {
    const Layer& l = kLayers[S.layer];
    std::vector<const Thing*> v;
    for (const Thing& t : all) if (clothing(t) && in(l, t)) v.push_back(&t);
    std::stable_partition(v.begin(), v.end(), [](const Thing* t) { return t->where == Where::Worn; });
    button("Retour", kRight, 65, 74, 22, false, What::Back);
    put(l.title, kRight + 88, 77, 15, kBeige);
    put("Clic : mettre ou enlever", kEnd, 78, 11, kSilver, 2);
    constexpr int kRows = 9;
    const int rows = int(v.size() + 1) / 2;
    S.pieces = std::clamp(S.pieces, 0, std::max(0, rows - kRows));
    for (int i = 0; i < kRows * 2; ++i) {
        const size_t n = size_t(S.pieces * 2 + i);
        if (n >= v.size()) break;
        const Thing& t = *v[n];
        const float x = kRight + float(i % 2) * kStep, y = kTop + float(i / 2) * 64;
        const bool on = t.where == Where::Worn, over = hot(x, y, kCol, 58, What::Piece, t.code);
        art::box(x, y, kCol, 58, over ? kWears.over : kWears.full);
        lines(x, y, kCol, 58, on || over ? kPink : kLine, on ? 2.0f : 1.0f);
        art::sheet(x + 60, y + 1, 1, 56, kFaint);
        picture(t, x + 4, y + 3, 60, 52);
        const std::string& more = dp::db::of(t.code).variant;
        put(fit(nameOf(t.code), 12, 152), x + 69, y + 20, 12, kWhite);
        put(fit(on ? "Porté. " + more : more, 11, 152), x + 69, y + 39, 11, on ? kPink : kSilver);
    }
    scrollbar(kEnd + 5, kTop, kRows * 64 - 6, S.pieces, rows, kRows);
}
constexpr float kGunsEnd = 372, kOutfitsAt = 394, kGearAt = 486, kSacksAt = 566;
// What an outfit looks like: its jacket, else its top, else whatever it has.
const Thing* front(const std::vector<Thing>& all, const std::vector<uint32_t>* codes) {
    const Thing* any = nullptr;
    for (const uint32_t slot : {0x106D71BAu, 0x022BD537u, 0xF3D6B88Du, 0x025DD593u, 0xF3C4B861u, kTrousers, 0u})
        for (const Thing& t : all) {
            if (!clothing(t) || !(codes ? std::find(codes->begin(), codes->end(), t.code) != codes->end() : t.where == Where::Worn && slot)) continue;
            if (t.slot == slot) return &t;
            if (!slot && !any) any = &t;
        }
    return any;
}
void small(const std::string& words, float x, float y, float w) {
    art::sheet(x, y, w, 18, 0x8B968F1Cu);
    put(words, x + 6, y + 9, 11, kSilver);
}
void trunk(const Trunk& in, const std::vector<Thing>& stock, const std::vector<Thing>& all, std::vector<int> left, int hiddenOnes, const std::vector<int>& gear, const Host& host) {
    constexpr int kGuns = 4;
    if (hiddenOnes) button((S.hidden ? std::string("Retour au coffre") : std::to_string(hiddenOnes) + (hiddenOnes == 1 ? " arme cachée" : " armes cachées")).c_str(), kEnd - 130, 65, 130, 22, S.hidden, What::Hidden);
    const int rows = int(left.size() + 1) / 2;
    S.guns = std::clamp(S.guns, 0, std::max(0, rows - kGuns));
    for (int i = 0; i < kGuns * 2; ++i) {
        const size_t n = size_t(S.guns * 2 + i);
        const Thing* t = n < left.size() ? &all[size_t(left[n])] : nullptr;
        const float x = kRight + float(i % 2) * kStep, y = kTop + float(i / 2) * 66;
        const bool over = t && hot(x, y, kCol, 62, What::Left, t->code, None, goesTo(*t));
        tile(x, y, kCol, 62, t, over, false, t ? groundOf(*t) : kPlain);
        if (!t) continue;
        if (!S.dragging || S.press.code != t->code) picture(*t, x + 34, y + 9, kCol - 68, 45);
        caption(fit(nameOf(t->code), 12, kCol - 12), x + 6, y + 11, 12, kWhite);
        if (!t->parts.empty()) parts(*t, x + kCol - (t->ammo >= 0 ? wide(std::to_string(t->ammo), 13) + 12 : 4), y + 41, x + 30);
        if (t->ammo >= 0) { rounds(t->ammo, x + 6, y + 47); put(std::to_string(t->ammo), x + kCol - 6, y + 51, 13, kWhite, 2); }
    }
    scrollbar(kEnd + 5, kTop, kGuns * 66 - 4, S.guns, rows, kGuns);
    if (left.empty()) put(S.hidden ? "Aucune arme cachée" : "Aucune arme dans le coffre", kRight + 8, kTop + 14, 12, kDim);
    if (S.dragging && S.press.what == What::Gun) lines(kRight - 5, kTop - 4, kStep + kCol + 10, kGuns * 66 + 4, kPink, 2);

    small("Tenues : clic pour la mettre, clic droit pour y garder ce que vous portez", kRight, kOutfitsAt - 22, kEnd - kRight);
    for (int n = 0; n < 4; ++n) {
        const std::vector<uint32_t>& o = host.outfitOf(n);
        const float x = kRight + float(n) * 118, y = kOutfitsAt;
        const bool over = hot(x, y, 111, 66, What::Outfit, uint32_t(n));
        tile(x, y, 111, 66, !o.empty(), over, S.dragging && S.press.what == What::Worn, kWears);
        if (const Thing* f = front(all, &o); f && !o.empty() && !(S.dragging && S.press.what == What::Outfit && S.press.code == uint32_t(n))) picture(*f, x + 8, y + 4, 95, 58);
        if (o.empty()) put("Tenue " + std::to_string(n + 1), x + 6, y + 11, 12, kDim);
        else caption("Tenue " + std::to_string(n + 1), x + 6, y + 11, 12, kBeige);
        if (o.empty()) put("Garder celle-ci", x + 55, y + 40, 11, over ? kWhite : kDim, 1);
    }

    constexpr int kGear = 8;
    const int many = int(gear.size() + stock.size() + in.extra.size());
    small("Réserve du coffre (gilets, packs, parachutes) : " + std::to_string(many) + (many > kGear ? ", molette pour la suite" : ""), kRight, kGearAt - 22, kEnd - kRight);
    S.gear = std::clamp(S.gear, 0, std::max(0, (many + kGear - 1) / kGear - 1));
    for (int i = 0; i < kGear; ++i) {
        const int n = S.gear * kGear + i;
        const float x = kRight + float(i) * 58.4f;
        if (n >= many) { art::box(x, kGearAt, 55, 50, kEmpty); lines(x, kGearAt, 55, 50, kFaint); }
        else if (n < int(gear.size())) cell(all[size_t(gear[size_t(n)])], x, kGearAt, 55, 50, kindOf(all[size_t(gear[size_t(n)])]));
        else if (const size_t m = size_t(n) - gear.size(); m < stock.size()) cell(stock[m], x, kGearAt, 55, 50, clothing(stock[m]) ? What::Cloth : What::Extra);
        else cell(in.extra[m - stock.size()], x, kGearAt, 55, 50, What::Extra);
    }

    const int most = int(std::max(in.sacks.size(), size_t(in.places))), lineCount = (most + 1) / 2;
    S.sacks = std::clamp(S.sacks, 0, std::max(0, lineCount - 1));
    small("Sacs de butin : " + std::to_string(in.sacks.size()) + (in.places ? " sur " + std::to_string(in.places) + " places" : "") + (g_bagKey.empty() ? "" : ". Touche " + g_bagKey + " : les voir en grand"), kRight, kSacksAt - 22, kEnd - kRight);
    for (int i = 0; i < 2; ++i) {
        const size_t n = size_t(S.sacks * 2 + i);
        const float x = kRight + float(i) * kStep;
        if (n < in.sacks.size()) sack(&in.sacks[n], "Sac de butin", x, kSacksAt, kCol, 116, What::Sack);
        else if (int(n) < in.places) sack(nullptr, "Place libre", x, kSacksAt, kCol, 116, What::Sack);
    }
    scrollbar(kEnd + 5, kSacksAt, 116, S.sacks, lineCount, 1);
}
// An arms locker: all guns, in the order of the trunk, the hidden ones at the end with a word on them.
void locker(const std::vector<Thing>& all, std::vector<int> left, const std::vector<int>& away) {
    constexpr int kRows = 9;
    const size_t shown = left.size();
    left.insert(left.end(), away.begin(), away.end());
    const int rows = int(left.size() + 1) / 2;
    S.guns = std::clamp(S.guns, 0, std::max(0, rows - kRows));
    for (int i = 0; i < kRows * 2; ++i) {
        const size_t n = size_t(S.guns * 2 + i);
        if (n >= left.size()) break;
        const Thing& t = all[size_t(left[n])];
        const float x = kRight + float(i % 2) * kStep, y = kTop + float(i / 2) * 66;
        const bool over = hot(x, y, kCol, 62, What::Left, t.code, None, goesTo(t));
        tile(x, y, kCol, 62, n < shown, over, false, groundOf(t));
        if (!S.dragging || S.press.code != t.code) picture(t, x + 34, y + 9, kCol - 68, 45);
        caption(fit(nameOf(t.code), 12, kCol - 12), x + 6, y + 11, 12, n < shown ? kWhite : kSilver);
        if (n >= shown) put("cachée", x + kCol - 6, y + 51, 11, kPink, 2);
        else if (!t.parts.empty()) parts(t, x + kCol - 4, y + 41, x + 30);
    }
    scrollbar(kEnd + 5, kTop, kRows * 66 - 4, S.guns, rows, kRows);
    if (left.empty()) put("Aucune arme", kRight + 8, kTop + 14, 12, kDim);
    if (S.dragging && S.press.what == What::Gun) lines(kRight - 5, kTop - 4, kStep + kCol + 10, kRows * 66 + 4, kPink, 2);
}
// "Sac": the bags alone, large.
void bags(const Trunk& in) {
    constexpr int kRows = 3;
    const int most = int(std::max(in.sacks.size(), size_t(in.places))), rows = (most + 1) / 2;
    S.big = std::clamp(S.big, 0, std::max(0, rows - kRows));
    for (int i = 0; i < kRows * 2; ++i) {
        const size_t n = size_t(S.big * 2 + i);
        const float x = kRight + float(i % 2) * kStep, y = kTop + float(i / 2) * 190;
        if (n < in.sacks.size()) sack(&in.sacks[n], ("Sac " + std::to_string(n + 1)).c_str(), x, y, kCol, 182, What::Sack);
        else if (int(n) < in.places) sack(nullptr, "Place libre", x, y, kCol, 182, What::Sack);
    }
    scrollbar(kEnd + 5, kTop, kRows * 190 - 8, S.big, rows, kRows);
    if (!most) put("Aucun sac dans ce coffre", kRight + 8, kTop + 14, 12, kDim);
}

// ---- What a click and a drag do ------------------------------------------------------------------------------------------
void clicked(const Hot& h, const Bag& bag, const Host& host) {
    const std::vector<Thing>& all = bag.people[bag.who].things;
    const auto thing = std::find_if(all.begin(), all.end(), [&](const Thing& t) { return t.code == h.code && !clothing(t); });
    switch (h.what) {
        case What::Gun: case What::Hand:
            if (!h.code || thing == all.end()) break;
            if (thing->where == Where::Hand) host.hand(0);
            else host.hand(h.code);
            break;
        case What::Bare: host.hand(0); break;
        case What::Use: if (h.code) host.use(h.code); break;
        case What::Left: if (S.hidden) host.hide(h.code, false); else host.take(h.code, 0); break;
        case What::Throw: if (host.drop) host.drop(h.code); break;
        case What::Locker: host.markLocker(); break;
        case What::Hidden: S.hidden = !S.hidden; S.guns = 0; break;
        case What::Cloth:
            if (h.code) host.wear(h.code);
            else if (h.place == Helmet) say("Le jeu met le casque tout seul quand vous prenez une moto.", false);
            else if (h.place != Vest) { S.filter = h.place == Eyes ? 2 : 1; S.pocket = 0; }  // an empty place: what there is for it
            break;
        case What::Outfit: host.outfit(int(h.code), host.outfitOf(int(h.code)).empty()); break;
        case What::Worn:
            if (bag.trunk.open) S.page = Page::Clothes;
            else say("Les tenues se changent au coffre d'une voiture.", false);
            break;
        case What::Sack: say("Glissez le sac vers la gauche pour le prendre.", false); break;
        case What::Mine: say(bag.trunk.open ? "Glissez le sac vers la droite pour le ranger." : "Ouvrez le coffre d'une voiture pour y ranger un sac.", false); break;
        case What::Extra: say("Pour l'instant, cela se prend avec le bouton du jeu.", false); break;
        case What::Layer: S.layer = int(h.code); S.pieces = 0; break;
        case What::Piece: host.wear(h.code); break;
        case What::Back: S.layer = -1; break;
        case What::Clothes: S.page = Page::Clothes; break;
        case What::Trunk: S.page = Page::Trunk; S.layer = -1; break;
        case What::Bags: S.page = Page::Bags; S.layer = -1; break;
        case What::Filter: S.filter = int(h.code); S.pocket = 0; break;
        default: break;
    }
}
void dropped(const Bag& bag, const Host& host) {
    const Hot* to = at(M.x, M.y);
    const Hot from = S.press;
    const bool inTrunk = bag.trunk.open && M.x >= kRight - 8, onBody = M.x >= kWear - 6 && M.x < kMid - 6, inPockets = M.x >= kMid - 6 && M.x < kPanel && M.y >= 92 && M.y < kBagsY - 8;
    switch (from.what) {
        case What::Sack: if (M.x < kPanel) host.takeBag(from.id); return;
        case What::Mine: if (inTrunk) host.storeBag(from.id); return;
        case What::Outfit: if (onBody) host.outfit(int(from.code), false); return;
        case What::Worn: if (to && to->what == What::Outfit) host.outfit(int(to->code), true); return;
        // Onto its place, or anywhere on the body, is on; back into the pockets or the trunk is off.
        case What::Cloth: if (from.place ? inPockets || inTrunk : onBody) host.wear(from.code); return;
        case What::Left: {
            if (M.x >= kPanel || S.hidden) return;  // back where it was
            // On a gun of its own kind: these two trade places.
            const bool swap = to && to->what == What::Gun && to->code && to->goes == from.goes;
            host.take(from.code, swap ? to->code : 0);
            return;
        }
        // Bare hands on whatever is held, or what is held on the bare hands: nothing in the hands. The things keep their places.
        case What::Bare: if (to && (to->what == What::Gun || to->what == What::Hand)) host.hand(0); return;
        default: break;
    }
    if (to && to->what == What::Bare) { if (from.what != What::Use) host.hand(0); return; }
    uint32_t* const chosen = g_chosen[bag.who];
    if (to && to->place && to->place != from.place && fits(from, to->place)) {
        // Into this place; what was there goes to where it came from. Of the explosives, tools and knives the new one is taken in the hand, as
        // on the wheel; a gun only changes its place, and a cigarette waits there for a click.
        if (from.place) chosen[from.place] = to->code;
        for (int p = 1; p < Places; ++p) if (chosen[p] == from.code) chosen[p] = 0;
        chosen[to->place] = from.code;
        if (to->place >= Melee && to->place <= Light) host.hand(from.code);
    } else if (from.place >= Melee && from.place <= Smoke && inPockets) {
        chosen[from.place] = kEmptied;
        for (const Thing& t : bag.people[bag.who].things) if (t.code == from.code && t.where == Where::Hand) { host.hand(0); break; }
    } else if (from.what == What::Gun && inTrunk) host.store(from.code);
}
void mouse(const Bag& bag, const Host& host) {
    if (M.wheel) {
        int none = 0;
        int& row = M.x < kMid - 6 ? none : M.x < kPanel ? S.pocket : !bag.trunk.open ? none : S.layer >= 0 ? S.pieces : S.page == Page::Bags ? S.big : S.page == Page::Clothes ? none
                 : M.y < kGunsEnd ? S.guns : M.y < kGearAt - 22 ? none : M.y < kSacksAt - 22 ? S.gear : S.sacks;
        row -= M.wheel;
    }
    const auto canDrop = [](const Hot* h) { return h && h->code && (h->what == What::Gun || h->what == What::Throw || (h->what == What::Hand && h->place == Melee)); };
    if (M.key == 'B' && !S.dragging && host.drop && canDrop(at(M.x, M.y))) {  // straight away: the key is pressed on purpose
        S.toDrop = 0;
        if (host.busy()) say("Un instant...", false); else host.drop(at(M.x, M.y)->code);
    }
    if (M.clicks) {
        const Hot* h = at(M.x, M.y);
        if (!h || h->what != What::Throw) S.toDrop = 0;
        S.press = h ? *h : Hot{};
        S.px = M.x;
        S.py = M.y;
        S.dragging = false;
    }
    const What w = S.press.what;
    const bool carries = w == What::Outfit ? !host.outfitOf(int(S.press.code)).empty() : S.press.code && (w == What::Gun || w == What::Left || w == What::Hand || w == What::Use || w == What::Bare || w == What::Cloth || w == What::Worn || w == What::Sack || w == What::Mine);
    if (carries && (M.down || M.ups) && (M.x - S.px) * (M.x - S.px) + (M.y - S.py) * (M.y - S.py) > 64) S.dragging = true;
    if (M.ups) {
        const Hot p = S.press;
        if (host.busy()) say("Un instant...", false);
        else if (S.dragging) dropped(bag, host);
        else if (const Hot* h = at(M.x, M.y); h && h->what == p.what && h->code == p.code && h->place == p.place && p.what != What::Nothing) clicked(p, bag, host);
        if (p.what == What::Throw) S.toDrop = 0;
        S.press = {};
        S.dragging = false;
    }
    if (M.right && !host.busy()) {
        const Hot* h = at(M.x, M.y);
        const uint32_t shown = S.toDrop;
        S.toDrop = 0;
        if (h && h->what == What::Gun && h->code && bag.trunk.open) host.store(h->code);
        else if (canDrop(h)) S.toDrop = shown == h->code ? 0 : h->code;  // without a trunk: the button JETER, and away with it again
        else if (h && h->what == What::Left) {
            const auto& all = bag.people[bag.who].things;
            if (std::any_of(all.begin(), all.end(), [&](const Thing& t) { return t.code == h->code && t.slot == kOwned; })) {
                const auto it = std::find_if(all.begin(), all.end(), [&](const Thing& t) { return t.code == h->code; });
                host.hide(h->code, it->where == Where::Stored);
            }
            else say("Cette arme n'est que dans le coffre : elle ne se cache pas.", true);
        } else if (h && h->what == What::Outfit) host.outfit(int(h->code), true);
        else if (h && h->what == What::Cloth && h->place && h->code) host.wear(h->code);
        else if (h && h->what == What::Mine && bag.trunk.open) host.storeBag(h->id);
        else if (h && h->what == What::Layer) {
            for (const Thing& t : bag.people[bag.who].things)
                if (t.where == Where::Worn && in(kLayers[h->code], t)) { host.wear(t.code); break; }
        }
    }
}
}  // namespace

void opened(const Bag& bag, bool bags) {
    const int filter = S.filter;
    S = {};
    S.filter = filter;
    S.wasTrunk = bag.trunk.open;
    if (bags) S.page = Page::Bags;
}
bool bagsPage(bool show) {
    const bool was = S.page == Page::Bags && S.wasTrunk;
    if (show) { S.page = Page::Bags; S.layer = -1; }
    return was;
}
void say(const std::string& words, bool bad) { S.words = words; S.bad = bad; S.wordsFor = 150; }

void bagKey(const std::string& name) { g_bagKey = name; }
int at_ = 0;  // the line the keyboard is at
float px = 640, py = 360;
void keysOpened() { at_ = 0; px = 640; py = 360; }  // where the pointer starts: not moved yet
KeyAsk keys(const std::vector<KeyLine>& lines_, int waiting, const std::string& words, const input::Now& in) {
    KeyAsk ask;
    const int n = int(lines_.size()), all = n + 2;  // and two buttons
    constexpr float w = 620, x = (1280 - w) / 2, rowH = 46;
    const float h = 150 + float(n) * rowH, y = (720 - h) / 2, foot = y + h - 52;
    const auto in_ = [&](float a, float b, float c, float d) { return in.x >= a && in.x < a + c && in.y >= b && in.y < b + d; };
    at_ = std::clamp(at_, 0, all - 1);
    int over = -1;
    bool clear = false;
    for (int i = 0; i < n; ++i) {
        const float ry = y + 72 + float(i) * rowH;
        if (in_(x + 14, ry, w - 28, rowH - 6)) { over = i; clear = lines_[size_t(i)].optional && in_(x + w - 44, ry, 30, rowH - 6); }
    }
    if (in_(x + 14, foot, 290, 32)) over = n;
    if (in_(x + w - 304, foot, 290, 32)) over = n + 1;
    if (waiting < 0) {
        if (over >= 0 && (in.x != px || in.y != py)) at_ = over;  // the mouse leads when it moves, else the keyboard
        if (in.key == 0x26) at_ = (at_ + all - 1) % all;
        if (in.key == 0x28 || in.key == 9) at_ = (at_ + 1) % all;
        const bool click = in.clicks > 0 && over >= 0, enter = in.key == 13 || in.key == 0x20;
        const int which = click ? over : at_;
        if (in.escape) ask.what = KeyAsk::Close;
        else if (click || enter) { ask.line = which; ask.what = which == n ? KeyAsk::Usual : which == n + 1 ? KeyAsk::Close : click && clear ? KeyAsk::Clear : KeyAsk::Change; }
        else if ((in.key == 0x2E || in.key == 8) && at_ < n && lines_[size_t(at_)].optional) { ask.line = at_; ask.what = KeyAsk::Clear; }
        else if (in.right > 0 && over >= 0 && over < n && lines_[size_t(over)].optional) { ask.line = over; ask.what = KeyAsk::Clear; }
    }
    px = in.x; py = in.y;
    art::box(x, y, w, h, 0x141918F6u);
    lines(x, y, w, h, kLine);
    art::sheet(x, y, w, 3, kPink);
    put("KEVLAR", x + 18, y + 27, 24, kBeige);
    photo::show("dynamics", x + 18, y + 43, 76, 16);
    put("Touches de l'inventaire", x + w - 18, y + 33, 14, kSilver, 2);
    for (int i = 0; i < n; ++i) {
        const KeyLine& l = lines_[size_t(i)];
        const float ry = y + 72 + float(i) * rowH;
        const bool on = i == (waiting >= 0 ? waiting : at_);
        art::box(x + 14, ry, w - 28, rowH - 6, on ? kOver : kTile);
        lines(x + 14, ry, w - 28, rowH - 6, on ? kPink : kFaint);
        put(l.title, x + 26, ry + (l.note.empty() ? 20.0f : 13.0f), 13, kWhite);
        if (!l.note.empty()) put(l.note, x + 26, ry + 29, 10, l.warn ? kPink : kDim);
        const std::string k = i == waiting ? "Appuyez..." : l.key;
        const float kw = std::max(60.0f, wide(k, 13) + 22), kx = x + w - 52 - kw;
        art::sheet(kx, ry + 8, kw, 24, i == waiting ? kPink : 0xE8EBE6FFu);
        put(k, kx + kw / 2, ry + 20, 13, 0x101010FFu, 1, false);
        if (l.optional) put("x", x + w - 30, ry + 20, 14, on ? kWhite : kDim, 1);
    }
    for (int b = 0; b < 2; ++b) {
        const float bx = b ? x + w - 304 : x + 14;
        const bool on = waiting < 0 && at_ == n + b;
        if (on) art::box(bx, foot, 290, 32, kPinkDeep);
        corners(bx, foot, 290, 32, on ? kPink : kLine);
        put(b ? "Fermer" : "Remettre les touches d'origine", bx + 145, foot + 16, 13, on ? kWhite : kSilver, 1);
    }
    put(!words.empty() ? words : waiting >= 0 ? "Appuyez sur la nouvelle touche, ou un bouton de la souris. Échap : annuler" : "Clic ou Entrée : changer. Clic droit ou Suppr : aucune. Flèches : choisir. Échap : fermer", x + w / 2, y + h - 66, 11, words.empty() ? kSilver : kPink, 1);
    art::cursor(in.x, in.y);
    art::finish();
    return ask;
}
void prompt(const std::string& key, bool two) {  // two: something in each hand, the game has a line more
    // In the line of the game's own: the key at the right edge, the word left of it, above them.
    const float half = std::max(13.0f, wide(key, 13) / 2 + 8), r = 13, x = 1258 - half;
    const float y = two ? 549 : 584;  // the game writes up to three lines below
    art::sheet(x - half, y - r, 2 * half, 2 * r, 0x1E2222D8u);
    art::sheet(x - half + 4, y - 9, 2 * half - 8, 18, 0xFFFFFFFFu);
    put(key, x, y, 13, 0x101010FFu, 1, false);
    put("RANGER", x - half - 6, y, 17, kWhite, 2);
    art::finish();
}
bool frame(const Bag& bag, const input::Now& now, const Host& host) {
    photo::of(bag.who == 1);
    M = now;
    if (M.escape) {
        if (S.layer < 0) return false;
        S.layer = -1;
    }
    if (bag.trunk.open != S.wasTrunk) { S.wasTrunk = bag.trunk.open; S.page = Page::Trunk; S.layer = -1; }
    mouse(bag, host);  // on what was drawn last
    S.hot.clear();

    const Person& me = bag.people[bag.who];
    const std::vector<Thing>& all = me.things;
    for (int i = 0; i < 12; ++i) {  // darker to the foot, as if lit from above
        const auto mix = [&](int a, int b) { return uint32_t(a + (b - a) * i / 11); };
        art::box(0, float(i) * 60, 1280, 60, mix(0x24, 0x0A) << 24 | mix(0x2A, 0x0E) << 16 | mix(0x25, 0x0D) << 8 | 0xEC);
    }
    put("KEVLAR", kLeft, 30, 27, kBeige);
    photo::show("dynamics", kLeft, 45, 80, 16);
    const float nameAt = kLeft + std::max(wide("KEVLAR", 27), 112.0f) + 12;
    const char* const name = bag.who ? "Lucia" : "Jason";
    put(name, nameAt, 39, 20, kSilver);
    std::string money = std::to_string(bag.cash);
    for (int i = int(money.size()) - 3; i > (money[0] == '-' ? 1 : 0); i -= 3) money.insert(size_t(i), " ");
    label(money + " $", nameAt + wide(name, 20) + 12, 29);
    const bool boot = bag.trunk.open;
    put(S.page == Page::Bags && boot ? "Glisser un sac : le prendre ou le ranger" : "Clic : prendre, mettre, utiliser. Glisser : déplacer", kMid + kMidW, 38, 11, kSilver, 2);
    art::sheet(kPanel, 72, 1, 620, kLine);
    if (!boot) {  // no trunk: the other side is KEVLAR's own
        if (!photo::show("emblem", kPanel + 1, 0, 1280 - kPanel - 1, 720)) put("KEVLAR", (kPanel + 1280) / 2, 360, 60, 0xDAD1B650u, 1);
        put("Ouvrez le coffre d'une voiture pour l'afficher ici", (kPanel + 1280) / 2, 690, 11, kDim, 1);
        button("Je suis devant un casier d'armes", (kPanel + 1280) / 2 - 120, 646, 240, 24, false, What::Locker);
    }

    // Only what is on the character; what is in the car shows at its open trunk.
    std::vector<int> guns, short_, melee, thrown, tool, smoke, heal, boost, rest, left, gear, spare, away;
    const Thing* on[Places] = {};
    for (int i = 0; i < int(all.size()); ++i) {
        const Thing& t = all[size_t(i)];
        const bool carried = t.where == Where::Hand || t.where == Where::Carried;
        const Place p = goesTo(t);
        if (clothing(t)) {
            if (!p) continue;
            if (t.where == Where::Worn) on[p] = &t;
            else if (std::any_of(all.begin(), all.begin() + i, [&](const Thing& o) { return clothing(o) && o.code == t.code; }) || std::any_of(all.begin(), all.end(), [&](const Thing& o) { return o.where == Where::Worn && o.code == t.code; })) continue;  // worn, or there already
            else if (p == Helmet) continue;  // the game puts it on by itself on a motorbike
            else if (p != Vest) rest.push_back(i);
            else spare.push_back(i);
        } else if (p == Long1 || p == Short1) {  // a bought gun lies in every trunk, unless it was hidden
            if (carried || t.where == Where::Stored) (!carried ? left : p == Long1 ? guns : short_).push_back(i);
            else if (t.slot == kOwned) away.push_back(i);
        }
        else if (p == Melee) { if (carried) melee.push_back(i); }
        else if (p == Thrown) thrown.push_back(i);
        else if (p == Smoke) smoke.push_back(i);
        else if (p == Light) { if (carried || (handy(t.code) && (t.where == Where::Tools || t.where == Where::Pockets))) tool.push_back(i); }
        else if (p == Heal) heal.push_back(i);
        else if (p == Boost) boost.push_back(i);
        else if (t.code == kAmmoPack) { if (boot) gear.push_back(i); }  // it is used at the trunk only
        else if (usable(t)) rest.push_back(i);
    }
    // One armour at most is on the character: worn, or else in the pockets.
    if (on[Vest]) g_vest[bag.who] = on[Vest]->code;
    else if (!spare.empty()) {
        const auto it = std::find_if(spare.begin(), spare.end(), [&](int i) { return all[size_t(i)].code == g_vest[bag.who]; });
        const auto it2 = it == spare.end() ? spare.begin() : it;
        rest.push_back(*it2);
        spare.erase(it2);
    }
    // The other armours that are owned are colours to choose from, under VÊTEMENTS. In the trunk lie those that were bought for it, three at most.

    const auto place = [&](std::vector<int>& from, const char* title, float x, float y, float w, float h, What what, Place p, uint32_t first = 0) {
        const uint32_t* const chosen = g_chosen[bag.who];
        auto it = std::find_if(from.begin(), from.end(), [&](int i) { return chosen[p] > kEmptied && all[size_t(i)].code == chosen[p]; });
        if (it == from.end() && chosen[p] != kEmptied) {  // none chosen, or it is gone: the first one that no other place wants
            const auto other = [&](int i) { for (int q = 1; q < Places; ++q) if (q != p && chosen[q] == all[size_t(i)].code) return 1; return 0; };
            // A gun keeps its place when it is taken in hand; of the others the one in the hand comes first.
            const auto rank = [&](int i) { const Thing& t = all[size_t(i)]; return other(i) * 1000 + (p <= Short2 || t.where == Where::Hand ? 0 : (t.code != first) * 100 + int(t.where)); };
            it = std::min_element(from.begin(), from.end(), [&](int a, int b) { return rank(a) < rank(b); });
            if (it != from.end() && other(*it)) it = from.end();
        }
        const Thing* t = nullptr;
        if (it != from.end()) { t = &all[size_t(*it)]; from.erase(it); }
        slot(title, t, x, y, w, h, what, p);
    };
    heading("Équipement", kLeft, 310);
    constexpr float half = 151, second = kLeft + 159;
    place(guns, "Arme primaire", kLeft, 98, 310, 107, What::Gun, Long1);
    place(guns, "Arme secondaire", kLeft, 213, 310, 107, What::Gun, Long2);
    place(short_, "Pistolet 1", kLeft, 328, half, 95, What::Gun, Short1);
    place(short_, "Pistolet 2", second, 328, half, 95, What::Gun, Short2);
    place(melee, "Mêlée", kLeft, 431, half, 82, What::Hand, Melee);
    place(thrown, "Explosif", second, 431, half, 82, What::Hand, Thrown);
    place(tool, "Lampe de poche", kLeft, 521, half, 82, What::Hand, Light, kTorch);
    place(smoke, "Cigarette", second, 521, half, 82, What::Use, Smoke, kCigarettes);
    place(heal, "Zombix", kLeft, 611, half, 82, What::Use, Heal);
    place(boost, "Adrénaline", second, 611, half, 82, What::Use, Boost);

    heading("Vêtements", kWear, kWearW);
    constexpr struct { Place p; const char* title; } kWorn[] = {{Hat, "Casquette"}, {Eyes, "Lunettes"}, {Mask, "Masque"}, {Helmet, "Casque moto"}, {Vest, "Gilet pare-balles"}};
    for (int i = 0; i < 5; ++i) worn(kWorn[i].title, on[kWorn[i].p], on[kWorn[i].p] ? nameOf(on[kWorn[i].p]->code) : kWorn[i].p == Helmet ? "Mis à moto" : "Rien", kTop + float(i) * 98, What::Cloth, kWorn[i].p);
    const Thing* const look = front(all, nullptr);
    worn("Tenue", look, look ? nameOf(look->code) : "Rien", kTop + 5 * 98, What::Worn, Outfit);

    std::vector<int> mine;
    for (const auto* v : {&tool, &smoke, &thrown, &melee, &heal, &boost}) mine.insert(mine.end(), v->begin(), v->end());
    // Then what is used, hats, helmets, masks, glasses: each kind together.
    std::stable_sort(rest.begin(), rest.end(), [&](int a, int b) { const auto r = [&](int i) { const Place p = goesTo(all[size_t(i)]); return p == Eyes ? int(Places) : int(p); }; return r(a) < r(b); });
    mine.insert(mine.end(), rest.begin(), rest.end());
    std::stable_partition(mine.begin(), mine.end(), [&](int i) { const Thing& t = all[size_t(i)]; return t.slot == kFoodSlot; });  // food comes first, and of that what is in the hand
    heading("Poches", kMid, kMidW);
    pockets(all, mine);
    {  // empty hands, as on the wheel
        const bool held = std::any_of(all.begin(), all.end(), [](const Thing& t) { return t.where == Where::Hand; });
        const float y = 458, h = 42;
        const bool over = hot(kMid, y, kMidW, h, What::Bare, kUnarmed), wanted = S.dragging && (S.press.what == What::Gun || S.press.what == What::Hand);
        tile(kMid, y, kMidW, h, true, over, !held || wanted);
        picture({kUnarmed}, kMid + 6, y + 5, 52, h - 10);
        put("Mains nues", kMid + 68, y + (held ? 17 : 24), 13, kWhite);
        if (held) put("Clic : tout ranger", kMid + 68, y + 33, 11, kSilver);
    }
    for (size_t i = 0; i < 2; ++i) sack(i < me.sacks.size() ? &me.sacks[i] : nullptr, i ? "Sac dans la main" : "Sac sur le dos", kMid, kBagsY + float(i) * 96, kMidW, 90, What::Mine);
    if (S.dragging && S.press.what == What::Sack) lines(kMid - 5, kBagsY - 5, kMidW + 10, 196, kPink, 2);

    if (!boot) S.layer = -1;  // the rest of the clothes lies in the car
    else {
        button(bag.locker ? "CASIER" : "COFFRE", kRight, 25, 110, 26, S.page == Page::Trunk, What::Trunk);
        if (!bag.locker) button((g_bagKey.empty() ? std::string("SAC") : "SAC (" + g_bagKey + ")").c_str(), kRight + 120, 25, 150, 26, S.page == Page::Bags, What::Bags);
        button("VÊTEMENTS", kRight + 280, 25, 150, 26, S.page == Page::Clothes, What::Clothes);
        if (S.layer >= 0) {
            pieces(all);
            art::sheet(kRight, 90, kEnd - kRight, 1, kLine);
        } else {
            heading(bag.locker && S.page != Page::Clothes ? "Casier d'armes : clic droit pour cacher ou montrer" : S.page == Page::Trunk ? "Coffre" : S.page == Page::Bags ? "Sacs de butin" : "Vêtements", kRight, kEnd - kRight);
            if (bag.locker && S.page != Page::Clothes) { S.hidden = false; locker(all, left, away); }
            else if (S.page == Page::Trunk) {
                if (away.empty()) S.hidden = false;
                trunk(bag.trunk, me.stock, all, S.hidden ? away : left, int(away.size()), gear, host);
            }
            else if (S.page == Page::Bags) bags(bag.trunk);
            else clothes(all);
        }
    }

    // What is under the pointer, by its whole name.
    if (const Hot* h = at(M.x, M.y); h && h->code && !S.dragging && (h->what == What::Use || h->what == What::Hand || h->what == What::Extra || h->what == What::Cloth)) {
        std::string n = nameOf(h->code);
        if (h->what == What::Cloth) { if (const std::string& v = dp::db::of(h->code).variant; !v.empty()) n += ", " + v; }
        n += h->what == What::Use ? (!food(h->code, all) ? " : clic pour utiliser" : held(h->code, all) ? " : clic pour garder dans les poches" : photo::beerOf(n) ? " : clic pour prendre une bière" : photo::drinkName(n) ? " : clic pour boire" : " : clic pour manger") : h->what == What::Hand ? (h->place == Melee ? " : clic pour prendre en main, B pour jeter" : " : clic pour prendre en main") : h->what == What::Cloth ? (h->place ? " : clic pour enlever" : " : clic pour mettre") : "";
        const float w = wide(n, 12) + 18, x = std::min(M.x + 16, 1268 - w), y = std::min(M.y + 18, 690.0f);
        art::sheet(x, y, w, 22, 0x0E1211FFu);
        lines(x, y, w, 22, kLine);
        put(n, x + 9, y + 11, 12, kWhite);
    }
    if (const Hot* h = at(M.x, M.y); h && !S.dragging && (h->what == What::Gun || h->what == What::Left))  // what is on the gun under the pointer
        for (const Thing& t : all) {
            const bool mine = h->what == What::Gun && !clothing(t) && t.where != Where::Stored;
            if (t.code != h->code || (t.parts.empty() && !mine)) continue;
            std::string n;
            for (const Part& p : t.parts) n += (n.empty() ? "" : ",  ") + tr(partKind(p.kind)) + (lang::now() == lang::Fr ? " : " : ": ") + nameOf(p.code);
            if (mine) n += std::string(n.empty() ? "" : ".   ") + tr(boot ? "B : jeter" : "B ou clic droit : jeter");
            const float w = wide(n, 12) + 18, x = std::clamp(M.x + 16, 4.0f, std::max(4.0f, 1268 - w)), y = std::min(M.y + 18, 690.0f);
            art::sheet(x, y, w, 22, 0x0E1211FFu);
            lines(x, y, w, 22, kLine);
            put(n, x + 9, y + 11, 12, kWhite);
            break;
        }
    if (S.wordsFor > 0) {
        --S.wordsFor;
        const float w = wide(S.words, 13) + 32, x = (boot ? (kRight + kEnd) / 2 : kPanel / 2) - w / 2, y = boot ? 684 : 692;
        art::sheet(x, y, w, 27, S.bad ? 0x3A1420F4u : 0x1F2625F4u);
        corners(x, y, w, 27, kPink);
        put(S.words, x + w / 2, y + 13, 13, kWhite, 1);
    } else if (host.busy()) put("Un instant...", boot ? (kRight + kEnd) / 2 : kPanel / 2, boot ? 698 : 705, 13, kPink, 1);
    if (S.dragging) {
        const What w = S.press.what;
        if (w == What::Sack || w == What::Mine) bagDrawn(S.press.code, M.x - 50, M.y - 42, 100, 84);
        else if (w == What::Outfit) { if (const Thing* f = front(all, &host.outfitOf(int(S.press.code)))) picture(*f, M.x - 45, M.y - 30, 90, 60); }
        else {
            Thing t{S.press.code};  // with its place, when it is clothing: the photograph goes by it
            for (const Thing& a : all) if (a.code == t.code) { t = a; break; }
            picture(t, M.x - 80, M.y - 32, 160, 64);
        }
    }
    art::cursor(M.x, M.y);
    art::finish();
    return true;
}
}  // namespace kv::screen
