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

#include "aircraft/aircraftclass.h"
#include "types/technotypeclass.h"

// gamemd 0x6B7D80 SpawnManagerClass::CountLaunchingSpawns()
int SpawnManagerClass::CountLaunchingSpawns() const
{
	int launching = 0;
	for (int i = 0; i < SpawnedNodes_Count; ++i) {
		SpawnControl const * node = SpawnedNodes_Items[i];
		int const status = node->Status;
		if (status == SpawnControl::TakeOff) {
			++launching;
		}
		// A preparing missile that is on the map counts as well (its type is
		// fetched through the aircraft's slot 33).
		if (status == SpawnControl::Preparing) {
			AircraftClass const * unit = node->Unit;
			if (unit != nullptr && !unit->InLimbo && unit->GetTechnoType()->MissileSpawn) {
				++launching;
			}
		}
	}
	return launching;
}

// gamemd 0x6B7ED0 SpawnManagerClass::GetClassID(ClassID *) const
long SpawnManagerClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0679E981, 0x11D3AD9D, 0x100016BE, 0x6CA1624B.
	*id = ClassID{0x0679E981, 0xAD9D, 0x11D3, {0xBE, 0x16, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}};
	return 0;
}

#include "aircrafttype/aircrafttypeclass.h"
#include "game/globals.h"
#include "runtime/crc.h"
#include "techno/technoclass.h"

namespace
{

// CDTimerClass::GetTimeLeft, inlined at each use in the executable: the
// frames left, none once the timer has run out; the stored count while
// the timer is stopped (StartTime -1).
int SpawnTimeLeft(CDTimerClass const & timer)
{
	int remaining = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - timer.StartTime;
		remaining = elapsed < remaining ? remaining - elapsed : 0;
	}
	return remaining;
}

} // namespace

// gamemd 0x6B7DE0 SpawnManagerClass::ComputeCRC(CRCEngine &) const
void SpawnManagerClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	crc(Status);
	if (NewTarget != nullptr) {
		crc(NewTarget->Fetch_ID());
	}
	if (Target != nullptr) {
		crc(Target->Fetch_ID());
	}
	crc(SpawnTimeLeft(SpawnTimer));
	crc(SpawnTimeLeft(UpdateTimer));
	crc(SpawnedNodes_Count);
	crc(SpawnCount);
	if (SpawnType != nullptr) {
		crc(SpawnType->Fetch_ID());
	}
	if (Owner != nullptr) {
		crc(Owner->Fetch_ID());
	}
}
