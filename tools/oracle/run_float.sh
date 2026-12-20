#!/bin/bash
# Call the executable's atof, sscanf "%f" / "%f,%f,%f" and __strgtold12
# under Wine on a list of texts and regenerate
# tests/crtfloat_oracle_test.cpp from their answers.
#   tools/oracle/run_float.sh            (from the repository root)
# Same requirements and prefix as run_xcu.sh; never while the game runs.
set -e
cd "$(dirname "$0")/../.."
if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 1; fi
[ -d "$HOME/.wine-openyr-re" ] || { echo "run tools/oracle/run_xcu.sh once first (it makes the prefix)"; exit 1; }
export WINEPREFIX=$HOME/.wine-openyr-re WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=" WINEDEBUG=-all
WINE=${WINE:-/opt/wine-staging/bin/wine}
mkdir -p re/oracle
i686-w64-mingw32-gcc -O1 -Wall -static -Wl,--image-base,0x300000 -Wl,--disable-dynamicbase \
  -Wl,--disable-reloc-section -o re/oracle_float.exe tools/oracle/float_oracle.c
python3 tools/oracle/float_jobs.py > re/oracle/float_jobs.txt
win() { echo "Z:$(realpath "$1" | tr / '\\')"; }
"$WINE" re/oracle_float.exe "$(win re/gamemd-spawn.exe)" "$(win re/oracle/float_jobs.txt)" 2>/dev/null > re/oracle/float_out.txt
python3 tools/oracle/float_test.py re/oracle/float_out.txt
