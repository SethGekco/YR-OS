#!/bin/bash
# Run the executable's own static initializers under Wine and regenerate
# tests/w27a_initializers_oracle_test.cpp from what they store.
#   tools/oracle/run_xcu.sh            (from the repository root)
# Needs re/gamemd-spawn.exe (README), mingw-w64 and Wine. Never while the
# game runs. The Wine prefix is its own (~/.wine-openyr-re), with the null
# display driver and no menu builder, so the desktop's file associations
# and the game's prefixes are not touched.
set -e
cd "$(dirname "$0")/../.."
if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 1; fi
export WINEPREFIX=$HOME/.wine-openyr-re WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=" WINEDEBUG=-all
WINE=${WINE:-/opt/wine-staging/bin/wine}
mkdir -p re/oracle
if [ ! -d "$WINEPREFIX" ]; then
  mkdir -p "$WINEPREFIX"
  printf 'WINE REGISTRY Version 2\n\n[Software\\\\Wine\\\\Drivers]\n"Graphics"="null"\n' > "$WINEPREFIX/user.reg"
  "${WINE%/wine}/wineboot" --init >/dev/null 2>&1
fi
i686-w64-mingw32-gcc -O1 -Wall -static -Wl,--image-base,0x300000 -Wl,--disable-dynamicbase \
  -Wl,--disable-reloc-section -o re/oracle_xcu.exe tools/oracle/xcu_oracle.c
python3 tools/oracle/xcu_jobs.py > re/oracle/xcu_jobs.tsv
win() { echo "Z:$(realpath "$1" | tr / '\\')"; }
"$WINE" re/oracle_xcu.exe "$(win re/gamemd-spawn.exe)" "$(win re/oracle/xcu_jobs.tsv)" "Z:$(realpath re/oracle | tr / '\\')\\xcu_carry.tsv" 2>&1 \
  | grep -v -i 'egl\|pci id\|^$' || true
python3 tools/oracle/xcu_test.py re/oracle/xcu_carry.tsv
