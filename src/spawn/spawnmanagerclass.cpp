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

#include "library/beta4.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/gamma3.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "aircraft/aircraftclass.h"
#include "saveload/classids.h"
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
long OPENYR_SYSTEM_CALL SpawnManagerClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0679E981, 0x11D3AD9D, 0x100016BE, 0x6CA1624B.
	*id = ClassIds::SpawnManager;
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
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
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
		// A null `object` (with both targets set) matches an empty node
		// here, and the health of the null unit is read.
		bool alive = false;
		if constexpr (Fixes::Enabled) {
			// FIX SpawnUnlinkNullUnit: the executable reads the matched
			// node's unit unchecked (a null `object` matches an empty
			// node); this treats such a node as lost again.
			alive = node->Unit != nullptr && node->Unit->Health > 0;
		} else {
			alive = node->Unit->Health > 0;
		}
		if (alive && !node->Unit->IsKamikaze && node->IsSpawnMissile != 1) {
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
	// LIBRARY Delta6 InitialSpawnsNumber= (Phobos 0.5): the nodes past it
	// start empty, rebuilt after RegenRate.
	int const initial = Library::Points ? Library::Delta6::Initial_Spawns(owner, SpawnCount) : SpawnCount;
	for (int i = 0; i < SpawnCount; ++i) {
		// A failed allocation ends the loop.
		SpawnControl * const node = new (std::nothrow) SpawnControl;
		if (node == nullptr) {
			break;
		}
		node->SpawnTimer.TimeLeft = 0;                       // +0x10
		node->SpawnTimer.StartTime = Unsorted::CurrentFrame; // +0x08
		if (Library::Points && i >= initial) {
			node->Unit = nullptr;
			node->Status = SpawnControl::Dead;
			StartNodeTimer(node->SpawnTimer, RegenRate);
			SpawnedNodes.AddItem(node);
			continue;
		}
		// Neither the type nor the owner is checked.
		node->Unit = static_cast<AircraftClass *>(SpawnType->CreateObject(Owner->GetOwningHouse())); // type slot 35; slot 15
		if (node->Unit == nullptr) {
			// Quirk kept: the node is neither listed nor freed.
			continue;
		}
		RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
		node->IsSpawnMissile = (SpawnType == rules->V3Rocket.Type || SpawnType == rules->DMisl.Type // +0x4E0, +0x514
			|| SpawnType == rules->CMisl.Type) ? 1 : 0; // +0x548; node +0x14
		if constexpr (Library::Points) {
			// LIBRARY Gamma3 Missile.Custom (0.3): launched as a missile.
			if (Library::Gamma3::Is_Custom_Missile(SpawnType)) {
				node->IsSpawnMissile = 1;
			}
		}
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

// gamemd 0x6B6EA0 SpawnManagerClass::SpawnManagerClass()
SpawnManagerClass::SpawnManagerClass(Registered)
{
	// (SpawnedNodes: no storage, a step of 10, VectorClass's 0x6B8880.)
	UpdateTimer.StartTime = Unsorted::CurrentFrame; // +0x50
	UpdateTimer.TimeLeft = 0;                       // +0x58
	SpawnTimer.StartTime = Unsorted::CurrentFrame;  // +0x5C
	SpawnTimer.TimeLeft = 0;                        // +0x64
	Owner = nullptr;     // +0x24
	SpawnType = nullptr; // +0x28
	SpawnCount = 0;      // +0x2C
	// (Both timers are started again with no time; the clock words take an
	// uninitialized stack word, left alone here.)
	UpdateTimer.StartTime = Unsorted::CurrentFrame;
	UpdateTimer.TimeLeft = 0;
	Target = nullptr;    // +0x68
	NewTarget = nullptr; // +0x6C
	Status = 0;          // +0x70
	SpawnTimer.StartTime = Unsorted::CurrentFrame;
	SpawnTimer.TimeLeft = 0;
	// (RegenRate and ReloadRate are left as they are: zero here.)
	Array.AddItem(this); // inlined
}

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missionclass.h"
#include "types/weapontypeclass.h"

namespace
{

// The anim a cruise missile (the rules' CMisl type) takes off with, and how
// far its launch point lies back from the carrier's FLH: the static at
// 0x840098 ("V3TAKOFF", 0x28, 0x28).
struct TakeOffStruct
{
	char const * Name;
	int X;
	int Y;
};
TakeOffStruct const TakeOff = {"V3TAKOFF", 0x28, 0x28};

// A spawn sent home: back to the carrier, no target, moving (the tail the
// executable shares at 0x6B7663).
void SendHome(AircraftClass * unit, TechnoClass * owner)
{
	AbstractClass * home = owner;
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 (Ares 0.6): a carrier in the air through its
		// cell.
		if (CellClass * const cell = Library::Gamma6::Home_Cell(owner)) {
			home = cell;
		}
	}
	unit->SetDestination(home, true); // slot 288
	unit->SetTarget(nullptr);          // slot 242
	unit->QueueMission(Mission::Move, false); // slot 122
}

// The node's spawn is sent to the neighbour of the carrier's cell on
// `side`, moving.
void SendBeside(AircraftClass * unit, TechnoClass * owner, FacingType side)
{
	CellStruct cell;
	owner->GetMapCoords(&cell); // slot 110
	unit->SetDestination(MapClass::Instance.GetCellAt(cell)->GetNeighbourCell(side), true); // 0x5657A0; 0x481810
	unit->QueueMission(Mission::Move, false);
}

} // namespace

// gamemd 0x6B7230 SpawnManagerClass::Update()
// (The calls' arguments are from the disassembly; the pseudocode loses
// several.)
void SpawnManagerClass::Update()
{
	// The update timer (+0x50), inlined.
	if (SpawnTimeLeft(UpdateTimer) != 0) {
		return;
	}
	StartNodeTimer(UpdateTimer, 10);

	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	// The count is read again after every node.
	for (int index = 0; index < SpawnedNodes.Count; ++index) {
		SpawnControl * const node = SpawnedNodes.Items[index];
		AircraftClass * const unit = node->Unit; // read once
		switch (node->Status) {
		case SpawnControl::Idle: {
			// A launch, when a target waits, the launch timer (+0x5C) has
			// run out, the manager is not attacking already, the
			// carrier's house has its ion-sensitive weapons online, a
			// missile carrier is standing and the carrier is not held by
			// a magnetron.
			if (Target == nullptr) {
				break;
			}
			if (SpawnTimeLeft(SpawnTimer) != 0) {
				break;
			}
			if (Status == 2) {
				break;
			}
			// The owner is not checked for null anywhere here.
			if (Owner->Owner->IonSensitivesShouldBeOffline()) { // +0x21C; 0x53A130
				break;
			}
			// LIBRARY Gamma10 (Ares 1.0): a building's missiles, no locomotor
			// asked.
			if (node->IsSpawnMissile == 1 && (Library::Points ? !Library::Gamma10::Building_Launcher(Owner) : true)) {
				// The carrier's locomotor is read as a foot's (+0x674). The
				// original raises a COM error (0x7DC720 with E_POINTER)
				// for none; here no locomotor is not moving.
				ILocomotion * const locomotor = static_cast<FootClass *>(Owner)->Locomotor;
				if (locomotor != nullptr && (locomotor->Is_Moving() || locomotor->Is_Moving_Now())) { // slots 4, 32
					break;
				}
			}
			if ((Owner->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
				&& static_cast<FootClass *>(Owner)->IsAttackedByLocomotor) { // +0x6AD
				break;
			}
			// The next launch: 9 frames on for a missile carrier, else 20.
			// LIBRARY Delta4 Spawner.DelayFrames= (Phobos 0.4).
			StartNodeTimer(SpawnTimer, Library::Points ? Library::Delta4::Spawn_Delay(Owner)
				: Owner->GetTechnoType()->MissileSpawn ? 9 : 20); // slot 33; +0xD68

			// A missile from a weapon firing in bursts leaves from either
			// side by turns: the burst index is the node's parity while it
			// launches.
			bool burstSet = false;
			if (node->IsSpawnMissile == 1) {
				WeaponTypeClass const * const weapon = Owner->GetWeapon(0)->WeaponType; // slot 254
				if (weapon != nullptr && weapon->Burst > 1) { // +0x9C
					burstSet = true;
					Owner->CurrentBurstIndex = index & 1; // +0x3B8
				}
			}
			node->Status = SpawnControl::Preparing;

			// The launch point: the carrier's FLH (slot 44) for weapon 1
			// when weapon 0 is no Spawner, else for weapon 0; from
			// SecondSpawnOffset while the burst index is odd; 10 leptons
			// up. Weapon 0's type is read unchecked.
			WeaponTypeClass const * const weapon = Owner->GetWeapon(0)->WeaponType;
			int flh = 0;
			if constexpr (Fixes::Enabled) {
				// FIX SpawnLaunchNoWeapon: the executable reads weapon 0's
				// Spawner unchecked (through null without a weapon 0); this
				// counts none as no Spawner.
				flh = (weapon == nullptr || !weapon->Spawner) ? 1 : 0;
			} else {
				flh = !weapon->Spawner ? 1 : 0; // +0x131
			}
			CoordStruct base{0, 0, 0};
			if (Owner->CurrentBurstIndex != 0) {
				base = Owner->GetTechnoType()->SecondSpawnOffset; // +0xDB0
			}
			CoordStruct buffer;
			CoordStruct where = *Owner->GetFLH(&buffer, flh, base);
			where.Z += 10;
			if (SpawnType == rules->CMisl.Type) { // +0x548
				where.X -= TakeOff.X;
				where.Y -= TakeOff.Y;
			}
			// LIBRARY Delta6 Spawner.UseTurretFacing= (Phobos 0.5): the turret's.
			unsigned const raw = Library::Points ? Library::Delta6::Spawn_Facing(Owner, Owner->PrimaryFacing.Current().Raw)
												 : Owner->PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
			unit->Unlimbo(where, static_cast<DirType>((((raw >> 7) + 1) >> 1) & 0xFF)); // slot 54
			if constexpr (Library::Points) {
				// LIBRARY Beta4 fix 91 (NPatch Extended): the carrier's rank.
				Library::Beta4::Missile_Rank(Owner, unit);
			}
			if (SpawnType == rules->CMisl.Type) {
				// The take-off anim at the missile (operator new(0x1C8),
				// 0x421EA0). The original indexes the list with whatever
				// FindIndex answers; without the type no anim is made.
				CoordStruct const at = unit->Location; // +0x9C
				bool own = false;
				if constexpr (Library::Points) {
					// LIBRARY Gamma3 Missile.TakeOffAnim (0.3).
					own = Library::Gamma3::Missile_Anim(SpawnType, true, at, 2, -10);
				}
				if (own) {
				} else {
					int const anim = AnimTypeClass::FindIndex(TakeOff.Name); // 0x427CB0
					if (anim >= 0) {
						new AnimClass(AnimTypeClass::ArrayItems[anim], at, 2, 1, 0x600, -10, false);
					}
				}
			}
			if (burstSet) {
				Owner->CurrentBurstIndex = 0;
			}
			SpawnControl * const launched = SpawnedNodes.Items[index];
			if (launched->IsSpawnMissile == 1) {
				// A missile flies straight at the target.
				UpdateTarget(); // inlined
				unit->SetDestination(Target, true);
				unit->QueueMission(Mission::Move, false);
			} else {
				// An aircraft gathers north of the carrier first.
				SendBeside(unit, Owner, FacingType::North);
			}
			break;
		}
		case SpawnControl::TakeOff:
			// A missile handed to the kamikaze list: its node is given up
			// once its flight time has run out.
			if (SpawnTimeLeft(node->SpawnTimer) == 0) {
				UnlinkPointer(unit);
			}
			break;
		case SpawnControl::Preparing:
			if (node->IsSpawnMissile == 1) {
				break;
			}
			UpdateTarget(); // inlined
			if (Target == nullptr) {
				SendHome(unit, Owner);
				SpawnedNodes.Items[index]->Status = SpawnControl::Returning;
				break;
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta4 Spawner.AttackImmediately= (Phobos 0.4):
				// no waiting for the others.
				if (Library::Delta4::Attacks_At_Once(Owner)) {
					SpawnedNodes.Items[index]->Status = SpawnControl::Attacking;
					unit->SetTarget(Target);
					unit->QueueMission(Mission::Attack, false);
					break;
				}
			}
			// Waiting south of the carrier for the others.
			SendBeside(unit, Owner, FacingType::South);
			break;
		case SpawnControl::Attacking:
			UpdateTarget(); // inlined
			if (unit->Ammo == 0 || Target == nullptr) { // +0x2FC
				SendHome(unit, Owner);
				SpawnedNodes.Items[index]->Status = SpawnControl::Returning;
				break;
			}
			SpawnedNodes.Items[index]->Unit->SetTarget(Target);
			SpawnedNodes.Items[index]->Unit->QueueMission(Mission::Attack, false);
			break;
		case SpawnControl::Returning: {
			UpdateTarget(); // inlined
			// Quirk kept: here ammo must be above 0, where the attacking
			// state only asks for any.
			if (unit->Ammo > 0 && Target != nullptr) {
				SpawnedNodes.Items[index]->Status = SpawnControl::Attacking;
				SpawnedNodes.Items[index]->Unit->SetTarget(Target);
				SpawnedNodes.Items[index]->Unit->QueueMission(Mission::Attack, false);
				break;
			}
			// Landed: in the carrier's cell, less than 20 leptons above it.
			CellStruct ownerCell;
			CellStruct const home = *Owner->GetMapCoords(&ownerCell);
			CellStruct unitCell;
			CellStruct const here = *unit->GetMapCoords(&unitCell);
			// LIBRARY Delta6 (Phobos 0.5's fix): any cell of a building
			// carrier's foundation.
			if (((here.X == home.X && here.Y == home.Y)
					|| (Library::Points && Library::Delta6::Spawn_Home(Owner, here.X - home.X, here.Y - home.Y)))
				&& unit->Location.Z - Owner->Location.Z < 20) { // +0xA4
				unit->Limbo(); // slot 53
				SpawnControl * const landed = SpawnedNodes.Items[index];
				landed->Status = SpawnControl::Reloading;
				StartNodeTimer(landed->SpawnTimer, ReloadRate); // +0x34
				break;
			}
			SendHome(unit, Owner);
			break;
		}
		case SpawnControl::Reloading:
			if (SpawnTimeLeft(node->SpawnTimer) != 0) {
				break;
			}
			// Docked again, rearmed and repaired.
			node->Status = SpawnControl::Idle;
			unit->Ammo = unit->Type->Ammo;            // +0x6C4; +0x684
			unit->Health = unit->Type->Strength;      // +0x6C; +0xA0
			unit->EstimatedHealth = unit->Type->Strength; // +0x70
			break;
		case SpawnControl::Dead: {
			if (SpawnTimeLeft(node->SpawnTimer) != 0) {
				break;
			}
			// A new spawn for the carrier's house (type slot 35; slot 15).
			// A failed allocation goes on with a null object.
			AircraftClass * const spawn = static_cast<AircraftClass *>(SpawnType->CreateObject(Owner->GetOwningHouse()));
			if constexpr (Fixes::Enabled) {
				// FIX SpawnCreateFailed: the executable goes on with the
				// new spawn unchecked (through null when the allocation
				// fails); this leaves the node dead to ask again on the
				// next update.
				if (spawn == nullptr) {
					break;
				}
			}
			node->Unit = spawn;
			node->IsSpawnMissile = (SpawnType == rules->V3Rocket.Type || SpawnType == rules->DMisl.Type // +0x4E0, +0x514
				|| SpawnType == rules->CMisl.Type) ? 1 : 0;
			if constexpr (Library::Points) {
				// LIBRARY Gamma3 Missile.Custom (0.3).
				if (Library::Gamma3::Is_Custom_Missile(SpawnType)) {
					node->IsSpawnMissile = 1;
				}
			}
			node->Unit->Limbo();
			node->Unit->SpawnOwner = Owner; // +0x2D4
			node->Status = SpawnControl::Idle;
			break;
		}
		default:
			// The unnamed state 5.
			break;
		}
	}

	switch (Status) { // +0x70
	case 0:
		// Waiting: a target the carrier can reach starts the launch.
		UpdateTarget(); // inlined
		if (Target != nullptr) {
			if (!Owner->IsCloseEnoughToAttack(Target)) { // slot 235
				ResetTarget();
				return;
			}
			Status = 1;
		}
		return;
	case 1: {
		if (Target == nullptr) {
			ResetTarget();
			return;
		}
		// Launching: until every node is preparing or dead.
		for (int index = 0; index < SpawnedNodes.Count; ++index) {
			int const status = SpawnedNodes.Items[index]->Status;
			// LIBRARY Delta4 Spawner.AttackImmediately= (Phobos 0.4): or
			// attacking already.
			if (status != SpawnControl::Preparing && status != SpawnControl::Dead
				&& !(Library::Points && status == SpawnControl::Attacking && Library::Delta4::Attacks_At_Once(Owner))) {
				return;
			}
		}
		// Then the aircraft attack, and the missiles are handed to the
		// kamikaze list (its own timer restarted with 2 frames each time):
		// a rocket node waits out the rocket's pause and tilt frames (the
		// V3's for the V3 rocket, the dreadnought missile's for the other
		// two), any other gives its missile up at once.
		bool handed = false;
		for (int index = 0; index < SpawnedNodes.Count; ++index) {
			SpawnControl * const node = SpawnedNodes.Items[index];
			if (node->Status != SpawnControl::Preparing) {
				continue;
			}
			AircraftClass * const unit = node->Unit;
			if (!unit->Type->MissileSpawn) { // +0x6C4; +0xD68
				node->Status = SpawnControl::Attacking;
				SpawnedNodes.Items[index]->Unit->SetTarget(Target);
				SpawnedNodes.Items[index]->Unit->QueueMission(Mission::Attack, false);
				continue;
			}
			handed = true;
			Kamikaze::Instance.Add(unit, Target); // 0x54E3B0
			StartNodeTimer(Kamikaze::Instance.UpdateTimer, 2);
			SpawnControl * const missile = SpawnedNodes.Items[index];
			if (missile->IsSpawnMissile == 1) {
				missile->Status = SpawnControl::TakeOff;
				bool timed = false;
				if constexpr (Library::Points) {
					// LIBRARY Gamma3 Missile.Custom (0.3): its own pause and
					// tilt.
					if (RocketStruct const * const own = Library::Gamma3::Custom_Rocket(SpawnType)) {
						StartNodeTimer(missile->SpawnTimer, own->TiltFrames + own->PauseFrames);
						timed = true;
					}
				}
				if (timed) {
				} else {
					RocketStruct const & rocket = SpawnType == rules->V3Rocket.Type ? rules->V3Rocket : rules->DMisl;
					StartNodeTimer(missile->SpawnTimer, rocket.TiltFrames + rocket.PauseFrames); // +0x4B4 + 0x4B0, +0x4E8 + 0x4E4
				}
			} else {
				UnlinkPointer(missile->Unit);
			}
		}
		if (handed) {
			ResetTarget();
		}
		Status = 2;
		return;
	}
	case 2: {
		// Attacking: until no spawn attacks or returns any more.
		bool done = true;
		for (int index = 0; index < SpawnedNodes.Count; ++index) {
			int const status = SpawnedNodes.Items[index]->Status;
			if (status == SpawnControl::Attacking || status == SpawnControl::Returning) {
				done = false;
			}
		}
		if (done) {
			Status = 0;
		}
		return;
	}
	default:
		return;
	}
}

#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

namespace
{

// gamemd 0x6B83A0 DynamicVectorClass<SpawnControl *>::DynamicVectorClass(int, SpawnControl * *)
// The loading constructor's node list, made anew over the old one:
// VectorClass's constructor (no items of its own for a capacity of 0, the
// given or a new block otherwise), then growing by 10 from Count 0. Here
// the vector frees what it held; the loading path's object holds nothing.
void ConstructNodes(DynamicVectorClass<SpawnControl *> & nodes, int capacity, SpawnControl ** items)
{
	nodes.Clear();
	if (capacity != 0) {
		nodes.SetCapacity(capacity, items);
	}
	nodes.CapacityIncrement = 10;
	nodes.Count = 0;
}

} // namespace

// gamemd 0x6B7F10 SpawnManagerClass::Load(IStream *)
long OPENYR_SYSTEM_CALL SpawnManagerClass::Load(IStream * stream)
{
	long result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The loading constructor: AbstractClass's (0x4101C0), the node list
	// (0x6B83A0), the update timer started at 0 frames by hand and the
	// launch timer by CDTimerClass::Start (0x46B640): their saved times
	// are lost.
	ConstructNodes(SpawnedNodes, 0, nullptr);
	UpdateTimer.StartTime = Unsorted::CurrentFrame; // +0x50
	UpdateTimer.TimeLeft = 0;                       // +0x58
	SpawnTimer.Start(0);                            // +0x5C
	// Modelling: the executable reads into an uninitialised word, so a
	// stream that delivers fewer than 4 bytes leaves it what the stack
	// held, which cannot be had; the count is 0 here then.
	int count = 0;
	result = stream->Read(&count, 4, nullptr); // slot +0x0C
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// VectorClass's constructor (0x6B8880) again, then a step of 10.
	ConstructNodes(SpawnedNodes, 0, nullptr);
	for (int i = 0; i < count; ++i) {
		// A new node (0x7C8E17) with its timer started at 0 frames, then
		// the saved 0x18 bytes read over it: the spawn's old address, the
		// state, the timer and the missile flag. The node is kept when the
		// read fails (a leak), as in the executable.
		SpawnControl * const node = new SpawnControl;
		node->SpawnTimer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
		node->SpawnTimer.TimeLeft = 0;
		unsigned char bytes[0x18] = {};
		result = stream->Read(bytes, 0x18, nullptr);
		if (static_cast<int>(result) < 0) {
			if constexpr (Fixes::Enabled) {
				// FIX SpawnLoadNodeLeak: the executable keeps the node when
				// the read fails (a leak); this frees it.
				delete node;
			}
			return result;
		}
		using namespace TriggerImage;
		node->Unit = FromId<AircraftClass>(Get32(bytes, 0x00));
		node->Status = static_cast<int>(Get32(bytes, 0x04));
		node->SpawnTimer.StartTime = static_cast<int>(Get32(bytes, 0x08));
		node->SpawnTimer.Clock = static_cast<int>(Get32(bytes, 0x0C));
		node->SpawnTimer.TimeLeft = static_cast<int>(Get32(bytes, 0x10));
		node->IsSpawnMissile = static_cast<int>(Get32(bytes, 0x14));
		// Inline AddItem. A node the vector cannot take is lost, as in the
		// executable.
		SpawnedNodes.AddItem(node);
	}
	// Every node's spawn (the node's first word), then the owner, the spawn
	// type and both targets, to the swizzle manager (0x6CF240 on
	// 0xB0C110). The executable walks `count` items unchecked (past the
	// nodes the vector holds when it could not take one).
	for (int i = 0; i < count; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX SpawnLoadSwizzleBound: the executable walks the saved
			// count, past the nodes the vector holds when it could not take
			// one (a read past its items); this stops at the vector's
			// count.
			if (i >= SpawnedNodes.Count) {
				break;
			}
		}
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(SpawnedNodes.Items[i])); // the node's first word, Unit
	}
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));     // +0x24
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&SpawnType)); // +0x28
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Target));    // +0x68
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NewTarget)); // +0x6C
	return result;
}

// gamemd 0x6B80B0 SpawnManagerClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL SpawnManagerClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int const count = SpawnedNodes.Count; // +0x48
	result = stream->Write(&count, 4, nullptr); // slot +0x10
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		// The node's 0x18 bytes as they are.
		using namespace TriggerImage;
		SpawnControl const * const node = SpawnedNodes.Items[i];
		unsigned char bytes[0x18];
		Put32(bytes, 0x00, IdOf(node->Unit));
		Put32(bytes, 0x04, static_cast<unsigned>(node->Status));
		Put32(bytes, 0x08, static_cast<unsigned>(node->SpawnTimer.StartTime));
		Put32(bytes, 0x0C, static_cast<unsigned>(node->SpawnTimer.Clock));
		Put32(bytes, 0x10, static_cast<unsigned>(node->SpawnTimer.TimeLeft));
		Put32(bytes, 0x14, static_cast<unsigned>(node->IsSpawnMissile));
		result = stream->Write(bytes, 0x18, nullptr);
		if (static_cast<int>(result) < 0) {
			break;
		}
	}
	return result;
}

void SpawnManagerClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Owner));
	Put32(image, 0x28, IdOf(SpawnType));
	Put32(image, 0x2C, static_cast<unsigned>(SpawnCount));
	Put32(image, 0x30, static_cast<unsigned>(RegenRate));
	Put32(image, 0x34, static_cast<unsigned>(ReloadRate));
	// The node vector's words (its vtable at +0x38 stays zero); a load
	// makes the vector anew, so they are never read back.
	Put32(image, 0x3C, IdOf(SpawnedNodes.Items));
	Put32(image, 0x40, static_cast<unsigned>(SpawnedNodes.Capacity));
	image[0x44] = SpawnedNodes.IsInitialized ? 1 : 0;
	image[0x45] = SpawnedNodes.IsAllocated ? 1 : 0;
	Put32(image, 0x48, static_cast<unsigned>(SpawnedNodes.Count));
	Put32(image, 0x4C, static_cast<unsigned>(SpawnedNodes.CapacityIncrement));
	Put32(image, 0x50, static_cast<unsigned>(UpdateTimer.StartTime));
	Put32(image, 0x54, static_cast<unsigned>(UpdateTimer.Clock));
	Put32(image, 0x58, static_cast<unsigned>(UpdateTimer.TimeLeft));
	Put32(image, 0x5C, static_cast<unsigned>(SpawnTimer.StartTime));
	Put32(image, 0x60, static_cast<unsigned>(SpawnTimer.Clock));
	Put32(image, 0x64, static_cast<unsigned>(SpawnTimer.TimeLeft));
	Put32(image, 0x68, IdOf(Target));
	Put32(image, 0x6C, IdOf(NewTarget));
	Put32(image, 0x70, static_cast<unsigned>(Status));
}

void SpawnManagerClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	Owner = FromId<TechnoClass>(Get32(image, 0x24)); // an id until swizzled
	SpawnType = FromId<AircraftTypeClass>(Get32(image, 0x28));
	SpawnCount = static_cast<int>(Get32(image, 0x2C));
	RegenRate = static_cast<int>(Get32(image, 0x30));
	ReloadRate = static_cast<int>(Get32(image, 0x34));
	// The node vector (+0x38 .. +0x4F) is made anew by Load.
	UpdateTimer.StartTime = static_cast<int>(Get32(image, 0x50));
	UpdateTimer.Clock = static_cast<int>(Get32(image, 0x54));
	UpdateTimer.TimeLeft = static_cast<int>(Get32(image, 0x58));
	SpawnTimer.StartTime = static_cast<int>(Get32(image, 0x5C));
	SpawnTimer.Clock = static_cast<int>(Get32(image, 0x60));
	SpawnTimer.TimeLeft = static_cast<int>(Get32(image, 0x64));
	Target = FromId<AbstractClass>(Get32(image, 0x68));
	NewTarget = FromId<AbstractClass>(Get32(image, 0x6C));
	Status = static_cast<int>(Get32(image, 0x70));
}

// gamemd 0x6B6FA0 SpawnManagerClass::SpawnManagerClass(noinit_t) (?)
void SpawnManagerClass::ConstructLoading()
{
	// AbstractClass's no-init constructor (0x4101C0) sets the vtables
	// only. SpawnedNodes (+0x38): vtable 0x7F36B4, Items (+0x3C) and
	// Capacity (+0x40) 0, IsInitialized (+0x44) true, IsAllocated (+0x45)
	// false, Count (+0x48) 0, CapacityIncrement (+0x4C) 10.
	SpawnedNodes.Clear();
	SpawnedNodes.CapacityIncrement = 10;
	UpdateTimer.StartTime = Unsorted::CurrentFrame; // +0x50; 0xA8ED84
	UpdateTimer.TimeLeft = 0;                       // +0x58
	SpawnTimer.StartTime = Unsorted::CurrentFrame;  // +0x5C
	SpawnTimer.TimeLeft = 0;                        // +0x64
	// The four vtable words (0x7F3650, 0x7F3634, 0x7F362C, 0x7F3624) are
	// the language's part.
}
