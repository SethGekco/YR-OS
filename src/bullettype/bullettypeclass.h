#pragma once

#include "types/objecttypeclass.h"

class AnimTypeClass;
class BulletClass;
class TechnoClass;
class WarheadTypeClass;

// A projectile type from rulesmd.ini (YRpp BulletTypeClass.h): an
// ObjectTypeClass followed by the projectile keys. Only the field the
// converted function sets is declared (MERGE: the INI constructor and the
// rest); the default constructor is the loading path (see
// AbstractTypeClass()).
class BulletTypeClass : public ObjectTypeClass
{
public:
	// gamemd 0x46C850 BulletTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::BulletType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x2F8).
	// gamemd 0x46C860 BulletTypeClass::Size() const
	int Size() const override { return 0x2F8; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): the trailer animation type is forgotten when it is
	// the object that goes away; `removed` is not looked at.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 27 (+0x6C), YRpp vt_entry_6C: `source` copied to `dest` and kept
	// off the ground: a height at or below the floor under the position
	// becomes one lepton above it.
	CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const override;

	// Slot 32 (+0x80): nor placed through it (xor al, al; ret 8).
	// gamemd 0x46C870 BulletTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override { (void)mapCoords; (void)owner; return false; }

	// Slot 35 (+0x8C): projectiles are not made through their type (xor
	// eax, eax; ret 4).
	// gamemd 0x46C880 BulletTypeClass::CreateObject(HouseClass *)
	ObjectClass * CreateObject(HouseClass * owner) override { (void)owner; return nullptr; }

	// Makes a projectile of this type (YRpp's name): a BulletClass from
	// the class factory (CoCreateInstance with BulletClass's class id,
	// asked for IUnknown), then BulletClass::Construct with this type and
	// the arguments. Null when the factory makes none.
	BulletClass * CreateBullet(AbstractClass * target, TechnoClass * owner, int damage, WarheadTypeClass * warhead,
		int speed, bool bright);

	// The spawn delay after scaling by the firer's ROF multipliers.
	void SetScaledSpawnDelay(int delay);

	bool Floater = false;         // +0x295  falls under the floater gravity
	bool SubjectToCliffs = false; // +0x296  stopped by a cliff face in its path
	bool SubjectToElevation = false; // +0x297  higher ground adds range
	bool SubjectToWalls = false;  // +0x298  stopped by a wall in its path
	bool Arcing = false;          // +0x29B  thrown in an arc
	bool Dropping = false;        // +0x29C  YRpp's name: dropped (TechnoClass::Fire starts it at the firer's coordinates, not its FLH)
	bool Inviso = false;          // +0x29E  never flies: it is at its target at once
	bool NoRotate = false;        // +0x2A1  YRpp's name: set for Rotates=no (BulletClass::GetAnimFrame)
	bool Inaccurate = false;      // +0x2A2  YRpp's name; the shot lands off its target (BallisticScatter)
	bool FlakScatter = false;     // +0x2A3  an Inviso shot lands off its target, farther the longer the shot
	bool AA = false;          // +0x2A4  may be fired at aircraft
	bool AG = false;          // +0x2A5  may be fired at ground targets
	bool FirersPalette = false; // +0x2A9  drawn in the firer's house color
	bool Vertical = false;    // +0x2C0  YRpp's name: flies straight up first (TechnoClass::Fire)
	AnimTypeClass * Trailer = nullptr; // +0x2D8  the animation left along the flight
	int ROT = 0;              // +0x2DC  the turn rate of a homing projectile, 0 for one that flies straight
	int SpawnDelay = 0;       // +0x2E4
	int ScaledSpawnDelay = 0; // +0x2E8
	bool Scalable = false;    // +0x2EC  YRpp's name: the projectile is drawn scaled (BulletClass::InitScalable)
	int Arm = 0;              // +0x2F0  frames before the projectile may go off
	unsigned char AnimLow = 0;  // +0x2F4  YRpp's name; either one set: the shape frame is AnimFrame
	unsigned char AnimHigh = 0; // +0x2F5
	unsigned char AnimRate = 0; // +0x2F6  frames a shape frame is shown for
	bool Flat = false;        // +0x2F7  drawn in the Surface layer
};
