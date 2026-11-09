#include "disklaser/disklaserclass.h"

#include "types/technotypeclass.h"  // ClassID

DynamicVectorClass<DiskLaserClass *> DiskLaserClass::Array;
DynamicVectorClass<DiskLaserClass *> DiskLaserClass::Expired;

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
		Expired.AddItem(this); // inlined; a failure to grow is ignored
	}
	if (address == Target) {
		Progress = -1;
		Expired.AddItem(this);
	}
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
