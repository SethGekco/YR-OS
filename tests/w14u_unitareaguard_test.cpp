// UnitClass::Mission_AreaGuard (wave 14b, upper range), run by its
// qualified name on the wave 10a ground: a slave miner whose kick delay has
// passed and whose slaves should wake sends them out and answers the rate
// and chance; anything else runs FootClass's area guard (0x4D6AA0,
// converted), seen here by its bunker path (Guard queued and started, 1). Expected
// values by hand from the disassembly: the area guard rate 0.5 gives 450
// frames, and the 0-2 frames are drawn from a copy of the scenario's
// generator.
// VERIFIES 0x744100
#include "w12n_common.h"

#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "scenario/scenarioclass.h"
#include "spawn/slavemanagerclass.h"

#include <cstdio>

using namespace W12n;

namespace {

// FootClass's bunker path queued Guard and started it.
bool GuardTaken(UnitClass const & unit)
{
	return unit.CurrentMission == Mission::Guard || unit.QueuedMission == Mission::Guard;
}

int NextChance()
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return copy.RandomRanged(0, 2);
}

} // namespace

int main()
{
	static World world;
	MissionControlClass & area = MissionControlClass::Array[static_cast<int>(Mission::Area_Guard)];
	MissionControlClass const saved = area;
	area.Rate = 0.5;

	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 0;
	static UnitTypeClass type;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &house;
	Place(unit, Centre(5, 5));
	unit.CurrentMission = Mission::Area_Guard;
	unit.QueuedMission = Mission::None;
	// FootClass's body, when it runs, takes the bunker path.
	FakeUnit bunker;
	unit.BunkerLinkedItem = &bunker;

	SlaveManagerClass manager;
	manager.Owner = &unit;
	manager.State = SlaveManagerClass::Ready;
	unit.SlaveManager = &manager;
	RulesClass::Instance->SlaveMinerKickFrameDelay = 10; // +0x1790
	unit.CurrentMissionStartTime = 50;                  // 60 < frame 100
	Unsorted::CurrentFrame = 100;

	int chance = NextChance();
	int result = unit.UnitClass::Mission_AreaGuard();
	Check("slaves: rate and chance", result == 450 + chance);
	Check("slaves: scanning starts", manager.State == SlaveManagerClass::Scanning && manager.LastScanFrame == 0x7FFFFFFF);
	Check("slaves: foot area guard not run", unit.QueuedMission == Mission::None
		&& unit.CurrentMission == Mission::Area_Guard);

	// The kick delay not over (90 + 10 is not below 100): FootClass's.
	manager.State = SlaveManagerClass::Ready;
	manager.LastScanFrame = 0;
	unit.CurrentMissionStartTime = 90;
	result = unit.UnitClass::Mission_AreaGuard();
	Check("too early: foot area guard", result == 1 && GuardTaken(unit));
	Check("too early: still ready", manager.State == SlaveManagerClass::Ready);

	// A human player's miner on clear ground, scanned lately: not woken.
	unit.QueuedMission = Mission::None;
	unit.CurrentMission = Mission::Area_Guard;
	house.IsHumanPlayer = true;
	unit.CurrentMissionStartTime = 50;
	manager.LastScanFrame = 1000;
	result = unit.UnitClass::Mission_AreaGuard();
	Check("not woken: foot area guard", result == 1 && GuardTaken(unit));
	Check("not woken: still ready", manager.State == SlaveManagerClass::Ready);

	// No slave manager: FootClass's.
	unit.QueuedMission = Mission::None;
	unit.CurrentMission = Mission::Area_Guard;
	unit.SlaveManager = nullptr;
	result = unit.UnitClass::Mission_AreaGuard();
	Check("no slaves: foot area guard", result == 1 && GuardTaken(unit));

	unit.BunkerLinkedItem = nullptr;
	RulesClass::Instance->SlaveMinerKickFrameDelay = 0;
	area = saved;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
