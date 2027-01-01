#!/bin/sh
# The plugin itself in a stand-in for the game, with Wine. WINE: the command, WINEPREFIX: an empty one of its own is best.
set -e
cd "$(dirname "$0")/.."
WINE=${WINE:-wine} P="${WINEPREFIX:-$PWD/build/wine}/drive_c/kvtest"
VH=third_party/vicehook DP=third_party/deeppockets KE=third_party/kerosene
export WINEPREFIX="${WINEPREFIX:-$PWD/build/wine}"
[ -f build/libViceHook.a ] && [ -f build/kevlar.res ] || { echo "first: sh build.sh"; exit 1; }
mkdir -p "$P"
rm -rf "$P/KEVLAR" "$P/data"; mkdir -p "$P/KEVLAR"; printf "[kevlar]\r\nlangue=fr\r\n" > "$P/KEVLAR/kevlar.ini"
x86_64-w64-mingw32-g++ -std=c++20 -O1 -shared -static -w -DNOMINMAX -I$VH/inc tests/vicehook.cpp -o "$P/ViceHook.dll"
x86_64-w64-mingw32-g++ -std=c++20 -O1 -static -w tests/play.cpp -o "$P/play.exe"
x86_64-w64-mingw32-g++ -std=c++20 -O2 -w -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00 -DKEVLAR_TEST_IN_FRONT -shared -static -s \
  -include utility -include src/guard.h -Isrc -I$VH/inc -I$DP -I$KE src/main.cpp src/act.cpp src/bags.cpp src/read.cpp src/things.cpp src/screen.cpp src/photo.cpp src/lang.cpp src/keys.cpp src/input.cpp src/guard.cpp src/icon.cpp build/kevlar.res \
  $DP/art.cpp $DP/game.cpp $DP/act.cpp $DP/core.cpp $DP/keys.cpp $DP/db.cpp $DP/patch.cpp $KE/metaped.cpp \
  -o "$P/KEVLAR.asi" build/libViceHook.a -lgdi32 -luser32 -lpsapi
cd "$P"
$WINE play.exe 'C:\kvtest\KEVLAR.asi'
