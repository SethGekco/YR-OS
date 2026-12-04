// VERIFIES 0x513D00 (HoverLocomotionClass::~HoverLocomotionClass, the non-deleting copy)
// VERIFIES 0x5163A0 (HoverLocomotionClass::Is_Moving_Asked)
// VERIFIES 0x517110 (HoverLocomotionClass::Get_Under_Way)
// The hovercraft's code found between the functions (wave 25b, middle
// range), on the wave 10a ground with the fixture of
// w13f_mechtele_test.cpp. Expected values by hand from the disassembly; the
// path step (0x5164D0) and the next cell (0x514F70) run, seen by their
// effects as in that test.
#include "w13f_common.h"
#include "w14m_crateprobe.h"

#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "locomotion/hoverlocomotionclass.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <new>

using namespace W13f;

namespace {

World * world = nullptr;

// A vehicle whose occupation marks and zone questions are recorded.
struct Walkee : Vehicle
{
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++MarksSet;
		LastMarked = coords;
	}
	bool IsInSameZoneAsCoords(CoordStruct const & coords) override
	{
		if (!ZoneScripted) {
			return Vehicle::IsInSameZoneAsCoords(coords);
		}
		++ZoneAsked;
		return false;
	}
	int MarksSet = 0;
	CoordStruct LastMarked{};
	bool ZoneScripted = false;
	int ZoneAsked = 0;
};

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void TestDestructor()
{
	alignas(FakeHover) unsigned char storage[sizeof(FakeHover)];
	FakeHover * const loco = new (storage) FakeHover;
	Walkee foot;
	loco->LinkedTo = &foot;
	loco->~FakeHover();
	Check("destructor: the base's part clears LinkedTo", loco->LinkedTo == nullptr);
}

void TestIsMovingAsked()
{
	FakeHover loco;
	loco.MovingDestination = CoordStruct{0, 0, 0};
	loco.HeadToCoord = CoordStruct{0, 0, 0};
	Check("moving asked: nowhere to go", !loco.Is_Moving_Asked());
	loco.HeadToCoord = CoordStruct{300, 300, 0};
	Check("moving asked: heading somewhere", loco.Is_Moving_Asked());
	loco.HeadToCoord = CoordStruct{0, 0, 0};
	loco.MovingDestination = CoordStruct{300, 300, 0};
	Check("moving asked: a destination", loco.Is_Moving_Asked());
}

void TestGetUnderWay()
{
	world->Reset();
	Walkee foot;
	Place(foot, Centre(5, 5));
	UnitTypeClass hoverType;
	foot.Type = &hoverType;
	HouseTypeClass hoverCountry;
	HouseClass hoverHouse;
	hoverHouse.Type = &hoverCountry;
	foot.Owner = &hoverHouse;
	TechnoClass * hoverLinks[1] = {nullptr};
	foot.RadioLinks.Items = hoverLinks;
	foot.RadioLinks.Capacity = 1;
	foot.RadioLinks.IsAllocated = false;
	FakeHover loco;
	loco.Owner = &foot;
	loco.LinkedTo = &foot;
	loco.Powered = true;
	foot.Locomotor = &loco;
	foot.ZoneScripted = true;
	double const savedDelay = RulesClass::Instance->PathDelay;
	RulesClass::Instance->PathDelay = 0.5;
	W14m::CrateProbe probe;
	CoordStruct const zero{0, 0, 0};
	int const ground = MapClass::Instance.GetZPos(Centre(8, 8));
	loco.MovingDestination = Centre(8, 8, ground);

	// Heading nowhere: full speed, a step and the next cell (no path: the
	// path step again, which waits for its delay).
	foot.SpeedPercentage = 0.5;
	loco.MaxSpeed = 0.0;
	loco.Get_Under_Way();
	Check("under way, heading nowhere: full speed", loco.MaxSpeed == 1.0 && foot.SpeedPercentage == 1.0);
	Check("under way, heading nowhere: the step taken twice", foot.ZoneAsked == 2
		&& foot.PathDelayTimer.TimeLeft == 450 && Same(loco.HeadToCoord, zero));

	// With a path east twice and a free cell: heading for a cell that is
	// not the craft's own, only the path step (the path kept, nothing
	// claimed).
	int const marks = foot.MarksSet;
	foot.PathDirections[0] = 2;
	foot.PathDirections[1] = 2;
	foot.OccupiedScripted = true;
	foot.Occupied = 0;
	foot.IsInPlayfield = true;
	foot.ZoneAsked = 0;
	loco.HeadToCoord = Centre(9, 9, ground);
	loco.MaxSpeed = 0.0;
	loco.Get_Under_Way();
	Check("under way, heading elsewhere: no next cell", foot.MarksSet == marks && foot.PathDirections[0] == 2
		&& foot.PathDirections[1] == 2 && loco.MaxSpeed == 1.0);

	// Heading for its own cell: the next cell, east (claimed, the path up a
	// step).
	loco.HeadToCoord = Centre(5, 5, ground);
	loco.Get_Under_Way();
	CoordStruct const east = Centre(6, 5, MapClass::Instance.GetZPos(Centre(6, 5)));
	Check("under way, in its head-to cell: headed east", Same(loco.HeadToCoord, east) && foot.MarksSet == marks + 1
		&& Same(foot.LastMarked, east) && foot.PathDirections[0] == 2 && foot.PathDirections[1] == 0);

	foot.OccupiedScripted = false;
	loco.HeadToCoord = zero;
	loco.MovingDestination = zero;
	RulesClass::Instance->PathDelay = savedDelay;
	foot.Type = nullptr;
	foot.Owner = nullptr;
	foot.RadioLinks.Items = nullptr;
	foot.RadioLinks.Capacity = 0;
	loco.Owner = nullptr;
	loco.LinkedTo = nullptr;
	foot.Locomotor = nullptr;
}

} // namespace

int main()
{
	static World w;
	world = &w;
	TestDestructor();
	TestIsMovingAsked();
	TestGetUnderWay();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
