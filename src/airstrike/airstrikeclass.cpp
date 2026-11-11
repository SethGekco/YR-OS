#include "airstrike/airstrikeclass.h"

#include "foot/footclass.h"
#include "game/globals.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

DynamicVectorClass<AirstrikeClass *> AirstrikeClass::Array;

// gamemd 0x41D380 AirstrikeClass::AirstrikeClass(TechnoClass*)
AirstrikeClass::AirstrikeClass(TechnoClass * owner)
	: AbstractClass()
{
	// The vtable pointers are stored, then DynamicVectorClass::AddItem
	// inlined.
	Array.AddItem(this);

	IsOnMission = false;
	Owner = owner;
	unknown_bool_3D = false;
	// The type is asked for six times (slot 33, +0x84), once per field.
	AirstrikeTeam = owner->GetTechnoType()->AirstrikeTeam;
	EliteAirstrikeTeam = Owner->GetTechnoType()->EliteAirstrikeTeam;
	AirstrikeRechargeTime = Owner->GetTechnoType()->AirstrikeRechargeTime;
	EliteAirstrikeRechargeTime = Owner->GetTechnoType()->EliteAirstrikeRechargeTime;
	AirstrikeTeamType = Owner->GetTechnoType()->AirstrikeTeamType;
	EliteAirstrikeTeamType = Owner->GetTechnoType()->EliteAirstrikeTeamType;
	FirstObject = nullptr;
	Target = nullptr;
}

// gamemd 0x41DD50 AirstrikeClass::~AirstrikeClass() (deleting)
AirstrikeClass::~AirstrikeClass()
{
	// DynamicVectorClass::Remove inlined: the first entry that is this
	// object goes, the later ones move down.
	int const index = Array.FindItemIndex(this);
	if (index != -1) {
		Array.RemoveItem(index);
	}
}

// gamemd 0x41D7A0 AirstrikeClass::GetClassID(ClassID *) const
long AirstrikeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x70DE3921, 0x11D51E26, 0xA000958F, 0x9C4B8324.
	*id = ClassID{0x70DE3921, 0x1E26, 0x11D5, {0x8F, 0x95, 0x00, 0xA0, 0x24, 0x83, 0x4B, 0x9C}};
	return 0;
}

// gamemd 0x41D6E0 AirstrikeClass::ComputeCRC(CRCEngine &) const
void AirstrikeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}

// gamemd 0x41DB40 AirstrikeClass::ClearTarget()
void AirstrikeClass::ClearTarget()
{
	if (!Game::IsActive) {
		return;
	}

	// One aircraft out of ammunition empties the whole flight.
	for (FootClass * member = FirstObject; member != nullptr; member = member->NextTeamMember) {
		if (member->Ammo == 0) {
			for (FootClass * each = FirstObject; each != nullptr; each = each->NextTeamMember) {
				each->Ammo = 0;
			}
			break;
		}
	}

	// At most 101 aircraft are called off; a longer list keeps its rest.
	FootClass * member = FirstObject;
	for (int count = 0; member != nullptr && count < 0x65; ++count) {
		member->QueueMission(Mission::Retreat, false);
		member->SetTarget(nullptr);
		member->SetDestination(nullptr, true);
		member = member->NextTeamMember;
	}

	ObjectClass * const target = Target;
	unknown_bool_3D = false;
	if (target != nullptr && target->WhatAmI() == AbstractType::Building) {
		TechnoClass * const building = static_cast<TechnoClass *>(target);
		if (building->Airstrike == this) {
			// The last other air strike aimed at the building takes over.
			AirstrikeClass * other = nullptr;
			for (int i = 0; i < Array.Count; ++i) {
				AirstrikeClass * const each = Array.Items[i];
				if (each != this && each->Target == target) {
					other = each;
				}
			}
			building->Airstrike = other;
			if (other == nullptr && Game::IsActive) {
				building->Mark(MarkType::Change);
			}
			// Kept from the executable; `other` is never this air strike.
			if (building->Airstrike == this) {
				building->Airstrike = nullptr;
			}
		}
	}
	Target = nullptr;
}

// gamemd 0x41DA20 AirstrikeClass::ResetTarget(ObjectClass*)
void AirstrikeClass::ResetTarget(ObjectClass * target)
{
	// A flight that has not the same ammunition all over is called off.
	if (FirstObject != nullptr) {
		for (FootClass * member = FirstObject->NextTeamMember; member != nullptr; member = member->NextTeamMember) {
			if (member->Ammo != FirstObject->Ammo) {
				ClearTarget();
				return;
			}
		}
	}

	TechnoClass * oldBuilding = nullptr;
	if (Target != nullptr && Target->WhatAmI() == AbstractType::Building) {
		oldBuilding = static_cast<TechnoClass *>(Target);
	}
	TechnoClass * newBuilding = nullptr;
	if (target != nullptr && target->WhatAmI() == AbstractType::Building) {
		newBuilding = static_cast<TechnoClass *>(target);
	}

	// Quirk kept: the old building loses its marker whichever air strike
	// the marker belonged to.
	if (oldBuilding != nullptr) {
		oldBuilding->Airstrike = nullptr;
		oldBuilding->StopAirstrikeTimer();
		oldBuilding->Mark(MarkType::Change);
	}
	Target = nullptr;
	if (newBuilding != nullptr) {
		newBuilding->Airstrike = this;
		newBuilding->StartAirstrikeTimer(100000);
		newBuilding->Mark(MarkType::Change);
	}
	Target = target;

	// The count runs on when the list is shorter: nothing more happens.
	FootClass * member = FirstObject;
	for (int i = 0; i < EliteAirstrikeTeamTypeIndex; ++i) {
		if (member != nullptr) {
			if (member->Ammo > 0) {
				member->SetTarget(target);
				member->QueueMission(Mission::Attack, false);
				unknown_bool_3D = true;
			}
			member = member->NextTeamMember;
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AirstrikeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x41E0A0 VectorClass<AirstrikeClass *>::~VectorClass() (deleting)
// gamemd 0x41E0F0 DynamicVectorClass<AirstrikeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AirstrikeClass *>::~VectorClass();
// gamemd 0x41DE40 VectorClass<AirstrikeClass *>::operator==(VectorClass<AirstrikeClass *> const &) const
template bool VectorClass<AirstrikeClass *>::operator==(VectorClass<AirstrikeClass *> const &) const;
// gamemd 0x41DE80 VectorClass<AirstrikeClass *>::SetCapacity(int, AirstrikeClass * *)
template bool VectorClass<AirstrikeClass *>::SetCapacity(int, AirstrikeClass * *);
// gamemd 0x41DFC0 DynamicVectorClass<AirstrikeClass *>::SetCapacity(int, AirstrikeClass * *)
template bool DynamicVectorClass<AirstrikeClass *>::SetCapacity(int, AirstrikeClass * *);
// gamemd 0x41DF30 VectorClass<AirstrikeClass *>::Clear()
template void VectorClass<AirstrikeClass *>::Clear();
// gamemd 0x41DDE0 DynamicVectorClass<AirstrikeClass *>::Clear()
template void DynamicVectorClass<AirstrikeClass *>::Clear();
// gamemd 0x41DF60 VectorClass<AirstrikeClass *>::FindItemIndex(AirstrikeClass * const &) const
template int VectorClass<AirstrikeClass *>::FindItemIndex(AirstrikeClass * const &) const;
// gamemd 0x41E070 DynamicVectorClass<AirstrikeClass *>::FindItemIndex(AirstrikeClass * const &) const
template int DynamicVectorClass<AirstrikeClass *>::FindItemIndex(AirstrikeClass * const &) const;
// gamemd 0x41DFA0 VectorClass<AirstrikeClass *>::GetItemIndex(AirstrikeClass * const *) const
// gamemd 0x41DE10 VectorClass<AirstrikeClass *>::GetItemIndex(AirstrikeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AirstrikeClass *>::GetItemIndex(AirstrikeClass * const *) const;
// gamemd 0x41DE30 VectorClass<AirstrikeClass *>::GetItem(int) const
template AirstrikeClass * VectorClass<AirstrikeClass *>::GetItem(int) const;
