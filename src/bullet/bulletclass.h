#pragma once

#include "bullettype/bullettypeclass.h"
#include "object/objectclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

class AnimClass;
class TechnoClass;
class WarheadTypeClass;
class WeaponTypeClass;

// What a projectile knows about its flight (YRpp BulletData, 0x28 bytes at
// BulletClass +0xB8).
struct BulletData
{
	// (?) Starts both countdowns on the current frame, the first with the
	// larger of `arm` and `limit` frames and the second with `arm`, notes
	// `target` as the place to reach and the distance to it from `from`
	// (the game's square root, truncated). The timers' clock words are
	// left alone (uninitialized stack words in the executable). Named by
	// behavior.
	void Set(CoordStruct const * from, CoordStruct const * target, int arm, int limit);

	CDTimerClass UnknownTimer; // +0x00  YRpp's name
	CDTimerClass ArmTimer;     // +0x0C  until the projectile is armed
	CoordStruct Location{};    // +0x18  where it is headed
	int Distance = 0;          // +0x24  how far that was at the start
};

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

	// Slot 122 (+0x1E8), BulletClass's own (YRpp GetAnimFrame): the
	// shape frame to draw. A rotating type (NoRotate clear) takes the
	// turret frame (the table at 0x7F4890) of the 32 facings its velocity
	// points to (Math::atan2 of -Y and X, less pi / 2, times -32768 / pi,
	// chopped); a type with AnimLow or AnimHigh shows AnimFrame instead;
	// else 0.
	virtual int GetAnimFrame() const;

	// Slot 10 (+0x28): ObjectClass's part first. Its firer, type, weapon
	// or follow-up animation going away is forgotten. Its target going
	// away: outside scenario setup a target on the ground (slot 21) is
	// replaced by the cell under it, unless that is 0x89DDF0's cell; else
	// the target is dropped. A bullet of a Scalable type removed for good
	// leaves ScalableBullets.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 123 (+0x1EC), BulletClass's own: the object to home on.
	// gamemd 0x46B5A0 BulletClass::SetTarget(AbstractClass *)
	virtual void SetTarget(AbstractClass * target) { Target = target; }

	// Slot 124 (+0x1F0), BulletClass's own (YRpp: MoveTo): the projectile
	// starts its flight at `where` with `velocity`. ObjectClass::Unlimbo
	// puts it there (false ends it, answering false); the velocity, the
	// start, its cell and the target's centre (slot 22 of Target, which is
	// read unchecked) are noted and the projectile leaves the display's
	// layers. An Inviso type is at its target at once: a FlakScatter one
	// first moves the aim by up to [CombatDamage] BallisticScatter x 2 x
	// distance / the weapon's Range leptons in a random direction (two
	// numbers from the scenario's generator); a firestorm wall of another
	// house on the way stops it there (at ground height), otherwise it
	// is placed at the aim with no speed and a zeroed velocity. Then the
	// flight data is set (BulletData::Set from the position to the aim,
	// with the type's Arm, 0 against an aircraft), a homing type (ROT
	// above 0) gets a velocity of length one, and a live projectile joins
	// the display's layers again. True.
	virtual bool MoveTo(CoordStruct const & where, Vector3D<double> const & velocity);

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
	bool unknown_B4 = false;          // +0xB4   YRpp's name
	BulletData Data;                  // +0xB8
	bool Bright = false;              // +0xE0
	Vector3D<double> Velocity{0.0, 0.0, 0.0}; // +0xE8  leptons a frame (YRpp BulletVelocity)
	AbstractClass * Target = nullptr; // +0x10C
	int Speed = 0;                    // +0x110
	int InheritedColor = 0;           // +0x114  a ColorScheme index, -1 for none
	WarheadTypeClass * WH = nullptr;  // +0x128
	unsigned char AnimFrame = 0;       // +0x12C
	unsigned char AnimRateCounter = 0; // +0x12D
	WeaponTypeClass * WeaponType = nullptr; // +0x130
	CoordStruct SourceCoords{};       // +0x134  where the flight started
	CoordStruct TargetCoords{};       // +0x140  the target's centre at that moment
	CellStruct LastMapCoords{};       // +0x14C
	int DamageMultiplier = 0;         // +0x150  in 256ths
	AnimClass * NextAnim = nullptr;   // +0x154
	bool SpawnNextAnim = false;       // +0x158
};
