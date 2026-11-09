#pragma once

#include "cell/cellclass.h"

// The ground kinds by name (the ledger's GroundType; YRpp puts the lookup
// on MapClass). The names are the executable's table at 0x81DA28, in
// LandType order: "Clear", "Road", "Water", "Rock", "Wall", "Tiberium",
// "Beach", "Rough", "Ice", "Railroad", "Tunnel", "Weeds".
namespace GroundType {

// The LandType named `name` (case-insensitive), or LandType::None for an
// unknown name, "<none>" or null.
LandType GetLandTypeFromName(char const * name);

// The twelve names, indexed by LandType.
extern char const * const LandNames[12]; // 0x81DA28

// What the rules say about one ground kind (YRpp GroundType): the speed
// multipliers per SpeedType, and whether buildings (and ore) may go on it.
// The rules reader that fills the table is not converted; until then every
// entry is zero.
struct Data
{
	float Cost[8] = {};     // +0x00
	bool Buildable = false; // +0x20
};

// One entry per LandType (0x24 bytes each in the executable).
extern Data Array[12]; // 0x89EA40

} // namespace GroundType
