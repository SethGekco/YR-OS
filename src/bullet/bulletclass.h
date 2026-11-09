#pragma once

#include "bullettype/bullettypeclass.h"
#include "object/objectclass.h"
#include "runtime/vectorclass.h"

// A projectile in flight (YRpp BulletClass.h): an ObjectClass followed by
// its type, firer, flight data and target. Only the type and the target are
// declared (MERGE: the rest; the vtable at 0x7E46E4 has 125 slots, three of
// its own).
class BulletClass : public ObjectClass
{
public:
	// gamemd 0x46B550 BulletClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Bullet; }

	// Slot 73 (+0x124): ObjectClass's Mark.
	bool Mark(MarkType mark) override;

	// Slot 34 (+0x88).
	// gamemd 0x46B5B0 BulletClass::GetType() const
	ObjectTypeClass * GetType() const override { return Type; }

	// Slot 123 (+0x1EC), BulletClass's own: the object to home on.
	// gamemd 0x46B5A0 BulletClass::SetTarget(AbstractClass *)
	virtual void SetTarget(AbstractClass * target) { Target = target; }

	// Slots of ObjectClass's vtable src/object/objectclass.h does not
	// declare yet; plain methods here (MERGE).
	//
	// Slot 30 (+0x78): Surface for a Flat type, else Air.
	Layer InWhichLayer() const;
	// Slot 66 (+0x108): the (0x7FFF, 0x7FFF) terminator alone.
	CellStruct * GetFoundationData(bool includeBib) const;

	// The target is gone: outside scenario setup, a target on the ground
	// is replaced by the cell under it (unless that is the zero cell);
	// otherwise the bullet has no target.
	void LoseTarget();

	// Registers this bullet among the Scalable ones and sets its type's
	// scaled spawn delay from how many there are: SpawnDelay plus a third
	// of those beyond the first five.
	void InitScalable();

	// Every bullet of a Scalable type in flight (YRpp: ScalableBullets,
	// the DynamicVectorClass at 0x89DE18).
	static DynamicVectorClass<BulletClass *> ScalableBullets;

	BulletTypeClass * Type = nullptr; // +0xAC
	AbstractClass * Target = nullptr; // +0x10C
};
