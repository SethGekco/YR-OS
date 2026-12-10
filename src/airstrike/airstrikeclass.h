#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"

class AircraftTypeClass;
class FootClass;
class ObjectClass;
class TechnoClass;
struct IStream; // platform/com.h

// An air strike a unit can call (Boris): the team of aircraft, when it may
// fly again and what it is aimed at. 0x60 bytes; vtable 0x7E29A8 (24 slots,
// AbstractClass's). Names and offsets from YRpp's AirstrikeClass.h. Every
// function of the class is converted (wave 14b: the launch, the pointer
// clean-up and Load/Save).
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

	// The constructor the class factory (0x6C0890) uses for a saved game:
	// AbstractClass's, then the air strike appended to Array; Load reads
	// the fields over it. Quirk kept: the executable leaves the fields
	// unset; they start at 0 here.
	AirstrikeClass();

	// Takes the air strike out of Array.
	~AirstrikeClass() override;

	// (?) What the executable's no-init constructor (0x41D490) does:
	// AbstractClass's (0x4101C0), which sets the vtables only, then the four
	// vtable words: nothing.
	// The C++ object is made by its own constructor first.
	void ConstructNoInit();

	// Slot 3 (+0x0C), IPersist.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); on success the
	// owner, the target, the two aircraft types and the flight's first
	// aircraft are handed to the swizzle manager. Answers the read's result
	// either way.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save), its answer
	// passed on.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: the fields at +0x24 .. +0x5C for Internal_Save
	// and Internal_Load (AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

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

	// (?) Whether the flight may be sent at `target` now: when it is not
	// on its way and its recharge time (the elite one for an elite owner)
	// has run since TeamDissolveFrame, yes; otherwise only for a target
	// other than the current one.
	bool CanStrike(TechnoClass * target) const;

	// YRpp's name. A flight on its way is turned to `target` (ResetTarget)
	// unless it already aims there; otherwise the flight is sent (Launch).
	void StartMission(ObjectClass * target);

	// (?) Sends the flight: AirstrikeTeam aircraft of AirstrikeTeamType
	// (the elite ones for an elite owner) are made for the owner's house
	// at the target's cell, on Mission::Attack, with the first type of the
	// rules' SovParaDropInf as their passenger type (no passengers). The
	// number made goes into +0x2C and +0x30; with one or more, the first
	// one says AirstrikeAttackVoice, the target is taken, and a building
	// target gets this air strike as its marker, a 100000-frame timer, the
	// rules' LaserTargetColor as its added colour and a redraw.
	void Launch(ObjectClass * target);

	// YRpp's name. `object` is going away. While the game is not active
	// only the flight is looked after: the owner going takes the marker
	// off every aircraft of the flight, an aircraft of it going leaves the
	// flight. In the game: the owner going calls the flight off (the abort
	// sound for the player's own house when it was attacking), empties
	// it and forgets the target; an aircraft of the flight leaves it; a
	// dead building that shows this air strike's marker calls it off.
	void InvalidatePointer(AbstractClass * object);

	// (?) Takes `member` out of the flight (looking at most 101 aircraft
	// down the list) and off this air strike; when the flight is empty the
	// air strike is over (TeamDissolveFrame is now).
	void RemoveMember(FootClass * member);

	// (?) One more of the flight counted (unknown_34); when the count
	// reaches EliteAirstrikeTeamTypeIndex, unknown_bool_3D is cleared. No
	// caller in the executable.
	void CountMember();

	// (?) TeamDissolveFrame set to the current frame, IsOnMission and
	// unknown_bool_3D cleared. No caller in the executable.
	void Dissolve();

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
