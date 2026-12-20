#!/bin/bash
# Run the game's Blowfish.dll under Wine on a list of keys and data and
# regenerate tests/delta6blowfish_test.cpp from its answers.
#   tools/oracle/run_blowfish.sh [path/to/Blowfish.dll]   (from the repository root)
# The DLL is your game's (not in this repository); the default is the
# verification install's.
set -e
cd "$(dirname "$0")/../.."
DLL=${1:-$HOME/.wine-openyr-verify/drive_c/OpenYR/Blowfish.dll}
[ -f "$DLL" ] || { echo "no Blowfish.dll at $DLL"; exit 1; }
[ -d "$HOME/.wine-openyr-re" ] || { echo "run tools/oracle/run_xcu.sh once first (it makes the prefix)"; exit 1; }
export WINEPREFIX=$HOME/.wine-openyr-re WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=" WINEDEBUG=-all
WINE=${WINE:-/opt/wine-staging/bin/wine}
mkdir -p re/oracle
i686-w64-mingw32-gcc -O1 -Wall -o re/oracle_blowfish.exe tools/oracle/blowfish_oracle.c
python3 tools/oracle/blowfish_jobs.py > re/oracle/blowfish_jobs.txt
win() { echo "Z:$(realpath "$1" | tr / '\\')"; }
"$WINE" re/oracle_blowfish.exe "$(win "$DLL")" "$(win re/oracle/blowfish_jobs.txt)" 2>/dev/null > re/oracle/blowfish_out.txt
python3 tools/oracle/blowfish_test.py re/oracle/blowfish_jobs.txt re/oracle/blowfish_out.txt
