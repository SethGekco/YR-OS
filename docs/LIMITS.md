# Engine limits (for the new engine)

Status: started 12-12, kept up to date as waves meet limits. The owner's
request: track every limit the new engine (the fork of YR OS) could raise
or remove for modders, so none is lost by the time it is built.

YR OS itself never changes these: it stays the carbon copy (a raised limit
would change behavior, layout or saves). This list is for the fork, and
for the community libraries where an extension raised a limit
(docs/LIBRARIES.md, "Limits").

## How the list is kept

- **Raw table:** `tools/limits.py` scans `src/` (our own code) and writes
  `ledger/limits.tsv`: every fixed buffer in a function, fixed array in a
  header, named count constant and comment that states a bound, about
  4,000 rows (`--summary` counts them per folder). Most are never met;
  the table is the place to look first when a new limit turns up, and to
  sweep again later.
- **This file:** the limits a modder meets or has asked to raise, one row
  each, with where it lives and what raising it touches. Add a row
  whenever a wave, a mod or an extension's documentation shows one.
- **Impact:** high (large mods meet it; extensions raised it), medium
  (some mods meet it), low (rarely met; raising it is cheap or harmless).
  A judgement, revised as mods are surveyed.
- **What raising touches:** *layout* (a field of a game class: saves and
  every offset after it move), *buffer* (a local or global buffer: no
  layout change), *format* (a file or network format: saves, maps,
  replays or the lobby protocol change), *logic* (a loop bound or cap in
  code).

## INI and text

| Limit | Value | Where | Impact | Raising touches |
|---|---|---|---|---|
| INI line length | 512 bytes; the rest of a longer line is dropped. Library Gamma 1 (Ares 0.1): 4,096 bytes with a Gamma series (`library/gamma1files.cpp`), from the 0.1 to 0.3 pages' 2,048-character lists; Ares 0.4's page corrected that to 512 characters including the key (gamemd's line), and the library keeps the longer reader. | `ini/iniclass.h` (Read_Line), `ini/iniclass.cpp` | high: long `Prerequisite=`, `BuildLimit` and AI lists, `[TechnoTypes]`-style lists written on one line | buffer |
| Short value reads | 31 characters (0x20 buffers: colour schemes, enums, many single names) | `ini/cciniclass.cpp`, `ini/initypes.cpp` | medium | buffer |
| Name and list reads | 127 characters (0x80 buffers: most type names, comma lists read through them). Library Gamma 1 (Ares 0.1): 2,047 characters for the list readers (`ReadIntegerList`, `ReadHousesList`, `ReadHouseTypesList`, `ReadHouseTypeList`, `GetPrerequisites`, `ReadTechnoTypeList`, `ReadColorList`, the TechnoType type lists, a warhead's `AnimList`, `DebrisTypes` and `Verses`, a weapon's `Anim`); a single name stays 127 with a Gamma series (`library/gamma1files.cpp`). | `ini/initypes.cpp`, `ini/inilists.cpp`, `ini/iniclass.h` notes | high: a comma list longer than 127 characters loses its tail, so a type list holds about 10 to 20 entries | buffer |
| Long list reads | 511 characters (0x200 buffers). Library Gamma 1 (Ares 0.1): 2,047 characters with a Gamma series (`library/gamma1files.cpp`). | `ini/inilists.cpp` | medium | buffer |
| Wide string reads | 1,022 characters | `ini/iniclass.h` (Wstring ReadString) | low | buffer |
| Type ID | 24 characters (`AbstractTypeClass::ID[0x19]`, +0x24) | `abstracttype/abstracttypeclass.h` | high: long descriptive IDs get cut and collide | layout (every type class) |
| UI name label (CSF label) | 31 characters (+0x3D) | `abstracttype/abstracttypeclass.h` | medium | layout |
| `Name=` | 48 characters (+0x64) | `abstracttype/abstracttypeclass.h` | low | layout |
| Cameo / alt cameo file | 24 characters (+0x6D6, +0x6F5) | `types/technotypeclass.h` | medium | layout |
| `Palette=` file | 31 characters (+0xDD0) | `types/technotypeclass.h`, `anim/animclass.h` (+0xDC) | low | layout |
| Extra techno palettes | 1: a second art `Palette=` name on any techno type ends the game while the types load ("You have violated the limit of having only one extra building palette"; RockPatch 1.03 lifted it, Alpha 1) | `types/technotypeload.cpp` (TechnoTypeClass::Load), `convert/schemetable.cpp` (CountPaletteSchemes) | high: custom building and unit palettes | logic |
| Building anim file names | 15 characters (Anim, Damaged, Garrisoned, BuildupFile) | `buildingtype/buildingtypeclass.h` | medium | layout |
| `PowersUpBuilding=` | 23 characters (+0xE88) | `buildingtype/buildingtypeclass.h` | low | layout |
| Voxel barrel file | 19 characters (+0x1714) | `buildingtype/buildingtypeclass.h` | low | layout |
| Theater-specific shape name | 18 characters (+0x176A) | `buildingtype/buildingtypeclass.h` | low | layout |
| `ParentCountry=` | 24 characters (+0x98) | `housetype/housetypeclass.h` | low | layout |
| House plain name / UI name | 20 characters / 20 wide characters | `house/houseclass.h` (+0x15FF4, +0x1602A) | low | layout, save |

## Houses, countries, players

| Limit | Value | Where | Impact | Raising touches |
|---|---|---|---|---|
| `Owner=`, `RequiredHouses=`, `ForbiddenHouses=` | 32-bit country masks: country #32 and later alias #0.. (97 countries: #96 = #0) | `types/technotypeclass.h` (`OwnerFlags` +0x6CC, `RequiredHouses` +0xDA0, `ForbiddenHouses` +0xDA4) | high: mods with many countries; RockPatch added 80+ | layout, logic |
| `Owner=`, `RequiredHouses=`, `ForbiddenHouses=`, `SecretHouses=` lists | 127 characters (`INIClass::ReadHouseTypesList`'s 0x80 buffer: about 12 names) | `ini/iniwriters.cpp` | high: RockPatch 1.07 raised `Owner=` to about 50 names (library Alpha 4: 0x200, `library/alpha4fixes.cpp`) | buffer |
| Kills per house tracked | 20 houses (`KilledUnitsOfHouses[20]`, `KilledBuildingsOfHouses[20]`) | `house/houseclass.h` (+0x53E4, +0x5438) | medium: maps with more houses | layout, save |
| Sensor counts per cell | 24 houses (`SensorsOfHouses[0x18]`, disguise sensors too) | `cell/cellclass.h` (+0x7C, +0xAC) | medium | layout, save |
| Players in a game | 8 (`ScenarioMaxPlayers`, sync log houses, `PlayerFrames[8]`) | `lobby/`, `game/globals.h`, `game/synclog.h` | high: the most asked-for multiplayer limit | format (lobby, network, maps) |
| Player colours | 8 and the observer's: the lobby's colour boxes and player lists (`GDlgSupp::ColorValues[9]`, the COLORREFs at 0x8316A8, and `ColorChoices[9]`), each a house colour scheme by its `[Colors]` name | `ui/gdlgsupp.h`, `library/alpha7colors.cpp`, `library/beta2.cpp` | medium: more players' colours to pick; RockPatch CE raised it to 15 and the observer's (`[MenuColors]` 9 to 16, library Alpha 7), NPatch SE moved them to `[Colors]` `MPC01` to `MPC16` (library Beta 2) | layout (the tables), logic (the lists, the scheme pick) |
| Playable countries | 10: the country menu offers `[Countries]` 0 to 9, Random draws 0 to 9, and the flags, loading screens, their palettes, the loading screen's and menu's texts and the taunts are tables of ten; a taunt's network code holds four bits of country (16). RockPatch 1.02 offered more than 80 by index-named files (library Alpha 1); Ares 0.1 up to 32 with each file and text named in the country's section and taunts for 16 (library Gamma 1) | `ui/gdlgsupp.cpp`, `session/sessionclass.cpp`, `ui/loadprogressmanager.cpp`, `ui/ownerdrawart.cpp`, `audio/voxclass.cpp` | high: country mods | logic, format (taunt code) |
| Planning paths per house | 12 | `house/houseclass.h` (+0x210) | low | layout |
| Planning mode nodes per path | 16 (`Planning::AddOrder`, MSG:NodeMaximum; the warning at 15); library Delta 6 (Phobos 0.6): 256 | `planning/planningevents.cpp` | medium: long waypoint routes | logic |
| Units in planning mode orders | 128 per house, the planned ones with the selection's new ones (`Planning::IsWithinPlannerMaximum`, MSG:PlannerMaximum); library Delta 6 (Phobos 0.6): 256 | `planning/planningtokenclass.cpp` | medium: big armies planned at once | logic |
| Drop ship loads | 3 loads of 5 types | `house/houseclass.h` (+0x5670), `house/dropshipstruct.h` | low | layout |
| Sides with their own rules | 3: Allied, Soviet, Third keys only (`*BaseDefenses`, `*BaseDefenseCounts`, `*Crew`, `*SurvivorDivisor`, `*Disguise`, the power plant pick, AI trigger sides 1 to 3); side 3 and later take the Third's list, the Technician, no survivors or defence gaps, the Soviet plant. RockPatch 1.05/1.06 added a fourth side's keys (library Alpha 2 and Alpha 3); NPatch AE moved them to each side's own section for up to six sides, with each new side's own UI files, load colour and voices (library Beta 3) | `house/housebaseplan.cpp`, `house/housediplomacy.cpp`, `building/buildingclass.cpp` (GetCrewCount), `techno/technoclass.cpp` (GetCrew), `infantry/infantryclass.cpp`, `aitrigger/aitriggertypeclass.cpp`, `library/alpha3.cpp` | high: new-side mods; a per-side table read from [Sides] would replace the fixed keys | logic, format (rules keys) |
| EVA voices | 3: each evamd.ini line keeps an `Allied=`, `Russian=` and `Yuri=` file (9 bytes each, eight characters); side 0 hears the Allied file, side 1 the Russian, every later side Yuri's | `audio/voxclass.h`, `audio/voxclass.cpp` (LoadFromINI, GetFilename) | medium: new-side mods want their own announcer; RockPatch CE added a fourth (`Fourth=`, library Alpha 7); Ares 0.4 any number, named in `[EVATypes]` and picked by `[Side] EVA.Tag=` (library Gamma 4, `library/gamma4side.cpp`; a file stays eight characters) | layout (the three fields), logic (the pick) |

## Types and objects

| Limit | Value | Where | Impact | Raising touches |
|---|---|---|---|---|
| Armor types | 11 (`Verses[11]` on every warhead, +0xA0; the names at 0x7E5210; an unknown `Armor=` is "none"); a `TechnoTypeClass::Armor` past 10 reads past `Verses` in the damage formula and the targeting checks | `types/warheadtypeclass.h`, `types/warheadtypeclass.cpp` (ArmorType_FindIndex), `ini/initypes.cpp`, `map/mapclass.cpp` (GetTotalDamage), `techno/technothreat.cpp`, `techno/technoautotarget.cpp`, `techno/technofire.cpp`, `techno/technoclass.cpp` | high: RockPatch 1.10 raised it to 96 with 32-character names (`[ArmorTypes]`, warhead `EVerses=`; library Alpha 8 keeps the extra verses beside the warhead); Ares 0.1 to any number (library Gamma 1, `Versus.<armor>=`, each new armor defaulting to an earlier one's verses or a percentage) | layout (Verses) or a side table, logic at each read |
| Foundations | 22 kinds of at most 30 cells (`FoundationCells[22][30]`) | `buildingtype/buildingtypeclass.h` | high: custom foundation shapes | logic, layout of the tables |
| Foundation copies | a footprint is copied whole only up to the smallest buffer: 31 cells into the map's occupancy (`MapClass::AddContentAt`/`RemoveContentAt`, 32 with the end), 49 into the placement preview's second copy (`DisplayClass::FoundationCopyBuffer[50]`, copied 50 cells whatever the length), 119 into the first (`FoundationBuffer[120]`, copied 120 cells); war factories read the outline's eleventh cell unchecked | `map/mapclass.cpp`, `display/displayclass.h`, `building/buildingbib.cpp`, `building/buildingmissions.cpp` | high: Ares 0.1 custom foundations (library Gamma 1 caps them at 49 cells and adds the cells past 31 to the map) | logic, buffers |
| Upgrades per building | 3 (`Upgrades[3]`, +0x5EC) | `building/buildingclass.h` | medium | layout, save |
| Building animation slots | 21 (`BuildingAnimSlot`) | `building/buildingclass.h`, `buildingtype/buildingtypeclass.h` | medium | layout |
| Damage fire spots | 8 | `building/buildingclass.h`, `buildingtype/buildingtypeclass.h` | low | layout |
| Garrison muzzle flashes | 10 positions | `buildingtype/buildingtypeclass.h` (+0x1588) | medium: garrisons with more than 10 occupants | layout |
| Occupy cells added / removed | 8 each | `buildingtype/buildingtypeclass.h` | low | layout |
| Alternative FLH | 5 | `types/technotypeclass.h` (+0x85C) | medium | layout |
| Electric bolt arcs | 8 per bolt (`EBolt::Draw` keeps 8 parts on its stack); with the libraries built in 32 (library Delta 4 `Bolt.Arcs=`, Phobos 0.4, 0 to 32: `MostArcs`) | `ebolt/ebolt.cpp`, `library/delta4weapons.cpp` | low: Phobos 0.4 made it a key | buffer |
| Gattling stages | 6 (`WeaponStage[6]`, `EliteStage[6]`) | `types/technotypeclass.h` (+0xCDC) | medium | layout |
| Weapons and turrets per type | 18 (`Weapon[18]`, `EliteWeapon[18]`, `TurretWeapon[18]`; ObjectTypeClass `ChargerTurrets[18]`, `ChargerBarrels[18]`): `WeaponCount=` above 18 reads on past the arrays (FIX WeaponCountBound, TurretWeaponBound stop it), `TurretCount=` above 18 fails the voxels here, and `SetCurrentWeaponNumber` takes only 0 to 17, so `IFVMode=` too. Library Gamma 10 (Ares 0.E): the rest in a table beside the type, `TurretCount=` up to 127 (UnitClass's voxel cache key, a signed int where -1 means none, keeps the turret in its top byte) | `types/technotypeclass.h` (+0x814, +0x898, +0xA94), `types/objecttypeclass.h` (+0xC8, +0x158), `techno/technoclass.cpp` | high: multi-weapon IFVs and gunners (Ares raised it) | layout |
| Gap generator radius | 127 cells: `GapRadiusInCells=` and `SuperGapRadiusInCells=` are signed bytes (TechnoTypeClass +0xCD2, +0xCD3), so 128 to 255 read as negative radii and larger values wrap. Library Gamma 12 (Ares 3.0): the value as read beside the type, any radius (the gap's loops are plain ints; a large one costs time) | `types/technotypeload.cpp`, `types/technotypeclass.h`, `techno/technoclass.cpp` | medium: Ares raised it | layout |
| AI production pick | 100 type indexes per kind: three tables of 100 entries on the stack of 0x4FEA60, 0x4FEEE0 and 0x4FF210 (wanted counts, earliest frames, the pick list); a type at 100 or above is counted into the next table and further up writes over the frame (the "100-unit bug"; FIX HouseTeamPickTableBound counts none of them) | `house/houseunitchoice.cpp` | high: lists of more than 100 InfantryTypes, VehicleTypes or AircraftTypes | logic only (the tables are locals) |
| Sidebar cameos per tab | 75 (`StripClass::Cameos[75]`); the test (`CameoCount > 75`) lets a 76th in, one past the array | `sidebar/sidebarclass.h`, `sidebar/sidebarclass.cpp`, `sidebar/striprecalc.cpp` | high: mods with many buildable types per tab (graphic faults from about 74 shown, the "Whiteboy bug") | layout of StripClass, save |
| Task force entries | 6 per task force (`Entries[6]`, team `CountObjects[6]`) | `team/taskforceclass.h`, `team/teamclass.h` | high: AI teams with more unit kinds | layout, save, format (map AI sections) |
| AI trigger conditions | the fixed condition block (`Conditions[8]`) | `aitrigger/aitriggertypeclass.h` | low | layout |
| Path segment | 24 directions per path (`PathDirections[24]`) | `foot/footclass.h` (+0x5E0) | medium: long detours re-path often | layout, save |
| Superweapon kinds | 12 fixed kinds (`Type=` 0 to 11); any other `Type=` is none (-1): SuperClass::Launch does nothing with it and the AI (AI_TryFireSW) fires only kinds 0, 2 and 5 to 11 | `super/superclass.cpp` (Launch), `house/housesupertargets.cpp` (AI_TryFireSW), `library/alpha*.cpp` | high: new superweapons are among the most asked-for features (RockPatch clones 1.04b to 1.07: Money and SpySat in 1.07; Ares 0.1 added Firestorm, SonarPulse, GenericWarhead and UnitDelivery: library Gamma 1 keeps them kind none (-1) with a side table by the weapon's ID, and the AI fires none of them, as in Ares 0.1. UnitDelivery's 20-frame delay and 100-cell search are Ares 0.1's fixed values) | logic, format (rules keys) |

## Map

| Limit | Value | Where | Impact | Raising touches |
|---|---|---|---|---|
| Map size | cells indexed `y * 512 + x`; `MaxWidth`/`MaxHeight` 0x200 | `map/mapclass.h` | high: the owner's goal for the new engine is far larger maps | logic, layout, format (maps, saves) |
| Threat grid | 130 x 130 blocks (`ThreatPosedEstimates`) | `house/houseclass.h` (+0x57E4) | high with larger maps | layout, save |
| Crates | 256 | `map/mapclass.h` (+0x158) | low | layout, save |
| Crate unit caps | a unit crate gives money once the house owns more than 50 vehicles, a squad crate more than 100 infantry (multiplayer); library Delta 4 `UnitCrateVehicleCap=` (Phobos 0.4; negative for none), the infantry's 100 stays | `cell/cellcrate.cpp` | low | logic |
| Random crate placement | 1,000 tries per crate, then none (`MapClass::PlaceRandomCrate`); library Delta 4 (Phobos 0.4) draws again outside the playable area and off land within those tries; its `CrateGoodie.RerollChance=` draws again at most 1,000 times per crate (ours, so a list of certain rerolls cannot hang) | `map/mapsearch.cpp`, `library/delta4toggles.cpp` | low | logic |
| Trigger variables | 50 global (the rules' `[VariableNames]`, its first 50 keys) and 100 local (the map's, its first 100 keys), each a set-or-clear flag | `scenario/scenarioclass.h` (`GlobalVariableCount`, `LocalVariableCount`, `ScenarioVariable`) | medium: Phobos 0.3 made both unlimited and whole numbers (library Delta 3: `src/library/delta3vars.cpp`, a side table beside gamemd's flags) | layout, format (saves) |
| Waypoints | 702 (A to ZZ) | `scenario/scenarioclass.h` (`WaypointCount`) | medium: Phobos 0.2 read 0 to 2,147,483,647 (library Delta 2: `src/library/delta2waypoints.cpp`, letters past ZZ from AAA) | layout, format (maps) |
| Cell spread radius | 11 (`NumCells[12]`, `CellSpreadTable[369]`): `CellSpread=` and `Sight=` | `map/cellspread.h` | high: RockPatch raised it, then put it back; 1.07 raised `CellSpread=` to 100 (library Alpha 4: DamageArea's rings from a wider table, `library/alpha4warheads.cpp`); Ares 0.6 replaced the table (library Gamma 6: ring 11 by the rule and rings to 255, `library/gamma6spread.cpp`), and lifted `Sight=` past 10 the same way (library Gamma 6: to 252, an octagonal field; MapClass::RevealArea1 to 3) | logic, tables |
| Path search buffers | the cell-level search: 0x10000 queue entries and 0x20000 nodes per search; the zone-level search: 10,000 nodes (`AStarClass`, `AStarPathQueueBuffer`, `AStarPathNodeBuffer`, `HierarchyBufferNodes`). gamemd writes past a full buffer (Phobos 0.4 names the crashes, EIP 0x42A525, 0x42C507, 0x42C554, on bigger maps); YR OS with OPENYR_FIXES ends the search there instead (FIX AStarPathBufferFull, AStarHierarchyBufferFull), so a long path on a big map is not found. Phobos 0.4 made the buffers larger (docs/LIBRARIES.md row "pathfinding crashes ... node buffer") | `astar/astarclass.h`, `astar/astarclass.cpp` | high with larger maps | layout (the buffers' counts sit right after their arrays), logic |
| Aircraft tracker grid | 20 x 20 | `aircraft/aircrafttrackerclass.h` | medium with larger maps | layout |
| High bridge kinds | 2 (concrete: `BridgeSet`, overlays 0x18/0x19; wood: `WoodBridgeSet`, 0xED/0xEE), each a set of 16 tiles with fixed piece offsets, the overlays fixed by index; low bridges by overlay ranges 0x4A..0x65 and 0xCD..0xE8. RockPatch 1.05 added a third (`TrainBridgeSet`, 0x3B/0x3C: library Alpha 2) | `map/maphighbridges.cpp`, `map/mapbridges.cpp`, `map/mapzones.cpp`, `overlay/overlayclass.cpp`, `library/alpha2bridge.cpp` | medium: new bridge looks need a set and overlay indexes of their own; a list of kinds read from the INI would replace the per-kind tests | logic, format (theater INIs) |
| Bridge repair hut reach | the 5 x 5 cells around it (which kind: wood when any is near, else concrete) | `building/buildingupdate.cpp`, `bomb/bombclass.cpp`, `infantry/infantryposition.cpp` | low | logic |

## Input, simulation, network

| Limit | Value | Where | Impact | Raising touches |
|---|---|---|---|---|
| Selectable objects on screen | 500 (`TacticalSelectables[500]`), filled as the map is drawn (top to bottom); library Performance `UnitLimit=` (YR OS's own; skirmish and campaign): up to 8,192 (`library/performanceunits.cpp`) | `tactical/tacticalclass.h` | high: band-box selection in large battles | buffer |
| Outgoing events | 128 per frame (`EventClass::OutList`), the rest dropped silently; library Performance `UnitLimit=` (skirmish and campaign): a full OutList handed to DoList (16,384) at once, as each frame does; library Delta 6 (Phobos 0.6): the same in a skirmish or campaign, and in a network game a full OutList's events wait (8,192 at most) and go out first the same frame, 128 a send | `event/eventclass.h`, `library/delta6orders.cpp` | high: big selections' orders get dropped | buffer, format (network) |
| MegaMission orders carried out | 256 per house per frame (`EventClass::MegaMissionList`), the rest dropped; library Performance `UnitLimit=` (skirmish and campaign): up to 8,192; library Delta 6 (Phobos 0.6): 8,192 in any game | `event/eventclass.h`, `event/eventdolist.cpp` | high: once more than 128 orders get through | buffer |
| Mega-mission targets | 64 x 128 | `event/eventclass.h` | low | buffer |
| Sync log | 256 frames | `game/synclog.h` | low | buffer |
| Screen resolutions offered | 640x480, 800x600 and 1024x768 unless `AllowHiResModes` (or the HIRES cheat): then every mode from 640x480 to 4096x4096. Library Gamma 1 (Ares 0.1): always the latter (`library/gamma1tools.cpp`). | `game/optionsdialog.cpp`, `game/videomode.cpp` (Get_Display_Modes) | medium: modern screens (beyond 4096 for very large displays) | logic |

## Seldom met (leave unless asked)

Difficulty levels (3), colour add table (16), the save game summary
strings, the sync log's 23-character IDs, the debug pages, the version
text. They are in `ledger/limits.tsv` with the rest.

## Raised by the extensions (evidence of demand)

From their documentation (docs/LIBRARIES.md, re/survey/): RockPatch
removed the `CellSpread=` cap (1.01), allowed any number of extra
palettes (1.03), more than 80 playable countries (1.02), any first
letter for theater images (1.04b), a third high bridge kind and a fourth
side (1.05), its AI keys and any number of custom mouse pointers (1.06), superweapon
clones beyond the 12 kinds (paradrop 1.04b, Dominator and nuke 1.05b,
spy plane or airstrike, Fire and Animation 1.06) and the AI firing them
(1.06); Money and SpySat clones, `CellSpread=` to 100, about 50
`Owner=` names and per-weapon radiation (1.07), 85 armor types past the
eleven (`[ArmorTypes]`, 1.10); 15 players' colours and the observer's
(`[MenuColors]` 9 to 16, CE). NPatch (VK's 1.00 to AE) kept RockPatch's
and SE moved the 16 colours to `[Colors]` `MPC01` to `MPC16`; AE gave
every side its own section of keys, up to six sides with their own UI,
and a mod folder searched before the game's (`-MOD<path>`). Ares 0.1
gave any number of sides their own sections, offered up to 32 countries
with their own files and texts (taunts for 16), any number of armor types
(`[ArmorTypes]` name=base or percentage), and lifted the 100-type limit of the AI's production picks (the "100-unit
bug"; the sidebar's 75 cameos per tab stay), the one extra techno
palette and the first-three reads of `BaseUnit=` and `BuildConst=`. Ares
0.3 lifted the sidebar's 75 cameos per tab (the "Whiteboy bug"; the
first 75 stay in the strip and its save image, the rest are listed again
on load). Ares 0.6 replaced the cell spread table (`CellSpread=` past
11) and let `Sight=` pass 10 (an octagonal field). Ares 0.D named any
number of mouse cursors (`[MouseCursors]`, past gamemd's 86 in
`DisplayClass::Cursors`). Ares 0.E took more than 18 weapons, turret
voxels and IFV modes per type (`TurretCount=` up to 127). Ares 2.0 and
2.0p1 raised none (their `-AFFINITY:N` takes a 32-bit processor mask and
pins the game to the first processor when not given). Ares 3.0 freed
culling from the parasites' red-or-yellow lines (`Culling.*`: any share
of Strength, by the firer's rank, with chances) and let `Operator=` name
a list of InfantryTypes and VehicleTypes (one name before), and lifted
the gap generator's 127 cells (`GapRadiusInCells=`,
`SuperGapRadiusInCells=`, signed bytes). Phobos 0.1 drew loading
screens of any size from 16-bit PCX files (library Delta 1); Phobos 0.2
read waypoints 0 to 2,147,483,647 (library Delta 2), let
`InfiniteMindControl=` with `Damage=1` hold more than one victim and
capped `Strafing.Shots=` at gamemd's five; Phobos 0.3 made the trigger
variables unlimited whole numbers (library Delta 3); Phobos 0.4 made the
electric bolt's 8 arcs (`Bolt.Arcs=`) and the unit crate's 50 vehicles
(`UnitCrateVehicleCap=`) keys (library Delta 4). Add the other families'
raised limits here as their libraries are built.
