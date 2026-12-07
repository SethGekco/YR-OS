#pragma once

// Not a test: [General] PadAircraft as the game's rules always have it.
// BuildingTypeClass's two costs (GetCost 0x45ED50, GetActualCost
// 0x45EDD0) read the first two pad aircraft and the first one's first
// dock unchecked: a fault on rules without them (FIX
// BuildingTypeCostPadAircraftBound). Fill gives rules whose list is empty
// two aircraft types (made once, never destroyed) whose one dock is no
// building (null), so no building type's cost changes.
#include "aircrafttype/aircrafttypeclass.h"
#include "rules/rulesclass.h"

namespace W29PadAircraft {

inline AircraftTypeClass * Make()
{
	auto * const type = new AircraftTypeClass;
	type->Dock.AddItem(nullptr);
	return type;
}

inline void Fill(RulesClass & rules)
{
	static AircraftTypeClass * const pads[2] = {Make(), Make()};
	if (rules.PadAircraft.Count == 0) {
		rules.PadAircraft.AddItem(pads[0]);
		rules.PadAircraft.AddItem(pads[1]);
	}
}

} // namespace W29PadAircraft
