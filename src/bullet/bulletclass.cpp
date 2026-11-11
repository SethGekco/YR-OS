#include "bullet/bulletclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x468430 BulletClass::LoseTarget()
void BulletClass::LoseTarget()
{
	// GetCoords (slot 18) and IsInAir (slot 21) through the target's vtable.
	CoordStruct coords;
	Target->GetCoords(&coords);
	if (Unsorted::ScenarioInit == 0 && !Target->IsInAir()) {
		// Leptons to cells: a signed division by 256 (the shift with the
		// sign fix-up), kept as 16-bit cell coordinates. The zero cell is
		// the CellStruct at 0x89DDF0, storage nothing initializes.
		CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
		if (cell.X != 0 || cell.Y != 0) {
			Target = MapClass::Instance.GetCellAt(cell);
			return;
		}
	}
	Target = nullptr;
}

DynamicVectorClass<BulletClass *> BulletClass::ScalableBullets;

// gamemd 0x468B90 BulletClass::InWhichLayer() const
Layer BulletClass::InWhichLayer() const
{
	return Type->Flat ? Layer::Surface : Layer::Air;
}

// gamemd 0x466660 BulletClass::GetFoundationData(bool) const
CellStruct * BulletClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	// A function-local static of the executable at 0x89DDF4, set to the
	// terminator on the first call.
	static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
	return terminator;
}

// gamemd 0x46B280 BulletClass::InitScalable()
void BulletClass::InitScalable()
{
	ScalableBullets.AddItem(this); // inlined in the original
	int extra = ScalableBullets.Count - 5;
	if (extra < 0) {
		extra = 0;
	}
	Type->SetScaledSpawnDelay(Type->SpawnDelay + extra / 3);
}

// gamemd 0x4666C0 BulletClass::Mark(MarkType)
bool BulletClass::Mark(MarkType mark)
{
	return ObjectClass::Mark(mark);
}

// gamemd 0x46B560 BulletClass::GetClassID(ClassID *) const
long BulletClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DC9, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassID{0x0E272DC9, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x46AFD0 BulletClass::AddRef()
unsigned long BulletClass::AddRef()
{
	// InterlockedIncrement in the executable; the game calls it from one
	// thread.
	++LocomotionClass::LocomotorCount;
	return static_cast<unsigned long>(++RefCount);
}

// gamemd 0x46AFF0 BulletClass::Release()
unsigned long BulletClass::Release()
{
	--LocomotionClass::LocomotorCount;
	int const count = --RefCount;
	if (count == 0) {
		delete this; // slot 8 with 1: the deleting destructor
	}
	return static_cast<unsigned long>(count);
}

// gamemd 0x4664C0 BulletClass::Construct(BulletTypeClass*, AbstractClass*, TechnoClass*, int, WarheadTypeClass*, int, bool)
void BulletClass::Construct(BulletTypeClass * type, AbstractClass * target, TechnoClass * owner, int damage,
	WarheadTypeClass * warhead, int speed, bool bright)
{
	Target = target;
	Speed = speed;
	WH = warhead;
	Bright = bright;
	Health = damage;
	Type = type;
	Owner = owner;
	AnimFrame = 0;
	AnimRateCounter = type->AnimRate;
	if (type->FirersPalette && owner != nullptr) {
		InheritedColor = owner->Owner->ColorSchemeIndex;
	} else {
		InheritedColor = -1;
	}
	DamageMultiplier = 0x100;
	NextAnim = nullptr;
	SpawnNextAnim = false;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BulletClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x46B8C0 VectorClass<BulletClass *>::~VectorClass() (deleting)
// gamemd 0x46B910 DynamicVectorClass<BulletClass *>::~DynamicVectorClass() (deleting)
template VectorClass<BulletClass *>::~VectorClass();
// gamemd 0x46B660 VectorClass<BulletClass *>::operator==(VectorClass<BulletClass *> const &) const
template bool VectorClass<BulletClass *>::operator==(VectorClass<BulletClass *> const &) const;
// gamemd 0x46B6A0 VectorClass<BulletClass *>::SetCapacity(int, BulletClass * *)
template bool VectorClass<BulletClass *>::SetCapacity(int, BulletClass * *);
// gamemd 0x46B7E0 DynamicVectorClass<BulletClass *>::SetCapacity(int, BulletClass * *)
template bool DynamicVectorClass<BulletClass *>::SetCapacity(int, BulletClass * *);
// gamemd 0x46B750 VectorClass<BulletClass *>::Clear()
template void VectorClass<BulletClass *>::Clear();
// gamemd 0x46B5E0 DynamicVectorClass<BulletClass *>::Clear()
template void DynamicVectorClass<BulletClass *>::Clear();
// gamemd 0x46B780 VectorClass<BulletClass *>::FindItemIndex(BulletClass * const &) const
template int VectorClass<BulletClass *>::FindItemIndex(BulletClass * const &) const;
// gamemd 0x46B890 DynamicVectorClass<BulletClass *>::FindItemIndex(BulletClass * const &) const
template int DynamicVectorClass<BulletClass *>::FindItemIndex(BulletClass * const &) const;
// gamemd 0x46B7C0 VectorClass<BulletClass *>::GetItemIndex(BulletClass * const *) const
// gamemd 0x46B610 VectorClass<BulletClass *>::GetItemIndex(BulletClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BulletClass *>::GetItemIndex(BulletClass * const *) const;
// gamemd 0x46B630 VectorClass<BulletClass *>::GetItem(int) const
template BulletClass * VectorClass<BulletClass *>::GetItem(int) const;

// gamemd 0x46AFB0 BulletClass::Save(IStream *, int)
// (Ghidra's FUN_0046AFB0; slot 6 of BulletClass's vtable.)
long BulletClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty);
}

// gamemd 0x46B260 BulletClass::SetWeaponType(WeaponTypeClass *)
void BulletClass::SetWeaponType(WeaponTypeClass * weapon)
{
	WeaponType = weapon;
}

// gamemd 0x46B270 BulletClass::GetWeaponType() const
WeaponTypeClass * BulletClass::GetWeaponType() const
{
	return WeaponType;
}
