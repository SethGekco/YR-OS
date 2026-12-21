#!/bin/bash
# The two downloads of a YR OS release:
#
#   tools/release.sh <version>
#
# writes re/release/<version>/: YR-OS-<version>-windows.zip,
# YR-OS-<version>-linux.tar.gz, SHA256SUMS.txt and notes.md (the release's
# text, for tools/publish.sh). Both downloads hold:
# - openyr.exe, built optimized from build-win32-opt (OPENYR_OPTIMIZE=ON;
#   brought up to date first, under the build lock) with that tree's own
#   link command for it, less the game's resources (app/gamemd_rsrc.obj),
#   and stripped;
# - yros-setup, which adds the resources from the player's own gamemd.exe
#   (tools/setup/yros_setup.cpp; yros-setup.exe in the Windows one);
# - README.txt (tools/setup/README-PLAY.txt), PLUGINS.txt (the players'
#   plugin guide, docs/USING_PLUGINS.md), LICENSE, and THIRD-PARTY.txt
#   (the licenses of the compiler's runtime linked into the programs);
# - Shaders/: the example picture effects for the Performance plugin
#   (docs/shaders/*.glsl; Effects= in docs/PLUGINS.md);
# - for Windows, YR1-stand-in-disc.iso: a stand-in for the game's disc,
#   for players without it (EA's digital releases have none). The game
#   asks for its disc as the original does (CDDriveManagerClass::
#   GetCDNumber: a CD-ROM drive labelled YR1 holding YR1.dsk); Windows
#   mounts the image as such a drive. It holds nothing of the disc: the
#   label and one empty file, as play-yros.sh's and tools/launch.sh's
#   folder drive;
# - for Linux, play-yros.sh, the Wine launcher.
# Checked before packing: openyr.exe has no resources, and once
# yros-setup gave it re/gamemd-spawn.exe's they are the original's
# (tools/rsrc.py compare).
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
version=${1:?usage: tools/release.sh <version>}
# The optimized build (OPENYR_OPTIMIZE=ON, CMakeLists.txt), configured the
# first time.
tree=$here/build-win32-opt
out=$here/re/release/$version
lock=${XDG_RUNTIME_DIR:-/tmp}/openyr-re-build.lock
if [ ! -f "$tree/build.ninja" ]; then
	cmake -S "$here" -B "$tree" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$here/cmake/mingw-i686.cmake" -DOPENYR_OPTIMIZE=ON || exit 1
fi
grep -q '^OPENYR_OPTIMIZE:BOOL=ON' "$tree/CMakeCache.txt" || { echo "release.sh: $tree is not configured with OPENYR_OPTIMIZE=ON"; exit 1; }
flock "$lock" systemd-run --user --scope -q -p MemoryMax=6G nice -n 5 ninja -C "$tree" -j2 app/openyr.exe
rm -rf "$out"
mkdir -p "$out/build" "$out/windows/YR-OS" "$out/linux/YR-OS"

# openyr.exe without the game's resources.
link=$(ninja -C "$tree" -t commands app/openyr.exe | tail -1)
case "$link" in
*" app/gamemd_rsrc.obj "*" -o app/openyr.exe "*) ;;
*) echo "release.sh: $tree's link command for app/openyr.exe is not the expected one"; exit 1 ;;
esac
link=$(printf '%s' "$link" | sed -e 's| app/gamemd_rsrc.obj | |' -e "s| -o app/openyr.exe | -o $out/build/openyr.exe |" \
	-e "s|--out-implib,app/libopenyr.dll.a|--out-implib,$out/build/libopenyr.dll.a|")
(cd "$tree" && bash -c "$link")
i686-w64-mingw32-strip -o "$out/build/openyr-stripped.exe" "$out/build/openyr.exe"
if i686-w64-mingw32-objdump -h "$out/build/openyr-stripped.exe" | grep -q '\.rsrc'; then
	echo "release.sh: openyr.exe has resources of its own"; exit 1
fi

# yros-setup for both, and the check.
i686-w64-mingw32-g++ -std=c++20 -O2 -static -s -o "$out/build/yros-setup.exe" "$here/tools/setup/yros_setup.cpp"
g++ -std=c++20 -O2 -static -s -o "$out/build/yros-setup" "$here/tools/setup/yros_setup.cpp"
mkdir -p "$out/build/check"
cp "$out/build/openyr-stripped.exe" "$out/build/check/openyr.exe"
"$out/build/yros-setup" "$here/re/gamemd-spawn.exe" "$out/build/check/openyr.exe"
python3 "$here/tools/rsrc.py" compare "$here/re/gamemd-spawn.exe" "$out/build/check/openyr.exe"

# The runtime's licenses.
{
	echo "YR OS's programs are built with GCC and mingw-w64, and carry parts of"
	echo "their runtime libraries (libstdc++ and libgcc under the GCC Runtime"
	echo "Library Exception; the mingw-w64 runtime and winpthreads). Their"
	echo "copyright and license notices follow."
	echo
	echo "==== mingw-w64 ===="
	cat /usr/share/doc/mingw-w64-i686-dev/copyright
	echo
	echo "==== GCC (mingw-w64 build) ===="
	cat /usr/share/doc/gcc-mingw-w64-base/copyright
} >"$out/build/THIRD-PARTY.txt"

# The stand-in disc: label YR1 (ISO 9660 and Joliet), one empty YR1.dsk.
mkdir -p "$out/build/disc"
: >"$out/build/disc/YR1.dsk"
if command -v genisoimage >/dev/null; then
	genisoimage -quiet -V YR1 -J -o "$out/build/YR1-stand-in-disc.iso" "$out/build/disc"
else
	xorriso -as mkisofs -quiet -V YR1 -J -o "$out/build/YR1-stand-in-disc.iso" "$out/build/disc"
fi
isoinfo -d -i "$out/build/YR1-stand-in-disc.iso" | grep -qx 'Volume id: YR1' \
	&& isoinfo -d -J -i "$out/build/YR1-stand-in-disc.iso" | grep -qx 'Volume id: YR1' \
	&& [ "$(isoinfo -J -f -i "$out/build/YR1-stand-in-disc.iso")" = /YR1.dsk ] \
	|| { echo "release.sh: the stand-in disc is not labelled YR1 with YR1.dsk alone"; exit 1; }

for kind in windows linux; do
	box=$out/$kind/YR-OS
	cp "$out/build/openyr-stripped.exe" "$box/openyr.exe"
	cp "$here/tools/setup/README-PLAY.txt" "$box/README.txt"
	cp "$here/docs/USING_PLUGINS.md" "$box/PLUGINS.txt"
	cp "$here/LICENSE" "$box/LICENSE.txt"
	cp "$out/build/THIRD-PARTY.txt" "$box/THIRD-PARTY.txt"
	mkdir -p "$box/Shaders"
	cp "$here"/docs/shaders/*.glsl "$box/Shaders/"
done
cp "$out/build/yros-setup.exe" "$out/build/YR1-stand-in-disc.iso" "$out/windows/YR-OS/"
cp "$out/build/yros-setup" "$here/tools/setup/play-yros.sh" "$out/linux/YR-OS/"
chmod +x "$out/linux/YR-OS/yros-setup" "$out/linux/YR-OS/play-yros.sh"
(cd "$out/windows" && zip -qr -X "../YR-OS-$version-windows.zip" YR-OS)
tar -C "$out/linux" --owner=0 --group=0 -czf "$out/YR-OS-$version-linux.tar.gz" YR-OS
(cd "$out" && sha256sum "YR-OS-$version-windows.zip" "YR-OS-$version-linux.tar.gz" >SHA256SUMS.txt)

# This version's section of docs/RELEASE_NOTES.md (none: left out).
changes=$(awk -v head="## $version" '$0 == head {f = 1; next} /^## / {f = 0} f' "$here/docs/RELEASE_NOTES.md" 2>/dev/null)
cat >"$out/notes.md" <<EOF
YR OS $version: an attempt at a carbon copy of Yuri's Revenge's program
(gamemd.exe 1.001), rebuilt as C++. **No fixes, no optimizations**: it is
meant to play exactly like the original, bugs included. Anything that plays
differently from the original is a bug: please open an issue.

**You need your own copy of Red Alert 2 with Yuri's Revenge, version
1.001.** These downloads contain none of the game's files. YR OS reads your
copy's archives (ra2md.mix, langmd.mix, ra2.mix, language.mix, multi.mix,
multimd.mix and blowfish.dll are required; maps, music and movies are
optional), and yros-setup copies the original program's dialogs, icons and
text from your own gamemd.exe. The README's "What you need from your own
copy of the game" lists every file and what it is for. Each download's
README.txt has the steps.

- **Windows**: YR-OS-$version-windows.zip. The game asks for its disc as
  the original does; without the disc, mount the included stand-in disc
  image (an empty image labelled YR1, nothing of the disc's contents).
  Not yet tried on Windows itself, only under Wine: reports welcome.
- **Linux**: YR-OS-$version-linux.tar.gz, the same program with a Wine
  launcher (play-yros.sh; needs Wine 9 or newer).

**What has been tested:** every function of the original program is
rewritten and has a test, and whole AI skirmishes play out frame for frame
like the original's. It has only run under Wine on one Linux machine and
been played by one person; there is no online play and no extension DLLs.
docs/STATUS.md has the details.

**Plugins** reproducing RockPatch, NPatch, NPatch Extended, NPSE 2.0, Ares
and Phobos tags are built in, plus LiveRules for changing a mod while
playing and Performance for speed and looks. They are off until a game
folder turns them on with a small openyr-libraries.ini. **PLUGINS.txt in
each download** explains what plugins are, where they come from, how to
turn them on and which ones a mod needs (also docs/USING_PLUGINS.md);
docs/PLUGINS.md is for writing your own. None has yet been compared side
by side with the real extension in a game.

$changes

Free software under the GNU GPL, version 3 or later. Not made, endorsed or
supported by Electronic Arts, which owns Command & Conquer, Red Alert 2,
Yuri's Revenge and their files.
EOF
ls -la "$out"/*.zip "$out"/*.tar.gz
cat "$out/SHA256SUMS.txt"
