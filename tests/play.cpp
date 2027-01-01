#include <windows.h>
#include <cstdio>
int main(int, char** v) { const HMODULE m = LoadLibraryA("ViceHook.dll"); auto f = m ? reinterpret_cast<int (*)(const char*)>(GetProcAddress(m, "play")) : nullptr; if (!f) { printf("no stand-in, %lu\n", GetLastError()); return 2; } return f(v[1]); }
