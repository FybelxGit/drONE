#!/usr/bin/env bash
# Builds the Windows installer on Linux (Ubuntu 24.04): MinGW-w64 cross build of all plug-ins + NSIS.
#   sudo apt install g++-mingw-w64-x86-64-posix mingw-w64-tools nsis git
#   installer/windows/build_on_linux.sh /path/to/JUCE-8.0.4
# JUCE 8 has no official MinGW support; cmake/juce8-mingw.patch adds the few fixes it needs, and newer
# Direct2D / DirectWrite / UI Automation headers are taken from the mingw-w64 repository.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
JUCE_SRC="${1:?path to JUCE 8.0.4}"
WORK="${WORK:-/tmp/drone-win}"
mkdir -p "$WORK"
# 1. patched JUCE copy
rm -rf "$WORK/juce" && cp -r "$JUCE_SRC" "$WORK/juce"
patch -p1 -s -d "$WORK/juce" < "$ROOT/cmake/juce8-mingw.patch"
# 2. newer Windows SDK headers from mingw-w64
if [ ! -d "$WORK/mgw" ]; then
  git clone --depth 1 --filter=blob:none --sparse https://github.com/mingw-w64/mingw-w64.git "$WORK/mgw"
  (cd "$WORK/mgw" && git sparse-checkout set mingw-w64-headers/include)
fi
OV="$WORK/overlay"; mkdir -p "$OV"
for f in d2d1*.h dwrite*.h dcommon.h d2dbasetypes.h d2derr.h dxgi*.h dcomp*.h uiautomation*.h; do
  cp "$WORK"/mgw/mingw-w64-headers/include/$f "$OV/" 2>/dev/null || true; done
ln -sf /usr/x86_64-w64-mingw32/include/dbghelp.h "$OV/Dbghelp.h"
# 3. cross build
cmake -S "$ROOT" -B "$WORK/build" -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/mingw-w64.cmake" -DJUCE_DIR="$WORK/juce" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS="-isystem $OV -include cstring -include cwchar -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DNTDDI_VERSION=0x0A00000C -DJUCE_USE_WINDOWS_MEDIA_FORMAT=0 -Wno-cpp" \
  -DCMAKE_CXX_STANDARD_LIBRARIES="-ld2d1 -ldxgi -ldwrite -ld3d11 -ldcomp -ldwmapi -limm32 -lcomctl32 -lversion -lwinmm -lws2_32 -lshlwapi -lwininet -luuid -lole32 -loleaut32 -lrpcrt4 -lsetupapi -lshell32 -luser32 -lgdi32 -lcomdlg32 -ldxguid -luxtheme -lusp10 -ldbghelp -lcrypt32 -lwinhttp -lpropsys -lruntimeobject -lksuser -lkernel32 -ladvapi32"
cmake --build "$WORK/build" -j"$(nproc)" --target drONE_VST3 drONE_FX_VST3 drONE_Lite_VST3 drONE_FX_Lite_VST3 \
  drONE_Standalone drONE_FX_Standalone drONE_Lite_Standalone drONE_FX_Lite_Standalone
# 4. stage + installer
D="$WORK/dist"; rm -rf "$D"; mkdir -p "$D/VST3" "$D/Standalone"
for n in "drONE" "drONE FX" "drONE Lite" "drONE FX Lite"; do
  t="${n// /_}"
  cp -r "$WORK/build/${t}_artefacts/Release/VST3/$n.vst3" "$D/VST3/"
  cp "$WORK/build/${t}_artefacts/Release/Standalone/$n.exe" "$D/Standalone/"
  x86_64-w64-mingw32-strip --strip-unneeded "$D/VST3/$n.vst3/Contents/x86_64-win/$n.vst3" "$D/Standalone/$n.exe"
done
cd "$ROOT/installer/windows"
makensis -V2 -DVERSION=1.1.0 -DDIST="$D" -DDOCS="$ROOT/docs" -DOUTFILE="$WORK/drONE-1.1.0-Windows-Setup.exe" drONE.nsi
echo "-> $WORK/drONE-1.1.0-Windows-Setup.exe"
