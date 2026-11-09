#pragma once

#include "foot/footclass.h"

class AircraftTypeClass;

// An aircraft (YRpp AircraftClass.h): a FootClass (0x6C0 bytes) followed by
// the flight state. Only the type is declared (MERGE: AircraftClass vtable
// and fields; the vtable at 0x7E22A4 has FootClass's 341 slots). The
// mission slots AircraftClass overrides (0x41BA90, 0x41B870, 0x41B9F0,
// 0x41B5E0, all vtable-only and not written) are pure here (docs/PLAN.md,
// wave 4a).
class AircraftClass : public FootClass
{
public:
	// 0x41C180: mov eax, 2.
	// gamemd 0x41C180 AircraftClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Aircraft; }

	// Slot 101 (+0x194). Pure: AircraftClass's body (0x4190B0, 1,147
	// bytes) is not converted.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override = 0;

	// Slot 32 (+0x80): a jump through slot 20: an aircraft is "strange"
	// while it rests on the ground.
	// gamemd 0x41B910 AircraftClass::IsStrange() const
	bool IsStrange() const override { return IsOnFloor(); }

	// Slot 34 (+0x88). 0x41C200 is vtable-only: mov eax, [ecx+0x6C4].
	ObjectTypeClass * GetType() const override;

	// Slot 36 (+0x90). 0x41C1D0 is vtable-only: the type's UIName.
	WideChar const * GetUIName() const override;

	// Slots 122-124 and 128 (+0x1E8, +0x1EC, +0x1F0, +0x200): see above.
	void QueueMission(Mission mission, bool start) override = 0;
	bool NextMission() override = 0;
	void ForceMission(Mission mission) override = 0;
	bool ReadyToNextMission() const override = 0;

	AircraftTypeClass * Type = nullptr;  // +0x6C4
};
