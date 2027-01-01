#include "things.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace kv {
namespace {
const Info kInfo[] = {
#include "names.inc"
};
std::string quoted(const char* s) {
    std::string o = "\"";
    for (; *s; ++s) {
        const unsigned char c = static_cast<unsigned char>(*s);
        if (c == '"' || c == '\\') (o += '\\') += char(c);
        else if (c == '<') o += "\\u003c";  // the page is a script: no end tag may come from a name
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += char(c);
    }
    return o + '"';
}
std::string one(const Thing& t) {
    const Info* i = info(t.code);
    char code[16];
    snprintf(code, sizeof code, "%08X", unsigned(t.code));
    std::string o = std::string("{\"code\":\"") + code + "\",\"name\":" + (i ? quoted(i->name) : std::string("\"Objet ") + code + "\"");
    o += std::string(",\"kind\":") + quoted(i ? i->kind : "unknown") + ",\"picture\":" + quoted(i ? i->picture : "box");
    o += ",\"w\":" + std::to_string(cellsAcross(t.code)) + ",\"h\":" + std::to_string(cellsDown(t.code)) + ",\"count\":" + std::to_string(t.count);
    o += std::string(",\"where\":\"") + whereName(t.where) + "\"";
    if (t.ammo >= 0) o += ",\"ammo\":" + std::to_string(t.ammo);
    snprintf(code, sizeof code, "%08X", unsigned(t.slot));
    return o + ",\"slot\":\"" + code + "\"}";
}
std::string sacks(const std::vector<Sack>& all) {
    std::string o = "[";
    for (const Sack& s : all) {
        o += std::string(o.size() > 1 ? ",\n" : "\n") + "{\"full\":" + std::to_string(s.full) + ",\"loot\":[";
        for (size_t i = 0; i < s.loot.size(); ++i) o += (i ? "," : "") + one(s.loot[i]);
        o += "]}";
    }
    return o + "]";
}
}  // namespace

const Info* info(uint32_t code) {
    const auto it = std::lower_bound(std::begin(kInfo), std::end(kInfo), code, [](const Info& a, uint32_t v) { return a.code < v; });
    return it != std::end(kInfo) && it->code == code ? it : nullptr;
}
const char* whereName(Where w) {
    static const char* const kNames[] = {"hand", "carried", "stored", "worn", "wardrobe", "pockets", "tools", "other"};
    return kNames[int(w)];
}
const char* partKind(char k) { return k == 'o' ? "Viseur" : k == 'm' ? "Canon" : k == 'l' ? "Lampe" : k == 'f' ? "Poignée" : "Chargeur"; }
bool same(const Bag& a, const Bag& b) { return toScript(a) == toScript(b); }

std::string toScript(const Bag& bag) {
    std::string o = "window.KEVLAR_GAME = {\"format\":\"kevlar-game\",\"version\":2,\"who\":" + std::to_string(bag.who) + ",\"cash\":" + std::to_string(bag.cash) + ",\"people\":[";
    for (int p = 0; p < 2; ++p) {
        o += p ? ",\n{\"name\":\"Lucia\",\"things\":[" : "\n{\"name\":\"Jason\",\"things\":[";
        bool first = true;
        for (const Thing& t : bag.people[p].things) {
            o += first ? "\n" : ",\n";
            first = false;
            o += one(t);
        }
        o += "],\"stock\":[";
        for (size_t i = 0; i < bag.people[p].stock.size(); ++i) o += (i ? "," : "") + one(bag.people[p].stock[i]);
        o += "],\"sacks\":" + sacks(bag.people[p].sacks) + "}";
    }
    o += std::string("],\n\"trunk\":{\"open\":") + (bag.trunk.open ? "true" : "false") + ",\"places\":" + std::to_string(bag.trunk.places) + ",\"sacks\":" + sacks(bag.trunk.sacks) + ",\"extra\":[";
    for (size_t i = 0; i < bag.trunk.extra.size(); ++i) o += (i ? ",\n" : "\n") + one(bag.trunk.extra[i]);
    o += "]}};\n";
    return o;
}

// The share of a bag that one piece takes, in ten-thousandths. Measured by NaveeleaL (Merge Da Bags, MIT), from Smart Trunk.
int fullness(const std::vector<Thing>& loot) {
    static constexpr struct { uint32_t code; int size; } kSize[] = {
        {0x8F9D8CFAu, 800}, {0xBEFB879Fu, 800}, {0x961EDE90u, 190}, {0xF0C21B48u, 190}, {0x8F07F1C7u, 190}, {0xC7E59BACu, 300}, {0xE60D02F5u, 1250}, {0xC4068DE5u, 625},
        {0x446B2FFDu, 800}, {0xED5FEE9Fu, 800}, {0x0E75D177u, 500}, {0x20B875FCu, 1000}, {0x38AA25DFu, 500}, {0x4D394EFDu, 500}, {0xFAEF2A6Au, 500}, {0x2344AD8Cu, 500}};
    long long sum = 0;
    for (const Thing& t : loot) {
        const auto it = std::find_if(std::begin(kSize), std::end(kSize), [&](const auto& s) { return s.code == t.code; });
        if (it == std::end(kSize)) return -1;
        sum += (long long)it->size * t.count;
    }
    return int(std::min(100ll, (sum + 50) / 100));
}
bool smoked(uint32_t code) {
    for (const uint32_t c : {0x3C9C3511u, 0x2C9435B6u, 0xA1DE5A95u, 0xDBECA8C0u, 0x38586BE1u, 0x06210773u}) if (c == code) return true;  // cigarettes, cigar, joint, vape, manifesticks
    return false;
}
bool helmet(uint32_t code) { const Info* i = info(code); return i && !strcmp(i->picture, "helmet"); }
std::vector<uint32_t> foods() { std::vector<uint32_t> v; for (const Info& i : kInfo) if (!strcmp(i.kind, "consumable")) v.push_back(i.code); return v; }
bool usable(const Thing& t) {
    if (t.slot == kFoodSlot) return true;
    const Info* i = info(t.code);
    return i && (!strcmp(i->kind, "medical") || !strcmp(i->kind, "tool") || !strcmp(i->kind, "consumable") || !strcmp(i->kind, "throwable"));
}

int cellsAcross(uint32_t code) { const Info* i = info(code); return i ? i->w : 1; }
int cellsDown(uint32_t code) { const Info* i = info(code); return i ? i->h : 1; }

std::vector<Spot> pack(const std::vector<Thing>& things, const std::vector<int>& which, int columns) {
    std::vector<int> order = which;
    const auto area = [&](int i) { return cellsAcross(things[size_t(i)].code) * cellsDown(things[size_t(i)].code); };
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return area(a) > area(b); });
    std::vector<std::vector<bool>> taken;
    std::vector<Spot> out;
    for (const int i : order) {
        const int w = std::min(cellsAcross(things[size_t(i)].code), columns), h = cellsDown(things[size_t(i)].code);
        for (int y = 0, done = 0; !done; ++y) {
            while (int(taken.size()) < y + h) taken.emplace_back(size_t(columns), false);
            for (int x = 0; x + w <= columns && !done; ++x) {
                bool room = true;
                for (int dy = 0; dy < h && room; ++dy) for (int dx = 0; dx < w && room; ++dx) room = !taken[size_t(y + dy)][size_t(x + dx)];
                if (!room) continue;
                for (int dy = 0; dy < h; ++dy) for (int dx = 0; dx < w; ++dx) taken[size_t(y + dy)][size_t(x + dx)] = true;
                out.push_back({i, x, y, w, h});
                done = 1;
            }
        }
    }
    return out;
}
}  // namespace kv
