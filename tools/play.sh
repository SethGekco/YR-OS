#!/bin/bash
# Starts a game for play-testing, from a desktop shortcut or a terminal:
#
#   tools/play.sh yros        YR OS: this tree's frozen test build,
#                             dist/yros/openyr.exe (tools/play.sh freeze
#                             copies the current build there)
#   tools/play.sh original    the original executable, for comparison
#   tools/play.sh freeze      copy build-win32/app/openyr.exe to dist/yros
#
# Every engine runs in the same game folder (tools/launch.sh's run folder),
# so the saves and settings are shared: a problem seen in one can be loaded
# in the others. Which one has it tells where it comes from:
#   in the original too       the game's own behavior (kept on purpose)
#   in YR OS, not the original  a YR OS bug
#   in the new engine only    a new engine bug
# After a run, the folder keeps that engine's logs: wine-<engine>.log (Wine's
# errors, crashes) and, for YR OS, debug-yros.log (the game's debug prints).
#
# One game at a time: the nested window (display :17) holds one.
set -u
here=$(cd "$(dirname "$0")/.." && pwd)
engine=${1:-yros}
run=${OPENYR_RUN_PREFIX:-$HOME/.wine-openyr-run}/drive_c/OpenYR

say() {
	echo "$1"
	[ -t 1 ] || notify-send -a "YR OS" "YR OS" "$1" 2>/dev/null
}

case $engine in
freeze)
	mkdir -p "$here/dist/yros"
	cp -pf "$here/build-win32/app/openyr.exe" "$here/dist/yros/openyr.exe" || exit 2
	echo "frozen: $(date -r "$here/dist/yros/openyr.exe" '+%Y-%m-%d %H:%M') build in dist/yros"
	exit 0
	;;
yros)
	exe=$here/dist/yros/openyr.exe
	[ -f "$exe" ] || { say "No frozen YR OS build yet: run tools/play.sh freeze"; exit 2; }
	set -- "$exe"
	export OPENYR_LOG=debug-yros.log
	;;
original)
	export OPENYR_REFERENCE=1
	set --
	;;
*)
	echo "usage: tools/play.sh yros|original|freeze"
	exit 2
	;;
esac

if pgrep -f '[S]yringe\.exe' >/dev/null; then say "The modded game is running; close it first."; exit 125; fi
if [ -e /tmp/.X11-unix/X17 ]; then say "A game is already open (display :17); close it first."; exit 2; fi
export OPENYR_NESTED=1
"$here/tools/launch.sh" "$@" >"$run/play-$engine.txt" 2>&1
status=$?
[ -f "$run/wine.log" ] && cp -f "$run/wine.log" "$run/wine-$engine.log"
if grep -q 'Unhandled page fault\|Unhandled exception' "$run/wine-$engine.log" 2>/dev/null; then
	say "The $engine game crashed; Wine's report is in $run/wine-$engine.log"
elif [ $status -ne 0 ] && [ $status -ne 1 ]; then
	say "The $engine game did not start: $(tail -1 "$run/play-$engine.txt")"
fi
exit $status
