// The prototypes the method cases copy (cases_objects.cpp makes them):
// each declared here so every case file sees the specialization.
#pragma once

#include "bridges.gen.h"
#include "runtime/crc.h"

namespace Match {

template<> AircraftTypeClass * Prototype<AircraftTypeClass>();
template<> BuildingTypeClass * Prototype<BuildingTypeClass>();
template<> HouseClass * Prototype<HouseClass>();
template<> HouseTypeClass * Prototype<HouseTypeClass>();
template<> InfantryTypeClass * Prototype<InfantryTypeClass>();
template<> RulesClass * Prototype<RulesClass>();
template<> ScenarioClass * Prototype<ScenarioClass>();
template<> TiberiumClass * Prototype<TiberiumClass>();
template<> UnitTypeClass * Prototype<UnitTypeClass>();

template<> void Sanitize<CRCEngine>(CRCEngine &);
template<> void Sanitize<RulesClass>(RulesClass &);
template<> void Sanitize<ScenarioClass>(ScenarioClass &);
template<> void Sanitize<HouseClass>(HouseClass &);
template<> void Sanitize<BuildingTypeClass>(BuildingTypeClass &);
template<> void Sanitize<UnitTypeClass>(UnitTypeClass &);
template<> void Sanitize<InfantryTypeClass>(InfantryTypeClass &);
template<> void Sanitize<AircraftTypeClass>(AircraftTypeClass &);

} // namespace Match
