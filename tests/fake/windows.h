// Just enough of Windows to build the reading part on any computer.
#pragma once
#include <cstdint>
typedef void* HMODULE; typedef void* HWND;
typedef uint32_t DWORD; typedef uint16_t WORD; typedef uint8_t BYTE; typedef int16_t SHORT; typedef int BOOL;
#define __declspec(x)
#define TRUE 1
#define FALSE 0
