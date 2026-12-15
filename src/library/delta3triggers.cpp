// Library Delta 3 (Phobos 0.3), batch d-9c: trigger actions 505 and 506
// (a [SuperWeaponTypes] weapon fired at a cell or at a waypoint) and event
// 600 (the shield of the attached object is broken). delta3.h tells the
// hooks; actions 500 to 504 and the variable events are delta3vars.cpp's,
// whose Trigger_Action, Event_Attach and Event_Occured hand these on.

#include "library/delta3.h"
#include "library/library.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "techno/technoclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"

#include <vector>

namespace Library {
namespace Delta3 {

namespace {

int Roll(int count)
{
	return ScenarioClass::Instance->Random.RandomRanged(0, count - 1);
}

bool Neutral(HouseClass const * house)
{
	return house->Type != nullptr && house->Type->MultiplayPassive;
}

// The action's house: a country's index from 0 (or Player @ A to H, 4475
// to 4482), -1 a random house that is not neutral, -2 the first neutral
// house, -3 a random human player. Modelled: neutral is MultiplayPassive=
// (the Neutral and Special countries); the random picks leave out the
// beaten houses and use the scenario's generator.
HouseClass * Pick_House(int value)
{
	if (value >= 0) {
		return HouseClass::Index_IsMP(value) ? HouseClass::FindByPlayerAt(value) : HouseClass::FindByCountryIndex(value);
	}
	if (value < -3) {
		return nullptr;
	}
	std::vector<HouseClass *> houses;
	for (int i = 0; i < HouseClass::Array.Count; ++i) {
		HouseClass * const house = HouseClass::Array.Items[i];
		if (house == nullptr) {
			continue;
		}
		if (value == -2) {
			if (Neutral(house)) {
				return house;
			}
			continue;
		}
		if (house->Defeated) {
			continue;
		}
		if ((value == -1 && !Neutral(house)) || (value == -3 && house->IsHumanPlayer)) {
			houses.push_back(house);
		}
	}
	if (houses.empty()) {
		return nullptr;
	}
	return houses[static_cast<std::size_t>(Roll(static_cast<int>(houses.size())))];
}

// The action's cell; -1 for a coordinate picks it at random within the
// playable area (MapClass::IsWithinUsableArea). Modelled: up to 1,000
// tries from the map's square of cells.
bool Pick_Cell(int x, int y, CellStruct * cell)
{
	if (x != -1 && y != -1) {
		*cell = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		return true;
	}
	MapClass const & map = MapClass::Instance;
	int const size = map.MapRect.Width + map.MapRect.Height;
	if (size <= 0) {
		return false;
	}
	for (int i = 0; i < 1000; ++i) {
		CellStruct const tried{static_cast<short>(x != -1 ? x : Roll(size)), static_cast<short>(y != -1 ? y : Roll(size))};
		if (map.IsWithinUsableArea(tried, true)) {
			*cell = tried;
			return true;
		}
	}
	return false;
}

void Fire(int index, int houseValue, CellStruct const & cell)
{
	HouseClass * const house = Pick_House(houseValue);
	if (house == nullptr || index < 0 || index >= house->Supers.Count) {
		return;
	}
	if (SuperClass * const super = house->Supers.Items[index]) {
		Launch_Unready(super, cell, house == HouseClass::CurrentPlayer);
	}
}

} // namespace

int Super_Action(TActionClass const * action)
{
	if (!In_Series() || action == nullptr || ScenarioClass::Instance == nullptr) {
		return -1;
	}
	switch (action->ActionKind) {
	case 505: {
		// 505,0,0,<weapon>,<house>,<x>,<y>,A
		CellStruct cell{};
		if (Pick_Cell(action->Param5, action->Param6, &cell)) {
			Fire(action->Param3, action->Param4, cell);
		}
		return 1;
	}
	case 506:
		// 506,0,0,<weapon>,<house>,<waypoint>,0,A
		if (ScenarioClass::Instance->IsDefinedWaypoint(action->Param5)) {
			if (CellClass const * const cell = ScenarioClass::Instance->GetWaypointCell(action->Param5)) {
				Fire(action->Param3, action->Param4, cell->MapCoords);
			}
		}
		return 1;
	default:
		return -1;
	}
}

void Raise_Shield_Broken(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || !techno->IsAlive || techno->AttachedTag == nullptr) {
		return;
	}
	TechnoClass * const object = const_cast<TechnoClass *>(techno);
	object->AttachedTag->RaiseEvent(600, object, CellStruct{0, 0}, false, nullptr);
}

} // namespace Delta3
} // namespace Library
