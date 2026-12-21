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

### Add Delta 4 destroyable building obstacles (2026-12-18)

Files: `src/library/delta4destroyable.cpp` (new), `src/library/delta4.h`,
`src/library/delta4.cpp`, `src/cell/cellclass.cpp`
(CellClass::RecalcPassability), `src/unit/unitcell.cpp` and
`src/infantry/infantryoccupy.cpp` (IsCellOccupied),
`src/building/buildingmark.cpp` (BuildingClass::Mark),
`tests/delta4_obstacle_test.cpp` (new), `docs/LIBRARIES.md` (the Delta 4
row "Buildings considered as destroyable pathfinding obstacles").

Phobos 0.4's `[BuildingType] IsDestroyableObstacle=`: the building's
cells count as a wall's for path finding. Only the movement zones that
cross walls plan through it and shoot their way through an enemy's; any
other ground unit is stopped there. A building that is put down or lifted
during the game recalculates its cells and their zones.

What it changes in the game: nothing unless a mod picks Phobos 0.4 (the
Delta 4 series) and sets the key. The hooks are behind
`Library::Points`, like every library row.

Port: yes, if Udo's Revenge carries the libraries. The four hooks are a
few lines each, beside the Gamma 6 IsPassable= hooks in the same places.

### Add two Delta 4 fixes: firer references and a converted aircraft's aim (2026-12-18)

Files: `src/library/delta4fixes.cpp` (Keeps_Firer), `src/library/delta4.h`,
`src/bullet/bulletclass.cpp` (BulletClass::PointerExpired),
`src/techno/technoexpire.cpp` (TechnoClass::PointerExpired),
`src/abstract/abstractclass.cpp` (AnnounceExpiredPointer's bomb list
call), `src/aircraft/aircrafttarget.cpp` (AircraftClass::Fire),
`tests/delta4_firer_test.cpp` (new), `tests/w13f_fire_test.cpp`,
`docs/LIBRARIES.md` (two Delta 4 rows).

Phobos 0.4's reference fix: an object that cloaks or boards a transport
stays the firer of its projectiles in flight, the carrier of its spawns
and the planter of its bombs, so their kills still give it experience.
Phobos 0.4.0.1's fix: if a FeedbackWeapon= turns an aircraft into a type
without weapon 0 as it fires, AircraftClass::Fire no longer reads that
weapon's Speed through null.

What it changes in the game: nothing unless a mod picks Phobos 0.4 (the
Delta 4 series). Everything is behind `Library::Points`.

Port: yes, if Udo's Revenge carries the libraries. Each hook sits next to
an existing Gamma 6 or Fixes branch in the same function.

### Add Delta 4 fixes for burrowed deploys and Fly harvesters (2026-12-18)

Files: `src/library/delta4fixes.cpp` (Emerges_First, Fly_Docks),
`src/library/delta4.h`, `src/unit/unitunload.cpp` (UnitClass::Mission_Unload),
`src/unit/unitmouse.cpp` (UnitClass::MouseOverObject),
`tests/w17a_unload_test.cpp`, `tests/w13a_mouseover_test.cpp`,
`docs/LIBRARIES.md` (two Delta 4 rows).

Phobos 0.4's fix: a subterranean vehicle below the ground, or digging in
or out on its Tunnel locomotor, no longer fires its DeployFire weapon or
deploys as an IsSimpleDeployer down there. The Unload mission answers 10
and waits until it is up, the same wait gamemd already uses for a
transport (its unloading waits while the locomotor moves).

Second fix: a MovementZone=Fly harvester can be clicked into an allied
refinery. gamemd showed NoEnter at every building for a Fly vehicle; now
a Fly harvester gets Enter at a refinery that would take it. Other
buildings still show NoEnter.

What it changes in the game: nothing unless a mod picks Phobos 0.4 (the
Delta 4 series). Everything is behind `Library::Points`.

Port: yes, if Udo's Revenge carries the libraries. The unload hooks are
the first lines of their branches in Mission_Unload; the mouse hook sits
inside the Fly branch of the "enter an allied building" test.

### Add the Delta 4 fix for blasts on both bridge levels (2026-12-19)

Files: `src/map/mapclass.cpp` (`MapClass::DamageArea`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Both_Levels`), `tests/w11a_damage_test.cpp`,
`docs/LIBRARIES.md`.

Phobos 0.4: "widespread damage caused by detonation on the bridge/ground
cannot affect objects on the ground/bridge who are in the opposite case".
gamemd's `DamageArea` (0x489280) picks one list for the whole blast: a
blast on a bridge cell more than half a bridge height up lists every
reached cell's `AltObject` (what is on bridges), any other blast every
cell's `FirstObject` (the ground). So a blast on a bridge spared the
ground under and beside it, and a ground blast spared a bridge over it.
With Delta 4 chosen, each reached cell's other list is gone through
too, with the same checks (the source and DamageSelf, HarvesterImmune,
a building's distance, the iron curtain) and each object's own 3D
distance, so the warhead's spread decides who is hit: a blast on a
400-lepton bridge reaches the ground under it from a CellSpread of about 1.56 up.

What it changes in the game: nothing without Delta 4. With it, splash
damage on and under bridges.

Checked: compiles in both builds; the test cases (gamemd, Delta 3,
Delta 4 on the bridge and on the ground, one cell's spread) run in the
night suite.

Port: yes, if Udo's Revenge has the Delta 4 library: the same point
after the object loop in its `DamageArea`.

### Add the Delta 4 fix for amphibious harvesters at refineries on water (2026-12-19)

Files: `src/unit/unitharvest.cpp` (`UnitClass::Mission_Harvest`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Waits_As_Itself`), `tests/w22a_harvest_test.cpp`,
`docs/LIBRARIES.md`.

Phobos 0.4: "harvesters with amphibious movement zone can not
automatically return to refineries with WaterBound on water surface".
When a full harvester's refinery is out of reach
(HarvesterTooFarDistance) or refuses the link, MissionStatus 2 sends it
to a free spot near the refinery's QueueingCell. gamemd looks for that
spot as a wheeled unit in the Normal zone (`NearByLocation` with speed
type 2 and movement zone 0, pushed at 0x73ED5E), so for a WaterBound
refinery the spot is on land, and if that land is out of the
refinery's reach the harvester drives there and waits for good. With
Delta 4 chosen, a harvester whose MovementZone is AmphibiousDestroyer,
AmphibiousCrusher or Amphibious looks with its own SpeedType and
MovementZone when the refinery's type is WaterBound (kept as the
type's SpeedType 5). Every other harvester and refinery is as gamemd.

What it changes in the game: nothing without Delta 4. With it,
amphibious harvesters waiting for a sea refinery wait on the water near
it.

Checked: compiles in both builds; the test (gamemd, Delta 3, Delta 4,
a Normal-zone harvester, a land refinery) runs in the night suite.

Port: yes, if Udo's Revenge has the Delta 4 library: the same two
arguments of that `NearByLocation` call.

### Answer combo box dropped rectangles as Windows does (2026-12-18)

Files: `src/platform/window.cpp`, `src/platform/window.h`
(`Platform::CorrectHostDroppedRect`, `Platform::HostDroppedRectShort`),
new `tests/hostdroppedrect_test.cpp`.

The owner's report (seen in Udo's Revenge): the skirmish screen's AI
difficulty list shows three rows and a scroll bar for its four choices.
YR OS does the same, and so does the original gamemd under Wine
(checked side by side on the same screen). Cause, measured with Wine's
combo trace: `OwnerDraw::ScaleControl` (0x775BC0) sizes each dialog
combo box by `CB_GETDROPPEDCONTROLRECT`, moving the box to the answer's
height and one. Windows answers from the box's top to its list's
bottom (box and list); Wine 11 answers the list's height alone. The
players' box (74 dialog units, 120 rows) was answered 96, moved to 97,
and Wine then gave its list 97 less the box's 25: 72 rows, three items
of 23. The drop window (CB_SHOWDROPDOWN in
`OwnerDraw::ComboBoxHandler`) shows (height - 1) / item height rows.

The change: `Platform::Send_Message` (and `Send_Dialog_Item_Message`,
which now routes this message through it) moves the answer's bottom
down by the box's height for a ComboBox, only when the host was found
to leave the box out. That is decided once, by asking a hidden
200-row drop-down combo box: Windows answers 200, Wine 176 with a
24-row box. On Windows, or on a Wine that answers as Windows does,
nothing changes. It applies in every build: it is the platform shim
making the host look like Windows, as the key repeat one is, not a FIX
of gamemd. Every dialog combo box now gets the list height it has on
Windows (the side, color, start and team lists too).

Checked: a standalone copy of the logic under Wine: uncorrected, the
players' box answers 73 at the drop (3 rows: scroll bar); corrected,
122 (5 rows for 4 items: all shown). The new test does the same through
`Platform::Send_Message` in the win32 suite. Not yet seen in the game
itself: the YR OS build with it is linked after the night rebuild.

Port: yes. Udo's Revenge has the same `OwnerDraw::ScaleControl` and
runs under Wine; put the same correction where its messages reach the
host (its `Platform::Send_Message`).

### Add the list of checks that need a person in a game (2026-12-18)

Files: new `docs/HUMAN_TESTS.md`, new `docs/HUMAN_CHECKS_ROWS.md`
(generated), new `tools/human_checks.py`.

The owner asked which features cannot be tested automatically or were
tested inconclusively. `docs/HUMAN_TESTS.md` says what the unit tests,
the code review and the whole-game runs cover and what they cannot, lists
the changes not yet played, and the kinds of check only a person can
make. `tools/human_checks.py` reads `docs/LIBRARIES.md` and writes
`docs/HUMAN_CHECKS_ROWS.md`: the rows waiting on a failing case, and the
built rows whose effect is visual, audible, over a whole match, between
machines or across a saved game (picked by keywords).

What it changes in the game: nothing (documents and a tool).

Port: section 2 of `docs/HUMAN_TESTS.md` holds for Udo's Revenge too.
Run the tool again after `docs/LIBRARIES.md` changes
(`--check` exits 1 when the list is stale).

### Publish YR OS under the GPL, with a plugin guide (2026-12-19)

Files: new `LICENSE` (GNU GPL version 3), `README.md` (a public front
page above the old one), new `docs/PLUGINS.md`, new `tools/setup/`
(`yros_setup.cpp`, `play-yros.sh`, `README-PLAY.txt`), new
`tools/release.sh`, `tools/publish.sh`, `tools/publish_filter.py`,
`AGENTS.md` (the push rule), `docs/RULES.md` and `tools/packets.py` (a
home folder path), four tests (`w17m_netshare`, `w17n_session`,
`w18a_netshare`, `w26b06_batch`: a test player's name).

The owner asked for YR OS, plugins included, to go public on GitHub as
an attempt at a carbon copy of vanilla Yuri's Revenge with no fixes or
optimizations, with Windows and Linux downloads, under a copyleft
license. The license is the GNU GPL, version 3 or later: anyone may use,
change and share it, but every shared version must stay under the GPL
with its source.

- `docs/PLUGINS.md`: turning on the libraries (`openyr-libraries.ini`,
  `-LIBRARY=`), and a worked example of a library of one's own
  (`Example1`, a [General] switch at Delta 4's Fly harvester point),
  with the hard parts (no DLL loading, merging, no saved state).
- The downloads carry none of the game's files. `openyr.exe` is linked
  without `app/gamemd_rsrc.obj`; `yros-setup` adds the resources from
  the player's own `gamemd.exe` (a new last `.rsrc` section, the data
  entries moved; checked equal by `tools/rsrc.py compare`).
  `play-yros.sh` runs it under Wine with its own prefix and disc
  stand-in, as `tools/launch.sh` does. The Windows download has
  `YR1-stand-in-disc.iso` (the owner's choice): an image labelled YR1
  holding one empty `YR1.dsk`, which is all `CDDriveManagerClass::
  GetCDNumber` (0x4A80D0) looks for, for players with no disc (EA's
  digital releases have none). Windows mounts it as a CD-ROM drive.
- The public history is a rewrite of `main` (`tools/publish_filter.py`):
  the commits' address becomes the account's GitHub no-reply one, and
  private words (in the untracked `re/publish-words.tsv`) are replaced
  in every version of every file. The rewrite is deterministic, so later
  publishes only add commits. Commit ids on GitHub differ from this
  checkout's; the ids in this handoff are this checkout's.
- Published 2026-12-19: https://github.com/SethGekco/YR-OS (public,
  GPL-3.0), with the release v2026.12.19 (the Windows zip, the Linux
  tarball and their SHA256SUMS) built from `c0acfae1`.

What it changes in the game: nothing. The four tests only renamed a
player.

Port: nothing to port in the game. On the license: the owner holds
YR OS's own copyright, so the GPL does not bind the owner's own fork.
But code other people contribute to the public YR OS comes under the
GPL, and taking such code into Udo's Revenge would make Udo's Revenge
subject to it when shared (shared under the GPL, with its source).
`tools/setup/` and `tools/release.sh` work for Udo's Revenge with its
own executable; the plugin guide applies as it is.

### Add the Delta 4 fix for jumpjet harvesters leaving the war factory (2026-12-19)

Files: `src/unit/unitslots13.cpp` (`UnitClass::Receive_Notice`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Mines_On_Leaving`),
`tests/w26b12_unitnotice_test.cpp`, `docs/LIBRARIES.md`,
`docs/HUMAN_TESTS.md`.

Phobos 0.4: "jumpjet harvester cannot automatically go mining when
leaving the weapons factory". A war factory sends a vehicle whose
locomotor is not Drive, Tunnel or Teleport to the cell 4 right and 1
down of it, still linked and tethered. A driving harvester tells the
factory it is out from `UnitClass::UpdatePosition(2)` (0x739EC0) and is
given Harvest there. A jumpjet is told it is out while it climbs
(`JumpjetLocomotionClass::Process_Ascending` sends notice 0x117B), and
gamemd's answer (0x746100) tells the factory NotifyUnloaded, then heads
for the ArchiveTarget or aborts its motion and scatters: no Harvest.
Idle afterwards (`UnitClass::EnterIdleMode`, 0x738970), a harvester
gets Harvest only for a computer's house or when it stands on its ore,
so a player's jumpjet harvester guarded beside the factory. With Delta
4 chosen, a Harvester= or Weeder= vehicle gets
`QueueMission(Mission::Harvest, true)` right after the NotifyUnloaded
and nothing else (a weeder too, as `UpdatePosition` treats both). Other
vehicles, and every vehicle without Delta 4, are as gamemd.

What it changes in the game: nothing without Delta 4. With it, jumpjet
harvesters out of the war factory start mining.

Checked: native and win32 builds of `w26b12_unitnotice_test` pass
(gamemd, Delta 3, Delta 4 harvester and weeder, a non-harvester with
and without an ArchiveTarget, no link); the native jumpjet, notice,
harvest and Delta 4 tests pass. Not checked in a game.

Port: yes, if Udo's Revenge has the Delta 4 library: the one branch in
the 0x117B case of `UnitClass::Receive_Notice`.

### Add the Delta 4 fix for fast walkers and mechs overshooting (2026-12-19)

Files: `src/locomotion/walklocomotionclass.cpp`,
`src/locomotion/mechlocomotionclass.cpp` (`Movement_AI`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Step_Within`), `tests/w13m_walkstep_test.cpp`,
`tests/w13m_mech_test.cpp`, `docs/LIBRARIES.md`, `docs/HUMAN_TESTS.md`.

Phobos 0.4: "some locomotors (Tunnel, Walk, Mech) getting stuck when
moving too fast". `WalkLocomotionClass::Movement_AI` (0x75AEC0) and
`MechLocomotionClass::Movement_AI` (0x5B01C0) step the unit's whole
current speed (slot 334) toward HeadToCoord each frame and count it
arrived within 16 leptons (the mech's test is under 16, the walker's
under 17). A step longer than about 33 leptons can land past the place
by 17 or more: next frame the unit turns back, steps the whole speed
again and lands short, for good. Example: 46 leptons short at speed 70
lands 24 past, then 46 short again. With Delta 4 chosen the step is
`min(speed, distance)`, so the unit lands on the place and arrives the
next frame. The Tunnel locomotor's underground step is a fixed 19 with
a 20-lepton arrival in gamemd; only Delta 4's own SubterraneanSpeed=
can pass over, and `Tunnel_Arrival` (built 12-15) already covers it.

What it changes in the game: nothing without Delta 4. With it, fast
infantry and mechs no longer jitter around a cell.

Checked: native and win32 builds of `w13m_walkstep_test` and
`w13m_mech_test` pass (gamemd and Delta 3 overshoot and turn back,
Delta 4 lands and arrives). Not checked in a game.

Port: yes, if Udo's Revenge has the Delta 4 library: one expression in
each `Movement_AI`, the step's length.

### Add the Delta 4 fixes for hover units lifted by a magnetron (2026-12-19)

Files: `src/locomotion/jumpjetlocomotionclass.cpp` (`Movement_AI`),
`src/unit/unitdrawvxl.cpp` (`UnitClass::DrawAsVXL`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Lifted_Off_Bridge`, `Lifted_Shadow`),
`tests/w12m_jumpjetstates_test.cpp`, `tests/delta4_shadows_test.cpp`,
`docs/LIBRARIES.md`, `docs/HUMAN_TESTS.md`.

Two Phobos 0.4 rows. The magnetron's warhead (IsLocomotor=yes) lifts
with the Jumpjet locomotor, and a hover vehicle floats
`[General] HoverHeight=` (120 leptons) over the ground or a bridge deck.

- "IsLocomotor=yes warhead rendering hover units unselectable and
  undamageable on elevated bridge": the jumpjet's climb in
  `JumpjetLocomotionClass::Movement_AI` (0x54D0F0) takes an object off
  the deck (UnmarkAllOccupationBits, OnBridge = false) only at height 0.
  A hover is never at 0, so it kept OnBridge while carried, was put in
  each cell's bridge-level list (AltObject) and, set down off the
  bridge, stayed there; clicks and blasts on a cell without a bridge
  look at FirstObject only. With Delta 4 a foot held by a locomotor
  warhead that is still OnBridge leaves the deck the same way, only
  while the climb has it off the cells (`lift`), so its lists follow
  the flag.
- "wrong shadow when a vehicle has hover locomotor and is being lifted":
  in `UnitClass::DrawAsVXL` a non-tracked, non-wheeled, non-BalloonHover
  type's shadow key is the locomotor's key with the shadow point's Y
  less 16, low five bits. On the ground (below 208 leptons, IsInAir) the
  shadow is drawn against the canvas so the body is cut out of it; in
  the air it is whole. Both go in one cache, so a lifted hover could
  take its ground picture (with the hole) at heights 32 pixels apart,
  and the grounded one the air's. With Delta 4 a vehicle held or let go
  by a locomotor warhead draws its air shadow uncached (key -1).
  Tracked and wheeled types already keep the two apart with bit 31.

What it changes in the game: nothing without Delta 4. With it, lifted
hovers draw a clean shadow and can be clicked and hit after being
dropped off a bridge.

Checked: native and win32 builds of `w12m_jumpjetstates_test` (gamemd,
Delta 3, Delta 4 held and not held), `delta4_shadows_test`,
`w13m_jumpjet_test` and `w12m_jumpjetmove_test` pass. The drawing hook
is checked by review only. Not checked in a game.

Port: yes, if Udo's Revenge has the Delta 4 library: one condition in
the climb's height-0 test, one key reset after the shadow's surface is
chosen.

### Add the Delta 4 fixes for aircraft landing on water and carriers on bridges (2026-12-19)

Files: `src/foot/footguard.cpp` (`FootClass::IsLandZoneClear`),
`src/aircraft/aircraftslots.cpp` (`AircraftClass::Is_Landing_Spot_Free`),
`src/locomotion/flylocomotionclass.cpp` (`Fly_Toward`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Land_Asks`, `Deck_Occupant`, `Deck_Under`),
`tests/w13l_footguard_test.cpp`, `tests/w13f_landing_test.cpp`,
`tests/w13m_fly_test.cpp`, `docs/LIBRARIES.md`, `docs/HUMAN_TESTS.md`.

Two Phobos 0.4 rows.

- "Aircraft will now behave as expected according to its MovementZone
  and SpeedType when moving onto different surfaces": gamemd's
  `FootClass::IsLandZoneClear` (0x4DDC60) asks
  `CellClass::IsClearToMove(1, ..., MovementZone::Normal, ...)` for every
  aircraft. Water has no track cost, so `AircraftClass::Good_Landing_Spot`
  (0x418E20, from `Mission_Move`) turned a move onto water into the
  nearest shore. With Delta 4 the type's own SpeedType (+0x67C) and
  MovementZone (+0x5B4) are asked. Aircraft types default to Winged
  (the AircraftTypeClass constructor), which IsClearToMove answers yes
  at once, so the water cell is kept. The same function decides landing
  in `FlyLocomotionClass`, so such an aircraft may now land on water.
- "aircraft carriers cannot retract its spawned aircraft when on the
  bridge": a spawn docks (`SpawnManagerClass::Update`, Returning) only in
  the carrier's cell and under 20 leptons above it. (1) `IsLandZoneClear`
  and `Is_Landing_Spot_Free` (0x419B00) look for the carrier with
  `FindTechnoNearestTo(..., alt = false)`, the ground list; a carrier on
  the deck is in AltObject, so the spot counted as taken and the spawn
  went beside it. With Delta 4, when the ground list gives no one on a
  bridge head cell, the bridge list is asked. (2) Aimed at the carrier,
  `Fly_Toward` (0x4CEFB0) sets FlightLevel to the destination's height
  over the ground, 416 for the deck, and `Update_Flight` (0x4CD600)
  counts the height from the deck over a bridge head: the spawn held 416
  above the carrier. With Delta 4 the bridge's height is taken off when
  the destination is at or above a deck.

What it changes in the game: nothing without Delta 4. With it, aircraft
go where they are sent over water and carriers on bridges get their
aircraft back.

Checked: native and win32 builds of `w13l_footguard_test`,
`w13f_landing_test`, `w13m_fly_test` (gamemd and Delta 4 cases for each
hook), and `w13f_flyprocess_test`, `w18l_aircraftmove_test`,
`w18l_aircraftpatrol_test`, `w13f_unload_test` pass. Not checked in a
game.

Port: yes, if Udo's Revenge has the Delta 4 library: two arguments of
one IsClearToMove call, the occupant looked up in two functions, one
term in the flight level.

### Add the Delta 4 fixes for carriers near elevated bridges (2026-12-19)

Files: `src/techno/technofire.cpp` (`TechnoClass::GetFireError`),
`src/foot/footapproach.cpp` (`FootClass::ApproachTarget`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Launches_In_Air`, `Spawner_Under_Bridge`,
`Bridge_Spot`), `tests/w11u_fire_test.cpp`,
`tests/w21a_approach_test.cpp`, `docs/LIBRARIES.md`,
`docs/HUMAN_TESTS.md`.

Two Phobos 0.4 rows: carriers under elevated bridges cannot find a
place to attack from, and carriers in the air near bridges cannot
attack.

Cause: `GetFireError` (0x6FC0B0) answers CANT for a Spawner= weapon
when `IsAtBridgeHead` (0x703B10) holds: the carrier is not OnBridge and
its cell, or its neighbour along the bridge (north/south for a
BridgeDir bridge, west/east otherwise), is a bridge head. A carrier
flying over that cell counts too. On CANT `UnitClass::UpdateFiring`
only resets the spawn manager's target. `ApproachTarget` (0x4D5690)
returns null at once when the carrier is close enough, so a carrier in
range under a bridge never moved and never launched.

With Delta 4:
- `GetFireError`: a carrier `IsInAir` skips the bridge head test.
- `ApproachTarget`: a carrier on the ground at a bridge head with a
  Spawner= weapon selected does not return at "close enough". It runs
  the ring search, and both spot tests (the ring spot and the
  neighbour walk) skip any spot `IsAtBridgeHead` would count
  (`Bridge_Spot` is the same five-cell test). If no spot is left, the
  function ends as usual: the target is dropped and the carrier goes to
  a free cell nearby.

What it changes in the game: nothing without Delta 4. With it, ground
carriers move out from under bridges to launch, and flying carriers
launch over them.

Checked: native and win32 builds of `w11u_fire_test` (gamemd CANT on
the ground and in the air; Delta 4 in the air reaches the spawn count,
on the ground still CANT) and `w21a_approach_test` (gamemd stays;
Delta 4 takes (6, 6), then a spot away from two bridge heads; not a
carrier or in the air: stays), and `w7u_techno_test`, pass. Not checked
in a game.

Port: yes, if Udo's Revenge has the Delta 4 library: one condition in
GetFireError, one flag and two `continue`s in ApproachTarget.

### Add the Delta 4 fix for preplaced aircraft flagged as crashing (2026-12-19)

Files: `src/aircraft/aircraftidle.cpp` (`AircraftClass::EnterIdleMode`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Docks_Not_Placed`), `tests/w17l_aircraft_test.cpp`,
`docs/LIBRARIES.md`, `docs/HUMAN_TESTS.md`.

Phobos 0.4.0.1 row: preplaced aircraft outside the visible map are
wrongly flagged as crashing under certain conditions.

Cause:
- `ReadScenario` reads units, then aircraft, then infantry, then
  buildings, so no dock exists while the aircraft are placed.
- `AircraftClass::ReadINI` (0x41B110) calls `Unlimbo`.
  `AircraftClass::Unlimbo` (0x414310) puts a non-spawned aircraft at its
  flight level when the cell is outside the usable area.
  `TechnoClass::Unlimbo` then calls `EnterIdleMode`.
- In the air, `AircraftClass::EnterIdleMode` (0x4176F0) looks for a
  dock; for an AirportBound type with none it calls `Crash(nullptr)`.
  That sets IsCrashing and Health 0 and registers the loss. The
  no-ammunition branch has the same crash.
- `ReadINI` afterwards sets Health from the map, so a living aircraft
  is left with IsCrashing.

With Delta 4, both AirportBound crashes are skipped while
`Unsorted::ScenarioInit` is set. The aircraft queues its guard mission
and looks for a dock again in the game. If there is still none then, it
crashes as before.

What it changes in the game: nothing without Delta 4. With it, maps that
start AirportBound aircraft outside the visible area keep them.

Checked: native and win32 builds of `w17l_aircraft_test` (gamemd
crashes while placing; Delta 4 gives Area_Guard while placing and
crashes in the game; the no-ammunition branch the same) and
`w9a_unlimbo_test` pass. Not checked in a game or on a real map load.

Port: yes, if Udo's Revenge has the Delta 4 library: one condition at
each of the two AirportBound crashes.

### Add the Delta 4 fix for the first passenger calling a transport ship (2026-12-19)

Files: `src/foot/footmissions.cpp` (`FootClass::Mission_Enter`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Transport_Coming`; a forward declaration of
`RadioCommand`), `tests/w20l_foot_enter_test.cpp`, `docs/LIBRARIES.md`,
`docs/HUMAN_TESTS.md`.

Phobos 0.4 row: when land units call a transport ship, the first one no
longer boards.

Cause:
- A vehicle told to enter another vehicle queues up for it
  (`UnitClass::SetDestination`, QueueUpToEnter). It links through
  `TechnoClass::ApproachQueued` and then sends RequestLoading from
  `FootClass::Mission_Enter` (0x4D9290).
- A ship with no destination, when the passenger is in another
  movement zone or the ship is on water, sets out for the passenger and
  answers AnswerLoading (`UnitClass::ReceiveCommand`).
- Mission_Enter treats anything but AnswerPositive (or a tether) as a
  refusal: it sends NotifyUnlink and goes idle.
- The vehicles after it are asked while the ship has a destination. The
  ship answers AnswerPositive, so they wait and board.
- `InfantryClass::SetDestination` already waits on AnswerLoading, so
  soldiers were spared.

With Delta 4, AnswerLoading leaves the passenger linked: Mission_Enter
does nothing more that frame and asks again after its delay.

What it changes in the game: nothing without Delta 4. With it, the first
vehicle boards with the others.

Checked: native and win32 builds of `w20l_foot_enter_test` (gamemd:
AnswerLoading unlinks and idles; Delta 4: only the ask, still linked;
a refusal still unlinks) and `w13l_footorders_test` pass. Not checked in
a game.

Port: yes, if Udo's Revenge has the Delta 4 library: the answer kept in
a local and one more `else if` in Mission_Enter.

### Add the Delta 4 fix for teleport units boarding on a bridge (2026-12-19)

Files: `src/infantry/infantryposition.cpp`
(`InfantryClass::UpdatePosition`), `src/unit/unitposition.cpp`
(`LeaveForInside`, used by `UnitClass::UpdatePosition`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Leave_Deck`), `tests/w20a_infantry_position_test.cpp`,
`tests/w21u_unitposition_test.cpp`, `docs/LIBRARIES.md`,
`docs/HUMAN_TESTS.md`.

Phobos 0.4 row: teleport units boarding transports on a bridge leave an
impassable invisible barrier, and may freeze or crash the game.

Cause:
- `FootClass::Mark` (0x4D3780) removes an object from the cell list
  that its OnBridge flag names: AltObject on the deck, FirstObject
  below (`MapClass::RemoveContentAt` → `CellClass::RemoveContent`).
- The enter branch of both `UpdatePosition`s clears OnBridge and then
  calls `Limbo`, whose `Mark(Up)` therefore searches the ground list.
  An object listed on the deck stays there, in limbo inside the
  transport. Other units find it there (a barrier). Once it is deleted,
  the list holds a dangling pointer (the freeze or crash).
- `TeleportLocomotionClass::Process` sets OnBridge from the cell's
  bridge-head flag, marks the foot Down there (the deck's list) and then
  calls `UpdatePosition(2)`. A teleporter boarding on a bridge always
  takes this path.

With Delta 4, an OnBridge foot that is still on the map is marked Up
just before the branch clears OnBridge. `Limbo`'s own `Mark(Up)` then
finds IsOnMap off and does nothing.

What it changes in the game: nothing without Delta 4. With it, boarding
on a bridge takes the passenger off the deck's list.

Checked: native and win32 builds of `w20a_infantry_position_test`
(gamemd: the soldier is still on the deck's list after the Mark(Up)
Limbo would do; Delta 4: marked Up while on the bridge and off the
list; a second Mark(Up) does nothing), `w21u_unitposition_test` (the
vehicle path marks Up from Delta 4 only), `w13m_teleport_test` and
`w13m_teleportwarp_test` pass. Not checked in a game. Whether walking
soldiers are listed on the deck at that moment was not read; the fix
covers them either way.

Port: yes, if Udo's Revenge has the Delta 4 library: one call before
`OnBridge = false` in each enter branch.

### Add the Delta 4 fix for teleport MCVs and the deploy cursor (2026-12-19)

Files: `src/unit/unitmouse.cpp` (`UnitClass::MouseOverObject`, the
DeploysInto branch), `src/library/delta4fixes.cpp`,
`src/library/delta4.h` (`Library::Delta4::Cursor_Marks`),
`tests/w13a_mouseover_test.cpp`, `docs/LIBRARIES.md`,
`docs/HUMAN_TESTS.md`.

Phobos 0.4 row: moving an MCV that uses the Teleport locomotor causes a
reconnection error.

Cause:
- The deploy cursor asks whether the building fits by lifting the
  vehicle: `Mark(Up)`, `Locomotor->Mark_All_Occupation_Bits(Up)`,
  `CanPlaceHere`, then both Down. This runs only on the computer whose
  mouse is over the vehicle.
- `TeleportLocomotionClass::Mark_All_Occupation_Bits` (0x71A090)
  handles only Up: it clears the unit's bits at `Head_To_Coord()`.
  While the unit is moving, that is the destination
  `Find_Destination` reserved.
- Down puts nothing back, so on that one computer the reservation is
  gone and the games diverge.
- Other locomotors mark Up and Down alike.

With Delta 4, the occupation bits (OccupationFlags and
AltOccupationFlags) of the vehicle's cell and of the locomotor's
head-to cell are saved before the lift and restored after it. Restoring
is done head-to cell first, then the vehicle's cell. This works next to
the existing `Cursor_Lift`, which keeps the cell list's order.

What it changes in the game: nothing without Delta 4. With it, the
cursor's question leaves no trace in the occupation bits.

Checked: native and win32 builds of `w13a_mouseover_test` pass. A
Teleport-like test locomotor calls UnitClass's real
UnmarkAllOccupationBits: gamemd loses the destination's bit, Delta 4
keeps it, and the existing lift cases are unchanged. Not checked in a
network game. The desync is read from the code.

Port: yes, if Udo's Revenge has the Delta 4 library: two calls next to
the existing Cursor_Lift calls.

### Add the Delta 4 fixes for jumpjet harvesters at refineries and elite scatter (2026-12-19)

Files: `src/building/buildingreceive.cpp`
(`BuildingClass::ReceiveCommand`, RequestLoading),
`src/cell/cellclass.cpp` (`CellClass::ScatterContent`),
`src/library/delta4fixes.cpp`, `src/library/delta4.h`
(`Library::Delta4::Dock_Holds`, `Elite_Asks`),
`tests/w11l_receive_test.cpp`, `tests/w11l_cell_test.cpp`,
`docs/LIBRARIES.md`, `docs/HUMAN_TESTS.md`.

Two Phobos 0.4 rows.

1. Jumpjet harvesters overlap (and the game crashes) when they are
   ordered into refineries by hand.
   - Cause: the refinery's RequestLoading (0x43C2D0) links a caller only
     when it has a free link. It then sends any caller that says it need
     not move onto the dock cell (RequestMoveTo, RequestTether,
     RequestDockRefinery), linked or not.
   - A ground harvester is held off the cell by the one unloading there.
     A jumpjet under Enter lands where it is sent:
     `JumpjetLocomotionClass::Process_Descending` skips its landing and
     blocking checks for Enter.
   - With Delta 4, a caller on the Jumpjet locomotor (type JumpJet= or
     Locomotor=) that the dock is not linked to gets AnswerNegative and
     is sent nothing. A harvester or weeder also has its destination
     cleared and the Harvest mission queued, so `Mission_Enter`'s idle
     call keeps Harvest and the harvest return waits for a free dock.
   - Not covered: the crash itself was not traced. The overlap is what
     is removed.
2. Elite technos scatter uncontrollably when attacked by aircraft or
   when a unit tries to crush them.
   - Cause: `ScatterContent` (0x481670), when the move is not forced,
     asks every object on a cell that holds an elite techno.
   - With Delta 4, the elite asks no one, and each object scatters only
     for its own reasons: forced, PlayerScatter, the Scatter ability, or
     the owner's IQ.

What it changes in the game: nothing without Delta 4.

Checked: native and win32 builds of `w11l_receive_test` and
`w11l_cell_test` pass. In `w11l_receive_test`, a full refinery sends a
jumpjet harvester onto the dock cell in gamemd; with Delta 4 it is
refused and sent nothing, and goes back to Harvest. A ground harvester
and a linked one behave as in gamemd. In `w11l_cell_test`, an elite
asks everyone in gamemd and no one with Delta 4, and a forced scatter
still asks all. `w13u_unitcrush_test` and `w20l_foot_enter_test` also
pass. Not checked in a game.

Port: yes, if Udo's Revenge has the Delta 4 library: one early return
in the dock branch, and one term in ScatterContent.

### Add the Delta 4 fix for the info tip and the spied production cameo (2026-12-19)

Files: `src/tactical/tacticalobjects.cpp` (`TacticalClass::DrawObjects`,
a new local `Draw_Tips_Last`), `src/library/delta4fixes.cpp`,
`src/library/delta4.h` (`Library::Delta4::Tips_Last`),
`tests/w18g_drawobjects_test.cpp`, `docs/LIBRARIES.md`,
`docs/HUMAN_TESTS.md`.

Phobos 0.4 row: the position and the layer of the info tip and of the
revealed production cameo on a selected building were wrong.

Cause:
- `DrawObjects` (0x6D8DB0) calls
  `BuildingClass::DrawInfoTipAndSpiedSelection` (0x43E7B0) for every
  visible building inside the layer loop, right after layer 2 (ground).
  Layers 3 and 4, and the second loop that calls every techno's
  `DrawExtras`, come after it and paint over it.
- The point is `Projected(GetRenderCoords())`: Location minus 128
  leptons in X and Y, the foundation's north corner.

With Delta 4:
- The layer-2 call is skipped.
- `Draw_Tips_Last` runs the same loop after the extras loop, from
  `Projected(GetCoords())`, the building's centre and the point
  DrawExtras uses.

Modelled: the centre as the "fixed" position. The docs do not say
which point.

What it changes in the game: nothing without Delta 4.

Checked: native and win32 builds of `w18g_drawobjects_test` pass. The
gamemd order is unchanged. With Delta 4 the tip is the last draw, from
(601, 143), where the extras are drawn, instead of the render corner
(361, 23). Not checked by eye in a game.

Port: yes, if Udo's Revenge has the Delta 4 library: one condition on
the layer-2 block and one call at the end of DrawObjects.

### Record the last six Delta 4 rows as open (2026-12-19)

Files: `docs/LIBRARIES.md`, `docs/HUMAN_TESTS.md`,
`docs/HUMAN_CHECKS_ROWS.md`. No code.

Six Phobos 0.4 rows had no fix because no cause was found. They are now
marked "open 12-19", each with what was read:

- railgun and fire particles cut off by elevation;
- pathfinding after a building undeploys;
- the jumpjet voxel shadow crash;
- the invisible barrier left by soldiers entering vehicles;
- spawned aircraft flying to the map edge while their carrier is under
  EMP;
- player spies forced into other tasks.

The notes for these rows do not say how to make the bug happen. Each
row says what case is needed.

No Delta 4 row is still "planned": every row is built or open. Delta 5
to 7 and Epsilon are not started.

What it changes in the game: nothing.

Port: nothing to port. If Udo's Revenge finds a case for one of these
rows, the reading notes in LIBRARIES.md are where to start.

### Add Delta 5, the Phobos 0.4.0.2 library (2026-12-19)

**Files.**
- New: `src/library/delta5.h`, `src/library/delta5.cpp`
  (`Library::Delta5::In_Series`).
- Series: `src/library/library.h`, `src/library/library.cpp` (the
  `Delta5` id, name and family, `Delta_Series()` 5).
- Fixes: `src/library/delta4weapons.cpp`, `src/library/delta4landing.cpp`,
  `src/library/delta4fixes.cpp`, `src/library/delta4colors.cpp`,
  `src/library/delta4.cpp`, `src/library/delta4.h`,
  `src/library/delta2intercept.cpp`, `src/library/delta3transports.cpp`,
  `src/library/delta3anims.cpp`, `src/library/delta3.h`.
- Engine: `src/infantry/infantryupdate.cpp` (the `Fire_Warning` brackets).
- Tests: `tests/delta4_test.cpp`, `tests/w11l_cell_test.cpp`,
  `tests/delta3transports_test.cpp`, `tests/delta3projectiles_test.cpp`,
  `tests/delta3anims_test.cpp`, `tests/delta4_colors_test.cpp`.
- Docs: `docs/LIBRARIES.md` ("Delta 5"), `docs/HUMAN_TESTS.md`,
  `docs/HUMAN_CHECKS_ROWS.md`, `docs/PLUGINS.md`.

**What Delta 5 is.** Phobos 0.4.0.2 is a patch release that adds no key,
so Delta 5 keeps every Delta 4 change (`Delta4::In_Series()` is true in
it). The pattern: where 0.4.0.1 had a documented bug, Delta 4 now keeps
the bug and Delta 5 has the fix. A fix that ends a crash goes into every
series. Choose it with `-LIBRARY=Delta5` or `Delta5` in the manifest.

**Changes with Delta 5, and what Delta 4 now does differently:**
1. **Elite scatter.** In gamemd, an elite on a cell makes everyone on it
   scatter whenever the move is not forced. That happens on three
   calls: the aircraft attack, the crusher's warning, and an
   infantryman's warning of a slow shot.
   - Delta 4 now ends the rule only for the first two, the ones its 0.4
     note names. `InfantryClass::Update` brackets its `ScatterContent`
     call with `Library::Delta4::Fire_Warning(true/false)`.
   - Delta 5 ends the rule for all three. An elite then scatters only
     for its own reasons, such as `EliteAbilities=SCATTER`.
2. **`ROF.RandomDelay`**, when neither the weapon nor [CombatDamage]
   gives it: Delta 4 adds no delay (0.4.0.1's bug), Delta 5 adds 0 to 2
   frames.
3. **`AircraftDockingDir(N)`.** When a map INI holds the building's
   section, Delta 4 drops the rules' directions (0.4.0.1's bug), and
   Delta 5 keeps them.
4. **Interception.** Delta 3 and 4 ask the interceptor's shot for `AG=`
   on a projectile on the ground. Delta 5 asks only `AA=`, for one in the
   air.
5. **Animation `Weapon=`.** With Delta 5, an animation attached to a
   living object aims its projectile at that object and detonates it at
   the object's centre (`Delta3::Weapon_Target`). Before, it aimed at
   the cell under the animation.
6. **Tank bunker + `AutoDeath.Behavior=vanish`**, in every series
   (a crash): the bunker's `ClearBunker()` now runs before `UnInit()`.
   gamemd left the bunker pointing at the deleted vehicle.
7. **`[AudioVisual] AnimRemapDefaultColorScheme`** (a 0.4 key that the
   docs first describe in 0.4.0.2), from Delta 4: an AltPalette
   animation with no owner is drawn in the named scheme (53 shades).

**Not built, no change needed.** Harvester counting after a conversion,
`CreateUnit.Owner=killer` on DestroyAnims, and deploying onto
CanBeBuiltOn terrain already work in the existing model. For the
erratic scatter near buildings being placed, no cause was found. Each
reason is in its LIBRARIES row.

**What it changes in the game:** only with Delta 3, 4 or 5 chosen, as
listed above. Without a library, nothing.

**Checked:** native and win32 builds of the six tests above pass. The
native builds of `w21a_infantryupdate_test`, `w13u_unitcrush_test`,
`delta2ore_test`, `delta3warheads_test` and `w13u_clickfire_test` pass.
Nothing was checked in a game.

**Port:** yes, if Udo's Revenge has the Phobos libraries. Add the
`Delta5` id and series, then the changes above, each of which is a few
lines in its own file. The `Fire_Warning` brackets are the only change
in an engine file.

### Add the Delta 6 series (Phobos 0.5) and its planned rows (2026-12-19)

Files: `src/library/delta6.h`, `src/library/delta6.cpp` (new:
`Library::Delta6::In_Series`), `src/library/library.h`,
`src/library/library.cpp` (the `Delta6` id, name and family,
`Delta_Series()` 6), `tests/delta4_test.cpp` (the series checks),
`docs/LIBRARIES.md` ("Delta 6", 513 planned rows), `docs/HUMAN_TESTS.md`,
`docs/HUMAN_CHECKS_ROWS.md`, `docs/PLUGINS.md`.

Delta 6 is Phobos 0.5, which is not yet a stable release; its newest
named pre-release is 0.5-alpha3. It follows the release branch's
documentation and will move to the stable release once that is
published. As of this commit it behaves exactly as Delta 5: no 0.5 row
is built.

The rows are, in the page's order:
- 0.5's new migration items (45): 16 renames, the WarpAway
  redefinition, 7 defaults and 6 vanilla behaviours;
- the pre-release items (52);
- the 0.5 changelog (416).

What it changes in the game: nothing yet.

Checked: `delta4_test` and `library_test` (native) pass.

Port: add the id and series as for Delta 5. Each row arrives with its own
entry here as it is built.

### Delta 6: read the keys Phobos 0.5 renamed (2026-12-19)

**Files.**
- `src/library/delta6.h`, `src/library/delta6.cpp`: `Delta6::Key` and
  `Delta6::Given`.
- Readers: `src/library/delta2warheads.cpp`, `delta3warheads.cpp`,
  `delta3transports.cpp`, `delta3limbo.cpp`, `delta4warheads.cpp`,
  `delta4revenge.cpp`, `delta4effects.cpp`, `delta4convert.cpp`.
- Tests: `tests/delta4_test.cpp`, `tests/delta3transports_test.cpp`.
- Docs: `docs/LIBRARIES.md` (19 Delta 6 rows built).

**Cause.** Phobos 0.5 renamed 16 keys "for consistency". The old names
are still read, a warning goes to debug.log, and the new name wins when
both are in a section.

**The rule.** With Delta 6, each reader asks `Delta6::Key(ini, section,
new, old)` for the name to read:
- the new name, unless only the old one is in that section;
- in that case the old name, with a line in debug.log.

Before Delta 6, the reader keeps the old name. Readers that skip a section
holding none of their keys also accept the new names
(`Delta6::Given`).

**The renames read now:**
- `AutoFire` and `.TargetSelf` → `AutoTargetOwnPosition` and `.Self`;
- the `DetonateOnAllMapObjects.AffectTargets/AffectHouses` →
  `.AffectsTarget/.AffectsHouse`;
- `Crit.Affects` → `Crit.AffectsTarget`, `Crit.AffectBelowPercent` →
  `Crit.AffectsBelowPercent`, `Crit.AffectsHouses` → `Crit.AffectsHouse`;
- `RevengeWeapon.AffectsHouses` and `ReflectDamage.AffectsHouses` →
  `.AffectsHouse`;
- `ConvertN.AffectedHouses` → `ConvertN.AffectsHouse`;
- `LimboKill.Affected` → `LimboKill.AffectsHouse`. Delta 3 reads
  `LimboKill.Affects`, Delta 4 and 5 `LimboKill.Affected`.

Not read yet: the AttachEffect `AffectTargets` and KillWeapon renames.
They belong to 0.5 features that will be built under their new names.

**What it changes in the game:** only with Delta 6 chosen. A 0.5 mod's
renamed keys take effect. A mod with the old names behaves as before.

**Checked:** native and win32 builds pass for `delta4_test`,
`delta3transports_test`, `delta2warheads_test`, `delta3warheads_test`,
`delta3limbo_test`, `delta4_effects_test` and `delta4_convert_test`. Nothing
was checked in a game.

**Port:** yes, with Delta 6. It is one helper, plus one changed name
lookup at each reader.

### Delta 6: WarpAway, Chronoshift.WarpOut/WarpIn, AttachedAnimPosition (2026-12-19)

**Files.**
- `src/library/delta2types.cpp`, `src/library/delta2.h`: `Warp_Anim` is new,
  and `Warp_Away` now depends on the series.
- `src/locomotion/teleportlocomotionclass.cpp`: `WarpAnimOf` takes
  `chronosphere`, which is `Piggybackee != nullptr`.
- `src/temporal/temporalclass.cpp`: the erase animation's order.
- `src/library/delta3anims.cpp`, `src/library/delta3.h`: `AttachedAnimPosition`
  and `Ground_Attached`.
- `src/anim/animclass.cpp`: `GetCoords` for `ground`.
- Tests: `tests/delta2types_test.cpp`, `tests/delta3anims_test.cpp`.
- Docs: `docs/LIBRARIES.md`, `docs/HUMAN_TESTS.md`,
  `docs/HUMAN_CHECKS_ROWS.md`.

**Cause.** Phobos 0.5 redefined `[TechnoType] WarpAway`:
- **Up to 0.4.0.2**, its documentation says it is the animation at the
  source of a Chronosphere warp, in place of `[General] WarpOut`. The
  destination keeps `[General] WarpOut`.
- **From 0.5**, it is the animation played when a temporal warhead erases
  the techno, and it wins over Ares' `Temporal.WarpAway`. The Chronosphere
  warp gets `Chronoshift.WarpOut` and `.WarpIn`, which default to the
  type's `WarpOut` and `WarpIn`.

0.5 also replaced `UseCenterCoordsIfAttached` with `AttachedAnimPosition`
(`default`, `center` or `ground`).

**What it changes in the game:**
- **Delta 2 to 5, a change to the existing model.** Before this, every
  series played the type's `WarpAway` when a unit was erased, which is
  0.5's meaning. Now:
  - an erased unit shows the warhead's or `[General]`'s animation;
  - a Chronosphere warp shows the type's `WarpAway` at its start;
  - at its end, a Chronosphere warp shows `[General] WarpOut`.

  A Chronosphere warp is told apart from a unit's own teleport by the
  Teleport locomotor riding on the unit's own locomotor (a piggyback).
- **Delta 6:** an erased unit shows its `WarpAway`. A Chronosphere warp
  shows `Chronoshift.WarpOut`/`WarpIn`, else the type's `WarpOut`/`WarpIn`.
- **Delta 6 `AttachedAnimPosition`:** `center` is the old `UseCenterCoordsIfAttached=yes`.
  `ground` keeps the animation at the object's centre, at the height of the
  ground under it, every frame. Delta 6 no longer reads
  `UseCenterCoordsIfAttached`.
- Not built yet: lists of animations with a random pick (0.5).
- Without a library, nothing changes.

**Not changed: the seven Interceptor and PassengerDeletion defaults.** The
0.5 notes list them as corrected. The 0.4.0.2 documentation already shows
the corrected values, and so does our model, for every series.

**Checked:** native and win32 builds of `delta2types_test`,
`delta3anims_test`, `w12u_temporalupdate_test` and `w13m_teleportwarp_test`
pass. Native builds of `w13m_teleport_test`, `gamma2_chrono_test`,
`delta3warp_test`, `gamma1_warheads_test`, `delta4_test` and
`delta3fixes_test` pass. Nothing was checked in a game.

**Port:** yes, if Udo's Revenge has the Phobos libraries. Port the Delta 2
to 5 correction even without Delta 6.

### Delta 6: aircraft landing directions by Phobos release (2026-12-19)

**Files:**
- `src/library/delta4landing.cpp` and `src/library/delta4.h`: `Read_Landing_Rules`
  and the changed `Raw` / `Landing_Facing`.
- `src/library/library.cpp`: the call to `Read_Landing_Rules`.
- `tests/delta4_test.cpp`.
- Docs: `docs/LIBRARIES.md`, `docs/HUMAN_TESTS.md`,
  `docs/HUMAN_CHECKS_ROWS.md`.

**Cause.** Phobos 0.5's migration notes name two 0.4 bugs in the landing
direction:
- Values over 255 were clamped to 255.
- In the field, an aircraft with no `LandingDir` took `[AudioVisual] PoseDir`,
  which is in eighths, as a 0-255 direction. It landed facing nearly north.

0.5 fixes both:
- Values wrap, as `PoseDir` does.
- The field uses `[AudioVisual] PoseDir.Field`, which defaults to 32 times
  `PoseDir`, gamemd's facing.

0.5 also adds `AircraftDockingDir.DefaultToPoseDir`, in `[AudioVisual]` and
per building, default yes. With no, a dock without a direction gives the
building's facing again, as gamemd does.

**What it changes in the game:**
- **Delta 4 and 5, a change to the existing model.** An aircraft without
  `LandingDir` now lands in the field facing `PoseDir` read as 256ths;
  before, it took gamemd's facing. Landing directions above 255 are now
  clamped; before, they wrapped.
- **Delta 6:**
  - Directions wrap.
  - In the field the aircraft faces `PoseDir.Field`, else gamemd's facing.
  - `DefaultToPoseDir=no` gives gamemd's facing on a dock without a
    direction.
- Not built yet: `PoseDir.Production`. The factory exit's facing has not
  been found.
- The 0.5 page's INI comment says 8 times PoseDir, and its text says 32.
  32 is taken because it equals gamemd's facing.

**Checked:** native and win32 builds pass for `delta4_test` and
`w13m_fly_test`. Native builds pass for `w17l_aircraft_test`,
`w18l_aircraftattack_test` and `library_test`. Nothing was checked in a game.

**Port:** yes, with the Phobos libraries. Port the Delta 4/5 change even
without Delta 6.

### Delta 6: coloured combat lights and CombatLightDetailLevel.CheckColored (2026-12-19)

**Files:**
- `src/library/delta4lights.cpp`, `src/library/delta4.h`: `Light_Skipped` now
  takes the spotlight flags.
- `src/map/mapclass.cpp`: `FlashbangWarheadAt` passes `disableFlags`.
- `tests/w8m_first_test.cpp`.
- Docs: `docs/LIBRARIES.md`, `docs/HUMAN_TESTS.md`,
  `docs/HUMAN_CHECKS_ROWS.md`.

**Cause.** gamemd always makes a coloured combat light (a light with a
CLDisable flag set), whatever the detail level or frame rate. Phobos 0.4's
`CombatLightDetailLevel` skipped coloured lights as well, and the 0.5
migration notes call that a bug. 0.5 restores gamemd's rule and adds
`CombatLightDetailLevel.CheckColored` to bring back 0.4's behaviour. The
key is read per warhead, else from `[AudioVisual]`, and defaults to no.

**What it changes in the game:**
- **Delta 4 and 5:** unchanged. These series keep 0.4's bug.
- **Delta 6:** coloured lights are made below the detail level unless
  `CheckColored=yes`.

**Checked:** `w8m_first_test` passes on native and win32 builds. Nothing
was checked in a game.

**Port:** yes, with Delta 6.

### Delta 6: ProjectileRange modifiers and a negative Splits.TargetCellRange (2026-12-19)

**Files:**
- `src/library/gamma6projectiles.cpp`
- `src/library/delta4airburst.cpp`
- `tests/delta4_effects_test.cpp`
- `tests/delta4_airburst_test.cpp`
- `docs/LIBRARIES.md`
- `docs/HUMAN_TESTS.md`

**Cause.** Phobos 0.5's migration notes list two changes:
- Ares' `ProjectileRange` now gets the weapon range modifiers when it is
  above 0. `ProjectileRange.ApplyModifiers=no` on the weapon turns that
  off.
- A negative `Splits.TargetCellRange` now means that no nearby cell is
  taken once there are too few technos for `Cluster`.

**What it changes in the game.** Both changes apply with Delta 6 only.
- **ProjectileRange.** A `Ranged=yes` projectile's fuel goes through the
  firer's attached `WeaponRange.Multiplier` and `.ExtraRange`, using Delta
  4's `Attached_Range`. This needs Gamma 6 (Ares) chosen as well.
- **Negative TargetCellRange.** The splits left over after the technos in
  reach are used up are not fired. Before Delta 6, a negative value is
  taken as 0, which aims those splits at the middle cell.

**Checked:** `delta4_effects_test`, `delta4_airburst_test` and
`gamma6_projectiles_test` pass on native and win32 builds. Nothing was
checked in a game.

**Port:** yes, with Delta 6.

### Delta 6: laser trails after the move (2026-12-19)

**Files:**
- `src/library/delta3trails.cpp` and `src/library/delta3.h`: `Update_Foot_Trails`.
- `src/library/delta3transports.cpp`: `Update_Techno` leaves foot trails
  alone in Delta 6.
- `src/foot/footupdate.cpp`: the call after the locomotor block.
- `tests/delta3trails_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** Phobos 0.5 fixed the one-frame lag of units' laser trails. In
our model the trail point was taken in `TechnoClass::Update`. That runs
before `FootClass::Update` moves the unit through its locomotor, so the
point was the one from the frame before.

**What it changes in the game:**
- **Delta 6:** a moving unit's (foot's) trail point is taken in
  `FootClass::Update`, after the locomotor's `Process`.
- **Delta 3 to 5:** unchanged (the lag is kept).
- **Buildings:** unchanged.

**Checked:** `delta3trails_test`, `delta3transports_test` and
`w20l_foot_update_test` pass on native and win32. `w21a_infantryupdate_test`
and `w13m_fly_test` pass on native. Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file, `footupdate.cpp`.

### Delta 6: vertical projectiles' facing and aircraft drop (2026-12-19)

**Files:**
- `src/library/delta6projectiles.cpp` (new) and `src/library/delta6.h`:
  `Read_Projectile`, `Initial_Facing`, `Aircraft_Drop`, `Drop_Straight`,
  `Reset_Projectiles`.
- `src/library/delta6.cpp`: a new `Delta6::Reset`.
- `src/library/library.cpp`: `Read_Bullet_Type` and `Clear` call them.
- `src/techno/technoweapon.cpp`: `TechnoClass::Fire`'s voxel pitch branch.
- `src/aircraft/aircrafttarget.cpp`: `AircraftClass::Fire`.
- `tests/w13a_fire_test.cpp` and `tests/w13f_fire_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** Phobos 0.5 changed two vanilla behaviours of `Vertical=yes`
projectiles. These are migration items 3 and 4, plus the changelog's
"Customize hardcoded projectile initial facing behavior" and its
aircraft-drop fix.

**What it changes in the game:**
- **Delta 6, new projectile key `VerticalInitialFacing=`:** the default is
  yes for `Voxel=` or `Vertical=` projectiles, no otherwise. When it is
  yes, `TechnoClass::Fire` gives the shot gamemd's voxel pitch: straight
  down at a target below the firer, level otherwise. `Arcing=` still
  comes first.
- **Delta 6, new projectile key `Vertical.AircraftFix=`:** the default is
  yes. A `Vertical=` shot fired by an aircraft gets a straight-down
  direction, and its launch length is kept. Without the key, gamemd turns
  a ROT 0 shot level along the aircraft's body at the aircraft's speed,
  and a ROT 1 shot at the target.
- **Before Delta 6:** neither key is read, and gamemd's rules hold.

**Judgement call.** The docs say the shot "drops straight down". I set
the direction straight down whatever the pitch, rather than only skipping
gamemd's turn.

**Checked:**
- `w13a_fire_test` and `w13f_fire_test` pass on native and win32.
  `w13a_fire_test`'s straight-down length check allows 0.001, because
  Wine's table square root makes it 0.99997.
- `library_test` passes on win32. `w13m_fly_test`,
  `w18l_aircraftattack_test` and `gamma6_projectiles_test` pass on native.
- Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches two engine files,
`technoweapon.cpp` and `aircrafttarget.cpp`.

### Delta 6: airstrike target eligibility (2026-12-19)

**Files:**
- `src/library/delta6airstrike.cpp` (new) and `src/library/delta6.h`.
- `src/library/delta6.cpp` (`Reset`).
- `src/library/library.cpp` (`Read_Warhead_Type`, `Read_Techno_Type`).
- Engine files:
  - `src/techno/technoclass.cpp`: the weapon choice.
  - `src/techno/technofire.cpp`: `GetFireError`.
  - `src/infantry/infantrymouse.cpp`: the `MigAttackCursor=` cursor.
  - `src/bullet/bulletdetonate.cpp`: the `Airstrike=` detonation.
  - `src/airstrike/airstrikeclass.cpp`: `Launch`.
- Tests:
  - `tests/delta4_test.cpp`
  - `tests/w8u_selectweapon_test.cpp`
  - `tests/w11u_fire_test.cpp`
  - `tests/w17a_infantrymouse_test.cpp`
  - `tests/w14v_detonate_test.cpp`
  - `tests/w14l_airstrike_test.cpp`
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** Phobos 0.5 checks airstrike target eligibility whichever slot
holds the airstrike weapon (migration item 5). It also adds the warhead
key `AirstrikeTargets=` and fixes 0.4's `AllowAirstrike=no`, which did not
stop every strike.

**New keys (Delta 6):**
- `[Warhead] AirstrikeTargets=`: the default is buildings. It takes a list
  of none, infantry, units, buildings or all. An aircraft, and a building
  counted as a vehicle, are units.
- `[TechnoType] AllowAirstrike=` for non-buildings: the default is yes. A
  building keeps Delta 4's key, which falls back to `CanC4=`.

**What it changes in the game.** In Delta 6, an `Airstrike=` warhead in
any slot asks whether the target is eligible:
- **Weapon choice:** the secondary weapon is used against an eligible
  target. A building that is both a resource destination and a gatherer
  is still not chosen, as in gamemd.
- **`GetFireError`:** firing at an ineligible techno is ILLEGAL.
- **Cursor:** the `MigAttackCursor=` cursor shows only over eligible
  targets.
- **Detonation:** no strike is called on an ineligible target.
- **Launch:** the planes attack the target itself, not its cell.
- **Delta 3 to 5:** gamemd's rules, plus Delta 4's building
  `AllowAirstrike=` in the weapon choice and cursor only.

**Modelled:**
- A non-techno target, such as a cell, is not asked.
- `AirstrikeTargets=all` still asks each type's `AllowAirstrike=`.

**Checked:**
- These tests pass on native: `delta4_test`, `w8u_selectweapon_test`,
  `w11u_fire_test`, `w17a_infantrymouse_test`, `w14v_detonate_test`,
  `w14l_airstrike_test` and `airstrikeclass_test`.
- The same seven pass on win32.
- Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches five engine files.

### Delta 6: paradropped units' missions (2026-12-19)

**Files:**
- `src/library/delta6paradrop.cpp` (new) and `src/library/delta6.h`.
- `src/library/delta6.cpp` (`Reset`).
- `src/library/library.cpp` (`Read_General`, `Read_Techno_Type`).
- `src/aircraft/aircraftcargo.cpp` (`Drop_Paratrooper`).
- `tests/w13f_cargo_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is Phobos 0.5's migration item 1 and its "Customizable
paradropped unit missions". gamemd gives no mission to a vehicle an
aircraft drops, so the vehicle guards. A dropped infantry gets Guard or
Hunt in `InfantryClass::SpawnParachuted`.

**What it changes in the game.** In Delta 6, a techno an aircraft drops
gets a mission once it is out under its parachute. The mission depends on
whether its house is controlled by a human.
- **The keys:** `[General] ParadropMission=` (default Guard) and
  `AIParadropMission=` (default Hunt). A TechnoType can set its own; when
  it doesn't, the `[General]` ones apply.
- **Mission names:** they are matched against gamemd's MissionControl
  names, for example `Area Guard`. A name that isn't a mission is skipped
  (modelled).
- **Result:** an AI's paradropped vehicles now hunt. Infantry are
  unchanged by default.
- **Before Delta 6:** no keys are read.

**Checked:** `w13f_cargo_test` and `library_test` pass on native and win32.
`w13f_fire_test` and `w11m_parachute_test` pass on native. Nothing was
checked in a game.

**Port:** yes, with Delta 6. It touches one engine file,
`aircraftcargo.cpp`.

### Delta 6: a simple deployer's DeployDir (2026-12-19)

**Files:**
- `src/library/delta6deploy.cpp` (new) and `src/library/delta6.h`.
- `src/library/delta6.cpp` (`Reset`).
- `src/library/library.cpp` (`Read_Techno_Type`).
- `src/unit/unitdeploy.cpp` (`UnitClass::Deploy`).
- `tests/delta3deployanim_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** These are Phobos 0.5's migration items 2 and 13. `DeployDir=`
on a VehicleType replaces `DeployingAnim.AllowAnyDirection=`. It also
applies to IsSimpleDeployer units without a `DeployingAnim=` when it is
given.

**What it changes in the game.** In Delta 6, before an IsSimpleDeployer
unit on the ground deploys, it turns to its `DeployDir=` and the deploy
waits until it faces that way.
- **Default:** `[AudioVisual] DeployDir` for a unit with a
  `DeployingAnim=`, otherwise -1.
- **`DeployDir=-1`:** the unit deploys facing any way.
- **Superseded:** Delta 6 no longer asks `AllowAnyDirection=`, nor Ares's
  own turn.
- **Before Delta 6:** unchanged.

**Modelled:**
- The ground only. A jumpjet's turn as it lands stays gamemd's (or
  Ares's).
- gamemd turns no deployer on the ground (checked in the decompile of
  0x739AC0). The 0.5 page's "vanilla" facing rule for units with a
  `DeployingAnim=` is taken as this default.

**Checked:**
- `delta3deployanim_test`, `gamma11_convert_test` and `w12n_deploy_test`
  pass on native and win32.
- `w12m_jumpjetstates_test`, `w15u_trydeploy_test` and `library_test` pass
  on native.
- Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file, `unitdeploy.cpp`.

### Delta 6: logic loop, locomotor weapons, two crash rows (2026-12-19)

**Files:**
- `src/layer/logicclass.cpp` (`LogicClass::Update`).
- `src/techno/technoclass.cpp` (the weapon choice).
- `src/techno/technofire.cpp` (`GetFireError`).
- Tests: `tests/w17m_logic_test.cpp`, `tests/w8u_selectweapon_test.cpp`
  and `tests/w11u_fire_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** These are vanilla fixes from Phobos 0.5's changelog.

**What it changes in the game (Delta 6 only):**
- **Logic loop:** when an object leaves the logic during its own
  `Update`, the next object is updated instead of skipped. The same holds
  when an earlier object is removed.
- **Weapon choice:** a locomotor primary against a building picks the
  secondary only if the secondary isn't a locomotor weapon too.
- **Tank bunkers:** an `IsLocomotor=` warhead can't fire at a vehicle in
  a tank bunker.

**No change** for the 0.5 crash fixes at `0x7120F7` (Strength below
RepairStep) and WalkRate=0. YR OS's `FIX RepairStepCostZero` and
`FIX FootUpdateZeroRate` already cover both in every series.

**Checked:** the three tests pass on native and win32.
`w17n_mainloop_test` and `delta4_weeds_test` pass on native. Nothing was
checked in a game.

**Port:** yes, with Delta 6. It touches three engine files.

### Delta 6: trigger promotions, passive tech buildings' threat (2026-12-19)

**Files:**
- `src/team/reinforcements.cpp` (the group maker).
- `src/library/delta6fixes.cpp` (new) and `src/library/delta6.h`.
- `src/techno/technoclass.cpp` (`GetThreatValue`).
- Tests: `tests/w14a_reinforce_test.cpp` and
  `tests/technothreat_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** These are vanilla fixes from Phobos 0.5's changelog.

**What it changes in the game (Delta 6 only):**
- **Trigger-made teams:** a TeamType's `VeteranLevel=2` or `3` no longer
  promotes a type with `Trainable=no`. `VeteranLevel=0` still makes
  rookies.
- **Tech buildings:** a `NeedsEngineer=` building owned by a
  `MultiplayPassive=` house poses no threat (0), whatever its
  `ThreatPosed=`.
  - Modelled: a garrisoned or bunker building keeps gamemd's value.

**No change** for the 0.5 fix to script actions 56 and 57 (superweapons
3 and 4 fired by index). Delta 4's `AI_Fire_Index` already fires the
chosen weapons by their own index from Delta 4 on.

**Checked:** both tests pass on native and win32.
`w13u_technoslots_test` and `w12u_baseattack_test` pass on native.
Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches two engine files.

### Delta 6: a ship killed in the air does not sink (2026-12-19)

**Files:**
- `src/unit/unitdamage.cpp` (`UnitClass::ReceiveDamage`).
- `tests/w15u_unitdamage_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog.

**What it changes in the game (Delta 6 only):** a heavy ship (at least
`ShipSinkingWeight`, over water) that is killed while in the air, for
example while a magnetron lifts it, no longer sinks. It is destroyed the
ordinary way. Delta 5 and earlier still sink it.

**Checked:** `w15u_unitdamage_test` passes on native and win32. Nothing
was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: hidden allies, deploy health (2026-12-19)

**Files:**
- `src/techno/technofire.cpp` (`GetFireError`).
- `src/library/delta6fixes.cpp` (`Share_Health`) and `src/library/delta6.h`.
- `src/unit/unittrydeploy.cpp` (`UnitClass::TryToDeploy`).
- `src/building/buildingselling.cpp` (the undeploy).
- Tests: `tests/w11u_fire_test.cpp` and `tests/delta6fixes_test.cpp`
  (new).
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** These are vanilla fixes from Phobos 0.5's changelog.

**What it changes in the game (Delta 6 only):**
- **Hidden allies:** a cloaked target in a cell the shooter's house
  doesn't sense can be attacked by any weapon if it belongs to an ally.
  gamemd allows only a weapon that deals no damage (a repairer). An
  enemy's hidden unit is still CANT.
- **Deploy health:** a vehicle deploying into its `DeploysInto=` building,
  or a building undeploying into its `UndeploysInto=` vehicle, no longer
  loses a point of health. gamemd's chopped x87 share turns 333 of 1,000
  into 332.
  - Modelled: the page doesn't say how. Delta 6 works it out in whole
    numbers: health × new Strength ÷ old Strength, truncated, at least 1.

**Checked:** `w11u_fire_test` and `delta6fixes_test` pass on native and
win32. `w15u_trydeploy_test` passes too, but it doesn't reach the
building being made. `gamma7_sale_test` and `delta4_test` pass on native.
The two deploy hooks aren't run by any test, only the helper they call.
Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches three engine files.

### Delta 6: the AI's search for an enemy (2026-12-19)

**Files:**
- `src/house/houseaithink.cpp` (`HouseClass::AI_Think`).
- `tests/w18m_middlemisc_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** Three vanilla fixes from Phobos 0.5's changelog come from one
gamemd quirk. In a multiplayer game, a computer house without an enemy
measures every candidate from its own base. All of them come out 0 away,
so it picks the first house in the array. That can be an ally: the anger
goes to a friend, `UpdateAngerNodes` never takes an ally as the enemy, and
no new enemy is ever found, after defeating the old one or allying with
it.

**What it changes in the game (Delta 6 only):** the search leaves allies
out and measures each candidate from that house's own `BaseCenter` (else
its `BaseSpawnCell`). The nearest enemy gets the anger point and becomes
the enemy.
- Modelled: the anger from damage (`TechnoClass::ReceiveDamage`) is left
  as gamemd's.

**Checked:** `w18m_middlemisc_test` passes on native and win32. Nothing
was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: sidebar movies outside the campaign (2026-12-19)

**Files:**
- `src/movie/movie.cpp` (`Game::PlayMovieInSidebar(int, bool)`).
- `tests/w27b25_movieplay_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog.

**What it changes in the game (Delta 6 only):** trigger actions 100
(Play Sidebar Movie) and 117 (Play Sidebar Movie and pause) now play their
movie in skirmish and multiplayer games too. gamemd plays it only in a
campaign.
- Modelled: the by-name copy of the function, which nothing in the game
  calls, keeps gamemd's campaign-only test.

**Checked:** `w27b25_movieplay_test` passes on native and win32.
`w11x_execute_test` passes on native. Nothing was checked in a game,
including whether a pausing movie behaves in a networked game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: OmniFire turrets, charging allies' tesla coils (2026-12-19)

**Files:**
- `src/building/buildingslots14.cpp` (`BuildingClass::GetFireError`).
- `src/library/delta6fixes.cpp` (`Charges_Ally`) and `src/library/delta6.h`.
- `src/foot/footmissions.cpp` (`Mission_Guard`) and `src/foot/footguard.cpp`
  (`Mission_AreaGuard`).
- Tests: `tests/w14l_buildingslots_test.cpp`,
  `tests/w13l_footmission_test.cpp` and `tests/w13l_footguard_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** These are vanilla fixes from Phobos 0.5's changelog.

**What it changes in the game (Delta 6 only):**
- **OmniFire on buildings:** a turreted building (`Turret=yes`) firing an
  `OmniFire=` weapon no longer waits for its turret to face the target.
- **Tesla coils:** an `ElectricAssault=` unit with nothing to do (guard or
  area guard) now charges an `Overpowerable=` building of an ally beside
  it. gamemd charges only its own house's.

**Checked:** the three tests pass on native and win32. Nothing was checked
in a game.

**Port:** yes, with Delta 6. It touches three engine files.

### Delta 6: the cursor updated every millisecond (2026-12-19)

**Files:**
- `src/ui/wwmouseclass.cpp` (`WWMouseClass::StartMouseThread`).
- `tests/w23u_mousethread_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a change from Phobos 0.5's changelog.

**What it changes in the game (Delta 6 only):** the mouse thread redraws
the cursor every 1 ms instead of every 16 ms, so the cursor follows the
mouse more smoothly. The interval is set on the main thread when the mouse
thread starts. WinMain picks the libraries before that, so the mouse
thread never reads library state itself.

**Checked:** `w23u_mousethread_test` passes on native and win32. Nothing
was checked in a game. The cursor thread now takes the mouse lock 16 times
as often; whether that costs frame rate wasn't measured.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: the MPDebug timer hidden with the stats (2026-12-19)

**Files:**
- `src/ipx/mpdebug.cpp` (`DrawMPDebugInfo`).
- `tests/w15a_mpdebug_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog.

**What it changes in the game (Delta 6 only):** with `-MPDEBUG`, the
seconds-since-the-last-event figure at the top of the screen (the
"timer") is drawn only while the debug stats are switched on. gamemd
draws it even when they are off.

**Checked:** `w15a_mpdebug_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: the reveal crate for player-controlled houses (2026-12-19)

**Files:**
- `src/cell/cellcrate.cpp` (`CellClass::CollectCrate`).
- `tests/w14l_crate_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog.

**What it changes in the game (Delta 6 only):** in a campaign, when a
unit of another house the player controls picks up a reveal crate, the map
is revealed for the player. That covers a house that is
`IsInPlayerControl` but isn't the player's own. gamemd's
`MapClass::Reveal` acts only when the current player's own house picks it
up.

**Checked:** `w14l_crate_test` passes on native and win32. The test stops
before the map walk, because the player is already a Visionary there.
Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: making a factory primary gives it no Unload (2026-12-19)

**Files:**
- `src/building/buildingclick.cpp` (`BuildingClass::ObjectClickedAction`).
- `tests/w15a_buildingclick_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. When a
factory is clicked on itself, gamemd sends the Primary event and then
also orders Unload if the factory is a gap generator, a unit or infantry
absorber, or has occupants.

**What it changes in the game (Delta 6 only):** clicking a factory on
itself only makes it the primary factory.
- Modelled: the page names no cause. The self click is the one place
  gamemd orders both. In Delta 6, a factory that is also an absorber or a
  garrison can no longer be emptied by clicking it.

**Checked:** `w15a_buildingclick_test` passes on native and win32.
Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: low flyers hit once by a blast (2026-12-19)

**Files:**
- `src/map/mapclass.cpp` (`MapClass::DamageArea`).
- `tests/w11a_damage_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. For a blast
above the ground, gamemd first lists what the aircraft tracker finds in
reach. It then lists what stands in each cell. An aircraft or jumpjet
taking off or landing is in both lists, so it takes the damage twice.

**What it changes in the game (Delta 6 only):** the cell pass skips
anything the tracker pass already listed. The object is hit once, at the
tracker's distance. That covers the cell's own list and, with Delta 4's
both-levels pass, the other level's list.
- Modelled: the page names no cause.
- Multi-cell buildings are still hit once per cell, as in gamemd.

**Checked:** `w11a_damage_test` passes on native and win32. It shows two
hits before the fix and one after. Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: enslaved slaves don't cheer (2026-12-19)

**Files:**
- `src/infantry/infantryclass.cpp` (`InfantryClass::Cheer`).
- `tests/w12l_infantryslots_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. Slaves
belong to the slave master's house, so `HouseClass::Cheer` makes them
cheer too. That cheer comes from the AllCheer event and from the Cheer
trigger action.

**What it changes in the game (Delta 6 only):** an infantry with a
`SlaveOwner` ignores an unforced cheer. Slaves freed when their master
dies still cheer, because the slave manager forces that cheer.

**Checked:** `w12l_infantryslots_test` passes on native and win32.
Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: friendly or zero hits don't alert the AI (2026-12-19)

**Files:**
- `src/building/buildingdamage.cpp` (`BuildingClass::ReceiveDamage`).
- `src/library/delta6fixes.cpp` and `delta6.h` (`Quiet_Hit`).
- `tests/w12l_buildingdamage_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. When
anything hits a building, gamemd sets the owner's `LATime` (last attacked
time) and `LAEnemy` and calls `TechnoClass::BaseIsAttacked`. `AI_Think`
then reads `LATime` as "under attack" for 900 frames. That happens even
when the attacker is an ally, or the hit deals nothing.

**What it changes in the game (Delta 6 only):** a hit whose incoming
damage is 0 or less, or whose attacker belongs to an allied house
(including the owner's own), leaves that state alone.
- Modelled: "damage not greater than 0" is read as the incoming value,
  before armor.
- The "under attack" EVA announcement further down is unchanged.

**Checked:** `w12l_buildingdamage_test` and `delta6fixes_test` pass on
native and win32. Nothing was checked in a game.

**Port:** yes, with Delta 6.

### Delta 6: air-only weapons find falling paratroopers (2026-12-19)

**Files:**
- `src/techno/technothreat.cpp` (`TechnoClass::GreatestThreat`).
- `tests/w14u_greatestthreat_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. A weapon
with AA=yes and AG=no searches with threat 5, which only reads the
aircraft tracker and then returns. A paratrooper or a dropped vehicle is
falling (`IsFallingDown`), but it joins the tracker only when its type is
`ConsideredAircraft`. So the search never sees it.

**What it changes in the game (Delta 6 only):** when the search includes
the air bit, it also checks falling objects that aren't
`ConsideredAircraft`.
- They must be within the same square of rings the tracker covers.
- It uses the same ally, enemy-house and `CanAutoTargetObject` rules as
  the tracker loop, and the same `DistributedFire` listing.
- When the search also has ground bits, falling objects of a kind the
  rings already check are left to the rings.
- Modelled: the page names no cause.

**Checked:** `w14u_greatestthreat_test` passes on native and win32.
Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: the Dominator keeps the player's selection (2026-12-19)

**Files:**
- `src/super/supereffects.cpp` (`PsyDom::Fire`).
- `src/library/delta6fixes.cpp` and `delta6.h` (`Keep_Selected`).
- `tests/w12a_psydomfire_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. Take an
enemy unit the player holds by regular mind control and has selected.
When the player's Psychic Dominator catches it, gamemd first frees it
(`FreeUnit` hands it back to its first owner). `SetOwningHouse` then drops
the player's selection, and the catch gives the unit back to the player
unselected.

**What it changes in the game (Delta 6 only):** a unit that was selected
before the catch, and that ends up the player's after it, is selected
again.
- The Ares `MindControl.Permanent=` capture (`Gamma1::Perma_Capture`)
  refuses a unit its own house already holds, so it never meets this case
  and is unchanged.

**Checked:** `w12a_psydomfire_test` and `delta6fixes_test` pass on native
and win32. The test fakes the owner change with TechnoClass's own
deselect rule. Nothing was checked in a game.

**Port:** yes, with Delta 6.

### Delta 6: no crash voice for units dropped by a locomotor warhead (2026-12-19)

**Files:**
- `src/foot/footupdate.cpp` (`FootClass::Update`).
- `tests/w20l_foot_update_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. When an
`IsLocomotor=yes` warhead (the magnetron) lets go of a unit in the air,
`TechnoClass::ReleaseLocomotor` sets `IsCrashing` and
`IsBeingManipulated` on it. `FootClass::Update` then plays the type's
`VoiceCrashing` (for the player's own unit) and its `CrashingSound`, as if
the unit had been shot down.

**What it changes in the game (Delta 6 only):** a unit that starts
crashing while `IsBeingManipulated` plays neither sound. Its move-sound
loop still ends.

**Checked:** `w20l_foot_update_test` passes on native and win32, and
`w20l_air_update_test` still passes. Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: deactivated technos drop their building link (2026-12-19)

**Files:**
- `src/techno/technostate.cpp` (`TechnoClass::Deactivate`).
- `tests/w10u_techno_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. When a
techno is deactivated (EMP, a robot tank losing its control center),
gamemd keeps its radio link. That leaves a dock, repair bay or refinery it
was heading for still waiting on it.

**What it changes in the game (Delta 6 only):** if the first radio link
is a building and the techno isn't docked on that building, it sends
`NotifyUnlink`. That empties the link on both sides. A unit already docked
on the building under it is left alone, as in gamemd.

**Checked:** `w10u_techno_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: non-crashable NotHuman paratroopers explode (2026-12-19)

**Files:**
- `src/infantry/infantrydamage.cpp` (`InfantryClass::ReceiveDamage`).
- `tests/w20l_inf_damage_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. A soldier
killed under its parachute (the `Paradrop` sequence) normally takes death
3 and explodes. gamemd checks `NotHuman=` first, though. A NotHuman
paratrooper plays `Die1` instead, and its body stays and falls to the
ground, as if it were `Crashable=yes`.

**What it changes in the game (Delta 6 only):** a NotHuman soldier killed
in its Paradrop sequence, whose type isn't `Crashable`, skips the NotHuman
branch. It takes the paratrooper's explosion (`InfantryExplode`) and is
removed. A `Crashable=yes` one keeps gamemd's `Die1` and fall.

**Checked:** `w20l_inf_damage_test` passes on native and win32. Nothing
was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: an engineer's repair clears the damage smoke (2026-12-19)

**Files:**
- `src/techno/technoslots13.cpp` (`TechnoClass::OnFinishRepair`).
- `tests/w13u_technoslots_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. An
engineer repairs a building through `TechnoClass::OnFinishRepair`. That
restores full health and the undamaged animations, but leaves the
building's `DamageParticleSystem` (its damage smoke) running.
`BuildingClass::UpdateRepairs`, the normal repair step, does remove it
once the building is above `ConditionYellow`.

**What it changes in the game (Delta 6 only):** after an engineer repair
that leaves the building above `ConditionYellow`, the damage smoke stops.

**Checked:** `w13u_technoslots_test` passes on native and win32. Nothing
was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: the AI's construction yard plays ProductionAnim (2026-12-19)

**Files:**
- `src/building/buildingkickout.cpp` (`KickOutBuilding`, part of
  `BuildingClass::KickOutUnit`).
- `tests/w18l_kickout_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. When a
human places a building, the PLACE event sends the factory
`RequestEndProduction`. `BuildingClass::ReceiveCommand` answers it by
queueing Guard and, for a construction yard, playing `ProductionAnim`.
The computer places its buildings through `KickOutUnit`, which sends the
factory nothing, so the animation never plays.

**What it changes in the game (Delta 6 only):** after the computer's
building is put down, the factory is sent `RequestEndProduction`.
- Modelled: only that message is sent. The human's `RequestLink` is not
  copied, so the buildup still sends the factory nothing, as before.

**Checked:** `w18l_kickout_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: cloaked jumpjet soldiers cast no shadow (2026-12-19)

**Files:**
- `src/infantry/infantrydraw.cpp` (`InfantryClass::DrawIt`).
- `tests/w20l_inf_draw_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog. A soldier
above the ground (a jumpjet trooper) gets its ground shadow, frame 1 of
`INFSHDW.SHP`, from a separate `CC_Draw_Shape` drawn before the body.
Only the body's `Draw_A_SHP` checks for "hidden". So a cloaked trooper
that enemies can't see still shows its shadow.

**What it changes in the game (Delta 6 only):** that shadow isn't drawn
while the soldier's `VisualCharacter` is 5 (hidden). A soldier the player
can see through the cloak (the owner's translucent view) keeps its
shadow, as vehicles keep theirs in `Draw_A_SHP`.

**Checked:** `w20l_inf_draw_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: a soldier passing a tree no longer claims the cell (2026-12-19)

**Files:**
- `src/infantry/infantryclass.cpp` (`InfantryClass::UnmarkAllOccupationBits`).
- `src/library/delta6fixes.cpp` and `src/library/delta6.h` (new
  `Tree_Bits`).
- `tests/objectmark_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog.
- A soldier marks its sub-cell bit and sets the cell's
  `InfantryOwnerIndex` to its house.
- When it leaves, the owner is forgotten only once bits 0x4, 0x8 and
  0x10 are all clear.
- A tree (`TerrainClass`) sets those same bits, from
  `TemperateOccupationBits` or `SnowOccupationBits`. So after one soldier
  walks through a tree cell, the cell stays that house's.
- Every other house's units then read the cell as enemy infantry:
  `MoveNo` for unarmed soldiers, and "destroyable" for vehicles and armed
  soldiers.

**What it changes in the game (Delta 6 only):** when the owner test is
made, the bits held by the cell's non-passable terrain objects don't
count. The owner is forgotten when no soldier's outer position is left.
A Phobos `IsPassable=yes` terrain object takes no bits, so it isn't
masked.

**Checked:** `objectmark_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6. `Tree_Bits` walks the cell's ground object
list.

### Delta 6: an airstrike-calling building is no longer always tinted (2026-12-19)

**Files:**
- `src/building/buildingdraw.cpp` (`BuildingClass::DrawIt` 0x43D290 and
  `BuildingClass::Draw` 0x43DA80).
- `src/library/delta6fixes.cpp` and `src/library/delta6.h` (new
  `Strike_Owner`).
- `tests/w11y_draw_test.cpp` and `tests/w11l_draw_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog.
- `TechnoClass`'s init gives a techno of an `AirstrikeTeam=` type an
  `AirstrikeClass` of its own, in `Airstrike` (+0x294).
- The building that a strike is aimed at gets the same pointer.
- Both building draws tint `LaserTargetColor` whenever the pointer is
  set, so a building that calls airstrikes is tinted all the time.
- The light stage and every other reader already check
  `Airstrike->Target == this`.

**What it changes in the game (Delta 6 only):** both draws tint only
while the building's strike is aimed at the building itself.

**Checked:** both draw tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6. The separate-pointer row ("Separated the
AirstrikeClass pointer...") is still planned.

### Delta 4 correction, Delta 6 row: a building captured mid-buildup finishes it (2026-12-19)

**Files:**
- `src/techno/technoclass.cpp` (`TechnoClass::SetOwningHouse`, 0x7014A0).
- `tests/w12a_buildingowner_test.cpp`.
- `docs/LIBRARIES.md`: the Delta 4 row is corrected and the Delta 6 row
  is built.
- `docs/HUMAN_TESTS.md`.

**Bug in our Delta 4 build.** Delta 4's `Mid_Buildup` (Phobos 0.4:
"owner changed during buildup") was meant to stop
`BuildingClass::SetOwningHouse` from placing a building mid-buildup. In
a game it never took effect:
- `TechnoClass::SetOwningHouse`, which runs first, calls
  `QueueMission(Guard, true)`.
- A building is always ready for its next mission, so Guard starts at
  once and the Construction mission is gone.
- By the time `Mid_Buildup` asks, the building is in Guard, so it was
  still placed as captured.
- The old test stood in for `QueueMission` and missed this. It now runs
  the real one, and fails without this change.

**What changes in the game (Delta 4 and later):** for a building
mid-buildup, `TechnoClass::SetOwningHouse` neither queues Guard nor
calls `EnterIdleMode`. The buildup plays on. At its end,
`Mission_Construction` sends the factory link `RequestEndProduction`,
unlinks, and calls `Place(false)` for the new owner, which gives the
purifier, dock and self-heal counts once.

**Delta 6 row.** Phobos 0.5's changelog repeats 0.4's text word for
word, so the same code marks it built. 0.5 names nothing more, so
nothing more was modelled.

**Checked:** `w12a_buildingowner_test` passes on native and win32.
Nothing was checked in a game.

**Port:** yes. Udo's Revenge has Delta 4, so it needs this even without
Delta 6.

### Delta 6: area guard picks its next target as soon as it can fire (2026-12-19)

**Files:**
- `src/foot/footguard.cpp` (`FootClass::Mission_AreaGuard`, 0x4D6AA0).
- `tests/w13l_footguard_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code.
- `Mission_Guard` returns the frames its rearm timer has left, so a
  guard that killed its target looks again as soon as it can fire.
- `Mission_AreaGuard` always returns `[Area Guard] Rate` × 900 plus 1 to
  5 frames (a sixth of that at close range). So after a kill it sleeps
  the whole rate before it looks again.
- Nothing else wakes the mission when the target dies.

**What it changes in the game (Delta 6 only):** while rearming, area
guard returns the rearm frames left when that's sooner than its delay.
- Modelled: Guard's "DistributedFire with targets comes back at once"
  rule isn't copied.

**Checked:** `w13l_footguard_test` passes on native and win32. Nothing
was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: dead fliers crashing off the map are removed (2026-12-19)

**Files:**
- `src/locomotion/flylocomotionclass.cpp` (`Update_Flight`, 0x4CD600).
- `src/locomotion/jumpjetlocomotionclass.cpp` (`Process_Crashing`,
  0x54CA90).
- `tests/w13m_fly_test.cpp` and `tests/w13m_jumpjet_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code.
- Both locomotors lower a falling techno only when the cell below is
  legal (`CoordinatesLegal`).
- Off the map, its height never reaches 0, so it never lands and is never
  `UnInit`.
- It stays its house's forever: it holds a production slot and counts
  toward unit limits.
- The Rocket locomotor isn't affected: a dead rocket explodes and is
  `UnInit` wherever it is.

**What it changes in the game (Delta 6 only):** a dead (Health 0)
crashing techno over a cell that isn't legal is `UnInit` at once and
removed from the aircraft tracker. A jumpjet also lets its cell go and
its state becomes Crashed.
- Modelled: off the map there's no death weapon, impact sound or
  explosion.
- Modelled: a live falling techno (unpowered, or dropped by a magnetron)
  is left alone, as in gamemd.

**Checked:** both tests pass on native and win32. Nothing was checked in
a game.

**Port:** yes, with Delta 6.

### Delta 6: miners with Passengers= or DeployFire= unload at the refinery (2026-12-19)

**Files:**
- `src/unit/unitunload.cpp` (`UnitClass::Mission_Unload`, 0x73D630).
- `tests/w17a_unload_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code. `Mission_Unload` asks `Passengers > 0` and
`DeployFire` (not a simple deployer) before `Harvester`/`Weeder`. So a
miner type with either key, docked at its refinery, lets out passengers
or fires at its own cell, and never unloads its ore.

**What it changes in the game (Delta 6 only):** a harvester or weeder
whose first radio link is a building (its dock) goes to the miner's
unload first. With no such link (a player's deploy order), the order
stays as in gamemd: passengers out, or the deploy shot.

**Checked:** `w17a_unload_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: a chronoshifted techno with no room is not sent to cell (0, 0) (2026-12-19)

**Files:**
- `src/locomotion/teleportlocomotionclass.cpp` (`Clear_Landing`,
  0x718260).
- `tests/w13m_teleportwarp_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code.
- When a warp's landing spot is blocked (a building, or a bridge head
  without bit 0x200), `Clear_Landing` moves `ChronoDestCoords` to the
  same spot in the nearest free cell (`NearByLocation`).
- The search's "none found" answer, the zero cell, isn't checked.
- The next frame's `Clear_Landing` finds cell (0, 0) clear, and the
  techno lands there.

**What it changes in the game (Delta 6 only):** with no free cell found,
`ChronoDestCoords` becomes the techno's own `Location`, the spot it
warped out from. It lands back there.
- Modelled: the Phobos page names no fallback.

**Checked:** `w13m_teleportwarp_test` passes on native and win32. Nothing
was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: equal-threat attackers no longer swap a unit's target (2026-12-19)

**Files:**
- `src/techno/technothreat.cpp` (`TechnoClass::CanRetaliateToAttacker`,
  0x7087C0).
- `tests/w12u_technothreat_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code.
- A computer's unit with an object target compares the attacker's
  threat with its target's (`ThreatCoeffients`). It answers when the
  attacker's is greater **or equal**.
- So with two attackers of the same worth, each hit from the one it is
  not shooting turns it to that one, and back.

**What it changes in the game (Delta 6 only):** an attacker of exactly
the same worth as the target, and not the target itself, is not
answered. A worthier attacker still is. Human players' units take the
earlier "has a target" exit in gamemd, so this only touches computer
houses.

**Checked:** `w12u_technothreat_test` passes on native and win32.
Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: ordinary miners go back to work once ore regrows (2026-12-19)

**Files:**
- `src/unit/unitslots13.cpp` (`UnitClass::Mission_Guard`, 0x740810).
- `tests/w14a_unitguard_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code.
- A miner that unloads and finds no ore left becomes "useless", moves
  off the refinery to a cell beside it, and guards.
- In guard, a human player's miner goes back to harvesting only if it is
  a chrono miner (`Teleporter=yes`) beside its own refinery. So a chrono
  miner keeps retrying and finds regrown ore; any other miner idles
  there forever.

**What it changes in the game (Delta 6 only):** any human player's miner
beside a refinery of its own house goes back to harvesting from guard,
as a chrono miner does. The "full and moving" rule stays chrono-only.

**Modelled (judgement calls):**
- The Phobos page names no mechanism; this copies gamemd's own chrono
  miner rule.
- A miner idle away from a refinery stays idle, as in gamemd.
- Computer houses are left alone: their miners wait on `IsTiberiumShort`,
  which nothing clears after it's set. That is outside this row.
- A player who parks an ordinary miner beside its refinery in guard will
  see it go out to harvest. A chrono miner already does this in gamemd.

**Checked:** `w14a_unitguard_test` passes on native and win32. Nothing
was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: big buildings take their spawned aircraft back (2026-12-19)

**Files:**
- `src/spawn/spawnmanagerclass.cpp` (`SpawnManagerClass::Update`,
  0x6B7230, the Returning state).
- `src/library/delta6.h` and `src/library/delta6fixes.cpp` (new
  `Spawn_Home`).
- `tests/w13f_spawn_test.cpp` (new `TestBuildingHome`).
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code.
- A returning spawn is sent to its carrier. For a building that means
  the building's centre (`GetCoords`).
- It counts as landed only in the carrier's `GetMapCoords` cell. For a
  building that is the top-left cell of its foundation.
- For any foundation bigger than 1x1 the centre is in another cell. The
  spawn circles over the centre and is never reloaded.

**What it changes in the game (Delta 6 only):** a spawn over any cell of
a building carrier's foundation (its width and height from the top-left
cell, custom foundations included through their size) counts as home.
It still has to be less than 20 leptons above the building. Unit
carriers are unchanged.

**Checked:** `w13f_spawn_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6. One engine file plus the Delta 6 helper.

### Delta 6: amphibious crushers and destroyers enter water buildings (2026-12-19)

**Files:**
- `src/building/buildingreceive.cpp` (`BuildingClass::ReceiveCommand`,
  0x43C2D0, the naval test).
- `src/library/delta6.h` and `src/library/delta6fixes.cpp` (new
  `Amphibious_Enters`).
- `tests/w11l_receive_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code. A building answers a visitor only when both are
naval or both are not, unless the visitor's `MovementZone=` is
`Amphibious` (5). `AmphibiousDestroyer` (3) and `AmphibiousCrusher` (4)
fall under the naval test, so a land unit of those zones bounces off a
naval building (a shipyard, a naval repair dock).

**What it changes in the game (Delta 6 only):** zones 3 and 4 pass the
naval test as zone 5 does. This is the same rule as the Antares fix
already built for Gamma12A on 12-14; if Udo's Revenge has that one,
this is the same line with a Delta 6 switch.

**Checked:** `w11l_receive_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6. One engine file plus the Delta 6 helper.

### Delta 6: a map section no longer wipes a type's barrel recoil (2026-12-19)

**Files:**
- `src/types/technotypeload.cpp` (`TechnoTypeClass::LoadFromINI`,
  0x712170).
- `src/library/delta6.h` and `src/library/delta6fixes.cpp` (new
  `Barrel_Note` and `Barrel_Keep`).
- `tests/w15u_technotypeload_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code.
- Each read of a type copies the turret's recoil data over the barrel's.
- It then reads the `Barrel*` keys with the turret's values as defaults.
- When a map has a section for the type, that section is read after the
  rules. Without `Barrel*` keys there, the barrel values the rules set
  are replaced by the turret's.

**What it changes in the game (Delta 6 only):** a barrel value that
differed from the turret's before a read is kept when that read's
section has no key for it. A value that matched the turret's (no
`Barrel*` key earlier) still follows the turret's new value, as in
gamemd.
- Modelled: a `Barrel*` key set to the same number as the turret's
  counts as following the turret.
- The rule sits in two helpers called from `if constexpr
  (Library::Points)` blocks, so `LoadFromINI` stays translatable for the
  VC6 byte-match (a lambda would not be).

**Checked:** `w15u_technotypeload_test` passes on native and win32.
Nothing was checked in a game.

**Port:** yes, with Delta 6. One engine file plus the Delta 6 helpers.

### Delta 6: balloon simple deployers stay up when they arrive (2026-12-19)

**Files:**
- `src/locomotion/jumpjetlocomotionclass.cpp` (`Process_Hovering`,
  0x54BD30).
- `tests/w12m_jumpjetstates_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code. Over its destination with no target, a jumpjet
hovers on if it is a simple deployer that deploys to land (and is not in
the air), or else if it has `BalloonHover=yes`. A simple deployer never
reaches the balloon test. So a `BalloonHover=yes`,
`IsSimpleDeployer=yes`, `DeployToLand=no` unit lands each time it
arrives.

**What it changes in the game (Delta 6 only):** such a unit hovers on as
any balloon does: its height is unchanged and it takes the next planned
waypoint. A simple deployer that deploys to land is unchanged.

**Checked:** `w12m_jumpjetstates_test` passes on native and win32.
Nothing was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: tunnelling miners find docks past water and cliffs (2026-12-19)

**Files:**
- `src/foot/footclass.cpp` (`FootClass::FindCloserDockBuilding`,
  0x4DEE80).
- `tests/w13a_footslots_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code. Before a ground unit takes a dock, the dock's cell
and the cell the unit heads for must share a zone for its
`MovementZone=`. A `Subterannean` unit tunnels under water and cliffs,
but its zones are still parted by them. So a tunnelling miner in an
enclosed area finds no refinery and idles.

**What it changes in the game (Delta 6 only):** a `Subterannean` unit
skips the zone test in the dock search; any dock of the type that
answers its radio counts.
- Modelled: only the dock search changes; ore and repair-bay searches
  keep gamemd's zones.

**Checked:** `w13a_footslots_test` passes on native and win32. Nothing
was checked in a game.

**Port:** yes, with Delta 6. It touches one engine file.

### Delta 6: a vehicle disguised as a tree is not lit as curtained (2026-12-19)

**Files:**
- `src/techno/technodraw.cpp` (`TechnoClass::DrawObject`, 0x705E00).
- `src/unit/unitdrawshp.cpp` (`UnitClass::DrawAsSHP`, the Delta 4 light
  and tint it passes on).
- `src/library/delta6.h` and `src/library/delta6fixes.cpp` (new
  `Scenery_Disguise`).
- `tests/w27b07_drawobject_test.cpp`.
- `docs/LIBRARIES.md` and `docs/HUMAN_TESTS.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code. A vehicle the player can't see clearly is drawn
as its disguise. For an overlay or tree disguise that is the cell's
palette and light. The Iron Curtain (and a building's own air strike)
light change is applied afterwards anyway, so the "tree" glows.

**What it changes in the game (Delta 6 only):** when the current player
sees a techno as an overlay or terrain disguise, no Iron Curtain or air
strike light is applied, and none of Delta 4's light or tint (custom
`Tint.Color=`, the Iron Curtain's and berzerk's tints). Seen as another
unit, or seen clearly, nothing changes.

**Checked:** `w27b07_drawobject_test` passes on native and win32. Nothing
was checked in a game.

**Port:** yes, with Delta 6. Two engine files plus the Delta 6 helper.

### Delta 6: vehicles that cannot move drop targets out of reach (2026-12-19)

**Files:**
- `src/foot/footapproach.cpp` (`FootClass::ApproachTarget`, 0x4D5690).
- `src/library/delta6.h` and `src/library/delta6fixes.cpp` (new
  `Cannot_Move`).
- `tests/w21a_approach_test.cpp`.
- `docs/LIBRARIES.md`.

**Cause.** This is a vanilla fix from Phobos 0.5's changelog; the cause
was found in the code. ApproachTarget only lets a unit give up a target
out of reach when its type has `CanApproachTarget=no` (or it is draining,
bunkered or in an open-topped transport), and even then keeps it on
Attack, a human's Area Guard and the computer's Hunt. A vehicle with
`Speed=0` never gets there, so it keeps trying to drive to the target.

**What it changes in the game (Delta 6 only):** a vehicle with `Speed=0`,
or whose `MovementRestrictedTo=` ground (or a tunnel) is on none of the
eight cells around it, drops a target out of its weapon's reach on any
mission, and its destination with it. A target in reach is kept as
before.

**Judgement call:** "cannot move due to MovementRestrictedTo" is read as
no cell of that ground beside the vehicle.

**Checked:** `w21a_approach_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6. One engine file plus the Delta 6 helper.

### Delta 6: voxel sections scaled to nothing are not drawn (2026-12-19)

**Files:**
- `src/techno/technovoxel.cpp` (`TechnoClass::RenderVoxel`, 0x706ED0).
- `src/library/delta6.h` and `src/library/delta6fixes.cpp` (new
  `Hidden_Section`).
- `tests/w14u_technovoxel_test.cpp`.
- `docs/LIBRARIES.md`.

**What it changes in the game (Delta 6 only):** when a voxel section's
motion (HVA) frame scales it to 0 on all three axes (the frame matrix's
main diagonal all zeros), the section is skipped instead of being queued
and drawn as a point. Modders use such frames to hide parts of a voxel;
skipping them saves the drawing work.

**Judgement call:** only a techno's voxel bodies (RenderVoxel). Bullets',
voxel animations' and the shadow's drawing are unchanged.

**Checked:** `w14u_technovoxel_test` passes on native and win32. Nothing
was checked in a game.

**Port:** yes, with Delta 6. One engine file plus the Delta 6 helper.

### Delta 6: `[CombatDamage] Warhead.PreventScatter=` (2026-12-19)

**Files:**
- `src/library/delta6fixes.cpp`, `src/library/delta6.h`,
  `src/library/delta6.cpp` (new `Read_Scatter_Rules`,
  `Prevent_Scatter_Default`, `Reset_Scatter`).
- `src/library/library.cpp` (the rules read).
- `src/library/gamma6tags.cpp` (`Prevent_Scatter`).
- `tests/gamma12a_test.cpp`.
- `docs/LIBRARIES.md`.

**What it changes in the game (Delta 6 with Ares 0.7 or later):**
`[CombatDamage] Warhead.PreventScatter=` (default no) is read from the
rules. A warhead that does not set Ares's `PreventScatter=` itself takes
that value. A warhead's own key still wins. Gamma 12A (Antares) already
read the same key; either one turns the default on.

**Checked:** `gamma12a_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6, where Ares's `PreventScatter=` is ported.

### Delta 6: infantry transports take InitialPayload; EMP'd AI factories (2026-12-19)

**Files:**
- `src/library/gamma7payload.cpp` (`Read_Payload_Keys`, `Payload_Plan`).
- `tests/gamma7_payload_test.cpp`.
- `docs/LIBRARIES.md`.

**What it changes in the game (Delta 6 with Ares 0.A or later):** an
InfantryType's `InitialPayload.Types=` and `InitialPayload.Nums=` are read,
and an infantry transport (`Passengers=` above 0) starts with that
payload, up to its room. Before, only Gamma 12A (Antares) allowed this.

**Also marked, no code:** Phobos 0.5's "Ares' EMP not suspending the
production of AI factories". Our Ares model (Gamma 2, `Factory_Stopped`)
already stops every house's factories, the computer's included, while all
its factory buildings of that kind are under EMP.

**Checked:** `gamma7_payload_test` passes on native and win32. Nothing was
checked in a game.

**Port:** yes, with Delta 6, where Ares's InitialPayload is ported.

### Delta 6: ProneSpeed and DamagedSpeed (2026-12-19)

**Files:**
- `src/library/delta6speed.cpp` (new), `src/library/delta6.h`,
  `src/library/delta6.cpp`, `src/library/library.cpp` (reads and reset).
- `src/infantry/infantryclass.cpp` (`InfantryClass::GetCurrentSpeed`,
  0x521D80).
- `src/locomotion/drivetrack.h` (`Start_Next_Track`, Drive and Ship).
- `tests/delta6fixes_test.cpp`, `tests/w12l_infantryslots_test.cpp`.
- `docs/LIBRARIES.md`.

**What it changes in the game (Delta 6 only):**
- `[General] ProneSpeed.Crawls=` (0.67), `ProneSpeed.NoCrawls=` (1.5) and
  an InfantryType's own `ProneSpeed=` multiply a prone soldier's speed.
  The product is truncated, so a Crawls= soldier of speed 10 crawls at 6;
  gamemd takes a third off and gives 7.
- `[General] DamagedSpeed=` (0.75) and a TechnoType's own `DamagedSpeed=`
  replace gamemd's 0.75 slowdown of Drive and Ship locomotors at yellow
  health or below. Values above 1 count as 1.
- A key given empty counts as not given.

**Judgement call:** truncating the prone product (the page gives only the
multipliers).

**Checked:** `delta6fixes_test`, `w12l_infantryslots_test` and
`w12m_drivetrack_test` pass on native and win32. Nothing was checked in a
game.

**Port:** yes, with Delta 6. New library file plus two engine call sites.

### Delta 6: six small 0.5 keys (2026-12-19)

**Files:**
- `src/library/delta6keys.cpp` (new), `src/library/delta6.h`,
  `src/library/delta6.cpp`, `src/library/library.cpp` (reads and reset).
- `src/techno/technodeath.cpp`, `src/building/buildingdamage.cpp`
  (damage sounds).
- `src/building/buildingclass.cpp` (`GetPowerOutput`, 0x44E7B0).
- `src/anim/animclass.cpp` (`AnimClass::Middle`, 0x424F00).
- `src/object/objectclass.cpp` (`ObjectClass::ReceiveDamage`, 0x5F5390).
- `src/spawn/spawnmanagerclass.cpp` (the constructor, 0x6B6C90).
- `src/voxelanim/voxelanimtypeini.cpp`, `src/voxelanim/voxelanimupdate.cpp`
  (`VoxelAnimClass::Update`, 0x749F30).
- Tests: `buildingwave4b_test`, `w10a_anim_test`, `w10a_trigger_test`,
  `w11u_voxelanim_test`, `w9a_managers_test`.
- `docs/LIBRARIES.md`.

**What it changes in the game (Delta 6 only):**
- `[BuildingType] DisableDamageSound=` (no): the building plays neither
  its own `DamageSound=` nor `[AudioVisual] BuildingDamageSound=`.
- `[BuildingType] PowerPlant.DamageFactor=`: a damaged plant's output is
  its full output less (the part lost to damage x factor), truncated,
  never below 0. 0 keeps the full output. Not given: gamemd's output.
- `[General] AnimCraterDestroyTiberium=` (yes) and artmd.ini
  `[AnimType] Crater.DestroyTiberium=`: no, a `Crater=yes` animation leaves
  the ore in its cell.
- `[Warhead] CanKill=` (yes): no, the warhead's damage leaves at least 1
  health; a target at 1 takes nothing.
- `[VoxelAnim] Trailer.SpawnDelay=` (2): a debris piece's trailer
  animation spawns on the frames that are a multiple of it.
- `[TechnoType] InitialSpawnsNumber=`: a carrier starts with that many
  spawns; the other nodes start empty and are rebuilt after `RegenRate=`,
  as a lost spawn is. Above `SpawnsNumber=`, below 0 or empty: full.

**Judgement calls:** the CanKill cap is applied after the armor and also
for damage that ignores defenses; Trailer.SpawnDelay counts game frames
(frame number modulo the delay, as gamemd's every other frame); the
missing initial spawns all wait one RegenRate, together.

**Checked:** the five tests pass on native and win32. The damage sound is
untested (sound). Nothing was checked in a game.

**Port:** yes, with Delta 6. New library file plus small engine hooks.

## 2026-12-20: NPatch Extended and NPSE 2.0 series, first NPExt keys, LiveRules

**Files:** `src/library/library.h`, `library.cpp` (ids `Beta4`, `Beta5`,
`Beta6`, `LiveRules`, `Performance`; names; families 10 and 11 for the
two YR OS plugins; every switch over the ids), `beta3.cpp`/`.h`
(Beta 3's series is now 3 or 5), `beta2.h` (comment), new `beta4.h`/
`.cpp`, new `liverules.h`/`.cpp`, new `performance.h`/`.cpp` (compiled,
not hooked yet: the next entry hooks it). Hooks: `techno/technoclass.cpp`
(Cloak, Uncloak), `techno/technofire.cpp` (GattlingRateUp),
`building/buildingsmall.cpp` (FireLaser support delay),
`unit/unitclass.cpp` (turret ROT), `techno/technoscore.cpp`
(RegisterDestruction experience), `game/init.cpp` (Read_Rules_INI notes
the file), `game/mainloop.cpp` (LiveRules::Frame at the start),
`command/commandinit.cpp` (Reload rules command). Tests: new
`beta4_test`, `liverules_test`, `performance_test`. Docs:
`docs/LIBRARIES.md` (Beta 4, 5, 6 sections with every NPExt and NPSE 2.0
change, a "YR OS's own plugins" section), `docs/PLUGINS.md`.

**Series:** `Beta4` = NPExt on SE #0022 (has Beta 2's changes, not Beta
3's), `Beta5` = NPExt on AE #0011 (Beta 3's and NPExt's), `Beta6` = NPSE
2.0 (SE's, and only the NPExt changes its manual restates).
`Beta4::In_Series()` is 4 or 5, `Beta4::Line()` 4 to 6, `Beta4::NPSE2()`
6. `Beta3::In_Series()` is no longer `>= 3`.

**What it changes (only when chosen):**
- NPExt 2 `TrainPassengers=`, 5 `[General]
  MindControllerGainExperienceRatio=`, 22 trainable spawner and aircraft
  both earn (and a promoted carrier promotes its aircraft):
  `Beta4::Share_Experience` / `Promote_Spawns` in RegisterDestruction.
- NPExt 6 `IsCyclicGattling=` (as Ares's Gattling.Cycle), 7
  `PrismSupportDelayVeteran=`/`Elite=`, 14 `CloakSound=`/`DecloakSound=`,
  25 `TurretROT=`.
- LiveRules: with `LiveRules` chosen, a skirmish or campaign game reads
  its rules file and artmd.ini again when they change on disk (checked
  once a second, reloaded 0.5 s after they settle) or on the new "Reload
  rules" key. The reload replays the scenario's reads in order (rules
  with [#include]s, LANGRULE.INI, game mode INI, campaign mission INI, the
  map, TMCJ4F.INI) through `RulesClass::Read_File`. Network games refuse.

**Judgement calls:** the mind-control split divides the kill's worth
(each part measured against its earner's price); the carrier promotion
runs whenever the carrier gains experience in RegisterDestruction;
LiveRules notes rules files only when chosen before the rules are read.

**Checked:** the 16 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes. New library files plus small hooks; the ids change
`Library::Id`'s numbering after Beta3 (manifests use names, so INI files
are unaffected).

## 2026-12-20: NPatch Extended batch 2 (warhead keys, AI planning, fixes)

**Files:** `src/library/beta4.h`/`.cpp`, `library.cpp` (warhead keys read
for Beta 4 to 6), `beta2menu.cpp` (Beta 6's menu default). Hooks:
`anim/animupdate.cpp` (animation damage warhead), `techno/technodeath.cpp`
(death weapon suppression, DoesntAffectEnemies=),
`aircraft/aircraftslots.cpp` (Explodes=), `house/housediplomacy.cpp`
(base plan counts), `rules/rulessections.cpp` (PrismSupportModifier),
`techno/technoclick.cpp` (attack voices), `techno/technofire.cpp`
(GetFireError: iron curtain, cannot-affect). Test: `beta4_test`
(TestBatch2). Docs: `docs/LIBRARIES.md`.

**What it changes (Beta 4 to 6 unless said):**
- artmd.ini animation `Warhead=` deals the animation's damage (as Ares).
- Building `AIBasePlanningCount=` (Beta 4, 5; at most BuildLimit=) and
  NPSE 2.0's `AIPlanningCount=` (Beta 6, no cap): the AI plans that many.
- Warhead `SuppressesInfantryDeathWeapon=`; Beta 6 also
  `SuppressesVehiclesDeathWeapon=`.
- Aircraft `Explodes=yes` blows up in the air.
- Warhead `DoesntAffectEnemies=`: no damage to enemies, and units do not
  target them with it.
- Fix 5: a map's [General] without PrismSupportModifier= keeps it.
- Fix 40 (Beta 4, 5): primary attack voices gone (VoiceAttack=), the
  elite secondary falls back to the rookie one.
- Fix 41 (Beta 4, 5): human players cannot target iron-curtained units.
- Fix 92: no attack at what the weapon cannot affect (poison, psychic,
  radiation immunities, RockPatch immunity; Beta 6 adds mind control on
  ImmuneToPsionics; Beta 4, 5: a secondary refused when the primary
  cannot).
- Beta 6: `[UISettings] UseNewMainMenu=` defaults to no.

**Judgement calls:** fix 92 lives in GetFireError, so force-fire is
refused too; the extra planned buildings go after random entries from the
first one on (as gamemd's extra refineries).

**Checked:** 19 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes, library code plus one-line hooks.

## 2026-12-20: NPatch Extended batch 3 (fixes shared with Ares)

**Files:** `src/library/beta4.h`/`.cpp` (`Beta4::Fix(n)`: whether the
chosen series has NPExt fix n; Beta 6 has only the ones NPSE 2.0's manual
restates), `gamma1.cpp`, `gamma1type2.cpp`, `gamma1type2d.cpp` (Ares's
same fixes also on for Beta 4 to 6), hooks `building/buildingattack.cpp`
(prism support), `techno/technoautotarget.cpp`, `techno/technothreat.cpp`
(1%/2% thresholds), `types/technotypeclass.cpp` (cameo). Test:
`beta4_test` (TestBatch3). Docs: `docs/LIBRARIES.md`.

**What it changes:** with Beta 4 or 5 (Beta 6: only 18, 51, 93), NPExt's
fixes 7 (temporal experience), 9 (AI super weapons skip cloaked units),
10 (no guard order on enemies), 16 (factory exits by Factory= and
Naval=), 18 (a prism tower being built or sold does not support), 19's
first part (no MoveSound while a Magnetron lifts), 26 (a parasite falls
from a destroyed helicopter), 51 (no water sounds riding OpenTopped), 67
(Verses 1%/2% compared exactly), 82 and 83 (veteran cameos, naval ones
not switched by a spied factory), 86 (Secret Lab boons), 93's first part
(paradropped vehicles centred). Each uses Ares's code where Ares made the
same fix.

**Judgement calls:** Ares's implementation stands for NPExt's wherever
the two describe the same fix. Fix 27 left open (no failing case).

**Checked:** 15 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes; small conditions in existing library functions.

## 2026-12-20: NPatch Extended batch 4 (screen shake)

**Files:** `src/library/beta4.h`/`.cpp`. Hooks:
`bullet/bulletdetonate.cpp` (IsLocalShake=), `super/supereffects.cpp`
(Lightning Storm, Psychic Dominator), `anim/animupdate.cpp` (animation
damage), `techno/technoweapon.cpp` (after the shot),
`building/buildingdestroy.cpp`, `unit/unitupdate.cpp` (UnitClass::
Explode), `scenario/scenariosave.cpp` (Clear_Scenario). Test:
`beta4_test` (TestBatch4).

**What it changes:** the screen shakes (MapClass ScreenShakeX/Y, as a
detonation's):
- Beta 4, 5 (NPExt): a building destroyed in view with Strength= above
  [AudioVisual] ShakeScreen= shakes down by 3 log2(Strength) - 2
  log2(ShakeScreen) pixels; warhead WeaponShakeXlo=..YHi= when its weapon
  fires in view; fix 79 clears the shake between games.
- Beta 4 to 6: warhead IsLocalShake= (only in view); the Lightning Storm,
  Psychic Dominator and animation-damage warheads' ShakeX/Y keys.
- Beta 6 (NPSE 2.0): a building or vehicle with Strength= at least
  ShakeScreen= shakes by [General] ShakeXlo= to ShakeYhi=; warhead
  FireShakeXlo= to FireShakeYhi= (FireLocalShake=) when fired.

**Judgement calls:** the NPExt building shake is vertical (the manual
gives only its size); random values from gamemd's global (unsynced)
generator, as the detonation shake.

**Checked:** 12 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 5 (the EMP rewrite)

**Files:** new `src/library/beta4emp.cpp`; `beta4.h`, `beta4.cpp` (key
reading, reset); `alpha4warheads.cpp` (RockPatch's EMEffect pulse gives
way to Beta 4 to 6). Hooks: `map/mapclass.cpp` (DamageArea's start),
`techno/technoupdate.cpp` (EMP countdown end), `unit/unitdrawvxl.cpp`
(dark). Test: `beta4_test` (TestBatch5, TestBatch5Buildings).

**What it changes (Beta 4 to 6):** an EMEffect=yes warhead's blast, from
a projectile, an animation or a particle, deals no damage. Each techno in
reach is EMPed for the damage scaled as damage (PercentAtMax= by
distance, Verses=, MaxDamage=; the longer lock kept): infantry with
Organic=no, Cyborg=yes, JumpJet=yes or BalloonHover=yes; vehicles and
aircraft without Organic=yes; Powered=yes buildings; not EMPHardened=yes
(Beta 6: ImmuneToEMP=, EMP_PROOF abilities). Aircraft, jumpjets and
balloons in the air crash; hover units on water sink; others stop.
ActivateSound=/DeactivateSound= (type, else [AudioVisual]) when EMPed /
when it ends. EMPed vehicles drawn dark. Beta 6: EMPulsePower= blacks out
a hit power plant's owner for EMPulsePowerTime= frames.

**Judgement calls:** 3D distance to the techno's centre; the longer lock
kept; only vehicles drawn dark (gamemd dims only voxel units);
EMPulsePower= read on the warhead.

**Checked:** 11 touched tests pass on native and win32. Hover sinking and
the crashes are not covered by a test (they need a map). Nothing was
checked in a game.

**Port:** yes; DamageArea gets one early return.

## 2026-12-20: NPatch Extended batch 6 (projectile and blast keys)

**Files:** new `src/library/beta4blast.cpp`; `beta4.h`, `beta4.cpp`,
`library.cpp` (Read_Bullet_Type dispatch for family 1). Hooks:
`techno/technoweapon.cpp` (Fire's flak draw), `bullet/bulletmove.cpp`
(MoveTo's Inviso flak draw), `map/mapclass.cpp` (DamageArea: the
aircraft check and both flyer distances), `bullet/bulletdetonate.cpp`
(ripple beside Ares's), `object/objectclass.cpp` (SpawnParachuted),
`building/buildingdamage.cpp` (after TechnoClass::ReceiveDamage). Test:
`beta4_test` (TestBatch6).

**What it changes:** ScatterRadius= (Beta 4 to 6): a flak projectile's
own scatter. NPExt (Beta 4, 5): every blast may hit aircraft, the height
tripled in the distance, IsFlatExplosion=yes never; vehicles paradrop
under BombParachute=; BunkerPenetrationLevel= over BunkerProtectionLevel=
kills the last occupant (negative: all). UseRippleEffect= (Beta 4 to 6):
an ion ripple at a projectile's detonation. NPSE 2.0 (Beta 6):
AirDamageSettings=, AirDamageThreshold=, AirExplosion=.

**Judgement calls:** the tripled height only for aircraft; penetration
only after a hit that did something; the occupant killed is credited to
the attacker (as Ares's UC.PassThrough=).

**Checked:** 14 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 7 (Cluster=)

**Files:** `src/library/beta4blast.cpp` (Bursts, Detonations,
Cluster_Burst), `beta4.h`. Hooks: `bullet/bulletdetonate.cpp` (after
Phobos's and Ares's bursts, before gamemd's nine), `bullet/bulletexplode.cpp`
(ShouldExplode's Cluster= loop). Test: `beta4_test` (TestBatch7).

**What it changes:** Cluster= (default 1) is how many AirburstWeapon=
bomblets fall over the 3x3 cells; 9 is gamemd's airburst. NPExt (Beta 4,
5): any projectile with an AirburstWeapon= bursts where it detonates and
goes off once (Airburst= only steers). NPSE 2.0 (Beta 6): Airburst=yes
projectiles only. A mod's old airburst projectiles need Cluster=9 under
these series (the manual says so).

**Judgement calls:** fewer than nine take the end of gamemd's order (the
cell itself first); more go round.

**Checked:** 8 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 8 (vehicle-to-vehicle deploy)

**Files:** new `src/library/beta4deploy.cpp`; `beta4.h`, `beta4.cpp`.
Hooks: `unit/unitdeploy.cpp` (both Deployed spots, the turn before a
deploy, the DeploySound= test), `locomotion/jumpjetlocomotionclass.cpp`
(Process_Descending's DeployDir turn), `unit/unitdraw.cpp` (beside
Ares's WaterImage=). Test: `beta4_test` (TestBatch8).

**What it changes (Beta 4, 5):** IsSimpleDeployer=yes plus
TrueConversion=yes: deployed, the vehicle becomes its UnloadingClass=
(Gamma11::Change_Type, Ares's conversion; it is shared) and is undeployed;
the old type's DeploySound= plays once at the end. DeployFacing= /
DeployingFacing=: 0 to 7 turn first (jumpjets land turned to it), -2 a
jumpjet lands as it is. AlternateOnWaterArt=yes: on water drawn as the
UnloadingClass=.

**Judgement calls:** both facing spellings read, DeployFacing= wins; no
UnloadingClass= leaves it deployed instead of NPExt's internal error.

**Checked:** 12 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batches 9 and 10 (AI, bursts, selection)

**Files:** new `src/library/beta4ai.cpp`, `beta4burst.cpp`,
`beta4select.cpp`; `beta4.h`, `beta4.cpp`. Hooks:
`building/buildingupdate.cpp` (the AI factory's parallel check),
`house/houseunitchoice.cpp` (the AI's unit pick), `house/housesupertargets.cpp`
(the ion cannon target value; IsPlug/IsTemple/HoverPad gated),
`techno/technoweapon.cpp` (GetROF), `techno/technoclass.cpp` (GetFLH,
CanBeSelectedNow). Test: `beta4_test` (TestBatch9, TestBatch10).

**What it changes:** Beta 4 and 5: DisableAIParallelProduction=,
EnableAIBuildLimitation= (units only), AISWTargetingSpecialValue= with
AIIonCannonSpecialOne/Two/ThreeValue=, UseROFAsBurstDelays=,
UseAlternateFLH=, fix 46 (dying infantry, anything crashing: not
selectable). Beta 4 to 6: fixes 15 (spawned aircraft) and 24 (a vehicle
still in its factory) not selectable.

**Judgement calls:** the special values default to 0; the AI building
side of EnableAIBuildLimitation= left to the planning counts (no refund
loop); "still in its factory" = on the factory's cell in its radio
contact.

**Checked:** 17 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 11 (mind control and slaves)

**Files:** new `src/library/beta4mind.cpp`; `beta4.h`, `beta4.cpp`.
Hooks: `unit/unitslots13.cpp` (ReceiveCommand's can-enter),
`capture/capturemanagerclass.cpp` (NeedsToDrawLinks),
`capture/capturemanagerunits.cpp` (DrawLinks, FreeUnit's sound),
`infantry/infantryposition.cpp` (the engineer's capture, beside
Phobos's), `techno/technodeath.cpp` (the slave master's death),
`techno/technoupdate.cpp` (the ring, after RadarTrackingUpdate). Test:
`beta4_test` (TestBatch11).

**What it changes:** fixes 61, 62/63, 64, 68, 70 (Beta 4, 5) and 94
(Beta 4 to 6), as the LIBRARIES rows say.

**Judgement calls:** fix 62 draws from the outermost carrier's
location; fix 64 hides the ring while cloaking too.

**Checked:** 12 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 12 (firing fixes)

**Files:** new `src/library/beta4fire.cpp`; `beta4.h`, `beta4.cpp`.
Hooks: `unit/unitslots13.cpp` (Receive_Notice 0x117C crash landing),
`techno/technoweapon.cpp` (Fire's Suicide self-damage, GetROF's wave and
particle return), `techno/technodeath.cpp` (the Explodes test),
`spawn/spawnmanagerclass.cpp` (after a spawn's Unlimbo). Test:
`beta4_test` (TestBatch12).

**What it changes:** fixes 13, 44, 59, 91 (Beta 4, 5), as the
LIBRARIES rows say.

**Judgement calls:** fix 13 for vehicles only; fix 59 without the
"ROF longer than the system's lifetime" condition; fix 91 copies the
carrier's rank at launch.

**Checked:** 10 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 13 (small base fixes)

**Files:** new `src/library/beta4small.cpp`; `beta4.h`. Hooks:
`building/buildingrally.cpp` (SetRallypoint's speed and zone),
`building/buildingdamage.cpp` (exactly half; the PostMortem case),
`house/houseclass.cpp` (GetFactoryPlantCostMultiplier),
`house/housediplomacy.cpp` and `house/houseproduction.cpp` (the
superweapon-allowed tests). Test: `beta4_test` (TestBatch13).

**What it changes:** fixes 17, 65, 71, 76, 81 (Beta 4, 5), as the
LIBRARIES rows say.

**Judgement calls:** fix 65 reports NowYellow (so the smoke thickens
too); fix 81 announces when the delayed kill is set.

**Checked:** 10 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 14 (defeat fixes)

**Files:** new `src/library/beta4defeat.cpp`; `beta4.h`. Hooks:
`house/housediplomacy.cpp` (DestroyAll, after Ares's
Return_Building), `house/houseupdate.cpp` (the defeat test),
`house/houseenemy.cpp` (PlanBaseOnDeploy), `parasite/parasiteclass.cpp`
(UpdateSquid's letting go). Test: `beta4_test` (TestBatch14).

**What it changes:** fixes 56, 57, 58, 60 (Beta 4, 5), as the
LIBRARIES rows say.

**Judgement calls:** fix 56's "neutral" is the first Civilian-side
house; fix 60 skips the base plan of a MultiplayPassive house (the
crash itself was not reproduced).

**Checked:** 9 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 15 (fixes NPSE 2.0 restates)

**Files:** new `src/library/beta4shared.cpp`; `beta4.h`. Hooks:
`building/buildingclass.cpp` (CanBeOccupiedBy's red-health test),
`types/objecttypeclass.cpp` (FindFactory), `building/buildingoccupants.cpp`
(EjectOccupants), `building/buildingselling.cpp` (Mission_Selling's
start), `display/mousecursor.cpp` (SetSellMode, SetRepairMode),
`game/uicommands.cpp` (Modes_Off, the group keys). Test: `beta4_test`
(TestBatch15).

**What it changes:** fixes 34, 49, 52, 73, 89 (Beta 4 to 6), as the
LIBRARIES rows say.

**Judgement calls:** fix 49 keeps a deploying primary as the last
choice; fix 89's group keys are the three Modes_Off callers.

**Checked:** 14 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 16 (more fixes NPSE 2.0 restates)

**Files:** `src/library/beta4shared.cpp`, `beta4.h`. Hooks:
`building/buildingkickout.cpp` (each Cloning Vat's clone),
`anim/animupdate.cpp` (MakeInfantry, beside Ares's),
`super/superclass.cpp` (SetOnHold), `bullet/bulletshrapnel.cpp` (the
target pick). Test: `beta4_test` (TestBatch16).

**What it changes:** fixes 3, 4, 11, 48 (Beta 4 to 6), as the LIBRARIES
rows say.

**Judgement calls:** fix 3 plays the vat's one sound (no list); fix 11
is the player's own aim only.

**Checked:** 12 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 17 (fire and score fixes)

**Files:** new `src/library/beta4score.cpp`; `beta4.h`. Hooks:
`techno/technodeath.cpp` (the retaliation's Override_Mission),
`techno/technoscore.cpp` (RegisterDestruction's cost ratios and the
garrison's firing occupant), `super/supereffects.cpp` (the dominator's
DamageArea house). Test: `beta4_test` (TestBatch17).

**What it changes:** fix 42 (Beta 4 to 6), fixes 55, 66, 80 (Beta 4,
5), as the LIBRARIES rows say.

**Judgement calls:** fix 42 keeps any living target in reach (computer
players only); fix 66 credits the occupant before the firing index.

**Checked:** 11 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 18 (ground fixes)

**Files:** new `src/library/beta4ground.cpp`; `beta4.h`. Hooks:
`techno/technofire.cpp` (GetFireError's ground check, beside Phobos's
Ground_Illegal), `infantry/infantryclass.cpp` (PlayAnim's Down refusal).
Test: `beta4_test` (TestBatch18).

**What it changes:** fixes 69, 72, 77 (Beta 4 and 5), as the LIBRARIES
rows say.

**Judgement calls:** fix 69 counts beaches as water (as GetFireError
does) and spares a bridge.

**Checked:** 9 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 19 (repair and building fixes)

**Files:** new `src/library/beta4repair.cpp`; `beta4.h`. Hooks:
`building/buildingreceive.cpp` (QueryCanEnter's UnitRepair case),
`techno/technoupdate.cpp` (the house self-heal),
`building/buildingsmall.cpp` (GetRadialIndicatorRange, after Ares's),
`building/buildinganims.cpp` (PlayAnim, beside Ares's
Engineer_Anim_Down). Test: `beta4_test` (TestBatch19).

**What it changes:** fixes 31, 32, 53, 95 (Beta 4 and 5), as the
LIBRARIES rows say.

**Judgement calls:** fix 31 is the Naval repair building only; fixes 53
and 95 take Ares's rules (the same mechanism).

**Checked:** 13 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 20 (sensor, erase and pip fixes)

**Files:** `src/library/beta4repair.cpp`, `beta4.h`; `gamma5.h` and
`gamma5sensors.cpp` (new `Sensors_Tracked()`: Ares's sensor tracking for
the series or Beta 4's fix 12). Hooks: `building/buildingclass.cpp`
(SensorArrayActivate/Deactivate ask Sensors_Tracked),
`building/buildinganims.cpp` (PowerDownAnims' SuperLowPower),
`ini/cciniclass.cpp` (ReadPip). Test: `beta4_test` (TestBatch20).

**What it changes:** fix 12 (Beta 4, 5), fix 39 (Beta 4 to 6), fix 88
(Beta 4, 5), as the LIBRARIES rows say.

**Judgement calls:** fix 12 reuses Ares's on/off tracking (range
SensorsSight both ways); fix 39's "power-off animation" is the
SuperLowPower one PowerDownAnims puts up.

**Checked:** 14 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPSE 2.0 batch 21 (CloakStop=, FireWhileMoving=, SuppressionThreshold=, AIBuildWalls=)

**Files:** new `src/library/beta4npse.cpp`; `beta4ai.cpp` ([General]
AIBuildWalls= for series 6, No_Walls), `beta4.h`. Hooks:
`techno/technostate.cpp` (ShouldNotBeCloaked's own-flag test),
`aircraft/aircraftslots.cpp` (GetFireError),
`parasite/parasiteclass.cpp` (PointerExpired's suppressed kill),
`house/housebaseplan.cpp` (the -3 wall node). Test: `beta4_test`
(TestBatch21).

**What it changes:** Beta 6 only, as the LIBRARIES rows say.

**Judgement calls:** FireWhileMoving= is extended to aircraft only;
AIBuildWalls=yes keeps gamemd's base walls (per-building walls not built).

**Checked:** 14 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPSE 2.0 batch 22 (TreeTargeting=, FlyingDeath=, IsCrewed=, CrewEscape=)

**Files:** `src/library/beta4npse.cpp` (readers, Reset_Npse), `beta4.cpp`
(the readers and the reset chained), `beta4.h`, `beta2crew.cpp` (the
aircraft crew's chance). Hooks: `techno/technoclass.cpp` (the
terrain-target test), `infantry/infantrydamage.cpp` (InfDeath),
`unit/unitdamage.cpp` (the crew's chance). Test: `beta4_test`
(TestBatch22).

**What it changes:** Beta 6 only, as the LIBRARIES rows say.

**Judgement calls:** TreeTargeting= left out falls back to the rules';
a TerrainFire= weapon still targets trees.

**Checked:** 12 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPSE 2.0 batch 23 (OccupyBuildingRange=, OccupyWeaponRange=, DestroyableBridges=)

**Files:** `src/library/beta4npse.cpp` (Read_Npse_General, the new
Read_Weapon_Type), `beta4.cpp` (chained into Read_General), `beta4.h`,
`library.cpp` (Read_Weapon_Type dispatches to Beta 4's line). Hooks:
`techno/technoclass.cpp` (InRange's garrison reach),
`techno/technothreat.cpp` (GreatestThreat's rings),
`map/mapclass.cpp` (DamageArea's bridge test). Test: `beta4_test`
(TestBatch23).

**What it changes:** Beta 6 only, as the LIBRARIES rows say.

**Judgement calls:** OccupyBuildingRange= left out keeps the rules'
OccupyWeaponRange; the lobby's "no destroyable bridges" still wins.

**Checked:** 13 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPSE 2.0 batch 24 (CloningFacility=, Cloneable=; fix 13 for Beta 6)

**Files:** `src/library/gamma2factories.cpp` (new `Cloning_On()`: Ares's
cloning for the Gamma series or Beta 6, which reads only CloningFacility=
and Cloneable= and clones no ships; each clone plays the vat's
CreateUnitSound= through Beta 4's fix 3), `beta4.cpp` (Beta 6 reads the
keys through Gamma 2's reader), `beta4fire.cpp` (fix 13 for Beta 6).
Test: `beta4_test` (TestBatch24).

**What it changes:** Beta 6, as the LIBRARIES rows say. Gamma series
cloning is unchanged apart from the vat sound when Beta 4's line is
chosen too.

**Judgement calls:** "not shipyards" read as no ships and no naval
facilities.

**Checked:** 5 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPSE 2.0 batch 25 (AirShrapnelWeapon=, ShrapnelWeapons=, ActiveAttack=)

**Files:** `src/library/beta4npse.cpp` (Read_Npse_Projectile,
Shrapnel_Allowed, Active_Attack), `beta4blast.cpp` (the projectile
reader chained), `beta4.h`. Hooks: `bullet/bulletshrapnel.cpp` (the
hold beside Phobos's Shrapnel_Held), `techno/technoautotarget.cpp` (the
player's unarmed-building rule). Test: `beta4_test` (TestBatch25).
The "Fixes as NPExt's" Beta 6 row is marked built in part (no code).

**What it changes:** Beta 6 only, as the LIBRARIES rows say.

**Judgement calls:** "an air target" is anything IsInAir or on a bridge.

**Checked:** 8 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPSE 2.0 batch 26 (the EMP fixes)

**Files:** `src/library/beta4emp.cpp` (Emp_Unpicked, Super_Powered,
Emp_Low_Power; Radar=yes and power-drawing superweapon buildings as EMP
targets), `beta4.h`. Hooks: `display/displayaction.cpp`
(SelectBandObject), `game/typeselecting.cpp` (each CanBeSelectedNow
test of type select), `house/houseclass.cpp` (the superweapon power
test), `building/buildinganims.cpp` (UpdatePowerState's low-power
animation). Test: `beta4_test` (TestBatch26).

**What it changes:** Beta 6 only, as the LIBRARIES row says.

**Judgement calls:** a click still selects an EMPed object (the row
names band and type selection only); "frozen" PoweredSpecial animations
are removed as in a blackout.

**Checked:** 9 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPSE 2.0 batch 27 (CanBeDetected=)

**Files:** `src/library/beta4npse.cpp` (CanBeDetected= read with the
other NPSE techno keys; Undetectable), `beta4.h`. Hooks:
`techno/technoradar.cpp` and `building/buildingslots14.cpp` (both
IsRadarVisible), `techno/technovisual.cpp` (IsPsychicSensed). Test:
`beta4_test` (TestBatch27).

**What it changes:** Beta 6 only. AimLaser= is marked not built (the
line would have to be drawn after the shroud).

**Judgement calls:** "never on the radar" includes the owner (the
NPSE 2.0 notes say "for anyone").

**Checked:** 4 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPSE 2.0 batch 28 (PrismType= per building)

**Files:** `src/library/beta4npse.cpp` (Read_Npse_Prism, Is_Prism,
Prism_Supports, Prism_Max, Prism_Modifier, Prism_Duration,
Prism_Delays), `beta4.cpp` (Prism_Support_Delay asks Prism_Delays),
`beta4.h`. Hooks: `building/buildingattack.cpp` (Mission_Attack's prism
branch: the tower test, its max, the supporter test),
`building/buildingprism.cpp` (the damage modifier),
`building/buildingsmall.cpp` (FireLaser's support beam duration),
`techno/technoweapon.cpp` (the prism laser's thickness). Test:
`beta4_test` (TestBatch28).

**What it changes:** Beta 6 only, as the LIBRARIES row says.

**Judgement calls:** PrismGroup= 0 supports and is supported by every
group; a PrismType=yes tower and the rules' PrismType support each other
(group 0). The firing tower's Max/Modifier, the supporter's
Delay/Duration/ranks.

**Correction to batch 26:** NPSE 2.0's "frozen buildings no longer show
the low-power animation" means chrono-frozen ones; that is fix 39
(Erased_Quiet), Beta 4 to 6 already. The EMP row now says so.

**Checked:** 6 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPSE 2.0 batch 29 (neutral garrisons, guard range, falling deployers, lifted vehicles)

**Files:** `src/library/beta4npse.cpp` (Neutral_Locked, Open_Guard_Range,
Falling_No_Deploy, Chrono_Lifted), `beta4.h`. Hooks:
`building/buildingclass.cpp` (CanBeOccupiedBy), `infantry/infantrymouse.cpp`
(the engineer's repair action), `infantry/infantryposition.cpp` (the
engineer's entry), `techno/technoslots13.cpp` (GetGuardRange),
`techno/technodeploy.cpp` (CanDeploySlashUnload),
`super/superclass.cpp` (the Chronosphere's per-object warp). Test:
`beta4_test` (TestBatch29).

**What it changes:** Beta 6 only, as the LIBRARIES rows say. The last
Beta 6 rows are marked: the Chrono Legionnaire and Slave Miner rows not
built, the Chronosphere and Battle Bunker rows in part.

**Judgement calls:** "auto-acquire range" is the guard (scan) range, not
the firing range; any vehicle refuses deploy and unload orders while
falling, not only deployers; "lifted" is a magnetron's hold
(IsAttackedByLocomotor), not its drop.

**Checked:** 9 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 30 (fixes 8, 14, 21, 45)

**Files:** `src/library/beta4repair.cpp` (Shipyard_Exposes,
Transport_Held), `beta4.h`, `gamma1type2.cpp` (Beam_Weapon and
Wave_Weapon answer for Beta 4's fix 14 too). Hooks: `unit/unitdamage.cpp`
(the factory shelter), `unit/unitslots13.cpp` (QueryCanEnter),
`game/typeselecting.cpp` (no deploy types). Test: `beta4_test`
(TestBatch30).

**What it changes:** Beta 4 and 5, as the LIBRARIES rows say. Beta 5's
"every Beta 4 change on AE" row is marked built (the series tests).

**Judgement calls:** fix 8 exposes ships on any naval factory, always
(Ares's only while repairing); fix 45 drops every deploy type from type
select, not only MCVs and yards.

**Checked:** 10 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 31 (fixes 25, 36, 37)

**Files:** `src/library/beta4repair.cpp` (Repairs_On_Pads,
Organic_Unrepaired, Radar_Drops), `beta4.h`. Hooks:
`unit/unitmouse.cpp` (the healer cursor), `techno/technoautotarget.cpp`
(the allied healing rules), `techno/technoupdate.cpp` (the healer's
aircraft drop), `radar/radarclass.cpp` (RTacticalClass::Action). Test:
`beta4_test` (TestBatch31).

**What it changes:** Beta 4 and 5, as the LIBRARIES rows say.

**Judgement calls:** fixes 36 and 37 apply to every vehicle that heals
(the Repair IFV is the stock one); fix 25 drops only the C4 action
(engineers still capture from the radar, as gamemd).

**Checked:** 7 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 32 (fixes 30, 96)

**Files:** `src/library/beta4fire.cpp` (Crashing_Target,
Friendly_Target_Dropped), `beta4.h`. Hooks: `techno/technofire.cpp`
(GetFireError), `techno/technoautotarget.cpp` (the auto target),
`techno/technoupdate.cpp` (the friendly building dropped). Test:
`beta4_test` (TestBatch32).

**What it changes:** Beta 4 and 5, as the LIBRARIES rows say.

**Judgement calls:** fix 30 covers any C4= soldier and any object with
an AirstrikeTeam= (Tanya and Boris are the stock ones); fix 96 covers any
crashing soldier, not the damage of its fall.

**Checked:** 5 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 33 (fixes 29, 74)

**Files:** `src/library/beta4small.cpp` (Ground_Crash_Escape,
Stop_Drops), `beta4.h`. Hooks: `unit/unitdamage.cpp` (the passengers of
a destroyed vehicle), `event/eventexecute.cpp` (the Idle event). Test:
`beta4_test` (TestBatch33).

**What it changes:** Beta 4 and 5, as the LIBRARIES rows say.

**Judgement calls:** "on the ground" is a height of 0 or less; the stop
command releases the hold with ReleaseLocomotor(true), so a unit held in
the air falls as when the Magnetron dies.

**Checked:** 4 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 34 (the withdrawn keys)

**Files:** `src/library/beta4small.cpp` (Withdrawn), `beta4.h`. Hooks:
`rules/rulessections.cpp` (IceCrackingWeight=, IceBreakingWeight=,
AIIonCannonPlugValue=, AIIonCannonHelipadValue=,
AIIonCannonTempleValue=), `rules/rulesreaders.cpp` (LeaveGrinderSound=),
`types/technotypeload.cpp` (VoicePrimaryWeaponAttack=,
VoicePrimaryEliteWeaponAttack=, ImmuneToVeins=, TiberiumHeal=,
DoubleOwned=, NoAutoFire=, LightningRod=, EnterBioReactorSound=,
LeaveBioReactorSound=), `types/weapontypeclass.cpp`
(DistributedWeaponFire=), `bullettype/bullettypeclass.cpp` (Arm=),
`types/warheadtypeclass.cpp` (Veinhole=). Test: `beta4_test`
(TestBatch34).

**What it changes:** under Beta 4 and 5 these keys are not read and keep
their defaults, as NPatch Extended reuses their slots. Beta 6 (NPSE 2.0)
reads them all.

**Judgement calls:** the [General] TiberiumHeal= (a number) is still
read; only the techno type's TiberiumHeal= flag is withdrawn. Sparky=
stays read (#171 restored it).

**Checked:** 11 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 35 (fix 97, build notes #170 to #172)

**Files:** `src/library/beta4small.cpp` (Back_Buffer_Default,
Emp_Keeps_Off), `beta4.h`. Hooks: `game/winmain.cpp` (the [Video]
VideoBackBuffer= default), `techno/technoupdate.cpp` (an EMP running out
on a foot). Test: `beta4_test` (TestBatch35).

**What it changes:** Beta 4 and 5, as the LIBRARIES rows say. #170 and
#171 needed no new code: fix 14 (batch 30), the withdrawn keys (batch 34,
Sparky= kept) and fix 46 already cover them.

**Judgement calls:** #172 keeps every deactivated foot off when its EMP
runs out, not only the Robot Tank (the stock one that deactivates).

**Checked:** 5 touched tests pass natively, 4 on win32 (the WinMain test
is POSIX only). Nothing was checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended batch 36 (fix 78)

**Files:** `src/library/beta4select.cpp` (Type_Selects_Building),
`beta4.h`. Hook: `game/typeselecting.cpp` (IsOfNamedTypes). Test:
`beta4_test` (TestBatch36).

**What it changes:** under Beta 4 and 5, type select (T) takes the
player's buildings of a selected building's type. War factories
(Factory=UnitType, not Naval) of every side go together, shipyards
together, and barracks with Cloning=yes buildings.

**Judgement calls:** the building's own selectability is
TechnoClass::CanBeSelectedNow (gamemd's BuildingClass version refuses
every building that is not a deployed vehicle). Shipyards form their own
group.

**Checked:** 2 touched tests pass on native and win32. Nothing was
checked in a game.

**Port:** yes.

## 2026-12-20: NPatch Extended, the rows left (not built)

**Files:** `docs/LIBRARIES.md` only. No code.

**What it changes:** the 20 Beta 4 rows still planned are marked "not
built" with the reason each could not be built from NPatch Extended's
notes and a reading of gamemd: fixes 1, 2, 6, 20, 22, 23, 28, 33, 35, 38,
43, 47, 50, 54, 84, 85, 87, 90, 98, 99. Most need a failing case seen in a
game; fix 33's notes contradict its row; fixes 2 and 22 belong to NPatch
features no library builds. Beta 4, 5 and 6 have no planned rows left.

**Port:** nothing to port.

## 2026-12-20: release docs (game files, what is tested, plugins)

**Files:** `README.md`, `docs/STATUS.md` (new), `docs/PLUGINS.md`,
`tools/setup/README-PLAY.txt`. No code.

**What it changes:** the README lists every file YR OS reads from the
player's game folder (required, setup only, optional) with what each is
for; README and STATUS.md say what works, what has been tested and how,
and what has not (never run on real Windows, one player, no online play,
no extension DLLs, plugins not compared with the real extensions). The
plugin tables now include Beta 4 to 6 (NPatch Extended, NPSE 2.0) and
LiveRules. STATUS.md's test results are filled in after the release gate.

**Port:** the game-file list applies to Udo's Revenge as well, if it
reads the same archives.

## 2026-12-20: release notes per version

**Files:** `docs/RELEASE_NOTES.md` (new: one section per release),
`tools/release.sh` (the release text now names the required game files,
says what has been tested, explains the plugins and adds the version's
section of RELEASE_NOTES.md), `docs/LIBRARIES.md` (the withdrawn-keys row
says 18 keys, the count the code skips). No code.

**Port:** if Udo's Revenge publishes releases, the same per-version notes
file works there.

## 2026-12-20: release 2026.12.20 test results

**Files:** `docs/STATUS.md` (the release gate's results; a `Performance`
row), `README.md` (a `Performance` row), `docs/RELEASE_NOTES.md` (a line
on `Performance`). No code.

**Results:** on 61a50a04, the Windows build (plugins built in, no fixes)
passed all 2,160 test programs under Wine; the Linux build with fixes
passed 2,163 of 2,164. `w23u_exitwait_test` failed: it reads the real
clock and fails now and then on a busy machine (three runs on 12-18 too;
7 of 8 passes on its own).
`tools/lockstep.sh 300 4242`: the release exe and the original match on
every sampled game value over 15,699 common frames; only the global
random generator parts (frame 599, as before; put down to wall-clock
sound timing, not proven).

**Performance:** the plugin from Udo's Revenge's speed code (21 speeds,
paced drawing, SIMD fills) is compiled and selectable since bd2716b5 but
not hooked into the engine yet; the docs now say so. The hooks come next.

**Port:** nothing to port.

## 2026-12-20: LiveRules live file, health share, change list

**Files:** `src/library/liverules.h`/`.cpp`, `tests/liverules_test.cpp`,
`tests/w23u_exitwait_test.cpp`, `docs/PLUGINS.md` (the LiveRules
section), `docs/LIBRARIES.md` (three LiveRules rows),
`docs/RELEASE_NOTES.md` (an "Unreleased" section). Engine code untouched.

**What it changes (only with `LiveRules` chosen):**
- `openyr-live.ini` in the game folder: watched with the rules and art
  files; read last on every reload (`RulesClass::Read_File`), over the
  rules file and the map; read at a game's first frame when it exists (a
  new game: the frame went back or jumped ahead more than 30, as a loaded
  save's does).
- Health: before a reload each techno type on the map has its
  `Strength=` noted; after it, every object of a type whose strength
  changed has Health and EstimatedHealth scaled by new / old (at least 1
  while alive, no more than the new strength). `[LiveRules]
  KeepHealthShare=no` in the live file keeps the points (capped).
- The message names what changed: every key of the rules, art and live
  files compared before and after ("LiveRules: rules reloaded, 1 change:
  [MTNK] Speed=10", at most three shown, 150 characters; "nothing
  changed."); the debug log lists up to 200. A key gone from every file is
  named "removed (value kept)": nothing reads it again, so the game keeps
  the value. `[LiveRules]` itself is not listed. `Last_Report()` answers
  the last message.

**Judgement calls:** the health share is on by default; a key removed
keeps its value (no default is restored); the map's own keys are not in
the change list (only the three files).

**Test fix:** `w23u_exitwait_test` failed now and then on a busy machine
(also 12-18 and in the 12-20 release gate): its modem case expects the
packet handed over to stay in the link's queue, which holds only while
the tick stopwatch is under 3 ticks (about 48 ms after the program
starts). The test now holds the clock still with the stopwatch at 0.

**Checked:** both tests pass on native and win32; the exit-wait test
passed 15 runs in a row natively. Nothing was checked in a game.

**Port:** yes, if Udo's Revenge keeps LiveRules: the library file and its
test.

## 2026-12-20: Performance plugin connected

**Files:** `src/game/gameoptionsclass.cpp` (Load_Settings and
Save_Settings_To: `[Performance]`; GetAnimSpeed: the column through
`Performance::Anim_Column`), `src/game/mainloop.cpp` (MainLoop:
`Performance::Start_Frame`, the frame timer at 0 in a local game, the
draw and interface gates; Frame_Wait: the plugin's slot after
Wait_Blit), `src/graphics/surface.cpp` (XSurface::FillRectEx:
`Performance::Fill16`), `src/ui/gamecontrolsdialog.cpp` (the speed
slider 0 to 20, its labels, shown in a campaign too; Apply through
`Performance::Select`), `src/ui/skirmishdialog.cpp` (the slider 1 to 21).
Tests: `tests/performance_test.cpp` (the options load and save,
GetAnimSpeed, FillRectEx's pixels). Docs: PLUGINS.md ("Performance"
and its table row), LIBRARIES.md (a section), STATUS.md, README.md,
RELEASE_NOTES.md, tools/setup/README-PLAY.txt.

**What it changes (only with `Performance` chosen, skirmish and
campaign):** this is Udo's Revenge's own speed code (desktop build 33,
`src/udo/performance.*` and its calls in the main loop, the options, the
sliders and the surfaces), moved behind the plugin check: `Udo::Enabled`
became `Library::Performance::Chosen()`, `Udo::Local(mode)` became
`Performance::Local()`, `[Udo]` in RA2MD.INI became `[Performance]`.
Not ported: Udo's diagnostics (phases, timing windows, the speed sweep,
the cursor batch, the list validation).

**Judgement calls:** a recording draws every tick (as Udo's); the
skirmish slider follows the plugin whenever it is chosen (Udo's
`Enabled`), the in-game slider only in a local game.

**Checked:** performance_test and 24 tests near the hooks (options,
controls, skirmish, surfaces, main loop, animations) pass on native and
win32. The main loop and the sliders are checked by reading, not run. Nothing
was checked in a game.

**Port:** Udo's Revenge has the original of this code; nothing to port
back, except that its `[Udo]` settings keys differ from YR OS's
`[Performance]`.

## 2026-12-20: Performance run in a game

**Files:** docs only (PLUGINS.md, LIBRARIES.md, STATUS.md,
RELEASE_NOTES.md).

**Checked:** `tools/lockstep.sh 60 4242` (LOCKSTEP_ONLY=ours) under Wine
with `openyr-libraries.ini` choosing `Performance` and RA2MD.INI's
GameSpeed=0 (speed 21): the skirmish played 13,454 ticks in under 10
seconds (screenshots 10 s apart: loading, then "Game Over") and reached
its score screen; the debug log shows the score lines, no crash. The
same skirmish without the plugin ends at tick 21,225 and ran roughly 240
to 370 ticks a second. The games part because the plugin keeps
animations at the 30-a-second column (Udo's design): with it a game does
not play tick for tick like the original at the same speed. The sliders,
the mouse and the keys were not tried.

**Port:** nothing to port.

## 2026-12-20: Delta 6 (Phobos 0.5) small keys on earlier features

**Files:** src/library/delta3buildings.cpp, delta3limbo.cpp,
delta4production.cpp, delta6.h, delta6keys.cpp, delta6paradrop.cpp;
src/techno/technodeath.cpp (the Psychedelic ally check);
src/aircraft/aircraftslots.cpp (Mission_ParaDropOverfly's return);
tests/delta6small_test.cpp (new), tests/w12u_receivedamage_test.cpp.

**What:** six Phobos 0.5 keys, read only when Delta 6 is chosen:
- `PowerPlantEnhancer.MaxCount=` (-1) and `FactoryPlant.MaxCount=` (-1):
  at most that many buildings of the type count; the house's first ones
  in its list count.
- `[CombatDamage] AllowBerzerkOnAllies=` (no): a Psychedelic= warhead
  drives an ally's unit berserk too. gamemd's ReceiveDamage returns
  Unaffected for an ally; the hook adds `&& !Berzerk_Allies()` there.
- `ParadropDelay=`, `ParadropEndDelay=` ([General] and per AircraftType,
  5): Mission_ParaDropOverfly returns this delay after a drop in place of
  its 5; the end delay is used when the plane is empty after the drop.
- `[General] DefaultToGuardArea=` (no): a TechnoType that never gives
  its own `DefaultToGuardArea=` takes it.
- `LimboKill.Counts=`: per ID, how many delivered buildings go per
  firing, the first delivered first.

**Judgement calls:** which buildings count when there are more than
MaxCount (the first in the house's list) and which LimboKill takes (the
first delivered) are not documented by Phobos. A negative
ParadropEndDelay= (Phobos: fly straight off the map) is not built: it
counts as 1.

**Checked:** delta6small_test and the tests near the hooks
(w12u_receivedamage, delta3buildings, delta3limbo, delta4, delta6fixes,
and six aircraft and mission tests that run Mission_ParaDropOverfly)
pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take these as they are if it carries the
Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) targeting, repair cost, mirage and parasite keys

**Files:** src/library/delta6targeting.cpp (new), delta6.h, delta6.cpp,
library.cpp (readers), delta4repair.cpp; src/techno/technofire.cpp
(GetFireError's iron curtain check), technoautotarget.cpp
(CanAutoTargetObject), technothreat.cpp (GreatestThreat's ring
shortcut); src/types/technotypeclass.cpp (GetRepairStepCost);
src/unit/unitstate.cpp (the mirage's disguise pick);
src/foot/footslots.cpp (parasite removal);
tests/delta6targeting_test.cpp (new).

**What:** five Phobos 0.5 features, read only when Delta 6 is chosen:
- `[CombatDamage] CanTarget.IronCurtained=` (yes, human players),
  `CanTargetAI.IronCurtained=` (no, the computer) and a weapon's own
  `CanTarget.IronCurtained=`: replace gamemd's "the computer never fires at
  an iron-curtained unit". `AutoTarget.IronCurtained=` (yes; global and
  per weapon): no, a human player's unit does not pick one by itself.
- `[General] DisableOveroptimizationInTargeting=` (no): GreatestThreat
  does not stop at a target found a quarter or half of the way out.
- `[General] FixRepairStepCost=` (no): a repair step costs cost x
  RepairStep / Strength x RepairPercent (truncated, at least 1).
- A VehicleType's `DefaultMirageDisguises=`: its own list of trees.
- A warhead's `RemoveParasite.Allow=` / `.Disallow=`: which parasites a
  removing hit takes off.

**Judgement calls:** with NPatch Extended's fix 41 (human players can't
target curtained units either) chosen alongside, Delta 6's keys decide.
An empty `DefaultMirageDisguises=` on a vehicle falls back to [General]'s.

**Checked:** delta6targeting_test and the tests near the hooks pass on
native and win32. GreatestThreat's, CanAutoTargetObject's and the
mirage's hooks are checked by reading. Nothing was checked in a game.

**Port:** Udo's Revenge can take these as they are if it carries the
Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) guard ranges and base centre exclusion

**Files:** src/library/delta6targeting.cpp, delta6.h;
src/techno/technoslots13.cpp (GetGuardRange); src/house/housezones.cpp
(RecalcCenter's building filter); tests/delta6targeting_test.cpp,
tests/w10m_base_test.cpp.

**What:** read only when Delta 6 is chosen:
- `MaxGuardRange=` (TechnoType, cells, 16): replaces GetGuardRange's
  0x1000 cap (after the range is doubled).
- `AreaGuardRange=` (TechnoType, cells): GuardRange= while the techno is
  on Mission::Area_Guard.
- `IgnoreForBaseCenter=` (TechnoType): RecalcCenter leaves buildings of
  the type out of the centre and the radius.

**Judgement calls:** a cap below 7 cells wins over gamemd's 7-cell
patrol floor (the floor is checked first). Phobos also excludes such
technos from the first base centre made from starting units; that
calculation was not found in gamemd's code here, so it is not built.

**Checked:** delta6targeting_test, w10m_base_test and the guard and
threat tests pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take these as they are if it carries the
Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) aircraft scatter, berserk targets, bolt duration, engineer repair

**Files:** src/library/delta6combat.cpp (new), delta6.h, delta6.cpp,
library.cpp; src/aircraft/aircraftattack.cpp (ScatterAtTarget);
src/techno/technofire.cpp (GetFireError), technoweapon.cpp
(CreateEBolt), technoslots13.cpp (OnFinishRepair's health and sound);
src/infantry/infantryposition.cpp (the engineer's entry);
tests/delta6combat_test.cpp (new).

**What:** read only when Delta 6 is chosen:
- `[General] AircraftFiringForceScatter=` (yes) and an AircraftType's
  `FiringForceScatter=`: no, the target cell is not scattered.
- `[General] BerzerkTargeting=` (all): a berserk unit fires only at
  units of those houses (judged from its own house).
- A weapon's `Bolt.Duration=` (17, clamped 1 to 31): the bolt's lifetime
  is set to 1 << (frames - 1), since gamemd draws while it halves
  0x10000.
- `EngineerRepairAmount=` (building and engineer; 0 full, negative a
  percentage of Strength, positive points; the smaller of the two) and
  a building's `BuildingRepairedSound=`.

**Judgement calls:** BerzerkTargeting's house relation is from the
berserk unit's owner; a negative repair amount is a share of Strength=.

**Checked:** delta6combat_test and the fire, aircraft attack, slots and
infantry entry tests pass on native and win32. Nothing was checked in a
game.

**Port:** Udo's Revenge can take these as they are if it carries the
Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) no rearm and reload under EMP or temporal

**Files:** src/library/delta6combat.cpp, delta6.h;
src/techno/technoupdate.cpp (TechnoClass::Update's library block);
tests/delta6combat_test.cpp.

**What:** `[General]` and a TechnoType's `NoRearm.UnderEMP=`,
`NoRearm.Temporal=`, `NoReload.UnderEMP=`, `NoReload.Temporal=` (no),
read only when Delta 6 is chosen. Each frame in TechnoClass::Update, a
unit under EMP (`EMPLockRemaining > 0`) or held by a temporal weapon
(`TemporalTargetingMe != nullptr`) has its RearmTimer or ReloadTimer
held: the timer's StartTime moves on one frame when it is running and has
time left.

**Judgement calls:** "rearm" is the ROF timer and "reload" the Reload=
timer; holding by moving StartTime is our reading of "stops".

**Checked:** delta6combat_test and w18u_technoupdate_test pass on native
and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) promotion animation lists and spawn facing

**Files:** src/library/delta6anims.cpp (new), delta6.h, delta6.cpp,
library.cpp, delta4anims.cpp (Delta 4's Promote_Anim hands over to
Delta 6; its [AudioVisual] reader stands aside from Delta 6);
src/spawn/spawnmanagerclass.cpp (the launch's facing);
tests/delta6anims_test.cpp (new).

**What:** read only when Delta 6 is chosen:
- `Promote.VeteranAnimation=` / `Promote.EliteAnimation=` are lists, in
  [AudioVisual] and per TechnoType (the type's over the global). No
  elite list anywhere: the veteran one's. More than one entry: one at
  random from ScenarioClass::Instance->Random (a single entry draws no
  number, so lockstep is unchanged for one-name setups).
- `Spawner.UseTurretFacing=` ([General] and per TechnoType, no): a spawn
  launched by a carrier with Turret=yes takes TechnoClass::TurretFacing
  in place of the body's facing.

**Judgement calls:** the random pick uses the scenario's synced numbers.

**Checked:** delta6anims_test, delta4_test, delta2spawns_test and
w18u_technoupdate_test pass on native and win32. Nothing was checked in
a game.

**Port:** Udo's Revenge can take these as they are if it carries the
Delta 4 and Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) overload per type, radar invisibility per house, airstrike colours

**Files:** src/library/delta6overload.cpp (new), delta6looks.cpp (new),
delta6.h, delta6.cpp, library.cpp; src/capture/capturemanagerunits.cpp
(HandleOverload); src/radar/radarclass.cpp (the objects' radar test);
src/building/buildingdraw.cpp, src/anim/animdraw.cpp,
src/airstrike/airstrikeclass.cpp (the target's tint);
src/tactical/tacticalrender.cpp, src/techno/technolines.cpp (the flare
line); tests/delta6looks_test.cpp (new).

**What:** read only when Delta 6 is chosen:
- A TechnoType's `Overload.Count=` / `.Damage=` / `.Frames=` (lists),
  `.DeathSound=`, `.ParticleSys=`, `.ParticleSysCount=` and
  `[CombatDamage] Overload.ParticleSysCount=` (5): HandleOverload asks
  `Library::Delta6::Overload(this)` after its wait; true means handled.
  The library repeats gamemd's body with those values.
- `RadarInvisibleToHouse=` (house names; enemies with RadarInvisible=yes):
  the radar's test becomes `Radar_Hidden(object, CurrentPlayer)`.
- A designator's `LaserTargetColor=` and `AirstrikeLineColor=`
  ([AudioVisual] AirstrikeLineColor=, 255,0,0): the four LaserTargetColor
  reads go through `Laser_Color(strike, stock)`; the render loop sets the
  designator (Set_Flare) around DrawFlickerLine, which takes Flare_Line /
  Flare_Dot.

**Judgement calls:** a short Damage/Frames list gives its last entry; a
LaserTargetColor outside 0..15 falls back; a non-red line colour is drawn
at the flicker's shade, each part times shade/255 capped at 255.

**Checked:** delta6looks_test and the capture, lines, radar, airstrike
and building drawing tests pass on native and win32. Nothing was checked
in a game.

**Port:** Udo's Revenge can take these as they are if it carries the
Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) harvester scan after unload

**Files:** src/library/delta6harvest.cpp (new), delta6.h, delta6.cpp,
library.cpp; src/unit/unitposition.cpp (NotifyUnloaded and the dock's
leaving), src/unit/unitharvest.cpp (the harvest mission's return to the
archive target); tests/delta6harvest_test.cpp (new).

**What:** `[General]` and a VehicleType's `HarvesterScanAfterUnload=`
(no), read only when Delta 6 is chosen. Note_Unloaded marks a harvester
when it sends NotifyUnloaded; the next time the archive target would
become its destination, Return_Target scans once (ScanForTiberium, the
long scan) and answers the ore cell when it is fewer rings away than the
archive cell.

**Judgement calls:** "nearer" counts the scan's rings (the larger of the
two distances across); one scan per unload.

**Checked:** delta6harvest_test and the harvest, scan and mission tests
pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) forced weapons by EMP, range and target kind

**Files:** src/library/delta6force.cpp (new), delta6.h, delta6.cpp,
library.cpp, delta4weapons.cpp (Select_Weapon asks Delta 6 after its own
ForceWeapon.Cloaked=/.Disguised=); tests/delta6force_test.cpp (new).

**What:** a TechnoType's `ForceWeapon.UnderEMP=`, `ForceWeapon.InRange=`
(`.Overrides=` in cells, `.TechnoOnly=`, `.ApplyRangeModifiers=`),
`ForceAAWeapon.InRange=` (`.Overrides=`, `.ApplyRangeModifiers=`),
`ForceWeapon.Buildings=`, `.Defenses=`, `.Infantry=`, `.Naval.Units=`,
`.Units=`, `.Aircraft=`, `ForceAAWeapon.Infantry=`, `.Units=`,
`.Aircraft=`, and `[General]`'s `ForceWeapon.InRange.TechnoOnly=` (yes)
and the two `.ApplyRangeModifiers=` (no); read only when Delta 6 is
chosen. The order is the docs': UnderEMP, InRange (the AA list against
the air when given; a -1 position in range ends the forcing), then the
target's kind.

**Judgement calls:** the row "Override target under EMP attack behavior"
is read as ForceWeapon.UnderEMP=; the in-range distance is the 3D one;
the range modifiers are Delta 4's attached-effect ones.

**Checked:** delta6force_test and the Delta 3/4 weapon tests pass on
native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 4
and Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) mind control threat delay

**Files:** src/library/delta6control.cpp (new), delta6.h, delta6.cpp,
library.cpp, delta2warheads.cpp (Capture notes the capture with the
unit's owner before it); src/techno/technoautotarget.cpp
(CanAutoTargetObject); tests/delta6combat_test.cpp.

**What:** `[General]` and a warhead's `MindControl.ThreatDelay=` (0
frames), read only when Delta 6 is chosen. After the bullet's mind
control takes a unit, the former owner and its allies skip it in
CanAutoTargetObject until that many frames have passed. Orders still
work. A capture that leaves MindControlledBy null (permanent control) is
not delayed.

**Judgement calls:** "former allies" includes the former owner itself;
permanent control is read as "no controller".

**Checked:** delta6combat_test and the capture, auto-target and Delta 2
warhead tests pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 2
and Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) RecountBurst

**Files:** src/library/delta6combat.cpp, delta6.h;
src/techno/technoweapon.cpp (Fire, after the weapon test),
src/techno/technoupdate.cpp (Update's library block);
tests/delta6combat_test.cpp.

**What:** `[General]` and a TechnoType's `RecountBurst=` (no), read only
when Delta 6 is chosen. Fire sets CurrentBurstIndex to 0 when the weapon
type differs from the one fired last; Update sets it to 0 once the techno
has had no Target for more than max(last weapon's ROF, 30) frames.

**Judgement calls:** "another weapon" compares weapon types, not slot
indexes.

**Checked:** delta6combat_test and the fire and update tests pass on
native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) BunkerableAnyway and shield armor lists

**Files:** src/library/delta6keys.cpp, delta6.h, delta2shields.cpp
(Inherits, for Shield_Armor and Armor_Of, and Read_Type, by Delta_Series() >= 6);
src/techno/technostate.cpp (CanEnterBunker);
tests/delta6small_test.cpp, tests/delta6shields_test.cpp (new).

**What:** read only when Delta 6 is chosen:
- A VehicleType's `BunkerableAnyway=` (no): CanEnterBunker skips its
  turret, turret weapon and SpeedType Hover tests; Bunkerable= and the
  squid test stay.
- A ShieldType's `InheritArmor.Allowed=` / `.Disallowed=` (names):
  InheritArmorFromTechno= applies only to a type the first lists (any
  when empty) and the second does not.

**Checked:** delta6small_test, delta6shields_test, the Delta 2/3/4
shield tests and w12l_bunker_test pass on native and win32. Nothing was
checked in a game.

**Port:** Udo's Revenge can take these as they are if it carries the
Delta 2 and Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) extended gattling rate down

**Files:** src/library/delta6combat.cpp, delta6.h;
src/techno/technofire.cpp (GattlingRateDown's rate, GattlingRateUp's
start); tests/delta6combat_test.cpp.

**What:** a gattling TechnoType's `RateDown.Delay=` (0),
`RateDown.Reset=` (no), `RateDown.Cover.Value=` (0) and
`RateDown.Cover.AmmoBelow=` (-2), read only when Delta 6 is chosen.
GattlingRateDown takes its rate from `Rate_Down` and returns early (value
kept) on `RateHold` while the delay runs; Reset empties the value and the
stage with no target; Rate_Up (GattlingRateUp) ends the delay and empties
them when the target differs from the last one it rated up for.

**Judgement calls:** Reset sets the stage to 0 at once with the value.

**Checked:** delta6combat_test and the gattling, Gamma 3, Beta 4 and fire
tests pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) NoTurret.TrackTarget

**Files:** src/library/delta6keys.cpp, delta6.h; src/unit/unitupdate.cpp
(UpdateFiring, before the fire error switch); tests/delta6small_test.cpp.

**What:** `[General]` and a VehicleType's `NoTurret.TrackTarget=` (no),
read only when Delta 6 is chosen. When the fire error is REARM (3) and
the vehicle has Turret=no, no destination and is not moving, it turns its
body (and the secondary facing with it) to the target as gamemd does for
FACING.

**Not built:** jumpjets firing an OmniFire weapon with
OmniFire.TurnToTarget= (that key is not in YR OS).

**Checked:** delta6small_test and the update, Delta 1 and unit tests pass
on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) Bolt.FollowFLH

**Files:** src/library/delta6combat.cpp, delta6.h;
src/techno/technoweapon.cpp (FireEBolt, after Delta 4's Own_Bolt);
src/ebolt/ebolt.cpp (DrawAll, the destructor);
src/techno/technoclass.cpp (the destructor); tests/delta6combat_test.cpp.

**What:** a weapon's `Bolt.FollowFLH=`, read only when Delta 6 is chosen
and only acted on when the weapon gives it. No on a vehicle's bolt:
Delta 4's Bolt_Gone, then EBolt::ClearOwner (gamemd's own slot freed).
Yes on any other firer: the library keeps bolt → firer and weapon index;
DrawAll asks Bolt_Source for a bolt without an owner and takes the
firer's GetFLH as the start, a zero answer skipped as gamemd does. The
firer must be alive; its destructor and the bolt's drop the record.

**Checked:** delta6combat_test and the Delta 4, bolt, fire and veinhole
tests pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 4
and Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) IsAnimDelayedBurst

**Files:** src/library/delta6anims.cpp, delta6.h;
src/buildingtype/buildingtypeini.cpp (the art reading, after Delta 4's);
src/building/buildingattack.cpp (Mission_Attack's IsAnimDelayedFire
branch); tests/w19a_buildingattack_test.cpp.

**What:** a building's art `IsAnimDelayedBurst=` (yes), read only when
Delta 6 is chosen. No: Mission_Attack skips StartDelayedFire and fires at
once while CurrentBurstIndex is not 0, so only a burst's first shot plays
the charge. A prism tower's branch comes first and is not changed.

**Judgement calls:** yes is gamemd's way (the spec's code block); the
burst's "later shot" is read off CurrentBurstIndex.

**Checked:** w19a_buildingattack_test, delta6anims_test, delta4_test and
the building type and anim tests pass on native and win32. Nothing was
checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) CanTarget.MaxHealth / MinHealth

**Files:** src/library/delta6targeting.cpp, delta6.h;
src/library/delta3weapons.cpp (Can_Target's start, Pick_Weapon's early
return); tests/delta6targeting_test.cpp.

**What:** a weapon's `CanTarget.MaxHealth=` (1.0) and
`CanTarget.MinHealth=` (0.0), read only when Delta 6 is chosen. The
value is a share of Strength: `0.5` and `50%` are the same. A techno
target passes only when Health/Strength is at or below Max and above
Min; Health 0 passes. Non-techno targets pass. Through Delta 3's
Can_Target it holds GetFireError (ILLEGAL) and everything else that asks
Can_Target; Pick_Weapon takes the other weapon when only one passes.

**Judgement calls:** "percents or absolute" read as the two ways to
write one share (the spec does not say how they differ).

**Checked:** delta6targeting_test and the Delta 3 weapons, Delta 4, fire
and Gamma 8 weapons tests pass on native and win32. Nothing was checked
in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 3
and Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) Sinkable, SinkSpeed, SquidGrab, HoverDrownable

**Files:** src/library/delta6sink.cpp (new), delta6.h, delta6.cpp
(Reset), library.cpp (the readers); src/unit/unitdamage.cpp (the sinking
test in ReceiveDamage), src/unit/unitai.cpp (the sinking step in
Update), src/parasite/parasiteclass.cpp (the squid's cull),
src/locomotion/hoverlocomotionclass.cpp (DropAsBomb at the kick's end);
tests/delta6small_test.cpp, w15u_unitdamage_test.cpp,
w17a_squid_test.cpp, w13m_hoverprocess_test.cpp.

**What:** `[General]` and VehicleType keys, read only when Delta 6 is
chosen; a type's key not given falls back to [General] when asked.
- `Sinkable=`: given, it replaces gamemd's type test (Naval, not
  Underwater/Organic, Weight >= ShipSinkingWeight); the water cell,
  WarpingOut, Delta 4's bridge and Delta 6's in-air tests stay.
- `SinkSpeed=` (5): the Z step of a sinking vehicle per frame.
- `Sinkable.SquidGrab=` (yes): no, the cull calls the victim's
  ReceiveDamage with its Health (ignoring defenses) after ExitUnit; the
  grapple ends and the drone is freed as before.
- `HoverDrownable=` (yes): no, the hover locomotor skips the DropAsBomb
  when the kick ends below a level over water.

**Judgement calls:** an empty [General] Sinkable= keeps gamemd's test
(the spec's reading); the cull's lethal damage ignores defenses.

**Checked:** the four tests above and the hover, Gamma 12 warhead and
update tests pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) MindControlSize and MindControl.IgnoreSize

**Files:** src/library/delta6control.cpp, delta6.h, library.cpp (the
techno reader); src/capture/capturemanagerclass.cpp (CanCapture, after
the room test); src/capture/capturemanagerunits.cpp (CaptureUnit, after
Delta 2's Release_First); tests/delta6combat_test.cpp.

**What:** read only when Delta 6 is chosen. `[General]` and a
controller's `MindControl.IgnoreSize=` (yes) and a target type's
`MindControlSize=` (1). With sizes on (not infinite control), CanCapture
also refuses a target whose size plus the victims' sizes passes
MaxControlNodes, or whose size alone does; a one-node controller and a
MultiMindControl.ReleaseVictim= controller are let through, and
CaptureUnit's Make_Room frees the releasing one's first victims until
the new one fits.

**Judgement calls:** gamemd's victim count limit stays; HandleOverload
still counts victims, not sizes.

**Checked:** delta6combat_test and the capture, Delta 2 spawn and warhead
tests pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 2
and Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) PowerPlantEnhancer.Range

**Files:** src/library/delta3buildings.cpp (the enhancer keys' reader and
Enhanced_Power); tests/delta6small_test.cpp.

**What:** a building's `PowerPlantEnhancer.Range=` (0 cells), read only
when Delta 6 is chosen. Above 0, Enhanced_Power skips an enhancer whose
AbstractClass::DistanceFrom the plant passes Range x 256 leptons, before
MaxCount= counts it. 0 is no limit.

**Not built:** the range drawn while placing a building
(`[AudioVisual] ShowPowerPlantEnhancerRange=`, RA2MD.INI's).

**Judgement calls:** 0 means no limit (the spec's default); the distance
is gamemd's building distance (footprint taken off).

**Checked:** delta6small_test, delta3buildings_test and w11l_power_test
pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 3
and Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) target health and veterancy conditions

**Files:** src/library/delta6targeting.cpp, delta6.h;
src/techno/technodeath.cpp (TechnoClass::ReceiveDamage, after Gamma 4's
Spares_Ally); src/library/delta4.cpp (Effects_Reach's start);
tests/w12u_receivedamage_test.cpp, tests/delta6targeting_test.cpp.

**What:** read only when Delta 6 is chosen.
- A weapon's `CanTargetVeterancy=` (all): Health_Allows (Delta 3's
  Can_Target and Pick_Weapon) refuses a techno whose rank is not listed.
- A warhead's `AffectsBelowPercent=` (1.0), `AffectsAbovePercent=` (0.0)
  and `AffectsVeterancy=` (all): Warhead_Affects. ReceiveDamage returns
  Unaffected with damage 0 when it fails; Delta 4's Effects_Reach answers
  false, so Phobos' own warhead effects stay off too.
- Ranks: elite (>= 2.0), veteran (>= 1.0), else rookie (a negative
  veterancy included). Health: Health/Strength, 0.5 or 50%; Health 0 is
  not asked for health (the rank still is).

**Not built:** Shrapnel.ObeyWarheadTriggerConditions=.

**Judgement calls:** the warhead conditions hold the damage as well as
the effects (the spec: "cannot damage or affect"); negative veterancy is
a rookie.

**Checked:** w12u_receivedamage_test, delta6targeting_test and the Delta
4, Delta 2 warhead and shield and Delta 3 weapon tests pass on native and
win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 3,
Delta 4 and Delta 6 plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) BuildingRadioLink.SyncOwner

**Files:** src/library/delta6keys.cpp, delta6.h;
src/building/buildingcapture.cpp (SetOwningHouse's radio link loop);
tests/w12a_buildingowner_test.cpp.

**What:** `[General]` and a BuildingType's
`BuildingRadioLink.SyncOwner=` (yes), read only when Delta 6 is chosen.
No: a link gamemd would hand over (moving, at the dock or any distance
for a weapons factory) is not; it gets NotifyLeave and NotifyUnlink like
the others and keeps its owner.

**Checked:** w12a_buildingowner_test, delta6small_test and
gamma6_factory_test pass on native and win32. Nothing was checked in a
game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) GainSelfHealFromAllies / FromPlayerControl

**Files:** src/library/delta3heal.cpp (Read_Heal_General, Heal_Count for
Self_Heal and Heal_Pip, Reset_Heal); tests/delta3grinder_test.cpp.

**What:** `[General] GainSelfHealFromAllies=` (no) and
`GainSelfHealFromPlayerControl=` (no), read only when Delta 6 is chosen.
The healing count an object's self-heal and its sign use becomes its
house's InfantrySelfHeal/UnitsSelfHeal plus, for every other house in
HouseClass::Array, that house's count when it is allied to the object's
house (FromAllies) or, in a campaign (GameMode 0) with the object's
house IsInPlayerControl, when that house is IsInPlayerControl
(FromPlayerControl). The cap applies to the sum.

**Judgement calls:** "PlayerControl=true houses" read as
HouseClass::IsInPlayerControl; the sum is capped once.

**Checked:** delta3grinder_test and the update, Beta 4 and Gamma 7 units
tests pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 3
plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) parasite keys

**Files:** new src/library/delta6parasite.cpp; src/library/delta6.h,
delta6.cpp (Reset_Parasite), library.cpp (Read_General,
Read_Warhead_Type); src/parasite/parasiteclass.cpp (Update's infantry
test and spark system, UpdateSquid's SQDG grab); tests/w23u_parasite_test.cpp,
tests/w17a_squid_test.cpp.

**What:** read only when Delta 6 is chosen.
- A warhead's `Parasite.ParticleSystem=` (DefaultSparkSystem) and
  `Parasite.DisableParticleSystem=` (`[CombatDamage]`'s, no): the bite's
  system, or none (no GameNew at all).
- A warhead's `Parasite.CullingTarget=` (infantry; none, aircraft,
  infantry, units, all): the victim kinds dealt their whole health with
  defenses ignored, gamemd's infantry step; the others go on to the
  weapon's bite, rock and sparks.
- `[AudioVisual] Parasite.GrappleAnim=` (SQDG) and a warhead's own: the
  squid's grab animation in place of the SQDG lookup.

**Judgement calls:** CullingTarget is read as the terror drone's
infantry kill in ParasiteClass::Update (gamemd's hard-coded culling),
not the squid's `Culling=` warhead flag, which stays as it is.

**Checked:** w23u_parasite_test, w17a_squid_test, delta6small_test and
gamma12_warheads_test pass on native and win32. Nothing was checked in a
game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files; the new .cpp is globbed.

## 2026-12-20: Delta 6 (Phobos 0.5) BarracksExitCell

**Files:** src/library/delta6keys.cpp, delta6.h;
src/building/buildingexit.cpp (FindExitCell), buildingkickout.cpp
(ExitPoint now takes the techno; both callers pass it);
tests/w17l_buildingexit_test.cpp, tests/w18l_kickout_test.cpp.

**What:** a BuildingType's `BarracksExitCell=` (X,Y), read only when
Delta 6 is chosen, used only for a Factory=InfantryType building and an
infantry leaver. FindExitCell asks that cell (alt, as the barracks doors
are asked) and skips the GDI/NOD/Yuri doors; if it is busy, gamemd's
later steps (preferred cell, foundation border) follow. ExitPoint moves by
ExitCoord= only when the exit is that cell.

**Judgement calls:** the key works with or without the barracks flags;
other leavers (vehicles) keep gamemd's doors.

**Checked:** w17l_buildingexit_test, w18l_kickout_test, delta6small_test
and w12a_buildingowner_test pass on native and win32. Nothing was checked
in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files.

## 2026-12-20: Delta 6 (Phobos 0.5) KillWeapon

**Files:** new src/library/delta6kill.cpp; src/library/delta6.h,
delta6.cpp (Reset_Kill), library.cpp (Read_Warhead_Type,
Read_Techno_Type); src/techno/technodeath.cpp (ReceiveDamage's death,
after Delta4::Revenge); tests/delta6combat_test.cpp.

**What:** read only when Delta 6 is chosen. A warhead's `KillWeapon=`,
`KillWeapon.OnFirer=`, `KillWeapon.AffectsHouse=`,
`KillWeapon.OnFirer.AffectsHouse=`, `KillWeapon.AffectsTarget=`,
`KillWeapon.OnFirer.AffectsTarget=`; a TechnoType's
`SuppressKillWeapons=` and `SuppressKillWeapons.Types=`.
Kill_Weapons runs on NowDead: KillWeapon at the victim's GetCoords,
firer the killer (null when the attacker is no techno, house then the
attacking house); OnFirer at the killer's GetCoords when the killer is a
living techno. Both go through Delta3::Detonate_At (the area damage, the
damage animation, the warhead keys), the seam Kill_Detonation.

**Judgement calls:** the weapons detonate without a projectile flight (as
RevengeWeapon= in Delta 4); the house lists are read from the killer's
house toward the victim's; a killer that is no longer alive gets no
OnFirer.

**Checked:** delta6combat_test, w12u_receivedamage_test, delta4_test and
delta6small_test pass on native and win32. Nothing was checked in a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files; the new .cpp is globbed.

## 2026-12-20: Delta 6 (Phobos 0.5) BuildingSell / BuildingUndeploy

**Files:** new src/library/delta6sell.cpp; src/library/delta6.h,
delta6.cpp (Reset_Sell), library.cpp (Read_Warhead_Type),
delta2warheads.cpp (Detonated: a loop over Reached like the convert and
attach-effect loops); tests/delta6small_test.cpp.

**What:** a warhead's `BuildingSell=`, `BuildingSell.IgnoreUnsellable=`
and `BuildingUndeploy=`, read only when Delta 6 is chosen. Building_Hit
skips a building in Construction or Selling (current or queued). Sell
needs HasBuildUp and, unless IgnoreUnsellable, CanBeSold(); an
UndeploysInto= building that is sold gets ArchiveTarget null so
Mission_Selling sells it. Undeploy (when it is not sold) sets
ArchiveTarget to its own cell so Mission_Selling packs it up. Both queue
Mission::Selling and call NextMission (BuildingClass::Sell(-1) without
the GenericClick).

**Not built:** `BuildingUndeploy.Leave=`.

**Checked:** delta6small_test, delta2warheads_test, delta4_test and
w21l_buildingselling_test pass on native and win32. Nothing was checked in
a game.

**Port:** Udo's Revenge can take this as it is if it carries the Delta 6
plugin files; the new .cpp is globbed.

## 2026-12-20: Performance: the OpenGL renderer and helper threads

**Files:** new src/library/performancegpu.h, performancegpu.cpp;
src/library/performance.cpp (Reset calls Gpu_Shutdown); src/game/winmain.cpp
(Video_Settings after the `[Video]` settings, under Library::Points);
src/platform/bink.cpp (Bink_DD_Surface_Type: a surface that is not
DirectDraw's answers from its pixel format, 10 for 5-6-5, 9 for 5-5-5, as
BinkDDSurfaceType's own mask checks do); src/CMakeLists.txt (opengl32);
tests/performancegpu_test.cpp, tests/w28e_bink_test.cpp.

**What:** RA2MD.INI `[Performance] Renderer=OpenGL`, `VSync=`, `Threads=`,
read when Performance is chosen. With OpenGL and not `-WIN`, the plugin
installs its own Platform DirectDraw hooks (DirectDrawCreate,
SetCooperativeLevel, SetDisplayMode, CreatePalette, RestoreDisplayMode,
ReleaseDirectDraw, GetDisplayMode, EnumDisplayModes; any object not its own
goes to the hook that was there). Its surfaces are 16-bit 5-6-5 memory
(DIB sections on Windows, so GetDC works): Lock, colour fills, copies
(onto themselves through a copy), nearest stretch; caps report blits,
stretch and fills. SetDisplayMode changes the display with
ChangeDisplaySettings when its size differs and sizes the game's window
to the mode (HWND_TOPMOST at 0,0) as DirectDraw does: the game centres
movies in its client area and draws them on the primary, so a window
larger than the primary overran it (Bink wrote past the surface). A thread
with a WGL context shows the primary in a child window of the game's,
kept on top of the other children (the game's window has
WS_CLIPCHILDREN, so a picture on it leaves out the dialogs) and
HTTRANSPARENT to the mouse. Threads= helpers share the rows of copies and
fills of 128K pixels or more (Parallel_Rows).

**Not built:** scaling when the display keeps its own size (the picture
sits at the top left at its size); archives preloaded into RAM; lasers
drawn by the graphics card.

**Checked:** performancegpu_test, performance_test, w28e_ddraw_test and
w28e_bink_test pass on native and win32. Run under Wine (Mesa software
OpenGL, nested X): movies, menus, a skirmish started with the mouse, the
cursor; the same speed as DirectDraw there (2,641 to 3,279 ticks a second
against 2,221 to 3,511, speed 21). Not on Windows or a graphics card.

**Port:** Udo's Revenge can take performancegpu.* as they are if it has
the Platform DirectDraw hooks (platform/ddraw.h, ddrawmode.h); the
bink.cpp change is needed for movies with the renderer.

## 2026-12-20: The C runtime's text-to-float reader

**Files:** new src/runtime/crtfloat.h, crtfloat.cpp; src/runtime/fpu.h
(FPU::Atof calls CRT_atof; Nearest's comment); src/ini/iniclass.cpp
(ReadDouble and both ReadFloatPoint3D call CRT_sscanf_floats in place of
std::sscanf under FPU::Nearest); comments only in
src/aitrigger/aitriggertypeclass.cpp, src/types/warheadtypeclass.cpp,
src/ini/inilists.cpp, src/rules/rulesreaders.cpp; new
tests/crtfloat_oracle_test.cpp (generated), tools/oracle/float_oracle.c,
float_jobs.py, float_test.py, run_float.sh; ledger/LIBRARY.md,
ledger/functions.tsv, ledger/SUMMARY.md.

**What:** MSVC 6's atof (0x7C9D66, _fltin2 0x7D151E, __strgtold12
0x7D9872, __mtold12, __ld12mul, __multtenpow12, _ld12cvt with RoundMan and
the mantissa helpers, _ld12tod/_ld12tof) and the %f path of sscanf
(_input 0x7D170D's float field, _fassign 0x7CEBE8, _atoflt) converted from
the pseudocode, integer arithmetic only. The power-of-ten tables
(0x87D720, 0x87D880) were generated from the executable's bytes; the
format descriptors (0x87D3C0, 0x87D3D8) are checked by tools/datacheck.py.
Behaviour that differs from a correct strtod and is kept: at most 24
digits (a 25th rounds the 24th by looking at the 24th itself), products
cut to 96 bits, a halfway number cut instead of rounded to even, the bit
after the first dropped one not looked at, atof's `d`/`D` exponent
letter, no hexadecimal, infinity or NaN, an exponent letter with no digits
after it ending the number before the letter.

**Not built:** swscanf 0x7CBBDB's %f (no game caller converted uses it);
widths, `*` and `%lf` in CRT_sscanf_floats (the game's formats have
none). Library (plugin) code keeps the host's atof/strtod.

**Checked:** crtfloat_oracle_test (2,055 texts: atof's double,
__strgtold12's 12-byte number, flags and end, sscanf "%f" and "%f,%f,%f"
with preset slots: all equal to the executable's answers under Wine)
plus the INI, rules, warhead and AI trigger tests, native and win32. Not
in a game.

**Port:** Udo's Revenge can take crtfloat.* as they are and make the same
four call-site changes; FPU::Nearest stays for printf's float to text.


## 2026-12-20: Performance: archives in memory and laser glow

**Files:** new src/library/performanceram.h, performanceram.cpp;
src/library/performancegpu.h, performancegpu.cpp (Video_Settings reads
LaserGlow= and calls Ram_Settings; Gpu_Shutdown calls Ram_Shutdown; the
glow lines and their drawing; the helper pool fix); src/mix/mixfileclass.cpp
(the constructor calls Preload_Archive; Offset keeps the disk start for
callers that ask no member address); src/laserdraw/laserdrawclass.cpp
(DrawAll calls Laser_Frame, Draw and DrawHouseColor call Laser_Glow);
src/display/displaybuttons.cpp (UpdatePrimarySurface calls Laser_Shown
after its copy); new tests/performanceram_test.cpp,
tests/performanceglow_test.cpp; tests/performancegpu_test.cpp. All game
code changes are under Library::Points.

**What:** RA2MD.INI `[Performance] PreloadArchives=` (MB, default 1024,
0 to 3072): an archive opened from a file is read whole into a block
(new(nothrow)) and MixFileClass::Buffer set to it, so its members are
served from memory; an archive opened inside one already in memory points
into that block (no copy); MOVIES*/MOVMD* are skipped; an archive over the
budget stays on disk; reopening the same name, size and count reuses its
block. Offset() adds FileStartOffset for a disk archive as before, and
with the plugin also when the caller asks for no member address (the Bink
and VQA players open mixfile->FileName themselves and need the offset in
the file). `LaserGlow=` (0 to 100, default 0), OpenGL renderer only: each
beam's screen ends, colour and intensity are recorded for the surface
being drawn (DSurface::Temp); when that surface is copied to the screen
(UpdatePrimarySurface's copy, or the stand-in's Blt) the lines move and
scale with the copy and the renderer's thread draws them as additive
(GL_SRC_ALPHA, GL_ONE) bands, strongest on the line, scissored to the
copied part. None once the battlefield has not been copied for a second,
or when a fill or another surface's copy covers that part. The game's own
lines and random draws are untouched.

**Fix:** Helpers_Pool threads started after a Stop began from job count
0 and ran the last job again (its context was gone): they now start from
the current count, and Stop clears the job. Only tests stop and restart
the pool.

**Checked:** performanceram_test, performanceglow_test, performancegpu_test
(30 runs), performance_test, the MIX tests (w13a_mixfile, w12m_mixneutral,
gamma2_mixwav, w17m_sidemix, w21l_cd) and the beam tests (w19m_laserdraw,
w20a_laser, w25m_a_beams, w14a_render, w19g_render, delta3trails), native
and win32. VC6: laserdrawclass.cpp and displaybuttons.cpp give the same
results as the baseline. Under Wine: 690 MB of archives preloaded, a
skirmish ran; the glow drawn in a skirmish with two lines injected by a
scratch build (not committed). No real beam seen glowing.

**Port:** Udo's Revenge can take performanceram.* and the glow code with
its performancegpu.*; its MixFileClass needs the same constructor call
and Offset change, its laser and screen-copy code the same three calls.

## 2026-12-20: Delta 6 (Phobos 0.5) harvester rates and dump amount

**Files:** src/library/delta6harvest.cpp (added to the scan-after-unload
file: Rate_Keys, Harvester_Load_Rate, Harvester_Dump_Rate,
Harvester_Dump_Amount; Read_Harvest_Rules and Read_Harvest_Techno read
the new keys, Reset_Harvest empties them), src/library/delta6.h;
src/unit/unitharvest.cpp (Mission_Harvest's loading animation),
src/unit/unitstate.cpp (Harvesting's two restarts), src/unit/unitunload.cpp
(the dump count and the amount); tests/w12n_state_test.cpp,
tests/w17a_unload_test.cpp. All under Library::Points.

**What:** a VehicleType's own HarvesterLoadRate= (int) and
HarvesterDumpRate= (float), each [General]'s value when not given;
[General] HarvesterDumpAmount= (0.0) and a VehicleType's own ([General]'s
when not given): above 0 the amount taken from the first stored kind in
one dump is at most that, so a load takes several dumps, each after
HarvesterDumpRate x 900 counts; the purifier bonus is counted on what
was given (modelled; the page does not say). 0 or less: gamemd's whole
kind at once. Only with a Delta 6 library chosen.

**Checked:** w17a_unload_test (its own dump rate: waits at 17 of 18,
dumps at 18; 1.5 of 3 dumped, the rest at the next; [General]'s amount;
not chosen: all at once), w12n_state_test (a weeder's own load rate,
three times), w22a_harvest_test, delta6harvest_test; native and win32.
Not in a game.

**Port:** the three calls in Udo's Revenge's harvester code and the keys'
reading.

## 2026-12-20: Delta 6 (Phobos 0.5) without Blowfish.dll

**Files:** src/library/delta6blowfish.cpp (new: Builtin_Cipher, an
IBlowfish COM object; Blowfish_Builtin registers it), src/library/delta6.h,
src/game/winmain.cpp (the start-up loop over the COM classes);
tests/delta6blowfish_test.cpp (generated), tools/oracle/blowfish_oracle.c,
blowfish_jobs.py, blowfish_test.py, run_blowfish.sh. README.md's game-file
table. All but the tools under Library::Points.

**What:** WinMain makes the Blowfish class (CLSID_Blowfish) at start, and
quits with TXT_PREPARECOM_FAILED when it cannot. With a Delta 6 library
chosen, after the system's COM, registering Blowfish.dll and Delta 2's
in-process load have all failed, Blowfish_Builtin registers YR OS's own
cipher for the run (Platform_RegisterComClass) and the game makes that
one. The cipher is Schneier's Blowfish: 16 rounds, the P-array and S-boxes
from pi's hex digits, big-endian halves. As Blowfish.dll answered under
Wine: SetKey takes 1 to 56 bytes; over 56 answers E_INVALIDARG and keeps
the key before; 0 bytes, or no key yet, passes the bytes through; Encrypt
and Decrypt run each whole 8-byte block (ECB) and copy the bytes after
the last whole block unchanged; all answer 0 otherwise. Where the DLL can
be made, it is still the one used.

**Checked:** tools/oracle/run_blowfish.sh ran the game's Blowfish.dll
under Wine on 142 jobs (keys of 0 to 72 bytes, data of 0 to 72 bytes);
delta6blowfish_test gives the same bytes and answers for all 142, native
and win32, and round-trips the game's BlowfishEngine; w13a_mixfile_test,
w17l_blowpipe_test, w23a_winmain_test pass. A Delta 6 skirmish under Wine
with no Blowfish.dll in the game folder started and showed the base. Not
on Windows.

**Port:** the cipher file as is, and the one call in Udo's Revenge's
start-up COM loop after its in-process DLL fallback. If Udo's Revenge
always wants no DLL, call it unconditionally (the tables are pi's, no
game data).

## 2026-12-20: Delta 6 (Phobos 0.5) bridge falling damage

**Files:** src/library/delta6fall.cpp (new: Read_Fall_Rules,
Read_Fall_Techno, Fall_Damage, Fall_Survived, Reset_Fall),
src/library/delta6.h, src/library/delta6.cpp (Reset), src/library/library.cpp
(the two readers), src/object/objectupdate.cpp (ObjectClass::Update's
landed bomb); tests/delta6fall_test.cpp. All under Library::Points.

**What:** gamemd hands a dropped bomb (a foot on a bridge that collapses,
one walking off a broken bridge, a hover pushed under water) its whole
health as C4Warhead damage, defenses ignored, when it lands. With Delta 6
a techno takes its type's FallingDownDamage= ([CombatDamage]'s, 1.0),
or FallingDownDamage.Water= on a water cell (FallingDownDamage when not
given). A value with %, a decimal point or an exponent is a share:
positive of the type's Strength (1.0 kills as gamemd does), negative of
the techno's health left; a whole number is points (Phobos's page says
only "integer / percentage": modelled). FallingDownDamage.AllowEMP=
([CombatDamage]'s, yes) no: under EMP gamemd's damage (modelled). A
techno alive after it is no longer a bomb (IsABomb cleared, modelled), so
a later death is not counted as a bomb's splash.

**Checked:** delta6fall_test (left alone, 25%, 30, -50%, 0.5, water and
its fallback, EMP allowed and not, [CombatDamage]'s keys, Delta 5 and not
chosen: gamemd's), w14a_objectupdate_test, w20l_foot_update_test,
w20l_inf_damage_test; native and win32. objectupdate.cpp byte-matches
VC6 as before. Not in a game.

**Port:** the file, and the two calls around the landed bomb's
ReceiveDamage in Udo's Revenge's ObjectClass::Update.

## 2026-12-20: Delta 6 (Phobos 0.5) range finding in a cylinder

**Files:** src/library/delta6range.cpp (new: Read_Range_Rules,
Read_Range_Weapon, Cylinder_Range, Reset_Range), src/library/delta6.h,
src/library/delta6.cpp (Reset), src/library/library.cpp (the two
readers), src/techno/technoclass.cpp (TechnoClass::IsCloseEnough);
tests/w8a_range_test.cpp. All under Library::Points.

**What:** gamemd's IsCloseEnough counts an airborne techno at its
target's height (a cylinder: only the distance across matters). [General]
CylinderRangefinding= (no) and a weapon's own ([General]'s when not
given): yes, a techno not in the air is measured so too for that weapon.
No keeps gamemd's.

**Checked:** w8a_range_test (Delta 5 and not chosen: the height counts;
the weapon's yes; across still counts; [General]'s yes and the weapon's
no over it; flying still a cylinder), gamma6_droppod_test,
w17a_infantrymouse_test; native and win32. technoclass.cpp byte-matches
VC6 no worse than the baseline. Not in a game.

**Port:** the file, and the one condition in Udo's Revenge's
TechnoClass::IsCloseEnough.

## 2026-12-20: Delta 6 (Phobos 0.5) shields and armor multipliers

**Files:** src/library/delta2shields.cpp (ShieldType::ApplyArmorMult,
ShieldArmorMult; Read_Type, Read_Shield_Types, Reset_Shields, Takes_3);
tests/delta6shields_test.cpp. Library code only.

**What:** [CombatDamage] ShieldApplyArmorMult= (no) and a ShieldType's
ApplyArmorMult= ([CombatDamage]'s when not given). Yes: the damage a shield
takes (after the shield's own armor, before Absorb/Pass shares and
ReceivedDamage.Minimum/Maximum) is divided by the product
TechnoClass::ReceiveDamage divides the techno's own damage by: the
house's GetArmorMultiplier for the type's kind, the techno's own
ArmorMultiplier, Ares's Effect_Armor and Phobos's Attached_Armor for the
warhead; at least 1 is left. VeteranArmor is not applied (modelled: the
page says "armor multiplier"). Healing a shield is not divided.

**Checked:** delta6shields_test (Delta 5: whole; yes: 40 halved; not
given with [CombatDamage] no: whole; 1 over 4: at least 1; the house's
multiplier; healing not divided; [CombatDamage] yes and the type's no over
it), delta2/3/4shields_test; native and win32. Not in a game.

**Port:** the key reading and the division in Udo's Revenge's shield
damage, where the shield's taken damage is worked out.

## 2026-12-20: Delta 6 (Phobos 0.5) extra threat

**Files:** src/library/delta6threat.cpp (new: Read_Threat_Rules,
Read_Threat_Techno, Extra_Threat, Note_Last_Target, Reset_Threat),
src/library/delta6.h, src/library/delta6.cpp (Reset),
src/library/library.cpp (the two readers), src/techno/technothreat.cpp
(TechnoClass::ThreatCoeffients, before the return),
src/techno/technoupdate.cpp (TechnoClass::Update's library calls);
tests/w12u_technothreat_test.cpp. All under Library::Points.

**What:** added to a target's threat value, each the firer type's value
([General]'s of the same name when not given, 0.0):
ExtraThreat.IsThreat= when the target threatens it (the target's type
AlwaysConsideredThreat=yes, or the weapon the target would pick against
it has a warhead whose Verses against its armor is above 0; modelled);
ExtraThreat.InRange= plus ExtraThreatCoefficient.InRangeDistance= x the
distance in cells when the target is within gamemd's range there (the
weapon's, else GuardRange; from the asked coordinates when given, else the
techno); ExtraThreatCoefficient.Facing= x the turn between the techno's
TurretFacing (slot 170) and the direction to the target (0..32768 of
65536), not for infantry; ExtraThreatCoefficient.DistanceToLastTarget= x
the cells from the target to the last target's place, noted each frame
in TechnoClass::Update while it has a target and kept 15 frames after
(the place, not the pointer, so nothing dangles; modelled). Places are
noted only when some DistanceToLastTarget is not 0.

**Checked:** w12u_technothreat_test (Delta 5 none; a threat; a quarter
turn; in range 2 cells; last target 4 cells, kept 15 frames, then gone; no
answer no threat; AlwaysConsideredThreat; not chosen none),
w13u_autotarget_test, w14u_greatestthreat_test; native and win32. The
VC6 byte-match is as the baseline (ThreatCoeffients is dropped there by an
old const error either way). Not in a game.

**Port:** the file; the one sum line in Udo's Revenge's ThreatCoeffients
and the Note_Last_Target call in its TechnoClass::Update.

## 2026-12-20: Delta 6 (Phobos 0.5) taunt warhead

**Files:** src/library/delta6taunt.cpp (new: Read_Taunt_Warhead, Taunted,
Reset_Taunt), src/library/delta6.h, src/library/delta6.cpp (Reset),
src/library/library.cpp (the warhead reader), src/techno/technodeath.cpp
(TechnoClass::ReceiveDamage, right after `if (healing) return result;`);
tests/delta6taunt_test.cpp. All under Library::Points.

**What:** [Warhead] Taunt= (no). Yes: the damaged techno (alive, the
damage not a heal) is given Override_Mission(Attack, source) for the
techno behind the damage, the call gamemd's retaliation makes, whether or
not it would have retaliated (CanRetaliate=, its mission); gamemd's
retaliation and scatter after it are skipped. No source techno: nothing.
Modelled: not for a dead source, the techno itself, an allied source, or
when the techno's chosen weapon against the source is none.

**Checked:** delta6taunt_test (Delta 5 none; taunts; another warhead; no
source; a source that is no techno; itself; an ally; dead; no weapon; not
chosen), delta4_test, w20l_inf_damage_test; native and win32.
technodeath.cpp byte-matches VC6 as the baseline. Not in a game.

**Port:** the file and the one call in Udo's Revenge's
TechnoClass::ReceiveDamage.

## 2026-12-20: Delta 6 (Phobos 0.5) CurleyShuffle per aircraft, PowerSurplus scaling

**Files:** src/library/delta6aircraft.cpp (new: Read_Aircraft_Techno,
Curley_Shuffle, Reset_Aircraft), src/library/delta6.h,
src/library/delta6.cpp (Reset), src/library/library.cpp (the reader),
src/aircraft/aircraftattack.cpp (ShuffleStep takes the aircraft);
src/library/delta4skirmish.cpp (Power_Surplus, its reader and reset);
tests/w18l_aircraftattack_test.cpp, tests/delta4_test.cpp. All under
Library::Points.

**What:** an AircraftType's CurleyShuffle= ([General]'s when not given)
picks Mission_Attack's step after a run that cannot fire now (yes 1, no
4). [AI] PowerSurplus.ScaleToDrainAmount= (0): with Delta 4's
EnablePowerSurplus=yes and a value above 0, the computer house's power
margin is [AI] PowerSurplus x its PowerDrain / the value, truncated
(modelled; the page gives no rounding).

**Checked:** w18l_aircraftattack_test (Delta 5 [General]'s; Delta 6 its
own yes; its own no over [General]'s yes), delta4_test (Delta 5 unread;
400 with drain 1000: 125; no drain 0; EnablePowerSurplus=no the house's);
native and win32. aircraftattack.cpp byte-matches VC6 as the baseline. Not
in a game.

**Port:** the file; ShuffleStep's lookup in Udo's Revenge's
Mission_Attack; the scaling in its Power_Surplus.

## 2026-12-20: speed for large games (exact-arithmetic helpers, plugin answers, optimized build)

**Files:** src/runtime/fpu.h, src/runtime/fpu.cpp, src/library/library.cpp,
src/score/legacyscore.cpp (one explicit instantiation), CMakeLists.txt
(OPENYR_OPTIMIZE), tools/play.sh, tools/release.sh, tools/lockstep.sh
(LOCKSTEP_EXE), README.md, docs/PLUGINS.md. No game behavior changes, so
nothing is under Fixes::Enabled or Library::Points.

**What:** profiled with the freeze recorder at 200 samples a second in an
8-player Powder Keg skirmish with 3,600 extra units (path finding is most
of the time at that size). Three costs were YR OS's own:
- FPU::Chop_* (the original's round-toward-zero arithmetic) were out of
  line and asked a mingw thread_local, which goes through
  __emutls_get_address and pthread_getspecific on every call: a fifth of
  the time, and the TLS a tenth more. With GCC on x86 the five helpers
  and Ftol are now inline (OPENYR_FPU_INLINE): in chop mode each is the
  plain operation; the emulation is Slow_* in fpu.cpp. The chop flag is a
  TlsAlloc slot read from the thread block (fs:0x18, then +0xE10 + 4 x
  slot as an ordinary load) on 32-bit Windows, `__thread` elsewhere.
  Set_Chop_Mode and Nearest set it; it stays per thread
  (w27_chopmode_test). VC6 keeps the out-of-line functions.
- Library::Active and the *_Series answers walked the chosen list on
  every hook: they are now worked out once in Select and Clear (Known).
- The game and the downloads were built unoptimized (CMAKE_BUILD_TYPE
  empty). OPENYR_OPTIMIZE=ON adds -O2 -fno-strict-aliasing
  -fno-delete-null-pointer-checks (the converted code reads through the
  executable's layouts and tests pointers as it does); release.sh and
  play.sh now build build-win32-opt with it. GCC -O2 devirtualizes the
  score screen's Sounds.Clear() into a direct call no unit emitted:
  legacyscore.cpp instantiates DynamicVectorClass<ScoreSoundClass*>::
  Clear() (GCC only).

**Checked:** the same seeded game (OPENYR_SEED=4242, 3,600 extra units)
reached tick 400 in 87 s with the 2026.12.20 download, 83 s unoptimized
with the first two changes, 41 s optimized without inlining and 30 s
with all three (tick 1,000 in 125 s; the download reached 473 in the
same 170 s). tools/lockstep.sh: the default 2-player game the same as
the original's in every frame with both builds; an 8-player Powder Keg
skirmish (7 hard AIs, 7,562 frames) keeps the original's synced state
(the scenario's random numbers, houses, money, objects) in every frame
with both. Only the unsynced Randomizer::Global parts from the
original's, at a different frame in each run (26 unoptimized; 121 and
155 optimized), so it follows timing, not the game. Tests:
w27_chopmode_test, the A*, bullet, drive, locomotion and aircraft tests,
library_test and the Alpha/Beta/Gamma/Delta tests, native and win32.
VC6: astarclass.cpp, bulletclass.cpp, legacyscore.cpp and technothreat.cpp
byte-match as the baseline. Not on Windows; not a human's game.

**Port:** if Udo's Revenge has the same FPU helpers and plugin lookups,
the same two changes; build its game with the same -O2 flags (keep
-fno-strict-aliasing and -fno-delete-null-pointer-checks, and the
-frounding-math -ffp-contract=off already in CMakeLists.txt) and check it
with a lockstep run.

## 2026-12-20: freeze recorder: crash dumps, a fast sampler

**Files:** app/recorder.cpp, app/recorder.h (the game's own tool, not a
plugin; on only with OPENYR_RECORD=).

**What:** an unhandled-exception filter (chained to the previous one)
asks the watch thread for a dump named `crash` (exception code, address,
an access violation's read/write/execute address, thread) and waits up
to 2 minutes for it. OPENYR_RECORD_RATE=N (20 to 1,000) starts a sampler
thread at highest priority instead of the watch's 20-a-second samples;
16,384 samples are kept; samples.txt adds an inclusive profile (every
function on the sampled stack, 10 s and 60 s). Window titles are read
with InternalGetWindowText: GetWindowTextA sends WM_GETTEXT to a window
whose thread may be the stuck one, which hung a dump.

**Checked:** a crash in a coop map started as a skirmish (frame 4831,
TechnoClass::DiscoveredBy writing a null owner's RecheckPower) left a
full crash dump; 200-a-second profiles of 8-player games (they found the
costs the speed work removed). Under Wine only.

**Port:** if Udo's Revenge has the recorder, the same changes.

## 2026-12-20: Performance picture effects (Effects=)

**Files:** src/library/performanceeffects.h and .cpp (new: Effects= read,
the shaders' text, compiler line numbers), src/library/performancegpu.cpp
and .h (the renderer runs them), tests/performanceeffects_test.cpp,
tests/glsl_check.cmake and tests/CMakeLists.txt (glslangValidator, where
installed, compiles every built-in shader and docs/shaders/*.glsl),
docs/shaders/Sepia.glsl (an example for modders). Plugin code under the
Performance library (Library::Points via the renderer, which is only in
place with the plugin chosen and Renderer=OpenGL).

**What:** `[Performance] Effects=` lists up to 8 effects, each
`Name[:strength]` (0 to 100, 50). Built in: Sharpen, Vibrance, Contrast,
Bloom, FXAA, Scanlines, Vignette. Another name is Shaders\<name>.glsl,
the body of a GLSL 1.10 fragment shader; YR OS puts a prelude before it
(uniforms Picture, PictureSize, TextureSize, OutputSize, Strength, Time;
varying Coord, y down in every pass; vec3 Pixel(vec2 offset) held to the
picture's edges). The renderer asks the driver for OpenGL 2.0's shader
functions and the framebuffer objects (core or EXT names), compiles each
effect (prelude and body as source strings 0 and 1), and each frame runs
them in order: all but the last into two picture-sized framebuffer
textures in turn (kept top row first, like the uploaded picture), the last
onto the window's part, then the laser glow over it. With effects the
picture texture is read blended (whole-pixel taps land on texel middles;
FXAA's in-between taps blend). openyr-effects.log in the game's folder
lists the card's OpenGL, each effect's state and why one was left out;
Body_Line_Numbers turns Mesa's and others' string-0 line numbers past the
prelude into the body's own. Anything missing (no GL 2.0, no FBOs, a
framebuffer the driver cannot draw into) turns the effects off and the
picture is shown as before.

**Checked:** performanceeffects_test (reading, problems, line numbers in
Mesa's, NVIDIA's and ERROR: forms, the sources) native and win32;
performanceeffects_glsl (9 shaders compiled); the other Performance tests;
under Wine with Mesa llvmpipe: five built-ins at once, Sepia from a file,
a broken file, a missing one and a bad name logged, menus and battlefield
pictures. Not on Windows or a real card.

**Port:** the two files and the renderer's passes, if Udo's Revenge has
the Performance plugin's OpenGL renderer; otherwise the shaders and the
prelude stand alone for whatever renderer it has.

## 2026-12-20: the downloads' README and the example shader

**Files:** tools/setup/README-PLAY.txt (a "Performance settings" section:
SpeedLevel=, Renderer=, LaserGlow=, Effects=), tools/release.sh (each
download gets Shaders/ with docs/shaders/*.glsl).

**What:** players learn the RA2MD.INI keys without the source; the
example effect ships beside the program.

**Checked:** release.sh's syntax only (bash -n); not packed yet.

**Port:** the same section in Udo's Revenge's player README if it ships
the Performance plugin.

## 2026-12-20: Delta 6 (Phobos 0.5) strict build area, timers in percent

**Files:** src/library/delta4production.cpp (Prohibits_Placement and the
two keys in Read_Building_Keys), src/library/delta4.h,
src/display/displayclass.cpp (PassesProximityCheck asks it last);
src/library/delta6looks.cpp (Read_Looks_Super, Timer_Percent,
Set_Timer_Percent, Timer_Percent_Now; [AudioVisual] in Read_Looks_Rules),
src/library/delta6.h, src/library/library.cpp (the superweapon reader),
src/tactical/tacticalrender.cpp (hands the percentage over around each
superweapon's DrawTimer), src/tactical/tacticaltimer.cpp (DrawTimer
prints it); tests/displayclass_test.cpp, tests/delta6looks_test.cpp,
tests/w12u_drawtimer_test.cpp. All under Library::Points.

**What:** [BuildingType] Adjacent.Disallowed.Prohibit= (no): yes, a
building of an Adjacent.Disallowed= type within reach refuses the place
even when another building gives the area; the reach is
Adjacent.Disallowed.ProhibitDistance= cells when above 0, else Adjacent=.
Only buildings that could give the area count: the house's own, and an
ally's under BuildOffAlly (modelled). The 0.5 fix row "Adjacent.Disallowed
not blocking placement if other eligible buildings were in range" is read
as this key's behaviour. [AudioVisual] SuperWeaponTimer.Percentage= (no)
and a SuperWeaponType's ShowTimer.Percentage= ([AudioVisual]'s): the
countdown shows the charge, (recharge time - time left) x 100 / recharge
time cut to a whole number (modelled), 100% with no recharge time.
DrawTimer's text is formatted twice (gamemd hands it on as a format), so
the percentage is written "%d%%%%" and measured as printed, "%d%%".

**Checked:** displayclass_test (Delta 5 unread; Prohibit with a giving
neighbour; out of Adjacent's reach; ProhibitDistance=2; another house's;
an ally's with and without BuildOffAlly), delta6looks_test (cut
percentages, custom charge time, [AudioVisual] and the type's own,
Delta 5), w12u_drawtimer_test ("42%" and "100%" placed, -1 the time);
native and win32. displayclass.cpp, tacticaltimer.cpp and
tacticalrender.cpp byte-match VC6 as the baseline. Not in a game.

**Port:** Prohibits_Placement after Udo's Revenge's proximity check; the
percentage in its timer drawing (mind the second formatting).

## 2026-12-20: Delta 6 (Phobos 0.5) disk drain per type, deselect hotkeys

**Files:** src/library/delta6drain.cpp (new: Read_Drain_Rules,
Read_Drain_Techno, Drain_Delay, Drain_Amount, Drain_Anim, Drained,
Reset_Drain), src/library/delta6hotkeys.cpp (new: Add_Commands,
Deselect_Last), src/library/delta6.h, src/library/delta6.cpp (reset),
src/library/library.cpp (readers), src/library/delta4income.cpp and
delta4.h (Income_Place), src/techno/technoupdate.cpp (the drain step),
src/techno/technoweapon.cpp (StartDraining's animation),
src/command/commandinit.cpp (the commands); tests/w18u_technoupdate_test.cpp,
tests/delta2ui_test.cpp. All under Library::Points.

**What:** the drainer's TechnoType DrainMoneyFrameDelay=, DrainMoneyAmount=
and DrainAnimationType= over [CombatDamage]'s (a delay below 1 is 1; none,
no animation). [AudioVisual] DrainMoneyDisplay= (no), .Houses= (all),
.OnTarget= (no), .OnTarget.UseDisplayIncome= (yes) and the type's own, with
DrainMoneyDisplay.Offset=: each drain's credits rise "+" over the drainer
for the houses named by relation to the drainer's owner; with OnTarget "-"
over the building, by its Delta 4 DisplayIncome.Houses=/.Offset= (relation
to the building's owner) or, with UseDisplayIncome=no, the drainer's keys
(modelled). Amounts within 15 frames at one place add up. Commands
DeselectObject and DeselectObject5 (CSF TXT_DESELECT*, no key bound) take
one or five objects out of the selection, the last selected first
(modelled), through ObjectClass::Deselect.

**Checked:** w18u_technoupdate_test runs TechnoClass::Update: Delta 5 uses
[CombatDamage]'s 100 frames and 50; Delta 6 the disc's 7 and 20, the two
texts (+20, -20), not off its delay, what the owner has (5, added to the
texts within 15 frames), nothing drained no text; the lookups (delay 0 is
1, none, not given). delta2ui_test: no commands with Delta 5, two with
Delta 6, one and five out, fewer than five, none selected, a listed object
that does not know it is selected. Native and win32. technoupdate.cpp,
technoweapon.cpp and commandinit.cpp byte-match VC6 as the baseline. Not in
a game.

**Port:** the per-type lookups at Udo's Revenge's drain step and drain
start, Drained after the transfer; the two commands in its command list.

## 2026-12-20: Delta 6 (Phobos 0.5) four fix rows already true here

**Files:** tests/delta3vars_test.cpp, tests/delta6looks_test.cpp (checks
only); docs/LIBRARIES.md.

**What:** no code change. Phobos 0.5's fixes of script action 18000 doing
nothing, trigger action 504's operation 8 assigning the other variable,
events 512 to 535 not following the second variable, and percentage
timers for short recharge times describe bugs in Phobos' own code. YR OS's
Delta 3 variables and Delta 6 timers were built from the pages and never
had them: 18000 sets, operation 8 is ~ of the variable's own value, the
events are asked every frame (their tag is in the logic's list), and the
percentage is worked out in frames.

**Checked:** the new checks in delta3vars_test and delta6looks_test,
native and win32.

**Port:** if Udo's Revenge took Phobos' code rather than YR OS's, check
those four there.

## 2026-12-20: Delta 6 (Phobos 0.5) damage multipliers

**Files:** src/library/delta6damage.cpp (new: Read_Damage_Rules,
Read_Damage_Warhead, Multiplied_Damage, Reset_Damage),
src/library/delta6.h, src/library/delta6.cpp (reset),
src/library/library.cpp (readers), src/techno/technodeath.cpp
(ReceiveDamage asks it first in the defences' branch);
tests/w12u_receivedamage_test.cpp. All under Library::Points.

**What:** [CombatDamage] DamageOwnerMultiplier=, DamageAlliesMultiplier=,
DamageEnemiesMultiplier= (1.0), the first two's .NotAffectsEnemies= and all
three's .Berzerk= (the base's), and a warhead's own (the base or, with its
AffectsEnemies=no, the .NotAffectsEnemies one; .Berzerk= from
[CombatDamage]'s), plus DamageSourceHealthMultiplier= and
DamageTargetHealthMultiplier= (0.0). The damage a techno takes, before the
armour, is multiplied by the value for its owner seen from the firing
house (the attacker's owner, else the attacking house; the owner's own
first, then allies, then enemies), the .Berzerk= set when the firing techno
is berserk (modelled), plus the firer's and the target's health shares
times the two health keys. Not for damage that ignores defences or heals
(modelled). Cut to a whole number; a positive damage multiplied to 0 or
less does nothing (modelled), while a 0 as it came still becomes gamemd's 1.

**Checked:** w12u_receivedamage_test through TechnoClass::ReceiveDamage:
Delta 5 unread; enemy 1.5, owner 0.5, ally 2.0, the house alone, no house;
the warhead's 3; AffectsEnemies=no with .NotAffectsEnemies= 0 (no damage,
Unaffected) and an ally's base; a berserk firer's .Berzerk=; both health
terms; defences ignored; 0 still 1. Native and win32. technodeath.cpp
byte-matches VC6 as the baseline. Not in a game.

**Port:** Multiplied_Damage at the top of Udo's Revenge's defences branch
in TechnoClass::ReceiveDamage, before the armour divide.

## 2026-12-20: Delta 6 (Phobos 0.5) combat alert

**Files:** src/library/delta6alert.cpp (new: Read_Alert_Rules,
Read_Alert_Techno, Read_Alert_Warhead, Combat_Alert, Reset_Alert),
src/library/delta6.h, src/library/delta6.cpp (reset),
src/library/library.cpp (readers), src/techno/technodeath.cpp
(ReceiveDamage asks it after a hurt that left the techno alive);
tests/w12u_receivedamage_test.cpp. All under Library::Points.

**What:** [AudioVisual] CombatAlert= (no) and its keys (.Default=,
.IgnoreBuilding= yes, .SuppressIfInScreen= yes, .Interval= 150,
.SuppressIfAllyDamage= yes, .MakeAVoice= yes, .UseFeedbackVoice=,
.UseAttackVoice=, .UseEVA= yes); a TechnoType's CombatAlert= (else
.Default=, else not Insignificant=/Spawned=), .NotBuilding=, its own voice
switches and .EVA= (EVA_UnitsInCombat); a warhead's CombatAlert.Suppress=
(else Ares' Malicious=no or Delta 4's Nonprovocative=). A techno of the
player at this computer that takes damage and lives raises a radar event
of kind 0 at its cell and plays its feedback voice, else attack voice, else
the EVA. Modelled: the view's rectangle for "in screen", one interval
clock, its own house as an ally, the voice by the frame number (no random
draw: the alert runs on one computer only).

**Checked:** w12u_receivedamage_test through ReceiveDamage: Delta 5 none;
an enemy's hit; within the interval none; after it one; its own house's
damage; a suppressing warhead; another player's techno; the answer with no
voices or EVA; in the view held back; an Insignificant type; killed none.
Native and win32. technodeath.cpp byte-matches VC6 as the baseline. Not in
a game; no sound heard.

**Port:** Combat_Alert after Udo's Revenge's ReceiveDamage result, before
its yellow-health voice.

## 2026-12-20: Delta 6 (Phobos 0.5) return warheads

**Files:** src/library/delta6return.cpp (new: Read_Return_Rules,
Read_Return_Warhead, Returns, Return_Roll, Return_From, the
Return_Detonation seam, Reset_Return), src/library/delta6.h,
src/library/delta6.cpp (reset), src/library/library.cpp (readers),
src/library/delta2warheads.cpp (Detonated asks it after the sell step);
tests/delta6small_test.cpp. Library files only; no gamemd file changed.

**What:** a warhead's ReturnWarhead= (none: none), .Damage= (0), .Chance=
(0.0; "25%" or 0.25), .ApplyChancePerTarget= ([CombatDamage]'s, no),
.FullDetonation= (yes), .AffectsTarget= (all; Phobos' target list with
land/water as Delta 3's CanTarget=), .AffectsHouse= (all, seen from the
firer's house). When the warhead goes off with a firer, each techno its
effects reach (Delta 2's Reached plus Delta 4's Effects_Reach) sends the
return warhead back at the firer, as fired by that techno for its house:
a full detonation through Delta 4's Detonate_Full, else (or no projectile)
Delta 3's Detonate_At. One roll for the detonation unless per target.
Modelled: rolls in 1/10000 steps of the scenario's random numbers, no
return from the firer to itself or to a dead/missing firer, and returns
inside returns stop 8 deep (the page warns a self-return can freeze).

**Checked:** delta6small_test through Delta2::Detonated with the seam:
Delta 5 none; three technos in the spread send one each (at the firer,
from that techno, its house, 30, full); AffectsHouse=enemies two (not
full); AffectsTarget=infantry none; Chance=0 none; per-target roll passes;
no firer none; a dead firer none; the firer inside its own spread skipped.
Native and win32. Not in a game.

**Port:** the Returns/Return_Roll/Return_From loop at the end of Udo's
Revenge's per-techno warhead effects in BulletClass::Detonate's library
step.

## 2026-12-20: Delta 6 (Phobos 0.5) building type select and waypoints

**Files:** src/library/delta6select.cpp (new: Read_Select_Rules,
Type_Selects_Building, Building_Waypoints, Reset_Select),
src/library/delta6.h, src/library/delta6.cpp (reset),
src/library/library.cpp (reader), src/game/typeselecting.cpp
(IsOfNamedTypes), src/techno/technoclass.cpp (CanUseWaypoint);
tests/w18u_typeselect_test.cpp. All under Library::Points.

**What:** [General] BuildingTypeSelectable= (no): a building of a selected
type passes IsOfNamedTypes when TechnoClass::CanBeSelectedNow (called
non-virtually, skipping BuildingClass's IsVehicle gate) says yes, so the
select-by-type key after a selection and the command bar button take it;
only with a Gamma (Ares) series chosen too (the page: off without Ares).
[General] BuildingWaypoints= (no): TechnoClass::CanUseWaypoint answers yes
for a building, so planning mode accepts it (no "no buildings" warning).

**Checked:** w18u_typeselect_test: Delta 5 none; Delta 6 without Ares not
selectable, waypoints yes, a foot keeps its type's answer; Delta 6 with
Ares the plain building passes, not a deactivated one, not one of another
type. Native and win32; w15u_planselect_test still passes. Both gamemd
files byte-match VC6 as before (CanUseWaypoint unchanged). Not in a game.

**Port:** the IsOfNamedTypes test after gamemd's CanBeSelectedNow one, and
the CanUseWaypoint override, in Udo's Revenge's same functions.

## 2026-12-20: Delta 4 Trajectory= over ROT/Arcing/Vertical/Inviso; centre distances

**Files:** src/library/delta3projectiles.cpp (Switch_Vanilla, called at
the end of Read_Projectile and when a read gives none of its keys;
Intended uses GetCenterCoords), src/library/delta3.h (Read_Projectile
takes a non-const type); tests/delta3projectiles_test.cpp
(TestSwitchedOff); tools/oracle/match/cases_homing.cpp (new: gamemd's
HomingFlightStep 0x5B20F0 against ours), tools/oracle/match/run.sh
(links opengl32, which the Performance plugin's renderer needs),
tools/lockstep.sh (also samples the projectiles in flight). Library
code only under Library::Points; no gamemd file changed.

**What:** a report said guided missiles (ROT>0) and the straight
trajectory's distances might be wrong. Vanilla: the homing step matches
gamemd's own code in 20,000 random cases (the matcher, with a mutation
check: one flag swapped gives 2,320 differing runs of 3,000). Phobos: the
0.4 page says a Trajectory= combined with Arcing, ROT, Vertical or Inviso
disables those, with a log warning; ours did the reverse for ROT and
Inviso (the trajectory was skipped). From Delta 4, reading the projectile
now clears the type's ROT, Arcing, Vertical and Inviso when a Trajectory=
is set (kept, and given back if a later read drops the Trajectory=),
logs `[ID] Trajectory= with Arcing=, ROT=, Vertical= or Inviso=: those
are disabled.`, and loads the image an Inviso type never got. Delta 3
keeps gamemd's flight (0.3's page only says not to combine them). The
detonation and snap distances were already cells times 256, in 3D; the
target point is now GetCenterCoords (the launch's aim) rather than
GetCoords, which differ only for a bridge head cell.

**Checked:** delta3projectiles_test (Delta 3 keeps the keys and gamemd's
flight; Delta 4 clears them, logs once, flies the trajectory; a later
ROT= is cleared again; a dropped Trajectory= gives them back; snap on a
target whose centre is 50 above its place lands at 50), plus
delta4_test, w18l_aircraftattack_test, w14v_bulletupdate_test and
w14m_homing_test still passing, native and win32. tools/lockstep.sh 600
4242 (no library): the original and openyr.exe kept the same synced
state (the scenario's random numbers, houses, money, objects, projectiles
in flight, ore) in all 13,343 frames; only the unsynced Randomizer::Global
parted (frame 7663), which follows the sounds' wall clock. Not a human's
game; the library change not in a game at all.

**Port:** the same switch at the end of Udo's Revenge's Delta 3
projectile reader, and GetCenterCoords in its Intended.

## 2026-12-20: Delta 6 (Phobos 0.5) SpawnsTiberium.Particle

**Files:** src/library/delta2ore.cpp (Spawner.Particle read by
Read_Terrain_Keys from Delta 6; Spawn_Tiberium spawns it; the
Ore_Particle seam), src/library/delta2.h; tests/delta2ore_test.cpp
(TestSpawnerParticle). Library code only, under Library::Points.

**What:** [TerrainType] SpawnsTiberium.Particle= (ParticleTypeClass
FindOrAllocate by name, as an animation's SpawnsParticle=): when the tree
spawns ore by Phobos's keys, each cell whose IncreaseTiberium answers yes
gets one particle at its centre (CellClass::GetCoords) from the scenario's
particle system (0xA8ED78, SpawnParticle). The key alone counts as one of
the SpawnsTiberium keys (Phobos's spawn, not gamemd's spread). The 0.5
page lists the key with no description: the cell (not the tree) is our
reading.

**Checked:** delta2ore_test with real ore growth (the ore's twelve
overlay types and frames): ore refused, no particle; two cells given ore,
a particle at each centre; Delta 5 spawns by its keys with no particle.
Native and win32. Not in a game.

**Port:** the particle read and the spawn after IncreaseTiberium in Udo's
Revenge's Delta 2 ore spawner.

## 2026-12-20: Delta 6 (Phobos 0.5) jumpjet climbing keys

**Files:** src/library/delta6climb.cpp (new: Read_Climb_Rules,
Read_Climb_Techno, Climb_Height_Ahead, Climb_Without_Cut_Out,
Reset_Climb), src/library/delta6.h, src/library/delta6.cpp (reset),
src/library/library.cpp (readers),
src/locomotion/jumpjetlocomotionclass.cpp (Ground_Height_Ahead,
Movement_AI); tests/w12m_jumpjetstates_test.cpp (TestDelta6Climb). All
under Library::Points.

**What:** [General] JumpjetClimbPredictHeight= (no): Ground_Height_Ahead
answers gamemd's value for the next cell raised to the highest of the
four cells beyond it (the same AdjacentCoord step, 2 to 5 times; a bridge
head's deck counted on its own cell). [General] JumpjetClimbWithoutCutOut=
(no): Movement_AI skips the stop below half and a quarter of the height
away from the destination's cell. [General] JumpjetClimbIgnoreBuilding=
(no) and [TechnoType] JumpjetClimbIgnoreBuilding= (the general one): a
building's cell counts its floor (GetContentTopHeight without the
building's Dimension2 Z). Climb_Height_Ahead answers false (gamemd's
code) when neither the prediction nor the ignoring applies.

**Checked:** w12m_jumpjetstates_test: Delta 5 gamemd's; Delta 6 sees a
hill four and five cells on, not six, a bridge deck three on, the cell
underneath at rest; a 100-high building gamemd's 111, ignored by the
general key, the type's no over the general yes, the type's own yes;
without the cut-out a low jumpjet climbs and moves on. Native and win32;
w13m_jumpjet_test still passes. jumpjetlocomotionclass.cpp byte-matches
VC6 as before. Not in a game.

**Port:** the two Library::Points checks at the top of Ground_Height_Ahead
and in Movement_AI's stop condition, and delta6climb.cpp.


## 2026-12-20: Performance world effects (WorldEffects=, Weather=, Wind=)

**Files:** src/library/performanceworld.h and .cpp (new: the keys read,
World_Model, the game-side gathering World_Frame, World_Blast,
World_Wreck, the world pass shader), src/library/performancegpu.cpp (the
sprites handed with the shown picture as the laser glow's lines are; a
puff texture; the sprite passes and the world pass drawn into the
picture before Effects=; Video_Settings reads the keys; Gl2 gains
Uniform4f and ActiveTexture), src/tactical/tacticalrender.cpp
(World_Frame after RadBeam::DrawAll), src/bullet/bulletdetonate.cpp
(World_Blast after Delta2::Interceptor_Hit), src/techno/technodeath.cpp
(World_Wreck for a unit or aircraft in the NowDead library block);
tests/performanceworld_test.cpp (new), tests/performanceeffects_test.cpp
(writes world.frag for the GLSL check); docs/PLUGINS.md ("World
effects"), tools/setup/README-PLAY.txt, docs/RELEASE_NOTES.md. The three
game hooks are under Library::Points; no gamemd behaviour changed.

**What:** with `Renderer=OpenGL`, `[Performance] WorldEffects=` (0 to
100) sets the default strength of Exhaust=, Steam=, HeatHaze=, Smoke=,
Dust=, Debris=, Particles=, Leaves=, Clouds= and SunRays=; Weather=
(None, Auto, Rain, Snow, Hail, Storm; Auto when WorldEffects is on),
WeatherStrength= (50), Wind= (30) and WindDirection= (Auto or degrees).
Each drawn frame World_Frame gathers what the player sees (not shrouded
or fogged; enemies not cloaked or disguised; own cloaked units nothing):
driving vehicles, aircraft, jumpjets, Rocketeers, missiles, ships on
water, damaged technos, trees (Name contains "tree"; not the Tiberium
trees), the game's particles; explosions and wrecks come from the two
hooks. Its own particle model (its own xorshift random numbers, never
the game's; at most 9,000 particles) steps by wall time, paused when
the game frame does not move, and hands sprites to the renderer thread
with the picture. The renderer draws the blended, contrast (rain) and
added passes into the picture, heat haze into a mask, then one world
pass (haze, cloud shadows, sun rays through the cloud gaps, a storm's
darker sky) before Effects=, so Bloom makes flames glow. Weather shows
only over explored ground (the map pixel through IsoTransformMatrix to a
cell, IsLocationShrouded). Without OpenGL 2.0 and framebuffer objects
the sprites are drawn over the picture and the pass is left out.

Also: Laser_Glow now adds DSurface::ViewBounds' corner (when positive)
to the beam's points, so the glow lines up with a sidebar on the left.

**Checked:** performanceworld_test (reading; emitters, bursts, weather,
wind, leaves, debris coming to rest; the weather kept off unseen ground;
the sprites carried onto the shown picture, stretched, covered by a
menu, timed out; World_Frame with a fake tactical view), the GLSL check
(10 shaders), and performanceeffects_test, performancegpu_test,
performanceglow_test, w14v_detonate_test, w12u_receivedamage_test,
w14a_render_test still passing, native and win32. Under Wine (software
OpenGL), an 8-player Powder Keg skirmish with stress units and
`WorldEffects=` 70 to 100: rain over explored ground only, engine smoke,
a force-fired explosion's flash, sparks, pieces and smoke, cloud
shadows; no crash. tools/lockstep.sh 600 4242 with
`LOCKSTEP_ARGS=-LIBRARY=Performance` (new: openyr.exe's arguments) and
`WorldEffects=100`, `Weather=Storm`: the same synced state as the
original's run (the scenario's random numbers, houses, money, objects,
projectiles, ore) in all 1,225 frames both sampled, to frame 13,346; only
the unsynced Randomizer::Global parted (frame 188), as in every run. Not
seen in a game: snow, hail, leaves, wakes, aircraft and rocket trails,
wrecks burning. Not on Windows or a real graphics card; the frame cost
not measured. Not a human's game.

**Port:** the two new files and the performancegpu.cpp changes as they
are (the plugin is self-contained), and the three one-line hooks in
Udo's Revenge's tactical render, bullet detonation and techno death.

## 2026-12-20: Delta 6 (Phobos 0.5) wakes, jumpjet warheads, team recruiting, actions 511/609/610

**Files:** src/library/delta6wake.cpp (new: Read_Wake_Rules,
Read_Wake_Techno, Makes_Wake, Moving_Wake, Walk_Wake), src/library/
delta6lift.cpp (new: Read_Lift_Warhead, Lift_Locomotor,
Jumpjet_Converted), src/library/delta6recruit.cpp (new:
Read_Recruit_Techno, Considered_As, Recruit_Match, Considered_Entry,
Joined, Member_Entry), src/library/delta6actions.cpp (new:
Read_Action_Argument, Trigger_Action, Radar_Mode, Team_Delay),
src/library/delta6.h, src/library/delta6.cpp (resets),
src/library/library.cpp (readers), src/library/gamma11convert.cpp
(Change_Type calls Jumpjet_Converted); src/locomotion/
walklocomotionclass.cpp (Process), src/locomotion/
hoverlocomotionclass.cpp (the wake), src/locomotion/drivetrack.h
(Process_Tail's wake, drive and ship), src/bullet/bulletdetonate.cpp
(after ImbueLocomotor), src/team/teammembers.cpp (AddMember,
CanAddMember, Recruit's vehicle search), src/team/teamclass.cpp
(LiberateMember), src/trigger/tactionexecute.cpp (the default case),
src/trigger/triggerini.cpp (TActionClass::LoadFromINI),
src/house/housepower.cpp (UpdateRadar), src/house/houseupdate.cpp (the
TeamDelayTimer restart in AI); tests/w13m_hoverprocess_test.cpp,
w14v_driveprocess_test.cpp, w12m_jumpjetstates_test.cpp,
w12t_teammembers_test.cpp, w16m_houseradar_test.cpp. Game files only
under Library::Points.

**What:** [AudioVisual] WalkLocomotorMakesWake= (no),
HoverLocomotorMakesWake=, DriveLocomotorMakesWake=,
ShipLocomotorMakesWake= (yes) and [TechnoType] MakesWake= (over them)
decide whether a techno moving on water leaves a wake; the walk
locomotor makes one every tenth frame on water off a bridge. The drive
and ship locomotors' wakes now also take Delta 4's Wake= (missed since
12-14, in Delta 4 and 5 too). [Warhead] Jumpjet*= keys (TurnRate,
Speed, Climb, Crash, Height, Accel, Wobbles, NoWobbles, Deviation) on an
IsLocomotor= jumpjet warhead go onto the jumpjet locomotor it puts on its
victim. A converted foot with its own jumpjet locomotor takes the new
type's JumpjetSpeed= (0.5-alpha2's fix). The alpha3 fix for the hover
and ship switches' names: read right from the start.
[TechnoType] TeamMember.ConsideredAs= (a list of types): a techno of
this type may fill a task force entry of a listed type when a team
recruits (the AI's teams, the Create Team action); the vehicle search
takes such a vehicle for the entry it searches for, CanAddMember keeps
its own type's entry first and otherwise the first listed one with
room, and the count goes back to the entry it joined under when it
leaves. Trigger actions: 511 Undeploy Building to Waypoint (the
house's buildings of the type named in the map line, or `<All>`, pack up
and the vehicles drive to the waypoint; the name, which gamemd's reader
drops, is kept in the action's Text), 609 Set Radar Mode (0 normal, 1
free, 2 on, 3 off), 610 Set house's TeamDelays (the AI team timer's
restart; below 0 [General]'s).

**Checked:** w13m_hoverprocess_test (the hover switch off, MakesWake=yes
over it; the walk wake on the tenth frame, moving, on water, off a
bridge; none by default or in Delta 5), w14v_driveprocess_test (drive
and ship switches off, MakesWake=yes), w12m_jumpjetstates_test (the
warhead's values, the rest kept, the height floor, another locomotor's
warhead, the conversion speed in Delta 5 and 6, a warhead's locomotor
kept), w12t_teammembers_test (ConsideredAs: none in Delta 5, recruited
for a listed entry, the nearer of two, the count back, AddMember's entry
choice, a tank's own entry), w16m_houseradar_test (609's four modes with
a blackout, 610's delay per house, 511's argument kept for 511 only,
the waypoint missing, the type matched case aside, `<All>`, the house by
index, limbo, a type that does not undeploy), plus w12m_walk_test,
w13m_walk_test, w13m_walkstep_test, delta4_test, w12m_drivetrack_test,
w8m_driveship_test, w14v_detonate_test, w13m_jumpjet_test,
gamma11_convert_test, w12a_capture_test, w17u_planhelp_test,
w18a_houseupdate_test, houseclass_test, delta3triggers_test,
gamma12_actions_test, trigger_test, w11u_trigger_test,
w12t_trigger_test, native and win32. The VC6 byte-match of every hooked
game file (walk, hover, drive and ship locomotors, bulletdetonate,
teammembers, teamclass, housepower, tactionexecute, triggerini) is
unchanged against HEAD's; houseupdate.cpp has no matched rows
(HouseClass::AI is not byte-matched), so its hook is unproven there. Not
in a game.

**Port:** the four new files; the Library::Points checks in the walk
locomotor's Process, the hover wake, Process_Tail's wake, after
ImbueLocomotor in BulletClass::Detonate, TeamClass's AddMember,
CanAddMember, Recruit and LiberateMember, TActionClass::Execute's
default case and LoadFromINI, HouseClass::UpdateRadar and AI's team
timer restart; the call at the end of Change_Type.

## 2026-12-20: Delta 6 (Phobos 0.5) penetration, firing anim, extra range, friendlies, no-threat

**Files:** src/library/delta6penetrate.cpp (new: Read_Penetrate_Rules,
Read_Penetrate_Warhead, Read_Penetrate_Techno, Penetrate_Transport),
src/library/delta6firinganim.cpp (new: Read_Firing_Anim_Rules,
Read_Firing_Anim_Weapon, Firing_Anim, Update_Firing_Anim,
Forget_Firing_Anim), src/library/delta6extrarange.cpp (new:
Read_Extra_Range_Rules, Read_Extra_Range_Weapon, Extra_Range,
Extra_Range_Reach), src/library/delta6friendlies.cpp (new:
Read_Friendlies_Weapon, Weapon_Friendlies, Weapon_Cursor_Friendlies,
Attack_Friendlies), src/library/delta6nothreat.cpp (new:
Read_No_Threat_Rules, Read_No_Threat_Weapon, Skips_No_Threat),
src/library/delta6.h, src/library/delta6.cpp
(resets), src/library/library.cpp (readers), src/library/delta4fixes.cpp
(Friendly_Kept asks the weapon's); src/techno/technodeath.cpp
(ReceiveDamage: the hit as it came, then after the transport's damage),
src/techno/technoweapon.cpp (Fire, once the flash is attached),
src/anim/animupdate.cpp (Update), src/anim/animclass.cpp (~AnimClass),
src/techno/technofire.cpp (GetFireError's range test),
src/techno/technoautotarget.cpp (CanAutoTargetObject: the friendlies
and the unarmed-building test; TryAutoTargetObject), src/techno/technomouse.cpp (the cursor's friend
test); tests/w12u_receivedamage_test.cpp, delta6firinganim_test.cpp
(new), w8a_range_test.cpp, w13u_autotarget_test.cpp,
w13a_mouseover_test.cpp. Game files only under Library::Points.

**What:** PenetratesTransport.*= ([CombatDamage] Level= 10; [Warhead]
Level= 0, PassThrough=, FatalRate=, DamageMultiplier=, DamageAll=,
CleanSound=; [TechnoType] Level=, PassThroughMultiplier=,
FatalRateMultiplier=, DamageMultiplier=): a hit that hurts a transport
and leaves it alive goes on, when the warhead's level is above the
transport's, with PassThrough x the multiplier, into one random
passenger of a lower level (DamageAll: each), killed with FatalRate x
the multiplier or hurt by the damage as it came x both
DamageMultipliers against its own Verses; a passenger brought to 0 dies
as the attacker's kill. FiringAnim.Update= ([AudioVisual]) and
Anim.Update= ([Weapon]): a muzzle flash from the weapon's facing list
follows the firer while it plays (its facing's entry, at the muzzle of
the burst that fired). ExtraRange.TargetMoving=, .CloseRangeOnly=,
ExtraRange.FirerMoving=, ExtraRange.Prefiring=, .IncludeBurst=
([General] and per weapon): the fire test's range widens while the
target moves, the firer moves, or the firer is in its firing sequence
or mid-burst (the bonuses that hold add up); where a unit goes to fire
is unchanged. [Weapon] AttackFriendlies= and AttackCursorOnFriendlies=:
when set they take the firer's type's place for that weapon (the one
it picks against the target in the auto-target tests and Delta 4's hold
on an allied target; the cursor's weapon in the mouse test).
AutoTarget.NoThreatBuildings= (no) and AutoTargetAI.NoThreatBuildings=
(yes) ([General]), AttackNoThreatBuildings= ([Weapon], the weapon picked
against the building, over both): whether a human's, or any other
house's, technos outside a team take buildings that are not armed
(gamemd: a human's leave them alone, the rest take them).

**Checked:** w12u_receivedamage_test (penetration: none in Delta 5 or by
a plain warhead, one passenger at the multiplied damage, PassThrough=0,
an armoured transport's level, a passenger's level, DamageAll with a
fatal rate, the transport alive), delta6firinganim_test (Delta 5, the
switch off, the facing's entry and the muzzle of the burst that fired,
the burst count put back, a Next= type kept, detached, forgotten, a
flash not from the list, [AudioVisual]'s default), w8a_range_test (the
target moving, mid-burst, IncludeBurst=no, CloseRangeOnly with and
without CloseRange=yes, the weapon's own values, a moving and firing
foot, the weapon's range put back), w13u_autotarget_test and
w13a_mouseover_test (the weapon's yes in Delta 6, not read in Delta 5,
its no over the type's yes; the no-threat keys for a human's and the
computer's, not read in Delta 5, the weapon's yes and no over
[General]'s, gamemd's answer when not chosen), plus
w18u_technoupdate_test,
delta3transports_test,
delta4_test, delta2shields_test, gamma7_facings_test, delta3anims_test,
w11u_fire_test, w12l_infantryfire_test, native and win32. The VC6
byte-match of technodeath, technoweapon, animupdate, animclass,
technofire, technoautotarget and technomouse is unchanged against
HEAD's, and their VC6 objects are function for function the same as
HEAD's (bytes and relocation targets; VC6's numbered local labels and
file-hashed statics aside). The same object comparison proves the
previous entry's houseupdate.cpp hook folds away too (7 functions the
same), with its walk, hover, teammembers, teamclass, housepower,
tactionexecute and triggerini objects. Not in a game.

**Port:** the five new files; the Library::Points checks in
TechnoClass::ReceiveDamage (a local taking the damage as it came, the
call after Delta 4's Reflect_Damage), Fire (after SetOwnerObject),
AnimClass::Update and ~AnimClass, GetFireError's range test, the three
AttackFriendlies reads in technoautotarget.cpp and the cursor's in
technomouse.cpp, the unarmed-building test's "a human's house" in
CanAutoTargetObject (Skips_No_Threat); Friendly_Kept's call.

## 2026-12-20: Delta 6 (Phobos 0.5) per-target timing, deploys, ProductionAnim, tur.shp, miner counter

**Files:** src/library/delta6pertarget.cpp (new: Read_Per_Target_Rules,
Read_Per_Target_Warhead, Effects_On_Damage, Damage_Effects),
src/library/delta2warheads.cpp (Effects_On_3 out of Detonated_3, the
per-target effects gated in Detonated, Delta2::Damage_Effects),
src/library/delta2.h, src/library/delta6lowdeploy.cpp (new:
Read_Low_Deploy_Rules, Read_Low_Deploy_Techno, Low_Type,
Low_Deploy_Skipped), src/library/delta6vehicledeploy.cpp (new:
Read_Vehicle_Deploy_Techno, Skips_Passengers, Harvester_Deploys,
Vehicle_Deploy_Refused), src/library/delta6productionanim.cpp (new:
Builds_Production_Anim, Infantry_Production_Anim),
src/library/delta6turretshape.cpp (new: Turret_Shape, the Turret_Lookup
seam), src/library/delta2ui.cpp and delta2.h (the counter's ColorGreen=,
HideMaxValue=, OnlyMaxValue=; Counter_Numbers), src/library/delta6.h, src/library/delta6.cpp
(resets), src/library/library.cpp (readers); src/techno/technodeath.cpp
(ReceiveDamage: when a shield takes the hit, and after the object's own
damage), src/game/uicommands.cpp (Game::DeploySelected),
src/unit/unitunload.cpp (Mission_Unload: the passengers' and the
harvester's branches), src/unit/unitmouse.cpp (the self-deploy cursor's
transport branch), src/techno/technodeploy.cpp (CanDeploySlashUnload),
src/building/buildingreceive.cpp (RequestEndProduction),
src/building/buildingkickout.cpp (KickOutUnit's soldier exit),
src/unit/unitdrawshp.cpp (DrawAsSHP's turret); tests/w12u_receivedamage_test.cpp, w17u_uicommands_test.cpp,
w17a_unload_test.cpp, w13a_mouseover_test.cpp, w11l_receive_test.cpp,
w13u_drawshp_test.cpp, delta2ui_test.cpp. Game files only under
Library::Points.

**What:** ApplyPerTargetEffectsOnDetonate= ([CombatDamage] yes, [Warhead]
the rule's): no moves the per-target Phobos warhead effects (the shield
keys, ConvertN.*=, AttachEffect.*=, BuildingSell=, BuildingUndeploy=,
RemoveDisguise=, RemoveMindControl=, Crit.*; ReturnWarhead= stays) from
the detonation to each techno the warhead hurts, in
TechnoClass::ReceiveDamage, so particles, radiation and generic warheads
apply them, and anything that turns the damage away keeps them off; the
crits roll per target and ignore interception. LowDeployPriority=
([TechnoType]) with RA2MD.INI [Phobos] PriorityDeployFiltering= (yes):
the deploy command leaves low priority technos out beside one of normal
priority it deploys. Deploy.SkipPassengerUnload=, Deploy.NoPassenger=,
Deploy.NoTiberium= ([VehicleType]): a transport's other deploy
(DeployFire=, IsSimpleDeployer=, DeploysInto=) instead of the unload,
always or once empty; a harvester or weeder with IsSimpleDeployer= or
DeploysInto= deploys as such, not while unloading, and with NoTiberium
only when it carries no ore. ProductionAnim=: any Factory=BuildingType
building plays it when a building it made is put down, as a construction
yard does; a Factory=InfantryType one as each soldier walks out, its
IdleAnim= stopped. <image>TUR.SHP: an SHP vehicle's turret from that
shape's frames, from 0, instead of the body's after the walking frames. Harvester counter:
[Side] Sidebar.HarvesterCounter.ColorGreen= above ConditionYellow,
.HideMaxValue= (the working count only), .OnlyMaxValue= (the total only).

**Judgement calls (modelled):** the per-target effects go on once the
hit reaches ObjectClass::ReceiveDamage (not an Immune= type's; a heal or
a 0 too) or a shield takes it, while the techno lives; the crit
animations play where it is; a crit that kills ends the hit as
PostMortem; the same warhead's crit damage on the same techno applies
them no second time. Low priority: "another it deploys" is one the
command's own tests pass. Vehicle deploy: the transport's bridge tests
go with the unload; a DeploysInto= transport with passengers aboard does
not deploy (UnInit would kill them). ProductionAnim: a running one goes
on from its frame; the cloning vats' copies play none. tur.shp: looked
up once per type; no turret shadow, as gamemd draws none for an SHP
turret.

**Checked:** w12u_receivedamage_test (the crit on the damage, Delta 5's
none, the warhead's yes and [CombatDamage]'s no and yes, an ally's hit
with AffectsAllies=no and an Immune= type keep it off, none at the
detonation and the warhead's yes there, a killing crit's PostMortem),
w17u_uicommands_test (low priority beside a normal one, only low ones,
the normal one berserk, the switch off, Delta 5), w17a_unload_test (skip
unload deploys and undeploys, the bridge, NoPassenger empty and with one
aboard, into a building with one aboard, a harvester simple deployer in
Delta 5 and 6, unloading, NoTiberium with and without ore),
w13a_mouseover_test (an empty DeployFire transport's cursor),
w11l_receive_test (a building factory's placement with and without the
library, a barracks' soldier: idle stopped, production played, none
without it), plus w18l_kickout_test, w19m_houseplace_test,
w12l_buildinganimate_test, w13u_drawshp_test (Delta 5's body frame
with no lookup, the file's frame 8, the body its own, looked up once,
none found: the body's), gamma7_facings_test, w21a_unitdraw_test,
delta2ui_test (Delta 5 keeps the text's colour and both numbers, Delta 6
the green, the total only, the working count only, an empty green the
text's own), w13u_sidebar_test, delta3sidebar_test,
delta2warheads_test, delta3warheads_test, delta4_test, delta6small_test,
delta3shields_test, w15u_trydeploy_test, w13f_unload_test, native and
win32. The VC6 objects of technodeath, uicommands, unitunload,
unitmouse, technodeploy, buildingreceive, buildingkickout and
unitdrawshp are function for function the same as HEAD's.
Not in a game.

**Port:** the five new files, the Delta 2 split and the counter's three
side keys; the Library::Points
checks in TechnoClass::ReceiveDamage (two calls), Game::DeploySelected
(before the Deploy event), UnitClass::Mission_Unload (two conditions),
the self-deploy cursor's transport branch and CanDeploySlashUnload (a
refusal and the transport's early yes), RequestEndProduction's yard test,
the barracks' exit and DrawAsSHP's turret shape and frame.


## 2026-12-20: Delta 6 (Phobos 0.5) second batch: guard to insignias (16 rows)

**Files:** src/library/delta6productionanim.cpp (Read_Production_Art),
src/library/delta6minerguard.cpp (new: Read_Miner_Guard_Techno,
Miner_Guards, Miner_Lacks_Target), src/library/delta6reverse.cpp (new:
Read_Reverse_Warhead, Reverses, Reverse_Hit), src/library/gamma2reverse.cpp
and gamma2.h (the grinder's teaching split out as Teach;
Reverse_Engineer_By), src/library/delta2warheads.cpp (the two per-target
calls), src/library/delta6wall.cpp (new: Read_Wall_Rules,
Adjacent_Wall_Damage), src/library/delta6scandelay.cpp (new:
Read_Scan_Delay_Rules/Techno, Scan_Delay, Distribute_Targeting),
src/library/delta6burst.cpp (new: Read_Burst_Weapon, No_Burst_Delay,
Fire_Burst), src/library/delta6turretresponse.cpp (new:
Read_Turret_Response_Techno, Turret_Responds, Turret_Stays),
src/library/delta6healthbar.cpp (new: Read_Health_Bar_Techno,
Permanent_Bar, Draw_Permanent_Bar, Bar_Pips_Hidden, Bar_Health_Off,
Bar_Scale_Off), src/library/delta6crush.cpp (new: Read_Crush_Rules,
Read_Crush_Techno, Skip_Crush_Slowdown, Crush_Slowdown),
src/library/delta6debris.cpp (new: Read_Debris_Techno, Debris_Count,
Debris_Limited), src/library/delta6unlimbo.cpp (new: Read_Unlimbo_Warhead,
Unlimbos, Limbo_Launch, Unlimbo_Hit), src/library/delta6recoil.cpp (new:
Read_Recoil_Weapon, Recoil_Suppressed, Recoil_Drawn),
src/library/delta6voices.cpp (new: Read_Voices_Techno,
Weapon_Attack_Voice), src/library/delta4insignia.cpp (Delta 6's
.PassengersN keys and InsigniaTypes), src/library/delta6.h,
src/library/delta6.cpp (reset), src/library/library.cpp (the techno
warhead and rules readers), src/buildingtype/buildingtypeini.cpp (after Delta 4's PowerUpN
flags), src/foot/footguard.cpp (Mission_AreaGuard), src/cell/cellclass.cpp
(DamageWall), src/techno/technotargeting.cpp (TargetAndEstimateDamage),
src/unit/unitclass.cpp, src/infantry/infantryclass.cpp,
src/building/buildingctor.cpp, src/aircraft/aircraftclass.cpp (the
constructors' ends), src/techno/technoweapon.cpp (GetROF),
src/unit/unitupdate.cpp (UpdateFiring, the turret update), src/infantry/infantryupdate.cpp
(the firing frame), src/techno/technolines.cpp (DrawExtras: the
permanent bar), src/techno/technohealthbar.cpp (DrawHealthBar: the pips,
shield, pip-scale pips, digits), src/locomotion/drivetrack.h (the
crushing slowdown), src/techno/technodeath.cpp (ReceiveDamage's death
debris), src/techno/technoweapon.cpp (Fire: LimboLaunch's selection),
src/library/delta2warheads.cpp (the detonation: Unlimbo_Hit),
src/unit/unitdrawvxl.cpp (the recoil drawn), src/building/buildingmissile.cpp
(TurretRecoil.Suppress), src/techno/technoclick.cpp (VoiceAttack); tests/
w19l_buildingini_test.cpp, w13l_footguard_test.cpp,
gamma2_reverse_test.cpp, delta2warheads_test.cpp, w10a_cell_test.cpp,
w13a_lookfor_test.cpp, w9a_managers_test.cpp, w12n_update_test.cpp,
w21a_infantryupdate_test.cpp, w13u_healthbar_test.cpp,
w14v_driveprocess_test.cpp, delta2_test.cpp, w21a_unitdraw_test.cpp,
w19a_buildingmissile_test.cpp, w15a_clickedmission_test.cpp. Game files
only
under Library::Points.

**What:** artmd.ini ProductionAnimPowered=, ...PoweredLight=,
...PoweredEffect=, ...PoweredSpecial= and the PreProductionAnim four are
read as the other building animations' (gamemd reads none for these
two), so its power-down and power-up handle them. [VehicleType]
Harvester.CanGuardArea=yes keeps a human player's miner on area guard
instead of Harvest; .RequireTarget=yes sends it to Harvest when the
guard's look for a target finds none. [Warhead] ReverseEngineer=yes
(with Gamma 12, Ares 3.0, chosen too, as the notes require) teaches the
attacking house the type of each techno its per-target effects reach, as
an Ares grinder teaches its owner. [CombatDamage] AdjacentWallDamage=
(200) is the hit a wall in its last stage gives the whole walls of its
kind beside it. [General] and [TechnoType] AI/PlayerNormalTargetingDelay=,
AI/PlayerGuardAreaTargetingDelay=, AI/PlayerAttackMoveTargetingDelay=
set the wait between looks for a target (the techno's, else [General]'s,
else gamemd's; Player for a human player's techno). [General]
DistributeTargetingFrame=, .AIOnly= and [TechnoType]
DistributeTargetingFrame=: a new techno's targeting timer starts at 0 to
15 frames instead of TechnoClass's 45, so technos made in one frame look
for targets apart (with AIOnly=yes, the default, only a computer
player's). [Weapon] Burst.NoDelay=yes: no delay within the burst, and a
vehicle's or soldier's fires the whole burst in one frame.
[VehicleType] TurretResponse= says whether an idle vehicle's turret
turns back to its body after it loses its target (default no for a
vehicle that cannot move, yes otherwise). [TechnoType]
HealthBar.Permanent= shows the health of a techno neither selected nor
hovered, HealthBar.Permanent.PipScale= its pip-scale pips and group
number; HealthBar.HidePips= leaves out the health pips alone.
[General]/[VehicleType] SkipCrushSlowdown= leave out the crushing
slowdown; [General] CrushSlowdownMultiplier= is the default of Delta 4's
[VehicleType] key. [TechnoType] DebrisMinimums= gives each DebrisTypes=
entry's least pieces, DebrisTypes.Limit= whether the types are gone
through once. [Warhead] UnlimboDetonate= brings a LimboLaunch= weapon's
firer back where its projectile detonates (.ForceLocation= at the point,
else a free place near; .KeepTarget= and .KeepSelected=, both yes).
gamemd's TurretRecoil= is drawn for a vehicle's voxel turret and barrel
too (gamemd: buildings only); [Weapon] TurretRecoil.Suppress= starts no
recoil. [TechnoType] VoiceWeaponNAttack= / VoiceEliteWeaponNAttack= give
weapon N its own attack voice. Insignias: Delta 4's keys with
.PassengersN (by the passengers' sizes added up) and InsigniaTypes
([InsigniaTypes]; InsigniaType=, InsigniaType.WeaponN=,
InsigniaType.PassengersN=).

**Judgement calls:** the power flags only for a named animation (as
ReadAnim). Miners: "no valid target" is the area guard's own look
(TargetAndEstimateDamage about the guarded place); one that cannot look
on its own (unarmed, CanPassiveAquire=no) with RequireTarget harvests at
once; while its targeting timer runs it keeps guarding; computer players'
miners harvest as before (as the notes say). Reverse warhead: on every
techno hit, killed or not; the house is the bullet's (else the firer's
owner); no building, so no spy undoes it and trigger events 79/80 do not
fire. Wall damage: the value goes through DamageWall as gamemd's 200
(below Strength= by chance only, -1 knocks the neighbour down; then
gamemd's own join update can take this wall away first, so DamageWall
answers no with the wall gone). Scan delays: an attack move is a foot
whose mega mission is AttackMove (not on area guard), its default
NormalTargetingDelay=; the 0 to 2 frames still added. Distributed
targeting: the 0 to 15 replaces the 45 (the notes: "initiated with a
random delay"), drawn from the scenario's generator (the same on every
machine). Burst.NoDelay: the rest fires while GetFireError allows at the
same target, at most Burst= - 1 more; buildings and aircraft only lose
the delays. TurretResponse=yes turns a Speed=0 vehicle's turret back too
(Delta 2 kept it still); a deployed simple deployer's stays. The
permanent bar goes under the hovered bar's disguise test, for any
house's techno; the shield bar and the digits go with Permanent=, the
pip-scale pips and group number with PipScale=. SkipCrushSlowdown: the
speed goes on as when not crushing (braking, acceleration toward the
speed to reach). DebrisMinimums: the one draw gamemd makes per type
becomes minimum + n % (maximum - minimum + 1) (gamemd's at minimum 0; a
minimum above the maximum stands for both; past the list's end 0).
UnlimboDetonate: as gamemd's parasite coming out of a victim (rejoins its
old team, reveals around it; without KeepTarget it drops target and
destination and goes idle); a parasite warhead's firer is left to
gamemd; no free place near the detonation: the point itself. Recoil:
the turret pushed back along its facing, the barrel about the turret's
pivot before its pitch, as gamemd's building draw; voxel turrets only;
not from the voxel caches while recoiling. Voices: N counts from 1
(Weapon1= is index 0), read up to WeaponCount= (at least 2); ahead of the
Primary/Secondary voices, after the IFV's repair voice. Insignias: the
weapon mode's over the passengers' over the type's own; an InsigniaType
goes over the type's keys key by key.

**Checked:** w19l_buildingini_test (Delta 5 reads none, Delta 6 the
production flags, an unnamed PreProductionAnim's not), w12l_buildinganimate_test,
w11l_receive_test, w13l_footguard_test (Delta 6 human: guards; computer,
Delta 5, no key: Harvest; RequireTarget: nothing found Harvest, no look
yet guards, unarmed Harvest), w14u_unitareaguard_test, gamma12_harvest_test,
w20l_inf_guard_test, w14m_mission_test, gamma2_reverse_test (Delta 5
and Delta 6 with Gamma 11: nothing; with Gamma 12: learnt, no key
nothing, CanBeReversed=no kept, a vehicle, a spy in the grinder takes
none of it), delta2warheads_test (a detonation: the spread's type learnt
by the firer's house, not the one outside), delta3warheads_test,
delta6small_test, w12u_receivedamage_test, gamma12_events_test,
w10a_cell_test (Delta 5: 200 whatever the key; Delta 6: 0 leaves the
neighbour whole, -1 knocks it down), w11a_damage_test, w11l_limbo_test,
w13a_lookfor_test (Delta 5 gamemd's; Delta 6 [General] AI normal, the
type's player normal, [General] player guard, AI guard gamemd's,
[General] AI attack move, player attack move the normal), w12n_update_test,
w9a_managers_test (Delta 5 45; Delta 6 the generator's 0 to 15; a human
player's with AIOnly 45; the type's no 45), w23a_r_rmgplace_test,
w12n_update_test (Delta 5 one shot and BurstDelay0; Delta 6 three in a
step, GetROF 0; TurretResponse no stays, unset moving back, unset
Speed=0 stays, yes Speed=0 back), w21a_infantryupdate_test (Delta 6 the
burst on FireUp's frame, Delta 5 one), delta3weapons_test, w11u_fire_test,
delta4_test, w13u_healthbar_test (Delta 5 HidePips 17 pips; Delta 6 no
health pips but the pip-scale mark; Permanent 17 pips without the mark;
PipScale the mark alone; no keys nothing), w21u_drawextras_test,
delta1_test, delta2shields_test, delta4_digits_test, w14v_driveprocess_test
(drive and ship: Delta 5 0.2; Delta 6 [General] 0.5, the type's 0.75
first, Skip up by 0.03 with 1.0 kept; Delta 5 Skip 0.75), delta4_test,
delta2_test (Delta 5 gamemd's draw and one pass; Delta 6 1 + n % 2, 5
over 1, past the list n % 4, Limit=no rounds, unset Delta 2's),
w12m_drivetrack_test, w8m_driveship_test, w11a_damage_test,
delta2warheads_test (UnlimboDetonate: Delta 5 stays off the map; Delta 6
forced at the point, target kept, selected again, sight; a firer on the
map left alone; KeepTarget=no idle, KeepSelected=no; not forced on a map
with no places: the point; not selected as it fired: not selected),
gamma2_reverse_test, w21a_unitdraw_test (Delta 5 no recoil drawn; Delta 6
turret 2 back and barrel 1, key -1; the barrel alone; TurretRecoil=no
none), w19a_buildingmissile_test (Suppress: Delta 5 recoils, Delta 6
not), delta4_shadows_test, w11l_draw_test, w15a_clickedmission_test
(Delta 5 the secondary's; Delta 6 weapon 2's own, weapon 3 without one
the secondary's, an unknown name the primary's, elite falls back to the
rookie's, VoiceEliteWeapon3Attack, the IFV repair first; one sound stands
for all, the test has no audio names), beta4_test, w13u_healthbar_test
(insignias: Delta 5 gamemd's; Delta 6 Passengers0 every level,
Passengers2.Veteran, the InsigniaType's elite over the type, the
Passengers1 InsigniaType's veteran, a rookie none), delta4_test,
gamma1_type3f_test; native and win32. The VC6
objects of buildingtypeini, footguard, cellclass, technotargeting,
unitclass, infantryclass, buildingctor, aircraftclass, unitupdate,
infantryupdate, technoweapon, technolines, technohealthbar, drivetrack,
drivelocomotionclass, shiplocomotionclass, technodeath, unitdrawvxl,
buildingmissile and technoclick are function for function the same as
HEAD's. Not in a game.

**Port:** the two new files, the readers and the Gamma 2 split; the
Library::Points checks in
BuildingTypeClass's art reader, FootClass::Mission_AreaGuard (the
harvester test and the look's no-target return), CellClass::DamageWall
(the neighbours' 200), TechnoClass::TargetAndEstimateDamage (the delay)
the Unit, Infantry, Building and Aircraft constructors (the timer),
TechnoClass::GetROF, UnitClass::UpdateFiring and InfantryClass's firing
frame (the burst), UnitClass's turret update (the idle turret),
TechnoClass::DrawExtras and DrawHealthBar (the health bar), the drive
and ship movement's crushing slowdown, the death debris (DebrisMinimums=
is not driven through a whole death in a test: Debris_Count and
Debris_Limited are), the LimboLaunch firer's return (the free-place
search near the detonation is gamemd's NearbyLocation, not driven: the
test map has no zones).

## 2026-12-20: Delta 6 (Phobos 0.5) shield respawn and pips, randomized anims

**Files:** src/library/delta2shields.cpp (Respawn.Anim=, Respawn.Weapon=,
Shield.Respawn.Anim=/.Weapon=, SelfHealing.EnabledBy=,
Pips.HideIfNoStrength=, BreakAnim=/HitAnim= lists; Enabled_By,
Respawned), src/library/delta6anims.h (new) and delta6anims.cpp
(Read_Anim_List, Read_Anim_Or_List, Pick_Anim, One_Of),
src/library/delta2types.cpp (the warp animations), delta3transports.cpp
(PassengerDeletion.Anim=), delta4autodeath.cpp
(AutoDeath.VanishAnimation=), delta3terrain.cpp (DestroyAnim=);
tests/delta6shields_test.cpp, tests/w13u_healthbar_test.cpp,
tests/delta6random_test.cpp (new).

**What:** a ShieldType's Respawn.Anim= (one at random) and
Respawn.Weapon= (fired at the techno) when the shield respawns, the
warhead's Shield.Respawn.Anim=/.Weapon= over them while its
Shield.Respawn.Duration= runs; SelfHealing.EnabledBy= (BuildingTypes): no
self-healing or respawn while the owner owns none of them;
Pips.HideIfNoStrength=: no bracket for a spent shield, no line of empty
pips on a building. From Delta 6 these animation keys take a list and
play one at random: BreakAnim=, HitAnim=, Shield.BreakAnim=,
Shield.HitAnim=, WarpOut=, WarpIn=, WarpAway=, Chronoshift.WarpOut=/.WarpIn=,
PassengerDeletion.Anim=, AutoDeath.VanishAnimation=, a TerrainType's
DestroyAnim=. Delta 5 and before read one name as before.

**Judgement calls:** Respawn.Weapon= goes off on the shield's next update,
as BreakWeapon= does here. EnabledBy= holds the healing and respawn as an
offline shield is held: the timers run on, so the first update with a
building back heals or respawns. EnabledBy= counts OwnedBuildingTypes.
HideIfNoStrength= also hides a building's empty pips. The random pick
uses the scenario's numbers and takes none for a list of one, so a one-name
key draws as before; an empty value is not given (as the one-name keys).

**Checked:** delta6shields_test (Delta 5: no Respawn.Anim/Weapon; Delta 6:
one of the list, the blast on the next update once, the warhead's for its
duration and the type's after; EnabledBy= with and without the plant for
the respawn and the self-healing), w13u_healthbar_test (HideIfNoStrength:
Delta 5 the bracket, Delta 6 nothing; a building's five empty pips and
none), delta6random_test (the reader in Delta 5 and 6, both of a list in
64 picks, no number for one; WarpAway=, AutoDeath.VanishAnimation=,
HitAnim=, BreakAnim= each playing both), delta2types_test,
delta3terrain_test, delta3transports_test, delta3warp_test, delta3_test,
delta4_test, delta2/3/4shields_test, w13m_teleportwarp_test,
delta6anims_test; native and win32. Library files only: no gamemd object
changes. Not in a game.

**Port:** delta6anims.h's helpers and their uses; the shield fields and
Update_Shield's EnabledBy/Respawned; the two draw returns.

## 2026-12-20: Delta 6 (Phobos 0.5) silent mind clearing, income delay, credits step, offsets, crash spin

**Files:** src/library/delta6control.cpp (Clear_Silent, Free_Controlled,
Mind_Clear_Hushed, Lepton_Offset, Ring_Offset), src/library/delta6credits.cpp
(new: Read_Credits_UI, Credits_Step), src/library/delta6crashspin.cpp (new:
Read_Crash_Spin_Techno, Crash_Spin, Reset_Crash_Spin),
src/library/delta4income.cpp (DisplayIncome.Delay=),
src/library/delta2warheads.cpp and gamma1control.cpp (the frees through
Free_Controlled), src/library/delta6.h, delta6.cpp, library.cpp;
src/capture/capturemanagerunits.cpp (FreeUnit's sound, the ring and the
link offsets), src/super/supereffects.cpp (the Dominator's ring),
src/sidebar/sidebarclass.cpp (TabDataClass::Update's step),
src/foot/footclass.cpp (the crash tumble); tests/delta6combat_test.cpp,
tests/delta3grinder_test.cpp, tests/w15g_tabbar_test.cpp.

**What:** [AudioVisual] RemoveMindControl.Silent= and a warhead's own: a
RemoveMindControl= warhead frees a controlled unit without the
MindClearedSound; [AudioVisual] MindControl.Permanent.ReplaceSilent= (the
warhead's RemoveMindControl.Silent= over it) for a permanent capture taking
a unit from its controller. [AudioVisual] DisplayIncome.Delay= (15): the
income texts' joining window. uimd.ini [Sidebar] CreditsIndicator.MaxStep=
(143, 0 or less no limit) and CreditsIndicator.Smooth= (yes; no steps the
whole gap up to MaxStep=). [AudioVisual] LeptonMindControlOffset= and
MindControlRingOffset=: the default of every TechnoType without its own.
[TechnoType] CrashSpin.Multiplier= (1.0, Locomotor=Fly): the crash tumble's
rocking per frame scaled.

**Judgement calls:** the silence rides a flag set around FreeUnit, which
skips the sound while it is set. The offsets' default applies to a type that
gave its own key in no INI read (the rules, then a map); gamemd's fields
stay as read. The credits step keeps gamemd's at-least-one; Smooth=no never
steps past the money. CrashSpin.Multiplier= scales Phobos' "spin" as the two
rocking rates FootClass's crash draws (what Ares' CrashSpin=no zeroes).

**Checked:** delta6combat_test (Clear_Silent: Delta 5 never, the defaults,
the warhead's both ways, each [AudioVisual] key for its case; a free through
Free_Controlled; the offsets with and without the defaults and a type's own
kept across a second INI; CrashSpin.Multiplier on Fly and not on others),
delta3grinder_test (DisplayIncome.Delay=40 against Delta 5's 15),
w15g_tabbar_test (the steps for Delta 5, the defaults, MaxStep=10 and 0,
Smooth=no near and far, MaxStep=0 with Smooth=no down at once); native and
win32. The VC6 objects of capturemanagerunits, supereffects, sidebarclass and
footclass are function for function the same as HEAD's. The hushed sound is
not heard in a test (no audio). Not in a game.

**Port:** the readers and predicates; the Library::Points checks in
CaptureManagerClass::FreeUnit (the sound), CaptureUnit's ring and the link
drawing, the Dominator's ring, TabDataClass::Update and FootClass's crash.

## 2026-12-20: Delta 6 (Phobos 0.5) guard retry, water sequences, fly wobble, crew escape

**Files:** src/library/delta6guardretry.cpp (new), src/library/delta6escape.cpp
(new), src/library/delta6crashspin.cpp (FlyNoWobbles: Read_Fly_Rules,
Fly_Wobbles), src/library/delta6fixes.cpp (Secondary_Land_Only),
src/library/delta4fixes.cpp (Wet_Sequence asks it), src/library/delta6.h,
delta6.cpp, library.cpp; src/building/buildingmissions.cpp (Mission_Guard's
armed wait), src/locomotion/flylocomotionclass.cpp (Draw_Point),
src/unit/unitdamage.cpp, src/aircraft/aircraftslots.cpp,
src/building/buildingdamage.cpp, src/building/buildingdestroy.cpp
(EjectSurvivors); tests/w18l_buildingmissions_test.cpp,
tests/delta4_test.cpp, tests/w13f_fly_test.cpp,
tests/w11l_occupants_test.cpp, tests/w13a_destory_test.cpp.

**What:** [General] BuildingGuardRetryDelay= and [BuildingType]
GuardRetryDelay= (frames, a number or `low,high`): an armed building on guard
waits that long instead of AARate= minutes plus 0 to 2. [General]
SecondaryFireSequenceLandOnly= (yes): =no turns off 0.4's WetAttack swap for
SecondaryFire / SecondaryProne in water. [AudioVisual] FlyNoWobbles= and
[TechnoType] FlyNoWobbles=: a Locomotor=Fly unit's 20-frame bob off, or on
for an IsDropship=yes one (neither given: gamemd's IsDropship= rule).
[WarheadType] PreventCrewEscape=, PreventPassengerEscape=,
PreventOccupantEscape=: what comes out of the target the warhead destroys.

**Judgement calls:** a range draws from the scenario's numbers (one number
draws nothing). The wobble's "on" for a dropship uses gamemd's own bob (not
landing, not taking off, above its landing altitude). PreventCrewEscape= on a
vehicle sets gamemd's own no-survivors argument, so a hijacker still gets out
as with that argument; on a building it stops EjectSurvivors' survivors but
not its passengers (gamemd's NoCrew stops both, so it is left alone).
PreventPassengerEscape= kills the passengers up front (crediting the
attacker), so neither gamemd's nor Ares' escapes find any; Ares' Hospital or
Armory trainees and tunnel occupants are not passengers here. Occupants are
credited to the attacker (each occupant's RegisterDestruction), then
KillOccupants(nullptr) empties the building (KillOccupants with a killer would
play the killer's AssaultAnim). A building finished by its C4 timer is not
asked (no warhead there).

**Checked:** w18l_buildingmissions_test (Delta 5 AARate's, [General]'s 40, the
type's 10,12 as a draw), delta4_test (Delta 5 and the Delta 6 default keep
WetAttack, =no gamemd's), w13f_fly_test (Delta 5 bobs, [AudioVisual] =yes none,
the type's =no over it, on a dropship too, neither given gamemd's rule),
w11l_occupants_test (the kinds as read; =no keeps the occupants; =yes each
uninitialised and credited to the attacker, the list empty; the crew hold and
its release), w13a_destory_test (EjectSurvivors with the crew held draws
nothing); native and win32. The VC6 objects of buildingmissions,
flylocomotionclass and the four death files are function for function the
same as HEAD's. A vehicle's and an aircraft's whole death (passengers and
crew) is not run in a test; the hooks are a flag and a KillPassengers each.
Not in a game.

**Port:** the readers and predicates; the Library::Points checks in
BuildingClass::Mission_Guard, InfantryClass::PlayAnim's water switch (through
Delta 4), FlyLocomotionClass::Draw_Point, UnitClass::ReceiveDamage (crew flag,
passengers), AircraftClass::ReceiveDamage, BuildingClass::ReceiveDamage
(Begin_Dying / End_Dying) and BuildingClass::EjectSurvivors.

## 2026-12-20: Delta 6 (Phobos 0.5) cloning power, controlled MCV, deploy sound

**Files:** src/library/delta6cloning.cpp (new: Read_Cloning_Techno,
Vat_Clones, Reset_Cloning), src/library/delta6fixes.cpp
(Controlled_MCV_Deploys, Deploy_Sound), src/library/gamma2factories.cpp
(Ares' Cloned asks Vat_Clones), src/library/delta6.h, delta6.cpp,
library.cpp; src/building/buildingkickout.cpp (gamemd's vat loop),
src/techno/technodeploy.cpp (CanDeploySlashUnload),
src/game/uicommands.cpp (Game::DeploySelected's two sounds);
tests/w18l_kickout_test.cpp, tests/gamma2_factories_test.cpp,
tests/w13a_mouseover_test.cpp, tests/w17u_uicommands_test.cpp.

**What:** [BuildingType] Cloning.Powered= (yes): a cloning vat that is not
online (BuildingClass::IsPowerOnline) makes no copy; =no clones whatever the
power. [General] AllowDeployControlledMCV= (no): yes lets a mind-controlled
vehicle deploy into a ConstructionYard= building. [AudioVisual]
DeploySound=: read, so a deploy order (D key, the command bar's button)
plays it as in Tiberian Sun.

**Judgement calls:** Cloning.Powered= defaults to yes as the docs give it,
so Delta 6 vats stop cloning when offline (a change from gamemd unless =no).
"Online" is gamemd's IsPowerOnline (low power for a Powered= building with
Drain, EMP, a building without power, no health). Both cloning loops ask it
(gamemd's for a barracks' soldier, Ares' for its Cloned). Only gamemd's one
refusal of a controlled MCV is lifted; what the deploy then does is gamemd's.
DeploySound= is read with the other [General]/[AudioVisual] fix keys; the
rules' own field stays as gamemd leaves it.

**Checked:** w18l_kickout_test (Delta 6 offline vat no copy; Cloning.Powered=no
a copy), gamma2_factories_test (Gamma 2 alone an offline vat clones; with
Delta 6 none, online again a clone, =no a clone offline),
w13a_mouseover_test (Delta 5 and the Delta 6 default refuse; =yes deploys),
w17u_uicommands_test (the sound chosen; not heard, no audio); native and
win32. The VC6 objects of buildingkickout, technodeploy and uicommands are
function for function the same as HEAD's. Not in a game.

**Port:** the readers and predicates; the Library::Points checks in
BuildingClass::KickOutUnit's vat loop, Gamma 2's Cloned,
TechnoClass::CanDeploySlashUnload and Game::DeploySelected.

## 2026-12-20: Delta 6 (Phobos 0.5) warhead anim ZAdjust, shrapnel on buildings once

**Files:** src/library/delta6animzadjust.cpp (new), src/library/delta6projectiles.cpp
(Read_Projectile_Rules, Shrapnel_Begin, Shrapnel_Hit_Again),
src/library/delta4warheads.cpp (Make_Anim asks the ZAdjust for the warhead
Detonation_Anims is making), src/library/delta6.h, delta6.cpp, library.cpp;
src/bullet/bulletdetonate.cpp (the detonation's animation),
src/bullet/bulletshrapnel.cpp (BulletClass::Shrapnel); tests/w14v_detonate_test.cpp.

**What:** [AudioVisual] WarheadAnimZAdjust= and [WarheadType] AnimZAdjust=
(the warhead's over it): the ZAdjust of a detonation's animation, in place of
gamemd's fixed -15; 0 is the animation type's own ZAdjust=.
[CombatDamage] Shrapnel.IgnoreHitBuildings= and [Projectile]
Shrapnel.IgnoreHitBuildings=: the ShrapnelWeapon's ring scan shoots a building
once, however many of its cells the ring crosses.

**Judgement calls:** the ZAdjust applies to whatever BulletClass::Detonate's
one animation is (AnimList=, the splash list, a critical hit's) and to Delta
4's CreateAll= animations, which take the same -15 in gamemd's place; the
other users of Game::GetExplosionZAdjust (a trigger's explosion, lightning,
Ivan bombs, a falling vehicle, drop pods) keep -15 (no warhead key there in
the docs). The shrapnel list starts at each scan, so a second scan shoots the
building again.

**Checked:** w14v_detonate_test: -15 (gamemd, Delta 5 with the key), [AudioVisual]
-30, the warhead's 0 giving the type's 7, the warhead's -4, and Delta 4's
CreateAll= making both of a two-animation list at -4; a building on both
cells of the ring: two shards (Delta 5), one (Delta 6 with [CombatDamage]
yes, and again on a second scan), two with the projectile's =no; native and
win32. The VC6 objects of bulletdetonate and bulletshrapnel are function for
function the same as HEAD's. Not in a game.

**Port:** the readers and predicates; the Library::Points checks in
BulletClass::Detonate's animation and BulletClass::Shrapnel (the scan's start
and the target test).

## 2026-12-20: Delta 6 (Phobos 0.5) Temporal ratio and bonus

**Files:** src/library/delta6temporal.cpp (new), src/library/delta6.h,
delta6.cpp, library.cpp; src/temporal/temporalclass.cpp (TemporalClass::Update
and GetWarpPerStep); tests/w12u_temporalupdate_test.cpp.

**What:** [CombatDamage] Temporal.ApplyVersus=, Temporal.ApplyMultiplier=
(both no) and a warhead's own (over them). gamemd takes the temporal
weapon's Damage as each step's warp; with the keys the step is worked out as
a hit would be: ApplyMultiplier takes the firer's multipliers as
TechnoClass::Fire does (house and own FirepowerMultiplier, Ares' attached
effects, VeteranCombat, OccupyDamageMultiplier, BunkerDamageMultiplier, the
open-topped multiplier) and divides by the target's armour as
TechnoClass::ReceiveDamage does (house and own ArmorMultiplier, attached
effects, VeteranArmor; at least 1); ApplyVersus takes a crawling soldier's
ProneDamage and the warhead's Verses against the target's Armor=
(GetTotalDamage at distance 0, so the MaxDamage cap too).

**Judgement calls:** gamemd's own order of the factors (firer, prone,
armour, Verses). A step of 0 (Verses 0%) holds the target and never erases
it. Each helper's share in the chain (GetWarpPerStep) is taken with its own
weapon's warhead against the same target. WarpPerStep holds the worked-out
step.

**Checked:** w12u_temporalupdate_test: Delta 5 with the key takes the
Damage; Delta 6 ApplyVersus 50% gives half; both keys 40 x 2 / 4 x 0.5 = 10;
the warhead's no over [CombatDamage]; a helper's share halved too; Verses 0%
no warp; native and win32. The VC6 objects of temporalclass.cpp are function
for function the same as HEAD's. Prone not tested (no infantry fixture
there). Not in a game.

**Port:** Temporal_Step and its readers; the Library::Points checks after
the two WarpPerStep reads in TemporalClass.

## 2026-12-20: Delta 6 (Phobos 0.5) AutoDeath upon ownership change

**Files:** src/library/delta6autodeath.cpp (new), src/library/delta3transports.cpp
(Death_Comes asks the mark; Auto_Death and Death_Due drop it when they act;
Left marks its revert; Forget_Transport drops it), src/library/delta6.h,
delta6.cpp, library.cpp; src/techno/technoclass.cpp (TechnoClass::SetOwningHouse);
tests/delta3transports_test.cpp, tests/w11a_owner_test.cpp.

**What:** [TechnoType] AutoDeath.OnOwnerChange= (no), .HumanToComputer= and
.ComputerToHuman= (OnOwnerChange='s when not given), .IgnoreRevertOnExit=
([CombatDamage] AutoDeath.OnOwnerChange.IgnoreRevertOnExit=, no).
TechnoClass::SetOwningHouse marks an object whose owner changes (after its
same-house return, in the library block beside Ares' slave hand-over);
Delta 3's AutoDeath check takes the mark as one more condition, so it acts
only with AutoDeath.Behavior= set (kill, vanish, sell) at the object's next
update.

**Judgement calls:** human means HouseClass::IsControlledByHuman (the
campaign's IsInPlayerControl too). A human-to-computer change asks
HumanToComputer=, computer-to-human ComputerToHuman=, any other change
OnOwnerChange=. Boarding a Passengers.SyncOwner= transport is a change;
only the owner given back on leaving is left out by IgnoreRevertOnExit=.
The mark stays until AutoDeath acts on it or the object is gone.

**Checked:** delta3transports_test (a fake whose slot 245 asks Delta 6 first,
as the real body does): Delta 5 alive; Delta 6 killed by the C4 warhead at
the next update, once; human-to-computer with HumanToComputer=no alive,
back to human due; OnOwnerChange=no with HumanToComputer=yes due, and
computer-to-human then not; boarding marks both passengers; leaving, the
type's IgnoreRevertOnExit=no is killed and [CombatDamage]'s yes is not.
w11a_owner_test runs gamemd's own TechnoClass::SetOwningHouse body: marked
in Delta 6, not in Delta 5, nothing for the same house. Native and win32.
The VC6 object of technoclass.cpp has every function's bytes the same as
HEAD's; six functions' relocations name VC6's local jump-table labels
($L...) numbered 27 higher, the same tables. Not in a game.

**Port:** the readers, Owner_Changing in the owner change, the mark as an
AutoDeath condition, the revert flag around the synced passenger's owner
coming back.

## 2026-12-20: Delta 6 (Phobos 0.5) open-topped passengers: locomotor hold, own bonus and multiplier

**Files:** src/library/delta6opentopped.cpp (new), src/library/delta3transports.cpp
(Open_Range_Bonus adds, Open_Damage_Multiplier multiplies the passenger's),
src/library/delta6.h, delta6.cpp, library.cpp; src/techno/technofire.cpp
(TechnoClass::GetFireError); tests/delta3transports_test.cpp,
tests/delta3weapons_test.cpp.

**What:** [General] OpenTopped.AllowFiringIfAttackedByLocomotor= (yes) and
the transport's own: with no, a passenger cannot fire out of a vehicle a
locomotor warhead holds (FootClass::IsAttackedByLocomotor; ILLEGAL, beside
Phobos 0.3's AllowFiringIfDeactivated= check). [CombatDamage]
OpenTransport.RangeBonus= (0, cells), OpenTransport.DamageMultiplier= (1.0)
and the passenger type's own: the passenger's bonus and multiplier while in
an open-topped transport, on top of the transport's OpenTopped.RangeBonus=
and .DamageMultiplier= (or the rules' OpenToppedRangeBonus and
OpenToppedDamageMultiplier).

**Judgement calls:** the two multipliers are multiplied together and the
damage is multiplied once by the product (gamemd's one multiply and Ftol in
TechnoClass::Fire; a passenger multiplier of 1.0 leaves gamemd's exact
value). The bonus is where gamemd adds the transport's (TechnoClass::InRange);
the passive target scan takes neither, as the docs' note says. Ares' Temporal
ApplyMultiplier (Delta 6 above) takes the combined multiplier too.

**Checked:** delta3weapons_test through gamemd's GetFireError: held by a
magnetron, Delta 5 fires (0), Delta 6 with the transport's no is illegal
(5), not held fires; delta3transports_test: the transport's no, [General]'s
yes and no, not open-topped; range bonus +2 (the passenger's) and +1
([CombatDamage]'s); multipliers x1.5 and x2 with the rules'; Delta 5 the
rules'. Native and win32. The VC6 objects of technofire.cpp are function for
function the same as HEAD's. Not in a game.

**Port:** the readers; the Delta 6 terms in Delta 3's two helpers; the check
in GetFireError's open-topped block.

## 2026-12-20: Delta 6 (Phobos 0.5) CellSpread cylinder, AffectsAir, AffectsGround

**Files:** src/library/delta6spread.cpp (new), src/library/delta2warheads.cpp
(Reached), src/library/delta6.h, delta6.cpp, library.cpp; src/map/mapclass.cpp
(MapClass::DamageArea); tests/w11a_damage_test.cpp, tests/delta2warheads_test.cpp.

**What:** [WarheadType] CellSpread.Cylinder= (no): every distance in
DamageArea is measured across the ground only (Spread_Height gives 0 for the
height term of the tracker's aircraft, a building's cells and each object,
on both levels of Delta 4's two-level scan), so the reach and the fall-off
are a cylinder's; a building in the blast's own cell is at 0 however high
the blast (gamemd's "less two levels" case is skipped, which would go
negative across the ground). AffectsAir= and AffectsGround= (yes): with no,
DamageArea's damage loop passes over what is more than 208 leptons above the
ground under it (ObjectClass::GetHeight), or at 208 or less. Delta 2's
Reached (the targets of every Phobos warhead effect) takes both: the
cylinder measures at the techno's own height, and the two filters apply to
the spread and to a no-spread warhead's target.

**Judgement calls:** 208 itself is on the ground. The air part of the blast
still needs gamemd's (or Ares' DamageAirThreshold=) "above the ground" test
to list aircraft at all, as the docs' note says. Ares' EMP and Iron Curtain
effects are not filtered, as the docs say.

**Checked:** w11a_damage_test (a blast 300 up, one cell's spread): Delta 5 is
gamemd's sphere (the soldier a cell over at 394 and the aircraft 300 above
both out; the building's own cell at 300 - 200); Delta 6's cylinder reaches
the soldier at 256 and the aircraft at 0, and the building at 0;
AffectsAir=no spares the aircraft, AffectsGround=no all but it; 208 up is
ground, 209 air. delta2warheads_test: Delta 5 a techno 700 straight over is
out of the crit's reach, Delta 6's cylinder reaches it, AffectsGround=no and
AffectsAir=no each leave one. Native and win32. The VC6 object of
mapclass.cpp has every function's bytes the same as HEAD's, DamageArea's
relocations too; SelectDamageAnimation's names the same anonymous-namespace
ComputedLevelHeight under VC6's per-file number, which moves whenever the
file's text does. Not in a game.

**Port:** the reader; Spread_Height in the four height terms (Ftol of the
square root), the high-blast building case skipped for a cylinder,
Spread_Spares in the damage loop after InvisibleInGame; the same two in
Reached.

## 2026-12-20: Delta 6 (Phobos 0.5) warheads that affect only their invoker

**Files:** src/library/delta6invoker.cpp (new), src/library/delta2warheads.cpp
(Reached takes the firer), src/library/delta6.h, delta6.cpp, library.cpp;
src/map/mapclass.cpp (MapClass::DamageArea's damage loop, beside the
AffectsAir/AffectsGround check); tests/w11a_damage_test.cpp,
tests/delta2warheads_test.cpp.

**What:** [WarheadType] AffectsInvokerOnly= (no): the damage and Phobos'
warhead effects reach only the techno that fired it (the damage area's
source); .Reverse= (no): everything but it. .IgnoreInvokerState=
([CombatDamage] AffectsInvokerOnly.IgnoreInvokerState=, yes): with yes the
rule holds when the firer is gone (null) or dead, so the warhead reaches
nothing (Reverse: everything); with no it then reaches as without the key.

**Judgement calls:** Reverse= only works with AffectsInvokerOnly=yes (it is
that key's option). The firer's DamageSelf= and Phobos' AllowDamageOnSelf=
are still asked first, so without either the warhead hurts nobody, as the
docs' hint says. The effects that ApplyPerTargetEffectsOnDetonate=no moves to
the damage follow it, since a passed-over target is never damaged.
Shrapnel.ObeyWarheadTriggerConditions= (the shrapnel's use of these checks)
is not built.

**Checked:** w11a_damage_test: Delta 5 both hit; Delta 6 only the firer;
without DamageSelf nobody; no invoker or a dead one nobody (yes);
[CombatDamage] no: no invoker, both; the warhead's yes over it: nobody;
Reverse all but the firer. delta2warheads_test: a crit's effects only on the
firer, Reverse all but it, Delta 5 the whole spread. Native and win32. The
VC6 object of mapclass.cpp: see the CellSpread entry above (the same check
again). Not in a game.

**Port:** the readers; Invoker_Spares in the damage loop and in Reached.

## 2026-12-20: Delta 6 (Phobos 0.5) shrapnel obeys the warhead's trigger conditions

**Files:** src/library/delta6projectiles.cpp (Read_Projectile_Rules,
Read_Projectile, Shrapnel_Withheld), src/library/delta6.h;
src/bullet/bulletshrapnel.cpp (BulletClass::Shrapnel); tests/w14v_detonate_test.cpp.

**What:** [CombatDamage] Shrapnel.ObeyWarheadTriggerConditions= (yes) and
the projectile's own: before the ShrapnelWeapon's scan, no fragments when
the parent warhead (the bullet's WH) would not affect the techno it hit:
its AffectsBelowPercent=, AffectsAbovePercent=, AffectsVeterancy= (Delta 6's
Warhead_Affects) or AffectsInvokerOnly= with .Reverse= (Invoker_Spares, the
bullet's Owner as the invoker).

**Judgement calls:** the techno hit is the bullet's Target when that is a
techno, else the first object of the bullet's cell (what gamemd's own
shrapnel test looks at). Nothing hit (ground, Shrapnel.AffectsGround=) is
not withheld. Default yes, so in Delta 6 a warhead with those keys now
holds its shrapnel where it would not affect the target.

**Checked:** w14v_detonate_test: AffectsBelowPercent=50% against a techno at
full health: Delta 5 two shards, Delta 6 none, at 40% two; [CombatDamage]
no: two; the projectile's yes over it: none; AffectsInvokerOnly=yes with the
hit not the firer: none. Native and win32. The VC6 objects of
bulletshrapnel.cpp are function for function the same as HEAD's. Not in a
game.

**Port:** the readers and Shrapnel_Withheld, asked in BulletClass::Shrapnel
after the empty-cell/building test and before the scan.

## 2026-12-20: Delta 6 (Phobos 0.5) parasites getting out onto water

**Files:** src/library/delta6parasite.cpp (Read_Parasite_Exit_Rules,
Read_Parasite_Techno, Parasite_Water_Exit), src/library/delta6.h,
library.cpp; src/parasite/parasiteclass.cpp (CanExistOnVictimCell,
ExitCoords); tests/w23u_parasite_test.cpp.

**What:** [General] Parasite.AllowWaterExit= and a TechnoType's own (over
it): yes, the parasite gets out onto water, a beach or rock as a Naval= one
does (the bridge checks are skipped); no, it is checked as one that is not
Naval=, even when it is. Not given anywhere: gamemd's (the type's Naval=).

**Judgement calls:** the key stands in for gamemd's Naval= test in both
places that test the land (the victim's own cell, CanExistOnVictimCell,
and the cell beside it, ExitCoords). ExitUnit's letting go (suppressed by a
SuppressionThreshold=) also asks CanExistOnVictimCell, so the key counts
there too; ExitUnit's Naval= choice of the cell beside, a Naval= one's
water-only victims (CanInfect) and the squid are unchanged. A vehicle owner
still gives up on a cell with terrain.

**Checked:** w23u_parasite_test: [General] no with a Naval= owner, Delta 5
into the water, Delta 6 zero; the type's yes over it with a non-Naval= one:
into the water; the victim's own water cell: yes may stay, no (Naval=) may
not, Delta 5 (Naval=) may. Native and win32. The VC6 objects of
parasiteclass.cpp: 72 functions the same as HEAD's, 1 differing only in an
anonymous-namespace symbol's per-file number (the bytes are the same). Not
in a game.

**Port:** the readers; Parasite_Water_Exit(owner, its Naval=) in place of
the Naval= read in CanExistOnVictimCell and ExitCoords.

## 2026-12-20: Delta 6 (Phobos 0.5) hiding shakes and laser trails

**Files:** src/library/delta6hide.cpp (new), src/library/delta3trails.cpp
(IsHideable=, the draw test), src/library/delta6.h, delta6.cpp,
library.cpp; src/bullet/bulletdetonate.cpp (BulletClass::Detonate's two
shakes); tests/w14l_detonate_test.cpp, tests/delta3trails_test.cpp.

**What:** RA2MD.INI [Phobos] HideShakeEffects= (no): yes, a warhead's
ShakeXlo=/ShakeXhi=/ShakeYlo=/ShakeYhi= leave MapClass's ScreenShakeX/Y
alone. HideLaserTrailEffects= (no): yes, Phobos' laser trails are not
drawn, except those of a LaserTrailType (artmd.ini) with IsHideable=no
(default yes).

**Judgement calls:** the options are read with the rules (Read_General),
as the other [Phobos] options are, so a change shows from the next game.
A hidden trail still moves its last point, so it does not draw one long
segment when shown again. Only the warhead's own shake keys are hidden;
other extensions' shakes (NPExt's WeaponShake, NPSE's FireShake, building
deaths) are theirs. HideLightFlashEffects=, in the same docs section, has
no changelog entry in these docs and is not built.

**Checked:** w14l_detonate_test: HideShakeEffects=yes, Delta 5 shaken,
Delta 6 the words kept, no: shaken. delta3trails_test: two trails, one
IsHideable=no: Delta 6 not hidden four segments, hidden two; Delta 5
hidden four. Native and win32. The VC6 objects of bulletdetonate.cpp are
function for function the same as HEAD's. Not in a game.

**Port:** the two RA2MD.INI reads; Shake_Hidden beside ShakeIsLocal= in
Detonate; Trail_Hidden in the trail's draw test.

## 2026-12-20: Delta 6 (Phobos 0.5) AutoDeath.AllowLimboed

**Files:** src/library/delta6autodeath.cpp (Read_Owner_Death_Rules,
Read_Owner_Death_Techno, Limbo_Death_Held), src/library/delta6.h,
src/library/delta3transports.cpp (Death_Comes);
tests/delta3transports_test.cpp. Also docs/LIBRARIES.md marks the
IgnoreRevertOnExit= row, built earlier today with AutoDeath.OnOwnerChange=.

**What:** [CombatDamage] AutoDeath.AllowLimboed= (yes) and a TechnoType's
own (over it): with no an object in limbo (InLimbo) does not die by
AutoDeath= while it is there. The places that ask for an object in limbo
here are LimboDelivery='s buildings (Delta 3's Limbo_Update, which are
always in limbo, so with no they never auto-die) and any update of an
object out of the map.

**Judgement calls:** the conditions are still worked out while held, so
AfterDelay='s countdown starts and runs and an owner-change mark stays: the
object dies at its first update out of limbo. Delta 4's
TechnosExist.AllowLimboed= (which counts others) is separate and unchanged.

**Checked:** delta3transports_test: not given, in limbo: due; [CombatDamage]
no: held in limbo, due on the map; the type's yes over it: due; the type's
no: held; held in limbo then due once out. Native and win32. No gamemd
file changed. Not in a game.

**Port:** the readers; `due && !Limbo_Death_Held(techno)` at the end of
Death_Comes.

## 2026-12-20: Delta 6 (Phobos 0.5) passengers firing out of a moving transport

**Files:** src/library/delta6opentopped.cpp (Read_Open_Rules,
Read_Open_Techno, Moving_Holds_Fire, Reset_Open), src/library/delta6.h;
src/techno/technofire.cpp (TechnoClass::GetFireError's open-topped block);
tests/delta3weapons_test.cpp.

**What:** [General] OpenTopped.FireWhileMoving= (yes) with the transport
type's own over it, [General] OpenTransport.FireWhileMoving= (yes) with the
passenger type's own over it, and the passenger's weapon's
FireWhileMoving=: a passenger in an open-topped vehicle, soldier or
aircraft fires out while that transport moves only when all three are yes,
else GetFireError answers ILLEGAL. Asking the weapon's key is also the
Phobos 0.5 fix that passengers respect FireWhileMoving=.

**Judgement calls:** "moving" is the transport (a foot) having a
Destination, gamemd's own test for vehicles' FireWhileMoving=; a
BalloonHover transport is not asked its locomotor. No weapon (none to ask)
counts as allowed.

**Checked:** delta3weapons_test: the weapon's no while moving: Delta 5
fires (gamemd), Delta 6 illegal; all yes: fires; the transport's no: illegal
moving, fires standing; [General] OpenTransport no: illegal; the passenger's
yes over it: fires. Native and win32. The VC6 objects of technofire.cpp
are function for function the same as HEAD's. Not in a game.

**Port:** the readers; Moving_Holds_Fire(passenger, weapon) beside
Transport_Holds_Fire and Locomotor_Holds_Fire.

## 2026-12-20: Delta 6 (Phobos 0.5) RevealToAll.Radius

**Files:** src/library/delta6reveal.cpp (new), src/library/delta6.h,
delta6.cpp, library.cpp; src/building/buildingplace.cpp (BuildingClass::
Place), src/display/displayclass.cpp (DisplayClass::UpdateAllSight);
tests/w9l_first_test.cpp.

**What:** [BuildingType] RevealToAll.Radius= (the type's Sight=): the range,
in cells, that another house's RevealToAll=yes building shows the player at
this computer. Both places gamemd shows it pass the radius as
TechnoClass::UpdateSight's range (where gamemd passes 0, meaning Sight=),
and the area redrawn around it is the radius plus 3 (gamemd's
LastSightRange plus 3).

**Judgement calls:** a radius of 0 or below is the type's Sight=
(UpdateSight's own meaning of 0). The sight taken back when the building
dies or leaves the map (slot 291) is LastSightRange, whatever UpdateSight
recorded first, as in gamemd; with the building's own sight recorded
first that is its Sight=, not the radius.

**Checked:** w9l_first_test: Delta 5 range 0, Delta 6 range 9 for the
player. BuildingClass::Place's call (the same expression) is not reached
by a test (w11l_place_test leaves RevealToAll off: no VoxClass entries).
Native and win32. The VC6 objects: buildingplace.cpp 6 functions the same
as HEAD's and 1 with only its local jump-table labels renumbered;
displayclass.cpp 55 the same, and the anonymous-namespace FormatCellTip and
its caller GetCellToolTip differ only in that function's per-file number
(the bytes are the same). Not in a game.

**Port:** the reader; Reveal_Radius as UpdateSight's range at both sites.

## 2026-12-20: Delta 6 (Phobos 0.5) reload speed on promotion

**Files:** src/library/delta6reload.cpp (new), src/library/delta6.h,
delta6.cpp, library.cpp; src/techno/technoclass.cpp
(TechnoClass::StartReloading); tests/technoreload_test.cpp.

**What:** two new ability names for VeteranAbilities= and EliteAbilities=:
RELOAD scales the ordinary reload (Reload= plus ReloadIncrement='s part)
by VeteranReload= ([General], 1.0; the type's own over it); EMPTY_RELOAD
scales the empty clip's reload (EmptyReload=, when not -1) by
VeteranEmptyReload= (the type's own, else [General]'s, which defaults to
[General] VeteranReload=). A veteran uses its veteran list; an elite uses
both lists, as gamemd's abilities add up.

**Judgement calls:** the scaled frames are truncated toward zero. Note the
docs' default chain: a type's VeteranEmptyReload= falls back to [General]
VeteranEmptyReload=, not to the type's own VeteranReload=. The lists are
read again by this library (gamemd's parser passes over unknown names).

**Checked:** technoreload_test: Delta 5 veteran 43 (gamemd); Delta 6 rookie
43, veteran RELOAD at [General] 0.5 21, elite keeps it 21; veteran empty
clip without EMPTY_RELOAD 30; elite EMPTY_RELOAD 15 (VeteranReload='s
0.5), [General] VeteranEmptyReload=2.0 60, the type's 1.5 45, the type's
VeteranReload=3.0 129. Native and win32. The VC6 objects of
technoclass.cpp: 270 functions the same as HEAD's, 6 differing only in
local jump-table label numbers (+10; the bytes are the same). Not in a
game.

**Port:** the readers; Reload_Time after each ReloadTimer.TimeLeft write in
StartReloading.

## 2026-12-20: Delta 6 (Phobos 0.5) Berzerk duration stacking

**Files:** src/library/delta6berzerk.cpp (new), src/library/delta6.h,
delta6.cpp, library.cpp; src/techno/technodeath.cpp (TechnoClass::
ReceiveDamage's Psychedelic= branch); tests/w12u_receivedamage_test.cpp.

**What:** [CombatDamage] Psychedelic.StackingMode= (override) and a
warhead's own over it decide what a Psychedelic=yes hit leaves in
BerzerkDurationLeft against the time still to go: override (gamemd's), the
new duration; setifzero, the new one only when the techno is not berzerk;
min, max; add, subtract; multiply; divide (no change when the new duration
is 0). The damage handed back (the duration) is unchanged.

**Judgement calls:** a techno that is not berzerk takes the new duration in
every mode, since there is nothing to stack with (so subtract on a calm
techno drives it for the new duration). A difference below 0 is 0, which
ends the berzerk at the next update; sums and products are held to INT_MAX.
An unknown mode name keeps the value read before.

**Checked:** w12u_receivedamage_test with 30 frames left and a hit of 20:
Delta 5 (add given) 20; Delta 6 override 20, add 50, the warhead's max over
[CombatDamage]'s add 30, min 20, setifzero kept 30 or set 20 on a calm
techno, subtract 10, multiply 600, divide 1, subtract on a calm techno 20,
an unknown name 20. Native and win32. The VC6 objects of technodeath.cpp
are function for function the same as HEAD's. Not in a game.

**Port:** the readers; BerzerkDurationLeft = Berzerk_Stack(warhead,
Berzerk, BerzerkDurationLeft, duration).

## 2026-12-20: Delta 6 (Phobos 0.5) terrain IsPassable/CanBeBuiltOn defaults

**Files:** src/library/delta6terraindefaults.cpp (new), src/library/
delta3terrain.cpp (Passable_Of, Buildable_Of, Any_Terrain_Rules; Terrain_In
now tests the type; the keys remember whether they were given),
src/library/delta6.h, delta6.cpp, library.cpp; tests/delta3terrain_test.cpp.

**What:** [General] Terrain.IsPassable=, Tibtree.IsPassable=,
Terrain.CanBeBuiltOn=, Tibtree.CanBeBuiltOn= (all no): the values a
TerrainType has when it does not give IsPassable= or CanBeBuiltOn= itself,
the Tibtree.* ones for SpawnsTiberium=yes types (ore trees), the Terrain.*
ones for the rest. Everything Delta 3's keys drive follows (no occupation
bits or passability for a passable one, the move cursor over it, a
building placed over a buildable one that then goes).

**Judgement calls:** the defaults are asked at every lookup rather than
copied into each type when it is read, so it does not matter whether
[General] is read before or after the TerrainTypes. A terrain object
already on the map keeps the occupation bits it marked when it arrived; the
defaults are rules read before a game starts.

**Checked:** delta3terrain_test: Delta 5 with the [General] keys: as
before; Delta 6 Tibtree.IsPassable=yes makes a SpawnsTiberium= tree
passable (no bits marked) but not the oak; Terrain.CanBeBuiltOn=yes lets a
building go over the oak (its bits, Clear_Buildable_Terrain) but not the
tree; a type's own no is kept over the defaults. Native and win32. No
gamemd file changed. Not in a game.

**Port:** the four [General] reads; a type's own key when given, else the
default by SpawnsTiberium=, at each IsPassable=/CanBeBuiltOn= lookup.

## 2026-12-20: Delta 6 (Phobos 0.5) the initial facing of buildings

**Files:** src/library/delta6startfacing.cpp (new), src/library/delta6.h
(also forward-declares DirType), delta6.cpp, library.cpp;
src/house/houseplacing.cpp (HouseClass::Place_Object),
src/building/buildingkickout.cpp (BuildingClass::KickOutUnit's building
placement), src/unit/unittrydeploy.cpp (UnitClass::TryToDeploy);
tests/w19m_houseplace_test.cpp.

**What:** [General] BuildingStartFacing= (0), BuildingStartFacing.Random=
(no), and a BuildingType's StartFacing= and StartFacing.Random= over them:
the facing a building takes in the three places gamemd unlimbos a new one
facing north (a human's placement, a computer's factory placement, a
vehicle deploying into a building). With .Random=yes the direction is drawn
from the global generator (the same on every machine, as placements run in
the event queue).

**Judgement calls:** the value is a direction 0-255 (taken modulo 256), the
convention the same docs give LandingDir= and CreateUnit.Facing=; the docs
only say "integer". A vehicle deploying into a building counts as placing a
new one. Buildings read from a map keep the map's facing; other
north-facing unlimbos (walls, overlays) are not buildings placed by a
player and are left alone.

**Checked:** w19m_houseplace_test through Place_Object: Delta 5 north with
BuildingStartFacing=64; Delta 6 64; the type's StartFacing=416 over it 160;
StartFacing.Random=yes the global generator's draw. The factory and deploy
paths (the same call) are not reached by a test. Native and win32. The VC6
objects: unittrydeploy.cpp the same as HEAD's; buildingkickout.cpp (5) and
houseplacing.cpp (1) differ only in local jump-table label numbers and an
anonymous-namespace symbol's per-file number (the bytes are the same). Not
in a game.

**Port:** the readers; Building_Facing(building, north) as the facing of
the three Unlimbo calls.

## 2026-12-20: Delta 6 (Phobos 0.5) IsALoaner (cargo planes)

**Files:** src/library/delta6loaner.cpp (new), src/library/delta6.h,
delta6.cpp, library.cpp; src/aircraft/aircraftclass.cpp
(AircraftClass::Unlimbo); tests/w9a_unlimbo_test.cpp.

**What:** [AircraftType] IsALoaner= decides the loaner flag (TechnoClass
+0x3D4, named Spawned in this source) when AircraftClass::Unlimbo works it
out; gamemd sets it for an aircraft that is not both Selectable= and
Landable=, or whose first weapon is a Camera=. Not given: gamemd's answer.

**Judgement calls:** the docs' IsALoaner is the flag Unlimbo sets (the only
one it works out), i.e. +0x3D4; the key replaces the answer after gamemd's
own test, so gamemd's earlier use of the flag (a loaner unlimboed inside
the map starts at flight level) still sees its value from before.

**Checked:** w9a_unlimbo_test: Delta 5 IsALoaner=yes on a selectable,
landable plane: not a loaner; Delta 6 yes: a loaner; no on a non-selectable
one: not; not given: gamemd's (a loaner). Native and win32. The VC6
objects of aircraftclass.cpp are function for function the same as HEAD's.
Not in a game.

**Port:** the reader; Loaner(Type, the flag) after Unlimbo's own test.

## 2026-12-20: Delta 6 (Phobos 0.5) AutoRemoveEarliestBeacon

**Files:** src/library/delta6beacons.cpp (new), src/library/delta6.h
(also forward-declares BeaconClass), delta6.cpp, library.cpp;
src/beacon/beaconmanagerclass.cpp (CanPlaceBeacon, PlaceBeacon);
tests/w16a_clicks_test.cpp.

**What:** [General] AutoRemoveEarliestBeacon= (no). Yes: a house whose
three beacon slots are full that places another (PlaceBeacon with no slot,
this computer's own placement) loses its earliest-placed beacon first
(DeleteBeacon by house and slot), and the new one takes that slot;
CanPlaceBeacon says yes so the beacon cursor is offered.

**Judgement calls:** the order is the order PlaceBeacon placed them in,
counted from when the key was read (beacons placed before count as
earliest; a beacon another computer put by slot counts at the time it
arrived). DeleteBeacon by slot sends nothing, so the other computers learn
of the replacement from the new beacon's packet, which carries the slot:
their PlaceBeacon with a slot frees their copy of the old one there
(gamemd's own behaviour), so all copies agree.

**Checked:** w16a_clicks_test TestPlaceBeacon: Delta 5 with the key full
stays full and places nothing; Delta 6 CanPlaceBeacon yes when full, the
fourth replaces slot 0, the fifth slot 1, a beacon put by slot 2 counts as
later so the next replaces slot 0; another house untouched. Native and
win32. The VC6 objects of beaconmanagerclass.cpp are function for
function the same as HEAD's. Not in a game (nor in a network game).

**Port:** the reader; Auto_Remove_Beacon at the top of CanPlaceBeacon;
before PlaceBeacon's full-row return, Earliest_Beacon + DeleteBeacon;
Beacon_Placed after the new beacon is filed.

## 2026-12-21: Delta 6 (Phobos 0.5) Reveal= and CreateGap= warheads by range

**Files:** src/library/delta6gap.cpp (new), src/library/delta6.h,
delta6.cpp, library.cpp, delta1.cpp (Detonated calls Gap_Detonated first);
tests/w11x_map_test.cpp.

**What:** [Warhead] Reveal= (cells): above 0 uncovers that radius around
the impact for the firer's house; below 0 the whole map (MapClass::Reveal).
CreateGap= (cells): above 0 covers that radius again for the player at
this computer when the player is an enemy of the firer (ReshroudArea then
ApplyReshroud, as the ReshroudMapAroundWaypoint action does; skipped when
the player has a spy satellite, as HouseClass::ReshroudMap skips); below 0
every enemy house's whole map (HouseClass::ReshroudMap). Runs wherever
Delta 1's detonation runs (BulletClass::Detonate and the library's own
detonations).

**Judgement calls:** the reveal is RevealArea2 called twice (last argument
off, then on), as gamemd's one-time reveals do (a building's unlimbo, the
trigger reveals, the drop zone); RevealArea2 stops at ten cells, so past
ten the same cells of a circle get RadarClass::RevealFogShroud twice
(RevealArea2's own per-cell call) and RevealArea3 redraws. The shroud is
local, so a reveal shows only for the player at this computer or a house
revealing for it (RadarVisibleTo, AllyReveal), as RevealArea2 decides.
Delta 1's SpySat= and BigGap= keep working (the 0.5 docs no longer name
them and give no migration). The 0.5 fix "positive value of Reveal" is
covered by this range.

**Checked:** w11x_map_test TestWarheadGap: Reveal=3 equals RevealArea2
twice by hand (Delta 5: nothing; another house's: nothing); Reveal=12 from
the tip of the test map uncovers more than 10, including a cell 11.7 away;
Reveal=-1 clears the map for the firer; CreateGap=4 by an enemy equals
ReshroudArea + ApplyReshroud by hand (Delta 5, the player's own, a spy
satellite: nothing); CreateGap=-1 covers the whole map again. Native and
win32. No gamemd file changed. Not in a game.

**Port:** the reader; Gap_Detonated(warhead, coords, firer) at the top of
Delta 1's Detonated.

## 2026-12-21: Delta 6 (Phobos 0.5) three rows noted, nothing to change

**Files:** docs/LIBRARIES.md only.

**What:** three 0.5 fixes to Phobos's own code that the rebuild never had:
the building start facing default (delta6startfacing.cpp asks [General]'s
keys at placement), Parasite.AllowWaterExit read by non-vehicle parasites
(delta6parasite.cpp looks up any kind's own type), and Phobos's
Version.cpp project-file fix (no Phobos DLL here).

**Checked:** read against the code; no build needed.

**Port:** nothing.

## 2026-12-21: Delta 6 (Phobos 0.5) SetRecruitableOnLiberate

**Files:** src/library/delta6liberate.cpp (new), src/library/delta6.h
(also forward-declares TeamTypeClass), delta6.cpp, library.cpp;
src/team/teamtypeclass.cpp (LoadFromINI reads the TeamType's key),
src/team/teamclass.cpp (LiberateMember); tests/teamliberate_test.cpp.

**What:** [General] SetRecruitableOnLiberate= (-1) and a TeamType's own
over it. When a team lets a member go, above 0 makes it recruitable
(FootClass +0x422, RecruitableB, which AddMember overwrote with the team's
AreTeamMembersRecruitable=), 0 makes it not recruitable, below 0 leaves
gamemd's behaviour (the team's value stays).

**Judgement calls:** the change is made after the member is unlinked,
before it is sent to idle mode. The TeamType's key is read with the type
(the AI's teams and the map's); a later INI that names the team without the
key keeps the earlier value, as gamemd's own team keys do. A transient team
type that was never read takes [General]'s.

**Checked:** teamliberate_test: Delta 5 with [General] 1: the team's value
stays; Delta 6 [General] 1: recruitable; the TeamType's 0 over it: not;
not given: unchanged either way. Native and win32. The VC6 objects of
teamclass.cpp and teamtypeclass.cpp are function for function the same as
HEAD's. Not in a game.

**Port:** the readers (the TeamType one at the end of LoadFromINI's key
reads); Liberated(team, member) after LiberateMember unlinks the member.

## 2026-12-21: Delta 6 (Phobos 0.5) beacon hotkey and chat box in single player

**Files:** src/library/delta6single.cpp (new), src/library/delta6.h,
delta6.cpp, library.cpp; src/command/commandkeys.cpp
(BeaconPlacementCommandClass::Execute), src/game/mainloop.cpp
(Game::Message_Input); tests/w19m_commandkeys_test.cpp,
tests/w18a_chat_test.cpp.

**What:** [General] AllowBeaconHotKeyInSinglePlayer= (no): yes, the
PlaceBeacon hotkey toggles the beacon mode in a campaign and a skirmish
(gamemd allows it only in other games). [General]
AllowChatBoxInSinglePlayer= (no): yes, Enter, '\' and Backspace open the
chat line there too; a line sent is shown as the player's own message (the
way a network game shows the sender's line), or with a beacon selected it
becomes the beacon's text.

**Judgement calls:** gamemd sends nothing in a campaign or a skirmish, and
also shows nothing there, so the shown line is this library's: under the
player's house name (what the "From" prompt names), in the player's colour,
for the rules' MessageDelay; LastMessage is kept as in a network game. An
overflowing line shows its front and keeps the rest typed, as in a network
game.

**Checked:** w19m_commandkeys_test: Delta 5 with the key: nothing in modes
0 and 5; Delta 6: the beacon mode toggled off in both. w18a_chat_test:
Delta 5 with the key: Enter opens nothing; Delta 6 in modes 0 and 5: Enter
opens "from me:", the sent "hey" is shown as "me:hey", no packet sent,
LastMessage kept. Native and win32. The VC6 objects: commandkeys.cpp (17)
and mainloop.cpp (2) differ from HEAD's only in an anonymous-namespace
symbol's per-file number and a local label number (the bytes are the
same). Not in a game.

**Port:** the reader; the hotkey's mode test and Message_Input's open test
widened by the switches; before Message_Input's single-player return, the
local message (or beacon text).

## 2026-12-21: Delta 6 (Phobos 0.5) trigger events 2, 53, 54 left unbuilt

**Files:** docs/LIBRARIES.md only.

**What:** the rows "Reactivate unused trigger events 2, 53, and 54" and
its persistent-trigger fix are marked not built. The Phobos docs give the
event numbers only. gamemd already tests 53 (a spy disguised as house
Value) and 54 (a spy disguised as infantry type Value) in
TEventClass::HasOccured and raises both when an Agent= infantry enters a
tagged cell (FootClass's cell entry); event 2 (spied by) is never raised.

**Judgement calls:** without a statement of what Phobos changes, building
it would be guessing; it waits for the intended behaviour (the same as
NPatch Fix 33).

**Checked:** read against the code; no build needed.

**Port:** nothing yet. If Udo's Revenge wants event 2, the natural place
is BuildingClass::Infiltrate raising it on the building's tag.


## 2026-12-21: Delta 6 follows Phobos's development branch; 137 rows added

**Files:** docs/LIBRARIES.md (and the generated docs/HUMAN_CHECKS_ROWS.md).

**What:** the owner asked that Phobos be done to its latest build. The
numbered builds ended at Build 48 (2025-09-08); since then the newest
work is the 0.5 pre-releases and the `develop` branch, whose pages now
carry a 0.6 changelog. Delta 6 now follows the development pages (read
12-21) instead of release-v0.5's. New rows, all planned unless noted:
the 0.6 migration items (4) and changelog (96), the coming 0.4.0.3
maintenance fixes (24; one, "Miners back to work when ore regenerated",
is the 0.5 fix already built and is marked noted), five 0.5 items and
one rename added to the page after 12-19, and eight groups of keys the
development pages document with no changelog item (hotkey on/off
switches, `OpenTopped.FireWhileMoving.BasedOnDestination`,
`HighDeployPriority`/`DeployForbidTypes`, banner positions, more
AttachEffect keys). Four 0.4 fixes Delta 4's list had missed (Stop
command, 2D team arrival distance, stopping above elevated bridges,
voxel projectile palettes) were added to the Delta 4 table.

**Judgement calls:** "latest build" read as the development branch, the
newest code Phobos publishes (its nightly builds); 0.5-alpha3 is a
subset. The 0.4.0.3 fixes go in Delta 6, since they are on the
development branch too; when one is built, whether earlier series get
it follows the usual rule (a crash fix goes into every series).

**Checked:** item-by-item comparison of the development page's 0.5
section against the 12-19 list, a key diff of the release/v0.5 and
development pages, and the GitHub release notes against these rows;
`tools/human_checks.py --check` passes. No code changed.

**Port:** nothing to port yet; Udo's Revenge can use the same row list
to see what Phobos's development line adds.

## 2026-12-21: Delta 6 (Phobos 0.5) AI base construction keys

**Files:** src/library/delta6aibase.cpp (new), delta6.h, delta6.cpp,
library.cpp; src/unit/unittrydeploy.cpp (Mission_Hunt, TryToDeploy),
src/house/housediplomacy.cpp (RestartBaseAtConYard),
src/house/housecomputer.cpp (Become_Computer),
src/trigger/tactiongaps.cpp (SetAutoBaseBuilding),
src/building/buildingkickout.cpp (KickOutBuilding),
src/map/mapplaces.cpp (LayPieces); tests w15u_trydeploy, w18l_kickout,
w11m_mapwalls, w11m_house, w11x_execute, w19m_houseplace.

**What:** the six `[AI]` keys of "AI base construction modification" and
its 0.5-alpha2 fix.
- `AIAutoDeployMCV=no`: in Mission_Hunt, a computer's vehicle that deploys
  into a BuildConst yard hunts as any vehicle (FootClass::Mission_Hunt)
  while its house owns a yard. Ordered deploys are untouched.
- `AISetBaseCenter=no`: in TryToDeploy's computer block, a yard deployed
  while the house already had one does not move the spawn cell, the
  plan's first node or the plan's centre. PlanBaseOnDeploy, the flags and
  SendUnitsToBase still run.
- `AIBiasSpawnCell=yes`: outside a campaign, for a computer house with
  more than one yard (the fix), the base centre goes to the yard nearest
  the house's start position wherever gamemd picks a yard for it: the
  deploy, RestartBaseAtConYard, Become_Computer and trigger action 74. The
  start position is read from ScenarioClass::HouseIndices and the start
  waypoint list, so it survives a saved game.
- `AIForbidConYard=yes`: KickOutBuilding refuses a computer's
  ConstructionYard=yes building (return 0, so UpdateFactory abandons and
  refunds it) and drops its node.
- `AINodeWallsOnly=yes`: LayPieces skips a computer's wall piece in a
  cell with no wall-type node of its plan. The check comes before
  CreateObject, so no object is made and deleted.
- `AICleanWallNode=yes`: KickOutBuilding refuses a computer's wall with no
  ProtectWithWall building of its own within two cells, and drops the
  node.

**Judgement calls:**
- The docs do not say what the AI does after a refused yard; dropping the
  node is what lets it "continue to build other buildings" (otherwise the
  first unbuilt node, the yard, would be rebuilt for ever).
- "Around" for walls is two cells, since gamemd's PlanWallAroundBuilding
  rings sit up to two cells off the foundation.
- A wall piece needs a node exactly at its cell.
- Firestorm walls are left alone.
- The bias applies only to computer houses.
- A start cell drawn at random (a map short of start waypoints) gives no
  bias.

**Checked:** tests in the six files above, native and win32. VC6
byte-match of the six gamemd files: unittrydeploy, housecomputer,
tactiongaps and mapplaces the same; housediplomacy and buildingkickout
differ only in renumbered local labels (the bytes are the same).

**Port:** the hook sites are listed above. Each is one condition at
gamemd's own decision point, so Udo's Revenge can take them as they are.

## 2026-12-21: LIBRARIES row for the Performance world effects

**Files:** docs/LIBRARIES.md. **What:** the Performance table had no row
for `WorldEffects=`, `Weather=` and `Wind=` (built 12-20, entry above);
it now has one, from the 12-20 entry and docs/PLUGINS.md. No code
changed. **Port:** nothing.

## 2026-12-21: Performance: more units at once (UnitLimit=)

**Files:** src/library/performanceunits.cpp (new), performance.h,
performance.cpp (Load_Settings reads the key, Reset puts it back);
src/event/eventclass.h (EventQueue::Add, MegaMissionList's size),
src/event/eventdolist.cpp (the MegaMission orders kept, the ring's
mask), src/tactical/tacticalclass.h and .cpp (TacticalSelectables'
size, AddSelectable, PointerExpired); tests performance_test,
w19n_dolist_test, w19n_megagroup_test, w25a_f1b_events_test; docs
PLUGINS.md ("More units at once"), LIMITS.md, LIBRARIES.md,
tools/setup/README-PLAY.txt.

**What:** the owner asked for more units to be selectable, to take a
command and to move and follow commands at once. RA2MD.INI
`[Performance] UnitLimit=` (4,096; 0 or less: the original's; otherwise
500 to 8,192), in a skirmish or campaign game:
- AddSelectable keeps up to UnitLimit objects on screen (the original's
  500, filled top to bottom as the map is drawn: band boxes, type
  selection and clicks read only that list).
- EventQueue::Add on a full OutList (128) first hands its events to
  DoList, exactly as Game::Process_Events does every frame in these
  games (IsExecuted cleared, appended with the time, taken off), so no
  order is dropped short of DoList's 16,384. The original drops them
  silently: with more than 128 units selected only the first 128 (the
  highest on screen) moved.
- Execute_DoList keeps up to UnitLimit MegaMission orders a house
  carries out in a frame (the original's 256), and Group_MegaMissions
  takes them as one group.
TacticalSelectables and MegaMissionList hold 8,192 in YR OS's own build
(`Library::Points ? 8192 : 500`, `? 0x2000 : 0x100`); PointerExpired
sweeps the entries in use (at least 500), not the whole 8,192. No other
limit stops units moving or following orders together (path searches
are per unit; see docs/LIMITS.md).

**Judgement calls:**
- One key for the three limits, each at least the original's.
- Network games keep 500, 128 and 256: each computer carries out the
  orders it receives, and a peer on the original game would drop what
  this one keeps (a desync). Selection alone would be safe there; it
  stays with the others so the plugin's rule stays "local games only".
- A recording played back keeps its own events (OutList is not handed
  on, as Process_Events does not then).
- Group_MegaMissions is quadratic in the group's size (Redirect and the
  same-cell pass); 4,096 as the default keeps one order's frame short.

**Checked:** performance_test, w19n_dolist_test, w19n_megagroup_test,
w25a_f1b_events_test and 12 tests of events, clicks, selection and the
main loop (w15g_tacticalscan, w12a_veinhole, w15l_displayaction,
w16a_clicks, w18u_typeselect, w20a_nav, w27b10_typeselecting,
w18a_events (native only, as before), w19n_netevents, w17n_mainloop,
w8u_destructor, w8u_misc), native and win32. VC6 byte-match: eventdolist,
tacticalclass, gameoptionsdialog (OutList's Add) and eventclass the same;
netqueue, mainloop, footclick and displayaction differ only in
renumbered local labels (the bytes are the same). Not run in a game: no
band box over 500 units, no order to more than 128 tried.

Also in this commit: docs/STATUS.md lists a planned plugin (the owner,
12-21, to start after Performance and Phobos/Kratos): CnCNet-style
skirmish toggles and drop-downs changing any INI's entries, optionally
over the map's, and the same on the campaign screen for that campaign
only. Nothing of it is built.

**Port:** Udo's Revenge has the same three limits wherever it keeps
gamemd's 500-entry selectables list, its 128-event OutList and its
256-order MegaMission list. The hand-over of a full OutList is the
least invasive part to take: it changes nothing until the list is full.

## 2026-12-21: two more plugins queued (docs only)

**Files:** docs/STATUS.md. **What:** the owner queued, after the game
options plugin, a map size plugin (maps toward 10,000 by 10,000 as
memory allows, the size the player's choice; the height limit's lighting
and drawing faults; a list of theaters per map, each tile and terrain
object with its own theater's palette) and then an images plugin (PNG
and a high-quality animated format instead of palette SHPs, with an
optional second image per sprite as its lighting). A 64-bit build is
under the owner's consideration. Nothing is built. **Port:** nothing yet.

## 2026-12-21: Phobos 0.6 AI.BasePlan.Rebuild=

**Files:** src/library/delta6rebuild.cpp (new), delta6.h/.cpp,
library.cpp, src/base/basenodes.cpp (BaseClass::NextBuildableIndex),
src/house/houseaithink.cpp (HouseClass::AI_RaiseMoney),
tests/w17l_basenodes_test.cpp. **What:** `[AI] AI.BasePlan.Rebuild=`
(yes) and a BuildingType's own key: no, a computer's base plan node whose
building was put down once (BaseNodeClass::Placed) is not built again once
that building is gone. NextBuildableIndex passes such a node over, for
the next node to build and for the node a finished building goes to. The
house's lost-yard check (the first node next to build, units sent to
hunt) keeps gamemd's view through Plain_Next_Buildable_Index, so a lost
yard still sends the computer's units hunting. **Checked:** w17l_basenodes,
w19a_raisemoney, w18m_housebase, delta4 and w11m_house tests native and
win32; basenodes.cpp and houseaithink.cpp byte-match HEAD (14 and 5
functions the same). Not checked in a game. **Port:** the same skip in
NextBuildableIndex with a flag for the lost-yard caller.

## 2026-12-21: terrain lighting joins the images plugin (docs only)

**Files:** docs/STATUS.md. **What:** the owner put the terrain lighting
upgrades into the planned images plugin: 32-bit colour drawing, more light
levels than gamemd's 53 (27 for light whose red, green and blue sum below
2.0; LightConvertClass::InitLightConvert), brightness blended across each
cell instead of one level per cell (IsometricTileTypeClass::DrawCell
takes one row per cell), each setting per map in `[Lighting]` with a rules
default. Nothing is built. **Port:** nothing yet.

## 2026-12-21: Phobos 0.6 no 128-unit limit on an order

**Files:** src/library/delta6orders.cpp (new), delta6.h/.cpp,
library.h/.cpp (Library::Out_List_Full, the dispatcher EventQueue::Add
calls), performance.h/performanceunits.cpp (Hand_Over_Out_List shared;
Mega_Mission_Limit is the room with Delta 6), src/event/eventclass.h,
src/game/mainloop.cpp (Process_Network_Events, before Send_Packets),
src/game/selectgame.cpp and src/mpgamemode/mpcooperativeslots.cpp (a new
game's queues), tests/w19n_netevents_test.cpp, tests/w19n_dolist_test.cpp,
docs/LIMITS.md. **What:** "Removed the 128 techno limit when executing a
command". gamemd's OutList holds 128 events and drops the rest, so an
order to more than 128 units reaches 128. With Delta 6: in a skirmish or
campaign a full OutList goes to DoList at once (as each frame does); in a
network game its events wait in order and are sent before the frame's own
Send_Packets, in further sends of up to 128 the same frame, so all
players run them on the same frame; every MegaMission order of a frame is
carried out (8,192 room, not 256). Not during playback. **Checked:**
w19n_netevents, w19n_dolist, performance, w19n_megagroup, w25a_f1b_events,
w17n_mainloop, w23a_selectgame, w23m_menus, gamma7_tags tests native and
win32 (w18a native); mainloop.cpp, selectgame.cpp, mpcooperativeslots.cpp
and netqueue.cpp byte-match HEAD (label numbers only). Not checked in a
game, nor in a real network game. **Port:** an overflow queue drained
before the frame's send; MegaMissionList's cap lifted.

## 2026-12-21: Phobos 0.6 planning mode limits raised to 256

**Files:** src/library/delta6orders.cpp, delta6.h,
src/planning/planningevents.cpp (Planning::AddOrder),
src/planning/planningtokenclass.cpp (Planning::IsWithinPlannerMaximum),
tests/w17u_planning_test.cpp, tests/w16a_clicks_test.cpp, docs/LIMITS.md.
**What:** "Raised the 16 nodes limit for planning node mode and the 128
total unit limit for a planning order to 256". A path takes 256 nodes
(the frame's MSG:NodeMaximum warning at 255, where gamemd's is at 15);
a house's planned units plus the selection's new ones may be 256. The
planning code has no buffers sized by either number (vectors only).
**Checked:** w17u_planning and w16a_clicks tests native and win32;
planningevents.cpp (label numbers only) and planningtokenclass.cpp
byte-match HEAD. Not checked in a game. **Port:** the two numbers.

## 2026-12-21: 64-bit is Udo's Revenge's, if needed (docs only)

**Files:** docs/STATUS.md (the map size plugin's entry). **What:** the
owner: YR OS stays 32-bit; if a 64-bit game is needed, Udo's Revenge is
the one. Nothing in YR OS changes. What YR OS found when it looked
(12-21), for Udo's Revenge to use or ignore:
- The Linux test build is already x86-64 and runs the game code's tests;
  the Windows game is i386. Eight core files (tactical, events, house,
  swizzle, foot, techno, object, map) compile for x86_64 mingw with no
  errors.
- Movies: binkw32.dll (platform/bink.cpp) is 32-bit only, so a 64-bit
  game needs its own Bink decoder. Blowfish: use the built-in cipher
  (src/library/delta6blowfish.cpp), not blowfish.dll.
- Saves: SwizzleManagerClass uses a pointer's value as its 32-bit ID
  (swizzlemanagerclass.cpp Fetch_Swizzle_ID and the image writers, e.g.
  abstractclass.cpp's Put32 of `this`, techno/radiosave.cpp,
  trigger/triggerimage.h): a table from pointers to 32-bit IDs is needed.
  The save images themselves are written field by field in the 32-bit
  layout, so saves could stay shared between the two builds.
- About 44 casts cut a pointer to 32 bits and 25 make a pointer from an
  int (149 files cast through uintptr_t); about 50 Get/SetWindowLong
  calls want their Ptr forms; dialog code keeps message parameters in
  32-bit ints in places. The AddPlayer event carries a 32-bit pointer at
  +0x07 (event/netqueue.cpp notes it).
- runtime/fpu.h's exact x87 arithmetic already runs on x86-64;
  platform/systemcall.h's stdcall applies to i386 only; inline assembly is
  only in platform/cpu.cpp and runtime/fpu.h (the TEB read).
- The 188 size and offset checks (115 classes) pin save and network
  formats; they stay, with pointers not part of those formats.
- Online play with 32-bit players needs the same lockstep proof the
  original gets: nothing may order game decisions by memory address.
- Big maps: CellClass is 0x148 bytes; about 96 of them are the two
  24-house sensor counters (18 places in the code), about 78 rarely used
  fields, 36 the object header, 28 drawing bookkeeping; a compact cell of
  about 40 bytes is the estimate. **Port:** nothing; reference only.

## 2026-12-21: Phobos 0.6 HealBaseNoScatter=

**Files:** src/library/delta6crate.cpp (new), delta6.h/.cpp, library.cpp,
src/cell/cellcrate.cpp (CellClass::CollectCrate's HealBase case),
tests/w14l_crate_test.cpp. **What:** `[CrateRules] HealBaseNoScatter=`
(yes): the HealBase crate no longer hits full-strength objects for 0
damage (which made units scatter); no keeps gamemd's. **Checked:**
w14l_crate test native and win32; cellcrate.cpp byte-matches HEAD. Not
checked in a game. **Port:** skip ReceiveDamage when the heal is 0 or
more.

## 2026-12-21: the images plugin's lighting settings (docs only)

**Files:** docs/STATUS.md. **What:** the planned images plugin is now
the "Images and lighting plugin": a sprite's lighting is a second image of
its own (the owner: not shared with the sprite's colours); per map
`[Lighting]` settings with rules defaults for the terrain light levels
(gamemd: 53, and 27 for dim light, in LightConvertClass::InitLightConvert;
AlphaLightingRemapClass's table takes up to 256), brightness blended
across cells, 32-bit colour, and the voxel light. Found in YR OS's code
(12-21): gamemd's voxel light in world terms is about (0.201, -0.910,
-0.362), 21 degrees below the horizon, so flat tops get no diffuse light;
technos are lit with diffuse plus specular (SetupVoxelDoubleLighting),
bullets and voxel animations with diffuse only (SetupVoxelSingleLighting).
Nothing is built. **Port:** nothing yet.

## 2026-12-21: Phobos 0.6 no recruiting of crashing or sinking units

**Files:** src/library/delta6recruit.cpp, delta6.h,
src/team/teammembers.cpp (TeamClass::CanAddMember),
src/team/teamtypeclass.cpp (TeamTypeClass::CanRecruitUnit),
src/foot/footclass.cpp (FootClass::CanBeRecruited),
tests/w12t_teammembers_test.cpp, tests/w12t_types_test.cpp,
tests/footwave5b_test.cpp. **What:** a unit that is crashing
(TechnoClass::IsCrashing) or sinking (IsSinking) is refused by all three
of gamemd's recruitment checks with Delta 6. **Checked:** see the commit
(tests native and win32, byte-match of the three files). Not checked in a
game. **Port:** the same test in the three checks.

## 2026-12-21: Phobos 0.6 no firing at a fallen wall's ground

**Files:** src/library/delta6wall.cpp, delta6.h, src/cell/cellclass.cpp
(CellClass::DamageWall), tests/w11a_damage_test.cpp. **What:** with
Delta 6, every wall that goes (DamageWall's last lines) calls
TechnoClass::BecomeUntargetable for its cell, so units aiming at it stop;
gamemd does that only for the cell a DamageArea blast struck. **Checked:**
see the commit (tests native and win32, byte-match of cellclass.cpp). Not
checked in a game. **Port:** the same call at the end of DamageWall.

## 2026-12-21: Phobos 0.6 Deploy key unloads absorbers and tunnels

**Files:** src/library/delta6buildingunload.cpp (new), delta6.h,
src/techno/technodeploy.cpp (TechnoClass::CanDeploySlashUnload),
tests/w13a_mouseover_test.cpp, tests/gamma10_tunnels_test.cpp. **What:**
with Delta 6, CanDeploySlashUnload says yes for a building that is an
absorber (UnitAbsorb=, InfantryAbsorb=) holding passengers, or, with
Gamma 10 too, a tunnel entrance whose network holds anyone; the Deploy key
and the command bar's Deploy button then order it to unload (gamemd: no
for every building). **Checked:** see the commit (tests native and win32,
byte-match of technodeploy.cpp). Not checked in a game. **Port:** the same
test in the building case of CanDeploySlashUnload.

## 2026-12-21: Phobos 0.6 sonic and magnetron wave crash fixes

**Files:** src/library/delta6waves.cpp (new), delta6.h,
src/wave/wavedraw.cpp (the ripple drawers' shared body),
src/wave/waveshape.cpp (PlaceCorners, inside Draw_NonMagnetic and
Draw_Magnetic), src/wave/wavepolygon.cpp (ConvexPolygonSpans,
ScanPolygonEdge), tests/w13u_wavedraw_test.cpp,
tests/w13u_waveshape_test.cpp, tests/w13u_wavepolygon_test.cpp.
**What:** with Delta 6 (1) the ripple's pixel-by-pixel walk keeps three
pixels inside the view, not two: a pixel reads one up to three away, and at
the top row that was before the surface; (2) a wave whose firer is over its
target (no ground distance) is not turned and has no rise, instead of the
0 / 0 that put its corners at -2^31; (3) a polygon edge stops writing rows
at the end of the allocation (height + 200 rows), which a near-upright
wave's outline passed. **Checked:** see the commit (tests native and
win32, byte-match of the three wave files). Not checked in a game.
**Port:** the same three guards.

## 2026-12-21: Phobos 0.6 no deploying on leaving a Tank Bunker

**Files:** src/library/delta6vehicledeploy.cpp, delta6.h,
src/unit/unitunload.cpp (UnitClass::Mission_Unload),
tests/w17a_unload_test.cpp. **What:** with Delta 6, a bunkered vehicle's
unload ends once it has left the bunker (FootClass::Mission_Unload), instead
of going on to deploy, unpack (DeploysInto=) or unload as a harvester.
**Checked:** see the commit (tests native and win32, byte-match of
unitunload.cpp). Not checked in a game. **Port:** the same return after
EmptyBunker.

## 2026-12-21: A plugin guide for players and testers

**Files:** docs/USING_PLUGINS.md (new), README.md, docs/RELEASE_NOTES.md,
tools/release.sh (ships it as PLUGINS.txt in both downloads),
tools/setup/README-PLAY.txt. **What:** a non-programmer's guide to
plugins: they are built into openyr.exe (nothing to download or copy;
Ares.dll, Phobos.dll and Syringe do not load), turning them on with
openyr-libraries.ini next to openyr.exe or -LIBRARY= (Windows hidden
.txt extension, misspelled names skipped silently, read once at start),
every name with the releases it covers, how to tell which a mod needs,
combining families, LiveRules and Performance, and what to report.
**Port:** if Udo's Revenge chooses plugins the same way, the same guide
applies with its own names.

## 2026-12-21: Phobos 0.6 the observer sees every Ivan bomb

**Files:** src/library/delta6fixes.cpp, delta6.h,
src/bomb/bomblistclass.cpp (BombListClass::Update),
tests/w13l_slots2_test.cpp. **What:** with Delta 6, the bomb list's sight
pass marks every bomb seen while the current player is the observer
(Delta 4's Observer_Watching). **Checked:** see the commit (tests native
and win32, byte-match of bomblistclass.cpp). Not checked in a game.
**Port:** the same test in the sight pass.

## 2026-12-21: Phobos 0.6 turrets turn to a new target at once

**Files:** src/library/delta6turretresponse.cpp, delta6.h,
src/library/delta3transports.cpp (the techno-gone note),
src/unit/unitupdate.cpp (UnitClass::UpdateRotation),
tests/w12n_update_test.cpp. **What:** with Delta 6, the idle turret's turn
back (to the body or the destination) is noted per vehicle, and while
that note stands a target is aimed at even though the turret is turning
(+0x6AF set); aiming drops the note, so a turn toward a target is still
finished first. **Checked:** see the commit (tests native and win32,
byte-match of unitupdate.cpp). Not checked in a game. **Port:** the same
note and condition.

## 2026-12-21: Phobos 0.6 Tiberium overrides in map and game mode INIs

**Files:** src/library/delta6tiberium.cpp (new), delta6.h,
src/types/tiberiumclass.cpp (TiberiumClass::Read_All),
tests/w18w_tiberium_test.cpp. **What:** with Delta 6, after the listed
kinds, Read_All loads every existing kind the file does not list from its
section in that file, if present, so a map's or game mode's [Riparius]
override takes. **Checked:** see the commit (tests native and win32,
byte-match of tiberiumclass.cpp). Not checked in a game. **Port:** the same
loop at the end of Read_All.

## 2026-12-21: Phobos 0.6 sell and repair modes always toggle

**Files:** src/library/delta6sell.cpp, delta6.h,
src/display/mousecursor.cpp (DisplayClass::SetSellMode, SetRepairMode),
tests/w9a_small_test.cpp. **What:** with Delta 6, the sell and repair modes
turn on even when HouseClass::OwnedBuildings is 0 (only Insignificant= or
DontScore= buildings, or none). **Checked:** see the commit (tests native
and win32, byte-match of mousecursor.cpp). Not checked in a game.
**Port:** the same condition in both setters.

## 2026-12-21: Release 2026.12.21

**Files:** docs/RELEASE_NOTES.md (the Unreleased section is now
2026.12.21, with the Phobos 0.6 fixes summed up). **What:** the downloads
are built with tools/release.sh 2026.12.21 and published with
tools/publish.sh 2026.12.21; they now carry PLUGINS.txt. **Port:** nothing.
