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
	for (int i = 0; i < SpawnedNodes.Count; ++i) {
		if (SpawnedNodes.Items[i]->Status != SpawnControl::Dead) {
			++alive;
		}
	}
	return alive;
}

// gamemd 0x6B7D50 SpawnManagerClass::CountDockedSpawns() const
int SpawnManagerClass::CountDockedSpawns() const
{
	int docked = 0;
	for (int i = 0; i < SpawnedNodes.Count; ++i) {
		int status = SpawnedNodes.Items[i]->Status;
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
	for (int i = 0; i < SpawnedNodes.Count; ++i) {
		SpawnControl const * node = SpawnedNodes.Items[i];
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
	crc(SpawnedNodes.Count);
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

	for (int index = SpawnedNodes.Count - 1; index >= 0; --index) {
		SpawnControl * const node = SpawnedNodes.Items[index];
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
	for (int index = 0; index < SpawnedNodes.Count; ++index) {
		SpawnControl * const node = SpawnedNodes.Items[index];
		if (node->Status == SpawnControl::Preparing && node->Unit->Type->MissileSpawn) {
			Kamikaze::Instance.Add(node->Unit, Target);
			// The kamikaze list's own timer (0xABC5F8) restarts with 2
			// frames, on every missile handed over.
			StartNodeTimer(Kamikaze::Instance.UpdateTimer, 2);
			// The unit is read from the node again. A missile that still
			// has health, is no kamikaze and whose node is not flagged as
			// a missile stays in its node.
			UnlinkPointer(SpawnedNodes.Items[index]->Unit);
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
	for (int index = SpawnedNodes.Count - 1; index >= 0; --index) {
		SpawnControl * const node = SpawnedNodes.Items[index];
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

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SpawnControl *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x6B8740 VectorClass<SpawnControl *>::~VectorClass() (deleting)
// gamemd 0x6B8790 DynamicVectorClass<SpawnControl *>::~DynamicVectorClass() (deleting)
template VectorClass<SpawnControl *>::~VectorClass();
// gamemd 0x6B8220 VectorClass<SpawnControl *>::operator==(VectorClass<SpawnControl *> const &) const
template bool VectorClass<SpawnControl *>::operator==(VectorClass<SpawnControl *> const &) const;
// gamemd 0x6B8260 VectorClass<SpawnControl *>::SetCapacity(int, SpawnControl * *)
template bool VectorClass<SpawnControl *>::SetCapacity(int, SpawnControl * *);
// gamemd 0x6B8400 DynamicVectorClass<SpawnControl *>::SetCapacity(int, SpawnControl * *)
template bool DynamicVectorClass<SpawnControl *>::SetCapacity(int, SpawnControl * *);
// gamemd 0x6B8310 VectorClass<SpawnControl *>::Clear()
template void VectorClass<SpawnControl *>::Clear();
// gamemd 0x6B8160 DynamicVectorClass<SpawnControl *>::Clear()
template void DynamicVectorClass<SpawnControl *>::Clear();
// gamemd 0x6B8340 VectorClass<SpawnControl *>::FindItemIndex(SpawnControl * const &) const
template int VectorClass<SpawnControl *>::FindItemIndex(SpawnControl * const &) const;
// gamemd 0x6B84B0 DynamicVectorClass<SpawnControl *>::FindItemIndex(SpawnControl * const &) const
template int DynamicVectorClass<SpawnControl *>::FindItemIndex(SpawnControl * const &) const;
// gamemd 0x6B8380 VectorClass<SpawnControl *>::GetItemIndex(SpawnControl * const *) const
// gamemd 0x6B8190 VectorClass<SpawnControl *>::GetItemIndex(SpawnControl * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SpawnControl *>::GetItemIndex(SpawnControl * const *) const;
// gamemd 0x6B81B0 VectorClass<SpawnControl *>::GetItem(int) const
template SpawnControl * VectorClass<SpawnControl *>::GetItem(int) const;

// The vector functions the executable holds for SpawnManagerClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x6B87E0 VectorClass<SpawnManagerClass *>::~VectorClass() (deleting)
// gamemd 0x6B8830 DynamicVectorClass<SpawnManagerClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SpawnManagerClass *>::~VectorClass();
// gamemd 0x6B84E0 VectorClass<SpawnManagerClass *>::operator==(VectorClass<SpawnManagerClass *> const &) const
template bool VectorClass<SpawnManagerClass *>::operator==(VectorClass<SpawnManagerClass *> const &) const;
// gamemd 0x6B8520 VectorClass<SpawnManagerClass *>::SetCapacity(int, SpawnManagerClass * *)
template bool VectorClass<SpawnManagerClass *>::SetCapacity(int, SpawnManagerClass * *);
// gamemd 0x6B8660 DynamicVectorClass<SpawnManagerClass *>::SetCapacity(int, SpawnManagerClass * *)
template bool DynamicVectorClass<SpawnManagerClass *>::SetCapacity(int, SpawnManagerClass * *);
// gamemd 0x6B85D0 VectorClass<SpawnManagerClass *>::Clear()
template void VectorClass<SpawnManagerClass *>::Clear();
// gamemd 0x6B81C0 DynamicVectorClass<SpawnManagerClass *>::Clear()
template void DynamicVectorClass<SpawnManagerClass *>::Clear();
// gamemd 0x6B8600 VectorClass<SpawnManagerClass *>::FindItemIndex(SpawnManagerClass * const &) const
template int VectorClass<SpawnManagerClass *>::FindItemIndex(SpawnManagerClass * const &) const;
// gamemd 0x6B8710 DynamicVectorClass<SpawnManagerClass *>::FindItemIndex(SpawnManagerClass * const &) const
template int DynamicVectorClass<SpawnManagerClass *>::FindItemIndex(SpawnManagerClass * const &) const;
// gamemd 0x6B8640 VectorClass<SpawnManagerClass *>::GetItemIndex(SpawnManagerClass * const *) const
// gamemd 0x6B81F0 VectorClass<SpawnManagerClass *>::GetItemIndex(SpawnManagerClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SpawnManagerClass *>::GetItemIndex(SpawnManagerClass * const *) const;
// gamemd 0x6B8210 VectorClass<SpawnManagerClass *>::GetItem(int) const
template SpawnManagerClass * VectorClass<SpawnManagerClass *>::GetItem(int) const;

#include "aircrafttype/aircrafttypeclass.h"
#include "game/initialvalues.h"
#include "rules/rulesclass.h"

#include <new>

DynamicVectorClass<SpawnManagerClass *> & SpawnManagerClass::Array = InitialValues::SpawnManagerClass_Array; // 0xB0B880

// gamemd 0x6B8880 VectorClass<SpawnControl *>::VectorClass(int, SpawnControl **)
template VectorClass<SpawnControl *>::VectorClass(int, SpawnControl **);

// gamemd 0x6B6C90 SpawnManagerClass::SpawnManagerClass(TechnoClass*, AircraftTypeClass*, int, int, int)
SpawnManagerClass::SpawnManagerClass(TechnoClass * owner, AircraftTypeClass * spawnType, int spawnCount, int regenRate,
	int reloadRate)
{
	// (SpawnedNodes: no storage, a step of 10.)
	UpdateTimer.StartTime = Unsorted::CurrentFrame; // +0x50
	UpdateTimer.TimeLeft = 0;                       // +0x58
	SpawnTimer.StartTime = Unsorted::CurrentFrame;  // +0x5C
	SpawnTimer.TimeLeft = 0;                        // +0x64
	SpawnType = spawnType;   // +0x28
	Owner = owner;           // +0x24
	SpawnCount = spawnCount; // +0x2C
	RegenRate = regenRate;   // +0x30
	ReloadRate = reloadRate; // +0x34
	for (int i = 0; i < SpawnCount; ++i) {
		// A failed allocation ends the loop.
		SpawnControl * const node = new (std::nothrow) SpawnControl;
		if (node == nullptr) {
			break;
		}
		node->SpawnTimer.TimeLeft = 0;                       // +0x10
		node->SpawnTimer.StartTime = Unsorted::CurrentFrame; // +0x08
		// Neither the type nor the owner is checked.
		node->Unit = static_cast<AircraftClass *>(SpawnType->CreateObject(Owner->GetOwningHouse())); // type slot 35; slot 15
		if (node->Unit == nullptr) {
			// Quirk kept: the node is neither listed nor freed.
			continue;
		}
		RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
		node->IsSpawnMissile = (SpawnType == rules->V3Rocket.Type || SpawnType == rules->DMisl.Type // +0x4E0, +0x514
			|| SpawnType == rules->CMisl.Type) ? 1 : 0; // +0x548; node +0x14
		node->Unit->Limbo(); // slot 53
		node->Unit->SpawnOwner = Owner; // +0x2D4
		node->Status = SpawnControl::Idle; // +0x04
		node->SpawnTimer.StartTime = Unsorted::CurrentFrame;
		// (The clock word +0x0C takes an uninitialized stack word in the
		// original; left alone here.)
		node->SpawnTimer.TimeLeft = 0;
		SpawnedNodes.AddItem(node); // inlined
	}
	UpdateTimer.StartTime = Unsorted::CurrentFrame;
	UpdateTimer.TimeLeft = 20;
	Target = nullptr;    // +0x68
	NewTarget = nullptr; // +0x6C
	Status = 0;          // +0x70
	SpawnTimer.StartTime = Unsorted::CurrentFrame;
	SpawnTimer.TimeLeft = 0;
	Array.AddItem(this); // inlined
}

// gamemd 0x6B7010 SpawnManagerClass::~SpawnManagerClass()
// gamemd 0x6B8140 SpawnManagerClass::~SpawnManagerClass() (deleting)
SpawnManagerClass::~SpawnManagerClass()
{
	if (Game::IsActive) { // 0xA8E9A0
		KillNodes(); // 0x6B7100
	}
	for (int i = SpawnedNodes.Count - 1; i >= 0; --i) {
		if (SpawnedNodes.Items[i] != nullptr) {
			delete SpawnedNodes.Items[i];
		}
	}
	// The vector is cleared and then given its old capacity back (slots 3
	// and 2) before its own destructor frees it.
	int const capacity = SpawnedNodes.Capacity; // +0x40
	SpawnedNodes.Clear();
	SpawnedNodes.SetCapacity(capacity, nullptr);
	SpawnManagerClass * self = this;
	int const listed = Array.FindItemIndex(self); // slot 4
	if (listed != -1) {
		Array.RemoveItem(listed); // inlined
	}
	// (The vector's destructor and AbstractClass's 0x4101F0 follow.)
}
