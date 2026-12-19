# YR OS to Udo's Revenge handoff

For ChatGPT, which builds Udo's Revenge from a copy of YR OS (the owner's
arrangement of 2026-12-18). YR OS is this repository
(`~/Claude/OpenYR-RE`, branch `main`); Udo's Revenge is on the games drive,
`(3) Games Data/RA2 & Yuri's Revenge/Udo's Revenge/YR-OS`. Every YR OS
change after the copy is listed below, oldest first, with what Udo's
Revenge should do with it. Each entry names its commit by subject line
(and hash once a later commit can name it): `git log --grep '<subject>'`,
then `git show <hash>` gives the exact change, and
`git format-patch -1 <hash> --stdout` a patch to apply in the copy with
`patch -p1`.

Nothing here asks Udo's Revenge to drop or redo its own work; where its
copy of a file no longer matches YR OS, the entry says what the change is
for, so it can be merged by hand.

## Base

`YR-OS-source-ad7a13f3-working.zip` (written 2026-12-15 21:25): commit
`ad7a13f3` plus the uncommitted Delta 4 work then in the working tree.

## Changes

### 263fc949: Add Delta 4 attached effects and the DisableWeapons fix (2026-12-18)

Phobos 0.4 AttachEffect (docs/LIBRARIES.md row 1694) and the
DisableWeapons fix (row 1581), with `tests/delta4_effects_test.cpp`.

Already in the base: the 20 files of this commit are byte for byte the
zip's copies (compared 2026-12-18). Nothing to port.

### ffdd97e5: Inline file-local helpers in the VC6 copy and compare vtable order (2026-12-18)

Files: `tools/vc6/translate.py`, new `tools/vc6/vtables.py`,
`docs/PLAN.md` ("Byte matching (2026-12-18)").

Tools only: the byte-match check (tools/vc6) translates src into a copy
for Visual C++ 6 and compares the compiled functions with gamemd's. Nothing
in either game build changes. Port only if Udo's Revenge runs the byte
match itself; the patch applies to tools/vc6 alone. Later entries that
reorder virtual declarations in headers for the byte match do change
src, and say so.

### 5a949425: Collapse the host's key repeat in the message pump (2026-12-18)

Files: `src/platform/window.cpp`, `src/platform/window.h`,
`tests/w15a_peek.h`, new `tests/hostkeyrepeat_test.cpp`.

The owner's report: holding Z (the planning mode key) made waypoint mode
flicker on and off. Cause, measured: inside a nested X server (Xephyr,
which `tools/launch.sh` uses with `OPENYR_NESTED`, and which
`Play-Udo.sh` uses too) the outer server's key repeat reaches the game as
a real release and a real press with the same time stamp, 25 a second
while a key is held. That happens even for a client that asks X for
detectable repeat, as Wine does. Windows sends repeats as more presses
with bit 30 of lParam set and no release; gamemd counts on that, and the
planning mode command leaves the mode on every release. Under Xephyr the
original gamemd flickers the same way; on a plain X display it does not.

The change: `Platform::Peek_Window_Message` takes such a release
(WM_KEYUP or WM_SYSKEYUP with a press of the same key at the same time
behind it in the queue) off the queue unseen and hands the press on with
bit 30 set, as Windows would. It applies in every build (it is the
platform shim making the host look like Windows, not a FIX of gamemd);
`Platform::CollapseHostKeyRepeat = false` turns it off for tests (the
queue stand-in of `tests/w15a_peek.h` does, since its tests count the
game's own reads of the queue). Input only, local to the machine: no
save, no network or sync effect.

Checked: the new test (native and under Wine); the game in Xephyr nested
in a second X server whose repeat feeds it, Z held 3 s: the planning flag
stayed on for 203 frames and went off once at the release, and a tank
followed three waypoints set while Z was held; a probe client on the same
inner display saw a release and a press with the same time every 40 ms
during the hold.

Port: yes, as is. Udo's Revenge's copies of both files match YR OS before
this change, so the patch applies cleanly.

The same report said units do not follow waypoints set with the command
bar button. The owner's Udo's Revenge session of 2026-12-18 21:22Z
(`~/.local/share/udo-revenge/wine/Diagnostics/20261218T212202Z-play-D0MUbG`,
build 72d9623d…) shows both parts: its trail has a PLANCOMMIT every two
frames from 15554 to 16331 (the flicker: each spurious release left the
mode and committed), then five units stopped (16582 IDLE x5), four orders
for each (16709..16804 MEGAMISSION x5), the loop closed on a node (16843
PLANCONNECT x5) and the mode left (16917 PLANCOMMIT): a patrol loop that,
by the report, did not move.

YR OS, the same day, with this change: units followed in every case
tried, side by side with the original gamemd on the same map (seed 4242):
one tank, a group of two, a second path for a tank that had finished
one, a tank's closed loop, and three infantry in a closed loop (patrolled
without end in both executables). One quirk is gamemd's own and shared:
a last click that misses the first node's marker (nodes sit at cell
centres, not where the first click was) adds one more node there instead
of closing the loop, and the group stops there after one pass (both
executables).

So for Udo's Revenge: take this change, then retry a group patrol loop
(stop, waypoint button, four nodes, click the FIRST node's marker, the
button again). If the group still stands, the cause is in Udo's Revenge's
own changes to the planning or mission path, not in YR OS; the planning
code to compare against is `src/planning/*` and
`src/techno/technoclass.cpp` (TryNextPlanningTokenNode, EnterIdleMode).

### Put virtuals in the executable's slot order and mark conventions (2026-12-18)

Files: about 140 under `src/` (headers of ObjectClass, TechnoClass,
FootClass, BuildingClass, Surface, WinsockInterfaceClass,
IPXGlobalConnClass, SwizzleManagerClass, the audio library, the dialog
and window procedures' files, `platform/systemcall.h`, `windowops.h`,
`windowprocedures.h`, `thread.h/.cpp`), `tests/w12a_frontier_misc_test.cpp`,
`tools/vc6/vtorder.py` (new), `tools/vc6/translate.py`, `ledger/`,
`docs/PLAN.md` ("Byte matching (2026-12-18)", second part).

For the byte match against gamemd (the owner asked for more of the
original's exact code): virtual functions declared in the executable's
slot order; TechnoClass slots 229, 236 and 237 made virtual; 16 timer
helpers written in Westwood's shape; OPENYR_CALLBACK and OPENYR_FASTCALL
on the functions the executable calls back or has as fastcall. Result:
5,655 -> 5,791 of gamemd's functions compile to its exact bytes, none
worse.

What it changes in the game: nothing in what any function does. The
convention macros are empty in GCC builds (Microsoft's compiler only).
The vtable order changes in every build, but nothing saved or sent over
the network holds a vtable slot. One rename: `FootClass::EnterAsPassenger`
is now `FootClass::AddPassenger`, the override of the new virtual
`TechnoClass::AddPassenger` (slot 229). Code that called
`static_cast<FootClass *>(x)->EnterAsPassenger(p)` now calls
`x->AddPassenger(p)`; the same body runs.

Port: yes, for the byte match and to keep later YR OS patches applying.
The header reorders move many lines in technoclass.h, objectclass.h,
footclass.h and buildingclass.h, so where Udo's Revenge changed those
headers the patch will not apply. Replaying is simpler there:
`YR_ROOT=<copy> re/verify/vc6-batch-1218/apply.sh` (in the YR OS
repository) runs the same steps in the same order (each step checks the
text it replaces and stops at the first that differs: merge that one by
hand and run the rest), and `tools/vc6/vtorder.py HEADER CLASS` alone
re-sorts a class after Udo's Revenge adds virtuals: give each new
virtual a `// Slot N (+0xOFF)` comment, or keep it after the last slot.
A call of `EnterAsPassenger` in Udo's Revenge's own code needs the
rename.

Checked: a scratch copy byte-matched per piece and as a whole tree; both
builds compile the touched files. The full native and win32 suites run
in the night window (01:00, `re/verify/night-run.sh`) before this
commit lands; this entry is updated if anything changes.
