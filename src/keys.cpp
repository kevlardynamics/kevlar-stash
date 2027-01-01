// Which keys open the weapon wheel: read from the file in which Tequila keeps them. No Windows calls: tested on any computer.
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include "input.h"

namespace input {
int keyCode(std::string n) {
    n.erase(std::remove_if(n.begin(), n.end(), [](unsigned char c) { return std::isspace(c); }), n.end());
    for (char& c : n) c = char(std::toupper(static_cast<unsigned char>(c)));
    if (n.size() == 1 && (std::isalpha(static_cast<unsigned char>(n[0])) || std::isdigit(static_cast<unsigned char>(n[0])))) return n[0];
    if (n.rfind("0X", 0) == 0) { const long v = std::strtol(n.c_str(), nullptr, 16); return v > 7 && v < 255 ? int(v) : 0; }
    if (n.size() >= 2 && n[0] == 'F' && std::isdigit(static_cast<unsigned char>(n[1]))) { const int v = std::atoi(n.c_str() + 1); return v >= 1 && v <= 12 ? 0x6F + v : 0; }
    if (n.rfind("NUM", 0) == 0 && n.size() == 4 && std::isdigit(static_cast<unsigned char>(n[3]))) return 0x60 + n[3] - '0';
    static const struct { const char* name; int vk; } kNames[] = {{"TAB", 9}, {"ENTER", 13}, {"CAPSLOCK", 0x14}, {"SPACE", 0x20}, {"BACKSPACE", 8}, {"SHIFT", 0xA0}, {"LSHIFT", 0xA0}, {"RSHIFT", 0xA1},
        {"CTRL", 0xA2}, {"LCTRL", 0xA2}, {"RCTRL", 0xA3}, {"PAGEUP", 0x21}, {"PAGEDOWN", 0x22}, {"END", 0x23}, {"HOME", 0x24}, {"LEFT", 0x25}, {"UP", 0x26}, {"RIGHT", 0x27}, {"DOWN", 0x28}, {"INSERT", 0x2D},
        {"DELETE", 0x2E}, {"SEMICOLON", 0xBA}, {"EQUALS", 0xBB}, {"COMMA", 0xBC}, {"MINUS", 0xBD}, {"PERIOD", 0xBE}, {"SLASH", 0xBF}, {"GRAVE", 0xC0}, {"LBRACKET", 0xDB}, {"BACKSLASH", 0xDC}, {"RBRACKET", 0xDD}, {"QUOTE", 0xDE}};
    for (const auto& k : kNames) if (n == k.name) return k.vk;
    return 0;  // the mouse's buttons too: a wheel on one of them stays the game's
}
int anyKey(const std::string& name) {
    if (name.size() == 6) for (int b = 3; b <= 5; ++b) if (name == "Mouse" + std::to_string(b)) return b + 1;
    return keyCode(name);
}
namespace {
constexpr struct { int vk; const char *name, *words; } kWords[] = {{4, "Mouse3", "Clic molette"}, {5, "Mouse4", "Souris 4"}, {6, "Mouse5", "Souris 5"}, {9, "Tab", "Tab"}, {13, "Enter", "Entrée"}, {0x14, "CapsLock", "Verr. maj"}, {0x20, "Space", "Espace"},
    {8, "Backspace", "Retour"}, {0xA0, "LShift", "Maj gauche"}, {0xA1, "RShift", "Maj droite"}, {0xA2, "LCtrl", "Ctrl gauche"}, {0xA3, "RCtrl", "Ctrl droit"}, {0x21, "PageUp", "Page haut"}, {0x22, "PageDown", "Page bas"},
    {0x23, "End", "Fin"}, {0x24, "Home", "Début"}, {0x25, "Left", "Gauche"}, {0x26, "Up", "Haut"}, {0x27, "Right", "Droite"}, {0x28, "Down", "Bas"}, {0x2D, "Insert", "Inser"}, {0x2E, "Delete", "Suppr"}};
}
std::string keyName(int vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, char(vk));
    if (vk >= 0x70 && vk <= 0x7B) return "F" + std::to_string(vk - 0x6F);
    if (vk >= 0x60 && vk <= 0x69) return "Num" + std::to_string(vk - 0x60);
    for (const auto& k : kWords) if (k.vk == vk) return k.name;
    constexpr char hex[] = "0123456789ABCDEF";
    return std::string("0x") + hex[vk >> 4 & 15] + hex[vk & 15];
}
std::string keyWords(int vk) {
    if (!vk) return "Aucune";
    for (const auto& k : kWords) if (k.vk == vk) return k.words;
    const std::string n = keyName(vk);
    return n.rfind("Num", 0) == 0 ? "Pavé " + n.substr(3) : n.rfind("0x", 0) == 0 ? "Touche " + n.substr(2) : n;
}
bool keyTaken(int vk) {
    for (const int k : {1, 2, 0x1B, 0x12, 0xA4, 0xA5, 0x5B, 0x5C, 0x5D, 0x2C, 0x23, 0x2D, 0x70, 0x72, 0x73, 0x74, 0x75, 0x76, 0x78, 0x79, 0x7A, 0x7B}) if (k == vk) return true;  // F1, F3 to F7, F9 to F12, End, Insert
    return vk <= 0 || vk > 254 || (vk >= 0xAD && vk <= 0xB7);
}
std::string usedBy(const std::string& text, int vk) {
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        line = line.substr(0, line.find('#'));
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string name = line.substr(0, eq);
        name.erase(std::remove_if(name.begin(), name.end(), [](unsigned char c) { return std::isspace(c); }), name.end());
        for (const char* no : {"Enabled", "NativeAim", "InvertY", "MenuMouse", "KeyboardDriving", "NativeActions", "AutoPadLayout", "WheelWeaponSwitch"}) if (name == no) name.clear();
        for (size_t a = eq + 1; a <= line.size() && !name.empty();) {
            size_t b = line.find(',', a);
            if (b == std::string::npos) b = line.size();
            std::string k = line.substr(a, b - a);
            k.erase(std::remove_if(k.begin(), k.end(), [](unsigned char c) { return std::isspace(c); }), k.end());
            if (anyKey(k) == vk) return name;
            a = b + 1;
        }
    }
    return "";
}
std::vector<int> wheelKeysIn(const std::string& text) {
    std::vector<int> keys;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        line = line.substr(0, line.find('#'));
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string name = line.substr(0, eq);
        name.erase(std::remove_if(name.begin(), name.end(), [](unsigned char c) { return std::isspace(c); }), name.end());
        for (char& c : name) c = char(std::toupper(static_cast<unsigned char>(c)));
        if (name != "LB") continue;
        keys.clear();  // the last line counts
        for (size_t a = eq + 1; a <= line.size();) {
            size_t b = line.find(',', a);
            if (b == std::string::npos) b = line.size();
            if (const int k = keyCode(line.substr(a, b - a))) keys.push_back(k);
            a = b + 1;
        }
    }
    return keys;
}
}  // namespace input
