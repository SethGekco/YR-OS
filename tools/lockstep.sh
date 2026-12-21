#!/bin/bash
# Plays one skirmish twice from the same seed with no input after "Start
# Game": once with the original executable (gamemd-spawn.exe, through
# tools/launch.sh OPENYR_REFERENCE=1), once with openyr.exe. While each
# runs, tools/watch.c samples every frame: the frame counter, both random
# generators (their two indices and a hash of their 250-word tables), the
# first houses' money and the counts of houses, units, buildings, infantry,
# aircraft and projectiles in flight. The same game played the same way gives the same lines;
# the script prints the first frame where a value parts and keeps parting.
#
#   tools/lockstep.sh [SECONDS] [SEED]     (60 seconds of play, seed 12345)
#   LOCKSTEP_ONLY=ref|ours   one run only (the other's samples are kept)
#   LOCKSTEP_EXE=path        openyr.exe from elsewhere (an optimized
#                            build's, build-win32-opt) instead of build-win32's
#   LOCKSTEP_ARGS=words      openyr.exe's arguments (-LIBRARY=Performance)
#
# The samples go to build-win32/lockstep/{ref,ours}.txt. The skirmish is
# the one RA2MD.INI of the run folder sets up (the last one played there),
# started through the menus by clicks on the nested display (Xephyr :17,
# OPENYR_NESTED). Never while the game (Syringe) runs.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
seconds=${1:-60}
seed=${2:-12345}
out=$here/build-win32/lockstep
mkdir -p "$out"
export WINEPREFIX=${OPENYR_RUN_PREFIX:-$HOME/.wine-openyr-run}
export WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=;winedbg.exe=d"
wine=${WINE:-/opt/wine-staging/bin/wine}
run=$WINEPREFIX/drive_c/OpenYR
nd=${OPENYR_NESTED_DISPLAY:-17}

if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 125; fi
i686-w64-mingw32-gcc -O2 -s -o "$run/watch.exe" "$here/tools/watch.c" || exit 2

click() {
	DISPLAY=:$nd xdotool mousemove "$1" "$2" sleep 0.3 mousedown 1 sleep 0.15 mouseup 1
}

# The addresses: the original's own; openyr.exe's from its symbols (the
# copy the run folder holds, made by launch.sh) and its 32-bit offsets.
specs_ref() {
	echo frame=a8ed84 \
		g1=886b88+4 g2=886b88+8 gt=886b88+c#250 \
		s1=a8b230@+21c s2=a8b230@+220 st=a8b230@+224#250 \
		houses=a80228+10 m0=a80228+4@@+30c m1=a80228+4@+4@+30c m2=a80228+4@+8@+30c m3=a80228+4@+c@+30c \
		units=8b4108+10 buildings=a8eb40+10 infantry=a83de8+10 aircraft=a8e390+10 \
		bullets=a8ed40+10 \
		flags=a8b230@ \
		sp0=b0f4ec@@+f4@ sp1=b0f4ec@+4@+f4@ sp2=b0f4ec@+8@+f4@ sp3=b0f4ec@+c@+f4@ \
		gr0=b0f4ec@@+110@ gr1=b0f4ec@+4@+110@ gr2=b0f4ec@+8@+110@ gr3=b0f4ec@+c@+110@
}

symbol() {
	i686-w64-mingw32-nm -C "$run/openyr.exe" | awk -v name="$1" '{ s = $3; for (i = 4; i <= NF; ++i) s = s " " $i; if (s == name) { print $1; exit } }' | sed 's/^0*//'
}

offset() {
	# The 32-bit offset of a member: the number in a compile error.
	printf '#include <cstddef>\n#include "house/houseclass.h"\n#include "scenario/scenarioclass.h"\n#include "types/tiberiumclass.h"\ntemplate <int N> struct Off;\nOff<offsetof(%s)> o;\n' "$1" \
		| i686-w64-mingw32-g++ -std=c++20 -fsyntax-only -Wno-invalid-offsetof -I"$here/src" -x c++ - 2>&1 \
		| grep -o 'Off<[0-9]*>' | head -1 | tr -dc 0-9 | xargs printf '%x'
}

specs_ours() {
	local frame global scenario houses units buildings infantry aircraft random balance tiberium spread growth
	frame=$(symbol Unsorted::CurrentFrame)
	global=$(symbol Randomizer::Global)
	scenario=$(symbol ScenarioClass::Instance)
	houses=$(symbol HouseClass::Array)
	units=$(symbol InitialValues::UnitClass_Array)
	buildings=$(symbol InitialValues::BuildingClass_Array)
	infantry=$(symbol InitialValues::InfantryClass_Array)
	aircraft=$(symbol InitialValues::AircraftClass_Array)
	local bullets
	bullets=$(symbol BulletClass::Array)
	random=$(offset 'ScenarioClass, Random')
	balance=$(offset 'HouseClass, Balance')
	tiberium=$(symbol TiberiumClass::Array)
	# The logics' queue pointers (each logic's second word).
	spread=$(printf %x $((16#$(offset 'TiberiumClass, SpreadLogic') + 4)))
	growth=$(printf %x $((16#$(offset 'TiberiumClass, GrowthLogic') + 4)))
	local r=$((16#$random))
	echo frame=$frame \
		g1=$global+4 g2=$global+8 gt=$global+c#250 \
		s1=$scenario@+$(printf %x $((r + 4))) s2=$scenario@+$(printf %x $((r + 8))) st=$scenario@+$(printf %x $((r + 12)))#250 \
		houses=$houses+10 m0=$houses+4@@+$balance m1=$houses+4@+4@+$balance m2=$houses+4@+8@+$balance m3=$houses+4@+c@+$balance \
		units=$units+10 buildings=$buildings+10 infantry=$infantry+10 aircraft=$aircraft+10 \
		bullets=$bullets+10 \
		flags=$scenario@ \
		sp0=$tiberium+4@@+$spread@ sp1=$tiberium+4@+4@+$spread@ sp2=$tiberium+4@+8@+$spread@ sp3=$tiberium+4@+c@+$spread@ \
		gr0=$tiberium+4@@+$growth@ gr1=$tiberium+4@+4@+$growth@ gr2=$tiberium+4@+8@+$growth@ gr3=$tiberium+4@+c@+$growth@
}

play() {
	local kind=$1 name=$2
	echo "$kind: starting"
	if [ "$kind" = ref ]; then
		OPENYR_REFERENCE=1 OPENYR_NESTED=1 OPENYR_SEED=$seed "$here/tools/launch.sh" >"$out/$kind-launch.txt" 2>&1 &
	else
		# shellcheck disable=SC2086 # no path or one
		OPENYR_NESTED=1 OPENYR_SEED=$seed "$here/tools/launch.sh" ${LOCKSTEP_EXE:-} ${LOCKSTEP_ARGS:+-- $LOCKSTEP_ARGS} >"$out/$kind-launch.txt" 2>&1 &
	fi
	local launcher=$!
	sleep 40
	click 718 220; sleep 3
	click 718 304; sleep 6
	local specs
	if [ "$kind" = ref ]; then specs=$(specs_ref); else specs=$(specs_ours); fi
	echo "$specs" >"$out/$kind-specs.txt"
	click 718 262
	# shellcheck disable=SC2086 # the specs are words
	(cd "$run" && WINEDEBUG=-all "$wine" watch.exe "$name" $((seconds + 45)) $specs >"$out/$kind.txt" 2>"$out/$kind-watch.err")
	"$(dirname "$wine")/wineserver" -k
	wait "$launcher" 2>/dev/null
	echo "$kind: $(wc -l <"$out/$kind.txt") lines"
}

only=${LOCKSTEP_ONLY:-}
[ "$only" != ours ] && play ref gamemd-spawn.exe
[ "$only" != ref ] && play ours openyr.exe

python3 - "$out/ref.txt" "$out/ours.txt" <<'EOF'
import sys

def rows(path):
    """The samples of the last game in the file (from its frame 0 on), by frame."""
    lines = [l.split() for l in open(path) if l.strip()]
    head, lines = lines[0], lines[1:]
    game = []
    for l in lines:
        if l[0] == '-':
            continue
        if game and int(l[0]) < int(game[-1][0]):
            game = []
        game.append(l)
    return head, {int(l[0]): l[1:] for l in game}

head, ref = rows(sys.argv[1])
_, ours = rows(sys.argv[2])
common = sorted(set(ref) & set(ours))
print('frames: reference %d (to %d), openyr %d (to %d), both %d' % (
    len(ref), max(ref, default=-1), len(ours), max(ours, default=-1), len(common)))
labels = head[1:]
first = {}
for i, label in enumerate(labels):
    run = 0
    for f in common:
        if ref[f][i] != ours[f][i]:
            run += 1
            if run == 5 and label not in first:
                first[label] = start
            if run == 1:
                start = f
        else:
            run = 0
if not first:
    print('the same in every common frame (a value may differ in single frames: a sample taken part way through one)')
else:
    for label, f in sorted(first.items(), key=lambda kv: kv[1]):
        i = labels.index(label)
        print('%-9s parts from frame %d: reference %s, openyr %s' % (label, f, ref[f][i], ours[f][i]))
    f = min(first.values())
    print('at frame %d:' % f)
    print('  ' + ' '.join(labels))
    print('  ref  ' + ' '.join(ref[f]))
    print('  ours ' + ' '.join(ours[f]))
EOF
