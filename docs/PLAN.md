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

## Decisions of wave 2 (2026-11-08)

- The C runtime's `qsort` (0x7C8B48, with `shortsort` and `swap`) is converted
  faithfully in `src/runtime/qsort.cpp`; `IndexClass` sorts with it, so which of
  two CRC-colliding INI keys a lookup finds matches the executable.
- x87 arithmetic: `src/runtime/fpu.h` recovers round-toward-zero results and
  `_ftol`'s truncation; converted code uses it wherever the last bit decides a
  table index, a frame count or a comparison. The game executable runs its
  main thread in round toward zero (`FPU::Set_Chop_Mode`, app/main.cpp),
  where the helpers are the plain operations; the C runtime's text and
  float conversions run inside `FPU::Nearest` (the executable's are
  integer code, rounding to nearest).
- The trigonometry tables (sin, asin, tan, atan) and the square-root table are
  generated, not copied, and were checked entry for entry against the
  executable; the generation depends on glibc's libm accuracy.
- A method YRpp attributes to a derived class but which reads only base fields
  is defined on the base, with the attribution in a comment.
- `static_assert(sizeof)` only for pointer-free structs; pointer-bearing
  layouts carry the original size in a comment (64-bit host).
- Runtime replacements carry no marker: `Game_stricmp`, `Platform_SwapBytes32`,
  `std::bsearch` where the midpoint rule cannot matter.
- Deliberate behavior changes, each commented at the function: a loop that
  never terminates in the original returns instead (`PassengersClass::IndexOf`,
  0x473500); out-of-range table reads clamp (`Math::asin`, `acos`, `atan`);
  null names answer "not found"; out-of-memory returns null; writes past a
  buffer are dropped or bounded (`CRCEngine` byte operators,
  `StringTable::LoadString`, `INIClass::ReadUnicodeString`,
  `MixFileClass::Offset`).
- INI quirks kept: the section cache compares the name's pointer, not its text;
  `Read4Integers` of a missing key parses "0,0,0,0"; `ReadDouble` scans `%f`.
- Open structural debts: `ObjectTypeClass` between `AbstractTypeClass` and
  `TechnoTypeClass`; `TechnoClass`'s full vtable (two pure virtuals so far);
  `RulesClass` fields; `FileClass` virtuals with a POSIX `RawFileClass`;
  the shared aggregates' constructors (`Vector3D`, `CellStruct`,
  `RectangleStruct`); `EventClass`; the id-to-pointer registry behind
  `TargetClass::As_*`.

## Decisions of wave 3a (2026-11-08)

- Aggregates: constructors live in the structs (template constructors carry
  the markers of the executable's instantiations); operators stay free
  functions. `RectangleStruct(int,int,int,int)` is unmarked (inlined in the
  executable) and exists to keep brace initialization working.
- Type hierarchy: `AbstractTypeClass` → `ObjectTypeClass` → `TechnoTypeClass`
  → `BuildingTypeClass`; `AnimTypeClass` and `IsometricTileTypeClass` derive
  from `ObjectTypeClass`; the other `*TypeClass` from `AbstractTypeClass`.
  The abstract ones are abstract here too (the executable's vtables hold the
  pure-call stub at `WhatAmI`). Every type class has an unmarked default
  constructor for the loading path and tests; the INI constructors
  `X(char const *)` are the converted ones and register in the `Array`
  statics, to which the per-class `ArrayItems`/`ArrayCount` pairs migrate as
  constructors get converted.
- `RulesClass` fields are named from YRpp with the offset verified in the
  reader's pseudocode; `+0x86C..+0x87C` are building-type pointers (gates,
  wall tower), not overlay indices.
- Files: `FileClass` has the executable's 17-slot vtable; `RawFileClass` runs
  on a POSIX shim (`src/platform/file.*`), handles are file descriptors,
  `CDCheck` receives `errno` where the executable passed `GetLastError`
  codes; a Windows shim is owed. Share modes are documented, not reproduced.
- Health: quotients through `FPU::Chop_Divide`; `Strength` 0 yields the x87's
  infinities; zero health reports green from `GetHealthStatus`, as the
  executable does.
- Open debts: the `TechnoClass` base chain (`ObjectClass` → `MissionClass` →
  `RadioClass` → `TechnoClass`); Unit, Aircraft and Infantry type classes and
  their arrays; the type classes' INI constructors; `ObjectTypeClass`'s voxel
  caches; `RulesClass`'s base; `EventClass`; the id-to-pointer registry.

## Decisions of wave 3b (2026-11-08)

- `INIClass::Load` quirks kept: `Read_Line`'s 512-byte line (a longer line
  loses its tail), an unterminated last line is dropped by a fresh load but
  used by a load into a populated object, sections without entries are
  dropped when comments are off, the file is pulled through a 4,096-byte
  `CacheStraw`. `Read_Line` is a free function in `src/runtime/readline.h`,
  converted from the disassembly.
- Vtable-only slots with no pseudocode (`CacheStraw::Get`, `ObjectClass::GetCell`,
  `GetZ`, `GetHeight`, `GetTechnoType`, `AbstractClass::GetCoords`, `IsInAir`)
  are written from the disassembly or the vtable with no marker, non-pure so
  test doubles compile; a seeded REA pass can give them pseudocode.
- A class's own vtable slot is converted with the class even when its address
  lies in another range (`ObjectClass::GetRenderCoords` 0x41BE00).
- The base-class rule extends to parameters: a `TechnoClass *` of which only
  `ObjectClass` members are read is typed `ObjectClass const *`.
- `LocomotionClass` derives from `COM::IPersistStream` (+0x00) and
  `ILocomotion` (+0x04) as gamemd does (12-12); holders (`FootClass::Locomotor`
  +0x674, the riders' `Piggybackee`) are `ILocomotion *`, persistence goes
  through `COM::IPersist`/`IPersistStream` asked by QueryInterface, and
  `LocomotionClass::Of` reaches the object's fields from an interface.
- The id registry behind `TargetClass::As_*` is `IndexClass<AbstractClass *>
  TargetIndex` in `src/target/`; `__RTDynamicCast` becomes `dynamic_cast`.
- `CCINIClass` has its own header deriving from `INIClass`; the executable's
  INI virtuals take `INIClass *`. The trigger-side classes (`TriggerClass`,
  `TagClass`, `TeamClass`, `TActionClass`, `TEventClass`, `WaypointPathClass`)
  derive from `AbstractClass`. `EventClass` keeps its 111-byte packed layout.
- An `ArrayItems`/`ArrayCount` pair migrates to a `DynamicVectorClass Array`
  by turning the pair into references into the vector.
- Deliberate changes, each commented at the function: null-string reads answer
  0 or false; `RemoveCharacter` of NUL does nothing; `FromInteger` widths over
  15 are cut; a null trigger argument counts as absent; `Read3Bytes` zeroes
  unparsed words; an allocation failure skips the entry instead of
  dereferencing null; `FindIndexByName` compares the full name.
- Owed: the `TechnoClass` base chain (`ObjectClass` → `MissionClass` →
  `RadioClass` → `TechnoClass`, with `WhatAmI`, `GetOwningHouse` and `GetType`
  overrides in every test double) as one coordinated step; `CellClass::
  GetFloorHeight` from 1,979 bytes of disassembly; the type arrays for units,
  aircraft and infantry; a seeded pass for the vtable-only slots.

## The inventory is complete (2026-11-08)

Ghidra's first pass made 8,582 functions; YRpp's names seeded 403 more; the
vtable and table sweep (`tools/vtables.py`) seeded another 8,590. The
executable has 17,603 functions, and every vtable slot and table entry now
points at one with pseudocode. Of the newly found, 3,944 are the C++ static
initializers listed at the start of `.data` (each stores one constant into one
global): they are converted as the globals' initial values, generated from
their pseudocode, not written by hand. 1,942 functions are 16 bytes or
smaller.

## Decisions of wave 4a (2026-11-08)

- The object hierarchy is one chain now, as the executable has it:
  `AbstractClass` → `ObjectClass` → `MissionClass` → `RadioClass` →
  `TechnoClass` → `FootClass` → `UnitClass` / `InfantryClass` /
  `AircraftClass`; `BuildingClass` from `TechnoClass`; `BulletClass`,
  `AnimClass`, `TerrainClass` from `ObjectClass`; `HouseClass` and
  `CellClass` from `AbstractClass`. The vtables were read from the
  executable (the constructors store them: 0x7E1F50 Abstract 24 slots,
  0x7EF060 Object 122, 0x7EDCC0 Mission 157, 0x7F0508 Radio 161, 0x7F4960
  Techno 309, 0x7E8C94 Foot 341, 0x7F5C70 Unit 344, 0x7EB058 Infantry 343,
  0x7E22A4 Aircraft 341, 0x7E3EBC Building 322, 0x7E46E4 Bullet 125,
  0x7E3354 Anim 124, 0x7F522C Terrain 122, 0x7EA8A0 House 24); YRpp's
  declaration order matches them at every slot YRpp gives an address for.
  `AbstractType` lists all 74 kinds; each concrete `WhatAmI` is the
  `mov eax, N` its vtable points at.
- The "pure-call stub" the earlier waves spoke of is 0x4C9150, a shared
  `xor eax, eax; ret`. The abstract classes hold it at `WhatAmI`, `Size` and
  `GetClassID`, `TechnoClass` also at `Destroyed` (+0x3B8) and `ForceCreate`
  (+0x490); those stay pure (or undeclared). `GetOwningHouse` (+0x3C) and
  `GetType` (+0x88) are not stubs in `ObjectClass`'s vtable (0x4104A0 and
  0x4E0130 return zero), so they are plain virtuals answering null now, and
  `GetOwningHouse` sits on `AbstractClass` where its slot is. Wave 3a's
  "pure in the executable as well" for them was wrong.
- Slot rule: a declared vtable slot gets its converted body, or a body from
  the disassembly when the slot is vtable-only (no marker, as before), or
  `= 0` when the class's body exists but is not converted. The pure
  declaration is repeated (`override = 0`) in every concrete class whose
  vtable overrides the slot with unconverted code, so the concrete game
  classes stay abstract here until those bodies are converted; the slot
  list is the next waves' to-do. Pure now: `ObjectClass::Limbo`,
  `UnmarkAllOccupationBits`, `GetHeight`; `RadioClass::SendToFirstLink`;
  `TechnoClass::GetFLH`, `vt_entry_2B0`, `SelectWeapon`, `ScanForTiberium`,
  `SetTarget`, `Uncloak`, `EnterIdleMode`, `RadarTrackingFlash`;
  `FootClass::SetDestination`, `GetCurrentSpeed`; `UnitClass::GetUIName`,
  `ReadyToNextMission`, `RemoveGunner`; `InfantryClass::GetUIName`,
  `ReadyToNextMission`; `AircraftClass`'s four mission slots;
  `BuildingClass::GetWeapon`, `SetDestination`; `TerrainClass::GetType`.
  `tests/fakes.h` fills them (`Concrete<Base>`, `FakeObject`, `FakeTechno`,
  `FakeUnit`, ...) so no test carries its own double any more.
- A function Ghidra left as `FUN_` whose address is a vtable slot takes the
  slot's YRpp name, with a note at the marker (`MissionClass::QueueMission`,
  `NextMission`, `ForceMission`, `ObjectClass::GetMapCoords`,
  `TechnoClass::CanBeRepaired`, `GetWeapon`, `Guard`, `SetDestination`,
  `BuildingClass::CanBeRepaired`).
- `RadioClass::RadioLinks` is a real `VectorClass<TechnoClass *>`;
  `VectorClass::SetCapacity` is slot 2 (0x40B9A0, the instantiation behind
  that vector) and `DynamicVectorClass`'s overrides it.
  `BuildingTypeClass::Array` became a `DynamicVectorClass` with the old
  pair as references; `UnitTypeClass`, `AircraftTypeClass` and
  `InfantryTypeClass` exist with their arrays only.
- `TechnoClass` and `TechnoTypeClass` fields carry default member
  initializers (zero) like the other classes, so a default-constructed
  double is deterministic.
- Deliberate changes, each commented at the function: `IsCrushable` with no
  crusher or a crusher without an owner answers "not allied" where the
  original reads through a null house; `SetLinkCount` skips the zero-fill
  when the block was not had; `NextMission` and `ForceMission` leave the
  timer's clock word (+0xCC) alone, where the original stores an
  uninitialized stack word.
- Quirks kept: `QueueMission` returns nothing (YRpp declares bool; the
  register holds the last call's result); `CanCapture` of a manager whose
  maximum is exactly one always allows a capture; `Jumpjet_LocationClear`
  answers true when another jumpjet holds the cell; `AddPassenger` drops a
  chain that runs into a non-foot object; `RemoveContent` gives back the
  bits of an object that was not in the chain; `TechnoClass::
  GetLastFlightMapCoords` copies uninitialized storage (zero here).
- Runtime shim without marker: `Platform_Wcsicmp` (ASCII fold) for the C
  runtime's `_wcsicmp` 0x7DD0F8.
- Owed: the pure slots above; `ObjectClass::GetHeight` (0x5F5F40) and
  `UnmarkAllOccupationBits` need `MapClass::GetZPos` → `CellClass::
  GetFloorHeight` (1,979 bytes); `RadioClass::SendCommandWithData`
  (0x65A970) needs the disassembly (Ghidra misreads its call of the
  AsTechno thunk); `FootClass::GetCurrentSpeed` (0x4DB1A0) needs the
  disassembly (the pseudocode drops the x87 scaling); `CellClass`'s typed
  getters (`GetBuilding`, `GetUnit`, ...) still return `ObjectClass *`;
  `SpawnManagerClass`'s `AbstractClass` base; a `TerrainTypeClass` header;
  the `AnimClass` and `BuildingClass` overrides of slots declared earlier
  (`GetCoords`, `GetYSort`) are not re-declared pure yet.

## Decisions of wave 4b (2026-11-08)

- `CellClass::GetFloorHeight` (0x47B3A0) is converted from the disassembly:
  a 20-entry slope-plane table built from `LevelHeight` on first use, chop
  arithmetic throughout, the negative-level quirk kept; a slope index above
  20 (which reads past the table in the executable) answers the level.
  `LevelHeight`/`BridgeHeight` exist in several copies in the executable and
  are one variable each here, except `MapClass::LevelHeight` (0xABDE88), the
  shroud code's own copy.
- `ObjectClass` and `MissionClass` constructors are converted: a default
  constructed object is the executable's fresh object (health 255, in limbo,
  alive, visible, registered in the four pointer-expiry lists of
  `src/object/pointerexpirednotification.h`). Tests clear `InLimbo` for
  objects meant to be on the map.
- `MissionClass` declares all 157 slots; its 28 `Mission_*` handlers answer
  450. `ObjectClass::GetHeight` is no longer pure (no class overrides it).
  `Mark` (slot 73) stays undeclared until `TechnoClass` slot 176 exists.
- A slot whose base header belongs to another range may be declared first on
  the owned class that overrides it, with a note; a derived class's body for
  a slot the base does not declare yet is a plain method with a `MERGE` note.
  `RadioClass::ReceiveCommand` is an unmarked placeholder until `ObjectClass`
  declares slot 101.
- `RadioClass::SendCommandWithData` is converted from the disassembly: Ghidra
  misreads the `AsTechno` thunk as consuming the command arguments.
- The static initializers: 1,856 constant ones are generated into
  `src/game/initialvalues.h` (values computed in IEEE double, nearest: the
  CRT's control word while `_cinit` runs); 236 construct objects and 1,834
  compute values (7 statics copied into 252 translation units), listed in
  `ledger/initializers.tsv` for a later pass.
- `RulesClass` `TypeList<T>` fields are `DynamicVectorClass<T>` with the
  0x1C stride noted; the generic prerequisites map -1 Power, -2 Weapons,
  -3 Barracks, -4 Radar, -5 Tech, -6 Refinery.
- Deliberate changes, each commented at the function: a null locomotor skips
  the call where the executable raised `E_POINTER`; loops that never
  terminate in the executable (`SwizzleManagerClass::ResolvePointers` on an
  unannounced id, `Wstring::ReplaceAll` with an empty needle) return;
  `AverageLocation` of nothing answers the origin; `AdjustThreatPosed` skips
  neighbours outside the 130×130 array; an unknown generic prerequisite is
  unsatisfied.
- Quaternion math runs in double and stores float; the x87's 80-bit
  intermediates are not reproduced bit for bit.
- Owed next: `ObjectClass::Mark` with `TechnoClass` slot 176; `ReceiveCommand`
  slot 101; `AbstractClass::DistanceFrom*`/`GetTargetDirection`;
  `ObjectTypeClass` slots 36/37/39; `FootClass` team fields; `OverlayTypeClass`
  and `CCFileClass` headers; `TechnoTypeClass`'s 3,406-byte constructor as a
  dedicated pass; the computed and constructor initializers; merging
  `src/game/notifications.h` into the pointer-expiry struct; removing
  `Concrete::SendToFirstLink` from `tests/fakes.h`.

## Decisions of wave 5a (2026-11-08)

- `ObjectClass::Mark` (slot 73) is declared with YRpp's `MarkType`; the
  executable asks a techno for its threat value, owner index and cell on the
  way and drops the answers (the calls are kept). `TechnoClass` slot 176 is
  `GetThreatValue`. `RadioCommand` moved from `radioclass.h` to
  `objectclass.h` because slot 101 (`ReceiveCommand`) is ObjectClass's;
  `RadioClass::ReceiveCommand` is converted, `TechnoClass`'s stays pure
  (it needs `HouseClass::TakeMoney` 0x4F9790, `ParasiteClass::ExitUnit`
  0x62A4A0 and `ObjectClass::UnInit` slot 62), as do the concrete classes'
  own bodies.
- Pure because their bodies wait for unconverted callees: `Mark` on
  FootClass (shared by Unit, Infantry, Aircraft), BuildingClass and
  TerrainClass (`MapClass::AddContentAt` 0x5683C0 / `RemoveContentAt`
  0x5687F0); `IronCurtain` on FootClass and InfantryClass (`ReceiveDamage`,
  slot 91); `EnterIdleMode` (`TryNextPlanningTokenNode` 0x6385C0).
  `UnmarkAllOccupationBits`, `IsCellOccupied`, `GetCurrentSpeed`,
  `RefreshMegaMission`, `CanOccupyFire`, `IsArmed`, `IsEngineer` are no
  longer pure anywhere.
- Type classes stay concrete (the tests and the INI constructors
  instantiate them), so a type-class slot cannot be left pure: a declared
  slot whose derived body is not converted answers the base body meanwhile
  and the derived header names the address (the `GetImage` demand loaders
  0x45F040, 0x428C30, 0x5FEDE0, 0x544CB0; `IsometricTileTypeClass::
  GetFoundationData` 0x544D30). Slot 37 `FindFactory` (0x5F7900, one body
  for every type class) and `ObjectClass::FindFactory` (slot 100, 0x5F5C20)
  stay undeclared until `HouseClass::CanBuild` (0x4F7870, 2,804 bytes) is
  converted.
- `GetMapCoordsAgain` and `GetCellAgain` are ObjectClass vtable slots and
  stay on ObjectClass; `DistanceFrom`, `DistanceFrom3D`, the two
  `DistanceFromSquared` (?) and `GetTargetDirection` read only slot 18 and
  live on AbstractClass. `GetTargetDirection` scales a turn with the
  executable's constant -65534 / 2 pi (not 65536; east is 16383) and
  copies the target's high X word into the result's padding word.
- `Unsorted::BridgeHeight` also stands for the copies at 0xB1D0AC (unit),
  0x89A1B4 (anim) and 0xA8F234 (infantry). `Unsorted::AdjacentCoord`
  (0x89F6D8, initializer 0x49F3A0) is defined in `cellclass.cpp`; the
  generated `initialvalues.h` lists its words one by one (MERGE when the
  generator emits arrays).
- `TechnoTypeClass::Prerequisite` is at +0x638 (0x505360 reads Items at
  +0x63C). New fields: `IsTether`/`IsAlternativeTether`/`LastTarget`,
  `FootClass` team and parasite fields, `BuildingClass` C4 fields,
  `HouseClass::Buildings`/`RecheckTechTree`, `RulesClass` `VeteranSpeed`,
  `ThreatPerOccupant`, `BaseUnit`, `SeparateAircraft`,
  `AlliedWallTransparency`, `unknown_double_16F8` (no INI reader stores
  it), `ScenarioClass::Theater`, `MapClass::RedrawBitfield`/`Redraws`,
  `TacticalClass::Redrawing`, `CellClass` owner indices and
  `AltOccupationFlags`.
- New headers: `TerrainTypeClass`, `OverlayTypeClass` (its `Array` with the
  `ArrayItems`/`ArrayCount` references), `OverlayClass`, `TeamClass`'s
  full layout, `TrajectoryHelper`, `CDFileClass` and `CCFileClass`.
  `CCFileClass` is abstract: `Open`, `ReadBytes`, `Seek`, `WriteBytes`,
  `Close`, `GetFileTime`, `SetFileTime` and `CDCheck` wait for
  `BufferIOFileClass`'s `Open`/`ReadBytes`/`Seek`/`WriteBytes`/`Close`
  (0x431F70 ..) and the prompt at 0x4790E0; so do `StringTable::LoadFile`
  and `ReadFile`. `BufferIOFileClass::SetFileName` and its write-back
  (`Commit` (?), 0x431DD0, which opens the file for reading to write it) are
  converted.
- Deliberate changes, each commented at the function: a link request from
  no sender is refused; a foot without an owner moves at the country
  multiplier 1; a missing base unit or dock skips the construction-yard
  surcharge; a wall with a negative owner index has no owner; a search-path
  candidate longer than 260 bytes is cut; an infantry without a type is no
  engineer; a building without a type has no ToTile.
- Quirks kept: `UpdateAllSilos` levels are the fill fraction times 5 plus
  one half, truncated; the speed and cost products run in chop mode
  (15 x 1.2 truncates to 17); `ReceiveCommand(QueryNeedRepair)` compares the
  health fraction against `unknown_double_16F8`.
- `src/game/notifications.h` is merged into `PointerExpiredNotification`
  (statics `NotifyInvalidActionOrEvent`, `NotifyInvalidTrigger`); the
  generated `initialvalues.cpp` still names the old header in a comment
  until `tools/initializers.py` is rerun. `tests/fakes.h`: `Concrete` lost
  `SendToFirstLink` and `GetCurrentSpeed`, gained `Mark`, `IronCurtain` and
  `ReceiveCommand` forwarders; its `SetTarget` recorder is `LastTargetSet`
  (TechnoClass now has the game's `LastTarget`); `FakeTerrain` is
  `Concrete<TerrainClass>`.
- Owed next: `HouseClass::CanBuild` (then `FindFactory`); the
  `BufferIOFileClass` buffer code (then `CCFileClass::Open`/`ReadBytes`,
  `StringTable::LoadFile`/`ReadFile`); `MapClass::AddContentAt`/
  `RemoveContentAt` (then the `Mark` overrides); `ReceiveDamage` (slot 91);
  `TechnoClass::TryNextPlanningTokenNode`; `HouseClass::TakeMoney` and a
  `ParasiteClass` header (then `TechnoClass::ReceiveCommand`); the type
  classes' `GetImage` demand loaders; `IsometricTileTypeClass`'s +0x2E4/
  +0x2E8 fields; the `TechnoClass` constructor (the Techno flag the tests
  set by hand); the `TeamClass` constructor.

## Decisions of wave 5b (2026-11-09)

Three range agents: 393 functions (lower 127, middle 133, upper 133); 5,377 of
17,603 converted, 1,532 of them test-pinned, 190 tests, 7.1% of code bytes.

- Constructors: `TechnoTypeClass` 0x710AF0, `TechnoClass(HouseClass *)`
  0x6F2B40, `RadioClass` 0x65A750, `TagClass`, `TeamClass`, `StorageClass`,
  `VeterancyStruct`, `AirstrikeClass`, `Kamikaze` (?). A default-constructed
  `TechnoClass`/`RadioClass` is the executable's fresh object (Techno flag
  set, in `TechnoClass::Array`, Ammo -1, TargetingTimer 45, RadioLinks
  capacity 1); tests no longer set the flag by hand. `StorageClass` and
  `VeterancyStruct` are no longer aggregates.
- `TechnoClass::Array` 0xA8EC78 and `TechnoTypeClass::Array` 0xA8EB00 are
  references bound to the generated globals. `tools/initializers.py` keeps a
  generated global that a source refers to as `InitialValues::<name>` even
  when sources mention its address; a global its owner defines itself
  (`IsometricTileTypeClass::Array` 0xA8ED28) is still left to the owner.
- File layer: the `BufferIOFileClass` buffer code (zero-filled cache block,
  negative counts do nothing, the hang hazard kept), `CCFileClass`
  (re-constructs its Buffer in place), `CDFileClass` search paths,
  `RAMFileClass`. The insert-CD prompt is a platform shim that counts
  requests (`src/platform/cd.h`: `Platform::CD_Requests`,
  `CD_LastRequested`); `Game::RequiredCD` 0x81C1D0.
- `MapClass::AddContentAt`/`RemoveContentAt` call members that are not
  converted yet through `requires`-detected helpers; 0x48DEE0 is copied
  inline, unmarked. `MapCoordBounds` at +0x124; `MovementZone` and
  `CellLevelPassabilityStruct` live in mapclass.h. `CellClass::GetCoords`
  0x486840 answers the cell centre.
- `AbstractClass::Size`/`GetClassID` are no longer pure: they answer 0 (the
  shared stub 0x4C9150). `FootClass::Mark` is converted; `tests/fakes.h`
  still forwards `Mark` to `TechnoClass::Mark`, tests call `FootClass::Mark`
  qualified.
- New minimal classes: `AircraftTrackerClass` (a map under 20 cells gets one
  list instead of the divide by zero), `AirstrikeClass`, `RadarClass` (its
  own `Instance` 0x87F7E8), `MPTeam` and the `MPGameModeClass` family,
  `Kamikaze`, the blitter templates `BlitPlain<T>`/`BlitTrans<T>`.
- A destructor and its deleting variant share one definition with two
  markers. Blitter slot parameter counts by words: Copy 8, Copy_Tinted 9,
  Move 7, Move_Tinted 8.
- Quirks kept: `ObjectClass::ComputeCRC` includes the redraw and selection
  flags only in campaign and skirmish; `GetOwners` answers 0x7FFFFFFF for a
  DoubleOwned type outside campaign; `IsometricTileTypeClass::AllowTiberium`
  is at +0x306 by disassembly (YRpp's layout says +0x304).
- MERGE notes left in the sources: `SpawnManagerClass` and `SuperClass` do
  not derive from `AbstractClass` yet; `RadarClass` against the Map object;
  `BuildingClass` plain methods for `TechnoClass` slots 181-183, 187, 255,
  281 and its own slot 321; MP slots 21/22/45 take a by-value
  `DynamicVectorClass<int>`; `union VoxelIndexKey` in locomotionclass.h;
  `LocomotionClass` names `LinkedTo` +0x08 / `Owner` +0x0C the reverse of
  YRpp (straighten in one pass); `ClassID` belongs in
  core/basicstructures.h; `TechnoClass::MoveFeedback` 0x822CF2.
- Open: `VectorClass` has an assignment operator but no copy constructor
  (needed before its destructor is converted); `Save`/`Load(IStream *)`
  wait for an IStream model; `GroundType::Array` 0x89EA40 is declared but
  unfilled.
- Owed next (foundation): `AbstractClass::AnnounceExpiredPointer` 0x7258D0
  (then the Tag/Team destructors, `TagClass::DeleteAll`,
  `TeamTypeClass::DestroyAllInstances`); `RulesClass` fields +0xFA8, +0xFF4,
  `RepairStep`, `RepairPercent`, `BuildSpeed`, `RefundPercent`;
  `BuildingTypeClass` cost-bonus fields +0x16D0..+0x16E0 and `SuperWeapon`
  +0x16F0; `HouseTypeClass::WallOwner` +0x1A7; `HouseClass` bytes
  +0x2BF/+0x2C0; `CellClass::BaseSpacerOfHouses` +0xDC and `Passability`
  +0x4C; `WarheadTypeClass::CellSpread`/`PercentAtMax`;
  `LocomotionClass::In_Which_Layer` (ILocomotion slot 29); a `Stun`
  override in `tests/fakes.h`; `NotifyInvalidHouse`/`NotifyInvalidNeuron`;
  `operator==(Point2D)`; `ObjectTypeClass::CreateObject` (slot 35) and
  `OverlayTypeClass` slot 27 declarations; `NodeNameType::Array` and
  `SessionClass::Config.Bases`.
- Owed next (conversion): `HouseClass::CanBuild` 0x4F7870 (callees
  0x459840, 0x4779E0, 0x49FAE0, 0x4CA160) then `FindFactory`;
  `HouseClass::TakeMoney` (0x6C9820); `BaseClass::ComputeCRC` 0x42F180 then
  `HouseClass::ComputeCRC`; `ObjectClass` Limbo/Unlimbo/Disappear/UnInit/
  Select/Deselect and its destructor; `BuildingClass::Mark` 0x43F180 and
  `GetImage` 0x4513D0; `CellClass::RecalcAttributes` 0x47D2B0;
  `TechnoClass` SelectWeapon 0x6F3330, GetFLH 0x6F3AD0, ReceiveDamage
  0x701900, IsCloseEnough 0x6F77B0, GetFireError 0x6FC0B0, SetTarget
  0x6FCDB0, Stun 0x6FCD40, Uncloak 0x7036C0; `ParasiteClass`;
  `StringTable::LoadFile` 0x7346A0 (0x595710, 0x6977C0);
  `Kamikaze::Add` 0x54E3B0.

## Decisions of wave 6a (2026-11-09)

Foundation pass, 21 functions, all pinned in `tests/w6afoundation_test.cpp`.

- `HouseClass::CanBuild` 0x4F7870 is converted and non-const:
  `CounterClass::GetItemCount` grows the counter to index + 10. Quirks kept:
  a house no human controls answers Buildable before the prerequisites and
  the BuildLimit; an upgrade prerequisite asks only the last placed,
  powered, non-selling building; the country bit uses 5 bits of the index
  (country 35 shares bit 3); an ordinary prerequisite fails only on a count
  of exactly zero, the generic lists need more than zero; infantry over the
  limit is not helped by production, the other kinds are; a BuildLimit of
  zero or below compares the factory-produced count against its magnitude
  (limit 0 means never). Deliberate change: a prerequisite code below -6 is
  never met (the original reads before `BuildingTypeClass::Array`).
- `HouseClass::TakeMoney`, `ComputeCRC`, `CalculateCostMultipliers`,
  `FirstBuildableFromArray`; `BaseClass::ComputeCRC` (`BaseClass` declares
  only what it reads); `TechnoClass::ReleaseLocomotor` (re-cast guard);
  `CellClass::SetWallOwner`; `StorageClass::RemoveAmount` returns the amount
  removed and takes the "all of it" branch on an unordered compare.
- `FootClass`/`AircraftClass::InWhichLayer` ask the locomotor
  (`LocomotionClass::In_Which_Layer`, ILocomotion slot 29); a null locomotor
  answers Ground. A test that wants an airborne foot needs a locomotor fake
  (`Airborne` in `tests/footwave5b_test.cpp`).
- `CounterClass` lives in `runtime/vectorclass.h`; `VectorClass` has a copy
  constructor (the executable has it only inlined in 0x4779E0, the
  `DynamicVectorClass<T>` copy constructor).
- `InfantryTypeClass`/`UnitTypeClass::GetArrayIndex` answer `ArrayIndex`
  (default -1). `HouseTypeClass` +0xB8 is `ArrayIndex`, +0xB4 `TypeIndex`;
  `WallOwner` defaults to true. `HijackerInfantryType` defaults to 0.
- TechnoClass slot 247 is `Crash` 0x459E50 (0x4DEBB0 is FootClass's entry).
  `ForceCreate` (slot 292) and `Stun` are pure with `tests/fakes.h` filled;
  type-class `CreateObject` (slot 35) answers null until the derived bodies
  are converted. No constructor sets the Foot flag yet; tests set it.
- Tidy-ups done: `ClassID` in `core/basicstructures.h`; `LocomotionClass`
  `Owner` +0x08 / `LinkedTo` +0x0C as YRpp names them; `SpawnManagerClass`
  and `SuperClass` derive from `AbstractClass`. `BuildingClass::Array`,
  `FactoryClass::Array` and `UnitClass::Array` are references bound to the
  generated globals.
- Type defaults bite in `CanBuild` tests: `RequiredHouses` defaults to 0
  (nothing may build) and `BuildLimit` to 0 (never); set both.
- Still blocked: `AbstractClass::AnnounceExpiredPointer` 0x7258D0 needs
  0x4A8BF0 `DisplayClass::SetActiveFoundation`, 0x55B880
  `LogicClass::PointerGotInvalid`, 0x577920 (needs 0x485130), 0x678850
  `RulesClass::PointerGotInvalid` (4,531 bytes, about 190 undeclared
  `RulesClass` fields; callees 0x67C360, 0x67C3F0) and 0x733160. Behind it:
  the Tag 0x6E4F60 and Team 0x6E8DE0 destructors, `TagClass::DeleteAll`,
  `TeamTypeClass::DestroyAllInstances`.
- Convertible now: `FindFactory` 0x5F7900 (slot 37).

## Decisions of wave 6b (2026-11-09)

Three range agents, 401 functions (lower 145, middle 115, upper 141), every
one pinned in `tests/w6l_*`, `tests/w6m_*` or `tests/w6u_*`.

- `// VERIFIES` and its address sit on one line; the ledger reads a line at
  a time.
- Every direct callee of `AbstractClass::AnnounceExpiredPointer` 0x7258D0 is
  now converted: `DisplayClass::SetActiveFoundation` 0x4A8BF0 (the copy stops
  at the end marker), `CellClass::PointerGotInvalid` (?) 0x485130 (named by
  behavior, null guard), `LogicClass::PointerGotInvalid` 0x55B880,
  `MapClass::PointerGotInvalid` 0x577920 (handles an object listed twice),
  `RulesClass::PointerGotInvalid` 0x678850 (4,531 bytes; 0x67C360 and
  0x67C3F0 are explicit `DynamicVectorClass` instantiations in
  `rulesclass.cpp`), `Game::RemoveFromCommandSelection` (?) 0x733160. The
  `PointerExpired` bodies of TeamClass, TeamTypeClass, TriggerTypeClass,
  TagClass, TagTypeClass, ScriptTypeClass and TiberiumClass exist.
- Memory-unsafe originals answered by their observable result: the
  `ComputeCRC` bodies of TeamClass, TriggerClass, TerrainClass and TagClass
  leave out the id of a null pointer; the `PointerExpired` bodies of the
  trigger family leave an empty chain alone for a null object;
  `TechnoClass::GetOwningHouseIndex` answers -1 without an owner;
  `ParasiteClass::CanExistOnVictimCell` treats an ownerless parasite as not
  naval and not a unit; `RadSiteClass::Deactivate` treats a zero
  `RadLevelDelay` as no steps left (the original divides by zero);
  `CellClass::CanThisExistHere` reads a null type as not naval;
  `GameOptionsClass::GetAnimSpeed` answers 0 outside its table;
  `MapSeedClass::LoadDescription` (?) copies at most 127 characters; a
  wrapped-negative alpha row in the table blitters reads row 0 and an alpha
  word past the table reads 0.
- Quirks kept: `CellClass::FindInfantrySubposition` skips positions 0 and 1;
  `BuildingClass::CanBeOccupiedBy` keeps the not-equal room test;
  `BuildingClass::GetShapeNumber` reverses a gate being sold twice;
  `ABuffer::Blitter` loses a single word and writes nothing for a negative
  count; `BlitTransLucent50` draws one pixel even for a length of zero or
  less; `BlitTranslucentWriteAlpha` dims at alpha 0; `LineTrail::DeleteAll`
  skips an element after each removal; `SpotlightClass::Update` deletes
  itself; `MapClass::MakeTraversable` answers true for any non-allied
  visitor; `MapClass::IsAreaFree` keeps its house-index shift mask; the
  siege mode's slot 4 makes only the second player an attacker; Unholy
  Alliance slots 4 and 6 do not call the base; `IPXAddressClass::AsString`
  reads the port from `this`; `TiberiumClass::GetSizeMax` adds to the low
  dword only; `ScriptTypeClass::PointerExpired` looks the team index up at
  the first action 18 only; `TriggerTypeClass::PointerExpired` passes
  `removed` = true whatever the caller gave; `BulletTypeClass::PointerExpired`
  ignores `removed`; BulletTypeClass slot 27 asks the floor twice.
- Table blitters (`graphics/xlatblitters.h`): one template per class, one
  marker per instantiation; 115 functions are 23 distinct bodies. The 31
  ZRead/ZReadWrite/ZReadWarp classes wait for `ZBuffer::Instance` 0x887644.
- Locomotors' ILocomotion-side entries (QueryInterface/AddRef/Release at
  0x4D0510..0x4D0530) are the language's thunks, stacked markers on one
  definition. `src/platform/com` is a small class registry
  standing in for the system COM calls. `long` is 64-bit on the host: an
  HRESULT's sign is tested through `int`.
- `LogicTags`/`MapTags` are references bound to generated globals; MapClass
  +0x115C is `CellClass::TaggedCells`. `TickStopwatch` 0x887338 is named by
  behavior. `LightSourceClass` has no converted destructor yet, so instances
  stay in `Array`. `TemporalClass` has its destructor and leaves `Array`.
- `VeinholeMonsterClass` derives from `ObjectClass` (not TerrainClass);
  0xB1D2F0 is `SharedVeinMap` by behavior.
- Multiplayer modes: slot 5 takes a `WideWstring *` (YRpp says DWORD); the
  initializer classes are nested in `MPGameModeClass`, slot 1 pure in the
  template. `IPXAddressClass` lives in `src/ipx`; all its names are by
  behavior; `Protocol` 0x828140 starts at 1.
- `MessageListClass`: the constructor zeroes all buffers; `height` is
  ignored (always 19); `Init` drops, does not delete, a stray `EditLabel`
  whose `IsEdit` is false.
- `ObjectTypeClass::FindFactory(bool allowOccupied, bool requirePower, bool
  requireCanBuild, HouseClass const * house)` is slot 37. Type-class slots
  29-31 of BuildingTypeClass, AircraftTypeClass and InfantryTypeClass answer
  the base body until their owners convert them.
- `TechnoClass::vt_entry_310` (slot 196) casts a Unit to FootClass: a
  `FakeTechno` of kind Unit must not call it. `AirstrikeClass::ResetTarget`
  reads `EliteAirstrikeTeamTypeIndex` +0x30 as the aircraft count.
  `FootClass::TubeIndex` +0x684 defaults to -1 and is tested as a signed
  byte. `SHPStruct` has a real destructor; `SHPReference::First` is
  0xB077B0. `AudioController` has its constructor; `ABuffer::Instance`
  0x87E8A4 stays null until the ABuffer constructor is converted.
- `tools/initializers.py` keeps an unnamed generated global too when a
  source binds it as `InitialValues::g_<address>` (`LogicTags`, `MapTags`).
- Owed to the next foundation pass:
  - `AnnounceExpiredPointer` 0x7258D0, then the Tag 0x6E4F60 and Team
    0x6E8DE0 destructors, `TagClass::DeleteAll` 0x6E5570,
    `TeamTypeClass::DestroyAllInstances` 0x6F0A70, `TActionClass::DeleteTag`.
  - ObjectClass slots 55 `Disappear`, 62 `UnInit`, 84 `Deselect` and the
    slot 89 signature `(CoordStruct const *, int)`; TechnoClass slots
    181-183, 187, 255 and ObjectTypeClass slot 32 declared virtual.
  - Fields: `RulesClass::MaxDamage` +0x16C8, `MaxVeinholeGrowth` +0xDC,
    +0xBC0 `SplashList`, +0x17B4, +0x2F4; `FootClass::LastMapCoords` +0x55C,
    bytes +0x688 and +0x6AF; `AnimClass` byte +0x195; `BuildingTypeClass`
    +0x1575, +0x1577, +0xDF8; `InfantryClass` +0x661; `HouseClass::SideIndex`
    +0x1E8; `ScenarioClass::HouseIndices` +0x1180; `WarheadTypeClass` +0x14D,
    +0x104 `AnimList`, +0x154; `SuperWeaponTypeClass::Type` +0xB4 and +0xC8;
    `SuperClass::Type` +0x28 and the SuperClass array 0xA83CBC;
    `PriorityQueueClass::LMost`/`RMost`.
  - `ZBuffer::Instance` 0x887644; `Surface::GetPitch` (+0x74); a `BSurface`
    class (vtable 0x7E2070); `IHouse::Available_Money`; the
    `Blitter::~Blitter` 0x499CC0 marker; the ToolTipIndex `IndexClass` at
    ToolTipManager +0x248; `TacticalClass` deriving from `AbstractClass`.
  - Lower reads `rules.PadAircraft` (0x45EDD0/0x45ED50) and
    `rules.TeamDelays` (0x4F6EC0) through the fields upper declared;
    `ObjectClass::FindFactory` 0x5F5C20 calls slot 37 directly;
    `MapClass::GetTotalDamage` 0x489180 gains its cap once `MaxDamage`
    exists; the FootClass constructor sets `AbstractFlag::Foot`.
- Convertible next: `CellClass::RecalcAttributes` 0x47D2B0 once its ten
  callees are in; `TacticalClass::RegisterDirtyArea` 0x6D2790 (blocks
  0x4852D0, 0x486E70, `BuildingClass::Mark` 0x43F180, `ObjectClass::Limbo`);
  FootClass slots 0x4DBDA0, 0x4DBFD0, 0x4DB9B0, 0x4DBA50, 0x4DC810; the
  Hover/Mech/Jumpjet locomotor slots.

## Decisions of wave 7a (2026-11-09)

Foundation pass, 62 functions, all pinned in `tests/w7a_*_test.cpp`.

- `AbstractClass::AnnounceExpiredPointer` 0x7258D0 is converted. Quirks
  kept: the kind decides before the object flag (an anim reaches only the
  anim list, a house only the house list plus LogicClass); TacticalClass is
  always told `removed` = true; the list count is re-read each step, so a
  listener that leaves makes the next one be skipped; a disk laser naming
  the dying techno as owner and target is queued twice;
  `RulesClass::PointerGotInvalid` never reads `removed`.
- Real Tag 0x6E4F60, Team 0x6E8DE0 and Object 0x5F3B80 destructors run in
  every test and unregister from the notify lists. Tag: announces twice,
  walks `CellClass::TaggedCells`, queues its triggers in `DestroyedObjects`
  in chain order; only the first chain trigger's house counts for the
  allow-win step; the walk index always steps back. Team: a typeless team
  scores on the AI trigger with no first team type; a transient team deletes
  its type; an inactive game frees no member; teams never free their script.
  Object: removes only its first `DestroyedObjects` entry and announces
  nothing.
- Memory-unsafe originals answered by their result: `TagClass::DeleteAll`
  stops at a null first entry (the original loops forever);
  `TActionClass::DeleteTag` walks to the live count.
- `ObjectClass` `Limbo`, `Disappear`, `UnInit`, `Deselect` are converted;
  RadioClass, AnimClass, TerrainClass and BuildingLightClass redeclare
  `Limbo` pure, FootClass/BuildingClass `Disappear` and FootClass/AnimClass
  `UnInit` are pure. The fakes count and forward `Disappear`/`UnInit`; the
  fake `Limbo()` stays a counting stub. OverlayClass is concrete.
- `TacticalClass` derives from `AbstractClass`; `RegisterDirtyArea` 0x6D2790
  keeps the `Drawing::Union` +1 quirk. `MapClass::Instance` is a reference
  to `DisplayClass::Instance`. `DiskLaserClass::Expired` is merged into
  `DestroyedObjects`, `TeamClass::NotifyInvalidNeuron` into
  `PointerExpiredNotification::NotifyInvalidNeuron`.
- `TechnoClass::NotifyInvalidHouse` 0xB0F6C8 stays a separate vector until
  the TechnoClass destructor 0x6F4500 exists (a techno leaves the list only
  there): until then a house announcement does not reach technos.
- `graphics/surface.h` holds `Surface`, `XSurface`, `BSurface` (vtable
  0x7E2070); `BSurface::FillRect` fills nothing until XSurface's drawing
  slots exist; `ZBuffer::Instance` 0x887644 and `ABuffer::Instance` stay
  null until their constructors. DSurface still derives from Surface (its
  vtable says XSurface).
- `BuildingTypeClass::GetCost` 0x45ED50 is an override now, so
  `GetActualCost` answers change for buildings. `AudioController` has its
  destructor. Isotile `GetImage` answers the base `Image` until
  0x544CB0/0x547020.
- Corrections to YRpp readings: +0x661 is `BuildingClass::IsOverpowered`;
  the ToolTipIndex `IndexClass<ToolTip *>` is at ToolTipManager +0x24C.
  IHouse methods are plain HouseClass members.
- For tests: every ObjectClass registers in four notify lists, so any
  announcement calls `PointerExpired` on every live object; classes that
  never unregister (TriggerClass, TEventClass, TActionClass, the type
  classes) must be `static` in tests. A typeless tag queues itself in
  `DestroyedObjects` on a type or trigger announcement: save and restore
  `DestroyedObjects.Count`. A class deriving from TechnoClass outside
  `Concrete<>` provides the pure slots 187 and 234. `RulesClass::MaxDamage`
  defaults to 0: damage tests set it. A default TeamTypeClass has
  `Waypoint` 0; tests set -1. With `-Wuse-after-free`, take a
  `std::uintptr_t` of an address before `delete`.
- A class's global is bound to the generated one by reference
  (`InitialValues::<name>`); defining it by value makes
  `tools/initializers.py` drop the generated global.
- Still blocked: `CellClass::RecalcAttributes` 0x47D2B0 (0x421EA0, 0x47CA80,
  0x547370, 0x544C20 via 0x547020/0x549E90, 0x727FD0); 0x486E70 (0x47FB90,
  0x47FDE0, 0x47FF80, 0x6551C0); `BuildingClass::Mark` 0x43F180 (0x5678E0,
  0x5FC380); the FootClass constructor 0x4D31E0 (sets the Foot flag; needs
  0x4E0E80) and destructor 0x4D3590 behind the TechnoClass destructor
  0x6F4500 (0x4E0410, 0x636310, 0x63F000, 0x6B0AE0, 0x74FF40); the type
  destructors behind 0x711AE0 (0x45A270, 0x45ADD0, 0x477D20, 0x5251C0,
  0x5F7400, 0x717DB0); `FootClass::Crash` 0x4DEBB0 behind
  `TagClass::RaiseEvent` 0x6E53A0; slot 234 behind 0x6F7220; slot 187
  0x704350/0x4DAFC0; `LightSourceClass` destructor 0x555150 (0x554AF0).
- Convertible now: SuperClass 0x6CE0B0, 0x6CB830, 0x6CE020;
  `VeinholeMonsterClass::RecalculateSpread` 0x74E6B0; ABuffer 0x410CE0,
  0x410DC0; ZBuffer 0x7BC970, 0x7BCA50; the ZRead table blitters
  0x492A10-0x493C90 and 0x494B60-0x496070; ToolTipManager 0x724580,
  0x724730, 0x7248C0; `IHouse::Available_Storage` 0x4F69D0; XSurface drawing
  slots 0x7BA5E0-0x7BBCF0; ObjectTypeClass slot 32 overrides 0x644940,
  0x645930, 0x74BA10.

## Decisions of wave 7b (2026-11-09)

Three range agents, 433 functions (lower 147, middle 148, upper 138), every
one pinned in `tests/w7l_*`, `tests/w7m_*` or `tests/w7u_*`.

- Cross-range waits: each range converted a FIRST list of small callees the
  others wait on, and the waiting range looked for the marker with
  `grep -rn "gamemd 0x…" src/` (never the ledger, which only the central
  pass rebuilds).
- `AbstractClass::Create_ID` 0x410230 is a plain method, not a virtual.
  `tests/w7a_object_test.cpp` TestLimbo marks a default-kind (Unit)
  `FakeObject`, so `ObjectClass::Mark` calls TechnoClass slot 176 on a
  non-techno; it faults as soon as AbstractClass gains a virtual.
- Vector template instantiations are claimed by a marker and an explicit
  instantiation in the element type's owning .cpp (97 in the middle range,
  checked by a normalized pseudocode diff); 0x413A70 is
  `DynamicVectorClass<TechnoClass *>::AddItem`. `IndexClass` copy
  operations stay deleted.
- Adjustor thunks (AddRef/Release of HouseClass, HouseTypeClass) are stacked
  markers above one definition.
- Per-file globals are bound by reference to `InitialValues` (zero
  coordinates 0xA8F180.., 0xA8F1C0; 0x89E870 is `ComputedLevelHeight` in
  mapclass.cpp, and `SelectDamageAnimation` reads it, not
  `Unsorted::LevelHeight`). `AnimClass::Array` is bound to
  `InitialValues::AnimClass_Array`.
- x87: `fcompl` + C0 test is written `fabs(double(x)) >= 0.005` through
  fpu.h; random results are pinned against a second same-seed generator.
- Locomotors: one file pair per class under `src/locomotion/`
  (HoverLocomotionClass, MechLocomotionClass); YRpp's `Destination` is
  `MovingDestination`. Hover slots 3, 9, 16, 17, 25, 26 and Mech slots 16,
  17 still inherit base bodies.
- `MapClass::UnselectAll` and `SelectDamageAnimation` are static as in
  YRpp; `RevealCheck` is non-static but never reads `this`.
  `ObjectClass::Select` is the new virtual slot 83: the null-`this` test is
  dropped, front insertion for HasPrimary types is AddItem's growth rule
  plus a shift, and a full list that cannot grow still flags the object and
  answers true (quirk kept). Technos inherit it until
  `TechnoClass::Select` 0x6FBFA0 is converted.
- `SelectDamageAnimation` with damage <= -35 (splash) or <= -25 (explosion)
  gives null instead of indexing before the list; -34..-1 / -24..-1 give
  the first entry.
- `ImageName_SetTheaterLetter` 0x5F96B0, `ImageName_SetGenericLetter`
  0x5F9710, `OverlayClass::GetDrawOffset` 0x5FDCC0, the Ballistics names,
  `Runtime::ConstructArray` 0x4068F0, `CounterClass::GetTotal`,
  `AircraftTrackerClass::AppendList`/`NeighborIndex`,
  `CellClass::GetTileRect`/`GetOverlayDrawOffset`/`GetLevel`,
  `BuildingTypeClass::GetRubbleImage`, `InfantryClass::IsDying` and the
  BeaconManagerClass names are by behavior. `Coord2Cell` is named after
  YRpp's helper.
- `AbstractTypeClass`'s destructor unregisters the type; tests use static
  type objects. `VocClass` has a minimal header.
- FootClass: the constructor sets the Foot flag, `FrozenStill` true,
  `SpeedMultiplier` 1.0 and joins `FootClass::Array`; tests wanting a
  moving foot clear `FrozenStill`. `NotifyInvalidTeam` stays separate until
  the destructor 0x4D3590 lands. The `TechnoClass::ArrayItems/ArrayCount`
  stand-in is marked MERGE into `FootClass::Array`. Slots 177 and 179 are
  new virtuals; 179 is pure with a stub in `tests/fakes.h`; the fakes'
  `EnterIdleMode` records calls. A `Sequence` enum exists.
- SHP: SHPStruct scratch statics; `SHPReference::NextIndex` starts at 1.
  The 0x69Exxx SHP functions and the 0x54xxxx isotile functions were
  converted by the header's owner (lower), per the class-ownership rule.
- `BuildingTypeClass::GetImage` is const with a const_cast and clears the
  260-byte name buffer. `BuildingClass::FirstActiveSWIdx` indexes
  `SuperClass::Array` by type index unchecked, as the original.
- AITrigger charged tests share one helper; a recharge time of 0 is "not
  charged" (0/0 and x/0 on the x87).
- `ABuffer`'s constructor throws instead of faulting on a failed
  allocation.
- `AircraftTrackerClass::FillCurrentVector` does not empty `CurrentVector`
  and never ends when a 16-bit coordinate wraps (kept).
- `AnimClass::SetOwnerObject` removes/submits unconditionally when joining
  but only when on the map when leaving.
- CellClass: `GetLevel` tests bit 0x80; `GetTileRect`'s no-file answer is
  an empty rectangle at the centre's leptons; the sub-tile is clamped, not
  wrapped; `Rubble` +0x40 added. `GetContainingRect` loads a reference
  picture while `ShapeRect` does not. Ore with no slope/flat types divides
  by zero as the original. `MarkForRedraw` uses `Drawing::Union` for the
  two inlined unions and hands on even an empty rectangle.
  `TrajectoryHelper::GetObstacle`'s second-pass quirk is kept.
- Z blitters (`graphics/xlatblitters.h`, 17 classes, 85 functions):
  `Blitter_In_Front`/`Blitter_Next_Depth` are helpers, not game functions.
  The depth word is zero-extended and compared signed.
  `BlitPlainXlatZReadWrite` stores only the low byte of the depth. Warp
  classes read the pixel underneath at `dst[warp]` and the forwarders pass
  warp 0. ZRemap classes fetch `*Remap` before the length test. The
  deleting destructors are byte-identical to 0x499F20's. Expected values
  come from a small Python model.
- Isotile: host layout of a loaded tile file is one allocation of the
  16-byte header, then one host pointer per cell, then the whole file as on
  disk; pointers point into that copy. `IsoTileCellImage` is packed to
  alignment 1 (`FirstColor` +0x2B, `SecondColor` +0x2E added). Names by
  behavior: `LoadTileFile`, `BuildCellColors`, `HasCell`, `HasTileFile`,
  `GetCellColors`, `CellColors` (+0x2A4), `DemandLoad` (+0x2F4),
  `CellsAcross`/`CellsDown` (+0x2E4/+0x2E8). `FileName` is declared 0x10
  bytes (+0x2F5..+0x304; YRpp says 0xE).
  - Memory-unsafe cases: a file shorter than its header or its table leaves
    no image; a cell header outside the file is an absent cell; only cells
    below the low-byte product of the counts get a pointer; `GetCellColors`
    answers null for an index outside the vector, a level outside 0..12 or
    an absent cell; `HasCell` with index -1..-4 answers for the header's
    ints (kept) and false below that. `BuildCellColors` frees a block the
    vector refused (the original leaks it).
  - Quirks kept: the last step's blend share is the float just below 1
    (0x3F7FFFFF) because of chopped arithmetic, so step 12 stops one short
    of the brightened colour; shift counts are masked to five bits;
    `HasCell` loads the file even without `load`, because slot 39 loads on
    demand.
  - For the converter of CellClass 0x47BDB0: it passes the cell's byte at
    +0x11A (declared `Height`) as the sub-tile index and `Level` (+0x11B)
    as the level; levels 13 and 14 read behind the 0x34-byte colour block
    in the original, so that converter must decide what colour they give.
- Planning classes live in `src/planning/planningtokenclass.*`; vector
  removals by value are `Planning::Remove*` free functions.
  `PlanningTokenClass::Destroy()` is 0x636310. The token's +0x1D..+0x8B is
  `LastPacket`, an EventClass kept as bytes; EventClass +0x1D holds 2 for
  planned orders. `TakenPackets` binds `g_ac4b48`; the other planning
  globals are defined in that .cpp until the generator declares them.
  `TechnoClass::ClearPlanningTokens` is a static.
- Type destructors: `VoxelStruct::Release()` is the executable's
  VoxelStruct destructor kept as a method; `~VoxLib` frees its three
  blocks, so a stack-built VoxLib in a test nulls its pointers.
  ObjectTypeClass holds the four IndexClass voxel caches; type classes are
  non-copyable. Type destructors remove the type from the arrays: a test
  that destroys a type installs `RulesClass::Instance`. `SideClass` lives
  in `src/side/` with its INI constructor; `Array` is defined by value
  until the generator emits 0x8B4120. `TActionClass` and `ParasiteClass`
  have their real destructors; parasites in tests stay in static raw
  storage or are destroyed with the lists in place.
- Scenario: `NextUniqueID` 0x68BCB0, `Game::LastSelectionCommand` /
  `SelectionCommandFlag` (0x731D00) are named by behavior. `UniqueID`
  defaults to 0 until the constructor is converted. `ScenarioVariable` is
  0x29 bytes; `GlobalVariables[50]` at +0x1C88, `LocalVariables[100]` at
  +0x248A. `GetWaypointCoords3D` adds `InitialValues::g_b054bc` for bridge
  cells. `RadarClass` reads the playable area from
  `MapClass::Instance.VisibleRect`. `BlendColors` / `ScaleColor` are free
  functions in `color/colorstruct.*`.
- TechnoClass: the five slot 187 cell scans (0x703B10, 0x703CC0, 0x703E70,
  0x704000, 0x704240) are named by behavior and drop the always-true null
  checks (`GetCellAt` never answers null). Slot 232 `Stun` and slot 242
  `SetTarget` are no longer pure; slot 195 `GetCrew` and slot 235
  `IsCloseEnoughToAttack` are new virtuals; slot 289 `EnterIdleMode`
  0x709A40 is converted; slots 187 and 234 stay pure.
  - `SetTarget` clears only the low byte of `ShouldLoseTargetNow`. A
    spawned non-missile aircraft with ammunition, in Attack status 5 to 9,
    loses its ammunition and gets no target. A techno in a bunker is
    swapped for the bunker when the shooter's temporal weapon is at work,
    its weapon 0 has a locomotor warhead, or it owns an air strike; weapon
    0 is read through slot 254 without a null check on the type. Aiming at
    itself aims at the cell it stands in.
- Surfaces: `Surface` declares slots 4 `FillRectEx` and 6 `Fill` as stub
  virtuals; `XSurface` overrides 4/5/6 and declares slots 34/35; DSurface's
  own slots 4/5 (0x4BB620, 0x4BB5F0) are not converted. A `BSurface` now
  fills for real, so `ABuffer`'s 0x7F and `ZBuffer`'s 0xFFFF constructor
  fills write the buffer. `ZBuffer() = default` keeps `ZBuffer z{}` all
  zero; `ZBuffer::Instance` is still set by tests only.
- Memory-unsafe originals answered by their observable result: the SW
  handlers of TActionClass treat index == Count as out of range;
  `SpawnManagerClass::UnlinkPointer` with a null object treats an empty
  node as lost; `UnitClass::APCOpenDoor` returns for a null locomotor; the
  `ZBuffer` constructor throws on a failed allocation.
- Quirks kept: `SetAmbientChangeStep` / `SetAmbientChangeRate` read
  `Value`'s bytes as a float; `ToolTipIndexClass` is its own struct because
  that instantiation sorts signed and searches unsigned, and
  `ToolTipManager`'s implicit destructor frees the index table but not the
  tips; `XSurface::FillRect` passes its rectangle as the clip and the whole
  surface moved to that corner as the rectangle, so a rect starting k
  columns left of (or rows above) the surface never reaches the last k
  columns (rows); a failed lock in `FillRectEx` / `PutPixelClip` /
  `GetPixelClip` is not given back; a fill colour above 0xFFFF bleeds into
  every second pixel of the paired stores; `ParticleSystemClass::UnInit`
  only sets `TimeToDie`, and `IsDead` is `TimeToDie` with no particles
  left without asking `IsAlive`.
- New fields: `RulesClass::AmbientChangeRate` / `AmbientChangeStep`;
  `ScenarioClass::AmbientOriginal` / `AmbientTarget`;
  `SpawnManagerClass::RegenRate` / `ReloadRate`;
  `SuperClass::CameoChargeState`; `SuperWeaponTypeClass::PreClick`;
  `WeaponTypeClass::Warhead` +0xAC; `WarheadTypeClass::IsLocomotor` +0x15B.
  `ActionText` lives in `tactionclass.h`.
- For tests: `DestroyedObjects` is the global of
  `trigger/destroyedobjects.h`; a `TransitionTimer` is stamped with the
  frame of its construction; `AirstrikeClass::ClearTarget` only acts with
  `Game::IsActive` set; a concrete ParticleSystemClass needs a local
  subclass filling the five pure slots.
- Owed to the next foundation pass:
  - Fields: `RulesClass::LineTrailColorOverride` +0x1863
    (`ObjectClass::Unlimbo` 0x5F4EC0, then the OverlayClass constructor
    0x5FC380 and 0x5FE530), `RulesClass::BuildupTime` +0x1518
    (`BuildingTypeClass::LoadBuildup` 0x465960, BuildingClass slot 27
    0x4513D0), `WarheadTypeClass::Wall` +0x144 (0x4CC310),
    `BuildingTypeClass::Refinery` +0x16BB, `UnitTypeClass::Harvester`
    +0xE0E and the int globals 0x843124 / 0x843120 / 0x84311C
    (`TechnoClass::GetZAdjustment` 0x704350, the last piece of slot 187),
    `CellClass` +0x5C and +0x138 (`RegisterCellAsVisible` 0x6DA7D0),
    `HouseClass` +0x24, +0x1F4, +0x1F9, +0x244, +0x26C..+0x278, +0x2EC,
    +0x5434, +0x5488 with `ScenarioClass` +0x11E8/+0x11F0, +0x352C and
    `TechnoTypeClass` +0xEB8 (`TEventClass::HasOccured` 0x71E940),
    `BuildingClass` +0x600, +0x4DC, slot 311 0x445F80 and
    `BuildingTypeClass` +0x154B (TAction 0x6E2970, 0x6E4200), `HouseClass`
    +0x565C..+0x5668 (TAction 0x6E3300..0x6E3360).
  - A `FoggedObjectClass` declaration (fog chain 0x4D2790 -> 0x486C50 ->
    0x486BF0); headers for ParticleClass, ParticleSystemTypeClass and the
    three classes of the slot 32 overrides 0x644940, 0x645930, 0x74BA10;
    the planning globals and `SideClass::Array` 0x8B4120 from the
    generator.
  - AbstractClass has no QueryInterface slot (HouseTypeClass declares its
    own virtual); base LocomotionClass GetClassID/Load/Save; VectorClass
    slots 1, 4, 5, 6 and its destructor in `runtime/vectorclass.h`; the
    Hover/Mech slots that inherit base bodies made pure with fakes.
  - Slot 242 `SetTarget`: BuildingClass 0x443B90 and InfantryClass 0x51B1F0
    have their own body in the executable but inherit TechnoClass's until
    declared; likewise BuildingClass `GetCrew` 0x44EB10 (slot 195).
  - The TestLimbo fix in `tests/w7a_object_test.cpp`; the stale comment in
    `src/types/objecttypeclass.h` that lists 0x544CB0 as unconverted.
- Convertible now (in the frontier; some need only a field from the list
  above): TubeClass constructor 0x727FD0; 0x6F6F60 and 0x6F70E0 (degraded
  pseudocode with float work, use the disassembly and fpu.h); planning
  0x6352D0; FootClass `Stun` 0x4D5660; FacingClass constructor 0x4C91E0
  (then Hover 0x513C20, 0x513CB0 and Jumpjet 0x54AC40); 0x6D2120 (then
  Mech `Move_To` 0x5B0080); `SetupLAT` 0x47CA80; isotile 0x547370;
  0x5558E0; 0x645D20; 0x56D100; 0x5B40B0; `AnimTypeClass::GetImage`
  0x428C30; `AssignStartingPositionsToHouse` 0x5D6890;
  `GScreenClass::UpdatePrimarySurface` 0x4F4780;
  `TechnoClass::SelectWeapon` 0x6F3330;
  `VeinholeMonsterClass::RecalculateSpread` 0x74E6B0; audio 0x4052F0.
- Still blocked, by the new ledger:
  - FootClass destructor 0x4D3590 <- TechnoClass destructor 0x6F4500 <-
    `SlaveManagerClass::Killed` 0x6B0AE0 (and 0x74FF40) <-
    `VocClass::PlayAt` 0x7509E0 <- audio 0x405190, 0x4061D0, 0x406270,
    0x750AC0, which wait on 0x4072D0, 0x407420, 0x407450, 0x407520,
    0x407530, 0x407150, 0x407170, 0x4071C0, 0x405130, 0x405140, 0x405160.
  - FootClass slot 187 0x4DAFC0 <- 0x704350; slot 179 0x4D3810 <- 0x56D100.
  - DisplayClass 0x4A9CA0 / 0x4A9DD0 <- 0x6DA7D0 and the fog chain; they
    block `RadarClass` 0x653830 and `RevealArea2` 0x5678E0.
  - `BounceClass::Initialize` 0x4397E0 <- 0x645D20.
  - Lighting: 0x555DA0 (<- 0x48E740, 0x48EBF0, 0x4BBC90, 0x556090) ->
    `LightConvertClass::InitLightConvert` 0x544E70; 0x5558E0 ->
    `CellClass::ProcessColourComponents` 0x484180 -> 0x484050, 0x483E30 ->
    LightSourceClass 0x554D50 (also 0x544FF0, 0x5B1E40 <- 0x4E6150) ->
    0x554AF0 -> destructor 0x555150.
  - `CellClass::RecalcAttributes` 0x47D2B0 <- 0x421EA0 (<- 0x424CE0,
    0x4397E0, 0x5678E0, 0x5F4EC0, 0x7509E0), 0x47CA80, 0x547370, 0x727FD0.
  - AnimTypeClass 0x427B50 <- 0x5B40B0, 0x5F9070; 0x4AE4F0 <- 0x692300;
    `SideClass::ComputeCRC` 0x6A4710 <- 0x410BE0 <- 0x4A1DB0; CellClass
    0x47BDB0 <- 0x4068E0, 0x4814F0, 0x544E00, 0x5471F0, 0x5FED00.
  - `TagClass::RaiseEvent` 0x6E53A0 <- `TriggerClass::RegisterEvent`
    0x7264C0 (<- 0x71E940) and `FireActions` 0x7265C0 <-
    `TActionClass::Execute` 0x6DD8B0 (the seven handlers under the fields
    above, 0x6E0080, 0x6D0F00, 0x5F6CB0, 0x750E20, 0x539EB0 and more).
    `RaiseEvent` blocks `ObjectClass::ReceiveDamage` 0x5F5390 (slot 91;
    blocks `RespawnStartingBuildings` 0x50D320, 0x4FC790, 0x4FC820,
    0x4FC8D0) and `TechnoClass::Select` 0x6FBFA0 (also 0x637840).
  - 0x6F7220 <- 0x4CC310, 0x6F6F60, 0x6F70E0; it blocks TechnoClass slot
    234 0x6F77B0.
- Not attempted: alpha + depth blitters 0x494B60-0x496070 (13 classes);
  LightSourceClass 0x554AF0; MessageListClass; Jumpjet slots; XSurface
  drawing slots 1-3 and 7-22; the rest of ParticleSystemClass and
  SlaveManagerClass.

## Decisions of wave 8a (2026-11-10)

Foundation pass, 100 functions, every one pinned in `tests/w8a_*`. Chains
(a) to (g) and (i) of the brief are in; the audio chain under the
TechnoClass destructor was not started.

- Declared: every field of the wave 7b "Owed" list (YRpp names; `(?)`
  where chosen by behavior: `CellClass::VisibleFrame` +0x5C,
  `TechnoClass::ZAdjustBehindRock` / `ZAdjustNearSlope` / `ZAdjustOnSlope`
  0x843124 / 0x843120 / 0x84311C). The brief's "TechnoTypeClass +0xEB8" is
  `BuildingTypeClass::Factory`; HouseClass +0x24 is the IHouse interface;
  BuildingClass +0x4DC is the vtable offset of slot 311 `Place(bool)`
  (pure with a fake). New enum `DirType` in `objectclass.h`.
- New classes: `FoggedObjectClass` (`src/foggedobject/`), `ParticleClass`
  and `ParticleSystemTypeClass` (`src/particle/`), all minimal; `TubeClass`
  is a real class with constructor, destructor and `Array`;
  `src/map/cellspread.*`; `src/runtime/timer.cpp`
  (`CDTimerClass::GetTimeLeft` 0x426630 is the one out-of-line copy; other
  code keeps its inlined arithmetic).
- Slots: AbstractClass `QueryInterface` is a virtual with the House,
  HouseType and Aircraft overrides (Aircraft with an unknown id does AddRef
  and answers S_OK with a null out; House does not answer IRTTITypeInfo).
  VectorClass has all seven slots and its real destructor. Base
  LocomotionClass `GetClassID`/`Load` answer 0; `Save` 0x55AA60 is pure.
  TechnoClass slot 54 `Unlimbo` is pure for technos (the fake counts and
  answers `UnlimboResult`); slot 187 has TechnoClass and FootClass bodies;
  slot 234 is a body; slot 257 is a virtual (BuildingClass 0x458E00 is its
  override); slot 200 `vt_entry_320` is declared (TechnoClass false,
  FootClass 0x4DA1D0 pure, fake `MayLeave`). FootClass slot 179 is a body.
  BuildingClass slots 27, 195, 212, 242 and InfantryClass slots 242, 341
  are converted; InfantryClass slot 342 `PlayAnim` is pure with a fake.
  `BuildingTypeClass::LoadBuildup` is slot 48.
- Recorder fakes stay recorders: slots 54, 179, 187, 234, 242, `Stun`,
  Mech `Move_To` keep their recording fakes; converted bodies are tested
  with qualified calls such as `techno.TechnoClass::IsCloseEnough(...)`.
- Globals now bound to `InitialValues::…`: the planning globals,
  `PlanningTokenClass::Array`, `SideClass::Array`, `TubeClass::Array`,
  `OverlayClass::Array`, `TacticalClass::PixelToHeightFactor`.
  `TacticalClass::HeightToPixelFactor` 0xB0CD48 is still a by-value 0.0
  although the generator computes `InitialValues::g_b0cd48`; existing tests
  rely on 0.0 (owed). The vector at 0xA83DC8 is
  `DynamicVectorClass<ParticleClass *>` but is generated under the name
  `VeinholeMonsterClass_IsCurrentPosAffected` (the name list looks wrong).
- The game's square root `Math::sqrt` 0x4CAC40 is not exact: range tests
  keep clear of boundaries or ask it for the root of a hand-computed sum.
  Chopped arithmetic is visible: `LoadBuildup` with BuildupTime 0.06 and 3
  frames gives 17, not 18 (pinned).
- The map hierarchy has no virtuals: `DisplayClass::RevealFogShroud` (slot
  37) and `MapCellFoggedness` (slot 38) are plain members;
  `RadarClass::RevealFogShroud` forwards to `DisplayClass::Instance`
  (MERGE). The two recursive calls in `MapCellFoggedness` are unreachable
  with `GetOcclusion` as it is, and are kept.
- The cell-spread tables (0x561910, 0x5638D0) are hand-converted; the
  generator classes their initializers as `other`. Quirks kept: entries 319
  and 322 are both (-3, 11), with (3, -11) missing; step 101 points
  outward.
- `MapClass::RevealArea2` quirks kept: radius capped at 10; outer-rings
  mode skips `NumCells[radius-3]` entries; three fixed cells are never
  revealed in LAN/Internet games unless the mode answers slot 1; a house is
  replaced by the player through `RadarVisibleTo` or an alliance plus
  `AllyReveal`; the fifth parameter is unread.
- `TacticalClass::RegisterCellAsVisible` acts only with
  `MapClass::RedrawBitfield == 0` (the tree default is 2), projects with
  `AdjustForZ(0)`, and uses 799 of the 800 entries.
- `TEventClass::HasOccured` takes a sixth parameter `source` that YRpp
  lacks. A variable event on a variable that does not exist answers the low
  byte of the `persistent` pointer, reproduced as such. Kind 0x14
  (BuildUnitType) reads +0x274 and kind 0x16 (BuildAircraftType) reads
  +0x278, so the YRpp names `LastBuiltAircraftType` / `LastBuiltVehicleType`
  look swapped; the offsets are right. Unknown kinds answer true.
- `TechnoClass::InRange` (?) 0x6F7220: the flat-distance branch tests
  `WhatAmI() == 3`, which is AircraftType, so it is dead for technos; kept
  literally. The arcing branch uses the flat elevation bonus (0x6F70E0),
  the straight branch the slant one (0x6F6F60).
- Faults replaced by an observable result, each commented: SpyAsInfantry
  with no disguise gives false; `RegisterEvent` with a type that has no
  house passes no house; `ElevationIncrement` 0 gives no bonus;
  `IsCloseEnough` with a null weapon slot gives false; a fogged building
  without a picture has no foundation; a typeless object's trail is "no
  trail".
- `FacingClass` has both a default constructor (tests, initializers) and
  the converted `FacingClass(int)`. 0xA8F1B4 is `BridgeHeightCopy` (?).
- For tests: a test that links a hover locomotor needs a typed owner
  (`Link_To_Object` reads the type unchecked); fog tests set
  `MapClass::Instance.RedrawBitfield = 0`; the default `OverlayTypeClass`
  constructor does not list itself in `Array`; concrete `ParticleClass`
  and `ParticleSystemTypeClass` need local subclasses (3 and 2 pure
  slots), a concrete `ParticleSystemClass` only `Update` and `DrawIt`;
  `ParticleClass::Type` is an `ObjectTypeClass *` until ParticleTypeClass
  exists; tests that watch frees replace global operator new/delete in
  their own executable; `w8a_buildup_test` writes and removes small `.SHP`
  files in its working directory.
- Still blocked, by the new ledger:
  - The audio chain: 0x4052F0, 0x407150, 0x407170, 0x4071C0, 0x4071A0,
    0x405130, 0x405140, 0x405160, 0x4072D0, 0x407420, 0x407450, 0x407520,
    0x407530 are convertible; then 0x407100, 0x401000, 0x4061D0, 0x406270,
    0x750AC0, 0x405190, then `VocClass::PlayAt` 0x7509E0, then
    `SlaveManagerClass::Killed` 0x6B0AE0, the TechnoClass destructor
    0x6F4500 and the FootClass destructor 0x4D3590 (with the
    `NotifyInvalidTeam` and `ArrayItems/ArrayCount` merges). InfantryClass
    slot 342 0x51D6F0 also waits on 0x7509E0.
  - A cycle to convert as one group once `PlayAt` exists: the AnimClass
    constructor 0x421EA0 <-> `AnimClass::Start` 0x424CE0 <->
    `CellClass::RecalcAttributes` 0x47D2B0 (with 0x424F00, 0x480A80,
    0x489280, 0x56D460, 0x584550, `SetupLAT` 0x47CA80, isotile 0x547370).
    The AnimClass constructor blocks `ObjectClass::ReceiveDamage` 0x5F5390,
    Hover `Process` 0x514310 and `OverlayClass::Mark` 0x5FC570.
  - `TagClass::RaiseEvent` 0x6E53A0 <- `FireActions` 0x7265C0 <-
    `TActionClass::Execute` 0x6DD8B0 (0x452260, 0x452360, 0x457DE0,
    0x46B640, 0x48A620, 0x4AC660, 0x4AC8C0, 0x4ACAC0, 0x4F4480, 0x4F9B70
    and more; the handlers 0x6E2970, 0x6E3300.., 0x6E4200, 0x6E0080 are
    convertible now). `RaiseEvent` blocks `TechnoClass::Select` 0x6FBFA0
    (0x637840 is convertible).
  - Slot 54 `Unlimbo` bodies: TechnoClass 0x6F6CA0 <- 0x502A80, 0x567DA0,
    0x6557F0; Foot 0x4D7170, Infantry 0x51DFF0, Unit 0x737BA0, Aircraft
    0x414310 and Building 0x440580 chain behind it. BuildingClass slot 311
    0x445F80 misses thirteen callees. FootClass slot 200 0x4DA1D0 <-
    0x6EC300 <- 0x6915D0.
  - Lighting, unchanged: 0x555DA0 (<- 0x48E740, 0x48EBF0, 0x4BBC90,
    0x556090) -> 0x544E70; 0x5558E0 (convertible) -> 0x484180 -> 0x484050,
    0x483E30 -> LightSourceClass 0x554D50 -> 0x554AF0 -> 0x555150.
  - Locomotors: Hover `Move_To` 0x514D90 <- 0x514F70, 0x5164D0; Hover
    `Load` 0x5170B0 <- 0x4C91C0, 0x55AAC0; Mech `Process` 0x5B0060 <-
    0x5B01C0; Mech `Load` 0x5B19A0 <- 0x55AAC0. TubeClass Load 0x7281A0 <-
    0x410380, Save 0x7281E0 <- 0x410320. FoggedObjectClass constructors
    0x4D08B0, 0x4D0EF0 <- 0x4D2DB0, 0x4D2E40; destructor 0x4D1650 <-
    0x4D2F00.
- Convertible now: the Jumpjet constructor 0x54AC40 (no
  `JumpjetLocomotionClass` exists yet: Persist vtable 0x7ECE34,
  ILocomotion vtable 0x7ECD68, third interface vtable 0x7ECD44 at +0x18; a
  CoordStruct at +0x40, `FacingClass(Rules +0x40C)` at +0x54 followed by
  `SetDesired(0x4000)` and `SetCurrent(0x4000)`); Hover `Draw_Matrix`
  0x513F40; `BuildingClass::Mark` 0x43F180; InfantryClass slot 320
  0x51DAF0; `MixFileClass::Retrieve` 0x5B40B0 (then 0x5F9070, AnimTypeClass
  0x427B50); 0x4A1DB0 (then 0x410BE0, `SideClass::ComputeCRC` 0x6A4710);
  `AssignStartingPositionsToHouse` 0x5D6890; `RespawnStartingBuildings`
  0x50D320; `GScreenClass::UpdatePrimarySurface` 0x4F4780;
  `TechnoClass::SelectWeapon` 0x6F3330;
  `VeinholeMonsterClass::RecalculateSpread` 0x74E6B0.

## Decisions of wave 8b (2026-11-11)

Three range agents, 436 functions (lower 171, middle 120, upper 145), every
one pinned in `tests/w8l_*`, `tests/w8m_*` or `tests/w8u_*`.

- Stream model: `IStream` lives in `src/platform/com.h` (Read at +0x0C,
  Write at +0x10). A raw read or write of an object's memory is replaced by
  a `Size()`-byte image in the executable's 32-bit layout, built and taken
  apart field by field: the original vtable addresses, pointers as
  four-byte ids (the low 32 bits of the host address), zero for undeclared
  bytes. After a failed image read the object keeps its fields.
  `Platform_OleLoadFromStream` reads a 16-byte class id, creates through
  the class registry and calls `Load`; it assumes every registered class is
  a locomotor. `OleSaveToStream` is still owed.
- `LocomotionClass::Load` 0x55AAC0 is the C++ method `Load_Image`, because
  the base vtable slot holds the stub 0x4C9150. `IPiggyback` has all eight
  slots. `Pack_Image` / `Unpack_Image` and `Tilted_Draw_Matrix` (the Hover
  and Jumpjet tilt branch) are helpers, not game functions; Hover's
  unpowered branch is the inlined base `Shadow_Matrix`.
- New locomotor classes, one file pair each under `src/locomotion/`:
  `JumpjetLocomotionClass` (27 functions), `DriveLocomotionClass` and
  `ShipLocomotionClass` (35 each; the two are instruction-identical after
  renaming addresses, only the class id differs). The Ship functions at
  0x69Exxx-0x6A4xxx belong to the middle range under class ownership.
- Quirks kept: Hover `Load` constructs `LocomotionFacing` afresh, so the
  saved facing is lost; `TubeClass::Load` runs the default AbstractClass
  constructor over the loaded tube (UniqueID -1, RefCount 0, Dirty clear);
  `Lighting::NormalizeTint` (?) 0x5558E0 divides by the unrounded product
  when red leads but by the truncated scale when green or blue leads;
  `OverlayTypeClass::GetFrameColor` (?) 0x5FED00 swaps green and blue for
  overlay types 127 to 138 and 147 to 158; `MixFileClass::Retrieve`
  re-adds a node on every call for a file that exists but gave null data;
  `HouseClass::RegisterGain` counts vehicles even with DontScore; the float
  0.005f is below the double 0.005 threshold, so it is not "tilted".
- `TubeClass` `Load` / `Save` are plain methods until AbstractClass
  declares slots 5 and 6.
- `HouseClass::AdjustPowerDrain` (?) 0x5018C0 leaves out the COM
  connection-point notification (low power / power restored): the model has
  no connection points. MERGE when `IConnectionPointContainer` is modelled.
- Faults replaced by a result, each commented: `RevealArea3` without a
  tactical view does nothing; `FlashbangWarheadAt` forced with a null
  warhead sizes by damage; `CanAlly(nullptr)` skips the Civilian test;
  `FindByPlayerAt` without a scenario answers null;
  `RedrawSelectedPowerPlants` (?) without a player redraws nothing;
  `Retrieve` bounds the 260-byte name copy.
- Names by behavior: `MapClass::IsCellMapped` 0x5656D0,
  `MapClass::IsBlockClearToMove` 0x56E7C0, `ObjectClass::SetCustomSound`
  0x5F6CB0, `SameXY` 0x517310, `HoverLocomotionClass::CutPathShort`
  0x5163B0, `HouseClass::RedrawSelectedPowerPlants` 0x501A20.
- `requires`-guarded reads with MERGE notes (they take effect once the
  owner declares the field under the YRpp name; the test checks are off
  and print a note): `WarheadTypeClass::Bright` +0x150 and
  `CombatLightSize` +0x13C (`FlashbangWarheadAt`),
  `InfantryClass::Technician` +0x6D9 (`RegisterGain`),
  `RulesClass::TurnRate` +0x40C (Jumpjet constructor). `FindByPlayerAt`
  carries the body of ScenarioClass 0x68C030 inline, unmarked, MERGE.
- For tests: the spread table's 369 entries are 368 distinct cells;
  `RegisterCellAsVisible` notes a cell once per frame, so bump
  `Unsorted::CurrentFrame` between calls; a Jumpjet built with turn rate 0
  keeps `StartFacing` north; tests that load locomotors clear
  `SwizzleManagerClass::Instance`'s two lists afterwards.
- The TechnoClass destructor 0x6F4500 is real and runs in every test: it
  destroys the planning token, deletes `CaptureManager`, `SpawnManager`,
  `SlaveManager` (after `Killed(null, null)`), `TemporalImUsing` and an
  owned Airstrike, and leaves `Array` and the house list. Tests must not
  leave stack or made-up objects in those fields. The three managers' own
  destructors are not converted, so the compiler's run. Sound controllers:
  `End()` on the first three and `Stop()` on the fourth in the body, then
  the member destructors.
- `TechnoClass::NotifyInvalidHouse` is a reference to
  `PointerExpiredNotification::NotifyInvalidHouse.Array`: house
  announcements now reach every live techno.
- `SlaveManagerClass::Killed` reaches two undeclared slots through
  `requires` helpers: ObjectClass slot 91 `ReceiveDamage` (expression
  `slave->ReceiveDamage(&damage, 0, warhead, nullptr, false, false,
  nullptr)`) and TechnoClass slot 245 `SetOwningHouse` 0x7014A0; both are
  inert until declared, so freed slaves keep their house for now.
- Palette tinters (`graphics/paletteblitters.*`, 0x7DE200, 0x7DE53A,
  0x7DE87A, 0x7DEBBA): one shared body; the plain and CMOV paths give
  identical pixels, the MMX path differs (low 4 factor bits lost, negative
  factor gives 0, factor word saturates); chosen by `PaletteBlit::HasMMX` /
  `HasFastCMOV` (both false as in the executable's data; nothing sets them
  yet). Layout numbers 0..3 are 555, 556, 565, 655.
- `TacticalClass::HeightToPixelFactor` is bound to
  `InitialValues::g_b0cd48` (about 0.203); no test needed adjusting.
- `TechnoClass::BecomeUntargetable` 0x70D4A0 (YRpp: AbstractClass) is a
  TechnoClass static taking the object. `CDTimerClass::Pause` / `Resume`
  (?) 0x6CE280 / 0x6CE2C0 and the `SuperClass *` vector `Remove` 0x6CE2D0
  are SuperClass statics. `SidebarClass`, `StripClass`, `TabClass`,
  `BuildType` live in `src/sidebar/sidebarclass.*` (standalone like
  RadarClass, `TabClass::Instance`). `VeinholeMonsterClass::Array` is a
  real vector (`ArrayItems/ArrayCount` are references into it).
  `ParticleSystemClass::Array` is bound to
  `InitialValues::ParticleSystemClass_Array`. New struct `TiberiumLogic`
  (`TiberiumClass::SpreadLogic` +0xF0, `GrowthLogic` +0x10C); `HSVColor`.
- 48 vector instantiations (TiberiumClass, TEventClass, TagTypeClass,
  TemporalClass pointers; 12 each) claimed as in wave 7b. About 600 more
  (58 element types) are convertible the same way.
- Deliberate changes, commented: `SetScreenText` cuts at 63 characters;
  `FocusOn` with a speed outside 0..4 gives 0; a zero
  `LeptonsPerSightIncrease` gives no height bonus (the original divides by
  zero); `ResetSW` treats Value == Count as out of range; `SpawnBuilding`
  likewise for the type index; `DestroyAll` / `UpdateAllVeinholes` skip a
  null entry before reading it.
- Quirks kept: `SetScreenText(null)` stores -1 then the frame;
  `SetRatioAITeam*` answer true without a house; `SelectWeapon`'s cell test
  and the building casts as in the original; `Unlimbo` builds the facing
  with a zero padding word; `CreateTeam` counts `cntInstances` only in the
  campaign; `BuildType`'s constructor touches only the progress stage.
- For tests: a type's destructor asks RulesClass (install a static
  RulesClass before a static SideClass); `RedrawSidebar(0)` only sets
  `TacticalClass::Instance->Redrawing`; a default TeamClass is not in
  `TeamClass::Array`; a tag's triggers are a chain threaded through the
  triggers; AirstrikeClass's constructor needs a typed owner;
  `w8u_vectors_test` replaces global operator new/delete to watch the
  deleting destructors.
- Audio: `VocClass` is four bytes holding a pointer to the sound system's
  description (the INI reader news 4 bytes; `Array[n]->EventClass`). The
  layout YRpp gives under "VocClass" is that description, named
  `AudioEventClassTag` (?) here; `AudioEventTag::Type` and
  `AudioController::EventType` point at it. `VolumeStruct` is 0x28 bytes of
  16.16 levels on the `Game::AudioGetTime` clock; `AudioListNode` is a ring
  whose third word is the head's own address or a node's key (pointer-sized
  on the host); `AudioPoolTag` uses 16-byte prefixes on the host and a
  count of 0 gives an empty pool; events are value-initialized into pool
  blocks. Globals defined in audiocontroller.cpp: 0x87E180, 0x87E250,
  0x87E28C, 0x87E290, 0x87E2A4, 0x87E2A8, 0x816108, 0x81610C. The pool is
  made by the unconverted start 0x403ED0, which must size blocks with
  `sizeof(AudioEventTag)`.
- `VocClass::VolumeAt` (?) 0x750AC0 is from the disassembly through fpu.h.
  Quirks kept: a negative `PlayGlobal` volume is full volume; a Shroud
  sound is silent on cell 0,0; `SetRate` with a zero duration keeps the
  step (a division fault in the original).
- `AbstractClass::Internal_Load` / `Internal_Save` (?) 0x410380 / 0x410320
  move a `Size()`-byte image through virtual `Pack_Image` / `Unpack_Image`
  (the pair LocomotionClass has): the base packs +0x10..+0x20, vtable words
  are zero, pointers travel as 32-bit ids for the swizzle manager,
  `RefCount` survives a load, a failed read leaves the fields.
- 0x4101F0 is the AbstractClass destructor body (an earlier wave labelled
  it the no-init constructor); 0x4101C0 is the no-init constructor,
  0x4105A0 slot 8. `FacingClass()` is 0x4C91C0 and stamps its timer with
  the current frame.
- The FootClass destructor 0x4D3590 is real (`NotifyInvalidTeam` is merged
  into `PointerExpiredNotification::NotifyInvalidTeam.Array`): tests that
  leave a locomotor with a live reference, a Team during `Game::IsActive`,
  or `CurrentJumpjetMapCoords` set must expect Release / LiberateMember / a
  map lookup at destruction. At that point the object is only a FootClass
  (the type slot answers null), so the team's per-type count and threat
  total are not reduced: same in the executable.
- `FoggedObjectClass` has its real constructor and destructor: a fogged
  building needs a map when destroyed, and the destructor removes whichever
  index entry has its key.
- `FootClass::Unlimbo` 0x4D7170: a missing locomotor is skipped (E_POINTER
  in the original); `HouseClass::IonSensitivesShouldBeOffline` answers
  false, so the Power_Off branch is dead; `CellClass::BlockedNeighbours` is
  also counted by feet.
- `InfantryClass::PlayAnim` 0x51D6F0: the timer clock word is left alone
  (an uninitialized stack word in the original); `unknown_int_6E8` is the
  water state (2 after Unlimbo). InfantryClass overrides slot 320, which
  needs map cells.
- `CellClass::SetupLAT` quirks kept: the rough step is not guarded against
  a missing set; a flat cell holding a ramp tile gets RampBase - 1.
  Deliberate: a tile index outside the array is not loaded.
  `AdjustTiberium(true)` (?) stores a number drawn between two addresses as
  the overlay index (no caller passes true); kept with the host address cut
  to 32 bits. Cell sensor counters have 24 slots; an index of 24 or more is
  ignored (it counts in the next field in the original).
- Alpha + depth table blitters (13 classes, 65 functions, expected values
  from a small Python model): `BlitTransXlatAlphaZRead` alone has its own
  Copy_Tinted loop (ors the tint) and its Move_Tinted forwards to it.
- `AbstractTypeClass::ComputeCRC` is an override (ID, Name, UINameLabel
  join every type's CRC). `CRCEngine` has a `char const *` overload: a
  `char *` argument no longer converts to bool.
- Findings: BuildingClass slot 318 0x4556D0 uses the signed byte at
  BuildingTypeClass +0x1707 as its radius, not `SensorsSight`. About 970
  vtable-slot functions of vector instantiations (371 over lower-owned
  element types, about 600 over upper-owned ones) have pseudocode identical
  to converted template bodies after normalizing addresses: cheap to claim
  with explicit instantiations; the diff scripts were scratch only and
  should become a tool.
- Owed to the next foundation pass:
  - Fields: `WarheadTypeClass::Bright` +0x150 and `CombatLightSize` +0x13C;
    `InfantryClass::Technician` +0x6D9; `RulesClass::TurnRate` +0x40C,
    +0x1C8 (`HouseClass::Cheer` 0x50C8C0), +0x5CC and +0x5F0 (Hover
    0x513D20), `PoseDir` +0x44 (0x417FD0); `UnitClass` +0x6C8 and +0x6D0
    (Drive/Ship `Stop_Moving`); `HouseClass` +0x240 (TAction 0x6E0FE0);
    `BuildingClass::Translucency` +0x6ED and a home for `Game::hWnd`
    0xB73550 (`DisplayClass::ProcessClickCoords` 0x692300, then 0x4AE4F0);
    `TechnoTypeClass` +0x230, `WeaponTypeClass` +0x147, `TechnoClass`
    +0x118 (AircraftClass slot 54 0x414310); `MapClass` +0x74, +0x78, +0x7C
    (0x42C1C0) and a real `Cells` vector (0x565AA0); a ColorScheme class
    (items 0xB054D4, +0x30C, +0x314) and ConvertClass +0x04, +0x174
    (CellClass 0x47BDB0).
  - Slots: ObjectClass slot 91 `ReceiveDamage` declared, pure with a fake
    (the `requires` helper in `SlaveManagerClass::Killed`,
    `RespawnStartingBuildings` 0x50D320, 0x4FC790, 0x4FC820, 0x4FC8D0);
    ObjectClass slots 74/75 (0x5F4730, 0x5F4870) for the FoggedObjectClass
    building constructor 0x4D0EF0 and `BuildingClass::FreezeInFog`
    0x457AA0; TechnoClass slot 245 `SetOwningHouse` 0x7014A0 declared;
    TechnoClass slot 264 `Sensed` 0x6F4EB0 (<- 0x4870B0) for BuildingClass
    slots 317/318 (0x455820, 0x4556D0) and FootClass slots 314/315
    (0x4DE7B0, 0x4DE940; pure with recorder fakes meanwhile); AbstractClass
    slots 5 and 6 so TubeClass's `Load` / `Save` become overrides; the map
    object's slots 18 and 20 (MouseClass 0x5BDA80, 0x5BDAA0) for
    `SetSellMode` 0x4AC660 / `SetRepairMode` 0x4AC8C0; the pure locomotor
    slots in `tests/fakes.h` (Jumpjet `Process`, `Move_To`, `Stop_Moving`,
    `Save`, `Piggyback_CLSID`; Drive and Ship `Save`, `Draw_Matrix`,
    `Process`, `Stop_Moving`, `Force_Track`, `Mark_All_Occupation_Bits`,
    `Is_Moving_Here`, `Will_Jump_Tracks`, `Piggyback_CLSID`).
  - Merges: the `TechnoClass::ArrayItems/ArrayCount` stand-in into
    `FootClass::Array` 0x8B3DC0 (read by `tactionclass.cpp` and two
    tests); a stacked marker for 0x40DD20 on `AbstractClass::AsTechno`;
    `HouseClass::FindByPlayerAt`'s inline copy of 0x68C030 replaced by
    `ScenarioClass::GetHouseIndex` (?); the `requires`-guarded reads once
    their fields exist; the COM holder helpers 0x4B4D50, 0x4B4D60,
    0x45AEA0 and `OleSaveToStream` (piggyback `Save`, `Piggyback_CLSID`).
  - `SlaveNodes` / `SpawnedNodes` as real vectors, then the manager
    constructors 0x6B6C90 (<- 0x6B8880) and 0x6AF1A0 (<- 0x6B1AB0), their
    destructors 0x6AF4A0 / 0x6B7010, `TechnoClass::Init` 0x6F3F40 (slot 9;
    also 0x638A80), then the UnitClass constructor 0x7353C0 (0x70DC70) and
    AircraftClass 0x413F80 / 0x413D20.
- Convertible now: UnitClass slot 54 0x737BA0; isotile 0x547370; 0x5824A0;
  `MapClass::NearByLocation` 0x56DC20; `BuildingClass::Mark` 0x43F180;
  0x452BB0 then `CreateEndPost` 0x4533A0; the BuildingLightClass
  constructor 0x435820; 0x48EBF0, then `ConvertClass::ConvertClass`
  0x48E740, `LightConvertClass::UpdateColors` 0x556090, the
  LightConvertClass constructor 0x555DA0, `InitLightConvert` 0x544E70,
  `CellClass::ProcessColourComponents` 0x484180, 0x484050, 0x483E30 and the
  LightSourceClass chain 0x554D50, 0x554AF0, 0x554A60, 0x555150; the CPU
  tests 0x7C5F3D, 0x7C5FFF, then 0x4E6150 and 0x5B1E40; 0x5F9070 then
  AnimTypeClass 0x427B50 and `GetImage` 0x428C30; `VoxClass::PlayAtPos`
  0x750E20 and the `PlayIndex` callees 0x407F40, 0x752370, 0x752590,
  0x752680; the ThemeClass callees 0x407000, 0x408070, 0x4080C0, 0x4080D0;
  `GScreenClass::UpdatePrimarySurface` 0x4F4780;
  `AssignStartingPositionsToHouse` 0x5D6890; the ParticleSystemClass
  constructor 0x62DC50; the VeinholeMonsterClass constructor 0x74C5B0 and
  `RecalculateSpread` 0x74E6B0; 25 TActionClass handlers.
- Still blocked, by the new ledger:
  - The cycle AnimClass constructor 0x421EA0 <-> `AnimClass::Start`
    0x424CE0 <-> `CellClass::RecalcAttributes` 0x47D2B0 (`PlayAt` is in).
    `Start` still needs `AnimClass::Middle` 0x424F00 (<- 0x62E430,
    0x6B59A0, 0x6B5C90), `CellClass::ReduceTiberium` 0x480A80 (<- 0x722AF0,
    0x7235A0), `MapClass::DamageArea` 0x489280 (4,710 bytes; <- 0x480CB0,
    0x57BAA0, 0x57CCF0, 0x587180, 0x62E380, 0x7493B0), `ResetZones`
    0x56D460 (<- 0x56C510 <- 0x56CB90) and `RecalculateSubZones` 0x584550
    (<- 0x581F90, 0x582D70 <- 0x429780, 0x589E20, 0x58AF80; also 0x40B270,
    0x589100, 0x58A500 and the vector instantiations 0x588C90, 0x58ABD0,
    0x58AC70). Several of these call the constructor back, so the group
    lands in one pass.
  - `TActionClass::Execute` 0x6DD8B0 -> `FireActions` 0x7265C0 ->
    `TagClass::RaiseEvent` 0x6E53A0 -> `ObjectClass::ReceiveDamage`
    0x5F5390 and `TechnoClass::Select` 0x6FBFA0.
  - BuildingClass slot 54 0x440580 and slot 311 0x445F80 (a dozen callees
    each); `SetOwningHouse` 0x7014A0 <- 0x4FF550, 0x5025F0, 0x638840,
    0x746DB0.
  - `VoxClass::PlayIndex` 0x752480 (<- 0x752760) -> `Play` 0x752700 ->
    0x6CC080 -> `SuperClass::Grant` 0x6CB560; `ThemeClass::Queue` 0x720B20.
  - Locomotor processes: Hover 0x514310 / 0x514D90 (0x514F70, 0x5164D0),
    Mech 0x5B0060 (0x5B01C0), Jumpjet 0x54AEC0 / 0x54B1C0 / 0x54B4D0
    (0x54B980..0x54D6D0), the remaining Drive/Ship slots (0x4B0AD0,
    0x4B4780, track tables); Walk, Fly, Teleport, Tunnel, DropPod and
    Rocket are not started.
  - `MessageListClass::AddMessage` 0x5D3BA0 <- 0x433ED0, 0x433F50,
    0x4A60D0; RadarEventClass 0x65FB80 <- 0x6550C0; `PlacePowerupCrate`
    0x56BEC0 <- 0x4A17C0; the ParticleSystemClass destructor 0x630230 <-
    0x62E070; HouseClass `ForceEnd` (needs `Win`), 0x50C210,
    `AllyAIHouses`, `MakeAlly`; slots 239/240 `GetFireError` (0x6FC090 <-
    0x6FC0B0); 0x70BE50, 0x70D180, 0x70D150 (unknown globals).

## Decisions of wave 9a (2026-11-11)

Two agents at once: a vector-claim agent (1,248 functions, pinned in
`tests/w9v_vectors_1..9_test.cpp`) and the foundation pass (52, pinned in
`tests/w9a_*`). Four wave 8b markers the ledger had skipped were reworded.

- `tools/vectors.py` reads the 410 vector vtables of `ledger/vtables.tsv`
  and compares the normalized pseudocode of every slot function still at
  `pseudocode` with the functions already claimed for the same slot of
  another instantiation; it writes `ledger/vectors.tsv`. At wave 9a: 2,230
  slot functions, 1,975 matched a reference (1,248 claimed, 723 over 75
  element types not declared in the tree), 255 differ. Same-size matches
  were also compared byte for byte in the executable: identical except for
  call displacements and the vtable immediate.
- Beyond plain address normalization: element-size normalization
  (`unsigned short` SetCapacity, GetItemIndex of 1- to 260-byte elements);
  a destructor must store the vtable of `VectorClass<T>` for its own T,
  otherwise it is `differs`.
- Marker conventions: destructors of DynamicVectorClass and TypeList
  vtables are markers stacked above
  `template VectorClass<T>::~VectorClass();`
  (10 `TypeList<T>::~TypeList() (deleting)` markers although the tree has
  no TypeList class); a derived vtable's own copy of a base member is a
  second marker above the same instantiation. A marker's name must not
  contain an apostrophe: `ledger.py` skips the whole marker (four wave 8b
  markers were lost that way: 0x6E6510, 0x71B270, 0x71FBD0, 0x723760).
- Built-in element types (`int`, `unsigned int`, `unsigned long`,
  `unsigned short`, `unsigned char`, `bool`, `double`, `char *`,
  `char const *`, `unsigned char *`, `unsigned short *`,
  `unsigned short const *`, `DynamicVectorClass<char *> *`) are
  instantiated in `src/runtime/vectorclass.cpp`.
- Spellings: the tool learns the tree's spelling of an RTTI element type
  from existing markers; RTTI `Outer::Inner` is the tree's `Inner` when
  defined in Outer's header (`SlaveControl`, `SpawnControl`).
- Waiting for headers, 723 matched functions: 51 pointer types (609
  functions: ConvertClass, LightConvertClass, ColorScheme, VoxClass,
  SmudgeClass, SmudgeTypeClass, VoxelAnimClass, VoxelAnimTypeClass,
  WaveClass, RadBeam, RadarEventClass, ParticleTypeClass, EMPulseClass,
  IsometricTileClass, DamageGroup, NeuronClass, CommandClass and the
  UI/network ones) and 24 value types (114; `PassabilityType` and `DiskID`
  12 each). Five value types exist under another name (Cell = CellStruct,
  TPoint3D<int> = CoordStruct, RGBClass = ColorStruct, TRect<int> =
  RectangleStruct, HSVClass = HSVColor; 27 functions): one hand-written
  marker per type teaches the tool the spelling.
- The 255 `differs` are element types that are not 4-byte scalars: struct
  copies and compares, `new[]` count cookies, vector-deleting destructors,
  the shift-less GetItemIndex of `bool` and `unsigned char`. They need hand
  conversion or specializations.
- For tests: include `tests/w9v_vectors.h` in one file per executable (it
  replaces global operator new/delete); structs and `bool` use the
  `Storage` checks (slots 0, 3, 5). A later wave writes its vector tests
  under a new prefix: the generator rewrites `tests/w9v_*`. The generator
  and its verifier are kept in `re/briefs/w9v-tools/` (not tracked).
- Foundation pass, 52 functions (below the 70 to 110 aim; the lighting
  chain and the map zone code were not started).
- Declared: every field of the wave 8b "Owed" list under its YRpp name
  (`RulesClass::CheerSound` +0x1C8, `HoverHeight` +0x5CC, `HoverBob`
  +0x5D0, `HoverDampen` +0x5F0, `CloakingStages` +0x628,
  `RevealTriggerRadius` +0x62C, `CloakSound` +0x6A0; `HouseClass::Visionary`
  +0x240; `BuildingTypeClass::CloakRadiusInCells` +0x1707 and more). The
  brief's "TechnoTypeClass +0x230" is `ObjectTypeClass::Selectable` and
  "TechnoClass +0x118" is `Passengers.FirstPassenger`. `MapClass` has a
  real `Cells` vector at +0x138 (`CellItems` / `CellCapacity` are
  references into it, so MapClass cannot be copy-assigned). DisplayClass
  cursor fields +0x555C..+0x5568 (YRpp's layout is 4 bytes lower than the
  code); the 86-row cursor table 0x82D028 is copied from the executable's
  data. `Game::hWnd` 0xB73550 lives in `game/globals.h`.
- Slots: ObjectClass 74/75 converted (75 pure on BuildingClass 0x455C20
  and TerrainClass 0x71D160); slot 91 `ReceiveDamage` pure with a recording
  fake, repeated pure on the eight overriding classes; TechnoClass 168,
  264, 279, 280 converted (168 pure on BuildingClass 0x457770); slot 245
  `SetOwningHouse` pure with a recording fake (also Foot, Building, Unit);
  AbstractClass 5/6 `Load` / `Save` are virtuals answering 0 (the stub
  0x4C9150): a class whose own body is unconverted inherits that rather
  than going pure; slot 9 `Init` converted for TechnoClass and
  AircraftClass, pure on Unit 0x746810, Infantry 0x517CC0, Building
  0x442C40; WWMouseClass slot 1 `SetCursor` pure (0x7B8A00). The map
  object's slots 18/19/20 are `DisplayClass::SetCursor` / `UpdateCursor` /
  `RestoreCursor` (?) in `display/mousecursor.cpp`.
- Slot 91 placeholders: OverlayClass and VeinholeMonsterClass must stay
  concrete, so each carries an override that changes nothing and answers
  `Unaffected`, marked MERGE, until 0x5F5390 is converted. This is invented
  behavior, flagged as such.
- Merges done: the `requires` guards for Bright / CombatLightSize,
  Technician, TurnRate and the two `Killed` helpers are gone;
  `TechnoClass::ArrayItems/ArrayCount` is removed (`FootClass::Array`);
  `FindByPlayerAt` calls `ScenarioClass::GetHouseIndex`; 0x40DD20 is a
  stacked marker on `AbstractClass::AsTechno`; `Platform_OleSaveToStream`
  exists. The piggyback `Save` / `Piggyback_CLSID` pairs of Drive, Ship and
  Jumpjet share `LocomotionClass::Save_With_Piggybackee` and
  `Piggyback_CLSID_Of` (helpers, no markers); the remaining copies (DropPod
  0x4B62C0 / 0x4B64E0, 0x719D40 / 0x719F80, 0x75C700 / 0x75C920) can use
  them.
- `SlaveNodes` / `SpawnedNodes` are real vectors and the manager
  destructors free the nodes. `UnitClass(type, owner)` and
  `AircraftClass(type, owner)` are real; the default constructors remain.
- `Uncloak` / `Cloak`: the argument YRpp calls `bPlaySound` plays the sound
  when false; it is named `silent`. 0x513D20 `UpdateHeight` (?) calls the
  base `LocomotionClass::Is_Powered` directly, not Hover's own slot.
- Quirks kept: `SensorArrayDeactivate` walks `CloakRadiusInCells` (signed
  byte), not `SensorsSight`, and does not ask whether the cell is sensed;
  SpawnManagerClass's constructor neither lists nor frees a node whose
  spawn could not be made, SlaveManagerClass keeps such a node with a null
  slave; both manager destructors clear the vector and then give it its
  old capacity back; the DestroyAll sweeps stay on an index until the same
  object comes up twice.
- Faults replaced by a result, each commented: no tactical view in slots
  74/75 and the fog constructor; a failed node or temporal allocation; a
  missing or unregistered locomotor class in the Unit / Aircraft
  constructors (a COM error in the original); a hover period of 0 frames; a
  null mouse or mouse shape in `UpdateCursor`; no building made in
  `RespawnStartingBuildings`.
- Not pinned by a test: the "ground ahead is higher" branch of 0x513D20 and
  the temporal `JustLetGo` step of the DestroyAll sweeps.
- For tests: a test that points a manager's `.Items` at its own array
  declares `LentNodes lent(manager.SlaveNodes);` after the manager; the
  real Unit / Aircraft constructors call `HouseClass::AddTracking` (a typed
  unit needs `ArrayIndex` set), make the locomotor through
  `Platform_RegisterComClass` and enter `TargetIndex` (nothing removes that
  entry yet: tests call `TargetIndex.Remove_Index(id)`); `TechnoClass::Init`
  allocates managers, token, temporal and airstrike, which the destructor
  frees, but a parasite it makes must be deleted by the test;
  `TechnoClass::Unlimbo` draws from the scenario generator; a test-local
  subclass of an ObjectClass descendant outside `Concrete<>` fills slot 91,
  a local WWMouseClass double fills `SetCursor`.
- Owed to the next foundation pass:
  - A `ConvertClass` and a `LightConvertClass` class (0x48EBF0 is regular:
    about 114 blitter allocations by bytes per pixel, each vtable 0x7E5xxx
    to be mapped to its blitter class), then 0x48E740, 0x556090, 0x555DA0,
    0x544E70, 0x484050, 0x483E30 and LightSourceClass 0x554D50, 0x554AF0,
    0x554A60, 0x555150. A ColorScheme class (items 0xB054D4, +0x30C,
    +0x314) for CellClass 0x47BDB0 (decide the level 13/14 colour).
  - An injectable CPUID / EFLAGS / RDTSC shim for the CPU tests 0x7C5F3D,
    0x7C5FFF, 0x7C6064 (they set 0x84E860..0x84E864, where
    `PaletteBlit::HasMMX` / `HasFastCMOV` live), then 0x4E6150 and
    0x5B1E40.
  - The path-finder class of 0x42C1C0 (three tables per level at +0x40,
    +0x4C, +0x58, sized by MapClass +0x74..+0x7C) and
    `SubzoneConnectionStruct` (dword + byte): 0x588C90 is its
    `DynamicVectorClass::Clear`, 0x58AC70 its `VectorClass(int, T *)`
    (constructs elements: a specialization like DrawRecord's), 0x58ABD0 its
    `DynamicVectorClass::operator=` (the template's is `= default`, which
    cannot carry a marker).
  - Headers for the 75 element types `ledger/vectors.tsv` lists as not
    declared (723 matched functions); hand conversion or specializations
    for the 255 that differ.
- Convertible now: `DisplayClass::ProcessClickCoords` 0x692300 then
  0x4AE4F0; 0x465570 then BuildingClass slot 75 0x455C20; the `Init`
  bodies 0x746810, 0x517CC0, 0x442C40; TerrainClass 0x71D160; BuildingClass
  0x457770; `CellClass::ProcessColourComponents` 0x484180; isotile
  0x547370; the zone code leaves 0x56CB90, 0x429780, 0x589E20, 0x58AF80,
  0x40B270, 0x589100, 0x58A500, 0x5824A0; the ParticleSystemClass
  constructor 0x62DC50 (then the VoxelAnimClass constructor 0x7493B0); the
  DropPod and other piggyback pairs.
- Still blocked, by the new ledger: the cycle group of wave 8b, unchanged
  (now also seen: `TiberiumClass` 0x722AF0 <- 0x483690, 0x7228B0;
  `RegisterForGrowth` 0x7235A0 <- 0x7233A0; `SpawnParticle` 0x62E380 /
  0x62E430 <- 0x62B5E0; 0x6B59A0 / 0x6B5C90 <- 0x67C3A0, 0x6B4A50,
  0x6B5F80; 0x57BAA0 <- 0x57BCF0, 0x57C2B0; 0x57CCF0 <- 0x57CF60,
  0x57D530; 0x587180 <- 0x487720, 0x571490, 0x576BA0;
  `CellClass::DamageWall` 0x480CB0 is itself part of the cycle);
  `TActionClass::Execute`; `SetOwningHouse` 0x7014A0 <- 0x4FF550,
  0x5025F0, 0x638840, 0x746DB0; BuildingClass slots 54 and 311;
  `WWMouseClass::Draw` 0x7B8A00 <- 0x7B8C60, 0x7B8E80, 0x7B93F0.

## Decisions of wave 9b (2026-11-11)

Three range agents, 386 functions (lower 112, middle 146, upper 128), every
one pinned in `tests/w9l_*`, `tests/w9m_*` or `tests/w9u_*`. The whole map
zone code is in; the lighting chain and the BuildingClass placement pieces
were not reached.

- `VoxClass` is 0x54 bytes with YRpp's layout; +0x50 is its state (0
  playing, 1 waiting, 2 idle). The announcer's stream is the pointer at
  0xB1D4CC (`VoxClass::Stream`); YRpp's `AudioStream::Instance` 0xB1D4D8 is
  a second stream. `VoxClass::Array` 0xB1D4A0 is defined by value until the
  generator emits its initializer 0x752210.
- Vox queues: queued interrupts 0xB1D3C8, critical 0xB1D3F0, four by
  priority at 0xB1D450, one reserved request 0xB1D4B8. Quirk kept: a
  replaced reserved request keeps its Waiting state and its node is not
  freed. Changed: a Queue request with a priority outside 0..3 is dropped;
  a name of 0x28 characters or more is cut.
- 0x750E20 (YRpp lists it under both VoxClass and VocClass) is the sound
  effects' `VocClass::PlayAtPos`: it tracks a 0x34-byte pool block per
  positional sound.
- `Crate` (`src/crate/`, YRpp MapClass.h's class, 0x10 bytes):
  `RemoveOverlay` makes only Y of its redraw rectangle view-relative
  (kept); `Place` stores the high half of the double `CrateRegen * 1800` in
  the timer's clock word (kept); the crate time is drawn between CrateRegen
  x 450 and x 1800 frames with the scale 1 / 0x7FFFFFFE.
- `CellClass::CanTiberiumSpread` (?) compares the ore amount with half the
  ore's index in `TiberiumClass::Array` (kept). `KillFeetMovingHere` (?)
  passes over a foot without a locomotor (E_POINTER in the original).
- `AStarClass` (`src/astar/`, `Instance` 0x87E8B8): `FollowFaces` (?) with
  a face outside 0..8 moves nowhere and a tube index outside the array is
  "no tube" (both read out of bounds in the original);
  `AllocateLevelTables` (?) leaves a null table for a negative count or a
  failed allocation.
- `BuildingClass::Init`: a type without a build-up shape clears +0x6DC
  (YRpp: AI_Sellable); one with a shape drops it again and sets HasBuildUp.
  SecretLab types join the vector at 0x8B41E0, bound to
  `InitialValues::g_8b41e0`.
- InfantryClass slots 325 to 328, 338, 339 are plain methods with MERGE
  notes until FootClass declares those slots.
- The mixer's critical section 0x87E7F8 is not modelled (single thread).
- For tests: CellClass's typed lookups (GetInfantry, GetTerrain, ..) answer
  null unless `Game::IsActive`; VoxClass queue heads and
  `VocClass::TrackedList` need `InitHead()`; AudioDriverTag's new entries
  are declared after the three old ones so positional initializers keep
  working; `VocClass::DeleteAll` deletes the sounds, so tests allocate them
  with `new`.
- Zone tables: MapClass +0x14 and +0x80[3] are `HashTable`s of 256 buckets
  (`src/runtime/hashtable.h`), hashed in line by the low four bits of each
  number (`ZoneConnectionBucket`). A zone pair's key and value are both
  (lower << 16 | higher). The zone code is in `src/map/mapzones.cpp`; the
  class stays in `mapclass.h`. `MovementAdjustArray` 0x82A594 is copied
  from the executable's data.
- Quirks kept in `MapClass::FloodZone` (?) 0x56CB90: the walk left allows 1
  level of difference, the walk right allows 3 and starts from the leftmost
  cell's level; the walk right takes cells that already have a zone; the
  rows above and below are compared with the cell diagonally right in the
  run; impassable (kind 6) is linked across any height.
- `Update_Pathfinding_1` answers the largest zone's number (YRpp declares
  void). `RecalculateSubZones`: the full-rebuild test is on the 32-bit byte
  offset (36 x number) wrapping to zero, so it is dead in practice; kept as
  written.
- Memory-unsafe originals answered by a result, each commented: zone and
  subzone entries outside the array read as "no kind, no zone" and are
  never written; `ResetZones` / `RecalculateZones` without
  `MovementZones[0]` renumber; `LinkSubzonesAcross` (?) with no tube at the
  first end does nothing; a subzone number outside the tracking vector is
  skipped in the final pass of `RecalculateSubZones`;
  `AssignStartingPositionsToHouse` with every cell taken leaves the result
  alone.
- `ZoneConnectionClass` corrected against the executable: its constructor
  stores -1 at +0x0C (YRpp: `CellClass * Cell`); equality compares only the
  two cells (YRpp compares all four fields); a default-built connection is
  therefore passed over by `FindZoneConnection`, so tests set `Cell`.
  Element equality from the executable: `SubzoneConnectionStruct` by the
  dword alone, `SubzoneTrackingStruct` by word +0x18 and dword +0x1C,
  `HashObject` by key alone.
- Vectors of element types with a constructor: SetCapacity builds every new
  element, a caller's buffer included; `runtime/vectorbuilt.h` holds the
  shared body and each element type's specialization carries the marker.
  `VectorClass<SubzoneTrackingStruct>` uses `new[]` / `delete[]` (the
  executable's array-new with a count in front) and must start empty; with
  a caller's buffer the executable writes the count into its first four
  bytes, here the elements are built in the buffer itself.
  `HashObject<unsigned, SubzoneConnectionStruct>` SetCapacity zeroes the
  key too (the executable leaves it raw).
- A defaulted template member must not be explicitly specialized: GCC
  emitted the defaulted body in other translation units (duplicate symbol).
  So `DynamicVectorClass<SubzoneConnectionStruct>`'s (int, T *) constructor
  0x589100 and `operator=` 0x58ABD0 are the static functions
  `SubzoneTrackingStruct::ConstructConnections` / `AssignConnections`; a
  proper constructor needs `runtime/vectorclass.h` (lower's).
- New locomotor classes: `DropPodLocomotionClass` (26),
  `TeleportLocomotionClass` (27), `WalkLocomotionClass` (32). Teleport
  `Load` builds its timer afresh, so the saved countdown is lost (as
  Hover's facing); Teleport `Do_Turn` is `SetDesired`, Walk's is
  `SetCurrent`; DropPod is always moving, so its `Is_Ok_To_End` is never
  true; Walk's field YRpp calls `Destination` is `MovingDestination`.
  Slots left on the base body rather than pure: DropPod 16 0x4B5B70, 17
  0x4B6040; Teleport 16 0x7192F0, 17 0x718100 and its own first-vtable slot
  10 0x719BF0 (not declared); Walk 16 0x75AC80, 17 0x75ACB0, 30 0x75AE30,
  40 0x75CA80.
- `AssignStartingPositionsToHouse`: an observer placed first gets a random
  cell that the next house takes over (the `HouseIndices` entry is
  overwritten); an observer coming later is shown the first given cell and
  not recorded.
- For tests: `Update_Pathfinding_1` frees `MovementZones[]` with
  `delete[]`, so tests must not point them at stack arrays before calling
  it; subzone tests need a cell array (`IsWithinUsableArea` with the level
  check reads the global map's cells) and a `VisibleRect` covering the test
  cells.
- Upper range (128 functions). New classes: `SmudgeClass`,
  `SmudgeTypeClass` (`src/smudge/`), `ParticleTypeClass`, `VoxelAnimClass`,
  `VoxelAnimTypeClass` (`src/voxelanim/`), `WaveClass` (`src/wave/`),
  `RadarEventClass`; ParticleClass, ParticleSystemClass and
  ParticleSystemTypeClass have their constructors and destructors.
- `Platform::Processor` (`platform/cpu.*`) is the injectable shim for the
  CPU tests 0x7C5F3D, 0x7C5FFF, 0x7C6064 (flippable EFLAGS bits, CPUID,
  time stamp; the default is the host's processor). The `CPU` namespace
  holds `Family` 0x84E863, `Model` 0x84E864, `HasCMOV` 0x84E861, `Vendor`
  0x84E865. `PaletteBlit::HasMMX` stays false until something calls
  `Game::IdentifyProcessor` (?) 0x4E6150.
- `GameNew<T>` (`runtime/gamenew.h`) stands for "operator new plus
  constructor" of a game class. For a class that is still abstract it
  answers null, the out-of-memory answer every caller already handles: both
  `SpawnParticle` bodies make nothing until ParticleClass's `DrawIt` and
  slot 122 are converted (the test prints a note).
- SmudgeClass is concrete and carries the same do-nothing slot 91
  placeholder as OverlayClass (invented behavior, marked MERGE).
- Debts: `ParticleSystemClass::SpawnFrames` +0xE8 is a float in the
  executable but still declared `int` (the constructor stores the float's
  bits), and `ParticleClass::Type` is still `ObjectTypeClass *`; both need
  a small fix in `tests/w8a_particle_test.cpp`. Arrays defined by value
  until the generator emits them: SmudgeClass 0xA8B1E0, SmudgeTypeClass
  0xA8EC18, ParticleTypeClass 0xA83D98, VoxelAnimClass 0x887388,
  VoxelAnimTypeClass 0xA8EB28, WaveClass 0xA8EC38, RadarEventClass
  0xB04DA8. `ParticleClass::Array` is bound to the generated vector the
  name list calls `VeinholeMonsterClass_IsCurrentPosAffected`. The theater
  extension and letter tables are repeated locally in `objecttypeclass.cpp`
  and `smudgetypeclass.cpp` until `Theater::Array` carries them.
- Corrections to YRpp readings: `ParticleTypeClass::ColorList` holds
  three-byte colours, not pointers; ParticleClass +0xD0 / +0xD4 are a dword
  0 and the float -1, not a double; 0x880C84 is the radar picture's
  rectangle inside the Map object (+0x149C).
- Quirks kept: smudge `CanPlaceHere` (?) tests map legality for the origin
  cell only, the constructor leaves `PlacingOwnerIndex` set when placing
  fails, the type's destructor frees `Image` whatever `ImageAllocated`
  says, `LoadFromIniList` overwrites `Image` without freeing it, and both
  random creators always answer false; ParticleSystemClass registers twice
  with the object listeners and its destructor's sweep deletes only every
  second particle (the deleted one's announcement shifts the list first);
  VoxelAnimTypeClass's constructor adds an extra type-listener entry and
  its `MaxAngularVelocity` default is 0x3FC656ED1CE64946, not exactly 10
  degrees; `WaveClass::Save` ignores the answer of the object's own part
  and `Unlimbo` leaves the wave out of limbo when the mark fails;
  `RadarEventClass::Create` answers false when suppressed, with 16-bit cell
  differences; `RadarClass::GetCellRect` (?) moves a column one left of the
  picture's edge onto it; the house-naming TActionClass handlers ignore
  their `house` argument and use `Value`; `LoadTheaterImage` (?) 0x5F9070
  asks `WhatAmI` anew for every comparison.
- Faults replaced by a result, each commented: a `MaxEC` of 0 in the
  ParticleClass constructor gives remainder 0; a theater index outside the
  six reads no table entry; `WaveClass::Save` without a stream answers
  E_POINTER; TerrainClass slot 75 without a tactical view uses corner
  (0, 0); a null type or house is left out of
  `VoxelAnimClass::ComputeCRC`; the mission-timer handlers leave the
  timer's clock word alone.
- For tests (upper): concrete doubles need local subclasses: ParticleClass
  (`DrawIt`, slot 122, slot 91), ParticleSystemClass, VoxelAnimClass and
  WaveClass (`Update`, `DrawIt`, slot 91), ParticleSystemTypeClass
  (`LoadFromINI`); a placed smudge object ends in `DestroyedObjects`:
  delete it and restore the count; count redrawn cells through the radar's
  cell queue, not `Drawing::DirtyAreas`, which merges;
  `CellClass::GetBuilding` finds nothing unless `Game::IsActive`.
- The cycle is larger than waves 8a to 9a assumed. By the new ledger:
  `AnimClass::Start` 0x424CE0 needs `MapClass::DamageArea` 0x489280, which
  needs the bridge damage helpers 0x57BAA0 / 0x57CCF0 / 0x587180, which
  reach 0x575EE0 and so `TagClass::RaiseEvent` 0x6E53A0 ->
  `TriggerClass::FireActions` -> `TActionClass::Execute` 0x6DD8B0, whose
  handlers make anims again. The AnimClass constructor, `RecalcAttributes`,
  `DamageArea`, `ReceiveDamage`, `RaiseEvent` and `Execute` are one
  strongly connected group that no order of whole conversions can enter.
  Wave 10a therefore adds seams for unconverted callees (see "Decisions of
  wave 10a").
- Owed to the next foundation pass:
  - Fields: `RulesClass::WoodCrateImg` +0xF8, `CrateImg` +0xFC,
    `WaterCrateImg` +0x100, `CrateRegen` +0x1678 (the four Crate functions
    go through `requires` helpers); `CellClass::SmudgeTypeIndex` +0x48 and
    `SmudgeData` +0x11F (smudge `CanPlaceHere` / `PlaceAt`, also the smudge
    INI code 0x6B4C80 / 0x6B4DD0); the guard in `CanTiberiumSpread` can go
    (`TiberiumClass::SpreadPercentage` exists).
  - Slots: TechnoClass 261 `CreateGap` 0x6FB170 and 262 `DestroyGap`
    0x6FB470 (<- 0x657CE0; `DisplayClass::UpdateAllSight` /
    `RemoveAllSight` skip the gap calls); ObjectClass slot 65 0x5F4B10 (the
    VoxelAnimClass override 0x749B20); ObjectClass's load part 0x5F3B50 /
    0x5F5E80 for the `Load` slots of SmudgeClass, VoxelAnimClass,
    WaveClass; FootClass slots for InfantryClass 325-328, 338, 339 (plain
    methods with MERGE notes now); a `Pack_Image` for TActionClass (`Load`
    / `Save` 0x6E3DB0 / 0x6E3E30); the stale comments in `tests/fakes.h`
    for `UnitClass::Init` and TerrainClass slot 75.
  - A proper (int, T *) constructor and `operator=` for
    `DynamicVectorClass<SubzoneConnectionStruct>` in `runtime/vectorclass.h`
    (0x589100, 0x58ABD0 are static helpers now); the lower-address
    `VectorClass<SubzoneConnectionStruct>` members 0x40B120, 0x40B140,
    0x40B180, 0x40B2A0, 0x40B2E0, 0x40B300; the vector deleting destructors
    0x58A630, 0x58A840.
  - `ConvertClass` / `LightConvertClass` / ColorScheme classes and the
    lighting chain (unchanged from wave 9a; 0x5B1E40 and
    `CellClass::ProcessColourComponents` 0x484180 are convertible).
  - The audio stream layer under `AudioStream::PlayWAV` 0x407B60 (0x402720,
    0x402790, 0x408540, 0x408610, 0x408970, 0x408A70, 0x408B10, 0x408C30,
    0x408D50, 0x408D80, 0x408E70, 0x408F80, 0x409310), then 0x752760,
    `VoxClass::PlayIndex` 0x752480 and `Play` 0x752700, which unblock
    `SuperClass::Grant`, `HouseClass::Win` / `Lose` / `MakeAlly` and
    `HouseClass::RegisterLoss` 0x5025F0 (also 0x49FA70, 0x6C97E0,
    `TechnoClass::Deactivate` 0x70FC90, `SidebarClass::OnTechnoDestroyed`
    0x6A5F20 <- 0x50B370), then `RemoveTracking` 0x4FF550 and
    `TechnoClass::SetOwningHouse` 0x7014A0.
- Convertible now: isotile 0x547370; CellClass 0x483620 then 0x7233A0 and
  `TiberiumClass::RegisterForGrowth` 0x7235A0; the VoxelAnimClass
  constructor 0x7493B0; 0x487A10; `DisplayClass::ProcessClickCoords`
  0x692300 then 0x4AE4F0; 0x465570 then BuildingClass slot 75 0x455C20;
  `BuildingClass::Mark` 0x43F180; 0x452BB0 then `CreateEndPost` 0x4533A0;
  the BuildingLightClass constructor 0x435820; AnimTypeClass 0x427B50 and
  `GetImage` 0x428C30; `GScreenClass::UpdatePrimarySurface` 0x4F4780;
  `MapClass::NearByLocation` 0x56DC20 then `PlacePowerupCrate` 0x56BEC0;
  `MessageListClass::AddMessage` 0x5D3BA0; `TechnoClass::GetFireError`
  0x6FC0B0 (3,208 bytes; slots 239/240); CellClass 0x47BDB0; 0x4AEAD0 then
  0x6938C0; the VeinholeMonsterClass constructor 0x74C5B0 and
  `RecalculateSpread` 0x74E6B0; Walk `Move_To` 0x75ACB0 and
  `Is_Moving_Here` 0x75CA80.
- Still blocked without seams: everything in the group above (also
  `CellClass::BlowUpBridge` 0x47DD70 <- AnimClass constructor, then
  0x47E040, 0x47E470 and the bridge helpers 0x571490, 0x576BA0;
  `Update_Pathfinding_2` 0x586990, 0x5868A0, 0x56EB80,
  `HouseClass::SellWall` 0x4FCE80 <- `RecalcAttributes`); BuildingClass
  slots 54 and 311; 0x684240, 0x684060, 0x684290 (<-
  `InputManagerClass::DoSomething` 0x54F720 <- the message pump 0x5D4D50;
  0x406F00 <- 0x403770, 0x404FD0); `ParticleSystemClass::Update` 0x62FD60
  (five callees); the locomotor `Process` / `Move_To` bodies.

## Decisions of wave 10a (2026-11-11)

Pending seams, then three agents at once: the foundation pass (25
functions, `tests/w10a_*`), the palette-conversion classes (62,
`tests/w10x_*`) and the audio stream layer (79, `tests/w10y_*`). An earlier
step of the same day claimed 122 vector functions of the wave 9b classes
(`tests/w10v_*`).

- Pending seams. The AnimClass constructor, `CellClass::RecalcAttributes`,
  `MapClass::DamageArea`, `ObjectClass::ReceiveDamage`,
  `TagClass::RaiseEvent` and `TActionClass::Execute` call each other in
  one strongly connected group, so no order of whole conversions can enter
  it. A function that converted code must call before it can be converted
  itself is declared in its class header with the signature read from its
  pseudocode; its definition is the single call
  `Pending::Call<R>(0xADDRESS, args...)` under a marker that says
  `pending` where a conversion says `gamemd`. The call aborts with
  `unconverted function 0x...... called` unless a test installed a handler
  of the exact signature (`Pending::Handler guard(address, callable);`,
  `src/runtime/pending.h`); a wrong signature aborts too. Nothing is
  invented. `tools/ledger.py` keeps such a function at `pseudocode` with
  `seam` = `pending`; `tools/frontier.py` lets its callers onto the
  frontier and lists the seam itself as convertible once its own callees
  are settled. A seam is added only for a callee that cannot enter the
  frontier without one (it is in a call cycle or blocked behind one), and
  every seam is reported. A doc comment must not contain a literal pending
  marker line: the ledger would read it as one.
- Seams at the end of the wave: `MapClass::DamageArea` 0x489280 (called by
  `AnimClass::Start`; handler
  `DamageAreaResult(CoordStruct const *, int, TechnoClass *,
  WarheadTypeClass *, bool, HouseClass *)`), `TActionClass::Execute`
  0x6DD8B0 (called by `TriggerClass::FireActions`; handler
  `bool(TActionClass *, HouseClass *, ObjectClass *, TriggerClass *,
  CellStruct const *)`), `RadarClass::sub_657CE0` 0x657CE0 (called by
  `TechnoClass::CreateGap` / `DestroyGap`; handler `void(RadarClass *)`;
  its callees 0x655C50, 0x656150 are unconverted).
- The three invented slot 91 placeholders are gone: OverlayClass and
  SmudgeClass inherit `ObjectClass::ReceiveDamage` 0x5F5390,
  VeinholeMonsterClass has its own converted body 0x74D5D0.
- AnimClass is concrete (constructor, `Start`, `Middle`, `Limbo`, `UnInit`
  and slot 91 are in), so `GameNew<AnimClass>` makes real animations: tile
  animations in `RecalcAttributes`, the cyborg's InfantryExplode in
  `ReceiveDamage`, ore debris in `Start`. AnimClass has no converted
  destructor: animations stay in `AnimClass::Array` (and, after `UnInit`,
  in `DestroyedObjects`) until a test takes them out and deletes them.
- `MapClass::AddContentAt` / `RemoveContentAt` reach `RecalcAttributes`
  through their `requires` helpers, so every Mark Down / Up in a test runs
  it. Deliberate change: a map without the two path-finder arrays
  (`LevelAndPassability`, +0x70) has no entries to write (the executable
  would write through null).
- `TechnoClass::Select` 0x6FBFA0 is every techno's slot 83. Deliberate: a
  techno without an owner counts as not the player's, an owner without a
  country as not passive (`ObjectClass::Select` still reads the owner
  unchecked later, as the executable).
- Quirks kept: `ReduceTiberium` answers the old OverlayData (one less than
  the units) when all ore goes, makes only Y of its redraw rectangle
  view-relative, and its offer of a 12-unit cell to `RegisterForGrowth` is
  always refused by that function's own test; `RecalcAttributes` stores the
  overlay's land first, so ore whose overlay type names a land keeps that
  land, with a flat-or-ramp-1-to-4 rule for ore;
  `CellClass::UpdateWallConnections` (?) 0x480630 knows wall kinds by index
  (2 and 0x1A vanish at 0x20 / 0x30 without resetting the owner; 0 and
  0x16 at 0x10 / 0x20; 1 at 0x20; 3 at 0x10) and `skipSelf` only guards a
  computation without effect; `DamageWall` passes 200 on to whole
  orthogonal neighbours only for walls of more than two stages;
  `ReceiveDamage` turns a healing amount on a non-CanC4 building into 1
  point of damage, raises event 0x29 twice from full health (second time
  with the attacker), answers NowDead (4) at health 0 and PostMortem when
  an event ends the object; `RaiseEvent` with persistence 1 fires only for
  the last instance and otherwise only detaches;
  `IsometricTileTypeClass::GetShadowCells` (?) 0x547370 treats the unused
  set places (0) as a set starting at tile 0.
- Deliberate changes, each commented: a velocity range of 0 in the
  AnimClass constructor gives remainder 0 (division fault in the original);
  End -1 without a picture stays -1; the stage timer's and the veinhole
  timer's clock word are left alone (uninitialized stack words); nothing is
  written through a null animation after a failed allocation; a trigger
  type without a country passes no house to `Execute`.
- Slots: ObjectClass 65 `DrawIfVisible` converted with the AnimClass and
  VoxelAnimClass overrides (BuildingClass 0x43CEA0, TerrainClass 0x71CC50,
  UnitClass 0x73B0B0 pure with the recording filler `DrawIfVisibleResult`);
  TechnoClass 261 `CreateGap`, 262 `DestroyGap`; InfantryClass 325-328,
  338, 339 are overrides. The `requires` guards of the crate, smudge,
  tiberium-spread and sight code are gone.
  `ParticleSystemClass::SpawnFrames`
  is a float and `ParticleClass::Type` a `ParticleTypeClass *`.
- Not pinned by a test: the zone calls of `UpdateWallConnections` /
  `DamageWall` (run, effects not pinned); the DropZoneAnim reveal in the
  AnimClass constructor; the particle loop of `Middle` (ParticleClass is
  still abstract); `persistent` for persistence 2 in `RaiseEvent`; an
  allied (not own) gap generator and `RedrawSidebar(2)`; a listed position
  without a cell and the "already numbered" skip in `Update_Pathfinding_2`.
- For tests: `tests/w10a_world.h` gives a 16 x 16 cell map (MapRect 4 x 11,
  so cells around (5, 5) are legal), rules, scenario, tactical view
  (`view_bound` must be set or CoordsToClient calls everything off-view)
  and both path-finder arrays; its Reset() gives the rim passability 7 and
  runs `Update_Pathfinding_1` plus `RebuildSubzones(0..2)`, without which
  `RecalculateSubZones` recurses without end. Fixtures holding game objects
  are made in main, not as namespace-scope statics. Houses compared by
  IsAlliedWith need distinct ArrayIndex values. Test tile indices should be
  20 or more (`SetupLAT` treats 0..18 as members of the missing sets). Any
  path into `AnimClass::Start` with a TiberiumChainReaction type, into
  `FireActions` with actions, or into `CreateGap` / `DestroyGap` of a
  powered generator needs a seam handler. Code that makes animations really
  makes them: clean `AnimClass::Array` and `DestroyedObjects.Count`. A test
  that calls `Select()` on a techno through the vtable runs
  `TechnoClass::Select`. A class deriving from BuildingClass, TerrainClass
  or UnitClass outside `Concrete<>` fills slot 65.
- Palette-conversion classes (62 functions: 26 by hand, 36 vector claims
  of `ConvertClass *`, `LightConvertClass *`, `ColorScheme *`):
  - New: `src/convert/convertclass.*` (`ConvertClass`, 0x188 bytes, one
    vtable slot; `enum class BlitterFlags`; the index-to-class map of both
    blitter tables is in the class comment), `src/convert/bytepalette.*`
    (`BytePalette`, 0x300), `src/lighting/lightconvertclass.*`
    (`LightConvertClass`, 0x1B4), `src/convert/colorscheme.*`
    (`ColorScheme`,
    0x33C, and `SchemeNode`; the old `src/color/colorscheme.h` player-colour
    table is untouched), an abstract `RLEBlitter` base in
    `graphics/blitters.h` (vtable 0x7E5BA0; Copy takes 10 words, Copy_Tinted
    11).
  - Stand-ins marked MERGE: `ScreenSurface::Primary` / `Alternate` for
    `DSurface::Primary` 0x887308 / `Alternate` 0x887310;
    `Drawing::HalfbrightMask` / `QuarterbrightMask` 0x8A0DE8 / 0x8A0DEA
    (belong in drawing.h); `FileSystem::TEMPERAT_PAL` 0x885780 and
    `ISOx_PAL`
    0xABBED0 (belong in a FileSystem header). The three `Array` statics are
    defined by value until the generator emits their initializers 0x48E6A0,
    0x40C1B0, 0x68C330.
  - The LightConvertClass constructor 0x555DA0 reads
    `ScenarioClass::IonLighting` +0x354C, `NukeLighting` +0x3564,
    `DominatorLighting` +0x3580 (YRpp `LightingStruct`, 0x14 bytes, tint
    first) through `requires` helpers: until the fields exist, a constructor
    call during a screen effect stops the program with a message naming
    them.
  - All 57 non-RLE blitter classes that `ConvertClass::AllocateBlitters` (?)
    0x48EBF0 stores are declared with converted slots (50 plain entries,
    7 on
    an 8-bit surface). No RLE class is declared: none of the 45 class
    templates (51 vtables, 0x7E5360 to 0x7E5B00) has converted slots, so
    `RLEBlitters[]` stays null with a MERGE note (18 entries on 8-bit,
    all 39
    on 16-bit) and `SelectRLEBlitter` answers null for now. Missing:
    `RLEBlitTransXlat`, `RLEBlitTransZRemapXlat`, `RLEBlitTransDarken`,
    `RLEBlitTransLucent75/50/25`, each also with `ZRead` and `ZReadWrite`;
    `RLEBlitTransLucent75/50/25ZReadWarp`; the same families with `Alpha`;
    8-bit only `RLEBlitTransRemapDest` and `RLEBlitTransRemapXlat` (plain,
    `ZRead`, `ZReadWrite`).
  - `LightConvertClass::UpdateColors` 0x556090 is from the disassembly (the
    pseudocode drops the x87 part and misreads the red = -1 case). A
    light of
    1000 is the factor 65535, not 65536: the double 0.065536 is just below
    the number and the product is chopped. Red -1 reuses the remembered
    colour of that kind (Color1 untinted, Color2 tinted).
  - Deliberate changes: with 2 to 13 rows the fade length is 0 and the
    executable divides 0 by 0 for row 0; here that row's plain factor is
    0x10000 (the game only uses 1, 27 and 53 rows). On an 8-bit surface
    `UpdateColors` writes 512 bytes a row into a block of 256 a row; here
    only the bytes that fit are written.
  - ColorScheme's `BaseColor` bytes are hue, saturation, value, not RGB.
    Shade i (entries 16 to 31): saturation x sin(50 deg + i x 2 2/3 deg),
    value x cos(20 deg + i x 4 2/3 deg), with shade 0 using pi/16 for the
    value; shade 15 is black. `RemapTinted` (?) lights every colour but 240
    to 254. `ColorScheme::FindByName` answers an index (YRpp declares a
    pointer); its endless loop (allocation failed, list full, null name)
    answers -1 and frees the scheme. Null names match nothing in `Find` /
    `FindIndex`.
  - Quirks kept: `SelectPlainBlitter` never answers entries 7, 17, 35, 44 (a
    plain draw with a depth test gets the transparent blitter); entries 24,
    35 and 44 are all `BlitPlainXlatAlpha`; `DeleteBlitters` frees 33 and 34
    before 30 to 32; `RepackAll` (?) repacks only row 0; `InitLightConvert`
    never compares the first entry's colour, and only the first object gets
    blitters; `~LightConvertClass` leaves `LightConvertClass::Array`;
    `ColorScheme::ArrayIndex` is one more than the index; 8-bit shade values
    wrap past the middle row.
  - Other replaced faults: an effect with no scenario applies the light
    untinted; `CreateFromFile` with a file under 768 bytes leaves the rest
    black; a 16-bit table built with `skipBlitters` starts zeroed.
  - For CellClass 0x47BDB0: the names are
    `ColorScheme::Array.Items[i]->LightConvert`, `->unknown_314`,
    `ConvertClass::BytesPerPixel` (+0x04) and `PaletteData` (+0x174).
  - For tests: set `ScreenSurface::Primary` to a surface that answers
    `GetBytesPerPixel` before making a ColorScheme (`InitLightConvert`
    answers null without one); reset `LightConvertClass::ColorMode` and
    `Drawing::ColorMode` to -1; clear `LightConvertClass::Array` by hand; a
    16-bit ConvertClass with blitters holds 21 references to the
    `AlphaLightingRemapClass` of its shade count; `InitLightConvert` masks
    the light by `GameOptionsClass::Instance.DetailLevel`. The selectors'
    oracle and the Python model are kept in `re/briefs/w10x-tools/`.
- Audio stream layer (79 functions: everything under
  `AudioStream::PlayWAV`, `VoxClass::PlayIndex` / `Play`, `Audio::Pause`):
  - New `src/audio/audiobuffer.*`: `AudioSoundTag`, `AudioSoundFragmentTag`,
    `AudioBufferItemTag`, `AudioBufferCursorTag`, `AudioBufferTag`. The
    stream buffer is a ring of blocks with two cursors: cursor 0 puts in
    ("Write"), cursor 1 takes out ("Read"); both start at 0xFFFFFC17. The
    streamer thread uses it too (0x53DE00, 0x53E1D0, 0x53E550, 0x53E6B0,
    0x53E770), not audio only.
  - Integer words on the channel: +0x90..+0x9C (level sets), +0xB4 / +0xB8
    (callbacks) and +0x168 (the sound) are `std::intptr_t`, because
    `w7a_audio_test` and `w9l_first_test` store plain numbers in them;
    MERGE:
    typed pointers once those tests are changed. `Volume` is a reference
    into
    `Levels`, so the channel is not copyable. `Event` (+0xC0) is an
    `AudioListNode *`, since a stream stores itself there.
  - `AudioStream::Destroy` (?) ends in `delete this`: streams come from
    `Create` or `new` plus `InitNode()`; the class has no C++
    destructor. The
    stream's two channel callbacks 0x407A30 / 0x407A60 are not ledger
    functions (stored as immediates); they are written from the disassembly
    without marker as `AudioStream::ChannelFinished` / `ChannelHalted`.
  - Quirks kept: `PlayWAV` sets flag 4 again on a successful start even when
    the whole file was already read; a refused start or a non-WAV file stays
    open in `File`; `InitTauntStream` (?) gives the two speech level sets to
    the announcer's stream, not the taunt stream; a reserved request
    freed by
    a queued interrupt or critical request leaves its announcement Waiting;
    `VoxClass::Save` writes only the markers "SxoV" and "ExoV";
    `ReadWAVFile` stores the data size before looking at the format tag and
    needs an open file.
  - Faults replaced by a result, each commented: `Create` without a free
    channel fails (the original writes through null first); a stream without
    a channel plays nothing; `MixLevels` without a device stops after the
    channel's own sets; a cursor with no item moves nothing and a zero-size
    buffer skips the modulo; `Open` with a number outside 0..1 is refused;
    `AddItems` with a negative count makes nothing; `ReadWAVFile` skips a
    null size pointer, fails on a format block of 2 GB or more, and
    frees the
    block of an earlier "fmt " chunk (the original leaks it);
    `VoxClass::DeleteAll` stops at a null first entry.
  - For tests: a fake driver's `Stop` must clear channel flags 1 and 4, as
    the device does; `AudioStream::List` and the device's `Channels` need
    `InitHead()`; `PlayWAV` needs `channel.Device` set; `CCFileClass` finds
    loose files in the working directory (taunt file names contain a literal
    backslash); tests that fake a device from an int must not call the new
    device functions.
- Owed to the next foundation pass:
  - `ScenarioClass::IonLighting` +0x354C, `NukeLighting` +0x3564,
    `DominatorLighting` +0x3580 (`LightingStruct`); `DSurface::Primary`
    0x887308 / `Alternate` 0x887310 in `graphics/surface.h`;
    `Drawing::HalfbrightMask` / `QuarterbrightMask` in drawing.h; a
    FileSystem header for the palettes.
  - The 45 RLE blitter class templates (51 vtables, 0x7E5360 to 0x7E5B00)
    so that `ConvertClass::RLEBlitters[]` can be filled.
  - A proper (int, T *) constructor and `operator=` for
    `DynamicVectorClass<SubzoneConnectionStruct>` (0x589100, 0x58ABD0 stay
    static helpers); the struct element types the vector generator's
    storage test does not cover (34 matched functions).
  - Typed pointers for the audio channel's integer words once
    `w7a_audio_test` and `w9l_first_test` are changed.
- Convertible now: `CellClass::BlowUpBridge` 0x47DD70, then 0x47E040 and
  0x47E470; 0x56EB80; `HouseClass::SellWall` 0x4FCE80 (its refund call
  needs the disassembly, the pseudocode drops it); the VoxelAnimClass
  constructor 0x7493B0; 0x487A10; 0x575EE0;
  `CellClass::ProcessColourComponents` 0x484180, then 0x484050, 0x483E30
  and the LightSourceClass chain 0x554D50, 0x554AF0, 0x554A60, 0x555150;
  CellClass 0x47BDB0; `DisplayClass::ProcessClickCoords` 0x692300;
  0x465570; `BuildingClass::Mark` 0x43F180; the BuildingLightClass
  constructor 0x435820; AnimTypeClass 0x427B50 and `GetImage` 0x428C30;
  `GScreenClass::UpdatePrimarySurface` 0x4F4780; `MapClass::NearByLocation`
  0x56DC20; `MessageListClass::AddMessage` 0x5D3BA0;
  `TechnoClass::GetFireError` 0x6FC0B0; the VeinholeMonsterClass
  constructor 0x74C5B0; 0x6CC080 then `SuperClass::Grant` 0x6CB560;
  0x49FA70 then `HouseClass::RemoveTracking` 0x4FF550;
  `TActionClass::PlayEVA`
  0x6E1BB0; `ThemeClass::Scan` 0x7207F0; 0x404E70 then 0x406E80, 0x406EE0;
  `GadgetClass::GetColorScheme` 0x4E12D0.
- Still blocked: `MapClass::DamageArea` (the bridge damage helpers
  0x57BAA0, 0x57CCF0, 0x587180 and their two dozen callees);
  `TActionClass::Execute` (dozens of handlers and callees); BuildingClass
  slots 54 and 311; `HouseClass::RegisterLoss` 0x5025F0 (<-
  `SidebarClass::OnTechnoDestroyed` 0x6A5F20 <- 0x50B370) and so
  `TechnoClass::SetOwningHouse` 0x7014A0; `HouseClass::Win` / `Lose` (<-
  0x684240 <- `InputManagerClass::DoSomething` 0x54F720 <- the message pump
  0x5D4D50 <- 0x53E730, 0x53E770); `MakeAlly` (<- 0x501640);
  `OverlayClass::Mark` 0x5FC570 (<- 0x485AF0);
  `FootClass::UpdatePathfinding`
  0x4D3920 (<- 0x42D170, 0x4CBBA0, 0x500200) and with it the locomotor
  `Process` / `Move_To` bodies; `ParticleSystemClass::Update` 0x62FD60; the
  palette-scheme hash table (0x6263D0, 0x626690, 0x626C60 and the HashString
  functions 0x4F4C30..0x4F4CE0); audio start 0x406B10 and shutdown
  0x406D40.

## Decisions of wave 10b (2026-11-11)

Three range agents, 290 functions (lower 134, middle 37, upper 119), every
one pinned in `tests/w10l_*`, `tests/w10m_*` or `tests/w10u_*`; 65,416
bytes, the most of any wave. Ranges could add seams of their own.

- CellClass 0x47BDB0 `GetColour` (?), levels 13/14: a level above 12 shows
  the tile's level-12 colours, a level below 0 shows level 0, and a piece
  the tile lacks is black (the executable reads the 8 bytes behind the
  0x34-byte block).
- RLE blitters (`graphics/rleblitters.h`, 27 class templates, 33
  instantiations, 99 functions): every class is one of two walks
  (`RLE_Copy`, `RLE_Copy_Depth`; helpers, not game functions) plus its
  pixel operation. The 33 destructors are one body, and so are the 33
  `Copy_Tinted` (they forward all ten words and drop the tint).
  `ConvertClass::AllocateBlitters` fills RLE entries 0-20 on 16-bit and the
  18 on 8-bit, in the executable's allocation order, and `SelectRLEBlitter`
  answers them; `RLEBlitters[21..38]` (the alpha classes) stay null with a
  MERGE note. The generator and model are kept in
  `re/briefs/w10l-tools/rle_gen.py`.
- RLE quirks kept: `ZRemapXlatZReadWrite` (8- and 16-bit) and
  `RemapDestZReadWrite` use two depth-adjust bytes per opaque pixel (the
  first is tested, the second is stored); `Lucent75ZReadWrite` and
  `Lucent25ZReadWrite` move only the destination on a transparent run (the
  depth word and adjust byte stay); the adjust bytes are never advanced for
  the pixels skipped at the start of a line.
- 0x47E040 and 0x47E470 are the same instructions twice (0x47E040 for
  overlay types 0x18/0x19, 0x47E470 for the wooden bridge): two marked
  methods `LayBridge` / `LayWoodBridge` (?) over one helper,
  `LayBridgeSpan`.
- Other quirks kept: `BlowUpBridge` hands each ground object's own Health
  field as the damage pointer; `ProcessColourComponents` under the
  dominator multiplies the first term by the nuke flash's Level;
  `BitFont::Blit` draws the first column of a zero-width glyph and xors the
  colour with 0x5555 for the default glyph; `PrintFaded` (?) does not draw
  the character at which the fade ends, nor count its width;
  `GadgetClass::GetColorScheme` answers the scheme's ArrayIndex (index +
  1), not a pointer (`ColorScheme::Find("Grey", 1)`); `GrowVeins` (?) does
  not recalculate a ramp neighbour.
- Deliberate changes, each commented: `HashString` text is cut at 255
  characters; a light source with reach 0 adds nothing (division by zero in
  the original); an empty MetallicDebris list makes no debris; null font or
  null text draws nothing in the text printers and the Fancy buffer is cut
  at 511 characters; tab width 0 leaves the pen; a default glyph without
  font data draws nothing; a foot without a locomotor is passed over in
  `KillStranded` (?).
- New: `runtime/hashstring.h`, `copyprotection/copyprotection.h`,
  `drawing/textprint.h` (`Simple_Text_Print_Wide`, `Fancy_Text_Print_Wide`),
  `cell/cellveins.cpp`, `cell/cellbridge.cpp`, `cell/celllighting.cpp`,
  `cell/cellcolour.cpp`, the platform shims `platform/window.h`
  (`Platform::Message` standing in for MSG, `Map_Shared_Section`) and
  `platform/wprintf.h` (`Platform_Vswprintf` on 16-bit characters).
  BuildingClass slot 65 is a body; its own slot 313 `Draw` 0x43DA80 is pure
  with a recorder in `tests/fakes.h`; slot 69 `DrawIt` 0x43D290 still
  inherits ObjectClass's empty body.
- For tests: animations made by cell code get their Location only with
  `Game::IsActive` and `ScenarioInit` set; `InitLightConvert` answers null
  without `ScreenSurface::Primary`; the RLE depth tests need
  `ZBuffer::Instance` with `BufferTail` / `BufferSize`.
- Not pinned: `GrowVeins`' redraw rectangles (run only), `GetColour`'s
  bridge colour from a picture, `BlowUpBridge`'s append to `CellStructs1`.
- Low bridges are one body per family. Wood uses overlays 0x4A to 0x65,
  concrete 0xCD to 0xE8 (the same numbers +0x83). Counted from the first: 0
  to 8 are X sections, 9 to 17 Y sections, 18 to 21 X ends, 22 to 25 Y
  ends, 26 / 27 destroyed. Eight of the nine concrete functions are
  text-identical to the wood ones after shifting the constants; X against Y
  was read side by side. "Ahead" is toward higher X but lower Y. Quirk
  kept: the concrete Y destroy function 0x57D530 always passes true to
  `KillStranded`; the other three pass whether the section was destroyed.
- `MapClass::RaiseBridgeEvents` (?) 0x575EE0 raises event 0x1F on four rows
  or columns (the cell, one on one side, two on the other). Deliberate
  change: a column walk whose ends are not in one column stops at the far
  end's Y, where the original never ends; the bridge-extent walk is capped
  at one turn of the 16-bit coordinate.
- `HouseClass::WhichZone` (?) 0x4FFB20 only ever answers 0, 1, 2, 4 or -1:
  the comparisons as written give zone 1 for facings 0x21 to 0xDF, zone 2
  for 0x20 and below, zone 4 for 0xE0 and above; zone 3 is unreachable.
- `RegisterLoss` is not the mirror of `RegisterGain`: a DontScore vehicle
  is not taken out of `ActiveUnitTypes`, a Technician is, power is only
  flagged (`RecheckPower`), and the cash-in path does not reduce
  `OwnedTiberium`.
- `SellWall` tests the wall owner's human control, not whether the wall is
  the seller's, and drops the cost it asks for: nothing is refunded.
- `NearByLocation`: a bridge-head candidate counts four levels up; with the
  south-east-only option the start cell itself is never considered; zone
  0xFFFF reads as any zone, so a techno on a cell with no zone searches
  every zone. Deliberate change: without a tactical view a candidate counts
  as hidden.
- `MessageListClass::AddMessage`: only 162 bytes (half) of the text buffer
  are cleared; a text of which not one character fits beside the name
  recurses until the buffers run out. Deliberate change: the 162-character
  line is bounded where the original overflows.
- `Update_FactoriesQueues` deletes an emptied production line with
  `delete`, which runs the compiler's destructor until 0x4CA770 is
  converted; the house's pointer to it is left dangling until then.
  `AISupers`: whether a grant was announced cannot be pinned through the
  real `Grant` (only one-time weapons speak, and it grants none).
- `requires`-guarded reads with MERGE notes (inert until the owner declares
  the field under the YRpp name; test checks off, a note is printed):
  `BuildingClass::RegisteredAsPoweredUnitSource` +0x662 (`RegisterLoss`),
  `AircraftTypeClass::AirportBound` +0xE0D (`IsAtBuildLimit` (?)),
  `RulesClass::SellSound` +0x6A4 (`SellWall`), `RulesClass::IncomingMessage`
  +0x6AC (`AddMessage`).
- New files: `house/housetracking.cpp`, `houseproduction.cpp`,
  `housezones.cpp`, `map/mapsearch.cpp`, `map/mapbridges.cpp`,
  `messagelist/messagelistadd.cpp`. `MapClass::Crates[0x100]` +0x158.
  `SessionClass` +0x1FC0 / +0x1FC1 are defined meanwhile as
  `MessageListClass::AnimateLanMessages` / `AnimateInternetMessages` (?),
  MERGE.
- For tests: `OverlayClass::Mark` is not converted, so a placed crate's
  cell does not show the overlay yet; `SidebarClass::OnTechnoDestroyed`
  looks the building type up by index, so tests need it listed in
  `BuildingTypeClass::Array`.
- Upper range (119 functions). Quirks kept: `SuperClass::Grant` answers
  whether the recharge was restarted (false for a ManualControl type), not
  "granted" as YRpp says, and a one-time weapon is charged at once;
  `SetCharged` (?) 0x6CC080 takes the recharge time, converted to a double
  and back, off itself, so the timer always restarts with 0 left;
  `UnitClass::DrawIfVisible`: the four `TransitionTimer` state tests cover
  every state, so a unit tethered to a building whose mission (current or
  queued) is Unload is never drawn; `RadarTrackingStart` sets
  `IsRadarTracked` even when nothing was tracked, the player's own objects
  go in front of a pixel's bucket, and `sub_656150` colours a shared pixel
  by the first listed object; `SidebarClass::OnTechnoDestroyed` hands the
  object's own array index to `IsBuildCat5` for a building, and a Helipad
  building flags tab 3 whatever the limit; `INIClass::ReadDouble` scans a
  float (`WobblesPerSecond=0.15` arrives as the float nearest 0.15,
  pinned).
- Deliberate changes, each commented: `PlayAudioAtRandomWP` gathers up to
  400 cells in a buffer for 400 (the executable's holds 100);
  `Read_ColorAdd` stores only 16 entries; the VoxelAnimClass constructor
  gives remainder 0 for a range of 0; the VeinholeMonsterClass constructor
  zeroes the two vein maps (raw heap in the original) and writes nothing
  through a failed allocation; a foot without a locomotor is skipped in
  `Deactivate` / `Reactivate`; `vt_entry_2B0` answers no without a tactical
  view; the radar tracking functions and `sub_656150` do nothing without
  the surface or the table; `UnitClass::DrawIfVisible` treats a missing
  link as "no building"; animation handlers make nothing on a failed
  allocation.
- Modelling: the meteor start position is `coords - Duration x velocity`
  (`de e9` is `fsubp`; objdump's AT&T spelling shows `fsubrp`). The radar's
  tracked objects: +0x1258 points to a table of 256 vectors of 16-byte
  entries {object, pixel, object}, bucket = low byte of X - 5 x Y.
  `ScrollClass` is standalone like the other map layers; `CancelBand`
  forwards to `DisplayClass::Instance`. The four pause / input-lock
  functions 0x684240, 0x684290, 0x684060, 0x684180 are `ScenarioClass`
  statics named by behavior (`Unsorted::UserInputLocked` 0xA8ED9C is
  `ScenarioClass::InputLocked` for now). 0x645C30 is claimed as the
  Quaternion constructor (Ghidra's library match calls it `CRect::CRect`).
  The slot 6 `Save` bodies come in two shapes: four classes hand
  `Internal_Save`'s answer on, thirteen turn any success into 0;
  `ParticleClass::Save` also sets +0x130. `src/platform/mouse.*` covers the
  system cursor's display count, the mouse mutex as a nesting depth, and
  `GetCapture` / `ReleaseCapture`. `DSurface::Primary` / `Alternate` are
  references to `ScreenSurface::Primary` / `Alternate`. The ScenarioClass
  lighting structs exist, so the LightConvertClass guards are live.
- Not pinned inside pinned functions: the announcer line of `PlayEVA`; the
  sounds of `Deactivate`, `Reactivate` and `AddPassenger` (voices off); the
  stream branches of `ThemeClass::Stop` / `Suspend`; the attached particle
  system of the VoxelAnimClass constructor and `UnitTypeClass::CreateObject`
  making a unit (both classes are still abstract, so `GameNew` gives null).
- For tests (upper): `ObjectClass::Unlimbo` places nothing unless
  `Game::IsActive`; an animation made while the game is active sits in the
  display layers: `Limbo()` it before deleting it; a default `ColorScheme`
  lists itself in `ColorScheme::Array`; `VocClass::PlayAtPos` is observable
  through `TrackedList` once `TrackedPool` exists; a local `WWMouseClass`
  double still needs only `SetCursor`.
- Seams at the end of the wave (9): `MapClass::DamageArea` 0x489280,
  `TActionClass::Execute` 0x6DD8B0 and `RadarClass::sub_657CE0` 0x657CE0
  from wave 10a; `WWMouseClass::ShowCursor` 0x7B9750 (own header; callers
  `ScenarioClass::UnlockUserInput`, `EndPause`, `WWMouseClass::CallFunc10`;
  blocked behind 0x7B93F0 <- 0x4AF2A0 <- 0x4373B0); forwarding seams in
  `src/pending/seams_<range>.*`: `ObjectClass::DropAsBomb` 0x5F4160 (caller
  `CellClass::BlowUpBridge`; convertible), `FactoryClass::Unsuspend`
  0x4C9EA0 (<- 0x6F47A0) and `StartProduction` 0x4CA5A0 (<- 0x4FA350)
  (caller `Update_FactoriesQueues`), `SidebarClass::AddCameo` 0x6A6300
  (caller `AISupers`; six callees), `InputManagerClass::DoSomething`
  0x54F720 (callers: the four pause / input-lock functions; <- the message
  pump 0x5D4D50; `Seam::InputManagerInstance` 0x87F770 stands in for the
  instance pointer). Five forwarders written during the wave became real
  calls when their owners landed the function.
- A forwarding seam let a range convert a function whose callee another
  range owns, but 110 to 150 functions per range was not reachable where
  the functions are large: the middle range converted 37 functions of
  27,634 bytes. The byte count per wave is the steadier measure.
- Owed to the next foundation pass:
  - Fields: `HouseClass::KilledUnitsOfHouses` +0x53E4 and
    `KilledBuildingsOfHouses` +0x5438 (`TechnoClass::SetOwningHouse`
    0x7014A0: every callee is converted); `HouseClass::Color` +0x56F9
    (RadarClass
    0x655C50, then 0x657CE0; also 0x5864A0);
    `BuildingClass::RegisteredAsPoweredUnitSource` +0x662,
    `AircraftTypeClass::AirportBound` +0xE0D, `RulesClass::SellSound`
    +0x6A4 and `IncomingMessage` +0x6AC (four `requires` guards);
    `MapClass::CellStructs1` +0xD4; the ten `IsometricTileTypeClass` bridge
    statics (`BridgeTopLeft1` 0xABC2B4, `BridgeTopLeft2` 0xAA1130,
    `BridgeBottomRight1` 0xABC1E8, `BridgeBottomRight2` 0xAA0E38,
    `BridgeTopRight1` 0xAA1548, `BridgeTopRight2` 0xAA0740,
    `BridgeBottomLeft1` 0xABC1D0, `BridgeBottomLeft2` 0xAA1540,
    `BridgeMiddle1` 0xABAD30, `BridgeMiddle2` 0xAA1028; loader default -1);
    `DSurface::Temp` 0x887314; `SessionClass` +0x1FC0 / +0x1FC1; an
    `InputManagerClass` declaration with `Instance` 0x87F770;
    `Unsorted::UserInputLocked` in `game/globals.h`.
  - Slots: TechnoClass 284 as a virtual (`FootClass::ClearDisguise`
    0x41C030 is a non-virtual, so `UnitClass::ClearDisguise` hides it,
    MERGE); TechnoClass 167 (0x41BEF0; `UnitClass::IsDoorClosed` is a plain
    method); BuildingClass 293 / 294 (0x456580, 0x4565E0); BuildingClass 69
    `DrawIt` 0x43D290; `UnitTypeClass::Size` 0x748160 (`miscwave5b_test`
    writes `UnitTypeClass::Size` meaning TechnoTypeClass's field); the
    stale comments in `tests/fakes.h`.
  - The tests `w10a_slots_test` (handler for 0x657CE0) and
    `w10a_trigger_test` (handler for 0x6DD8B0) change in the same step as
    the conversion of those functions.
- Convertible now: `TechnoClass::SetOwningHouse` 0x7014A0 and
  `GetFireError` 0x6FC0B0; `ObjectClass::DropAsBomb` 0x5F4160; 0x5864A0;
  `HouseClass::Win` 0x4FC9E0 and `Lose` 0x4FCBD0; `MessageListClass::Draw`
  0x5D49A0; `OverlayClass::Mark` 0x5FC570; LightSourceClass 0x5B1E40 (then
  0x554D50, 0x554AF0, 0x554A60, 0x555150); `BuildingClass::Mark` 0x43F180;
  0x452BB0 then `CreateEndPost` 0x4533A0; `DisplayClass::ProcessClickCoords`
  0x692300; AnimTypeClass 0x427B50; `GScreenClass::UpdatePrimarySurface`
  0x4F4780; 0x4CA770; the sixteen high-bridge helpers 0x56ED40 to 0x573170
  once the bridge statics exist; the 18 RLE alpha blitter classes.
- Still blocked: `MapClass::DamageArea` (only 0x587180 <- 0x571490,
  0x576BA0 is missing; its pseudocode needs the whole disassembly);
  `TActionClass::Execute` (48 callees); BuildingClass slots 54 and 311
  (`PlayAnim` 0x451890 and 0x451750 call each other);
  `FootClass::UpdatePathfinding` 0x4D3920 (<- `AStarClass::AttemptPath`
  0x42D170, `FootClass::FindPath` 0x4CBBA0) and the locomotor `Process`
  bodies; `HouseClass::MakeAlly` and `AllyAIHouses` (call each other); the
  message pump 0x5D4D50 (<- 0x53E730, 0x53E770, 0x724200);
  `ParticleSystemClass::Update` 0x62FD60; `ScenarioClass::RecalcLighting`
  0x53AD00 and the palette-scheme table.

## Decisions of wave 11a (2026-11-11)

Three agents at once, each on its own files: the foundation pass (47
functions, 35,988 bytes, `tests/w11a_*`), the trigger actions (64, 18,094
bytes, `tests/w11x_*`) and BuildingClass (58, 20,843 bytes,
`tests/w11y_*`). `MapClass::DamageArea` and `TActionClass::Execute`, the
two seams the cycle was opened with, are converted.

- `MapClass::DamageArea` 0x489280 is converted from the disassembly. It is
  nullified only by an iron-curtained, not force-shielded techno within
  0x55 leptons of a blast of at most half a cell; a building's distance is
  its reached cell's; the ion cannon's warhead retries a bridge up to three
  more times; the stack flag for "crush warhead" is overwritten later by
  "ion warhead" (same slot), which is why the retry test reads as it does.
- High bridges are one body per family in `map/maphighbridges.cpp`. Tile S
  + M - 1 is the whole middle piece, +1 / +2 damaged near / far, +3 both,
  +4 the gap; overlay frames 0..8 along X, 9..17 along Y. The wood and
  concrete 3.4 KB functions 0x571490 / 0x576BA0 were compiled separately
  (different registers), so they were compared by key lines and by their
  jump tables, not by instruction diff.
- Quirks kept: the wood function weakens a Y piece's neighbours through the
  concrete helpers (0x572B80, 0x572C90); `CollapseWoodBridgeNear` (?) stops
  at this map's `MapCoordBounds` while the concrete twin uses the playable
  diamond; a piece damaged only on the side being broken is left as it is;
  `FactoryClass::Unsuspend` answers false with the line already running
  when the owner cannot pay; `RadarClass::RedrawPixel` (?) 0x655C50 uses
  the "LightGrey" scheme's shade index as a colour and widens the dirty
  rectangle by 2; `HouseClass::Begin_Production`'s multiplayer head start
  is reachable only when the queue could not grow.
- Deliberate changes, each commented: bridge walks to a piece's centre give
  up after 0x200 steps (endless in the original); kill counts for a house
  index outside 0..19 are dropped; a spread ring outside 0..11 is clamped;
  a group the vector refused is freed; `FlashFrameTime` 0 and build speed 0
  skip the division; null tactical view, null owner cell, null locomotor
  and missing radar surfaces do nothing; tiles outside a set's sixteen
  start no zone connection.
- Seams closed by conversion: `MapClass::DamageArea`,
  `RadarClass::sub_657CE0`, `ObjectClass::DropAsBomb` (slot 59),
  `FactoryClass::Unsuspend` and `StartProduction`. `seams_lower.*` and
  `seams_upper.*` are deleted; `seams_middle.*` keeps only
  `SidebarClass::AddCameo` 0x6A6300. `InputManagerClass::DoSomething`
  0x54F720 is the class's own seam in `src/ui/inputmanagerclass.cpp`.
- Slots: TechnoClass 167 and 284 are virtuals (UnitClass overrides both,
  InfantryClass 284); 0x41C030 is `TechnoClass::ClearDisguise` (FootClass's
  copy removed); TechnoClass 245 `SetOwningHouse` has a body; new pure slot
  TechnoClass 246 `vt_entry_3D8(CoordStruct const *, float, bool)` (one
  body 0x70B280, not converted) with a recorder in `tests/fakes.h`.
  `WarheadTypeClass::Particle` +0x140 is a `ParticleSystemTypeClass *`
  (YRpp says ParticleTypeClass). The ten `IsometricTileTypeClass::Bridge…`
  statics default to -1 (the generator has none of them).
- For tests: `FactoryClass()` registers in `FactoryClass::Array` and the
  object listeners, starts with `IsManual` set, and its destructor
  announces and (in a game) abandons the product; bridge tests need tile
  files with sixteen cells (the world's `TileFile` holds four, and
  `RecalcAttributes` drops a tile lacking the cell); `ThreatPosedEstimates`
  has a floor at 0; `0.01f + 0.99` stays ring 0.
- Not pinned: announcer lines of Win / Lose and all sounds; `RedrawPixel`'s
  colour for a disguise without a house; the debris and particle systems of
  the barrel and the warhead while VoxelAnimClass / ParticleSystemClass are
  abstract (draws are pinned); the redraw rectangle of `Collapse…Span`
  beyond "it grows"; the bridge events it raises; the unreachable second
  branches of the destroyed middle piece; the low-bridge paths of
  `DamageBridgeAt` (?) beyond dispatch.
- `Execute` is a switch over kinds 1 to 0x91. Where the executable's
  inlined case is the same instructions as a standalone handler, the
  handler is called and the comment says "inlined"; the nine cases without
  a handler (6, 0x10, 0x1E, 0x2E, 0x2F, 0x30, 0x33, 0x58, 0x70) are written
  out. `FindHouseByIndex` is a real call in Execute and inlined in the
  handlers.
- How Execute is pinned: for each of 124 kinds a rich stage is set twice,
  once the handler is called by name, once `Execute` with that kind; a
  print of everything a handler can change, taken before and after, must
  match, and no other handler may leave the same trace. Breaking three
  cases on purpose made exactly those three kinds fail. Not told apart from
  "nothing": kinds 0x13 PlayAudio and 0x15 PlayEVA (need a sound device),
  0x2B and 0x58 (VoxelAnimClass / ParticleSystemClass are still abstract).
  Not observable at all: that a dead attached object is passed on as none
  (no handler reads its object argument).
- Quirks kept: RevealZoneOfWaypoint moves each cell by a quarter of its
  level, at half the level's height, radius 2; LightningStormAtWP, NukeAtWP
  and ChemLauncherAtWP count only cell flag 0x100 as a bridge, the others
  count 0x100 or 0x400; `TriggerTypeClass::SaveToINIList` looks the values
  of [Events] and [Actions] up in [Triggers]; WinnerIs / LoserIs compare
  Value with the player's country index; `Grant1ShotSW` /
  `GrantPermanentSW` check neither the house nor the index.
- Deliberate changes, each commented: StartMeteorShower with Value outside
  0..3 adds no meteors (the executable reads past its 4-word table); a
  meteor name that is no animation type makes no meteor; NukeAtWP with no
  projectile skips `SetWeaponType` (the executable writes through null
  first); no tactical view means no redraw in the bridge block;
  `TriggerTypeClass::ComputeCRC` leaves out a null house's id; `wsprintfA`
  is `std::sprintf` in `TEventClass::PrepareSaveToINI`.
- Missile velocity: (cos yaw x cos pitch, sin yaw x cos pitch, sin pitch) x
  speed, with the game's table sin/cos and chopped products. Nuke: both
  angles 0x3FF921C90FE8FBDA, speed -100, start 20000 leptons above. Chem:
  pitch 0xBF19222D989F5E57, speed 100, start at the middle of 0x586AC0's
  cell.
- Slot 5 `Load` overrides on TActionClass, TEventClass, TagClass,
  TriggerClass with `Pack_Image` / `Unpack_Image` (0x94, 0x58, 0x38, 0x48
  bytes); their `Save` now writes real fields. `TActionClass::SystemSleep`
  is a hook for the system `Sleep` that ZoomIn calls (MERGE: platform
  layer). Helpers, not game functions: `trigger/tactioncoords.h`,
  `trigger/triggerimage.h`.
- `requires`-guarded reads (inert until the owner declares the field under
  the YRpp name): `RulesClass::MessageDelay` +0x14C0, `LightningDeferment`
  +0x1794, `LightningStormDuration` +0x179C, `ZoomInFactor` +0x550;
  `TacticalClass::ZoomInFactor` +0xC0; `ScenarioClass::PlayerSideIndex`
  +0x34B8; `HouseClass::AutoBaseBuilding` +0x1F3, `ConYards` +0x50;
  `BaseClass::Center` +0x50; `DisplayClass::CurrentBuildingOwnerArrayIndex`
  +0x11AC.
- Not pinned: the "hit the bridge until it changes, at most four times"
  loop in Apply100DamageAt / DestroyAttached (on a plain cell the real
  0x587180 leaves no trace); everything behind the guards above.
- For tests: `tests/w11x_world.h` gives a recorder on every forwarding seam
  plus three houses, a trigger and two tags. Tests that want to see what
  reaches Execute use kind 7 (0x65D8E0 identifies the action and gives the
  answer), kind 0x25 with 0x2325 (0x4F9B70 sees the acting house and the
  trigger's own) and kind 0x20 (the cell shows as a redraw rectangle).
  Attached technos need a `ReceiveDamage` that really kills them, or
  DestroyAttached never ends.
- BuildingClass: the whole YRpp layout from +0x520 to +0x718 is declared;
  the constructor 0x43B740, `Mark` (slot 73), `DrawIt` (slot 69),
  `Unlimbo` (slot 54), `PlayAnim`, the laser fence functions, `GoOnline` /
  `GoOffline` are converted. Named by behavior: `WallTowerTurret` +0x5FC,
  `RenderDimensionsDrawn` +0x63C, `RenderCoordsDrawn` +0x64C,
  `TacticalPosDrawn` +0x658, `LightDrawn` +0x700. Still pure, so the class
  stays abstract: 55 `Disappear` 0x44EBF0, 91 `ReceiveDamage` 0x442230, 101
  `ReceiveCommand` 0x43C2D0, 245 `SetOwningHouse` 0x448260, 292
  `ForceCreate` 0x458A80, 311 `Place` 0x445F80, 313 `Draw` 0x43DA80.
  BuildingLightClass is concrete with a real destructor. `FakeBuilding` is
  a class deriving from `Concrete<BuildingClass>` with recorders for slot
  69 and slots 293 / 294.
- Quirks kept: `DrawIt`'s colour-mode switch has no breaks (mode 2 ors
  three packings, mode 1 two), and a moving gate is drawn with the cell's
  light alone, without `ExtraLight`; `Mark(Down)` on a taken cell answers
  false without taking TechnoClass's mark back (the ToTile path does take
  it back); `Mark(Change)` rewrites every animation's translucency once per
  animation and once more; `GetDamagedRubbleImage` (?) writes the Rubble
  shape and its middle frame and still answers false; a lit laser fence
  deals every unit, aircraft and infantry in it its own health as damage
  (dark frames are 8 east-west and 12 north-south); in `Unlimbo` a lit type
  gets its light source only when the player-discovery branch is not taken;
  a wall tower's upgrade count has no limit and its turret animations are
  `<ImageFile>_B/_C/_D`; the constructor turns the barrel to
  `BarrelStartPitch` and then east anyway; a spotlight's `Direction` is the
  oddness of its place in `Array` (-1 counts as odd).
- Deliberate changes, each commented: the tint's bits above the word are
  dropped (address leftovers in the executable); a null `CreateObject`
  answer places nothing; a smudge type of width 0, a `Storage` of 0 and a
  spotlight band under ten leptons answer 0 instead of dividing by zero; a
  failed AnimClass or LightSourceClass allocation is passed over; `Unlimbo`
  stores the upgrade type only for levels 1 to 3 and `GetWeapon` walks at
  most the three upgrade slots; `LoadBuildingZShape` (?) stops when the
  file is missing.
- `requires`-guarded reads (inert until the owner declares the YRpp name):
  RulesClass `LaserTargetColor` +0x18A4, `ForceShieldColor` +0x18B0,
  `SpotlightMovementRadius` +0x788, `SpotlightLocationRadius` +0x78C;
  `AnimTypeClass::ShouldUseCellDrawer` +0x35C; HouseClass `ConYards` +0x50,
  `UnitRepairStations` +0x80, `Grinders` +0x98, `Absorbers` +0xB0,
  `Bunkers` +0xC8, `Occupiables` +0xE0, `CloningVats` +0xF8,
  `PsychicDetectionBuildings` +0x128, `HasCloakingRanges` +0x56F8;
  InfantryTypeClass `OccupyWeapon` +0xE04, `EliteOccupyWeapon` +0xE20.
  `Seam::MapByte_880CF4` stands in for the Map object's byte at +0x150C.
- Run but not pinned: `Mark`'s tile-placed branch; in `Unlimbo` the placed
  wall, the light source, the fence post's four `BuildLaserFence` calls,
  the particle system, the wall-tower and gate connections, the fog freeze;
  `DrawIt`'s force-shield tint; the `Update_FactoriesQueues` call and the
  EVA line of `GoOnline` / `GoOffline`; `CreateObject` / `SpawnAtMapCoords`
  making a building (`GameNew<BuildingClass>` answers null while the class
  is abstract).
- For tests (buildings): the fake's InfantryClass `PlayAnim` hides
  `BuildingClass::PlayAnim` (call it qualified); a building type needs
  `FoundationData` and `AllowCellContent` to enter cells; the wave 10a
  world's cells are shrouded until `AltCellFlag::Mapped` is set, and
  `DrawIt`'s centre cell is `GetCoords()`, not the origin; an animation the
  code deletes stays in `AnimClass::Array`; the BuildingClass constructor
  reads `Owner->Type` unchecked and leaves entries in
  `BuildingClass::Array`, `NotifyInvalidFactory`, `NotifyInvalidAnim` and
  `TargetIndex` (no destructor yet).
- Reconciliation after the three agents finished: `DamageArea`, `Win`,
  `Lose` and `ForceEnd` became real after the trigger agent's last build,
  so its forwarders for the three house functions were turned into direct
  calls and its tests now observe the real functions (a recording `Witness`
  techno in the blast cell; the won / lost flag and `BorrowedTime`). The
  house flag is `atOnce`: PlayerWin / PlayerLose end the game at once,
  WinnerIs / LoserIs start the grace period.
- Seams at the end of the wave: 53 (43 in `src/pending/seams_execute.*`, 5
  forwarders in `seams_building.*` and 2 own BuildingClass seams,
  `SidebarClass::AddCameo` in `seams_middle.*`,
  `InputManagerClass::DoSomething`, `WWMouseClass::ShowCursor`). 20 of them
  are convertible now: 0x422B20, 0x46B050, 0x48ACE0, 0x4F9F90, 0x501400,
  0x50D6D0, 0x50DB00, 0x53A140, 0x567F70, 0x577C90, 0x578100, 0x578710,
  0x57B790, 0x581F50, 0x586AC0, 0x588AC0, 0x656580, 0x6AC5F0, 0x70D990,
  0x773030.
- Owed to the next foundation pass:
  - The guarded fields of the trigger and building code (RulesClass
    `MessageDelay` +0x14C0, `LightningDeferment` +0x1794,
    `LightningStormDuration` +0x179C, `ZoomInFactor` +0x550,
    `LaserTargetColor` +0x18A4, `ForceShieldColor` +0x18B0,
    `SpotlightMovementRadius` +0x788, `SpotlightLocationRadius` +0x78C;
    `TacticalClass::ZoomInFactor` +0xC0; `ScenarioClass::PlayerSideIndex`
    +0x34B8; HouseClass `AutoBaseBuilding` +0x1F3, `ConYards` +0x50 and the
    other building lists +0x80..+0x128, `HasCloakingRanges` +0x56F8;
    `BaseClass::Center` +0x50;
    `DisplayClass::CurrentBuildingOwnerArrayIndex`
    +0x11AC; `AnimTypeClass::ShouldUseCellDrawer` +0x35C; InfantryTypeClass
    `OccupyWeapon` +0xE04, `EliteOccupyWeapon` +0xE20;
    `WeaponTypeClass::AssaultAnim` +0x114).
  - Members: TechnoClass slot 296 (0x70D990) and slot 273 (voxel draw),
    BulletClass slot 124 `MoveTo` 0x468670, WWMouseClass slot 6
    `CaptureMouse` 0x7B9A60, `HouseClass::AllToHunt` 0x501400 (IHouse slot
    14), GadgetClass slots 11, 22, 27 (`MessageListClass::Draw`), a
    platform home for `Sleep`, a FileSystem header (`BuildingZShape`
    0x89DDBC and the palettes).
  - The outgoing event queue (0xA802C8, 0xA802D0, 0xA802D4, 0xA83A54) and
    0xA8B320 for `BuildingClass::SetRallypoint` 0x443860, then slot 311
    `Place` 0x445F80 (also HouseClass +0x164, +0x168, +0x2D4, +0x538C and
    BuildingTypeClass +0x1564, +0x1568).
- Convertible now, besides the 20 seams: `HouseClass::MakeEnemy` 0x4F9F90
  and `AllyAIHouses` 0x501640 (then `MakeAlly` 0x4F9B70 in the same step);
  `OverlayClass::Mark` 0x5FC570; LightSourceClass 0x5B1E40 (then 0x554D50,
  0x554AF0, `Activate` 0x554A60, `Deactivate` 0x554A80, 0x555150);
  `MessageListClass::Draw` 0x5D49A0; `TechnoClass::GetFireError` 0x6FC0B0;
  0x70B280 (slot 246); CellClass 0x486D90; the frontier functions the
  trigger agent listed (`TagTypeClass::TagTypeClass(char const*)` 0x5447C0,
  `TriggerTypeClass::LoadFromINIList` 0x7275D0, 0x544A70, 0x6E5B60,
  0x6E5CA0, 0x726E00, the deleting destructors 0x71FA80, 0x726950).
- Still blocked: BuildingClass slot 311 `Place` and slot 313 `Draw`
  0x43DA80 (0x754BE0, 0x458810), `MarkBaseSpacing` (?) 0x455F10,
  `BuildLaserFence` (?) 0x452DC0 (CellClass 0x486E30 <- 0x74EF10,
  0x485590), 0x457DE0; `FootClass::UpdatePathfinding` 0x4D3920 (<-
  `AStarClass::AttemptPath` 0x42D170, `FootClass::FindPath` 0x4CBBA0) and
  the locomotor `Process` bodies; `ParticleSystemClass::Update` 0x62FD60;
  `ScenarioClass::RecalcLighting` 0x53AD00 and the palette-scheme table;
  the message pump 0x5D4D50; `HouseClass::PointerExpired` 0x4FB9B0;
  `TActionClass::PrepareSaveToINI` 0x6DD300 (0x763610) and `LoadFromINI`
  0x6DD5B0 (0x6E6310, 0x6F1920, 0x763690).

## Decisions of wave 11b (2026-11-11)

Three range agents at once, each on its own files: lower (129 functions,
about 58,600 bytes, `tests/w11l_*`), middle (114, 32,265 bytes,
`tests/w11m_*`) and upper (102, 43,038 bytes, `tests/w11u_*`). Pending seams
went from 53 to 42 (27 closed by conversion, new ones opened). The ledger
stands at 9,625 converted or verified functions, 26.1% of code bytes, and
423 tests.

- Seam closure removes the forwarder and its pending marker and calls the
  member directly; tests that had installed a handler on the seam now check
  the effect (a house's PoweredUnitCenters or Edge, a real
  LightSourceClass's Activated, AllToHunt, RatioAITriggerTeam, mouse
  counts). Closed this wave include 0x422B20, 0x46B050, 0x48ACE0, 0x4F9F90,
  0x501400, 0x50D6D0, 0x50DB00, 0x50E010, 0x50E0E0, 0x53A140, 0x554A60,
  0x554A80, 0x567F70, 0x577C90, 0x578100, 0x578710, 0x57B790, 0x581F50,
  0x586AC0, 0x588AC0, 0x656580, 0x6A6300, 0x6AC5F0, 0x70D990, 0x773030,
  0x472330 and `TechnoClass::DrawObject` 0x705E00. The building draw tests
  now record `CC_Draw_Shape` 0x4AED70 through DrawObject's transforms
  (expected values by hand): flags 0x600 | 0x800, +0x2000 with a depth
  gradient, +0x4000 when depth is written; depth less 2; the light doubled
  under an air strike aimed at the building; the tint only when the centre
  cell is not shrouded.
- `AStarClass` is converted whole (FindPath, the hierarchical search, corner
  cutting and path straightening, connection blocking) with
  `FootClass::FindPath` and `UpdatePathfinding`. Quirks kept: CutCorner,
  StraightenPath and CutCorners as in the executable; UpdatePathfinding's
  uninitialised directions[0] reads as -1; a MovementZone outside 0..12
  skips the nearby-cell search. `AStarClass::Instance` has a real
  constructor, PassabilityData is a flat [1500], 0x7E8BF0 is NearbyZoneFor,
  slot 336 takes `PathFinderData const *`.
- BuildingClass: ReceiveCommand, Draw, Place, Limbo, SetRallypoint,
  AfterDestruction, BeginMode, Disappear, the occupant, laser-fence, power
  and base-spacing functions. The 18 RLE alpha blitter classes live in
  `graphics/rlealphablitters.h` (two real tinted bodies, 0x498150 and
  0x499280; the other tinted ones forward). Filling RLEBlitters[21..38] in
  `ConvertClass::AllocateBlitters` waits on w10x_convert_test lines 320 and
  375-376; the fill list is a MERGE note in convertclass.cpp.
- `Theater::Array` 0x7E1B78 is filled (0x70 bytes an entry, +0x60 a double);
  the copied extension and letter tables in objecttypeclass.cpp,
  overlaytypeclass.cpp, smudgetypeclass.cpp and imagename.cpp can read it.
  AnimTypeClass slot 40 is Load2DArt(int theater); DisplayClass slot 26 is
  DraggingInProgress and slot 33 GetToolTip.
- `CellClass::IncreaseTiberium`: the slope branch of the germinate path is
  unreachable (CanTiberiumGerminate refuses slopes); a NaN growth percentage
  refuses. `DisplayClass::ProcessClickCoords` ignores this; CoordsToCell
  takes the view corner off again while ClientToCoords does not, so with a
  nonzero ViewBounds origin the cell and leptons it reports disagree (kept).
- Open decision: the CellClass constructor 0x47BBF0 sets values that differ
  from the header defaults every test relies on (IsoTileTypeIndex 0xFFFF,
  +0x5C..+0x64 = -1, +0x10A..+0x114 = 1000, Intensity 0x10000, Visibility
  and Foggedness 0xFE, ShroudCounter 1, only the low bytes of the two
  OccupationFlags cleared). Converting it means moving the tests to
  constructed cells.
- HouseClass diplomacy and events: MakeAlly, MakeEnemy, AllToHunt,
  AllyAIHouses, DestroyAll, PointerExpired, the base and chrono-warp
  helpers. `CoordAlong` reads the facing as a signed short. The map shroud
  family (RevealArea1, Reshroud, Reveal, Overpass, the zone iterator),
  bridge ends, walls and SharedMovementZone (None when no zone fits; on a
  tie the first zone wins, so a CrusherAll pair answers Destroyer).
  LightningStorm, NukeFlash, PsyDom and LightSourceClass are converted;
  IonBlast RingIndex sums wrap in 32 bits.
- Guards added deliberately, each commented: LineTrail::UpdateAll,
  MPGameModeClass::Get and SpotlightClass::UpdateAll skip null entries (the
  original faults). LineTrail::UpdateAll frees a removed trail with operator
  delete and no destructor, as the original. The MP mode list is a function-
  local static standing for 0xABFDA0. OverlayTypeClass::CreateObject places
  at the static zero cell 0xAC1608.
- Upper: the scheme table and `ScenarioClass::RecalcLighting`, particles and
  particle systems, sidebar cameos and tabs, tactical position, trigger and
  team INI loading, `TechnoClass::GetFireError` and DrawObject,
  VoxelAnimClass::Update, the WWMouseClass cursor. Gattling threshold reads
  index the contiguous WeaponStages..RateDown run, so they stay memory-safe;
  with a null weapon type the gattling code plays no sound.
  NodeNameType::Array stands for the session member at +0x283C.
- Merge notes left in the tree: `Seam::ScenarioClass_RecalcLighting` in
  seams_execute has no caller; tests/fakes.h says Jumpjet Stop_Moving is
  unconverted; objecttypeclass.h lists 0x5FE570 and 0x5FEDE0 as unconverted;
  mpgamemodeclass.h calls CreateMPTeams pure; CellClass +0x11A is declared
  Height but is the cell's number within its tile; radioclass.h's comment on
  0x445880 is stale.
- Owed to the next foundation pass: Rules fields (BallisticScatter +0x1734,
  MindClearedSound +0x264, MindControlAttackLineFrames +0x310, PlayerScatter
  +0x17ED, CloseEnough +0x1718, PathDelay +0x1760, the DecideUnitFate and
  HandleOverload runs, lightning/dominator/ion), BuildingTypeClass
  DoubleThick +0x16B1 and TerrainPalette +0x1702, UnitTypeClass::Passive
  +0xE0C, HouseClass +0x4368, +0x54D8/+0x54DC, +0x1E4, +0x1603C/+0x16048,
  +0x5708/+0x5714, SessionClass +0x310, ScenarioClass TeamsPresent and
  AmbientTimer, AbstractClass +0x18, RadarEventClass::Kinds [16], the
  DSurface static 0x88731C, TechnoClass slots 207/208. Then:
  BuildingClass::ShouldNotBeCloaked 0x4578C0, ReceiveDamage 0x442230,
  SetOwningHouse 0x448260, the BuildingClass destructor 0x43BCF0,
  GScreenClass::Render 0x4F4480, LineTrail::Draw 0x556C00, CreateMPTeams
  0x5D6690, TeamClass 0x6EB490, the OverlayType destructor 0x5FEF30 (needs
  tests that install RulesClass).

## Decisions of wave 12a (2026-11-11)

Three agents at once, each on its own files: foundation (87 functions,
`tests/w12a_*`), units (152, 23,164 bytes, `tests/w12n_*`) and team (103,
27,114 bytes, `tests/w12t_*`). Pending seams went from 42 to 38. The ledger
stands at 9,964 converted or verified functions, 28.7% of code bytes, and
463 tests.

- The fields owed by wave 11b are declared. Rules defaults are the old guard
  fallbacks, the constructor's values in comments; AICaptureWoundedMark is a
  float. Some owed offsets were already declared under other names: Rules
  +0xB78 is OnFire's Items, +0x904/+0x910 BuildBarracks, +0x93C/+0x948
  BuildWeapons; HouseClass +0x5708/+0x5714 are Base.BaseNodes, and
  +0x1603C/+0x16048 count from the IConnectionPointContainer interface at
  +0x2C (WaypointPath is +0x16064). AbstractClass +0x18 is a void*;
  CellClass +0x11A is SubTileIndex. Every `requires` guard waiting on these
  fields is now a direct read with its test switched on; satisfied guards
  left in lightconvertclass.cpp and mapclass.cpp (AddContent ..
  OccupyHeight) can follow.
- The open decision of wave 11b is settled: the CellClass constructor
  0x47BBF0 and both destructors are converted and the executable's values
  win; tests build constructed cells (`ZeroCellStart()`, `Retire()` in
  fakes.h). PixelFX is only cleared; the zero-cell palette quirk is kept.
- More destructors are real: AnimClass, BuildingClass, VeinholeMonsterClass,
  OverlayTypeClass, the team, script, tag, trigger and AI trigger types. A
  killed animation leaves AnimClass::Array (tests check `!Alive(anim)`);
  type destructors need RulesClass::Instance; stack objects must be unlinked
  from their chains. An animation created while Game::IsActive must be
  limboed before DropAnims.
- The Limbo chain (Techno, Foot, Infantry, Radio), ChronoWarpTo for Foot and
  Infantry, TechnoClass::ReceiveCommand, BuildingClass::SetOwningHouse,
  UpdateCloak and ShouldNotBeCloaked, the capture manager's DecideUnitFate
  and HandleOverload, PsyDom::Fire, ChronoScreenEffect,
  ScenarioClass::UpdateLighting, the zone flood and threat functions and
  VeinholeMonsterClass whole. FootClass::Limbo is pure with a definition.
  SetOwningHouse frees the Reestablish entries the original leaks.
- Guards added deliberately, each commented: a negative capture range
  catches nothing; a null capture manager, a null radar Snapshot, a null
  CloakMask, a null Type or Owner in a destructor, a null surface, ABuffer
  or TacticalClass in LineTrail::Draw, a null sender in NotifyUnlink and an
  InfantryClass::Limbo without a locomotor are skipped. Step_ChangeTeam with
  an index out of range builds no team and only releases the members (the
  original reads past TeamTypeClass::Array).
- Quirks kept: PsyDom::Fire damages in LightningStorm::Owner's name; the
  cloak radius dead store and the cloak mask never unlocked; SetOwningHouse
  sets CloakRadius 1 and asks IsControlledByCurrentPlayer twice;
  DrawBlendedLine_AZ without a ZBuffer returns false and leaves the surface
  locked; SetPlaceBeaconMode toggles from RepairMode; SpreadTiberium
  compares OverlayData with the ore's index / 2; FireLaser sets
  RearmTimer.Clock to coords.Y; CenterMap leaves out a (0,0,0) farthest and
  divides by n-1 when all objects share a spot;
  CellClass::UpdateCellLighting counts PsyDom status 5 as active; the
  priority queue insert stops on !(parent > key), as fcomp with NaN;
  CalcCenter treats a best distance of 0 as none; Regroup counts members
  still under way; the TagTypeClass destructor only queues its tags.
- Signatures: DrawBlendedLine_AZ and DrawALinkTo are statics (the first
  takes the surface as a parameter, the second never reads ECX);
  RemovePassenger returns void; CanBePermaMindControlled drops the null-this
  check. TrackHash is a host function for 0x6558B0; VoxelDefaultMatrix is
  the global 0xB44318. RLEBlitters[21..38] are filled in AllocateBlitters.
  Surface slot 12 is DrawLine; TechnoClass slots 207/208 have bodies and
  FootClass overrides them.
- 0x4AE4C0 ScenarioClass::UpdateCellLighting is convertible but stays a
  seam: closing it sends every RecalcLighting test (about ten handler sites)
  into a cell walk over null CellItems. Those tests need a map first.
- Units: a locomotor stays concrete by not declaring its unconverted big
  slots, so the base body answers meanwhile. 0x4B4D70 is the locomotors' own
  copy of GetTimeLeft. TClassFactory is one template on GameNew with
  explicit, marked instantiations. 0x662240 (Rocket Pitch_To_Destination) is
  not in the ledger and is converted without a marker. A garbage timer word
  that is a deterministic stack value is reproduced; one never set leaves
  the field alone. An empty mirage list gives no disguise (the original
  reads Items[-1]). Rocket Draw_Matrix bit 0x20 compares a double with a
  float and, under the 53-bit round-toward-zero x87 model, matches only for
  inf or NaN; a 24-bit game FPU would differ.
- Team: 0x6F1320 is the tail of TeamTypeClass::LoadFromINI, the real
  CanRecruitUnit is 0x6F1E20; 0x691B30 ScriptTypeClass::SaveToINIList is an
  empty function. TeamClass::SpawnCell holds objects as well as cells
  (AbstractClass*). Script action handlers are TeamClass::Step_<Action>. The
  TechnoClass constructor sets RecruitableB; HouseClass::IsAlliedWith is
  directional.
- Owed to the next pass: Rules TunnelSpeed +0x20, DigSound +0x174,
  HarvesterLoadRate +0x1520, InfantryBlinkDisguiseTime +0x1014,
  GuardAreaTargetingDelay +0xE04, SuspendDelay, UseMinDefenseRule,
  MinimumAIDefensiveTeams, the double +0x1150; BulletTypeClass Scalable
  +0x2EC; WeaponTypeClass DisguiseFakeBlinkTime +0x13C; HouseClass +0x1F1;
  Scenario IgnoreGlobalAITriggers; DSurface::WindowBounds 0x886FB0. Then
  BuildingClass::ReceiveDamage 0x442230 (needs 0x701900 and 0x708080), the
  locomotor bodies (Hover, Jumpjet, Mech, Walk, Drive, Ship, DropPod,
  Teleport, Rocket Process 0x6622C0, Fly slots 9-11, 16-18, 37), the ten
  UnitClass functions left, the InfantryClass constructor 0x517A50 and the
  remaining seams_execute forwarders.

## Decisions of wave 12b (2026-11-12)

Three range agents at once, each on its own files: lower (91 functions,
25,866 bytes, `tests/w12l_*`), middle (122, 27,266 bytes, `tests/w12m_*`)
and upper (102, 54,464 bytes, `tests/w12u_*`). Pending seams went from 38 to
37. The ledger stands at 10,283 converted or verified functions, 31.8% of
code bytes, and 527 tests.

- Damage: `TechnoClass::ReceiveDamage` 0x701900, `BaseIsAttacked`,
  `FireDeathWeapon` and `BuildingClass::ReceiveDamage` 0x442230 are real.
  The building collects its radio contacts before the techno body runs,
  because the NowDead path unlinks every contact and the C4 and NotifyLeave
  handling depends on that order. The DirStruct padding is written as 0 (the
  original leaves a stale stack word); the local vector's Clear and
  SetCapacity are omitted (memory only). Tests that call the real
  ObjectClass::ReceiveDamage on a building set CanC4: with it false any hit,
  a repair included, deals at least 1.
- Locomotors: Drive and Ship share one set of templates and track tables in
  `locomotion/drivetrack.h` (the track data read from the executable's
  bytes); DropPod is whole; Jumpjet is whole but Process_Crashing 0x54CA90;
  Walk has Process, Move_To, Force_Immediate_Destination and Is_Moving_Here
  (Movement_AI 0x75AEC0 and Set_Head_To_Coord 0x75C240 wait). Jumpjet
  cruising with TurnRate 0 takes the near branch, a deliberate change that
  avoids a divide by zero. TryAssignJumpjet followed by Jumpjet_OccupyCell
  on the same held cell clears it again (0x4E00B0, kept).
- Rules defaults behind `requires` guards are the Rules constructor's values
  (0x661EC0, 0x665650). Upper left AISuperDefenseDistance, the
  BaseDefenseCounts, AIExtraRefineries and AISlaveMinerNumber undeclared on
  purpose: declaring them switches on guarded code whose tests read null
  lists, so the next pass declares them together with those tests.
- Interfaces and slots: UnitClass's +0x08 interface handler (0x746100) is
  modelled as the virtual `ObjectClass::Receive_Notice` returning false.
  Slot 238 Destroyed is pure in the executable (entry the return-zero stub
  0x4C9150) and not declared on TechnoClass; callers reach it through one
  seam per kind (0x44D760, 0x4D98C0). `BuildingClass::Destory` slot 315 is
  pure with a recorder in fakes.h. InfantryTypeClass::Size() is the slot and
  hides the field TechnoTypeClass::Size.
- Deliberate changes, each commented: UpdateAnimations writes nothing
  through a null Special anim; the bunker's and infantry's null-locomotor
  cases take their observable result; a null weapon slot is no weapon;
  `TechnoClass::See` treats LeptonsPerSightIncrease 0 as no height step (the
  original divides by it); ReadyToNextMission treats a null locomotor as
  standing still; SlaveManagerClass::Load frees the node on a failed read
  (the original leaks it) and guards its swizzle loop; TemporalClass::Update
  skips ClearBunker on a null bunker; SideClass::Load fails a read safely;
  EMPulseClass's destructor checks for -1 and DeleteAll drops null entries.
- Quirks kept: FogCell's list replace; DrawOverlay stores ViewBounds in
  InViewportRect, gives slopes above 4 no depth shape and BridgeDrawMark 0;
  UpdateAnimations compares a superweapon kind with an index; the GetFLH
  base argument is ignored; GetRealFacing uses the low word;
  ToggleDisplayMode keeps its `&&` on the shell path; the slave manager's
  respawn timer loses StartTime and TimeLeft; TemporalClass::Update calls
  EnterIdleMode twice.
- Placement: `ScenarioClass::ToggleDisplayMode` 0x6842F0 is a static next to
  LockUserInput; the movie functions live in `movie/movie.h`; pointer-type
  vector claims without a home class in `mapseed/mapseedvectors.cpp`;
  `EMPulseClass::Array` in empulseclass.cpp; TerrainClass::TiberiumPalette
  is a global; Surface slots 3, 17 and 18 sit in the base class with
  return-0 defaults and the XSurface copies are real copies. The weapon and
  warhead type destructors wait: they free announce lists that are shared.
- Merge notes: tests/fakes.h still says Jumpjet Process and Move_To are
  unconverted; objectclass.h still calls BuildingClass::ReceiveDamage pure;
  `Unsorted::TacticalActive` 0xA8E378 sits in movie.h until a shared header
  has it; HouseClass::IonSensitivesShouldBeOffline is a stub returning
  false, so Jumpjet's ion-storm crash path is untested.
- Owed to the next pass: Rules +0x48 DeployDir, +0x5A8..+0x5B0 drop pod,
  +0x14F8..+0x1500 survivor divisors, +0x70C GenericClick, +0x6C8, +0x404,
  +0x408, +0x16D8; BuildingTypeClass Gdi/Nod/YuriBarracks +0x16E4..+0x16E6
  and AIBuildThis +0x1705; SuperWeaponTypeClass +0xEC, +0xEE, +0xF0;
  BulletTypeClass::Inaccurate +0x2A2; InfantryTypeClass C4 +0xEC2 and
  UseOwnName +0xECA; DSurface::Sidebar 0x887300; Drawing::RenderWidth and
  RenderHeight; TechnoClass slots 192, 266, 278, 283, 323, 324, 343,
  `ObjectClass::SpawnParachuted` slot 58, FootClass slot 26. Then
  `GScreenClass::Render` 0x4F4480, `TechnoClass::Fire` 0x6FDD50, DrawVoxel
  0x706640, DrawExtraInfo 0x70AA60, GreatestThreat 0x6F8DF0,
  `Game::PlayMovie` 0x5BED40, the MixFileClass constructor 0x5B3C20,
  `BuildingClass::Destory` 0x4415F0, UnitClass 0x7447B0, 0x73FD50, 0x7404B0,
  0x73B140, 0x73C5F0 and InfantryClass::Fire 0x51DF60.

## Decisions of wave 13a (2026-11-12)

Three agents at once, each on its own files: foundation (116 functions,
50,866 bytes, `tests/w13a_*`), flight (97, 26,530 bytes, `tests/w13f_*`) and
surface (147, 37,554 bytes, `tests/w13s_*`). Pending seams went from 37 to
42. The ledger stands at 10,643 converted or verified functions, 35.1% of
code bytes, and 565 tests.

- Weapons: `TechnoClass::Fire` 0x6FDD50 is real with GetROF, the EBolt,
  RadBeam, rad eruption and railgun firing, lead aim, high arc and draining;
  `InfantryClass::Fire` and `AircraftClass::Fire` follow it.
  AircraftClass::Fire on a straight shot with no locomotor does not rescale
  the speed (the game raises a COM error there); ROT 1 always uses weapon
  0's Speed and the shroud test asks one corner twice (kept); a kamikaze is
  removed even when no shot was made, but not on the paratrooper road.
- Destruction: `BuildingClass::Destory` 0x4415F0 with EjectSurvivors and
  GetCrewCount; the Destroyed bodies 0x44D760 / 0x4D98C0; the WeaponType and
  WarheadType destructors. A test building must be back in limbo before it
  is destroyed, because ~BuildingClass Limbo()s it.
- The mouse: TechnoClass, FootClass and UnitClass MouseOverCell and
  MouseOverObject, CanDeploySlashUnload and the tunnel-mouth checks are
  real. `UnitClass::AssignDestination_7447B0` (6,215 bytes) is converted
  from the disassembly, because the pseudocode's NearByLocation arguments
  are off by one push; its nearThere zone quirk is kept. Tracked units need
  GroundType Clear Cost[1] set for NearByLocation in tests.
- MIX files: the MixFileClass constructor with BlowStraw, PKStraw,
  RandomStraw, HashRandom and the BlowfishEngine. The Blowfish COM class is
  not registered by the platform, so its COM errors are no-ops (MERGE); the
  constructor clears the dangling PKStraw reader; a negative MIX count
  answers null. HRESULT is a 64-bit `long` on the host: tests check
  `static_cast<int>(r) >= 0`. PKey Encrypt / Decrypt and Game::ShutDown are
  seams; ArchiveKey 0x886980 is a PKey whose fill waits.
- Surfaces: DSurface derives from XSurface over a DirectDraw shim
  (`platform/ddraw.*`); its Lock, Unlock, copies, fills and line slots are
  real, slot 15 DrawSubtractiveLine_AZ 0x4BC750 still answers XSurface's
  body (it needs the falloff table 0x8A0980). ChronoScreenEffect::Start
  makes a real DSurface through GameNew. The menu shell lives in
  `src/shell/` (MSAnim family, MSFont); GaugeClass, TriColorGaugeClass and
  CCToolTip are real; OwnerDraw's drawing helpers are in
  `ui/ownerdrawpaint.cpp`, its HWND / Dictionary functions wait for Win32
  shims. CharToOem is modelled as the identity.
- Flight: AircraftClass missions, landing and docking, cargo and
  paratroopers, INI and the destructor; AircraftTypeClass; SpawnManagerClass
  Update, Load and Save; the TClassFactory_Make trait supplies constructor
  arguments. Fly Process, Move_To and the draw matrices; Drive and Ship
  Draw_Matrix; Hover Move_To; Mech Process; Teleport Move_To.
  Sloped_Draw_Matrix is the shared body. Fly Stop_Moving 0x4CCFD0 is
  converted and tested but held back until FootClass declares slot 340 (the
  body is saved in `re/briefs/w13f_stop_moving_saved.txt`).
- Deliberate guards, each commented: null DirectDraw or surface, null
  ABuffer, null MS shape, PCX with null Others, MSFont with a null shape or
  text, a null font or zero width in the OwnerDraw helpers; a null object or
  weapon slot in the techno code; a missing locomotor gives a fixed answer
  (not moving, length kept); a null passenger or aircraft team in Unload
  ends the step; the spy plane with a null weapon type takes no picture.
- Quirks kept: the RGB alpha quirk and the lock left held without a ZBuffer;
  GaugeClass::DrawThumb clamps to X even when vertical;
  TriColorGaugeClass::Draw's off-by-one bands; ControlClass::Action always
  gets modifier 0; Stop_Moving sets the destination twice; Nearby_Dock_Spot
  leaves its 1x1 result unchecked; the spy plane with no target queues
  Retreat, then SpyplaneOverfly. GaugeClass's constructor compares its
  inlined SetMaximum against 0, not the uninitialised field.
- Merge notes: LoadWholeFileEx(Wstring) is declared in shell/msanim.h until
  file/filesystem.h takes it; DSurface::Hidden, WindowedMode, IsFocused,
  RenderWidth/Height and the colour-shift getters have homes elsewhere
  (drawing/drawing.h, GameOptionsClass); the ScreenSurface namespace in
  convertclass.h can go once its users name DSurface::Primary/Alternate;
  CCToolTip::SidebarDirty 0x884B8E belongs to SidebarClass; WaveClass::Array
  is defined by value until initializers.py generates it; technoclass.h:477
  still calls 0x415EE0 unconverted; AircraftClass::TryNearestDockBuilding is
  non-virtual until slot 330 is declared.
- Owed to the next pass: FootClass slots 136, 311, 330 and 340 (then Fly
  Stop_Moving back in); TechnoClass vt_entry_304's first parameter is a
  pointer; Rules ParadropRadius +0x54C, AircraftFogReveal +0xF4, ChuteSound
  +0x71C, LandingSearchRange, SpyPlaneCamera +0x280, SpyPlaneCameraFrames
  +0x290, AttackingAircraftSightRange +0x18; InfantryTypeClass::Civilian
  +0xEC1. Then DrawSubtractiveLine_AZ 0x4BC750, UnitClass DrawAsSHP
  0x73C5F0, the FootClass / TechnoClass slot bodies 0x4D4B20, 0x4D9C60,
  0x4DDF90, 0x6F64A0, 0x6FB740, 0x70B570, ForceCreate 0x4DF510, the Fly
  Landing_Step, Update_Flight and Fly_Toward, Hover Path_Step and
  Head_To_Next_Cell, Mech Movement_AI, Teleport Find_Destination, Rocket
  Process 0x6622C0, Jumpjet Process_Crashing 0x54CA90, the rest of
  WaveClass, ListClass with DropListClass and CheckListClass,
  GScreenClass::Render 0x4F4480.

## Decisions of wave 13b (2026-11-13)

Three range agents at once, each on its own files: lower (108 functions,
27,043 bytes, `tests/w13l_*`), middle (21, about 42,047 bytes,
`tests/w13m_*`) and upper (101, 57,087 bytes, `tests/w13u_*`). Pending seams
went from 42 to 28. The ledger stands at 10,872 converted or verified
functions, 38.8% of code bytes, and 632 tests.

- Locomotors: Fly Update_Flight, Landing_Step and Fly_Toward; Hover Process,
  Steer, Path_Step and Head_To_Next_Cell; Jumpjet Process_Crashing; Mech and
  Walk Movement_AI; Walk Set_Head_To_Coord; Rocket Process; Teleport
  Process, Find_Destination, Clear_Landing and Settle_At;
  `MapClass::PickCellOnEdge`. Fly Stop_Moving is back in now that FootClass
  declares slot 340. Drive and Ship Process wait for their callees 0x4B0F20
  / 0x4B2630 and 0x6A05F0 / 0x6A1C80.
- Foot and friends: FootClass slots 136 Mission_AreaGuard, 311, 330
  TryNearestDockBuilding and 340 IsLandZoneClear, the Foot missions and
  ReceiveCommand; BombClass::Detonate, BitText::DrawText, Draw_Box,
  DisplayClass::GetToolTip, part of GDlgSupp and the vector instantiations
  (DynamicVectorClass::operator= from 0x524F20, the (int, T*) constructor
  0x477DB0, the VectorClass copy constructor 0x477B60).
- Techno and unit: DrawHealthBar, DrawVeterancyPips, the tilt slot 0x70B570
  (checked against a Python model), UpdateCloak, the auto-target pair,
  Look_For_Target, the iron-curtain and airstrike tints, ScanForTiberium,
  GetGuardRange and GetWeaponRange; UnitClass ReceiveCommand, DrawAsSHP,
  TryCrushCell, the gunner pair, IsDisguisedAs, SetOwningHouse and its
  mission slots. WaveClass is whole but Load 0x75F650 and 0x7632D0;
  SuperClass::ClickFire, TabClass::Activate, Read_PCX_File, PKey Encrypt /
  Decrypt, ProgressScreenClass, the TiberiumClass spread and growth set-up,
  GetTooltipStringLabel (its tables extracted by script) and the Wstring
  operator+ family.
- Rules: the fields the guards waited for are declared with YRpp names and
  the constructor 0x665650's values (ImpactWater/LandSound,
  ChronoIn/OutSound, the Hover and Chrono fields, IvanDamage, GuardModeStray
  and the 13a set); the guards are direct reads. LandingSearchRange fixes a
  latent bug: the old guard tested `unknown_int_1478`, so it always fell
  back. BlockagePathDelay +0x1768 stays undeclared: the constructor stores
  60, the lower guards and w13l_footdestination_test assume 0. Existing
  Rules defaults that differ from the constructor (PathDelay) are audited
  when 0x665650 is converted.
- Deliberate changes, each commented: null guards in
  InfantryTypeClass::ComputeCRC, both GreatestThreat bodies,
  AircraftClass::MouseOverObject, FootClass::CanBeSold, GetImage,
  vt_entry_304, MakeDefaultGlyph, Draw_Box, TerrainClass::Ignite and the
  Teleport parasite; a null locomotor counts as not moving; ReceiveDamage
  skips SetTarget for a non-techno attacker; a ChronoDistanceFactor of 0
  leaves the teleport timer at 0; BombListClass::Update deletes bombs with
  no target. The gunner, tint, crumble and ReceiveCommand timers do not
  reproduce the uninitialised stack Clock word.
- Quirks kept: Math::sqrt's under-root quirk; ScanForTiberium checks the
  ring corners twice; Mission_Retreat compares against the zero cell; the
  dead Team/Whiner branch; Sell's unused cost calls; Hover Process answers 7
  when dead, in limbo or falling and still takes the frame's step, ignores
  SameXY and asks for a next cell in cell (0,0); Teleport Process always
  answers false and runs SetLocation twice; SetOwningHouse ignores announce.
- Placement and modelling: the planning helpers are free functions in
  namespace `Planning`; ProgressScreenClass follows YRpp's layout with +0x48
  one double and the vtable at field_0; each Wstring operator+ member / free
  pair is one definition carrying both markers; TypeList is a
  DynamicVectorClass; GDlgSupp tables are namespace globals;
  SendDlgItemMessage is SendMessage of GetDlgItem; TiberiumClass blocks use
  `::operator new/delete`.
- Test rules: the FootClass constructor sets FrozenStill, so
  moving-locomotor tests clear it; an object a converted body Submits to a
  display layer is Removed before it dies; ClickFire launches only a charged
  weapon or a PostClick one; tests that reach GetGuardRange override the
  slot.
- Owed to the next pass: BlockagePathDelay (fix the lower fallback 0 to 60
  first), BombTickingSound +0x20C and BombAttachSound +0x210,
  CanPassiveAquire +0xD99, HouseClass::IsTiberiumShort +0x242; typed
  ObjectClass vt_entry_1B0; COM shims for Game::ShutDown; the local
  RadioCommand constants in footslots.cpp, unitslots13.cpp and
  buildingreceive.cpp folded into the enum (the central pass added YRpp's
  14, 17, 18, 20, 21, 35 and 36; buildingreceive.cpp still uses older names
  for some of them); the stale comments in fakes.h, footclass.h and
  technoclass.h. Then Drive and Ship Process with their callees,
  SpotlightClass::Draw, PlayMovie, Message_Pump, 0x560BF0,
  GScreenClass::Render 0x4F4480, the Bomb constructor, destructor and Plant,
  Bullet Explode / NukeMaker / Shrapnel, Foot slot 81, ListClass with
  DropListClass and CheckListClass, the rest of GDlgSupp,
  UnitClass::Mission_Guard 0x740810, GreatestThreat 0x6F8DF0, DrawVoxel
  0x706640, SelectClass::Action 0x6AAD00, DrawSubtractiveLine_AZ 0x4BC750,
  UnitClass::ReceiveDamage 0x737C90, the Warhead / Weapon / Tiberium INI
  constructors once Array is merged into a real vector, and a decision on
  giving tests a RulesClass::Instance for ~UnitTypeClass.

## Decisions of wave 14a (2026-11-13)

Three subsystem agents at once, each on its own files: foundation (70
functions, 36,556 bytes, `tests/w14a_*`), vehicle (41, about 53,600 bytes,
`tests/w14v_*`) and dialog (132, 29,625 bytes, `tests/w14d_*`). Pending
seams went from 28 to 37. The ledger stands at 11,117 converted or verified
functions, 42.3% of code bytes, and 667 tests.

- Foundation: the RulesClass constructor 0x665650; the Warhead, Weapon and
  Tiberium constructors with FindOrAllocate; ~UnitTypeClass 0x748190;
  UnitClass::Mission_Guard; FootClass vt_entry_1B0; Game::ShutDown;
  ObjectClass::Update; GScreenClass::Render; TacticalClass constructor and
  Update; the tooltip chain; the XMP, PKey, Base64 and pipe routines with
  INIClass::ReadUUBlock and GetPKey; the Reinforcements functions; the eight
  MapClass bridge-demolition functions; BuildingClass::Mission_Construction.
- Vehicle: Drive and Ship Process, Drive_Along_Track, Start_Next_Track and
  Give_Up_Move on one Hull template with shared track tables in
  `locomotion/drivetrack.h`; BulletClass Update, DrawIt, ShouldExplode,
  Explode, Detonate, Shrapnel, NukeMaker and the life cycle; BulletTypeClass
  INI, CRC, Load, Save and FindOrAllocate; the Bomb constructor, destructor,
  Plant, Save and Load.
- Dialog: SessionClass nodes and the side, colour, start and team pickers;
  ListClass, CheckListClass, SliderClass and LoadOptionsClass;
  SpotlightClass with its eight blend routines; DrawSubtractiveLine_AZ; the
  window and input helpers. ListClass keeps YRpp names where its slot names
  do not match; its items are a WideChar vector; MovieHandle is abstract
  with FakeMovieHandle in tests; Win32 shims answer "no window";
  ClipDepthLine is shared by DrawDepthLine and 0x4BC750.
- Modelling: Pipe::End is not pure, and Base64Pipe and BufferPipe are their
  own classes; GetPKey zero-fills its buffer; the ArchiveKey fill lives in
  Game::InitEncryptionKeys; the TacticalClass constructor sets Instance; a
  Reinforcements namespace stands in for the free __fastcall functions; the
  _com_ptr_t instantiations 0x45A050 and 0x45A160 are inline.
  GetVoxelDefaultMatrix 0x754BE0 takes no arguments, so DrawIt was converted
  from the disassembly. BulletTypeClass::ComputeCRC skips the
  ObjectTypeClass part and FindOrAllocateIndex treats only "<none>" as none.
- Deliberate changes, each commented: the view's field_D7C write with no
  TacticalClass; a bridge head with no owner cell; an empty BridgeExplosions
  list (the jitter is still drawn); a null InputManagerClass in
  UI::FocusOnWindow; a failed GetClientRect leaves the origin at 0; the
  falloff index is clamped and a null ABuffer handled in
  DrawSubtractiveLine_AZ; DrawRadialIndicator with no TacticalClass or Temp
  surface. ChronoIn treats a missing teleporter like one without IPiggyback.
- Quirks kept: ReadUUBlock's block quirk; DestroyWoodBridgeAt calls the
  concrete CollapseBridgeNear 0x576770; a SpawnDelay of 0 divides by zero;
  cluster 0; Detonate fires the nuke only when allocation fails; a Shrapnel
  count of 0 hits every enemy and rings stop at 11; the BombList Load count;
  Table655's mask and Table556's green width; func_3C; the subtractive
  line's swap and doubled column step; radial lines use the unadjusted
  colour; GetResource passes only the low word of the name; CB_ERR and
  LB_ERR count as 0xFFFFFFFF items to delete.
- Test rules: test bullets are `TypedFakeBullet`, since the destructor reads
  Type; tests that make a bomb set RulesClass::Instance first, since the
  constructor reads BombTickingSound; flight tests use a `Round` subclass
  that calls ObjectClass::GetHeight; trigger tests use W14a::TeamProbe from
  `tests/w14a_teamprobe.h`; random-dependent values are replayed from a
  captured Randomizer twin; bridge tests lay a low section of the other kind
  under the hit cell. The vehicle agent edited ten older tests for the
  bullet and bomb changes.
- Owed to the next pass: CollectCrate 0x481A00 (41 callees); DrawVoxel
  0x706640 and BulletClass::DrawVoxel 0x46B0C0, both waiting for the voxel
  library 0x753C70 and its neighbours; 0x4F4780 UpdatePrimarySurface and its
  Win32 shims; GreatestThreat 0x6F8DF0; 0x560BF0; PlayMovie 0x5BED40 with
  0x5BF390; Message_Pump 0x5D4D50; DropListClass after EditClass 0x4C2FC0;
  PreviewClass; the BulletTypeClass destructor 0x46C890;
  ObjectTypeClass::LoadFromINI 0x5F92D0 with Load 0x5F9720 and Save
  0x5F9950; CCINIClass::INI_Art 0x887180; MapClass ScreenShakeX and
  ScreenShakeY.

## Decisions of wave 14b (2026-11-14)

Three range agents at once, each on its own files: lower (114 functions,
29,102 bytes, `tests/w14l_*`), middle (117, 37,832 bytes, `tests/w14m_*`)
and upper (123, 58,996 bytes, `tests/w14u_*`). Pending seams went from 37 to
22. The ledger stands at 11,468 converted or verified functions, 45.8% of
code bytes, and 738 tests.

- Lower: CellClass::CollectCrate; BulletClass::DrawVoxel; GScreenClass
  UpdatePrimarySurface and vt_entry_44; AirstrikeClass; EditClass,
  DropListClass and ColorListClass; BitFont loading and the spaced measures;
  NeuronClass and BrainClass; the CopyProtection launcher checks and
  CDDriveManagerClass::GetCDNumber; Fade_Palette_To and Set_Palette;
  BuildingTypeClass::ComputeCRC; FactoryClass Update, Load, Save and CRC;
  the AnimType, Campaign, AlphaShape and DiskLaser life cycles;
  BuildingClass mouse, dock, FLH, flash and radar slots.
- Middle: ObjectTypeClass LoadFromINI, LoadVoxel, Load and Save in
  `types/objecttypeload.cpp`; InputManagerClass and Message_Pump; the homing
  step 0x5B20F0 with the DirStruct helpers; MapClass One_Time, Init_Clear,
  the pathfinding set-up, PlaceRandomCrate, the bridge restore functions and
  IsLinkedBridgeDestroyed; the HouseClass IHouse bodies, superweapon
  targeting, power and vehicle choice; MapSeedClass; MissionClass::Update;
  OverlayClass and OverlayTypeClass drawing and saves; MapClass ScreenShakeX
  +0x04 and ScreenShakeY +0x08.
- Upper: TechnoClass GreatestThreat, DrawVoxel with RenderVoxel and
  DrawCachedVoxel, DrawPipScalePips and ImbueLocomotor; the voxel library
  (VoxelDraw, VoxLib, VoxelPalette, the span blitters 0x7DF7C0 to 0x7DFD00,
  VoxelCachePool); the RulesClass readers with Read_AudioVisual and
  LoadTypesFromINI; SidebarClass Activate, InitGUI and the layout;
  RadarClass and PowerClass InitGUI; the OwnerDraw frame, layout predicates
  and text-reveal classifiers; ScenarioClass PauseGame and ResumeGame; the
  RadBeam and SwizzlePointerClass vectors; TerrainTypeClass constructor;
  UnitClass slot 193 and Mission_AreaGuard.
- Modelling: GScreenClass slots are plain MapClass members and the shared
  stubs 0x40D230 / 0x40D240 are marked as GScreenClass's; the IHouse and
  IPublicHouse copies share one body with a BSTR shim; INI_Art is defined in
  cciniclass; AcceleratorTracker and the user32 shims sit in
  `inputmanagerclass.h`; registry and kernel-object calls go through
  `platform/registry.h`; the layout predicates and text-reveal classifiers
  are dialog and control ID lists (every comparison is equality); extra
  lights are ints in thousandths; SwizzlePointerClass equality compares the
  ID only; BuildingTypeClass VoxelBarrelFile is 0x14 bytes, not YRpp's 0x1C
  (the CRC reads a double at +0x1728); BrainClass's "constructor" 0x43A600
  is its destructor; 0x65B2F0 is RadSiteClass's destructor, misnamed in the
  ledger.
- Deliberate changes, each commented: ImbueLocomotor's COM raise paths
  return early; cargo pip rows are bounded; a null SpawnManager counts as
  none docked; a NaN cost in UnitClass slot 193 is impassable; PauseGame and
  ResumeGame pass over a null PausedLevels; PickIonCannonTarget guards the
  enemy index; null guards in Init_Clear, FireAtEnemy, DrawAll,
  MakeConnectionTable and the FadeLevels; BitFont::LoadInternalData
  allocates `sizeof(InternalData)` (host pointers are wider).
- Quirks kept: NeuronClass::Size answers 0x38; ColorListClass falls back to
  the line index for SelectColor 0, passes corner-like values to DrawRect in
  style 2 and removes two colours in RemoveItem(text); a short "FoNt" ranges
  read leaks; the spaced measures leave CharSpacing at 1; EventClass
  AddressChange keeps 4 node bytes; Get loops forever on key 0; the
  FindFreePlanningPath and IsLinkedBridgeDestroyed compares; the bridge
  restore rect's +1 overshoot; the GetSizeMax HRESULT sign; Fire_GenMutator
  and Fire_PsyDom return nothing.
- Test rules: aircraft explosion tests set Game::IsActive or Unlimbo fails;
  BuildingClass::Flash needs a ColorScheme; CollectCrate tests use
  W14m::CrateProbe (`tests/w14m_crateprobe.h`); test SuperClass objects are
  value-initialised; the HouseTypeClass destructor does not leave Array, so
  tests remove the type; a target taken by a locomotor warhead with no COM
  class registered is only frozen (the central pass closed 0x710000 that way
  in w14v_detonate_test). All `requires` guards in the middle range's files
  are direct reads now.
- Owed to the next pass: 0x560BF0 (about a dozen unconverted callees);
  PlayMovie 0x5BED40 with 0x5BF390 and the Bink / VQA player; Peek_Message
  0x53E770 (after 0x408EE0 and 0x409030); the LoadOptionsClass slots
  0x559D60, 0x559E40 and 0x559ED0 (ScenarioClass Load / Save first);
  0x5DA720 (WinsockInterfaceClass) and 0x55F1E0 (IPXManagerClass);
  Create_Air_Reinforcement 0x65E850; InfantryTypeClass::FindOrAllocate
  0x524CB0 with its constructor 0x5236A0; BuildingTypeClass::FindOrAllocate
  0x4653C0; 0x4A66D0; WarheadTypeClass::LoadFromINI 0x75D3A0;
  RTacticalClass::Action 0x6539D0; TacticalClass::Render 0x6D3D10;
  SuperClass::Launch 0x6CC390; TabClass::Draw 0x6D0A20; SelectClass::Action
  0x6AAD00; RadarClass 0x6547C0; the fields HouseClass::CollectedCrates
  +0x4B70, ScenarioClass::PickedUpAnyCrate +0x34BE,
  InfantryTypeClass::OccupyPip +0xE00 and TechnoClass::ClickedMission (slot
  222); the AircraftType, BitFont and RadSite destructors (tests that build
  those objects bare); OverlayClass::Mark 0x5FC570; UnitClass ReceiveDamage
  0x737C90 and TryToDeploy 0x7393C0; Read_General, Read_CombatDamage and
  Read_AI.

## Decisions of wave 15a (2026-11-14)

Three subsystem agents at once, each on its own files: foundation (153
functions, 85 of them real and 68 vector claims, 27,023 bytes,
`tests/w15a_*`), rules (195, 67,808 bytes, `tests/w15r_*`) and render (78,
28,712 bytes, `tests/w15g_*`). Pending seams went from 22 to 28. The ledger
stands at 11,893 converted or verified functions, 49.4% of code bytes, and
778 tests.

- Foundation: SuperClass::Launch 0x6CC390 (6,835 bytes) with Create_Paradrop
  and Create_Air_Reinforcement; Game::ChangeVideoMode 0x560BF0; Peek_Message
  with the SessionIpb recorder and the audio buffer cursor; the multiplayer
  debug display with IPXManagerClass; WinsockInterfaceClass close and
  destructor; the LoadOptionsClass slots and SavegameInformation (0x3F4
  bytes, YRpp layout); UI BeginDialog, EndDialog and the status dialog;
  TechnoClass and BuildingClass click actions and voices; EvadeClass::Do;
  the BitFont and RadSite destructors; the ObjectClass stub slots;
  IndexClass Search_For_Node; every vector instantiation `tools/vectors.py`
  could claim.
- Rules: RulesClass Read_General (18,793 bytes), Read_CombatDamage, Read_AI,
  Read_CrateRules, Read_Sides and Read_Movies with the TypeList readers;
  about forty INIClass Read / Write helpers; the TechnoType, InfantryType,
  BuildingType, AircraftType, UnitType, HouseType, VoxelAnimType,
  TerrainType, ParticleType, ParticleSystemType, WarheadType and WeaponType
  constructors, destructors, LoadFromINI, Load and Save that were on the
  frontier.
- Render: SidebarClass Draw and BlitSidebar, TabClass Draw with the tab
  data, SelectClass::Action; PowerClass Draw and Update; the radar picture
  maker 0x6547C0, RTacticalClass::Action and the radar state;
  OverlayClass::Mark; the AlphaShape drawing; EBolt and LaserDraw DrawAll /
  DeleteAll; the TacticalClass scroll, view and band scan functions; the
  dirty-area vectors.
- Modelling: the list save / load loops live in `types/savedlists.h`
  (TypeList is not modelled; its markers sit on DynamicVectorClass
  instantiations, the stack-word reuse is `SavedLists::Reader`); every
  derived type Load runs its no-init constructor after the base Load, now
  also in the ParticleType, TerrainType, OverlayType and AnimType Loads;
  TechnoTypeClass and its descendants have no Pack_Image yet, so their own
  fields do not travel in a saved image (MERGE); 0x884B8C, 0x884B8D and
  0x884B8F alias Map+0x53A4, +0x53A5 and +0x53A7 (MERGE); YRpp's PowerOutput
  and PowerDrain names are swapped against what the fields hold; the radar
  scale is chopped x87 arithmetic through `fpu.h`; 0x559E7B is the tail of
  0x559E40 and carries a second marker; Savegame_Magic and hInstance are
  written in `game/globals.cpp`.
- Deliberate changes, each commented: GetFileEntry answers false for a null
  find record and cuts Filename at 31 characters (the original's strcpy runs
  into TechLevel); UI::EndDialog and StatusDialogProc skip a missing input
  manager; the unwritten WM_INITDIALOG word is 0; out of range INI writes
  give empty text; a missing ReadCoordinates piece is 0; unbounded swprintf
  calls are cut at their buffers.
- Quirks kept: TechnoType's no-init constructor drops both particle system
  lists right after Load read them (a loaded type ends with empty lists);
  PrismSupportModifier, CMislAcceleration and EngineerCaptureLevel are read
  twice; the terrain destructor forgets Image; InfantryType Save writes
  nothing for a null Sequence; WriteCategory skips 0 and WriteSound compares
  the low byte; TabClass Draw clears IsDrawn only on buttons with a shape;
  SidebarClass::Draw recomputes the row count for every row; the observer
  clock stops at 99:59:59.
- Test rules: tests that run GScreenClass::Render now reach the real tab
  layer and use `tests/w15g_tabstage.h`; SuperClass::Launch effects are
  checked through `tests/w15a_launchprobe.h`; Pause and LoadMission read
  PausedLevels unchecked, so tests set it and WWMouseClass::Instance; dialog
  tests go through the window handlers with handlers on 0x608070 and
  0x622B50; tests that keep AircraftTypeClass need `RulesClass::Instance`
  (RulesToTheEnd).
- Shims next, as for DirectDraw, the registry and Winsock: saving and
  loading (0x67CEF0, 0x67E440, SavegameInformation Read / Write) go through
  a COM structured-storage and compressor-stream shim in `src/platform/`;
  PlayMovie 0x5BED40, InitMovieHandle 0x5C07D0 and 0x5BF390 through a
  binkw32 shim, with the game's own VQA player code converted.
- Owed to the next pass: UnitClass ReceiveDamage 0x737C90 and IsCellOccupied
  0x73F0A0 (all callees converted), TryToDeploy 0x7393C0, Mission_Hunt
  0x73EFC0, TechnoClass::Save 0x70C250, the FootClass path 0x4DC8C0; the
  ChangeVideoMode seams 0x4A42F0, 0x533FD0, 0x7B8730, 0x4A8960, 0x60C4A0,
  0x4BA770 and 0x6D03A0; 0x608070 and 0x622B50; RadarClass Draw 0x653100 and
  Update 0x653850, StripClass::Draw 0x6A9540, EBolt::Draw 0x4C1F20,
  TacticalClass::Render 0x6D3D10; the render forwarders 0x47C060, 0x4CA170,
  0x4FB840, 0x5353D0, 0x639DA0, 0x4AAE90 and 0x4AB9B0; OwnerDraw 0x60A5B0
  after 0x602490 to 0x603870; BuildingTypeClass::Load 0x465010;
  TechnoTypeClass::LoadFromINI 0x712170 (16 KB) then the Infantry and
  Aircraft LoadFromINI; the HouseType destructor 0x512760;
  SessionClass::MultiplayerObserver +0x300; the marker name of 0x5255F0
  (TypeList<Anim>'s copy constructor).

## Decisions of wave 15b (2026-11-14)

Three range agents at once, each on its own files: lower (182 functions, 157
of them vector instantiations, 41,067 bytes, `tests/w15l_*`), middle (115,
15,123 bytes, `tests/w15m_*`) and upper (241, 182 of them TClassFactory
members, 52,150 bytes, `tests/w15u_*`). Pending seams went from 28 to 36.
The ledger stands at 12,431 converted or verified functions, 52.5% of code
bytes, and 807 tests.

- Lower: DisplayClass ConvertAction and LeftMouseButtonUp with
  OrderSelection, Set_View_Dimensions and the band selection; Set_Video_Mode
  with the video checks; CellClass::GetRadarColors; EBolt::Draw;
  FootClass::ClickWaypoint; BuildingTypeClass Load, LoadArt and the turret
  voxels with the foundation tables; the Infantry and Aircraft LoadFromINI
  with ReadSequences; 157 vector instantiations in
  `runtime/lowervectors.cpp`.
- Middle: Game::PlayMovie and PlayMovieInSidebar; the Bink player over the
  binkw32 shim `platform/bink.h`; the VQA player, VQAClass and the VQA
  library (0x7BE640, 0x7C3xxx and the colour helpers 0x748220 to 0x748380,
  claimed as movie code although their addresses are upper's); the VQ and
  Bink movie handles with OwnerDraw::InitMovieHandle;
  Game::Allocate_Surfaces; HouseClass::BeginPlacement;
  ObjectClass::SelectedObjectFor; SessionIpb::Take_Down over the thread shim
  `platform/thread.h`; the IPXManagerClass timing and connection queries;
  the HouseType and MapSeed destructors.
- Upper: TechnoTypeClass::LoadFromINI (16,337 bytes) and the TechnoType
  Pack_Image / Unpack_Image; ObjectTypeClass::LoadTurretVoxels; the 182
  TClassFactory members in `runtime/classfactories.cpp`; StripClass::Draw
  with DrawCameoName; UnitClass ReceiveDamage, IsCellOccupied, TryToDeploy
  and Mission_Hunt; TechnoClass Load, Save, ComputeCRC, PointerExpired,
  DiscoveredBy and UpdatePosition; RadioClass saves; WWMouseClass
  constructor, Draw and GetCursorRect; SavegameInformation Write, Read and
  ReadFromFile with the property helpers over the structured-storage shim
  `platform/storage.h`.
- Modelling: the MovieSubtitles fields are read through two views in
  `binkplayer.h` (MERGE until the class is declared); MovieHandle slot 8 is
  a transitional `InitSubtitles(void*)` (FakeMovieHandle should take the
  callback, then the slot becomes pure); IPXManagerClass is not polymorphic
  and IPXGlobalConnClass derives from IPXConnClass; the storage shim is
  interfaces only (StgOpenStorageHandler, Storage_Failed), its
  Wide_To_Multi_Byte to merge with `ime.h`; the observer table and pictures
  are SidebarClass statics and the sidebar palettes sit in
  `graphics/sidebarpalette.h`; 0x885180 is `FileSystem::WAYPOINT_PAL`
  (WAYPOINT.PAL times 4); the 0x6D9FF0 callback is a thiscall modelled as
  `void(*)(ObjectClass*)`; the recorder's critical sections are left out
  (one thread).
- Deliberate changes, each commented: BinkMovieHandle keeps width and height
  0 when the file did not open; IPXManagerClass loops stop at its 7
  connection slots and SetTiming returns nothing; GetRadarColors gives
  (60,60,60) for a bad tile, file or piece; a path index below -1 wraps into
  WAYPOINT_PAL; Set_Video_Mode without DirectDraw fails; ReadSequences
  bounds the facing text to 9 characters; strip texts are printed through
  "%s"; a vehicle without a locomotor does not deploy.
- Quirks kept: ConvertAction's default case restores colour 1 and the loop
  overwrites it with WAYPOINT.PAL[0]; the SavedMouseColor unpack leaks red
  bits into green; the clear answer 0x1C returns true with no cursor; an ore
  overlay no ore type claims still shows the ore colour; ClickWaypoint
  reuses the earlier delta when the search fails.
- Test rules: a W10a world needs its subzone parents linked before
  AttemptPath works (as w11l_findpath_test does); click tests never give a
  non-techno test object a techno kind (AsTechno casts by kind); a country
  that outlives the rules uses `LentRules` or a never-freed heap country;
  strip-draw tests see a draw by unknown_50 == unknown_4C; the real
  PlayMovieInSidebar finds no movie in the test world and leaves no trace;
  `tests/w15u_memstorage.h` is an in-memory storage fixture.
- Owed to the next pass: SaveGame 0x67CEF0 with 0x67D300 and LoadGame
  0x67E440 with 0x67E730; OwnerDraw::UpdateControlPosition 0x60C4A0 with its
  callback 0x60C0C0 and about 12 callees; DSurface::Create_Primary 0x4BA770
  and TabClass 0x6D03A0; FadeDialog 0x608070 after 0x55D360 and 0x55CBF0;
  MovieSubtitles 0x6C9900 to 0x6CABA0 (closes five middle forwarders); the
  low VQA routines 0x7C2590, 0x7C2C60, 0x7C2D00, 0x7C30D0 and VQAClass Play
  0x759940 / AdvanceFrame 0x759C30; Audio 0x40A7A0, 0x40A7C0 and 0x40A850;
  the lower click forwarders 0x70F0B0, 0x731CB0, 0x731CC0, 0x731CF0,
  0x6D9FF0, 0x639040, 0x639130, 0x7327D0, 0x732600 and
  BeaconManagerClass::PlaceBeacon 0x430BA0; SessionIpb set-up 0x53DE00 after
  0x403820 to 0x403920; IPXGlobalConnClass 0x53FBD0, 0x53FF10, 0x53FFA0 and
  the IPXConnClass destructor 0x53F850; IonBlastClass; the
  DistributionObject vectors; the forwarders that now call real members
  (seams_render, seams_flight) folded into their callers; the stale comments
  in fakes.h (0x737C90), objectclass.h and warheadtypeclass.cpp.

## Decisions of wave 16a (2026-11-14)

Three subsystem agents at once, each on its own files: foundation (144
functions, 26,463 bytes, `tests/w16a_*`), media (89, 10,412 bytes,
`tests/w16v_*`) and network (129, 14,396 bytes, `tests/w16n_*`). Pending
seams went from 36 to 22. The ledger stands at 12,792 converted or verified
functions, 54.0% of code bytes, and 825 tests.

- Foundation: the save side end to end: ScenarioClass::SaveGame 0x67CEF0,
  Game::Save_All 0x67D300 with Save_Globals and the Save_Vector
  instantiations, RulesClass::Save 0x674730, the TypeList saves,
  CStreamClass with its class factory and LZO compress / decompress, checked
  byte for byte by `tests/w16a_savegame_test.cpp`; the click and type-select
  functions behind DisplayClass; TabClass::Init_IO and
  OwnerDraw::UpdateControlPosition; the DiscreteDistribution vectors. The
  forwarders that already called real members were folded into their callers
  and `seams_lower`, `seams_render`, `seams_flight`, `seams_surface`,
  `seams_team`, `seams_upper.cpp` and `seams_middle.cpp` deleted (their
  headers stay where others include them).
- Media: MovieSubtitles (`movie/moviesubtitles.cpp`); ThemeClass Init, AI,
  Play, Save and Load; the DirectSound driver over the shim
  `platform/dsound.*`; the audio channel, device and event helpers; VQA
  leaves and LCW_Uncompress; MovieHandle slot 8 is pure and FakeMovieHandle
  takes the subtitle callback.
- Network: CommBufferClass, ConnectionClass, IPXConnClass,
  IPXGlobalConnClass, the IPXManagerClass messages, NullModemClass (new, not
  polymorphic like IPXManagerClass), WinsockInterfaceClass slots over the
  loopback shim `platform/winsock.*`, the SessionIpb set-up with
  ThreadTimingType and the streamer thread over `platform/thread.*`.
- Modelling: save images put every declared field at its offset, pointers as
  32-bit ids, undeclared bytes and list bytes zero, lists after the image
  (RulesClass::Pack_Image is generated from the header, 721 fields); the QI
  `void*` convention of the storage shim (StorageStream* for StreamId,
  StorageUnknown* for UnknownId, AbstractClass answers itself for
  IPersistStream); IPXAddressClass is 12 bytes; CommBufferClass,
  ConnectionClass, IPXConnClass and IPXGlobalConnClass are polymorphic and
  own their queue and buffer; connection timing fields are unsigned;
  AudioListNode::Step carries three markers; MixRound updates the eight
  level sets in the executable's order; 0x524EC0 is an identity function.
- Deliberate changes, each commented: SaveGame releases everything and
  answers false where the original raises `_com_issue_error`; a null Persist
  is guarded before Save_All; the wide save name ends at [0x3F];
  CStreamClass answers E_POINTER for a null buffer and E_FAIL with no
  stream; out-of-range queue indices give null or 0, long packets are
  refused before the copy; null level sets are skipped in MixRound;
  ThemeClass::Play guards a repeat index past the list; FrameGroup does
  nothing for a group count of 0.
- Test rules: a save needs `VeinholeMonsterClass::SharedVeinMap` (the
  end-to-end test supplies a small map); a test that hands its own queue to
  a connection sets the Queue pointer to null before teardown; subtitle
  tests use private temporary directories; dialog MoveWindow calls are
  recorded apart from the game window's in `tests/w15a_videostage.h`.
- Owed to the next pass: the load side (ScenarioClass::LoadGame 0x67E440
  with 0x67E730, RulesClass::Load 0x675210, the class Load slots); the class
  Save slots still at pseudocode (Foot 0x4DB690, Building 0x454190, Unit
  0x744600, Aircraft 0x41B5C0, Infantry 0x521B00, IsoTile 0x5439F0,
  IsoTileType 0x549D70, LightSource 0x555110, ParticleSystem 0x630090,
  ParticleSystemType 0x644830, SmudgeType 0x6B58B0, Tiberium 0x7220D0,
  WaypointPath 0x763D90, House 0x504080) and MouseClass::Save 0x5BE6D0;
  GameOptionsType::Save 0x69B560; SidebarClass::Init_IO 0x6A5310; OwnerDraw
  0x60C0C0, 0x60A5B0 and FadeDialog 0x608070 (after Game::MainLoop 0x55D360
  and 0x55CBF0); DSurface::Create_Primary 0x4BA770; the VQA chain 0x7BF740
  and VQA audio, then VQA Open, Close, Play and SeekFrame; SoundThread
  0x4095B0; AudioIDXData::Create 0x4011C0; the CD number 0x4790A0;
  Peers_Channel 0x663D60 and the CRC step 0x64DE80; IPXManagerClass Service
  0x541820 and its life cycle; the WinsockInterfaceClass Init and UDP / IPX
  classes; NullModemClass Service with the serial port at 0xB72D20;
  IonBlastClass.

## Decisions of wave 16b (2026-11-14)

Three range agents at once, each on its own files: lower (256 functions, 185
of them vector instantiations, 32,839 bytes, `tests/w16l_*`), middle (106,
47,589 bytes, `tests/w16m_*`) and upper (120, 52,863 bytes, `tests/w16u_*`).
Pending seams went from 22 to 27. The ledger stands at 13,289 converted or
verified functions, 58.0% of code bytes, and 864 tests.

- Lower: the Save, Load, ComputeCRC and PointerExpired slots of Foot,
  Building, Aircraft, Infantry, IsometricTile, IsometricTileType and
  LightSource with the Foot and Building no-init constructors; the Foot,
  Aircraft and Infantry click slots 80 / 81 and EnterIdleMode; the
  BuildingClass prism, garrison and power-anim helpers; the DirectSound
  driver thread, Fill, SetUpDecoder and Start; AudioIDXData::Create over the
  find-file shim `platform/findfile.h`; the CD number 0x4790A0
  (ThemeClass::Play calls it); 185 more vector instantiations in
  `runtime/lowervectors.cpp`.
- Middle: HouseClass Save 0x504080, Load 0x503040, the no-init constructor
  and Read_INI with the colour and radar helpers; MissionClass Pack_Image /
  Unpack_Image (+0xAC..+0xD3, RadioClass's image now builds on it);
  IonBlastClass; the IPXManagerClass life cycle with ConnManClass; LCW and
  LZO pipes and straws; the whole VQA chain (Open, Close, Play, SeekFrame,
  ReadFrame 0x7BF740, the drawers and the IMA / WW audio) with VQAClass Play
  and AdvanceFrame over the CRT file shim `platform/crtfile.h`;
  OverlayClass::Rebuild_Veins; LoadScreen::Bar_Picture; Game::IsInMainLoop
  0x55CBF0.
- Upper: the load side, Game::Load_All 0x67E730, ScenarioClass LoadGame and
  Load, Load_Globals, Load_Objects and RulesClass::Load 0x675210; the Save
  slots of Unit, ParticleSystem, ParticleSystemType, Smudge, Tiberium,
  WaypointPath and GameOptionsType; SidebarClass and RadarClass Init_IO; the
  ScenarioClass defaults, CRC, variables and waypoints;
  SuperWeaponTypeClass::LoadFromINI; WinModem (21), IPX (8), UDP (24) and
  Winsock Init; TechnoClass no-init constructor 0x6F4300 with Pack_Image on
  one field table, RegisterDestruction and RegisterKill; UnitClass click
  slots, UpdateTube and EnterIdleMode; the WaypointClass SetCapacity
  specializations.
- Modelling: load (NoInit) constructors are ConstructNoInit methods;
  TechnoClass's image puts its fields at their offsets, the three target
  lists' words go in but are not read back (the no-init constructor rebuilds
  them), the four sound handles stay zero; RadioClass's image carries
  LastCommands, the links are saved apart; ClickedMission's two cell
  parameters are `AbstractClass *` (the executable passes objects);
  TechnoClass slot 205 is a virtual with a bare `ret` body (0x459DE0);
  `Campaign::Difficulty` sits in houseclass.h until a campaign header
  exists; the hotkey index copies 0x5388A0 / 0x538980 are the
  `IndexClass<T>` template; the 64-bit test build truncates image pointer
  ids, safe only for swizzled fields.
- Deliberate changes, each commented: FiringRadBeam is written but read back
  null (Load does not swizzle it); WaypointClass SetCapacity puts the
  elements at the buffer start where the original's array-new runs 4 bytes
  past the end; LCW buffer sizing; null and size guards in the LZO / LCW
  pipes, audio, find-file (260-byte paths), FootClass::PointerExpired, a
  typeless building's Load and AnimationExpired; GetFoundationData stops at
  119 cells; no MoveFlash type makes no flash; Rebuild_Veins uses a
  `std::vector` with the same reverse order.
- Quirks kept: UnitClass::ObjectClickedAction skips the Enter-to-Move and
  Capture-to-Attack turns when the cursor answer equals the action passed;
  the slots 80 / 81 ignore their action argument; the UIName copy spills
  into UINameString; TeamDelayTimer takes a leftover stack word; Scale_Color
  and UpdateLaserColor add the squares in different orders through the table
  sqrt 0x4CAC40; UpdateRadar and UpdateSpySat stop at the first counting
  building; network MoveFlash YSortAdjust stays -5000;
  FootClass::PointerExpired clears Team when the team is announced
  (w7a_tagteam_test now expects that).
- Test rules: TechnoClass-based save tests check the no-init effects
  (CurrentTargets.CapacityIncrement 10, the AirstrikeTimer start) rather
  than handlers; `HasAnyLink` scans every slot, so tests null them; a
  missing locomotor counts as not moving; while the sound system is not
  started every sound is named "Invalid Voc"; `ReadDouble` gives float
  precision; the VQA tests share `tests/w16m_vqafixture.h`.
- Owed to the next pass: the forwarders of Game::Load_All
  (Prepare_Side_Mixfiles 0x534FA0, Theater::Init 0x5349C0, EvadeClass::Load
  0x4C6320, MouseClass::Load 0x5BDF70, VocClass::LoadTracked 0x751710),
  DisplayClass::Init_IO 0x4A8930, Clear_Scenario 0x6851F0 and Post_Load_Game
  0x685120; BaseClass 0x42F070, 0x42EE30, 0x42F1E0, 0x42EBE0 and
  CounterClass 0x49FB70, 0x49FBE0, 0x49F9B0 (HouseClass saves call them);
  the audio 0x4125F0, 0x412600, 0x4116A0, 0x411820 and the clock 0x4E24A0
  (VQA calls them); Game::MainLoop 0x55D360 and IPXManagerClass::Service
  0x541820 after the SessionClass fields +0x8E4, +0x23D6, +0x3090, +0x3098;
  FadeDialog 0x608070; Create_Primary 0x4BA770 after 0x4A3DD0 and 0x4A4620;
  OwnerDraw 0x60C0C0; the MapClass pack readers 0x56B3F0 to 0x56BAC0 after
  0x544E30; OverlayClass::Read_INI 0x5FD2E0 after 0x725C70 and BufferStraw
  0x7BA4D0; INIClass::WriteUUBlock 0x526E80 with Base64Straw 0x42DF90; the
  HouseClass destructor 0x4F7140; Mission_Unload 0x73D630; SessionClass
  0x69AE90 and 0x6990A0.

## Decisions of wave 17a (2026-11-14)

Three subsystem agents at once, each on its own files: foundation (89
functions, 36,642 bytes, `tests/w17a_*`), shell (119, 25,829 bytes,
`tests/w17s_*`) and network (70, 16,182 bytes, `tests/w17n_*`). Pending
seams went from 27 to 26. The ledger stands at 13,567 converted or verified
functions, 60.3% of code bytes, and 908 tests.

- Foundation: the rest of loading (Theater::Init, EvadeClass::Load,
  VocClass::LoadTracked, DisplayClass::Init_IO, ScenarioClass Clear_Scenario
  0x6851F0 and Post_Load_Game 0x685120 with their small callees) and a
  save-then-load round trip in `tests/w17a_roundtrip_test.cpp`; BaseClass
  and CounterClass Save, Load, NoInit and Read_INI; the HouseClass
  destructor with EnumConnectionPointsClass; the IsoMapPack readers and
  writer, OverlayClass Read_INI / Write_INI, Base64Straw and
  INIClass::WriteUUBlock; DSurface::Create_Primary 0x4BA770;
  UnitClass::Mission_Unload 0x73D630; InfantryClass::MouseOverObject;
  DisplayClass::DecideAction; ParasiteClass::UpdateSquid; the TechnoClass
  line and behind-mark draws; BeaconClass draws; Game::LogFrameCRC 0x650A90
  with the sync log structs in `game/synclog.h`;
  AbstractClass::RemoveAllInactive 0x725C70.
- Shell: OwnerDraw control placement (UpdateControlPositionProc 0x60C0C0 and
  its eleven helpers), the draw-mode and animation helpers with
  ResetControlDrawModeAndTimerProc 0x60A5B0 and FadeDialog 0x608070; the
  dialog and load-screen art loaders in `ui/ownerdrawart.cpp`; PreviewClass
  DrawMap, DrawStartPoints and the preview readers with BufferStraw;
  LoadProgressManager; GadgetClass::Input; the dialog frame; the
  MPGameModeClass team dropdowns and SpawnBaseUnits with the Siege and
  Unholy Alliance overrides; SimpleDialogControl.
- Network: Game::MainLoop 0x55D360 and Frame_Wait; IPXManagerClass::Service
  0x541820; SessionClass progress, settings, random sides and colours,
  SessionOptionsClass Read / Write and MultiMission
  (`session/multimission.*`); OwnerTalkClass whole; NullModemClass Init,
  Service, Detect_Port and the hang-up path; NullModemConnClass
  (`ipx/nullmodemconnclass.*`).
- Modelling: the DirectDraw shim methods are non-pure with DDERR_UNSUPPORTED
  defaults and Create_Primary without DirectDraw returns null; the
  brightness masks live in `drawing.h`; BufferStraw sits in `src/runtime`;
  0x5447C0 is IsometricTileTypeClass's constructor (the ledger's
  TagTypeClass name is wrong); TechnoClass DrawFlickerLine and
  DrawActionLine are static; OwnerTalkClass::ConnectionListStruct is packed
  to 0x2A bytes (this fixed the player-list packet offsets);
  PreviewClass::ImageSurface is `DSurface*`; MPGameModeClass slots 18 to 20
  and 50 are no longer pure; GadgetClass slot 10 is Input 0x4E1640 in all 20
  gadget vtables; LoadProgressManager 0x552A40 / 0x552AA0 are make / delete
  instance and its real destructor is 0x554370; the session INI writers have
  `*_To(CCINIClass&)` helpers tests read back.
- Deliberate changes, each commented: beacon draws guard the division by
  zero; InfantryClass::MouseOverObject guards a null object, weapon slot and
  disguise type; LogFrameCRC leaves a locomotor-less vehicle's track words
  as the buffer held them and drops the debug print; GadgetClass's
  destructor clears Hovered; IsTextInputControl and the LoadProgressManager
  rectangles start zeroed; the session Service skips work without a
  connection or port; ~NullModemClass deletes `WinModemClass::Instance` at
  exit as the game does.
- Quirks kept: UpdateSquid does not set GrappleAnimGotInvalid on a grab and
  leaves Owner / Victim unchecked; the Neutral / Special name in the sync
  log is a plain strcpy.
- Test rules: sync log tests run twice and fill the buffers with 0xAB first
  so untouched fields are checked; anims made with Game::IsActive are
  Removed from DisplayClass before deletion; a test that keeps its own modem
  port nulls `WinModemClass::Instance` first; connection queues send nothing
  until `TickStopwatch::Instance.Accumulated` is past RetryDelta; the shell
  tests' expected values come from Python models kept beside the briefs (not
  committed), the rest by hand.
- Owed to the next pass: Prepare_Side_Mixfiles 0x534FA0 and MouseClass::Load
  0x5BDF70 (Game::Load_All); Game::Clear_All_Objects 0x534450,
  PlanningTokenClass::Clear_All 0x6370B0, MouseClass::Init_Clear 0x5BDF50
  and Game::Init_Campaigns 0x52CB90 (Clear_Scenario); the MainLoop callees
  ScrollMap 0x4A9840, GetInputAndUpdate 0x4F4320, 0x4D2370,
  LogicClass::Update 0x55AFB0, 0x637550, 0x637270, KeyboardProcess 0x55DEE0
  and Process_Events 0x647260; SetPlayerProgress 0x643C50;
  CCINIClass::WriteCCFile 0x474430 and the INI_RA2MD global 0x8870C0; the
  VQA sound clock 0x4116A0 and handler 0x411820 (not in the ledger);
  UI::StandardWndProc 0x622B50; the RunDialog loop 0x6241F0 once
  BeginDialog's parameter is pointer-sized; LoadProgressManager::Draw
  0x552D60; PreviewClass 0x641140, 0x6418B0 and 0x641EE0;
  EventClass::Print_CRCs_All_Players 0x6516F0; the SessionClass constructor
  and destructor.

## Decisions of wave 17b (2026-11-14)

Three range agents at once, each on its own files: lower (101 ledger
functions and 5 unledgered, 27,045 bytes, `tests/w17l_*`), middle (119,
17,771 bytes, `tests/w17m_*`) and upper (111, 33,122 bytes, `tests/w17u_*`).
Pending seams went from 26 to 27. The ledger stands at 13,898 converted or
verified functions, 62.5% of code bytes, and 955 tests.

- Lower: the MainLoop callees ScrollMap, GScreenClass::GetInputAndUpdate
  0x4F4320 and FoggedObjectClass::MarkFoggedCells; CCINIClass ReadCCFile /
  WriteCCFile; the VQA sound clock, handler and stream (VQASound, two of
  them not in the ledger); AircraftClass EnterIdleMode, ReceiveCommand and
  SetDestination; FootClass::UpdatePosition 0x4D85D0, the action lines and
  weed search; the flaming-guy anims; AnimFile; the DisplayClass mouse and
  fog slots; CellClass shroud and fog blits; BaseClass helpers;
  CoopCampaignClass; BlowPipe, CacheStraw and Delay_Ticks; 13 vector
  instantiations.
- Middle: LogicClass::Update 0x55AFB0 and Game::KeyboardProcess;
  Game::Clear_All_Objects, Init_Campaigns and Prepare_Side_Mixfiles; the
  MouseClass slots in `map/mapmouse.cpp`; MSEngine and MSSfx
  (`shell/msengine.*`); the NetShare lobby rows; the RMG cell and region
  helpers with MapRegionClass::CanTakeRect; CommandClass; WOLAPIOptions;
  about 30 vector constructors.
- Upper: planning mode whole (PlanningNodeClass, PlanningTokenClass,
  Planning::Update 0x637270, the event, order and draw functions);
  ProgressScreenClass drawing with SetPlayerProgress 0x643C50; the UI team
  and selection commands in `game/uicommands.cpp`; UI::RunDialog 0x6241F0
  (BeginDialog's parameter is now pointer-sized); Game::ComputeFrameCRC
  0x64DAB0; PCX::BlitToSurface; TechnoClass::ClickedEvent.
- Modelling: MouseClass members are MapClass members in `map/mapmouse.cpp`
  (MapClass::Instance is DisplayClass 0x87F7E8) and the mouse shape is freed
  only when owned (0xABF2DC); TechnoClass slot 270 DrawActionLines is
  declared first on FootClass (TechnoClass's body is `ret 8`), slot 309 on
  BuildingClass; DisplayClass slot 49 is a plain member in this tree;
  NoSoundClock 0x412540 replaces VQAClass's local clock stand-in;
  element-building vector constructors are explicit specializations in the
  owning header; ComputeFrameCRC goes through `Game::Add_CRC`; CellZero is
  `Game::CellZero` 0xB0FDF0; the zero cell and coordinates stand for none,
  as in the original; byte 0x884D44 is never written and reads false.
- Deliberate changes, each commented: planning reads through null skip or
  return, PacketAt zeroes the indeterminate packet, DrawOrderCursor guards a
  null shape, AllyWithSelectedOwner a null first entry; UpdateFlamingGuy
  guards zero running frames and a null shape; Copy_Foundation writes
  nothing for a count of 0 or less; AnimFile (unreachable in gamemd) has
  bounds checks; the mouse shape is freed only when owned.
- Quirks kept: SelectTeam's inline RadarFlashTimer start leaves the clock
  word alone (the exe writes an uninitialised stack word); a null entry in
  the 0xA8E360 list hangs the real clear as in the exe.
- Test rules: tests that reach the closed load and clear seams use the
  `W17uClosed` fixtures (`tests/w17u_closedseams.h`) with a directory per
  test; the save/load tests take the player's house type out of
  `AbstractTypeClass::Array`; the real VQA sound handler gives a soundless
  movie the real-time clock, so a test holding the movie puts its stepped
  clock back on the handle; the planning draw tests use Recorder oracles; a
  hover foot needs a UnitTypeClass before UpdatePosition.
- Owed to the next pass: the middle forwarders to upper functions
  (SidebarClass Init_Clear 0x6A5030 and One_Time 0x6A5000,
  SHPReference::Clear_All 0x69E210, Tiberium Growth_All 0x722C40 and
  Spread_All 0x7221B0, EventClass::Queue_Options 0x647040, TabClass
  Special_Dialog 0x6ABC40 and Load_Command_Bar 0x6D02B0, OwnerDraw 0x72F350
  and 0x72F440, RulesClass 0x674650, ScrollClass::Update 0x6922E0);
  Process_Events 0x647260, 0x55E420 and 0x637550 (MainLoop);
  HouseClass::Update 0x4F8440; MouseClass Load 0x5BDF70 / Save 0x5BE6D0
  after 0x5BE9B0, 0x547110, 0x546DA0 and 0x5FE620; SHAPipe Put 0x69E9B0 and
  Result 0x69E9E0; the BlowPipe destructor 0x632F90; AnimClass::Update
  0x423AC0, RadSiteClass::Update 0x65B800 and DiskLaserClass::Update
  0x4A7340; CellClass and AnimClass Load with Pack_Image; the global at
  0xAC4B80 (blocks 0x6379C0, 0x637A10, 0x731A50, 0x731A70);
  BeaconManagerClass::DeleteBeacon 0x4311C0; LoadProgressManager::Draw
  0x552D60; UI::StandardWndProc 0x622B50; the SessionClass fields +0x23D8,
  +0x2854, +0x8D4 and +0x694 and the ScenarioClass fields +0x112C..+0x11C0
  and +0x348E..+0x349A; the MERGE callers the lower report lists (for
  example MapClass AddContentAt / RemoveContentAt to Copy_Foundation).

## Decisions of wave 18a (2026-11-15)

Three subsystem agents at once, each on its own files: foundation (113
functions, 37,785 bytes, `tests/w18a_*`), interface (79, 36,540 bytes,
`tests/w18g_*`) and world (30, 16,459 bytes, `tests/w18w_*`). Pending seams
went from 27 to 29. The ledger stands at 14,119 converted or verified
functions, 65.2% of code bytes, and 1,004 tests.

- Foundation: Game::Process_Events 0x647260 and Message_Input 0x55E420 (the
  open calls of the main loop) with the EventClass queue helpers;
  HouseClass::Update 0x4F8440; LoadProgressManager::Draw 0x552D60;
  CellClass::Load with a CellClass image; PreviewClass ReadPreview,
  GeneratePreviewImage and WritePreviewPack;
  EventClass::Print_CRCs_All_Players 0x6516F0; SHAPipe and its engine with
  SHPReference::Clear_All; the sidebar side art in `ui/ownerdrawside.cpp`;
  BeaconManagerClass DeleteBeacon and SetBeaconText; the planning-mode start
  and end; MessageListClass edit input; the NetShare combo handlers;
  CoopCampaignINIClass; WWMessageBox; the class factories of Anim, Particle,
  ParticleSystem, Terrain and DiskLaser.
- Interface: the layer slots One_Time, Init_Clear, Init_For_House and
  DisposeOfArt of Power, Radar, Sidebar and Tab; RadarClass Update, Load,
  Save, DrawPicture, the kill board, the queued cells and the movie;
  RadarEventClass update and draw; ScrollClass whole (EdgeScroll,
  DragScroll, TrackMouse, WindowMessage); SidebarClass::Update and
  StripClass AI and Recalc; TabClass Update and Load_Command_Bar; the
  TacticalClass redraws, placement previews, DrawObjects, rally points and
  radial indicators.
- World: AnimClass Update 0x423AC0, DrawIt 0x422CA0 and Load with an
  AnimClass image; TiberiumClass Growth_All, Spread_All and their steps;
  RadSiteClass and DiskLaserClass Update; TerrainClass destructor,
  ReceiveDamage, Update, INI read / write and Load; the no-init constructors
  of Anim, Particle, ParticleSystem and Terrain.
- Modelling: the map layers are still separate instances (MapClass /
  DisplayClass, PowerClass, RadarClass, and ScrollClass with TabClass
  referring to it); calls between layers go through those instances under
  "MERGE: this object" notes, and making them one object is owed;
  class-factory default constructors are ConstructNoInit methods while `X()
  = default` stays the tests' double; the 0xAC4B80 global is the
  planning-mode handler; SessionClass gains OwnRow, ScenarioMaxPlayers,
  LoadGame / SaveGame, OutOfSync and the rest; EventClass has a FRAMEINFO
  member; Print_CRCs_All_Players reproduces the runtime's "wt" mode by
  writing CR LF.
- Deliberate changes, each commented: DrawIt's tiled loop stops after one
  draw when frame 0 has no height (the original hangs); MakeInfantry uses
  `<` where the exe uses `<=`; a TrailerSeperation of 0 makes no trailer;
  the radar surface's null uses and DrawQueuedCells' writes are guarded;
  BuildInfo::Date converts in UTC; LoadProgressManager::Draw guards a null
  convert, scheme, co-op entry and country, and cuts the briefing at 0x7F7
  characters.
- Quirks kept: ParticleSystemClass's constructor registers itself twice for
  pointer expiry; translucent fade thresholds go through FPU::Chop_Multiply;
  Processor_Kind never recognises AMD or Cyrix; the last house's technos are
  never printed in the CRC report; NewTrackTable does not free the old
  table; the house name is passed as a format string; LoadProgressManager
  does not free its old surface and shapes.
- Test rules: tests that reach the real Load_Command_Bar or the layer Update
  chains use `W18aSideArt::WritePalettes` / `Surfaces`
  (`tests/w18a_sideart.h`) and `W18gLayers::Quiet`
  (`tests/w18g_layerupdate.h`); set Game::IsActive around the tiberium
  spread functions; the W10a Clear sets Cost[1] = 0, so overlay and terrain
  placement tests set it to 1; the decls test has 17 Kinds rows.
- Owed to the next pass: the layers made one object; HouseClass::Update's
  callees 0x4FE3E0, 0x4FEEE0, 0x4FF210, 0x4FD500, 0x4FC0B0 and 0x6F0AB0;
  Process_Events' callees Execute_DoList 0x64C380, Print_CRCs_Current_Player
  0x64DEA0, Process_Network_Events 0x6475F0 and SendStatisticsPacket
  0x6C6F50; the WOL commands 0x78A6B0, 0x78A470 and 0x78A8F0; the interface
  seams 0x5FBF70, 0x732950, 0x4C9C50, 0x734250, 0x47EC90, 0x431700 and
  0x431800; RadarClass::Draw 0x653100 and TacticalClass::Render 0x6D3D10;
  MouseClass Load 0x5BDF70 and Save 0x5BE6D0; UI::StandardWndProc 0x622B50;
  the SessionClass constructor and destructor; the TiberiumClass destructor
  once the old tests null their blocks; Game::CallBack 0x48D080;
  Product_Version_Text 0x74FDC0; the ModemRegistryEntry constructor
  0x5BB6E0.

## Decisions of wave 18b (2026-11-15)

Three range agents at once, each on its own files: lower (106 functions,
52,358 bytes, `tests/w18l_*`), middle (124, 27,968 bytes, `tests/w18m_*`)
and upper (201, 168 of them class-factory members, 24,323 bytes,
`tests/w18u_*`). Pending seams went from 29 to 14. The ledger stands at
14,549 converted or verified functions, 68.2% of code bytes, and 1,065
tests.

- Lower: BuildingClass Update 0x43FB20, KickOutUnit 0x443C60 (6,725 bytes),
  Mission_Guard, Mission_Unload, UpdateRepairs, UpdateFactory, Infiltrate
  and WriteINI; AircraftClass Mission_Move, Mission_Move_Carryall,
  Mission_Patrol and Mission_Attack; FootClass::Mission_Patrol;
  AnimTypeClass::LoadFromINI; BuildingLightClass::Update;
  CellClass::DrawPlacement and the BeaconManagerClass draws;
  IsometricTileTypeClass LoadMapTiles 0x546DA0 and ClearUseCounts 0x547110
  (they unblock MouseClass Load / Save); BaseNodeClass with the base-node
  insert; the audio mixer, sample cache and sound-system start / stop;
  VocClass ReadINI and ReadSoundList; the co-op campaign save and
  lobby-dialog helpers; the CDFileClass search paths.
- Middle: the HouseClass AI (AI_Think, CheckRaiseMoney, AI_RaiseMoney, the
  base, infantry and aircraft construction updates, the base-defence and
  wall planners, FindBuildLocation) and AcceptDefeat; 14 command classes (84
  functions) in `command/`; the MPGameModeClass constructors and
  GenerateStartingUnits; the GameOptionsClass setters;
  MixFileClass::Bootstrap; OverlayTypeClass::Init; the LightSourceClass
  default constructor.
- Upper: RadarClass::Draw 0x653100; TechnoClass::Update 0x6F9E50 (4,533
  bytes); TeamTypeClass::SuggestedTeams; Game::TypeSelect and its helpers;
  RulesClass::Read_File; the PKPipe; the TiberiumClass destructor;
  SessionClass's destructor; the diplomacy dialog refresh;
  Product_Version_Text over a version-resource shim; the OwnerDraw element
  dictionary; the TClassFactory members of 30 classes and five more loading
  constructors.
- Modelling: every TClassFactory<T> function belongs to the owner of
  `runtime/classfactories.h` whatever T is, the class-specific part being
  the `TClassFactory_Make<T>` specialization (a class whose constructor is
  not converted gets only the four COM members); loading constructors are
  `ConstructNoInit()` members, ParasiteClass takes an
  `AbstractClass::NoInit` tag; `HouseClass::IsGiverUpper` +0x248 is in the
  house image; `Game::SetSidebarTabObject` 0x734250 is a free function; the
  MP mode constructors take the executable's string pointers; EvadeClass's
  constructor is Reset(); `GameOptionsClass::Instance` stays
  zero-initialised until its constructor 0x5FA350 lands together with the
  four tests that assume zero options (w13u_sidebar, w14u_sidebaractivate,
  w15g_rtactical, w6m_effects).
- Deliberate changes, each commented: Set_Network keeps four NetID numbers
  (the exe overruns its buffer); GenerateStartingUnits stops on an empty
  infantry list; the null-type calls of IsEconomyViable and AI_RaiseMoney
  mean no economy or nothing sold; Mission_Attack with Speed 0 answers 1; a
  missing locomotor or planning path means not moving; the co-op dialog's
  null row node answers -2.
- Quirks kept: ReadSoundList leaks the old tracked pool; the [Defaults]
  Priority never reaches a sound; FillNameCombos leaves a combo hidden when
  its row has no node; the co-op enable flag is an int masked to its low
  byte; the TechnoClass constructor draws one Random() whenever a scenario
  exists.
- Test rules: tests that replay random draws around code creating technos
  count the constructor's draw; objects whose destructor announces itself
  (house types, tiberium types) need `RulesClass::Instance` set or stay on
  the heap past exit; the W10a world sets only GroundType Cost[2], so tests
  that need CellClass::PlaceFlag set Cost[1].
- Owed to the next pass: the map layers made one object, then MouseClass
  Load 0x5BDF70 / Save 0x5BE6D0 (unblocked) and TacticalClass::Render
  0x6D3D10 / GScreenClass::Render 0x4F4480; the SessionClass constructor
  0x6970A0 (about 100 fields, the static Instance's defaults);
  Execute_DoList 0x64C380, Print_CRCs_Current_Player 0x64DEA0,
  Process_Network_Events 0x6475F0, SendStatisticsPacket 0x6C6F50, the WOL
  commands and Game::CallBack 0x48D080; the co-op packet fields and the
  SessionClass score table (+0x1FC4, +0x2348); UI::StandardWndProc 0x622B50;
  BuildingClass Mission_Attack 0x44ACF0 after 0x712130, Mission_Missile,
  Mission_Repair and ReadINI 0x44F820; the GameOptionsClass constructor with
  its four tests; MultiMission +0x17C and FirstValidMapIndex; the audio
  driver node merge (AudioDeviceTag +0x18, AudioIDXData +0x118); the House
  and LightSource factories; the unledgered functions the reports list
  (0x505F80, the co-op accept-flag helpers, BrainClass 0x43A700 and
  0x43A7E0).

## Decisions of wave 19a (2026-11-15)

Three subsystem agents at once, each on its own files: foundation (100
functions, 50,530 bytes, `tests/w19a_*`), layers (45, about 28,800 bytes,
`tests/w19g_*`) and network (71, 37,290 bytes, `tests/w19n_*`). Pending
seams went from 14 to 24. The ledger stands at 14,756 converted or verified
functions, 71.6% of code bytes, and 1,124 tests.

- Foundation: the GameOptionsClass constructor 0x5FA350; BuildingClass
  Mission_Attack 0x44ACF0, Mission_Repair 0x44B780, Mission_Missile 0x44C980
  and ReadINI 0x44F820 with TechnoClass slot 178; UI::StandardWndProc
  0x622B50 and its OwnerDraw callees (Paint, DrawItem, the child-control
  setup, ScaleControls, the campaign-menu transition); the PCX loader; the
  score art; the audio driver node (AudioDeviceTag as an AudioListNode,
  AudioIDXData +0x110..+0x11C) with the mixer start / stop; the HouseClass
  constructor 0x4F54A0 and the House and LightSource class factories;
  ConnectionPointClass and EnumConnectionsClass; FoggedObjectClass::DrawIn
  0x4D1890; BuildingLightClass::DrawIt; TechnoClass::IsPsychicSensed;
  ScenarioClass::Finish_Start 0x684C30; INIClass::ReadRTTIName and
  CCINIClass::GetCRC.
- Layers: the map layers are one object, as in the executable (no "MERGE:
  this object" note is left); MouseClass Load 0x5BDF70, Save 0x5BE6D0 and
  its no-init constructor with the no-init chain of Sidebar, Display and Map
  (Game::Load_All and Save_All call them); TacticalClass::Render 0x6D3D10
  with the tile, fog, extra, pixel-effect and waypoint passes;
  GScreenClass::Render reworked; DisplayClass::LoadFromINI 0x4ACE70; the
  bridge repair (RepairBridgeSpan, RepairAt for wood and concrete, the
  subzone relink); PixelFXClass.
- Network: EventClass::Execute_DoList 0x64C380 and Group_MegaMissions;
  Game::Process_Network_Events 0x6475F0; EventClass::Execute 0x4C6CB0; the
  SessionClass constructor 0x6970A0; Game::CallBack 0x48D080 and the global
  channel service; the WOL Online, Page and Reply commands; the co-op
  options packet and score table; the campaign score screens; NetQueue send,
  cache and build; PacketClass; FirewallHelperClass; OwnerTalkClass router
  start; MPGameModeClass::FirstValidMapIndex and the mode Allocate slots.
- Modelling: COM connection points are AbstractClass-based with cookie 0;
  window procedures are code addresses (`uintptr_t`); the HWND dictionaries'
  start-up constructors build real 128-bucket tables;
  FirewallHelperClass::Instance is at 0xABFEC8; the NetQueue globals
  (Timings at 0xAFA358, EventSizes, the run cache) are declared;
  SpotlightClass::RadiusScale is 90 bytes.
- Deliberate changes, each commented: stale stack words of Mission_Attack
  and Mission_Missile are 0; the bridge repair's uninitialized rectangle and
  side cells are zero; Send_Public_Game_Options bounds its strcpy to 400
  bytes and its online strncpy to 1,023 characters; the uninitialized
  mangler-query bytes are zeroed; UDP interface reads are skipped when there
  is no UDP interface; null guards in Paint, DrawSideArt, DrawIn,
  Finish_Start, RunModalDialog and DirectDrawWrap::Restore.
- Quirks kept: BuildingClass::ReadINI caps the upgrade count at 3;
  Dictionary::Remove shrinks even on a miss; GetKeyboardKeyString shares one
  name buffer between keys; the Yuri small score shapes are the Soviet ones;
  FirewallHelperClass::Read_Settings fills only the saved behaviour and
  delta, so detection runs again every session; Mission_Missile launches on
  its first call.
- Test rules: the real GameOptionsClass defaults include SidebarMode = true,
  so tests whose layout assumes a left sidebar set it false; tests that
  write fixed-name files chdir into their own `<test>.d` directory (ctest's
  parallel tests share one working directory); fogged drawing is tested with
  `tests/w19a_fogprobe.h`; chat output is faked with
  `tests/w19n_fakechat.h`; the TacticalClass destructor nulls Instance, so
  tests keep their views static.
- Owed to the next pass: MapClass::CreateEmptyMap 0x565C10 (5,374 bytes,
  needs a CellClass image copy); the layer constructor and destructor
  chains; CellClass DrawBlankTile 0x480180, DrawTile 0x480350 and
  DrawTileExtra 0x4802A0 after 0x547CF0 and 0x547230;
  IsometricTileTypeClass::LoadTiles 0x545150; LaserDrawClass::DrawAll
  0x550240 and RadBeam::DrawAll 0x6591B0; HouseClass Place_Object 0x4FB0E0
  and Become_Computer 0x50A5C0; Audio::Service 0x406F70 (30 tests answer
  it); Print_CRCs_Current_Player 0x64DEA0, Wait_For_Players 0x648710 and
  SendStatisticsPacket 0x6C6F50; FirewallHelperClass Detect_Behavior
  0x5D9410; 0x519630 (calls the bridge repair); the unledgered helpers the
  reports list (0x600660, 0x775B40, the score dialog procedures 0x46DFD0 and
  0x470D30, the PacketClass field getters 0x625D20..0x625EF0, the
  FirewallHelperClass constructor 0x5D8FB0).

## Decisions of wave 19b (2026-11-15)

Three range agents at once, each on its own files: lower (16 functions,
39,288 bytes, `tests/w19l_*`), middle (211, 196 of them command-class slots,
21,689 bytes, `tests/w19m_*`) and upper (108, 43 of them vector instances,
41,863 bytes, `tests/w19u_*`). Pending seams went from 24 to 25. The ledger
stands at 15,092 converted or verified functions, 74.6% of code bytes, and
1,150 tests.

- Lower: IsometricTileTypeClass LoadTiles 0x545150, DrawCell 0x547CF0 and
  DrawCliffShadow 0x547230; CellClass DrawTile, DrawTileExtra and
  DrawBlankTile (the TacticalClass tile passes call them); Audio::Service
  0x406F70 with the sound-event service (ServiceAll, Update, LoadSamples,
  the rounds, the cull table, the sample cache fetch);
  BuildingTypeClass::LoadFromINI 0x45FE50 (19,475 bytes).
- Middle: MapClass::CreateEmptyMap 0x565C10; HouseClass Place_Object
  0x4FB0E0 and Become_Computer 0x50A5C0; LaserDrawClass DrawAll and Draw;
  FirewallHelperClass Detect_Behavior, Port_Allocation_Delta and
  Next_Mangled_Port; the MPGameModeClass mode list, INI and team helpers;
  196 command-class slots in `command/commandkeys.cpp`.
- Upper: NetQueue::Wait_For_Players 0x648710 with the receive, serial, kick
  and unpack helpers; EventClass::Print_CRCs_Current_Player 0x64DEA0 (11,242
  bytes); Game::SendStatisticsPacket 0x6C6F50 with the kept results and
  PlayerProfile counters; the RadarClass constructor 0x652960; RadBeam
  DrawAll and the beam and eruption updates; PaletteSchemeTable;
  StaticButtonClass and TextButtonClass (dead in gamemd, converted as
  frontier functions); the vector instances of DiskID, UndoInfoStruct and
  the WorldDominationTour types in `runtime/uppervectors.*`.
- Modelling: CreateEmptyMap copies cells field by field into a CellImage
  (Pack truncates pointers on the 64-bit host) and takes over each old
  cell's FoggedObjects and PixelFX; `AudioOwnedNode<Owner>` replaces
  container-of (owner = node - 0x0C for events, - 0xA4 for descriptions);
  WorldDominationTour is a namespace with Map a class; a 12-byte vector
  element whose constructor zeroes its words gets SetCapacity
  specializations next to the type; the RadarClass constructor runs at
  static init through the layer constructors.
- Deliberate changes, each commented: MuzzleFlash and Upgrades are capped at
  their array sizes in BuildingTypeClass::LoadFromINI; a cull-table ring
  outside 0..69, a sample number outside 0..31 or a 33rd sample adds
  nothing; CreateEmptyMap's unchecked first walk cell falls back to the zero
  cell; ReadGlobalVariableNames skips an index outside the array; kept
  statistics results are zeroed beyond Size.
- Quirks kept: AddOccupy= and RemoveOccupy= are read into each other's
  fields; the 0xABC55C tile flag is written and never read; SetCapacity of
  the 12-byte types zeroes the whole new block, a caller's block included.
- Test rules: tests that need Game::CallBack or Audio::Service observe them
  through `tests/w19l_callbackprobe.h` (Probe, ClockProbe) instead of
  handlers; theater tiles come from `tests/w19l_tileloader.h`; render tests
  see lasers through the probe laser of `tests/w19g_view.h`; tests of the
  real CreateEmptyMap on the W10a world null LevelAndPassability and the
  second per-cell array first and keep the 4 x 11 Size (smaller maps crash
  RebuildSubzones); CRC and statistics tests use `tests/w19u_crcworld.h` and
  `tests/w19u_resultsworld.h`.
- Owed to the next pass: the HouseClass fields IPAddress +0x200,
  TournamentTeamID +0x204, LostConnection +0x208, IsResigner +0x247 and
  HarvestedCredits +0x2E0 (seven `requires` guards in gametime and
  netqueue); RadarClass +0x148C (a guard in mapnoinit); Game::FreeGameData
  0x6BE1C0 after its globals; 0x519630 after an
  InfantryClass::UpdatePosition override; the layer destructors (0x5652C0,
  0x652C00 and the slot-0 deleting destructors) and the static-init
  constructors (0x4F4220, 0x4A8730, 0x565090, 0x5BDA40); the open seams
  List_Add_Text 0x5E2820, NullModem_Reconnect 0x5F0120, the DebugPage
  functions 0x5BCC90 / 0x5BD1F0, CPU_Speed 0x5CAFC0, PlayerProfile Load
  0x778A20 / Save 0x77A080, the net wait dialog procedure 0x64AE50,
  WWMouseClass 0x7B84D0, IsometricTileTypeClass DeleteThis 0x54A170,
  LaserDrawClass DrawHouseColor 0x5509F0 and the Game_* forwarders of
  `seams_middle` (0x732280, 0x733380, 0x7336C0, 0x732CA0, 0x732CC0); the
  device creation 0x402C70 and stream thread 0x407550 / 0x407780; the
  GraphicMenu item family 0x4F3A50..0x4F4000; the stale MERGE note in
  `ui/tooltipmanager.h` (0x537EF0 is converted).

## Decisions of wave 20a (2026-11-21)

Three subsystem agents at once, each on its own files: foundation (65
functions with its StartScenario fork, `tests/w20a_*`), random map generator
(89 functions, 75,623 bytes, `tests/w20r_*`) and WOL (78 functions, 9,936
bytes, `tests/w20w_*`). Pending seams went from 25 to 18. The ledger stands
at 15,325 converted or verified functions, 78.1% of code bytes, and 1,180
tests.

- Foundation: Game::FreeGameData 0x6BE1C0 with
  DirectDrawWrap::DisposeOfStuff, SessionClass::Free_Lists, the pip shapes
  and the debug pages; CPU::Speed; PlayerProfile (constructor, Default,
  Load, Save, the month names); the type-select and health / veterancy
  navigation (commandkeys calls them directly now); the
  IsometricTileTypeClass destructor 0x544A70; LaserDrawClass::DrawHouseColor
  0x5509F0; WWMouseClass Save / RestoreUnderCursor, Update and
  StopMouseThread; AudioDeviceTag::Create and the stream service start /
  stop; the ScenarioClass constructor 0x6832C0, AssignHouses 0x687F10 and
  StartScenario 0x683AB0; SessionClass CreateConnections 0x697B70 and
  ReadScenarioDescriptions 0x699980 with MultiMission; the Wstring vector
  storage functions; InfantryClass UpdatePosition 0x519630, MouseOverCell
  and UpdateIdleAction.
- Random map generator: MapSeedClass::Generate 0x598960, InitMap 0x599650
  and ReadGeneratorRules 0x5981F0 with every stage of a land map: the region
  grow and split (MapRegionClass), the region connection with bridges and
  ramps, starts and tech buildings, tiberium, hills (the corner grid), the
  temperate LATs, rock and tree patches, cliffs and shores. Land maps
  (MapType 3 and 4 without water) run end to end in
  `tests/w20r_generate_test.cpp`; the water layouts 0x59AD10, 0x59AFA0,
  0x59B200 and the sea and lake builders 0x59D510, 0x59C920 (about 24 KB
  with their callees) are its own pending calls.
- WOL: the chat output list (List_Add_Line, List_Add_Text,
  Print_To_Chat_Output; the foundation's forwarders are closed); the network
  lobby row helpers; the chat, net-util and download event sinks as COM
  objects (14 of 48 chat slots, 3 of 10 net-util slots, every download
  slot); the WOL dictionaries and lists; the dialog controls.
- Modelling: a heap's slot block is sized by the host pointer size (the
  executable's n * 4 + 4 is noted); the Wstring vectors store their items
  with array new through their own storage functions in
  `runtime/wstring.cpp` and cannot be copied; ReadScenarioDescriptions uses
  CCINIClass where the executable has a plain INIClass, calling the INIClass
  Load and Clear explicitly; the random map draws go through
  MapSeed_DrawScaled and MapSeed_DrawIndex (DrawIndex(0) is 0, as the
  unsigned compare gives); Direct3D branches gated on 0x8A0DEF or 0x8A0DF0
  stay out with their helpers; a function the ledger does not list is tested
  without a VERIFIES line.
- Deliberate changes, each commented: a null debug page or bad index is
  skipped and Printf uses vsnprintf(256); CPU::Speed returns 0 where the
  executable divides by zero; AudioDeviceTag::Create rejects slots outside
  0..16; AssignHouses marks only the first 8 players taken; the computer
  player's name is capped at 20 characters; an infantry with no locomotor
  counts as not moving; MouseOverCell checks DrawRecords.Count; the YRO
  description buffer is 0x2D characters; Read_Map_Header frees the block the
  executable leaks; the generator's lighting-list reads give 0 outside the
  list, the NumPlayers row is clamped to 0..6 and the description copy is
  bounded at 127 characters.
- Quirks kept: the wide ReplaceAll's doubled wcsncat count; a colour of -1
  restarts AssignHouses' colour search; FreeGameData deletes from the front,
  clears 0x8870C0 twice and keeps the module pointer after FreeLibrary;
  MouseOverCell takes the fogged hut's position from slot 18; the PKT pass
  does not clear the INI between files and the YRM modes buffer is never
  cleared; SetRequiredCD maps any disc >= 0 to 2; the map size's 1.2 clamp
  chops (91, not 92).
- Test rules: tests that reach Game::ShutDown run FreeGameData for real, so
  everything it deletes is on the heap (static surfaces set
  DirectDrawWrap::Disposed); tile types have a real destructor, so tests
  that destroy them need Rules and cut NextVariant links to stack or static
  types; tests that reach the command keys or the navigation lend an empty
  or typed TechnoClass::Array; chat and list output is observed through the
  list-box stand-in (0x49D, 0x4CD, 0x498); DSurface fills need
  DSurface::IsFocused; random map tests swap the Uniform draw when the
  randomizer is Disabled (GaussianRandom loops forever otherwise) and set
  MapCoordBounds on the W10a world.
- Owed to the next pass: the generator's water (0x59AD10, 0x59AFA0,
  0x59B200, 0x59D510, 0x59C920 and their callees 0x59A8F0, 0x59BBC0,
  0x59B940, 0x59BAB0, 0x59E740, 0x5A0160, 0x5A0410, 0x5A08D0);
  ScenarioClass::Read_Scenario 0x684620 and Dropship_Loadout 0x4B6C30
  (StartScenario calls them); NullModem_Reconnect 0x5F0120; the net wait
  dialog procedure 0x64AE50; DebugPages::Show 0x5BC3C0;
  NetShare::Answer_Query 0x5DFE00; the WOL message pump (2,051 bytes); the
  generator's forwarders TerrainTypeClass::FindIndex 0x71DD80,
  PreviewClass::SendPreview 0x5E7EB0, RulesClass::Init 0x6686C0 and
  ScenarioClass::ReadScenarioINI 0x686B20.

## Decisions of wave 20b (2026-11-21)

Three range agents at once: lower (27 functions with two helpers,
`tests/w20l_*`), middle (29 functions, about 29,450 bytes, `tests/w20m_*`)
and upper (44 functions, 24,511 bytes, `tests/w20u_*`). The random map
generator runs end to end for every map type. Pending seams went from 18 to
14. The ledger stands at 15,420 converted or verified functions, 80.5% of
code bytes, and 1,215 tests.

- Lower: Dropship_Loadout 0x4B6C30 with its counter and unit-info drawing;
  InfantryClass Guard_Deployer, Mission_Guard, Mission_AreaGuard,
  ApproachTarget, Mission_Harvest, MoveTo, ReceiveDamage 0x517FA0 (slot 91,
  its last pure slot: InfantryClass is concrete now), Scatter,
  IsCellOccupied and DrawIt; AircraftClass Mission_Enter, Update,
  Mission_Guard and DrawIt; FootClass Update 0x4DA530, Mission_Enter and the
  locomotor shadow; the interface-holder copies in `runtime/comholder`.
- Middle: the generator's water (SplitArea, the three water layouts,
  LandCost, GrowLand, SeedLake 0x59C920, SeedSea 0x59D510, SpreadRegion,
  ShrinkRegion) and the sea cliffs (SeaCliff 0x59E740, GrowBand);
  MapSeedClass::Load 0x597A10; NetShare Send_Preview 0x5E7EB0 and
  Answer_Query 0x5DFE00; the null-modem reconnection; the debug pages'
  window; HouseClass::LoadFromINIList 0x5009B0. Generate runs through the
  real scenario reader for MapType 0 to 4 with water
  (`tests/w20m_generate_test.cpp`, fixture `tests/w20m_loader.h`).
- Upper: ScenarioClass Read_Scenario 0x684620, Read_Scenario_INI,
  ReadScenarioINI 0x686B20, Prepare_Houses, Create_Units, Read_Basic
  0x689E90, Assign_Secret_Labs and Wait_For_Players_Loaded;
  ScenarioFlags::Read; RulesClass::Init 0x6686C0; the INI CRCs; the net
  abort box (Abort_Dialog_Proc 0x64AE50, Paint_Bars, Propose_Kick); 8 more
  chat event slots and the chat filter; TechnoClass DrawVoxelShadow 0x706BD0
  and RenderVoxelShadow; the owner-draw open animation;
  TerrainTypeClass::FindIndex; SessionClass tournament squads; Smudge and
  Tube INI reads.
- Modelling: a slot whose own body is a pending seam stays `= 0` (a
  pure-with-body definition called by its qualified name), so seams do not
  make classes concrete; with InfantryClass concrete, GameNew builds real
  soldiers (survivors, CreateObject, the class factory); the
  interface-holder copies at lower-range addresses are ComHolder free
  functions, an empty holder's E_POINTER becoming a null answer; the
  generator's SeedSea and GrowBand node blocks grow as needed; missing
  tokens in strtok INI lines read as 0 (Tube, Smudge).
- Deliberate changes, each commented: null and out-of-range guards in
  ReceiveDamage, Scatter and IsCellOccupied where the original raises
  E_POINTER or reads past a list; an aircraft with no locomotor draws
  nothing; the tint's upper 16 bits are 0; RenderVoxelShadow uses frame 0
  for a zero FrameCount; Send_Preview guards a null WOL chat; the abort box
  keeps to 8 rows; the debug pages ignore a null page or an index outside 0
  to 7.
- Quirks kept: MapType 4 makes MapType 3's map; SeedSea truncates its turn
  before the pi/4 test; LoadProgressManager::Draw leaks a 640x480 surface
  per call; the dropship screen reads narrow names as wide strings; the
  berzerk tint switch falls through; the aircraft shadow point is added
  twice; TubeIndex is the key's line number; ReceiveDamage queues None, then
  Guard, then NextMission on death.
- Test rules: generator tests use a screen of at least 640x480
  (LoadProgressManager::Draw blends a box at row 436 unclipped) and the
  `tests/w20m_loader.h` fixture; tests that eject survivors or create
  infantry now get real soldiers (give the house allocated counters, or no
  crew type); real-clock dialog loops are fed input from CallBackProbe;
  HouseTypeClass::LoadFromINI is not converted, so generator tests set
  MultiplayPassive by hand.
- Coverage given up: the choice between the [Basic] Intro and Brief movies
  in StartScenario (a .sed file now runs the whole generator); the "modem
  reconnected, continue" case of the net wait (the cable reconnection itself
  is in `tests/w20m_nullreconnect_test.cpp`).
- Owed to the next pass: FootClass::ApproachTarget 0x4D5690 (5,126 bytes);
  HouseClass Nearest_Enemy_Unit 0x500300; InfantryClass 0x521EB0,
  SetDestination 0x51AA40 after 0x5221D0, and its own Update 0x51BAB0;
  UnitClass::UpdatePosition 0x739EC0 and its callees; WOL::Pump 0x77F900 and
  WOL::User_Left 0x785740; InfantryClass_ReadINI 0x51FB00,
  Assign_Starting_Points 0x5EE9D0 and MPGameModeClass::CreateUnits 0x5D6D80;
  the modem registry entry 0x5BB6E0; HouseTypeClass::LoadFromINI;
  Send_Remote_File 0x694760, LoadOptionsClass::Process 0x558DD0,
  Send_Game_Options 0x5E32D0 and the modem dial and answer.

## Decisions of wave 21a (2026-11-21)

Three subsystem agents at once: foundation (28 functions, about 31,400
bytes, `tests/w21a_*`), WOL (37 functions, 16,141 bytes, `tests/w21w_*`) and
lobby (29 functions, about 20,700 bytes, `tests/w21k_*`). Pending seams went
from 14 to 16. The ledger stands at 15,512 converted or verified functions,
82.4% of code bytes, and 1,243 tests.

- Foundation: FootClass::ApproachTarget 0x4D5690 and UnitClass's 0x7414E0;
  the UnitClass destructor (UnitClass and AircraftClass are concrete);
  UnitClass Update 0x7360C0, DrawIt 0x73CEC0 and DrawAsVXL 0x73B470;
  InfantryClass Update 0x51BAB0 with its tube, panic, vehicle theft, firing,
  sequence and movement steps, SetDestination 0x51AA40, vt_entry_4F8 and
  ReadINI 0x51FB00; TechnoClass DrawBehind, DrawTargetLine and
  Draw_Quarter_Line; HouseClass Nearest_Enemy_Unit 0x500300;
  HouseTypeClass::LoadFromINI 0x511850 (MultiplayPassive is read);
  MPGameModeClass::CreateUnits 0x5D6D80; the voxel light angle.
- WOL: WOL::Pump 0x77F900 with Build_ExInfo and Get_WDT_State_Silent; the
  online game start (Start_Game_Now 0x794BA0, the session players, preview
  mode, connection failures); User_Left 0x785740, Send_Slot_List, the pings
  and Kick_User; Match_Server_Message and chat slots 9, 16, 17, 24 and 29;
  the names, ladders and options text (Options_Text 0x77E430); the remaining
  WOL list initializers.
- Lobby: NetShare Pick_Starting_Cell 0x5EE6F0 and Assign_Starting_Points
  0x5EE9D0; Send_Game_Options 0x5E32D0; the modem detect, dial and answer
  (0x5F1FA0, 0x5F2950, 0x5F2CE0, Dial_Modem 0x5F0690, Answer_Modem
  0x5F0D60); the lobby row helpers (refresh, combos, show, enable, observer
  row, teams, map status). The four lobby dialog procedures (0x5E3D10,
  0x5E00B0, 0x5EC9F0, 0x5ED5A0) wait on about 8 callees.
- Modelling: MPGameModeClass slot 30 takes `void *` (the executable passes
  an HWND); 0xABE010 is `&MapSeedClass::Instance.Theater` (the 0x140 bytes
  of settings fields), 0xA8E960 is EventClass::SpecialFlags; template copies
  inside the executable are explicit instantiations with a marker in the
  user's file; Unsorted::Seed 0xA8ED94 lives in `wol/options.h` until
  `game/globals.h` takes it.
- Deliberate changes, each commented: a missing locomotor or IPersist counts
  as not moving or not a jumpjet; an empty DeadBodies list leaves no body; a
  null passenger ends the UnitClass destructor's loop; ReadINI puts a
  sub-position outside 0 to 4 at the centre; null-node guards in the lobby
  row helpers; null Chat, NetUtil and Winsock objects in WOL;
  KickedChannelName and Options_Text are bounded where the executable's
  sprintf and strcat are not.
- Quirks kept: UpdateVehicleTheft checks the money-thief flag (+0xEC5);
  Nearest_Enemy_Unit looks only at the bridge level; JumpjetShouldFly asks
  for the height twice; LoadFromINI removes the old side's entry at position
  ArrayIndex; EnableRow treats observer row 0 as an observer's row;
  OnUserKick prints wide lobby names through a narrow %s; Locale_Name
  ignores its 0x25 test.
- Test rules: UnitClass and AircraftClass are concrete: tests that make them
  need a type with ArrayIndex >= 0 and owners with a country, and retire
  vehicles with `RetireVehicle` (tests/fakes.h); InfantryClass overrides
  Update, so FakeInfantry tests that call it virtually run the real body; a
  stack Motor passed through LocomotorIs needs a RefCount above 1; deleting
  a HouseTypeClass or SideClass needs RulesClass::Instance; WOL tests use
  `tests/w21w_fakes.h`.
- Owed to the next pass: UnitClass SetDestination 0x741970 and slot 99
  0x739EC0; TechnoClass::DrawExtras 0x6F5190; Send_Remote_File 0x694760 (a
  scripted exchange in w20m_sendpreview); LoadOptionsClass::Process
  0x558DD0; the lobby dialog procedures and NetShare_LAN_Options_Text
  0x5DBB60; the WOL refreshes 0x783C80, 0x781480, Join_Best_Lobby 0x788A30
  and the start helpers 0x7947B0, 0x795CD0; the WOL seams into other files
  (0x52F3F0, 0x5E2CD0, 0x5E7460, 0x5E7920, 0x608440, 0x7B82E0); the modem
  registry entry 0x5BB6E0; `_rand` 0x7CB4AA.

## Decisions of wave 21b (2026-11-21)

Three range agents at once: lower (40 functions, 9,425 bytes,
`tests/w21l_*`), middle (88 functions, 17,287 bytes, `tests/w21m_*`) and
upper (17 functions, 21,320 bytes, `tests/w21u_*`). Pending seams went from
16 to 15. The ledger stands at 15,657 converted or verified functions, 83.8%
of code bytes, and 1,276 tests.

- Lower: the CD functions (ForceAvailable, InsertCDDialog, SwapToDisk
  0x4791F0, IsAvailable, VolumeCheck) and Game::Free_Disk_Space behind a
  `platform/disk` shim; BuildingClass DrawAgain 0x43D030 and Mission_Selling
  0x449C30; IsometricTileTypeClass slots 32 and 35; InfantryClass
  IsFullyLoaded, UnloadTiberiumTo and WriteINI 0x51FEF0; 26 static
  initializers; the InfantryClass Update paths of wave 21a pinned.
- Middle: HouseClass::Write_INI 0x501210 and the owner alliance pair;
  NetShare::Init_Network 0x52F3F0 and Pregame_Setup 0x5E7460; BitArray and
  Primes; MapSeedClass::MakeCliffRegions, RMG CellsRect and MarkTile; the
  modem lobby (ModemGuest and ModemHost readers, Process, Send_Options,
  Send_Chat); MPCooperativeClass slots; MSBinkAnim and MSVQAnim; the lobby
  packets, player list (Refresh_Player_List 0x5DAFE0), rows and observer
  helpers; LAN_Options_Text 0x5DBB60; OverlayTypeClass::LoadFromINI
  0x5FE770.
- Upper: UnitClass SetDestination 0x741970 and UpdatePosition 0x739EC0;
  TechnoClass::DrawExtras 0x6F5190; Send_Remote_File 0x694760 (a scripted
  packet exchange); the WOL channel list (Refresh_Channel_List 0x781480,
  Channel_Hidden, Update_Channel_Limit), Join_Channel and Join_Best_Lobby
  0x788A30; the OwnerDraw flags, list cell and item text; the seams_wol
  forwarders 0x608440, 0x52F3F0 and 0x5E7460 closed. The central pass closed
  the list cell forwarder 0x600630.
- Modelling: the ModemHost and ModemGuest names come from the trace texts,
  and host and guest share one packet layout; TechnoClass vt_entry_448 takes
  the health-bar area (location, bounds); a constructor of a struct declared
  in another range's header is a placement function in the owning range's
  header; CCFileClass::CDCheck still goes through
  Platform::CD_ForceAvailable, the real CD::ForceAvailable is ready for its
  callers.
- Deliberate changes, each commented: the unbounded strcpy, wcscpy and
  sprintf copies are bounded (Write_INI's section buffer, the ExInfo copy,
  Join_Channel's key); Send_Remote_File zeroes its packets and receives a
  whole packet (the executable overruns a 0x1B8-byte buffer);
  Refresh_Channel_List sorts a vector (the executable writes through a
  failed new); null guards in MSBinkAnim, MSVQAnim, CampaignOfChosenMap,
  UnloadTiberiumTo and WriteINI; Mission_Selling drops a dead per-passenger
  "where" that read past the foundation list.
- Quirks kept: a sold vehicle that cannot be put down stays in limbo, and a
  sold cloak generator ends with CloakRadius 1; InfantryClass WriteINI asks
  only InLimbo; IsFullyLoaded counts NaN as full; overlay DamageLevels is
  read from the art INI under ImageFile; Write_INI takes the house index
  modulo 32; Channel_Hidden orders modes 12 and 13 the other way round;
  DrawExtras' infantry branch is unreachable.
- Test rules: W10a's Clear ground has Cost[0] = 0, so a real vehicle of
  SpeedType 0 needs it set to 1 to Unlimbo; World::Reset keeps the cells'
  occupation flags, so clear them between cases that put soldiers down;
  global type and house objects in a test are `*new` and never deleted;
  tests that reach Init_Network write RA2MD.INI and so run in their own
  `<test>.d`; the random-map grid fixture allocates 18 x 18 records.
- Owed to the next pass: the sound system start 0x406B10 (with the
  DirectSound driver tables); the lobby dialog procedures 0x5E3D10,
  0x5E00B0, 0x5EC9F0 and 0x5ED5A0; LoadOptionsClass::Process 0x558DD0; the
  WOL refreshes 0x783C80 and 0x795CD0 with Choose_Best_Lobby 0x788180; the
  open seams 0x5E2CD0, 0x5E7920, 0x5BB6E0, 0x60D320, 0x7A2750, 0x623CD0,
  0x6B0DB0 and 0x7B82E0; the vector instantiations the middle range listed;
  `_rand` 0x7CB4AA.

## Decisions of wave 22a (2026-11-21)

Three subsystem agents at once: foundation (64 functions, 13,796 bytes,
`tests/w22a_*`), WOL (87 functions, about 23,475 bytes, `tests/w22w_*`) and
lobby (26 functions, 37,018 bytes, `tests/w22k_*`). Pending seams went from
15 to 7. The ledger stands at 15,834 converted or verified functions, 86.0%
of code bytes, and 1,306 tests.

- Foundation: the sound system start Audio::Start 0x406B10 (the DirectSound
  driver tables are data with adapters); CRT rand and srand (0x7CB4AA,
  0x7CB49D); UI::InsertCDDialog 0x623CD0; SlaveManagerClass NearByDeployCell
  and Relocate 0x6B0DB0; LoadOptionsClass::Process 0x558DD0, FillList
  0x5596A0 and the load, save and delete dialogs (a date/time platform shim,
  WIN32_FIND_DATA times in Platform::FindData); UnitClass::Mission_Harvest
  0x73E5E0; the Wstring seven-bit packing; the vector instantiations wave
  21b listed; TechnoClass small slots; GameOptionsClass::Save_Settings;
  MapSeedClass::Clamp_Settings.
- WOL: the map transfer (Get_Scenario_From_Host 0x693B70,
  Receive_Remote_File, Find_Scenario_File, Negotiate_Scenario_Transfer
  0x795CD0); Refresh_Lobby_Lists 0x783C80, Choose_Best_Lobby 0x788180,
  Verify_Connection_Paths 0x7947B0 and the connection helpers;
  Set_User_Accepted 0x77E900 and Apply_Player_Options 0x77ED00; the wait
  dialog (Run_Modal_Dialog 0x7759E0, Show_Wait_Message); the World
  Domination Tour templates (VectorCursor, rc_ptr vectors, Conflict,
  GameOption, Territory, WDTTerritory); the WOL dictionaries and lists.
- Lobby: the four lobby procedures wave 21b skipped (Decode_Game_Options
  0x5E3D10, Process_Lobby_Packets 0x5E00B0, Row_Node_Changed 0x5EC9F0,
  Apply_Session_Options 0x5ED5A0); Choose_Scenario, Fetch_Preview,
  Show_Game_Options, Withdraw_Accept; Message_Box 0x5E2CD0 and
  Download_Preview 0x5E7920; the modem host and guest (InitDialog,
  ReadDialog, Process, Read_Options, Handle_Message, Start_Game, Sign_Off,
  Send_Preview); the modem registry (ModemRegistry::Construct 0x5BB6E0 over
  a `lobby/registrykeys` shim).
- Modelling: a constructor of a static object is a `Construct()` member; INI
  writers are split into `X_To(CCINIClass&)` and a wrapper that writes the
  file; TechnoClass slot 270 is DrawActionLines (FootClass overrides it);
  `rand` is real and per thread; Refresh_Player_List_Jump 0x5DAFD0 always
  passes false; undeclared SessionClass words (+0x2F4C, +0x2F6C, +0x2FEC,
  GameVersion +0x68C) go through `requires` stand-ins until the header
  declares them; the per-row send ports are written bytewise over +0x2E18
  (really unsigned short[8]).
- Deliberate changes, each commented: the unbounded strcpy, wcscpy and
  sprintf copies are bounded (MapDescription at 44 characters, the packet
  text fields); null guards in the LoadOptions procs, Relocate,
  InsertCDDialogProc, the lobby rows and WOL (ActiveLadders, NetUtil); the
  preview download allocates 4 extra zeroed bytes; the seven-bit unpack
  reads within bounds; `new` throws instead of the executable's null checks.
- Quirks kept: Fetch_Preview leaves an online loose map without a preview;
  the LAN path waits forever when no user is flagged; Apply_Session_Options
  turns kind 7 into 2; Choose_Scenario reads the file size twice; the packet
  loop skips the entry after a removed one; the download unpacks `count`
  bytes into a buffer of `count*2`; locale text is formatted with "%hs";
  Get_Channel_List never resets its wait counter.
- Test rules: dialog-loop tests idle through CallBackProbe::Probe; EndDialog
  focuses Game::hWnd when the stack empties; the date/time and find-file
  shims take test handlers; the real modal box is observed with
  `tests/w22w_box.h`, the WOL user list with `tests/w22w_userlist.h`; lobby
  dialog stand-ins answer GetDlgItem with 0x10000 + id; CD tests share
  `tests/w22a_cddialog.h`; Track searches in the W10a world need Clear
  Cost[1] set and the cell's OccupationFlags freed; harvest tests reset
  Animation.Rate between cases.
- Owed to the next pass: the guest lobby procedure 0x5E1CA0 (no ledger
  entry); the modem dialog procedures 0x5B49B0 and 0x5B77E0, the decoder
  helpers 0x5B82F0, 0x5B5BC0, 0x5B9A60, 0x5B7360 and 0x5B6020; LoadDlg
  0x559C20; the user sort 0x782BB0; SessionClass settings read 0x6980C0; the
  open seams 0x7B0390, 0x7B7740, 0x69BD60, 0x79AF10, 0x76AFC0, 0x773E90 and
  0x793D20; the SessionClass fields above; tests for Download_Preview's
  global channel and the packet loop's commands 0x17, 0x19, 0x1B and 0x28.

## Decisions of wave 22b (2026-11-21)

Three range agents at once: lower (100 functions, 15,361 bytes,
`tests/w22l_*`), middle (96 functions, about 42,200 bytes, `tests/w22m_*`)
and upper (91 functions, 29,582 bytes, `tests/w22u_*`); the middle and upper
agents worked with forks. Pending seams went from 7 to 3. The ledger stands
at 16,118 converted or verified functions, 88.5% of code bytes, and 1,352
tests.

- Lower: the GraphicMenu family (GraphicMenu Load, Read_INI and Run, the
  item classes and their INI readers, two VectorCursor specializations); the
  crash code (Exception_Handler 0x4C8FE0, Dump_Exception_Info 0x4C85E0, the
  dialog and its procedure) over a `platform/crashprobe` shim; Dial8Class;
  ApplicationClass and TiberianSunClassFactory;
  AircraftClass::Receive_Notice 0x41BC30; the DisplayClass constructor
  0x4A8730; small dialogs, destructors and static initializers.
- Middle: the guest lobby procedure 0x5E1CA0 and its helpers; the modem
  dialogs (ModemGuest and ModemHost Dialog, InitDialog, Handle_Message,
  Show_Options, Receive_Preview, Select_Map); MPCooperativeClass (most
  slots) and MPScore; Load_Modes 0x5D7590; the random-map roads
  (RMGRoadPiece, DirtRoadPieces) and paving, PruneMapCache,
  MapSeedClass::Init_Dialog, MapClass::FindWaterSpots; MenuSound; HouseClass
  ZoneCenterCell 0x4FFDD0 and Write_INI_List;
  LoadOptionsClass::HasLoadableFile.
- Upper: WOL Start_Talking_To 0x793D20, the buddy list (Refresh_Buddy_List
  0x79AF10 and its helpers), the user sorts by rung and clan, Ladder_Rules
  and the WDT state and selection; SessionClass Read_Settings 0x6980C0 and
  Allocate_Ports 0x69BD60 with the fields the earlier waves read through
  stand-ins; the skirmish dialog helpers; the phone book list; the
  WideWstring functions; the OwnerDraw text, tooltip and list-cell helpers;
  the HSV colour and scheme vectors; the PowerClass constructor.
- Modelling: an object's +0x08 notice interface is a virtual
  ObjectClass::Receive_Notice; a static object whose initializer only stores
  a vtable is a real class with a defaulted constructor, and static
  initializers take their marker on the static's definition; a fixed-size
  operator new followed by a constructor is a plain `new T`; MenuSoundSize
  is `sizeof(MenuSound)`; `rc_ptr` vectors live in an anonymous union;
  SessionClass +0x2E18 is a union of int[4] and SendPorts[8]; a `;` in a `//
  gamemd` marker hides it from the ledger (two were fixed in the central
  pass).
- Deliberate changes, each commented: HSVClass::operator== 0x5175D0 is `jmp
  $` (an endless loop) in the executable and compares the three bytes here;
  the null guards of the abort dialog, WholeFile::Read, Start_Talking_To and
  Allocate_Ports; bounded name and line copies in the lobby, MPCooperative,
  Read_Settings and the buddy list; random redraws stop after 0x1000 rounds.
- Quirks kept: MenuSound stores the key's text, Play is empty; Fit_Chat_Text
  stops above 0x100 but tests above 0xFF; PruneMapCache deletes the bare
  file name, so the cache is never pruned; TileFits compares a zero-extended
  slope with a sign-extended value; Build_Grid does not free the old table;
  PhoneEntryType::Name prints its first letter; Any_Computer_From asks
  control -1 first on row 0.
- Test rules: lobby tests set SessionClass::InLobby (at game mode 3
  Game::CallBack takes the global packets first);
  `CallBackProbe::ClockProbe` lends a sound device for MenuSound; the crash
  code is tested through `platform/crashprobe.h` handlers; static
  initializers are tested as an empty vector at the start of main; the
  PowerClass constructor sets PowerOutput to -1; struct size checks on
  pointer-holding structs apply to 32-bit builds only.
- Owed to the next pass: WOL Open_Browser_Dialog 0x773E90 with the
  WebBrowser COM class and 0x773600; the game controls procedure 0x4E1FE0
  and Game::ShowSpecialDialog 0x48C8B0; the options dialog procedure
  0x4F10E0; Mouse_Release_Hold 0x622610; MapClass::~MapClass 0x5652C0 and
  the DisplayClass deleting destructor 0x4AEBF0; the MapSelect classes
  0x5CEDD0 to 0x5CF830; MPCooperative slots 19, 24, 40 and 43; the RMG
  placement functions 0x5A6920, 0x5A8720, 0x5A6510, 0x5A82E0, 0x5A91E0 and
  0x5A5360; the game init functions 0x52CD70, 0x530460, 0x5312A0 and
  0x5355D0; merging NetShare::LadderRules with
  WorldDominationTour::ConflictTarget.

## Decisions of wave 23a (2026-11-21)

Three subsystem agents at once: foundation (78 functions, about 71,400
bytes, `tests/w23a_*`), WOL (132 functions, 43,624 bytes, `tests/w23w_*`)
and dialogs (62 functions, about 35,800 bytes, `tests/w23d_*`); the
foundation worked with forks. Pending seams went from 3 to 23. The ledger
stands at 16,389 converted or verified functions, 92.9% of code bytes, and
1,392 tests.

- Foundation: the start-up path: System::WinMain 0x6BB9A0 (tested in 15
  forked scenarios through the platform shims), Game::Init_Game 0x52BA60,
  Select_Game 0x52D9A0, the rules files, secondary and cache mixfiles, the
  legal screen, Machine_Rating, Parse_Command_Line, the main menu and
  Init_Commands 0x532150 with the taunt and screen-capture commands;
  InitRandom; MapClass::~MapClass 0x5652C0; the MPCooperative slots and
  CoopCampaignClass::Send_Options; the random-map towns and placement;
  ScenarioClass::Write_Basic; Do_Win and Do_Lose; the voxel tables 0x754CB0;
  UnitTypeClass and VoxelAnimTypeClass LoadFromINI.
- WOL: Open_Browser_Dialog 0x773E90 and the WebBrowser COM class over a
  CoCreateInstance shim; the chat sink's OnChannelJoin 0x7A5890, OnFind,
  OnPrivateGameOptions and OnUserList; match requests and the buddy games;
  the WDT map, territories, campaign properties and the rc_ptr vectors; WOL
  Reset_State, Create_Objects and Initialize; the auto-login personas;
  Launch_Browser.
- Dialogs: GameControlsDialog::Procedure 0x4E1FE0, Game::ShowSpecialDialog
  0x48C8B0 and the restate, sound, diplomacy and chat dialogs;
  GameOptionsClass::Load_Settings 0x5FA620 and its helpers; the skirmish
  dialog (Command 0x6ACEE0, Prepare, Procedure); the LAN lobby 0x5DC350 with
  its join, fetch and serial helpers; the campaign map selection
  (MapSelectData, MapStage, the MS entries) laid out from the disassembly;
  the OwnerDraw edit text and dictionaries; two merges (SendPorts,
  ConflictTarget for the lobby's ladder rules).
- Modelling: a seam whose constructor is already converted is keyed to the
  inline operator-new site; COM objects are `final` with a last
  `Destroy(unsigned)` slot and a trivial C++ destructor, and
  Platform_CoCreateInstance answers REGDB_E_CLASSNOTREG unless a test
  registers a class; dialog procedures known only by address are converted
  without markers (the ledger should take them in); DialogFrameDirty is
  bound to MSEngine::RedrawPending (one address, once defined);
  MPCooperativeClass is concrete, so Init_Modes makes six modes.
- Deliberate changes, each commented: WinMain calls Main_Game plainly and
  sets the filter after (no SEH), skips the Direct3D branches and guards the
  settings file, ZBuffer, mouse and Primary; the taunt packet is zeroed;
  -DESTNET bytes after the fourth are not stored; SkirmishDialog::Prepare
  returns early without a mode or maps; MapSelectData's TextRect is zeroed.
- Quirks kept: [Intro] Play=no is written to a file opened for reading, so
  the intro plays every start; after TXT_INVALIDMODE the start goes on; -480
  and -16 are unreachable and -SOCKET always gives 0x4000; once 31 cheat
  letters are typed only the first byte is replaced; HasTurret is !Turret;
  Wstring::GetToken repeats the last token at the end; Add_Chat_Dot deletes
  -1 on an empty box.
- Test rules: WinMain is tested in forked children that report every shim
  call through a pipe (`tests/w23a_winmain_test.cpp`, W23A_DUMP=1); a front
  end must answer GetSystemMetrics and register CLSID_Blowfish; tests that
  write INI files chdir into their own `.d`; WDT map tests set
  `DSurface::Hidden` and `Drawing::RenderWidth` and null the surfaces before
  a stack map dies; dialog tests share `tests/w23d_stage.h`.
- Owed to the next pass: the score screens (Score_Presentation 0x6C8E80,
  MPScore_Presentation 0x5C9720, 0x68F060), Main_Game 0x48CCC0,
  Register_Server 0x6BB390, Create_Main_Window 0x777C30, Video_Memory_Size
  0x4A4130, StartMouseThread 0x7B84F0, Write_PCX_File 0x7B05C0, Build_Cache
  0x5FF420; the seams Wait_To_Exit_Game 0x648350, Show_Who_Was_Responsible
  0x4C3E30, Map_Selection 0x5ADD10, Next_Mission 0x5ADE20, the OwnerDraw art
  loaders 0x72AA40, 0x72D9A0 and 0x72DAA0, Options_Dialog 0x55FC80, WOL_Main
  0x77B2A0, Generate_Random_Map 0x595FB0, View_Html_External 0x551630, the
  WOL setup procedures 0x791B10, 0x78DB70 and 0x78F7F0, 0x7A2730, 0x7A2800;
  one storage for SWAllowed / BuildOffAlly; the reversed AI difficulty
  names.

## Decisions of wave 23b (2026-11-27)

Three range agents at once: lower (12 functions, 4,822 bytes,
`tests/w23l_*`), middle (28 ledger functions, about 10,970 bytes, and 6
procedures the ledger does not list, `tests/w23m_*`) and upper (110
functions, 27,873 bytes, `tests/w23u_*`); the upper range worked with forks.
The random map generator (0x594000 to 0x5AFFFF) is now wholly converted.
Pending seams went from 23 to 5. The ledger stands at 16,539 converted or
verified functions, 94.2% of code bytes, and 1,422 tests.

- Lower: Game::Main_Game 0x48CCC0 (run by the WinMain test as far as the
  disc box), Write_MP_Stats, Video_Memory_Size 0x4A4130 through new
  GetDisplayMode / EnumDisplayModes shims, DisplayClass::WriteToINI
  0x4AD7E0, FootClass::PickTiberiumCell 0x4DD2F0, Damage_Cells_Around, the
  remap fading tables, EgoClass; WinMain now calls
  MainWindow::Register_Server and Create directly and Main_Game calls
  OwnerDraw::ReloadFrame, the WinMain test checking their registry and
  window effects.
- Middle: the random map dialog (Random_Map_Dialog 0x595BC0,
  Generate_Random_Map 0x595FB0, the procedure 0x596300, Read_Dialog,
  Randomize, Apply_Ladder_Rules) and NetShare::Choose_Random_Map; the
  campaign map selection run (Map_Selection 0x5ADD10, Next_Mission,
  Choose_Next, Init, Shutdown, Wrap_Text); MPScore::Presentation;
  Options_Dialog 0x55FC80; View_Html_External; SpotlightClass::Build_Cache
  0x5FF420; out-of-line copies of inlined helpers (ShowAcceptMarks,
  ClearLineTrail, the MixFileClass destructor and others).
- Upper: NetQueue::Wait_To_Exit_Game 0x648350; Write_PCX_File 0x7B05C0;
  ParasiteClass Update, PointerExpired and ExitCoords; the SlaveManagerClass
  update and deploy; WeaponTypeClass::LoadFromINI 0x772080; MainWindow
  (Set_Key_Value, Register_Server 0x6BB390, Create 0x777C30);
  ScenarioClass::Write_Scenario_INI 0x687CE0 and SmudgeClass::Write_INI; the
  OwnerDraw art loaders and frames (0x72AA40, 0x72DFB0, DrawScoreFrame
  0x72EAD0); the mouse thread 0x7B84F0; the WOL setup procedures, the WOL
  main helpers and online screens; 66 WDT and game-option functions with the
  rc_ptr constructors and destructors.
- Modelling: SWAllowed, BuildOffAlly, Crates and MCVRedeploy are one object
  each, `bool &` references in game/globals bound to
  SessionClass::Instance.Config; when the executable keeps an out-of-line
  copy of a helper it also inlines, the copy has the marker and our inline
  sites call it; MainWindow's class takes the address of its procedure
  (0x7775C0) until that is converted; platform/mainwindowshims reuses the
  window-class shims of ui/dialogshims.
- Deliberate changes, each commented: ShowAcceptMarks draws nothing for a
  null row; the random map dialog writes its picture through a CCFileClass
  (the executable uses a RawFileClass); Test_Display_Mode keeps the cursor
  hidden when the mode change fails, as the executable does.
- Quirks kept: the exit wait counts FrameSyncCount, so leaving counts 5
  syncs, not 4; the PCX writer's quirks; WeaponTypeClass reads no Name /
  UIName, keeps only LaserDuration's low byte and cuts
  AttachedParticleSystem at 19 characters; ParasiteClass::PointerExpired
  matches null; WDTHist.INI keeps its case; DrawScoreFrame fills the eight
  margins twice per call (0x72E2D0, then again through 0x72E450).
- Test rules: tests that write fixed-name files chdir into their own `.d`
  (w17s_loadprogress still writes W17SCUST.PAL in the shared directory and
  fails under parallel runs: owed); the WinMain test checks Register_Server
  through the registry shims and Create through the RegisterClass /
  CreateWindowEx / MoveWindow handlers; a placeholder node marked 1 at +0x77
  shows the accept picture.
- Owed to the next pass: Show_Who_Was_Responsible 0x4C3E30,
  Score_Presentation 0x6C8E80 with 0x68F060, WOL_Main 0x77B2A0 and its login
  tree (0x787770, 0x787010, 0x79F140, 0x79FC40), Host_Setup_Proc 0x78F7F0,
  Game_Handle_End 0x55CFD0, TubeClass::Write_INI 0x728280, the WOL
  procedures 0x78D120, 0x7A29E0, 0x7988C0, 0x7983E0 and 0x799080; the
  Direct3D layer (0x4C16A0 and its neighbours) once a shim is designed; the
  CCINIClass constructor 0x535B30; Campaign_Menu_Proc 0x52EC00, the LAN
  lobby procedures 0x5DDBD0 and 0x5DE520, the keyboard procedure 0x5FB320;
  IsometricTileClass; the blitters 0x7DE200 to 0x7E038D; initializers whose
  statics live in earlier waves' files; WDTTerritory +0x18.

## Decisions of wave 24a (2026-11-28)

Three subsystem agents at once, each with forks: foundation (about 175
functions over two rounds, `tests/w24a_*`), WOL (139 ledger functions,
64,870 bytes, `tests/w24w_*`) and dialogs (43 functions, `tests/w24d_*`);
the central pass converted the CCINIClass constructor and the five static
INIs (`tests/w24c_ccini_test.cpp`). Pending seams went from 5 to 6. The
ledger stands at 16,893 converted or verified functions, 97.1% of code
bytes, and 1,481 tests; `docs/FIXES.md` lists 42 fixes.

- The carbon-copy rule (the owner, 2026-11-27, db40f8f): the default build
  does what the executable does, quirks and faults included, so mods of
  every generation behave as in the game. A guard, bound or corrected quirk
  goes under `if constexpr (Fixes::Enabled)` (`runtime/fixes.h`,
  `-DOPENYR_FIXES=ON`) beside the executable's path, commented `// FIX
  <name>:`, with a row in `docs/FIXES.md` (`re/briefs/fixrows.py` adds the
  rows from the comments); modelling no mod can see is commented
  "Modelling:". AGENTS.md states it. The older "Deliberate change" comments
  (about 440) are owed an audit in wave 24b. DLL mods (Ares, Phobos,
  Syringe) patch gamemd's code at fixed addresses; the owner plans a
  substitute extension (with NPatch if needed), not this repository's work
  yet.
- Foundation: Show_Who_Was_Responsible 0x4C3E30 (the credits,
  `ego/credits.cpp`), ScoreClass::Presentation 0x6C8E80 with its dialog
  procedure and the old score screen (0x68F060, 0x690160 to 0x691160),
  Game::Handle_End 0x55CFD0 with Do_Abort and Do_Restart, Campaign_Menu_Proc
  0x52EC00, the main window procedure 0x7775C0 and Execute_Command 0x533F50,
  TubeClass::Write_INI 0x728280, the Direct3D layer (0x4C1600, 0x4C16A0 and
  the texture classes) over the new `platform/d3d` shim that fails by
  default, IsometricTileClass, the SuperClass destructor, about 80 static
  initializers (markers on the statics' definitions), Write_PCX_File taking
  a `FileClass *` (the random map dialog writes RandMap.img through a
  RawFileClass).
- WOL: WOL::Main 0x77B2A0 runs for real (its forwarder closed), with the
  login tree (Connect_Server, Log_In, Chat_Lobby_Screen, New_Nick), the
  buddy list, quick match and WDT screens, the profile functions, every chat
  and net-util sink slot (Create_Objects makes the real sinks), the World
  Domination Tour selection, state, voices and frame animations, the user
  sorts and Find_Local_Address 0x795650 (from the disassembly). Three
  procedures stay seams because the forks for them were refused:
  Find_Page_Proc 0x78D120, Page_Reply_Proc 0x79DB50, Buddy_List_Proc
  0x79E520.
- Dialogs: the LAN lobby procedures 0x5DDBD0 and 0x5DE520, the keyboard
  procedure 0x5FB320, the phone entry and phone book dialogs, the serial
  settings editor (`ui/serialsettingsdialog`), the OwnerDraw message table
  (`Dictionary<MessageKey,bool>`) and counted arrays, the Schemetable slots,
  PKey 0x631F60 and the prime sieve 0x632C40; the older notes of
  `lobby/lobbymain.cpp` and `game/gameoptionsclass.cpp` sorted under the
  carbon-copy rule.
- Carbon-copy corrections: Math::sqrt 0x4CAC40 chops its float narrowing and
  answers 0 for NaN (2e6d666; found by the Map Generator session's
  evaluation of the random map generator, one of 14 test maps differed);
  SwizzleManagerClass::ResolvePointers faults on an unannounced id as the
  executable does (a divide by zero, modelled with SIGFPE);
  IPXManagerClass::Instance takes the executable's six constructor
  arguments; EvadeClass starts at difficulty 1; the timers, FrameSyncStart
  and GameStartTime start on their clocks; GetAnimSpeed reads the
  executable's words around its table; CCINIClass leaves Digest unwritten.
- Modelling: duplicate copies of a body take a second marker on the same
  conversion; compiler deleting destructors are marked on the C++
  destructor; out-of-line template copies are explicit instantiations under
  a marker; dialog procedures outside the ledger are converted without
  markers and tested without VERIFIES; the Direct3D layer never runs in the
  game (AllowDirect3D is never set) and is wired for mods.
- Test rules: tests check the default build and never run a path where the
  executable faults (a FIX case runs only under Fixes); expected values that
  depend on Math::sqrt use the chop; tests that write fixed-name files chdir
  into their own `.d`; `/tmp` is tmpfs, so test binaries and logs kept there
  use RAM; the build is 64-bit, so tests check fields by name, never by the
  executable's offsets; converted sink slots are tested by qualified call;
  Connect_Server's connected path needs Rules, Countries, MPGameMode and
  CellItems.
- Owed to the next pass: the audit of the older "Deliberate change" comments
  by range; Host_Setup_Proc 0x78F7F0, Lobby_Proc 0x78AC10, Find_Page_Proc
  0x78D120, Page_Reply_Proc 0x79DB50, Buddy_List_Proc 0x79E520;
  PCX::Load_Bitmap 0x6B9740 with 0x6BAEF0; Focus_Restore 0x777420;
  VoxelAnimClass::DrawIt 0x749B70; the SidebarClass and RadarClass base
  constructor and destructor (0x6A4E60, 0x652C00) and what waits on them;
  the blitters 0x7DE200 to 0x7E038D and 0x7B1000 to 0x7C8361; the WebBrowser
  members 0x773450 to 0x773880; the PlayerProfile destructors 0x77A050 and
  0x77B030; `PhoneEntryType::Number` (0x16 bytes in the executable); the
  GameOptionsClass and SessionClass initializers 0x4E7E20 and 0x4E8030;
  `rmgdialog.cpp` reading WDTTerritory::Resources (+0x18).

## Decisions of wave 24b (2026-11-28)

Three range agents at once, each with forks (lower `tests/w24l_*`, middle
`tests/w24m_*`, upper `tests/w24u_*`); part 1 of every brief was the
carbon-copy audit of the older "Deliberate" notes, part 2 the functions of
the range still at pseudocode. The audit sorted about 1,340 notes (lower 317
rows, middle 507, upper 520; the tables are in
`re/briefs/logs/w24*-audit*.tsv`): about 1,290 became FIX blocks, 13 went
back to the executable, about 35 became "Modelling:", and no "deliberate"
note is left in src. Pending seams stand at 5. The ledger stands at 16,910
converted or verified functions, 97.1% of code bytes, and 1,487 tests;
`docs/FIXES.md` lists 1,074 fixes.

- Back to the executable (outcome a): MapClass's search 0x56DC20 with no
  tactical view tests the candidate through the null view instead of
  counting it hidden; the scenario file names 0x5C3B10 and 0x5C3710 format a
  missing name as "(null).MAP" (the C library's null %s); 0x5C30C0 keeps
  only the check map >= Enemies.Count; the random map dialog copies its
  FileEntries; the coop save's isalnum answers a high byte from the
  executable's C library table; ComHolder raises E_POINTER for an empty
  holder again (`runtime/comerror`); the score time helper 0x6C6D00 takes a
  Count below 1 one lower; the other a rows removed unreachable guards with
  no change.
- What is a fault: an integer divide by zero, a COM error, a read of
  uninitialized memory, an unbounded copy and a read through null are
  faults, so their guards are FIX blocks; a float divide by zero follows the
  executable (masked x87, Ftol gives 0). Where the executable leaves memory
  uninitialized, the default build leaves it too and the zeroing is a FIX
  (LoadProgressRectsZeroed, NetShareListSideZeroed, MPCoopPutBackNodeZeroed,
  WDTMapLayoutUnset, SavedListReadZeroed). Overruns that land in another
  object the C++ layout cannot reproduce (SentNamesBound into MapDialog
  0xAC0D40) are FIXes that say so.
- FIX names: each name has one colon line `// FIX Name:` in src, in the body
  of the function that carries the `// gamemd` marker (never in a helper);
  other sites and header notes say "(FIX Name, see Function)"; the same
  guard in another marked function takes its own name. FIX rows of functions
  without a marker (dialog procedures outside the ledger) are filed "(no
  ledger marker)" or by hand.
- Tests lend what the game always has, in both builds, instead of gating it:
  a locomotor (`tests/w24l_standinlocomotor.h`), a mouse and a font
  (`tests/w24m_g1_standins.h`), the input manager and scale base
  (`tests/w24u_b_standins.h`), a game mode (`w24u_mode_standins.h`), the
  paint screen, picture and rects (`w24u_paint_standins.h`), a DirectDraw
  (`tests/w20m_loader.h`), WOL::Chat, ActiveLadders, ClosedSlot rows, colour
  schemes, an Owner and a Type for a techno told of deaths. Only a case that
  cannot happen in the game, or that reads garbage, runs under Fixes.
  Stand-ins answer so the default build takes the fix's path
  (LB_GETITEMHEIGHT 1000). Header lenders use internal linkage, `namespace {
  [[maybe_unused]] bool const X = Lend(); }`: GCC drops the initializer of
  an inline variable nothing reads. With the input manager lent, a dialog
  pumps twice more as it comes to the front and twice as it ends.
  Game::Load_All reads the scenario first, so a load from an empty or
  failing stream runs only under Fixes.
- Converted: XMP::EncodeLength 0x5C6230 and Move 0x5C69C0, the static
  initializers 0x538C10, 0x4E7E20 (GameOptionsClass) and 0x4E8030
  (SessionClass), ListClass::Delete_All_Items 0x5DAC80, the MapClass
  constructor 0x565090, InfantryClass::Begin_Deploy 0x522550 (out of line),
  MainWindow::Focus_Restore 0x777420, the PlayerProfile destructors 0x77A050
  and 0x77B030, the WebBrowser members 0x773450 to 0x773880, a second marker
  0x4E02C0 on ComHolder::Release. `PhoneEntryType::Number` is the
  executable's 0x16 bytes; the random map dialog reads
  WDTTerritory::Resources (+0x18); the lobby reads WDTTerritory::unknown_3C
  directly. The central pass removed `pending/seams_lobby` and the
  ModemRegistryEntry forwarder, both unused once their callers called the
  real functions.
- Owed to the next pass: Host_Setup_Proc 0x78F7F0, Lobby_Proc 0x78AC10,
  Find_Page_Proc 0x78D120, Page_Reply_Proc 0x79DB50, Buddy_List_Proc
  0x79E520; PCX::Load_Bitmap 0x6B9740 with 0x6BAEF0; VoxelAnimClass::DrawIt
  0x749B70; the SidebarClass constructor 0x6A4E60 and RadarClass destructor
  0x652C00 with what waits on them (0x692290, 0x6CFE20, 0x6938F0, 0x5BE9E0,
  0x5BDA40, 0x5BB560); the blitters; guards the audit lists missed because
  they never said "deliberate" (houseclass.cpp, housediplomacy.cpp,
  housesupertargets, overlayclass, supereffects, objectclass "Quirk",
  mapclass BridgeOwnerCell, RelinkSubzonesAcross, the map seed NumPlayers
  clamp, LoadTileFile, cellcolour.cpp, theater.cpp); the lower-file guards
  the upper audit named (WindowCornerNoClient in binkplayer.cpp, drawbox,
  three spotlight bodies) and the lobby.h guards of lobbyrows.cpp; the
  InfantryNullLocomotor paths segfault where the executable raises
  _com_issue_error(E_POINTER); the fix-only test cases were only compiled,
  never run with `-DOPENYR_FIXES=ON`.

## Decisions of wave 25a (2026-11-28)

Three agents at once, each with forks: foundation (the 99 functions still at
pseudocode below 0x7B1000, `tests/w25a_*`), WOL and blitters (the five WOL
dialog procedures and the 21 functions of 0x7B1000 to 0x7C8361 and 0x7DE200
to 0x7E038D, `tests/w25w_*`) and fixes (the first build and ctest with
`-DOPENYR_FIXES=ON`, the guards wave 24b missed, `tests/w25f_*`). The
central pass ran the full ctest in both builds. 0 functions of the ledger
outside `ledger/library.tsv` are left at pseudocode: every game function is
converted (the last, 0x771A00, was converted in wave 24a but its marker name
held an apostrophe, which the ledger's marker pattern does not read: keep
marker names to the characters of that pattern). Pending seams stand at 0.
The ledger stands at 17,030 converted or verified functions, 97.7% of code
bytes, and 1,526 tests; `docs/FIXES.md` lists 1,143 fixes.

- The owner (2026-11-28): "Just get it all done. I want a clean clone of the
  game, not an optimized one." Dead features stay whole: Westwood Online no
  longer exists, but all of its code is converted, because removing it is
  easier for those who do not want it than remaking it is for those who
  would bring it back. Code no caller reaches is converted too
  (MSTypingAnim::Update 0x5CE0C0 over its own struct, the blitters, decoders
  and RMG smoothing with no callers).
- Foundation: the layer constructors and destructors (MouseClass 0x5BDA40,
  ScrollClass 0x692290 and 0x6938F0, TabClass 0x6CFE20 and 0x5BE9E0,
  SidebarClass 0x6A4E60 and 0x6AC7F0, PowerClass 0x6404B0, RadarClass
  0x652C00 and 0x6587A0, the new GScreenClass 0x4F4220 and 0x4F4C00 that
  MapClass derives from); PCX::Load_Bitmap 0x6B9740 and TileToSurface
  0x6BA3E0; the six VoxelDraw span splitters; VoxelAnimClass::DrawIt
  0x749B70 (the class is concrete); Quaternion::Trackball 0x646160; the
  SerialSettingsDialog members; BitVectorClass; TextLabelClass::Draw; the
  ToolTipManager and CCToolTip destructors; WinMain's exception filter and
  handler 0x6BE068 and 0x6BE075; ThemeClass's constructor 0x720960; 13
  static initializers; the no-init constructors as `ConstructNoInit()`
  members called at the loaders' sites in the executable's order.
- WOL and blitters: Lobby_Proc 0x78AC10, Host_Setup_Proc 0x78F7F0,
  Find_Page_Proc 0x78D120, Page_Reply_Proc 0x79DB50, Buddy_List_Proc
  0x79E520 with Add_Buddy_Proc 0x79DFE0 (dialog procedures outside the
  ledger, no markers); the IMA ADPCM decoders, DeltaSound, the tile span
  drawers, RMG corner smoothing, the 2x interpolators, rectangle clipping,
  LCW_Uncompress_Absolute, CPU::Processor_Level; the WWMouseClass destructor
  0x7B88D0 with the RTTI class "Mouse" named MouseBase (vtable 0x7F7B78).
  Seams closed: Page_Reply_Proc, Buddy_List_Proc, Host_Setup_Proc,
  PCX_Load_Bitmap, 0x78AC10 and 0x78D120.
- Fixes: the fixes build passes every test. The guards the audit missed
  (house, diplomacy, superweapon targets, overlay, supereffects,
  objectclass, map, map seed, isotile, cell colour, theater, drawbox,
  binkplayer, spotlight) became FIX blocks, or went back to the executable:
  IsCrushable asks the crusher's owner unchecked, MakeAlly and MakeEnemy
  format into 0x400 wide characters by default (80 under Fixes),
  Theater::Init divides by its step, an isotile FileName runs on into the
  next fields, Draw_Box reads past its style table, the map seed reads its
  size tables at NumPlayers - 2 through the .rdata words from 0x7ED5B4. The
  InfantryNullLocomotor paths raise E_POINTER through `runtime/comerror`
  (Held()), as the executable's holder does.
- Modelling and test rules: an initializer in its own .cpp runs only where
  the static library links that file (a test names the object; a game
  executable links such files whole); RadarClass's destructor runs
  FreePictures, so tests null lent stack surfaces first; a new TabClass
  points Planning::unknown_AC4B80 at itself (tests restore it); ThemeClass
  is not an aggregate (`x{}` gives -1 themes, volume 255) and frees its
  owned list; HouseClass::Array is a real DynamicVectorClass; SyncLog frames
  start with BufferSize 0x20000; voxel piece tests need MaxXYVel of at least
  0.5 and replay seven draws per piece; the real ~WWMouseClass deletes the
  mouse's three pictures; tests lend `tests/w25f_chronosnapshot.h` for the
  chronosphere twist, `tests/w25f_mapbuffers.h` for map clears, a
  GetClientRect handler for WindowCorner and at least 14 colour schemes for
  Theater::Init; a null interface asked through its holder raises
  ComSupport::ComError; an executable overrun into memory C++ cannot
  reproduce gets a default buffer big enough for the longest output and a
  FIX that bounds it; a fix in a shared unmarked helper keeps one name, its
  colon line in the first marked caller.
- Owed to the next pass: code the ledger does not list as functions
  (RecordList's users 0x775DB0 to 0x7760B0, 0x732140, the CD tray and volume
  lock 0x479710 to 0x47A91F, the non-deleting ~BitText 0x434B10, 0x696740
  and 0x696950, 0x74BEE0 and 0x74BF10, 0x79BE70); the exit routines
  0x4E7E50, 0x6D1B50 and 0x40D1B0, modelled as destructors without markers;
  DrawCell 0x547CF0's never-taken branch into 0x7C61CF; ParticleSystemClass
  is still abstract, so DamageArea keeps two null-spawn guards; the
  unchecked casts of objectclass.cpp (about lines 703 and 1112); the open
  seams 0x5E6920 and 0x5E66F0 (lobbyguest Map_Pressed); Decode_Fast's other
  formats (the executable answers garbage EAX); the success path of
  OnConnection; the allocation-failure FIXes, which no test can force.

## Decisions of wave 25b (2026-12-04)

Four range agents (lower, middle, upper, WOL and OwnerDraw) with five forks
converted the 2,335 functions the gap rounds of 2026-11-28 added (README:
"Code between the functions"); the plan limits stopped them twice and the
weekly limit once, so each wrapped up on 2026-12-04 and the rest is left for
the next waves. The central pass seeded the 24 functions the agents found in
gap runs, marked their kind-(d) rows and the exit routines of the generated
statics, and ran the full ctest in both builds. 1,123 functions outside
`ledger/library.tsv` (220,644 bytes) are left at pseudocode. Pending seams
stand at 1. The ledger stands at 18,213 converted or verified functions,
92.3% of code bytes, and 1,598 tests; `docs/FIXES.md` lists 1,175 fixes.

- Each new function is sorted into four kinds: (a) a game function,
  converted into its class's file; (b) a compiler stub (lone `ret`, `jmp`
  thunk, adjustor, import jump), a `ledger/library.tsv` row written by
  `tools/trivial.py`; (c) data in `.text` (switch tables, bytes after a
  `ret`), reported with its function, which must read it as the executable
  does; (d) a part of another function (a second entry, a mid-instruction or
  frameless seed, a cut-off chunk): a marker `// gamemd 0xPART <parent> (no
  function starts there: part of 0xPARENT)` after the parent's marker and a
  VERIFIES line in the parent's test. Parts of functions not converted yet
  are listed in `re/parts.tsv` and shown in their packets.
- Exit routines (the destructor call the CRT's `atexit` list runs for a
  static) take their marker on the static's definition, below its
  initializer's; a function-local static's marker is indented with it. The
  C++ static's own destruction is the conversion: the routine must call the
  destructor the type has (a pinning test `static_assert`s it is not
  trivially destructible, or runs the destructor of a vector).
  `tools/initializers.py` now writes the markers of the generated statics
  itself (70): a routine that does `mov ecx, global` (after a once-only
  guard bit or not) and calls or jumps, or stores the vtable into the global
  (an inline vector destructor).
- Functions an agent finds in a gap run that the ledger lacks are converted
  with their marker and reported; the central pass seeds them
  (`re/seeds.tsv`) and runs a REA round, as for the gap rounds.
- A constructor that is only member initializers gets no user-declared
  constructor where that would end aggregate initialization or change value-
  initialization (PlanningMemberClass 0x633A20): its marker goes on the
  initializers. A plain (non-deleting) destructor takes a second marker on
  the one C++ destructor. An out-of-line copy of code the executable also
  inlines becomes a member, and the inlining caller calls it with `//
  inlined: 0xADDR` where that is a straight swap.
- Identical one-instruction stubs no caller reaches are grouped in
  `runtime/upperstubs` (Nothing, Ignore1, Ignore2, Self), one marker per
  address; a neighbour class's `DoNothing` member serves too. Empty dead
  members are named Empty or Always_One (?).
- Dialog procedures of WOL call `UI::StandardWndProc` first, so
  WM_ERASEBKGND answers 1; tests that open dialogs need
  `tests/w24u_b_standins.h`, tests that paint the paint stand-ins. OwnerDraw
  handler tests share `tests/w25w_od_world.h`. A buffer the executable
  overruns is read or written with the same count, the excess dropped or
  zeroed (VoxelPalette::Read and Write).
- Token use: from wave 26 the agents read `docs/RULES.md` (the short rules)
  and one packet per function (`tools/packets.py`, regenerated after each
  commit) instead of this file and long briefs, and work in small batches
  (`re/briefs/w26_batches.py`) so their context stays small; the brief is
  `re/briefs/w26_brief.txt`.

## Decisions of wave 26 (2026-12-05)

Wave 26 (2026-12-04 to 2026-12-05) ran pairs of batch agents, one per half
(A for the lower half in `build-w26a`, B for the upper in `build-w26b`) or
per class group (C for large functions, X for merged families, D01 for the
Dictionary destructors). After each pair the central pass
`re/briefs/pair.sh` ran decls, the unreadable-marker guard, fixrows,
initializers, the ledger, both builds' ctest, frontier, gapseeds and
packets, and the pair became one commit (23 commits, aab1719 to bcec12e).
At bcec12e every function outside `ledger/library.tsv` is converted or
verified (14,950 verified, 4,369 converted; the 642 at pseudocode are all
library rows): 98.0% of code bytes, 1,687 tests passing in both builds, 0
pending seams, and 75 new rows in `docs/FIXES.md`.

- Batches: `re/briefs/w26_batches.py` cuts batches of about 45 by weight,
  a part counting with its parent; functions over 1,000 bytes go to C
  batches of at most 4,500 bytes, one session each. An agent has about 120
  tool calls; its skips lead its half's next batch, and a function skipped
  twice gets a no-skip line (0x4B53E0, 0x746100). A function whose callee
  is still pseudocode, with no call cycle, waits in
  `re/briefs/w26/deferred.tsv` instead of getting a seam (0x6B3CD0 behind
  0x6B2F30). Batches of one repeated shape are merged into an X batch and
  grouped by normalized disassembly from `re/text.dis`, one macro line per
  marker: w26b08 did the 134 dialog-art functions 0x72B040 to 0x731AA0 in
  one session.
- Rules added to `docs/RULES.md`: ten runs of each new test binary,
  mutation copies compiled outside `src/`, cut-off packets read on in
  `re/text.dis` (all below). Marker lines hold no apostrophe and no
  semicolon: `pair.sh` refuses them (a cdtray marker with an apostrophe hid
  0x479EA0 from the ledger), and comments that look like markers are
  reworded.
- Kind (a) includes bodies that answer a constant (`xor al,al; ret`, `mov
  al,1; ret`): 0x65D8D0, 0x7533A0, and UpperStubs::True4 for the gap pair
  0x6E0030 and 0x6E0040 (seeded in `re/seeds.tsv`). Kind (b):
  `tools/trivial.py` learned `mov eax, ecx; ret` (0x769C40); the C runtime
  pieces (parts of pow, the x87 dispatchers, localeconv, _getche_lk) are
  library rows.
- Kind (c): a switch's jump and index tables are decoded from the
  executable, and the conversion's switch is checked to read them the same
  way, default included; the central pass makes the row a data row
  (0x46F510, 0x6A1C70, 0x6E0000, 0x6E0020).
- Kind (d): seeds inside an instruction (0x4B0E80, 0x6DB6D0, 0x60DF90,
  0x68E2E0), second entries (0x56AE60) and cut-off tails (0x7C4F30,
  0x771010) take the part marker and a VERIFIES line. A part of an
  unconverted parent waits in `re/parts.tsv` (0x615390, 0x68FD40). The data
  words that seem to name such parts are evenly spaced tables (0x871710,
  0x872D78, 0x874968), not pointers.
- Several markers, one definition: byte-identical copies, uncalled
  out-of-line copies of a body also held in line, and plain destructors
  beside their deleting ones stack their markers rather than get a
  forwarder (0x4A65C0, 0x661F30, 0x68BF70, 0x76DF50, 0x77D8D0, 0x5FC4D0).
- GCC refuses to instantiate a `= default` constructor explicitly, so its
  marker is a comment above the line where it runs (0x628740), or the
  element constructor becomes a static placement-new member
  (Voices::Kind::Make_List 0x7719E0). An initializer with the constructor
  inlined is not the constructor: 0x54E260 is "Kamikaze::Instance
  initializer (?)" on the static, 0x54E360 the real one.
- FIX placement: `fixrows.py` credits a FIX to the last marker above it in
  the file, so a part marker after its parent takes the credit (0x612860),
  and a FIX in a helper defined before its function's marker lands on the
  function above (OptionsNetworkCardsNotIPX on 0x55FC80, moved by hand to
  0x560480). Declare such helpers before the marked function and define
  them after it. An agent's fixrows run also writes the other agent's FIXes
  in progress; those rows are taken out for their owner to add.
- Why ten runs: w26a11_modem_test crashed in about half its runs under
  address randomization, because Show_Chat read a font and list rectangle
  the test never staged (the default build reads them as the game does);
  the cure is to stage what the path reads.
- Mutation checks compile a changed copy outside `src/` and link it ahead
  of `libopenyr.a`, so the other agent's build never sees it; an agent
  checks its FIX cases the same way with `-DOPENYR_FIXES=1`, and the
  central pass runs the whole suite in `build-fixes`.
- Convert from the disassembly when the pseudocode is degraded:
  `_alloca_probe` frames (0x617250, 0x60D540), lost stack arguments
  (0x68CD20, 0x61E700, 0x68FBB0), dropped blocks or tables (0x4C1440,
  0x4CAF20, 0x55FDB0), `unaff_` registers (0x616980). When a packet stops
  at "... N more instructions", grep its address in `re/text.dis`
  (`grep -n "^  5fbab6:"`) and read on.
- An unmarked earlier conversion is checked path by path and marked; the
  test that already runs it gets a VERIFIES line and a new test covers the
  rest (0x5FB320, 0x5DDBD0, 0x5DE520, 0x7A29E0). Paints are compared with
  a twin surface drawn by the same helpers in the executable's order.
- `Dictionary` and `CountedArray` own their memory (D01), as the global
  ones are destroyed at exit in the game: `~Dictionary` deletes each node,
  nulls the buckets, sets Count 0, halves while `TableSize > MinTableSize`
  and `KeepSize` is clear, and frees the table; copying is deleted;
  `PCX::~PCX` 0x6B9530 runs on PCX::Instance. A test that stages a global
  dictionary takes its table out before exit (`tests/w26d01_unstage.h`)
  and saves fields instead of copying.
- `WOL::GlobalList<T>` derives from `List<T>` (which stays trivially
  destructible) and its destructor is the exit routine of every online
  list; the online dictionaries are the inline `~Dictionary`, so theirs
  are markers only. A test that stages one with a block of its own leaves
  Items null and Count 0 at exit.
- Another area's header stays untouched. A member whose class header
  belongs to the other half becomes a free function under the member's
  marker (CounterClass_Reserve 0x49FC80, Scale_Palette_Value 0x538E70, the
  accelerator functions in `ui/inputmanagerclass`, `cddrive/volumeinfo`),
  to move into the class when the header is free. A callee declared for a
  derived file type that the executable hands the base type gets a local
  adapter sending every slot to the base body, never a cast (0x769550).
- In-line copies: where the executable holds a converted function's body
  in line, the C++ calls it (`// inlined: 0xADDR`) when that is a straight
  swap (Presentation, Input_Name, the art loaders); an identical anonymous
  helper is deleted for the marked member. A body found only in line whose
  own copy nothing calls becomes its own member, the in-line sites left
  alone unless the swap changes nothing. Compiler copies with constants
  filled in call the general function (0x77F520, 0x77F710). Inexact swaps
  stay in line (ModMultiply's quotient estimate).
- A constructor that would end aggregate initialization becomes a member
  (`TooltipBlitStateStruct::Init` 0x6107E0, `ThemeControl::Construct`
  0x720440); loading constructors are `ConstructNoInit` members;
  FirewallHelperClass's constructor is constexpr so Instance keeps constant
  initialization. A field the executable leaves unwritten may be cleared by
  a member initializer, with a comment (MovieHandle::State).
- Platform shims: each new Windows call is a `Platform::` function with a
  steerable handler, doing nothing or giving a fixed answer without one
  (WaitForVerticalBlank, Create_DIB_Section, Registry_Delete_Key,
  Get_Window_Text, Create_Solid_Brush, `platform/gdistate`,
  `platform/dragimage`, `platform/imestatus`, `platform/commbreak`); what
  a shim cannot give stays zero ("Modelling:", 0x751DD0).
- Globals used by one function are defined in that function's file
  (EditPaintText 0xAC1E04, ButtonSliceVariant 0x833684, OptionsSliderNames
  0x82A248). OwnerDraw element words that hold pointers on the host become
  named members (ComboDropWindow +0xF4); others go through `Word` and
  `SetWord` with named offsets (the Edit words +0xF0 to +0xF8).
- Calling conventions: a thiscall that never reads ECX is a static member;
  a fastcall returning a cell through ECX returns CellStruct by value;
  garbage the executable passes becomes a parameter, but check the
  callee's `ret N` first (wave 27b: `alt` in 0x4ACA90, once taken for
  garbage, is its real second argument, `ret 8`); a procedure calling
  CallWindowProcA on itself calls itself. On 64 bits a WM_COMMAND
  notification is the HIWORD of the 32-bit wParam.
- Overruns the default build keeps are modelled by layout: buffers
  contiguous in frame order (MillerRabin, the hall-of-fame texts) or room
  for the next global (ComboBoxText +2 for AltDisabledTextColor), with a
  FIX that bounds them. Where the excess changes nothing a mod can see,
  the buffer just grows, with no FIX (XMP stack numbers, PlanNavalYard's
  10,001 facings). Tables that builders rewrite are mutable statics behind
  const accessors (the Math tables, `TrigTables::AtanStep`).
- Quirks kept, INI and math: the CC INI name tables lie end to end (Pip
  0x81B958 through VHPScan 0x81BABC; ArmorTypeNames into Powerups::Effects)
  and the writers index them by value unchecked, so pip 1 writes "yellow";
  Build_Atan_Table reads tan entry 1017, moving the atan step from
  0.024413355 to 0.022735545; Quaternion::Nearest never negates.
- Quirks kept, keys: MillerRabin rejects 65537 and passes even numbers;
  IsPrime calls 2 not prime and takes 2144961253 for a prime; PrimeSieve's
  constructor never sets Divisible; PKey::Generate skips table primes after
  a draw's first candidate; a modulus of 9 bits or less hangs PKey::Encrypt.
- Quirks kept, files and maps: LCWPipe's destructor does not flush, so
  Write_IsoMapPack drops a tail short of 0x2000 bytes; PCX::UnloadFile does
  not lowercase its key; RampSouthEast claims its north-east end on row
  `to->X`, not `to->Y`; BuildCornersAround and ApplyCornersAround use cell
  coordinates as grid indices.
- Quirks kept, dialogs: Options Network writes the socket and NetID before
  the port check; a slider thumb past its names reads the next slider's;
  a check box click turns 1 into 0 and anything else into 1; the combo drop
  bar is made as "Scrollbar" and falls through as control type 0xB; a
  button's click comes from whichever button drew last.
- Corrected: 0x60C0C0 asks for the control id every time; PhoneEntryDialog
  OK and cancel are ids 1 and 2; the SessionOptionsClass constructor
  0x697050 sets SuperWeaponsAllowed and MCVRepacks; the timer destructor
  calls Time_End_Period(1). Seams closed: SliderClass_Assign, the options
  procedures 0x55FDB0 and 0x560480, SoundControlsDialog 0x6B6300,
  Input_Name 0x68FBB0 and PCX::BlitMasked 0x6BA690.
- Open: XMP ExponentMod does not answer 1 for some small primes (32749,
  65521; 40009 with base 3), so FermatTest, IsPrime and MillerRabin reject
  them, and the tests pin that. Check it against the executable with an
  oracle that runs the game's own XMP functions (a mingw loader mapping the
  image at 0x400000 under Wine, only while the game is closed).
- Open: `re/text.dis` is misaligned at 0x6163A0 (it starts the function at
  0x6163A5; objdump shows `sub esp,0x94` at 0x6163A0). The wave-close audit
  checks its alignment at every function start, and lists FIX comments in a
  namespace block before a marker so each row can be checked.
- Open: library rows to recheck. 0x7D68FB is described as __init_numeric
  but looks like the __init_monetary lconv fill (_get_lc_lconv) from its
  caller 0x7D6830; 0x7D7EE0, described as part of __strgtold12, is called
  by 0x7D86D1 with two TBYTE operands, so it is probably fdiv.asm's FDIV
  routine.
- Open: the ledger size of 0x60D540 (7,306 bytes) understates its body,
  which ends at 0x60F313; so do those of 0x610CA0 (to 0x6128FE) and
  0x6137D0 (to 0x61418F).
- Open: the movement zone names table (0x81BA88) sits in an anonymous
  namespace of `ini/cciniclass.cpp`, so `map/mapclass.cpp` keeps its own
  copy, MapCheckZoneNames; DiplomacyDialog keeps its own control-id tables
  (0x8391FC to 0x83925C). Export each once if more callers need it.
- Open: GetStrayStep 0x436E80 answers 0 for a step of 0 where the
  executable divides by zero (GetBeamWidth inherits it), a deliberate
  change outside Fixes: move it under a FIX.
- Smaller follow-ups: WriteHousesList and WriteIntegerList could take
  ini-list-join-bound; the 0x734330 instantiation could move to
  `runtime/vectorclass.cpp` beside its siblings; the `xmp.h` comment on
  Unused_A8F7F8 should say PrimeSieve writes it; `ui/ownerdraw.h` (about
  line 256) still calls 0x72CBA0 unconverted; the two modem Send_Chat
  bounds (Copy_Wide, no FIX) want one review; many A and B conversions are
  unpinned for want of fixtures, and LargestWaterZone 0x583AD0 needs the
  W10a zone walk fixed first.

## Decisions of wave 27 (2026-12-06)

Wave 27 (2026-12-05 to 2026-12-06) had two parts. 27a checked the static
initializers and the XMP numbers against the executable itself, run under
Wine. 27b pinned every converted function that no test named: pairs of
batch agents (`re/briefs/w27_brief.txt`, filled per batch by
`re/briefs/w27_fill.py`; batches cut by `re/briefs/w27_batches.py`, one
source directory or file per unit, F01 for the class factories, L01/L02 for
what earlier batches left), each pair followed by `re/briefs/pair.sh` and
one commit (c663302 to b78b496). At b78b496: 19,321 functions verified,
none converted without a test, the 642 library rows at pseudocode; 1,818
tests passing in both builds.

- Chop: gamemd's `_ftol` (0x7C5F00) loads control word 0xE7F (53-bit,
  round toward zero) and never restores it. Its first call during `_cinit`
  is in 0x403DB0 (Math::tan), so every later static initializer computes
  chopped. `tools/initializers.py` models it (CHOP, CHOP_CALLEES); three
  values changed (0xA9FF80, 0xA9FFA8 = 7.1125, 0xB0CDD8). The chop mode is
  set for the game's main thread since 12-06 (see the x87 note above).
- Executable oracles (`tools/oracle/`): a mingw loader linked at 0x300000
  maps gamemd at 0x400000 (no relocations, a zeroed arena up to 0xB93000),
  binds its imports and calls its code with faults caught, in the prefix
  `~/.wine-openyr-re` with the null display driver. `xcu_oracle.c` pinned
  3,629 initializers (6,005 values), `xmp_oracle.c` 225 XMP calls
  (`run_xcu.sh`, `run_xmp.sh`). `ctor_oracle.c` (`run_ctor.sh`) first runs
  `_heap_init(1)` (0x7CF6B1), `_mtinit` (0x7D1386) and the .CRT$XI table
  (0x815DA8 to 0x815DBC; 0x7CB33D faults harmlessly), then each constructor
  initializer, diffs the writable sections and reports the function it
  registers with atexit (the table end at 0xB78BBC): 69 constructor
  initializers (DynamicVectorClass, ShapeButtonClass, Wstring, WideWstring)
  and 18 empty ones are pinned member by member
  (`tests/w27b_ctors_oracle_test.cpp`, generated by `ctor_test.py`). XMP's
  ExponentMod also fails the small primes in the executable; the conversion
  matches.
- Build: `-fwrapv`, since signed overflow wraps in the executable and was
  undefined in C++ (P04).
- Packets: `re/text.dis`, one objdump sweep of .text, is out of step at 89
  function starts (data or padding before them); `tools/packets.py`
  disassembles those from their own start. `--converted` writes
  `re/packets-converted/` (run it without addresses: with addresses it
  empties the rest of the directory).
- Slot answers: every real override of GetCoords (slot 18), GetRect (30)
  and GetMapCoords (110) returns the buffer it was handed (the hidden
  return pointer), so a conversion that reads its own local behaves as the
  executable. The functions found reading locals were switched to the
  answer where they were being edited anyway (0x436BE0, 0x4379A0, 0x437350
  and six building slots); 0x457AA0 FreezeInFog too (12-06).
  Fakes in tests that answer their own buffer expose the form.
- Math::sqrt (0x4CAC40) is a table root of 13 mantissa bits (1400 gives
  1399): expected distances in tests use it.
- fcomp flags with NaN: C0 ("below") holds for NaN, modelled `!(a >= b)`;
  C3 ("equal") holds for NaN, `a == b || a != a` (0x7011A0
  GetElevationBonusDistance, the rmglats chance rolls and DrawWithin).
- VERIFIES lines: the ledger counts one address per `// VERIFIES` line.
  Old tests that named several on one line, or wrapped the address to the
  next line, hid real pins (footnav, missionhandlers, overlaytype,
  triggerctor, tagnotify, misc4d, swizzlemanager); batches split those
  lines after checking the old test exercised the function. A
  multi-address line whose test does not really exercise its function is
  not a pin (0x597FE0 in mapseedclass_test loads no string table).
- Mismatches fixed against the disassembly (no FIX: the executable's
  behaviour): vector SetCapacity zero-builds new blocks for
  SubzoneConnectionStruct (0x40B180), AcceleratorTracker (0x5D5410,
  0x5D55A0) and HSVColor (0x6282E0, 0x6284A0); IsSpotFreeAt (0x4ACA90)
  takes (CoordStruct const &, bool), `ret 8`; IsDisguised/IsDisguisedAs
  (0x41C010, 0x41C020) are TechnoClass slots 49/50; SetBehaviour
  (0x436BE0) loops X outer; DebugPages 'L' plays "TestEnvelopeFShift";
  ControlClass::Action hands its base a modifier of 0; TagClass's four
  Has* questions (0x6E5300 to 0x6E5360) ask the tag's type through
  TagTypeClass, never the tag's own triggers (three had passed old tests);
  ~TerrainTypeClass (0x71DC00) nulls Image after freeing it (it was freed
  twice); the VQA headers are "MFCH" (0x4843464D) and "MSCH" (0x4843534D),
  not MFHC and MSHC (real files were refused): check chunk ids against the
  disassembly's constant.
- Faults and overruns now kept in the default build, each with a FIX:
  SpotlightStrayStepZero (0x436E80) and RadarTrackingFlashZeroTime
  (0x70D990: a FlashFrameTime of 0 divides; SIGFPE by default, like
  RadarFlashZeroTime); WideWstringFromNarrowLeak (0x7B7ED0 nulls the old
  buffer without freeing it); ModemGuestChatBound and ModemHostChatBound
  (0x5B6DA0, 0x5BA970: wcscpy of the whole chat line, 112 units or more run
  past the 0xFA-byte packet; modelled in an image of the stack frame);
  RMGConnectNoRegion (0x5905D0 reads a missing region through null);
  SmudgeIniMissingY (0x6B4C80 hands atoi a null); VQAChunkEventsNoHandler
  (0x7BE830); VQACodebookGroupNoTable (0x7C19F0); ColorAddPastTable
  (0x66D480: [ColorAdd] entries past the sixteen land on LaserTargetColor,
  IronCurtainColor, BerserkColor, ForceShieldColor,
  DirectRockingCoefficient and FallBackCoefficient byte by byte in the
  0x18C0-byte object, later ones in the heap; the default build writes the
  in-object bytes, `tests/w27c_coloraddspill_test.cpp`).
- Guards left outside Fixes because no game reaches them:
  IsRadarVisible's null Owner and CurrentPlayer, RadarTrackingUpdate's
  null radar surface (tests reach Update without one), SlopeDepthShape's
  slope above 4. The VQA readers' bounded chunk reads (`vqainternal.h`
  ReadInto, ReadRegion, TakePalette) were audited 12-06: ReadInto's bound
  is FIX VqaReadPastBuffer; ReadRegion and TakePalette are "Modelling:"
  (an oversized header chunk overruns the 32-bit VQAHandle's fields,
  which needs a 32-bit image of the handle).
- Left as they are: GetItemIndex (vector template) shifts the unsigned
  byte distance, so a pointer below Items answers 0x40000000 - k (no
  caller passes one); Close_Volume (0x4799B0) and Close_VWin32 (0x47A6D0)
  answer CloseHandle's result, true for any handle the callers pass;
  Dimension2 and GetCenterCoords read Unsorted::LevelHeight and
  BridgeHeight, equal-valued copies of 0x89DDB8 and 0x89E7B4;
  GameOptionsDialog::Procedure's speed position 20 or more reads string
  bytes as an address (the slider cannot reach it); 0x55B720's timer
  restart writes an uninitialized stack word; Print_Money's wide read of a
  narrow text runs into stack bytes (zeroed, Modelling).
- Ledger notes: 0x60D540's size (7,306) understates its body (ends
  0x60F313); 0x7697BF is a one-byte part marker of 0x769550 with no row;
  0x479EA0 and 0x520270 are tails of 0x479D60 and 0x520260; 0x7D68FB is
  `_get_lc_lconv`, 0x7D7EE0 the Pentium-safe divide helper (library).
- For tests: fakes that answer slots should answer their own buffer;
  replaced global `operator new`/`delete` observe frees (GCC drops a
  destructor's own stores) and refuse one size to reach out-of-memory
  paths (Main_Game's failure box); build function-local statics before
  `std::atexit` in fork tests; the ObjectClass constructor lists every
  object in both NotifyInvalidObject and NotifyInvalidType; a missing
  string label leaves a "MISSING:'label'" block on
  `StringTable::LastLoadedString` (records lookups in order); the W10a
  world is 16 x 16 (whole-map corner passes need MapCoordBounds
  {1,1,15,15}); `tests/w27b16_ramps_test.cpp` builds a 32 x 32 random-map
  world; the w15a stage refuses non-primary surfaces (subclass it); the
  lent input manager pumps twice per DoSomething.
- Last batches: L02a pinned the PlayMovie family and the VQA player's
  Lock, Unlock, Blit, FlipFrame and PlayTo (PlayTo seeks before Play sets
  the stop, so frames already loaded past the new stop are drawn; an
  InGameMovies list that is full or has increment 0 leaks the handle);
  L02b the lobby rows, Main_Window_Procedure with its jump table
  (0x777A80/0x777A98), DrawTileExtrasClamped and MapRegionClass::Bridge
  (keeps along on a tie, across only when strictly shorter). 0x709A30
  (TechnoClass's slot 288, a bare `ret 8`) is pinned in
  `w27b06_buildingslots_test`.
- Particle systems: ParticleSystemClass kept Update (slot 23) and DrawIt
  (slot 69) pure although both had bodies since wave 11b, so
  `GameNew<ParticleSystemClass>` answered null and the C++ game made no
  particle system (refinery smoke, sparks, fire, railgun trails, damage
  smoke, natural systems, the scenario's gas cloud). Found while pinning
  0x459900, the last converted function. A static_assert sweep over the 66
  `GameNew<T>` types found it the only abstract one. The constructor
  0x62DC50 reads its type unchecked, so tests lend a real type
  (`tests/w27c2_systems.h`) and delete what was made. DamageArea's two
  null-spawn guards became BarrelParticleAllocFailed and
  WarheadParticleAllocFailed (the executable spawns through null when the
  0x100-byte allocation fails). Building destruction's smoke draw and
  Finish_Start's GasCloudSys look-up follow the allocation in the
  executable and precede it here (Modelling: out of memory only).
- Dispatch audit (`re/briefs/w27c_vtaudit.py` over `ledger/vtables.tsv`):
  146 slot targets whose C++ method is declared non-virtual with no virtual
  ancestor, all deliberate static dispatch: the map layers (GScreen to
  Mouse, one object at 0x87F7E8) call the final override by name;
  IPXManagerClass and NullModemClass go through NetQueue's Is_IPX helpers;
  slot 229 through Board() (foot 0x4DE630, building 0x710670); slots 236
  and 237 are never overridden; CellClass is a leaf.
- For tests: with Game::IsActive false Unlimbo refuses, so a new particle
  system stays in limbo and its Location is never set; delete a system
  with Game::IsActive as it was at its making (the destructor's Limbo
  unlists it only in a running game); a LentArray (count equal to
  capacity) lists no new system, so lend room.
- Owed to the next pass: about 28 comments still say "not converted yet"
  or "still abstract" where the code exists; 0x457AA0 FreezeInFog still
  reads its local (done 12-06, and its failed fog list allocation is
  the executable's fault unless FogListNotMade); setting the chop mode
  process-wide (done 12-06); the VQA readers' "Changed:" bounds (done in
  the 12-06 audit). Next: order-of-work step 6, the platform layer (the
  shims in `src/platform/` stay null until a display layer installs an
  object) and a game executable.

## Decisions of wave 28 (2026-12-06)

Wave 28 was order-of-work step 6, the platform layer, and the first runs
of the game executable. Route: 32-bit Windows, the executable's own
platform, cross-built with the local mingw-w64 (GCC 13, i686, posix
threads; `cmake/mingw-i686.cmake`, tree `build-win32`) and run under Wine.
DirectDraw, DirectSound, WinSock and registry headers all come with mingw;
nothing was downloaded. A native Linux port would need SDL or ALSA
headers (absent; downloads need the owner's OK).

- Tests run under Wine through `tools/wine-test.sh` (prefix
  `~/.wine-openyr-re`, null display driver, refused while Syringe runs;
  stderr to a file, winedbg off). `tests/win32_compat.h` is force-included;
  OPENYR_POSIX_ONLY_TESTS (fork, wait, prctl) are not built there. The
  32-bit build computes floats with SSE2 like the 64-bit one the tests were
  checked on; the executable's x87 model (53-bit, chop after the first
  `_ftol`) is the main thread's rounding mode in the game executable
  (FPU::Set_Chop_Mode); the tests run to nearest, with
  tests/w27_chopmode_test.cpp checking the helpers agree in both modes.
- `app/`: openyr.exe (WIN32, the library linked whole so every static
  initializer runs, large-address-aware like gamemd), gamemd's 113
  resources copied byte for byte by `tools/rsrc.py`. `app/main.cpp` plays
  the launcher's part (Ra2md.exe): the mutex 48BC11BD-... that
  CopyProtection::IsLauncherRunning (0x49F5C0) wants, the event
  D6E7FC97-... that NotifyLauncher (0x49F620) sets, and message 0xBEEF
  with a mapping holding "UIDATA,3DDATA,MAPS" (CheckProtectedData,
  0x49F7A0). OPENYR_LOG=file sends the game's compiled-out debug prints
  (Debug::Log) to a file through `Debug::LogSink`. OPENYR_RECORD=folder
  starts the freeze recorder (app/recorder.h, 12-14, after a play where the
  picture stopped while the game went on to victory): the DirectDraw
  adapters report every call through `Platform::SurfaceTrace::Sink`
  (platform/surfacetrace.h, null otherwise), window hooks the game
  thread's messages, a vectored handler the exceptions and the link's
  `--wrap=__cxa_throw` every C++ throw, each with the caller's return
  addresses; a watch thread samples the game thread 20 times a second,
  writes `<folder>/<session>/summary.log` (a line a second) and, when the
  picture stops while the frames advance (no present, a lock held, a
  surface released while locked, Composite undrawn, focus mismatch, a
  silent game thread) or on Ctrl+Shift+F12, a dump folder (report,
  events and threads named from the executable's own COFF symbols, two
  pictures of every surface). tools/play.sh sets it and runs
  tools/recordwatch.sh, which adds Xephyr's and the host window's
  pictures and the processes' states to each dump. 12-20: an unhandled
  exception filter (chained to the one before) has the watch write a
  `crash` dump (the code, the address, an access violation's address)
  and waits up to 2 minutes for it; OPENYR_RECORD_RATE=N (20 to 1,000)
  samples on a thread of its own, 16,384 samples kept, and samples.txt
  adds an inclusive profile (every function on the sampled stack; stale
  stack words included, so the self profile is the one to trust); the
  window title is read with InternalGetWindowText, which sends no
  message (GetWindowTextA had hung a dump on a stuck game thread).
- Shims: under `_WIN32` each shim in `src/platform/` makes the real call,
  the host path under `#else`. OPENYR_SYSTEM_CALL is `__stdcall` on 32-bit
  Windows, on every pointer the system calls back or GetProcAddress hands
  out, and on binary COM interfaces. Window procedures cross through 256
  trampoline slots keyed by the game's own procedure address
  (`windowprocedures.*`). Test-set state (registry overlay, key states,
  cursor, capture) answers first on Windows. DirectDraw, Direct3D,
  DirectSound and Bink go through adapters over one real COM reference
  each; the executable's structs are copied whole.
- COM: `Platform_CoCreateInstance` asks the game's own registered classes
  first, then the system's CoCreateInstance on Windows (Blowfish.dll's
  CLSID {1440AD10-...}, DllRegisterServer'd by the game when missing).
  IBlowfish has Blowfish.dll's binary layout (two unused slots before
  Encrypt and Decrypt at 6 and 7). Tests that reach the system's COM call
  OleInitialize first. WOLAPI's interfaces and sinks, the Application
  object, its class factory and the map object's face are binary COM on
  32-bit Windows (below).
- 32-bit findings: VoxelCachePool::Store (0x6C8B10) puts its 12-byte
  header unaligned (HeaderAlignment 1; the 64-bit build keeps 8,
  Modelling); glibc's reuse of freed blocks hid use-after-frees in
  fixtures (on Windows a free is observed with `_heapwalk`); never memcmp
  padded structs; Windows names ignore case and backslash names are
  directories.
- Running the game (`tools/launch.sh`): its own prefix
  `~/.wine-openyr-run` (made with the null driver, then switched to X11;
  winemenubuilder off for every Wine call), a run folder of read-only
  links to the base archives found in OPENYR_DATA (folders searched in
  order: the snap install lacks MULTI/MULTIMD/THEME/THEMEMD.MIX, taken
  from the second), and a virtual CD-ROM R: labelled YR1 holding YR1.dsk
  (CDDriveManagerClass::GetCDNumber). The game runs in a Wine virtual
  desktop, started through `start /d C:\OpenYR` (explorer looks for the
  program in the system folders only); Wine makes a display mode there by
  resizing the game's window. OPENYR_NESTED=1 puts the desktop in Xephyr
  with Mesa's software OpenGL and UseEGL=N (the NVIDIA libraries were
  upgraded without a reboot, so new OpenGL programs fail on the real
  display), and Xephyr's screen follows the game's window. On Xephyr's
  own modes Wine reached 640x480 by turning Xephyr's 480x640 on its side,
  for either executable: the game showed turned 90 degrees and the
  turned window smeared. OPENYR_REFERENCE=1 runs the original gamemd-spawn.exe the same
  way through `tools/reflaunch.c`, for reference pictures;
  `tools/peek.c` reads a running game's globals by their `nm` addresses
  (the executable is relocatable); `tools/xwd2png.py` converts the
  screenshots. With these the converted game reaches the main menu, the
  skirmish screen, a skirmish on The Alamo, MCV deploy, unit orders and
  building production, matching the original's pictures.
- Statics that are fields: eleven statics stood for bytes of real
  objects (their addresses inside the map object at 0x87F7E8, the
  battlefield gadget at 0x8A06F8, GameOptionsClass::Instance at 0xA8EB60
  and the options' backup at 0xABCE70), so writes to one never reached
  the other. They are now references to the fields (as `Unsorted::Crates`
  already was): SidebarClass::CameosChanged = SidebarBackgroundNeedsRedraw
  (+0x53A7; the sidebar's art and cameos never drew), CCToolTip::
  SidebarDirty = SidebarNeedsRedraw (+0x53A6), StripClass::HideName =
  HideObjectNameInTooltip (+0x53A4), DisplayClass::KeepBottomStrip =
  TabClass's +0x5546 (the command bar never reached the screen),
  Unsorted::CurrentSWType = DisplayClass::CurrentSWTypeIndex (+0x11B8),
  Campaign::Difficulty = GameOptionsClass::Difficulty (+0x04; campaign
  money always took the easy delta), Game::HiResCheat =
  AllowHiResModes (+0x35), IPXConnClass::NetCard = NetCard (+0x54),
  Game::ChosenModeWidth/Height = OptionsBackup.ScreenWidth/Height; the
  seam byte 0x880CF4 is PowerClass::PowerNeedRedraw (+0x150C; the power
  bar never redrew), and DisplayClass::ViewBoundsCopy (0x8A0704) is the
  battlefield gadget's X, Y, Width and Height, which Set_View_Dimensions
  now sets. Found by comparing each address-commented static with the
  32-bit sizes of the objects around it. Some buffers are declared larger
  than the executable's (WindowPlacement::KeyBuffer, the IME strings,
  NetShare's row texts, ComboBoxText): deliberate, so an overrun does not
  reach the next globals.
- Starting values: `tools/datacheck.py` compares every address-commented
  scalar, small struct and array initializer with the executable's .data
  (.bss as zeros), about 200,000 values. Game::Switch16 started false (1
  in the executable: TXT_INVALIDMODE at start); OverlappedBlitsWork,
  HouseClass::DefeatClosedThumb and TechnoClass::Flag_843108 start true;
  seven IsometricTileTypeClass set indices start 0, not -1. FatalText
  (0x87BF90) is a known difference: the executable formats into it
  unbounded, over the C runtime's data from 0x87BF9C.
- Side by side: OPENYR_SEED=n gives the next skirmish or campaign that
  seed in either executable (`app/main.cpp` sets Game::FixedSeed,
  0xA8ED98, which nothing in the executable writes and InitRandom reads;
  `tools/reflaunch.c` writes it into the suspended original).
  `tools/watch.c` samples a running game once a frame (the frame counter,
  both random generators, the first houses' money, the object counts) and
  `tools/lockstep.sh` plays one skirmish with each executable and prints
  where the values part. First run (seed 12345, no input after Start; to
  be repeated, the run may have had input): the scenario generator's index
  is 8 in openyr.exe against 30 at frame 0 (fewer draws while the
  scenario is set up); the AI's money is the same to frame 2037, and at
  2071 the original starts a second production that ours does not;
  buildings part at 2338, the global generator at 2965, units at 3357.
- Scroll tearing: CellClass::GetTileRect (0x47FF80) placed the rectangle
  from the cell's centre, where the executable takes the centre through
  the divide-by-256 idiom and back, which drops the 128: the corner.
  Fifteen pixels low, the rectangles of the strips a scroll uncovers
  missed the cells along their edges; those kept old pixels (half tiles,
  pieces of units) that the following scrolls carried across the view.
  Found by redrawing the whole view on every scroll (clean) against
  refilling the Z buffer on every scroll (still torn). GetContainingRect
  (0x47FB90) and ShapeRect (0x47FDE0), an overlay's rectangles, had the
  same centre for the corner; the tests of the tile and overlay passes
  now expect the corner.
- Random calls: `tools/rngcount.sh` (with `tools/rngcount.c`, a small
  debugger with breakpoints on Random and RandomRanged) lists every call
  of the scenario's generator from Start Game to frame 1 in both
  executables, by caller. From the same seed the 7,594 calls of the
  setup gave the same indices; the first to part was the ore's growth
  step, which in openyr.exe registered each grown cell for spreading (a
  draw each) where the original found it registered. The spread queue
  held 8 cells at frame 0 against 200: Game::Init_Game made the scenario
  with the empty C++ constructor, not the executable's (0x6832C0), so
  the flags were 0 (not 0x8088, ore spreads among them) when the map's
  ore was queued. With the executable's constructor all 7,654 calls to
  frame 1 have the same draws, kinds and arguments (the callers' names
  differ where the original inlines: StepCount, PickForTeams). The
  scenario generator then stays the same to frame 2868 (it parted at
  frame 0), the AI's money to 2884, the object counts past 3,700. The
  global generator parts at frame 106 by the sounds alone
  (`RNGCOUNT_GENERATOR=global`): AudioEventTag::Update and
  NextRoundSound draw the same values in the same order in both, but on
  the wall clock (frames 1, 5, 8 against 1, 4, 6), so where they fall
  among the frames' other draws changes from run to run.
- Harvester docking: at frame 2867 the original drew for Mission_Unload
  and openyr.exe did not. `tools/calltrace.sh` (with
  `tools/calltrace.c`, a debugger that notes each call of one function,
  its arguments and its object's fields on the way in and out) followed
  UnitClass::ReceiveCommand in both: the original's harvester was
  tethered to the refinery, ours never was, so RequestDockRefinery
  never sent RequestCompleteEnter. TechnoClass::ReceiveCommand
  (0x6F4AB0) leaves RequestTether to RadioClass for an aircraft of an
  AirportBound type (kind 2, +0x6C4, +0xE0D); the conversion read it as
  a unit of a CrateGoodie type, and harvesters are CrateGoodie in the
  rules. Fixed, the scenario generator's 5,678 calls from frame 2800 to
  3600 have the same draws, arguments and frames (rngcount.sh now
  compares frames too). A 30-minute `tools/lockstep.sh 1800 12345` plays
  both games to the same end at frame 24,066 (the skirmish stops there
  in both) with every sampled value equal on every frame but the global
  generator (sounds and the wall clock).
- The CD check's callers (MixFileClass's constructor, Read_Scenario_INI,
  StartScenario, the scenario transfer's find) make a stack CD and call
  its ForceAvailable (0x4790E0) as the executable does; the platform
  stand-in Platform::CD_ForceAvailable is gone. Read_Volume_Info fills
  the serial number and the file system's name (the real
  GetVolumeInformationA on Windows). Tests that open archives without a
  disc ask for CD -2; tests that count the requests use
  tests/w27_cdprobe.h (drive C: holding the disc, on both hosts).
  Seed 4242 side by side: both games end at frame 13,448 with every
  sampled value equal but the global generator.
- w23w_flow_init/leaves pass under Wine (every check since r9, five runs
  in a row); the crash noted earlier is gone.
- The x87 chop model: the game's main thread runs round toward zero
  (FPU::Set_Chop_Mode before System::WinMain; the sound thread does no
  float work); atof, sscanf's %f and printf's %f/%g (INIClass, AI
  triggers, the wide printf) and the trig tables' build run inside
  FPU::Nearest. Seeds 4242 and 12345 replayed chopped against the
  reference: every sampled value but the global generator equal to each
  game's end (frames 13,448 and 24,066).
- Binary COM (32-bit Windows): every slot of WOLAPI's IChat, INetUtil
  and IDownload, of the three event sinks and of the connection point
  interfaces is __stdcall (OPENYR_SYSTEM_CALL, as the executable's), and
  so are ApplicationClass's and TiberianSunClassFactory's; GCC refuses an
  override in another convention, so every test fake follows. On Windows
  a class the game did not register (CLSID_Chat and the rest) is the
  system's to make, the Application class's factory is registered with
  the system as itself (the TClassFactory objects still through the
  shim's class object: what they make is not binary), and
  RegisterActiveObject, RevokeActiveObject and CoDisconnectObject are
  the system's. The map object itself is what the running-object table
  holds and the Application object and the factory answer for IGameMap:
  GScreenClass derives from IGameMap (map/gscreenclass.h; 12-12, the
  face that stood in before is gone), its vtable pointer at +0x00 as in
  the executable, slot 3 MapClass::IsCellMapped (0x5656D0) and the
  GScreenClass stub 0x4C9150 below it. tests/w28e_binarycom_test
  drives all of it under Wine through ole32 and oleaut32 with
  independently declared slots (a stand-in WOLAPI chat object whose
  vtable is an array of __stdcall functions calls the game's sink back
  through OnNetStatus).
- The old deliberate changes (comments saying "Changed:") were audited
  12-06: each one that a mod or a damaged file could see is now the
  executable's behavior in the default build (faults, leaks, overruns,
  divides by zero) with the guard under Fixes (55 new FIXES.md
  rows: house loading, WAV reading, the sound mixer, LZO and LCW, themes,
  the ion blast, shroud and fog blits, IPX, the starting units, the VQA
  player); the rest are commented "Modelling:" (layout or memory no mod
  can see). The tests check both builds; the cases the executable faults
  on run only with the fixes. `IonRippleBump` (FootClass +0x6B4, was
  unknown_bool_6B4) is the ion blast's signed draw offset.
- Waves 29-31 (12-06) did the same for guards worded otherwise ("here a
  missing token reads as 0", "is skipped here"): about 270 more sites
  found by `re/briefs/deviations.py` and a wider scan, now the
  executable's default with the guard under Fixes (FIXES.md rows merged
  by `re/briefs/mergerows.py`). Plain `new` where the executable uses or
  checks operator new's answer became `new (std::nothrow)`. Test worlds
  get what the game always has instead of fault guards: map bounds of 20
  (the aircraft tracker divides by a twentieth), stand-in PadAircraft
  (tests/w29_padaircraft.h), a radar surface, the radar and tab button
  shapes, a font, the locomotor classes registered. SetCampaign and
  LoadProgress (coop campaign) and WDT Build_Grid, left with a throwing
  `new` where the executable uses the answer unchecked, became nothrow in
  wave 33.
- Mods made for the extension DLLs (loaded through Syringe) cannot attach
  to a rebuilt executable; the plan for running them through OpenYR's own
  community libraries, written clean-room from documentation and observed
  behavior, and the tag survey that comes first, is docs/LIBRARIES.md
  (design, 12-06).

## The VC6 toolchain (2026-12-08)

The owner supplied the two discs of the recipe (Visual Studio 6.0
Enterprise disc 1; TechNet August 1999, for SP3). `tools/vc6/setup.sh`
assembles the compiler from them without running an installer (into
~/toolchains/vc6-8447, Wine prefix ~/.wine-vc6) and `tools/vc6/run.sh cl
...` runs it; nothing of Microsoft's is in the repo. gamemd's Rich header
fits: 513 C++ objects and one C object of build 8447 (SP3's back end,
C2.DLL 12.00.8447, shipped as msvcep.dll; its front ends are 12.00.8472),
and the C runtime's 189 C, 12 C++ (8168) and 48 MASM 6.13.7299 objects,
the builds a test program linked with SP3's LIBCMT also gets. First byte
check: HouseClass::Clamp_To_Rect (0x506CD0), as src has it, compiles to
gamemd's 128 bytes with `/O2 /Gr`. How byte matching goes on from here is
the owner's decision.

## Byte matching (2026-12-09)

The owner started it: `tools/vc6/bytematch.py run [PATH...]` compiles src
with VC6 and compares every function it defines with gamemd's
(`show ADDRESS` lists both side by side; `recompare` after an index
changes; output in build-vc6/, git-ignored). src is C++20 and VC6 is
C++98, so `tools/vc6/translate.py` writes a copy VC6 takes; src stays the
one source. The translation:

- Enum classes become their integer type plus a struct of the
  enumerators (`E::X` is written `E_::X`); `static int const X = v;`
  members become enumerators; `>>` closing two templates becomes `> >`;
  hex floats, digit separators, `nullptr`, `std::` integer types, `u""`
  literals and `= {}` are spelled the C++98 way.
- Default member initializers move into every constructor's initializer
  list (a class with none gets the default constructor C++ would make):
  the executable's constructors set those members, so without this every
  such constructor would differ and reference members would not compile.
- `if constexpr (Fixes::Enabled)` keeps its carbon-copy branch.
- C++20's rewritten `a != b` gets an operator!= beside each operator==;
  a covariant override returns the type of the base that declares the
  function (VC6 has no covariant returns, so the original did the same
  and its callers cast).
- `new (std::nothrow)` and GameNew<T>(...) become plain `new`, which in
  VC6 answers null as the game's does; operator new and delete compare
  as the game's allocator (0x7C8E17, 0x7C8B3D).
- What VC6 cannot take (lambdas, `auto`, range-for, variadic templates,
  braced values, structured bindings) leaves that unit out: a header's
  inline function becomes its declaration. A unit VC6 rejects goes to
  build-vc6/drops.tsv and the file is compiled again, up to eight rounds.

A function's address comes from its `// gamemd` marker; a call, a global
(its `// 0xADDR`), a vtable (RTTI), an import, a string or a floating
constant compares by what it names. A function with identical copies
matches when one copy does.

First results, src/runtime (68 sources, all compiling): 444 of the
executable's functions match byte for byte, 18 match but for a symbol no
index has yet (vtables with no RTTI entry of that name in gamemd: eight
VectorClass instantiations, TClassFactory<TacticalClass>, RefCounted,
RefCountPtr; the unmarked destructors of SHAPipe, Base64Pipe and
Base64Straw; strncpy; EmptyNarrow and EmptyWide), 795 differ.
bullet, disklaser and radbeam: 69 match, 49 differ. `/Ob2` in place of
`/O2`'s `/Ob1` changes nothing (one function gained, one lost).

gamemd was built without `/GX`: only 15 of its functions install an
`fs:[0]` exception frame (a cluster at 0x6BB000-0x6BE000 and the CRT),
and with `/GX` VC6 will not inline a derived destructor into its scalar
deleting destructor, which gamemd does (0x42DB60). The matcher's options
are `/O2 /Gr /GR` (`run --options` tries others). That alone took
src/runtime from 444 matches to 565.

What the differences say so far (sources for later waves, not the tool):

- VectorClass<T> and DynamicVectorClass<T> were most of it (349 rows).
  Fixed the same day (src/runtime/vectorclass.h, each shape checked
  with VC6 first): storage is `new T[n]` / `delete[]`; ~VectorClass,
  VectorClass::SetCapacity and operator= are inline (the deleting
  destructors, DynamicVectorClass::SetCapacity and the copy constructors
  carry their bodies); GetItemIndex divides the unsigned byte distance;
  `if (capacity != 0)` and `if (Capacity == other.Capacity)` put the
  taken branch first; AddItem counts up before it stores; RemoveItem
  tests `index < Count` around the loop; DynamicVectorClass has one
  constructor with default arguments and assigns its members in the
  body; a caller's block gets its elements built in it (`new (items)
  T[n]`). SubzoneConnectionStruct and DistributionObject copy member by
  member with constructors of their own (GetItem copies through one
  address). The translator had turned `operator= = default` into an
  empty body (four types assigned nothing); it now leaves the implicit
  one. src/runtime matches 704 functions (from 444). Left: WaypointClass
  (gamemd's placement array new puts the count in front of a caller's
  buffer; waypointpathclass.cpp models that natively, which the generic
  shape cannot, since GCC adds no count to a placement array new),
  ConnectionData (default member initializers where gamemd's struct has
  no constructor), the specializations written before the shapes were
  known (UndoInfoStruct, Centroid, Wstring, DistributionObject's
  DynamicVectorClass::SetCapacity, whose element destructor gamemd calls
  out of line), and the Delete_* helpers.
- Some EmptyStubs end in `ret 8`: the original took two stack arguments
  (`__stdcall` or a member), ours are `__fastcall` free functions.
- CRCEngine and other functions converted from pseudocode compile to a
  different shape, as expected.

- TClassFactory (186 rows, 62 instantiations in runtime, 14 in
  locomotion): COM methods are `__stdcall` in gamemd (`this` on the
  stack, `ret 4`/`ret 0xC`), so its five methods carry
  OPENYR_SYSTEM_CALL (platform/systemcall.h: `__stdcall` on 32-bit
  Windows and in the VC6 copy, nothing elsewhere), as the WOL interfaces
  already did. AddRef and Release count through
  Platform_InterlockedIncrement/Decrement (platform/interlocked.h, a plain
  step natively); the translator's SYSTEM_IMPORTS turns such shims into
  the imports they stand for (InterlockedIncrement 0x7E11C8,
  InterlockedDecrement 0x7E11CC). QueryInterface compares ids with
  Platform_SameId, now one inline memcmp of the 16 bytes (IsEqualGUID:
  `repe cmpsd` in gamemd), against LocomotionClass::IID_IClassFactory
  (0x7F7CA0, one constant; the factory's own name for it is an alias).
  All 76 QueryInterface, AddRef, Release and LockServer bodies match;
  src/runtime matches 952 functions. CreateInstance waits for its T's
  headers to translate and for T::QueryInterface to be `__stdcall`.

- C runtime calls: the matcher resolves a call to a C function by
  ledger/library.tsv's crt names (125 of them; strncpy, wcslen, tolower
  ...). A file's own stand-in for one (the wide string helpers in
  wstring.cpp, since the native wchar_t is 4 bytes) is marked `// crt
  NAME` on the line above its definition; the translator calls NAME there
  in the VC6 copy and leaves the stand-in out. Only wstring.cpp is marked:
  WideCopy in wol.cpp and mainloop.cpp is a bounded copy and netsharechat's
  WideFind never finds the terminator, so a name alone does not say which
  function a helper is. The ledger lists 0x7CD7CE (wcscspn in wstring.cpp,
  called by WideWstring::Contains) as an unnamed runtime internal.
  src/runtime: 958 matches; bullet, disklaser and radbeam: 85 (from 69).

- The COM convention (2026-12-10): every COM method is `__stdcall` in
  gamemd (ObjectClass::Load 0x5F5E80 ends `ret 8`, AbstractClass::
  QueryInterface 0x410260 `ret 0xC`), so every one is declared with
  OPENYR_SYSTEM_CALL: IUnknown and IPersistStream on AbstractClass and
  every override (Fetch_ID, What_Am_I, Create_ID, Internal_Load and
  Internal_Save too), ILocomotion and IPiggyback in every locomotor, the
  connection point interfaces, IStream and the storage interfaces with
  CStreamClass, the swizzle manager, HouseClass's IHouse and IAIHouse,
  AircraftClass's IFlyControl, the WOL browser and its event sink,
  ITypeLib and the IUnknowns the exit code releases, MapClass's IUnknown
  (IGameMap's first three slots) and BaseClass's Load and Save. On 32-bit
  Windows GCC rejects an override whose convention differs from its
  base's ("conflicting type attributes", at the override), so a hierarchy
  changes in one commit, test stand-ins included; a definition outside
  the class takes its declaration's convention. Natively nothing changes.
  Seven commits by hierarchy (c32500f to 1e054b5) and a63dfc0; both test
  suites pass (1,849 native, 1,845 win32). The evidence was abi.py's
  (ECX never read, `ret` 4 x (arguments + 1)); its false positives are a
  `double` counted as one word (CRCEngine::operator()(double), RMG's
  CutCost, BandKey and InLayoutRect, PlaceTreePatch) and a by-value
  return's hidden pointer (the WDT options' Text). Left: the DirectX
  stand-ins (platform/d3d.h, ddraw.h, ddrawpalette.h, dsound.h) put the
  destructor first and leave slots out, and com.h's IStream declares only
  Read and Write (Read at +0x00, not +0x0C), so their callers need the
  system's slot layout first; INoticeSink is thiscall in gamemd (left
  alone); FootClass::Jumpjet_LocationClear may be `__stdcall`; for
  IsCellMapped, Read3Floats and IPXManagerClass::Idle (all "(?)") the
  `ret` takes one word more than our signatures, so the signatures are
  to check. Of the 1,062 functions with the evidence, 173 compile with
  an address in the whole-tree run: 49 match, 123 differ in their
  bodies. The common one is Load: gamemd builds the loading constructor
  in place (`new (this) T(NoInit)`, null-checked) and inlines it, four
  vtable pointers stored; ours calls ConstructNoInit. And AbstractClass
  has one vtable pointer here where gamemd's has four (+0x00 .. +0x0C:
  the main one, IRTTITypeInfo and two more; "one object stands for both
  pointers", Pack_Image keeps the saves exact), so in the VC6 copy every
  field of an AbstractClass descendant sits 0x10 lower than gamemd's
  (AITriggerTypeClass::Load swizzles +0xC8 where gamemd does +0xD8):
  the largest single cause of DIFFER left in the game classes.

The whole tree (2026-12-10): 1,077 sources; 1,010 compile in VC6 (twelve
rounds, six minutes at four jobs), 3,315 of gamemd's functions match, 4,291
differ, 192 unresolved. The first whole-tree runs had stopped early, for
reasons the subset runs never met: the compiler's output is not UTF-8
(bytematch reads it as cp1252, c17b82c); `near` and `far` are keywords to
VC6 (the translator renames them, f4e1765); and the retry rounds dropped
units of shared headers for errors not theirs, which removed VectorClass
and DynamicVectorClass themselves and failed every file using a vector.
Two rules now: an error VC6 met while instantiating a template (the
"while compiling class-template member function" note under it) drops
nothing, since the type argument is at fault and the note's location is
often nowhere near the use (c823738); and only the file of a unit's first
error and the source itself lose units in a round, since once VC6 has
lost its way in one header every header after it reports errors (80a905f;
runtime/pending.h's variadic templates had taken out audiolist.h, the
vector header and more). VC6 also instantiates every virtual member of a
class template where the class is instantiated, even at an extern
declaration, so an element type must be complete there and have what
operator== uses (`!=`): rmgcells.h includes UndoInfoStruct whole
(dbd85f0), uppervectors.cpp CellStruct's operators, and the translator
writes the `!=` of a friend `==` too. Scoped enums over int stay enums in
the VC6 copy (a namespace of enumerators and a typedef; VC6 takes an
opaque `enum type;`), so overloads that differ in one stay apart
(fbc2520). Left of the 67 failing sources: EventClass (38 files: its data
union holds structs with a CellStruct, which has constructors, and a
C++98 union member may not; the original must have kept a cell type
without one there; done 12-12, below), the WDT vectors of rc_ptr (18: the class is
instantiated before wdt.h declares its operator== specializations, and
rc_ptr has no `!=`), and single files (platform code, std::conditional_t,
file-local helpers the translator leaves out, such as aircraftmove.cpp's
CellOf with its `CellStruct{x, y}`).

- The interface layout (2026-12-10). AbstractClass has the executable's
  four bases (RTTI): COM::IPersistStream (IPersist, IUnknown) at +0x00,
  IRTTITypeInfo at +0x04 (What_Am_I, Fetch_ID, Create_ID), INoticeSink at
  +0x08 (Receive_Notice, 0x410580, Aircraft/Unit/Infantry override it) and
  INoticeSource at +0x0C (0x410590, `ret 4`) (5526677). HouseClass adds
  IHouse, IPublicHouse and COM::IConnectionPointContainer at +0x24, +0x28
  and +0x2C, AircraftClass IFlyControl at +0x6C0 (d82b39b); they are the
  only classes with more (rtti scan). IUnknown, IPersist, IPersistStream
  and IConnectionPointContainer live in namespace COM because the
  system's headers have the names (w28e_binarycom includes both). Every
  QueryInterface answers the interface pointer, so a null `this` answers
  null as the original's does; IPublicHouse's ID_Number and Name are
  IHouse's (the compiler's thunks are the executable's 0x510AB0 and
  0x510AC0), its three copies are Public_Category_Quantity,
  Public_Category_Power and Public_Base_Center sharing an inline body;
  Is_Power_Satisfied is __stdcall (it reads the house from the stack).
  VC6 offsets now are the executable's: sizeof(AbstractClass) 0x24,
  UniqueID 0x10, AbstractTypeClass::ID 0x24, BuildingClass::Type 0x520,
  HouseClass::Buildings 0x68, sizeof(FootClass) 0x6C0,
  sizeof(AircraftClass) 0x6D8. The matcher resolves a class's
  `vftable'{for `B'} (the first one too, and B with its COM namespace
  dropped) from the class hierarchy descriptor (bff660e). Whole tree:
  3,315 -> 3,543 -> 3,569 executable functions match, 4,291 -> 4,033
  differ, none lost. The stage showed a test fault: w19a deleted
  buildings still on their houses' lists, and Limbo's RecalcCenter read
  them freed (the game's announcement takes them off; bb58b55).
- The layout check (tools/vc6/layout.py, 4df8e6c): every member with a
  `// +0xNNN` comment measured with VC6 offsetof in the translated tree;
  it prints where the shift changes (the gap is before that member) and
  the classes not declared in the executable's order. 14 classes are not
  (RulesClass 52 of 721 members out of order, SessionClass 18 of 133,
  ScenarioClass 6 of 118, BuildingTypeClass 5 of 195, OwnerDrawDialog-
  Element, IsometricTileTypeClass, ThemeClass, WarheadTypeClass,
  UnitClass, TacticalClass, RadarClass, LightSourceClass and two more);
  about 280 shift changes in the rest. HouseClass's six gaps: a byte at
  +0x243, a dword at +0x2E4, a dword at +0x324 (after OwnedWeed), three
  bytes at +0x53D5, an int at +0x16080 (the double after it aligns to
  +0x16088) and a dword at +0x16098; the constructor (0x4F54A0) zeroes
  +0x243, +0x2E4, +0x53D5-7 and +0x16080. TechnoTypeClass loses 4 bytes
  at each list its comments call a YRpp TypeList: TypeList<T> is the
  executable's own template (14 instantiations with their own vtables,
  0x7E4DD8 for int), a DynamicVectorClass with one more dword (0x1C), and
  src declares those members DynamicVectorClass.
- Globals by reference: 74 class statics are declared `T & Name; //
  0xADDR`, bound to InitialValues storage, so every use in the VC6 copy
  loads a pointer first where the executable addresses the object (the
  first difference of HouseClass::Category_Quantity: TechnoClass::Array's
  Count is 0xA8EC88 in the executable).
- The map chain's COM base (12-12): GScreenClass derives from IGameMap,
  so the map object begins with its vtable pointer as in the executable
  (layout.py had every map member 4 bytes early); QueryInterface, AddRef
  and Release are GScreenClass's, slot 3 its stub and MapClass's
  IsCellMapped (the cell lookup written in line, on a member-wise copy of
  the position), the deleting destructor in line. Slots 5 to 21 and the
  layers' 55-slot vtables are still plain members. Sized before doing
  them: the executable calls the map through its vtable in two places
  (it calls the global object directly); of the chain's 365 functions
  (42 match) at most 77 call a slot through `this`, with about 20
  constructors and destructors that store the layers' vtables. Left
  behind EventClass's union and the WDT vectors, which kept 55 sources
  (1,868 functions) out of the compare.
- EventClass's union (12-12, 3f53f03): the cell and point members of
  PLACE, SPECIAL_PLACE, ANIMATION and SELLCELL are EventCell and
  EventPoint (event/eventclass.h), the layouts without constructors,
  filled and read member by member as the executable copies them. VC6
  had refused the union (C2620) and dropped the class, and with it the
  38 sources that use it. All 38 compile now: 376 more of gamemd's
  functions match and 613 more are compared, none lost.
- The WDT vectors and three translator gaps (12-12): rc_ptr compares by
  its pointer (== and !=), which VC6 needs for the generic vector bodies
  it compiles beside the specializations; template_closes splits `>>>`
  as three; cxxscan takes a `{` after a name in a constructor's
  initializer list as a brace initializer (it had ended the head there)
  and mem_init_braces writes `A{x}` as `A(x)`; a `T & T::operator=`
  declaration is no reference global.
- Whole tree after these (build-vc6-all3, 12-12): 1,065 of 1,077 sources
  compile (12 fail, from 71); 5,463 of gamemd's functions match (from
  4,833), 6,679 differ, 143 unresolved; none that matched was lost.
- COM interfaces without vtables: the executable's MIDL-made interfaces
  (IUnknown, IPersist, IPersistStream, IRTTITypeInfo, ILocomotion,
  IPiggyback, IFlyControl, IHouse, IPublicHouse, IAIHouse,
  IConnectionPointContainer, IGameMap) are __declspec(novtable): no
  constructor or destructor of a class built on them stores their
  vtables (AbstractClass's stores INoticeSink's and INoticeSource's, the
  only plain C++ interfaces). OPENYR_NOVTABLE (platform/systemcall.h)
  gives them the attribute under Microsoft's compiler; translate.py,
  layout.py, reorder.py and limits.py skip it in a class head. A sample
  of 12 folders: 13 more functions match (the deleting destructors,
  LocomotionClass's constructor, AbstractClass's NoInit constructor),
  none lost; AbstractClass's default constructor is left at the bit
  fields of +0x14.

Next (heavy runs from 01:00): HouseClass's gaps, TypeList<T> and the
members that are one, the rest of layout.py's list, the classes not in
the executable's order, the globals by reference, then the Load shape and
EventClass's union.

## Byte matching (2026-12-18)

The owner asked for more of the executable's bytes ("Our Competition has
gotten better results but they aren't making it open sourced"). The
translator first:

- Helpers of a file's own (an anonymous namespace, no `// gamemd`
  marker) are marked `inline` in the VC6 copy: the executable has their
  code in their callers, and VC6's /O2 inlines only functions marked so
  (OPENYR_VC6_INLINE_LOCAL=0 turns it off, to measure).
- `Pack_Image` and `Unpack_Image` (abstract/abstractclass.h) are not
  virtual in the VC6 copy: they are the save code's stand-in for the
  executable's memory image, not game functions, and as virtuals they put
  every slot after them two too late in every class below AbstractClass.
- tools/vc6/vtables.py compares every vtable a run's objects define, slot
  by slot, with the executable's (from its RTTI) and prints where each
  class first leaves it, and by how many slots: VC6 lays new virtuals out
  in declaration order (a name's overloads together, the last declared
  first), so a call through a slot matches only when the header declares
  them in the executable's order.
- Whole tree (build-vc6-t1 against build-vc6-all3): 5,463 -> 5,655 of
  gamemd's functions match, 6,679 -> 6,478 differ, 143 -> 166 unresolved
  (a helper now inlined brings its callee's unindexed symbols in); 190
  went from differ to match, 4 from missing to match. Two got worse,
  LayerClass::Sort and ObjectClass::SortsBefore: the +2 shift had hidden
  that ObjectClass's slots from 41 are declared out of the executable's
  order. vtables.py then: 977 of 1,016 vtables agree in every known slot
  (947 before), 39 off.
- The reference globals of the 12-12 list are done: translate.py's
  reference_global and collect_refs turn `T & X::Name = Y;` into the
  object itself in the VC6 copy.

Then the source, measured in a scratch copy of src first (each piece on
the files it touches, then the whole tree), no gamemd function worse:

- Virtual order. tools/vc6/vtorder.py HEADER CLASS sorts a class's new
  virtuals by their `// Slot N (+0xOFF)` comments (a name's overloads
  reversed, as VC6 lays them out); a comment over several declarations
  whose slots are not adjacent is split first. ObjectClass slots 41 to 52
  (12 of 78 places), TechnoClass 162 to 308 (128 of 129), FootClass from
  309 (25 of 27), BuildingClass (6 of 10); by hand: Surface slots 1 to 8,
  WinsockInterfaceClass, IPXGlobalConnClass's two Get_Packet overloads,
  and SwizzleManagerClass's destructor, which is no slot in the
  executable (no class deletes it through a base). BuildingTypeClass's
  CanPlaceHere stays where it is: it is the override of TechnoTypeClass
  slot 42, which that class does not declare yet.
- TechnoClass slots 229, 236 and 237 were plain members: AddPassenger,
  IsCloseEnoughToAttackCoords and IsCloseEnoughAuto are virtual now.
  FootClass's EnterAsPassenger (0x4DE630, YRpp's name) is AddPassenger's
  override and carries the base's name; UnitClass's Board, InfantryClass's
  transport entry and gamma2thieves call the slot instead of choosing the
  body by hand (the same bodies run).
- Timers: 16 file-local helpers have Westwood's shape (the time left read
  first, then the elapsed time compared with it); IsIronCurtained 0x41BF40
  compiles to the executable's bytes in that shape only.
- Conventions (platform/systemcall.h, Microsoft's 32-bit compiler only;
  the other builds keep their one convention): OPENYR_CALLBACK on 111
  window and dialog procedures, child-window enumerators and thread
  routines (each one's `ret` in the executable checked first: 16, 8, 4
  bytes; UI::RegisterWindow(HWND, LPARAM) is no callback) and on the
  platform's DialogProc, EnumChildProc, WindowProcedure and Thread_Create
  routine types; OPENYR_FASTCALL on 75 members that are the audio
  library's C functions in the executable (the object in ECX, the first
  argument in EDX) and 5 others. translate.py now keeps a `using X = R
  (MACRO *)(...)` alias: before, every OPENYR_SYSTEM_CALL alias was left
  out of the VC6 copy.
- Whole tree (build-vc6-t2 against build-vc6-t1): 5,655 -> 5,791 match,
  6,478 -> 6,329 differ, 166 -> 174 unresolved, none worse; against the
  12-12 baseline (build-vc6-all3) 5,463 -> 5,791, the two t1 had lost
  back. vtables.py: 1,005 of 1,016 vtables agree in every known slot; left
  are CStreamClass (its IStream base) and 10 the check pairs with the
  wrong table (the secondary interfaces of AircraftClass and the
  locomotors).

Next, by re/verify/firstdiff.py and convention.py on build-vc6-t2: 2,128
functions differ in their first byte (register choice and order: per
function), 174 pop more than here and 106 have other parameters (static
members that are thiscall members in the executable, NoInit constructors
written as helpers, dropped unused arguments), 17 pop nothing (__cdecl in
the executable), 7 virtual slots and 7 fastcall members left.

## Decisions of wave 33 (2026-12-07)

Byte matching waits for the VC6 compiler (the owner has none yet; the
recipe is in docs, nothing downloaded). Meanwhile wave 33 matches
behavior: `tools/oracle/match/run.sh` runs a converted function and the
executable's on the same inputs under Wine and compares what both leave.

- The host (`host.c`, linked at 0x300000) maps gamemd as the oracles do,
  runs its start-up (`_heap_init`, `_mtinit`, .CRT$XI, every .CRT$XCU) and
  loads `match.dll`: the cases linked with `build-win32/src/libopenyr.a`.
  Faults on either side are caught; a call still running after 4 s is cut
  off by a watchdog thread and counts as a timeout (a case stops after
  four). The executable runs in its own chop mode (x87 0xE7F); ours in
  FPU::Set_Chop_Mode, or round to nearest with `--nearest`. `abi.py`
  guesses a function's convention from re/text.dis. `known.txt` lists the
  differences that are the executable's garbage (an uninitialized stack
  word in a timer), by case and field.
- Plain functions have hand-written cases (`cases_*.cpp`). Methods are
  generated: `bridge.py` turns the headers' `// +0xNN` notes into a field
  visitor per class and the `// 0xADDR` notes into one visitor of the
  executable's globals; `rtti.py` reads gamemd's /GR RTTI for every
  class's vtables (by name; a member that holds a template's instance,
  DynamicVectorClass<T>, gets its vtables by matching GCC's name for the
  type). `methods.py` makes a case of every verified member function of the
  classes in `objects/methods.txt`: a scene of prototype copies paired
  with images (the prototype's values, then random ones), Rules and
  Scenario installed as our singletons, the call on both sides, then the
  answer, the writable arguments, every scene object and every global
  compared. Left out: COM entries (`__stdcall`, `this` on the stack: ECX
  never read) and the methods `objects/skip.txt` lists (those that delete
  their own object); it also gives a method's `this` offset (a function of
  a part of the object) and argument ranges (an unchecked index that
  would write outside the object on both sides).
- Header layout: `objects/cases_layout.cpp` checks that no two placed
  globals share a byte. MapClass::FloodSubzoneStack holds 63 pointers
  (ShoreOffsets follows at 0xABDB64), not 248; WOL::SinkModuleLocks is
  the ATL module's own lock count (Module +0x14, which the module's set-up
  0x7A2F30 zeroes), now one word. An array the conversion makes roomier
  than the executable, for its unbounded copies, is synced and compared
  only up to the next global.
- Found and fixed: the atan family's NaN answers (w33a); the CRC engine
  pads a short word inside its own staging buffer and keeps it (w33c; the
  value was always the same); WaypointPathClass::WaypointExistsAt reads
  the count before the waypoint (w33d: a null waypoint on an empty path);
  HouseClass::ForceEnd returns after Win (w11a had pinned the stamp the
  executable never makes); in HouseClass's FlagFactoryKind and
  SetFactoryKindFlag the infantry case has no break and sets the
  vehicles' (or ships') flag too (w33e; the hand-worked expectations had
  missed it); CanBuild reads the house's country inside each owner-mask
  check, after finding the mask set, as the executable does.
- The world: every type in AbstractTypeClass::Array (four tiberiums, a few
  building, unit, infantry and aircraft types made once) is adopted into
  each run, and the type arrays are placed globals, so the executable's
  arrays name the images. Reference globals (`static T & Name; // 0xADDR`)
  are bridged too, except where one is a part of an object global at the
  same distance (ArrayItems: Array.Items), which a second visit would
  overwrite. A vector's items go to the executable in its own heap
  (YRMemory::Allocate), since it may free or grow them, and are compared
  item by item; an object both sides make during a call (a planning path,
  a starting unit's record) is paired where a field first names it and
  compared as a pair.
- One case must not leak into the next: each scene keeps every global
  vector's items and count and puts them back (a CreateObject's building
  had stayed in our arrays and shifted every later case). A method case
  calls our method by its qualified name, as the executable's address is
  one class's function, not the object's override (AbstractTypeClass's
  ComputeCRC had run UnitTypeClass's). The executable's allocation for a
  vector is a guarded call too (a call cut off mid-update can leave its
  heap locked, and the next allocation spun forever), and our side
  catches C++ exceptions (a COM error thrown in a WOL method ended the
  host). `MATCH_TIMEOUT` sets the cut-off in seconds, `MATCH_TRACE` prints
  each run as it starts, and cases rebuild when a header they include
  changes. known.txt's `*` rows name a field of any object a call makes
  that its constructor leaves to the heap: AbstractFlags above the low
  three bits (0x410170 clears only those), AudioController::Unused. A
  pointer to text compares by the text (our constant and the executable's
  at two addresses), a bool by truth (the executable tests its byte for
  zero and may store any byte: SetTurretWeapon's weapon -1 gives
  IsChargeTurret the turret's low byte, which the FV reader reaches).
- Hosts hung now and then, at random, in a later case's allocation. The
  call watchdog took the age of a call as an unsigned tick difference,
  and the DLL stores the start tick `| 1`, a hair ahead of the
  watchdog's own tick at times: an age of 49 days, so a call was cut off
  as it began, sometimes inside a heap, which stayed half-updated. Ages
  are signed now. As further guards: the scene's objects and images live
  in an arena of their own (VirtualAlloc, a guard page at its end), not
  our heap, so a call that frees a scene object or writes past one
  cannot break the heap's records; a stall guard in match.dll ends a
  host that shows no progress for `MATCH_STALL` seconds (180) outside a
  call, printing the case, the run, the stuck address and the code words
  on its stack, and run.sh starts the host again after that case
  (`--after`); `MATCH_HEAPCHECK` validates every heap after each run.
  The guard itself once hung writing its report: the loader's fault
  handler (tools/oracle/loader.h) sent every thread's fault to the
  guarded call's recovery point, on the calling thread's stack. It now
  takes only the faults of the thread inside `call_guarded`, and the
  guard writes the report from a thread of its own, 15 s at most. The type classes'
  scenes hold a house and its type too (a house argument had always been
  null), and the random fields the code indexes unchecked stay in range:
  a building's foundation (the size tables), a house's planning path,
  AI difficulty and enemy, the scenario generator's Next1 and Next2 (a
  random one had Randomizer::Random write its number into other objects,
  the "differences" AI_Think, CreateObject and SpawnAtMapCoords showed), a
  techno type's SpeedType (the ground costs' columns), the rules'
  SpeakDelay (GameOptionsClass::GetAnimSpeed reads the executable's image
  far from its table for a negative count, which the conversion models
  only around the table); unchecked index arguments (waypoints, turret
  weapons, animation states) stay inside their arrays.
  AircraftTypeClass::CreateObject never runs on the executable's side:
  its locomotor is a COM object, and the host registers none of the
  executable's class factories.
- HouseClass, first full run (186 cases): 129 match, 12 differ, 30 never
  ran (the executable faults on every input the scene gives: no units,
  cells or factories yet), 15 not run (static, or a return type the driver
  does not take). Of the twelve: two conversion bugs (above), one text
  (below), three harness gaps (objects made by the call, vectors' items,
  an unbounded index), three timers started with an uninitialized stack
  word (known.txt), and out-of-range writes both sides make at random
  field values (AI_Think, 11 runs of 800; laid out differently, they land
  on different fields: the scenario generator's indexes, kept in range
  since).
- BuildingClass, UnitClass and FactoryClass (285 cases) joined the
  method cases, and the house cases' scenes gained a building, a unit, a
  factory and the unit's locomotor. The world grew with them: two
  weapons on every techno type (a warhead and a projectile each), a
  512 x 512 cell table with a 4 x 4 block of real cells at the origin,
  one zone, a map 2 cells wide (the cell iterator walks six cells and
  ends at a null one; width 0 walked off the table), a radar surface,
  the colour schemes, Tactical, a pad aircraft that docks at an
  airfield, a planning token for every techno. Harness lessons: a
  pointer the executable keeps to a locomotor names its ILocomotion
  part (the object + 4); a CellStruct reference argument is a short
  list ending at (0x7FFF, 0x7FFF) (Destory walks foundations); each
  copy owns its vectors' storage (shared storage kept a run's stale
  radio links); vectors of plain structs go to the executable item by
  item and compare field by field (padding); RTTI names follow the
  executable's (`Cell`, `Tactical`). The world's once-made objects are
  made before a scene first looks at the globals' vectors: the types
  suite hung at run 1 because its first scene made the techno types,
  UnitTypeClass::Array had no storage at that look and kept the scene's
  freed copies. That hang was a fault in the harness itself, which
  the loader's handler sent to a stale recovery frame and Wine then
  handed to its debugger; the loader now takes only faults inside a
  guarded call, and the host reports any other ("FAULTED in run N
  outside a call") and starts again after the case. More fields kept
  in range (each read unchecked): a house's own index (a cell's 24
  sensor counters), missions (the 32 mission controls), a building's
  animation state (six frame sets), a techno type's index (the houses'
  counters grow to it). known.txt's `any` rows name a field in every
  case: CDTimerClass's clock word, which carries no data and which the
  executable fills from its stack when it copies a timer.
  Conversion bugs found: FactoryClass::ComputeCRC skipped the reads the
  executable makes for its compiled-out log, where a factory without an
  object or an owner faults (made again; FIX FactoryCRCNoObject leaves
  them out); ForgetBaseNode read the building's type before testing the
  plan's count.
- Wave 33's last runs (2026-12-08, 300 runs a case): BuildingClass,
  UnitClass and FactoryClass, 285 cases: 277 match, none differ, none
  never ran, 8 not run; HouseClass, 207 cases: 175 match, none differ,
  15 never ran, 17 not run; the type classes with TiberiumClass,
  RulesClass, ScenarioClass and the layout check, 179 cases: 118 match,
  none differ, 27 never ran, 34 not run. No host stalled.
- InfantryClass and AircraftClass (2026-12-08 and 09, 107 cases; every
  object scene holds a unit, a soldier and an aircraft with their
  locomotors). The night's 300-run suites left nine cases differing, each
  in one or two runs of 300. Triage tools: `MATCH_FAULTREGS` also prints
  the conversion's stack at a fault or a timeout (the loader copies the
  faulting thread's stack, the watchdog the stuck one's); a pointer
  difference names the paired object it points into; `MATCH_PEEK=ADDR,...`
  prints executable words at each difference; `MATCH_PROBE=ADDR,+OFF,...`
  with `MATCH_PROBE_RUN=N` puts int3 probes at executable addresses and
  match.dll offsets (nm's, less the image base) for that one run,
  printing the registers, ST(0) and the stack at each hit, and
  `MATCH_WATCH=ADDR` adds a write watch (DR0) on an executable word from
  the run's first hit. A case's runs replay alone (its seed is its
  address's), so one input can be probed again and again.
  Conversion bug, found by probing both sides of run 219:
  AircraftClass::Fire, Mission_ParaDropOverfly, Mission_Unload (twice)
  and UnitClass's destructor tested the passenger count (+0x114) where the
  executable tests the list's head (+0x118); FIX AircraftUnloadNoPassenger
  and FIX UnitPassengerCountHang guarded a null and an endless loop the
  executable never reaches and are gone. Harness gaps: a foot's
  PlanningPathIdx indexes the current player's 12 paths unchecked
  (UpdatePosition read past them, each side its own word); the rules'
  LandingSearchRange made millions of landing rings (Good_Landing_Spot and
  Mission_Move_Carryall timed out at 4 s and match at 60 s; at most 256
  rings now); a locomotor's RefCount of 0 let the executable's IPersist
  release in FootClass::SetDestination delete it (the conversion asks the
  locomotor itself; a count the game never has: 1 at least now); a
  locomotor's Owner and LinkedTo named a building, through which
  WalkLocomotionClass::Is_Ok_To_End reads IsAttackedByLocomotor unchecked
  (each side its own layout's byte; they name a foot or none now).
  skip.txt: PlayAnim's sequence argument stays in -1..41, and
  AircraftClass::Receive_Notice runs on its interface at +0x8. The
  replays of all nine match, 300 runs each. The suites again (12-09
  morning, 300 runs a case): InfantryClass and AircraftClass, 137 cases:
  130 match, none differ, 3 never ran, 4 not run; BuildingClass,
  UnitClass and FactoryClass, 286: 278 match, none differ, 8 not run;
  HouseClass, 209: 177 match, none differ, 15 never ran, 17 not run; the
  types, 179: 118 match, none differ, 27 never ran, 34 not run. No host
  stalled. (The night's "107 cases" for the foot suite counted only the
  cases after its last restart.) Two more harness gaps first. A techno's CurrentWeaponNumber indexes its type's 18
  weapons unchecked (GetWeapon), and a random one read past them, each
  side its own memory (InfantryClass::IronCurtain run 255 faulted in
  ReceiveDamage's Suicide test, only after the house suite's earlier cases):
  in 0..17 now. AircraftClass::Scatter and SetDestination "stalled": the
  host's main thread had ended. A recursion in the executable (0x418E58,
  0x4D94B3, 0x486863) overflowed the stack, which was handled, but Wine
  leaves no guard page after one, and the next overflow, with no room
  left to raise it, ended the thread. The stall guard could not say so (a
  dead thread cannot be suspended; it reports that and the exit code
  now). The host keeps 64 KB for the handler (SetThreadStackGuarantee),
  and a guarded call that overflowed puts the guard page back, as
  _resetstkoflw does; MATCH_TRACE prints each guarded call's fault.
- The base classes (2026-12-09): ObjectClass, MissionClass, RadioClass,
  TechnoClass and FootClass run on the unit prototype (methods.txt), 426
  cases. The generated cases are compiled in eight parts, four at a time
  under the build lock once (`MATCH_PARTS`, `MATCH_JOBS`; one file of
  every class's cases took over 18 minutes with them). A reference to a
  pointer (`AbstractClass *&`, RadioClass::ReceiveCommand's answer) is a
  pointer variable on our side and a word of the executable's, compared
  after the call. A case whose qualified call the compiler rejected runs
  through the member pointer; for a virtual method that is the
  prototype's override (ReceiveCommand ran as UnitClass's and "differed"),
  so such a case is not run now (GCC's member pointer to a virtual
  function is odd). The 50-run pass: 391 match, 12 differ. Ten were
  index arguments the harness gave unchecked: a weapon's (GetROF,
  GetWeaponRange, Fire, GetFireError, IsCloseEnough, UseHighArc ...;
  0..17 in skip.txt, GetFLH -5..17 for AlternativeFLH) and a planning
  path's (AssignPlanningPath, -1..11). Conversion bug, from
  IsCloseEnoughToAttackCoords (the executable's InvalidCell written once
  more, by GetZPos in InRange): CellClass did not override IsOnFloor
  (slot 20, which the executable fills with Tile_Is_NotWater, 0x4867E0),
  so a cell target asked through AbstractClass answered false and
  TechnoClass::InRange measured to it without the ground's height
  (force-fire and artillery at the ground). `tools/oracle/match/
  vtaudit.py` then compared the vtables of all 265 classes both sides
  have, slot by slot by method name and owning class: no other missing
  or extra override (AircraftClass::Limbo forwards to FootClass's).
  The 300-run pass found the rest in the harness, none in the
  conversion: the tactical view's SelectableCount kept in 0..500
  (AddSelectable wrote past its array: DrawAgain); AbstractFlags' kind
  bits follow the object's class (a random techno bit on a house made
  SetTarget read the house's "bunker" through each side's layout:
  Override_Mission); an answer that is a field of a null object on both
  sides (GetWeapon on a null type, 0x898 there) is a match, its offset
  each layout's own; the RadBeam constructor (0x6593F0) leaves +0x14 and
  +0x5C on to the heap (known.txt: FireRadBeam). The last cluster
  (KillPassengers and GetCrew differing only after the voxel draws) was
  the address space: DrawCachedVoxel faults in the executable each run
  (no convert in the scene) and leaks its buffers, 1.8 GB in 300 runs,
  and every later case got null from the executable's allocator for its
  vectors' images. The host now checks every eight runs and, below
  512 MB, reports the runs done and ends (run.sh starts it again after
  that case); MATCH_TRACE prints the space left each run. The 300-run
  pass then: 428 cases, 410 match, 0 differ; 9 never ran (the voxel
  draws, the electric bolts, radar tracking, GetZAdjustment and
  RideDropPod: the executable faults on what the scene lacks) and 9 are
  static functions, not run.
- Strings: `tools/check_strings.py` checks every literal tied to an
  address and every code literal the executable nearly holds. It found
  StringTable's fatal text ("initilaized", the executable's spelling), the
  EVA line EVA_NewRallyPointEstablished (the conversion asked for a voice
  that does not exist), "Direct Sound Driver V2.0", the WOLAPI registry
  key's trailing backslash (the registry stand-ins now drop it, as the
  system does) and ten debug texts cut short or reworded.

## Naming

Ghidra's `FUN_00401000` names are replaced with real names as functions are
understood. A name is recorded in the ledger's `name` column together with
where it came from: the pseudocode itself, a string it uses, or a published
address list. A name is never invented from another engine's source.
