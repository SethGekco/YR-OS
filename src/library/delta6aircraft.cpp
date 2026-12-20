// Library Delta 6 (Phobos 0.5): aircraft; delta6.h.
//
// "Implement CurleyShuffle for AircraftTypes": an AircraftType's own
// CurleyShuffle= ([General]'s, gamemd's only one, when not given): in
// AircraftClass::Mission_Attack, after a run that cannot fire now, yes
// turns and comes again (status 1), no goes round (status 4).

#include "library/delta6.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "ini/iniclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<TechnoTypeClass const *, bool> shuffles; // CurleyShuffle=

} // namespace

void Read_Aircraft_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::AircraftType
		|| !ini->Exists(type->ID, "CurleyShuffle")) {
		return;
	}
	auto const found = shuffles.find(type);
	shuffles[type] = ini->ReadBool(type->ID, "CurleyShuffle", found != shuffles.end() && found->second);
}

bool Curley_Shuffle(AircraftClass const * aircraft, bool general)
{
	if (!In_Series() || aircraft == nullptr || shuffles.empty()) {
		return general;
	}
	auto const found = shuffles.find(aircraft->Type);
	return found != shuffles.end() ? found->second : general;
}

void Reset_Aircraft()
{
	shuffles.clear();
}

} // namespace Delta6
} // namespace Library
