#include "library/beta2.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/beta4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "types/technotypeclass.h"

#include <cstring>

// Not game functions: library Beta 2's crews
// (NPatch_Docs_Pilot_from_destroyed_aircraft.htm); beta2.h.

namespace Library {
namespace Beta2 {

namespace {

// A techno type's CrewType=, by its ID.
struct CrewKeys
{
	char ID[0x18 + 1];
	InfantryTypeClass * Crew;
};
DynamicVectorClass<CrewKeys *> Crews;

CrewKeys * Keys_Of(char const * id)
{
	for (int index = 0; index < Crews.Count; ++index) {
		if (std::strcmp(Crews.Items[index]->ID, id) == 0) {
			return Crews.Items[index];
		}
	}
	return nullptr;
}

} // namespace

namespace {

void Read_Crew_Type(TechnoTypeClass const * type, INIClass * ini)
{
	char value[0x20];
	if (ini->ReadString(type->ID, "CrewType", "", value, sizeof(value)) == 0) {
		return;
	}
	CrewKeys * keys = Keys_Of(type->ID);
	if (keys == nullptr) {
		keys = new CrewKeys;
		std::memset(keys->ID, 0, sizeof(keys->ID));
		std::strncpy(keys->ID, type->ID, sizeof(keys->ID) - 1);
		Crews.AddItem(keys);
	}
	// "CrewType= supports only infantry types", "InfantryType must be
	// defined in the list": another name gives none (the sides' crews).
	int const index = InfantryTypeClass::FindIndex(value);
	keys->Crew = index != -1 ? InfantryTypeClass::Array.Items[index] : nullptr;
}

} // namespace

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Crew_Type(type, ini);
	Read_Bay_Keys(type, ini);
}

InfantryTypeClass * Crew_Type(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Crews.Count == 0) {
		return nullptr;
	}
	CrewKeys const * const keys = Keys_Of(type->ID);
	return keys != nullptr ? keys->Crew : nullptr;
}

InfantryClass * Aircraft_Crew(AircraftClass * aircraft, bool preventPassengerEscape)
{
	if (!In_Series() || aircraft == nullptr) {
		return nullptr;
	}
	AircraftTypeClass const * const type = aircraft->Type;
	// As a vehicle's crew leaves its wreck (UnitClass::ReceiveDamage): a
	// Crewed= type with no passengers, the rules' CrewEscape the chance.
	if (preventPassengerEscape || !type->Crewed || type->Passengers != 0) {
		return nullptr;
	}
	int const drawn = ScenarioClass::Instance->Random.RandomRanged(0, 0x7FFFFFFE);
	// Beta 6 (NPSE 2.0): an IsCrewed=yes type's own CrewEscape=.
	if (FPU::Chop_Multiply(static_cast<double>(drawn), 0x1.0000000400000p-31)
		>= Beta4::Crew_Escape(type, RulesClass::Instance->CrewEscape)) {
		return nullptr;
	}
	InfantryTypeClass * const crew = aircraft->GetCrew();
	if (crew == nullptr) {
		return nullptr;
	}
	// One, down by parachute from where the aircraft is ("if possible": a
	// cell the soldier cannot stand in, a building's among them, gives
	// none, as gamemd's paradrop drops none there).
	InfantryClass * const survivor = GameNew<InfantryClass>(crew, aircraft->Owner);
	CoordStruct const here = aircraft->Location;
	if (!survivor->SpawnParachuted(here)) {
		delete survivor;
		return nullptr;
	}
	survivor->Health = ScenarioClass::Instance->Random.RandomRanged(5, survivor->Type->Strength / 2);
	return survivor;
}

void Reset_Crews()
{
	for (int index = 0; index < Crews.Count; ++index) {
		delete Crews.Items[index];
	}
	Crews.Clear();
}

} // namespace Beta2
} // namespace Library
