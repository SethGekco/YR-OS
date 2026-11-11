#include "temporal/temporalclass.h"

#include "game/globals.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

DynamicVectorClass<TemporalClass *> TemporalClass::Array;

// gamemd 0x71A4E0 TemporalClass::TemporalClass(TechnoClass*)
TemporalClass::TemporalClass(TechnoClass * owner)
	: AbstractClass()
	, Owner(owner)
{
	// The original stores the four vtable pointers, starts the life timer
	// twice (StartTime = the current frame, TimeLeft = 0; its clock word
	// receives an uninitialized stack word, left alone here) and appends
	// the object to Array with DynamicVectorClass::AddItem inlined; the
	// other fields are zeroed, which the member initializers do.
	LifeTimer.StartTime = Unsorted::CurrentFrame;
	LifeTimer.TimeLeft = 0;
	Array.AddItem(this);
}

// gamemd 0x71ADE0 TemporalClass::Detach()
void TemporalClass::Detach()
{
	// The target is written through without a check in the original; a
	// weapon that has none skips the two stores here.
	if (Target != nullptr) {
		Target->BeingWarpedOut = false;
		Target->TemporalTargetingMe = nullptr;
	}
	TemporalClass * const previous = PrevTemporal;
	Target = nullptr;
	if (previous != nullptr) {
		if (previous->NextTemporal == this) {
			previous->NextTemporal = nullptr;
		}
		previous->Detach();
	}
	TemporalClass * const next = NextTemporal;
	if (next != nullptr) {
		if (next->PrevTemporal == this) {
			next->PrevTemporal = nullptr;
		}
		next->Detach();
	}
	PrevTemporal = nullptr;
	NextTemporal = nullptr;
	SourceSW = nullptr;
	unknown_pointer_38 = nullptr;
	if (Owner != nullptr) {
		Owner->EnterIdleMode(false, true); // slot 289
	}
}

// gamemd 0x71AB10 TemporalClass::GetWarpPerStep(int)
int TemporalClass::GetWarpPerStep(int helperCount)
{
	int helpers = 0;
	if (PrevTemporal != nullptr && helperCount < 0x33) {
		helpers = PrevTemporal->GetWarpPerStep(helperCount + 1);
	}
	// The owner's weapon against no target (slot 185), then that slot's
	// WeaponStruct (slot 254) and its type's Damage, all unchecked.
	WeaponStruct const * weapon = Owner->GetWeapon(Owner->SelectWeapon(nullptr));
	WarpPerStep = weapon->WeaponType->Damage;
	return WarpPerStep + helpers;
}

#include "building/buildingclass.h"
#include "house/houseclass.h"

// gamemd 0x71ABC0 TemporalClass::LetGo()
void TemporalClass::LetGo()
{
	TemporalClass * const next = NextTemporal;
	TemporalClass * const previous = PrevTemporal;
	if (next == nullptr) {
		TechnoClass * const target = Target;
		if (previous != nullptr) {
			if (target != nullptr) {
				target->TemporalTargetingMe = previous;
			}
			previous->NextTemporal = nullptr;
			previous->WarpRemaining = WarpRemaining;
		} else if (target != nullptr) {
			target->TemporalTargetingMe = nullptr;
			target->BeingWarpedOut = false;
			if (target->WhatAmI() == AbstractType::Building) {
				BuildingClass * const building = static_cast<BuildingClass *>(target);
				building->Owner->RecheckPower = true;
				building->EnableTemporal();
				building->Owner->RecheckTechTree = true;
			}
			target->Mark(MarkType::Change); // slot 73
		}
	} else if (previous == nullptr) {
		next->PrevTemporal = nullptr;
	} else {
		previous->NextTemporal = next;
		next->PrevTemporal = previous;
	}
	Target = nullptr;
	PrevTemporal = nullptr;
	NextTemporal = nullptr;
	SourceSW = nullptr;
	unknown_pointer_38 = nullptr;
}

// gamemd 0x71A720 TemporalClass::GetClassID(ClassID *) const
long TemporalClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x94112424, 0x11D3E403, 0x50006E8E, 0xFBB2AA04.
	*id = ClassID{0x94112424, 0xE403, 0x11D3, {0x8E, 0x6E, 0x00, 0x50, 0x04, 0xAA, 0xB2, 0xFB}};
	return 0;
}

// gamemd 0x71A650 TemporalClass::ComputeCRC(CRCEngine &) const
void TemporalClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}

// gamemd 0x71AD40 TemporalClass::JustLetGo()
void TemporalClass::JustLetGo()
{
	if (Target != nullptr) {
		Target->BeingWarpedOut = false;
		Target->TemporalTargetingMe = nullptr;
		Target = nullptr;
	}
	if (PrevTemporal != nullptr) {
		if (PrevTemporal->NextTemporal == this) {
			PrevTemporal->NextTemporal = nullptr;
		}
		PrevTemporal->Detach();
		PrevTemporal = nullptr;
	}
	if (NextTemporal != nullptr) {
		if (NextTemporal->PrevTemporal == this) {
			NextTemporal->PrevTemporal = nullptr;
		}
		NextTemporal->Detach();
		NextTemporal = nullptr;
	}
	PrevTemporal = nullptr;
	NextTemporal = nullptr;
	SourceSW = nullptr;
	unknown_pointer_38 = nullptr;
}

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"

// gamemd 0x71AE50 TemporalClass::CanWarpTarget(TechnoClass*)
bool TemporalClass::CanWarpTarget(TechnoClass * target)
{
	if (target == nullptr) {
		return false;
	}
	if (!target->GetTechnoType()->Warpable) {
		return false;
	}
	if (target->IsIronCurtained()) {
		return false;
	}
	if (target->WhatAmI() == AbstractType::Unit) {
		TechnoClass * const contact = target->GetNthLink(0);
		if (contact != nullptr && contact->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass *>(contact)->Type->WeaponsFactory) {
			CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{target->Location.X, target->Location.Y});
			if (cell->GetBuilding() == contact) {
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x71B1B0 TemporalClass::~TemporalClass() (deleting)
TemporalClass::~TemporalClass()
{
	// DynamicVectorClass::Remove inlined: the first entry that is this
	// object goes, the later ones move down. AbstractClass's destructor
	// (0x4101F0) and the delete under the flag are the compiler's.
	int const index = Array.FindItemIndex(this);
	if (index != -1) {
		Array.RemoveItem(index);
	}
}

// The vector functions the executable holds for TemporalClass *: byte for byte the
// template bodies of runtime/vectorclass.h (each compared with the
// instantiation the template was converted from).
// gamemd 0x71B500 VectorClass<TemporalClass *>::~VectorClass() (deleting)
// gamemd 0x71B550 DynamicVectorClass<TemporalClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TemporalClass *>::~VectorClass();
// gamemd 0x71B2A0 VectorClass<TemporalClass *>::operator==(VectorClass<TemporalClass *> const &) const
template bool VectorClass<TemporalClass *>::operator==(VectorClass<TemporalClass *> const &) const;
// gamemd 0x71B2E0 VectorClass<TemporalClass *>::SetCapacity(int, TemporalClass * *)
template bool VectorClass<TemporalClass *>::SetCapacity(int, TemporalClass * *);
// gamemd 0x71B420 DynamicVectorClass<TemporalClass *>::SetCapacity(int, TemporalClass * *)
template bool DynamicVectorClass<TemporalClass *>::SetCapacity(int, TemporalClass * *);
// gamemd 0x71B390 VectorClass<TemporalClass *>::Clear()
template void VectorClass<TemporalClass *>::Clear();
// gamemd 0x71B240 DynamicVectorClass<TemporalClass *>::Clear()
template void DynamicVectorClass<TemporalClass *>::Clear();
// gamemd 0x71B3C0 VectorClass<TemporalClass *>::FindItemIndex(TemporalClass * const &) const
template int VectorClass<TemporalClass *>::FindItemIndex(TemporalClass * const &) const;
// gamemd 0x71B4D0 DynamicVectorClass<TemporalClass *>::FindItemIndex(TemporalClass * const &) const
template int DynamicVectorClass<TemporalClass *>::FindItemIndex(TemporalClass * const &) const;
// gamemd 0x71B400 VectorClass<TemporalClass *>::GetItemIndex(TemporalClass * const *) const
// gamemd 0x71B270 VectorClass<TemporalClass *>::GetItemIndex(TemporalClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TemporalClass *>::GetItemIndex(TemporalClass * const *) const;
// gamemd 0x71B290 VectorClass<TemporalClass *>::GetItem(int) const
template TemporalClass * VectorClass<TemporalClass *>::GetItem(int) const;

// gamemd 0x71A700 TemporalClass::Save(IStream *, BOOL)
long TemporalClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}
