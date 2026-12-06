# Rules for converting a function

The short form of `docs/PLAN.md` for one conversion: read this,
`AGENTS.md` and the function's packet, then convert. `docs/PLAN.md`
records why each rule exists (its "Decisions of wave N" sections); grep it
for a specific question, do not read it whole.

## What to read for a function

`tools/packets.py` writes `re/packets/0x<addr>.md` for every function still
at pseudocode (`re/packets/INDEX.tsv` lists them with size, range, class
guess and shape). A packet has the ledger row, who reaches the function
(calls, pointers, data words, vtable slots with classes), its strings and
globals, the converted functions on either side with their files, the
lines of `src` and YRpp that name its address, the gap runs after it, the
disassembly and the pseudocode. Open the files it points to; grep the rest.

- Source of truth: the pseudocode, and the disassembly where the pseudocode
  is degraded. Never another engine, never OpenTS, OpenRA, Ares, Phobos or
  Vinifera code. Names and struct offsets may come from YRpp
  (`~/Claude/DossierExt/YRpp`), code may not.
- A name comes from YRpp, the vtable slot it fills, its callers, its
  strings, its neighbours (MSVC lays a class's members out together) or its
  behavior; a name chosen by behavior ends in `(?)`.

## The four kinds

- (a) game function: convert it into the file of its class.
- (b) compiler thunk (`jmp` thunk, adjustor `add/sub ecx, N; jmp`, import
  `jmp [IAT]`, lone `ret`): no conversion; `tools/trivial.py` writes its
  `ledger/library.tsv` row. Report any it missed.
- (c) data in `.text` that Ghidra read as code (switch table, bytes after a
  `ret` no jump reaches): report it with the function it belongs to; check
  that function reads it as the executable does.
- (d) part of another function (second entry, shared tail, cut-off chunk):
  report it with that function and add any missing code there.
- Exit routines (`mov ecx, static; jmp destructor`, named only by an `atexit`
  call): the marker goes on the static's definition, below its initializer's,
  as `// gamemd 0x40AFC0 AStarClass::Instance exit routine (?)`; a test
  `static_assert`s the type is not trivially destructible and names the
  address in a `VERIFIES` line (`tests/w25l_exitroutines_test.cpp`).

## A conversion

- Marker `// gamemd 0xADDRESS Class::Method(params)` on the line before the
  definition. Marker names use letters, digits, spaces and
  `_~:<>,*&()[]=!?+-/%^|.` only: a `;` or an apostrophe hides the marker.
- Real names; `// +0xNN` on fields; every quirk kept and commented.
- Carbon copy: faults, overruns and quirks stay as the executable has them.
  A guard, bound or corrected quirk goes under
  `if constexpr (Fixes::Enabled)` beside the executable's path, commented
  `// FIX <Name>:`; `re/briefs/fixrows.py` makes its `docs/FIXES.md` row.
  An overrun C++ cannot reproduce gets a buffer big enough for the longest
  output and a FIX that bounds it. A fix in a shared unmarked helper keeps
  one name. Modelling no mod can see (exceptions, platform shims) is
  commented `Modelling:`.
- Float work that decides an index, count or comparison goes through
  `src/runtime/fpu.h`; `Math::sqrt` chops (0x4CAC40).
- Converted callees are called as C++. Runtime callees are replaced as
  `ledger/library.tsv` says, except rows marked "behavior matters".
- Vtable slots: the converted body; a vtable-only body from the
  disassembly without a marker; or `= 0` with `tests/fakes.h` filled.
- Code no caller reaches is converted as written and tested like the rest.
- A function the ledger does not list (found in a gap run) is converted with
  its marker; the central pass seeds it. Say so in the report.
- Globals: one that `src/game/initialvalues.h` declares
  (`InitialValues::<name>` or `InitialValues::g_<address>`) is bound by
  reference in its class's .cpp, never defined by value; any other is
  defined in its class's own .cpp. Never touch `src/game/initialvalues.*`
  or `tools/initializers.py`.
- Static initializers take their marker on the static's definition.
- Every class is declared once, in its own header; include it. A header
  belongs to the agent the brief names; a function needing another agent's
  member is skipped and reported `NEEDS Class::member (+0xNN)`.
  `python3 tools/decls.py` must print nothing.
- Seams: a callee that cannot be converted yet (a call cycle) is declared and
  defined as the single call `Pending::Call<R>(0xADDRESS, this, args...)`
  under `// pending 0xADDRESS Class::Method(params)`; a callee in another
  agent's header gets a free forwarder `Seam::Class_Method(Class *, ...)` in
  your own `src/pending/seams_*.{h,cpp}`. Never any other body. Before the
  report, grep each seam's address: if it is converted now, call it directly
  and delete the pending line.

## Tests

- `tests/<prefix>_<name>_test.cpp`, the prefix the brief gives. A
  `// VERIFIES 0xADDRESS` line directly before each pinned address, one
  address per line; expected values by hand or from a small Python model
  (say which). Tests check the default build and never run a path where the
  executable faults; a FIX case runs only under Fixes.
- The build is 64-bit: check fields by name, never by the executable's
  offsets. Tests need no game files. Fixed-name files: chdir into the
  test's own `<test>.d` directory. No test binaries in `/tmp` (tmpfs).
- Test a converted body behind a recorder fake by qualified call
  (`t.TechnoClass::IsCloseEnough(...)`). Header lenders use internal linkage
  (`namespace { [[maybe_unused]] bool const X = Lend(); }`), never an inline
  variable.
- Before writing a fixture, look for one: `ls tests/*.h`. The common ones:
  `w10a_world.h` (map, rules, scenario, view), `w11x_world.h`,
  `w11y_common.h`, `w12a_typerules.h`, `fakes.h` (`RetireVehicle`,
  `ZeroCellStart`, `Retire`, `RulesToTheEnd`), `w15u_memstorage.h` (saves),
  `w17s_dialogworld.h` and `w23d_stage.h` (dialogs), `w22w_box.h` (modal
  box), `w21w_fakes.h`, `w22w_userlist.h` (WOL), `w24u_b_standins.h`
  (input manager, scale base), `w24u_paint_standins.h` (WM_PAINT),
  `w24u_mode_standins.h`, `w24m_g1_standins.h` (mouse, font),
  `w24l_standinlocomotor.h`, `w20m_loader.h` (DirectDraw, 640x480 screen),
  `w20r_common.h` (random maps), `w13s_ddraw.h` (DSurface),
  `w18a_sideart.h`, `w18g_layerupdate.h`, `w15g_tabstage.h`,
  `w19a_fogprobe.h`, `w19n_fakechat.h`, `w14a_teamprobe.h`,
  `w15a_launchprobe.h`, `w16m_vqafixture.h`, `w17u_closedseams.h`,
  `w22a_cddialog.h`, `w25f_chronosnapshot.h`, `w25f_mapbuffers.h`,
  `w25w_od_world.h` (OwnerDraw), `w27c2_systems.h` (particle systems: a
  real type, check and delete what was made).
- What the game always has, tests lend; only a case the game cannot reach or
  that reads garbage runs under Fixes.
- Known traps (each cost a wave): type destructors need
  `RulesClass::Instance`; objects start in limbo; stack objects are unlinked
  from their chains before they die; killed animations leave
  `AnimClass::Array`; `DestroyedObjects.Count` is saved and restored; global
  type and house objects are `*new` and never deleted; `rand` is per thread
  (`CRT_srand`); the TechnoClass constructor draws one `Random()`; DSurface
  fills need `DSurface::IsFocused`; WOL procedures call
  `UI::StandardWndProc` first; `Platform_PostMessage` goes to
  `Platform_PostedMessages()`; a test that passes once may still read the
  stack or a null object (the game font, a window rectangle) and crash on
  other runs: run each new test binary ten times before the report. Never
  edit `src/` to try a change (a mutation check): other agents build the same
  tree; compile the changed copy outside `src/` and link it ahead of
  `libopenyr.a`. A packet's disassembly cut off at "... N more
  instructions" goes on in `re/text.dis` (`grep -n "^  5fbab6:"`). Grep
  `docs/PLAN.md` for "For tests" when a test of a new area fails for no
  visible reason.

## Building

- Your own tree only: `cmake -S . -B build-<prefix> -G Ninja` (under
  `systemd-run --user --scope --quiet -p MemoryMax=3G`), compile with
  `flock "$XDG_RUNTIME_DIR/openyr-re-build.lock" systemd-run --user --scope
  --quiet -p MemoryMax=2G cmake --build build-<prefix> -j2`, then
  `ctest --test-dir build-<prefix> --output-on-failure -j4`. Wait for a
  build in the foreground; never end your turn waiting on one.
- A failure in another agent's file: wait and build again; do not fix it.
- Never `tools/ledger.py`, `tools/frontier.py`, `tools/initializers.py`,
  `git add` or `git commit`; never Ghidra, Wine or the game; never kill
  processes. Scratch files go in `/tmp/<prefix>_*`.

## Report

Short: a table of address, name, kind (a to d), file, bytes, pinned; kinds
b, c and d with what each forwards to or belongs to; functions found in
gaps; NEEDS; skipped with reasons; headers created or extended; FIX names;
decisions for `docs/PLAN.md`.
