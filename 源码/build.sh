#!/bin/bash
# 在 Linux 上交叉编译 Windows 程序：需要 g++-mingw-w64-x86-64（posix 线程版）
set -e; cd "$(dirname "$0")"; mkdir -p build/o
CXX=x86_64-w64-mingw32-g++-posix; CC=x86_64-w64-mingw32-gcc-posix
F="-O2 -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0A00 -DNTDDI_VERSION=0x0A000006 -DNDEBUG -ffunction-sections -fdata-sections -fstack-protector-strong"
PF="$F -std=c++20 -fpermissive -w -include third_party/mingw_compat.h"
WF="$F -std=c++20 -Wall -Wno-format -Wno-unknown-pragmas -Wno-missing-field-initializers -Wno-misleading-indentation -Wno-cast-function-type"
job(){ local out=build/o/$(echo "$1" | tr '/' '_').o; shift 0; if [ "$1" -nt "$out" ] || [ -n "$(find src third_party/*.h -name '*.h' -newer "$out" 2>/dev/null | head -1)" ] || [ ! -f "$out" ]; then echo "$1|$out"; fi; }
list=(); for s in third_party/PresentData/*.cpp src/core/*.cpp src/win/*.cpp src/ui/*.cpp third_party/miniz/miniz*.c; do [ -f "$s" ] && list+=("$s"); done
export CXX CC F PF WF
one(){ s=$1; out=build/o/$(echo "$s" | tr '/' '_').o
  if [ -f "$out" ] && [ "$out" -nt "$s" ]; then case "$s" in third_party/*) return;; esac; [ -z "$(find src -name '*.h' -newer "$out" | head -1)" ] && return; fi
  case "$s" in *PresentData*|*win/present.cpp) $CXX $PF -c "$s" -o "$out";; *.c) $CC $F -c "$s" -o "$out";; *) $CXX $WF -c "$s" -o "$out";; esac || { rm -f "$out"; echo "FAILED $s"; exit 255; }; }
export -f one
printf '%s\n' "${list[@]}" | xargs -P 4 -I{} bash -c 'one {}'
L="-static -Wl,--gc-sections -s -ltdh -lws2_32 -liphlpapi -lpdh -ldxgi -ld2d1 -ldwrite -lole32 -loleaut32 -luuid -lwbemuuid -lpowrprof -lhid -lsetupapi -lcomctl32 -lshlwapi -lwevtapi -ladvapi32 -lgdi32 -luser32 -lshell32 -ldwmapi -lcomdlg32 -limm32 -lversion -lwindowscodecs -lbcrypt -lntdll -lwinmm -lwtsapi32"
if [ "$1" != "--objs" ]; then
  x86_64-w64-mingw32-windres -i res/app.rc -o build/o/res.o -O coff
  $CXX -municode -mwindows -o build/kazaina.exe build/o/*.o $L
  ls -la build/kazaina.exe
fi
