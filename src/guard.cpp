#include "guard.h"

namespace guard {
namespace {
Frame* volatile g_top = nullptr;
void* g_handler = nullptr;
void land() {  // on the script's own stack, right after the crash
    Frame* f = g_top;
    g_top = f->before;
    f->in = false;
    __builtin_longjmp(f->buf, 1);
}
LONG CALLBACK onCrash(EXCEPTION_POINTERS* e) {
    const DWORD c = e->ExceptionRecord->ExceptionCode;
    if (c != EXCEPTION_ACCESS_VIOLATION && c != EXCEPTION_ILLEGAL_INSTRUCTION && c != EXCEPTION_INT_DIVIDE_BY_ZERO && c != EXCEPTION_PRIV_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
    if (!g_top || g_top->thread != GetCurrentThreadId()) return EXCEPTION_CONTINUE_SEARCH;
    e->ContextRecord->Rsp = ((e->ContextRecord->Rsp - 256) & ~15ull) - 8;  // as after a call
    e->ContextRecord->Rip = reinterpret_cast<DWORD64>(&land);
    return EXCEPTION_CONTINUE_EXECUTION;
}
}  // namespace
void enter(Frame& f) {
    // Last in the row, each time: the engine has handlers of its own, for faults it expects in the game's memory. Those come first, as they
    // would before a __except.
    if (!g_top && g_handler) {
        RemoveVectoredExceptionHandler(g_handler);
        g_handler = AddVectoredExceptionHandler(0, onCrash);
    }
    f.thread = GetCurrentThreadId();
    f.before = g_top;
    f.in = true;
    g_top = &f;
}
Frame::~Frame() { if (in) g_top = before; }
void start() { if (!g_handler) g_handler = AddVectoredExceptionHandler(0, onCrash); }
void stop() { if (g_handler) RemoveVectoredExceptionHandler(g_handler); g_handler = nullptr; }
}  // namespace guard
