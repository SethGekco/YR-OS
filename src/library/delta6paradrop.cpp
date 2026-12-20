// Library Delta 6 (Phobos 0.5): the missions of paradropped technos;
// delta6.h.
//
// [General] ParadropMission= (Guard) and AIParadropMission= (Hunt), and a
// [TechnoType]'s own (the [General] ones when not given), mission names
// as gamemd's MissionControl sections: the mission a techno an aircraft
// drops (AircraftClass::Drop_Paratrooper, once it is out under its
// parachute) is given, AIParadropMission= when its house is not
// controlled by a human. gamemd gives an infantry Guard or Hunt the same
// way (InfantryClass::SpawnParachuted) and a vehicle nothing, so it
// guards; 0.5's migration notes: AI vehicles now hunt, as infantry do. A
// name that is no mission is not taken (modelled).

#include "library/delta6.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Missions
{
	int Human = -1; // ParadropMission=; -1 not given
	int AI = -1;    // AIParadropMission=
};

Missions general;
std::unordered_map<TechnoTypeClass const *, Missions> types;

void Read_Missions(INIClass * ini, char const * section, Missions & missions)
{
	char value[64];
	if (ini->ReadString(section, "ParadropMission", "", value, sizeof(value)) > 0) {
		int const mission = MissionControlClass::FindIndex(value);
		if (mission >= 0) {
			missions.Human = mission;
		}
	}
	if (ini->ReadString(section, "AIParadropMission", "", value, sizeof(value)) > 0) {
		int const mission = MissionControlClass::FindIndex(value);
		if (mission >= 0) {
			missions.AI = mission;
		}
	}
}

} // namespace

void Read_Paradrop_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Missions(ini, "General", general);
}

void Read_Paradrop_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(type->ID, "ParadropMission") || ini->Exists(type->ID, "AIParadropMission")) {
		Read_Missions(ini, type->ID, types[type]);
	}
}

int Paradrop_Mission(FootClass const * foot)
{
	if (!In_Series() || foot == nullptr || foot->Owner == nullptr) {
		return -1;
	}
	bool const human = foot->Owner->IsControlledByHuman();
	int mission = -1;
	auto const found = types.find(foot->GetTechnoType());
	if (found != types.end()) {
		mission = human ? found->second.Human : found->second.AI;
	}
	if (mission < 0) {
		mission = human ? general.Human : general.AI;
	}
	if (mission < 0) {
		mission = static_cast<int>(human ? Mission::Guard : Mission::Hunt);
	}
	return mission;
}

void Reset_Paradrop()
{
	general = Missions{};
	types.clear();
}

} // namespace Delta6
} // namespace Library
