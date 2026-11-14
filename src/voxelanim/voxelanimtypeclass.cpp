#include "voxelanim/voxelanimtypeclass.h"

#include "animtype/animtypeclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particlesystemtypeclass.h"
#include "platform/stricmp.h"
#include "runtime/crc.h"
#include "runtime/gamenew.h"
#include "types/warheadtypeclass.h"

DynamicVectorClass<VoxelAnimTypeClass *> VoxelAnimTypeClass::Array; // 0xA8EB28

// gamemd 0x74AD80 VoxelAnimTypeClass::VoxelAnimTypeClass(char const *)
VoxelAnimTypeClass::VoxelAnimTypeClass(char const * id)
	: ObjectTypeClass(id)
{
	StartSound = -1;
	StopSound = -1;
	Normalized = false;
	Translucent = false;
	SourceShared = false;
	Elasticity = 0x1.99999ap-1;                // 0x3FE99999A0000000: the float 0.8, widened
	MinAngularVelocity = 0.0;
	MaxAngularVelocity = 0x1.656ed1ce64946p-3; // 0x3FC656ED1CE64946, about 0.174528
	MinZVel = 3.5;
	MaxZVel = 5.0;
	MaxXYVel = 15.0;
	VoxelIndex = 0;
	Duration = 30;
	IsMeteor = false;
	Spawns = nullptr;
	SpawnCount = 0;
	BounceAnim = nullptr;
	ExpireAnim = nullptr;
	TrailerAnim = nullptr;
	Damage = 0;
	DamageRadius = 0;
	Warhead = nullptr;
	AttachedSystem = nullptr;
	IsTiberium = false;
	Create_ID();
	LegalTarget = false;      // +0x231
	IsLogic = true;           // +0x234
	RadarInvisible = true;    // +0x22F
	Selectable = true;        // +0x230
	Insignificant = true;     // +0x232
	Immune = true;            // +0x233
	AllowCellContent = false; // +0x235
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this); // 0xB0F670
	Array.AddItem(this);
}

// gamemd 0x74BA30 VoxelAnimTypeClass::~VoxelAnimTypeClass() (deleting)
VoxelAnimTypeClass::~VoxelAnimTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// Two DynamicVectorClass::RemoveItem bodies inlined after their
	// searches (slot 4): the type listeners, then the type array.
	AbstractClass * const listener = this;
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	int index = listeners.FindItemIndex(listener);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	VoxelAnimTypeClass * const self = this;
	index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	if (SourceShared) { // +0x296
		// The two pointers of MainVoxel (+0xB0, +0xB4) are another
		// type's: forgotten, not freed.
		MainVoxel = VoxelStruct{};
	}
	// ObjectTypeClass::~ObjectTypeClass (0x5F7400) follows.
}

// gamemd 0x74B7D0 VoxelAnimTypeClass::GetClassID(CLSID *) const
long VoxelAnimTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 2EBB6D66, 11D20D4D, 60007281, B55B0508.
	*id = ClassID{0x2EBB6D66u, 0x0D4D, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x74B8F0 VoxelAnimTypeClass::PointerExpired(AbstractClass *, bool)
void VoxelAnimTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	// Compared as addresses, in this order.
	if (static_cast<AbstractClass *>(Warhead) == object) { // +0x2F8
		Warhead = nullptr;
	}
	if (static_cast<AbstractClass *>(BounceAnim) == object) { // +0x2E4
		BounceAnim = nullptr;
	}
	if (static_cast<AbstractClass *>(ExpireAnim) == object) { // +0x2E8
		ExpireAnim = nullptr;
	}
	if (static_cast<AbstractClass *>(TrailerAnim) == object) { // +0x2EC
		TrailerAnim = nullptr;
	}
	if (static_cast<AbstractClass *>(Spawns) == object) { // +0x2D4
		Spawns = nullptr;
	}
	if (static_cast<AbstractClass *>(AttachedSystem) == object) { // +0x2FC
		AttachedSystem = nullptr;
	}
}

// gamemd 0x74B690 VoxelAnimTypeClass::ComputeCRC(CRCEngine &) const
void VoxelAnimTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(Normalized);         // +0x294
	crc(Translucent);        // +0x295
	crc(SourceShared);       // +0x296
	crc(VoxelIndex);         // +0x298
	crc(Duration);           // +0x29C
	crc(Elasticity);         // +0x2A0  the double overload
	crc(MinAngularVelocity); // +0x2A8
	crc(MaxAngularVelocity); // +0x2B0
	crc(MinZVel);            // +0x2B8
	crc(MaxZVel);            // +0x2C0
	crc(MaxXYVel);           // +0x2C8
	crc(IsMeteor);           // +0x2D0
	crc(SpawnCount);         // +0x2D8
	crc(StartSound);         // +0x2DC
	crc(StopSound);          // +0x2E0
	crc(Damage);             // +0x2F0
	crc(DamageRadius);       // +0x2F4
	crc(IsTiberium);         // +0x300
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for VoxelAnimTypeClass *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0B10 VectorClass<VoxelAnimTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0B60 DynamicVectorClass<VoxelAnimTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<VoxelAnimTypeClass *>::~VectorClass();
// gamemd 0x4EE6A0 VectorClass<VoxelAnimTypeClass *>::operator==(VectorClass<VoxelAnimTypeClass *> const &) const
template bool VectorClass<VoxelAnimTypeClass *>::operator==(VectorClass<VoxelAnimTypeClass *> const &) const;
// gamemd 0x4EE6E0 VectorClass<VoxelAnimTypeClass *>::SetCapacity(int, VoxelAnimTypeClass * *)
template bool VectorClass<VoxelAnimTypeClass *>::SetCapacity(int, VoxelAnimTypeClass * *);
// gamemd 0x4EE820 DynamicVectorClass<VoxelAnimTypeClass *>::SetCapacity(int, VoxelAnimTypeClass * *)
template bool DynamicVectorClass<VoxelAnimTypeClass *>::SetCapacity(int, VoxelAnimTypeClass * *);
// gamemd 0x4EE790 VectorClass<VoxelAnimTypeClass *>::Clear()
template void VectorClass<VoxelAnimTypeClass *>::Clear();
// gamemd 0x4E8FC0 DynamicVectorClass<VoxelAnimTypeClass *>::Clear()
template void DynamicVectorClass<VoxelAnimTypeClass *>::Clear();
// gamemd 0x4EE7C0 VectorClass<VoxelAnimTypeClass *>::FindItemIndex(VoxelAnimTypeClass * const &) const
template int VectorClass<VoxelAnimTypeClass *>::FindItemIndex(VoxelAnimTypeClass * const &) const;
// gamemd 0x4EE8D0 DynamicVectorClass<VoxelAnimTypeClass *>::FindItemIndex(VoxelAnimTypeClass * const &) const
template int DynamicVectorClass<VoxelAnimTypeClass *>::FindItemIndex(VoxelAnimTypeClass * const &) const;
// gamemd 0x4EE800 VectorClass<VoxelAnimTypeClass *>::GetItemIndex(VoxelAnimTypeClass * const *) const
// gamemd 0x4E8FF0 VectorClass<VoxelAnimTypeClass *>::GetItemIndex(VoxelAnimTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<VoxelAnimTypeClass *>::GetItemIndex(VoxelAnimTypeClass * const *) const;
// gamemd 0x4E9010 VectorClass<VoxelAnimTypeClass *>::GetItem(int) const
template VoxelAnimTypeClass * VectorClass<VoxelAnimTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for VoxelAnimTypeClass const *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x67C010 VectorClass<VoxelAnimTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x67C060 DynamicVectorClass<VoxelAnimTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x67A990 TypeList<VoxelAnimTypeClass const *>::~TypeList() (deleting)
template VectorClass<VoxelAnimTypeClass const *>::~VectorClass();
// gamemd 0x67AAF0 VectorClass<VoxelAnimTypeClass const *>::operator==(VectorClass<VoxelAnimTypeClass const *> const &) const
template bool VectorClass<VoxelAnimTypeClass const *>::operator==(VectorClass<VoxelAnimTypeClass const *> const &) const;
// gamemd 0x67AB30 VectorClass<VoxelAnimTypeClass const *>::SetCapacity(int, VoxelAnimTypeClass const * *)
template bool VectorClass<VoxelAnimTypeClass const *>::SetCapacity(int, VoxelAnimTypeClass const * *);
// gamemd 0x67ACD0 DynamicVectorClass<VoxelAnimTypeClass const *>::SetCapacity(int, VoxelAnimTypeClass const * *)
template bool DynamicVectorClass<VoxelAnimTypeClass const *>::SetCapacity(int, VoxelAnimTypeClass const * *);
// gamemd 0x67ABE0 VectorClass<VoxelAnimTypeClass const *>::Clear()
template void VectorClass<VoxelAnimTypeClass const *>::Clear();
// gamemd 0x67A410 DynamicVectorClass<VoxelAnimTypeClass const *>::Clear()
template void DynamicVectorClass<VoxelAnimTypeClass const *>::Clear();
// gamemd 0x67AC10 VectorClass<VoxelAnimTypeClass const *>::FindItemIndex(VoxelAnimTypeClass const * const &) const
template int VectorClass<VoxelAnimTypeClass const *>::FindItemIndex(VoxelAnimTypeClass const * const &) const;
// gamemd 0x67ADD0 DynamicVectorClass<VoxelAnimTypeClass const *>::FindItemIndex(VoxelAnimTypeClass const * const &) const
template int DynamicVectorClass<VoxelAnimTypeClass const *>::FindItemIndex(VoxelAnimTypeClass const * const &) const;
// gamemd 0x67AC50 VectorClass<VoxelAnimTypeClass const *>::GetItemIndex(VoxelAnimTypeClass const * const *) const
// gamemd 0x67A440 VectorClass<VoxelAnimTypeClass const *>::GetItemIndex(VoxelAnimTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<VoxelAnimTypeClass const *>::GetItemIndex(VoxelAnimTypeClass const * const *) const;
// gamemd 0x67A460 VectorClass<VoxelAnimTypeClass const *>::GetItem(int) const
template VoxelAnimTypeClass const * VectorClass<VoxelAnimTypeClass const *>::GetItem(int) const;
// The constructor RulesClass's voxel animation lists are built with (wave
// 14a; the body of 0x477BE0 again, its vtable 0x7F0D5C).
// gamemd 0x67C310 VectorClass<VoxelAnimTypeClass const *>::VectorClass(int, VoxelAnimTypeClass const * *)
template VectorClass<VoxelAnimTypeClass const *>::VectorClass(int, VoxelAnimTypeClass const * *);

// gamemd 0x74B960 VoxelAnimTypeClass::FindOrAllocate(char const *)
VoxelAnimTypeClass * VoxelAnimTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA8EB38, read anew each time
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // 0xA8EB2C; +0x24
			return Array.Items[i];
		}
	}
	return GameNew<VoxelAnimTypeClass>(name); // 0x308 bytes; 0x74AD80
}
