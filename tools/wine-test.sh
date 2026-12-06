#!/bin/bash
# Runs one test executable of the 32-bit Windows build (build-win32) under
# Wine; ctest calls it as CMAKE_CROSSCOMPILING_EMULATOR. The prefix is
# this project's own (~/.wine-openyr-re, null display driver, no menu
# builder; tools/oracle/run_xcu.sh makes it). Never while the game runs.
if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 125; fi
export WINEPREFIX=$HOME/.wine-openyr-re WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=" WINEDEBUG=-all
exec "${WINE:-/opt/wine-staging/bin/wine}" "$@"
