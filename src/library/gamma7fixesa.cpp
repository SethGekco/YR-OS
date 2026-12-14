// Library Gamma 7 (Ares 0.A): fixes (bugfixes/type1/aircraftdock,
// behindanimopentopped; type2/playeratx): an aircraft's cursor over any of
// its Dock= buildings, no Behind animation for an open-topped transport's
// passengers, map events naming a multiplayer slot; gamma7.h.

#include "library/gamma7.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "techno/technoclass.h"

namespace Library {
namespace Gamma7 {

namespace {

// The house of a multiplayer slot number still in the game; null when the
// slot is empty or its house defeated.
HouseClass * Live_Player_At(int value)
{
	HouseClass * const house = HouseClass::FindByPlayerAt(value);
	return house != nullptr && !house->Defeated ? house : nullptr;
}

bool Slot_Number(int value)
{
	return In_Series() && HouseClass::Index_IsMP(value);
}

} // namespace

bool Dock_Cursor(AircraftTypeClass const * type, BuildingTypeClass const * building, bool fallback)
{
	if (!In_Series() || type == nullptr) {
		return fallback;
	}
	for (int i = 0; i < type->Dock.Count; ++i) {
		if (type->Dock.Items[i] == building) {
			return true;
		}
	}
	return false;
}

bool No_Behind_Mark(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr && techno->InOpenToppedTransport;
}

HouseClass * Event_House(int value)
{
	return Slot_Number(value) ? Live_Player_At(value) : HouseClass::FindByCountryIndex(value);
}

int Event_House_Index(int value)
{
	if (!Slot_Number(value)) {
		return value;
	}
	HouseClass const * const house = Live_Player_At(value);
	return house != nullptr ? house->ArrayIndex : -2; // -2: no house's
}

bool Event_Without_House(int value)
{
	return !Slot_Number(value);
}

} // namespace Gamma7
} // namespace Library
