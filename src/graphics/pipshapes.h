#pragma once

// The pip shapes the game loads at start-up (YRpp FileSystem.h): the
// selection bracket (PIPBRD.SHP) and the pips of health bars, veterancy
// and cargo (PIPS.SHP). Their loader (0x5F76B0) is not converted; null
// until something sets them. They live here until the file system's
// globals have a home (MERGE).

struct SHPStruct;

namespace FileSystem {

extern SHPStruct * PIPBRD_SHP; // 0xAC1478
extern SHPStruct * PIPS_SHP;   // 0xAC147C
extern SHPStruct * PIPS2_SHP;  // 0xAC1480  the ammo and small pips (PIPS2.SHP)

} // namespace FileSystem
