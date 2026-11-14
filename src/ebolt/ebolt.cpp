#include "ebolt/ebolt.h"

// gamemd 0x4C1E10 EBolt::EBolt()
EBolt::EBolt()
	: Point1(0, 0, 0)
	, Point2(0, 0, 0)
	, unknown_18(0)
	, Random(0)
	, Owner(nullptr)
	, WeaponSlot(0)
	, Lifetime(0x10000)
	, AlternateColor(false)
{
}

#include "game/initialvalues.h"
#include "particle/particlesystemclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "unit/unitclass.h"

// gamemd 0x4C2A60 EBolt::Fire(CoordStruct, CoordStruct, DWORD)
void EBolt::Fire(CoordStruct from, CoordStruct to, int zAdjust)
{
	Point1 = from;          // +0x00
	Point2 = to;            // +0x0C
	unknown_18 = zAdjust;   // +0x18
	Random = Randomizer::Global.RandomRanged(0, 0x100); // +0x1C; 0x65C7E0
	InitialValues::EBolt_Array.AddItem(this); // 0x8A0E88, inlined
	// The spark system at the far end; the system is not kept. The zero
	// target coordinates are the CoordStruct at 0x8A0E50.
	GameNew<ParticleSystemClass>(RulesClass::Instance->DefaultSparkSystem, to, nullptr, nullptr, // +0x1020; 0x62DC50
		CoordStruct{0, 0, 0}, nullptr);
}

// gamemd 0x4C2BD0 EBolt::SetOwner(UnitClass*, int)
void EBolt::SetOwner(UnitClass * unit, int weaponSlot)
{
	// Only a live vehicle on the map (kind Unit through the vtable, IsAlive
	// set, not InLimbo) is taken as the owner.
	if (unit != nullptr) {
		if (unit->WhatAmI() == AbstractType::Unit && unit->IsAlive && !unit->InLimbo) {
			Owner = unit;
			WeaponSlot = weaponSlot;
		}
	}
}

// gamemd 0x4C1E50 EBolt::ClearOwner()
void EBolt::ClearOwner()
{
	if (Owner != nullptr) {
		Owner->ElectricBolt = nullptr;
		Owner = nullptr;
	}
}

// gamemd 0x4C2C10 EBolt::~EBolt()
EBolt::~EBolt()
{
	if (Owner != nullptr) {
		Owner->ElectricBolt = nullptr;
		Owner = nullptr;
	}
}

// gamemd 0x4C2B40 EBolt::GetSourceCoords(CoordStruct*)
CoordStruct * EBolt::GetSourceCoords(CoordStruct * result) const
{
	if (Owner != nullptr) {
		// GetFLH through the vtable (slot 44), over a zero base.
		CoordStruct flh;
		Owner->GetFLH(&flh, WeaponSlot, CoordStruct{0, 0, 0});
		*result = flh;
		return result;
	}
	// The CoordStruct at 0x8A0E50, storage only compared against, so zero.
	*result = CoordStruct{0, 0, 0};
	return result;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for EBolt *: each is a template
// body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4C2F00 VectorClass<EBolt *>::~VectorClass() (deleting)
// gamemd 0x4C2F50 DynamicVectorClass<EBolt *>::~DynamicVectorClass() (deleting)
template VectorClass<EBolt *>::~VectorClass();
// gamemd 0x4C2CA0 VectorClass<EBolt *>::operator==(VectorClass<EBolt *> const &) const
template bool VectorClass<EBolt *>::operator==(VectorClass<EBolt *> const &) const;
// gamemd 0x4C2CE0 VectorClass<EBolt *>::SetCapacity(int, EBolt * *)
template bool VectorClass<EBolt *>::SetCapacity(int, EBolt * *);
// gamemd 0x4C2E20 DynamicVectorClass<EBolt *>::SetCapacity(int, EBolt * *)
template bool DynamicVectorClass<EBolt *>::SetCapacity(int, EBolt * *);
// gamemd 0x4C2D90 VectorClass<EBolt *>::Clear()
template void VectorClass<EBolt *>::Clear();
// gamemd 0x4C2C40 DynamicVectorClass<EBolt *>::Clear()
template void DynamicVectorClass<EBolt *>::Clear();
// gamemd 0x4C2DC0 VectorClass<EBolt *>::FindItemIndex(EBolt * const &) const
template int VectorClass<EBolt *>::FindItemIndex(EBolt * const &) const;
// gamemd 0x4C2ED0 DynamicVectorClass<EBolt *>::FindItemIndex(EBolt * const &) const
template int DynamicVectorClass<EBolt *>::FindItemIndex(EBolt * const &) const;
// gamemd 0x4C2E00 VectorClass<EBolt *>::GetItemIndex(EBolt * const *) const
// gamemd 0x4C2C70 VectorClass<EBolt *>::GetItemIndex(EBolt * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<EBolt *>::GetItemIndex(EBolt * const *) const;
// gamemd 0x4C2C90 VectorClass<EBolt *>::GetItem(int) const
template EBolt * VectorClass<EBolt *>::GetItem(int) const;

#include "drawing/clip.h"
#include "graphics/surface.h"
#include "runtime/pending.h"
#include "tactical/tacticalclass.h"

// pending 0x4C1F20 EBolt::Draw(CoordStruct, CoordStruct, int) (?)
void EBolt::Draw(CoordStruct from, CoordStruct to, int colorIndex)
{
	Pending::Call<void>(0x4C1F20, this, from, to, colorIndex);
}

// gamemd 0x4C2830 EBolt::DrawAll()
void EBolt::DrawAll()
{
	DynamicVectorClass<EBolt *> & bolts = InitialValues::EBolt_Array; // 0x8A0E88
	for (int i = bolts.Count - 1; i >= 0; --i) { // +0x10
		EBolt * bolt = bolts.Items[i];
		if (bolt->Owner != nullptr) { // +0x20
			CoordStruct flh;
			CoordStruct const & where = *bolt->Owner->GetFLH(&flh, bolt->WeaponSlot, CoordStruct{0, 0, 0}); // slot 44 (+0xB0); +0x24
			// Compared with the CoordStruct at 0x8A0E50 (zero).
			if (where.X != 0 || where.Y != 0 || where.Z != 0) {
				bolt->Point1 = where;
			}
		}
		if (bolt->Lifetime != 0) { // +0x28
			Point2D start{};
			Point2D end{};
			TacticalClass::Instance->CoordsToClient(&bolt->Point1, &start); // 0x887324; 0x6D2140
			TacticalClass::Instance->CoordsToClient(&bolt->Point2, &end);
			if (Line_In_Bounds(&start, &end, &DSurface::ViewBounds)) { // 0x7BC2B0; 0x886FA0
				bolt->Draw(bolt->Point1, bolt->Point2, bolt->AlternateColor ? 5 : 10); // 0x4C1F20; +0x2C
			}
			++bolt->Random; // +0x1C
		}
		bolt->Lifetime >>= 1;
		if (bolt->Lifetime == 0) {
			// RemoveItem in line after FindItemIndex (slot 4), then the
			// destructor in line (ClearOwner) and the free.
			int const index = bolts.FindItemIndex(bolt);
			if (index != -1 && index < bolts.Count) {
				bolts.RemoveItem(index);
			}
			delete bolt;
		}
	}
}

// gamemd 0x4C29E0 EBolt::DeleteAll()
void EBolt::DeleteAll()
{
	DynamicVectorClass<EBolt *> & bolts = InitialValues::EBolt_Array; // 0x8A0E88
	for (int i = 0; i < bolts.Count; ++i) {
		delete bolts.Items[i]; // the destructor (ClearOwner) in line; a null entry is passed over
	}
	bolts.DynamicVectorClass<EBolt *>::Clear(); // in line: Count 0, the storage freed when owned
}
