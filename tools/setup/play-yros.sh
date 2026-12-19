#!/bin/bash
# Plays YR OS on Linux, under Wine, with your own copy of Yuri's Revenge.
#
#   ./play-yros.sh <your Yuri's Revenge folder>   the first time
#   ./play-yros.sh                                 after that
#   ./play-yros.sh -- -LIBRARY=Gamma12            arguments for the game
#
# The folder is the one holding gamemd.exe and the game's .mix files (from
# a CD install, The First Decade, the Ultimate Collection or another
# prefix's drive_c). It is remembered in ~/.config/yr-os/game-folder.
#
# What this does:
# - copies openyr.exe (beside this script) into that folder and gives it
#   the game's resources from your gamemd.exe (yros-setup), once per new
#   openyr.exe;
# - makes a Wine prefix of its own (~/.local/share/yr-os/wine, or
#   YROS_PREFIX) with a stand-in for the game's disc (drive R:, labelled
#   YR1): the game asks for its disc as the original does;
# - starts the game in a Wine virtual desktop the size of your screen
#   (YROS_DESKTOP=1280x1024 for another size, YROS_DESKTOP=off for none).
#
# Saved games and settings go into the game folder, as with the original.
# Wine's messages go to ~/.local/share/yr-os/wine.log.
set -u
here=$(cd "$(dirname "$0")" && pwd)
config=${XDG_CONFIG_HOME:-$HOME/.config}/yr-os
data=${XDG_DATA_HOME:-$HOME/.local/share}/yr-os
wine=${WINE:-wine}
command -v "$wine" >/dev/null || { echo "Wine is not installed (or set WINE to its program)."; exit 1; }

folder=
if [ $# -gt 0 ] && [ "$1" != "--" ]; then folder=$1; shift; fi
[ "${1:-}" = "--" ] && shift
if [ -z "$folder" ] && [ -f "$config/game-folder" ]; then folder=$(cat "$config/game-folder"); fi
[ -n "$folder" ] || { sed -n '2,8p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
folder=$(cd "$folder" 2>/dev/null && pwd) || { echo "No folder $folder."; exit 2; }
if ! ls "$folder" | grep -qix 'ra2md.mix'; then
	echo "$folder has no ra2md.mix: give the folder Yuri's Revenge is installed in."
	exit 2
fi
mkdir -p "$config" "$data"
printf '%s\n' "$folder" >"$config/game-folder"

# openyr.exe into the game folder, with the game's resources.
if [ "$here" != "$folder" ]; then
	# .yr-os-version: the checksum of the openyr.exe last copied (the copy
	# itself changes when it gets the resources).
	sum=$(sha256sum "$here/openyr.exe" | cut -d' ' -f1)
	if [ ! -f "$folder/openyr.exe" ] || [ "$(cat "$folder/.yr-os-version" 2>/dev/null)" != "$sum" ]; then
		cp "$here/openyr.exe" "$folder/openyr.exe" && printf '%s\n' "$sum" >"$folder/.yr-os-version" || exit 1
	fi
fi
"$here/yros-setup" "$folder" >/dev/null || exit 1

export WINEPREFIX=${YROS_PREFIX:-$data/wine}
export WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml="
if [ ! -f "$WINEPREFIX/system.reg" ]; then
	echo "Making the Wine prefix $WINEPREFIX (once)..."
	WINEDEBUG=-all "$wine" wineboot --init >/dev/null 2>&1
	"${WINESERVER:-wineserver}" -w 2>/dev/null
fi
# The disc: a folder Wine shows as a CD-ROM drive labelled YR1, holding
# YR1.dsk, which is what the game looks for.
disc=$WINEPREFIX/yr-disc
mkdir -p "$disc"
: >"$disc/YR1.dsk"
printf 'YR1' >"$disc/.windows-label"
ln -sfn "$disc" "$WINEPREFIX/dosdevices/r:"
WINEDEBUG=-all "$wine" reg add 'HKLM\Software\Wine\Drives' /v r: /d cdrom /f >/dev/null 2>&1

size=${YROS_DESKTOP:-}
if [ -z "$size" ]; then
	size=$(xdpyinfo 2>/dev/null | awk '/dimensions:/ {print $2; exit}')
	[ -n "$size" ] || size=1024x768
fi
cd "$folder" || exit 1
place=$(WINEDEBUG=-all "$wine" winepath -w "$folder" 2>/dev/null)
echo "Starting YR OS from $folder"
if [ "$size" = off ]; then
	exec "$wine" openyr.exe "$@" >"$data/wine.log" 2>&1
fi
exec "$wine" explorer "/desktop=YR-OS,$size" start /d "$place" openyr.exe "$@" >"$data/wine.log" 2>&1
