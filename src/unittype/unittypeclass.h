#pragma once

#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

enum class LandType : int; // cell/cellclass.h

// A vehicle type ([VehicleTypes] in rulesmd.ini, YRpp UnitTypeClass.h): a
// TechnoTypeClass followed by the vehicle keys (vtable 0x7F6218, 48 slots).
// The default constructor is the loading path (see AbstractTypeClass()).
class UnitTypeClass : public TechnoTypeClass
{
public:
	UnitTypeClass() = default;

	// The INI constructor: TechnoTypeClass's with no speed type (-1), the
	// vehicle fields set (the values the field comments name), a new id
	// (Create_ID), RotCount 32, the type appended to Array and ArrayIndex
	// its place there; then the FiringSyncFrame and BurstDelay words -1,
	// and of TechnoTypeClass's fields ImmuneToPsionics,
	// ImmuneToPsionicWeapons, ImmuneToPoison, Organic and
	// ConsideredAircraft cleared, Parasiteable and Bunkerable set.
	explicit UnitTypeClass(char const * id);

	// The destructor (slot 8, the deleting variant): the expired pointer
	// is announced (AbstractClass::AnnounceExpiredPointer, removed), the
	// type leaves Array, then TechnoTypeClass's part goes. A test that lets
	// a unit type die installs rules first (tests/w12a_typerules.h): the
	// announcement tells RulesClass::Instance, read unchecked.
	~UnitTypeClass() override;

	// (?) The loading constructor's body (0x7472C0, YRpp's noinit_t; Load
	// has it in line): TechnoTypeClass's (0x711840), then the four vtable
	// words (the language's). Named by behavior.
	void ConstructNoInit();

	// Slot 3 (+0x0C), IPersist: the class id
	// {DCBD42EA-0546-11D2-ACA4-006008055BB5}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 6 (+0x18): TechnoTypeClass's part; a failure is the answer,
	// anything else 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): TechnoTypeClass's part (whose failure is the
	// answer), its no-init constructor, the voxel and the image loaded;
	// a type that had an AltImage gets the shape AltImageFile names with
	// ".SHP" (the image's pointer only says there was one). 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: TechnoTypeClass's image and the unit type's own
	// fields at their offsets; AltImage travels as an id, which Load reads
	// before it fetches the shape again.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 25 (+0x64): the vehicle's keys after TechnoTypeClass's
	// (ini->Reset first; TechnoTypeClass's false is the answer). From the
	// type's section: CrateGoodie, DeployToFire, IsSimpleDeployer,
	// Harvester, Weeder; SpeedType (an unset -1 first becomes Track for a
	// Crusher, else Wheel); IsTilter, CarriesCrate; HasTurret set to
	// !Turret; TooBigToFitUnderBridge, HalfDamageSmokeLocation;
	// unknown_int_398 15, 10 for a harvester or weeder. From the image's
	// section in the art INI: UseTurretShadow, WalkFrames, FiringFrames.
	// Passive, MovementRestrictedTo, CanBeach, the visceroid flags,
	// NonVehicle; the art's frame keys, each unset start frame worked out
	// from the counts first (see the body); FiringSyncFrame0/1 (art),
	// BurstDelay0..3, AltImage (its shape fetched again, with ".SHP"); for
	// the type named FV the 17 <name>TurretIndex / <name>TurretWeapon
	// pairs (SetTurretWeapon). True. The argument is a CCINIClass in the
	// executable.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 27 (+0x6C), YRpp vt_entry_6C: `source`, raised to the ground
	// under it when it is below (MapClass::GetZPos).
	CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const override;

	// Slot 32 (+0x80), YRpp SpawnAtMapCoords: a new vehicle of this type
	// for `owner` (operator new, the UnitClass constructor 0x7353C0) put on
	// the map at the centre of `cell` (slot 54, Unlimbo) facing a random
	// direction (one of the eight, the scenario's generator); what Unlimbo
	// answers. False when nothing was made (GameNew, runtime/gamenew.h).
	bool SpawnAtMapCoords(CellStruct * cell, HouseClass * owner) override;

	// The index in Array of the type named `name` (case-insensitive), -1
	// for none or a null name. A __fastcall static in the executable.
	static int FindIndex(char const * name);

	// The type named `name` (case-insensitive) from Array, made with the
	// INI constructor when there is none; null for "<none>" or "none"
	// (either case) and a failed allocation. YRpp's FindOrAllocate. The
	// name is not checked for null (the original hands it to _stricmp).
	static UnitTypeClass * FindOrAllocate(char const * name);

	// gamemd 0x748170 UnitTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::UnitType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0xE78). The name hides
	// TechnoTypeClass's Size field (the room a passenger takes): through a
	// UnitTypeClass that field is spelled TechnoTypeClass::Size.
	// gamemd 0x748160 UnitTypeClass::Size() const
	int Size() const override { return 0xE78; }

	// Slot 35 (+0x8C): a new vehicle of this type for `owner` (operator
	// new and the UnitClass constructor 0x7353C0); null when the
	// allocation fails (GameNew, runtime/gamenew.h).
	ObjectClass * CreateObject(HouseClass * owner) override;

	// Slot 16 (+0x40): mov eax, [ecx+0xDF8].
	// gamemd 0x748180 UnitTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 30 (+0x78), YRpp vt_entry_78: the type's extent in pixels for
	// redrawing: three quarters of MaxDimension each way, at most 60.
	CoordStruct * vt_entry_78(CoordStruct * result) const override;

	// Slot 31 (+0x7C): one cell wide and long, two levels high, the level
	// height read from the class's own copy (0xB1D138).
	CoordStruct * Dimension2(CoordStruct * result) const override;

	// (?) 0x747600, no caller: `source` copied to `result`, which is
	// answered; the type and `unused` are not read (ECX and the middle
	// stack word). Named by behavior.
	Point2D * CopyPoint(Point2D * result, int unused, Point2D const & source) const;

	// Slot 45 (+0xB4): the same body as TechnoTypeClass's, [General]
	// RepairStep.
	int GetRepairStep() const override;

	// Slot 13 (+0x34): TechnoTypeClass's sum (0x7171A0), then
	// MovementRestrictedTo, Passive, CrateGoodie, Harvester, Weeder,
	// unknown_E10, HasTurret, IsTilter, IsSimpleDeployer (in that order:
	// +0xE14 before +0xE13) and UseTurretShadow. DeployToFire is left out.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slots 40 and 41 (+0xA0, +0xA4): the class's own vtable entries are
	// five-byte jumps to TechnoTypeClass's bodies (0x711E80, 0x711E90).
	// gamemd 0x7473C0 UnitTypeClass::CanUseWaypoint() const (?)
	bool CanUseWaypoint() const override { return TechnoTypeClass::CanUseWaypoint(); }
	// gamemd 0x7473D0 UnitTypeClass::CanAttackMove() const (?)
	bool CanAttackMove() const override { return TechnoTypeClass::CanAttackMove(); }

	// The fields, YRpp's names and order (0xE78 bytes in all). The INI
	// constructor (0x7470D0) gives the values in the comments; the default
	// constructor, the loading path and the tests' one, leaves the
	// defaults below.
	int ArrayIndex = -1;                    // +0xDF8  index in UnitTypeClass::Array
	LandType MovementRestrictedTo = static_cast<LandType>(-1); // +0xDFC  -1: none
	CoordStruct HalfDamageSmokeLocation{};  // +0xE00
	bool Passive = false;                   // +0xE0C  never picks a fight (AStarClass reads it)
	bool CrateGoodie = false;               // +0xE0D
	bool Harvester = false;                 // +0xE0E
	bool Weeder = false;                    // +0xE0F
	bool unknown_E10 = false;               // +0xE10  YRpp's name; UpdateFiring reads it
	bool HasTurret = false;                 // +0xE11  YRpp's name; LoadFromINI sets it to !Turret (+0xCA1)
	bool DeployToFire = false;              // +0xE12  the unit fires only deployed
	bool IsSimpleDeployer = false;          // +0xE13
	bool IsTilter = false;                  // +0xE14  the INI constructor's value is true
	bool UseTurretShadow = false;           // +0xE15
	bool TooBigToFitUnderBridge = false;    // +0xE16
	bool CanBeach = false;                  // +0xE17
	bool SmallVisceroid = false;            // +0xE18
	bool LargeVisceroid = false;            // +0xE19
	bool CarriesCrate = false;              // +0xE1A
	bool NonVehicle = false;                // +0xE1B
	int StandingFrames = 0;                 // +0xE1C
	int DeathFrames = 0;                    // +0xE20
	int DeathFrameRate = 0;                 // +0xE24  the INI constructor's value is 1
	int StartStandFrame = -1;               // +0xE28
	int StartWalkFrame = -1;                // +0xE2C
	int StartFiringFrame = -1;              // +0xE30
	int StartDeathFrame = -1;               // +0xE34
	int MaxDeathCounter = -1;               // +0xE38
	int Facings = 0;                        // +0xE3C  the INI constructor's value is 8
	int FiringSyncFrame[2] = {};            // +0xE40  YRpp FiringSyncFrame0 / FiringSyncFrame1: the frame the first two shots of a burst fire on (-1: any)
	int BurstDelay[4] = {};                 // +0xE48  YRpp BurstDelay0..3 (-1: the weapon's own)
	SHPStruct * AltImage = nullptr;         // +0xE58
	char WalkFrames = 0;                    // +0xE5C  the INI constructor's value is 12
	char FiringFrames = 0;                  // +0xE5D
	char AltImageFile[0x19] = {};           // +0xE5E

	// All vehicle types: the DynamicVectorClass<UnitTypeClass*> at 0xA83CE0.
	static DynamicVectorClass<UnitTypeClass *> Array; // 0xA83CE0
};
