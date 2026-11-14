// HouseClass: the vehicle a computer house builds next (wave 14b, middle
// range). Written from the disassembly (the pseudocode loses the cost and
// money locals).

#include "house/houseclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The three tables of the original's frame, 100 entries each (one per
// unit type index).
constexpr int TableSize = 100;

} // namespace

// gamemd 0x4FEA60 HouseClass::AI_VehicleConstructionUpdate()
//
// While no vehicle is chosen (ProducingUnitTypeIndex -1):
//
// First a harvester. The first of [General] HarvesterUnit the house's
// parent country may own (OwnerFlags) is built when the house is clever
// enough ([AI] IQ Harvester against IQLevel2), not short of ore
// (IsTiberiumShort), not controlled by a human, short of harvesters
// (CountResourceGatherers below HarvestersPerRefinery x
// CountResourceDestinations, or below AISlaveMinerNumber when no refinery
// of BuildRefinery may be built) and the type's TechLevel is within the
// house's (an unsigned compare). With no such harvester type at all, a
// house with fewer gatherers than AISlaveMinerNumber builds what its
// first buildable refinery undeploys into (the slave miner), if anything.
//
// Otherwise the teams of the house that want members - reinforcing and
// not at full strength, or neither forced active nor already formed -
// count the vehicles their task forces lack (GetTaskForceMissingMemberTypes),
// each type remembering the earliest CreationFrame of a team that wants
// it; a unit of the house that could be recruited (FootClass::
// CanBeRecruited) takes one off its type's count. Over UnitTypeClass::
// Array, a type still wanted that the house may build (CanBuild answers
// anything but Unbuildable, the temporary answer included) and afford
// (GetActualCost at most Available_Money) joins the list - which starts
// again only when a type is wanted by more teams than the list's first
// (quirk: a type wanted less joins as well) - and the type of the
// earliest team is noted. With [AI] FillEarliestTeamProbability percent
// (a draw of 0 .. 0x7FFFFFFE scaled to 0 .. 1, against the percent x
// 0.01, x87 chop) the earliest team's type is chosen (-1 when there is
// none); otherwise a random one of the list, if any.
int HouseClass::AI_VehicleConstructionUpdate()
{
	if (ProducingUnitTypeIndex != -1) { // +0x5650
		return 15;
	}
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0

	// shl by cl: only the low five bits of the country's index count.
	int const country = HouseTypeClass::FindIndexOfName(Type->ParentCountry); // +0x34, +0x98; 0x5117D0
	unsigned const parentBit = 1u << (static_cast<unsigned>(country) & 31u);
	UnitTypeClass * harvester = nullptr;
	for (int i = 0; i < rules.HarvesterUnit.Count; ++i) { // +0xB3C
		if ((rules.HarvesterUnit.Items[i]->OwnerFlags & parentBit) != 0) { // +0x6CC
			harvester = rules.HarvesterUnit.Items[i];
			break;
		}
	}
	if (harvester != nullptr) {
		int wanted = rules.HarvestersPerRefinery.Items[AIDifficulty] * CountResourceDestinations; // +0x135C, +0x184, +0x15C
		if (FirstBuildableFromArray(rules.BuildRefinery) == nullptr) { // +0x8E4; 0x5051E0
			wanted = rules.AISlaveMinerNumber.Items[AIDifficulty]; // +0x1340
		}
		if (IQLevel2 >= rules.IQHarvester && !IsTiberiumShort // +0x24C, +0x1458, +0x242
			&& !IsControlledByHuman() // inlined
			&& wanted > CountResourceGatherers // +0x158
			&& static_cast<unsigned>(harvester->TechLevel) <= static_cast<unsigned>(TechLevel)) { // +0x634, +0x1D4
			ProducingUnitTypeIndex = harvester->ArrayIndex; // +0xDF8
			return 15;
		}
	} else if (CountResourceGatherers < rules.AISlaveMinerNumber.Items[AIDifficulty]) {
		BuildingTypeClass const * const refinery = FirstBuildableFromArray(rules.BuildRefinery);
		if (refinery != nullptr && refinery->UndeploysInto != nullptr) { // +0x408
			ProducingUnitTypeIndex = refinery->UndeploysInto->ArrayIndex;
			return 15;
		}
	}

	// The original's tables have 100 entries and are indexed unchecked: a
	// unit type at index 100 or above would be counted into the next table
	// (and further up, the frame). Here such a type is not counted.
	int wantedBy[TableSize] = {};
	int earliest[TableSize];
	for (int & frame : earliest) {
		frame = 0x7FFFFFFF;
	}
	for (int t = 0; t < TeamClass::Array.Count; ++t) { // 0x8B40EC, 0x8B40F8
		TeamClass const * const team = TeamClass::Array.Items[t];
		if (team == nullptr) {
			continue;
		}
		int const created = team->CreationFrame; // +0x50
		bool const wantsMembers = (team->Type->Reinforce && !team->IsFullStrength) // +0x24 +0xAB, +0x79
			|| (!team->IsForcedActive && !team->IsHasBeen); // +0x77, +0x78
		if (!wantsMembers || team->Owner != this) { // +0x2C
			continue;
		}
		DynamicVectorClass<TechnoTypeClass *> missing;
		team->GetTaskForceMissingMemberTypes(missing); // 0x6EF4D0
		for (int i = 0; i < missing.Count; ++i) {
			TechnoTypeClass * const type = missing.Items[i];
			if (type->WhatAmI() != AbstractType::UnitType) { // slot 11
				continue;
			}
			int const index = static_cast<UnitTypeClass *>(type)->ArrayIndex;
			if (index < 0 || index >= TableSize) {
				continue;
			}
			++wantedBy[index];
			if (created < earliest[index]) {
				earliest[index] = created;
			}
		}
	}
	for (int u = 0; u < UnitClass::Array.Count; ++u) { // 0x8B410C, 0x8B4118
		UnitClass * const unit = UnitClass::Array.Items[u];
		if (unit == nullptr) {
			continue;
		}
		int const index = unit->Type->ArrayIndex; // +0x6C4
		if (index < 0 || index >= TableSize || wantedBy[index] <= 0) {
			continue;
		}
		if (unit->CanBeRecruited(this)) { // 0x4DA230
			--wantedBy[index];
		}
	}

	int list[TableSize];
	int listed = 0;
	int listWanted = -1;
	int earliestType = -1;
	int earliestFrame = 0x7FFFFFFF;
	for (int i = 0; i < UnitTypeClass::Array.Count; ++i) { // 0xA83CE4, 0xA83CF0
		int const wanted = i < TableSize ? wantedBy[i] : 0;
		if (wanted <= 0) {
			continue;
		}
		UnitTypeClass * const type = UnitTypeClass::Array.Items[i];
		if (CanBuild(type, false, false) == CanBuildResult::Unbuildable) { // 0x4F7870
			continue;
		}
		int const cost = type->GetActualCost(this); // slot 33
		if (cost > Available_Money()) { // IHouse slot 6
			continue;
		}
		if (listWanted == -1 || listWanted < wanted) {
			listWanted = wanted;
			listed = 0;
		}
		list[listed++] = i;
		if (earliestType == -1 || earliest[i] < earliestFrame) {
			earliestFrame = earliest[i];
			earliestType = i;
		}
	}

	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	int const drawn = random.RandomRanged(0, 0x7FFFFFFE);
	// The draw scaled by 1 / 0x7FFFFFFE (the double at 0x7E3570) against
	// the percent x 0.01 (0x7E3808); fcompp on the two products.
	double const fraction = FPU::Chop_Multiply(static_cast<double>(drawn), 0x1.0000000400000p-31);
	double const chance = FPU::Chop_Multiply(static_cast<double>(rules.FillEarliestTeamProbability.Items[AIDifficulty]),
		0.01); // +0x13F4
	if (fraction < chance) {
		ProducingUnitTypeIndex = earliestType;
		return 15;
	}
	if (listed != 0) {
		ProducingUnitTypeIndex = list[random.RandomRanged(0, listed - 1)];
	}
	return 15;
}
