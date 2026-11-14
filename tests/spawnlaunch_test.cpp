// VERIFIES 0x6B7D80 (SpawnManagerClass::CountLaunchingSpawns). Expected
// values read off the pseudocode: TakeOff nodes count, and Preparing nodes
// whose aircraft is on the map and a MissileSpawn.
#include "fakes.h"
#include "w12a_typerules.h"
#include "spawn/spawnmanagerclass.h"

#include "aircrafttype/aircrafttypeclass.h"

#include <cstdio>

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	int failures = 0;
	AircraftTypeClass missileType;
	missileType.MissileSpawn = true;
	AircraftTypeClass planeType;
	FakeAircraft missile;
	missile.Type = &missileType;
	missile.InLimbo = false;    // ObjectClass() starts every object in limbo
	FakeAircraft limboMissile;
	limboMissile.Type = &missileType;
	limboMissile.InLimbo = true;
	FakeAircraft plane;
	plane.Type = &planeType;
	plane.InLimbo = false;

	SpawnControl nodes[7]{};
	nodes[0].Status = SpawnControl::TakeOff;
	nodes[1].Status = SpawnControl::Preparing;  // no aircraft
	nodes[2].Status = SpawnControl::Preparing;
	nodes[2].Unit = &limboMissile;
	nodes[3].Status = SpawnControl::Preparing;
	nodes[3].Unit = &missile;
	nodes[4].Status = SpawnControl::Preparing;
	nodes[4].Unit = &plane;
	nodes[5].Status = SpawnControl::Idle;
	nodes[5].Unit = &missile;
	nodes[6].Status = SpawnControl::TakeOff;
	nodes[6].Unit = &plane;
	SpawnControl * items[7] = {&nodes[0], &nodes[1], &nodes[2], &nodes[3], &nodes[4], &nodes[5], &nodes[6]};
	SpawnManagerClass manager{};
	LentNodes lentManager(manager.SpawnedNodes);
	manager.SpawnedNodes.Items = items;
	manager.SpawnedNodes.Count = 7;
	if (manager.CountLaunchingSpawns() != 3) {
		std::printf("FAIL launching: %d\n", manager.CountLaunchingSpawns());
		++failures;
	}
	manager.SpawnedNodes.Count = 0;
	if (manager.CountLaunchingSpawns() != 0) {
		std::printf("FAIL empty\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
