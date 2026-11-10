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

#include "kamikaze/kamikaze.h"

namespace
{

// CDTimerClass::Start inlined: the timer starts now with `duration` frames.
// The executable also stores an uninitialized stack word in the clock slot
// (+0x04), which carries no data: left alone here.
void StartNodeTimer(CDTimerClass & timer, int duration)
{
	timer.StartTime = Unsorted::CurrentFrame;
	timer.TimeLeft = duration;
}

} // namespace

// gamemd 0x6B7100 SpawnManagerClass::KillNodes()
void SpawnManagerClass::KillNodes()
{
	// The owner is not checked for null.
	int const duration = (Owner->Health < 1 || !Owner->IsAlive) ? RegenRate : 0;

	for (int index = SpawnedNodes_Count - 1; index >= 0; --index) {
		SpawnControl * const node = SpawnedNodes_Items[index];
		int const status = node->Status;
		if (status == SpawnControl::Dead) {
			continue;
		}
		if (status == SpawnControl::Idle || status == SpawnControl::Reloading) {
			node->Status = SpawnControl::Dead;
			node->Unit->UnInit(); // slot 62; a docked node's unit is not checked for null
			node->Unit = nullptr;
		} else if (status == SpawnControl::TakeOff) {
			Kamikaze::Instance.Remove(node->Unit);
			node->Status = SpawnControl::Dead;
			node->Unit->UnInit();
			node->Unit = nullptr;
		} else {
			// Preparing, attacking, returning (and the unnamed state 5):
			// the spawn flies on by itself and crashes into the target.
			node->Status = SpawnControl::Dead;
			Kamikaze::Instance.Add(node->Unit, Target);
			node->Unit = nullptr;
		}
		StartNodeTimer(node->SpawnTimer, duration);
	}
}

// gamemd 0x6B7BB0 SpawnManagerClass::ResetTarget()
void SpawnManagerClass::ResetTarget()
{
	// The count is read again on every pass.
	for (int index = 0; index < SpawnedNodes_Count; ++index) {
		SpawnControl * const node = SpawnedNodes_Items[index];
		if (node->Status == SpawnControl::Preparing && node->Unit->Type->MissileSpawn) {
			Kamikaze::Instance.Add(node->Unit, Target);
			// The kamikaze list's own timer (0xABC5F8) restarts with 2
			// frames, on every missile handed over.
			StartNodeTimer(Kamikaze::Instance.UpdateTimer, 2);
			// The unit is read from the node again. A missile that still
			// has health, is no kamikaze and whose node is not flagged as
			// a missile stays in its node.
			UnlinkPointer(SpawnedNodes_Items[index]->Unit);
		}
	}
	Status = 0;
	NewTarget = nullptr;
	Target = nullptr;
}

// gamemd 0x6B7C60 SpawnManagerClass::UnlinkPointer(AbstractClass*)
void SpawnManagerClass::UnlinkPointer(AbstractClass * object)
{
	if (object == Target) {
		Target = nullptr;
		if (NewTarget == nullptr) {
			ResetTarget();
		}
		return;
	}
	if (object == NewTarget) {
		NewTarget = nullptr;
		return;
	}
	for (int index = SpawnedNodes_Count - 1; index >= 0; --index) {
		SpawnControl * const node = SpawnedNodes_Items[index];
		if (object != static_cast<AbstractClass *>(node->Unit)) {
			continue;
		}
		// Deliberate change: a null `object` (with both targets set)
		// matches an empty node here and the executable then reads the
		// health of a null unit. Such a node is treated as lost again.
		if (node->Unit != nullptr && node->Unit->Health > 0 && !node->Unit->IsKamikaze
			&& node->IsSpawnMissile != 1) {
			return;
		}
		node->Unit = nullptr;
		node->Status = SpawnControl::Dead;
		StartNodeTimer(node->SpawnTimer, RegenRate);
		return;
	}
	if (object == static_cast<AbstractClass *>(Owner)) {
		KillNodes();
		ResetTarget();
	}
}
