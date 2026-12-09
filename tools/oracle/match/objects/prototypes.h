// The prototypes the method cases copy (cases_objects.cpp makes them):
// each declared here so every case file sees the specialization.
#pragma once

#include "bridges.gen.h"
#include "runtime/crc.h"

namespace Match {

template<> AircraftClass * Prototype<AircraftClass>();
template<> AircraftTypeClass * Prototype<AircraftTypeClass>();
template<> BSurface * Prototype<BSurface>();
template<> BuildingClass * Prototype<BuildingClass>();
template<> BuildingTypeClass * Prototype<BuildingTypeClass>();
template<> FactoryClass * Prototype<FactoryClass>();
template<> FlyLocomotionClass * Prototype<FlyLocomotionClass>();
template<> HouseClass * Prototype<HouseClass>();
template<> HouseTypeClass * Prototype<HouseTypeClass>();
template<> InfantryClass * Prototype<InfantryClass>();
template<> InfantryTypeClass * Prototype<InfantryTypeClass>();
template<> RulesClass * Prototype<RulesClass>();
template<> ScenarioClass * Prototype<ScenarioClass>();
template<> TacticalClass * Prototype<TacticalClass>();
template<> TeleportLocomotionClass * Prototype<TeleportLocomotionClass>();
template<> TiberiumClass * Prototype<TiberiumClass>();
template<> UnitClass * Prototype<UnitClass>();
template<> UnitTypeClass * Prototype<UnitTypeClass>();
template<> WalkLocomotionClass * Prototype<WalkLocomotionClass>();

template<> void Sanitize<CRCEngine>(CRCEngine &);
template<> void Sanitize<RulesClass>(RulesClass &);
template<> void Sanitize<ScenarioClass>(ScenarioClass &);
template<> void Sanitize<TacticalClass>(TacticalClass &);
template<> void Sanitize<HouseClass>(HouseClass &);
template<> void Sanitize<BuildingClass>(BuildingClass &);
template<> void Sanitize<UnitClass>(UnitClass &);
template<> void Sanitize<InfantryClass>(InfantryClass &);
template<> void Sanitize<AircraftClass>(AircraftClass &);
template<> void Sanitize<BuildingTypeClass>(BuildingTypeClass &);
template<> void Sanitize<UnitTypeClass>(UnitTypeClass &);
template<> void Sanitize<InfantryTypeClass>(InfantryTypeClass &);
template<> void Sanitize<AircraftTypeClass>(AircraftTypeClass &);
template<> void Sanitize<TeleportLocomotionClass>(TeleportLocomotionClass &);
template<> void Sanitize<WalkLocomotionClass>(WalkLocomotionClass &);
template<> void Sanitize<FlyLocomotionClass>(FlyLocomotionClass &);

} // namespace Match
