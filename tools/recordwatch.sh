#!/usr/bin/env bash
# The freeze recorder's host half (app/recorder.h is the game's; tools/play.sh
# starts this beside the game):
#
#   tools/recordwatch.sh RECORDS NESTED_DISPLAY HOST_DISPLAY PID
#
# Once a second it looks for a dump folder the game's recorder has just made
# under RECORDS (<session>/dump-*) and adds to it what only the host sees, at
# about the times the game takes its own pictures (a, then b 2 s later):
#   host_xephyr_a.xwd, _b   the nested display's own screen: what Wine's
#                           picture reached (xwud -in FILE shows one)
#   host_frame_a.xwd, _b    the window on the real display that shows it
#   host.txt                the game's, Wine's and Xephyr's processes and
#                           threads (state, CPU, where they wait) and the
#                           last 300 lines of wine.log
# It ends when process PID (the launch) ends.
records=$1
nested=$2
host=$3
parent=$4
run=$(dirname "$records")

capture() {
	local dir=$1 frame
	frame=$(DISPLAY=$host xwininfo -root -tree 2>/dev/null | awk '/ "OpenYR": / {print $1; exit}')
	xwd -display "$nested" -root -silent >"$dir/host_xephyr_a.xwd" 2>/dev/null
	[ -n "$frame" ] && xwd -display "$host" -id "$frame" -silent >"$dir/host_frame_a.xwd" 2>/dev/null
	{
		echo "$(date '+%F %T.%N') nested $nested, host $host, frame window ${frame:-not found}"
		echo
		ps -eo pid,ppid,stat,pcpu,rss,etime,wchan:24,args | grep -E '[o]penyr|[w]ineserver|[X]ephyr|[n]estframe|[e]xplorer'
		for p in $(pgrep -f '[o]penyr\.exe') $(pgrep -x Xephyr) $(pgrep -x wineserver); do
			echo
			echo "threads of $p ($(ps -o comm= -p "$p")):"
			ps -L -o tid,stat,pcpu,wchan:28,comm -p "$p"
		done
		echo
		echo "the last 300 lines of wine.log:"
		tail -n 300 "$run/wine.log" 2>/dev/null
	} >"$dir/host.txt" 2>&1
	sleep 2
	xwd -display "$nested" -root -silent >"$dir/host_xephyr_b.xwd" 2>/dev/null
	[ -n "$frame" ] && xwd -display "$host" -id "$frame" -silent >"$dir/host_frame_b.xwd" 2>/dev/null
}

declare -A seen
for dir in "$records"/*/dump-*/; do
	[ -d "$dir" ] && seen[$dir]=1
done
while kill -0 "$parent" 2>/dev/null; do
	sleep 1
	for dir in "$records"/*/dump-*/; do
		[ -d "$dir" ] || continue
		[ -n "${seen[$dir]:-}" ] && continue
		seen[$dir]=1
		capture "$dir" &
	done
done
wait
