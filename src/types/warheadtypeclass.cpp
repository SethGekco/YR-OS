#include "types/warheadtypeclass.h"

#include "types/technotypeclass.h"

#include "runtime/crc.h"

WarheadTypeClass ** WarheadTypeClass::ArrayItems = nullptr;
int WarheadTypeClass::ArrayCount = 0;

// gamemd 0x75DEC0 WarheadTypeClass::ComputeCRC(CRCEngine &) const
void WarheadTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(Wall);             // +0x144
	crc(Wood);             // +0x147
	crc(Tiberium);         // +0x148
	crc(unknown_bool_149); // +0x149
	crc(Sparky);           // +0x14A
	crc(Sonic);            // +0x14B
	crc(Fire);             // +0x14C
	crc(Conventional);     // +0x14D
	crc(Rocker);           // +0x14E
	crc(DirectRocker);     // +0x14F
	crc(Bright);           // +0x150
	crc(CLDisableRed);     // +0x151
	crc(CLDisableGreen);   // +0x152
	crc(CLDisableBlue);    // +0x153
	crc(Deform);           // +0x98  the double overload
	crc(DeformTreshold);   // +0x100
	crc(ProneDamage);      // +0xF8
	crc(Veinhole);         // +0x17B
	crc(ShakeXlo);         // +0x17C
	crc(ShakeXhi);         // +0x180
	crc(ShakeYlo);         // +0x184
	crc(ShakeYhi);         // +0x188
	crc(&Locomotor, 0x10); // +0x15C  the bytes (0x4A1DE0)
	for (double const verses : Verses) { // +0xA0, 11
		crc(verses);
	}
	crc(AnimList.Count);   // +0x114
	crc(InfDeath);         // +0x120
}

// gamemd 0x75E080 WarheadTypeClass::GetClassID(ClassID *) const
long WarheadTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xA8C54DA4, 0x11D20F7B, 0x60007281, 0xB55B0508.
	*id = ClassID{0xA8C54DA4, 0x0F7B, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "object/pointerexpirednotification.h"

// gamemd 0x75E510 WarheadTypeClass::~WarheadTypeClass() (deleting)
WarheadTypeClass::~WarheadTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// Array's search (its slot 4, an equality scan from the first) and
	// DynamicVectorClass::RemoveItem inlined; Array is known here by its
	// items and count only (MERGE).
	int index = -1;
	for (int i = 0; i < ArrayCount; ++i) { // 0x8874D0
		if (ArrayItems[i] == this) { // 0x8874C4
			index = i;
			break;
		}
	}
	if (index != -1 && index < ArrayCount) {
		--ArrayCount;
		for (int i = index; i < ArrayCount; ++i) {
			ArrayItems[i] = ArrayItems[i + 1];
		}
	}
	// The invalid-type notification list (0xB0F670) likewise.
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	AbstractClass * const self = this;
	index = listeners.FindItemIndex(self);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	// DebrisMaximums, DebrisTypes and AnimList go next (their vector
	// destructors inlined), then AbstractTypeClass::~AbstractTypeClass
	// (0x4109C0).
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for WarheadTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40F8A0 VectorClass<WarheadTypeClass *>::~VectorClass() (deleting)
// gamemd 0x40F8F0 DynamicVectorClass<WarheadTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<WarheadTypeClass *>::~VectorClass();
// gamemd 0x40F640 VectorClass<WarheadTypeClass *>::operator==(VectorClass<WarheadTypeClass *> const &) const
template bool VectorClass<WarheadTypeClass *>::operator==(VectorClass<WarheadTypeClass *> const &) const;
// gamemd 0x40F680 VectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *)
template bool VectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *);
// gamemd 0x40F7C0 DynamicVectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *)
template bool DynamicVectorClass<WarheadTypeClass *>::SetCapacity(int, WarheadTypeClass * *);
// gamemd 0x40F730 VectorClass<WarheadTypeClass *>::Clear()
template void VectorClass<WarheadTypeClass *>::Clear();
// gamemd 0x40F5E0 DynamicVectorClass<WarheadTypeClass *>::Clear()
template void DynamicVectorClass<WarheadTypeClass *>::Clear();
// gamemd 0x40F760 VectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const
template int VectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const;
// gamemd 0x40F870 DynamicVectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const
template int DynamicVectorClass<WarheadTypeClass *>::FindItemIndex(WarheadTypeClass * const &) const;
// gamemd 0x40F7A0 VectorClass<WarheadTypeClass *>::GetItemIndex(WarheadTypeClass * const *) const
// gamemd 0x40F610 VectorClass<WarheadTypeClass *>::GetItemIndex(WarheadTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WarheadTypeClass *>::GetItemIndex(WarheadTypeClass * const *) const;
// gamemd 0x40F630 VectorClass<WarheadTypeClass *>::GetItem(int) const
template WarheadTypeClass * VectorClass<WarheadTypeClass *>::GetItem(int) const;
