#!/bin/bash
# Runs a Visual C++ 6.0 tool from tools/vc6/setup.sh's toolchain under Wine,
# in the current folder:
#
#   tools/vc6/run.sh cl /nologo /O2 /Gr /c file.cpp
#   tools/vc6/run.sh link|lib|dumpbin ...
set -u
[ $# -ge 1 ] || { echo "usage: tools/vc6/run.sh TOOL [ARGS...]"; exit 2; }
export WINEPREFIX=${VC6_PREFIX:-$HOME/.wine-vc6}
[ -d "$WINEPREFIX/drive_c/VC98/BIN" ] || { echo "no toolchain in $WINEPREFIX: run tools/vc6/setup.sh"; exit 2; }
export WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=" WINEDEBUG=-all
export INCLUDE='C:\VC98\INCLUDE;C:\VC98\ATL\INCLUDE' LIB='C:\VC98\LIB'
tool=$1
shift
wine "C:\\VC98\\BIN\\${tool^^}.EXE" "$@" 2>&1 | tr -d '\r'
exit "${PIPESTATUS[0]}"
