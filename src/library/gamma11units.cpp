#include "library/gamma11.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "platform/affinity.h"
#include "platform/stricmp.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>
#include <cstring>
#include <unordered_map>

// Not game functions: library Gamma 11's unit rules (Ares 2.0:
// [CombatDamage] EMPAIRecoverMission=, magnetron-lifted units and EMP,
// the Carryall's released cargo, -AFFINITY); gamma11.h.

namespace Library {
namespace Gamma11 {

namespace {

int RecoverMission = static_cast<int>(Mission::Hunt); // [CombatDamage] EMPAIRecoverMission= (-1: none)

// A Carryall's cargo and the team it was in when picked up.
std::unordered_map<FootClass const *, TeamClass *> CargoTeams;

bool Team_Alive(TeamClass const * team)
{
	for (int i = 0; i < TeamClass::Array.Count; ++i) {
		if (TeamClass::Array.Items[i] == team) {
			return true;
		}
	}
	return false;
}

} // namespace

void Read_Units_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		RecoverMission = static_cast<int>(Mission::Hunt);
	}
	char value[0x40];
	if (ini->ReadString("CombatDamage", "EMPAIRecoverMission", "", value, sizeof(value)) > 0) {
		// A name gamemd does not know (or none): no mission.
		RecoverMission = MissionControlClass::FindIndex(value);
	}
}

void Emp_Recovered(FootClass * foot)
{
	if (!In_Series() || foot == nullptr || !foot->IsAlive || foot->Owner == nullptr || foot->Owner->IsControlledByHuman()
		|| RecoverMission < 0) {
		return;
	}
	int mission = RecoverMission;
	if (foot->WhatAmI() == AbstractType::Unit) {
		UnitTypeClass const * const type = static_cast<UnitClass const *>(foot)->Type;
		if (type != nullptr && (type->Harvester || type->Weeder)) {
			mission = static_cast<int>(Mission::Harvest); // modelled: back to its work
		}
	}
	foot->QueueMission(static_cast<Mission>(mission), false);
}

bool Magnet_Held(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return false;
	}
	FootClass const * const foot = static_cast<FootClass const *>(techno);
	return foot->IsAttackedByLocomotor || foot->IsLetGoByLocomotor;
}

void Cargo_Picked(FootClass * cargo)
{
	if (!In_Series() || cargo == nullptr) {
		return;
	}
	CargoTeams.erase(cargo);
	if (cargo->Team != nullptr) {
		CargoTeams.emplace(cargo, cargo->Team);
	}
}

void Cargo_Released(FootClass * cargo)
{
	if (!In_Series() || cargo == nullptr) {
		return;
	}
	TeamClass * former = nullptr;
	auto const found = CargoTeams.find(cargo);
	if (found != CargoTeams.end()) {
		former = found->second;
		CargoTeams.erase(found);
	}
	cargo->QueueMission(Mission::Guard, false);
	if (former != nullptr && cargo->Team == nullptr && Team_Alive(former)) {
		former->AddMember(cargo, false);
	}
}

unsigned Affinity_Mask(int argc, char const * const * argv)
{
	static char const Switch[] = "-AFFINITY:";
	std::size_t const length = sizeof(Switch) - 1;
	unsigned mask = 1; // the first processor when not given
	for (int index = 1; index < argc; ++index) {
		char const * const arg = argv[index];
		if (arg == nullptr || std::strlen(arg) < length) {
			continue;
		}
		char head[sizeof(Switch)];
		std::memcpy(head, arg, length);
		head[length] = '\0';
		if (Platform_Stricmp(head, Switch) == 0) {
			mask = static_cast<unsigned>(std::strtoul(arg + length, nullptr, 10));
		}
	}
	return mask;
}

void Start_Up(int argc, char const * const * argv)
{
	if (!In_Series()) {
		return;
	}
	unsigned const mask = Affinity_Mask(argc, argv);
	if (mask != 0) {
		Platform::Set_Process_Affinity(mask);
	}
}

void Units_Cleared()
{
	CargoTeams.clear();
}

void Reset_Units()
{
	RecoverMission = static_cast<int>(Mission::Hunt);
	CargoTeams.clear();
}

} // namespace Gamma11
} // namespace Library
