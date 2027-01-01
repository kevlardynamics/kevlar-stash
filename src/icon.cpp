#include "icon.h"

namespace icon {
namespace {
HANDLE g_stop = nullptr, g_done = nullptr;
HICON g_big = nullptr, g_small = nullptr;
HWND g_on = nullptr;
constexpr wchar_t kName[] = L"KEVLAR";
wchar_t g_name[64] = {};  // as it was
WPARAM kSizes[] = {ICON_BIG, ICON_SMALL};
bool send(HWND w, UINT what, WPARAM a, LPARAM b, DWORD_PTR* answer) { return SendMessageTimeoutW(w, what, a, b, SMTO_ABORTIFHUNG, 500, answer) != 0; }
BOOL CALLBACK look(HWND w, LPARAM) {
    DWORD pid = 0;
    RECT r{};
    GetWindowThreadProcessId(w, &pid);
    // The window of the game: this process's own, to be seen, with nobody above it, and no small helper window.
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || GetWindow(w, GW_OWNER) || (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW)) return TRUE;
    if (!IsIconic(w) && (!GetClientRect(w, &r) || r.right < 320 || r.bottom < 200)) return TRUE;
    for (const WPARAM size : kSizes) {
        const LPARAM mine = reinterpret_cast<LPARAM>(size == ICON_BIG ? g_big : g_small);
        DWORD_PTR is = 0;
        if (send(w, WM_GETICON, size, 0, &is) && LPARAM(is) != mine) send(w, WM_SETICON, size, mine, &is);  // the engine may set its own again
    }
    // The name under the logo: the engine gives its window the game's working name.
    static wchar_t name[64];  // it outlives an answer that comes too late
    DWORD_PTR got = 0;
    if (send(w, WM_GETTEXT, 64, reinterpret_cast<LPARAM>(name), &got) && wcscmp(name, kName) != 0) {
        if (g_on != w) wcscpy_s(g_name, name);
        send(w, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(kName), &got);
    }
    g_on = w;
    return TRUE;
}
DWORD WINAPI run(void*) {
    while (WaitForSingleObject(g_stop, 1000) == WAIT_TIMEOUT) EnumWindows(look, 0);
    if (g_on && IsWindow(g_on)) for (const WPARAM size : kSizes) { DWORD_PTR was; send(g_on, WM_SETICON, size, 0, &was); }
    if (DWORD_PTR was; g_on && g_name[0] && IsWindow(g_on)) send(g_on, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(g_name), &was);
    SetEvent(g_done);
    ExitThread(0);
}
}  // namespace
void start(HMODULE m) {
    g_big = static_cast<HICON>(LoadImageW(m, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON) * 2, GetSystemMetrics(SM_CYICON) * 2, 0));
    g_small = static_cast<HICON>(LoadImageW(m, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0));
    if (!g_big || !g_small) return;
    g_stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (const HANDLE t = g_stop && g_done ? CreateThread(nullptr, 0, run, nullptr, 0, nullptr) : nullptr) CloseHandle(t);
    else g_done = nullptr;
}
void stop() {
    if (!g_done) return;
    SetEvent(g_stop);
    if (WaitForSingleObject(g_done, 3000) == WAIT_OBJECT_0) Sleep(20);
    g_done = nullptr;
}
}  // namespace icon
