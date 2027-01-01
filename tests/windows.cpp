// For Windows (or Wine): the guards against crashes, and that the wheel's key and the mouse do not reach the game.
#include <windows.h>
#include <cstdio>
#include <string>
#include "../src/guard.h"
#include "../src/input.h"
static int g_bad = 0, g_all = 0;
#define CHECK(x) do { ++g_all; if (!(x)) { ++g_bad; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
__attribute__((noinline)) int get(const int* p) { KV_TRY { return *p; } KV_EXCEPT { return -1; } }
__attribute__((noinline)) int deep(volatile int* p) { *p = 5; return *p; }
__attribute__((noinline)) int outer(int* p) { double d[4] = {1.5, 2.5, 3.5, 4.5}; volatile int r = 0; KV_TRY { KV_TRY { r = deep(p); } KV_EXCEPT { r = -2; r = r + get(nullptr); } } KV_EXCEPT { r = -9; } return d[2] == 3.5 ? r : -99; }
static void key(WORD vk, bool up) { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = vk; i.ki.wScan = WORD(MapVirtualKeyW(vk, 0)); i.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0; SendInput(1, &i, sizeof i); Sleep(40); }
static void mouse(DWORD f, int dx = 0, int dy = 0, DWORD data = 0) { INPUT i{}; i.type = INPUT_MOUSE; i.mi.dwFlags = f; i.mi.dx = dx; i.mi.dy = dy; i.mi.mouseData = data; SendInput(1, &i, sizeof i); Sleep(40); }
static bool down(int vk) { return GetAsyncKeyState(vk) < 0; }
static void pump() { MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }
int main(int argc, char**) {
    guard::start();
    int v = 7;
    CHECK(get(&v) == 7 && get(nullptr) == -1 && get(reinterpret_cast<int*>(0x10)) == -1);
    CHECK(outer(&v) == 5 && v == 5 && outer(nullptr) == -3);
    for (int i = 0; i < 2000; ++i) if (get(i % 2 ? &v : nullptr) != (i % 2 ? 5 : -1)) { CHECK(false); break; }
    printf("guards: %d checks, %d failed\n", g_all, g_bad);
    if (argc > 1) return g_bad != 0;
    HWND w = CreateWindowExW(0, L"STATIC", L"game", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 800, 600, nullptr, nullptr, nullptr, nullptr);
    SetForegroundWindow(w);
    pump();
    printf("window %p, in front %p\n", (void*)w, (void*)GetForegroundWindow());
    input::start({'A'});
    key('A', false); CHECK(down('A')); key('A', true); CHECK(!down('A'));                       // not ready: it is the game's
    CHECK(input::wheel().presses == 0);
    input::ready(true); key('A', false); CHECK(!down('A'));                                      // ready: the game never sees it
    input::Key k = input::wheel(); CHECK(k.presses == 1 && k.held && !k.lets);
    input::ready(true); key('Z', false); CHECK(down('Z'));                                       // another key goes through
    input::open(true); Sleep(60);
    key('A', false); CHECK(input::wheel().presses == 0);                                         // the same press, repeated
    key('S', false); CHECK(!down('S')); key('S', true);
    key('Z', true); CHECK(!down('Z'));                                                           // its release still arrives
    key(VK_ESCAPE, false); key(VK_ESCAPE, true); CHECK(input::look().escape && !input::look().escape);
    mouse(MOUSEEVENTF_LEFTDOWN); CHECK(!down(VK_LBUTTON)); input::Now n = input::look(); CHECK(n.clicks == 1 && n.down && !n.ups);
    mouse(MOUSEEVENTF_LEFTUP); n = input::look(); CHECK(n.ups == 1 && !n.down);
    const float x = n.x; mouse(MOUSEEVENTF_MOVE, 40, 0); n = input::look(); printf("moved by %.1f\n", double(n.x - x)); CHECK(n.x != x);
    mouse(MOUSEEVENTF_WHEEL, 0, 0, WHEEL_DELTA); CHECK(input::look().wheel == 1);
    key('A', true); k = input::wheel(); CHECK(k.lets == 1 && !k.held && k.heldFor > 250);
    input::open(false); input::ready(false); Sleep(60);
    key('S', false); CHECK(down('S')); key('S', true);
    mouse(MOUSEEVENTF_LEFTDOWN); CHECK(down(VK_LBUTTON)); mouse(MOUSEEVENTF_LEFTUP);
    input::ready(true); Sleep(400); key('A', false); CHECK(down('A')); key('A', true);           // no frame for a while (the pause menu): the game's again
    input::stop();
    printf("%d checks on Windows, %d failed\n", g_all, g_bad);
    return g_bad != 0;
}
