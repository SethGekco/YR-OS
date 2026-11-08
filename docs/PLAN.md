# Plan

## Method

1. REA decompiles `gamemd-spawn.exe` with Ghidra into `re/decomp`, one
   pseudocode file per function (about 8,950 functions).
2. `tools/ledger.py` lists them all in `ledger/functions.tsv` with a status.
3. Functions are converted to C++ in `src/`, leaves first: a function is
   converted once everything it calls is converted or declared. The ledger's
   `callees` column gives the order.
4. A converted function is checked three ways, each raising its status:
   - `converted`: C++ exists with the `// gamemd 0x…` marker.
   - `compiles`: it is part of the build.
   - `verified`: a test pins its behavior against the executable's. For pure
     functions the test is a table of inputs and the outputs the pseudocode
     gives; for the data layer (archive reader, INI reader, string table)
     the outputs are compared with what the original executable produces on
     the same game files, through a harness that runs the original's own
     code (requires the game files; not part of the automated tests).

## Order of work

1. Runtime and utilities: CRC, random numbers, string helpers, memory and
   list containers the game uses everywhere.
2. Data layer: archive (MIX) reading and name hashing, INI reading, the CSF
   string table, file classes. This is the first slice a mod can observe.
3. Types: the `*TypeClass` hierarchy read from `rulesmd.ini` and `artmd.ini`.
4. Objects and logic: houses, technos, weapons, warheads, damage, movement,
   AI, triggers, superweapons.
5. Presentation: shapes, voxels, palettes, the tactical display, the sidebar,
   sound, video.
6. Platform: windowing, input, networking, on Linux and Windows.

## Decisions so far (2026-11-08)

- The game's wide strings are 16-bit: `WideChar` is `char16_t`, never `wchar_t`.
- Shared aggregates (`CellStruct`, `Point2D`, `ColorStruct`, `Matrix3D`) live in
  `src/core/basicstructures.h` and `src/runtime/structures.h`; their operators
  and helpers are free functions so several converters can add to them.
- Tables the executable carries (CRC, square roots) are generated where they
  can be reproduced exactly, and checked against the executable's bytes once.
- Names and field offsets come from the published YRpp address list
  (`ledger/names.tsv`, 1,705 functions); never its code.
- `ledger/library.tsv` marks 568 functions as C runtime, C++ runtime,
  compiler helpers or thunks. Those are not converted as game code; the 18
  marked `behavior matters` (qsort, bsearch, rand/srand, atof/strtod,
  _controlfp, sprintf) are converted faithfully because a mod can observe
  them.
- Ghidra did not make functions at 403 addresses YRpp names (vtable-only
  virtuals, small getters); a second REA pass with those entry points is owed.
- Minimal class declarations made by different converters for the same class
  (`AbstractClass`, `CellClass` in `src/target/targetclass.h` against
  `src/abstract/`, `src/cell/`) were merged on 2026-11-08; `tools/decls.py`
  now enforces one header per class.
- `AbstractClass::Fetch_ID` (0x410220) is a plain virtual here although the
  executable reaches it through the `IRTTITypeInfo` interface vtable at +0x04;
  the COM-style interface layout is not reproduced.
- Virtuals that exist only in vtables (Ghidra made no function for them, for
  example `CellClass::WhatAmI`) are written inline from the vtable's evidence
  and say so in a comment; they have no pseudocode to convert.
- `tools/frontier.py` lists what is convertible now: every callee converted or
  in the runtime map. Waves take from `ledger/frontier.tsv`, named functions
  first, by class.

## Naming

Ghidra's `FUN_00401000` names are replaced with real names as functions are
understood. A name is recorded in the ledger's `name` column together with
where it came from: the pseudocode itself, a string it uses, or a published
address list. A name is never invented from another engine's source.
