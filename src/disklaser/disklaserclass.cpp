#include "disklaser/disklaserclass.h"

#include "trigger/destroyedobjects.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"  // ClassID

DynamicVectorClass<DiskLaserClass *> DiskLaserClass::Array;

// gamemd 0x4A7A30 DiskLaserClass::DiskLaserClass()
DiskLaserClass::DiskLaserClass()
	: AbstractClass()
	, Owner(nullptr)
	, Target(nullptr)
	, Weapon(nullptr)
	, Progress(0)
	, Facing(0)
	, unknown_38(0)
	, Damage(0)
{
	// The vtable pointers are stored, then DynamicVectorClass::AddItem
	// inlined.
	Array.AddItem(this);
}

// gamemd 0x4A7900 DiskLaserClass::PointerGotInvalid(AbstractClass*)
void DiskLaserClass::PointerGotInvalid(AbstractClass * object)
{
	// The firer and the target are TechnoClass pointers; the comparison is
	// by address (MERGE: TechnoClass is not an AbstractClass here yet).
	void const * const address = object;
	if (address == Owner) {
		Progress = -1;
		DestroyedObjects.AddItem(this); // inlined; a failure to grow is ignored
	}
	if (address == Target) {
		Progress = -1;
		DestroyedObjects.AddItem(this);
	}
}

// gamemd 0x4A71A0 DiskLaserClass::Fire(TechnoClass *, AbstractClass *, WeaponTypeClass *, int)
void DiskLaserClass::Fire(TechnoClass * owner, AbstractClass * target, WeaponTypeClass * weapon, int damage)
{
	if (owner == nullptr || target == nullptr || weapon == nullptr) {
		Progress = -1; // +0x30
		DestroyedObjects.AddItem(this); // inlined; a failure to grow is ignored
		return;
	}
	Owner = owner;   // +0x24
	Damage = damage; // +0x3C
	Target = target; // +0x28
	Weapon = weapon; // +0x2C
	CoordStruct to;
	target->GetCoords(&to); // slot 18
	CoordStruct from;
	owner->GetCoords(&from);
	// The facing from the firer to the target (AbstractClass::
	// GetTargetDirection's sum): atan2(firer Y - target Y, target X - firer
	// X), less a quarter turn, in 1/65536 turns (the doubles at 0x7E2820,
	// 0x7E2818); the differences are exact.
	double const angle = Math::atan2(static_cast<double>(from.Y) - static_cast<double>(to.Y),
		static_cast<double>(to.X) - static_cast<double>(from.X));
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	unsigned const raw = static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
	// The 16-direction facing (rounded), turned half round; the remainder
	// by 16 is never negative here.
	Facing = static_cast<int>(((((raw >> 11) + 1) >> 1) & 0xF) + 8) % 16; // +0x34
	Progress = 0;    // +0x30
	unknown_38 = 0;  // +0x38
}

// gamemd 0x4A7C30 DiskLaserClass::GetClassID(ClassID *) const
long DiskLaserClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x5230C9A8, 0x47EC846A, 0x957EA2BD, 0x491D5E44.
	*id = ClassID{0x5230C9A8, 0x846A, 0x47EC, {0xBD, 0xA2, 0x7E, 0x95, 0x44, 0x5E, 0x1D, 0x49}};
	return 0;
}

// gamemd 0x4A7B80 DiskLaserClass::ComputeCRC(CRCEngine &) const
void DiskLaserClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x4A7C90 DiskLaserClass::~DiskLaserClass() (deleting)
DiskLaserClass::~DiskLaserClass()
{
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	DiskLaserClass * const self = this;
	int const index = Array.FindItemIndex(self); // 0x8A0208
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// AbstractClass's destructor body (0x4101F0) follows.
}

// gamemd 0x4A7B90 DiskLaserClass::Load(IStream *)
long DiskLaserClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x4101C0) sets the vtables only.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));  // 0x6CF240, +0x24
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Target)); // +0x28
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Weapon)); // +0x2C
	return result;
}

// gamemd 0x4A7C10 DiskLaserClass::Save(IStream *, int)
long DiskLaserClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

void DiskLaserClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Owner));
	Put32(image, 0x28, IdOf(Target));
	Put32(image, 0x2C, IdOf(Weapon));
	Put32(image, 0x30, static_cast<unsigned>(Progress));
	Put32(image, 0x34, static_cast<unsigned>(Facing));
	Put32(image, 0x38, static_cast<unsigned>(unknown_38));
	Put32(image, 0x3C, static_cast<unsigned>(Damage));
}

void DiskLaserClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	Owner = FromId<TechnoClass>(Get32(image, 0x24));
	Target = FromId<AbstractClass>(Get32(image, 0x28));
	Weapon = FromId<WeaponTypeClass>(Get32(image, 0x2C));
	Progress = static_cast<int>(Get32(image, 0x30));
	Facing = static_cast<int>(Get32(image, 0x34));
	unknown_38 = static_cast<int>(Get32(image, 0x38));
	Damage = static_cast<int>(Get32(image, 0x3C));
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for DiskLaserClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4A8030 VectorClass<DiskLaserClass *>::~VectorClass() (deleting)
// gamemd 0x4A8080 DynamicVectorClass<DiskLaserClass *>::~DynamicVectorClass() (deleting)
template VectorClass<DiskLaserClass *>::~VectorClass();
// gamemd 0x4A7D80 VectorClass<DiskLaserClass *>::operator==(VectorClass<DiskLaserClass *> const &) const
template bool VectorClass<DiskLaserClass *>::operator==(VectorClass<DiskLaserClass *> const &) const;
// gamemd 0x4A7DC0 VectorClass<DiskLaserClass *>::SetCapacity(int, DiskLaserClass * *)
template bool VectorClass<DiskLaserClass *>::SetCapacity(int, DiskLaserClass * *);
// gamemd 0x4A7F00 DynamicVectorClass<DiskLaserClass *>::SetCapacity(int, DiskLaserClass * *)
template bool DynamicVectorClass<DiskLaserClass *>::SetCapacity(int, DiskLaserClass * *);
// gamemd 0x4A7E70 VectorClass<DiskLaserClass *>::Clear()
template void VectorClass<DiskLaserClass *>::Clear();
// gamemd 0x4A7D20 DynamicVectorClass<DiskLaserClass *>::Clear()
template void DynamicVectorClass<DiskLaserClass *>::Clear();
// gamemd 0x4A7EA0 VectorClass<DiskLaserClass *>::FindItemIndex(DiskLaserClass * const &) const
template int VectorClass<DiskLaserClass *>::FindItemIndex(DiskLaserClass * const &) const;
// gamemd 0x4A7FB0 DynamicVectorClass<DiskLaserClass *>::FindItemIndex(DiskLaserClass * const &) const
template int DynamicVectorClass<DiskLaserClass *>::FindItemIndex(DiskLaserClass * const &) const;
// gamemd 0x4A7EE0 VectorClass<DiskLaserClass *>::GetItemIndex(DiskLaserClass * const *) const
// gamemd 0x4A7D50 VectorClass<DiskLaserClass *>::GetItemIndex(DiskLaserClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<DiskLaserClass *>::GetItemIndex(DiskLaserClass * const *) const;
// gamemd 0x4A7D70 VectorClass<DiskLaserClass *>::GetItem(int) const
template DiskLaserClass * VectorClass<DiskLaserClass *>::GetItem(int) const;
