#!/bin/bash
# Assembles the Visual C++ 6.0 toolchain gamemd was built with, from two
# discs you own, without running any installer:
#
#   tools/vc6/setup.sh EN_VS6_ENT_CD1.ISO TNSB9908.ISO [DEST]
#
#   EN_VS6_ENT_CD1.ISO  Visual Studio 6.0 Enterprise, disc 1
#                       (643,276,800 bytes, sha256 d38250b8...)
#   TNSB9908.ISO        TechNet, August 1999 (593,764,352 bytes,
#                       sha256 f3eefbd0...), for Visual Studio 6.0 SP3
#   DEST                default ~/toolchains/vc6-8447
#
# gamemd's Rich header names the compilers: its own 514 objects carry
# the C/C++ stamp of build 8447 (the SP3 back end, C2.DLL 12.00.8447), the
# C runtime's objects 8168 (VC6 as released) and MASM 6.13.7299. The result:
#   DEST/VC98    BIN (CL.EXE 12.00.8168 driver, C1/C1XX 12.00.8472, C2
#                12.00.8447 = SP3's msvcep.dll, LINK 6.00.8447, MSPDB60),
#                INCLUDE, LIB, ATL, CRT (with SP3's files over disc 1's)
#   ~/.wine-vc6  a Wine prefix whose C:\VC98 is DEST/VC98 (tools/vc6/run.sh)
# Checked 12-08: HouseClass::Clamp_To_Rect (0x506CD0) from src compiles to
# gamemd's 128 bytes with /O2 /Gr. Nothing of Microsoft's goes in the repo.
set -eu
cd1=$1 technet=$2
dest=${3:-$HOME/toolchains/vc6-8447}
prefix=${VC6_PREFIX:-$HOME/.wine-vc6}
check() { # file size sha256-prefix
	[ "$(stat -c %s "$1")" = "$2" ] || { echo "$1: not $2 bytes"; exit 2; }
	sha256sum "$1" | grep -q "^$3" || { echo "$1: sha256 does not start $3"; exit 2; }
}
check "$cd1" 643276800 d38250b86c3bef0d
check "$technet" 593764352 f3eefbd0b7d7958a
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$dest"
rm -rf "$dest/VC98"
7z x -y -bso0 -bsp0 -o"$work/cd1" "$cd1" 'VC98/BIN/*' 'VC98/INCLUDE/*' 'VC98/LIB/*' 'VC98/ATL/*' 'VC98/CRT/*' \
	'COMMON/MSDEV98/BIN/MSPDB60.DLL' 'COMMON/MSDEV98/BIN/MSDIS110.DLL' 'COMMON/MSDEV98/BIN/MSOBJ10.DLL'
mv "$work/cd1/VC98" "$dest/VC98"
cp -p "$work/cd1/COMMON/MSDEV98/BIN/"*.DLL "$dest/VC98/BIN/"
7z x -y -bso0 -bsp0 -o"$work/sp3" "$technet" 'VSTUDIO/SP3/VS6SP3_1.EXE' 'VSTUDIO/SP3/VS6SP3_5.EXE'
7z x -y -bso0 -bsp0 -o"$work/sp3" "$work/sp3/VSTUDIO/SP3/VS6SP3_1.EXE" msvcep.dll
7z x -y -bso0 -bsp0 -o"$work/sp3" "$work/sp3/VSTUDIO/SP3/VS6SP3_5.EXE" VS6sp3_4.cab
# The cab is the middle of a set: files running into its neighbours fail
# (one debug MFC library), the rest come out.
cabextract -q -F 'vc98/*' -d "$work/cab" "$work/sp3/VS6sp3_4.cab" 2>/dev/null || true
python3 - "$work/cab/vc98" "$dest/VC98" <<'PY'
import os, shutil, sys
src, dst = sys.argv[1], sys.argv[2]
def resolve(base, rel):  # the disc's names are upper case, the cab's lower
    cur = base
    for part in rel.split('/'):
        names = {n.lower(): n for n in os.listdir(cur)} if os.path.isdir(cur) else {}
        cur = os.path.join(cur, names.get(part.lower(), part.upper() if '.' not in part else part))
    return cur
for root, _, files in os.walk(src):
    for name in files:
        path = os.path.join(root, name)
        if name.lower() == 'nafxcwd.lib' or os.path.getsize(path) == 0:
            continue
        target = resolve(dst, os.path.relpath(path, src))
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copy2(path, target)
PY
cp -f "$work/sp3/msvcep.dll" "$dest/VC98/BIN/C2.DLL"
# Six headers of the library are on the disc under 8.3 names; the
# installer gave them their long ones (<exception> includes them so).
for pair in ALGRITHM:ALGORITHM FCTIONAL:FUNCTIONAL STDXCEPT:STDEXCEPT STREAMBF:STREAMBUF STRSTREM:STRSTREAM \
	XCEPTION:EXCEPTION; do
	cp -p "$dest/VC98/INCLUDE/${pair%%:*}" "$dest/VC98/INCLUDE/${pair##*:}"
done
if [ ! -d "$prefix" ]; then
	WINEPREFIX=$prefix WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=" WINEDEBUG=-all wineboot -i >/dev/null 2>&1
	WINEPREFIX=$prefix wineserver -w
fi
ln -sfn "$dest/VC98" "$prefix/drive_c/VC98"
echo "VC6 in $dest/VC98, prefix $prefix"
