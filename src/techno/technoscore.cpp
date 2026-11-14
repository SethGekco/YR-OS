// TechnoClass slots 56 and 57: the score and statistics kept when a techno
// dies (wave 16b, upper range). From the disassembly of 0x702D40 and
// 0x703230; the pseudocode loses the destroyer argument.

#include "techno/technoclass.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "radar/radarclass.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The tag events of a death, each asked only while the object is still
// alive (+0x90) and tagged (+0x34), with the executable's empty cell
// (0xB0EA50): 6 and 4 when there is a culprit; for anything but a
// vehicle 7 (a culprit again), 0x30 and 0x1D.
void Raise_Death_Events(TechnoClass * self, bool culprit)
{
	CellStruct const cell{InitialValues::g_b0ea50, InitialValues::g_b0ea52};
	if (self->IsAlive && self->AttachedTag != nullptr && culprit) {
		self->AttachedTag->RaiseEvent(6, self, cell, false, nullptr); // 0x6E53A0
	}
	if (!self->IsAlive) {
		return;
	}
	if (self->AttachedTag != nullptr && culprit) {
		self->AttachedTag->RaiseEvent(4, self, cell, false, nullptr);
	}
	if (!self->IsAlive || self->WhatAmI() == AbstractType::Unit || !self->IsAlive) { // slot 11
		return;
	}
	if (self->AttachedTag != nullptr && culprit) {
		self->AttachedTag->RaiseEvent(7, self, cell, false, nullptr);
	}
	if (!self->IsAlive) {
		return;
	}
	if (self->AttachedTag != nullptr) {
		self->AttachedTag->RaiseEvent(0x30, self, cell, false, nullptr);
	}
	if (self->IsAlive && self->AttachedTag != nullptr) {
		self->AttachedTag->RaiseEvent(0x1D, self, cell, false, nullptr);
	}
}

// What the object is worth to `killer`: `cost` (asked before the events),
// nothing for an ally, twice for a veteran, three times for an elite one
// (VeterancyStruct at +0x150).
int Worth(TechnoClass const * self, HouseClass const * killer, int cost)
{
	if (killer->IsAlliedWith(static_cast<ObjectClass const *>(self))) { // 0x4F9A90
		return 0;
	}
	if (self->Veterancy.IsVeteran()) { // 0x74FF90
		return cost * 2;
	}
	if (self->Veterancy.IsElite()) { // 0x750010
		return cost * 3;
	}
	return cost;
}

// The type of `earner` when it is Trainable (+0xC8E), else null.
// Deliberate guard: a missing type is not Trainable.
TechnoTypeClass * Trainable_Type(TechnoClass const * earner)
{
	TechnoTypeClass * const type = earner->GetTechnoType(); // slot 33
	return type != nullptr && type->Trainable ? type : nullptr;
}

// One more in counter `index` of a per-house table of 20. Deliberate
// guard: an index outside the table is not counted (the original writes
// next to it).
void Count_Of_House(int (&table)[20], int index)
{
	if (index >= 0 && index < 20) {
		++table[index];
	}
}

// The statistics of a death: the killed types of `scorer` (with a culprit,
// when the type scores) and the counts of the victim's owner, by kind.
// The original's cases fall through with a "counted" flag; with the type
// read again for each, exactly the kind's own counter takes the death.
// Deliberate guard: an owner or a scorer that is missing is not counted
// (the original writes through the null pointer).
void Count_Death(TechnoClass * self, bool culprit, HouseClass * scorer)
{
	HouseClass * const owner = self->Owner; // +0x21C
	bool const scores = culprit && scorer != nullptr && !self->GetTechnoType()->DontScore; // +0xC9F
	switch (self->WhatAmI()) { // slot 11
	case AbstractType::Building: {
		BuildingClass * const building = static_cast<BuildingClass *>(self);
		if (self->GetTechnoType()->Insignificant) { // +0x232
			return;
		}
		if (building->OwnerCountryIndex != -1 && owner != nullptr) { // +0x53C
			++owner->TotalKilledBuildings; // +0x5488
		}
		if (scores) {
			scorer->KilledBuildingTypes.IncrementUnitCount(building->Type->ArrayIndex); // +0x3B60; +0x520, +0xDF8; 0x749020
			Count_Of_House(scorer->KilledBuildingsOfHouses, self->GetOwningHouseIndex()); // +0x5438; slot 14
		}
		break;
	}
	case AbstractType::Aircraft:
		if (scores) {
			scorer->KilledAircraftTypes.IncrementUnitCount(static_cast<AircraftClass *>(self)->Type->ArrayIndex); // +0x2348; +0x6C4
		}
		goto units;
	case AbstractType::Infantry:
		if (scores) {
			scorer->KilledInfantryTypes.IncrementUnitCount(static_cast<InfantryClass *>(self)->Type->ArrayIndex); // +0x2B50; +0x6C0
		}
		goto units;
	case AbstractType::Unit:
		if (scores) {
			scorer->KilledUnitTypes.IncrementUnitCount(static_cast<UnitClass *>(self)->Type->ArrayIndex); // +0x3358; +0x6C4
		}
	units:
		if (owner != nullptr) {
			++owner->TotalKilledUnits; // +0x5434
		}
		if (scores) {
			Count_Of_House(scorer->KilledUnitsOfHouses, self->GetOwningHouseIndex()); // +0x53E4
		}
		break;
	default:
		return;
	}
	if (RadarClass::Instance.IsShowingMode2()) { // 0x656E50
		RadarClass::Instance.QueueRedraw(false); // 0x656E90
	}
}

} // namespace

// gamemd 0x702D40 TechnoClass::RegisterDestruction(TechnoClass *)
void TechnoClass::RegisterDestruction(TechnoClass * destroyer)
{
	// Deliberate guard: an object without a type does nothing (the
	// original calls through the null pointer).
	TechnoTypeClass const * const type = GetTechnoType(); // slot 33
	if (type == nullptr) {
		return;
	}
	int cost = type->GetActualCost(Owner); // slot 33 of the type; +0x21C
	Raise_Death_Events(this, destroyer != nullptr);
	if (GetTechnoType()->DontScore) { // +0xC9F
		return;
	}
	HouseClass * const scorer = destroyer != nullptr ? destroyer->Owner : nullptr;
	// Deliberate guard: a destroyer without an owner scores nothing.
	if (scorer != nullptr) {
		cost = Worth(this, scorer, cost);
		TechnoClass * const transport = destroyer->Transporter; // +0x11C
		TechnoTypeClass * earnerType = nullptr;
		if (destroyer->InOpenToppedTransport && transport != nullptr // +0x82
			&& (earnerType = Trainable_Type(transport)) != nullptr) {
			transport->Veterancy.Add(earnerType->GetActualCost(Owner), cost); // 0x74FF50
		} else if ((earnerType = Trainable_Type(destroyer)) != nullptr) {
			destroyer->Veterancy.Add(earnerType->GetActualCost(Owner), cost);
		} else if (destroyer->GetTechnoType() != nullptr && destroyer->GetTechnoType()->MissileSpawn) { // +0xD68
			TechnoClass * const spawner = destroyer->SpawnOwner; // +0x2D4
			if (spawner != nullptr && (earnerType = Trainable_Type(spawner)) != nullptr) {
				spawner->Veterancy.Add(earnerType->GetActualCost(Owner), cost);
			}
		} else if (destroyer->CanOccupyFire() && destroyer->WhatAmI() == AbstractType::Building) { // slot 256, slot 11
			// The firing occupant's own Type (+0x6C0), Trainable or not.
			// Deliberate guard: an index outside the occupants (the
			// original reads past them) or an occupant without a type earns
			// nothing.
			BuildingClass * const garrison = static_cast<BuildingClass *>(destroyer);
			int const index = garrison->FiringOccupantIndex; // +0x69C
			if (index >= 0 && index < garrison->Occupants.Count) { // +0x688
				InfantryClass * const occupant = garrison->Occupants.Items[index];
				if (occupant != nullptr && occupant->Type != nullptr) {
					occupant->Veterancy.Add(occupant->Type->GetActualCost(Owner), cost);
				}
			}
		}
		if (Owner != nullptr) {
			Owner->WhoLastHurtMe = destroyer->GetOwningHouseIndex(); // +0x548C; slot 14
		}
		scorer->PointTotal += cost; // +0x54E8
	}
	Count_Death(this, destroyer != nullptr, scorer);
}

// gamemd 0x703230 TechnoClass::RegisterKill(HouseClass *)
void TechnoClass::RegisterKill(HouseClass * destroyer)
{
	TechnoTypeClass const * const type = GetTechnoType(); // slot 33
	if (type == nullptr) {
		return; // deliberate guard, as in RegisterDestruction
	}
	int cost = type->GetActualCost(Owner);
	Raise_Death_Events(this, destroyer != nullptr);
	if (destroyer != nullptr) {
		cost = Worth(this, destroyer, cost);
		if (Owner != nullptr) {
			Owner->WhoLastHurtMe = destroyer->ArrayIndex; // +0x548C; +0x30
		}
		destroyer->PointTotal += cost; // +0x54E8
	}
	Count_Death(this, destroyer != nullptr, destroyer);
}
