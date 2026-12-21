# YR OS

An attempt at a carbon copy of the program of Command & Conquer: Red
Alert 2 - Yuri's Revenge (`gamemd.exe`, version 1.001), rebuilt as open
source C++.

**No fixes, no optimizations.** The goal is a program that plays exactly
like the original, its bugs and quirks included, so that every mod made
for the original works the same. The source has fixes too, but only
behind a build switch (`-DOPENYR_FIXES=ON`), and the downloads are built
without them. Besides the plugins below, which are off unless chosen,
the only changes in the downloads make Wine behave like Windows where the
original game trips over the difference (`docs/FIXES.md` lists the fixes,
`src/platform/` the Wine shims).

It plays, but not every part has been checked against the original yet:
`docs/HUMAN_TESTS.md` lists what still needs a person in a game. Anything
that plays differently from the original is a bug here: please open an
issue.

## Downloads

The [Releases](../../releases) page has a Windows build and a Linux build
(the same program, with a Wine launcher). Each has a `README.txt` with
the steps. The Windows build has never been run on real Windows, only
under Wine: reports are very welcome.

### What you need from your own copy of the game

You need your own copy of Red Alert 2 with Yuri's Revenge, updated to
version 1.001 (the CD release with the patch, The First Decade, The
Ultimate Collection on Origin or the EA app, or Steam). This repository
and its downloads contain none of the game's files. YR OS reads these
files from your game folder, the folder with `gamemd.exe` and
`ra2md.mix` in it, and never changes them:

| File | From | What for |
|---|---|---|
| `ra2md.mix` | Yuri's Revenge | **Required.** Yuri's Revenge's rules, art and sounds. |
| `langmd.mix` | Yuri's Revenge | **Required.** Yuri's Revenge's text, voices and interface. |
| `ra2.mix` | Red Alert 2 | **Required.** Red Alert 2's art and sounds, which Yuri's Revenge builds on. |
| `language.mix` | Red Alert 2 | **Required.** Red Alert 2's text and voices. |
| `multi.mix`, `multimd.mix` | both | **Required.** Skirmish and multiplayer maps and their data; the game opens `multi.mix` as it starts. |
| `blowfish.dll` | Red Alert 2 | **Required**, unless the `Delta6` library (Phobos 0.5) is chosen. The game reads its archives' keys through it, as the original does, and stops with an error without it. With `Delta6`, YR OS uses its own copy of the same cipher when the DLL is missing (checked against the DLL's answers). |
| `gamemd.exe` (1.001) | Yuri's Revenge | **For setup only.** `yros-setup` copies the original program's dialogs, icons and text into `openyr.exe` once. YR OS never runs it. |
| `maps01.mix`, `maps02.mix`, `mapsmd03.mix` | both | The campaign maps (Red Alert 2's, then Yuri's Revenge's). |
| `thememd.mix` | Yuri's Revenge | The music. Without it the game plays Red Alert 2's `theme.mix`. |
| `theme.mix` | Red Alert 2 | Red Alert 2's music, used when there is no `thememd.mix`. |
| `movmd03.mix`, `movies01.mix`, `movies02.mix` | both | The movies: the intro, briefings and endings. The game runs without them. |
| `binkw32.dll` | Red Alert 2 | Plays the movies. Without it there are no movies. |
| `expandmd01.mix` | the 1.001 patch | The patch's own data, read when it is there, as the original does. Mods add `expandmdNN.mix`, `ecacheNN.mix` and `elocalNN.mix` files, which are read the same way. |
| `ra2md.csf` | some copies | The text table as a loose file. It is used when it is there; otherwise the one in `langmd.mix` is. |
| The disc | Yuri's Revenge | The game asks for its disc, as the original does. Without one (digital copies have none), mount the stand-in disc image in the Windows download; the Linux launcher makes its own. The stand-in holds none of the disc's contents. |

Loose `.ini`, `.shp`, `.vxl` and other files of a mod in the game folder
are read as the original reads them. The game writes `ra2md.ini` (its
settings), `keyboardmd.ini`, saved games, screenshots and, with `-LOG`,
`debug.log` into the same folder.

## What works and what has been tested

[docs/STATUS.md](docs/STATUS.md) has the details. In short:

- **The whole program is rewritten.** All of the game's own functions
  (19,321, 98% of the program's code) are C++ with a test each. The
  remaining 641 are the compiler's runtime library, which YR OS takes
  from its own compiler. A 30-minute AI skirmish played side by side with
  the original from the same seed ends on the same frame, with the same
  money, objects and random numbers on every frame.
- **Played only under Wine, on one machine.** It has never run on real
  Windows. One person has played it, mostly skirmishes with their own
  mod. Campaigns, long games, LAN games and other mods have had little or
  no play. [docs/HUMAN_TESTS.md](docs/HUMAN_TESTS.md) lists what still
  needs a person.
- **No online play and no extension DLLs.** CnCNet's client, Ares,
  Phobos and other Syringe extensions load DLLs into the original
  program; YR OS cannot load them. The plugins below replace the
  extensions.
- **Plugins are tested one decision at a time, not in games.** None has
  been compared side by side with the real extension.

## Plugins

YR OS has plugins (*libraries* in the code) that reproduce the INI tags
and behavior of community extensions, written from their public
documentation, never from their code. They are built into the game and
off until a game folder turns them on with a file named
`openyr-libraries.ini`:

```ini
[Libraries]
1=Gamma12
2=Delta4
```

| Names | Reproduces | State |
|---|---|---|
| `Alpha1` to `Alpha8` | RockPatch 1.00 to 1.10 | every documented change built but one |
| `Beta1` to `Beta3` | NPatch 1.00, SE and AE | every documented change built |
| `Beta4`, `Beta5` | NPatch Extended, on SE and on AE | 104 of 124 changes built; 20 not built, each with its reason |
| `Beta6` | NPSE 2.0 | 28 of 31 changes built, 3 not built |
| `Gamma1` to `Gamma12`, `Gamma12A` | Ares 0.1 to 3.0p1, Antares | all but 5 changes built |
| `Delta1` to `Delta5` | Phobos 0.1 to 0.4.0.2 | all but 34 changes built |
| `Delta6` | Phobos 0.5, and the fixes of its newer development builds | in progress: 303 of 642 changes built |
| `LiveRules` | YR OS's own: change the mod while a game runs | built |
| `Performance` | YR OS's own, from Udo's Revenge: 21 game speeds, paced drawing; an OpenGL renderer and helper threads; archives kept in memory; a glow on laser beams; picture effects on the graphics card, built in or your own shaders | built (speeds: skirmish and campaign; the renderer and its effects: full screen, run under Wine only; the beam glow not yet seen on a real beam) |

Kratos is planned after Phobos 0.5.

**Players and testers:** [docs/USING_PLUGINS.md](docs/USING_PLUGINS.md)
(`PLUGINS.txt` in each download) explains what plugins are, where they
come from, how to turn them on and which ones a mod needs.
[docs/PLUGINS.md](docs/PLUGINS.md) explains how they work inside and how
to write your own, with a worked example.
[docs/LIBRARIES.md](docs/LIBRARIES.md) lists every change of every plugin
and its state.

## Building

On Linux, with CMake, ninja, Python 3, a C++20 compiler and mingw-w64:

```bash
cmake -S . -B build -G Ninja && ninja -C build && ctest --test-dir build
cmake -S . -B build-win32 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake
ninja -C build-win32 app/openyr.exe
```

The first line builds and runs the tests (they need no game files); the
other two build the game, a 32-bit Windows program. That build is
unoptimized, for the tests and the debugger. To play, build it optimized
(two to three times as fast in a large game; the downloads are built so):

```bash
cmake -S . -B build-win32-opt -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake -DOPENYR_OPTIMIZE=ON
ninja -C build-win32-opt app/openyr.exe
```
 With
`re/gamemd-spawn.exe` (your own copy, never committed) the build links
the original's resources in; without it, `yros-setup` adds them later.
`tools/release.sh` makes the two downloads.

## License

YR OS is free software under the GNU General Public License, version 3
or later ([LICENSE](LICENSE)). It is copyleft: anyone may use, study,
change and share it, but every copy and every changed version they share
must stay under the same license, with its source. Nobody can take a
version of it and make it closed.

YR OS is not made, endorsed or supported by Electronic Arts. Command &
Conquer, Red Alert 2 and Yuri's Revenge are trademarks of Electronic
Arts, which owns the original game, its program and its files. The
license covers this project's own work.

## How it is made

Red Alert 2: Yuri's Revenge, rebuilt as C++ from its own executable.

The game's `gamemd.exe` (the CnCNet `gamemd-spawn.exe` build, 4,813,072 bytes,
SHA-256 `9b26985135bc…`) is taken apart with [REA](https://github.com/morluto/rea/)
driving Ghidra, which writes pseudocode for every function. Each function is
then rewritten as readable C++ here, one by one, until the whole program is
source again. The result requires the original game files (archives, INIs,
art, sound) and is meant to stay open and moddable.

This project starts from nothing. It shares no code with OpenTS, OpenRA,
Ares, Phobos or any other engine project.

## Layout

| Path | What |
|---|---|
| `re/` | REA's output: `re/decomp/functions/0x*.c`, one file per function, indexed by `re/decomp/decompile-index.json`. Not tracked by git; regenerate with the command below. |
| `ledger/functions.tsv` | Every function of the executable with its status: `pseudocode`, `converted`, `compiles`, `verified`. `ledger/SUMMARY.md` has the totals. Both generated by `tools/ledger.py`. |
| `src/` | The C++ translation. Every converted function carries `// gamemd 0xADDRESS` so the ledger can find it. |
| `src/game/initialvalues.{h,cpp}` | Generated by `tools/initializers.py` from the 3,944 C++ static initializers at the start of `.data`: every constant a global starts with (the header), the values the game computes at startup with its own math and the globals whose converted constructor it calls (the .cpp, in the executable's order), each marked with its initializer's address. `ledger/initializers.tsv` lists all of them with what was generated or why not. Regenerate with `tools/initializers.py` (also after converting a constructor or declaring a global by address). |
| `tests/` | Tests that need no game files. |
| `docs/PLAN.md` | How the conversion proceeds and how it is checked. |
| `docs/RULES.md` | The short rules for converting one function (what `docs/PLAN.md` decided, without the history). |
| `tools/packets.py` | Writes `re/packets/0x<addr>.md` for every function still at pseudocode: callers, vtable slots, strings, neighbours, src and YRpp mentions, disassembly and pseudocode, made offline. `re/packets/INDEX.tsv` lists them. |
| `tools/trivial.py` | Adds `ledger/library.tsv` rows for open functions that are a single compiler stub (lone `ret`, `jmp` thunk, adjustor, import jump). |

## Regenerating the pseudocode

```bash
export PATH="$HOME/.npm-global/bin:$PATH" GHIDRA_INSTALL_DIR="$HOME/ghidra_12.1.4_PUBLIC"
cp <game folder>/gamemd-spawn.exe re/
rea decompile-all re/gamemd-spawn.exe --output re/decomp --provider ghidra --format json > re/decompile-all.json
tools/ledger.py
```

The run takes a few minutes and about 3 GB of memory for Ghidra. Never run
it while the game itself is running (check with `pgrep -f '[S]yringe\.exe'`;
a pattern on `gamemd-spawn` would match REA's own command line).

### Functions the first pass misses

Ghidra's auto-analysis makes no function at addresses reached only through
vtables (small virtuals and getters); the published YRpp address list names
403 of them. A second, seeded run adds them:

```bash
tools/seeds.py                                   # names.tsv addresses that are no function yet -> re/seeds.tsv
REA_GHIDRA_SEED_FILE=$PWD/re/seeds.tsv rea decompile-all re/gamemd-spawn.exe \
    --output re/decomp-seeded --provider ghidra --format json > re/decompile-seeded.json
tools/reindex.py --from re/decomp-seeded         # copies the new files into re/decomp and indexes them
tools/ledger.py
```

The seed file changes Ghidra's analysis profile, so the seeded run cannot
resume the first one and is merged instead; `tools/reindex.py --check`
verifies the index against the files. Done 2026-11-08: all 403 gained
pseudocode, plus 2 functions Ghidra found through them (8,987 in all).

YRpp names only the virtuals someone needed. `tools/vtables.py` finds the
rest from the executable itself: it scans `.rdata` and `.data` for runs of
pointers into `.text`, reads the class name from the MSVC RTTI locator before
each vtable, and writes `ledger/vtables.tsv` (one row per slot) and
`ledger/VTABLES.md` (counts; which classes point at code the ledger has no
function for). Function-pointer tables that are not vtables (the C++ static
initializer list at the start of `.data`, callback arrays) count the same
way; import thunks, text that happens to read as an address, and address
lists without code evidence are excluded (the report lists them). `seeds.py`
seeds every vtable target that is no function start and every other table
target inside no function, keeping the earlier seeds, so the same three
commands with `--output re/decomp-seeded2` do the sweep; add `--refresh` to
`reindex.py --from` so that existing functions whose pseudocode the seeded
analysis improved (indirect calls resolved to `FUN_…`) are replaced too.
Done 2026-11-08: 1,042 tables (1,015 vtables with an RTTI name, 914
classes), 10,665 distinct targets, 8,590 of them no function in the ledger;
8,993 seeds in all, every one got pseudocode (5 minutes under a 6 GB cap),
plus 31 functions Ghidra found through them: 8,621 new files, 658 existing
ones refreshed, 17,608 functions in `re/decomp`. The counts in
`ledger/VTABLES.md` are relative to the ledger at the time it was written;
rerun `tools/vtables.py` after `tools/ledger.py` to see what is still missing.

### Code between the functions

After both sweeps, 1,630 runs of `.text` between the ranges of the indexed
functions still held about 456 KB that is not padding: dialog procedures
reached only through a pointer pushed as an immediate, exit routines that
only an `atexit` call names, code no caller reaches, and switch tables.
`tools/gapseeds.py` seeds the 16-byte aligned starts in those runs that are
the target of a pointer (a `push imm32` or `mov reg, imm32` in `.text`, an
aligned word in `.rdata`/`.data`), the first code after the run's padding,
or the first code after a `ret` and padding that no jump targets (MSVC
pads loop heads with 0x90 too, but a loop head is a jump target), skipping
starts whose first four bytes are a `.text` address (a switch table). A new
function ends where the next start of its run becomes visible, so rerun the
steps until the tool finds nothing new (`re/briefs/gaprounds.sh FIRST
LAST` runs rounds into `re/decomp-gaps<N>`, filtered by
`re/briefs/gapround.py`; both are local, under the ignored `re/`).

```bash
tools/gapseeds.py                                # (--list to print the candidates)
REA_GHIDRA_SEED_FILE=$PWD/re/seeds.tsv rea decompile-all re/gamemd-spawn.exe \
    --output re/decomp-gaps2 --provider ghidra --format json > re/decompile-gaps2.json
tools/reindex.py --from re/decomp-gaps2 --refresh
tools/ledger.py
```

Each output directory must be new (REA refuses an existing one without
`--resume`). Before `reindex.py`, compare the new functions with the
existing ones (a new start inside a converted function, a switch table
Ghidra decoded as code, an existing function whose range shrank) and keep
the existing file where the converted code covers the whole range. Done
2026-11-28 in 11 rounds: 2,307 seeds (530 pointer targets, 1,745 run
starts, 32 after a `ret`); round 1 gave 1,663 new functions, of which 32
switch tables and two splits of converted functions were left out, and the
rounds after it 706 more; 2,335 new functions in all, 19,938 in
`re/decomp`. `tools/gapseeds.py --report` then writes `ledger/gaps.tsv` and
`ledger/GAPS.md`: 551 runs and 47 KB are left, mostly switch cases and
blocks of the function each run follows, which its conversion must hold.

The wave 25b agents found 24 more code starts in those runs (functions
reached only from switch cases or from code Ghidra had not made a
function); they were seeded the same way (`re/decomp-hidden1`), 19,961
functions in all.

## Checking against the executable

Some tests take their expected values from the executable's own code, run
under Wine. `tools/oracle/` holds the loaders: each maps
`re/gamemd-spawn.exe` at its fixed base (0x400000; the loader is linked at
0x300000 without relocations, with a zeroed array spanning the
executable's range so nothing Wine allocates can take it), binds its
imports, never runs its entry point, and calls the functions it is asked
to, catching faults.

```bash
tools/oracle/run_xcu.sh      # the static initializers -> tests/w27a_initializers_oracle_test.cpp
tools/oracle/run_xmp.sh      # XMP ExponentMod, FermatTest, IsPrime -> tests/w27a_xmp_oracle_test.cpp
tools/oracle/run_ctor.sh     # constructor and empty initializers -> tests/w27b_ctors_oracle_test.cpp
```

`xcu_oracle.c` runs the constant and computed static initializers in the
`.CRT$XCU` order and dumps what each stores. The x87 control word is
carried from one to the next as in the executable: 0x27F when `_cinit`
starts, then 0xE7F (round toward zero) from the first `_ftol` on, because
the game's `_ftol` (0x7C5F00) loads that word and never restores it. The
generated test compares every stored value with the C++ definition byte
for byte. Done 2026-12-05: 6,005 values from 3,629 initializers, all
equal once `tools/initializers.py` modeled the chop mode.

`ctor_oracle.c` first runs the executable's `_heap_init`, `_mtinit` and
`.CRT$XI` initializers, so `atexit` works, then each constructor or empty
initializer whose global is a plain `Type name;`, and lists every byte of
the writable sections it changed and the function it registered with
`atexit`. The generated test checks each C++ global member by member (the
members found by the headers' `// +0xNN` comments). Done 2026-12-05: 69
constructors and 18 empty initializers, all equal.

The scripts use their own Wine prefix, `~/.wine-openyr-re`, with the null
display driver (Wine 11.23's OpenGL start-up hangs `wineboot` here) and
`winemenubuilder` disabled, so the desktop's file associations and the
game's prefixes are left alone. Never run them while the game runs.
