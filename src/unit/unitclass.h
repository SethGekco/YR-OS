#pragma once

#include "foot/footclass.h"

class EBolt;
class UnitTypeClass;

// A vehicle (YRpp UnitClass.h): a FootClass (0x6C0 bytes) followed by the
// vehicle state. Only the fields the converted functions touch are declared,
// with their original offsets. The vtable (0x7F5C70, 344 slots) adds three
// drawing slots to FootClass's 341 (MERGE: UnitClass vtable and fields). A
// slot whose body is not converted is pure here (docs/PLAN.md, wave 4a).
class UnitClass : public FootClass
{
public:
	// 0x746E20: mov eax, 1.
	AbstractType WhatAmI() const override { return AbstractType::Unit; }

	// Slot 61 (+0xF4): clears the vehicle bit (0x20) of the cell under
	// `coords`: the bridge's when the position is at least the bridge
	// height over the ground, else the ground's.
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 60 (+0xF0): sets the vehicle bit (0x20) of the cell under
	// `coords`: the bridge's when the position is at least the bridge
	// height over the ground and the cell is a bridge head, else the
	// ground's.
	void MarkAllOccupationBits(CoordStruct const & coords) override;

	// Slots 303 and 304 (+0x4AC, +0x4B0): the class's own vtable entries
	// are five-byte jumps to TechnoClass's bodies (0x70F070, 0x70F090).
	// gamemd 0x746CB0 UnitClass::CanUseWaypoint() const (?)
	bool CanUseWaypoint() const override { return TechnoClass::CanUseWaypoint(); }
	// gamemd 0x746CC0 UnitClass::CanAttackOnTheMove() const (?)
	bool CanAttackOnTheMove() const override { return TechnoClass::CanAttackOnTheMove(); }

	// Slot 73 (+0x124). Pure: the Unit vtable holds FootClass's body
	// (0x4D3780), not converted.
	bool Mark(MarkType mark) override = 0;

	// Slot 101 (+0x194). Pure: UnitClass's body (0x737430, 1,826 bytes) is
	// not converted.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override = 0;

	// Slot 34 (+0x88). 0x741490 is vtable-only: mov eax, [ecx+0x6C4].
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90). Pure: UnitClass's body (0x746B20, 357 bytes) is not
	// converted.
	WideChar const * GetUIName() const override = 0;

	// Slot 128 (+0x200). Pure: 0x744270 (vtable-only) is not written.
	bool ReadyToNextMission() const override = 0;

	// Slot 310 (+0x4D8). Pure: 0x7464E0 (vtable-only) is not written.
	void RemoveGunner(FootClass * gunner) override = 0;

	// Gives the unit the flag of house `index` (capture the flag): false
	// when `index` is -1 or the unit already carries one. FlagRemove takes
	// it away again. Both redraw the unit.
	bool FlagAttach(int index);
	bool FlagRemove();

	// Starts the door transition toward "closed" over the type's
	// DeployTime (the transport's door, kept in TechnoClass::UnloadTimer).
	void APCCloseDoor();

	// Starts the door transition toward "open" over the type's
	// DeployTime, unless the locomotor is moving or the flag at +0x6AF
	// (FootClass) is set.
	void APCOpenDoor();

	// A vehicle on Guard whose position is outside the usable map while
	// it counts as in the playfield leaves the game: its team is marked
	// as leaving the map, it is stunned (slot 232) and destroyed (UnInit,
	// slot 62). True when that happened.
	bool UpdateEdgeOfWorld();

	// Slot 195 (+0x30C). The entry is a jump to TechnoClass's body.
	// gamemd 0x740EE0 UnitClass::GetCrew() const
	InfantryTypeClass * GetCrew() const override { return TechnoClass::GetCrew(); }

	// Whether the unit runs `target` over on its own: a crusher (by type
	// or by veteran ability 0x11) facing something crushable within
	// [General] Crush leptons, when its owner allows automatic crushing.
	bool ShouldCrashIt(TechnoClass * target);

	// All vehicles: the DynamicVectorClass<UnitClass*> at 0x8B4108 (Items
	// at 0x8B410C, Count at 0x8B4118), bound to the generated initial
	// value.
	static DynamicVectorClass<UnitClass *> & Array;

	UnitTypeClass * Type = nullptr;  // +0x6C4
	int FlagHouseIndex = -1;         // +0x6CC  the house whose flag it carries
	EBolt * ElectricBolt = nullptr;  // +0x6DC  the tesla bolt this unit owns
};
