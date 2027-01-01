#include "input.h"

#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstring>

namespace input {
namespace {
constexpr UINT kListen = WM_APP + 1;
std::atomic<long> g_x{0}, g_y{0};
std::atomic<int> g_clicks{0}, g_ups{0}, g_right{0}, g_wheelTurns{0}, g_presses{0}, g_lets{0};
std::atomic<bool> g_down{false}, g_open{false}, g_escape{false}, g_held{false};
std::atomic<uint64_t> g_readyAt{0}, g_heldAt{0}, g_heldFor{0};
bool g_wheelKey[256] = {};
std::atomic<int> g_second{0}, g_secondPresses{0};
std::atomic<uint64_t> g_secondAt{0};
std::atomic<int> g_keep{0}, g_keepPresses{0}, g_menu{0}, g_menuPresses{0}, g_photo{0}, g_photoPresses{0}, g_typed{0};
std::atomic<uint64_t> g_menuAt{0};
std::atomic<unsigned> g_ate{0};  // the buttons of the mouse whose press was ours, as bits of their key: the game does not get them by its other way either
std::atomic<uint64_t> g_keepAt{0};
bool g_eaten[256] = {};  // the thread's own: whose press the game never saw, its release neither
int g_lastVk = 0;
DWORD g_lastScan = 0, g_lastFlags = 0;  // of the wheel's key, as Windows gave it
ULONGLONG g_tapEnds = 0;
constexpr ULONG_PTR kOurs = 0x4B45564Cu;  // what the plugin itself types
HANDLE g_thread = nullptr, g_done = nullptr;
DWORD g_id = 0;
float g_atX = 640, g_atY = 360;

bool ours() {
#ifdef KEVLAR_TEST_IN_FRONT  // Wine without a screen has no window in front
    return true;
#endif
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}
// A key or a button of the mouse goes down or up. true: it was KEVLAR's, the game does not see it.
bool pressed(int vk, DWORD scan, DWORD flags);
bool g_photoHeld = false;
bool released(int vk) {
    if (vk == g_photo) g_photoHeld = false;
    if (!g_eaten[vk]) return false;
    g_eaten[vk] = false;
    if (g_wheelKey[vk] && g_held) { g_held = false; g_heldFor = GetTickCount64() - g_heldAt; ++g_lets; }
    return true;
}
int buttonOf(WPARAM what, DWORD data) { return what == WM_MBUTTONDOWN || what == WM_MBUTTONUP ? 4 : what == WM_XBUTTONDOWN || what == WM_XBUTTONUP ? (HIWORD(data) == 1 ? 5 : 6) : 0; }
LRESULT CALLBACK onMouse(int code, WPARAM what, LPARAM at) {
    if (code != HC_ACTION) return CallNextHookEx(nullptr, code, what, at);
    const auto& m = *reinterpret_cast<const MSLLHOOKSTRUCT*>(at);
    if (const int vk = buttonOf(what, m.mouseData)) {
        if (m.dwExtraInfo == kOurs) return CallNextHookEx(nullptr, code, what, at);
        const bool up = what == WM_MBUTTONUP || what == WM_XBUTTONUP;
        if (up ? released(vk) : ours() && pressed(vk, 0, 0)) { if (!up) g_ate |= 1u << vk; return 1; }
        if (!up) g_ate &= ~(1u << vk);
        return CallNextHookEx(nullptr, code, what, at);
    }
    if (!g_open || !ours()) return CallNextHookEx(nullptr, code, what, at);
    POINT now;
    switch (what) {
        case WM_MOUSEMOVE:
            if (GetCursorPos(&now)) { g_x += m.pt.x - now.x; g_y += m.pt.y - now.y; }
            break;
        case WM_LBUTTONDOWN: g_down = true; ++g_clicks; return 1;
        case WM_LBUTTONUP:
            if (!g_down) break;  // pressed before the inventory opened: the game waits for this one
            g_down = false;
            ++g_ups;
            return 1;
        case WM_RBUTTONDOWN: ++g_right; return 1;
        case WM_MOUSEWHEEL: g_wheelTurns += GET_WHEEL_DELTA_WPARAM(m.mouseData) > 0 ? 1 : -1; return 1;
        default: break;
    }
    return CallNextHookEx(nullptr, code, what, at);
}
LRESULT CALLBACK onKey(int code, WPARAM what, LPARAM at) {
    if (code != HC_ACTION) return CallNextHookEx(nullptr, code, what, at);
    const auto& k = *reinterpret_cast<const KBDLLHOOKSTRUCT*>(at);
    const int vk = int(k.vkCode & 255);
    if (k.dwExtraInfo == kOurs) return CallNextHookEx(nullptr, code, what, at);
    if (what == WM_KEYUP || what == WM_SYSKEYUP) return released(vk) ? 1 : CallNextHookEx(nullptr, code, what, at);
    return ours() && !(k.flags & LLKHF_ALTDOWN && !g_eaten[vk]) && pressed(vk, k.scanCode, k.flags) ? 1 : CallNextHookEx(nullptr, code, what, at);
}
bool pressed(int vk, DWORD scan, DWORD flags) {
    if (g_eaten[vk]) return true;  // the same press, repeated by Windows
    const auto lately = [](const std::atomic<uint64_t>& at) { return GetTickCount64() - at < 250; };
    const bool open = g_open;
    if (vk == g_photo && !open && !g_photoHeld) { g_photoHeld = true; ++g_photoPresses; }  // the game keeps it
    if (open) g_typed = vk;
    if (vk == g_menu && (open || lately(g_menuAt))) { g_eaten[vk] = true; ++g_menuPresses; return true; }
    if (!open && !lately(g_readyAt)) return false;
    if (g_wheelKey[vk]) {
        g_eaten[vk] = true;
        if (!g_held) { g_lastVk = vk; g_lastScan = scan; g_lastFlags = flags; g_held = true; g_heldAt = GetTickCount64(); ++g_presses; }
        return true;
    }
    if (vk == g_second && (open || lately(g_secondAt))) { g_eaten[vk] = true; ++g_secondPresses; return true; }
    if (vk == g_keep && !open && lately(g_keepAt)) { g_eaten[vk] = true; ++g_keepPresses; return true; }
    // Alt, the Windows key, Print Screen and the sound keys stay Windows'.
    if (!open || vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU || vk == VK_LWIN || vk == VK_RWIN || vk == VK_SNAPSHOT || (vk >= VK_VOLUME_MUTE && vk <= VK_LAUNCH_APP2)) return false;
    g_eaten[vk] = true;
    if (vk == VK_ESCAPE) g_escape = true;
    return true;
}
DWORD WINAPI run(void* ready) {
    MSG m;
    PeekMessageW(&m, nullptr, WM_USER, WM_USER, PM_NOREMOVE);  // makes the queue
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);  // Windows drops a hook that answers late
    HHOOK keys = SetWindowsHookExW(WH_KEYBOARD_LL, onKey, GetModuleHandleW(nullptr), 0), mouse = nullptr;
    SetEvent(ready);
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message != kListen) continue;
        const bool wants = g_open || [] { for (const int b : {4, 5, 6}) if (g_wheelKey[b] || b == g_second || b == g_keep || b == g_menu || b == g_photo) return true; return false; }();
        if (wants && !mouse) mouse = SetWindowsHookExW(WH_MOUSE_LL, onMouse, GetModuleHandleW(nullptr), 0);
        if (!wants && mouse) { UnhookWindowsHookEx(mouse); mouse = nullptr; }
    }
    if (mouse) UnhookWindowsHookEx(mouse);
    if (keys) UnhookWindowsHookEx(keys);
    SetEvent(g_done);
    ExitThread(0);  // from here on none of the plugin's own code runs
}

// ---- The camera: the layer turns it with the raw counts of the mouse, past the cursor. While the inventory is open they are 0.
using RawGet = UINT(WINAPI*)(HRAWINPUT, UINT, LPVOID, PUINT, UINT);
using RawBuf = UINT(WINAPI*)(PRAWINPUT, PUINT, UINT);
RawGet g_get = nullptr;
RawBuf g_buf = nullptr;
void **g_getSlot = nullptr, **g_bufSlot = nullptr;
void still(RAWINPUT* in) {
    if (in->header.dwType != RIM_TYPEMOUSE) return;
    RAWMOUSE& m = in->data.mouse;
    if (!g_open) {  // only a button that was pressed for KEVLAR
        constexpr struct { int vk; USHORT down, up; } kButtons[] = {{4, RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP}, {5, RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP}, {6, RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP}};
        for (const auto& b : kButtons) {
            if (!(g_ate & 1u << b.vk)) continue;
            m.usButtonFlags &= USHORT(~b.down);
            if (m.usButtonFlags & b.up) g_ate &= ~(1u << b.vk);
        }
        return;
    }
    if (!(m.usFlags & MOUSE_MOVE_ABSOLUTE)) m.lLastX = m.lLastY = 0;
    // A press the game never saw; a release it may be waiting for passes.
    m.usButtonFlags &= ~(RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_RIGHT_BUTTON_DOWN | RI_MOUSE_MIDDLE_BUTTON_DOWN | RI_MOUSE_BUTTON_4_DOWN | RI_MOUSE_BUTTON_5_DOWN | RI_MOUSE_WHEEL);
}
UINT WINAPI myGet(HRAWINPUT h, UINT cmd, LPVOID data, PUINT size, UINT header) {
    const UINT r = g_get(h, cmd, data, size, header);
    if ((g_open || g_ate) && cmd == RID_INPUT && data && r != UINT(-1) && r >= sizeof(RAWINPUTHEADER) + offsetof(RAWMOUSE, ulExtraInformation)) still(static_cast<RAWINPUT*>(data));
    return r;
}
UINT WINAPI myBuf(PRAWINPUT data, PUINT size, UINT header) {
    const UINT n = g_buf(data, size, header);
    if ((g_open || g_ate) && data && n != UINT(-1)) {
        RAWINPUT* in = data;
        for (UINT i = 0; i < n; ++i) {
            still(in);
            in = reinterpret_cast<RAWINPUT*>((uintptr_t(in) + in->header.dwSize + 7) & ~uintptr_t(7));
        }
    }
    return n;
}
void** importSlot(HMODULE m, const char* dll, const char* fn) {
    auto* b = reinterpret_cast<uint8_t*>(m);
    const auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(b + reinterpret_cast<IMAGE_DOS_HEADER*>(b)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& d = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!d.VirtualAddress) return nullptr;
    for (auto* imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(b + d.VirtualAddress); imp->Name; ++imp) {
        if (_stricmp(reinterpret_cast<char*>(b + imp->Name), dll) != 0 || !imp->OriginalFirstThunk) continue;
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(b + imp->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(b + imp->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots)
            if (!IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) && strcmp(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(b + names->u1.AddressOfData)->Name, fn) == 0)
                return reinterpret_cast<void**>(&slots->u1.Function);
    }
    return nullptr;
}
// The program itself, then the DLLs in its folder: under the native engine it is tequila_native.dll that reads the mouse.
void** layerSlot(const char* fn) {
    const HMODULE exe = GetModuleHandleW(nullptr);
    if (void** s = importSlot(exe, "user32.dll", fn)) return s;
    if (const HMODULE native = GetModuleHandleW(L"tequila_native.dll")) if (void** s = importSlot(native, "user32.dll", fn)) return s;
    wchar_t home[MAX_PATH] = {}, path[MAX_PATH] = {};
    GetModuleFileNameW(exe, home, MAX_PATH);
    wchar_t* end = wcsrchr(home, L'\\');
    HMODULE all[1024];
    DWORD bytes = 0;
    if (!end || !EnumProcessModules(GetCurrentProcess(), all, sizeof all, &bytes)) return nullptr;
    const size_t len = size_t(end - home) + 1;
    for (DWORD i = 0; i < bytes / sizeof(HMODULE) && i < 1024; ++i) {
        const DWORD n = GetModuleFileNameW(all[i], path, MAX_PATH);
        if (all[i] == exe || n <= len || n >= MAX_PATH || _wcsnicmp(path, home, len) != 0 || wcschr(path + len, L'\\')) continue;
        if (_wcsicmp(path + len, L"ViceHook.dll") == 0 || _wcsicmp(path + len, L"vise_core.dll") == 0) continue;
        if (void** s = importSlot(all[i], "user32.dll", fn)) return s;
    }
    return nullptr;
}
void type(bool up) {
    INPUT i{};
    if (g_lastVk < 7) {
        i.type = INPUT_MOUSE;
        i.mi.dwFlags = g_lastVk == 4 ? (up ? MOUSEEVENTF_MIDDLEUP : MOUSEEVENTF_MIDDLEDOWN) : up ? MOUSEEVENTF_XUP : MOUSEEVENTF_XDOWN;
        i.mi.mouseData = g_lastVk == 4 ? 0 : g_lastVk == 5 ? XBUTTON1 : XBUTTON2;
        i.mi.dwExtraInfo = kOurs;
        g_ate &= ~(1u << g_lastVk);
        SendInput(1, &i, sizeof i);
        return;
    }
    i.type = INPUT_KEYBOARD;
    i.ki.wVk = WORD(g_lastVk);
    i.ki.wScan = WORD(g_lastScan);
    i.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0) | (g_lastFlags & LLKHF_EXTENDED ? KEYEVENTF_EXTENDEDKEY : 0);
    i.ki.dwExtraInfo = kOurs;
    SendInput(1, &i, sizeof i);
}
bool setSlot(void** slot, void* v) {
    DWORD old;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return false;
    InterlockedExchangePointer(slot, v);
    VirtualProtect(slot, sizeof(void*), old, &old);
    return true;
}
}  // namespace

void start(const std::vector<int>& wheelKeys) {
    if (g_thread) return;
    for (const int k : wheelKeys) g_wheelKey[k & 255] = true;
    if (void** s = layerSlot("GetRawInputData")) { g_get = reinterpret_cast<RawGet>(*s); if (setSlot(s, reinterpret_cast<void*>(&myGet))) g_getSlot = s; }
    if (void** s = layerSlot("GetRawInputBuffer")) { g_buf = reinterpret_cast<RawBuf>(*s); if (setSlot(s, reinterpret_cast<void*>(&myBuf))) g_bufSlot = s; }
    const HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ready || !g_done) return;
    g_thread = CreateThread(nullptr, 0, run, ready, 0, &g_id);
    if (g_thread) { WaitForSingleObject(ready, 1000); PostThreadMessageW(g_id, kListen, 0, 0); }
    CloseHandle(ready);
}
void again() { if (g_thread) PostThreadMessageW(g_id, kListen, 0, 0); }  // whether the mouse is listened to
void wheelKeys(const std::vector<int>& keys) {
    for (int k = 0; k < 256; ++k) g_wheelKey[k] = std::find(keys.begin(), keys.end(), k) != keys.end();
    again();
}
void menu(int key) { g_menu = key; again(); }
void menuReady(bool can) { g_menuAt = can ? GetTickCount64() : 0; }
int menuPresses() { return g_menuPresses.exchange(0); }
void photo(int key) { g_photo = key; again(); }
int photoPresses() { return g_photoPresses.exchange(0); }
void stop() {
    g_open = false;
    if (g_tapEnds) { g_tapEnds = 0; type(true); }
    if (g_getSlot) setSlot(g_getSlot, reinterpret_cast<void*>(g_get));
    if (g_bufSlot) setSlot(g_bufSlot, reinterpret_cast<void*>(g_buf));
    g_getSlot = g_bufSlot = nullptr;
    if (!g_thread) return;
    PostThreadMessageW(g_id, WM_QUIT, 0, 0);
    // Not for the thread itself: while a module unloads, no thread can end.
    if (WaitForSingleObject(g_done, 2000) == WAIT_OBJECT_0) Sleep(20);
    CloseHandle(g_thread);
    g_thread = nullptr;
}
void ready(bool can) {
    g_readyAt = can ? GetTickCount64() : 0;
    if (g_tapEnds && GetTickCount64() >= g_tapEnds) { g_tapEnds = 0; type(true); }
}
void second(int key) { g_second = key; again(); }
void secondReady(bool can) { g_secondAt = can ? GetTickCount64() : 0; }
void keep(int key) { g_keep = key; again(); }
void keepReady(bool can) { g_keepAt = can ? GetTickCount64() : 0; }
int keepPresses() { return g_keepPresses.exchange(0); }
int secondPresses() { return g_secondPresses.exchange(0); }
void tap() {
    if (!g_lastVk || g_tapEnds || !ours()) return;
    type(false);
    g_tapEnds = GetTickCount64() + 70;  // long enough for a game at 15 pictures a second, too short for its wheel
}
void open(bool on) {
    if (on == g_open || !g_thread) return;
    g_x = g_y = 0;
    g_clicks = g_ups = g_right = g_wheelTurns = 0;
    g_down = g_escape = false;
    g_typed = 0;
    if (on) { g_atX = 640; g_atY = 360; }
    g_open = on;
    PostThreadMessageW(g_id, kListen, on, 0);
}
Key wheel() {
    const bool held = g_held;
    return {g_presses.exchange(0), g_lets.exchange(0), unsigned(held ? GetTickCount64() - g_heldAt : uint64_t(g_heldFor)), held};
}
bool cameraHeld() { return g_getSlot || g_bufSlot; }
Now look() {
    RECT r{};
    GetClientRect(GetForegroundWindow(), &r);
    const float k = r.bottom > 0 ? 720.0f / float(r.bottom) : 0.5f;
    Now n;
    g_atX = std::clamp(g_atX + float(g_x.exchange(0)) * k, 0.0f, 1279.0f);
    g_atY = std::clamp(g_atY + float(g_y.exchange(0)) * k, 0.0f, 719.0f);
    n.x = g_atX;
    n.y = g_atY;
    n.down = g_down;
    n.clicks = g_clicks.exchange(0);
    n.ups = g_ups.exchange(0);
    n.right = g_right.exchange(0);
    n.wheel = g_wheelTurns.exchange(0);
    n.escape = g_escape.exchange(false);
    n.key = g_typed.exchange(0);
    return n;
}
}  // namespace input
