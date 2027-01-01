// The keyboard and the mouse, for the time the inventory has them. Two things are kept from the game: the key of the weapon
// wheel while the inventory can take its place, and everything else while it is open. After Deep Pockets' mouse.cpp and
// padblock.cpp (MIT): the game holds Windows' cursor still, so where it points is added up from how far it was pushed.
#pragma once
#include <string>
#include <vector>

namespace input {
struct Now {
    float x = 640, y = 360;     // on the page of 1280 x 720
    bool down = false;          // the left button
    int clicks = 0, ups = 0;    // pressed and let go since the last look
    int right = 0, wheel = 0;   // right presses; notches, away from you is up
    bool escape = false;
    int key = 0;                // the last key or button of the mouse that was pressed since the last look, but for left and right
};
void second(int key);           // the key that opens the page with the bags, 0: none
void secondReady(bool can);     // every frame: it is ours now (at an open trunk)
int secondPresses();
void keep(int key);             // the key that puts food from the hand into the pockets, 0: none
void keepReady(bool can);       // every frame: there is some in the hand
int keepPresses();
void start(const std::vector<int>& wheelKeys);
void wheelKeys(const std::vector<int>& keys);  // other ones, while it runs
void menu(int key);             // opens the menu with the keys
void menuReady(bool can);
int menuPresses();
void photo(int key);            // takes pictures; the game gets it too
int photoPresses();
void stop();
void ready(bool can);           // every frame: the inventory may take the wheel's place now. Lapses by itself (the pause menu, a crash)
void open(bool on);
void tap();                     // the press that was too short for the inventory: the game gets it now
struct Key { int presses, lets; unsigned heldFor; bool held; };
Key wheel();                    // since the last look
Now look();                     // once a frame
bool cameraHeld();              // the mouse's movement can be kept from the camera

// For the file with the keys of the game: what "LB = A, Tab" says. Key names as Tequila writes them.
std::vector<int> wheelKeysIn(const std::string& bindings);
int keyCode(std::string name);  // 0: not known
// KEVLAR's own keys may be buttons of the mouse too: Mouse3 (the wheel's), Mouse4, Mouse5.
int anyKey(const std::string& name);
std::string keyName(int vk);    // as it stands in kevlar.ini; anyKey() reads it
std::string keyWords(int vk);   // for the player, in French: "Espace", "Souris 4"
bool keyTaken(int vk);          // the engine or a menu of a mod has it, or Windows
std::string usedBy(const std::string& bindings, int vk);  // the line of the game's own keys that has it: "RB"; "": none
}  // namespace input
