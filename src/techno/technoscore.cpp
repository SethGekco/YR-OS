// TechnoClass slots 56 and 57: the score and statistics kept when a techno
// dies (wave 16b, upper range). From the disassembly of 0x702D40 and
// 0x703230; the pseudocode loses the destroyer argument.

#include "techno/technoclass.h"

#include "library/beta4.h"
#include "library/delta3.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma7.h"
#include "library/gamma8.h"
#include "library/gamma9.h"
#include "runtime/fixes.h"
#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha5.h"
#include "library/library.h"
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

// The type of `earner` when it is Trainable (+0xC8E), else null. The
// type is read unchecked (see FIX DestroyerNoType in RegisterDestruction).
TechnoTypeClass * Trainable_Type(TechnoClass const * earner)
{
	TechnoTypeClass * const type = earner->GetTechnoType(); // slot 33
	if constexpr (Fixes::Enabled) {
		if (type == nullptr) {
			return nullptr; // FIX DestroyerNoType
		}
	}
	return type->Trainable ? type : nullptr;
}

// One more in counter `index` of a per-house table of 20, unchecked: an
// index outside the table writes next to it (see FIX KillCountHouseIndex
// in RegisterDestruction).
void Count_Of_House(int (&table)[20], int index)
{
	if constexpr (Fixes::Enabled) {
		if (index < 0 || index >= 20) {
			return; // FIX KillCountHouseIndex
		}
	}
	++(&table[0])[index]; // unchecked
}

// Whether the victim's owner is counted: always (through null without
// one) unless the FIX VictimNoOwner (see RegisterDestruction) skips a
// missing owner.
bool Has_Owner(HouseClass const * owner)
{
	if constexpr (Fixes::Enabled) {
		return owner != nullptr; // FIX VictimNoOwner
	}
	return true;
}

// The statistics of a death: the killed types of `scorer` (with a culprit,
// when the type scores) and the counts of the victim's owner, by kind.
// The original's cases fall through with a "counted" flag; with the type
// read again for each, exactly the kind's own counter takes the death.
// The owner and the scorer are written through unchecked (see FIX
// VictimNoOwner and FIX DestroyerNoOwner in RegisterDestruction).
void Count_Death(TechnoClass * self, bool culprit, HouseClass * scorer)
{
	HouseClass * const owner = self->Owner; // +0x21C
	bool scores = culprit && !self->GetTechnoType()->DontScore; // +0xC9F
	if constexpr (Fixes::Enabled) {
		scores = scores && scorer != nullptr; // FIX DestroyerNoOwner
	}
	switch (self->WhatAmI()) { // slot 11
	case AbstractType::Building: {
		BuildingClass * const building = static_cast<BuildingClass *>(self);
		if (self->GetTechnoType()->Insignificant) { // +0x232
			return;
		}
		if (building->OwnerCountryIndex != -1 && Has_Owner(owner)) { // +0x53C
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
		if (Has_Owner(owner)) {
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
	// The type is asked unchecked.
	TechnoTypeClass const * const type = GetTechnoType(); // slot 33
	if constexpr (Fixes::Enabled) {
		// FIX RegisterDestructionNoType: the executable asks the type for
		// the cost unchecked (through null without one); this does
		// nothing then.
		if (type == nullptr) {
			return;
		}
	}
	int cost = type->GetActualCost(Owner); // slot 33 of the type; +0x21C
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 Bounty (1.08): money for the kill.
		Library::Alpha5::Give_Bounty(this, destroyer, cost);
		// LIBRARY Gamma8 Bounty= (Ares 0.C).
		Library::Gamma8::Give_Bounty(this, destroyer);
		// LIBRARY Gamma12 trigger events 84, 83 and 85 (Ares 3.0).
		Library::Gamma12::Raise_Death(this, destroyer, nullptr);
	}
	Raise_Death_Events(this, destroyer != nullptr);
	if (GetTechnoType()->DontScore) { // +0xC9F
		return;
	}
	HouseClass * const scorer = destroyer != nullptr ? destroyer->Owner : nullptr;
	// FIX DestroyerNoOwner: the executable scores a destroyer's owner
	// unchecked (writing through null without one); this scores nothing
	// for a destroyer without an owner (the loss is still counted).
	// FIX VictimNoOwner: the executable counts the loss and the last
	// attacker on the victim's owner unchecked; this skips a missing owner.
	// FIX DestroyerNoType: the executable asks the destroyer's (its
	// transport's, its spawner's) type unchecked; this takes no type as
	// not Trainable and not a missile.
	// FIX KillCountHouseIndex: the executable counts the death by house at
	// any index (past the twenty counted houses into the fields behind the
	// arrays); this counts only the twenty.
	bool scored = destroyer != nullptr;
	if constexpr (Fixes::Enabled) {
		scored = scorer != nullptr;
	}
	if (scored) {
		cost = Worth(this, scorer, cost);
		TechnoClass * const transport = destroyer->Transporter; // +0x11C
		TechnoTypeClass * earnerType = nullptr;
		bool shared = false; // Gamma 2's sharing
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Experience.* (Ares 0.2).
			// LIBRARY Gamma12 (Ares 3.0): a parasite eating an ally (or its
			// own house's unit) gains nothing.
			// LIBRARY Beta4 (NPExt 2, 5, 22): passengers, mind control,
			// spawned aircraft.
			shared = Library::Gamma12::Parasite_Ally_Kill(this, destroyer)
				|| Library::Gamma2::Share_Experience(this, destroyer, cost)
				|| Library::Beta4::Share_Experience(this, destroyer, cost);
		}
		if (shared) {
		} else if (destroyer->InOpenToppedTransport && transport != nullptr // +0x82
			&& (earnerType = Trainable_Type(transport)) != nullptr) {
			// LIBRARY Beta4 fix 55 (NPatch Extended): the earner's house's
			// cost (here and below).
			transport->Veterancy.Add(earnerType->GetActualCost(Library::Points ? Library::Beta4::Earner_House(transport, Owner)
																				: Owner), cost); // 0x74FF50
		} else if ((earnerType = Trainable_Type(destroyer)) != nullptr) {
			destroyer->Veterancy.Add(earnerType->GetActualCost(Library::Points ? Library::Beta4::Earner_House(destroyer, Owner)
																				: Owner), cost);
		} else if ((!Fixes::Enabled || destroyer->GetTechnoType() != nullptr) // FIX DestroyerNoType
			&& destroyer->GetTechnoType()->MissileSpawn) { // +0xD68
			TechnoClass * const spawner = destroyer->SpawnOwner; // +0x2D4
			if (spawner != nullptr && (earnerType = Trainable_Type(spawner)) != nullptr) {
				spawner->Veterancy.Add(earnerType->GetActualCost(Library::Points ? Library::Beta4::Earner_House(spawner, Owner)
																				  : Owner), cost);
			}
		} else if (destroyer->CanOccupyFire() && destroyer->WhatAmI() == AbstractType::Building) { // slot 256, slot 11
			// The firing occupant's own Type (+0x6C0), Trainable or not,
			// read unchecked.
			BuildingClass * const garrison = static_cast<BuildingClass *>(destroyer);
			// LIBRARY Beta4 fix 66 (NPatch Extended): the one who fired.
			int const index = Library::Points ? Library::Beta4::Firing_Occupant(garrison, garrison->FiringOccupantIndex)
											  : garrison->FiringOccupantIndex; // +0x69C
			if constexpr (Fixes::Enabled) {
				// FIX FiringOccupantBound: the executable reads the firing
				// occupant at FiringOccupantIndex unchecked (past the
				// occupants: garbage C++ cannot reproduce; the default reads
				// past them) and its type unchecked; this earns nothing then.
				if (index >= 0 && index < garrison->Occupants.Count) { // +0x688
					InfantryClass * const occupant = garrison->Occupants.Items[index];
					// LIBRARY Gamma7 (Ares 0.9): only a Trainable= occupant.
					if (occupant != nullptr && occupant->Type != nullptr
						&& (!Library::Points || Library::Gamma7::Occupant_Trains(occupant))) {
						occupant->Veterancy.Add(occupant->Type->GetActualCost(
							Library::Points ? Library::Beta4::Earner_House(occupant, Owner) : Owner), cost);
						// LIBRARY Gamma9 (Ares 0.D): promoted inside, at once.
						Library::Gamma9::Promote_Occupant(occupant);
					}
				}
			} else if constexpr (Library::Points) {
				// LIBRARY Gamma7 (Ares 0.9): only a Trainable= occupant.
				InfantryClass * const occupant = garrison->Occupants.Items[index];
				if (Library::Gamma7::Occupant_Trains(occupant)) {
					occupant->Veterancy.Add(occupant->Type->GetActualCost(
						Library::Points ? Library::Beta4::Earner_House(occupant, Owner) : Owner), cost);
					// LIBRARY Gamma9 (Ares 0.D): promoted inside, at once.
					Library::Gamma9::Promote_Occupant(occupant);
				}
			} else {
				InfantryClass * const occupant = garrison->Occupants.Items[index];
				occupant->Veterancy.Add(occupant->Type->GetActualCost(Owner), cost);
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Beta4 (NPExt 22): a promoted carrier's aircraft too.
			Library::Beta4::Promote_Spawns(destroyer);
		}
		if (Has_Owner(Owner)) {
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
	if constexpr (Fixes::Enabled) {
		// FIX RegisterKillNoType: the executable asks the type for the
		// cost unchecked (through null without one); this does nothing
		// then. FIX VictimNoOwner and FIX KillCountHouseIndex (as in
		// RegisterDestruction) apply here too.
		if (type == nullptr) {
			return;
		}
	}
	int cost = type->GetActualCost(Owner);
	if constexpr (Library::Points) {
		// LIBRARY Gamma12 trigger events 84, 83 and 85 (Ares 3.0).
		Library::Gamma12::Raise_Death(this, nullptr, destroyer);
		// LIBRARY Delta3 (Phobos 0.3): a vehicle's own death events too.
		Library::Delta3::Unit_Kill_Events(this, destroyer != nullptr);
	}
	Raise_Death_Events(this, destroyer != nullptr);
	if (destroyer != nullptr) {
		cost = Worth(this, destroyer, cost);
		if (Has_Owner(Owner)) {
			Owner->WhoLastHurtMe = destroyer->ArrayIndex; // +0x548C; +0x30
		}
		destroyer->PointTotal += cost; // +0x54E8
	}
	Count_Death(this, destroyer != nullptr, destroyer);
}
