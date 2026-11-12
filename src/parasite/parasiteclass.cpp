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

#include "house/houseclass.h"
#include "map/mapclass.h"
#include "team/teamclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x62A4A0 ParasiteClass::ExitUnit()
// The victim's facing is read through FacingClass::Current (0x4C93D0) once
// more in each branch of the turn; it is read once here (nothing in
// between changes it). Neither Owner nor Victim is checked for null. The
// timers' clock slots (+0x04) get uninitialized stack words in the
// original, which carry no data; they are left alone here. The owner's
// UnInit (slot 62) only lists it for deletion, so the parasite and the
// victim are still there afterwards.
void ParasiteClass::ExitUnit()
{
	bool const naval = Owner->GetTechnoType()->Naval; // slot 33; +0xCCE
	// The facing rounded to one of 8 directions; directions 0..2 turn a
	// quarter forward, the others a quarter back (16 bits, wrapping).
	unsigned short const raw = Victim->PrimaryFacing.Current().Raw; // +0x388
	int const direction = static_cast<int>((((static_cast<unsigned>(raw) >> 12) + 1) >> 1) & 7);
	unsigned short const turned = direction <= 2
		? static_cast<unsigned short>(raw + 0x3FFF)
		: static_cast<unsigned short>(raw - 0x3FFF);

	CellStruct cell;
	if (naval) {
		// The cell beside the victim in the turned direction.
		CellStruct here;
		Victim->GetMapCoords(&here); // slot 110
		int const toward = static_cast<int>((((static_cast<unsigned>(turned) >> 12) + 1) >> 1) & 7);
		cell = here + Unsorted::AdjacentCell[toward]; // 0x89F688
	} else {
		// CDTimerClass::GetTimeLeft inlined: still suppressed, the owner
		// dies where it is.
		if (SuppressionTimer.GetTimeLeft() != 0) { // +0x2C
			Owner->Health = 0; // +0x6C
			Victim->ParalysisTimer.StartTime = Unsorted::CurrentFrame; // +0x6A0
			Victim->ParalysisTimer.TimeLeft = 0;
			Victim->ParasiteEatingMe = nullptr; // +0x694
			Owner->UnInit(); // slot 62
			Victim = nullptr;
			return;
		}
		Victim->GetMapCoords(&cell); // slot 110
	}

	// A cell where the owner cannot stand (as on a bridge at any level,
	// minding infantry and vehicles) is swapped for one nearby.
	CellClass * const place = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	MovementZone const movementZone = static_cast<MovementZone>(Owner->GetTechnoType()->MovementZone); // slot 33; +0x5B4
	int const zone = MapClass::Instance.GetMovementZoneType(cell, movementZone, false); // 0x56D230
	if (!place->IsClearToMove(Owner->GetTechnoType()->SpeedType, false, false, zone, movementZone, -1, true)) { // +0x67C; 0x4834A0
		CellStruct nearby;
		cell = *Victim->NearbyLocation(&nearby, nullptr); // 0x703590
	}

	// The zero cell (the static at 0xAC4928) has the zero coordinates (the
	// static at 0xAC4948); another cell, its own (slot 18).
	bool const zeroCell = cell.X == 0 && cell.Y == 0;
	CoordStruct coords{0, 0, 0};
	if (!zeroCell) {
		CoordStruct at;
		coords = *MapClass::Instance.GetCellAt(cell)->GetCoords(&at);
	}
	bool placed = false;
	if (!zeroCell && !(coords.X == 0 && coords.Y == 0 && coords.Z == 0) && CanExistOnVictimCell()) { // 0x62AB40
		DirType const facing = static_cast<DirType>((((static_cast<unsigned>(turned) >> 7) + 1) >> 1) & 0xFF);
		placed = Owner->Unlimbo(coords, facing); // slot 54
	}

	if (placed) {
		if (Owner->ShouldBeReselectOnUnlimbo && Owner->Owner->IsControlledByCurrentPlayer()) { // +0x432; +0x21C; 0x50B6F0
			Owner->ShouldBeReselectOnUnlimbo = false;
			Owner->Select(); // slot 83
		}
		if (Owner->OldTeam != nullptr) { // +0x434
			Owner->OldTeam->AddMember(Owner, false); // 0x6EA500
		}
		if (!Owner->HaveMegaMission()) { // slot 299
			Owner->SetArchiveTarget(nullptr); // 0x70C610
			Owner->SetTarget(nullptr); // slot 242
			Owner->SetDestination(nullptr, true); // slot 288
		}
		Owner->EnterIdleMode(false, true); // slot 289
		Owner->UpdateSight(false, false, false, nullptr, 0); // slot 290
		int const rof = Owner->GetWeapon(0)->WeaponType->ROF; // slot 254; +0xB0
		Owner->ParalysisTimer.StartTime = Unsorted::CurrentFrame; // +0x6A0
		Owner->ParalysisTimer.TimeLeft = rof * 3;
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
	} else {
		Owner->Health = 0; // +0x6C
		Owner->UnInit(); // slot 62
	}
	Victim->AngleRotatedSideways = 0.0f; // +0x328
	Victim->ParalysisTimer.StartTime = Unsorted::CurrentFrame; // +0x6A0
	Victim->ParalysisTimer.TimeLeft = 0;
	Victim->ParasiteEatingMe = nullptr; // +0x694
	Victim = nullptr;
}

#include "locomotion/locomotionclass.h"

// gamemd 0x62A980 ParasiteClass::TryInfect(FootClass*)
// DamageDeliveryTimer's clock word (+0x3C) gets an uninitialized stack word
// in the original, which carries no data; it is left alone here. The owner
// is not checked for null.
void ParasiteClass::TryInfect(FootClass * target)
{
	GrappleAnimFrame = 0; // +0x4C
	GrappleAnimDelay = 0; // +0x50
	GrappleState = 0;     // +0x48
	if (GrappleAnim != nullptr) { // +0x44
		GrappleAnim->UnInit(); // slot 62
		GrappleAnim = nullptr;
	}
	if (GrappleAnimGotInvalid) { // +0x54
		DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array; // 0xB0F5B8
		int const index = watchers.FindItemIndex(this); // slot 4
		if (index != -1) {
			watchers.RemoveItem(index); // 0x45ADD0
		}
		GrappleAnimGotInvalid = false;
	}
	DamageDeliveryTimer.StartTime = Unsorted::CurrentFrame; // +0x38; 0xA8ED84
	DamageDeliveryTimer.TimeLeft = 0;

	if (CanInfect(target)) { // 0x62A8E0
		CoordStruct const where = target->Location; // +0x9C
		// The original raises a COM error (0x7DC720 with E_POINTER) for an
		// owner without a locomotor; here such an owner is not moved.
		if (Owner->Locomotor != nullptr) { // +0x674
			Owner->Locomotor->Force_Track(-1, where); // ILocomotion slot 28
		}
		target->ParasiteEatingMe = Owner; // +0x694
		Victim = target; // +0x28
		return;
	}

	CoordStruct center;
	CellClass * const cell = MapClass::Instance.GetCellAt(Owner->LastMapCoords); // 0x87F7E8; 0x5657A0; +0x55C
	if (!Owner->Unlimbo(*cell->GetCoords(&center), static_cast<DirType>(0))) { // slot 54; cell slot 18
		Owner->UnInit(); // slot 62
		return;
	}
	Owner->vt_entry_48C(false, false, false, nullptr); // slot 291
	CoordStruct location = Owner->Location;
	int const range = Owner->LastSightRange; // +0x260
	MapClass::Instance.RevealArea3(&location, range - 3, range + 2, false); // 0x567DA0
	if (!Owner->HaveMegaMission()) { // slot 299
		Owner->SetTarget(nullptr);              // slot 242
		Owner->SetDestination(nullptr, true);   // slot 288
	}
	Owner->EnterIdleMode(false, true); // slot 289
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
