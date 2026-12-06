// The delete command's Execute (wave 27, batch b14): DeleteCommandClass
// slot 8 is the single call of Game::DeletePlanningNodeOrBeacon (0x731A10,
// pinned by tests/w18a_beacondelete_test.cpp), whatever the key. Seen at
// that call's effects, on the beacon set-up of w18a_beacondelete_test (a
// campaign; the player is house 2): with no planning node pointed at, the
// selected beacon is deleted; with a node (whose order aims at nothing, so
// its deletion queues no event) the beacon stays. Expected values by hand
// from the disassembly (call 0x731A10; ret 4).
// VERIFIES 0x537F90
#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "command/commands.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "planning/planningtokenclass.h"
#include "radar/radarclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The radar as w18a_beacondelete_test has it.
unsigned char Queued[64 * 64 / 8] = {};

void ResetRadar(Surface * picture)
{
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_121C = picture;
	radar.unknown_1274 = Queued;
	std::memset(Queued, 0, sizeof Queued);
	radar.unknown_points_125C.Clear();
	radar.RadarSizeFactor = 1.0f;
	radar.unknown_1490 = 0;
	radar.unknown_1498 = 0;
	radar.unknown_rect_149C = RectangleStruct{100, 50, 64, 64};
	radar.unknown_rect_120C = RectangleStruct{0, 0, 0, 0};
}

CoordStruct const Spot{5120, 2560, 0};

} // namespace

int main()
{
	BSurface picture(64, 64);
	BeaconManagerClass & manager = BeaconManagerClass::Instance;
	manager.RadarBeaconSize = Point2D{4, 3};
	manager.RadarBeaconFrameCount = 2;
	manager.RadarBeaconAnimPeriod = 8;
	Unsorted::CurrentFrame = 11;
	HouseClass * houses[8] = {};
	for (int i = 2; i <= 4; ++i) {
		houses[i] = new HouseClass; // kept: the executable's houses live on
		houses[i]->ArrayIndex = i;
	}
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 8;
	HouseClass::CurrentPlayer = houses[2];
	SessionClass::Instance.GameMode = 0;
	ResetRadar(&picture);

	DeleteCommandClass command;
	manager.PlaceBeacon(2, Spot, 0);
	manager.Beacons[2][0]->Bitfield |= BeaconClass::Flag2;
	Check("placed and selected", manager.Beacons[2][0] != nullptr && manager.AllocatedCount == 1);

	// A planning node pointed at: its deletion asked (nothing to queue for
	// an order aiming at nothing), the beacon stays.
	alignas(EventClass) unsigned char block[sizeof(EventClass)] = {};
	EventClass * const order = new (block) EventClass(0, EventType::MegaMission);
	PlanningMemberClass member;
	member.Packet = order;
	PlanningNodeClass * const node = new PlanningNodeClass;
	node->PlanningMembers.AddItem(&member);
	PlanningNodeClass::unknown_AC4BF0 = node;
	EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
	command.Execute(0);
	Check("a node: the beacon stays, nothing queued", manager.Beacons[2][0] != nullptr && manager.AllocatedCount == 1
		&& EventClass::OutList.Count == 0);

	// No node: the selected beacon deleted (any key).
	PlanningNodeClass::unknown_AC4BF0 = nullptr;
	command.Execute(0x1234);
	Check("no node: the selected beacon deleted", manager.Beacons[2][0] == nullptr && manager.AllocatedCount == 0);
	// Nothing selected now: nothing.
	command.Execute(0);
	Check("no node, no beacon: nothing", manager.AllocatedCount == 0);

	node->PlanningMembers.Clear();
	delete node;
	manager.Reset();
	RadarClass::Instance.unknown_121C = nullptr;
	RadarClass::Instance.unknown_1274 = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
