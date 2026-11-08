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

} // namespace GroundType
