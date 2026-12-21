// Library Delta 6 (Phobos 0.5): trigger actions 511 Undeploy Building to
// Waypoint, 609 Set Radar Mode and 610 Set house's TeamDelays value;
// delta6.h.
//
// - 511 (`511,-10,<building type>,<house>,0,0,0,<waypoint>`): the house's
//   buildings of that type (`<All>`: every type) that UndeploysInto= a
//   vehicle pack up as gamemd's told-where-to-go pack-up (ArchiveTarget,
//   then the Selling mission; the vehicle then drives there) and head
//   for the waypoint. The type's name comes in the argument gamemd's
//   reader drops (its kind -10 keeps nothing); Read_Action_Argument keeps
//   it in the action's Text (in a saved game too). The house: a country's
//   index from 0 or Player @ A to H (4475 to 4482); any other value the
//   trigger's house. Modelled: a building that is not on the map, in
//   limbo, without a build-up (Sell's test) or selling already is left;
//   with no such waypoint nothing happens; the whole name is matched,
//   case aside.
// - 609 (`609,0,0,<mode>,0,0,0,A`): the trigger's house's radar mode:
//   0 normal (gamemd's: a powered radar building, enough power), 1 free
//   (as the scenario's FreeRadar=: on unless a radar blackout runs),
//   2 forced on, 3 forced off. Asked by HouseClass::UpdateRadar, which
//   the action has run again (RecheckRadar). Modelled: forced on holds
//   through a radar blackout too; another value is normal.
// - 610 (`610,0,0,<frames>,0,0,0,A`): the trigger's house's TeamDelays:
//   the AI team timer restarts at it (HouseClass::AI, once its next teams
//   are made) in place of [General] TeamDelays= for its difficulty; below
//   0, [General]'s again (the page: or the dynamic team delay, a feature
//   not built yet).
// Modelled: like all library state, not kept in a saved game.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "scenario/scenarioclass.h"
#include "trigger/tactionclass.h"

#include <cstring>

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<HouseClass const *, int> radarModes; // 1 to 3
std::unordered_map<HouseClass const *, int> teamDelays; // 0 and above

HouseClass * Action_House(int value, HouseClass * house)
{
	if (value >= 0) {
		return HouseClass::Index_IsMP(value) ? HouseClass::FindByPlayerAt(value) : HouseClass::FindByCountryIndex(value);
	}
	return house;
}

bool Undeploy_To_Waypoint(TActionClass const * action, HouseClass * house)
{
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	if (house == nullptr || scenario == nullptr || !scenario->IsDefinedWaypoint(action->Waypoint)) {
		return false;
	}
	CellStruct at;
	scenario->GetWaypointCoords(&at, action->Waypoint);
	CellClass * const cell = MapClass::Instance.GetCellAt(at);
	if (cell == nullptr) {
		return false;
	}
	bool const all = Platform_Stricmp(action->Text, "<All>") == 0;
	for (int i = 0; i < house->Buildings.Count; ++i) {
		BuildingClass * const building = house->Buildings.Items[i];
		if (building == nullptr || !building->IsAlive || building->InLimbo || !building->IsOnMap
			|| building->Type == nullptr || building->Type->UndeploysInto == nullptr || !building->HasBuildUp
			|| building->GetCurrentMission() == Mission::Selling) {
			continue;
		}
		if (!all && Platform_Stricmp(action->Text, building->Type->ID) != 0) {
			continue;
		}
		building->SetArchiveTarget(cell);
		building->QueueMission(Mission::Selling, false);
		building->NextMission();
	}
	return true;
}

} // namespace

void Read_Action_Argument(TActionClass * action, char const * argument)
{
	if (!In_Series() || action == nullptr || action->ActionKind != 511 || argument == nullptr) {
		return;
	}
	while (*argument != '\0' && static_cast<unsigned char>(*argument) <= 0x20) {
		++argument;
	}
	std::strncpy(action->Text, argument, sizeof(action->Text) - 1);
	action->Text[sizeof(action->Text) - 1] = '\0';
	std::size_t length = std::strlen(action->Text);
	while (length != 0 && static_cast<unsigned char>(action->Text[length - 1]) <= 0x20) {
		action->Text[--length] = '\0';
	}
}

int Trigger_Action(TActionClass const * action, HouseClass * house)
{
	if (!In_Series() || action == nullptr) {
		return -1;
	}
	switch (action->ActionKind) {
	case 511:
		return Undeploy_To_Waypoint(action, Action_House(action->Param3, house)) ? 1 : 0;
	case 609:
		if (house != nullptr) {
			int const mode = action->Param3;
			if (mode >= 1 && mode <= 3) {
				radarModes[house] = mode;
			} else {
				radarModes.erase(house);
			}
			house->RecheckRadar = true;
		}
		return 1;
	case 610:
		if (house != nullptr) {
			if (action->Param3 >= 0) {
				teamDelays[house] = action->Param3;
			} else {
				teamDelays.erase(house);
			}
		}
		return 1;
	default:
		return -1;
	}
}

bool Radar_Mode(HouseClass const * house, bool available, bool blackout)
{
	if (radarModes.empty() || !In_Series()) {
		return available;
	}
	auto const found = radarModes.find(house);
	if (found == radarModes.end()) {
		return available;
	}
	switch (found->second) {
	case 1:
		return !blackout;
	case 2:
		return true;
	case 3:
		return false;
	default:
		return available;
	}
}

int Team_Delay(HouseClass const * house, int stock)
{
	if (teamDelays.empty() || !In_Series()) {
		return stock;
	}
	auto const found = teamDelays.find(house);
	return found != teamDelays.end() ? found->second : stock;
}

void Reset_Actions()
{
	radarModes.clear();
	teamDelays.clear();
}

} // namespace Delta6
} // namespace Library
