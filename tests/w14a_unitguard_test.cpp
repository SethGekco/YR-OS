// UnitClass::Mission_Guard (wave 14a), run by its qualified name on the
// wave 10a ground: a slave miner's wake-up, a computer harvester sent to
// harvest by the buildings its house owns (an ore harvester not while its
// house is short of ore), a human chrono miner beside its own refinery or
// full and moving, a computer MCV sent to unload, a liberated weeder, and
// FootClass's guard (0x4D5070, converted) for everything else. Expected
// values by hand from the disassembly: the guard rate 0.5 gives 450
// frames, and the 0-2 frames are drawn from a copy of the scenario's
// generator.
// VERIFIES 0x740810
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "spawn/slavemanagerclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

// A vehicle whose storage percentage (slot 173) the test scripts.
struct Miner : FakeUnit
{
	double GetStoragePercentage() const override { return Storage; }
	double Storage = 0.0;
};

struct Rig
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	UnitTypeClass Type;
	Miner Unit;
	Motor Loco;

	Rig()
	{
		House.Type = &Country;
		Enemy.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.ArrayIndex = 1;
		Unit.Type = &Type;
		Unit.Owner = &House;
		Place(Unit, Centre(5, 5));
		Unit.CurrentMission = Mission::Guard;
		Unit.QueuedMission = Mission::None;
	}
	~Rig() { Unit.Locomotor = nullptr; }

	// The 0-2 frames the next draw gives.
	static int NextChance()
	{
		Randomizer copy = ScenarioClass::Instance->Random;
		return copy.RandomRanged(0, 2);
	}
};

// FootClass's guard ran: the idle action was updated once more and the
// rate and chance came back.
bool FootGuardRan(Rig & r, int idleBefore, int result, int chance)
{
	return r.Unit.IdleActionUpdates == idleBefore + 1 && result == 450 + chance;
}

void TestSlaves()
{
	Rig r;
	SlaveManagerClass manager;
	manager.Owner = &r.Unit;
	manager.State = SlaveManagerClass::Ready;
	r.Unit.SlaveManager = &manager;
	RulesClass::Instance->SlaveMinerKickFrameDelay = 10; // +0x1790
	r.Unit.CurrentMissionStartTime = 50;                  // 60 < frame 100

	int chance = Rig::NextChance();
	int idle = r.Unit.IdleActionUpdates;
	int result = r.Unit.UnitClass::Mission_Guard();
	Check("slaves: rate and chance", result == 450 + chance);
	Check("slaves: scanning starts", manager.State == SlaveManagerClass::Scanning && manager.LastScanFrame == 0x7FFFFFFF);
	Check("slaves: foot guard not run, nothing queued", r.Unit.IdleActionUpdates == idle && r.Unit.QueuedMission == Mission::None);

	// The kick delay not over yet (90 + 10 is not below 100).
	manager.State = SlaveManagerClass::Ready;
	manager.LastScanFrame = 0;
	r.Unit.CurrentMissionStartTime = 90;
	chance = Rig::NextChance();
	idle = r.Unit.IdleActionUpdates;
	result = r.Unit.UnitClass::Mission_Guard();
	Check("slaves: too early, foot guard", FootGuardRan(r, idle, result, chance));
	Check("slaves: too early, still ready", manager.State == SlaveManagerClass::Ready);

	// A human player's miner on clear ground, scanned lately: not woken.
	r.House.IsHumanPlayer = true;
	r.Unit.CurrentMissionStartTime = 50;
	manager.LastScanFrame = 1000;
	chance = Rig::NextChance();
	idle = r.Unit.IdleActionUpdates;
	result = r.Unit.UnitClass::Mission_Guard();
	Check("slaves: not woken, foot guard", FootGuardRan(r, idle, result, chance));
	Check("slaves: not woken, still ready", manager.State == SlaveManagerClass::Ready);

	r.Unit.SlaveManager = nullptr;
	RulesClass::Instance->SlaveMinerKickFrameDelay = 0;
}

void TestComputerHarvester()
{
	static BuildingTypeClass other;
	static BuildingTypeClass refinery;
	other.ArrayIndex = 2;
	refinery.ArrayIndex = 3;

	Rig r;
	r.Type.Harvester = true;
	r.Type.Dock.AddItem(&other);
	r.Type.Dock.AddItem(&refinery);

	// The house owns no building of either type.
	int chance = Rig::NextChance();
	int idle = r.Unit.IdleActionUpdates;
	int result = r.Unit.UnitClass::Mission_Guard();
	Check("harvester: no dock owned, foot guard", FootGuardRan(r, idle, result, chance));
	Check("harvester: no dock owned, nothing queued", r.Unit.QueuedMission == Mission::None);

	// It owns a refinery (the second dock type).
	r.House.OwnedBuildingTypes.Increment(3);
	idle = r.Unit.IdleActionUpdates;
	Check("harvester: dock owned answers 1", r.Unit.UnitClass::Mission_Guard() == 1);
	Check("harvester: Harvest queued", r.Unit.QueuedMission == Mission::Harvest && r.Unit.IdleActionUpdates == idle);

	// Short of ore: an ore harvester keeps to its guard.
	r.Unit.QueuedMission = Mission::None;
	r.House.IsTiberiumShort = true; // +0x242
	chance = Rig::NextChance();
	idle = r.Unit.IdleActionUpdates;
	result = r.Unit.UnitClass::Mission_Guard();
	Check("harvester: short of ore, foot guard", FootGuardRan(r, idle, result, chance));
	Check("harvester: short of ore, nothing queued", r.Unit.QueuedMission == Mission::None);

	// A weeder goes anyway.
	r.Type.Harvester = false;
	r.Type.Weeder = true;
	Check("weeder: short of ore answers 1", r.Unit.UnitClass::Mission_Guard() == 1);
	Check("weeder: Harvest queued", r.Unit.QueuedMission == Mission::Harvest);
}

void TestHumanTeleporter()
{
	static BuildingTypeClass plain;
	static BuildingTypeClass refineryType;
	refineryType.Refinery = true; // +0x16BB

	Rig r;
	r.House.IsHumanPlayer = true;
	r.Type.Harvester = true;
	r.Type.Teleporter = true; // +0xCD4
	Game::IsActive = true;    // GetBuilding looks only while the game runs

	// North (5, 4): the enemy's refinery; north-east (6, 4): a plain
	// building of its own; south-west (4, 6): its own refinery.
	FakeBuilding enemyRefinery;
	enemyRefinery.Type = &refineryType;
	enemyRefinery.Owner = &r.Enemy;
	FakeBuilding mine;
	mine.Type = &plain;
	mine.Owner = &r.House;
	FakeBuilding ownRefinery;
	ownRefinery.Type = &refineryType;
	ownRefinery.Owner = &r.House;
	world->At(5, 4).FirstObject = &enemyRefinery;
	world->At(6, 4).FirstObject = &mine;

	int chance = Rig::NextChance();
	int idle = r.Unit.IdleActionUpdates;
	int result = r.Unit.UnitClass::Mission_Guard();
	Check("teleporter: no refinery of its own, foot guard", FootGuardRan(r, idle, result, chance));
	Check("teleporter: no refinery of its own, nothing queued", r.Unit.QueuedMission == Mission::None);

	world->At(4, 6).FirstObject = &ownRefinery;
	Check("teleporter: own refinery beside answers 1", r.Unit.UnitClass::Mission_Guard() == 1);
	Check("teleporter: Harvest queued", r.Unit.QueuedMission == Mission::Harvest);
	world->At(4, 6).FirstObject = nullptr;

	// Full and moving.
	r.Unit.QueuedMission = Mission::None;
	r.Unit.Storage = 1.0;
	r.Loco.Moving = true;
	r.Unit.Locomotor = &r.Loco;
	Check("teleporter: full and moving answers 1", r.Unit.UnitClass::Mission_Guard() == 1);
	Check("teleporter: full and moving, Harvest queued", r.Unit.QueuedMission == Mission::Harvest);

	// Full but standing; moving but not full; no locomotor.
	struct Case
	{
		char const * What;
		double Storage;
		bool Moving;
		bool HasLoco;
	};
	Case const cases[] = {
		{"teleporter: full, standing", 1.0, false, true},
		{"teleporter: not full, moving", 0.5, true, true},
		{"teleporter: full, no locomotor", 1.0, true, false},
	};
	for (Case const & c : cases) {
		// A full vehicle without a locomotor: a COM error in the
		// executable (FIX UnitGuardNoLocomotor).
		if (!c.HasLoco && !Fixes::Enabled) {
			continue;
		}
		r.Unit.QueuedMission = Mission::None;
		r.Unit.Storage = c.Storage;
		r.Loco.Moving = c.Moving;
		r.Unit.Locomotor = c.HasLoco ? &r.Loco : nullptr;
		chance = Rig::NextChance();
		idle = r.Unit.IdleActionUpdates;
		result = r.Unit.UnitClass::Mission_Guard();
		Check(c.What, FootGuardRan(r, idle, result, chance) && r.Unit.QueuedMission == Mission::None);
	}

	// A miner that is not a chrono miner, beside its own refinery: gamemd
	// leaves it guarding; LIBRARY Delta6 (Phobos 0.5's fix) sends it
	// harvesting; full and moving it is still left alone.
	r.Type.Teleporter = false;
	r.Unit.Storage = 0.5;
	r.Unit.Locomotor = &r.Loco;
	r.Loco.Moving = false;
	world->At(4, 6).FirstObject = &ownRefinery;
	r.Unit.QueuedMission = Mission::None;
	chance = Rig::NextChance();
	idle = r.Unit.IdleActionUpdates;
	result = r.Unit.UnitClass::Mission_Guard();
	Check("plain miner beside its refinery: foot guard", FootGuardRan(r, idle, result, chance)
		&& r.Unit.QueuedMission == Mission::None);
	Library::Select(Library::Id::Delta6);
	Check("plain miner beside its refinery, delta6: answers 1", r.Unit.UnitClass::Mission_Guard() == 1);
	Check("plain miner beside its refinery, delta6: Harvest queued", r.Unit.QueuedMission == Mission::Harvest);
	world->At(4, 6).FirstObject = nullptr;
	r.Unit.QueuedMission = Mission::None;
	chance = Rig::NextChance();
	idle = r.Unit.IdleActionUpdates;
	result = r.Unit.UnitClass::Mission_Guard();
	Check("plain miner, enemy refinery beside, delta6: foot guard", FootGuardRan(r, idle, result, chance)
		&& r.Unit.QueuedMission == Mission::None);
	r.Unit.Storage = 1.0;
	r.Loco.Moving = true;
	chance = Rig::NextChance();
	idle = r.Unit.IdleActionUpdates;
	result = r.Unit.UnitClass::Mission_Guard();
	Check("plain miner, full and moving, delta6: foot guard", FootGuardRan(r, idle, result, chance)
		&& r.Unit.QueuedMission == Mission::None);
	Library::Clear();

	world->At(5, 4).FirstObject = nullptr;
	world->At(6, 4).FirstObject = nullptr;
	Game::IsActive = false;
}

void TestDeploysInto()
{
	static BuildingTypeClass yard;
	static BuildingTypeClass otherYard;
	RulesClass & rules = *RulesClass::Instance;
	rules.BuildConst.AddItem(&otherYard); // +0x8AC
	rules.BuildConst.AddItem(&yard);

	Rig r;
	r.Type.DeploysInto = &yard; // +0x404
	r.House.AutoBaseBuilding = true; // +0x1F3

	int chance = Rig::NextChance();
	int idle = r.Unit.IdleActionUpdates;
	int result = r.Unit.UnitClass::Mission_Guard();
	Check("mcv: computer, rate and chance", result == 450 + chance);
	Check("mcv: Unload queued, foot guard not run", r.Unit.QueuedMission == Mission::Unload && r.Unit.IdleActionUpdates == idle);

	struct Case
	{
		char const * What;
		bool Human;
		bool AutoBase;
		BuildingTypeClass * Into;
	};
	static BuildingTypeClass notAYard;
	Case const cases[] = {
		{"mcv: human, foot guard", true, true, &yard},
		{"mcv: no auto base building, foot guard", false, false, &yard},
		{"mcv: deploys into no yard, foot guard", false, true, &notAYard},
	};
	for (Case const & c : cases) {
		r.Unit.QueuedMission = Mission::None;
		r.House.IsHumanPlayer = c.Human;
		r.House.AutoBaseBuilding = c.AutoBase;
		r.Type.DeploysInto = c.Into;
		chance = Rig::NextChance();
		idle = r.Unit.IdleActionUpdates;
		result = r.Unit.UnitClass::Mission_Guard();
		Check(c.What, FootGuardRan(r, idle, result, chance) && r.Unit.QueuedMission == Mission::None);
	}
	r.Type.DeploysInto = nullptr;
	rules.BuildConst.Clear();
}

void TestLiberatedWeeder()
{
	Rig r;
	r.Type.Weeder = true;
	r.Unit.unknown_bool_6B8 = true; // +0x6B8
	int chance = Rig::NextChance();
	int idle = r.Unit.IdleActionUpdates;
	int result = r.Unit.UnitClass::Mission_Guard();
	Check("weeder: flag cleared, Harvest queued", !r.Unit.unknown_bool_6B8 && r.Unit.QueuedMission == Mission::Harvest);
	Check("weeder: then the foot guard", FootGuardRan(r, idle, result, chance));

	// An ore harvester keeps the flag.
	r.Type.Weeder = false;
	r.Type.Harvester = true;
	r.Unit.unknown_bool_6B8 = true;
	r.Unit.QueuedMission = Mission::None;
	chance = Rig::NextChance();
	idle = r.Unit.IdleActionUpdates;
	result = r.Unit.UnitClass::Mission_Guard();
	Check("harvester: flag kept, nothing queued", r.Unit.unknown_bool_6B8 && r.Unit.QueuedMission == Mission::None);
	Check("harvester: foot guard", FootGuardRan(r, idle, result, chance));
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	MissionControlClass & guard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	MissionControlClass const saved = guard;
	guard.Rate = 0.5;

	TestSlaves();
	TestComputerHarvester();
	TestHumanTeleporter();
	TestDeploysInto();
	TestLiberatedWeeder();

	guard = saved;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
