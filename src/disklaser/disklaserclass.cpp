#include "disklaser/disklaserclass.h"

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
