#pragma once

#include "runtime/structures.h"

#include "abstracttype/abstracttypeclass.h"

class AnimTypeClass;
class BulletTypeClass;
class ParticleSystemTypeClass;
class WarheadTypeClass;

// A weapon's rules ([Weapons] in rulesmd.ini): an AbstractTypeClass
// followed by the weapon keys. Only the fields the converted methods read
// are declared; names from YRpp's WeaponTypeClass.h. The INI constructor
// (0x771C70) is converted; the member initializers are the default
// constructor's (the loading path, see AbstractTypeClass(), and the
// tests'), not the INI constructor's.
class WeaponTypeClass : public AbstractTypeClass
{
public:
	WeaponTypeClass() = default;

	// The INI constructor: AbstractTypeClass's part named `id`, every key
	// at its default (one shot a salvo, DecloakToFire, RevealOnFire,
	// FireWhileMoving, FireInTransport, a 10-frame laser), then the type
	// joins Array.
	explicit WeaponTypeClass(char const * id);

	// The type named `name` (case ignored), made when there is none; null
	// for "<none>" or "none" (either case) and a failed allocation. YRpp's
	// FindOrAllocate.
	static WeaponTypeClass * FindOrAllocate(char const * name);

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x7730D0 WeaponTypeClass::Size() const
	int Size() const override { return 0x160; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): Report and DownReport emptied, then
	// AbstractClass::Internal_Load (whose failure is the answer); the UI
	// name resolved again (the no-init constructor); Anim, Report and
	// DownReport made again and read back (see SavedLists::Reader: no
	// read's answer is looked at); Warhead, Projectile,
	// AttachedParticleSystem, AssaultAnim, OccupantAnim, OpenToppedAnim and
	// the muzzle animations handed to the swizzle manager. 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// The loading constructor (YRpp's noinit_t), run in place by Load:
	// AbstractTypeClass's (0x410960, UIName resolved again), then the
	// vtables of Report and DownReport (TypeList<int>, 0x7E4DD8) and Anim
	// (0x7EB6D4), and the four vtable words: the language's part here.
	void ConstructNoInit();

	// Slot 6 (+0x18): AbstractClass::Internal_Save (whose failure is the
	// answer), then Anim, Report and DownReport, each its count and 4
	// bytes per entry, the write answers not looked at. 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// The saved image of the fields from +0x98 (see
	// AbstractClass::Pack_Image): the pointers as their 32-bit ids, the
	// lists and gaps zero.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// The destructor (slot 8, the deleting variant): the expired pointer
	// is announced (AbstractClass::AnnounceExpiredPointer, `removed`), the
	// projectile and the warhead are cleared, the type leaves Array, then
	// the member lists and AbstractTypeClass's part go.
	~WeaponTypeClass() override;

	// gamemd 0x7730E0 WeaponTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::WeaponType; }

	// Slot 25 (+0x64): the weapon's section (its ID). Not
	// AbstractTypeClass's (Name and UIName are not read): the INI's section
	// cache is reset and the section must exist (false without it). Every
	// key reads with the field as its default, in the executable's order:
	// the flags and numbers; Speed as a percentage in 256ths
	// (ReadPercent256: 0 .. 100 kept, then times 256 / 100, at most 255),
	// Range and MinimumRange in cells as leptons (ReadLeptons); the sound
	// lists Report and DownReport (ReadSoundList, the list the default);
	// Anim, a comma-separated list of animation types (FindOrAllocate,
	// "none" passed over) that replaces the list when there is a value;
	// the three single animations, the laser colours (Read3Bytes), the
	// laser's duration (an integer kept as a byte) and the rest of the
	// flags; AttachedParticleSystem (19 characters at most: found or made
	// by ParticleSystemTypeClass::FindIndexOrAllocate, kept without a
	// value); Warhead and Projectile (FindOrAllocate, kept without a
	// value). True.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 13 (+0x34): AbstractTypeClass's part, then the keys that decide
	// the game (the projectile and the warhead by their ids, the sound and
	// animation lists by their counts) in the executable's order.
	void ComputeCRC(CRCEngine & crc) const override;

	// Every weapon type (YRpp: WeaponTypeClass::Array), the
	// DynamicVectorClass<WeaponTypeClass *> at 0x887568, bound to the
	// generated global.
	static DynamicVectorClass<WeaponTypeClass *> & Array; // 0x887568

	// (?) The index in Array of the weapon type whose ID is `name`
	// (compared without case), -1 for none. A __fastcall static in the
	// executable (the name in ECX). Named by behavior; YRpp's FindIndex.
	static int FindIndex(char const * name);

	// The kinds of target the projectile allows, as YRpp ThreatType bits:
	// Air (0x4) when it is AA, Infantry | Vehicles | Buildings | Fakes
	// (0xB8) when it is AG.
	unsigned AllowedThreats() const;

	// (?) Whether the weapon breaks walls: it has a warhead and the
	// warhead's Wall is set. Named by behavior (InfantryClass's 0x51BF90
	// asks it).
	bool IsWallDestroyer() const;

	// An arcing weapon (a projectile that does not home in, ROT 0) gets the
	// speed it needs to cover its Range under [AudioVisual] Gravity, or
	// under the floater gravity for a Floater projectile
	// (Ballistics::SpeedForRange). Nothing without a projectile.
	void CalculateSpeed();

	// (?) The speed a shot of this weapon flies at over `range`: for an
	// arcing projectile (ROT 0) the speed it needs for that range under
	// [AudioVisual] Gravity, or the floater gravity for a Floater
	// (Ballistics::SpeedForRange), else the weapon's Speed. TechnoClass::Fire
	// asks it with the distance to the target. Named by behavior.
	int GetSpeed(int range) const;

	int AmbientDamage = 0;                 // +0x98
	int Burst = 0;                         // +0x9C   shots per salvo
	BulletTypeClass * Projectile = nullptr; // +0xA0
	int Damage = 0;                        // +0xA4
	int Speed = 0;                         // +0xA8   leptons per frame; an arcing projectile's is worked out (CalculateSpeed)
	WarheadTypeClass * Warhead = nullptr;  // +0xAC
	int ROF = 0;                           // +0xB0   YRpp's name: frames between salvos
	int Range = 0;                         // +0xB4   in leptons (256 times the INI value); -512 (Range=-2) reaches everything
	int MinimumRange = 0;                  // +0xB8   in leptons; 0 is none
	DynamicVectorClass<int> Report;        // +0xBC   YRpp TypeList<int>: the firing sounds (Items +0xC0, Count +0xCC)
	DynamicVectorClass<int> DownReport;    // +0xD8   YRpp TypeList<int>: the sounds of a shot downwards (Count +0xE8)
	DynamicVectorClass<AnimTypeClass *> Anim; // +0xF4  YRpp TypeList: the muzzle animations by facing (Count +0x104)
	AnimTypeClass * OccupantAnim = nullptr; // +0x110  YRpp's name: the muzzle animation of a shot from a garrisoned building
	AnimTypeClass * AssaultAnim = nullptr; // +0x114  YRpp's name: the animation an assaulting occupant's weapon shows
	AnimTypeClass * OpenToppedAnim = nullptr; // +0x118  YRpp's name: the muzzle animation of a shot from an open-topped transport
	ParticleSystemTypeClass * AttachedParticleSystem = nullptr; // +0x11C  YRpp's name: a particle system started with each shot
	ColorStruct LaserInnerColor{};         // +0x120  a laser's colours (TechnoClass::CreateLaser)
	ColorStruct LaserOuterColor{};         // +0x123
	ColorStruct LaserOuterSpread{};        // +0x126
	bool UseFireParticles = false;         // +0x129  the weapon fires through the object's FireParticleSystem
	bool UseSparkParticles = false;        // +0x12A  ... through its SparkParticleSystem
	bool OmniFire = false;                 // +0x12B  the weapon fires whichever way the firer faces
	bool DistributedWeaponFire = false;    // +0x12C
	bool IsRailgun = false;                // +0x12D  ... through its RailgunParticleSystem
	bool Lobber = false;                   // +0x12E
	bool Bright = false;                   // +0x12F  YRpp's name: its projectiles are bright
	bool IsSonic = false;                  // +0x130  ... as the object's Wave
	bool Spawner = false;                  // +0x131  the weapon launches the object's spawns
	bool LimboLaunch = false;              // +0x132  YRpp's name: the firer itself becomes the projectile's payload
	bool DecloakToFire = false;            // +0x133
	bool CellRangefinding = false;         // +0x134  ranges are measured from the middle of the firer's cell
	bool FireOnce = false;                 // +0x135  YRpp's name: the firer drops its target after one shot
	bool NeverUse = false;                 // +0x136
	bool RevealOnFire = false;             // +0x137  YRpp's name: the shot reveals the firer around itself
	bool TerrainFire = false;              // +0x138  YRpp's name: the weapon can take a tree's or a rock's look (read at 0x772080)
	bool SabotageCursor = false;           // +0x139  YRpp's name
	bool MigAttackCursor = false;          // +0x13A  YRpp's name
	bool DisguiseFireOnly = false;         // +0x13B  YRpp's name
	int DisguiseFakeBlinkTime = 0;         // +0x13C  YRpp's name: frames a disguised firer shows through after a shot (read at 0x772080)
	bool InfiniteMindControl = false;      // +0x140
	bool FireWhileMoving = false;          // +0x141
	bool DrainWeapon = false;              // +0x142
	bool FireInTransport = false;          // +0x143  the weapon fires from an open-topped transport
	bool Suicide = false;                  // +0x144  YRpp's name: the firer dies as if it Explodes (TechnoClass::ReceiveDamage)
	bool TurboBoost = false;               // +0x145
	bool Supress = false;                  // +0x146  YRpp's spelling: the firer holds back near allied buildings (TechnoClass::ShouldSuppress)
	bool Camera = false;                   // +0x147  the weapon only looks (a spy plane's camera)
	bool Charges = false;                  // +0x148
	bool IsLaser = false;                  // +0x149
	bool DiskLaser = false;                // +0x14A  YRpp's name: fires a floating disc's laser (DiskLaserClass::Fire)
	bool IsLine = false;                   // +0x14B  YRpp's name
	bool IsBigLaser = false;               // +0x14C
	bool IsHouseColor = false;             // +0x14D  a laser in the owner's LaserColor
	char LaserDuration = 0;                // +0x14E  frames a laser shows
	bool IonSensitive = false;             // +0x14F  the weapon is offline during an ion storm
	bool AreaFire = false;                 // +0x150
	bool IsElectricBolt = false;           // +0x151  fires a tesla bolt (TechnoClass::FireEBolt)
	bool DrawBoltAsLaser = false;          // +0x152
	bool IsAlternateColor = false;         // +0x153  the bolt's other colours
	bool IsRadBeam = false;                // +0x154  fires a radiation beam (TechnoClass::FireRadBeam)
	bool IsRadEruption = false;            // +0x155  fires the rad eruption (TechnoClass::FireRadEruption)
	int RadLevel = 0;                      // +0x158
	bool IsMagBeam = false;                // +0x15C  a magnetron's beam
};
