#!/bin/bash
# Call the executable's XMP routines under Wine and regenerate
# tests/w27a_xmp_oracle_test.cpp from their answers.
#   tools/oracle/run_xmp.sh            (from the repository root)
# Same requirements and prefix as run_xcu.sh; never while the game runs.
set -e
cd "$(dirname "$0")/../.."
if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 1; fi
[ -d "$HOME/.wine-openyr-re" ] || { echo "run tools/oracle/run_xcu.sh once first (it makes the prefix)"; exit 1; }
export WINEPREFIX=$HOME/.wine-openyr-re WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=" WINEDEBUG=-all
WINE=${WINE:-/opt/wine-staging/bin/wine}
mkdir -p re/oracle
i686-w64-mingw32-gcc -O1 -Wall -static -Wl,--image-base,0x300000 -Wl,--disable-dynamicbase \
  -Wl,--disable-reloc-section -o re/oracle_xmp.exe tools/oracle/xmp_oracle.c
python3 - > re/oracle/xmp_jobs.txt <<'PY'
ps = [3, 5, 7, 11, 13, 101, 997, 7919, 32749, 40009, 65521, 65537, 1000003,
      2147483647, 4294967291, 1000000007, 341, 561, 1105]
for prec in (2, 4, 0x40):
    for p in ps:
        for b in (2, 3):
            if b < p:
                print('E %d %d %d %d' % (prec, b, p - 1, p))
        print('F %d %d 2' % (prec, p))
        print('P %d %d' % (prec, p))
PY
win() { echo "Z:$(realpath "$1" | tr / '\\')"; }
"$WINE" re/oracle_xmp.exe "$(win re/gamemd-spawn.exe)" "$(win re/oracle/xmp_jobs.txt)" 2>/dev/null > re/oracle/xmp_out.txt
python3 tools/oracle/xmp_test.py re/oracle/xmp_out.txt
