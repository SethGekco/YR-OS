#pragma once

#include "platform/systemcall.h"
#include "types/objecttypeclass.h"

class AnimTypeClass;
class BulletClass;
class TechnoClass;
class WarheadTypeClass;
class WeaponTypeClass;

// A projectile type from rulesmd.ini (YRpp BulletTypeClass.h): an
// ObjectTypeClass followed by the projectile keys. The default constructor
// is the loading path (see AbstractTypeClass()).
class BulletTypeClass : public ObjectTypeClass
{
public:
	// A type named `id` with the defaults the INI reader starts from:
	// ObjectTypeClass's, then every projectile key cleared but Shadow, AG
	// and NoRotate (set), Cluster 1, Acceleration and SpawnDelay 3,
	// Elasticity 0.75; a unique id; then IsLogic, RadarInvisible,
	// Insignificant and Immune set and Selectable, LegalTarget and
	// AllowCellContent cleared; the type joins Array and the invalid-type
	// notification list.
	explicit BulletTypeClass(char const * id);

	// YRpp's: the projectile type of that name (any case), made when
	// there is none; null for "<none>" and "none".
	static BulletTypeClass * FindOrAllocate(char const * name);

	// (?) The index in Array of the projectile type of that name (any
	// case), made when there is none; -1 for "<none>" (only that spelling:
	// "none" is a name here) and for a type that could not be made. A
	// __fastcall static in the executable (the name in ECX). Named by
	// behavior.
	static int FindOrAllocateIndex(char const * name);

	// (?) The ID of the projectile type at `index`; null for an index not
	// below the count (unsigned). No caller in the executable.
	static char const * NameOf(int index);

	// The loading path (see AbstractTypeClass()).
	BulletTypeClass() = default;

	// Slot 8 (+0x20): everything that may hold the type hears that it goes
	// (AbstractClass::AnnounceExpiredPointer, removed; the rules among
	// them, so RulesClass::Instance must be set), then it leaves the
	// invalid-type notification list and Array (the first entry that is
	// this type each; nothing for a type that never was in them), then
	// ObjectTypeClass's destructor.
	~BulletTypeClass() override;

	// (?) What the executable's no-init constructor (0x46BDE0) does:
	// ObjectTypeClass's (0x5F7320), then the four vtable words.
	// The C++ object is made by its own constructor first.
	void ConstructNoInit();

	// Every projectile type (YRpp: BulletTypeClass::Array, the
	// DynamicVectorClass at 0xA83C80).
	static DynamicVectorClass<BulletTypeClass *> & Array;

	// Slot 25 (+0x64): the cached section of `ini` is forgotten
	// (INIClass::Reset) and ObjectTypeClass's keys are read (false ends
	// it). Then from the type's section: Arm, ROT, CourseLockDuration,
	// Elasticity, Acceleration, Color, Arcing, Floater, SubjectToCliffs,
	// SubjectToElevation, SubjectToWalls, VeryHigh, Shadow, Dropping,
	// Level, Inviso, Proximity, Ranged, Inaccurate, FlakScatter, AA, AG,
	// Degenerates, Bouncy, Airburst, Cluster, Scalable and Image (into
	// ImageFile). An Image read: Trailer, SpawnDelay, Rotates (NoRotate
	// is its opposite) and Flat from the art INI's section of the image.
	// Then AirburstWeapon, ShrapnelWeapon (each found or made by name
	// when given), ShrapnelCount, DetonationAltitude, Vertical,
	// FirersPalette; AnimLow, AnimHigh, AnimRate and AnimPalette from the
	// art section (the image's name as it is, read or not). A type that
	// is not Inviso loads its image (LoadTheaterImage), a Voxel type its
	// voxel body (LoadVoxel). True.
	bool LoadFromINI(INIClass * ini) override;

	// gamemd 0x46C850 BulletTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::BulletType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x2F8).
	// gamemd 0x46C860 BulletTypeClass::Size() const
	int Size() const override { return 0x2F8; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14), IPersistStream: ObjectTypeClass's Load; a failure is
	// answered as it is. Then the loading constructor runs in place
	// (ObjectTypeClass's, then this class's vtables), the voxel body and
	// the theater image are fetched again, and Trailer, AirburstWeapon and
	// ShrapnelWeapon are swizzled. 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18), IPersistStream: ObjectTypeClass's Save; any success
	// is 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: ObjectTypeClass's image and the projectile's own
	// fields at their offsets (see AbstractClass::Pack_Image); Trailer,
	// AirburstWeapon and ShrapnelWeapon travel as their ids, which Load
	// swizzles.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 13 (+0x34): AbstractTypeClass's part (not ObjectTypeClass's),
	// then Airburst, Shadow, Arcing, Dropping, Level, Inviso, Proximity,
	// Ranged, NoRotate, Inaccurate, FlakScatter, AA, AG, Degenerates,
	// Bouncy, Elasticity, Acceleration, ROT, Arm and Flat in that order.
	void ComputeCRC(CRCEngine & crc) const override;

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
	BulletClass * OPENYR_FASTCALL CreateBullet(AbstractClass * target, TechnoClass * owner, int damage, WarheadTypeClass * warhead,
		int speed, bool bright);

	// The spawn delay after scaling by the firer's ROF multipliers.
	void SetScaledSpawnDelay(int delay);

	bool Airburst = false;        // +0x294  goes off in the air over its target
	bool Floater = false;         // +0x295  falls under the floater gravity
	bool SubjectToCliffs = false; // +0x296  stopped by a cliff face in its path
	bool SubjectToElevation = false; // +0x297  higher ground adds range
	bool SubjectToWalls = false;  // +0x298  stopped by a wall in its path
	bool VeryHigh = false;        // +0x299
	bool Shadow = false;          // +0x29A
	bool Arcing = false;          // +0x29B  thrown in an arc
	bool Dropping = false;        // +0x29C  YRpp's name: dropped (TechnoClass::Fire starts it at the firer's coordinates, not its FLH)
	bool Level = false;           // +0x29D  flies level; goes off over anything but water
	bool Inviso = false;          // +0x29E  never flies: it is at its target at once
	bool Proximity = false;       // +0x29F
	bool Ranged = false;          // +0x2A0
	bool NoRotate = false;        // +0x2A1  YRpp's name: set for Rotates=no (BulletClass::GetAnimFrame)
	bool Inaccurate = false;      // +0x2A2  YRpp's name; the shot lands off its target (BallisticScatter)
	bool FlakScatter = false;     // +0x2A3  an Inviso shot lands off its target, farther the longer the shot
	bool AA = false;          // +0x2A4  may be fired at aircraft
	bool AG = false;          // +0x2A5  may be fired at ground targets
	bool Degenerates = false; // +0x2A6
	bool Bouncy = false;      // +0x2A7
	bool AnimPalette = false; // +0x2A8
	bool FirersPalette = false; // +0x2A9  drawn in the firer's house color
	int Cluster = 0;          // +0x2AC  how many times it goes off
	WeaponTypeClass * AirburstWeapon = nullptr; // +0x2B0
	WeaponTypeClass * ShrapnelWeapon = nullptr; // +0x2B4
	int ShrapnelCount = 0;    // +0x2B8
	int DetonationAltitude = 0; // +0x2BC
	bool Vertical = false;    // +0x2C0  YRpp's name: flies straight up first (TechnoClass::Fire)
	double Elasticity = 0.0;  // +0x2C8
	int Acceleration = 0;     // +0x2D0
	int Color = 0;            // +0x2D4  a ColorScheme index (ReadColorString; YRpp types it as a pointer)
	AnimTypeClass * Trailer = nullptr; // +0x2D8  the animation left along the flight
	int ROT = 0;              // +0x2DC  the turn rate of a homing projectile, 0 for one that flies straight
	int CourseLockDuration = 0; // +0x2E0
	int SpawnDelay = 0;       // +0x2E4
	int ScaledSpawnDelay = 0; // +0x2E8
	bool Scalable = false;    // +0x2EC  YRpp's name: the projectile is drawn scaled (BulletClass::InitScalable)
	int Arm = 0;              // +0x2F0  frames before the projectile may go off
	unsigned char AnimLow = 0;  // +0x2F4  YRpp's name; either one set: the shape frame is AnimFrame
	unsigned char AnimHigh = 0; // +0x2F5
	unsigned char AnimRate = 0; // +0x2F6  frames a shape frame is shown for
	bool Flat = false;        // +0x2F7  drawn in the Surface layer
};
