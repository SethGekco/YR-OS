// Library Delta 4 (Phobos 0.4): building unit repair (docs/LIBRARIES.md
// "Delta 4"); delta4.h.
//
// [BuildingType] for UnitRepair=yes, UnitReload=yes and Hospital=yes
// buildings: Units.RepairRate= (minutes; not given: [General] URepairRate=
// for a depot, IRepairRate= for a hospital, the docked aircraft's reload
// round for an airfield; negative on an airfield: no repair there). On an
// airfield each docked aircraft is repaired on its own timer of that many
// minutes (modelled: asked at the airfield's own rounds).
// Units.RepairStep= (the type's: [General] RepairStep=, IRepairStep= for
// infantry): the strength a step restores. Units.RepairPercent= (percent
// or absolute; [General] RepairPercent=): the cost of a step is the
// type's Cost / (Strength / step) times this, at least 1.
// Units.UseRepairCost= (no for infantry, yes for the rest, as gamemd's
// InfantryTypeClass answers no cost): whether a step costs money.

#include "library/delta4.h"
#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/radioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct RepairKeys
{
	bool RateSet = false;     // Units.RepairRate=
	double Rate = 0.0;
	int Step = -1;            // Units.RepairStep= (-1: the type's)
	bool PercentSet = false;  // Units.RepairPercent=
	double Percent = 0.0;
	int UseCost = -1;         // Units.UseRepairCost= (-1: by kind)
};

std::unordered_map<TechnoTypeClass const *, RepairKeys> repairers;
std::unordered_map<TechnoClass const *, int> lastRepaired; // airfield craft: the frame of its last step

RepairKeys const * Keys_Of(TechnoClass const * building)
{
	if (repairers.empty() || building == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = repairers.find(building->GetTechnoType());
	return found != repairers.end() ? &found->second : nullptr;
}

double Read_Share(INIClass * ini, char const * section, char const * key, double current, bool * set)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	char * end = nullptr;
	double const read = Delta_Number(value, &end);
	while (end != nullptr && (*end == ' ' || *end == '\t')) {
		++end;
	}
	*set = true;
	return end != nullptr && *end == '%' ? read / 100.0 : read;
}

} // namespace

double Repair_Rate(BuildingClass const * building, double stock)
{
	RepairKeys const * const keys = Keys_Of(building);
	return keys != nullptr && keys->RateSet ? keys->Rate : stock;
}

int Repair_Step(TechnoClass const * from, int stock)
{
	RepairKeys const * const keys = Keys_Of(from);
	return keys != nullptr && keys->Step >= 0 ? keys->Step : stock;
}

int Repair_Cost(TechnoClass const * techno, TechnoClass const * from, int stock)
{
	RepairKeys const * const keys = Keys_Of(from);
	if (keys == nullptr || (keys->Step < 0 && !keys->PercentSet && keys->UseCost < 0)) {
		return stock;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	bool const infantry = techno->WhatAmI() == AbstractType::Infantry;
	bool const pays = keys->UseCost >= 0 ? keys->UseCost != 0 : !infantry;
	if (!pays) {
		return 0;
	}
	RulesClass const * const rules = RulesClass::Instance;
	int const step = keys->Step >= 0 ? keys->Step : type->GetRepairStep();
	double const percent = keys->PercentSet ? keys->Percent : rules->RepairPercent;
	// LIBRARY Delta6 [General] FixRepairStepCost= (Phobos 0.5).
	int const precise = Delta6::Precise_Step_Cost(type->GetCost(), type->Strength, step, percent);
	if (precise >= 0) {
		return precise;
	}
	if (step <= 0 || type->Strength / step == 0) {
		return 1;
	}
	int const perStep = type->GetCost() / (type->Strength / step);
	int const cost = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(perStep), percent));
	return cost > 1 ? cost : 1;
}

int Airfield_Repair(BuildingClass * building, TechnoClass * craft)
{
	RepairKeys const * const keys = Keys_Of(building);
	if (keys == nullptr || !keys->RateSet) {
		return static_cast<int>(building->SendCommand(RadioCommand::RequestRepair, craft));
	}
	if (keys->Rate < 0.0) {
		return static_cast<int>(RadioCommand::AnswerNegative);
	}
	if (craft->Health >= craft->GetTechnoType()->Strength) {
		return static_cast<int>(building->SendCommand(RadioCommand::RequestRepair, craft));
	}
	int const frames = FPU::Ftol(FPU::Chop_Multiply(keys->Rate, 900.0));
	auto const found = lastRepaired.find(craft);
	if (found != lastRepaired.end() && Unsorted::CurrentFrame - found->second < frames) {
		// Not yet: it waits on the pad.
		return static_cast<int>(RadioCommand::AnswerPositive);
	}
	lastRepaired[craft] = Unsorted::CurrentFrame;
	return static_cast<int>(building->SendCommand(RadioCommand::RequestRepair, craft));
}

void Forget_Repaired(TechnoClass const * techno)
{
	if (!lastRepaired.empty()) {
		lastRepaired.erase(techno);
	}
}

void Read_Repair_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Units.RepairRate", "Units.RepairStep", "Units.RepairPercent",
		"Units.UseRepairCost"};
	bool any = repairers.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	RepairKeys & keys = repairers[type];
	if (ini->Exists(section, "Units.RepairRate")) {
		keys.Rate = ini->ReadDouble(section, "Units.RepairRate", keys.Rate);
		keys.RateSet = true;
	}
	keys.Step = ini->ReadInteger(section, "Units.RepairStep", keys.Step);
	keys.Percent = Read_Share(ini, section, "Units.RepairPercent", keys.Percent, &keys.PercentSet);
	if (ini->Exists(section, "Units.UseRepairCost")) {
		keys.UseCost = ini->ReadBool(section, "Units.UseRepairCost", keys.UseCost > 0) ? 1 : 0;
	}
}

void Reset_Repair()
{
	repairers.clear();
	lastRepaired.clear();
}

} // namespace Delta4
} // namespace Library
