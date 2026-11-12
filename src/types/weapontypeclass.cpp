#include "types/weapontypeclass.h"

#include "types/technotypeclass.h"

#include "bullettype/bullettypeclass.h"
#include "game/initialvalues.h"
#include "platform/stricmp.h"

DynamicVectorClass<WeaponTypeClass *> & WeaponTypeClass::Array = InitialValues::g_887568; // 0x887568

// gamemd 0x773030 WeaponTypeClass::FindIndex(char const *) (?)
int WeaponTypeClass::FindIndex(char const * name)
{
	for (int i = 0; i < Array.Count; ++i) { // 0x887578
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // 0x88756C; +0x24
			return i;
		}
	}
	return -1;
}

// gamemd 0x772A90 WeaponTypeClass::AllowedThreats()
unsigned WeaponTypeClass::AllowedThreats() const
{
	// The projectile is read without a null check, as in the original.
	unsigned threats = 0;
	if (Projectile->AA) {
		threats = 0x4;   // ThreatType::Air
	}
	if (Projectile->AG) {
		threats |= 0xB8; // Infantry | Vehicles | Buildings | Fakes
	}
	return threats;
}

// gamemd 0x772C90 WeaponTypeClass::GetClassID(ClassID *) const
long WeaponTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x9FD219CA, 0x11D20F7B, 0x60007281, 0xB55B0508.
	*id = ClassID{0x9FD219CA, 0x0F7B, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for WeaponTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40FE70 VectorClass<WeaponTypeClass *>::~VectorClass() (deleting)
// gamemd 0x40FEC0 DynamicVectorClass<WeaponTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<WeaponTypeClass *>::~VectorClass();
// gamemd 0x40FC10 VectorClass<WeaponTypeClass *>::operator==(VectorClass<WeaponTypeClass *> const &) const
template bool VectorClass<WeaponTypeClass *>::operator==(VectorClass<WeaponTypeClass *> const &) const;
// gamemd 0x40FC50 VectorClass<WeaponTypeClass *>::SetCapacity(int, WeaponTypeClass * *)
template bool VectorClass<WeaponTypeClass *>::SetCapacity(int, WeaponTypeClass * *);
// gamemd 0x40FD90 DynamicVectorClass<WeaponTypeClass *>::SetCapacity(int, WeaponTypeClass * *)
template bool DynamicVectorClass<WeaponTypeClass *>::SetCapacity(int, WeaponTypeClass * *);
// gamemd 0x40FD00 VectorClass<WeaponTypeClass *>::Clear()
template void VectorClass<WeaponTypeClass *>::Clear();
// gamemd 0x40FBB0 DynamicVectorClass<WeaponTypeClass *>::Clear()
template void DynamicVectorClass<WeaponTypeClass *>::Clear();
// gamemd 0x40FD30 VectorClass<WeaponTypeClass *>::FindItemIndex(WeaponTypeClass * const &) const
template int VectorClass<WeaponTypeClass *>::FindItemIndex(WeaponTypeClass * const &) const;
// gamemd 0x40FE40 DynamicVectorClass<WeaponTypeClass *>::FindItemIndex(WeaponTypeClass * const &) const
template int DynamicVectorClass<WeaponTypeClass *>::FindItemIndex(WeaponTypeClass * const &) const;
// gamemd 0x40FD70 VectorClass<WeaponTypeClass *>::GetItemIndex(WeaponTypeClass * const *) const
// gamemd 0x40FBE0 VectorClass<WeaponTypeClass *>::GetItemIndex(WeaponTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WeaponTypeClass *>::GetItemIndex(WeaponTypeClass * const *) const;
// gamemd 0x40FC00 VectorClass<WeaponTypeClass *>::GetItem(int) const
template WeaponTypeClass * VectorClass<WeaponTypeClass *>::GetItem(int) const;
