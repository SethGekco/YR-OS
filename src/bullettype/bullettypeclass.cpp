#include "bullettype/bullettypeclass.h"

#include "animtype/animtypeclass.h"
#include "map/mapclass.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x46C820 BulletTypeClass::PointerExpired(AbstractClass *, bool)
void BulletTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (object == Trailer) {
		Trailer = nullptr;
	}
}

// gamemd 0x46C4F0 BulletTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
CoordStruct * BulletTypeClass::vt_entry_6C(CoordStruct * dest, CoordStruct * source) const
{
	// On the global map (0x87F7E8). The floor is asked a second time when
	// the height is not above it.
	CoordStruct coord = *source;
	if (coord.Z <= MapClass::Instance.GetZPos(coord)) {
		coord.Z = MapClass::Instance.GetZPos(coord) + 1;
	}
	*dest = coord;
	return dest;
}

// gamemd 0x46C840 BulletTypeClass::SetScaledSpawnDelay(int)
void BulletTypeClass::SetScaledSpawnDelay(int delay)
{
	ScaledSpawnDelay = delay;
}

// gamemd 0x46C750 BulletTypeClass::GetClassID(ClassID *) const
long BulletTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x5AF2CE77, 0x11D20634, 0x6000A4AC, 0xB55B0508.
	*id = ClassID{0x5AF2CE77, 0x0634, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BulletTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0A70 VectorClass<BulletTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0AC0 DynamicVectorClass<BulletTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<BulletTypeClass *>::~VectorClass();
// gamemd 0x4EE440 VectorClass<BulletTypeClass *>::operator==(VectorClass<BulletTypeClass *> const &) const
template bool VectorClass<BulletTypeClass *>::operator==(VectorClass<BulletTypeClass *> const &) const;
// gamemd 0x4EE480 VectorClass<BulletTypeClass *>::SetCapacity(int, BulletTypeClass * *)
template bool VectorClass<BulletTypeClass *>::SetCapacity(int, BulletTypeClass * *);
// gamemd 0x4EE5C0 DynamicVectorClass<BulletTypeClass *>::SetCapacity(int, BulletTypeClass * *)
template bool DynamicVectorClass<BulletTypeClass *>::SetCapacity(int, BulletTypeClass * *);
// gamemd 0x4EE530 VectorClass<BulletTypeClass *>::Clear()
template void VectorClass<BulletTypeClass *>::Clear();
// gamemd 0x4E8F60 DynamicVectorClass<BulletTypeClass *>::Clear()
template void DynamicVectorClass<BulletTypeClass *>::Clear();
// gamemd 0x4EE560 VectorClass<BulletTypeClass *>::FindItemIndex(BulletTypeClass * const &) const
template int VectorClass<BulletTypeClass *>::FindItemIndex(BulletTypeClass * const &) const;
// gamemd 0x4EE670 DynamicVectorClass<BulletTypeClass *>::FindItemIndex(BulletTypeClass * const &) const
template int DynamicVectorClass<BulletTypeClass *>::FindItemIndex(BulletTypeClass * const &) const;
// gamemd 0x4EE5A0 VectorClass<BulletTypeClass *>::GetItemIndex(BulletTypeClass * const *) const
// gamemd 0x4E8F90 VectorClass<BulletTypeClass *>::GetItemIndex(BulletTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BulletTypeClass *>::GetItemIndex(BulletTypeClass * const *) const;
// gamemd 0x4E8FB0 VectorClass<BulletTypeClass *>::GetItem(int) const
template BulletTypeClass * VectorClass<BulletTypeClass *>::GetItem(int) const;
