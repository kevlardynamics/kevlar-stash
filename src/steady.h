// Deep Pockets keeps its screen from flickering by changing the game's code at the end of a frame. KEVLAR does without:
// in a frame in which the plugin has no turn, the pictures are not there.
#pragma once
#include <cstdint>
namespace steady { inline uint32_t drawn() { return 0; } inline void took(uint32_t) {} }
