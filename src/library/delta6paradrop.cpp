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
//
// [General] ParadropDelay= (5) and ParadropEndDelay= (5), and an
// AircraftType's own (the [General] ones when not given), game frames:
// how long a paradrop plane waits after each drop
// (AircraftClass::Mission_ParaDropOverfly's 5), ParadropEndDelay= after
// the drop that empties it. A negative end delay is Phobos's straight
// flight off the map, which is not built: the plane turns home after 1
// frame (modelled); a negative ParadropDelay= counts as 1.

#include "library/delta6.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "techno/technoclass.h"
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

struct Delays
{
	int Drop = 5; // ParadropDelay=
	int End = 5;  // ParadropEndDelay=
};

Delays generalDelays;
std::unordered_map<TechnoTypeClass const *, Delays> typeDelays;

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
	generalDelays.Drop = ini->ReadInteger("General", "ParadropDelay", generalDelays.Drop);
	generalDelays.End = ini->ReadInteger("General", "ParadropEndDelay", generalDelays.End);
}

void Read_Paradrop_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(type->ID, "ParadropMission") || ini->Exists(type->ID, "AIParadropMission")) {
		Read_Missions(ini, type->ID, types[type]);
	}
	if (type->WhatAmI() == AbstractType::AircraftType
		&& (ini->Exists(type->ID, "ParadropDelay") || ini->Exists(type->ID, "ParadropEndDelay"))) {
		auto const found = typeDelays.find(type);
		Delays delays = found != typeDelays.end() ? found->second : Delays{-0x7FFFFFFF, -0x7FFFFFFF};
		delays.Drop = ini->ReadInteger(type->ID, "ParadropDelay", delays.Drop);
		delays.End = ini->ReadInteger(type->ID, "ParadropEndDelay", delays.End);
		typeDelays[type] = delays;
	}
}

int Paradrop_Delay(TechnoClass const * aircraft, bool last, int gamemd)
{
	if (!In_Series() || aircraft == nullptr) {
		return gamemd;
	}
	int delay = last ? generalDelays.End : generalDelays.Drop;
	auto const found = typeDelays.find(aircraft->GetTechnoType());
	if (found != typeDelays.end()) {
		int const own = last ? found->second.End : found->second.Drop;
		if (own != -0x7FFFFFFF) {
			delay = own;
		}
	}
	return delay < 1 ? 1 : delay;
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
	generalDelays = Delays{};
	typeDelays.clear();
}

} // namespace Delta6
} // namespace Library
