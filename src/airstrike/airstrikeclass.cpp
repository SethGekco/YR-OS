#include "airstrike/airstrikeclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "saveload/classids.h"
#include "team/reinforcements.h"
#include "rules/rulesclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "techno/technoclass.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h"

// gamemd 0x41D280 AirstrikeClass::Array initializer (?)
// gamemd 0x41D2C0 AirstrikeClass::Array exit routine (?)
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

// gamemd 0x41D300 AirstrikeClass::AirstrikeClass()
AirstrikeClass::AirstrikeClass()
	: AbstractClass()
{
	// The vtable pointers, then DynamicVectorClass::AddItem inlined.
	Array.AddItem(this);
}

// gamemd 0x41D490 AirstrikeClass::AirstrikeClass(noinit_t) (?)
void AirstrikeClass::ConstructNoInit()
{
	// AbstractClass's no-init constructor (0x4101C0) and the four vtable
	// words (0x7E29A8 ..): nothing a field holds changes.
}

// gamemd 0x41D4C0 AirstrikeClass::~AirstrikeClass()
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
long OPENYR_SYSTEM_CALL AirstrikeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x70DE3921, 0x11D51E26, 0xA000958F, 0x9C4B8324.
	*id = ClassIds::Airstrike;
	return 0;
}

// gamemd 0x41D6F0 AirstrikeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL AirstrikeClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) >= 0) {
		// The no-init constructor (0x4101C0) and the vtables again: the
		// language's part.
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));                  // +0x4C; 0x6CF240 on 0xB0C110
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Target));                 // +0x50
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&AirstrikeTeamType));      // +0x54
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&EliteAirstrikeTeamType)); // +0x58
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&FirstObject));            // +0x5C
	}
	return result;
}

// gamemd 0x41D780 AirstrikeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL AirstrikeClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320, a tail call
}

void AirstrikeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, static_cast<unsigned>(AirstrikeTeam));
	Put32(image, 0x28, static_cast<unsigned>(EliteAirstrikeTeam));
	Put32(image, 0x2C, static_cast<unsigned>(AirstrikeTeamTypeIndex));
	Put32(image, 0x30, static_cast<unsigned>(EliteAirstrikeTeamTypeIndex));
	Put32(image, 0x34, static_cast<unsigned>(unknown_34));
	Put32(image, 0x38, static_cast<unsigned>(unknown_38));
	image[0x3C] = IsOnMission ? 1 : 0;
	image[0x3D] = unknown_bool_3D ? 1 : 0;
	Put32(image, 0x40, static_cast<unsigned>(TeamDissolveFrame));
	Put32(image, 0x44, static_cast<unsigned>(AirstrikeRechargeTime));
	Put32(image, 0x48, static_cast<unsigned>(EliteAirstrikeRechargeTime));
	Put32(image, 0x4C, IdOf(Owner));
	Put32(image, 0x50, IdOf(Target));
	Put32(image, 0x54, IdOf(AirstrikeTeamType));
	Put32(image, 0x58, IdOf(EliteAirstrikeTeamType));
	Put32(image, 0x5C, IdOf(FirstObject));
}

void AirstrikeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	AirstrikeTeam = static_cast<int>(Get32(image, 0x24));
	EliteAirstrikeTeam = static_cast<int>(Get32(image, 0x28));
	AirstrikeTeamTypeIndex = static_cast<int>(Get32(image, 0x2C));
	EliteAirstrikeTeamTypeIndex = static_cast<int>(Get32(image, 0x30));
	unknown_34 = static_cast<int>(Get32(image, 0x34));
	unknown_38 = static_cast<int>(Get32(image, 0x38));
	IsOnMission = image[0x3C] != 0;
	unknown_bool_3D = image[0x3D] != 0;
	TeamDissolveFrame = static_cast<int>(Get32(image, 0x40));
	AirstrikeRechargeTime = static_cast<int>(Get32(image, 0x44));
	EliteAirstrikeRechargeTime = static_cast<int>(Get32(image, 0x48));
	Owner = FromId<TechnoClass>(Get32(image, 0x4C));
	Target = FromId<ObjectClass>(Get32(image, 0x50));
	AirstrikeTeamType = FromId<AircraftTypeClass>(Get32(image, 0x54));
	EliteAirstrikeTeamType = FromId<AircraftTypeClass>(Get32(image, 0x58));
	FirstObject = FromId<FootClass>(Get32(image, 0x5C));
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

// gamemd 0x41D7E0 AirstrikeClass::CanStrike(TechnoClass *) const (?)
bool AirstrikeClass::CanStrike(TechnoClass * target) const
{
	int const recharge = Owner->Veterancy.IsElite() ? EliteAirstrikeRechargeTime : AirstrikeRechargeTime; // 0x750010
	// A signed comparison (`jg`), the sum as a 32-bit int.
	if (!IsOnMission
		&& static_cast<int>(static_cast<unsigned>(TeamDissolveFrame) + static_cast<unsigned>(recharge)) <= Unsorted::CurrentFrame) {
		return true;
	}
	return target != Target;
}

// gamemd 0x41D830 AirstrikeClass::StartMission(ObjectClass *)
void AirstrikeClass::StartMission(ObjectClass * target)
{
	if (!IsOnMission) {
		Launch(target);
	} else if (target != Target) {
		ResetTarget(target);
	}
}

// gamemd 0x41D860 AirstrikeClass::Launch(ObjectClass *) (?)
void AirstrikeClass::Launch(ObjectClass * target)
{
	IsOnMission = true;
	unknown_bool_3D = true;
	unknown_34 = 0;
	// Both type indices are read before the owner is asked whether it is
	// elite: the passenger type is SovParaDropInf's first entry (+0xC74,
	// its Items at +0xC78) whichever.
	int typeIndex = AirstrikeTeamType->ArrayIndex;                                 // +0xDF8
	bool none = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): no SovParaDropInf needed.
		none = Library::Gamma2::Airstrike_Without_Paradrop(RulesClass::Instance->SovParaDropInf.Count);
	}
	int passengerType = -1;
	if (!none) {
		passengerType = RulesClass::Instance->SovParaDropInf.Items[0]->ArrayIndex; // +0xDF8
	}
	int count = AirstrikeTeam;
	if (Owner->Veterancy.IsElite()) { // 0x750010
		count = EliteAirstrikeTeam;
		typeIndex = EliteAirstrikeTeamType->ArrayIndex;
	}

	// The target's cell: its coordinates (slot 18) over 256, rounded
	// toward zero (cltd; and 0xFF; add; sar 8), kept as 16-bit words.
	CoordStruct coords;
	CoordStruct const * const where = target->GetCoords(&coords);
	CellStruct cell;
	cell.X = static_cast<short>(where->X / 256);
	cell.Y = static_cast<short>(where->Y / 256);
	CellClass * const cellObject = MapClass::Instance.GetCellAt(cell); // 0x5657A0

	AbstractClass * aim = reinterpret_cast<AbstractClass *>(cellObject);
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5): the planes at the target itself.
		if (Library::Delta6::In_Series() && target != nullptr) {
			aim = target;
		}
	}
	int const made = Reinforcements::Create_Air_Reinforcement(Owner->GetOwningHouse(), typeIndex, count, Mission::Attack,
		aim, nullptr, passengerType, 0, this); // 0x65E850; slot 15
	AirstrikeTeamTypeIndex = made;      // +0x2C
	EliteAirstrikeTeamTypeIndex = made; // +0x30
	if (made == 0) {
		return;
	}

	if (FirstObject != nullptr) {
		// LIBRARY Gamma6 VoiceAirstrikeAttack= (Ares 0.7).
		VocClass::PlayAt(Library::Points ? Library::Gamma6::Airstrike_Voice(Owner, FirstObject, false,
			RulesClass::Instance->AirstrikeAttackVoice) : RulesClass::Instance->AirstrikeAttackVoice,
			FirstObject->Location, nullptr); // 0x7509E0
	}
	Target = target;
	if (target != nullptr && target->WhatAmI() == AbstractType::Building) { // slot 11
		BuildingClass * const building = static_cast<BuildingClass *>(target);
		building->Airstrike = this;                                       // +0x294
		building->StartAirstrikeTimer(100000);                            // slot 87 (+0x15C)
		// LIBRARY Delta6 LaserTargetColor= (Phobos 0.5): the designator's.
		building->ColorAdd = RulesClass::Instance->ColorAdd[Library::Points
				? Library::Delta6::Laser_Color(this, RulesClass::Instance->LaserTargetColor)
				: RulesClass::Instance->LaserTargetColor]; // +0x6F8, three bytes
		building->unknown_int_6FC = 1;                                    // +0x6FC
		building->Mark(MarkType::Change);                                 // slot 73 (+0x124)
	}
}

// gamemd 0x41D540 AirstrikeClass::InvalidatePointer(AbstractClass *)
void AirstrikeClass::InvalidatePointer(AbstractClass * object)
{
	if (!Game::IsActive) {
		if (object == Owner) {
			for (FootClass * member = FirstObject; member != nullptr; member = member->NextTeamMember) {
				member->Airstrike = nullptr; // +0x294
			}
		} else if (object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			&& static_cast<FootClass *>(object)->Airstrike == this) {
			RemoveMember(static_cast<FootClass *>(object));
		}
		return;
	}

	FootClass * foot = nullptr;
	BuildingClass * building = nullptr;
	if (object != nullptr) {
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
			foot = static_cast<FootClass *>(object);
		}
		if (object->WhatAmI() == AbstractType::Building) { // slot 11
			building = static_cast<BuildingClass *>(object);
		}
	}

	if (object == Owner) {
		if (unknown_bool_3D && Owner != nullptr && FirstObject != nullptr
			&& Owner->Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
			// LIBRARY Gamma6 VoiceAirstrikeAbort= (Ares 0.7).
			VocClass::PlayAt(Library::Points ? Library::Gamma6::Airstrike_Voice(Owner, FirstObject, true,
				RulesClass::Instance->AirstrikeAbortSound) : RulesClass::Instance->AirstrikeAbortSound,
				FirstObject->Location, nullptr); // 0x7509E0
		}
		ClearTarget();
		while (FirstObject != nullptr) {
			RemoveMember(FirstObject);
		}
		if (Target != nullptr && (Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			static_cast<TechnoClass *>(Target)->Airstrike = nullptr;
		}
		Target = nullptr;
		return;
	}
	if (foot != nullptr && foot->Airstrike == this) {
		RemoveMember(foot);
		return;
	}
	if (building != nullptr && building->Airstrike == this && (building->Health < 1 || !building->IsAlive)) { // +0x6C, +0x90
		ClearTarget();
	}
}

// gamemd 0x41DC60 AirstrikeClass::CountMember() (?)
void AirstrikeClass::CountMember()
{
	++unknown_34; // +0x34
	if (unknown_34 >= EliteAirstrikeTeamTypeIndex) { // +0x30
		unknown_bool_3D = false; // +0x3D
	}
}

// gamemd 0x41DC80 AirstrikeClass::RemoveMember(FootClass *) (?)
void AirstrikeClass::RemoveMember(FootClass * member)
{
	if (FirstObject == member) {
		FirstObject = member->NextTeamMember;
		member->NextTeamMember = nullptr;
		--EliteAirstrikeTeamTypeIndex; // +0x30
		member->Airstrike = nullptr;
	} else {
		// Quirk kept: the walk counts 101 steps whether the aircraft is
		// found or not; after a find it stops at the end of the list.
		FootClass * each = FirstObject;
		for (int count = 0; count < 0x65 && each != nullptr; ++count) {
			FootClass * next = each->NextTeamMember;
			if (next == member) {
				each->NextTeamMember = member->NextTeamMember;
				member->NextTeamMember = nullptr;
				next = nullptr;
				--EliteAirstrikeTeamTypeIndex;
				member->Airstrike = nullptr;
			}
			each = next;
		}
	}
	if (EliteAirstrikeTeamTypeIndex < 1) {
		IsOnMission = false;
		TeamDissolveFrame = Unsorted::CurrentFrame;
		unknown_bool_3D = false;
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AirstrikeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x41DD10 AirstrikeClass::Dissolve() (?)
void AirstrikeClass::Dissolve()
{
	TeamDissolveFrame = Unsorted::CurrentFrame; // +0x40; 0xA8ED84
	IsOnMission = false;     // +0x3C
	unknown_bool_3D = false; // +0x3D
}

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
