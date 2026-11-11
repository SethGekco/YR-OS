#pragma once

#include "bullettype/bullettypeclass.h"
#include "object/objectclass.h"
#include "runtime/vectorclass.h"

class AnimClass;
class TechnoClass;
class WarheadTypeClass;
class WeaponTypeClass;

// A projectile in flight (YRpp BulletClass.h): an ObjectClass followed by
// its type, firer, flight data and target. Only the type and the target are
// declared (MERGE: the rest; the vtable at 0x7E46E4 has 125 slots, three of
// its own).
class BulletClass : public ObjectClass
{
public:
	// gamemd 0x46B550 BulletClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Bullet; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x160).
	// gamemd 0x46B540 BulletClass::Size() const
	int Size() const override { return 0x160; }

	// The weapon the projectile was fired from (YRpp SetWeaponType /
	// GetWeaponType).
	void SetWeaponType(WeaponTypeClass * weapon);
	WeaponTypeClass * GetWeaponType() const;

	// Slot 6 (+0x18), IPersistStream: AbstractClass's part
	// (Internal_Save) and nothing more.
	long Save(IStream * stream, int clearDirty) override;

	// Slots 1 and 2 (+0x04, +0x08), IUnknown: bullets, unlike every other
	// game object, are reference counted for real (the projectile
	// trajectory COM interfaces hold them). Both also step the global
	// count at 0xABCD3C that the locomotors keep
	// (LocomotionClass::LocomotorCount: it counts live references to
	// bullets too). Release deletes the bullet when the count reaches 0.
	unsigned long AddRef() override;
	unsigned long Release() override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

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

	// What the firing code fills a new bullet with (the constructor only
	// links it in): type, target, firer, damage (kept as the bullet's
	// Health), warhead, speed and whether it lights up; the animation
	// starts at frame 0 with the type's rate, the color is the firer's
	// house's for a FirersPalette type (-1 otherwise or without a firer),
	// the damage multiplier is 256 (one), no follow-up animation.
	void Construct(BulletTypeClass * type, AbstractClass * target, TechnoClass * owner, int damage,
		WarheadTypeClass * warhead, int speed, bool bright);

	// Every bullet of a Scalable type in flight (YRpp: ScalableBullets,
	// the DynamicVectorClass at 0x89DE18).
	static DynamicVectorClass<BulletClass *> ScalableBullets;

	BulletTypeClass * Type = nullptr; // +0xAC
	TechnoClass * Owner = nullptr;    // +0xB0   who fired it
	bool Bright = false;              // +0xE0
	AbstractClass * Target = nullptr; // +0x10C
	int Speed = 0;                    // +0x110
	int InheritedColor = 0;           // +0x114  a ColorScheme index, -1 for none
	WarheadTypeClass * WH = nullptr;  // +0x128
	unsigned char AnimFrame = 0;       // +0x12C
	unsigned char AnimRateCounter = 0; // +0x12D
	WeaponTypeClass * WeaponType = nullptr; // +0x130
	int DamageMultiplier = 0;         // +0x150  in 256ths
	AnimClass * NextAnim = nullptr;   // +0x154
	bool SpawnNextAnim = false;       // +0x158
};
