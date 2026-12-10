#include "voxelanim/voxelanimtypeclass.h"

#include "animtype/animtypeclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particlesystemtypeclass.h"
#include "platform/stricmp.h"
#include "runtime/crc.h"
#include "runtime/gamenew.h"
#include "types/warheadtypeclass.h"
#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <cstring>

// gamemd 0x4E7660 VoxelAnimTypeClass::Array initializer (?)
// gamemd 0x4E76A0 VoxelAnimTypeClass::Array exit routine (?)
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

// gamemd 0x74AF70 VoxelAnimTypeClass::~VoxelAnimTypeClass()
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
long OPENYR_SYSTEM_CALL VoxelAnimTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 2EBB6D66, 11D20D4D, 60007281, B55B0508.
	*id = ClassID{0x2EBB6D66u, 0x0D4D, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x74B810 VoxelAnimTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL VoxelAnimTypeClass::Load(IStream * stream)
{
	long const result = ObjectTypeClass::Load(stream); // 0x5F9720
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place (0x5F7320; then the four vtable
	// words, which the object has): the UI name is resolved again from
	// its label, the rest it resets is already reset.
	ObjectTypeClass::ConstructNoInit();
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240 each
	swizzle.Swizzle(reinterpret_cast<void **>(&Warhead));        // +0x2F8
	swizzle.Swizzle(reinterpret_cast<void **>(&BounceAnim));     // +0x2E4
	swizzle.Swizzle(reinterpret_cast<void **>(&ExpireAnim));     // +0x2E8
	swizzle.Swizzle(reinterpret_cast<void **>(&TrailerAnim));    // +0x2EC
	swizzle.Swizzle(reinterpret_cast<void **>(&Spawns));         // +0x2D4
	swizzle.Swizzle(reinterpret_cast<void **>(&AttachedSystem)); // +0x2FC
	LoadVoxel(); // 0x5F8110
	return 0;
}

// gamemd 0x74B8D0 VoxelAnimTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL VoxelAnimTypeClass::Save(IStream * stream, int clearDirty)
{
	long const result = ObjectTypeClass::Save(stream, clearDirty); // 0x5F9950
	return static_cast<int>(result) < 0 ? result : 0;
}

void VoxelAnimTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectTypeClass::Pack_Image(image);
	image[0x294] = Normalized ? 1 : 0;
	image[0x295] = Translucent ? 1 : 0;
	image[0x296] = SourceShared ? 1 : 0;
	Put32(image, 0x298, static_cast<unsigned>(VoxelIndex));
	Put32(image, 0x29C, static_cast<unsigned>(Duration));
	std::memcpy(image + 0x2A0, &Elasticity, 8);
	std::memcpy(image + 0x2A8, &MinAngularVelocity, 8);
	std::memcpy(image + 0x2B0, &MaxAngularVelocity, 8);
	std::memcpy(image + 0x2B8, &MinZVel, 8);
	std::memcpy(image + 0x2C0, &MaxZVel, 8);
	std::memcpy(image + 0x2C8, &MaxXYVel, 8);
	image[0x2D0] = IsMeteor ? 1 : 0;
	Put32(image, 0x2D4, IdOf(Spawns));
	Put32(image, 0x2D8, static_cast<unsigned>(SpawnCount));
	Put32(image, 0x2DC, static_cast<unsigned>(StartSound));
	Put32(image, 0x2E0, static_cast<unsigned>(StopSound));
	Put32(image, 0x2E4, IdOf(BounceAnim));
	Put32(image, 0x2E8, IdOf(ExpireAnim));
	Put32(image, 0x2EC, IdOf(TrailerAnim));
	Put32(image, 0x2F0, static_cast<unsigned>(Damage));
	Put32(image, 0x2F4, static_cast<unsigned>(DamageRadius));
	Put32(image, 0x2F8, IdOf(Warhead));
	Put32(image, 0x2FC, IdOf(AttachedSystem));
	image[0x300] = IsTiberium ? 1 : 0;
}

void VoxelAnimTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectTypeClass::Unpack_Image(image);
	Normalized = image[0x294] != 0;
	Translucent = image[0x295] != 0;
	SourceShared = image[0x296] != 0;
	VoxelIndex = static_cast<int>(Get32(image, 0x298));
	Duration = static_cast<int>(Get32(image, 0x29C));
	std::memcpy(&Elasticity, image + 0x2A0, 8);
	std::memcpy(&MinAngularVelocity, image + 0x2A8, 8);
	std::memcpy(&MaxAngularVelocity, image + 0x2B0, 8);
	std::memcpy(&MinZVel, image + 0x2B8, 8);
	std::memcpy(&MaxZVel, image + 0x2C0, 8);
	std::memcpy(&MaxXYVel, image + 0x2C8, 8);
	IsMeteor = image[0x2D0] != 0;
	Spawns = FromId<VoxelAnimTypeClass>(Get32(image, 0x2D4));
	SpawnCount = static_cast<int>(Get32(image, 0x2D8));
	StartSound = static_cast<int>(Get32(image, 0x2DC));
	StopSound = static_cast<int>(Get32(image, 0x2E0));
	BounceAnim = FromId<AnimTypeClass>(Get32(image, 0x2E4));
	ExpireAnim = FromId<AnimTypeClass>(Get32(image, 0x2E8));
	TrailerAnim = FromId<AnimTypeClass>(Get32(image, 0x2EC));
	Damage = static_cast<int>(Get32(image, 0x2F0));
	DamageRadius = static_cast<int>(Get32(image, 0x2F4));
	Warhead = FromId<WarheadTypeClass>(Get32(image, 0x2F8));
	AttachedSystem = FromId<ParticleSystemTypeClass>(Get32(image, 0x2FC));
	IsTiberium = image[0x300] != 0;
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
// The two WarheadTypeClass::LoadFromINI builds its DebrisTypes with (wave
// 15a): the bodies of 0x477DB0 and 0x4779E0 again (the copy calls Clear,
// 0x67ABE0, on the new empty vector first, which frees nothing).
// gamemd 0x67AC70 DynamicVectorClass<VoxelAnimTypeClass const *>::DynamicVectorClass(int, VoxelAnimTypeClass const * *)
template DynamicVectorClass<VoxelAnimTypeClass const *>::DynamicVectorClass(int, VoxelAnimTypeClass const * *);
// gamemd 0x75E6B0 DynamicVectorClass<VoxelAnimTypeClass const *>::DynamicVectorClass(DynamicVectorClass<VoxelAnimTypeClass const *> const &)
// gamemd 0x67C1F0 TypeList<VoxelAnimTypeClass const *>::TypeList(TypeList<VoxelAnimTypeClass const *> const &) (as 0x75E6B0, under the TypeList vtable)
template DynamicVectorClass<VoxelAnimTypeClass const *>::DynamicVectorClass(DynamicVectorClass<VoxelAnimTypeClass const *> const &);

// gamemd 0x74B620 VoxelAnimTypeClass::NameAt(unsigned int) (?)
char const * VoxelAnimTypeClass::NameAt(unsigned index)
{
	if (index > static_cast<unsigned>(Array.Count)) { // 0xA8EB38, jbe
		return ""; // 0x889F64
	}
	return Array.Items[index]->ID; // 0xA8EB2C; +0x24
}

// gamemd 0x74B640 VoxelAnimTypeClass::FindIndex(char const *) (?)
int VoxelAnimTypeClass::FindIndex(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < Array.Count; ++i) { // 0xA8EB38
			if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // 0x7C8D20; 0xA8EB2C; +0x24
				return i;
			}
		}
	}
	return -1;
}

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

// The ones RulesClass::Read_General uses for its voxel animation lists (wave 15a):
// each body equals the reference named in its line (objdump compared by
// hand, only jump targets and vtables differ). A TypeList is the
// DynamicVectorClass with one more word at +0x18, which is not modelled:
// its copy leaves that word unset, its assignment copies it.
// gamemd 0x67AD80 DynamicVectorClass<VoxelAnimTypeClass const *>::AddItem(VoxelAnimTypeClass const * const &) (as 0x477EC0)
template bool DynamicVectorClass<VoxelAnimTypeClass const *>::AddItem(VoxelAnimTypeClass const * const &);
// gamemd 0x67AA80 VectorClass<VoxelAnimTypeClass const *>::operator=(VectorClass<VoxelAnimTypeClass const *> const &) (as 0x478720)
template VectorClass<VoxelAnimTypeClass const *> & VectorClass<VoxelAnimTypeClass const *>::operator=(VectorClass<VoxelAnimTypeClass const *> const &);
