# Community libraries

Status: design, not started (12-06). The owner's idea: mods made for the
community's extensions (the DLLs loaded into gamemd through Syringe) run on
OpenYR through our own libraries, which read the same INI language and
behave as those extensions did. None of the extensions' code is in them.

## Why

OpenYR's default build is a carbon copy of gamemd, so INI, art, map and
archive mods behave as in the game. Extension DLLs patch gamemd's machine
code at fixed addresses; a rebuilt executable has other code there, so they
cannot attach. Their mods (most large YR mods) need what the DLLs added:
new tags, changed vanilla behavior, raised limits.

## Rules

1. **Clean room.** A library is written from the extension's public
   documentation (ModEnc, the extension's own manual pages) and from its
   observed behavior in game, never from its code: no reading or
   translating its source, no disassembly of its DLL (REA and Ghidra are
   never pointed at one). Copying or translating it would bring its
   authorship and license into OpenYR. Running the original DLL as a black
   box to compare behavior is allowed (see Proof).
2. **The core stays gamemd.** With no library active, OpenYR is the exact
   executable, as now. A library changes nothing unless a mod selects it.
3. **One library per extension version.** A library reproduces one
   release's tag set and behavior (tags changed meaning between releases),
   including that release's own quirks: a mod made for it relies on them.
   Fixes to the extension's quirks follow the FIXES pattern, off by
   default.
4. **Unknown keys do nothing.** Only the active libraries read their tags.
   Any other key is ignored, as gamemd ignores keys it does not know: a
   mod's leftover tags from another extension (an NPatch tag in an Ares
   mod) do nothing, as they did.
5. **Names.** The libraries, their files and the code use OpenYR's own
   names. The extensions' names appear only in this document and in the
   selection table that says which launch setting picks which library.
   (Naming scheme: the owner's decision, open.)

## What a library is

Two parts, both declared in one place per library:

- **Tags:** the keys it reads, per section kind (TechnoTypes, Warheads,
  [General], art sections, maps), each with its parser (the extension's own
  value syntax: lists, booleans, percentages, defaults) and the behavior.
- **Vanilla changes:** what the extension changed without a new tag (it
  reads some vanilla keys its own way, fixes engine bugs by default, raises
  limits). An example from this repository's notes: under Ares,
  `Verses=` is read by the extension, not by gamemd's parser. A mod made
  for the extension depends on these as much as on its tags.

## Engine side

- **Extension points, not patches.** The source is ours: a library attaches
  at named points in the C++ (after a type's Read_INI, before a weapon
  fires, in a warhead's damage, in the sidebar's limits, ...), added one
  at a time as libraries need them, each a plain call that does nothing
  when no library is active.
- **Runtime selection.** `Fixes` is a compile-time switch; libraries are
  chosen per mod at start-up, so each vanilla change is a runtime flag
  (`Library changes`, named like the FIX names). Where an extension's
  change is the same as an existing FIX, the two share the code.
- **Layout untouched.** The game classes keep gamemd's exact layout (field
  offsets, sizes, the statics that alias fields). A library's data lives in
  side tables keyed by the object (one per class: per type, per object),
  never as new fields.
- **Saved games.** With no library active, saves are gamemd's. A library's
  data is written after the vanilla data of the save, in its own block,
  so vanilla readers never see it.
- **INI reading.** A library reads through the same CCINIClass objects as
  the core (the same section cache, inheritance and quirks), after the core
  has read the section, with its own value parsers where the extension's
  syntax differs.
- **Limits.** Limits held in fixed arrays inside a class's layout are
  raised in side tables where the extension raised them, case by case.

## Selecting libraries without changing the mod

Mods already say what they load: the CnCNet client's or the mod's own
launch settings start Syringe with `-i=<dll>` arguments. OpenYR reads those
settings and activates the matching libraries in the same order the DLLs
were loaded (mods often stack two extensions). A small manifest in the mod
folder overrides the detection where it fails. A table in this document
maps each DLL name and version to a library.

## Proof

- **Tag tests:** each tag gets a unit test from its documentation (input
  INI, expected effect), as the converted functions have now.
- **Lockstep against the original:** tools/lockstep.sh extended to play
  the same game twice, once with gamemd plus the real extension DLL under
  Wine (a black box: only its behavior is compared, through the same
  per-frame samples), once with OpenYR plus our library, and print the
  first frame where they part. This is how the documentation's gaps are
  found: expect the first versions to be close, not exact.
- **Mods in game:** the owner's own mods, played side by side.

## Survey first: which tags matter

Measure before building, so the work goes in order of use.

1. **The vanilla key list, exact:** every INI key gamemd reads, taken from
   our own source (the literal names passed to the INI readers in `src`),
   per section kind. Anything else in a mod is an extension's tag or does
   nothing.
2. **The documented tags:** the ModEnc crawl
   (`~/.local/share/localclaude/ModEnc/pages.jsonl`, 3,330 pages fetched
   12-04: 2,794 flag pages, 393 in the "Ares Flags" category, with file,
   value type, default and section kind) and the other extensions' own
   documentation pages (read, not downloaded as files).
3. **The mod corpus:** the INI files (rules, art, AI, sound, the maps'
   embedded INI) of real mods. First the mods already on this machine (the
   owner's installs); then published mods, each download only with the
   owner's OK. For each mod, which extensions it loads (from its launch
   settings).
4. **The table:** `ledger/tags.tsv`, one row per key: section kind, which
   generation reads it (vanilla, which extension and version, or none),
   documentation source, how many mods use it and how often, and its
   status (open, implemented, verified). Keys no generation reads are
   listed too: they are the leftovers that must keep doing nothing.
5. **Build order:** the most used extension first (expected: the one most
   large mods assume as their base), its vanilla changes before its tags
   (they affect every mod made for it), then its tags in order of use.

## Open decisions (the owner's)

- The naming scheme for the libraries and their files.
- Which extension and version comes first, after the survey.
- Whether OpenYR's own new behavior (beyond the extensions) is ever added,
  and if so as libraries of the same kind.
