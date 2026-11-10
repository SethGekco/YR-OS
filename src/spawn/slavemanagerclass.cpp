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
	for (int i = SlaveNodes_Count - 1; i >= 0; --i) {
		crc(SlaveNodes_Items[i]->State);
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
	for (int i = SlaveNodes_Count - 1; i >= 0; --i) {
		if (SlaveNodes_Items[i]->Slave != slave) {
			continue;
		}
		SlaveControl * const node = SlaveNodes_Items[i];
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
	for (int i = SlaveNodes_Count - 1; i >= 0; --i) {
		SlaveControl const * const node = SlaveNodes_Items[i];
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
	for (int i = SlaveNodes_Count - 1; i >= 0; --i) {
		SlaveControl const * const node = SlaveNodes_Items[i];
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
