// KEVLAR's logo on the window of the game: on the task bar and at Alt+Tab. The game's own file stays as it is.
#pragma once
#include <windows.h>
namespace icon {
void start(HMODULE module);
void stop();
}  // namespace icon
