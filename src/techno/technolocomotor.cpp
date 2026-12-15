#include "techno/technoclass.h"

#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "parasite/parasiteclass.h"
#include "spawn/spawnmanagerclass.h"
#include "team/teamclass.h"
#include "types/technotypeclass.h"

// gamemd 0x710000 TechnoClass::ImbueLocomotor(FootClass *, CLSID)
void TechnoClass::ImbueLocomotor(FootClass * target, ClassID clsid)
{
	if (target == nullptr) {
		return;
	}
	if (target->SpawnManager != nullptr) { // +0x2D0
		target->SpawnManager->KillNodes(); // 0x6B7100
	}
	FootClass * const eater = target->ParasiteEatingMe; // +0x694
	if (eater != nullptr && eater->ParasiteImUsing != nullptr // +0x69C
		&& eater->GetTechnoType()->Naval) { // slot 33; +0xCCE
		eater->ParasiteImUsing->ExitUnit(); // 0x62A4A0
	}

	// The COM errors: the original raises one (0x7DC720, an exception
	// nothing catches) for a failed IPiggyback query other than
	// E_NOINTERFACE, a failed creation, and E_POINTER for a missing
	// locomotor or interface it is about to call. The queries answer S_OK
	// or E_NOINTERFACE here; for the rest the function stops instead
	// (marked below), with its references given back.
	IPiggyback * riding = nullptr; // the target's locomotor as a piggyback
	if (target->Locomotor != nullptr) { // +0x674
		LocomotionClass::TryPiggyback(&riding, &target->Locomotor); // 0x45AF20
	}

	if (target->GetTechnoType()->ResourceGatherer && riding != nullptr // slot 33; +0x5EC
		&& target->LocomotorSource == nullptr && riding->Is_Piggybacking()) { // +0x2B0; IPiggyback slot 7
		if (riding->Is_Ok_To_End()) { // slot 5
			// The ride ends: the locomotor underneath comes back.
			if (target->Locomotor != nullptr) {
				target->Locomotor->Release();
			}
			target->Locomotor = nullptr;
			riding->End_Piggyback(&target->Locomotor); // slot 4
		} else {
			// (The locomotor exists: the piggyback came from it.)
			target->Locomotor->Stop_Moving();          // ILocomotion slot 18
			target->ForceMission(Mission::None);       // slot 124
			target->QueueMission(Mission::Stop, false); // slot 122
		}
		riding->Release();
		return;
	}

	if (target->Locomotor == nullptr) {
		// E_POINTER raised in the original.
		if (riding != nullptr) {
			riding->Release();
		}
		return;
	}
	target->Locomotor->Mark_All_Occupation_Bits(MarkType::Up); // ILocomotion slot 39 with 0
	target->Locomotor->Force_Track(-1, CoordStruct{0, 0, 0});   // slot 28; 0xB0EA90
	CoordStruct where;
	target->UnmarkAllOccupationBits(*target->GetCoords(&where)); // slots 61, 18
	target->FrozenStill = true; // +0x6B6
	target->Guard();            // slot 244

	IPiggyback * piggy = nullptr;
	if (target->Locomotor != nullptr) {
		LocomotionClass::TryPiggyback(&piggy, &target->Locomotor);
	}
	// The new locomotor's holder is the target argument's stack slot in
	// the original.
	ILocomotion * made = nullptr;
	LocomotionClass::CreateInstance(&made, &clsid, nullptr, 7); // 0x41C250
	if (made == nullptr) {
		// The failed creation (or E_POINTER) raised in the original.
		if (piggy != nullptr) {
			piggy->Release();
		}
		if (riding != nullptr) {
			riding->Release();
		}
		return;
	}
	made->Link_To_Object(target); // ILocomotion slot 3
	IPiggyback * madePiggy = nullptr;
	LocomotionClass::TryPiggyback(&madePiggy, &made);
	LocomotionClass::AssignPiggyback(&piggy, madePiggy); // 0x5233A0
	if (madePiggy != nullptr) {
		madePiggy->Release();
	}

	if (piggy != nullptr) {
		if (LocomotorTarget != nullptr) { // +0x2AC
			ReleaseLocomotor(false);      // 0x70FEE0
		}
		if (target->LocomotorTarget != nullptr) {
			target->ReleaseLocomotor(true);
		}
		piggy->Begin_Piggyback(target->Locomotor); // IPiggyback slot 3
		ILocomotion * const old = target->Locomotor;
		if (old != made) {
			target->Locomotor = made;
			LocomotionClass::AddRef1(&target->Locomotor); // 0x6CE270
			if (old != nullptr) {
				old->Release();
			}
		}
		// The target cast by its Techno flag: a foot always has it. As in
		// the original, LocomotorSource is written through the cast
		// unchecked (address 0x2B0 were it null; the calls through
		// LocomotorTarget below would fault next anyway).
		FootClass * const victim =
			(target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 ? target : nullptr;
		LocomotorTarget = victim;
		victim->LocomotorSource = this; // +0x2B0
		// LocomotorTarget is read again for each call.
		LocomotorTarget->SetDestination(this, true); // slot 288
		LocomotorTarget->Deselect();                 // slot 84
		if (target->Team != nullptr) {               // +0x5D4
			target->Team->LiberateMember(target, -1, false); // 0x6EA870
		}
		target->IsAttackedByLocomotor = true; // +0x6AD
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): a harvester stops unloading.
			Library::Delta4::Lifted_Unload(target);
		}
		TechnoClass * const link = target->GetNthLink(0); // 0x65AD30
		if (link != nullptr && link->WhatAmI() == AbstractType::Building) { // slot 11
			target->SendToEachLink(RadioCommand::NotifyUnlink); // slot 160 with 3
		}
		LocomotorTarget->QueueMission(Mission::Guard, true);
		if (!LocomotorTarget->Owner->IsHumanPlayer // +0x21C; +0x1EC
			&& !LocomotorTarget->GetTechnoType()->ResourceGatherer
			&& !LocomotorTarget->Owner->Type->MultiplayPassive) { // +0x34; +0x1A6
			LocomotorTarget->QueueMission(Mission::Hunt, false);
		}
	}
	made->Release();
	if (piggy != nullptr) {
		piggy->Release();
	}
	if (riding != nullptr) {
		riding->Release();
	}
}
