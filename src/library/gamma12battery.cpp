// Library Gamma 12 (Ares 3.0): Type=Battery (new/superweapons/types/
// battery: Battery.Power=, Battery.Overpower=, Battery.KeepOnline=) and the
// houses' auxiliary power (trigger action 146, team script 65); gamma12.h.

#include "library/gamma12.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "trigger/tactionclass.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma12 {

namespace {

struct BatteryKeys
{
	int Power = 0;                       // Battery.Power=
	std::vector<std::string> Overpower;  // Battery.Overpower= (BuildingType IDs)
	std::vector<std::string> KeepOnline; // Battery.KeepOnline=
};
std::unordered_map<SuperWeaponTypeClass const *, BatteryKeys> Batteries;

// A house's batteries under way (charge/drain state 2, present).
struct Charge
{
	std::vector<SuperWeaponTypeClass const *> Active;
	int Power = 0;
	std::vector<BuildingTypeClass const *> Overpower;
	std::vector<BuildingTypeClass const *> KeepOnline;
};
std::unordered_map<HouseClass const *, Charge> Charged;
bool EverCharged = false; // a battery has run (buildings' overpowering is asked)

// Trigger action 146 and team script 65, by house.
std::unordered_map<HouseClass const *, int> Auxiliary;

std::vector<std::string> Read_Names(INIClass * ini, char const * section, char const * key)
{
	std::vector<std::string> names;
	char value[0x800];
	if (ini->ReadString(section, key, "", value, sizeof value) <= 0) {
		return names;
	}
	for (char * part = std::strtok(value, ","); part != nullptr; part = std::strtok(nullptr, ",")) {
		while (*part == ' ' || *part == '\t') {
			++part;
		}
		std::size_t length = std::strlen(part);
		while (length != 0 && (part[length - 1] == ' ' || part[length - 1] == '\t')) {
			--length;
		}
		std::string name(part, length);
		if (!name.empty() && Platform_Stricmp(name.c_str(), "none") != 0) {
			names.push_back(name);
		}
	}
	return names;
}

void Resolve(std::vector<std::string> const & names, std::vector<BuildingTypeClass const *> & types)
{
	for (std::string const & name : names) {
		int const index = BuildingTypeClass::FindIndex(name.c_str());
		if (index < 0 || index >= BuildingTypeClass::Array.Count) {
			continue;
		}
		BuildingTypeClass const * const type = BuildingTypeClass::Array.Items[index];
		if (std::find(types.begin(), types.end(), type) == types.end()) {
			types.push_back(type);
		}
	}
}

Charge const * Charge_Of(HouseClass const * house)
{
	if (Charged.empty() || house == nullptr) {
		return nullptr;
	}
	auto const found = Charged.find(house);
	return found != Charged.end() ? &found->second : nullptr;
}

bool Listed(std::vector<BuildingTypeClass const *> const & types, BuildingTypeClass const * type)
{
	return std::find(types.begin(), types.end(), type) != types.end();
}

} // namespace

void Read_Battery_Keys(SuperWeaponTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	char value[0x28];
	if (ini->ReadString(section, "Type", "", value, sizeof value) > 0) {
		if (Platform_Stricmp(value, "Battery") == 0) {
			Batteries[type];
		} else {
			Batteries.erase(type);
		}
	}
	auto const found = Batteries.find(type);
	if (found == Batteries.end()) {
		return;
	}
	// No kind of gamemd's; the old charge and drain always; one click.
	type->Type = -1;
	type->UseChargeDrain = true;
	type->Action = 0;
	BatteryKeys & keys = found->second;
	keys.Power = ini->ReadInteger(section, "Battery.Power", keys.Power);
	if (ini->Exists(section, "Battery.Overpower")) {
		keys.Overpower = Read_Names(ini, section, "Battery.Overpower");
	}
	if (ini->Exists(section, "Battery.KeepOnline")) {
		keys.KeepOnline = Read_Names(ini, section, "Battery.KeepOnline");
	}
}

bool Is_Battery(SuperWeaponTypeClass const * type)
{
	return !Batteries.empty() && type != nullptr && Batteries.count(type) != 0;
}

bool Launch_Battery(SuperClass * super)
{
	if (!In_Series() || super == nullptr || !Is_Battery(super->Type)) {
		return false;
	}
	if (super->ChargeDrainState != 2) {
		// The computer's launch: switched on as ClickFire switches the
		// player's (the drain from the charge).
		super->ChargeDrainState = 2;
		int const time = super->CustomChargeTime != -1 ? super->CustomChargeTime : super->Type->RechargeTime;
		int const left = super->RechargeTimer.GetTimeLeft();
		double const ratio = Gamma2::Drain_Ratio(super->Type, RulesClass::Instance->ChargeToDrainRatio);
		super->RechargeTimer.StartTime = Unsorted::CurrentFrame;
		super->RechargeTimer.TimeLeft = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(time - left), ratio));
	}
	Battery_Update(super->Owner);
	return true;
}

void Battery_Update(HouseClass * house)
{
	if (!In_Series() || house == nullptr || (Batteries.empty() && Charged.empty())) {
		return;
	}
	std::vector<SuperWeaponTypeClass const *> active;
	for (int i = 0; i < house->Supers.Count; ++i) {
		SuperClass const * const super = house->Supers.Items[i];
		if (super != nullptr && super->IsPresent && super->ChargeDrainState == 2 && Is_Battery(super->Type)) {
			active.push_back(super->Type);
		}
	}
	auto const found = Charged.find(house);
	if (active.empty()) {
		if (found != Charged.end()) {
			Charged.erase(found);
			house->RecheckPower = true;
			house->RecheckRadar = true;
		}
		return;
	}
	if (found != Charged.end() && found->second.Active == active) {
		return;
	}
	Charge next;
	next.Active = active;
	for (SuperWeaponTypeClass const * type : active) {
		BatteryKeys const & keys = Batteries[type];
		next.Power += keys.Power;
		Resolve(keys.Overpower, next.Overpower);
		Resolve(keys.KeepOnline, next.KeepOnline);
	}
	Charged[house] = std::move(next);
	EverCharged = true;
	house->RecheckPower = true;
	house->RecheckRadar = true;
}

void Add_Auxiliary_Power(HouseClass const * house, int & output, int & drain)
{
	if (!In_Series() || house == nullptr) {
		return;
	}
	int total = 0;
	if (Charge const * const charge = Charge_Of(house)) {
		total += charge->Power;
	}
	if (!Auxiliary.empty()) {
		auto const found = Auxiliary.find(house);
		if (found != Auxiliary.end()) {
			total += found->second;
		}
	}
	if (total > 0) {
		output += total;
	} else {
		drain -= total;
	}
}

int Auxiliary_Power(HouseClass const * house)
{
	auto const found = Auxiliary.find(house);
	return found != Auxiliary.end() ? found->second : 0;
}

void Give_Auxiliary_Power(HouseClass * house, int power)
{
	if (house == nullptr) {
		return;
	}
	Auxiliary[house] += power;
	house->RecheckPower = true;
}

bool Kept_Online(BuildingClass const * building)
{
	if (building == nullptr) {
		return false;
	}
	Charge const * const charge = Charge_Of(building->Owner);
	return charge != nullptr && Listed(charge->KeepOnline, building->Type);
}

void Battery_Overpower(BuildingClass * building)
{
	if (!EverCharged || building == nullptr) {
		return;
	}
	Charge const * const charge = Charge_Of(building->Owner);
	bool const overpowered = charge != nullptr && Listed(charge->Overpower, building->Type);
	if (overpowered) {
		building->IsOverpowered = true;
	} else if (!building->Type->Overpowerable) {
		// gamemd overpowers only Overpowerable= types (UpdateOverpowered).
		building->IsOverpowered = false;
	}
}

int Trigger_Action(TActionClass const * action, TriggerClass * trigger, ObjectClass * object)
{
	if (!In_Series() || action == nullptr) {
		return -1;
	}
	switch (action->ActionKind) {
	case 146: {
		// 146,11,<house>,0,0,0,0,<power>: Value the house, Value2 the power.
		HouseClass * const house = TActionClass::FindHouseByIndex(trigger, action->Value);
		if (house == nullptr) {
			return 0;
		}
		Give_Auxiliary_Power(house, action->Value2);
		return 1;
	}
	default:
		// 147 to 149 (gamma12actions.cpp).
		return Map_Action(action, trigger, object);
	}
}

bool Script_Step(TeamClass * team, ScriptActionNode const & node)
{
	if (!In_Series() || team == nullptr) {
		return false;
	}
	switch (node.Action) {
	case 65:
		// 65,<power>: the team's house.
		Give_Auxiliary_Power(team->Owner, node.Argument);
		team->StepCompleted = true;
		return true;
	default:
		// 66 to 70 (gamma12actions.cpp).
		return Team_Script(team, node);
	}
}

void Reset_Battery()
{
	Batteries.clear();
	Charged.clear();
	Auxiliary.clear();
	EverCharged = false;
}

} // namespace Gamma12
} // namespace Library
