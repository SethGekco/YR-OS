#!/bin/bash
# Starts a game for play-testing, from a desktop shortcut or a terminal:
#
#   tools/play.sh yros        YR OS, brought up to the newest committed code
#                             first (see update below), from dist/yros
#   tools/play.sh original    the original executable, for comparison
#   tools/play.sh update      bring dist/yros up to date without playing,
#                             full rebuild allowed (the night runs call it)
#   tools/play.sh freeze      copy build-win32-opt/app/openyr.exe to
#                             dist/yros as it is (uncommitted work included)
#
# Update: when src, app and cmake have no uncommitted changes, builds
# build-win32-opt's openyr.exe, the optimized build (OPENYR_OPTIMIZE=ON,
# configured here the first time; OPENYR_PLAY_TREE names another tree)
# (only what changed since its last build, under the
# build lock every build takes) and copies it to dist/yros, with the commit
# in dist/yros/VERSION (the last commit that changed them). The last good
# copy is played instead, with a notification saying why, when the code has
# uncommitted changes (work in progress), another build holds the lock, the
# tree needs a full rebuild (no ninja log, or ninja changed since the last
# update: that runs overnight), or the build fails (dist/yros/build.log).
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

dist=$here/dist/yros
late=
tree=${OPENYR_PLAY_TREE:-$here/build-win32-opt}

# The optimized tree, configured if it is not yet.
configure() {
	[ -f "$tree/build.ninja" ] && return 0
	cmake -S "$here" -B "$tree" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$here/cmake/mingw-i686.cmake" -DOPENYR_OPTIMIZE=ON \
		>"$dist/configure.log" 2>&1
}

# update FULL: brings dist/yros up to the newest committed code (above);
# FULL=1 allows a full rebuild. Sets late to the reason when it could not.
update() {
	local full=$1 version tools pid status
	mkdir -p "$dist"
	version=$(git -C "$here" log -1 --format='%h %cd' --date=format:'%Y-%m-%d %H:%M' -- src app cmake CMakeLists.txt) || { late="no git history"; return; }
	if [ -n "$(git -C "$here" status --porcelain -- src app cmake CMakeLists.txt)" ]; then
		late="the newest code is still being edited"
		return
	fi
	tools=$(ninja --version)
	if [ "$full" != 1 ] && [ -f "$dist/VERSION" ] && [ "$(cat "$dist/VERSION")" = "$version" ] \
		&& [ "$(cat "$dist/NINJA" 2>/dev/null)" = "$tools" ]; then
		return
	fi
	if [ "$full" != 1 ] && { [ ! -f "$tree/.ninja_log" ] || [ "$(cat "$dist/NINJA" 2>/dev/null)" != "$tools" ]; }; then
		late="the build needs a full rebuild, which runs overnight"
		return
	fi
	configure || { late="the optimized build could not be configured (dist/yros/configure.log)"; return; }
	exec 9>"${XDG_RUNTIME_DIR:-/tmp}/openyr-re-build.lock"
	if ! flock -n 9; then
		exec 9>&-
		late="another build is running"
		return
	fi
	systemd-run --user --scope --quiet -p MemoryMax=10G ninja -C "$tree" -j6 app/openyr.exe >"$dist/build.log" 2>&1 &
	pid=$!
	sleep 3
	if kill -0 $pid 2>/dev/null; then
		if [ "$full" = 1 ]; then echo "updating to ${version%% *}"; else say "Updating YR OS to ${version%% *}..."; fi
	fi
	wait $pid
	status=$?
	exec 9>&-
	if [ $status -ne 0 ]; then
		late="the newest build failed (dist/yros/build.log)"
		return
	fi
	cmp -s "$tree/app/openyr.exe" "$dist/openyr.exe" || cp -pf "$tree/app/openyr.exe" "$dist/openyr.exe" || { late="could not copy the build"; return; }
	echo "$version" >"$dist/VERSION"
	echo "$tools" >"$dist/NINJA"
}

# Nothing starts (or builds) while a game is open.
ready() {
	if pgrep -f '[S]yringe\.exe' >/dev/null; then say "The modded game is running; close it first."; exit 125; fi
	if [ -e /tmp/.X11-unix/X17 ]; then say "A game is already open (display :17); close it first."; exit 2; fi
}

case $engine in
freeze)
	mkdir -p "$here/dist/yros"
	cp -pf "$tree/app/openyr.exe" "$here/dist/yros/openyr.exe" || exit 2
	echo "$(git -C "$here" log -1 --format='%h %cd' --date=format:'%Y-%m-%d %H:%M' -- src app cmake CMakeLists.txt) + $(basename "$tree") as it is" >"$dist/VERSION"
	echo "frozen: $(date -r "$here/dist/yros/openyr.exe" '+%Y-%m-%d %H:%M') build in dist/yros"
	exit 0
	;;
update)
	if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "not updated: the modded game is running"; exit 125; fi
	update 1
	[ -n "$late" ] && { echo "not updated: $late"; exit 1; }
	echo "dist/yros is $(cat "$dist/VERSION")"
	exit 0
	;;
yros)
	ready
	update 0
	exe=$dist/openyr.exe
	[ -f "$exe" ] || { say "No YR OS build yet: $late"; exit 2; }
	[ -n "$late" ] && say "Playing YR OS $(cat "$dist/VERSION" 2>/dev/null) for now: $late."
	set -- "$exe"
	export OPENYR_LOG=debug-yros.log
	# The freeze recorder (app/recorder.h) and Wine's log with times to
	# set beside its lines.
	export OPENYR_RECORD=${OPENYR_RECORD:-Records}
	export OPENYR_VERSION="$(cat "$dist/VERSION" 2>/dev/null)"
	export WINEDEBUG=${WINEDEBUG:-+timestamp,err+all,fixme-all}
	;;
original)
	ready
	export OPENYR_REFERENCE=1
	set --
	;;
*)
	echo "usage: tools/play.sh yros|original|update|freeze"
	exit 2
	;;
esac

export OPENYR_NESTED=1
# The recorder's host half: what Xephyr and the real screen show, beside
# each dump the game writes.
watcher=
if [ "$engine" = yros ] && [ "${OPENYR_RECORD:-0}" != 0 ]; then
	"$here/tools/recordwatch.sh" "$run/$OPENYR_RECORD" ":${OPENYR_NESTED_DISPLAY:-17}" "${DISPLAY:-:0}" $$ >/dev/null 2>&1 &
	watcher=$!
fi
"$here/tools/launch.sh" "$@" >"$run/play-$engine.txt" 2>&1
status=$?
[ -n "$watcher" ] && kill "$watcher" 2>/dev/null
[ -f "$run/wine.log" ] && cp -f "$run/wine.log" "$run/wine-$engine.log"
if grep -q 'Unhandled page fault\|Unhandled exception' "$run/wine-$engine.log" 2>/dev/null; then
	say "The $engine game crashed; Wine's report is in $run/wine-$engine.log"
elif [ $status -ne 0 ] && [ $status -ne 1 ]; then
	say "The $engine game did not start: $(tail -1 "$run/play-$engine.txt")"
fi
exit $status
