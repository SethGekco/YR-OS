#!/bin/bash
# Starts openyr.exe under Wine with the game's base data and nothing else:
# no extension DLLs, no ddraw.dll wrapper, no loose INI files, so what runs
# is this tree's code over the stock archives. Never while the game runs.
#
# The run has its own Wine prefix (OPENYR_RUN_PREFIX, ~/.wine-openyr-run:
# the X11 display driver, no menu builder) and its own game folder in it
# (drive_c/OpenYR): the base archives are symbolic links into installed
# copies of the game (OPENYR_DATA, folders searched in order; the game only
# ever opens archives to read), and
# everything the game writes (RA2MD.INI, saves, logs) stays in that folder.
#
# The game draws in a Wine virtual desktop, so a display mode change never
# reaches the real screen (Wine makes a mode by resizing the game's window):
#   default            the desktop on the real display
#   OPENYR_NESTED=1    the desktop on a nested X server (Xephyr, display :17
#                      or OPENYR_NESTED_DISPLAY) in a window of its own, with
#                      Mesa's software OpenGL; Wine's desktop and DirectDraw
#                      need OpenGL, and this works when the GPU's does not
#                      (the driver's libraries upgraded without a reboot:
#                      every new OpenGL program on the real display fails).
#                      The window (tools/nestframe.py) follows the size of
#                      the game's mode; Xephyr's screen stays the desktop's
#   OPENYR_NESTED_MINIMIZED=1  that window starts minimized (test runs:
#                      screenshots come from the nested display itself,
#                      and a pointer passing over cannot scroll the game)
#   OPENYR_DESKTOP     the size of the desktop, 1024x768
#
#   tools/launch.sh [exe] [-- arguments for the game]
#   OPENYR_TIMEOUT=60   end the run after so many seconds (its prefix's
#                       processes alone; the log stays in the folder)
#   OPENYR_SHOT=path    with OPENYR_TIMEOUT, a screenshot (xwd) of the
#                       game's display just before the end
#   OPENYR_LOG=debug.log  the game's own debug prints (compiled out of
#                       the executable) into that file of the run folder
#   OPENYR_RECORD=Records  the freeze recorder (app/recorder.h) writing
#                       under that folder of the run folder: a summary
#                       line a second, a dump when the picture stops while
#                       the game goes on or on Ctrl+Shift+F12
#                       (tools/play.sh sets it, with tools/recordwatch.sh)
#   OPENYR_REFERENCE=1  the original executable (gamemd-spawn.exe from
#                       OPENYR_DATA) instead, in the same set-up, for
#                       reference pictures; tools/reflaunch.c, built here,
#                       plays the launcher's part for it
#   OPENYR_SEED=n       the seed of the next skirmish or campaign, for
#                       either executable (app/main.cpp, tools/reflaunch.c;
#                       tools/lockstep.sh plays one game with both)
#
# The game asks for its disc (CDDriveManagerClass::GetCDNumber: a CD-ROM
# drive labelled YR1 holding YR1.dsk) as the executable does; the prefix
# has one, drive R: (OPENYR_DISC_DRIVE), a folder of the prefix's that
# Wine shows as a CD-ROM with that label.
set -u
if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 125; fi
here=$(cd "$(dirname "$0")/.." && pwd)
exe=$here/build-win32/app/openyr.exe
if [ $# -gt 0 ] && [ "$1" != "--" ]; then exe=$1; shift; fi
[ "${1:-}" = "--" ] && shift
[ -f "$exe" ] || { echo "no $exe (build the build-win32 tree first)"; exit 2; }
# Folders holding the stock archives, searched in order (':' between).
data=${OPENYR_DATA:-$HOME/snap/cncra2yr/common/.wine/drive_c/Westwood/RA2:$HOME/.var/app/com.usebottles.bottles/data/bottles/bottles/RA2/drive_c/Westwood/RA2 Backup}
IFS=: read -r -a folders <<<"$data"
size=${OPENYR_DESKTOP:-1024x768}
# Every Wine call below runs with the menu builder off: on, a prefix's
# set-up repoints the desktop's wine-extension-*.desktop entries at it.
export WINEPREFIX=${OPENYR_RUN_PREFIX:-$HOME/.wine-openyr-run}
export WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=;winedbg.exe=d"
wine=${WINE:-/opt/wine-staging/bin/wine}
wineserver=$(dirname "$wine")/wineserver

nested=
if [ -n "${OPENYR_NESTED:-}" ]; then
	nd=:${OPENYR_NESTED_DISPLAY:-17}
	[ -e "/tmp/.X11-unix/X${nd#:}" ] && { echo "display $nd is taken (set OPENYR_NESTED_DISPLAY)"; exit 2; }
	# Xephyr in a window of tools/nestframe.py's, which follows the game's
	# window and crops Xephyr's screen; the screen stays the desktop's size,
	# as Wine's virtual desktop offers only the modes that fit the host's
	# screen (a screen shrunk to 640x480 refuses the menus' 800x600 after a
	# mission). Without the virtual desktop Wine would set Xephyr's own
	# modes, and it reaches 640x480 by turning Xephyr's 480x640 on its side.
	python3 "$here/tools/nestframe.py" ${OPENYR_NESTED_MINIMIZED:+--minimized} "$nd" "$size" OpenYR >/dev/null 2>&1 &
	nested=$!
	trap 'kill $nested 2>/dev/null' EXIT
	for _ in $(seq 50); do [ -e "/tmp/.X11-unix/X${nd#:}" ] && break; sleep 0.1; done
	export DISPLAY=$nd
fi

if [ ! -f "$WINEPREFIX/system.reg" ]; then
	# Made with the null display driver, then switched to X11: made with
	# X11 straight away, the set-up stalls when OpenGL fails.
	echo "making the prefix $WINEPREFIX"
	mkdir -p "$WINEPREFIX"
	printf 'WINE REGISTRY Version 2\n\n[Software\\\\Wine\\\\Drivers]\n"Graphics"="null"\n' >"$WINEPREFIX/user.reg"
	WINEDEBUG=-all "$(dirname "$wine")/wineboot" --init >/dev/null 2>&1
	"$wineserver" -w
	WINEDEBUG=-all "$wine" reg add 'HKCU\Software\Wine\Drivers' /v Graphics /d x11 /f >/dev/null 2>&1
	"$wineserver" -w
fi
# Wine's EGL path names the GPU's device, which Mesa will not render in
# software; GLX serves both displays.
WINEDEBUG=-all "$wine" reg add 'HKCU\Software\Wine\X11 Driver' /v UseEGL /d N /f >/dev/null 2>&1
"$wineserver" -w
# The game's disc: Wine reads a folder drive's label from .windows-label
# and its type from the registry.
disc=$WINEPREFIX/yr-disc
letter=${OPENYR_DISC_DRIVE:-r}
mkdir -p "$disc"
: >"$disc/YR1.dsk"
printf 'YR1' >"$disc/.windows-label"
ln -sfn "$disc" "$WINEPREFIX/dosdevices/$letter:"
WINEDEBUG=-all "$wine" reg add 'HKLM\Software\Wine\Drives' /v "$letter:" /d cdrom /f >/dev/null 2>&1
"$wineserver" -w
if grep -l "$(basename "$WINEPREFIX")" "$HOME"/.local/share/applications/*.desktop 2>/dev/null; then
	echo "warning: menu entries above point at the run prefix"
fi

run=$WINEPREFIX/drive_c/OpenYR
mkdir -p "$run"
# The base archives of Red Alert 2 and Yuri's Revenge. Where the install
# holds a name twice in different case, the larger file is taken.
for name in ra2.mix ra2md.mix language.mix langmd.mix maps01.mix maps02.mix mapsmd03.mix \
	multi.mix multimd.mix theme.mix thememd.mix movies01.mix movies02.mix movmd03.mix \
	binkw32.dll blowfish.dll; do
	for folder in "${folders[@]}"; do
		src=$(find "$folder" -maxdepth 1 -iname "$name" -type f -size +0 -printf '%s %p\n' 2>/dev/null | sort -n | tail -1 | cut -d' ' -f2-)
		if [ -n "$src" ]; then
			ln -sfn "$src" "$run/$(basename "$src")"
			break
		fi
	done
	[ -n "$src" ] || echo "note: no $name in OPENYR_DATA"
done
game=openyr.exe
if [ -n "${OPENYR_REFERENCE:-}" ]; then
	src=
	for folder in "${folders[@]}"; do
		src=$(find "$folder" -maxdepth 1 -iname gamemd-spawn.exe -type f 2>/dev/null | head -1)
		[ -n "$src" ] && break
	done
	[ -n "$src" ] || { echo "no gamemd-spawn.exe in OPENYR_DATA"; exit 2; }
	ln -sfn "$src" "$run/gamemd-spawn.exe"
	i686-w64-mingw32-gcc -O2 -s -o "$run/reflaunch.exe" "$here/tools/reflaunch.c" || exit 2
	game="reflaunch.exe gamemd-spawn.exe"
else
	cp -f "$exe" "$run/openyr.exe"
fi

log=$run/wine.log
cd "$run" || exit 2
echo "running $run/$game on $DISPLAY; Wine's output in $log"
# start /d: explorer looks for the program in the system folders alone.
# shellcheck disable=SC2086 # $game is one or two words
WINEDEBUG=${WINEDEBUG:-err+all,fixme-all} "$wine" explorer "/desktop=OpenYR,$size" start /d 'C:\OpenYR' $game "$@" >"$log" 2>&1 &
pid=$!
if [ -n "${OPENYR_TIMEOUT:-}" ]; then
	end=$((SECONDS + OPENYR_TIMEOUT))
	while kill -0 "$pid" 2>/dev/null && [ $SECONDS -lt $end ]; do sleep 1; done
	if kill -0 "$pid" 2>/dev/null; then
		if [ -n "${OPENYR_SHOT:-}" ]; then
			if [ -n "$nested" ]; then
				xwd -silent -root -out "$OPENYR_SHOT"
			else
				win=$(xdotool search --name '^OpenYR' 2>/dev/null | head -1)
				[ -n "$win" ] && xwd -silent -id "$win" -out "$OPENYR_SHOT"
			fi
		fi
		"$wineserver" -k
		echo "ended after ${OPENYR_TIMEOUT} s"
	fi
fi
wait "$pid"
status=$?
echo "exit $status"
exit $status
