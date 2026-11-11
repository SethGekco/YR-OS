// HouseClass: taking a techno out of the house's counts (the mirror images
// of AddTracking and RegisterGain in houseclass.cpp).

#include "house/houseclass.h"

#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "runtime/fpu.h"
#include "sidebar/sidebarclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/tiberiumclass.h"
#include "unittype/unittypeclass.h"

namespace {

// MERGE: BuildingClass::RegisteredAsPoweredUnitSource (+0x662, YRpp's name)
// is not declared in the lower range's header yet. Nothing can have set a
// flag that does not exist, so until then it reads as clear; both helpers
// take effect by themselves once the header declares it.
template<class Building>
bool IsPoweredUnitSource(Building const * building)
{
	if constexpr (requires { building->RegisteredAsPoweredUnitSource; }) {
		return building->RegisteredAsPoweredUnitSource;
	} else {
		return false;
	}
}

template<class Building>
void ClearPoweredUnitSource(Building * building)
{
	if constexpr (requires { building->RegisteredAsPoweredUnitSource; }) {
		building->RegisteredAsPoweredUnitSource = false;
	}
}

} // namespace

// gamemd 0x4FF550 HouseClass::RemoveTracking(TechnoClass*)
void HouseClass::RemoveTracking(TechnoClass * techno)
{
	techno->CountedAsOwned = false; // +0x3CC
	if (techno->GetTechnoType()->Insignificant || techno->GetTechnoType()->DontScore) { // +0x232, +0xC9F
		return;
	}
	switch (techno->WhatAmI()) {
	case AbstractType::Unit:
		--OwnedUnits; // +0x2E8
		OwnedUnitTypes.Decrement(techno->GetTechnoType()->GetArrayIndex()); // +0x5514
		if (techno->GetTechnoType()->Naval && techno->GetTechnoType()->Passengers == 0) { // +0xCCE, +0x5E0
			--OwnedNavy; // +0x2EC
		}
		break;
	case AbstractType::Aircraft:
		--OwnedAircraft; // +0x2F8
		OwnedAircraftTypes.Decrement(techno->GetTechnoType()->GetArrayIndex()); // +0x553C
		break;
	case AbstractType::Building: {
		// The building's own Type field (+0x520), not the slot.
		BuildingTypeClass const * const type = static_cast<BuildingClass *>(techno)->Type;
		if (!techno->IsStrange() // slot 32
			&& (type->UndeploysInto == nullptr || !type->UndeploysInto->ResourceGatherer)) { // +0x408, +0x5EC
			--OwnedBuildings; // +0x2F0
		} else {
			--OwnedUnits;
		}
		OwnedBuildingTypes.Decrement(techno->GetTechnoType()->GetArrayIndex()); // +0x5500
		break;
	}
	case AbstractType::Infantry:
		// Quirk kept: AddTracking leaves an Absorbed infantry uncounted;
		// here only the flag AddTracking set decides.
		if (techno->CountedAsOwnedSpecial) { // +0x438
			--OwnedInfantry; // +0x2F4
			techno->CountedAsOwnedSpecial = false;
		}
		OwnedInfantryTypes.Decrement(techno->GetTechnoType()->GetArrayIndex()); // +0x5528
		break;
	default:
		break;
	}
}

// gamemd 0x5025F0 HouseClass::RegisterLoss(TechnoClass*, bool)
void HouseClass::RegisterLoss(TechnoClass * techno, bool cashInStorage)
{
	if (techno->GetTechnoType()->ResourceGatherer) { // +0x5EC
		--CountResourceGatherers; // +0x158
	}
	if (techno->GetTechnoType()->ResourceDestination) { // +0x5ED
		--CountResourceDestinations; // +0x15C
	}
	// The sidebar part of the map object (ECX = 0x87F7E8).
	TabClass::Instance.OnTechnoDestroyed(techno); // 0x6A5F20

	// A building that powers a unit type and had registered as such: the
	// last one going switches the house's units of that type off.
	if (techno->GetTechnoType()->PowersUnit != nullptr // +0x40C
		&& techno != nullptr && techno->WhatAmI() == AbstractType::Building
		&& IsPoweredUnitSource(static_cast<BuildingClass *>(techno))) { // +0x662
		ClearPoweredUnitSource(static_cast<BuildingClass *>(techno));
		TechnoTypeClass const * const powered = techno->GetTechnoType()->PowersUnit;
		--PoweredUnitCenters; // +0x2D8
		if (PoweredUnitCenters == 0 && powered != nullptr) {
			bool any = false;
			for (int i = TechnoClass::Array.Count - 1; i >= 0; --i) { // 0xA8EC88
				TechnoClass * const other = TechnoClass::Array.Items[i]; // 0xA8EC7C
				if (other->Owner == this && other->GetTechnoType() == powered && !other->InLimbo) { // +0x21C, +0x81
					other->Deactivate(); // 0x70FC90
					any = true;
				}
			}
			// IsControlledByCurrentPlayer in line.
			if (any && Game::IsActive // 0xA8E9A0
				&& (SessionClass::Instance.GameMode == 0 ? (IsHumanPlayer || IsInPlayerControl) : this == CurrentPlayer)
				&& Unsorted::ScenarioInit == 0) { // 0xA8E7AC
				VoxClass::Play("EVA_RobotTanksOffline", -1, -1); // the string at 0x824E4C
			}
		}
	}

	switch (techno->WhatAmI()) {
	case AbstractType::Unit:
		if (!techno->GetTechnoType()->ConsideredAircraft && techno->GetTechnoType()->Spawns == nullptr) { // +0xD96, +0xD58
			TotalOwnedVehicleCost -= techno->GetTechnoType()->GetActualCost(this); // +0x160AC
		} else {
			TotalOwnedAircraftCost -= techno->GetTechnoType()->GetActualCost(this); // +0x160B0
		}
		// Quirk kept: RegisterGain counts a vehicle whatever DontScore
		// says; here a DontScore vehicle is not taken out again.
		if (!techno->GetTechnoType()->DontScore) { // +0xC9F
			ActiveUnitTypes.Decrement(techno->GetTechnoType()->GetArrayIndex()); // +0x5564
		}
		break;
	case AbstractType::Aircraft:
		TotalOwnedAircraftCost -= techno->GetTechnoType()->GetActualCost(this);
		if (!techno->GetTechnoType()->DontScore) {
			ActiveAircraftTypes.Decrement(techno->GetTechnoType()->GetArrayIndex()); // +0x558C
		}
		break;
	case AbstractType::Building: {
		if (!techno->GetTechnoType()->DontScore) {
			ActiveBuildingTypes.Decrement(techno->GetTechnoType()->GetArrayIndex()); // +0x5550
		}
		if (techno == nullptr) {
			break;
		}
		BuildingClass * const building = static_cast<BuildingClass *>(techno);
		if (building->Type->WeaponsFactory && !building->Type->Naval) { // +0x16BD, +0xCCE
			--CountWarfactories; // +0x160
		}
		// The power drain is not adjusted here (RegisterGain does): the
		// house is only flagged for a recheck.
		RecheckPower = true; // +0x5778
		TotalStorage -= building->Type->Storage; // +0x310; type +0x800
		if (!cashInStorage) {
			StorageClass rest;
			OwnedTiberium.Subtract(&rest, &techno->Tiberium); // 0x6C97E0; +0x2FC; techno +0x33C
			break;
		}
		// Every kind of ore the building holds is taken out of it whole
		// (2^31 asked for) and credited as GiveTiberium does, the amount
		// first truncated to a whole number. Quirk kept: OwnedTiberium is
		// not reduced on this path.
		for (int slot = techno->Tiberium.FirstUsedSlot(); slot != -1; slot = techno->Tiberium.FirstUsedSlot()) {
			int const amount = FPU::Ftol(static_cast<double>(techno->Tiberium.RemoveAmount(2147483648.0f, slot)));
			PointTotal = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(amount), 5.0), // the float at 0x7EAA00
				static_cast<double>(PointTotal))); // +0x54E8
			TiberiumClass const * const tiberium = TiberiumClass::ArrayItems[slot]; // 0xB0F4EC
			double credits = FPU::Chop_Multiply(static_cast<double>(tiberium->Value), // +0xB8
				static_cast<double>(Type->IncomeMult)); // +0x148
			credits = FPU::Chop_Multiply(credits, static_cast<double>(amount));
			Balance = FPU::Ftol(FPU::Chop_Add(credits, static_cast<double>(Balance))); // +0x30C
		}
		break;
	}
	case AbstractType::Infantry:
		if (!techno->GetTechnoType()->ConsideredAircraft) {
			TotalOwnedInfantryCost -= techno->GetTechnoType()->GetActualCost(this); // +0x160A8
		} else {
			TotalOwnedAircraftCost -= techno->GetTechnoType()->GetActualCost(this);
		}
		// Quirk kept: RegisterGain leaves a Technician out; here it is
		// taken out like any other infantry.
		if (!techno->GetTechnoType()->DontScore) {
			ActiveInfantryTypes.Decrement(techno->GetTechnoType()->GetArrayIndex()); // +0x5578
		}
		break;
	default:
		break;
	}
}

// gamemd 0x50D290 HouseClass::TakeControlOfBuildings(HouseClass *) (?)
void HouseClass::TakeControlOfBuildings(HouseClass * other)
{
	for (int i = other->Buildings.Count - 1; i >= 0; --i) { // +0x78
		BuildingClass * const building = other->Buildings.Items[i]; // +0x6C
		building->SetOwningHouse(this, false); // slot 245
		building->OriginallyOwnedByHouse = other; // +0x2E0
		building->MindControlledByHouse = this;   // +0x2CC
	}
}

// gamemd 0x50D2D0 HouseClass::ReturnControlOfBuildings(HouseClass *) (?)
void HouseClass::ReturnControlOfBuildings(HouseClass * other)
{
	for (int i = Buildings.Count - 1; i >= 0; --i) {
		BuildingClass * const building = Buildings.Items[i];
		if (building->OriginallyOwnedByHouse != other) {
			continue;
		}
		building->SetOwningHouse(other, false);
		building->OriginallyOwnedByHouse = nullptr;
		building->MindControlledByHouse = nullptr;
	}
}
