#!/bin/bash
# Counts the calls of the scenario's random generator from "Start Game"
# (or frame FIRST) to frame LAST, by the function that called, in the original executable and
# in openyr.exe, from one seed and with no input (tools/rngcount.c attached
# as a debugger), and sets the two side by side: the calls and draws of
# each function, then where the two sequences of calls first part.
#
#   tools/rngcount.sh [SEED] [LAST] [FIRST]   (seed 12345, frames 0 to 1)
#   RNGCOUNT_ONLY=ref|ours|none   one run only, or none (the comparison
#                                 of the calls kept)
#   RNGCOUNT_GENERATOR=global     the global generator (Randomizer::Global,
#                                 0x886B88) instead of the scenario's
#
# The calls go to build-win32/lockstep/rng-{ref,ours}.txt (rng-{ref,ours}-
# global.txt for the global generator). The original's
# callers are named from ledger/functions.tsv, openyr.exe's from its
# symbols. As tools/lockstep.sh: the skirmish RA2MD.INI of the run folder
# sets up, started by clicks on the nested display; never while the game
# (Syringe) runs.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
seed=${1:-12345}
last=${2:-1}
first=${3:-0}
out=$here/build-win32/lockstep
mkdir -p "$out"
export WINEPREFIX=${OPENYR_RUN_PREFIX:-$HOME/.wine-openyr-run}
export WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=;winedbg.exe=d"
wine=${WINE:-/opt/wine-staging/bin/wine}
run=$WINEPREFIX/drive_c/OpenYR
nd=${OPENYR_NESTED_DISPLAY:-17}
generator=${RNGCOUNT_GENERATOR:-scenario}
suffix=
[ "$generator" = global ] && suffix=-global

if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 125; fi
mkdir -p "$run"
i686-w64-mingw32-gcc -O2 -s -o "$run/rngcount.exe" "$here/tools/rngcount.c" || exit 2

click() {
	DISPLAY=:$nd xdotool mousemove "$1" "$2" sleep 0.3 mousedown 1 sleep 0.15 mouseup 1
}

symbol() {
	i686-w64-mingw32-nm -C "$run/openyr.exe" | awk -v name="$1" '{ s = $3; for (i = 4; i <= NF; ++i) s = s " " $i; if (s == name) { print $1; exit } }' | sed 's/^0*//'
}

offset() {
	# The 32-bit offset of a member: the number in a compile error.
	printf '#include <cstddef>\n#include "scenario/scenarioclass.h"\ntemplate <int N> struct Off;\nOff<offsetof(%s)> o;\n' "$1" \
		| i686-w64-mingw32-g++ -std=c++20 -fsyntax-only -Wno-invalid-offsetof -I"$here/src" -x c++ - 2>&1 \
		| grep -o 'Off<[0-9]*>' | head -1 | tr -dc 0-9 | xargs printf '%x'
}

play() {
	local kind=$1 name=$2 args
	echo "$kind: starting"
	if [ "$kind" = ref ]; then
		OPENYR_REFERENCE=1 OPENYR_NESTED=1 OPENYR_SEED=$seed "$here/tools/launch.sh" >"$out/rng-$kind-launch.txt" 2>&1 &
	else
		OPENYR_NESTED=1 OPENYR_SEED=$seed "$here/tools/launch.sh" >"$out/rng-$kind-launch.txt" 2>&1 &
	fi
	local launcher=$!
	sleep 40
	click 718 220; sleep 3
	click 718 304; sleep 6
	if [ "$kind" = ref ]; then
		object=a8b230@+218
		[ "$generator" = global ] && object=886b88
		args="65c780 65c7e0 $object a8ed84"
	else
		object=$(symbol ScenarioClass::Instance)@+$(offset 'ScenarioClass, Random')
		[ "$generator" = global ] && object=$(symbol Randomizer::Global)
		args="$(symbol 'Randomizer::Random()') $(symbol 'Randomizer::RandomRanged(int, int)')"
		args="$args $object $(symbol Unsorted::CurrentFrame)"
	fi
	# shellcheck disable=SC2086 # the arguments are words
	(cd "$run" && WINEDEBUG=-all "$wine" rngcount.exe "$name" 1800 $args "$last" "$first" >"$out/rng-$kind$suffix.txt" 2>"$out/rng-$kind$suffix.err") &
	local counter=$!
	sleep 3
	click 718 262
	wait "$counter"
	"$(dirname "$wine")/wineserver" -k
	wait "$launcher" 2>/dev/null
	echo "$kind: $(wc -l <"$out/rng-$kind$suffix.txt") calls"
}

only=${RNGCOUNT_ONLY:-}
[ "$only" != ours ] && [ "$only" != none ] && play ref gamemd-spawn.exe
[ "$only" != ref ] && [ "$only" != none ] && play ours openyr.exe
# PE symbols carry no sizes: a function ends where the next one starts.
i686-w64-mingw32-nm -C -n --defined-only "$run/openyr.exe" | grep -E '^[0-9a-f]+ [tT] ' >"$out/rng-ours-symbols.txt"

python3 - "$out" "$here/ledger/functions.tsv" "$suffix" <<'EOF'
import bisect
import difflib
import sys

out, ledger, suffix = sys.argv[1], sys.argv[2], sys.argv[3]

def table(rows):
    rows.sort()
    return [r[0] for r in rows], rows

def namer(starts, rows):
    def name(address):
        i = bisect.bisect_right(starts, address) - 1
        if i >= 0 and address < rows[i][0] + rows[i][1]:
            return rows[i][2]
        return '?%x' % address
    return name

ref_rows = []
for line in open(ledger):
    f = line.rstrip('\n').split('\t')
    if f[0].startswith('0x'):
        ref_rows.append((int(f[0], 16), int(f[1]), f[2].replace(' (?)', '')))
ours_rows = []
symbols = [line.split(None, 2) for line in open(out + '/rng-ours-symbols.txt')]
for i, f in enumerate(symbols):
    start = int(f[0], 16)
    end = int(symbols[i + 1][0], 16) if i + 1 < len(symbols) else start + 1
    ours_rows.append((start, max(end - start, 1), f[2].strip()))
names = {'ref': namer(*table(ref_rows)), 'ours': namer(*table(ours_rows))}

def plain(name):
    """One spelling for the ledger's names and the symbols' (typedefs,
    spaces, const)."""
    name = name.replace('CellStruct', 'Vector2D<short>').replace('CoordStruct', 'Vector3D<int>')
    name = name.replace(' const', '').replace('const ', '')
    return name.replace(' ', '')

def calls(kind):
    """(function, draws, kind, arguments, frame) per call, the draws from
    the next call's index."""
    lines = [l.split() for l in open('%s/rng-%s%s.txt' % (out, kind, suffix)) if l.strip()]
    name = names[kind]
    seq = []
    for l in lines:
        caller = name(int(l[3], 16))
        # Random called from inside RandomRanged (openyr.exe) is that call's.
        if l[0] == 'R' and caller.startswith('Randomizer::RandomRanged'):
            continue
        seq.append([plain(caller), int(l[2]), l[0], ' '.join(l[4:]), int(l[1])])
    for i, c in enumerate(seq):
        c[1] = (seq[i + 1][1] - c[1]) % 250 if i + 1 < len(seq) else None
    return seq

ref, ours = calls('ref'), calls('ours')
print('calls: reference %d, openyr %d' % (len(ref), len(ours)))

def totals(seq):
    t = {}
    for f, d, *_ in seq:
        n, k = t.get(f, (0, 0))
        t[f] = (n + 1, k + (d or 0))
    return t

tr, to = totals(ref), totals(ours)
print('%-70s %13s %13s' % ('function', 'ref calls/dr', 'ours calls/dr'))
for f in sorted(set(tr) | set(to), key=lambda f: -max(tr.get(f, (0, 0))[1], to.get(f, (0, 0))[1])):
    a, b = tr.get(f, (0, 0)), to.get(f, (0, 0))
    mark = '' if a == b else '  <>'
    print('%-70s %6d/%-6d %6d/%-6d%s' % (f[:70], a[0], a[1], b[0], b[1], mark))

# The first call made with the generator in another state, or of another
# kind, with other arguments or in another frame (the callers' names are
# not compared: the original inlines some functions openyr.exe calls):
# both start from the same seed, so up to there every call finds the same
# index.
for i, (a, b) in enumerate(zip(ref, ours)):
    if a[1:] != b[1:]:
        print('first call that differs: %d (draws, kind, arguments or frame)' % i)
        for k in range(max(0, i - 4), min(i + 3, len(ref), len(ours))):
            print('  %5d ref  %-60s %s %s draws %s frame %d' % (k, ref[k][0][:60], ref[k][2], ref[k][3], ref[k][1], ref[k][4]))
            print('  %5d ours %-60s %s %s draws %s frame %d' % (k, ours[k][0][:60], ours[k][2], ours[k][3], ours[k][1], ours[k][4]))
        break
else:
    print('the same draws, kinds, arguments and frames in the %d calls both made' % min(len(ref), len(ours)))

# Where the sequences of calling functions part.
sm = difflib.SequenceMatcher(None, [c[0] for c in ref], [c[0] for c in ours], autojunk=False)
shown = 0
for op, i1, i2, j1, j2 in sm.get_opcodes():
    if op == 'equal':
        continue
    print('%s: reference calls %d-%d, openyr calls %d-%d' % (op, i1, i2, j1, j2))
    for c in ref[i1:min(i2, i1 + 5)]:
        print('   ref  %s %s %s' % (c[0], c[2], c[3]))
    for c in ours[j1:min(j2, j1 + 5)]:
        print('   ours %s %s %s' % (c[0], c[2], c[3]))
    shown += 1
    if shown == 8:
        break
EOF
