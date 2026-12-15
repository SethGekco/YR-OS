// Library Delta 4 (Phobos 0.4): trigger events 601, 602, 604 and 605
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// 601 and 602: the house of the event's number (a country's index, or
// a player slot 4475 to 4482) owns at least one techno of the type it
// names, or none (counted as Ares' 81 and 82 count, every techno of the
// array; those two ask the trigger's owner). Asked every frame (the
// logic's). 604 and 605: a techno entering the cell (or the object) the
// event is on (gamemd's EnteredBy raise) whose type is the one named, or
// one of the [AITargetTypes] list the event names by number (Delta 3's
// lists); of the house numbered as above, -1 any, -2 the trigger's
// owner. Like EnteredBy it then stays sprung and takes the entering
// object's house.

#include "library/delta4.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta3.h"
#include "object/objectclass.h"
#include "techno/technoclass.h"
#include "trigger/teventclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>

namespace Library {
namespace Delta4 {

namespace {

int const EnteredBy = 1;

TechnoTypeClass const * Named(char const * name)
{
	int index = UnitTypeClass::FindIndex(name);
	if (index >= 0) {
		return UnitTypeClass::Array.Items[index];
	}
	index = InfantryTypeClass::FindIndex(name);
	if (index >= 0) {
		return InfantryTypeClass::Array.Items[index];
	}
	index = AircraftTypeClass::FindIndex(name);
	if (index >= 0) {
		return AircraftTypeClass::Array.Items[index];
	}
	index = BuildingTypeClass::FindIndex(name);
	return index >= 0 ? BuildingTypeClass::Array.Items[index] : nullptr;
}

// The event's house: a player slot or a country's index.
HouseClass * Event_House(int value)
{
	if (HouseClass::Index_IsMP(value)) {
		HouseClass * const house = HouseClass::FindByPlayerAt(value);
		return house != nullptr && !house->Defeated ? house : nullptr;
	}
	return HouseClass::FindByCountryIndex(value);
}

bool Owns(HouseClass const * house, TechnoTypeClass const * type)
{
	DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array;
	for (int i = technos.Count - 1; i >= 0; --i) {
		TechnoClass const * const techno = technos.Items[i];
		if (techno->GetTechnoType() == type && techno->Owner == house) {
			return true;
		}
	}
	return false;
}

} // namespace

unsigned Event_Attach(int kind)
{
	if (!In_Series()) {
		return 0u;
	}
	switch (kind) {
	case 601:
	case 602:
		return 0x10u; // the logic's
	case 604:
	case 605:
		return 1u | 2u; // a cell's or an object's, as EnteredBy
	default:
		return 0u;
	}
}

int Event_Occured(TEventClass * event, int raised, HouseClass * house, ObjectClass * object, bool * persistent)
{
	if (!In_Series() || event == nullptr) {
		return -1;
	}
	int const kind = event->EventKind;
	if (kind == 601 || kind == 602) {
		HouseClass const * const subject = Event_House(event->Value);
		TechnoTypeClass const * const type = Named(event->String);
		if (subject == nullptr || type == nullptr) {
			return 0;
		}
		return Owns(subject, type) == (kind == 601) ? 1 : 0;
	}
	if (kind != 604 && kind != 605) {
		return -1;
	}
	if (raised != EnteredBy || Unsorted::ArmageddonMode || object == nullptr
		|| (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return 0;
	}
	TechnoClass const * const techno = static_cast<TechnoClass const *>(object);
	if (event->Value == -2) {
		if (house == nullptr || techno->Owner != house) {
			return 0;
		}
	} else if (event->Value != -1) {
		HouseClass const * const subject = Event_House(event->Value);
		if (subject == nullptr || techno->Owner != subject) {
			return 0;
		}
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return 0;
	}
	bool const matches = kind == 604 ? Named(event->String) == type
									 : Delta3::In_Target_List(std::atoi(event->String), type->ID);
	if (!matches) {
		return 0;
	}
	if (persistent != nullptr) {
		*persistent = true;
	}
	event->House = object->GetOwningHouse();
	return 1;
}

} // namespace Delta4
} // namespace Library
