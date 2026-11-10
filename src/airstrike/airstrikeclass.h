#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"

class AircraftTypeClass;
class FootClass;
class ObjectClass;
class TechnoClass;

// An air strike a unit can call (Boris): the team of aircraft, when it may
// fly again and what it is aimed at. 0x60 bytes; vtable 0x7E29A8 (24 slots,
// AbstractClass's). Names and offsets from YRpp's AirstrikeClass.h. The
// constructor, the destructor, ClearTarget and the small slots are converted
// and ResetTarget too (MERGE: StartMission 0x41D830, InvalidatePointer
// 0x41D540, Load/Save).
class AirstrikeClass : public AbstractClass
{
public:
	// AirstrikeClass::Array at 0x889FB8: every air strike, in creation order.
	static DynamicVectorClass<AirstrikeClass *> Array;

	// The air strike of `owner`, with the teams and recharge times of its
	// type; appended to Array. Quirk kept: the two team-type indices, the two
	// unknown words and TeamDissolveFrame are not set by the executable
	// (heap garbage there); they start at 0 here.
	explicit AirstrikeClass(TechnoClass * owner);

	// Takes the air strike out of Array.
	~AirstrikeClass() override;

	// Slot 3 (+0x0C), IPersist.
	long GetClassID(ClassID * id) const override;

	// Slot 11 (+0x2C).
	// gamemd 0x41DD40 AirstrikeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Airstrike; }

	// Slot 12 (+0x30).
	// gamemd 0x41DD30 AirstrikeClass::Size() const
	int Size() const override { return 0x60; }

	// Slot 13 (+0x34): nothing of its own goes into the checksum.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 23 (+0x5C): a bare `ret`; an air strike has no per-frame logic.
	// gamemd 0x41DC50 AirstrikeClass::Update()
	void Update() override {}

	// Calls the aircraft off: every aircraft of the flight (at most 101 of
	// the list FirstObject starts) is sent on Mission::Retreat with no
	// target and no destination, and when one of them has run out of
	// ammunition all of them lose theirs. A building target that shows this
	// air strike's marker is handed to another air strike still aimed at it
	// (the last one in Array), or loses the marker and is redrawn. Nothing
	// happens while the game is not active (Game::IsActive).
	void ClearTarget();

	// Aims the flight at `target` (null: at nothing). A flight whose
	// aircraft do not all carry the first one's Ammo is called off instead
	// (ClearTarget). Otherwise a building that was the target loses the
	// marker, has its airstrike timer stopped and is redrawn; a building
	// that becomes the target gets this air strike as its marker, a timer
	// of 100000 frames and a redraw; and of the first
	// EliteAirstrikeTeamTypeIndex (+0x30) aircraft of the flight each one
	// that has ammunition is given the target and Mission::Attack, which
	// also sets unknown_bool_3D.
	void ResetTarget(ObjectClass * target);

	int AirstrikeTeam = 0;                   // +0x24  the type's AirstrikeTeam=
	int EliteAirstrikeTeam = 0;              // +0x28
	int AirstrikeTeamTypeIndex = 0;          // +0x2C
	int EliteAirstrikeTeamTypeIndex = 0;     // +0x30  YRpp's name; ResetTarget reads it as the number of aircraft to send
	int unknown_34 = 0;                      // +0x34  YRpp: unknown_34
	int unknown_38 = 0;                      // +0x38  YRpp: unknown_38
	bool IsOnMission = false;                // +0x3C  the aircraft are on their way
	bool unknown_bool_3D = false;            // +0x3D  YRpp: unknown_bool_3D; ClearTarget clears it
	int TeamDissolveFrame = 0;               // +0x40
	int AirstrikeRechargeTime = 0;           // +0x44
	int EliteAirstrikeRechargeTime = 0;      // +0x48
	TechnoClass * Owner = nullptr;           // +0x4C  the unit that calls the strike
	ObjectClass * Target = nullptr;          // +0x50
	AircraftTypeClass * AirstrikeTeamType = nullptr;       // +0x54
	AircraftTypeClass * EliteAirstrikeTeamType = nullptr;  // +0x58
	FootClass * FirstObject = nullptr;       // +0x5C  the flight, threaded through FootClass::NextTeamMember
};
