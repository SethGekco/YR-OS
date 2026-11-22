// The small TechnoClass and MissionClass slots the seeded analysis gave
// pseudocode (wave 22a foundation): their bodies were written from the
// disassembly before and now carry their markers. Expected values by hand
// from the pseudocode.
// VERIFIES 0x41BEE0
// VERIFIES 0x41BF40
// VERIFIES 0x41BFD0
// VERIFIES 0x459D80
// VERIFIES 0x459DB0
// VERIFIES 0x459DC0
// VERIFIES 0x459DE0
// VERIFIES 0x459E60
// VERIFIES 0x4E0140
// VERIFIES 0x4E0150
#include "fakes.h"
#include "w13a_lastingrules.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "types/technotypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType() = default;
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

} // namespace

int main()
{
	W13a::UseLastingRules();
	int const savedFrame = Unsorted::CurrentFrame;

	static PlainTechnoType type;
	static HouseClass house;
	FakeTechno techno(AbstractType::Building);
	techno.TypePtr = &type;
	techno.Owner = &house;

	// Slot 161: no unit factory.
	Check("IsUnitFactory", !techno.TechnoClass::IsUnitFactory());
	// Slot 258: no occupants.
	Check("GetOccupantCount", techno.TechnoClass::GetOccupantCount() == 0);
	// Slot 164: no team.
	Check("BelongsToATeam", !techno.TechnoClass::BelongsToATeam());

	// Slot 88: the iron curtain timer. Never started: TimeLeft > 0.
	techno.IronCurtainTimer.StartTime = -1;
	techno.IronCurtainTimer.TimeLeft = 5;
	Check("iron curtain: unstarted, time left", techno.TechnoClass::IsIronCurtained());
	techno.IronCurtainTimer.TimeLeft = 0;
	Check("iron curtain: unstarted, none left", !techno.TechnoClass::IsIronCurtained());
	techno.IronCurtainTimer.TimeLeft = -3;
	Check("iron curtain: unstarted, negative", !techno.TechnoClass::IsIronCurtained());
	// Started at frame 100 for 20 frames: frame 119 still on, 120 off.
	techno.IronCurtainTimer.StartTime = 100;
	techno.IronCurtainTimer.TimeLeft = 20;
	Unsorted::CurrentFrame = 119;
	Check("iron curtain: one frame left", techno.TechnoClass::IsIronCurtained());
	Unsorted::CurrentFrame = 120;
	Check("iron curtain: used up", !techno.TechnoClass::IsIronCurtained());
	Unsorted::CurrentFrame = 500;
	Check("iron curtain: long gone", !techno.TechnoClass::IsIronCurtained());

	// Slot 189: the zero cell, whatever the buffer held.
	CellStruct cell{7, 9};
	CellStruct * const answered = techno.TechnoClass::GetLastFlightMapCoords(&cell);
	Check("GetLastFlightMapCoords: the zero cell", answered == &cell && cell.X == 0 && cell.Y == 0);
	// Slot 190: nothing kept; the next ask still answers the zero cell.
	techno.TechnoClass::SetLastFlightMapCoords(CellStruct{3, 4});
	cell = CellStruct{1, 1};
	techno.TechnoClass::GetLastFlightMapCoords(&cell);
	Check("SetLastFlightMapCoords: nothing kept", cell.X == 0 && cell.Y == 0);

	// Slots 205 and 270: bare returns (nothing changes, nothing is asked).
	int const marks = techno.Marks;
	techno.TechnoClass::ProceedToNextPlanningWaypoint();
	techno.TechnoClass::DrawActionLines(true, true);
	techno.DrawActionLines(false, false); // virtually: TechnoClass's entry
	Check("bare returns", techno.Marks == marks && techno.Target == nullptr);

	// Slot 128: MissionClass's entry answers true.
	Check("ReadyToNextMission", techno.MissionClass::ReadyToNextMission());

	// Slot 170: the body's current direction.
	techno.PrimaryFacing.SetCurrent(DirStruct{0x4000});
	DirStruct facing{0x1234};
	DirStruct * const turned = techno.TechnoClass::TurretFacing(&facing);
	Check("TurretFacing: the body's", turned == &facing && facing.Raw == techno.PrimaryFacing.Current().Raw
		&& facing.Raw == 0x4000);

	Unsorted::CurrentFrame = savedFrame;
	if (failures == 0) {
		std::printf("w22a technoslots: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
