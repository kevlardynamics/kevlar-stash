#include "photo.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>

#include "art.h"
#include "db.h"
#include "things.h"

namespace kv::photo {
namespace {
namespace fs = std::filesystem;
struct Photo { int id = -1; float w = 1, h = 1; };
fs::path g_folder;
std::map<std::string, Photo> g_known;

struct Pair { uint32_t code; const char* name; };
// Those with a shape of their own. The others go by their kind.
constexpr Pair kThings[] = {
    {0x298D4E30u, "m4"}, {0xD20C3144u, "carbine"}, {0xE685E32Fu, "pump"}, {0x77080F3Eu, "wood-rifle"}, {0x5694B416u, "lever"}, {0x5DD5E66Du, "ak"}, {0x01B42DD9u, "folding"}, {0xB371B958u, "carbine"},
    {0x9B877501u, "smg"}, {0xEDDA1BF8u, "machine-pistol"}, {0x5EA6E528u, "uzi"}, {0x241C85A2u, "uzi"}, {0x78F78BADu, "compact"}, {0x42A2194Au, "tube"},
    {0x218CBD7Du, "semi"}, {0xA4C51AAEu, "semi"}, {0xF6A49C8Cu, "double"}, {0x6EE185ACu, "double"}, {0xDD26FA33u, "sawed"}, {0x62315124u, "drum"}, {0x8A47693Cu, "pump"},
    {0xF238661Cu, "hunting"}, {0x73C0E6BDu, "hunting"}, {0x13A8DC79u, "hunting"}, {0x3DB03763u, "sniper"}, {0x7115D13Au, "gl"}, {0x1FEF3CBDu, "rocket"}, {0x5DDF8E20u, "rocket"}, {0xE33BF980u, "pump"},
    {0x63701876u, "p1911"}, {0x29EB8AE0u, "cannon"}, {0xB0942FB7u, "snub"}, {0x796A1F2Au, "western"}, {0x82ACE2D4u, "flashbang"},
    {0x2D06662Eu, "zombix"}, {0x3C9C3511u, "cigarettes"}, {0x2C9435B6u, "cigar"}, {0xA1DE5A95u, "joint"}, {0x3ADCAB33u, "pills"}, {0x11B52F05u, "injector"}, {0xBFD0C5C4u, "ammo"}, {0xEBA4BBDEu, "torch"}, {0xA120AF7Bu, "binoculars"},
    {0xC7B2D735u, "screwdriver"}, {0x4585125Au, "grinder"}, {0xCBBC1170u, "radio"}, {0xEE916660u, "gluegun"}, {0x80718941u, "key"}, {0x5595784Fu, "gloves"}, {0x8C703474u, "duffel"}, {0x970D49AEu, "duffel"}};
constexpr struct { const char* picture; const char* name; } kKinds[] = {
    {"rifle", "carbine"}, {"smg", "smg"}, {"shotgun", "pump"}, {"sniper", "sniper"}, {"mg", "mg"}, {"launcher", "rocket"}, {"pistol", "pistol"}, {"revolver", "revolver"},
    {"knife", "knife"}, {"grenade", "frag"}, {"c4", "c4"}, {"binoculars", "binoculars"}, {"flashlight", "torch"}, {"lure", "lure"},
    {"duffel", "duffel"}, {"cash", "cash"}, {"gem", "gem"}};
// Clothes: a word in the name, for a slot; then what stands for the slot.
struct Word { uint32_t slot; const char* word; const char* name; };
constexpr uint32_t kHat = 0xA037E99Fu, kGlasses = 0x671DF70Du, kArmour = 0x9FD13851u, kJacket = 0x106D71BAu, kSweat = 0x022BD537u, kTop = 0x025DD593u, kShirt = 0xF3C4B861u, kVest = 0xF3D6B88Du, kLegs = 0x7B3AF719u, kShoes = 0x85FC2386u,
                   kSocks = 0x74B680FBu, kWatch = 0x01ADD2EEu, kRing = 0x259C49AFu;
constexpr Word kWords[] = {
    {kHat, "helmet", "helmet"}, {kHat, "trucker", "trucker"}, {kHat, "mesh", "trucker"}, {kHat, "snapback", "snapback"}, {kHat, "flat", "snapback"}, {kHat, "beanie", "beanie"}, {kHat, "bucket", "bucket"}, {kHat, "boonie", "bucket"}, {kHat, "cowboy", "cowboy"},
    {kHat, "western", "cowboy"}, {kHat, "fedora", "fedora"}, {kHat, "straw", "straw"}, {kHat, "sun hat", "straw"}, {kHat, "", "cap"},
    {kGlasses, "square", "square"}, {kGlasses, "wayf", "square"}, {kGlasses, "round", "round"}, {kGlasses, "", "aviator"}, {kArmour, "", "vest"},
    {kJacket, "denim", "denim"}, {kJacket, "bomber", "bomber"}, {kJacket, "leather", "biker"}, {kJacket, "biker", "biker"}, {kJacket, "varsity", "varsity"}, {kJacket, "letterman", "varsity"}, {kJacket, "blazer", "suit"}, {kJacket, "suit", "suit"},
    {kJacket, "windbreaker", "windbreaker"}, {kJacket, "track", "windbreaker"}, {kJacket, "zip", "ziphoodie"}, {kJacket, "hood", "hoodie"}, {kJacket, "shirt", "flannel"}, {kJacket, "", "jacket"},
    {kSweat, "zip", "ziphoodie"}, {kSweat, "hood", "hoodie"}, {kSweat, "sweater", "sweater"}, {kSweat, "knit", "sweater"}, {kSweat, "capuche", "hoodie"}, {kSweat, "pull", "sweater"}, {kSweat, "", "sweat"},
    {kTop, "bra", "crop"}, {kTop, "crop", "crop"}, {kTop, "tube", "crop"}, {kTop, "bikini", "crop"}, {kTop, "tank", "tank"}, {kTop, "sleeveless", "tank"}, {kTop, "singlet", "tank"}, {kTop, "vest", "tank"}, {kTop, "long sleeve", "longsleeve"}, {kTop, "longsleeve", "longsleeve"}, {kTop, "polo", "polo"},
    {kTop, "flannel", "flannel"}, {kTop, "plaid", "flannel"}, {kTop, "hawaiian", "hawaiian"}, {kTop, "floral", "hawaiian"}, {kTop, "dress shirt", "dressshirt"}, {kTop, "dress", "dress"}, {kTop, "button", "shirt"}, {kTop, "camp", "shirt"}, {kTop, "jersey", "tee"}, {kTop, "fitted", "fitted"}, {kTop, "baby tee", "fitted"}, {kTop, "débardeur", "tank"}, {kTop, "chemise", "shirt"}, {kTop, "", "tee"},
    {kShirt, "flannel", "flannel"}, {kShirt, "plaid", "flannel"}, {kShirt, "hawaiian", "hawaiian"}, {kShirt, "floral", "hawaiian"}, {kShirt, "dress", "dressshirt"}, {kShirt, "polo", "polo"}, {kShirt, "", "shirt"},
    {kLegs, "mini", "miniskirt"}, {kLegs, "skirt", "skirt"}, {kLegs, "denim short", "denimshorts"}, {kLegs, "jean short", "denimshorts"}, {kLegs, "jorts", "denimshorts"}, {kLegs, "short", "shorts"}, {kLegs, "legging", "leggings"}, {kLegs, "jogger", "jogger"}, {kLegs, "sweatpant", "jogger"}, {kLegs, "track", "jogger"}, {kLegs, "cargo", "cargo"},
    {kLegs, "chino", "chino"}, {kLegs, "slack", "chino"}, {kLegs, "trouser", "chino"}, {kLegs, "skinny", "skinny"}, {kLegs, "baggy", "baggy"}, {kLegs, "wide", "baggy"}, {kLegs, "jupe", "skirt"}, {kLegs, "survêt", "jogger"}, {kLegs, "", "jeans"},
    {kShoes, "heeled sandal", "heel"}, {kShoes, "heel", "heel"}, {kShoes, "pump", "heel"}, {kShoes, "slide", "slide"}, {kShoes, "flip", "slide"}, {kShoes, "sandal", "sandal"}, {kShoes, "cowboy", "cowboyboot"}, {kShoes, "western", "cowboyboot"}, {kShoes, "combat", "combatboot"}, {kShoes, "tactical", "combatboot"}, {kShoes, "hik", "hikingboot"}, {kShoes, "ankle", "ankleboot"},
    {kShoes, "boot", "workboot"}, {kShoes, "oxford", "oxford"}, {kShoes, "loafer", "oxford"}, {kShoes, "derby", "oxford"}, {kShoes, "canvas", "canvas"}, {kShoes, "high", "hightop"}, {kShoes, "running", "running"}, {kShoes, "sandale", "sandal"}, {kShoes, "talon", "heel"}, {kShoes, "botte", "workboot"}, {kShoes, "", "sneaker"},
    {kSocks, "", "socks"}, {kWatch, "digital", "digitalwatch"}, {kWatch, "leather", "leatherwatch"}, {kWatch, "", "watch"}, {kRing, "", "ring"}};
// The colours some clothes are there in. The one that is named first counts.
constexpr struct { const char* word; const char* name; } kColours[] = {
    {"black", "black"}, {"onyx", "black"}, {"white", "white"}, {"cream", "white"}, {"ivory", "white"}, {"gray", "grey"}, {"grey", "grey"}, {"charcoal", "grey"}, {"silver", "grey"}, {"heather", "grey"}, {"navy", "navy"}, {"indigo", "navy"}, {"blue", "blue"}, {"teal", "blue"}, {"aqua", "blue"}, {"turquoise", "blue"},
    {"red", "red"}, {"crimson", "red"}, {"burgundy", "red"}, {"maroon", "red"}, {"green", "green"}, {"olive", "green"}, {"mint", "green"}, {"fern", "green"}, {"camo", "green"}, {"brown", "brown"}, {"chocolate", "brown"}, {"rust", "brown"}, {"tan", "beige"}, {"beige", "beige"}, {"khaki", "beige"}, {"sand", "beige"},
    {"yellow", "yellow"}, {"gold", "yellow"}, {"mustard", "yellow"}, {"orange", "orange"}, {"coral", "orange"}, {"pink", "pink"}, {"rose", "pink"}, {"purple", "purple"}, {"noir", "black"}, {"blanc", "white"}, {"gris", "grey"}, {"bleu", "blue"}, {"rouge", "red"}, {"vert", "green"}, {"marron", "brown"}, {"brun", "brown"}, {"sable", "beige"}, {"jaune", "yellow"}, {"violet", "purple"}, {"violet", "purple"}, {"lavender", "purple"}};

// Food and drinks: by a word in the name, ours or the game's own (in French on a French game), the closer one first.
constexpr struct { const char* word; const char* name; } kFood[] = {
    {"patriot 6", "sixpack-blue"}, {"logger 6", "sixpack-yellow"}, {"lavazas 6", "sixpack-red"}, {"pindayho 6", "sixpack-green"}, {"barracho 6", "sixpack-orange"}, {"pißwasser 6", "sixpack-white"}, {"6-pack", "sixpack"}, {"pack de 6", "sixpack"}, {"pack de six", "sixpack"}, {"6 pack", "sixpack"},
    {"flaming", "chips-red"}, {"phat chips", "chips-yellow"}, {"bocadillo", "chips-orange"}, {"quads", "chips-blue"}, {"angel-o", "chips-white"}, {"maize", "chips-yellow"}, {"maïs", "chips-yellow"}, {"nacho", "nachos"}, {"chips", "chips-red"}, {"crisps", "chips-red"}, {"popcorn", "popcorn"}, {"pop-corn", "popcorn"},
    {"candybox", "chocolate"}, {"barre chocolat", "chocolate"}, {"barre de chocolat", "chocolate"}, {"meteorite", "bar-navy"}, {"fuel tank", "bar-orange"}, {"throb", "bar-purple"}, {"granola", "bar-green"}, {"protein bar", "bar-orange"}, {"barre", "bar-orange"}, {"céréales", "muesli"}, {"muesli", "muesli"}, {"chocolate bar", "chocolate"},
    {"milk-shake", "milkshake"}, {"milkshake", "milkshake"}, {"milk shake", "milkshake"}, {"frapp", "milkshake"}, {"berry smoothie", "smoothie-purple"}, {"green smoothie", "smoothie-green"}, {"smoothie", "smoothie-pink"}, {"protein shake", "smoothie-beige"}, {"shaker", "smoothie-beige"},
    {"sprunk fuel", "energy-green"}, {"sprunk", "can-green"}, {"ecola", "can-red"}, {"e-cola", "can-red"}, {"fizzazz", "can-purple"}, {"enigma", "can-navy"}, {"cbd", "can-beige"}, {"médaillon", "can-blue"}, {"medaillon", "can-blue"}, {"energy", "energy-blue"}, {"énergi", "energy-blue"}, {"soda bottle", "sodabottle"}, {"bouteille de soda", "sodabottle"},
    {"root beer", "softdrink"}, {"can", "can-yellow"}, {"canette", "can-red"}, {"patriot", "can-blue"}, {"logger", "can-yellow"}, {"lavazas", "beer-red"}, {"pindayho", "beer-green"}, {"barracho", "beer-orange"}, {"stronzo", "beer-yellow"}, {"dreich", "beer-blue"}, {"pißwasser", "beer-white"}, {"pisswasser", "beer-white"}, {"beer", "beer"}, {"bière", "beer"}, {"pilsner", "beer"},
    {"whisk", "whiskey"}, {"bourbon", "whiskey"}, {"rhum", "whiskey"}, {"rum", "whiskey"}, {"tequila", "whiskey"}, {"vodka", "water"}, {"champagne", "champagne"}, {"harlot", "wine"}, {"wine", "wine"}, {"vin", "wine"}, {"cocktail", "cocktail"},
    {"hot sauce", "sauce"}, {"sauce", "sauce"}, {"coffee grounds", "coffeebag"}, {"café moulu", "coffeebag"}, {"cappuccino", "coffee"}, {"coffee", "coffee"}, {"café", "coffee"}, {"expresso", "coffee"}, {"latte", "coffee"}, {"chocolat chaud", "coffee"},
    {"water", "water"}, {"eau", "water"}, {"juice", "juice"}, {"jus", "juice"}, {"milk chocolate", "chocolate"}, {"milk", "milk"}, {"lait", "milk"}, {"soda", "softdrink"}, {"cola", "can-red"}, {"boisson", "softdrink"}, {"gobelet", "softdrink"},
    {"hot dog", "hotdog"}, {"hot-dog", "hotdog"}, {"hotdog", "hotdog"}, {"burger", "burger"}, {"prairie", "burger"}, {"sandwich", "sandwich"}, {"sub", "sub"}, {"frite", "fries"}, {"fries", "fries"}, {"pizza", "pizza"}, {"taco", "taco"}, {"burrito", "quesadilla"}, {"quesadilla", "quesadilla"}, {"empanada", "empanada"}, {"poulet", "chicken"}, {"chicken", "chicken"},
    {"mac and cheese", "noodles"}, {"macaroni", "noodles"}, {"nouille", "noodles"}, {"noodle", "noodles"}, {"ramen", "noodles"}, {"pasta", "pasta"}, {"pâtes", "pasta"}, {"sushi", "sushi"}, {"raw meat", "meat"}, {"steak", "meat"}, {"viande", "meat"},
    {"donut", "donut"}, {"beignet", "donut"}, {"bun", "bun"}, {"croissant", "croissant"}, {"bagel", "bagel"}, {"muffin", "muffin"}, {"cookie", "cookie"}, {"brownie", "brownie"}, {"churro", "churro"}, {"pancake", "pancakes"}, {"glace", "icecream"}, {"ice cream", "icecream"}, {"chocolat", "chocolate"},
    {"strawberry", "strawberry"}, {"fraise", "strawberry"}, {"apple", "apple"}, {"pomme", "apple"}, {"banan", "banana"}, {"orange", "orange"}, {"bar", "bar-orange"}};
// The same kind of clothes, cut for him and for her.
constexpr Pair kCut[] = {{0, "crop tee"}, {0, "fitted tee"}, {0, "tank tee"}, {0, "leggings jogger"}, {0, "heel oxford"}, {0, "skinny jeans"},
                         {1, "tee fitted"}, {1, "jeans skinny"}, {1, "hoodie ziphoodie"}, {1, "jacket biker"}, {1, "sneaker canvas"}, {1, "running canvas"}, {1, "jogger leggings"}, {1, "shorts denimshorts"}, {1, "workboot ankleboot"}, {1, "aviator square"},
                         {1, "watch leatherwatch"}, {1, "polo fitted"}, {1, "oxford heel"}, {1, "chino skinny"}};
bool g_woman = false;
std::string cut(const std::string& name, bool woman) {
    for (const Pair& p : kCut) {
        const std::string both = p.name;
        const size_t gap = both.find(' ');
        if ((p.code == 1) == woman && both.compare(0, gap, name) == 0) return both.substr(gap + 1);
    }
    return name;
}
std::string lower(const char* s) { std::string o = s; for (char& c : o) if (c >= 'A' && c <= 'Z') c = char(c + 32); return o; }
std::string colourOf(const std::string& name) {  // "Baseball Cap (Fern Green)": what is in the brackets
    const size_t a = name.rfind('(');
    if (a == std::string::npos) return "";
    size_t first = std::string::npos;
    const char* is = "";
    for (const auto& c : kColours)
        for (size_t at = name.find(c.word, a); at != std::string::npos; at = name.find(c.word, at + 1)) {
            const char before = name[at - 1];  // a word of its own: no "red" in "layered"
            if (before >= 'a' && before <= 'z') continue;
            if (at < first) { first = at; is = c.name; }
            break;
        }
    return is;
}
Photo load(const std::string& name) {
    const fs::path file = g_folder / (name + ".png");
    unsigned char b[24] = {};
    std::ifstream f(file, std::ios::binary);
    if (!f.read(reinterpret_cast<char*>(b), sizeof b) || memcmp(b, "\x89PNG\r\n\x1a\n", 8) != 0) return {};
    const auto number = [&](int at) { return float(b[at] << 24 | b[at + 1] << 16 | b[at + 2] << 8 | b[at + 3]); };
    Photo p{-1, number(16), number(20)};
    if (p.w >= 1 && p.h >= 1) p.id = art::file(file.wstring());
    return p;
}
}  // namespace

void of(bool woman) { g_woman = woman; }
std::string foodName(const std::string& called) {
    const std::string name = lower(called.c_str());
    const auto letter = [](unsigned char c) { return (c >= 'a' && c <= 'z') || c >= 0x80; };
    for (const auto& f : kFood)
        for (size_t at = name.find(f.word); at != std::string::npos; at = name.find(f.word, at + 1)) {
            if (at && letter(static_cast<unsigned char>(name[at - 1]))) continue;  // the beginning of a word
            const size_t n = strlen(f.word), end = at + n;
            if (n <= 3 && end < name.size() && letter(static_cast<unsigned char>(name[end])) && name[end] != 's') continue;  // a short one: the whole word
            return std::string("food-") + f.name;
        }
    return "";
}
uint32_t beerOf(const std::string& called) {
    constexpr struct { const char* pack; uint32_t beer; } kPacks[] = {{"food-sixpack-blue", 0x367DE062u}, {"food-sixpack-yellow", 0x1B00D542u}, {"food-sixpack-red", 0xA8B4C17Au}, {"food-sixpack-green", 0x644970A6u},
                                                                      {"food-sixpack-orange", 0x9A004546u}, {"food-sixpack-white", 0x6CE9804Cu}, {"food-sixpack", 0xF6267653u}};
    const std::string n = foodName(called);
    for (const auto& p : kPacks) if (n == p.pack) return p.beer;
    return 0;
}
bool drinkName(const std::string& called) {
    const std::string n = foodName(called);
    for (const char* k : {"food-beer", "food-can-", "food-energy", "food-sodabottle", "food-softdrink", "food-water", "food-juice", "food-smoothie", "food-wine", "food-champagne", "food-whiskey", "food-cocktail"}) if (n.rfind(k, 0) == 0) return true;
    return n == "food-milk" || n == "food-milkshake" || n == "food-coffee";
}
std::vector<std::string> names(uint32_t code, uint32_t slot, bool woman) {
    std::vector<std::string> v;
    if (const Info* f = info(code); slot == kFoodSlot || (!slot && f && !strcmp(f->kind, "consumable"))) {
        char own[24];
        snprintf(own, sizeof own, "food-%08X", unsigned(code));  // one's own picture of it
        v.push_back(own);
        for (const std::string& called : {f ? std::string(f->name) : std::string(), dp::db::of(code).name})
            if (const std::string is = called.empty() || called == "No name" ? "" : foodName(called); !is.empty()) {
                v.push_back(is);
                if (const size_t dash = is.find('-', 5); dash != std::string::npos) v.push_back(is.substr(0, dash));
            }
        v.push_back("food");  // better than an empty cell
        return v;
    }
    if (!slot) {  // this very gun, photographed in the gun shop
        char own[20];
        snprintf(own, sizeof own, "gun-%08X", unsigned(code));
        v.push_back(own);
    }
    for (const Pair& p : kThings) if (p.code == code) v.push_back(p.name);
    const Info* i = info(code);
    std::string said;  // what the lists do not know: by the game's own words
    if (!i && slot) { const auto& d = dp::db::of(code); said = lower((d.name + " (" + d.variant + ")").c_str()); }
    for (const Word& w : kWords) {
        if (w.slot != slot) continue;
        const std::string name = i ? lower(i->name) : said;
        const bool picked = slot == kHat && helmet(code) ? !strcmp(w.word, "helmet") : name.find(w.word) != std::string::npos;
        if (!picked) continue;
        if (const std::string c = colourOf(name); !c.empty()) v.push_back(cut(w.name, woman) + "-" + c);
        v.push_back(cut(w.name, woman));
        return v;
    }
    if (i && !slot) for (const auto& k : kKinds) if (!strcmp(k.picture, i->picture)) v.push_back(k.name);
    return v;
}
void folder(const fs::path& images) { g_folder = images; g_known.clear(); }
bool show(const char* n, float x, float y, float w, float h) {
    if (g_folder.empty()) return false;
    auto p = g_known.find(n);
    if (p == g_known.end()) p = g_known.emplace(n, load(n)).first;
    if (p->second.id < 0) return false;
    const float k = std::min(w / p->second.w, h / p->second.h), a = p->second.w * k, b = p->second.h * k;
    art::image(p->second.id, x + (w - a) / 2, y + (h - b) / 2, a, b);
    return true;
}
// Every bag of loot looks the same here; the game has several codes for them.
bool bag(float x, float y, float w, float h) { return show("duffel", x, y, w, h); }
bool draw(uint32_t code, uint32_t slot, float x, float y, float w, float h) {
    if (g_folder.empty()) return false;
    static std::map<std::pair<uint32_t, uint32_t>, std::vector<std::string>> known[2];
    auto& named = known[g_woman];
    auto it = named.find({code, slot});
    if (it == named.end()) it = named.emplace(std::pair{code, slot}, names(code, slot, g_woman)).first;
    for (const std::string& n : it->second) if (show(n.c_str(), x, y, w, h)) return true;
    return false;
}
}  // namespace kv::photo
