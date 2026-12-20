#!/bin/bash
# Function matching: build tools/oracle/match against the 32-bit build's
# library and run it under Wine; the report goes to the terminal and to
# build-win32/match/report.txt.
#   tools/oracle/match/run.sh [FILTER...] [--runs N] [--seed N] [--nearest] [--list] [--after ADDR]
# FILTER is part of a case's name or its address (hex). Needs
# re/gamemd-spawn.exe, mingw-w64, Wine and a configured build-win32
# (its libopenyr.a is brought up to date first). Never while the game runs.
set -e
cd "$(dirname "$0")/../../.."
if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 1; fi
export WINEPREFIX=$HOME/.wine-openyr-re WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=" WINEDEBUG=-all
WINE=${WINE:-/opt/wine-staging/bin/wine}
[ -d "$WINEPREFIX" ] || { echo "no $WINEPREFIX: run tools/oracle/run_xcu.sh first"; exit 1; }
# MATCH_OUT: another build folder (default build-win32/match), so two runs
# do not share one; MATCH_METHODS=1 adds the method cases of methods.txt.
out=${MATCH_OUT:-build-win32/match}
mkdir -p "$out"
cap() { flock "$XDG_RUNTIME_DIR/openyr-re-build.lock" systemd-run --user --scope --quiet -p MemoryMax=4G "$@"; }
cap ninja -C build-win32 src/libopenyr.a >/dev/null
i686-w64-mingw32-gcc -O1 -Wall -static -Wl,--image-base,0x300000 -Wl,--disable-dynamicbase \
  -Wl,--disable-reloc-section -o "$out/match_host.exe" tools/oracle/match/host.c
flags="-std=c++20 -O1 -frounding-math -ffp-contract=off -fwrapv -Wall -Wextra -msse2 -mfpmath=sse -fno-access-control \
  -Isrc -Itools/oracle/match -Itools/oracle/match/objects -I$out"
# The object bridge and the method cases, generated from the headers, the
# ledger and the executable's RTTI; replaced only when they change.
python3 tools/oracle/match/bridge.py "$out/bridges.gen.h.new" \
  --compile "flock $XDG_RUNTIME_DIR/openyr-re-build.lock systemd-run --user --scope --quiet -p MemoryMax=6G i686-w64-mingw32-g++-posix $flags -fsyntax-only" \
  2> "$out/bridge.txt" || { cat "$out/bridge.txt"; exit 1; }
cmp -s "$out/bridges.gen.h.new" "$out/bridges.gen.h" || mv "$out/bridges.gen.h.new" "$out/bridges.gen.h"
sources=(tools/oracle/match/*.cpp)
if [ "${MATCH_METHODS:-0}" = 1 ]; then
  specs=()
  while read -r line; do
    case $line in ''|'#'*) continue ;; esac
    specs+=(--class "$line")
  done < tools/oracle/match/objects/methods.txt
  if [ ! -f "$out/methods.gen.cpp" ] || [ tools/oracle/match/objects/methods.txt -nt "$out/methods.gen.cpp" ] \
     || [ ledger/functions.tsv -nt "$out/methods.gen.cpp" ] || [ "$out/bridges.gen.h" -nt "$out/methods.gen.cpp" ] \
     || [ tools/oracle/match/objects/skip.txt -nt "$out/methods.gen.cpp" ]; then
    python3 tools/oracle/match/methods.py "$out/methods.gen.cpp" "${specs[@]}" --skip tools/oracle/match/objects/skip.txt \
      --compile "flock $XDG_RUNTIME_DIR/openyr-re-build.lock systemd-run --user --scope --quiet -p MemoryMax=6G i686-w64-mingw32-g++-posix $flags -fsyntax-only" \
      2> "$out/methods.txt" || { cat "$out/methods.txt"; exit 1; }
    tail -1 "$out/methods.txt"
  fi
  # In parts compiled side by side: one file of every class's cases took
  # over 18 minutes once the base classes joined (12-09). A part is
  # rewritten only when its cases change.
  python3 - "$out" "${MATCH_PARTS:-8}" <<'PYEOF'
import os, sys
out, parts = sys.argv[1], int(sys.argv[2])
lines = open(os.path.join(out, 'methods.gen.cpp')).read().splitlines()
head = [l for l in lines if not l.startswith('MATCH(')]
cases = [l for l in lines if l.startswith('MATCH(')]
size = max(1, -(-len(cases) // parts))
for k in range(parts):
    text = '\n'.join(head + cases[k * size:(k + 1) * size]) + '\n'
    path = os.path.join(out, 'methods.gen.%d.cpp' % k)
    if not os.path.exists(path) or open(path).read() != text:
        open(path, 'w').write(text)
PYEOF
  sources+=(tools/oracle/match/objects/*.cpp)
  for k in $(seq 0 $(( ${MATCH_PARTS:-8} - 1 ))); do sources+=("$out/methods.gen.$k.cpp"); done
fi
objs=()
stale_list=()
for f in "${sources[@]}"; do
  o="$out/$(basename "${f%.cpp}").o"
  # rebuilt when the source or any header it included last time (the
  # compiler's -MMD list: src/ headers too) is newer than the object
  stale=
  if [ ! -f "$o" ] || [ ! -f "$o.d" ] || [ "$f" -nt "$o" ]; then
    stale=1
  else
    for dep in $(sed -e 's/^[^:]*://' -e 's/\\$//' "$o.d"); do
      if [ "$dep" -nt "$o" ]; then stale=1; break; fi
    done
  fi
  [ -n "$stale" ] && stale_list+=("$f" "$o")
  objs+=("$o")
done
# The stale ones MATCH_JOBS (default 4) at a time, under the build lock
# once and one memory limit for all of them.
if [ ${#stale_list[@]} -gt 0 ]; then
  printf '%s\n' "${stale_list[@]}" | flock "$XDG_RUNTIME_DIR/openyr-re-build.lock" \
    systemd-run --user --scope --quiet -p MemoryMax=8G \
    xargs -n 2 -P "${MATCH_JOBS:-4}" sh -c 'exec i686-w64-mingw32-g++-posix '"$flags"' -MMD -MF "$2.d" -c "$1" -o "$2"' sh
fi
cap i686-w64-mingw32-g++-posix -shared -static -o "$out/match.dll" "${objs[@]}" build-win32/src/libopenyr.a \
  -lwinmm -lversion -lgdi32 -lcomctl32 -limm32 -lddraw -lwsock32 -lole32 -loleaut32 -luuid -lshell32 -lopengl32
win() { echo "Z:$(realpath "$1" | tr / '\\')"; }
# A host that stalls between calls (match.cpp's stall guard, MATCH_STALL
# seconds, default 180), faults outside a call (Outside_Fault) or runs low
# on address space (a leaking case) reports the case and ends with 3; it is started again after that case, the
# report appended. Only a STALLED line this
# attempt printed counts: an abort (an uncaught C++ exception) also ends
# with 3, and an earlier attempt's line would start the same run again.
: > "$out/report.txt"
: > "$out/stderr.txt"
after=()
for attempt in $(seq 1 20); do
  lines=$(wc -l < "$out/report.txt")
  set +e
  "$WINE" "$out/match_host.exe" "$(win re/gamemd-spawn.exe)" "$(win "$out/match.dll")" \
    --known "$(win tools/oracle/match/known.txt)" "$@" "${after[@]}" 2>>"$out/stderr.txt" \
    | tee -a "$out/report.txt"
  status=${PIPESTATUS[0]}
  set -e
  stalled=$(tail -n +$((lines + 1)) "$out/report.txt" | grep -o '^STALLED 0x[0-9A-F]*' | tail -1 | cut -d' ' -f2)
  [ "$status" = 3 ] && [ -n "$stalled" ] || break
  echo "(the host ended in $stalled; starting it again after that case)"
  after=(--after "$stalled")
done
grep -v -i 'egl\|pci id\|^$' "$out/stderr.txt" >&2 || true
exit $status
