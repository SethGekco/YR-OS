#!/bin/bash
# Function matching: build tools/oracle/match against the 32-bit build's
# library and run it under Wine; the report goes to the terminal and to
# build-win32/match/report.txt.
#   tools/oracle/match/run.sh [FILTER...] [--runs N] [--seed N] [--nearest] [--list]
# FILTER is part of a case's name or its address (hex). Needs
# re/gamemd-spawn.exe, mingw-w64, Wine and a configured build-win32
# (its libopenyr.a is brought up to date first). Never while the game runs.
set -e
cd "$(dirname "$0")/../../.."
if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 1; fi
export WINEPREFIX=$HOME/.wine-openyr-re WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=" WINEDEBUG=-all
WINE=${WINE:-/opt/wine-staging/bin/wine}
[ -d "$WINEPREFIX" ] || { echo "no $WINEPREFIX: run tools/oracle/run_xcu.sh first"; exit 1; }
out=build-win32/match
mkdir -p "$out"
cap() { flock "$XDG_RUNTIME_DIR/openyr-re-build.lock" systemd-run --user --scope --quiet -p MemoryMax=4G "$@"; }
cap ninja -C build-win32 src/libopenyr.a >/dev/null
i686-w64-mingw32-gcc -O1 -Wall -static -Wl,--image-base,0x300000 -Wl,--disable-dynamicbase \
  -Wl,--disable-reloc-section -o "$out/match_host.exe" tools/oracle/match/host.c
flags="-std=c++20 -O1 -frounding-math -ffp-contract=off -fwrapv -Wall -Wextra -msse2 -mfpmath=sse -Isrc"
objs=()
for f in tools/oracle/match/*.cpp; do
  o="$out/$(basename "${f%.cpp}").o"
  if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ tools/oracle/match/match.h -nt "$o" ]; then
    cap i686-w64-mingw32-g++-posix $flags -c "$f" -o "$o"
  fi
  objs+=("$o")
done
cap i686-w64-mingw32-g++-posix -shared -static -o "$out/match.dll" "${objs[@]}" build-win32/src/libopenyr.a \
  -lwinmm -lversion -lgdi32 -lcomctl32 -limm32 -lddraw -lwsock32 -lole32 -loleaut32 -luuid -lshell32
win() { echo "Z:$(realpath "$1" | tr / '\\')"; }
status=0
"$WINE" "$out/match_host.exe" "$(win re/gamemd-spawn.exe)" "$(win "$out/match.dll")" "$@" 2>"$out/stderr.txt" \
  | tee "$out/report.txt" || status=$?
grep -v -i 'egl\|pci id\|^$' "$out/stderr.txt" >&2 || true
exit $status
