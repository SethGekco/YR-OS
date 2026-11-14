#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"

class TechnoClass;
class WeaponTypeClass;

// The ring laser of the Prism / disk weapons (YRpp DiskLaserClass.h), 0x40
// bytes: an AbstractClass followed by who fires at whom. Only the
// constructor, Fire and the expiry hook are converted (MERGE: Draw,
// Update).
class DiskLaserClass : public AbstractClass
{
public:
	// Every disk laser: the DynamicVectorClass<DiskLaserClass*> at 0x8A0208.
	// The constructor appends to it.
	static DynamicVectorClass<DiskLaserClass *> Array;

	// The lasers whose firer or target went away are appended to
	// DestroyedObjects (trigger/destroyedobjects.h, the DynamicVectorClass
	// at 0xB0F698), by PointerGotInvalid and by Fire when given nothing to
	// fire at.

	// Nothing set, appended to Array.
	DiskLaserClass();

	// Leaves Array (the search and removal inlined).
	~DiskLaserClass() override;

	// Slots 5 and 6 (+0x14, +0x18), IPersistStream: the address and the
	// 0x40-byte image (AbstractClass::Internal_Load / Internal_Save),
	// answered as they answer; after a load the firer, the target and the
	// weapon are swizzled.
	long Load(IStream * stream) override;
	long Save(IStream * stream, int clearDirty) override;
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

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

	// Starts the laser: `owner` fires `weapon` at `target` for `damage`.
	// The firer, damage, target and weapon are kept, the effect starts
	// from frame 0, and Facing is the 16-direction facing from the firer to
	// the target, turned half round (+8). Without a firer, a target or a
	// weapon the laser is marked done (Progress -1) and listed in
	// DestroyedObjects instead.
	// YRpp types the target TechnoClass *; TechnoClass::Fire hands over
	// whatever it aims at (a cell for a ground shot) and only the target's
	// coordinates (slot 18) are read, so any AbstractClass is taken here.
	void Fire(TechnoClass * owner, AbstractClass * target, WeaponTypeClass * weapon, int damage);

	// YRpp's name for this class's slot 10 (PointerExpired): a laser whose
	// firer or target is `object` is marked done and listed in DestroyedObjects
	// (twice when the object is both).
	void PointerGotInvalid(AbstractClass * object);

	TechnoClass * Owner = nullptr;      // +0x24
	AbstractClass * Target = nullptr;   // +0x28  YRpp: TechnoClass *; whatever the firer aimed at
	WeaponTypeClass * Weapon = nullptr; // +0x2C
	int Progress = 0;                   // +0x30 (?) YRpp: unknown_30; frames into the effect, -1 once done
	int Facing = 0;                     // +0x34 (?) YRpp: unknown_34; the 16-direction facing Fire computes
	int unknown_38 = 0;                 // +0x38  YRpp: unknown_38
	int Damage = 0;                     // +0x3C
};
