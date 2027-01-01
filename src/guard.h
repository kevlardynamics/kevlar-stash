// Windows' own "try this, it may crash" (__try / __except), which MinGW's C++ does not have. In the files taken from
// Deep Pockets and Kerosene the two words are written KV_TRY and KV_EXCEPT; nothing else about those guards is changed.
// Only for the script thread, and never around a WAIT.
#pragma once
#include <windows.h>
namespace guard {
struct Frame {
    void* buf[5];
    Frame* before = nullptr;
    DWORD thread = 0;
    bool in = false;
    ~Frame();
};
void enter(Frame& f);
void start();  // once
void stop();
}  // namespace guard
#define KV_TRY if (::guard::Frame kvGuard_; (::guard::enter(kvGuard_), __builtin_setjmp(kvGuard_.buf) == 0))
#define KV_EXCEPT else
