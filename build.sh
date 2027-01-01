#!/bin/sh
# Builds and tests the plugin with MinGW-w64: dist/KEVLAR.asi
set -e
cd "$(dirname "$0")"
VH=third_party/vicehook DP=third_party/deeppockets KE=third_party/kerosene
mkdir -p build dist
python3 tools/make_names.py
python3 tests/commands.py > build/commands.txt || { cat build/commands.txt; exit 1; }
SAN="-std=c++20 -Wall -Wextra -Wno-class-memaccess -g -fsanitize=address,undefined"
${CXX:-g++} $SAN -Itests/fake -Isrc -I$VH/inc tests/test.cpp src/read.cpp src/things.cpp -o build/test
build/test "$PWD/build/game.js"
${CXX:-g++} $SAN -Itests/fake -Isrc -I$DP tests/screen.cpp src/screen.cpp src/photo.cpp src/lang.cpp src/things.cpp src/keys.cpp -o build/screen
build/screen "$PWD/build" "${IMAGES:-$PWD/images}"
x86_64-w64-mingw32-dlltool -d $VH/ViceHook.def -l build/libViceHook.a
x86_64-w64-mingw32-windres -I src src/kevlar.rc -O coff -o build/kevlar.res
x86_64-w64-mingw32-g++ -std=c++20 -O2 -Wall -Wextra -Wno-class-memaccess -Wno-cast-function-type -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00 -shared -static -s \
  -include utility -include src/guard.h -Isrc -I$VH/inc -I$DP -I$KE src/main.cpp src/act.cpp src/bags.cpp src/read.cpp src/things.cpp src/screen.cpp src/photo.cpp src/lang.cpp src/keys.cpp src/input.cpp src/guard.cpp src/icon.cpp build/kevlar.res \
  $DP/art.cpp $DP/game.cpp $DP/act.cpp $DP/core.cpp $DP/keys.cpp $DP/db.cpp $DP/patch.cpp $KE/metaped.cpp \
  -o dist/KEVLAR.asi build/libViceHook.a -lgdi32 -luser32 -lpsapi
grep -aq 'dress faulted at step' dist/KEVLAR.asi || { echo 'FAILED: the dressing is not in the plugin'; exit 1; }
ls -l dist/KEVLAR.asi
