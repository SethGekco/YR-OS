// Library Gamma 12 (Ares 3.0): trigger actions 147 to 149 (new/
// triggeractions), team scripts 66 to 70 (new/scripts) and [TechnoType]
// Convert.Script= (new/typeconversion); gamma12.h.

#include "library/gamma12.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/triggerclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma12 {

namespace {

std::unordered_map<TechnoTypeClass const *, std::string> Scripted; // Convert.Script= given
int Voice = -3;                                         // 148: -3 never set, -2 none
std::unordered_map<int, ObjectClass const *> Takers;    // 67: UniqueID, the vehicle sent to (compared only)

std::string Trimmed_Name(char const * text)
{
	std::string name(text);
	std::size_t const first = name.find_first_not_of(" \t");
	std::size_t const last = name.find_last_not_of(" \t");
	return first == std::string::npos ? std::string() : name.substr(first, last - first + 1);
}

bool None_Name(std::string const & name)
{
	if (name.size() != 4) {
		return name.empty();
	}
	std::string upper = name;
	for (char & c : upper) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return upper == "NONE";
}

// The type of `name` of the kind of `type` ("unit to unit"); none for a
// building or an unknown name.
TechnoTypeClass * Same_Kind_Named(TechnoTypeClass const * type, char const * name)
{
	switch (type->WhatAmI()) {
	case AbstractType::UnitType: {
		int const index = UnitTypeClass::FindIndex(name);
		return index >= 0 ? UnitTypeClass::Array.Items[index] : nullptr;
	}
	case AbstractType::InfantryType: {
		int const index = InfantryTypeClass::FindIndex(name);
		return index >= 0 ? InfantryTypeClass::Array.Items[index] : nullptr;
	}
	case AbstractType::AircraftType: {
		int const index = AircraftTypeClass::FindIndex(name);
		return index >= 0 ? AircraftTypeClass::Array.Items[index] : nullptr;
	}
	default:
		return nullptr;
	}
}

// The closest vehicle the soldier may hijack or drive (Gamma 2's
// Hijackable, the mouse's test; no train, as the mouse refuses those).
UnitClass * Nearest_Vehicle(InfantryClass const * soldier)
{
	CoordStruct here;
	soldier->GetCoords(&here);
	UnitClass * nearest = nullptr;
	double best = 0.0;
	DynamicVectorClass<UnitClass *> const & units = UnitClass::Array;
	for (int i = units.Count - 1; i >= 0; --i) {
		UnitClass * const unit = units.Items[i];
		if (!unit->IsAlive || unit->InLimbo || !unit->IsOnMap || unit->Health <= 0 || unit->Type == nullptr
			|| unit->Type->IsTrain || !Gamma2::Hijackable(soldier, unit)) {
			continue;
		}
		CoordStruct there;
		unit->GetCoords(&there);
		double const dx = static_cast<double>(there.X) - here.X;
		double const dy = static_cast<double>(there.Y) - here.Y;
		double const dz = static_cast<double>(there.Z) - here.Z;
		double const distance = dx * dx + dy * dy + dz * dz;
		if (nearest == nullptr || distance < best) {
			best = distance;
			nearest = unit;
		}
	}
	return nearest;
}

bool Send_To_Vehicle(InfantryClass * soldier)
{
	UnitClass * const vehicle = Nearest_Vehicle(soldier);
	if (vehicle == nullptr) {
		return false;
	}
	Takers[soldier->UniqueID] = vehicle;
	if (soldier->Destination != vehicle || soldier->GetCurrentMission() != Mission::Capture) {
		soldier->SetDestination(vehicle, true);
		soldier->QueueMission(Mission::Capture, true);
	}
	return true;
}

bool Is_Unit(ObjectClass const * object)
{
	return object != nullptr && object->WhatAmI() == AbstractType::Unit;
}

} // namespace

void Read_Action_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "Convert.Script")) {
		return;
	}
	char value[0x40];
	ini->ReadString(type->ID, "Convert.Script", "", value, sizeof(value));
	std::string const name = Trimmed_Name(value);
	if (None_Name(name)) {
		Scripted.erase(type);
	} else {
		Scripted[type] = name;
	}
}

TechnoTypeClass * Script_Type(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Scripted.empty()) {
		return nullptr;
	}
	auto const found = Scripted.find(type);
	return found != Scripted.end() ? Same_Kind_Named(type, found->second.c_str()) : nullptr;
}

int Eva_Voice()
{
	return In_Series() ? Voice : -3;
}

int Map_Action(TActionClass const * action, TriggerClass * trigger, ObjectClass * object)
{
	if (!In_Series() || action == nullptr) {
		return -1;
	}
	switch (action->ActionKind) {
	case 147: {
		// 147,0,<house>,0,0,0,0,A: the vehicles the trigger is attached
		// to; -1 the Special house.
		HouseClass * owner = nullptr;
		if (action->Value != -1) {
			owner = TActionClass::FindHouseByIndex(trigger, action->Value);
			if (owner == nullptr) {
				return 0;
			}
		}
		std::vector<UnitClass *> attached;
		DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array;
		for (int i = 0; i < technos.Count; ++i) {
			TechnoClass * const techno = technos.Items[i];
			if (Is_Unit(techno) && techno->IsAlive && techno->AttachedTag != nullptr
				&& techno->AttachedTag->ContainsTrigger(trigger)) {
				attached.push_back(static_cast<UnitClass *>(techno));
			}
		}
		bool any = false;
		for (UnitClass * const vehicle : attached) {
			any = Gamma2::Remove_Driver(vehicle, owner) || any;
		}
		return any ? 1 : 0;
	}
	case 148:
		// 148,0,<eva>,0,0,0,0,A: -1 none.
		if (action->Value < -1) {
			return 0;
		}
		Voice = action->Value == -1 ? -2 : action->Value;
		return 1;
	case 149:
		// 149,0,<group>,0,0,0,0,A: the object that set the trigger off.
		if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			return 0;
		}
		static_cast<TechnoClass *>(object)->Group = action->Value;
		return 1;
	default:
		return -1;
	}
}

bool Team_Script(TeamClass * team, ScriptActionNode const & node)
{
	if (!In_Series() || team == nullptr) {
		return false;
	}
	switch (node.Action) {
	case 66:
		// 66,0: every vehicle of the team, to the Special house.
		for (FootClass * member = team->FirstUnit; member != nullptr;) {
			FootClass * const next = member->NextTeamMember;
			if (Is_Unit(member)) {
				Gamma2::Remove_Driver(static_cast<UnitClass *>(member), nullptr);
			}
			member = next;
		}
		break;
	case 67:
		// 67,0: soldiers that hijack or drive, each to its closest vehicle;
		// those sent leave the team.
		for (FootClass * member = team->FirstUnit; member != nullptr;) {
			FootClass * const next = member->NextTeamMember;
			if (member->WhatAmI() == AbstractType::Infantry
				&& Gamma2::Steals(static_cast<InfantryClass *>(member))
				&& Send_To_Vehicle(static_cast<InfantryClass *>(member))) {
				team->LiberateMember(member, -1, true);
			}
			member = next;
		}
		break;
	case 68:
		// 68,0: every member with a Convert.Script= type.
		for (FootClass * member = team->FirstUnit; member != nullptr;) {
			FootClass * const next = member->NextTeamMember;
			TechnoTypeClass * const to = Script_Type(member->GetTechnoType());
			if (to != nullptr) {
				Gamma11::Convert(member, to);
			}
			member = next;
		}
		break;
	case 69:
	case 70:
		// 69,<frames> no cloaking, 70,<frames> no firing; 0 ends it.
		for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
			Gamma10::Script_Hold(member, node.Action == 69, node.Argument);
		}
		break;
	default:
		return false;
	}
	team->StepCompleted = true;
	return true;
}

bool Taking_Vehicle(FootClass * foot)
{
	if (!In_Series() || foot == nullptr || Takers.empty() || foot->WhatAmI() != AbstractType::Infantry) {
		return false;
	}
	auto const found = Takers.find(foot->UniqueID);
	if (found == Takers.end()) {
		return false;
	}
	InfantryClass * const soldier = static_cast<InfantryClass *>(foot);
	AbstractClass const * const going = foot->Destination;
	if (going != nullptr && going != found->second) {
		Takers.erase(found); // sent elsewhere since
		return false;
	}
	if (going != nullptr && going->WhatAmI() == AbstractType::Unit
		&& Gamma2::Hijackable(soldier, static_cast<ObjectClass const *>(going))) {
		return true; // on its way
	}
	// Gone or taken: the next closest, else the soldier stops.
	if (Send_To_Vehicle(soldier)) {
		return true;
	}
	Takers.erase(foot->UniqueID);
	foot->SetDestination(nullptr, true);
	foot->QueueMission(Mission::Guard, false);
	return true;
}

void After_Taking(TechnoClass * vehicle)
{
	if (!In_Series() || vehicle == nullptr || !vehicle->IsAlive || vehicle->Owner == nullptr) {
		return;
	}
	vehicle->QueueMission(vehicle->Owner->IsControlledByHuman() ? Mission::Guard : Mission::Hunt, false);
}

void Forget_Taker(TechnoClass const * techno)
{
	if (!Takers.empty() && techno != nullptr) {
		Takers.erase(techno->UniqueID);
	}
}

void Reset_Actions()
{
	Scripted.clear();
	Voice = -3;
	Takers.clear();
}

} // namespace Gamma12
} // namespace Library
