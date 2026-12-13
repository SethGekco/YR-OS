# Community libraries

Status: Alpha 1 (RockPatch 1.00 to 1.04c) built 12-12, every change its help documents (the 1.03 palettes built 12-12 from the 1.07 help's feat.htm line; the black-box questions are in its table); version survey done for all six families and Phobos (12-06). The owner's idea: mods made for the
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
   box to compare behavior is allowed (see Proof). Documentation that was
   itself made from an extension's code is code for this rule: the
   vera20k project's NPatch and Ares pages (written from disassembly) and
   ModEnc's "Ares Developer Scrapbook" and "Contributing to Ares" (code
   excerpts) are not sources.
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

## Families and series (the owner's list, 12-06)

Extensions changed tags between releases, sometimes for the better, so
later mods want the newest release and older mods still need the release
they were made for. Each family is therefore split into **series**: a
series is a run of releases in which no tag changes meaning or goes away;
the library for a series reproduces its latest release. A release that
changes or removes a tag starts the next series. Added tags do not split a
series (older mods never use them).

- **RockPatch:** all releases, in series as above.
- **NPatch:** a successor to RockPatch, but its own family.
- **Ares and Antares:** one family, called Ares for now (their tags are
  generally the same); split later only if a mod needs it.
- **Kratos:** its own family.
- **Phobos:** its own family (often loaded together with Ares).
- Oddities to remember: the YR aggressive stance DLL, and YR Dynamic Patch
  (OpenYR may get a patch of its own kind later).

### Survey results (12-06)

From documentation and release notes only (ModEnc, the extensions' own
manuals, migration guides and release pages). The full notes, with
sources, are local: `re/survey/` (gitignored). Strict series follow the
rule above; practical ones merge what no mod is known to need apart.

| Family | Releases found | Series | Build first |
|---|---|---|---|
| RockPatch (exe patch, 2005-07) | 1.00 to 1.10 #0036 (2007-06); CE is internally 1.09 (builds 0030-0055, 2007), CE74 a branch; releases checked from the installers' own help | 8 from the help files: RP-1 1.00-1.04c; RP-2 1.05-1.05c (Spyplane renamed SpyPlane); RP-3 1.06; RP-4 1.07-1.07b ([SpecialColors] removed); RP-5 1.08 (InfDeath lists removed, Dom* keys renamed); RP-6 1.08 SE; RP-7 CE + CE74 (32 renames); RP-8 1.10 (FourthPowerPlant, SovietAdvancedPower dropped) | after the corpus |
| NPatch (exe patch) | VK's 1.00 (2007-07), SE #0020-#0022 (2007-09 to 2008-01), AE #0011 (2008-01); NPExt (2011) and NPSE 2.0 (active) are later lines VK's files never mention | VK: NP-1 1.00, NP-2 SE ([MenuColors] deprecated), NP-3 AE (Fourth* keys move to side sections); NPExt, NPSE 2.0: need their manuals | after the corpus |
| Ares (incl. Antares) | 25: 0.1 (2010) to 3.0p1 (2022), each release's own documentation checked | 12 strict, confirmed release by release: A1 0.1-0.1p1, A2 0.2-0.2p2, A3 0.3, A4 0.4, A5 0.5, A6 0.6-0.8, A7 0.9-0.B, A8 0.C-0.Cp1, A9 0.D-0.Dp1, A10 0.E-1.0p1, A11 2.0-2.0p1, A12 3.0-3.0p1 (11 without the 0.3 parser rewrite; 16 counting the migration guide's behavior-only changes); Antares = A12 with its own changes off by default | A12 (3.0p1): CnCNet's YR client ships it, most current mods target it |
| Kratos | DP builds (~2022, no notes), Lite v0.1-v0.43 (2022-23), KratosPP v0.1-v0.2.4 (2024-26) | ~19 strict (renames in most releases); practical: Lite v0.43 and KratosPP v0.2.4 | KratosPP v0.2.4 |
| YR aggressive stance | 2: 2025-01, v1.1 2025-02 | one (v1.1): a hotkey command, no INI tags | small, any time |
| YR Dynamic Patch | 3: 1.0 (2021), 2.0 beta, 2.1 alpha (2022) | DP-1 `Script=`, DP-2 `Scripts=` | a mod's behavior is C# it ships, run by the patcher: support means hosting such scripts, our own kind (open) |
| Phobos (Syringe DLL, often with Ares) | 13 stable: 0.1 (2021) to 0.4.0.2 (2026-01); 0.5 in pre-release; 42 numbered dev builds (0.4 came from about build 45, builds 46-48 lead to 0.5) | 7 strict: 0.1.x, 0.2.x, 0.3.x, 0.4-0.4.0.1, 0.4.0.2 (elite units no longer scatter), 0.5, 0.6; practical: 0.3.0.1, 0.4.0.2, 0.5 with switches for the dev builds between | 0.5 set to behave as dev build 48: the owner's install runs build 48, so it can be compared side by side at once |

Ares tags, exact from each release's documentation (section and key):
151 at 0.1, 369 at 0.2, 533 at 0.7, 730 at 0.E to 1.0p1, 787 at 2.0, 828
at 3.0; across the releases 41 removed, 18 renamed, 60 redefined, 49
defaults changed (`re/survey/ares-tags-by-release.tsv`). The release's
Ares.dll hash names it exactly (`re/survey/downloads/ares-hashes.tsv`);
ares.mix is shared by several releases.
Phobos keys (lower bounds, from each documentation version): 340 at 0.3,
842 at 0.4, 1,261 at build 48, 1,586 on the 0.5 branch; of 0.4.0.2's 846,
830 keep their names in 0.5 and 12 more are renames 0.5 still reads.

Detection, beyond the launch settings:

- RockPatch and NPatch change the executable itself and leave no `-i=`;
  they are found by the executable's hash: their installers carry NSIS
  VPatch data against the stock gamemd.exe 1.001, applied here by our own
  applier (nothing downloaded was run, no patched file kept), giving 35
  distinct hashes for RockPatch 1.02 to 1.10 #0036 and VK's NPatch builds
  (`re/survey/rp-np-exe-hashes.tsv`). Otherwise by tag fingerprints.
- Antares logs itself in `syringe.log` as "Applying Ares 3.0p1": only the
  DLL's name (`Antares.dll`, no `.inj`) tells it apart.
- Phobos names its version in the game's `debug.log`, not in
  `syringe.log`; a `-b=<N>` launch argument names a dev build.
- Tag fingerprints bracket a version: the newest tag a mod uses gives the
  earliest release, a tag removed later the latest (e.g. Ares
  `Deliver.Buildups` means 0.C or older, `KeepAlive` 3.0 or newer; Kratos
  `Destory` means before Lite v0.13). The survey files list them.

After these families: the owner's next step is a new engine of our own.
OpenYR and its libraries are then left as they are, changed only for a
bug someone reports or the new engine's testing finds.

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
maps each DLL name and version to a library. Extensions that patch the
executable instead (RockPatch, NPatch) appear in no launch setting: the
mod's tags pick them (see Survey results).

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

## Names and order (12-12)

The owner asked (12-12) for the libraries in the order the community
made the extensions, RockPatch's first series first, with a sensible
default for the names. The default, until the owner picks another: a
Greek letter per family in that order, and the series number.

| Family | Name | First library |
|---|---|---|
| RockPatch (2005) | Alpha | Alpha 1 = RP-1, RockPatch 1.00 to 1.04c |
| NPatch (2007) | Beta | Beta 1 = NP-1, Beta 2 = NP-2, Beta 3 = NP-3 |
| Ares and Antares (2010) | Gamma | Gamma 1 = A1 |
| Phobos (2021) | Delta | Delta 1 = 0.1.x |
| Kratos (2022) | Epsilon | Epsilon 1 |

In code: `Library::Id::Alpha1` (and on: Alpha2 to Alpha8, then Beta1 to
Beta3, then Gamma1), sources `src/library/alpha1*.cpp` (alpha2* to
alpha8*, beta1* to beta3*, gamma1*). The
extensions' names stay in this document and the selection table only.

### The engine side as built

- `src/library/library.h`: the ids, `Library::Active(id)`, selection
  (`Select`, `Clear`), and `Library::Points`, the build switch for the
  extension points (on in OpenYR's builds; the VC6 copy resolves it to
  false as it does `Fixes::Enabled`, so byte matching never sees them).
- An extension point is
  `if constexpr (Library::Points) { if (Library::Active(...)) ... }`
  around the library's change, next to the executable's own path; with
  no library selected the game is gamemd.
- Selection at start-up (WinMain, before the game's own command line):
  the manifest in the game folder (`openyr-libraries.ini`, `[Libraries]`
  `1=Alpha1`, ...), then the command line (`-LIBRARY=Alpha1`, several
  allowed, in order). The executable-hash detection of the patched games
  (re/survey's 35 hashes) and the `-i=` launch settings come next.
- Reading: `Library::Read_General` after RulesClass::Read_General; each
  chosen library reads its own keys from the same INI.
- Checked 12-12: with the extension points the VC6 copy of the hooked
  functions is unchanged. Every function the whole-tree run compared in a
  hooked file is compared again with the same verdict (build-vc6-lib8);
  check_body had refused `if constexpr (Library::Points)` before
  resolve_fixes saw it, dropping four functions silently, until it was
  taught the name. tests/library_test and each hooked function's own
  test cover the library.

### Alpha 1 (RockPatch 1.00 to 1.04c)

What the series reproduces, from RockPatch's own help pages (the
installers' help, 1.06 to 1.10; 1.04c's installer has none) and the
survey table. The latest release of the series is 1.04c, whose CellSpread
and Sight cap of 11 is gamemd's own, so the cap changes of 1.01 and 1.04
are not part of it.

| Change | Kind | State |
|---|---|---|
| InfDeath=10 no longer also plays 9's animation (1.01b), InfDeaths below 9 no longer mutate (1.04) | RockPatch's own bugs, fixed: at 1.04c the same as gamemd | nothing to do |
| `[General] LoadSpecialYuriUI=yes`: sidec03.mix for Yuri, its own sidebar files (bkgdlgy.shp, bkgdmdy.shp, bkgdsmy.shp, radary.shp, uibkgdy.pal, radaryuri.pal) (1.01) | tag | built 12-12: Yuri's side keeps side 2 for its archives (SIDEC03MD.MIX, SIDEC03.MIX, which must exist, SIDENC03.MIX) and colour; gamemd already loads the Y file names for Yuri. A model of the help's words; the black-box comparison is open |
| `[NewInfDeaths]` (InfDeath 101 on) and `[NewInfMutations]` (InfDeath 11 on, `[General] AnimToInfantry=`, art `MakeInfantry=`) (1.00) | tags | built 12-12: InfDeath 100 + n plays [NewInfDeaths] n as InfDeath 3 plays InfantryExplode; 11 to 99 mutate as 9 does into [NewInfMutations] n (10 stays the brute, as 1.01b fixed it); at the death switch, after the paradrop, laser-fence, DeathAnims and NotHuman paths. Open for the black-box check: whether the in-air immunity of InfDeath 9 covers the new mutations (modelled: no), and whether a new death's animation takes the killer's house (modelled: no) |
| `-LOG`: the debug log written to DEBUG.txt (1.04) | command line | built 12-12: with the library chosen, an argument holding `-LOG` (any case) makes DEBUG.txt in the game folder (new each run) and installs it as Debug::LogSink, so the game's own debug prints (gamemd's lone-ret 0x4068E0, 575 calls kept in src) are written; a tool's OPENYR_LOG sink wins. Which prints a converted function dropped is the tree's open gap, not the library's |
| Desert and Urban random maps (1.01) | vanilla change | built 12-12: the random map dialog's theater list (Init_Dialog 0x596E50) offers the first four theaters, temperate, snow, urban and desert, where gamemd offers two; the help names no tag for 1.01 (PlaceUrbanAreas is 1.07). Generation needs no change: gamemd's off-temperate path (the snow ambient lists, the rock patches, the town names from 0) already takes any theater past 0. Open for the black-box check: whether 1.04c's Random settings draw urban and desert (modelled: no, gamemd's 0 or 1), its own ambient light for them (modelled: snow's), and whether the stock urbanmd.ini and desertmd.ini give every tile set the generator reads |
| `[General] NewPlayableCountries`, more than 80 playable countries (1.02) | tag, limit | built 12-12: countries past index 9 (Multiplay=yes, a UIName) are offered (FillSideCombo) and kept (SelectedSide, up to the country count); Random draws 0 to 9 + NewPlayableCountries (0 at least; SetSide and Random_Side); the new country's status text STT:Countryn, flag cn_flag.pcx (loaded on first use), loading screen cn_ls.shp with cn_ls.pal, and texts Name:Countryn, Name:CountrynSW, LoadBrief:Countryn. Not done: the WOL lobby list (gamemd's own shows only 0 to 8). 1.05's taunts: Alpha 2. Open: how 1.04c treated a negative count (1.07 fixed it) |
| `[SpecialColors]`, weapon `UseSpecialColor` (radiation beam colours) (1.03) | tags | built 12-12: `n=r,g,b`; a weapon's UseSpecialColor=n (read at the end of LoadFromINI, kept by the weapon's ID) recolours the RadBeam its IsRadBeam fire makes; 0 or a number the list lacks keeps gamemd's colour. Open: 1.04c's chrono beams were green (RockPatch's own bug, fixed in 1.05), condition unknown, not reproduced Series 1 to 3 only: 1.07 removed it (Alpha 4) |
| Extra palettes without a limit: "Have infinite extra palettes for buildings, infantry and animations" (1.03; the 1.07 help's feat.htm) | limit | built 12-12 (TechnoTypeClass::Load): gamemd already reads art `Palette=` for every techno type (`<name>` + the theater's extension + `.PAL`, one drawer per colour scheme, so house colours still remap; a building's animations take its drawer) but ends the game when a second name is in use ("You have violated the limit of having only one extra building palette"); in every series the limit is not kept. Animations had no `Palette=` until 1.07 (Alpha 4): "animations" read as the buildings' own |
| `[General] Spyplane`, `SpyplanesNum` (this spelling until 1.05) (1.04) | tags | built 12-12: the spy plane superweapon sends SpyplanesNum planes (default: one per Allied paradrop entry, as gamemd) of type Spyplane (default SPYP); gamemd's checks (a cell on the map, the Allied paradrop counts equal) kept. INI keys are case-sensitive (CRC of the bytes; tested), so the 1.05 spelling is not read. Open for the black-box check: whether the paradrop-count check still applies with SpyplanesNum set |
| `[MenuColors]`, `[Colors] ThirdLoad` (1.04) | tags | [MenuColors] built 12-12: `1=` to `8=` "r,g,b" rewrite the first eight of gamemd's colour table 0x8316A8 (data the executable can write: VC6 puts string constants there, the strings at 0x830990 lie below it), which the skirmish, LAN, modem and WOL colour boxes and player lists all read (our four copies of it merged into GDlgSupp::ColorValues for this). ThirdLoad built 12-12: gamemd already makes a scheme of every [Colors] key, so ThirdLoad= needs no reading; for side 2 the loading screen's text (GetSideScheme, GetLocalScheme, the draw's inline copy) takes the one-shade "ThirdLoad" scheme where gamemd takes SovietLoad, and SovietLoad without one (modelled) |
| `Type=NewParaDrop` with `ParaDropInf`, `ParaDropNum`, `ParaDropPlane` (1.04b) | tags | built 12-12: a superweapon with Type=NewParaDrop (any case; read at the end of LoadFromINI, kept by its ID; a later Type= of a kind ends it, a missing key keeps its value) drops its own infantry list (names that make no type passed over) with its numbers from its own plane (PDPLANE by default) as gamemd's American paradrop does: the dry cell near a water target, nothing when the lists' lengths differ, the American paradrop's ready line and the player's Unready. gamemd reads the type as none (-1), so its AI never fires one (AITargetingType is 1.06) and a click fires the first superweapon with the clone's Action=, as for any superweapon. Open for the black-box check: which Action 1.04b gave a clone (custom actions such as NewPara are 1.05), and whether its AI fired one. Also 12-12: a later INI without UseSpecialColor= keeps the weapon's number (it had reset it to 0) |
| Building theater images with any first letter (1.04b) | vanilla change | built 12-12: in ImageName_SetTheaterLetter (0x5F96B0, the buildings', animations' and overlays' shared rename) any first character passes; the second letter must still be A or T. Open for the black-box check: whether animations and overlays change too (modelled: yes, the shared function) and whether ObjectTypeClass's inlined copy does (modelled: no) |

### Alpha 2 (RockPatch 1.05 to 1.05c)

Alpha 2 keeps every change of Alpha 1 (the table above) and adds the
series' own, from the 1.06 help (the earliest; its feature list names
the version of each change). One RockPatch series is chosen at a time:
`Library::Alpha_Series()` answers 1 or 2, and each change asks for the
series it lived in (choosing Alpha2 replaces Alpha1 where it stood).

| Change | Kind | State |
|---|---|---|
| `[General] SpyPlane`, `SpyPlanesNum`, Alpha 1's keys respelt (1.05) | tags | built 12-12: Alpha 2 reads the new spelling only (the keys are case-sensitive) |
| InfantryType `IsCow`, `IsDesolator`; UnitType `IsIFV`, `VoiceIFVRepair` (1.05) | tags | built 12-12: each stands beside gamemd's check of the type's name (COW: wanders off half the time; DESO: an AreaFire deploy weapon waits the Deploy frames plus one; FV: the turret keys NormalTurretIndex= and the rest, the repair voice); a type's VoiceIFVRepair is its own repair voice, the rules' without one. Kept by kind and ID. Open for the black-box check: whether the named types (COW, DESO, FV) keep their ways without the keys (modelled: yes) |
| Superweapon `EvaReady`, `EvaActivated` (Dominator clones only), `EvaDetected` (1.05) | tags | built 12-12 for the clones there are (Alpha 1's paradrops): a clone's EvaReady replaces its ready line (charged, and after a launch), its EvaDetected the line when another house places its building (gamemd has lines only for the first ten superweapons by index). Kept by ID; a later read keeps a missing key. EvaActivated is the Dominator clones' activated line; nuke clones (1.05b) take EvaReady and EvaDetected |
| `[MousePointers]` and custom `Action=` names (1.05; one working custom action until 1.06) | tags | built 12-12: the first entry is the action 73 with the cursor 86 (gamemd has 73 and 86); Action= reads its name in any case. The cursor shows its StartFrame only, centred, also over the minimap (the help: no animation, no minimap pointers), and the click fires the first superweapon with the action, as gamemd's own. Open for the black-box check: which entry worked at 1.05 (modelled: the first; the others read as None) |
| `Type=NewDominator` with the 14 `Dom*` keys (1.05) | tags | built 12-12: a clone launches as the Psychic Dominator (its radar event, activate sound and lines) with its own keys in place of the rules' [General] Dominator ones (put into the rules only around PsyDom's start and frame, then the rules' own back) and of the map's [Lighting] Dominator ones (each reader of them); it waits out a Dominator's run as the original does. A key missing takes the original's value (modelled: the help asks for all of them), DomGround and DomLevel 0 (the help); its lines are the Psychic Dominator's unless the Eva keys say others (modelled). Open: a game saved during a clone's run loads with the original's values; what 1.06 fixed in "the modified Psychic Dominator code" |
| `Type=NewNuke` with `ActivateSound`, `TakeOff`, `Projectile`, `FirstAnim`, `Payload`, `PsiWarning`, `ScreenFlash`, `Warhead` (1.05b) | tags | built 12-12: a clone launches as the nuclear missile from the first silo type for it (NukeSilo=yes, the clone its SuperWeapon or SuperWeapon2), the silo told the clone's index (gamemd tells it the kind and reads that as an index: the original's 0, so the original wants index 0); its missile is the clone's weapon on its Projectile under its PsiWarning with its TakeOff, turns over into its Payload with its Warhead, and comes down as the nuke's whatever the warhead's name (gamemd asks for the name NUKE), its flash only with ScreenFlash, its FirstAnim waited for. A one-time clone falls as the original's, its Payload with its Warhead. A key missing takes the original's (modelled): the rules' DigSound (gamemd's launch sound) and NukeTakeOff, the weapon's projectile, PSIWARN, NukePayload, the payload's warhead, NUKEBALL, a flash. Its lines are the nuclear missile's unless EvaReady or EvaDetected say others; the AI does not fire clones (1.06). Modelled: the turnover height is the missile's own projectile's. Open: missiles in flight in a saved game are no longer the clone's; a clone listed first (index 0) is also what the original's silo fires |
| `[Sides] FourthSide`, `[General] FourthPowerPlant`, `[Colors] FourthLoad`, sidec04.mix (1.05) | tags | built 12-12: gamemd already reads any number of [Sides] entries (the fourth is side 3) and loads SIDEC04.MIX for side 3 by number, and side 3 hears Yuri's EVA; the series adds the AI's power plant when short of power (FourthPowerPlant, kept by name; gamemd's choice for side 3 is the Soviet one, kept without the key) and the loading screen's text colour (FourthLoad, as Alpha 1's ThirdLoad); FourthPowerPlant ends in series 8 (1.10: "All other sides use ThirdPowerPlant as default power plant"). Open for the black-box check: what else "several things to support a 4th side" covered at 1.05 (1.06 adds the AI's defences, walls, crew and survivors) |
| `BaseUnit` with more than three entries (1.05) | vanilla change | built 12-12: the short game's defeat count (a house with no buildings left loses unless it has a unit of the list) counts every entry, gamemd the first three; gamemd's other uses already walk the whole list |
| `TrainBridgeSet` works like BridgeSet (1.05) | tag, vanilla change | built 12-12 (src/library/alpha2bridge.cpp): a theater INI's `[General] TrainBridgeSet=` names a third high-bridge set (read where gamemd reads BridgeSet, placed as the sets are walked, cleared for the lunar theater as the others); its bridges are the rail overlays 0x3B and 0x3C (RAILBRDG1 along X, RAILBRDG2 along Y), laid by OverlayClass::Mark as 0x18 and 0x19 (placed without the occupancy test, their OverlayData kept on reading a map). Every place gamemd tells the high bridges apart takes the rail set as a third kind: the tile is a cliff, a bridge end, a zone connection's bridge (its side cells, link, unlink, relink), the movement zone past the heads, a linked bridge, a ramp tile behind a vehicle (as the concrete set) and a mirage's bridge deck (as concrete). Damage, destruction and repair run gamemd's concrete functions with a rail bridge in hand (a stack, newest first, so a nested call for another bridge is not taken for rail), which then work on the rail set and lay the rail overlays. Modelled choices: gamemd's two kinds are asked first (a concrete or wood overlay over a rail tile is theirs); DamageArea's third test uses the concrete redraw size; a restricted unit (a train) crosses a rail overlay above its cell's level as a wood one, everything else follows concrete; a bridge repair hut (C4, a bomb, an engineer) takes the rail bridge when no wood is near, a rail tile is within two cells and no concrete tile is; a repair lays the concrete overlay when the rules have no 0x3C; with no rail set in the theater the overlays still lay a bridge and the set reads -1 (gamemd's missing sets the same); a saved game needs nothing (the set is read again with the theater). Not changed: RepairAllBridges (0x56A080) and RepairBridgeAround / RepairWoodBridgeAround have no caller in gamemd; CreateEmptyMap lays a rail overlay through LayWoodBridge, whose body is LayBridge's. Open for the black-box check: which kind the hut picked at 1.05 with both near, and the rail bridge's damage redraw size |
| PoweredUnit units kept out of tank bunkers (1.05; 1.06 undid it) | vanilla change | built 12-12: CanEnterBunker refuses a PoweredUnit type in series 2 only |
| New countries' taunts tauCCXX.wav (1.05) | vanilla change | built 12-12: countries 10 to 15 play `taunts\tauCCXX.wav` (CC the country, XX the taunt); gamemd plays none past 9. Open: the taunt's code holds four bits of the country, so countries past 15 wrap (modelled: as the code reads, 16 is 0) |
| The paradrop cursor animates (1.05) | vanilla change | built 12-12: cursor 47 (both paradrops) steps its 10 frames every 4, the help's NewPara example; gamemd's entry has no interval |
| RockPatch's own bugs fixed in the series: green chrono beams (1.05), the tank bunker, the Genetic Mutator crash and sidec03.mix (1.05b), the nuke's Internal Error (1.05c) | none | nothing to do: gamemd never had them |

### Alpha 3 (RockPatch 1.06)

Alpha 3 keeps every change of Alpha 1 and Alpha 2 (the tables above)
and adds 1.06's, from the 1.06 help (feat.htm gives each change's
version; 4thside.htm, tags_general.htm, tags_ai.htm, tags_btypes.htm and
the superweapon pages the keys). `Library::Alpha_Series()` answers 3; the
two Alpha 2 rules 1.06 undid (the PoweredUnit bunker rule and the one
working custom action) ask for series 2 only.

| Change | Kind | State |
|---|---|---|
| `[General] FourthBaseDefenseCounts`, `FourthCrew`, `FourthSurvivorDivisor`; `[AI] FourthBaseDefenses` (1.06, "a working AI" for a fourth side) | tags | built 12-12 (src/library/alpha3.cpp): gamemd gives the AI's defence list, its per-difficulty defence count, a building's crew and its survivor divisor for sides 0 to 2 only (side 3 takes the third side's list, no defence gaps, the Technician and no survivors). For side 3 the series takes its own list (FourthBaseDefenses, names that make no type passed over, then the country, tech level, value and prerequisite tests as gamemd's), its counts (FourthBaseDefenseCounts; 0 for a difficulty past the list), its crew (FourthCrew; still the Technician for a country without a side and 15 in 100 for anything armed) and survivors. The help: the divisor "is only known to allow one survivor"; modelled: a side 3 building gives one survivor when FourthSurvivorDivisor is above 0 (none at 0), whatever its refund. A key not given keeps gamemd's choice; a later rules file without a key keeps it; kept by name. Open for the black-box check: whether the survivor count follows the refund at all, and whether a captured building's count differs |
| Walls for a fourth side, `AIBasePlanningSide=3` (1.06) | none | nothing to change: gamemd's wall, gate and building picks (FirstBuildableFromArray, PlanWallAroundBuilding, the naval yard and the sidebar's order) already compare AIBasePlanningSide with the side's index, so 3 matches side 3. Open: what 1.05 lacked here |
| AI triggers of side 4 (1.05/1.06 tutorial: "Set the trigger's side to 4") | none | nothing to change: gamemd's trigger test passes any side past 3 for every house, so a side 4 trigger fires for the fourth side (and for the others). Open for the black-box check: whether RockPatch limited side 4 to the fourth side |
| PoweredUnit units enter tank bunkers again (1.06) | vanilla change | built 12-12: Alpha 2's rule asks for series 2 only |
| More than one custom mouse pointer (1.06) | vanilla change | built 12-12: every [MousePointers] entry is an action (73 on) with its cursor (86 on) in series 3; series 2 keeps the first only |
| `Type=NewSpyPlane` with `SpyPlane`, `SpyPlanesNum`, `IsAirstrike` (1.06) | tags | built 12-12: a superweapon with Type=NewSpyPlane (any case; read at the end of LoadFromINI, kept by its ID as Alpha 1's and Alpha 2's clones; a later Type= of another kind ends it, a missing key keeps its value) launches as gamemd's spy plane (its kind none, -1): SpyPlane= names the plane (without it the spy plane's own: [General] SpyPlane=, else SPYP), SpyPlanesNum= how many (the 1.06 page's example spells it SptPlanesNum, the 1.07 help SpyPlanesNum; read as the latter), else the spy plane's own count; the spy plane's checks (a cell on the map, the Allied paradrop lists of one length, a known type) and its ready line kept, EvaReady= as Alpha 2's clones. IsAirstrike=yes (no by default): "an airstrike plane can only attack once, then it flies out"; modelled: each plane flies the spy plane's missions and, where the spy plane takes its picture (its first weapon's Range from the target), fires its first weapon at the target once instead (no picture, no camera sound), then flies out as the spy plane does. Open for the black-box check: where 1.06's plane fires (modelled: the picture's range), whether it fires more than one shot in a pass, and the help's note that with a weapon Range below 2 the plane may fly out backwards (not modelled); the airstrike tags are not saved with a game (open) |
| `Type=Fire` superweapon: the EMPulseCannon building fires its Primary weapon, no range limit (1.06) | tags | built 12-12: a Type=Fire clone (kept as above) finds its building as the nuclear missile finds its silo: the first building type with EMPulseCannon=yes whose SuperWeapon= or SuperWeapon2= is the clone, then the house's first building of that type; the house's EMPTarget is set to the cell and the building takes Mission_Missile, which fires gamemd's pulse cannon shot (its weapon 0 ballistically, no range limit). No ready line unless EvaReady= is given. Open for the black-box check: which building fires when the house owns several cannons, and whether 1.06 asked for a type that names the clone at all |
| `Type=Animation` superweapon with `Animation=` (1.06) | tags | built 12-12: a Type=Animation clone (kept as above) plays Animation= (an animation type, made if new) at the cell's centre on the ground (a bridge's top on a bridge; modelled); no animation, nothing. No ready line unless EvaReady= is given. Open for the black-box check: the height on bridges and cliffs, and whether the animation belongs to the house |
| `DomLight`, `DomCapture` for Dominator clones (1.06) | tags | built 12-12: read on Alpha 2's clones (Type=NewDominator) in series 3 only, yes by default (modelled: the help's example gives both). DomLight=no: the run leaves the map's light (UpdateLighting takes the map's ambient and no tint; the screen tint, the cells', units' and infantry's light and the ambient change rate are those without the Dominator: the nuclear flash's while it fades in, else the map's own). DomCapture=no: the blast catches nothing; its animation and damage stay. Open for the black-box check: whether DomLight=no also kept the run's ambient fade (modelled: none) |
| `HasSpotlight` works again (1.06) | tag, vanilla change | built 12-12: gamemd still makes a building's light (BuildingLightClass) as a HasSpotlight=yes building is put down, but the light leaves limbo through ObjectClass::Unlimbo, which reads its missing type's UseLineTrail (+0x23A of a null pointer): the game faults (seen in the executable's code at 0x5F514F). In series 3 the light gets no trail and is put down; its sweep, circle and beam are gamemd's own (TS's spotlight code is all there). The same guard is the fix ObjectUnlimboNoType (docs/FIXES.md). Open for the black-box check: whether 1.06 changed anything else of the light (its radii and speed keys are [AudioVisual]'s) |
| A third campaign button, `thirdbutton.shp` and `thirdbutton.pal` (1.06, 3rdbutton.htm) | art, vanilla change | built 12-12: gamemd's campaign menu (dialog 0x94 of its resources) has the Allied (0x6EA) and Soviet (0x6EC) buttons only, but its code still serves RA2's Boot Camp button (0x6EB: animated, lit with its BootCampSelect sound on hover, the campaign TUT1 when clicked) and its art slot is empty. In series 3 the menu's buttons are moved ("the buttons on the campaign selection screen have been moved"): UI::GetResource gives a rewritten template (a screen under 800 wide) and OwnerDraw::GetFixedControlRect other fixed places (800 or more). When THIRDBUTTON.SHP is found (on disk or in a mix) the third button is added (the Allied button's control, id 0x6EB), drawn with THIRDBUTTON.PAL (gamemd's shell drawer without it). Clicked, it starts the campaign TUT1 (battlemd.ini); without one the menu goes back to the main menu, gamemd's handling of a campaign not found. Its animation loops, as the help says (the menu is told of the Allied and Soviet buttons' frames only). Modelled: the layout (the help gives none): the three buttons one above the other at gamemd's x (Allied, Soviet, the third), the two labels under their buttons, the difficulty slider and its labels at the bottom; one picture for both screen sizes. Seen in a run 12-12 (800x600, a plain test shape, removed after): the buttons stacked, the third under the Soviet one; stock with the file present unchanged. From series 5 only with `[General] ThirdCampaignButton=yes` (Alpha 5), in series 7 `[UISettings] ShowThirdButton=yes` (Alpha 7). Open for the black-box check: 1.06's layout, and whether it moved the buttons without the picture |
| The AI fires custom superweapons; `AITargetingType` 1, 6, 8, 10 (1.06) | tags | built 12-12: gamemd's AI (HouseClass::AI_TryFireSW) switches on the kind, so a clone (kind none) is never fired. In series 3 a ready clone of any series (NewParaDrop, NewDominator, NewNuke, NewSpyPlane, Fire, Animation) is fired as AI_TryFireSW fires the kind of the stock [SuperWeaponTypes] entry AITargetingType= numbers ("a number from 1 to 13", 1 by default; the kind is the number less one): 1 the nuclear missile's way (an enemy, the preferred cell or the picked target), 6 the paradrop's, 8 the Psychic Dominator's, 10 the Genetic Mutator's. The help: the numbers it does not list "either have no functionality at all or the same as a number already listed"; modelled as the switch's other cases: 3 the storm's way, 7, 9 and 12 the paradrop's, 11 the force shield's, and nothing for 2, 4, 5 and 13 (the switch does not fire those kinds); outside 1 to 13, never. Open for the black-box check: 11 and 3 (whether 1.06 had those ways) |
| RockPatch's own bugs fixed in 1.06: RadBeam and ChronoBeam colours, the Psychic Dominator clone code | none | nothing to do: gamemd never had them |

### Alpha 4 (RockPatch 1.07 to 1.07b)

Alpha 4 keeps Alpha 3's changes but one (below) and adds 1.07's, from
the 1.07 help (help version 1.03, October 2005: feat.htm gives each
change's version; pdrops.htm, radiation.htm, specialcolors.htm,
moneysw.htm, rmgimprovements.htm, newcountries.htm and the tags pages
the keys). 1.07b documents nothing of its own. `Library::Alpha_Series()`
answers 4. 1.07 removed `[SpecialColors]` and `UseSpecialColor`
(Alpha 1's, 1.03; specialcolors.htm: "does not work anymore"): they ask
for series 1 to 3.

| Change | Kind | State |
|---|---|---|
| `EMEffect` warheads work again, "restored from Tiberian Sun" (1.07, tags_whs.htm) | tag, vanilla change | built 12-12: in series 4 an EMEffect warhead's blast (BulletClass::Detonate's damage branch) makes gamemd's own EMPulseClass in place of the damage, which gamemd keeps (its pulse, its update in LogicClass, its save and CRC) with nothing making one: the blast's cell, the warhead's CellSpread (truncated) as the spread in cells, the blast's damage as the duration in frames (ModEnc on Tiberian Sun: Damage is the duration), the firer as the generator. gamemd's pulse then crashes aircraft on the ground within reach, disables buildings (radars rechecked) and stops one vehicle or soldier with a locomotor per cell (not a visceroid) for the duration with EMPulseSparkles. Modelled: soldiers are taken as gamemd's code takes them (Tiberian Sun's documented "infantry immune unless Cyborg" not applied); shrapnel and the explosion animation as gamemd (a random AnimList entry) |
| `ParaDropUnits`, `ParaDropUnitsNum` on Type=NewParaDrop clones; "true paradrop reinforcements" (1.07, pdrops.htm) | tags | built 12-12: read on Alpha 1's clones in series 4 (as ParaDropInf: a name that makes no type passed over, an empty piece ends the list; a later read without a key keeps it); after the clone's infantry planes, one plane (its ParaDropPlane) for each vehicle entry with an index, carrying its number, through gamemd's Reinforcements::Create_Paradrop with the library putting the vehicles aboard in place of infantry (gamemd's code unchanged); lists of unequal length drop none. The planes drop vehicles as gamemd drops paratroopers (AircraftClass::Drop_Paratrooper: a free sub-position of the cell beside the plane, a parachute). Open: what "true paradrop reinforcements" names beyond this (a trigger or team way of sending them?), where 1.07 dropped a vehicle within the cell, and ships ("beneath the next coast") |
| Animation `Palette=` (1.07, tags_anims.htm) | tag | built 12-12: read from the animation's art section at the end of AnimTypeClass::LoadFromINI (a later read without the key keeps it); an animation drawn with the animation palette (AnimClass::Draw's last case: ANIM.PAL, or with AltPalette the first colour scheme's) is drawn with `<name>.PAL` instead (disk or mix), made a drawer as gamemd makes ANIM.PAL's (six-bit colours scaled, 0x35 shades, to the temperate palette); one drawer per file name in any case, read when first drawn; without the file, gamemd's palette. Modelled: the key wins over AltPalette; animations drawn with a house's, a cell's or the veins' colours keep them. Open: whether 1.07 lit the palette by the cell (as the theater's are) or kept it flat as ANIM.PAL |
| Per-weapon radiation: `RadDurationMultiple`, `RadApplicationDelay`, `RadLevelMax`, `RadLevelDelay`, `RadLightDelay`, `RadLevelFactor`, `RadLightFactor`, `RadTintFactor`, `RadColor`, `RadSiteWarhead` (1.07, radiation.htm); `[Radiation]` gives the defaults | tags | built 12-12: read on each weapon (a later read without a key keeps it; a key never given follows `[Radiation]`). Modelled, as the help gives only the keys: a weapon giving any of them makes radiation of its own kind; a site of the same kind on the base cell takes more (gamemd's RadSiteClass::Add), else a site is made as gamemd makes one, the cell keeping the site it holds; plain radiation on such a cell gets a plain site beside it. A site of a kind runs gamemd's own site code with its values in `[Radiation]`'s place (duration, level and light steps, tint and light; snow's tint as gamemd). Damage: what a site of a kind left on a cell (its share less the steps taken off) is the kind's, hurting a foot on it every RadApplicationDelay frames of the kind, at most its RadLevelMax, times its RadLevelFactor, from its RadSiteWarhead ("limited to rule the damaging only", as gamemd uses the warhead); gamemd's step takes the rest of the cell. When a site goes, another site on its base cell is held in its place. Open: saved games (sites load as plain radiation; the library saves nothing), how 1.07 split a cell shared by kinds |
| `UseRadColor` with `RadColor` for RadBeams and Rad Eruptions (1.07, specialcolors.htm) | tags | built 12-12: `UseRadColor=yes` on a weapon draws its RadBeam (any, the temporal ones too) or its RadEruption's eight beams in its `RadColor`, `[Radiation]`'s without one (the help: "default is the global RadColor"); replaces Alpha 1's `[SpecialColors]`, which 1.07 abolished |
| The Archipelago random map type (1.07, rmgimprovements.htm) | vanilla change | built 12-12: the random map dialog (MapSeedClass::Init_Dialog) offers map type 0 too, whose generation gamemd keeps (its TXT_MAP_ARCHIPELAGO label, no tech buildings on it). Modelled: Random settings still draw types 1 to 4. Open for the black-box check: whether the generator makes the help's "small island for each player" as it stands |
| rmgmd `PlaceUrbanAreas` (1.07): urban areas on inland maps as in TS, civilian units and buildings hard-coded | tag | built 12-12: rmgmd.ini `[General] PlaceUrbanAreas=yes` (read with the generator's rules) has an inland map (type 3) run gamemd's own town code, Tiberian Sun's MapSeedClass::CreateTowns that nothing calls in YR, at the generator's empty 85% step (between the Tiberium and the hills, where a step's progress is shown with no work). The towns' size follows the dialog's UrbanPresence as gamemd's code takes it. Modelled: the step it runs at, and the civilians, which are gamemd's own lists (CITY01 to CITY18, CIV1 to CIV3, PICK, WINI, BUS, CAR) with names the rules lack passed over; 1.07's own "hardcoded" list is not published. The help's warning stands: a theater whose control file lacks `Medians` (snowmd.ini) cannot pave |
| Urban random maps no longer offered (1.07) | vanilla change | built 12-12: in series 4 the dialog offers temperate, snow and desert (Alpha 1's urban withdrawn); a kept urban choice shows as temperate. Modelled: only the dialog (a settings file naming urban still generates it) |
| `DisableLoadScreenText` (1.07, tags_general.htm): no texts on skirmish load screens | tag | built 12-12: `[General] DisableLoadScreenText=yes` in the rules (a later read without the key keeps it); a skirmish or multiplayer load screen is drawn with its background and the map preview only: the country's name, its unit's name, its briefing and "Loading" are left out (campaign load screens unchanged). Modelled: which texts "the texts" are |
| `Type=Money` with `Money=` (1.07, moneysw.htm) | tags | built 12-12 (src/library/alpha4.cpp): a superweapon with Type=Money (any case; read at the end of LoadFromINI, kept by its ID as the earlier series' clones; another Type= ends it, a missing key keeps its value; its kind stays none, -1) gives its owner Money= credits when fired (HouseClass::GiveMoney; "default is none": 0). Its EvaReady= is read as for the other clones; no launch line (the help names none, and EvaActivated is the Dominator clones' only). The AI fires it as Alpha 3's AI fires clones (AITargetingType, the nuclear missile's way by default) |
| `Type=SpySat`, RA1's map reveal (1.07, feat.htm) | tags | built 12-12: a Type=SpySat clone (kept as above) uncovers the whole map for its owner when fired, MapClass::Reveal as gamemd's spy satellite uplink calls it when it comes online (for another house than the player: MapIsClear only), without the uplink's activation sound. Modelled: the help gives one line ("reveals the map") and no sound; whether the map stays uncovered when the house later loses a spy satellite uplink (gamemd then reshrouds) is open |
| `AutoFire=yes`: a superweapon fires once charged (1.07, tags_swtypes.htm) | tag | built 12-12: any superweapon (the help: "only senseful with non-target SWs like Money or SpySat"); in HouseClass::AI's superweapon loop, after the charge step, a present, ready weapon not on hold is fired through HouseClass::Fire_SW (ClickFire, the launch, the recharge restarted) on the same frame on every machine, as the AI fires. Modelled: the target is the house's base centre (GetBaseCenter: BaseCenter, else the spawn cell); the help names none |
| `CellSpread` up to 100 (1.07, tags_whs.htm; Alpha 1 keeps 11) | limit | built 12-12: in series 4 MapClass::DamageArea walks rings past 11 (CellSpread + 0.99, truncated; a wider one 100) from a table the library makes once: gamemd's 369 offsets, then each ring of the cells whose longer side plus half the shorter (truncated) is the ring, the rule gamemd's table follows through ring 10, rows from the top, each row from the left; ring 12 also takes the eight cells of rings 10 and 11 gamemd's last ring lacks. Up to ring 11 gamemd's own table, quirks and all. Modelled: the order within a ring (which hit is listed first), and that only the blast's cells grow (the aircraft in reach were never capped; Sight and the superweapons keep 11). Open: whether 1.07 raised other CellSpread readers |
| SuperAnims for custom superweapons (1.07 fix) | fix | built 12-12: gamemd's building animations (BuildingClass::Update_Anims and Place) match a building's SuperWeapon, a type index, against each superweapon's kind, which a clone holds as -1, so a clone's building never showed SuperAnim to SuperAnimFour; in series 4 a clone of any series also matches by its index |
| `Owner=` with about 50 owners (1.07 fix) | fix, limit | built 12-12: gamemd reads Owner= into 0x80 bytes (INIClass::ReadHouseTypesList: about 12 names); series 4 reads it into 0x200. Modelled: the room ("about 50"); RequiredHouses, ForbiddenHouses and SecretHouses keep gamemd's; the 32-bit owner mask is gamemd's (countries past 31 share bits) |
| Theater images with any first letter, "now REALLY" (1.07 fix) | fix | built 12-12: 1.04b's change (Alpha 1) reached the shared rename only; building images go through ObjectTypeClass::LoadArt's inlined copy, which series 4 changes too (KACNST). The second letter must still be A or T. Open: the help's LGBRCK, whose G gamemd's rule leaves alone |
| EvaDetected for clones; FourthCrew and FourthSurvivorDivisor; NewPlayableCountries with negative numbers (1.07 fixes) | fixes | nothing to do: the earlier series already model the working behaviour (Alpha 2's EVA lines, Alpha 3's fourth side, Alpha 1's Random range of 0 to 9 + n); what failed in RockPatch before 1.07 is not reproduced |
| Loading a saved game no longer an Internal Error (1.07) | fix | open: the help names no cause, and the earlier series reproduce no failure of RockPatch's own; a load test of a game saved with every series' additions is still to write |
| `[SpecialColors]` and weapon `UseSpecialColor` removed (1.07, specialcolors.htm) | removal | built 12-12: series 4 reads neither; a RadBeam keeps gamemd's colour (UseRadColor, below, takes over) |

### Alpha 5 (RockPatch 1.08)

Alpha 5 keeps Alpha 4's changes but the keys 1.08 renamed and the lists
it withdrew, and adds 1.08's, from the 1.08 help (the ModEnc RockPatch
pages it shipped: RockPatch_Docs_Reference.htm gives each key's
"Required patch version", RockPatch_Docs_Important_Changes.htm the
renames, one page per feature the keys). Keys the reference gives as
1.08 SE belong to Alpha 6. `Library::Alpha_Series()` is 5; sources
`src/library/alpha5*.cpp`.

| Change | Kind | State |
|---|---|---|
| Dominator clones' lighting keys renamed (1.08): `DomAmbient`, `DomRed`, `DomGreen`, `DomBlue`, `DomGround`, `DomLevel`, `DomAmbientChangeRate`, `DomLight` become `LightAmbient`, `LightRed`, `LightGreen`, `LightBlue`, `LightGround`, `LightLevel`, `LightAmbientChangeRate`, `Lighting` | rename | built 12-12: series 5 reads the new names only (Alpha 2's reader). `DomActivateSound` stays until 1.08 SE |
| `UseRadColor` renamed `IsCustomColor` (1.08) | rename | built 12-12: series 5 reads `IsCustomColor` only (Alpha 4's radiation reader) |
| `[NewInfDeaths]` and `[NewInfMutations]` withdrawn (1.08, "abolished") | withdrawal | built 12-12: Alpha 1's lists give nothing in series 5 |
| Warhead `InfDeathAnim=` (1.08): the infantry death or mutation animation | tag | built 12-12: read with the warhead (a new library point at the end of WarheadTypeClass::LoadFromINI); a soldier the warhead kills plays it in place of what its `InfDeath=` would choose, after the infantry type's own `DeathAnims` and `NotHuman` (where Alpha 1's lists stood). An animation that makes infantry (artmd `MakeInfantry=`) mutates as InfDeath 9 does (the mutant at the soldier's spot, the second death where none fits); another plays as InfDeath 3 does (the soldier goes). Modelled: a paradropping soldier or a laser fence's victim keeps gamemd's death (the help says nothing of them) |
| Techno `DontSayUnitLost=` (1.08) | tag | built 12-12: read with the type (a new library point at the end of TechnoTypeClass::LoadFromINI); the owner neither hears "Unit lost" nor sees the radar event (FootClass::Destroyed) |
| `[General] ScreenshotFileName=` (1.08) | tag | built 12-12: the screenshot command's file name, a printf form with the picture's number (gamemd's `SCRN%04d.pcx` when not given); a subfolder in it must exist (the game makes none). Modelled: a form with anything but one `%d` (flags and a width allowed, `%%` for a percent sign), or a name longer than gamemd's 127 characters, keeps gamemd's name |
| `Type=NewLightningStorm` clones (1.08): `LightningDeferment`, `LightningDamage`, `LightningStormDuration`, `LightningWarhead`, `LightningHitDelay`, `LightningScatterDelay`, `LightningCellSpread`, `LightningSeparation`, `LightningPrintText`, `LightningText`, `LightningSounds`, `ActivateSound`, `WeatherConClouds`, `WeatherConBolts`, `WeatherConBoltExplosion` and the lighting keys (`LightAmbientChangeRate` without effect on them) | tag | built 12-12: the clone's launch is the lightning storm's (SuperClass::Launch's case 2) with its keys in the rules' place while it launches and while the storm steps (LogicClass::Update around LightningStorm::Update), the rules' for a key not given; `StormSound=` (the page's) and `ActivateSound=` (the reference's) both name the start sound; `LightningText=` replaces TXT_LIGHTNING_STORM; the lighting readers (ScenarioClass::UpdateLighting, the cell, unit and soldier levels, the tint) take its `Light*` keys over the map's storm lighting, and `Lighting=no` leaves the map's own light (as a Dominator clone's). It waits out a booked storm (ClickFire), announces with the storm's lines (ready, created; the weather device's "detected", gamemd's own quirk) and counts as a clone for EVA keys, AI kinds and super weapon animations. Modelled: a storm raging or booked keeps its own values (gamemd's Start only moves its place); the run's values are not saved with a game; `Lighting=` on when not given |
| `EBoltColor1` to `EBoltColor3` with `IsCustomColor=yes` colour a weapon's electric bolts (1.08) | tag | built 12-12: a bolt the weapon fires (TechnoClass::CreateEBolt: a unit's own and a shrapnel's) draws its first side line in EBoltColor1 (gamemd's blue, or yellow with IsAlternateColor), the middle line in EBoltColor2 (white) and the second side line in EBoltColor3 (EBolt::Draw), its colours kept while it lasts. Modelled: a colour not given keeps gamemd's for its line |
| `[ImmunityTypes]` (about 200), warhead `ImmunityType=`, techno `ImmuneTo=`, `VeteranImmuneTo=`, `EliteImmuneTo=` (each rank's own list): a warhead a unit is immune to does nothing to it (1.08) | tag | built 12-12: in TechnoClass::ReceiveDamage where gamemd's TypeImmune leaves an object alone (so healing, and damage that ignores defences, still land), a unit hit by a warhead whose ImmunityType it is immune to at its rank takes nothing. No limit on the list. Modelled: a rank without a list of its own keeps the rank below's (the help shows each rank's own list only); a name `[ImmunityTypes]` lacks is no immunity |
| Bounty (1.08): `[CombatDamage]` `BountyCostMult`, `VeteranBountyCostMult`, `EliteBountyCostMult`, `BountyAnim`; techno `GetsBounty` (sets the other two), `VeteranGetsBounty`, `EliteGetsBounty`, and the killed unit's overrides `Bounty`, `VeteranBounty`, `EliteBounty` | tag | built 12-12: in TechnoClass::RegisterDestruction (every techno death with a destroyer, before gamemd's scoring and its DontScore): a destroyer whose type gets a bounty at its rank earns its owner the victim's bounty at the victim's rank, the override when given, else the victim's cost as gamemd prices it for its owner times the rank's multiplier (truncated); `BountyAnim` plays over the destroyer. Modelled: nothing for one's own or an ally's unit, nor a bounty of 0 or less; a rank's own GetsBounty key wins over `GetsBounty=`'s |
| Aircraft `IsCustomMissile` with `MissileAcceleration`, `MissileAltitude`, `MissileBodyLength`, `MissileDamage`, `MissileEliteDamage`, `MissileWarhead`, `MissileEliteWarhead` (1.08) | tag | built 12-12: a custom missile flies (RocketLocomotionClass) with the rocket gamemd uses for its type (`[V3Rocket]`, `[CMisl]`, else `[DMisl]`) with the keys given over it, and explodes with its own warhead (the elite one for an elite spawner), else gamemd's for the type. Modelled: an elite spawner's missile without `MissileEliteWarhead=` takes `MissileWarhead=`; the rocket keys the help does not list (pause, tilt, pitch, turn and raise rates, LazyCurve) stay the base rocket's |
| `Cloakable=` for any techno, buildings and aircraft too (1.08 fix) | fix | built 12-12: gamemd copies the type's Cloakable into the object only in the vehicle's and the soldier's constructors; in series 5 the aircraft's and the building's copy it too. Modelled: only the flag; gamemd's own cloaking (TechnoClass's cloak states, each kind's drawing) takes it from there |
| `[General] ShowTechLevelSlider=` (1.08): the skirmish tech level slider back, 1 to `[MultiplayerDialogSettings] TechLevel`, kept in RA2MD.INI | tag | built 12-12: the skirmish menu's template (Resource 0x102, which has no such control) gets a row under the check boxes, the stock CSF's `GUI:TechLevel` label and a slider made as the units slider (the game's skin gives it the value box), with the stock `STT:SkirmishSliderTech` tooltip; the level chosen is the game's (Unsorted::TechLevel, given to every house) and is kept in RA2MD.INI `[Skirmish] TechLevel=`. Modelled: the row's place and ids are this library's; the rules' level comes back at the main menu, so a later network game keeps the level every player shares |
| `[General] ThirdCampaignButton=yes` (1.08; the 1.08 SE help's Adding_a_third_Campaign_Button.htm) | tag | built 12-12: from series 5 Alpha 3's campaign menu (the buttons moved, the third button) needs the key; without it gamemd's menu. "The soviet button will then be moved left, and the 3rd button will appear right of it, making the whole a triangle shape": not reproduced; the modelled stacked layout kept (two of gamemd's 348-pixel buttons side by side do not fit its 610-pixel column on a screen 800 wide or more). Open for the black-box check: the triangle's places |

### Alpha 6 (RockPatch 1.08 SE)

Alpha 6 keeps Alpha 5's changes and adds 1.08 SE's ("Second Edition"),
from the same 1.08 help: the reference's rows marked "Required patch
version: 1.08 SE", RockPatch_Docs_Important_Changes.htm's v1.08 SE
section and the pages it points to. `Library::Alpha_Series()` is 6;
sources `src/library/alpha6*.cpp`.

| Change | Kind | State |
|---|---|---|
| Psychic Dominator clones: `DomActivateSound` deprecated, `ActivateSound` instead (1.08 SE) | rename | built 12-12: series 6 reads `ActivateSound` only for a Dominator clone (Alpha 2's reader). Modelled: "deprecated" read as no longer read, as 1.08's renames |
| Dominator clone `DomCaptureAll=` (ImmuneToPsionics units too) and `DomCaptureBuildings=` (buildings too) (1.08 SE) | tag | built 12-12: the clone's run (PsyDom::Fire's capture) takes them; the iron curtain, BalloonHover and the air still keep a techno out. Modelled: a building on several cells in range is caught once (one ring) |
| `[MenuColors]`: "you must list all 8" (1.08 SE, an "incomplete version of Extra colours") | change | built 12-12: in series 6 an entry left out is black. Modelled: the help says only that one entry no longer changes one colour |
| AircraftType `AACombat=yes` with `Fighter=yes` and an `AA=yes` projectile: air-to-air targets (1.08 SE) | tag | built 12-12: read with the aircraft type; AircraftClass::Update keeps a target in the air (gamemd drops it every frame) for such a fighter with an AA weapon. Gamemd's mouse already offers Attack over a flyer to an AA weapon. Modelled: the computer's own target picking is unchanged (the help speaks of the player's mouse) |
| Warhead `IsPermaControlled=true` with `MindControl=yes`: permanent control, no link line (1.08 SE) | tag | built 12-12: read with the warhead; the bullet's capture (BulletClass::Detonate's CaptureUnit) is the Psychic Dominator's kind: CanCapture's tests, the house change, no node and no controller (no link line; the controller's death frees nothing), the stop and the computer's fate as CaptureUnit, the PermaControlledAnimationType ring. Modelled: a one-unit controller keeps the unit it already links |
| `UseNewUpgradeSystem=yes` with `NextStage=` (a type of the same kind): the promoted object becomes that type (1.08 SE) | tag | built 12-12: read with the type; on a promotion (TechnoClass::Update's rank change) the object's type becomes NextStage's (units, infantry, aircraft, buildings): the owner's counts move as in an owner change, the tech tree rechecked, the health kept up to the new Strength; the locomotor and the rest the object made stay ("you can not change all parameters"). Modelled: every promotion follows the current type's NextStage; an object made with a rank keeps its type; the 1.08 SE note that infantry upgrade "is not working properly" in its revision 0027 is not reproduced |

### Alpha 7 (RockPatch CE)

Alpha 7 is RockPatch CE ("Celebration Edition", internally 1.09, builds
#0030 to #0055) with its CE74 branch (#0100 to #0106: the "74 unit bug"
fixed and a new memory allocation, no tag changes). It keeps Alpha 6's
changes but the keys CE renamed and the one it dropped, from the CE help
(RockPatch_CE_Help: RockPatch_Docs_Important_Changes.htm's "Celebration
Edition" section and the pages it points to). `Library::Alpha_Series()` is
7; sources `src/library/alpha7*.cpp`.

| Change | Kind | State |
|---|---|---|
| Clone types take the executable's own names: `Type=LightningStorm` (was `NewLightningStorm`), `MultiMissile` (`NewNuke`), `PsychicDominator` (`NewDominator`), `SpyPlane` (`NewSpyPlane`); `NewParaDrop` stays | rename | built 12-12: in series 7 every superweapon of such a Type is a clone (CE's model: the original's own section included, whose clone has no keys and so runs on the rules' values); the old names make no clone. A clone with none of its keys is the original: the rules' values, gamemd's lines where gamemd has one (the Detected line by list place), the map's lighting ground and level (the clone keys' own default 0 kept for series 2-6), the AI's handling of its type (AITargetingType 0) |
| Lightning storm keys renamed `LStorm*` (`LStormDeferment`, `LStormDamage`, `LStormDuration`, `LStormHitDelay`, `LStormScatterDelay`, `LStormCellSpread`, `LStormSeparation`, `LStormPrintText`, `LStormText`, `LStormSound`, `LStormSounds`, `LStormClouds`, `LStormBolts`, `LStormBoltExplosion`), the warhead `Warhead` | rename | built 12-12: series 7 reads the CE names only (Alpha 5's reader) |
| Nuke keys renamed `NukeTakeOff`, `NukeProjectile`, `NukeFirstAnim`, `NukePayload`, `NukePsiWarning`; `ScreenFlash` gone from the help | rename, withdrawal | built 12-12: series 7 reads the CE names only and no `ScreenFlash` (Alpha 2's reader) |
| Dominator `DomWarhead` renamed `Warhead` | rename | built 12-12 (Alpha 2's reader) |
| `ParaDropInf`, `ParaDropNum`, `ParaDropUnits`, `ParaDropUnitsNum` renamed `DropInf`, `DropInfNum`, `DropUnits`, `DropUnitsNum` | rename | built 12-12 (Alpha 1's and Alpha 4's readers) |
| `[UISettings]`: `ShowTechLevelSlider`, `ShowThirdButton` (from `[General] ThirdCampaignButton`), `ShowMultiEngineerBox`, `HideCampaignButton`, `HideSelectCampaignsBtn`; the slider position and the box kept in RA2MD.INI | tags, rename | built 12-12 (Use_UISettings.htm, each no unless given): `ShowTechLevelSlider` and `ShowThirdButton` are Alpha 5's slider's and the third button's keys read from `[UISettings]` (the `[General]` names not read). `ShowMultiEngineerBox`: the skirmish menu (0x102, which has none; gamemd turns MultiEngineer off in a skirmish) gets the multiplayer menus' box (id 0x551, GUI:MultiEngineer, a copy of its MCVRepacks box) and the game the box's choice; kept in RA2MD.INI `[Skirmish] MultiEngineer=`. `HideCampaignButton`: the single player menu's New Campaign button (0x688) hidden and disabled (the menu's button column counts the shown ones). `HideSelectCampaignsBtn`: the campaign menu's Load button (0x40E, "Loads the selected mission"; the list itself stays) hidden and disabled; CE's only (1.10's help drops it). Each on the template the earlier libraries give (the third button's, the tech level row's). Modelled: the box's place (the check box column, row 244 beside the tech level row), the key name in RA2MD.INI, which button "Campaigns list" names. Open for the black-box check: the box's place and the hidden buttons' gaps |
| `[MousePointers]` replaced by `[MouseCursors]` (all seven values, `HotSpotX`/`HotSpotY` 0, 12345, 54321); WeaponTypes `Cursor=` | rename, tag | built 12-12: in series 7 the custom actions (73 on) and cursors (86 on) are `[MouseCursors]`' entries (`[MousePointers]` not read) with all seven values in gamemd's cursor form (the hot spots' 0, 12345 and 54321 are its left/top, centre and right/bottom); values not given as an older entry's (one frame, no minimap form, centred), a frame count under 1 read as 1. `Cursor=` on a weapon: an attack's cursor (actions 5 and 6, in range or not, "unit will always set this attack cursor") is the one the first selected techno's primary weapon names (the help: only the primary's works; of several units "the most important cursor", modelled as the first); a `[MouseCursors]` name its cursor, an executable's action name its number read as a cursor's (the help: "you will see another image"), another name nothing. Open for the black-box check: which unit's cursor wins in a group |
| `AITargetingType`: default 0, "no action at all" (1.08: 1, the nuke's); the paradrops' target 5 (1.08: 6); NewParaDrop's default 5 | change | built 12-12: with 0 the AI's handling of the clone's own type runs (CE's clone types are the executable's), so a clone without the key is fired as its kind; 5 and 6 both aim as the paradrops |
| `[MenuColors]` up to 16 entries (9 = observer) (Customizing_the_Dropdown_Colors.htm) | changes | built 12-12 (alpha7colors.cpp): read with the rules' [MenuColors] (an ini without the section keeps them); 9 the observer's colour when given (left out: gamemd's grey, the help gives no default), 10 to 16 the players' colours 9 to 15, as many as are given in a row (a gap ends them). GDlgSupp's colour combos (skirmish, LAN, lobby, co-op) offer them after the eight, a row holds one as the eight (SelectColor, TakeSelectedColor, RowColorChoice, ColorTaken), named by the help's STT:PlayerColor9 to STT:PlayerColorF; the WOL lobby list's swatch reads them. The help's remap table gives each colour's scheme (2 x [Colors] entry + 1) in series 7: the eight as gamemd's table, the observer's and random's (MP08) entry 00 where gamemd's has 02, MP09 to MP15 02, 03, 04, 09, 13, 15, 16; a [Colors] list too short for an entry keeps gamemd's. A random colour stays one of the eight (the help says nothing of it); the modem lobby keeps its eight swatches; the dropdown's height stays gamemd's 9 rows (the rest scroll), modelled. |
| artmd `Palette=` names the file with `.PAL` (Anims_Palettes.htm) | changes | built 12-12: in series 7 the value is the file's name as written ("Palette=MYANIM.PAL"); before it `.PAL` is added (the page's first sentence, "Palette=test would load test.pal", is 1.07's wording). |
| `Type=IonCannon` ("works like the same trigger action"); `NukeDamage` (default `[CombatDamage] AtomDamage`); `LStormText2`; `LStormDisableUnits` ("only for testing") | tags | built 12-12 but `LStormDisableUnits`: `Type=IonCannon` (any case) fires the ion cannon's blast at the cell's centre on the ground, as the trigger action Ion Cannon strike at a waypoint (IonBlastAtWP) does, then its ready line (EvaReady, none without); the AI fires it only with an `AITargetingType`. `NukeDamage=` on a nuke clone: the rules' AtomDamage while its payload strikes (gamemd reads AtomDamage only where a NukeWarhead strike's animation could not be made, NukeStrikeAt; the help's "regardless of source" not modelled further). `LStormText2=` on a storm clone: the approaching storm's warning text in place of TXT_LIGHTNING_STORM_APPROACHING. `LStormDisableUnits=yes` is in the example ("ONLY FOR TESTING") with no behaviour given: not reproduced. The `Light*` keys stay the Dominator's and the storm's (the CE reference lists them for those two only) |
| `[General] SovietAdvancedPower` (Misc.htm) | tag | built 12-12 (alpha7side.cpp): the Soviet AI's "source of greater power supply", read with the rules' [General] (a later read without it keeps it), in the place of the rules' NodAdvancedPower when it names a building (HouseClass's base plan); gamemd's test whether the AI can build it kept (its quirk: the owned list holds buildings, not types, so only a plant without prerequisites passes), else NodRegularPower. The help gives the key no more than that; modelled as NodAdvancedPower's CE name. Series 7 only (1.10 dropped it). |
| `[General] FourthDisguise`, `FthParaDropInf`, `FthParaDropNum` (Adding_a_new_Side.htm: "Also FourthDisguise, FthParaDropNum and FthParaDropInf tags are available") | tags | built 12-12 (alpha7side.cpp): side 3's as AlliedDisguise/SovietDisguise/ThirdDisguise and the side lists are the first three's. A side-3 spy's own disguise (TechnoClass's PermaDisguise start, InfantryClass's default disguise) and the disguise a side-3 player sees (InfantryClass::GetDisguise) are FourthDisguise when it names an infantry type (else gamemd's ThirdDisguise); side 3's paradrop superweapon drops FthParaDropInf with FthParaDropNum (gamemd: the Soviets' lists), nothing when the lists' lengths differ (as the Allies' and Yuri's), a name of no infantry left out with its number. |
| evamd.ini `Fourth=` (Adding_a_new_Side.htm, "Since RPCE, you can add a fourth EVA") | tag | built 12-12 (alpha7side.cpp; VoxClass::LoadFromINI, GetFilename): each line's Fourth= (8 characters, as its other names) is side 3's file in series 7; a line without it is silent for side 3 ("you will not been listen any EVA voices in game at all"), where gamemd gives side 3 Yuri's. |
| keyboard `MapSnapshot` (Use_MapSnap.htm) | tag | built 12-12 (alpha7tools.cpp): a keyboard command (keyboardmd.ini MapSnapshot=, as the help's "MapSnapshot=595"), listed in the options' Interface category as "Map snapshot" (the help's words; CE's own string label is not known), added after gamemd's commands before the keys are read. Pressed, the map is written as the first free SNAP0001.MAP to SNAP9999.MAP in the game's directory by gamemd's ScenarioClass::Write_Scenario_INI ("It's standart MAP file"): a campaign's as a mission's (its houses), a multiplayer game's as a multiplayer map (its preview); which of the two CE writes is modelled. |
| `-OUTMISSINGSTRS` (ExtendedCommandLineSwitches.htm) | switch | built 12-12 (alpha7tools.cpp): on the command line in any letter case, misstrout.txt is made in the game's directory and every label the game asks for and the string tables lack (StringTable::LoadString's MISSING: path) is written to it, one per line, as often as asked ("Each string can be repeated many times"); the line's form (the bare label) is modelled. |
| stringtable00.csf to stringtable99.csf and strtbl*.csf (New_string_tables.htm) | vanilla change | built 12-12 (alpha7files.cpp): in series 7, when the game's table (ra2md.csf) has loaded, stringtable00 to stringtable99 that exist ("stringtable01.csf will overwrite/add to stringtable00.csf"; a gap is skipped), then the game directory's strtbl*.csf ("unlimited number"; by name, the order modelled), each read by gamemd's own StringTable::ReadFile and merged: a label the table has takes the file's value and extra value, one it lacks is added (the labels sorted again). They are looked up as ra2md.csf is (CCFileClass: a loose file first), before the archives past LANGMD.MIX are open. |
| ROCKPATCH.MIX (Important_Changes.htm, "All Rock Patch data are stored now in ROCKPATCH.MIX. Game don't run without it.") | vanilla change | built 12-12 (alpha7files.cpp): opened in series 7 as an expansion archive is, after the EXPANDMD archives (its place in the search order modelled), when the file exists; not required (this engine ships no CE data, so a missing one is no error). |
| "Common amount of countries must be 32" (Adding_new_playable_Countries.htm) | note | nothing to build: a rule the help gives modders (the [Countries] list's length), not a change the patch makes; the 32-bit Owner= mask it reflects is in docs/LIMITS.md. |

### Alpha 8 (RockPatch 1.10)

Alpha 8 is RockPatch 1.10 (RP-8, build #0036, 2007-06; the MDK and its
"Update 2"), the last RockPatch. It keeps Alpha 7's changes but the ones
1.10 dropped (`SovietAdvancedPower`, `FourthPowerPlant`,
`HideSelectCampaignsBtn`), from the 1.10 help
(RockPatch_1.10_MDK_Update_2/RockPatch_chm). `Library::Alpha_Series()` is
8; sources `src/library/alpha8*.cpp`. Every change the 1.10 help lists is
built (12-12); none was checked in a game.

| Change | Kind | State |
|---|---|---|
| Side sections' `PowerPlant=`, `PowerPlants=` (Using_the_new_AI_PS.htm) | tags | built 12-12 (alpha8.cpp; HouseClass::AI_BaseConstructionUpdate): read from each [Sides] side's own section with the rules' [General] (a later read without a key keeps it); when an AI house is short of power it takes one of its side's PowerPlants= it can build (HouseClass::CanBuild says Buildable), picked with the scenario's random numbers, else its side's PowerPlant=, else gamemd's choice (for the Soviet side still the NodAdvancedPower test: the help's "PowerPlant tag must be always valid" names a default, NodPowerPlant, that the rules spell NodRegularPower, so without the key the executable's choice is kept). Sides past the third take ThirdPowerPlant ("All other sides use ThirdPowerPlant as default power plant") |
| `SovietAdvancedPower`, `[General] FourthPowerPlant` gone (the help no longer lists them; the AI page replaces both) | withdrawal | built 12-12: series 7 only (Alpha 7's and Alpha 2's readers) |
| Side section `Hunter=` (Using_the_HunterSeeker_SW.htm) | tag | built 12-12 (alpha8.cpp, `Hunter_Name`): the vehicle the Hunter Seeker superweapon puts out for a house of the side |
| `HideSelectCampaignsBtn` gone | withdrawal | built 12-12: series 7 only (Alpha 7) |
| SHP16 ("supported only by RP ... not supported in RP 1.10", Words_Reductions.htm) | withdrawal | nothing to build: no earlier help documents the format or a key for it, so no series built it |
| `[Sides] FourthSide` meaning: the fourth side's own UI (SIDEC04.MIX, MP04SCRN.SHP/.PAL, MP04SCRNyy.PCX, S04SCORE.PAL, S04SCRBK/S04SCRA/S04SCRT.SHP, PUDLGBK04.SHP with DIALOG04.PAL) unless `[Maximums] _StillUseYuriUI` (Adding_a_new_Side.htm, "The UI of fourth side") | tags, art | built 12-12 (alpha8ui.cpp; OwnerDraw's score and dialog loaders, the dialog painter, LoadScreen::Bar_Picture, LoadPCXFiles): in series 8 side 3 shows its own single-player score screen (S04SCRBK.SHP, S04SCRT.SHP, S04SCRA.SHP, one name at every size where gamemd has a small and a medium one; S04SCORE.PAL), multiplayer score screen (MP04SCRN.SHP, MP04SCRN.PAL) and bars (MP04SCRN01.PCX to MP04SCRN10.PCX, the help's "MP04SCRNyy.PCX" taken literally; read with the shell's pictures, gamemd showing no bars for side 3), and message dialog (PUDLGBK04.SHP in DIALOG04.PAL's convert, read and released with gamemd's dialog art) in place of Yuri's; `[Maximums] _StillUseYuriUI=true` keeps Yuri's (a later read without the key keeps it). A missing file is treated as gamemd treats its own (nothing drawn), the help's "4th-side mods incompatible" without the art. SIDEC04.MIX: gamemd already loads it for side 3 by number (Alpha 2) |
| `[ArmorTypes]`, warhead `EVerses` (Add_new_armor_type.htm) | tags | built 12-12 (alpha8armor.cpp; ArmorType_FindIndex, INIClass::ReadArmorType and WriteArmorType, MapClass::GetTotalDamage, and the five targeting reads of Verses: TechnoClass's auto-target check, threat sums, attacker check, fire check and weapon choice): [ArmorTypes] values in order are armor types 11 and on (any key names: "start the list from one and shouldn't skip the numbers" is the modder's part), names case-insensitive and cut at 32 characters, 96 armor types at most with the eleven (the rest not read), read with the rules' [General] (a later read without the section keeps them); an unknown Armor= is "none" as in gamemd; a warhead's EVerses= pieces are read as Verses' (a '%' piece its integer times 0.01, else a number), against armor 11 and on in order, 100% past the list or without the key. The dropship loadout's armor line (Tiberian Sun's screen, unused in YR) shows no custom name. Limit: docs/LIMITS.md |
| `AlternatePrerequisite`, `NegativePrerequisite`, `RequiresTheater`, `IsStolenTech`, `RequiresStolenTech` (New_Prerequisite_System.htm) | tags | built 12-12 (alpha8prereq.cpp; HouseClass::CanBuild and AllPrerequisitesAvailable, BuildingClass::Infiltrate, the house's destructor): read from any techno type's section (lists as Prerequisite= is: generic names included, a name with a space before it not found). A house can build the type with all of Prerequisite= or, when given, all of AlternatePrerequisite= (each entry met as gamemd meets a Prerequisite= one, the BuildLimit still asked), and none of NegativePrerequisite= active (the help's "haven't any building from NegativePrerequisite list"; its example's "havn't both" read the same); CanBuild asks these where it asks Prerequisite= (a human's house: gamemd's AI houses skip that list there) and the AI's AllPrerequisitesAvailable asks them of its buildings. RequiresTheater= (the six theater names; an unknown one sets none) and RequiresStolenTech= (a building type) are asked of every house beside gamemd's RequiresStolen...Tech. A spy entering a building with IsStolenTech=yes steals its technology for its house before any other effect ("greater priority, than another spy-in-building logics"), with EVA_TechnologyStolen, EVA_BuildingInfiltrated and EVA_NewTechnologyAcquired as gamemd's tech buildings say them (Spyable= still decides whether a spy can enter); the thefts end with the house and are not kept in a saved game (the library saves nothing) |
| `Type=EMPulse` with `NoAction` (Using_the_new_EMPulse_SW.htm) | tags | built 12-12 (alpha8super.cpp; SuperClass::Launch, SuperWeaponTypeClass::MouseOverObject): as Alpha 3's Type=Fire (the house's building with EMPulseCannon=yes and the superweapon as its SuperWeapon= or SuperWeapon2= fires its Primary at the cell as gamemd's pulse cannon does) with the "range limit": only such a building whose Primary reaches the cell (measured as the building measures its own reach), the first of the house's; with none, nothing fires and the superweapon stays ready. NoAction= (an action name, custom ones included) is the cursor where none of the player's reaches, so a click there fires nothing (unless another superweapon has that Action=) |
| `Type=Upgrade` with `UpgradeType`, `UpgradeRadius`, `UpgradeValue`, `Animation` (Using_the_new_Upgrade_SW.htm) | tags | built 12-12 (alpha8super.cpp; SuperClass::Launch): every object on the map, of any house as with the crates, within UpgradeRadius= cells (an integer; distance from the cell's centre, whole leptons, as the crates measure) gets each listed upgrade by UpgradeValue= (1.0 by default), again at each use: ARMOR and FIREPOWER multiply its armor and firepower multipliers ("Strength= upgraded" as the armor crate does it); SPEED a moving object's speed multiplier, not an aircraft's (as the speed crate); CLOAK lets it cloak with exactly 1.0, else takes that away; VETERAN one rank per whole step of the value for a Trainable object (the veteran crate's loop); HEAL the health it lacks times the value, at most full (the help's formula, "(current object health - object type health) * UpgradeValue", is never positive; its "Add health points" is read). UpgradeDuration= is not read ("isn't supported in RP 1.10"). Animation= then plays at the cell as Type=Animation's |
| `Type=HunterSeeker` with `[General] HSBuildings` (Using_the_HunterSeeker_SW.htm) | tags | built 12-12 (alpha8super.cpp; SuperClass::Launch, UnitClass::Update): the house's side's Hunter= vehicle comes out on the nearest free cell (as a building puts out a unit) by one of the house's HSBuildings= buildings, picked by the scenario's generator ("you can't determine where"; none, or no Hunter=: nothing), and attacks the target gamemd's fly locomotor picks for a hunter seeker (its Acquire_Hunter_Seeker_Target, left from Tiberian Sun and called by nothing in gamemd: a living, visible, legal object of a house not allied to the owner, at random; in a multiplayer game a human's hunter prefers units, buildings, infantry and aircraft of houses not MultiplayPassive, and a computer's with a chosen enemy hunts only that house). That is the help's "automatic set unit target"; the cell clicked is not used. gamemd's HunterSeeker=yes vehicle never fires (its fire check always answers out of range); in a series-8 game one fires its Primary when that is Suicide= and reaches its target (gamemd's Suicide kills the firer, so its DeathWeapon= and death effects do the harm), and destroys itself without a target ("if target will be destroyed, hunter will self-destroy"; this holds for any HunterSeeker=yes vehicle, one placed on a map too, so give a hunter Selectable=no as the help says) |
| `IsNormalPlane`, `DescendProximity`, `AscentSpeed` (Adding_a_non_helicopter_plane.htm) | tags | built 12-12 (alpha8misc.cpp; FlyLocomotionClass's flight update): read from any techno type's section, used only with IsNormalPlane=yes (the help: "This logic don't work very good"; modelled). AscentSpeed= (leptons a frame, more than 0) replaces gamemd's climb of 20 a frame (10 loaded, 16 for a dropship), so the plane climbs as it flies; DescendProximity= (leptons): within that distance of where it flies, when gamemd lets it come down there (the fly locomotor's own test, the one that also slows it by SlowdownDistance), its flight level is the type's in proportion to the distance left (at least 1), so it glides down; farther, or not coming down, the type's flight level again (climbing at AscentSpeed=) |
| `LaserSize`, `IsBigLaser` (Laser_Improvements.htm) | tags | built 12-12 (alpha8misc.cpp; TechnoClass::Fire): only for a weapon with IsHouseColor=yes (the help; gamemd draws a beam's width and support only for such a beam). LaserSize= more than 0 is the beam's width (gamemd's: 2, a prism tower's 3 or 5; the help: no drawing change, "totally black edges" when wide); IsBigLaser=yes (gamemd reads it and does nothing with it) gives "the same effect as prism tower laser with support beams": width 5 (LaserSize= still wins) and drawn as a supported beam |
| Warhead `IronCurtain` (WarheadTags.htm) | tag | built 12-12 (alpha8misc.cpp; TechnoClass::ReceiveDamage): instead of its damage, the object gets the Iron Curtain as the superweapon gives it (its own IronCurtain: infantry and Organic= units are killed as the superweapon kills them; none for an immobilized foot, as the superweapon skips one) for as many frames as the damage (the help: Damage= is the duration and "depend from a lot of other things, like Verses, PercentAtMax": the damage as it reaches the object, its armor multipliers and the warhead's verse for its armor applied, as gamemd's Psychedelic warhead turns damage into frames). Asked after gamemd's immunities and ally checks; an object under the Iron Curtain already is not reached (any damage stops there), and healing is not turned. The help's advice against durations under 150 frames is the modder's |
| The 1.10 help's rewording of pages series 1 to 7 built from (audit 12-12: every page diffed against the CE help) | review | nothing changes: `Cursor=` adds "Use only new action types with it" (advice: the page still explains why a stock action shows another image); the EVA keys' page now says "for most super weapons" and drops "SpyPlane support only ready voice" (its other page still "for SW Clones", "NOT ALL SuperWeapons are supporting all voices"; kept as Alpha 2 to 8 built them, the new clones' ready line included); `AACombat` names the `Fighter=yes` and `AA=yes` projectile Alpha 6 already asks for; the EMP page drops its LargeVisceroid/SmallVisceroid line (gamemd's own pulse, untouched); `[ImmunityTypes]` adds "Only 200 different immunities is supported" (the library keeps no limit: a mod for 1.10 has at most 200); `[MouseCursors]` adds "Maximum length of NewActionName is 32 chars" (names are kept to 31 characters, the same on both sides of a lookup); AITargetingType drops DropPod from NewParaDrop's default (no DropPod superweapon in any RockPatch help; NPatch 1.00 adds one); string tables add "Rock Patch is using special csf file for own strings. You must not edit this file" (the library's own strings are in code: nothing to edit); the countries page counts the 32 with the passive ones (as built) |

### Beta 1 (NPatch 1.00)

Beta 1 is NPatch 1.00 (NP-1, 2007-07; the installer and its MDK), from
its help (NP_1_00_MDK/NPatch_chm). NPatch carried RockPatch 1.10 on: its
help is 1.10's with the name changed, a page added and the changes below,
so Beta 1 has every Alpha 8 change it kept (`Library::Alpha_Series()` is
8 with it; an Alpha series chosen with it gives way: the families are
one line of executable patches). `Library::Beta_Series()` is 1; sources
`src/library/beta1*.cpp`, and the Alpha code a change replaces asks for
it. NPatch's own family per the owner's list; one Beta and one Alpha may
both be named, Beta then wins. Every change the 1.00 help lists is built
(12-12); none was checked in a game.

| Change | Kind | State |
|---|---|---|
| `[General] LoadSpecialYuriUI` → `[UISettings] UseSpecialThirdUI` (Use_UISettings.htm, Using_sidec03.mix_for_Yuri's_GUI.htm, "for Third side GUI") | rename | built 12-12 (beta1.cpp; Alpha 1's side archives): the third side (side 2, Yuri's in the game's rules) keeps its own archives and files as Alpha 1 gives them, from the new key only ([General]'s no longer read) |
| `ScreenshotFileName` "not work in NPatch 1.00" (Changing_the_screenshot_file_names.htm) | withdrawal | built 12-12 (Alpha 5's screenshot name): gamemd's SCRN%04d.pcx names |
| NPATCH.MIX (the installer's only data file, put in the game folder; no ROCKPATCH.MIX) | vanilla change | built 12-12 (Alpha 7's archive): NPATCH.MIX opened where Alpha 7 opens ROCKPATCH.MIX (not read with Beta 1), when it exists. Modelled from the installer (the help's CE line about ROCKPATCH.MIX is gone and names no file) |
| Side `PowerPlant=` default for the second side `NodRegularPower` (Using_the_new_AI_PS.htm; 1.10 named "NodPowerPlant"); "You can list one power plant twice and it will be selected more often" | changes | built 12-12 (Alpha 8's AI power plant): without PowerPlant= the second side's plant is the rules' NodRegularPower (gamemd's NodAdvancedPower test, which Alpha 8 kept, gone). A plant listed twice in PowerPlants= already counts twice in Alpha 8's pick |
| EMPulse: "Range limit logic works ONLY with human players, AI players are ignoring any range limitations" (Using_the_new_EMPulse_SW.htm) | changes | built 12-12 (Alpha 8's EMPulse): for a house no human controls, the first building with EMPulseCannon=yes and the superweapon fires whatever the distance |
| `UpgradeDuration` and its "isn't supported" note gone (Using_the_new_Upgrade_SW.htm); `LStormDisableUnits` gone; `SovietAdvancedPower` no longer listed; Hunter= "for all sides ... If no hunter specified, you will have IE" | review | nothing changes: none was built (Alpha 7 and 8 left the first two out, Alpha 8 dropped the third); a side with no Hunter= releases nothing, as in Alpha 8 (no internal error reproduced) |
| Hunter Seeker: no `Suicide=` weapon needed; `[General] HunterSeekerDetonateProximity`, `HunterSeekerDescendProximity` ("If you want customize Hunter flight"); a Hunter= unit without `HunterSeeker=yes` "created near building and have guard mission" (Using_the_HunterSeeker_SW.htm) | tags, changes | built 12-12 (beta1.cpp; Alpha 8's hunter): the keys are read with the rules' [General] (a later read without one keeps it; 0, the default, turns each off: the help gives no values). Within HunterSeekerDetonateProximity= leptons of its target (the engine's three-dimensional distance) the hunter detonates: its Primary fired at the target, then it is destroyed as when it has no target (DeathWeapon= and Explosion= with it; the help: "you can specify DeathWeapon= and other like this tags"); a Suicide= weapon in range still fires as in Alpha 8. A hunter flies as an IsNormalPlane=yes plane with HunterSeekerDescendProximity= and HunterSeekerAscentSpeed= (with neither given, as gamemd flies it), diving at its target within the proximity whether or not gamemd's fly locomotor would let it come down. A Hunter= unit without HunterSeeker=yes is put out in guard, no target sought (and not destroyed without one). Modelled: what "detonate" does, and the dive |
| Planes' `DescendProximity`/`AscentSpeed`: "The default values or if you set this tags to zero are stored as HunterSeekerDescendProximity and HunterSeekerAscentSpeed in General section" (Adding_a_non_helicopter_plane.htm) | changes | built 12-12 (alpha8misc.cpp): an IsNormalPlane=yes plane's key 0 or not given is [General]'s (0 there too: gamemd's climb, no glide, as Alpha 8) |
| Building art `Palette=` with the theater's suffix (TEM SNO URB UBN DES LUN) (Anims_Palettes.htm) | tag | nothing to build: gamemd's own key, as the help describes it (Palette=MY loads MYTEM.PAL in the temperate theater, and so on), with Alpha 1's palettes without a limit (1.03, kept in Beta 1). Animations keep Alpha 7's full file name (Palette=test.pal), as the same page says |
| `Type=DropPod` with `DropInf`, `DropInfNum`, `DropUnits`, `DropUnitsNum`; SMOKEY needed (Adding_a_new_DropPod_SW.htm) | tags | built 12-12 (beta1super.cpp; SuperClass::Launch): a superweapon with Type=DropPod (any case; read at the end of LoadFromINI, kept by its ID; another Type= ends it, a missing key keeps its value) fired at a cell sends its infantry, then its vehicles, each as many as its number, down one to a pod by gamemd's own drop pod: FootClass::RideDropPod (no executable code calls it) and the drop pod locomotor (the fall from [General] DropPodHeight along DropPodAngle, DropPodWeapon's smoke and fire, the landing with DropPodPuff and DropPod's animation; "you should add a SMOKEY animation otherwise you will have a IE": gamemd reads past its list without one, here no smoke). The first pod lands on the cell nearest the target the first object can stand on, each next one on the first neighbour of the last on the map (gamemd's placing of a drop-pod team's objects); in guard after. Modelled: a list whose count is not its numbers' drops none (as gamemd's paradrop lists); names that make no type passed over; "not recommended to set greater than 3" is the modder's. Its Action=, EvaReady= and the rest as the other clones'. Not checked in a game |
| `AITargetingType` for the new kinds (1.10's Making_the_AI_use_custom_SuperWeapons.htm: 0 "No action at all (default for most of new SW)", "you can change targeting value for any kind of SW"; NPatch's DropPod likewise) | tags | built 12-12 (Alpha 3's AI_Kind): EMPulse, Upgrade and HunterSeeker clones (Alpha 8) and DropPod clones (Beta 1) are fired by the AI as Alpha 3 fires the other clones when AITargetingType= is given (Alpha 8 had left its three out) |

### Beta 2 (NPatch SE)

Beta 2 is NPatch Special Edition (NP-2, builds #0020 to #0022,
2007-09 to 2008-01; "internal version 1.05"), from its help (the SE MDK
with its Update 1, NP_SE_MDK_1/NPatch_chm). Its help is 1.00's with the
name changed, six pages added and the changes below (every other page
diffed 12-12: only the name in the footer), so Beta 2 has every Beta 1
change it kept (`Beta1::In_Series()` is true with it; `Beta_Series()` is
2). Sources `src/library/beta2*.cpp`. Every change the SE help lists
is built (12-12); none was checked in a game.

| Change | Kind | State |
|---|---|---|
| `[MenuColors]` deprecated ("MenuColors system was deprecated. You should use a new system instead."; Important_Changes.htm): `[UISettings] UseDropDownColors` with `[Colors]` `MPC01` to `MPC16` (Customizing_the_Dropdown_Colors.htm, Use_UISettings.htm) | changes | built 12-12 (beta2.cpp; Alpha 1's and Alpha 7's menu colours): [MenuColors] is not read; with UseDropDownColors=yes (no by default; read with the rules' [General], a later read without it keeps it) each MPC entry given in [Colors] (hue, saturation, value; "Position in list isn't important") is the colour of its place in the player colour lists (its hue, saturation and value turned into red, green and blue as gamemd turns a colour scheme's base colour) and the house colour of that place (the entry's 53-shade scheme, as gamemd makes each [Colors] entry's); MPC09 the observer's (and random's, as gamemd's table puts random with the observer). "Engine automatically calculate number of colors (it can be from 8 up to 16)": modelled as MPC10 to MPC16 as many as are given in a row (Alpha 7's colours 9 to 15, its labels STT:PlayerColor9 and on), and one of MPC01 to MPC09 not given keeping gamemd's colour there. "Don't use a "0,0,0" color anywhere" is the modder's. Not checked in a game |
| `Prerequisite2=` (New_Prerequisite_System.htm: "OR have all buildings in Prerequisite2= list") | tag | built 12-12 (Alpha 8's prerequisites): read as AlternatePrerequisite= is, a third list asked wherever that one is (HouseClass::CanBuild, the AI's AllPrerequisitesAvailable) |
| The fourth side's files as the MDK's Update 1 spells them ("Adding new side fixed file names": `MP04SCRNLBARyy.PCX`, `PUDLGBG04.SHP`; Adding_a_new_Side.htm) | rename | built 12-12 (Alpha 8's fourth side UI): with Beta 2 the bars are MP04SCRNLBAR01.PCX to MP04SCRNLBAR10.PCX and the dialog PUDLGBG04.SHP (gamemd's own spellings: mpascrnlbar01.pcx, PUDLGBGA.SHP). Alpha 8 and Beta 1 keep their helps' names (open: whether those executables already read these) |
| `[UISettings] UseNewMainMenu` (default yes) with `MainMenu.ini` (NewMenus.htm) | tags | built 12-12 (beta2menu.cpp; Game::Main_Menu): the key read from the rules file as the main menu opens (it opens before any game reads the rules' sections). On, with a MainMenu.ini (loose or in a MIX) holding [MainMenu], the main menu is gamemd's own graphic menu (GraphicMenu, the engine of its WDT theater choice screens, whose keys the help lists: Background as VQA, BIK or PCX, Theme, items "0" to ItemMax, Type Image, Shortcut or Anim with ID, Origin, ActiveRect, Image, Highlighted, HighlightSound, SelectVQ, Keys, Palette, Loop, Rate) and the chosen item's ID is the answer gamemd's own menu gives (1 single player, 2 WOL, 3 LAN, 4 movies and credits, 5 options, 6 exit with the question, 7 fast exit, 8 new campaign, 9 load, 11 skirmish, 13 sneak peeks, 14 movies, 15 credits: the help's table is gamemd's answer codes), so the help's "Back on Skirmish shows the Single Player menu" holds. Where the help and gamemd's engine differ the help is followed: no Background is Title ("default Title.PCX"), and shortcut keys written "ctrl+v" are taken as the engine's "ctrl-v" (both work). Modelled: as the menu ends the random straw is seeded and the dialog frame redrawn as after gamemd's own menu. Not checked in a game |
| `CrewType=`; `Crewed=yes` on aircraft, the crew dropped by parachute (Pilot_from_destroyed_aircraft.htm) | tags | built 12-12 (beta2crew.cpp; TechnoClass::GetCrew, AircraftClass::ReceiveDamage): CrewType= (read from any techno type's section; a later read without it keeps it; a name not in [InfantryTypes] gives none, "InfantryType must be defined in the list") is the type's crew whatever the side, where GetCrew picks the side's ([General] AlliedCrew, SovietCrew, ThirdCrew, Alpha 3's FourthCrew); its 15-in-100 Technician for an armed type and a construction yard's Engineer stay ("you will have also some units from Engineer= tag"). A destroyed Crewed=yes aircraft gives one of its crew, down by parachute from where it was (gamemd's ObjectClass::SpawnParachuted: none where the soldier cannot stand, "if plane will be destroyed above building, you will have no crew"); modelled on a vehicle's wreck: the rules' CrewEscape the chance, none with passengers, the survivor's health 5 to half its Strength. Not checked in a game |
| `[UISettings] UseTogglePower`, `NoRepairButToggle`; building `TogglePower=`; the "Toggle power" key; POWEROFF.SHP (TogglePower.htm) | tags | built 12-12 (beta2power.cpp; Game::Init_Commands, the sidebar's repair button, TechnoClass::DrawExtras): gamemd keeps its forerunner's power toggle whole (DisplayClass::SetTogglePowerMode, building TogglePower= read, the PowerOn and PowerOff events, action 0x21 and its cursor, BuildingClass::GoOnline and GoOffline) but nothing turns the mode on. With UseTogglePower=yes in rulesmd.ini itself (read as the commands are made; "It have no effect in secondary rules files") the "Toggle power" command (Interface category; keyboardmd.ini `TogglePower=`, modelled: the help names no key) turns the mode on and off; with NoRepairButToggle=yes as well the sidebar's repair button does so in place of the repair mode ("the button is still using repair.shp image ... and repair hotkey is still working"). A building that is off and can be (Drain= above 0 or Powered=yes) shows POWEROFF.SHP over it in the mouse's palette (MOUSEPAL.PAL, as the help says) as gamemd draws the wrench over one being repaired, its frames in turn at the wrench's rate; so does one a temporal weapon has put off ("you will see poweroff anim"). The cursor ("You should redefine a standard 'heal' cursor") is gamemd's. Not checked in a game |
| Weapon `IsBeam=`, `BeamValue=` (Custom_beams.htm, BVG.htm) | tags | built 12-12 (beta2beam.cpp; WaveClass::DrawSonic and Update): IsBeam=yes (read with the weapon; a later read without a key keeps it) makes the weapon gamemd's sonic wave ("like magnetron and sonic beams": IsSonic=yes, so fired, aimed and drawn as one) whose ripple shades the picture behind it by BeamValue's bits, as the help's own generator page (BVG.htm's script) makes them: 0x01 red changed and 0x02 raised (else lowered), 0x04 and 0x08 green, 0x10 and 0x20 blue (3 x 3 x 3: "one color from 27 available colors"), each by the amount gamemd's sonic ripple raises green and blue (gamemd's sonic wave is BeamValue 60); 0x40 "Damage objects on all beam length": the wave's own damage to the cells it crosses (gamemd's: the firer's first weapon's AmbientDamage= and Warhead=), without it only the weapon's shot. Modelled: the wave's beam is its firer's first weapon's, as gamemd's wave takes its damage from that weapon. Not checked in a game |
| Building `ChronoBay=`, `DropPodBay=`, `ParaDropBay=` with `ParaDropPlane=`, `WholeBib=` (Using_a_new_factory_type.htm) | tags | built 12-12 (beta2bay.cpp; BuildingClass::KickOutUnit): read from any techno type's section (a later read without a key keeps it; ParaDropPlane= an aircraft type, "Supported only Aircraft types", another name none). A building with one and no WeaponsFactory=yes ("The building must not have WeaponsFactory=yes"; one kind a building, the help's order) lets its vehicles and infantry out its own way, past gamemd's test for a free radio link and its refinery's harvester: the chrono bay's appear where gamemd puts a war factory's product (BuildingClass::GetExitCoords: "Initial position is specified by ExitCoord="), with the rules' WarpIn animation and ChronoInSound, then move to the exit cell gamemd finds (FindExitCell; none: not let out yet), a computer's then guarding the area of the place its house sends it, as gamemd's own non-factory exit; the drop pod bay's come down by gamemd's drop pod (Beta 1's) onto that exit cell (modelled: gamemd's pod blows up landing without room, as on the foundation ExitCoord= points into; WholeBib=true, "not described", may be what made room there: read, nothing done); the paradrop bay's fly in aboard a ParaDropPlane= plane as gamemd's paradrop sends its plane (Create_Paradrop: from the house's edge, ParadropApproach) and are dropped near the building ("Related tags: ParadropRadius"); a lost plane loses the product ("no money returns"). "AI don't support this logic" is the modder's: the same for every house. "Exit path is not supported" holds: no roll-out. Not checked in a game |

### Beta 3 (NPatch AE)

Beta 3 is NPatch Autumn Edition (NP-3, build #0011, 2008-01; "internal
version 1.07"), from its help (the AE MDK, NP_AE_MDK/NPatch_chm). Its help
is SE's with the name changed and the changes below (every page diffed
12-12: the others differ in the footer only), so Beta 3 has every Beta 2
change (`Beta2::In_Series()` is true with it; `Beta_Series()` is 3).
Sources `src/library/beta3*.cpp`. Every change the AE help lists is
built (12-12); none was checked in a game.

| Change | Kind | State |
|---|---|---|
| Side sections replace the fourth side's keys ("Old Fourth side tags NO LONGER SUPPORTED"; "You can also change any items from existing sides under side section"; Adding_a_new_Side.htm, Important_Changes.htm): `SurvivorDivisor=`, `Crew=`, `Disguise=`, `BaseDefenseCounts=`, `BaseDefenses=`, `ParaDropNum=`, `ParaDropInf=` (with 1.10's `PowerPlant=`, Alpha 8) | tags | built 12-12 (beta3side.cpp; through Alpha 3's hooks, BuildingClass::GetCrewCount, the disguises of TechnoClass::Init and InfantryClass's two, SuperClass::Launch's paradrop): each side's own section (its [Sides] name), read with the rules' [General] for sides 0 to 5 ("allow to add three new sides (Fourth, Fifth and Sixth)"; a later read without a key keeps it), answers for its side whatever its number where gamemd asks its Allied, Soviet and Third keys: the crew (before a type's own CrewType=), the disguise, the AI's defence counts per difficulty (0 past the list) and its defences (taken as gamemd takes its lists: owner, tech level, prerequisites), the paradrop's infantry and numbers (lists of other lengths drop none; the American paradrop stays the country's), and the survivors, counted with the side's divisor as gamemd counts with its own (0: none; doubled when captured; the refund over it, 1 to 5). [General] `FourthCrew`, `FourthSurvivorDivisor`, `FourthBaseDefenseCounts`, `FourthDisguise`, `FthParaDropNum`, `FthParaDropInf` and [AI] `FourthBaseDefenses` are no longer asked. A name that makes no type is none (gamemd's stands). Not checked in a game |
| Up to six sides: `[Colors]` `S03Load` to `S05Load` (`FourthLoad` gone, "Default value is SovietLoad= color"); the side files `MPxxSCRN.SHP`/`.PAL`, `MPxxSCRNLBARyy.PCX`, `SxxSCORE.PAL`, `SxxSCRBK.SHP`, `SxxSCRA.SHP`, `SxxSCRT.SHP`, `PUDLGBGxx.SHP` with `DIALOGxx.PAL` ("xx is ONE-BASED side number"), `_StillUseYuriUI` for each (Adding_a_new_Side.htm, LoadColors.htm) | tags | built 12-12 (beta3ui.cpp; Alpha 8's fourth-side UI and Alpha 2's load colour): sides 3 to 5 each show their own single-player and multiplayer score screens, score bars and message dialog as Alpha 8 shows the fourth side's, every file by the side's one-based number (MP05SCRN.SHP, S06SCORE.PAL, PUDLGBG05.SHP with DIALOG05.PAL; the bars and dialogs of all three read with gamemd's own, a missing one left out), and [Maximums] `_StillUseYuriUI=true` gives all three Yuri's. The loading screen's text colour of sides 3 to 5 is the [Colors] `S03Load`, `S04Load`, `S05Load` scheme, gamemd's SovietLoad without one; `FourthLoad` is no longer asked. Modelled: the number in SxxLoad is the side's zero-based one, as the new-side page lists them ("S03Load= - for fourth side"), where LoadColors.htm says "ONE-BASED". A seventh side and later keep gamemd's (Yuri's) UI. Not checked in a game |
| `SIDECxx.MIX` ("one-based side number"), `AIBasePlanningSide` 3 to 5, AI triggers' side "ONE-BASED" (Adding_a_new_Side.htm) | none | nothing to change: gamemd loads SIDEC%02d.MIX by the side's number for any side, picks a side's walls and buildings by AIBasePlanningSide whatever its number, and passes any trigger side past 3 (as for Alpha 2 and Alpha 3's fourth side) |
| evamd.ini `SideName=` (`Fourth=` gone): "S[XX][SideName].WAV ... [XX] - ZERO-BASED side number" (Adding_a_new_Side.htm) | tag | built 12-12 (beta3ui.cpp; VoxClass::LoadFromINI, GetFilename): each line's SideName= (8 characters, as its other names) gives sides 3 to 5 (EVA index 3 to 5, the player's side) the file "s" + the zero-based side number + the name (s03c001.wav, s04c001.wav, s05c001.wav for SideName=c001, as the help's example); a line without it is silent for them ("you won't listen any EVA voices in game at all"); Fourth= is no longer asked. Not checked in a game |
| `-MOD<path>`: "launch mods from any folder" (ExtendedCommandLineSwitches.htm) | switch | built 12-12 (beta3mod.cpp; Library::Start_Up, CDFileClass::SetFileName): read as the game starts (any letter case; the last one given), the folder after it with a trailing separator. Every file the game looks for by a name of its own (no drive or root; loose files, the archives and the INIs alike) is looked for in the mod's folder first, then where gamemd looks (its own folder, then its search paths); a file whose search is off is not. Modelled: a file the game writes anew goes where gamemd puts it, and the switch does not stand for -CD (gamemd asks for a disc unless -CD was given). Not checked in a game |
| `DisableLoadScreenText` "Can be placed only in primary rules file" (Misc.htm) | change | built 12-12 (Alpha 4's key): read from the rules file itself (CCINIClass::INI_Rules) only; a map's or a game mode's [General] no longer changes it |
| `ScreenshotFileName` "NO LONGER SUPPORTED in NPatch. Reason: Upcoming multi-mod support." (Changing_the_screenshot_file_names.htm) | withdrawal | nothing to do: not read since Beta 1 ("not work in NPatch 1.00": gamemd's SCRN%04d.pcx names) |
| Country `Side=` "MUST" be set (Adding_new_playable_Countries.htm) | note | nothing to change: gamemd reads a country's Side= (HouseTypeClass::LoadFromINI) and takes its side from it; the help asks modders to give it |
| Drop-down colours: "You can't skip any color - you must define order" (Customizing_the_Dropdown_Colors.htm) | note | nothing to change: Beta 2's model already stops the colours past 9 at a gap |
| Notes: the nuke clone "isn't recommended", the paradrop's "Dropped units will placed between cells ... known bug of NP", the Psychic Dominator clone's error text an "engine limitation" (Adding_a_new_Nuke.htm, Adding_a_new_ParaDrop.htm, Adding_a_new_Psychic_Dominator.htm) | notes | nothing to build: warnings about earlier releases' clones, no change in AE |

### Gamma 1 (Ares 0.1 to 0.1p1)

Gamma 1 is Ares 0.1 (2010-05-17) and 0.1p1 (2010-06-27, a crash fix of
its own code only; the manuals are the same), from the release's
`AresManual.html` (re/survey/downloads/ares-docs/0.1). Ares is its own
family: it carries none of RockPatch's or NPatch's changes ("not intended
to be used in conjunction with any third party patch"; its Appendix C
lists the RockPatch/NPatch features it does not have), so choosing
Gamma 1 chooses no Alpha or Beta change. Sources `src/library/gamma1*.cpp`.
Built in parts, the vanilla changes first (rule 5 of "Survey first"); the
part letters are the build order.

| Change | Kind | State |
|---|---|---|
| Temporal warheads earn no experience for killing friendly units (Type 1) | fix | built 12-12 (TemporalClass::Update): the owner gains nothing for erasing one of its own house or an ally's (HouseClass::IsAlliedWith, as a kill's worth is figured) |
| `PrismSupportModifier` no longer multiplied by 100 when a map's or game mode's `[General]` leaves it out (Type 1) | fix | built 12-12 (RulesClass::Read_General): without the key the field is put back after gamemd's read (the read times 100 over 100) |
| A MakeInfantry animation whose infantry cannot be placed is deleted (no leak; Type 1) | fix | built 12-12 (AnimClass, the end of its play): when the infantryman cannot be set down the animation and the infantryman are deleted, instead of the animation waiting on its last frame with a new infantryman made every frame |
| Spying a War Factory gives veteran cameos to vehicles a War Factory builds only, not naval ones (Type 1) | fix | built 12-12 (gamma1.cpp; TechnoTypeClass::GetCameo): with "Initial Veteran Cameos" below. A naval vehicle (and a building that undeploys, Naval=yes) gets no veteran cameo for a spied war factory, as UnitClass gives it no veterancy |
| Secret Lab boons picked at random for each lab, independently; more labs than boons no longer leaves them all empty (Type 1) | fix | built 12-12 (ScenarioClass::Assign_Secret_Labs): each lab draws from SecretInfantry, SecretUnits and SecretBuildings together (Scenario's Random), the same boon possibly twice, however many labs. The owner's buildable boons are left out with part b |
| The AI's WeatherStorm and Nuke superweapons ignore cloaked objects as targets (Type 1) | fix | built 12-12 (HouseClass::PickIonCannonTarget, the pick both use): a cloaked techno or a fully translucent building is passed over (gamemd gives it a random worth up to the best + 10, and draws for it) |
| No guard order to enemy harvesters (Type 1) | fix | built 12-12 (Game::GuardSelected): the harvester and slave-miner pass gamemd gives by kind alone goes only to the player's own |
| A parasite that destroys an airborne unit appears at its height and falls (Type 1) | fix | built 12-12 (ParasiteClass::ExitUnit): set down out of a victim in the air (ObjectClass::IsInAir), it is raised to the victim's height and dropped as a bomb (DropAsBomb: C4Warhead with its whole health on landing) |
| Verses' 0%/1%/2% special values applied consistently (Type 1) | fix | built 12-12 (TechnoClass::CanAutoTargetObject and CanRetaliateToAttacker): gamemd compares the value with the floats 0.02 and 0.01, which exactly 2% and 1% pass (the float is a little smaller); the library compares with the doubles, so 2% acquires nothing and 1% does not retaliate. 0% (no force fire) was already exact |
| A unit pulled by a Magnetron plays no MoveSound (Type 1) | fix | built 12-12 (FootClass::Update): no move sound while IsBeingManipulated |
| Amphibious infantry inside an open-topped transport play no Enter/ExitWaterSound (Type 2) | fix | built 12-12 (InfantryClass::PlayAnim): riding an open-topped transport, its land-or-water state follows without a sound |
| Buildable Secret Labs pick a boon the owner cannot build (Type 2) | fix | built 12-12 (BuildingClass::Unlimbo; gamma1type2.cpp): a lab placed in the game (not while the map loads) without a boon draws as it is placed, among the boons its owner cannot build (HouseClass::CanBuild not Buildable); the map's labs draw the same way for their owners (part a's draw); none when every boon is buildable. Modelled: drawn as the lab is placed (the manual's "at the time the Secret Lab was placed"), before its owner lists it |
| A cancelled buildable Construction Yard no longer raises an internal error (Type 2) | fix | not built 12-12: no fault found by reading the cancel path (FactoryClass::AbandonProduction deletes the unplaced building under ScenarioInit; ~BuildingClass and Limbo hold no construction-yard case); nothing changed until a failing case is found |
| Animations' `Warhead=` used for their damage (defaults: FlameDamage2, C4Warhead for INVISO; Type 2) | fix | built 12-12 (AnimClass's damage over time): its Warhead= when given, else C4Warhead for INVISO and FlameDamage2 |
| Units a country makes veteran get veteran cameos (Type 2; built with part a) | fix | built 12-12 (with the naval cameos above): VeteranInfantry, VeteranUnits and VeteranAircraft of the player's country show AltCameo |
| Vehicles can overpower buildings (Type 2) | fix | built 12-12 (BulletClass::Detonate, ElectricAssault): a vehicle's hit lists it on the building as infantry's does (BuildingClass::Overpowerers reads only the techno's Target) |
| An open-topped transport decloaks when a passenger fires a DecloakToFire weapon (Type 2) | fix | built 12-12 (TechnoClass::Fire): a passenger's DecloakToFire shot uncloaks the cloaked (or cloaking) transport |
| RadBeams and waves drawn from the firing weapon's FLH; sonic ambient damage from the firing weapon (Type 2) | fix | built 12-12 (TechnoClass::Fire, FireRadBeam; WaveClass's travel and DamageArea): the beam and the wave keep the firing weapon's index; gamemd uses weapon 0 for the FLH and for a wave's Warhead= and AmbientDamage= |
| Ivan bombs attached by any kind of unit (Type 2) | fix | built 12-12 (BombListClass::Plant): any techno plants (gamemd: infantry only); the Dynamite cursor is unchanged |
| Upgrades satisfy prerequisites and a superweapon's AuxBuilding (Type 2) | fix | built 12-12 (HouseClass::CanBuild; BuildingClass::FirstActiveSWIdx, SecondActiveSWIdx and the "detected" line as it is placed): an upgrade on any of the house's buildings counts (placed, powered, not being sold, as gamemd asks of its one), in Prerequisite= and in the generic lists; a superweapon's AuxBuilding counts one in place. Not the AI's own check (AllPrerequisitesAvailable) |
| More than one custom `Palette=` (Type 2) | fix | built 12-12 (TechnoTypeClass::Load): a second techno palette scheme no longer ends the game (as Alpha1's extra palettes) |
| Factory load sharing across every building with the same Factory= and Naval= (Type 2) | fix | built 12-12 (BuildingClass::KickOutUnit, a busy war factory): an idle building of the same Factory= and Naval= lets the vehicle out (gamemd: the same type only); the "kennel hack" stops working, as the manual says |
| "New construction options" only with a factory for the unit (Type 2) | fix | built 12-12 (BuildingClass::UpdateConstructionOptions): a cameo is added (and announced) only when TechnoTypeClass::FindFactory finds the player a factory for it, as StripClass::Recalc asks before taking one off; one cause of the bug, as the manual says |
| Mind control, parasite and temporal weapons set up in the Secondary slot too (Type 2) | fix | built 12-12 (TechnoClass::Init): the secondary weapon's CaptureManager, parasite or temporal is set up when the primary set none of that kind up (the primary's comes first; two of a kind stay unsupported, as the manual warns) |
| DestroyAnims remap to the house colour and cause no reconnection errors (Type 2) | fix | remap built 12-12 (BuildingClass's death, AnimClass::Draw): a DestroyAnim with AltPalette= draws in its building's owner's colour scheme (gamemd: the first scheme). Reconnection errors: not built: every DestroyAnim draw reads the synced generator and no client-only input was found by reading; nothing changed until a failing case is found |
| Buildings and infantry reload Ammo; Hospital and Armory too (Type 2) | fix | built 12-12 (TechnoClass::Fire, BuildingClass::Update and the Hospital's and Armory's uses, InfantryClass::Update): a shot or such a use starts the reload timer (as UnitClass::Fire does) and TechnoClass::Reload adds one when it runs out; the building's instant refill when empty goes, and Hospitals and Armories (their uses spend Ammo) reload as well |
| Deploying vehicles and their buildings count toward each other's BuildLimit; hijackers inside vehicles count toward theirs (Type 2) | fix | built 12-12 (HouseClass::CanBuild): a type's DeploysInto= buildings or UndeploysInto= vehicles count toward its BuildLimit (positive limits). Hijackers inside vehicles: gamemd counts them already (CanBuild counts the house's vehicles whose HijackerInfantryType is the hijacker); nothing changed |
| No limit on the infantry, vehicle and aircraft type lists (the 100-unit bug; Type 2) | limit | built 12-12 (HouseClass::AI_VehicleConstructionUpdate, AI_InfantryConstructionUpdate, AI_AircraftConstructionUpdate): the AI's production pick keeps its three 100-entry tables and the entries from 100 on in the library (gamemd counts a type at 100 or above into the next table and further up writes over its frame). The sidebar's 75 cameos per tab (the "Whiteboy bug") stay, as in Ares |
| Loose PKT files not duplicated; missionsmd.pkt overridable from expandmd##.mix, loaded before langmd.mix (Type 2) | fix | planned (d) |
| `AlphaImage` lights move with their object and have facings (Type 2) | fix | planned (d) |
| Mind-control parasites draw no link (Type 2) | fix | planned (d) |
| `SpyPlane.Count` (default 1) instead of AllyParaDropNum's length (Type 2) | tag | planned (h) |
| `Nuke.Sound` (default DigSound; Type 2) | tag | planned (h) |
| SHP jumpjets' shadows on the ground in the air (Type 2) | fix | planned (d) |
| Paradropped vehicles centred on their cell (Type 2) | fix | planned (d) |
| Aircraft attack aircraft with AA weapons (Type 2) | fix | planned (d) |
| `BaseUnit=` and `BuildConst=` read past their first three entries (Type 2) | limit | planned (d) |
| Infantry inside a destroyed or sold Hospital or Armory come out (Type 2) | fix | planned (d) |
| No AI factory cloning unless `[GlobalControls] AllowParallelAIQueues=yes` (Type 2) | fix, tag | planned (d) |
| Amphibious objects chronoshifted onto water do not sink; unwarpable objects keep their mind-controlled units and spawns under a temporal attack; gates on any `Wall=yes` overlay (Type 2) | fix | planned (d) |
| Performance fixes (pips.shp loaded once, GetCell, start-up logging, the RMG's minimap redraws, fast CPUs, DirectDraw emulation by default; Type 3) | none | nothing to change in behaviour; noted |
| EMP: `[Warhead] EMP.Duration`, `EMP.Cap`; `[TechnoType] ImmuneToEMP` (defaults by kind), the EMPIMMUNE ability; `[General] EMPulseSparkles` | tags | planned (e) |
| SellUnit and PowerToggle actions raise no internal errors | fix | planned (e) |
| Spotlights: `HasSpotlight`, `Spotlight.StartHeight` (250), `.Distance` (1024), `.AttachedTo`, `.DisableRed/Green/Blue/Color` | tags | planned (e) |
| Laser fences work (`LaserFencePost`, `LaserFence`) | fix | planned (f) |
| Firestorm: `Type=Firestorm`, `Firestorm.Wall`, `SubjectToFirestorm` (FSIDLE, FSGRND, FSAIR) | tags | planned (f) |
| `[VehicleType] WaterVoxel=` (XXXXwo.vxl in water) | tag | planned (f) |
| Side sections: `DefaultDisguise`, `Crew`, `SurvivorDivisor`, `AI.BaseDefenses`, `AI.BaseDefenseCounts`, `LoadScreenText.Color`, `ParaDrop.Types`, `ParaDrop.Num` (vehicles too), `Sidebar.MixFileIndex`, `Sidebar.YuriFileNames`; any number of sides; `EVA.Tag` "not yet implemented" | tags | planned (g) |
| Country sections: `File.Flag`, `File.LoadScreen` (%s = width), `File.LoadScreenPAL`, `File.Taunt` (%02i; 16 countries), `LoadScreenText.Name/SpecialName/Brief`, `MenuText.Status`, `RandomSelectionWeight`, `AI.PowerPlants`; up to 32 countries | tags | planned (g) |
| `[WeaponTypes]` section | tag | planned (h) |
| `Beam.Color/IsHouseColor/Duration/Amplitude`, `Bolt.Color1-3`, `Wave.IsLaser/IsBigLaser/Color/IsHouseColor`, `Wave.ReverseAgainst*`, ambient damage for every wave | tags | planned (h) |
| Ivan bombs per weapon: `IvanBomb.Warhead/Damage/Detachable/DestroysBridges/Delay/AttachSound/TickingSound/Image/FlickerRate` (the whole bombcurs.shp) | tags | planned (h) |
| Warheads: `IronCurtain.Duration` (cumulative), `MindControl.Permanent`, `Temporal.WarpAway`, `Ripple.Radius`, `Deployed.Damage`, `AffectsEnemies`, `InfDeathAnim`; `[Animation] MakeInfantryOwner` | tags | planned (i) |
| `[ArmorTypes]` and `Versus.<armor>`, `.ForceFire`, `.Retaliate`, `.PassiveAcquire`; `Verses=` with fewer than 11 values | tags | planned (i) |
| Superweapons: building animations for any superweapon; `Action=Custom` with `Cursor.*`/`NoCursor.*`; `Money.Amount`; `SW.Animation`, `SW.AnimationHeight`; `SW.FireIntoShroud`; `EVA.Detected/Ready/Activated`; `SidebarPalette` | tags | planned (j) |
| `Type=ParaDrop` from the side's ParaDrop.Types; `Type=SpyPlane` with `SpyPlane.Type/Count/Mission`; `Type=SonarPulse` (`SonarPulse.Range/Delay`); `Type=GenericWarhead` (`GenericWarhead.Warhead/Damage`); `Type=UnitDelivery` (`SW.Deliver`, `SW.DeliverBuildups`) | tags | planned (j) |
| Survivors: `Survivor.Side#`, `Survivor.PilotCount`, `Survivor.Rookie/Veteran/ElitePilotChance`, `...PassengerChance` | tags | planned (k) |
| `Operator=` (an InfantryType or `_ANY_`) | tag | planned (k) |
| Solid buildings: `SubjectToBuildings`, `[BuildingArt] SolidHeight` | tags | planned (l) |
| Trenches: `UC.PassThrough`, `UC.FatalRate`, `UC.DamageMultiplier`, `SubjectToTrenches`, `Bunker.Raidable`, `Rubble.Destroyed`, `Rubble.Intact`, `IsTrench` | tags | planned (l) |
| Custom foundations (custom_foundation.html) | tags | planned (l) |
| Prerequisites: `Prerequisite.RequiredTheaters`, `.Negative`, `.Lists`, `.List#`, `.StolenTechs`; `[GenericPrerequisites]` | tags | planned (m) |
| Secret Labs: `SecretLab.PossibleBoons`, `SecretLab.GenerateOnCapture`, `[Boon] Secret.RequiredHouses/ForbiddenHouses` | tags | planned (m) |
| `IsCow`, `IsDesolator`; every `Gunner=yes` vehicle reads the IFV keys | tags | planned (n) |
| `Insignia.Rookie/Veteran/Elite`, `Parachute.Anim`, `[Art] CameoPalette`, `AlternateTheaterArt` | tags | planned (n) |
| Spy effects: `SpyEffect.Custom`, `.ResetRadar`, `.RevealRadar`, `.PowerOutageDuration`, `.StolenMoneyAmount`, `.StolenMoneyPercentage`, `.ResetSuperweapons`, `.StolenTechIndex`, `.UnitVeterancy`, `.RevealProduction` | tags | planned (m) |
| `[#include]`; stringtable00-99.csf; `NOSTR:`; list values up to 2,048 characters; expandmd##.mix before langmd.mix; loose WAV files; compressed mouse.sha; `[AudioVisual] InfantryElectrocuted`; snowmd.ini `Medians=71` | tags | planned (o) |
| Loading-screen notice; except.txt and debug log; BMP screenshots; RMG (Archipelago, Desert, urban areas, bridges); hotkeys (map snapshot, debug log, type dump, AI control); `-NOLOGO`, `-DEBUG`; resolutions to 4096; lone skirmish; ares.ini `[Graphics.Advanced]` | UI | planned (p) |
| Required changes: `[TELE] SecondaryFireFLH`, bombcurs.shp's last frame, ares.mix (ares.csf's three strings) | notes | planned with the changes they belong to |

## Open decisions (the owner's)

- Series granularity: Ares 11, 12 or 16; Kratos strict or the two
  practical libraries; whether NPExt and NPSE 2.0 belong to NPatch.
- Whether a value-range change (RockPatch's CellSpread and Sight caps)
  splits a series, and whether keys the help calls deprecated still work
  (black-box tests can tell).
- The naming scheme for the libraries and their files (a default is in
  use: Names and order, above).
- Which extension and version comes first, after the survey (the owner,
  12-12: historical order, RockPatch's first series first).
- Whether OpenYR's own new behavior (beyond the extensions) is ever added,
  and if so as libraries of the same kind.
