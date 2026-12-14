// Library Delta 2 (Phobos 0.2 to 0.2.2.2): team script actions 71 Timed
// Area Guard, 72 Load Onto Transports and 73 Wait until ammo is full
// (0.2's numbers), and stationary vehicles (Speed=0, 0.2.1); delta2.h.

#include "library/delta2.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "techno/passengersclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_set>

namespace Library {
namespace Delta2 {

namespace {

// VehicleTypes given Speed= of 0 or less.
std::unordered_set<TechnoTypeClass const *> Stationaries;

bool Alive(FootClass const * member)
{
	return member->IsAlive && !member->InLimbo && member->Health > 0;
}

// 71,n: the members guard the area for n seconds (15 frames each); the
// team's guard timer as action 5's.
void Timed_Area_Guard(TeamClass * team, ScriptActionNode const & node, bool firstPass)
{
	if (firstPass) {
		team->GuardAreaTimer.Start(node.Argument * 15);
		for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
			if (Alive(member)) {
				member->QueueMission(Mission::Area_Guard, false);
			}
		}
	}
	if (team->GuardAreaTimer.GetTimeLeft() == 0) {
		team->StepCompleted = true;
	}
}

// 72,0: each member a transport of the team can carry is sent into the
// first with room left (Size= against Passengers=, no more than
// SizeLimit=), as action 14 sends one; the step then ends (action 43
// waits for the loading). Modelled: the room counts the orders given.
void Load_Onto_Transports(TeamClass * team)
{
	FootClass * transports[32] = {};
	int loads[32] = {};
	int count = 0;
	for (FootClass * member = team->FirstUnit; member != nullptr && count < 32; member = member->NextTeamMember) {
		TechnoTypeClass const * const type = member->GetTechnoType();
		if (Alive(member) && type != nullptr && type->Passengers > 0) {
			loads[count] = member->Passengers.GetTotalSize();
			transports[count++] = member;
		}
	}
	for (FootClass * member = team->FirstUnit; member != nullptr && count > 0; member = member->NextTeamMember) {
		TechnoTypeClass const * const type = member->GetTechnoType();
		if (!Alive(member) || type == nullptr || type->Passengers > 0) {
			continue;
		}
		int const size = static_cast<int>(type->Size) < 1 ? 1 : static_cast<int>(type->Size);
		for (int index = 0; index < count; ++index) {
			TechnoTypeClass const * const carrier = transports[index]->GetTechnoType();
			if (loads[index] + size > carrier->Passengers || type->Size > carrier->SizeLimit) {
				continue;
			}
			loads[index] += size;
			member->QueueMission(Mission::Enter, false);
			member->SetTarget(nullptr);
			member->SetDestination(transports[index], true);
			break;
		}
	}
	team->StepCompleted = true;
}

// 73,0: on when every member that takes ammo is full.
void Wait_For_Ammo(TeamClass * team)
{
	for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
		TechnoTypeClass const * const type = member->GetTechnoType();
		if (Alive(member) && type != nullptr && type->Ammo > 0 && member->Ammo < type->Ammo) {
			return;
		}
	}
	team->StepCompleted = true;
}

} // namespace

bool Script_Step(TeamClass * team, ScriptActionNode const & node, bool firstPass)
{
	if (!In_Series() || team == nullptr) {
		return false;
	}
	// Delta 3 (Phobos 0.3) renumbered them: 10100, 10103, 10101.
	bool const renumbered = Delta_Series() >= 3;
	int const timed = renumbered ? 10100 : 71;
	int const load = renumbered ? 10103 : 72;
	int const ammo = renumbered ? 10101 : 73;
	if (node.Action == timed) {
		Timed_Area_Guard(team, node, firstPass);
		return true;
	}
	if (node.Action == load) {
		if (firstPass) {
			Load_Onto_Transports(team);
		}
		team->StepCompleted = true;
		return true;
	}
	if (node.Action == ammo) {
		Wait_For_Ammo(team);
		return true;
	}
	return false;
}

void Read_Stationary(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::UnitType
		|| !ini->Exists(type->ID, "Speed")) {
		return;
	}
	if (ini->ReadInteger(type->ID, "Speed", 1) <= 0) {
		Stationaries.insert(type);
	} else {
		Stationaries.erase(type);
	}
}

bool Stationary(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr && !Stationaries.empty() && techno->WhatAmI() == AbstractType::Unit
		&& Stationaries.count(techno->GetTechnoType()) != 0;
}

void Generic_Warhead_Detonated(WarheadTypeClass * warhead, CoordStruct const & where, TechnoClass * firer,
	CellStruct const & cell)
{
	if (!In_Series() || warhead == nullptr) {
		return;
	}
	TechnoClass * target = nullptr;
	for (ObjectClass * object = MapClass::Instance.GetCellAt(cell)->FirstObject; object != nullptr && target == nullptr;
		 object = object->NextObject) {
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			target = static_cast<TechnoClass *>(object);
		}
	}
	Detonated(warhead, where, firer, target);
}

void Reset_Scripts()
{
	Stationaries.clear();
}

} // namespace Delta2
} // namespace Library
