#pragma once

#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

// An aircraft type ([AircraftTypes] in rulesmd.ini, YRpp
// AircraftTypeClass.h): a TechnoTypeClass followed by the flight keys. The
// default constructor is the loading path (see AbstractTypeClass()).
class AircraftTypeClass : public TechnoTypeClass
{
public:
	// The loading path and the tests: the fields as declared below.
	AircraftTypeClass() = default;

	// The destructor (slot 8, the deleting variant): the expired pointer
	// is announced (AbstractClass::AnnounceExpiredPointer, removed), the
	// type leaves Array, then TechnoTypeClass's part goes. A test that lets
	// an aircraft type die installs rules first (tests/w12a_typerules.h):
	// the announcement tells RulesClass::Instance, read unchecked.
	~AircraftTypeClass() override;

	// (?) What the executable's no-init constructor (0x41C9F0) does:
	// TechnoTypeClass's (0x711840), then the four vtable words.
	// The C++ object is made by its own constructor first.
	void ConstructNoInit();

	// A new type named `id` (moves as Winged, SpeedType 4): no array
	// index yet, every flag cleared, SpawnDelay 3; a new unique id; listed
	// in Array, ArrayIndex then the first place it is listed at (-1 when
	// the vector could not take it). Parasiteable and ConsideredAircraft
	// are set, MoveToShroud, the three immunities, Organic and Bunkerable
	// cleared; RotCount 32.
	explicit AircraftTypeClass(char const * id);

	// The type named `name` (compared without case), made when there is
	// none; null for "<none>" and "none" (either case) and a failed
	// allocation. YRpp's FindOrAllocate.
	static AircraftTypeClass * FindOrAllocate(char const * name);

	// (?) Loads the two rotor shapes, LROTOR.SHP and RROTOR.SHP, from the
	// mix files (MixFileClass::Retrieve, not as shapes) into LeftRotor and
	// RightRotor. Named by behavior (the one-time loader at 0x531680
	// calls it).
	static void Load_Rotors();

	// gamemd 0x41CFB0 AircraftTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::AircraftType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0xE10).
	// gamemd 0x41CFC0 AircraftTypeClass::Size() const
	int Size() const override { return 0xE10; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 6 (+0x18): TechnoTypeClass's part; a failure is the answer,
	// anything else 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): TechnoTypeClass's part (whose failure is the
	// answer), its no-init constructor, Trailer handed to the swizzle
	// manager, the voxel and the image loaded. 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: TechnoTypeClass's image and the aircraft's own
	// fields at their offsets (see AbstractClass::Pack_Image); Trailer
	// travels as its id, which Load swizzles.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 25 (+0x64): TechnoTypeClass's part (false when it fails; the
	// reader's current section forgotten first), then Landable,
	// AirportBound, Fighter and Carryall of the type's section, Rotors,
	// CustomRotor, Trailer (an animation by name, kept without a value) and
	// SpawnDelay of the art INI's image section, FlyBy and FlyBack of the
	// type's. True.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 16 (+0x40).
	// gamemd 0x41CFD0 AircraftTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 32 (+0x80): aircraft are not placed through their type (xor al,
	// al; ret 8).
	// gamemd 0x41CBE0 AircraftTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override { (void)mapCoords; (void)owner; return false; }

	// Slot 36 (+0x90): one cell and the terminator, a static of this class's
	// own (0x889F20 in the executable, made on the first call).
	CellStruct * GetFoundationData(bool includeBib) const override;

	// Slot 13 (+0x34): TechnoTypeClass's part, then Rotors, CustomRotor,
	// Landable, AirportBound and Fighter (one byte each) and ArrayIndex.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 31 (+0x7C): one cell wide and long, two of the heights at
	// 0x889F58 (a constant of this file computed at start-up) high.
	CoordStruct * Dimension2(CoordStruct * result) const override;

	// Slot 35 (+0x8C): a new aircraft of the type for `owner`
	// (operator new(0x6D8), AircraftClass(type, owner)); null when the
	// allocation fails (GameNew).
	ObjectClass * CreateObject(HouseClass * owner) override;

	// Slots 40 and 41 (+0xA0, +0xA4): aircraft are neither sent along
	// waypoints nor ordered to attack-move (xor al, al; ret).
	// gamemd 0x41CB50 AircraftTypeClass::CanUseWaypoint() const
	bool CanUseWaypoint() const override { return false; }
	// gamemd 0x41CB60 AircraftTypeClass::CanAttackMove() const
	bool CanAttackMove() const override { return false; }

	// The index in Array of the type whose ID is `name` (compared without
	// case), or -1; a null name answers -1.
	static int FindIndex(char const * name);

	// YRpp's names.
	int ArrayIndex = -1;              // +0xDF8
	bool Carryall = false;            // +0xDFC  picks up a vehicle and carries it (as its passenger)
	AnimTypeClass * Trailer = nullptr; // +0xE00
	int SpawnDelay = 3;               // +0xE04  the constructor's 3
	bool Rotors = false;              // +0xE08
	bool CustomRotor = false;         // +0xE09
	bool Landable = false;            // +0xE0A
	bool FlyBy = false;               // +0xE0B
	bool FlyBack = false;             // +0xE0C
	// AirportBound=: the aircraft needs a free dock on an airport, so the
	// house counts its docks against the aircraft it has and is making
	// (HouseClass::IsAtBuildLimit (?), 0x50B370's caller).
	bool AirportBound = false;        // +0xE0D
	bool Fighter = false;             // +0xE0E  fires in any direction (IFlyControl::Is_Fighter)

	// All aircraft types: the DynamicVectorClass<AircraftTypeClass*> at
	// 0xA8B218.
	static DynamicVectorClass<AircraftTypeClass *> Array; // 0xA8B218

	// The rotor shapes Load_Rotors loads (null until then).
	static void * LeftRotor;  // 0x889F5C
	static void * RightRotor; // 0x889F60
};
