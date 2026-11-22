#pragma once

// The pip shapes the game loads at start-up (YRpp FileSystem.h): the
// selection bracket (PIPBRD.SHP), the pips of health bars, veterancy and
// cargo (PIPS.SHP), the ammo and small pips (PIPS2.SHP) and the talk
// bubbles (TALKBUBL.SHP), loaded by Load_Pip_Shapes; null until then.
// They live here until the file system's globals have a home (MERGE).

struct SHPStruct;

namespace FileSystem {

extern SHPStruct * PIPBRD_SHP;   // 0xAC1478
extern SHPStruct * PIPS_SHP;     // 0xAC147C
extern SHPStruct * PIPS2_SHP;    // 0xAC1480  the ammo and small pips (PIPS2.SHP)
extern SHPStruct * TALKBUBL_SHP; // 0xAC1484

// (?) Whether the loader read each of the four shapes from a file of its
// own (FileClass::ReadWholeFile answered a block, which is then the
// game's to free) rather than finding it in an archive
// (MixFileClass::Retrieve). In the order of the four pointers. Named by
// behavior.
extern bool PIPBRD_SHP_Allocated;   // 0xAC1488
extern bool PIPS_SHP_Allocated;     // 0xAC1489
extern bool PIPS2_SHP_Allocated;    // 0xAC148A
extern bool TALKBUBL_SHP_Allocated; // 0xAC148B

// (?) Each of the four shapes not loaded yet: the loose file read whole
// (RawFileClass, FileClass::ReadWholeFile), its flag set when that gave a
// block; otherwise the archives' copy (MixFileClass::Retrieve, not as a
// shape). The start-up (Game::Init_Bulk_Data) calls it six times, in the
// places of the type classes' one-time loaders (it is what
// ObjectTypeClass's would be). Named by behavior.
void Load_Pip_Shapes();

// (?) The four shapes given up: each one whose flag is set is freed when
// it is not null and its flag cleared; the pointers are kept (they then
// name freed blocks). Game::FreeGameData calls it. Named by behavior.
void Free_Pip_Shapes();

} // namespace FileSystem
