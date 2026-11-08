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

## Naming

Ghidra's `FUN_00401000` names are replaced with real names as functions are
understood. A name is recorded in the ledger's `name` column together with
where it came from: the pseudocode itself, a string it uses, or a published
address list. A name is never invented from another engine's source.
