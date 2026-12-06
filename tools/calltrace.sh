#!/bin/bash
# Follows one function in the original executable and in openyr.exe from
# frame FIRST to frame LAST of one skirmish, from one seed and with no
# input (tools/calltrace.c attached as a debugger): each call's object,
# caller and answer and the object's values on the way in and out, the
# two runs side by side.
#
#   tools/calltrace.sh SEED FIRST LAST REFADDR 'OURS SYMBOL' HEADER \
#       [LABEL=REFCHAIN:OURSCHAIN ...]
#   tools/calltrace.sh 12345 2860 2870 73d630 'UnitClass::Mission_Unload()' \
#       unit/unitclass.h status=+bc:+%UnitClass.MissionStatus%
#
# REFADDR is the original's address of the function; the symbol is
# openyr.exe's (as `nm -C` prints it). The chains start at the object
# (tools/calltrace.c); in OURSCHAIN, %Class.Member% is that member's
# 32-bit offset, worked out with HEADER included (a path under src/).
#   CALLTRACE_ONLY=ref|ours|none   one run only, or none
# The calls go to build-win32/lockstep/call-{ref,ours}.txt. As
# tools/rngcount.sh: the skirmish RA2MD.INI of the run folder sets up,
# started by clicks on the nested display; never while the game
# (Syringe) runs.
set -u
[ $# -ge 6 ] || { sed -n '2,21p' "$0"; exit 2; }
here=$(cd "$(dirname "$0")/.." && pwd)
seed=$1 first=$2 last=$3 refaddr=$4 oursname=$5 header=$6
shift 6
out=$here/build-win32/lockstep
mkdir -p "$out"
export WINEPREFIX=${OPENYR_RUN_PREFIX:-$HOME/.wine-openyr-run}
export WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=;winedbg.exe=d"
wine=${WINE:-/opt/wine-staging/bin/wine}
run=$WINEPREFIX/drive_c/OpenYR
nd=${OPENYR_NESTED_DISPLAY:-17}

if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 125; fi
mkdir -p "$run"
i686-w64-mingw32-gcc -O2 -s -o "$run/calltrace.exe" "$here/tools/calltrace.c" || exit 2

click() {
	DISPLAY=:$nd xdotool mousemove "$1" "$2" sleep 0.3 mousedown 1 sleep 0.15 mouseup 1
}

symbol() {
	i686-w64-mingw32-nm -C "$here/build-win32/app/openyr.exe" | awk -v name="$1" '{ s = $3; for (i = 4; i <= NF; ++i) s = s " " $i; if (s == name) { print $1; exit } }' | sed 's/^0*//'
}

offset() {
	# The 32-bit offset of a member: the number in a compile error.
	printf '#include <cstddef>\n#include "%s"\ntemplate <int N> struct Off;\nOff<offsetof(%s)> o;\n' "$header" "$1" \
		| i686-w64-mingw32-g++ -std=c++20 -fsyntax-only -Wno-invalid-offsetof -I"$here/src" -x c++ - 2>&1 \
		| grep -o 'Off<[0-9]*>' | head -1 | tr -dc 0-9 | xargs printf '%x'
}

refs=()
ours=()
for spec in "$@"; do
	label=${spec%%=*}
	chains=${spec#*=}
	ref=${chains%%:*}
	mine=${chains#*:}
	while [[ $mine =~ %([A-Za-z_0-9]*)\.([A-Za-z_0-9.]*)% ]]; do
		off=$(offset "${BASH_REMATCH[1]}, ${BASH_REMATCH[2]}")
		[ -n "$off" ] || { echo "no offset for ${BASH_REMATCH[0]}"; exit 2; }
		mine=${mine/"${BASH_REMATCH[0]}"/$off}
	done
	refs+=("$label=$ref")
	ours+=("$label=$mine")
done
oursaddr=$(symbol "$oursname")
[ -n "$oursaddr" ] || { echo "no symbol $oursname"; exit 2; }

play() {
	local kind=$1 name=$2 frame function
	shift 2
	echo "$kind: starting"
	if [ "$kind" = ref ]; then
		OPENYR_REFERENCE=1 OPENYR_NESTED=1 OPENYR_SEED=$seed "$here/tools/launch.sh" >"$out/call-$kind-launch.txt" 2>&1 &
		frame=a8ed84 function=$refaddr
	else
		OPENYR_NESTED=1 OPENYR_SEED=$seed "$here/tools/launch.sh" >"$out/call-$kind-launch.txt" 2>&1 &
		frame=$(symbol Unsorted::CurrentFrame) function=$oursaddr
	fi
	local launcher=$!
	sleep 40
	click 718 220; sleep 3
	click 718 304; sleep 6
	(cd "$run" && WINEDEBUG=-all "$wine" calltrace.exe "$name" 1800 "$function" "$frame" "$first" "$last" "$@" \
		>"$out/call-$kind.txt" 2>"$out/call-$kind.err") &
	local tracer=$!
	sleep 3
	click 718 262
	wait "$tracer"
	"$(dirname "$wine")/wineserver" -k
	wait "$launcher" 2>/dev/null
	echo "$kind: $(grep -c '^E' "$out/call-$kind.txt") calls"
}

only=${CALLTRACE_ONLY:-}
[ "$only" != ours ] && [ "$only" != none ] && play ref gamemd-spawn.exe "${refs[@]}"
[ "$only" != ref ] && [ "$only" != none ] && play ours openyr.exe "${ours[@]}"

python3 - "$out" <<'EOF'
import sys
out = sys.argv[1]
def lines(kind):
    rows = [l.split() for l in open('%s/call-%s.txt' % (out, kind)) if l.strip()]
    return rows[0][1:] if rows and rows[0][0] == '#' else [], [r for r in rows if r[0] in 'EX']
labels, ref = lines('ref')
_, ours = lines('ours')
print('%-4s %-6s %-30s | %-30s   (labels: %s)' % ('', 'frame', 'reference', 'openyr', ' '.join(labels)))
for i in range(max(len(ref), len(ours))):
    a = ref[i] if i < len(ref) else []
    b = ours[i] if i < len(ours) else []
    # Objects and callers differ between the executables: the frame, the
    # answer (X) and the values are compared.
    def key(r):
        if not r:
            return None
        return [r[0], r[1]] + (r[3:] if r[0] == 'X' else r[4:])
    mark = '' if key(a) == key(b) else '  <>'
    show = lambda r: ' '.join([r[0], r[1]] + (r[3:] if r[0] == 'X' else r[4:])) if r else '-'
    print('%4d %-37s | %-37s%s' % (i, show(a), show(b), mark))
EOF
