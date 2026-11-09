#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"

class TechnoClass;
class WeaponTypeClass;

// The ring laser of the Prism / disk weapons (YRpp DiskLaserClass.h), 0x40
// bytes: an AbstractClass followed by who fires at whom. Only the
// constructor and the expiry hook are converted (MERGE: Fire, Draw, Update;
// Fire needs the TechnoClass base chain for GetCoords).
class DiskLaserClass : public AbstractClass
{
public:
	// Every disk laser: the DynamicVectorClass<DiskLaserClass*> at 0x8A0208.
	// The constructor appends to it.
	static DynamicVectorClass<DiskLaserClass *> Array;

	// (?) The lasers whose firer or target went away, the
	// DynamicVectorClass at 0xB0F698 that PointerGotInvalid (and Fire, when
	// given nothing to fire at) adds them to; named by behavior.
	static DynamicVectorClass<DiskLaserClass *> Expired;

	// Nothing set, appended to Array.
	DiskLaserClass();

	// gamemd 0x4A7C80 DiskLaserClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::DiskLaser; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x40).
	// gamemd 0x4A7C70 DiskLaserClass::Size() const
	int Size() const override { return 0x40; }

	// Slot 13 (+0x34): nothing of its own, the base's values only (the
	// class still has its own entry in the vtable).
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// YRpp's name for this class's slot 10 (PointerExpired): a laser whose
	// firer or target is `object` is marked done and listed in Expired
	// (twice when the object is both).
	void PointerGotInvalid(AbstractClass * object);

	TechnoClass * Owner = nullptr;      // +0x24
	TechnoClass * Target = nullptr;     // +0x28
	WeaponTypeClass * Weapon = nullptr; // +0x2C
	int Progress = 0;                   // +0x30 (?) YRpp: unknown_30; frames into the effect, -1 once done
	int Facing = 0;                     // +0x34 (?) YRpp: unknown_34; the 16-direction facing Fire computes
	int unknown_38 = 0;                 // +0x38  YRpp: unknown_38
	int Damage = 0;                     // +0x3C
};
