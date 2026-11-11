// VERIFIES 0x6B7B90
// VERIFIES 0x6B7D30
// VERIFIES 0x6B7D50
// VERIFIES 0x6B7C40
// VERIFIES 0x6B7B90 (SpawnManagerClass::SetTarget), 0x6B7D30
// (CountAliveSpawns), 0x6B7D50 (CountDockedSpawns). Expected values read off
// the pseudocode.
#include "spawn/spawnmanagerclass.h"

#include <cstdio>

int main()
{
	int failures = 0;
	SpawnControl nodes[5]{};
	nodes[0].Status = SpawnControl::Idle;
	nodes[1].Status = SpawnControl::Dead;
	nodes[2].Status = SpawnControl::Reloading;
	nodes[3].Status = SpawnControl::Attacking;
	nodes[4].Status = SpawnControl::Dead;
	SpawnControl * items[5] = {&nodes[0], &nodes[1], &nodes[2], &nodes[3], &nodes[4]};
	SpawnManagerClass manager{};
	// The vector is only lent the test's array: emptied again before the
	// manager's destructor (which frees the nodes it finds) runs.
	struct Lender
	{
		~Lender()
		{
			Vector.Items = nullptr;
			Vector.Capacity = 0;
			Vector.Count = 0;
		}
		DynamicVectorClass<SpawnControl *> & Vector;
	} lender{manager.SpawnedNodes};
	manager.SpawnedNodes.Items = items;
	manager.SpawnedNodes.Count = 5;
	if (manager.CountAliveSpawns() != 3) {
		std::printf("FAIL alive\n");
		++failures;
	}
	if (manager.CountDockedSpawns() != 2) {
		std::printf("FAIL docked\n");
		++failures;
	}
	manager.SpawnedNodes.Count = 0;
	if (manager.CountAliveSpawns() != 0 || manager.CountDockedSpawns() != 0) {
		std::printf("FAIL empty\n");
		++failures;
	}

	AbstractClass * a = reinterpret_cast<AbstractClass *>(0x10);
	AbstractClass * b = reinterpret_cast<AbstractClass *>(0x20);
	manager.Target = a;
	manager.NewTarget = nullptr;
	manager.SetTarget(a);
	if (manager.NewTarget != nullptr) {
		std::printf("FAIL same target queued\n");
		++failures;
	}
	manager.SetTarget(b);
	if (manager.NewTarget != b || manager.Target != a) {
		std::printf("FAIL new target queued\n");
		++failures;
	}
	manager.SetTarget(nullptr);
	if (manager.NewTarget != nullptr) {
		std::printf("FAIL null target queued\n");
		++failures;
	}
	// UpdateTarget: the queued target becomes the target.
	manager.Target = a;
	manager.NewTarget = b;
	if (!manager.UpdateTarget() || manager.Target != b || manager.NewTarget != nullptr) {
		std::printf("FAIL update target\n");
		++failures;
	}
	if (manager.UpdateTarget() || manager.Target != b) {
		std::printf("FAIL update without a queued target\n");
		++failures;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
