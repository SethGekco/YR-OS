// HouseClass: the vehicle a computer house builds next (wave 14b, middle
// range), and its infantry and aircraft (wave 18b). Written from the disassembly (the pseudocode loses the cost and
// money locals).

#include "house/houseclass.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/beta4.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The three tables of the original's frame, 100 entries each (one per
// unit type index), one after another: the counts, the earliest frames,
// the list.
constexpr int TableSize = 100;

// The part the three production picks share instruction for instruction
// (0x4FEA60's second half, 0x4FEEE0 and 0x4FF210 whole; only the kind, the
// object and type arrays and the Producing...TypeIndex field differ):
//
// The teams of the house that want members - reinforcing and not at full
// strength, or neither forced active nor already formed - count the types
// of `kind` their task forces lack (GetTaskForceMissingMemberTypes), each
// type remembering the earliest CreationFrame of a team that wants it; an
// object of the house that could be recruited (FootClass::CanBeRecruited)
// takes one off its type's count. Over `types`, a type still wanted that
// the house may build (CanBuild answers anything but Unbuildable, the
// temporary answer included) and afford (GetActualCost at most
// Available_Money) joins the list - which starts again only when a type is
// wanted by more teams than the list's first (quirk: a type wanted less
// joins as well) - and the type of the earliest team is noted. With [AI]
// FillEarliestTeamProbability percent (a draw of 0 .. 0x7FFFFFFE scaled to
// 0 .. 1, against the percent x 0.01, x87 chop) the earliest team's type is
// chosen into `producing` (-1 when there is none); otherwise a random one
// of the list, if any (`producing` is left alone with an empty list).
template<class Object, class Type>
void PickForTeams(HouseClass & house, AbstractType kind, DynamicVectorClass<Object *> const & objects,
	DynamicVectorClass<Type *> const & types, int & producing)
{
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0

	// The original's tables have 100 entries and are indexed unchecked: a
	// type at index 100 or above is counted into the next table (the count
	// of type 100 is the earliest frame of type 0, the earliest frame of
	// type 100 the list's first entry), and the types are read back the
	// same way (a type at 100 to 199 reads an earliest frame as its count,
	// 0x7FFFFFFF when no team wants that type: listed as the most wanted).
	// Modelling: past the three tables, at the frame's return address and
	// on, nothing is written and 0 is read (C++ cannot reproduce the
	// frame); the list starts as zeros (stack words the executable leaves
	// as they were).
	int frame[3 * TableSize] = {};
	int * const wantedBy = frame;
	int * const earliest = frame + TableSize;
	int * const list = frame + 2 * TableSize;
	for (int i = 0; i < TableSize; ++i) {
		earliest[i] = 0x7FFFFFFF;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): the entries past 100, for a longer
		// type list.
		Library::Gamma1::Begin_Pick(types.Count);
	}
	// Entry `index` of `table` in the frame; null past it.
	auto at = [&frame](int * table, long long index) -> int * {
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): from 100 on in the library's
			// tables.
			if (index >= TableSize && Library::Gamma1::Wide_Pick()) {
				return Library::Gamma1::Pick_Entry(static_cast<int>((table - frame) / TableSize), index);
			}
		}
		if constexpr (Fixes::Enabled) {
			// FIX HouseTeamPickTableBound: the executable indexes its three
			// tables of 100 entries by type index unchecked (a type at 100
			// or above is counted into the next table, read back as wanted
			// 0x7FFFFFFF and listed, and further up writes over the frame's
			// return address); this counts no such type.
			if (index < 0 || index >= TableSize) {
				return nullptr;
			}
		}
		long long const place = (table - frame) + index;
		return place >= 0 && place < 3 * TableSize ? frame + place : nullptr;
	};
	for (int t = 0; t < TeamClass::Array.Count; ++t) { // 0x8B40EC, 0x8B40F8
		TeamClass const * const team = TeamClass::Array.Items[t];
		if (team == nullptr) {
			continue;
		}
		int const created = team->CreationFrame; // +0x50
		bool const wantsMembers = (team->Type->Reinforce && !team->IsFullStrength) // +0x24 +0xAB, +0x79
			|| (!team->IsForcedActive && !team->IsHasBeen); // +0x77, +0x78
		if (!wantsMembers || team->Owner != &house) { // +0x2C
			continue;
		}
		DynamicVectorClass<TechnoTypeClass *> missing;
		team->GetTaskForceMissingMemberTypes(missing); // 0x6EF4D0
		for (int i = 0; i < missing.Count; ++i) {
			TechnoTypeClass * const type = missing.Items[i];
			if (type->WhatAmI() != kind) { // slot 11
				continue;
			}
			int const index = static_cast<Type *>(type)->ArrayIndex; // +0xDF8
			if (int * const count = at(wantedBy, index)) {
				++*count;
			}
			if (int * const first = at(earliest, index); first != nullptr && created < *first) {
				*first = created;
			}
		}
	}
	for (int o = 0; o < objects.Count; ++o) {
		Object * const object = objects.Items[o];
		if (object == nullptr) {
			continue;
		}
		int const index = object->Type->ArrayIndex; // +0x6C4 (unit, aircraft) or +0x6C0 (infantry); +0xDF8
		int * const count = at(wantedBy, index);
		if (count == nullptr || *count <= 0) {
			continue;
		}
		if (object->CanBeRecruited(&house)) { // 0x4DA230
			--*count;
		}
	}

	int listed = 0;
	int listWanted = -1;
	int earliestType = -1;
	int earliestFrame = 0x7FFFFFFF;
	for (int i = 0; i < types.Count; ++i) {
		int const * const count = at(wantedBy, i);
		int const wanted = count != nullptr ? *count : 0;
		if (wanted <= 0) {
			continue;
		}
		Type * const type = types.Items[i];
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): naval vehicles and others apart.
			if (Library::Delta4::Pick_Skips(type)) {
				continue;
			}
		}
		if (house.CanBuild(type, false, false) == CanBuildResult::Unbuildable) { // 0x4F7870
			continue;
		}
		if constexpr (Library::Points) {
			// LIBRARY Beta4 EnableAIBuildLimitation= (NPatch Extended).
			if (Library::Beta4::At_Build_Limit(&house, type)) {
				continue;
			}
		}
		int const cost = type->GetActualCost(&house); // slot 33
		if (cost > house.Available_Money()) { // IHouse slot 6
			continue;
		}
		if (listWanted == -1 || listWanted < wanted) {
			listWanted = wanted;
			listed = 0;
		}
		if (int * const entry = at(list, listed)) {
			*entry = i;
		}
		++listed;
		int const * const first = at(earliest, i);
		int const frameOfType = first != nullptr ? *first : 0;
		if (earliestType == -1 || frameOfType < earliestFrame) {
			earliestFrame = frameOfType;
			earliestType = i;
		}
	}

	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	int const drawn = random.RandomRanged(0, 0x7FFFFFFE);
	// The draw scaled by 1 / 0x7FFFFFFE (the double at 0x7E3570) against
	// the percent x 0.01 (0x7E3808); fcompp on the two products.
	double const fraction = FPU::Chop_Multiply(static_cast<double>(drawn), 0x1.0000000400000p-31);
	double const chance = FPU::Chop_Multiply(static_cast<double>(rules.FillEarliestTeamProbability.Items[house.AIDifficulty]),
		0.01); // +0x13F4, +0x184
	if (fraction < chance) {
		producing = earliestType;
		return;
	}
	if (listed != 0) {
		int const * const entry = at(list, random.RandomRanged(0, listed - 1));
		producing = entry != nullptr ? *entry : 0;
	}
}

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
// Otherwise the teams' pick (PickForTeams above) over the vehicles:
// UnitClass::Array, UnitTypeClass::Array, ProducingUnitTypeIndex.
int HouseClass::AI_VehicleConstructionUpdate()
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): a naval vehicle is chosen apart, for
		// the shipyards, while the war factories build on.
		if (Library::Delta4::Naval_Apart(this) && Library::Delta4::Naval_Pick(this) == -1) {
			int naval = -1;
			Library::Delta4::Pick_Mode(1);
			PickForTeams(*this, AbstractType::UnitType, UnitClass::Array, UnitTypeClass::Array, naval);
			Library::Delta4::Pick_Mode(-1);
			Library::Delta4::Set_Naval_Pick(this, naval);
		}
	}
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

	if constexpr (Library::Points) {
		Library::Delta4::Pick_Mode(Library::Delta4::Naval_Apart(this) ? 0 : -1); // LIBRARY Delta4: not naval
	}
	PickForTeams(*this, AbstractType::UnitType, UnitClass::Array, UnitTypeClass::Array, ProducingUnitTypeIndex); // 0x8B410C; 0xA83CE4
	if constexpr (Library::Points) {
		Library::Delta4::Pick_Mode(-1);
	}
	return 15;
}

// gamemd 0x4FEEE0 HouseClass::AI_InfantryConstructionUpdate() (?)
//
// While no infantry is chosen (ProducingInfantryTypeIndex -1) the teams'
// pick (PickForTeams) over InfantryClass::Array and InfantryTypeClass::
// Array; 15 (the frames until the next pick) either way.
int HouseClass::AI_InfantryConstructionUpdate()
{
	if (ProducingInfantryTypeIndex == -1) { // +0x5654
		PickForTeams(*this, AbstractType::InfantryType, InfantryClass::Array, InfantryTypeClass::Array, // 0xA83DEC; 0xA8E34C
			ProducingInfantryTypeIndex);
	}
	return 15;
}

// gamemd 0x4FF210 HouseClass::AI_AircraftConstructionUpdate() (?)
//
// The same for aircraft (ProducingAircraftTypeIndex, AircraftClass::Array,
// AircraftTypeClass::Array); the instructions are 0x4FEEE0's with the
// kind 3, the arrays 0xA8E394 / 0xA8B21C and the field +0x5658.
int HouseClass::AI_AircraftConstructionUpdate()
{
	if (ProducingAircraftTypeIndex == -1) { // +0x5658
		PickForTeams(*this, AbstractType::AircraftType, AircraftClass::Array, AircraftTypeClass::Array, // 0xA8E394; 0xA8B21C
			ProducingAircraftTypeIndex);
	}
	return 15;
}
