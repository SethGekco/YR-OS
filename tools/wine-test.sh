#!/bin/bash
# Runs one test executable of the 32-bit Windows build under Wine; ctest
# calls it as CMAKE_CROSSCOMPILING_EMULATOR. The prefix is this project's
# own (~/.wine-openyr-re, null display driver, no menu builder;
# tools/oracle/run_xcu.sh makes it). Never while the game runs.
# Wine hands its stderr on to the processes it starts (the desktop process
# a window-making test starts outlives the test), so stderr goes to a file
# that is printed after the test ends, and ctest is not left waiting on the
# pipe. winedbg is disabled: a crash ends the test with Wine's fault line.
if pgrep -f '[S]yringe\.exe' >/dev/null; then echo "the game is running; try later"; exit 125; fi
export WINEPREFIX=$HOME/.wine-openyr-re WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=;mshtml=;winedbg.exe=d" WINEDEBUG=-all
err=$(mktemp "${TMPDIR:-/tmp}/openyr-wine.XXXXXX")
"${WINE:-/opt/wine-staging/bin/wine}" "$@" 2>"$err"
status=$?
cat "$err" >&2
rm -f "$err"
exit $status
