// A building's build-up, BuildingClass slot 145 Mission_Construction
// (wave 14a). Expected values by hand from the disassembly. Place (slot
// 311) and the radio's first-link command (slot 157) are recorded by the
// test building; BeginMode, QueueMission, the facing, the sounds (voices
// off: nothing plays) and the type's build-up shape are real.
// VERIFIES 0x449A50
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"

#include <cstdio>
#include <vector>

using namespace W11y;

namespace {

struct Builder : FakeBuilding
{
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent.push_back(static_cast<int>(command));
		return RadioCommand::AnswerInvalid;
	}
	void Place(bool captured) override
	{
		++Places;
		PlacedCaptured = captured;
	}
	std::vector<int> Sent;
	int Places = 0;
	bool PlacedCaptured = true;
};

void TestConstruction(World & world)
{
	BuildingTypeClass type;
	type.Strength = 100;
	type.BuildingAnimFrame[0] = {1, 2, 9}; // construction
	type.BuildingAnimFrame[1] = {7, 4, 3}; // idle
	type.field_ED8 = 0x1234; // the low byte, 0x34, is the facing's high byte
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	Builder building;
	building.Type = &type;
	building.Owner = &house;
	building.Health = 100;
	building.InLimbo = false;
	building.BState = -1;
	building.QueueBState = -1;
	world.Rules.Construction = -1;

	// Status 0: the construction state, the radio told, status 1.
	building.MissionStatus = 0;
	building.NeedsRedraw = false;
	Check("construction: 1", building.Mission_Construction() == 1);
	Check("construction: the build-up state", building.BState == 0 && building.Animation.Value == 1);
	Check("construction: production begins", building.Sent == std::vector<int>{11});
	Check("construction: status 1, a redraw", building.MissionStatus == 1 && building.NeedsRedraw);
	Check("construction: nothing placed yet", building.Places == 0);

	// Status 1 before the animation is done: only the redraw.
	building.NeedsRedraw = false;
	building.IsReadyToCommence = false;
	Check("building up: 1", building.Mission_Construction() == 1);
	Check("building up: waiting", building.NeedsRedraw && building.Sent.size() == 1 && building.Places == 0
		&& building.MissionStatus == 1);

	// Done: production ends, the link is let go, idle, placed, guarding,
	// the turret turned.
	building.IsReadyToCommence = true;
	building.QueuedMission = Mission::None;
	building.PrimaryFacing.SetCurrent(DirStruct{0, 0});
	Check("built: 1", building.Mission_Construction() == 1);
	Check("built: the radio", building.Sent == (std::vector<int>{11, 12, 3}));
	// BeginMode(1) while a state plays outside scenario setup: queued.
	Check("built: idle queued", building.QueueBState == 1 && building.BState == 0 && building.Animation.Value == 1);
	Check("built: placed, not captured", building.Places == 1 && !building.PlacedCaptured);
	Check("built: guard queued", building.QueuedMission == Mission::Guard);
	Check("built: the facing", building.PrimaryFacing.Current().Raw == 0x3400);
	Check("built: the status stays", building.MissionStatus == 1);

	// A laser fence keeps its facing.
	type.LaserFence = true;
	building.PrimaryFacing.SetCurrent(DirStruct{0x100, 0});
	building.QueuedMission = Mission::None;
	building.Mission_Construction();
	Check("fence: the facing kept", building.PrimaryFacing.Current().Raw == 0x100 && building.Places == 2);
	type.LaserFence = false;

	// Any other status does nothing.
	building.MissionStatus = 2;
	building.NeedsRedraw = false;
	Check("other status: 1", building.Mission_Construction() == 1);
	Check("other status: nothing", !building.NeedsRedraw && building.Places == 2 && building.Sent.size() == 5);

	building.QueuedMission = Mission::None;
	Retire(building);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	TestConstruction(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
