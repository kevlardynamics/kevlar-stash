// The screen without a game: a made-up inventory, a mouse that is moved by the test, and what is asked for.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <set>
#include <map>
#include "art.h"
#include "db.h"
#include "read.h"
#include "screen.h"
#include "photo.h"
#include "lang.h"

#define CHECK(x) do { ++g_checks; if (!(x)) { printf("FAILED line %d: %s (last: %s)\n", __LINE__, #x, g_did.c_str()); exit(1); } } while (0)
static int g_checks = 0, g_pictures = 0, g_most = 0;
static std::string g_did, g_svg;
struct Text { std::string s; float x, y; };
static std::vector<Text> g_texts;

static std::string paint(uint32_t v) { char b[64]; snprintf(b, 64, "#%06X\" fill-opacity=\"%.2f", v >> 8, double(v & 255) / 255); return b; }
static void rect(float x, float y, float w, float h, const std::string& how) { char b[256]; snprintf(b, 256, "<rect x=\"%g\" y=\"%g\" width=\"%g\" height=\"%g\" ", double(x), double(y), double(w), double(h)); g_svg += b + how + "/>"; }
namespace art {
bool has(uint64_t) { return true; }
void box(float x, float y, float w, float h, uint32_t v) { ++g_pictures; rect(x, y, w, h, "fill=\"" + paint(v) + "\""); }
void sheet(float x, float y, float w, float h, uint32_t v) { rect(x, y, w, h, "fill=\"" + paint(v) + "\""); }
void frame(float x, float y, float w, float h, float t, uint32_t v) { char b[64]; snprintf(b, 64, "fill=\"none\" stroke=\"#%06X\" stroke-width=\"%g\"", v >> 8, double(t)); rect(x + .5f, y + .5f, w - 1, h - 1, b); }
void icon(uint64_t code, float x, float y, float w, float h, float) {
    ++g_pictures;
    const kv::Info* i = kv::info(uint32_t(code));
    rect(x, y, w, h, std::string("fill=\"#6b7077\" rx=\"4\" opacity=\".6\" data-picture=\"") + (i ? i->picture : "duffel") + "\"");
}
std::vector<std::string> g_files;
int file(const std::wstring& p) { g_files.emplace_back(p.begin(), p.end()); return int(g_files.size()) - 1; }
void image(int id, float x, float y, float w, float h) { rect(x, y, w, h, "data-file=\"" + g_files[size_t(id)] + "\""); }
void cursor(float x, float y) { rect(x, y, 8, 14, "fill=\"#fff\""); }
float width(const std::string& s, float z) { int n = 0; for (char k : s) n += (k & 0xC0) != 0x80; return float(n) * z * .52f; }
std::string fitted(const std::string& s, float z, float m) {
    std::string r = s;
    if (width(s, z) <= m) return s;
    while (!r.empty() && width(r + "...", z) > m) { while (!r.empty() && (r.back() & 0xC0) == 0x80) r.pop_back(); if (!r.empty()) r.pop_back(); }
    return r + "...";
}
void text(const std::string& s, float x, float y, float z, uint32_t v, int a, bool) {
    char b[200];
    snprintf(b, 200, "<text x=\"%g\" y=\"%g\" font-size=\"%g\" text-anchor=\"%s\" fill=\"", double(x), double(y + z * .36f), double(z), a == 2 ? "end" : a == 1 ? "middle" : "start");
    g_svg += b + paint(v) + "\">" + s + "</text>";
    g_texts.push_back({s, x, y});
}
void finish() {}
}  // namespace art
namespace dp::db { const Info& of(uint32_t) { static const Info none; return none; } }
namespace kv { uint64_t pictureOf(uint32_t code) { return code >> 8 == 0x111122u ? 0 : code; } }

int main(int argc, char** argv) {
    using namespace kv;
    using W = Where;
    constexpr uint32_t duke = 0x298D4E30u, pump = 0xF238661Cu, pistol = 0x63701876u, sniper = 0x13A8DC79u, smg = 0x9B877501u, es9 = 0x362C337Eu, rod = 0xCCCA787Du, binoculars = 0xA120AF7Bu, torch = 0xEBA4BBDEu, joint = 0xA1DE5A95u, glasses = 0x01392584u, mask = 0xA5897208u, helm = 0x6503C8C9u, vest = 0x03FC7FC1u, vest2 = 0x2A434C52u, pack = 0xBFD0C5C4u, zombix = 0x2D06662Eu,
                       adrenaline = 0x11B52F05u, frag = 0xC24E18BFu, sticky = 0x25EAE03Cu, cap = 0x01E19206u, cap2 = 0x02329F04u, shirt = 0x024FA33Cu, jeans = 0x0161CA1Eu;
    Bag b;
    b.who = 0;
    b.cash = 6637;
    b.people[0].there = true;
    auto& t = b.people[0].things;
    const auto add = [&](uint32_t c, W w, int n = 1, int ammo = -1, uint32_t slot = 0) { t.push_back({c, slot, n, w, ammo}); };
    add(duke, W::Carried, 1, 180); t.back().parts = {{0x11112222u, 'o'}, {0x11112223u, 'm'}, {0x11112224u, 'l'}}; add(pump, W::Hand, 1, 42); add(pistol, W::Carried, 1, 75);
    add(sticky, W::Carried, 2); add(frag, W::Carried, 3); add(rod, W::Tools); add(binoculars, W::Tools); add(zombix, W::Pockets, 5); add(adrenaline, W::Pockets, 2); add(0xBFD0C5C4u, W::Pockets); add(0x3C9C3511u, W::Pockets, 12);
    add(sniper, W::Stored, 1, 24); add(smg, W::Stored, 1, 120); add(es9, W::Stored, 1, 59); add(0x8A47693Cu, W::Other);
    for (uint32_t c : {0xD20C3144u, 0x1CDD313Eu, 0x01B42DD9u, 0xB371B958u, 0xE685E32Fu, 0xACBF3E81u, 0x5694B416u}) add(c, W::Stored);
    add(0x77080F3Eu, W::Stored, 1, 60); t.back().parts = {{1, 'o'}, {2, 'm'}, {3, 'c'}, {4, 'f'}};
    add(cap, W::Worn, 1, -1, 0xA037E99Fu); add(cap2, W::Wardrobe, 1, -1, 0xA037E99Fu); add(shirt, W::Worn, 1, -1, 0x025DD593u); add(jeans, W::Worn, 1, -1, 0x7B3AF719u);
    for (int i = 0; i < 40; ++i) add(0x50000000u + uint32_t(i), W::Wardrobe, 1, -1, 0x025DD593u);
    b.people[0].sacks.push_back({0x970D49AEu, 60, {{0x0E75D177u, 0, 12}, {0x961EDE90u, 0, 9}}});

    add(torch, W::Tools); add(joint, W::Pockets, 4); add(glasses, W::Wardrobe, 1, -1, 0x671DF70Du); add(mask, W::Wardrobe, 1, -1, 0x31EF8D0Cu); add(helm, W::Wardrobe, 1, -1, 0xA037E99Fu); add(cap, W::Wardrobe, 1, -1, 0xA037E99Fu); add(vest, W::Worn, 1, -1, 0x9FD13851u); add(vest2, W::Wardrobe, 1, -1, 0x9FD13851u);
    b.people[0].sacks[0].id[0] = 77;

    bool busy = false;
    std::vector<uint32_t> outfits[4];
    const auto hex = [](uint32_t c) { char s[12]; snprintf(s, 12, "%08X", unsigned(c)); return std::string(s); };
    const screen::Host host{[&](uint32_t c) { g_did = "hand " + hex(c); }, [&](uint32_t c, uint32_t i) { g_did = "take " + hex(c) + " " + hex(i); }, [&](uint32_t c) { g_did = "store " + hex(c); },
                            [&](uint32_t c) { g_did = "use " + hex(c); }, [&] { g_did = "locker"; }, [&](uint32_t c, bool on) { g_did = (on ? "hide " : "show ") + hex(c); }, [&](uint32_t c) { g_did = "wear " + hex(c); },
                            [&](int n, bool k) { g_did = (k ? "keep " : "dress ") + std::to_string(n); }, [&](int n) -> const std::vector<uint32_t>& { return outfits[n]; },
                            [&](const uint64_t* id) { g_did = "takebag " + std::to_string(id[0]); }, [&](const uint64_t* id) { g_did = "storebag " + std::to_string(id[0]); }, [&] { return busy; }, [&](uint32_t c) { g_did = "drop " + hex(c); }};
    input::Now m;
    bool open = true;
    // Every page that is shown is drawn in English and in Spanish too: then no French word may be left on it.
    std::set<std::string> left;
    const auto others = [&](const std::function<void()>& draw) {
        for (const lang::Lang l : {lang::En, lang::Es}) {
            lang::use(l); g_texts.clear(); draw();
            for (const auto& x : g_texts) { if (x.s.find("Médaillon") != std::string::npos || x.s.find("Rainé") != std::string::npos || x.s.find("Étoilée") != std::string::npos) continue; bool words = false; for (const char c : x.s) words |= isalpha(static_cast<unsigned char>(c)) != 0; if (words && lang::knows(x.s) && lang::tr(x.s) != x.s) left.insert(std::string(lang::code(l)) + " " + x.s); for (const char* f : {" : ", "clic ", "Clic ", "é", "è", "ê", "À", "É", " du ", " le ", " les ", " une "}) if (x.s.find(f) != std::string::npos && !(l == lang::Es && (!strcmp(f, "é") || !strcmp(f, "clic ") || !strcmp(f, "Clic "))) && !(l == lang::En && !strcmp(f, "clic "))) left.insert(std::string(lang::code(l)) + " " + x.s); }
        }
        lang::use(lang::Fr);
    };
    const auto turn = [&] { g_svg.clear(); g_texts.clear(); g_pictures = 0; open = screen::frame(b, m, host); g_most = std::max(g_most, g_pictures); m.clicks = m.ups = m.right = m.wheel = 0; m.escape = false;
        static int drawn = 0;
        if (++drawn < 900 && open) { const std::string svg = g_svg; const auto texts = g_texts; const int pictures = g_pictures; others([&] { screen::frame(b, m, host); }); g_svg = svg; g_texts = texts; g_pictures = pictures; } };
    const auto go = [&](float x, float y) { m.x = x; m.y = y; turn(); };
    const auto click = [&](float x, float y) { go(x, y); m.clicks = 1; m.down = true; turn(); m.down = false; m.ups = 1; turn(); };
    const auto right = [&](float x, float y) { go(x, y); m.right = 1; turn(); };
    const auto drag = [&](float x, float y, float x2, float y2) { go(x, y); m.clicks = 1; m.down = true; turn(); go((x + x2) / 2, (y + y2) / 2); go(x2, y2); m.down = false; m.ups = 1; turn(); };
    const auto did = [&](const std::string& s) { const bool same = g_did == s; if (same) g_did.clear(); return same; };
    const auto reads = [&](const std::string& s) { for (const auto& x : g_texts) if (x.s.find(s) != std::string::npos) return true; return false; };
    // Where in the pockets a thing lies: by the name under the pointer.
    float px = 0, py = 0;
    const auto inPockets = [&](uint32_t c) {
        const Info* i = info(c);
        const std::string name = (i ? i->name : "Objet " + hex(c)) + std::string(" : clic");
        for (py = 150; py < 450; py += 54) for (px = 545; px < 759; px += 60) { go(px, py); turn(); if (reads(name)) return true; }
        return false;
    };
    const auto keep = [&](const char* name) {
        if (argc < 2) return;
        const Bag whole = b;  // one cap on the picture
        if (name[0] != '2') { auto& l = b.people[0].things; std::erase_if(l, [&](const Thing& x) { return x.code == cap2; }); turn(); }
        struct Back { Bag& b; const Bag& w; ~Back() { b = w; } } back{b, whole};
        FILE* f = fopen((std::string(argv[1]) + "/" + name).c_str(), "w");
        fprintf(f, "<body style='margin:0;background:#345'><svg width=1280 height=720 font-family='Arial' font-weight='600'>%s</svg>", g_svg.c_str());
        fclose(f);
    };
    {  // which photograph stands for what
        const auto first = [](uint32_t c, uint32_t s) { const auto v = photo::names(c, s); return v.empty() ? std::string() : v[0]; };
        CHECK(first(duke, 0) == "gun-298D4E30" && photo::names(duke, 0)[1] == "m4" && photo::names(es9, 0)[1] == "pistol" && photo::names(sniper, 0)[1] == "hunting" && photo::names(torch, 0)[1] == "torch" && photo::names(rod, 0).size() == 1);
        CHECK(first(helm, 0xA037E99Fu).starts_with("helmet") && first(vest, 0x9FD13851u).starts_with("vest") && first(mask, 0x31EF8D0Cu).empty() && first(0x50000000u, 0x025DD593u) == "tee" && photo::names(joint, 0)[1] == "joint" && photo::names(zombix, 0)[1] == "zombix");
        CHECK(photo::names(0x50000000u, 0x025DD593u, true)[0] == "fitted" && photo::names(0x50000000u, 0x7B3AF719u, true)[0] == "skinny" && photo::names(0x50000000u, 0x7B3AF719u, false)[0] == "jeans");
        CHECK(photo::foodName("Sandwich prairie") == "food-burger" && photo::foodName("Root Beer") == "food-softdrink" && photo::foodName("Logger Beer") == "food-can-yellow");
        for (const uint32_t c : foods()) if (photo::foodName(info(c)->name).starts_with("food-sixpack")) { const uint32_t one = photo::beerOf(info(c)->name); CHECK(one && info(one) && photo::drinkName(info(one)->name) && !photo::beerOf(info(one)->name)); }
        CHECK(photo::beerOf("Pack de 6 Patriot") && !photo::beerOf("Sandwich") && photo::drinkName("Bière Patriot") && photo::drinkName("Milk-shake") && !photo::drinkName("Barre Meteorite") && !photo::drinkName("Chips"));
        for (const uint32_t c : foods()) { const std::string n = photo::foodName(info(c)->name); printf("food %-28s %s\n", info(c)->name, n.c_str()); CHECK(!n.empty()); }
        for (const auto& [n, is] : std::initializer_list<std::pair<const char*, const char*>>{{"Sandwich prairie", "food-burger"}, {"Sandwich", "food-sandwich"}, {"Barre Meteorite", "food-bar-navy"}, {"Chips Flaming-O's", "food-chips-red"}, {"Milk-shake", "food-milkshake"}, {"Bière Patriot", "food-can-blue"}, {"Gâteau", ""}, {"Eau minérale", "food-water"}, {"Canette Sprunk", "food-can-green"}, {"Vin rouge", "food-wine"}, {"Subtil", ""}})
            CHECK(photo::foodName(n) == is);
        { const auto v = photo::names(0x55BACA9Fu, kFoodSlot); CHECK(v.front() == "food-55BACA9F" && v.back() == "food"); }
        for (uint32_t c : {cap, cap2, shirt, jeans, glasses}) { printf("%s:", info(c)->name); for (const auto& n : photo::names(c, c == cap || c == cap2 ? 0xA037E99Fu : c == shirt ? 0x025DD593u : c == jeans ? 0x7B3AF719u : 0x671DF70Du)) printf(" %s", n.c_str()); printf("\n"); }
    }
    if (argc > 2) photo::folder(argv[2]);
    screen::opened(b);
    turn();
    go(100, 120); CHECK(reads("Viseur : Objet 11112222"));
    for (const char* w : {"Équipement", "Vêtements", "Poches", "Casquette", "Lunettes", "Masque", "Casque", "Gilet pare-balles", "Tenue", "Mains nues"}) CHECK(reads(w));
    CHECK(open && !reads("Coffre") && !reads("Laird"));
    click(100, 120); CHECK(did("hand " + hex(duke)));
    click(100, 230); CHECK(did("hand 00000000"));          // it is in the hand: put away
    click(100, 350); CHECK(did("hand " + hex(pistol)));
    click(250, 350); CHECK(did(""));                       // an empty place
    click(100, 560); CHECK(did("hand " + hex(torch)));     // the torch before the rod
    click(250, 560); CHECK(did("use " + hex(0x3C9C3511u)));
    click(100, 650); CHECK(did("use " + hex(zombix)));
    click(250, 650); CHECK(did("use " + hex(adrenaline)));
    drag(100, 120, 900, 300); CHECK(did(""));              // no trunk: a gun stays
    // The grenade in the place of the sticky bomb.
    go(600, 20); CHECK(reads("Bombe"));
    CHECK(inPockets(frag)); drag(px, py, 250, 470); CHECK(did("hand " + hex(frag)));
    go(600, 20); CHECK(!reads("Bombe") && inPockets(sticky));
    // Rod and binoculars in the place of the torch, and back into the pockets: the place is empty.
    CHECK(inPockets(rod)); drag(px, py, 100, 560); CHECK(did("hand " + hex(rod))); click(100, 560); CHECK(did("hand " + hex(rod)));
    CHECK(inPockets(binoculars)); drag(px, py, 100, 560); CHECK(did("hand " + hex(binoculars))); CHECK(inPockets(rod) && inPockets(torch));
    drag(100, 560, 600, 300); CHECK(did("")); go(600, 20); CHECK(reads("Lampe de poche")); CHECK(inPockets(binoculars)); click(100, 560); CHECK(did(""));
    CHECK(inPockets(torch)); drag(px, py, 100, 560); CHECK(did("hand " + hex(torch)));
    // A joint in the place of the cigarettes: nothing is lit until it is clicked.
    CHECK(inPockets(joint)); drag(px, py, 250, 560); CHECK(did("")); click(250, 560); CHECK(did("use " + hex(joint)));
    CHECK(inPockets(joint) == false && inPockets(0x3C9C3511u)); drag(px, py, 100, 560); CHECK(did(""));   // not in the torch's place
    // Clothes on the body: out of the pockets on, into them off.
    CHECK(!inPockets(cap));                                                                              // worn: not in the pockets as well
    CHECK(inPockets(mask)); drag(px, py, 420, 340); CHECK(did("wear " + hex(mask))); CHECK(!inPockets(helm)); click(420, 440); turn(); CHECK(did("") && reads("quand vous prenez une moto"));
    CHECK(inPockets(cap2)); drag(px, py, 420, 140); CHECK(did("wear " + hex(cap2)));
    CHECK(inPockets(cap2)); drag(px, py, 420, 440); CHECK(did("wear " + hex(cap2)));                     // anywhere on the body
    CHECK(inPockets(glasses)); drag(px, py, 420, 240); CHECK(did("wear " + hex(glasses)));
    CHECK(inPockets(glasses)); drag(px, py, 100, 120); CHECK(did(""));
    drag(420, 140, 600, 300); CHECK(did("wear " + hex(cap))); click(420, 140); CHECK(did("wear " + hex(cap))); right(420, 140); CHECK(did("wear " + hex(cap)));
    drag(420, 530, 600, 300); CHECK(did("wear " + hex(vest)));
    CHECK(!inPockets(vest) && !inPockets(vest2));                                                        // worn: none in the pockets
    for (auto& x : t) if (x.code == vest) x.where = W::Wardrobe;
    CHECK(inPockets(vest) && !inPockets(vest2)); CHECK(inPockets(vest)); drag(px, py, 420, 530); CHECK(did("wear " + hex(vest)));   // taken off: this one alone
    for (auto& x : t) if (x.code == vest) x.where = W::Worn;
    click(420, 240); turn(); CHECK(did("") && !inPockets(rod) && inPockets(glasses)); click(535, 109); CHECK(inPockets(rod));   // an empty place shows what there is for it
    click(725, 109); CHECK(!inPockets(rod) && inPockets(0x3C9C3511u)); click(535, 109);
    click(420, 620); turn(); CHECK(did("") && reads("au coffre d'une voiture"));
    drag(100, 120, 100, 250); CHECK(did("")); click(100, 250); CHECK(did("hand " + hex(duke))); drag(100, 250, 100, 120); CHECK(did(""));  // the two long guns trade
    click(600, 480); CHECK(did("hand 00000000"));
    drag(600, 480, 100, 250); CHECK(did("hand 00000000")); drag(600, 480, 100, 560); CHECK(did("hand 00000000"));   // the hands on a gun, on the torch
    drag(100, 250, 600, 480); CHECK(did("hand 00000000")); drag(600, 480, 100, 650); CHECK(did(""));
    drag(100, 560, 100, 470); CHECK(did("")); drag(100, 650, 250, 470); CHECK(did(""));                          // nothing where it does not belong
    drag(600, 550, 900, 300); CHECK(did(""));                                                                    // no trunk: the bag stays
    right(100, 120); CHECK(did("")); turn(); CHECK(reads("JETER"));  // asked first
    click(182, 152); CHECK(did("drop " + hex(duke))); turn(); CHECK(!reads("JETER"));
    right(100, 120); right(100, 120); turn(); CHECK(did("") && !reads("JETER")); right(100, 120); click(700, 700); turn(); CHECK(did("") && !reads("JETER"));
    go(100, 120); turn(); CHECK(reads("jeter")); m.key = 'B'; turn(); m.key = 0; CHECK(did("drop " + hex(duke)));
    go(700, 300); m.key = 'B'; turn(); m.key = 0; CHECK(did(""));  // not over a gun
    busy = true; go(100, 120); m.key = 'B'; turn(); m.key = 0; CHECK(did("")); busy = false; for (int i = 0; i < 160; ++i) turn();
    for (int i = 0; i < 160; ++i) turn();
    go(600, 20); keep("1-pockets.html");

    b.trunk.open = true;
    b.trunk.places = 4;
    b.trunk.sacks = {{0x970D49AEu, 75, {{0xE60D02F5u, 0, 6}}, {11, 0}}, {0x970D49AEu, -1, {{0x38AA25DFu, 0, 15}, {0xB705AF17u, 0, 2}, {0xBEFB879Fu, 0, 3}, {0x8F9D8CFAu, 0, 2}, {0xC4068DE5u, 0, 1}}, {22, 0}}};
    b.trunk.extra = {{0x12345678u}};
    b.people[0].stock = {{0xAA9DECEFu, 0x9FD13851u, 3, W::Wardrobe}, {0x916416E4u, 0, 3}};
    add(0xFDFF976Au, W::Tools); add(0x80718941u, W::Tools); CHECK(!inPockets(0xFDFF976Au) && !inPockets(0x80718941u));  // a lure, the key cloner: not shown
    outfits[0] = {shirt, jeans};
    go(600, 20);
    CHECK(reads("Coffre") && reads("2 sur 4 places") && reads("Tenue 4"));
    for (int i = 0; i < 8; ++i) { CHECK(!reads("Comshot")); go(880, 120); m.wheel = -1; turn(); }  // it lies in the locker of the gun shop
    for (int i = 0; i < 8; ++i) { m.wheel = 1; turn(); }
    go(600, 20);
    keep("3-trunk.html");
    click(880, 120); CHECK(did("take " + hex(sniper) + " 00000000"));
    drag(880, 120, 100, 120); CHECK(did("take " + hex(sniper) + " " + hex(duke)));   // on a long gun: in its place
    drag(880, 120, 100, 350); CHECK(did("take " + hex(sniper) + " 00000000"));       // on a pistol: another kind, no trade
    drag(880, 120, 1100, 400); CHECK(did(""));                                       // back into the trunk
    drag(100, 120, 900, 250); CHECK(did("store " + hex(duke)));
    drag(100, 350, 900, 500); CHECK(did("store " + hex(pistol)));
    drag(100, 120, 600, 400); CHECK(did(""));
    drag(100, 560, 900, 250); CHECK(did(""));                                        // a tool has no place in the trunk
    right(100, 120); CHECK(did("store " + hex(duke))); turn(); CHECK(!reads("JETER")); m.key = 'B'; turn(); m.key = 0; CHECK(did("drop " + hex(duke)));
    // Outfits
    click(840, 420); CHECK(did("dress 0")); click(960, 420); CHECK(did("keep 1")); right(840, 420); CHECK(did("keep 0"));
    drag(840, 420, 420, 620); CHECK(did("dress 0")); drag(960, 420, 420, 620); CHECK(did("")); drag(420, 620, 960, 420); CHECK(did("keep 1"));
    // Armour and packs
    { float gv = 0, gp = 0, gx = 0, stocked = 0;
      for (float x = 815; x < 1250; x += 58.4f) { go(x, 510); turn(); if (reads(info(vest2)->name)) gv = x; if (reads("munition")) gp = x; if (reads("12345678")) gx = x; if (reads(info(0xAA9DECEFu)->name)) stocked = x; }
      CHECK(stocked > 0); click(stocked, 510); CHECK(did("wear AA9DECEF"));
      CHECK(gv == 0 && gp > 0 && gx > 0);  // the other armour that is owned does not lie there
      drag(stocked, 510, 420, 530); CHECK(did("wear AA9DECEF")); click(gp, 510); CHECK(did("use " + hex(pack))); click(gx, 510); CHECK(did("")); turn(); CHECK(reads("bouton du jeu")); }
    drag(420, 530, 900, 510); CHECK(did("wear " + hex(vest)));                       // off, into the trunk
    // Bags, here and on the page of their own
    drag(880, 620, 600, 620); CHECK(did("takebag 11")); drag(1100, 620, 200, 300); CHECK(did("takebag 22")); drag(600, 550, 1100, 600); CHECK(did("storebag 77"));
    drag(880, 620, 1100, 300); CHECK(did(""));
    CHECK(!screen::bagsPage(true) && screen::bagsPage(false)); turn(); CHECK(reads("SAC (F)") && reads("Sac 2") && !reads("Tenue 4"));
    click(880, 200); CHECK(did("")); turn(); CHECK(reads("Glissez le sac"));
    drag(880, 200, 600, 550); CHECK(did("takebag 11")); drag(600, 550, 1100, 400); CHECK(did("storebag 77")); right(600, 550); CHECK(did("storebag 77"));
    for (int i = 0; i < 160; ++i) turn();
    go(880, 200); m.clicks = 1; m.down = true; turn(); go(760, 500); go(700, 560); keep("4-bags.html"); m.down = false; go(900, 600); m.ups = 1; turn(); CHECK(did(""));
    b.trunk.places = 10; for (uint64_t i = 3; i < 10; ++i) b.trunk.sacks.push_back({0x970D49AEu, 10, {}, {i * 11, 0}});
    m.x = 900; m.y = 300; m.wheel = -5; turn(); turn(); drag(880, 550, 600, 550); CHECK(did("takebag 99")); b.trunk.sacks.resize(2); b.trunk.places = 4;
    // The clothes
    click(1140, 37); turn(); CHECK(did("") && reads("Tête"));
    click(1000, 140);                                      // the hat's place: what there is for it
    CHECK(did("") && reads("Retour"));
    turn(); keep("2-caps.html");
    click(1100, 120); CHECK(did("wear " + hex(cap2)));
    click(820, 76); CHECK(!reads("Retour") || (turn(), !reads("Retour")));
    right(1000, 140); CHECK(did("wear " + hex(cap)));      // off, straight away
    go(1000, 140); m.escape = true; turn(); CHECK(!open);
    click(1000, 140); turn(); m.escape = true; turn(); CHECK(open && !reads("Retour"));  // first back, then closed
    // A long list: every piece can be reached with the wheel.
    const std::vector<Text> shown = g_texts;
    for (const auto& x : shown) if (x.s == "Haut") { click(x.x + 20, x.y + 30); break; }
    std::map<std::string, int> seen;
    for (int i = 0; i < 40; ++i) { m.x = 900; m.y = 300; m.wheel = i ? -1 : 0; turn(); for (const auto& x : g_texts) if (x.s.rfind("Objet 5", 0) == 0) ++seen[x.s]; }
    CHECK(seen.size() == 40);
    m.escape = true; turn();
    for (int i = 0; i < 60; ++i) add(0x60000000u + uint32_t(i), W::Wardrobe, 1, -1, 0xA037E99Fu);   // and every hat in the pockets
    seen.clear();
    for (int r = 0; r < 20; ++r) { for (float y = 150; y < 450; y += 54) for (float x = 545; x < 759; x += 60) { go(x, y); for (const auto& z : g_texts) if (z.s.rfind("Objet 6", 0) == 0) ++seen[z.s]; } m.wheel = -1; turn(); }
    CHECK(seen.size() == 60);

    busy = true;
    click(100, 120); CHECK(did(""));                                                 // one thing after another
    busy = false;
    b.trunk.open = false; turn(); CHECK(!reads("Coffre"));
    screen::opened(b, true); turn(); CHECK(!reads("Sacs de butin") && !screen::bagsPage(false));
    for (int i = 0; i < 4000; ++i) {                                                 // anywhere, in any order: nothing breaks
        m.x = float(rand() % 1280); m.y = float(rand() % 720); m.wheel = rand() % 7 - 3;
        m.clicks = rand() % 2; m.ups = rand() % 2; m.down = rand() % 2; m.right = rand() % 9 == 0;
        b.trunk.open = (i / 50) % 2; busy = rand() % 9 == 0;
        turn();
    }
    printf("at most %d pictures in a frame\n", g_most);
    CHECK(g_most < 250);

    using input::wheelKeysIn;
    CHECK(wheelKeysIn("# LB = X\r\nA = Enter\r\nLB = A\r\nRB = F\r\n") == std::vector<int>{'A'});
    CHECK((wheelKeysIn("lb=Tab, A , Mouse4") == std::vector<int>{9, 'A'}));
    CHECK(wheelKeysIn("LB = none").empty() && wheelKeysIn("").empty() && wheelKeysIn("LBX = A").empty());
    CHECK(input::anyKey("Mouse4") == 5 && !input::anyKey("Mouse1") && input::anyKey("F2") == 0x71 && input::keyWords(5) == "Souris 4" && input::keyWords(0x20) == "Espace" && input::keyWords(0) == "Aucune");
    for (int k = 4; k < 255; ++k) if (k > 7) CHECK(input::anyKey(input::keyName(k)) == k || (k >= 0xA0 && k <= 0xA3));
    for (int k : {4, 5, 6, 0xA0, 0xA1, 0xA2, 0xA3}) CHECK(input::anyKey(input::keyName(k)) == k);
    CHECK(input::keyTaken(0x79) && input::keyTaken(0x76) && !input::keyTaken(0x71) && !input::keyTaken('R') && !input::keyTaken(5));
    CHECK(input::usedBy("Enabled = 1\nRB = F\nB = R, Ctrl, C\n", 'R') == "B" && input::usedBy("RB = F\n", 'F') == "RB" && input::usedBy("# X = P\n", 'P').empty());
    {   // food as the pockets show it
        g_svg.clear(); g_texts.clear();
        float fx = 20, fy = 20;
        for (const uint32_t c : foods()) { CHECK(photo::draw(c, kFoodSlot, fx + 4, fy + 12, 72, 60)); fx += 84; if (fx > 1190) { fx = 20; fy += 100; } }
        CHECK(photo::draw(0x12345678u, kFoodSlot, fx, fy, 72, 60));  // one that nobody knows
    }
    {   // The menu with the keys: mouse, keyboard, and what each asks for.
        using A = screen::KeyAsk;
        const std::vector<screen::KeyLine> rows = {{"Ouvrir l'inventaire", "A", "À maintenir. Comme la roue du jeu"}, {"Sacs de butin", "F", "Derrière un coffre ouvert. Sert aussi au jeu"}, {"Ranger la nourriture", "R", "Avec un produit en main. Sert aussi au jeu"}, {"Ouvrir ce menu", "F2", "", false, false}};
        input::Now k;
        const auto see = [&](int waiting = -1) { g_svg.clear(); g_texts.clear(); const A a = screen::keys(rows, waiting, "", k); k.key = k.clicks = k.right = 0; k.escape = false;
            const std::string svg = g_svg; const auto texts = g_texts; others([&] { screen::keys(rows, waiting, "", k); }); g_svg = svg; g_texts = texts; return a; };
        const float top = (720.f - (150 + 4 * 46)) / 2 + 72;
        k.x = 500; k.y = top + 46 + 10; see();
        k.clicks = 1; A a = see(); CHECK(a.what == A::Change && a.line == 1);
        k.right = 1; a = see(); CHECK(a.what == A::Clear && a.line == 1);
        k.key = 0x28; see(); k.key = 13; a = see(); CHECK(a.what == A::Change && a.line == 2);
        k.key = 0x2E; a = see(); CHECK(a.what == A::Clear && a.line == 2);
        k.key = 0x28; see(); k.key = 0x2E; a = see(); CHECK(a.what == A::Nothing);  // the menu's own key stays
        k.key = 0x28; see(); k.key = 13; a = see(); CHECK(a.what == A::Usual);
        k.key = 0x28; see(); k.key = 13; a = see(); CHECK(a.what == A::Close);
        k.escape = true; a = see(); CHECK(a.what == A::Close);
        k.key = 13; a = see(2); CHECK(a.what == A::Nothing && reads("Appuyez..."));
        k.x = 500; k.y = top + 2 * 46 + 10; see();
        if (argc > 1) if (FILE* f = fopen((std::string(argv[1]) + "/4-keys.html").c_str(), "w")) { fprintf(f, "<body style='margin:0;background:#345'><svg width=1280 height=720 font-family='Arial' font-weight='600'>%s</svg>", g_svg.c_str()); fclose(f); }
    }
    CHECK(input::keyCode("F7") == 0x76 && input::keyCode("0xDC") == 0xDC && input::keyCode("Num3") == 0x63 && input::keyCode("5") == '5' && !input::keyCode("nope") && !input::keyCode(""));
    {   // A bought gun can be hidden from the trunk, and shown again; one that is only in the trunk cannot.
        Bag was = b;
        auto& all = b.people[b.who].things;
        for (Thing& t : all) if (t.code == smg) { t.slot = kOwned; t.where = W::Stored; }
        for (Thing& t : all) if (t.code == 0x8A47693Cu) { t.slot = kOwned; t.where = W::Other; }
        Thing bar; bar.code = 0x891444F2u; bar.slot = kFoodSlot; bar.where = W::Hand; all.insert(all.begin(), bar);
        b.trunk.open = true;
        screen::opened(b); go(5, 5);
        CHECK(reads("1 arme cachée") && !reads("Comshot"));
        g_did.clear();
        for (float y = 130; y < 360; y += 66) for (float x : {880.f, 1140.f}) { right(x, y); if (g_did == "hide " + hex(smg)) { x = y = 9999; } }
        CHECK(did("hide " + hex(smg)));
        click(1190, 76); go(5, 5); CHECK(reads("Retour au coffre") && reads("Comshot"));
        click(880, 130); CHECK(did("show 8A47693C"));
        click(1190, 76); go(5, 5); CHECK(reads("1 arme cachée"));
        click(535, 109); go(5, 5); CHECK(reads("Objet")); click(545, 150); CHECK(did("use 891444F2"));
        b.trunk.open = false; screen::opened(b); click(1050, 658); CHECK(did("locker"));
        b.trunk.open = b.locker = true; screen::opened(b); go(5, 5);
        CHECK(reads("CASIER") && reads("Comshot") && reads("cachée") && !reads("SAC (F)") && !reads("butin"));
        g_did.clear();
        for (float y = 130; y < 690; y += 66) for (float x : {880.f, 1140.f}) { right(x, y); if (g_did == "show 8A47693C") { x = y = 9999; } }
        CHECK(did("show 8A47693C"));
        b = was;
    }
    for (const auto& s : left) printf("LEFT IN FRENCH %s\n", s.c_str());
    CHECK(left.empty());
    lang::use(lang::En);
    CHECK(lang::tr("KEVLAR : Milk-shake : dans les poches.") == "KEVLAR: Milk-shake: in your pockets." && lang::tr("Tenue 3 gardée.") == "Outfit 3 saved." && lang::tr("Tenue de plongée") == "Tenue de plongée" && lang::key("Haut") == "Up" && lang::tr("Haut") == "Top");
    CHECK(lang::tr("F sert déjà à : Ranger la nourriture.") == "F is already used for: Store food." && lang::tr("Milk-shake : clic pour boire") == "Milk-shake: click to drink");
    lang::use(lang::Fr);
    printf("%d checks of the screen passed\n", g_checks);
}
