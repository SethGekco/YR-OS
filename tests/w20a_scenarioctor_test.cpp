// The scenario as the executable makes one (ScenarioClass(InitTag)) and the
// fresh-scenario flags (ScenarioFlags::Reset) (wave 20a). Expected values
// worked out by hand from the pseudocode and the disassembly: Reset is
// `flags & 0xFFF88088 | 0x8088`, so 0x12345678 keeps 0x12300008 and gains
// 0x8088; the constructor runs Set_Defaults (HomeCell 699 and the rest,
// tested with it) between its own timers and its own fields, so the timers
// Set_Defaults does not restart (unknown_timer_34C0) show the constructor's
// start at the current frame.
// VERIFIES 0x6B8AE0
// VERIFIES 0x6832C0
#include "scenario/scenarioclass.h"

#include "game/globals.h"
#include "runtime/randomizer.h"

#include <cstdio>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestReset()
{
	unsigned flags = 0;
	ScenarioFlags::Reset(flags);
	Check("reset 0: bits 3, 7 and 15", flags == 0x8088u);
	flags = 0xFFFFFFFFu;
	ScenarioFlags::Reset(flags);
	Check("reset all: bits 19 up and 3, 7, 15 kept", flags == 0xFFF88088u);
	flags = 0x00077F77u; // every bit Reset clears
	ScenarioFlags::Reset(flags);
	Check("reset the cleared bits: only the three set", flags == 0x8088u);
	flags = 0x12345678u;
	ScenarioFlags::Reset(flags);
	Check("reset 0x12345678: 0x12300008 | 0x8088", flags == 0x12308088u);
	flags = static_cast<unsigned>(ScenarioFlag::CTFMode) | static_cast<unsigned>(ScenarioFlag::Meteorites)
		| static_cast<unsigned>(ScenarioFlag::Visceroids) | 0x80000u;
	ScenarioFlags::Reset(flags);
	Check("reset: CTFMode, Meteorites, Visceroids cleared, bit 19 kept", flags == (0x80000u | 0x8088u));
}

bool AllEmpty(char const * text, int length)
{
	for (int i = 0; i < length; ++i) {
		if (text[i] != 0) {
			return false;
		}
	}
	return true;
}

void TestConstructor()
{
	int const savedFrame = Unsorted::CurrentFrame;
	CellStruct const savedUndefined = UndefinedWaypointCell;
	Unsorted::CurrentFrame = 1234;
	// A value other than the declared (0, 0) shows that every waypoint is
	// copied from it.
	UndefinedWaypointCell = CellStruct{-1, -1};

	std::unique_ptr<ScenarioClass> const scenario(new ScenarioClass(ScenarioClass::InitTag{}));
	ScenarioClass const & s = *scenario;

	Check("ctor: SpecialFlags reset from 0", s.SpecialFlags == 0x8088u);
	Check("ctor: TechLevel 1", s.TechLevel == 1);
	Check("ctor: CampaignIndex -1", s.CampaignIndex == -1);
	Check("ctor: IsRandom cleared", !s.IsRandom);
	Check("ctor: the low byte of unknown_3598 clear", (s.unknown_3598 & 0xFF) == 0);
	bool waypoints = true;
	for (CellStruct const & waypoint : s.Waypoints) {
		waypoints = waypoints && waypoint.X == -1 && waypoint.Y == -1;
	}
	Check("ctor: all 702 waypoints undefined", waypoints);
	Check("ctor: unknown_timer_34C0 started at the frame, nothing left", s.unknown_timer_34C0.StartTime == 1234
		&& s.unknown_timer_34C0.TimeLeft == 0);
	Check("ctor: the shroud, fog, ice, 123c and ambient timers at the frame", s.ShroudRegrowTimer.StartTime == 1234
		&& s.ShroudRegrowTimer.TimeLeft == 0 && s.FogTimer.StartTime == 1234 && s.IceTimer.StartTime == 1234
		&& s.unknown_timer_123c.StartTime == 1234 && s.AmbientTimer.StartTime == 1234 && s.AmbientTimer.TimeLeft == 0);
	Check("ctor: Set_Defaults ran", s.HomeCell == 699 && s.AltHomeCell == 699 && s.UniqueID == 1000000
		&& s.Theater == -1);
	Check("ctor: the three unit lists empty, growth 10", s.AllowableUnits.Count == 0
		&& s.AllowableUnits.CapacityIncrement == 10 && s.AllowableUnitMaximums.Count == 0
		&& s.AllowableUnitMaximums.CapacityIncrement == 10 && s.DropshipUnitCounts.Count == 0
		&& s.DropshipUnitCounts.CapacityIncrement == 10);
	Check("ctor: the scenario names empty", s.NextScenario[0] == 0 && s.AltNextScenario[0] == 0 && s.FileName[0] == 0
		&& s.UIName[0] == 0 && s.BriefingCSF[0] == 0 && s.Name[0] == 0 && s.UINameLoaded[0] == 0
		&& s.Briefing[0] == 0 && s.MissionTimerText[0] == 0);
	bool names = true;
	bool values = true;
	for (ScenarioVariable const & variable : s.GlobalVariables) {
		names = names && AllEmpty(variable.Name, 1);
		values = values && !variable.Value;
	}
	for (ScenarioVariable const & variable : s.LocalVariables) {
		names = names && AllEmpty(variable.Name, 1);
		values = values && !variable.Value;
	}
	Check("ctor: every variable's name emptied, none set", names && values);
	// Nothing was set, so nothing was announced.
	Check("ctor: no variable change", !s.VariablesChanged);
	Check("ctor: the four views at 0, 0", s.View1.X == 0 && s.View1.Y == 0 && s.View2.X == 0 && s.View2.Y == 0
		&& s.View3.X == 0 && s.View3.Y == 0 && s.View4.X == 0 && s.View4.Y == 0);
	// Seeded with 0: the same numbers as a fresh Randomizer(0).
	Randomizer fresh(0);
	Randomizer copy = s.Random;
	bool same = true;
	for (int i = 0; i < 8; ++i) {
		same = same && copy.Random() == fresh.Random();
	}
	Check("ctor: Random seeded with 0", same);

	UndefinedWaypointCell = savedUndefined;
	Unsorted::CurrentFrame = savedFrame;
}

} // namespace

int main()
{
	TestReset();
	TestConstructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
