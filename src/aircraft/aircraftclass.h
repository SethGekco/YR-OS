#pragma once

#include "foot/footclass.h"

class AircraftTypeClass;

// An aircraft (YRpp AircraftClass.h): a FootClass (0x6C0 bytes) followed by
// the flight state. Only the type and the flags the converted slots read
// are declared (MERGE: AircraftClass vtable and fields; the vtable at
// 0x7E22A4 has FootClass's 341 slots). Of the mission slots AircraftClass
// overrides, NextMission (0x41B870) and ReadyToNextMission (0x41B5E0) are
// converted; QueueMission (0x41BA90) and ForceMission (0x41B9F0) are still
// pure here (docs/PLAN.md, wave 4a).
class AircraftClass : public FootClass
{
public:
	// 0x41C180: mov eax, 2.
	// gamemd 0x41C180 AircraftClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Aircraft; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x6D8).
	// gamemd 0x41C170 AircraftClass::Size() const
	int Size() const override { return 0x6D8; }

	// Slot 0 (+0x00), IUnknown: AbstractClass's answer when that succeeds;
	// otherwise the object for IFlyControl (the interface at +0x6C0; the
	// same object here) with one more reference. Quirk kept: any other id
	// the base refused still counts a reference and answers 0 (S_OK) with
	// `*out` null. Without `out` the original writes through null when
	// asked for IFlyControl; E_POINTER here, and the quirk's counted S_OK
	// for the other ids.
	long QueryInterface(ClassID const & interfaceId, void ** out) override;

	// Slots 1 and 2 (+0x04, +0x08), IUnknown: AircraftClass's own entries
	// forward to AbstractClass's (which count nothing and answer 1).
	unsigned long AddRef() override;
	unsigned long Release() override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 101 (+0x194). Pure: AircraftClass's body (0x4190B0, 1,147
	// bytes) is not converted.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override = 0;

	// Slot 30 (+0x78): AircraftClass's own copy of FootClass's body, the
	// locomotor's layer; Ground without a locomotor, where the original
	// raises a COM error.
	Layer InWhichLayer() const override;

	// Slot 32 (+0x80): a jump through slot 20: an aircraft is "strange"
	// while it rests on the ground.
	// gamemd 0x41B910 AircraftClass::IsStrange() const
	bool IsStrange() const override { return IsOnFloor(); }

	// Slot 34 (+0x88). 0x41C200 is vtable-only: mov eax, [ecx+0x6C4].
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90). 0x41C1D0 is vtable-only: the type's UIName.
	WideChar const * GetUIName() const override;

	// Slots 122 and 124 (+0x1E8, +0x1F0): see above.
	void QueueMission(Mission mission, bool start) override = 0;
	void ForceMission(Mission mission) override = 0;

	// Slot 123 (+0x1EC): starting the queued mission drops the lock, except
	// on a spy plane's approach; then MissionClass's body.
	bool NextMission() override;

	// Slot 128 (+0x200): never during Sticky or Rescue, and a locked
	// aircraft only on a spy plane's approach; otherwise the flag at +0x6D4
	// answers (YRpp names it IsCarryallNotLanding).
	bool ReadyToNextMission() const override;

	// Slot 93 (+0x174): when the current mission's control allows
	// scattering, the aircraft enters idle mode (slot 289); the three
	// arguments are not read.
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override;

	// Slots 170 and 194 (+0x2A8, +0x308): both answer the secondary facing
	// (the body's facing in flight), two identical bodies.
	DirStruct * TurretFacing(DirStruct * buffer) const override;
	DirStruct * GetRealFacing(DirStruct * buffer) const override;

	// Slot 228 (+0x390): a lone ret; an aircraft's ammunition is not spent
	// here (TechnoClass's body takes one round).
	// gamemd 0x41B900 AircraftClass::DecreaseAmmo()
	void DecreaseAmmo() override {}

	// Slot 268 (+0x430): the flag at +0x6D5 (YRpp names it
	// IsReturningFromAttackRun; TechnoClass's body is 0x705D50).
	// gamemd 0x41B9E0 AircraftClass::IsNotWarpingIn() const
	bool IsNotWarpingIn() const override { return IsReturningFromAttackRun; }

	// Slot 54 (+0xD8): FootClass's Unlimbo at `coords` with the height
	// replaced (not for a MissileSpawn type): the ground's height there
	// for an aircraft that is not Spawned and is put inside the usable
	// map, else the ground's height plus the type's flight level (type
	// slot 47). When that worked: Spawned is set unless the type is
	// Selectable and Landable and its weapon 0 is missing or not a
	// Camera; HasPassengers is set when it carries someone; the
	// SecondaryFacing is turned to `facing` at once; the body animation
	// starts at stage 0 stepping every frame; and the speed is full
	// (slot 337) when the aircraft is exactly at its flight level (slot
	// 114), else zero.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 53 (+0xD4): AircraftClass's vtable names FootClass's body
	// (0x4DB260) itself.
	bool Limbo() override { return FootClass::Limbo(); }

	// Slot 91 (+0x16C). Pure: AircraftClass's body (0x4165C0) is not
	// converted.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override = 0;

	// The loading path and the tests: a FootClass without owner or type,
	// the flags below as declared.
	AircraftClass() = default;

	// An aircraft of `type` for `owner` (either may be null): five
	// paradrops left, IsCarryallNotLanding and IsReturningFromAttackRun
	// set; a new unique id; a locomotor of the type's class is made
	// (what the holder held is released first) and linked to the
	// aircraft; Init (below); listed in Array; entered in TargetIndex
	// under its id.
	AircraftClass(AircraftTypeClass * type, HouseClass * owner);

	// Slot 9 (+0x24): TechnoClass's Init; then, with a type: an aircraft
	// of one of the owner's country's VeteranAircraft types starts as a
	// veteran; both facings turn at the type's ROT and the second looks
	// where the first does; the aircraft is put at the type's flight
	// level (slot 115); Ammo is the type's InitialAmmo (its Ammo when
	// that is -1); Health and EstimatedHealth are its Strength. Last the
	// owner counts the aircraft (HouseClass::AddTracking).
	void Init() override;

	// (?) [AudioVisual] PoseDir of the rules: the facing an aircraft takes
	// on its pad (BuildingClass code asks through this). A free function
	// among AircraftClass's in the executable; named by behavior.
	static int GetPoseDir();

	// All aircraft: the DynamicVectorClass<AircraftClass*> at 0xA8E390
	// (the generated AircraftClass_Array of game/initialvalues.h).
	static DynamicVectorClass<AircraftClass *> & Array;

	AircraftTypeClass * Type = nullptr;      // +0x6C4
	bool ShouldLoseAmmo = false;             // +0x6C8
	bool HasPassengers = false;              // +0x6C9  set by Unlimbo for an aircraft that carries someone (YRpp: parachutes)
	bool IsKamikaze = false;                 // +0x6CA  crashing into its target (Kamikaze::Add sets it)
	BuildingClass * DockNowHeadingTo = nullptr; // +0x6CC
	bool unknown_bool_6D0 = false;           // +0x6D0  YRpp's name
	bool unknown_bool_6D1 = false;           // +0x6D1  YRpp's name
	bool IsLocked = false;                   // +0x6D2
	signed char NumParadropsLeft = 0;        // +0x6D3  the constructor sets 5
	bool IsCarryallNotLanding = false;       // +0x6D4  the constructor sets it
	bool IsReturningFromAttackRun = false;   // +0x6D5  the constructor sets it
};
