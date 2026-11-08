#include "spawn/spawnmanagerclass.h"

// gamemd 0x6B7B90 SpawnManagerClass::SetTarget(AbstractClass * target)
void SpawnManagerClass::SetTarget(AbstractClass * target)
{
	if (target != Target) {
		NewTarget = target;
	}
}

// gamemd 0x6B7D30 SpawnManagerClass::CountAliveSpawns() const
int SpawnManagerClass::CountAliveSpawns() const
{
	int alive = 0;
	for (int i = 0; i < SpawnedNodes_Count; ++i) {
		if (SpawnedNodes_Items[i]->Status != SpawnControl::Dead) {
			++alive;
		}
	}
	return alive;
}

// gamemd 0x6B7D50 SpawnManagerClass::CountDockedSpawns() const
int SpawnManagerClass::CountDockedSpawns() const
{
	int docked = 0;
	for (int i = 0; i < SpawnedNodes_Count; ++i) {
		int status = SpawnedNodes_Items[i]->Status;
		if (status == SpawnControl::Reloading || status == SpawnControl::Idle) {
			++docked;
		}
	}
	return docked;
}

// gamemd 0x6B7C40 SpawnManagerClass::UpdateTarget()
bool SpawnManagerClass::UpdateTarget()
{
	if (NewTarget != nullptr) {
		Target = NewTarget;
		NewTarget = nullptr;
		return true;
	}
	return false;
}
