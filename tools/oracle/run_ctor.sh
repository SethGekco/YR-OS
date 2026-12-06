#!/bin/bash
# Run the executable's constructor and empty static initializers under Wine
# and regenerate tests/w27b_ctors_oracle_test.cpp from what they change.
#   tools/oracle/run_ctor.sh            (from the repository root)
# Needs re/gamemd-spawn.exe (README), mingw-w64 and Wine; never while the
# game runs. The Wine prefix is run_xcu.sh's (~/.wine-openyr-re); run that
# first on a new machine.
set -e
cd "$(dirname "$0")/../.."
if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 1; fi
export WINEPREFIX=$HOME/.wine-openyr-re WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=" WINEDEBUG=-all
WINE=${WINE:-/opt/wine-staging/bin/wine}
[ -d "$WINEPREFIX" ] || { echo "no $WINEPREFIX: run tools/oracle/run_xcu.sh first"; exit 1; }
mkdir -p re/oracle
i686-w64-mingw32-gcc -O1 -Wall -static -Wl,--image-base,0x300000 -Wl,--disable-dynamicbase \
  -Wl,--disable-reloc-section -o re/oracle_ctor.exe tools/oracle/ctor_oracle.c
python3 tools/oracle/xcu_jobs.py --ctors > re/oracle/ctor_jobs.tsv
win() { echo "Z:$(realpath "$1" | tr / '\\')"; }
"$WINE" re/oracle_ctor.exe "$(win re/gamemd-spawn.exe)" "$(win re/oracle/ctor_jobs.tsv)" "Z:$(realpath re/oracle | tr / '\\')\\ctor.tsv" 2>&1 \
  | grep -v -i 'egl\|pci id\|^$' || true
python3 tools/oracle/ctor_test.py re/oracle/ctor.tsv
