#include "parasite/parasiteclass.h"

#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "runtime/crc.h"
#include "types/technotypeclass.h"

DynamicVectorClass<ParasiteClass *> ParasiteClass::Array;

// gamemd 0x6292B0 ParasiteClass::ParasiteClass(FootClass*)
// The original stores the four vtable pointers and an uninitialized stack
// word in each timer's clock slot (+0x04), which carries no data. A full
// array that cannot grow leaves the parasite out of it.
ParasiteClass::ParasiteClass(FootClass * owner)
{
	Owner = owner;
	Victim = nullptr;
	SuppressionTimer.StartTime = Unsorted::CurrentFrame;
	SuppressionTimer.TimeLeft = 0;
	DamageDeliveryTimer.StartTime = Unsorted::CurrentFrame;
	DamageDeliveryTimer.TimeLeft = 0;
	GrappleAnimGotInvalid = false;
	GrappleAnimFrame = 0;
	GrappleAnimDelay = 0;
	GrappleAnim = nullptr;
	GrappleState = 0;
	// The inlined DynamicVectorClass::AddItem.
	Array.AddItem(this);
}

// gamemd 0x6296D0 ParasiteClass::GetClassID(ClassID *) const
long ParasiteClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x1D016B81, 0x11D3B24B, 0x100016BE, 0x6CA1624B.
	*id = ClassID{0x1D016B81, 0xB24B, 0x11D3, {0xBE, 0x16, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}};
	return 0;
}

// gamemd 0x6294D0 ParasiteClass::ComputeCRC(CRCEngine &) const
void ParasiteClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	if (GrappleAnim != nullptr) {
		crc(GrappleAnim->Fetch_ID());
	}
	crc(GrappleState);
	crc(GrappleAnimFrame);
	crc(GrappleAnimDelay);
	crc(GrappleAnimGotInvalid);
}

// gamemd 0x629720 ParasiteClass::UpdateGrapple()
// The victim's facing is read first, whatever happens next. The animation
// is restarted on every picture: its timer from the current frame with 128
// frames on it and a rate of 128, so that it never steps by itself (the
// timer's clock slot gets an uninitialized stack word that carries no
// data).
bool ParasiteClass::UpdateGrapple()
{
	DirStruct const facing = Victim->PrimaryFacing.Current();
	int block;
	int delay;
	if (GrappleState >= 0 && GrappleState <= 1) {
		block = 0;
		delay = 3;
	} else if (GrappleState == 2) {
		block = 80;
		delay = 4;
	} else {
		block = 160;
		delay = 4;
	}
	++GrappleAnimDelay;
	if (GrappleAnimDelay >= delay) {
		GrappleAnimDelay = 0;
		++GrappleAnimFrame;
		if (GrappleAnimFrame >= 10) {
			return true;
		}
		if (GrappleAnim != nullptr) {
			GrappleAnim->Animation.Timer.StartTime = Unsorted::CurrentFrame;
			GrappleAnim->Animation.Rate = 128;
			GrappleAnim->Animation.Timer.TimeLeft = 128;
			// The facing's top four bits rounded to one of 8 directions.
			int const direction = static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 12) + 1) >> 1) & 7);
			GrappleAnim->Animation.Value = GrappleAnimFrame + direction * 10 + block;
		}
	}
	return false;
}

// gamemd 0x62A8E0 ParasiteClass::CanInfect(FootClass*)
bool ParasiteClass::CanInfect(FootClass * target) const
{
	if (target == nullptr || target->InLimbo || !target->IsAlive || target->Health == 0
		|| target->ParasiteEatingMe != nullptr) {
		return false;
	}
	if (!target->GetTechnoType()->Parasiteable || target->BunkerLinkedItem != nullptr) {
		return false;
	}
	if (Owner != nullptr && Owner->GetTechnoType()->Naval && target->GetCell() != nullptr) {
		if (!target->GetCell()->Tile_Is_Water()) {
			return false;
		}
	}
	return true;
}

// gamemd 0x62AB40 ParasiteClass::CanExistOnVictimCell()
// The owner's type is read before the owner is checked for null (the check
// only guards the UnitClass test): a parasite without an owner faults in
// the original; here it counts as not Naval and not a UnitClass. The cell
// is asked for anew at every step, as in the original.
bool ParasiteClass::CanExistOnVictimCell() const
{
	if (Victim == nullptr) {
		return false;
	}
	if (Victim->IsInAir()) {
		return false;
	}
	bool const naval = Owner != nullptr && Owner->GetTechnoType()->Naval;
	if (!naval) {
		if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Unit) {
			if (Victim->GetCell()->GetTerrain(false) != nullptr) {
				return false;
			}
		}
		LandType const land = Victim->GetCell()->Land;
		if (land == LandType::Water || land == LandType::Beach || land == LandType::Rock) {
			// Off a bridge unless the cell has the bridge flag (0x100) or
			// one of the overlays 74..99; the overlays 205..230 pass
			// either way.
			bool offBridge = (Victim->GetCell()->Flags & 0x100) == 0;
			int const overlay = Victim->GetCell()->OverlayTypeIndex;
			if (overlay > 0x49 && overlay < 100) {
				offBridge = false;
			}
			if ((overlay < 0xCD || overlay > 0xE6) && offBridge) {
				return false;
			}
		}
	}
	return Victim->GetCell()->GetBuilding() == nullptr;
}

#include "object/pointerexpirednotification.h"

// gamemd 0x62AF70 ParasiteClass::~ParasiteClass() (deleting)
ParasiteClass::~ParasiteClass()
{
	GrappleAnimFrame = 0;
	GrappleAnimDelay = 0;
	GrappleState = 0;
	if (GrappleAnim != nullptr) {
		GrappleAnim->UnInit(); // slot 62
		GrappleAnim = nullptr;
	}
	if (GrappleAnimGotInvalid) {
		// DynamicVectorClass::RemoveItem by value, inlined.
		DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
		int const index = watchers.FindItemIndex(this); // slot 4
		if (index != -1 && index < watchers.Count) {
			watchers.RemoveItem(index);
		}
		GrappleAnimGotInvalid = false;
	}
	int const index = Array.FindItemIndex(this);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// The AbstractClass destructor (0x4101F0) follows.
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ParasiteClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x62B330 VectorClass<ParasiteClass *>::~VectorClass() (deleting)
// gamemd 0x62B380 DynamicVectorClass<ParasiteClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ParasiteClass *>::~VectorClass();
// gamemd 0x62B0D0 VectorClass<ParasiteClass *>::operator==(VectorClass<ParasiteClass *> const &) const
template bool VectorClass<ParasiteClass *>::operator==(VectorClass<ParasiteClass *> const &) const;
// gamemd 0x62B110 VectorClass<ParasiteClass *>::SetCapacity(int, ParasiteClass * *)
template bool VectorClass<ParasiteClass *>::SetCapacity(int, ParasiteClass * *);
// gamemd 0x62B250 DynamicVectorClass<ParasiteClass *>::SetCapacity(int, ParasiteClass * *)
template bool DynamicVectorClass<ParasiteClass *>::SetCapacity(int, ParasiteClass * *);
// gamemd 0x62B1C0 VectorClass<ParasiteClass *>::Clear()
template void VectorClass<ParasiteClass *>::Clear();
// gamemd 0x62B070 DynamicVectorClass<ParasiteClass *>::Clear()
template void DynamicVectorClass<ParasiteClass *>::Clear();
// gamemd 0x62B1F0 VectorClass<ParasiteClass *>::FindItemIndex(ParasiteClass * const &) const
template int VectorClass<ParasiteClass *>::FindItemIndex(ParasiteClass * const &) const;
// gamemd 0x62B300 DynamicVectorClass<ParasiteClass *>::FindItemIndex(ParasiteClass * const &) const
template int DynamicVectorClass<ParasiteClass *>::FindItemIndex(ParasiteClass * const &) const;
// gamemd 0x62B230 VectorClass<ParasiteClass *>::GetItemIndex(ParasiteClass * const *) const
// gamemd 0x62B0A0 VectorClass<ParasiteClass *>::GetItemIndex(ParasiteClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParasiteClass *>::GetItemIndex(ParasiteClass * const *) const;
// gamemd 0x62B0C0 VectorClass<ParasiteClass *>::GetItem(int) const
template ParasiteClass * VectorClass<ParasiteClass *>::GetItem(int) const;

// gamemd 0x6296B0 ParasiteClass::Save(IStream *, BOOL)
long ParasiteClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}
