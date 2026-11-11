#include "spawn/slavemanagerclass.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"

// gamemd 0x6B1130 SlaveManagerClass::GetClassID(ClassID *) const (?)
long SlaveManagerClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x335AAFE4, 0x11D52DA6, 0x100022BE, 0x6CA1624B.
	*id = ClassID{0x335AAFE4, 0x2DA6, 0x11D5, {0xBE, 0x22, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}};
	return 0;
}

// gamemd 0x6B10F0 SlaveManagerClass::ComputeCRC(CRCEngine &) const (?)
void SlaveManagerClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	crc(State);
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) {
		crc(SlaveNodes.Items[i]->State);
	}
}

// gamemd 0x6AF650 SlaveManagerClass::CreateSlave(SlaveControl*)
void SlaveManagerClass::CreateSlave(SlaveControl * node)
{
	HouseClass * const house = Owner->GetOwningHouse();
	// The type's CreateObject answers an infantryman (the type is an
	// InfantryTypeClass); the node takes the pointer unconverted.
	InfantryClass * const slave = static_cast<InfantryClass *>(SlaveType->CreateObject(house));
	node->Slave = slave;
	if (slave != nullptr) {
		slave->Limbo();
		node->Slave->SlaveOwner = Owner;
		node->State = SlaveControl::Unknown;
		// A timer start of 0 frames: the middle word is whatever the stack
		// held in the original and is left alone here.
		node->RespawnTimer.StartTime = Unsorted::CurrentFrame;
		node->RespawnTimer.TimeLeft = 0;
	}
}

// gamemd 0x6B0A20 SlaveManagerClass::LostSlave(InfantryClass*)
void SlaveManagerClass::LostSlave(InfantryClass * slave)
{
	// The last node holding the slave; every node is dereferenced.
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) {
		if (SlaveNodes.Items[i]->Slave != slave) {
			continue;
		}
		SlaveControl * const node = SlaveNodes.Items[i];
		// Asking about a null slave finds the first empty node from the
		// end and restarts its countdown.
		if (node->Slave != nullptr) {
			node->Slave->SlaveOwner = nullptr;
		}
		node->Slave = nullptr;
		node->State = SlaveControl::Dead;
		// The middle word of the timer comes off the stack in the original
		// and is left alone here.
		node->RespawnTimer.StartTime = Unsorted::CurrentFrame;
		node->RespawnTimer.TimeLeft = RegenRate;
		return;
	}
}

// gamemd 0x6B0C80 SlaveManagerClass::AllGuard()
void SlaveManagerClass::AllGuard()
{
	State = Ready;
	LastScanFrame = Unsorted::CurrentFrame;
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) {
		SlaveControl const * const node = SlaveNodes.Items[i];
		InfantryClass * const slave = node->Slave;
		if (node->State != SlaveControl::Dead && slave != nullptr) {
			slave->Guard();
		}
	}
}

// gamemd 0x6B0D60 SlaveManagerClass::Deploy2()
void SlaveManagerClass::Deploy2()
{
	if (State != Ready) {
		return;
	}
	State = Working;
	// No further look for ore while deployed.
	LastScanFrame = 0x7FFFFFFF;
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) {
		SlaveControl const * const node = SlaveNodes.Items[i];
		InfantryClass * const slave = node->Slave;
		if (node->State != SlaveControl::Dead && slave != nullptr) {
			slave->Guard();
		}
	}
}

// gamemd 0x6B1020 SlaveManagerClass::ShouldWakeUpNow()
bool SlaveManagerClass::ShouldWakeUpNow()
{
	if (Owner == nullptr || State != Ready) {
		return false;
	}
	if (!Owner->Owner->IsHumanPlayer) {
		return true;
	}
	if (Owner->GetCell()->Land == LandType::Tiberium) {
		return true;
	}
	RulesClass const & rules = *RulesClass::Instance;
	if (rules.SlaveMinerKickFrameDelay + LastScanFrame < Unsorted::CurrentFrame) {
		// The scan radius in cells: the leptons divided by 256 toward zero.
		CellStruct found;
		CellStruct const * const cell = Owner->ScanForTiberium(&found, rules.SlaveMinerShortScan / 256, 0);
		// The cell 0xB0B5B8 holds (0, 0) says "none found".
		if (cell->X != InitialValues::g_b0b5b8 || cell->Y != InitialValues::g_b0b5ba) {
			return true;
		}
	}
	return false;
}

#include "audio/vocclass.h"
#include "housetype/housetypeclass.h"
#include "side/sideclass.h"

// gamemd 0x6B0AE0 SlaveManagerClass::Killed(TechnoClass*, HouseClass*)
void SlaveManagerClass::Killed(TechnoClass * killer, HouseClass * houseKiller)
{
	if (Owner == nullptr) {
		return;
	}
	// The first house of the Civilian side, looked for whether or not it
	// is needed; the house count is read before the side is looked up.
	int const houseCount = HouseClass::ArrayCount;
	HouseClass * civilian = nullptr;
	int const side = SideClass::FindIndex("Civilian");
	for (int i = 0; i < houseCount; ++i) {
		if (HouseClass::ArrayItems[i]->Type->SideIndex == side) {
			civilian = HouseClass::ArrayItems[i];
			break;
		}
	}
	InfantryClass * firstFreed = nullptr;
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) {
		InfantryClass * const slave = SlaveNodes.Items[i]->Slave;
		if (slave == nullptr || !Game::IsActive) {
			continue;
		}
		slave->SlaveOwner = nullptr;
		if (slave->InLimbo) {
			slave->RegisterDestruction(killer);
			slave->UnInit();
			continue;
		}
		HouseClass * house;
		if (killer == nullptr) {
			house = houseKiller;
			if (houseKiller == nullptr) {
				house = civilian;
				if (civilian == nullptr) {
					int damage = slave->Health;
					slave->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, false, false, nullptr); // slot 91
					continue;
				}
			}
		} else {
			house = killer->Owner;
		}
		slave->SetOwningHouse(house, true); // slot 245
		slave->Guard();
		slave->Cheer(true);
		if (firstFreed == nullptr) {
			firstFreed = slave;
		}
	}
	if (Game::IsActive && firstFreed != nullptr && Unsorted::ScenarioInit == 0
		&& RulesClass::Instance->SlavesFreeSound != -1) {
		CoordStruct const where = firstFreed->Location;
		VocClass::PlayAt(RulesClass::Instance->SlavesFreeSound, where, nullptr);
	}
	Owner = nullptr;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SlaveControl *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x6B1930 VectorClass<SlaveControl *>::~VectorClass() (deleting)
// gamemd 0x6B1980 DynamicVectorClass<SlaveControl *>::~DynamicVectorClass() (deleting)
template VectorClass<SlaveControl *>::~VectorClass();
// gamemd 0x6B1470 VectorClass<SlaveControl *>::operator==(VectorClass<SlaveControl *> const &) const
template bool VectorClass<SlaveControl *>::operator==(VectorClass<SlaveControl *> const &) const;
// gamemd 0x6B14B0 VectorClass<SlaveControl *>::SetCapacity(int, SlaveControl * *)
template bool VectorClass<SlaveControl *>::SetCapacity(int, SlaveControl * *);
// gamemd 0x6B15F0 DynamicVectorClass<SlaveControl *>::SetCapacity(int, SlaveControl * *)
template bool DynamicVectorClass<SlaveControl *>::SetCapacity(int, SlaveControl * *);
// gamemd 0x6B1560 VectorClass<SlaveControl *>::Clear()
template void VectorClass<SlaveControl *>::Clear();
// gamemd 0x6B13B0 DynamicVectorClass<SlaveControl *>::Clear()
template void DynamicVectorClass<SlaveControl *>::Clear();
// gamemd 0x6B1590 VectorClass<SlaveControl *>::FindItemIndex(SlaveControl * const &) const
template int VectorClass<SlaveControl *>::FindItemIndex(SlaveControl * const &) const;
// gamemd 0x6B16A0 DynamicVectorClass<SlaveControl *>::FindItemIndex(SlaveControl * const &) const
template int DynamicVectorClass<SlaveControl *>::FindItemIndex(SlaveControl * const &) const;
// gamemd 0x6B15D0 VectorClass<SlaveControl *>::GetItemIndex(SlaveControl * const *) const
// gamemd 0x6B13E0 VectorClass<SlaveControl *>::GetItemIndex(SlaveControl * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SlaveControl *>::GetItemIndex(SlaveControl * const *) const;
// gamemd 0x6B1400 VectorClass<SlaveControl *>::GetItem(int) const
template SlaveControl * VectorClass<SlaveControl *>::GetItem(int) const;

// The vector functions the executable holds for SlaveManagerClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x6B19D0 VectorClass<SlaveManagerClass *>::~VectorClass() (deleting)
// gamemd 0x6B1A20 DynamicVectorClass<SlaveManagerClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SlaveManagerClass *>::~VectorClass();
// gamemd 0x6B16D0 VectorClass<SlaveManagerClass *>::operator==(VectorClass<SlaveManagerClass *> const &) const
template bool VectorClass<SlaveManagerClass *>::operator==(VectorClass<SlaveManagerClass *> const &) const;
// gamemd 0x6B1710 VectorClass<SlaveManagerClass *>::SetCapacity(int, SlaveManagerClass * *)
template bool VectorClass<SlaveManagerClass *>::SetCapacity(int, SlaveManagerClass * *);
// gamemd 0x6B1850 DynamicVectorClass<SlaveManagerClass *>::SetCapacity(int, SlaveManagerClass * *)
template bool DynamicVectorClass<SlaveManagerClass *>::SetCapacity(int, SlaveManagerClass * *);
// gamemd 0x6B17C0 VectorClass<SlaveManagerClass *>::Clear()
template void VectorClass<SlaveManagerClass *>::Clear();
// gamemd 0x6B1410 DynamicVectorClass<SlaveManagerClass *>::Clear()
template void DynamicVectorClass<SlaveManagerClass *>::Clear();
// gamemd 0x6B17F0 VectorClass<SlaveManagerClass *>::FindItemIndex(SlaveManagerClass * const &) const
template int VectorClass<SlaveManagerClass *>::FindItemIndex(SlaveManagerClass * const &) const;
// gamemd 0x6B1900 DynamicVectorClass<SlaveManagerClass *>::FindItemIndex(SlaveManagerClass * const &) const
template int DynamicVectorClass<SlaveManagerClass *>::FindItemIndex(SlaveManagerClass * const &) const;
// gamemd 0x6B1830 VectorClass<SlaveManagerClass *>::GetItemIndex(SlaveManagerClass * const *) const
// gamemd 0x6B1440 VectorClass<SlaveManagerClass *>::GetItemIndex(SlaveManagerClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SlaveManagerClass *>::GetItemIndex(SlaveManagerClass * const *) const;
// gamemd 0x6B1460 VectorClass<SlaveManagerClass *>::GetItem(int) const
template SlaveManagerClass * VectorClass<SlaveManagerClass *>::GetItem(int) const;

#include "game/initialvalues.h"
#include "infantrytype/infantrytypeclass.h"

#include <new>

DynamicVectorClass<SlaveManagerClass *> & SlaveManagerClass::Array = InitialValues::SlaveManagerClass_Array; // 0xB0B5F0

// gamemd 0x6AF580 SlaveManagerClass::SetOwner(TechnoClass*)
void SlaveManagerClass::SetOwner(TechnoClass * owner)
{
	Owner->SlaveManager = nullptr; // +0x24; techno +0x2D8
	Owner = owner;
	if (owner->SlaveManager != nullptr) {
		owner->SlaveManager->Killed(nullptr, nullptr); // 0x6B0AE0
		// The pointer is read again before the deleting destructor
		// (slot 8).
		if (owner->SlaveManager != nullptr) {
			delete owner->SlaveManager;
		}
	}
	owner->SlaveManager = this;
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) { // +0x48, +0x3C
		TechnoClass * const slave = SlaveNodes.Items[i]->Slave;
		if (slave != nullptr) {
			slave->SlaveOwner = Owner; // techno +0x2DC
		}
	}
}

// gamemd 0x6B1AB0 VectorClass<SlaveControl *>::VectorClass(int, SlaveControl **)
template VectorClass<SlaveControl *>::VectorClass(int, SlaveControl **);

// gamemd 0x6AF1A0 SlaveManagerClass::SlaveManagerClass(TechnoClass*, InfantryTypeClass*, int, int, int)
SlaveManagerClass::SlaveManagerClass(TechnoClass * owner, InfantryTypeClass * slaveType, int slaveCount, int regenRate,
	int reloadRate)
{
	// (SlaveNodes: no storage, a step of 10.)
	RespawnTimer.StartTime = Unsorted::CurrentFrame; // +0x50
	RespawnTimer.TimeLeft = 0;                       // +0x58
	Owner = owner;           // +0x24
	SlaveType = slaveType;   // +0x28
	SlaveCount = slaveCount; // +0x2C
	RegenRate = regenRate;   // +0x30
	ReloadRate = reloadRate; // +0x34
	for (int i = 0; i < SlaveCount; ++i) {
		// A node's own construction: its timer stamped with the frame,
		// nothing left. The original writes through the null pointer when
		// the allocation fails; here that node is left out.
		SlaveControl * const node = new (std::nothrow) SlaveControl;
		if (node == nullptr) {
			continue;
		}
		node->RespawnTimer.TimeLeft = 0;                       // +0x10
		node->RespawnTimer.StartTime = Unsorted::CurrentFrame; // +0x08
		// Neither the type nor the owner is checked.
		node->Slave = static_cast<InfantryClass *>(SlaveType->CreateObject(Owner->GetOwningHouse())); // type slot 35; slot 15
		if (node->Slave != nullptr) {
			node->Slave->Limbo(); // slot 53
			node->Slave->SlaveOwner = Owner; // +0x2DC
			node->State = SlaveControl::Unknown; // +0x04
			node->RespawnTimer.StartTime = Unsorted::CurrentFrame;
			// (The clock word +0x0C takes an uninitialized stack word in
			// the original; left alone here.)
			node->RespawnTimer.TimeLeft = 0;
		}
		SlaveNodes.AddItem(node); // inlined
	}
	RespawnTimer.StartTime = Unsorted::CurrentFrame;
	RespawnTimer.TimeLeft = 10;
	State = Ready;      // +0x5C
	LastScanFrame = 0;  // +0x60
	Array.AddItem(this); // inlined
}

// gamemd 0x6AF4A0 SlaveManagerClass::~SlaveManagerClass()
// gamemd 0x6B1390 SlaveManagerClass::~SlaveManagerClass() (deleting)
SlaveManagerClass::~SlaveManagerClass()
{
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) {
		if (SlaveNodes.Items[i] != nullptr) {
			delete SlaveNodes.Items[i];
		}
	}
	// The vector is cleared and then given its old capacity back (slots 3
	// and 2) before its own destructor frees it.
	int const capacity = SlaveNodes.Capacity; // +0x40
	SlaveNodes.Clear();
	SlaveNodes.SetCapacity(capacity, nullptr);
	SlaveManagerClass * self = this;
	int const listed = Array.FindItemIndex(self); // slot 4
	if (listed != -1) {
		Array.RemoveItem(listed); // inlined
	}
	// (The vector's destructor and AbstractClass's 0x4101F0 follow.)
}
