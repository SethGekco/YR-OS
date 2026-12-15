#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "spawn/slavemanagerclass.h"
#include "saveload/classids.h"

#include "runtime/fixes.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"

// gamemd 0x6B1130 SlaveManagerClass::GetClassID(ClassID *) const (?)
long OPENYR_SYSTEM_CALL SlaveManagerClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x335AAFE4, 0x11D52DA6, 0x100022BE, 0x6CA1624B.
	*id = ClassIds::SlaveManager;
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

// gamemd 0x6B0CC0 SlaveManagerClass::StartScanning() (?)
void SlaveManagerClass::StartScanning()
{
	if (State != Ready) { // +0x5C
		return;
	}
	State = Scanning;
	LastScanFrame = 0x7FFFFFFF; // +0x60
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) { // +0x48, read once
		SlaveControl const * const node = SlaveNodes.Items[i]; // +0x3C
		InfantryClass * const slave = node->Slave;
		if (node->State != SlaveControl::Dead && slave != nullptr) {
			slave->Guard(); // slot 244
		}
	}
}

// gamemd 0x6B0D10 SlaveManagerClass::Deploy() (?)
void SlaveManagerClass::Deploy()
{
	if (State != Ready) { // +0x5C
		return;
	}
	State = Working;
	LastScanFrame = 0x7FFFFFFF; // +0x60
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) { // +0x48; +0x3C
		SlaveControl const * const node = SlaveNodes.Items[i];
		InfantryClass * const slave = node->Slave;
		if (node->State != SlaveControl::Dead && slave != nullptr) {
			slave->Guard(); // slot 244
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
	// LIBRARY Gamma12 Harvester.KickDelay=, Harvester.ShortScan= (Ares 3.0).
	if (Library::Points ? Library::Gamma12::Kick_Due(Owner, LastScanFrame)
						: rules.SlaveMinerKickFrameDelay + LastScanFrame < Unsorted::CurrentFrame) {
		// The scan radius in cells: the leptons divided by 256 toward zero.
		CellStruct found;
		CellStruct const * const cell = Owner->ScanForTiberium(&found,
			Library::Points ? Library::Gamma12::Short_Scan(Owner, rules.SlaveMinerShortScan / 256) : rules.SlaveMinerShortScan / 256, 0);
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
		if constexpr (Library::Points) {
			// LIBRARY Delta3 Slaved.OwnerWhenMasterKilled=suicide (Phobos 0.3).
			if (Library::Delta3::Slave_Dies(slave)) {
				continue;
			}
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
		if constexpr (Library::Points) {
			// LIBRARY Delta3 Slaved.OwnerWhenMasterKilled=master, neutral (Phobos 0.3).
			house = Library::Delta3::Slave_House(slave, civilian, house);
		}
		slave->SetOwningHouse(house, true); // slot 245
		slave->Guard();
		slave->Cheer(true);
		if (firstFreed == nullptr) {
			firstFreed = slave;
		}
	}
	// LIBRARY Delta4 SlavesFreeSound= of the slave's type (Phobos 0.4).
	if (Game::IsActive && firstFreed != nullptr && Unsorted::ScenarioInit == 0
		&& (Library::Points ? Library::Delta4::Slaves_Free_Sound(firstFreed) : RulesClass::Instance->SlavesFreeSound) != -1) {
		CoordStruct const where = firstFreed->Location;
		VocClass::PlayAt(Library::Points ? Library::Delta4::Slaves_Free_Sound(firstFreed) : RulesClass::Instance->SlavesFreeSound,
			where, nullptr);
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
		// nothing left. A failed allocation is written through, as in the
		// original.
		SlaveControl * const node = new (std::nothrow) SlaveControl;
		if constexpr (Fixes::Enabled) {
			// FIX SlaveNodeAllocFailed: the executable writes the node's
			// timer through a failed allocation (address 0x10, a fault);
			// this leaves that node out.
			if (node == nullptr) {
				continue;
			}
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
			// (Modelling: the clock word +0x0C takes an uninitialized stack
			// word in the original, which carries no data and nothing
			// reads; left alone here.)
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

// gamemd 0x6AF360 SlaveManagerClass::SlaveManagerClass()
void SlaveManagerClass::ConstructNoInit()
{
	// AbstractClass's constructor (0x410170) ran when the C++ object was
	// made, and so did SlaveNodes' (+0x38: vtable 0x7F322C, no storage,
	// none allocated, a step of 10), which the executable constructs here.
	// The respawn timer is started twice; its clock word (+0x54) takes an
	// uninitialized stack word in the original, left alone here.
	RespawnTimer.StartTime = Unsorted::CurrentFrame; // +0x50; 0xA8ED84
	RespawnTimer.TimeLeft = 0;                       // +0x58
	Owner = nullptr;     // +0x24
	SlaveType = nullptr; // +0x28
	SlaveCount = 0;      // +0x2C
	RegenRate = 0;       // +0x30
	ReloadRate = 0;      // +0x34
	RespawnTimer.StartTime = Unsorted::CurrentFrame;
	RespawnTimer.TimeLeft = 0;
	State = 0;           // +0x5C
	LastScanFrame = 0;   // +0x60
	// The four vtable words (0x7F31C8, 0x7F31AC, 0x7F31A4, 0x7F319C) are
	// the language's part; DynamicVectorClass::AddItem inlined.
	Array.AddItem(this); // 0xB0B5F0
}

// gamemd 0x6AF440 SlaveManagerClass::SlaveManagerClass(noinit_t) (?)
void SlaveManagerClass::ConstructLoading()
{
	// AbstractClass's no-init constructor (0x4101C0) sets the vtables
	// only. SlaveNodes (+0x38): vtable 0x7F322C, Items (+0x3C) and
	// Capacity (+0x40) 0, IsInitialized (+0x44) true, IsAllocated (+0x45)
	// false, Count (+0x48) 0, CapacityIncrement (+0x4C) 10.
	SlaveNodes.Clear();
	SlaveNodes.CapacityIncrement = 10;
	RespawnTimer.StartTime = Unsorted::CurrentFrame; // +0x50; 0xA8ED84
	RespawnTimer.TimeLeft = 0;                       // +0x58
	// The four vtable words (0x7F31C8, 0x7F31AC, 0x7F31A4, 0x7F319C) are
	// the language's part.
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

#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x6B1170 SlaveManagerClass::Load(IStream *)
long OPENYR_SYSTEM_CALL SlaveManagerClass::Load(IStream * stream)
{
	long result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The loading constructor: AbstractClass's (0x4101C0), the node
	// vector made empty again (0x6B1AB0, increment 10, count 0; the
	// image's Items pointer is dropped, not freed) and the respawn timer
	// started at 0 frames (0x46B640): the saved StartTime and TimeLeft
	// are lost, Clock (+0x54) is kept. Here the vector frees its own
	// storage; the loading path's object owns no nodes.
	SlaveNodes.Clear();
	SlaveNodes.CapacityIncrement = 10;
	RespawnTimer.Start(0);
	// Modelling: the executable reads into an uninitialised word, so a
	// stream that delivers fewer than 4 bytes leaves it what the stack
	// held, which cannot be had; the count is 0 here then.
	int count = 0;
	result = stream->Read(&count, 4, nullptr); // slot +0x0C
	if (static_cast<int>(result) < 0) {
		return result;
	}
	SlaveNodes.Clear();
	SlaveNodes.CapacityIncrement = 10;
	for (int i = 0; i < count; ++i) {
		// A new node (0x7C8E17) with its timer started at 0 frames, then
		// the saved 0x14 bytes read over it: the slave's old address, the
		// state and the timer. The node is kept when the read fails (a
		// leak), as in the executable.
		SlaveControl * const node = new SlaveControl;
		node->RespawnTimer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
		node->RespawnTimer.TimeLeft = 0;
		unsigned char bytes[0x14] = {};
		result = stream->Read(bytes, 0x14, nullptr);
		if (static_cast<int>(result) < 0) {
			if constexpr (Fixes::Enabled) {
				// FIX SlaveLoadNodeLeak: the executable keeps the node when
				// the read fails (a leak); this frees it.
				delete node;
			}
			return result;
		}
		using namespace TriggerImage;
		node->Slave = FromId<InfantryClass>(Get32(bytes, 0x00));
		node->State = static_cast<int>(Get32(bytes, 0x04));
		node->RespawnTimer.StartTime = static_cast<int>(Get32(bytes, 0x08));
		node->RespawnTimer.Clock = static_cast<int>(Get32(bytes, 0x0C));
		node->RespawnTimer.TimeLeft = static_cast<int>(Get32(bytes, 0x10));
		// Inline AddItem. A node the vector cannot take is lost, as in the
		// executable.
		SlaveNodes.AddItem(node);
	}
	// Every node's slave (the node's first word), then the owner and the
	// slave type, to the swizzle manager (0x6CF240 on 0xB0C110). The
	// executable walks `count` items unchecked (past the nodes the vector
	// holds when it could not take one).
	for (int i = 0; i < count; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX SlaveLoadSwizzleBound: the executable walks the saved
			// count, past the nodes the vector holds when it could not take
			// one (a read past its items); this stops at the vector's
			// count.
			if (i >= SlaveNodes.Count) {
				break;
			}
		}
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(SlaveNodes.Items[i])); // the node's first word, Slave
	}
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));     // +0x24
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&SlaveType)); // +0x28
	return result;
}

// gamemd 0x6B1300 SlaveManagerClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL SlaveManagerClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int const count = SlaveNodes.Count; // +0x48
	result = stream->Write(&count, 4, nullptr); // slot +0x10
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		// The node's 0x14 bytes as they are.
		using namespace TriggerImage;
		SlaveControl const * const node = SlaveNodes.Items[i];
		unsigned char bytes[0x14];
		Put32(bytes, 0x00, IdOf(node->Slave));
		Put32(bytes, 0x04, static_cast<unsigned>(node->State));
		Put32(bytes, 0x08, static_cast<unsigned>(node->RespawnTimer.StartTime));
		Put32(bytes, 0x0C, static_cast<unsigned>(node->RespawnTimer.Clock));
		Put32(bytes, 0x10, static_cast<unsigned>(node->RespawnTimer.TimeLeft));
		result = stream->Write(bytes, 0x14, nullptr);
		if (static_cast<int>(result) < 0) {
			break;
		}
	}
	return result;
}

void SlaveManagerClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Owner));
	Put32(image, 0x28, IdOf(SlaveType));
	Put32(image, 0x2C, static_cast<unsigned>(SlaveCount));
	Put32(image, 0x30, static_cast<unsigned>(RegenRate));
	Put32(image, 0x34, static_cast<unsigned>(ReloadRate));
	// The node vector's words (its vtable at +0x38 stays zero); a load
	// makes the vector anew, so they are never read back.
	Put32(image, 0x3C, IdOf(SlaveNodes.Items));
	Put32(image, 0x40, static_cast<unsigned>(SlaveNodes.Capacity));
	image[0x44] = SlaveNodes.IsInitialized ? 1 : 0;
	image[0x45] = SlaveNodes.IsAllocated ? 1 : 0;
	Put32(image, 0x48, static_cast<unsigned>(SlaveNodes.Count));
	Put32(image, 0x4C, static_cast<unsigned>(SlaveNodes.CapacityIncrement));
	Put32(image, 0x50, static_cast<unsigned>(RespawnTimer.StartTime));
	Put32(image, 0x54, static_cast<unsigned>(RespawnTimer.Clock));
	Put32(image, 0x58, static_cast<unsigned>(RespawnTimer.TimeLeft));
	Put32(image, 0x5C, static_cast<unsigned>(State));
	Put32(image, 0x60, static_cast<unsigned>(LastScanFrame));
}

void SlaveManagerClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	Owner = FromId<TechnoClass>(Get32(image, 0x24));        // an id until swizzled
	SlaveType = FromId<InfantryTypeClass>(Get32(image, 0x28));
	SlaveCount = static_cast<int>(Get32(image, 0x2C));
	RegenRate = static_cast<int>(Get32(image, 0x30));
	ReloadRate = static_cast<int>(Get32(image, 0x34));
	// The node vector (+0x38 .. +0x4F) is made anew by Load.
	RespawnTimer.StartTime = static_cast<int>(Get32(image, 0x50));
	RespawnTimer.Clock = static_cast<int>(Get32(image, 0x54));
	RespawnTimer.TimeLeft = static_cast<int>(Get32(image, 0x58));
	State = static_cast<int>(Get32(image, 0x5C));
	LastScanFrame = static_cast<int>(Get32(image, 0x60));
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "map/mapclass.h"
#include "runtime/structures.h"

// gamemd 0x6B0690 SlaveManagerClass::HomeCell(CellStruct *) const (?)
CellStruct * SlaveManagerClass::HomeCell(CellStruct * result) const
{
	if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Building) { // slot 11
		// The owner is asked again for the cast (null unless a building).
		BuildingClass const * const building = static_cast<BuildingClass const *>(Owner);
		int const width = building->Type->GetFoundationWidth();        // +0x520; 0x45EC90
		int const height = building->Type->GetFoundationHeight(false); // 0x45ECA0
		CellStruct at;
		CellStruct const * const cell = Owner->GetMapCoords(&at); // slot 110
		*result = CellStruct{static_cast<short>(cell->X + width - 1), static_cast<short>(cell->Y + height / 2)};
		return result;
	}
	// A manager without an owner is not expected: the original calls
	// through the null owner here.
	CellStruct at;
	*result = *Owner->GetMapCoords(&at);
	return result;
}

// gamemd 0x6B0880 SlaveManagerClass::IsHomeCell(InfantryClass *, CellClass *) const (?)
bool SlaveManagerClass::IsHomeCell(InfantryClass * slave, CellClass * cell) const
{
	CellStruct home;
	if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Building) {
		// HomeCell's sum again, through CellStruct::operator+ (0x42D510).
		BuildingClass const * const building = static_cast<BuildingClass const *>(Owner);
		CellStruct const offset{static_cast<short>(building->Type->GetFoundationWidth() - 1), // +0x520; 0x45EC90
			static_cast<short>(building->Type->GetFoundationHeight(false) / 2)};             // 0x45ECA0
		CellStruct at;
		home = *Owner->GetMapCoords(&at) + offset; // slot 110
	} else {
		// No owner is not expected (a call through null in the original).
		CellStruct at;
		home = *Owner->GetMapCoords(&at);
	}
	// The cell north of HomeCell, kept when the owner covers it; else the
	// empty cell (0xB0B5B8).
	CellStruct const none{static_cast<short>(InitialValues::g_b0b5b8), static_cast<short>(InitialValues::g_b0b5ba)};
	CellStruct north = none;
	if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Building) {
		CellStruct beside;
		CellStruct const above = *HomeCell(&beside) + CellStruct{0, -1}; // 0x6B0690, 0x42D510
		if (MapClass::Instance.GetCellAt(above)->GetBuilding() == Owner) { // 0x5657A0, 0x47C520
			north = above;
		}
	}
	if (MapClass::Instance.GetCellAt(home) != cell) {
		if (north == none || MapClass::Instance.GetCellAt(north) != cell) {
			return false;
		}
	}
	// The nodes from the last; the node found is tested for null after its
	// slave was read.
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) { // +0x48, +0x3C
		if (SlaveNodes.Items[i]->Slave == slave) {
			return true;
		}
	}
	return false;
}

#include "foot/footclass.h"
#include "mission/missioncontrolclass.h"
#include "types/technotypeclass.h"

namespace {

// The cell 0xB0B5B8 holds: (0, 0), "none".
CellStruct NoCell()
{
	return CellStruct{static_cast<short>(InitialValues::g_b0b5b8), static_cast<short>(InitialValues::g_b0b5ba)};
}

// A coordinate's cell: each coordinate over 256, toward zero (the cdq,
// and 0xFF, add, sar 8 of the disassembly).
CellStruct CellOfCoords(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)}; // 0x42D470
}

// Every living slave guards (slot 244), the last node first: a node that
// is not Dead and has a slave.
void AllSlavesGuard(DynamicVectorClass<SlaveControl *> const & nodes)
{
	for (int i = nodes.Count - 1; i >= 0; --i) { // +0x48, +0x3C
		SlaveControl const * const node = nodes.Items[i];
		InfantryClass * const slave = node->Slave;
		if (node->State != SlaveControl::Dead && slave != nullptr) {
			slave->Guard(); // slot 244
		}
	}
}

} // namespace

// gamemd 0x6B0300 SlaveManagerClass::NearByDeployCell(CellStruct *, CellStruct) const (?)
CellStruct * SlaveManagerClass::NearByDeployCell(CellStruct * result, CellStruct cell) const
{
	int width = 1;
	int height = 1;
	if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Building) { // +0x24; slot 11
		// The owner is asked again for each cast (null unless a building).
		BuildingTypeClass const * const type = static_cast<BuildingClass const *>(Owner)->Type; // +0x520
		width = type->GetFoundationWidth();        // 0x45EC90
		height = type->GetFoundationHeight(false); // 0x45ECA0
	} else {
		// No owner is not expected: the original reads the type through
		// null here.
		BuildingTypeClass const * const deploysInto = Owner->GetTechnoType()->DeploysInto; // slot 33; +0x404
		if (deploysInto != nullptr) {
			width = deploysInto->GetFoundationWidth();
			height = deploysInto->GetFoundationHeight(false); // the type asked again for each
		}
	}
	CellStruct at;
	CellStruct const * const ownerCell = Owner->GetMapCoords(&at); // slot 110
	MapClass const & map = MapClass::Instance; // 0x87F7E8
	int const zone = map.GetMovementZoneType(*ownerCell, static_cast<MovementZone>(0), false); // 0x56D230
	CellStruct found;
	map.NearByLocation(found, cell, 1, zone, static_cast<MovementZone>(0), false, width, height, true, false, false,
		false, cell, false, true); // 0x56DC20
	CellStruct const none = NoCell();
	if (found.X == none.X && found.Y == none.Y) {
		*result = none;
		return result;
	}
	if (width > 2) {
		++found.X;
	}
	if (height > 2) {
		++found.Y;
	}
	*result = found;
	return result;
}

// gamemd 0x6B0DB0 SlaveManagerClass::Relocate() (?)
void SlaveManagerClass::Relocate()
{
	if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Unit) { // +0x24; slot 11
		// The owner is asked again for each cast (null unless a vehicle).
		FootClass * const unit = static_cast<FootClass *>(Owner);
		if (unit->Destination != nullptr) { // +0x5A4
			CoordStruct where;
			CellStruct const cell = CellOfCoords(*unit->Destination->GetCoords(&where)); // slot 18
			CellStruct drop;
			NearByDeployCell(&drop, cell); // 0x6B0300
			CellStruct const none = NoCell();
			if (drop.X == none.X && drop.Y == none.Y) {
				State = Ready;                          // +0x5C
				LastScanFrame = Unsorted::CurrentFrame; // +0x60; 0xA8ED84
				Owner->QueueMission(Mission::Guard, false); // slot 122
				return;
			}
			Owner->SetDestination(MapClass::Instance.GetCellAt(drop), true); // 0x5657A0; slot 288
			Owner->QueueMission(Mission::Move, false);
			State = Travelling;
			LastScanFrame = 0x7FFFFFFF;
			AllSlavesGuard(SlaveNodes);
			return;
		}
	}
	if (Owner == nullptr || Owner->WhatAmI() != AbstractType::Building || Owner->ArchiveTarget == nullptr) { // +0x218
		// Guard is queued through the owner unchecked.
		if constexpr (Fixes::Enabled) {
			// FIX SlaveRelocateNoOwner: the executable queues Guard through
			// the owner unchecked (through null without one); this only
			// sets the state and the last scan then.
			if (Owner != nullptr) {
				Owner->QueueMission(Mission::Guard, false);
			}
		} else {
			Owner->QueueMission(Mission::Guard, false);
		}
		State = Ready;
		LastScanFrame = Unsorted::CurrentFrame;
		return;
	}
	CoordStruct where;
	CellStruct const cell = CellOfCoords(*Owner->ArchiveTarget->GetCoords(&where));
	CellStruct drop;
	NearByDeployCell(&drop, cell);
	CellStruct const none = NoCell();
	if (drop.X == none.X && drop.Y == none.Y) {
		return;
	}
	Owner->SetArchiveTarget(MapClass::Instance.GetCellAt(drop)); // 0x70C610
	State = PackingUp;
	LastScanFrame = 0x7FFFFFFF;
	AllSlavesGuard(SlaveNodes);
}

// gamemd 0x6B0490 SlaveManagerClass::All_Slaves_Guard() (?)
void SlaveManagerClass::All_Slaves_Guard()
{
	AllSlavesGuard(SlaveNodes); // the last node first; slot 244
}

#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x6B1A70 CellStruct::Magnitude() const (?)
int Magnitude(CellStruct const & cell)
{
	// X squared first, then Y squared, summed (shorts: the products are
	// exact in a double).
	double const x = static_cast<double>(cell.X);
	double const y = static_cast<double>(cell.Y);
	return FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(x, x), FPU::Chop_Multiply(y, y)))); // 0x4CAC40; 0x7C5F00
}

#include "unit/unitclass.h"

namespace {

bool Is_No_Cell(CellStruct const & cell)
{
	CellStruct const none = NoCell(); // 0xB0B5B8, 0xB0B5BA
	return cell.X == none.X && cell.Y == none.Y;
}

// A timer's start as the executable writes it in line: the start frame and
// the frames to run. The clock word gets an uninitialized stack word in the
// original, which carries no data; it is left alone here.
void Start_Timer(CDTimerClass & timer, int frames)
{
	timer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
	timer.TimeLeft = frames;
}

// The cell under the home cell for a destination (MapClass::GetCellAt).
CellClass * Home_Cell_Object(SlaveManagerClass const & manager)
{
	CellStruct home;
	manager.HomeCell(&home); // 0x6B0690's arithmetic, in line in the original
	return MapClass::Instance.GetCellAt(home); // 0x5657A0
}

} // namespace

// gamemd 0x6AF5F0 SlaveManagerClass::Update()
// RespawnTimer is the manager's own pace here (10 frames, 30 after a
// failed deploy in UpdateMiner).
void SlaveManagerClass::Update()
{
	if (RespawnTimer.GetTimeLeft() != 0) { // +0x50, in line
		return;
	}
	Start_Timer(RespawnTimer, 10);
	if (Owner != nullptr) { // +0x24
		UpdateSlaves(); // 0x6AF6C0
		UpdateMiner();  // 0x6AFD60
	}
}

// gamemd 0x6AF6C0 SlaveManagerClass::UpdateSlaves() (?)
// The slave is not checked for null past the first step (a node without
// one is Dead by then, and the Dead case does not read it).
void SlaveManagerClass::UpdateSlaves()
{
	for (int i = 0; i < SlaveNodes.Count; ++i) { // +0x48, read again each time round
		SlaveControl * const node = SlaveNodes.Items[i]; // +0x3C
		InfantryClass * const slave = node->Slave;
		if (slave == nullptr && node->State != SlaveControl::Dead) {
			// LostSlave's body in line: its `SlaveOwner = nullptr` is
			// guarded by the (null) slave and never runs here.
			node->Slave = nullptr;
			node->State = SlaveControl::Dead;
			Start_Timer(node->RespawnTimer, RegenRate); // +0x30
		}
		switch (node->State) {
		case SlaveControl::ScanningForTiberium: {
			CellStruct found;
			// LIBRARY Gamma12 Harvester.ShortScan= (Ares 3.0): the slave's own.
			int const slaveScan = RulesClass::Instance->SlaveMinerSlaveScan / 256; // +0x1784
			CellStruct const ore = *slave->ScanForTiberium(&found,
				Library::Points ? Library::Gamma12::Short_Scan(slave, slaveScan) : slaveScan, 0); // slot 206
			if (Is_No_Cell(ore)) {
				slave->SetArchiveTarget(nullptr); // 0x70C610
				slave->SetDestination(Home_Cell_Object(*this), true); // slot 288
				slave->QueueMission(Mission::Move, false); // slot 122
				node->State = SlaveControl::BringingItBack;
			} else {
				slave->SetDestination(MapClass::Instance.GetCellAt(ore), true);
				slave->QueueMission(Mission::Move, false);
				node->State = SlaveControl::MovingToTiberium;
			}
			break;
		}
		case SlaveControl::MovingToTiberium:
			if (slave->GetCell()->IsTiberiumLand()) { // slot 111; 0x487DF0
				slave->QueueHarvest(); // 0x522D00
				node->State = SlaveControl::Harvesting;
			} else if (slave->Destination == nullptr) { // +0x5A4
				node->State = SlaveControl::ScanningForTiberium;
			}
			break;
		case SlaveControl::Harvesting:
			if (slave->IsFullyLoaded()) { // 0x522D30
				slave->SetArchiveTarget(slave->GetCell());
				slave->SetDestination(Home_Cell_Object(*this), true);
				slave->QueueMission(Mission::Move, false);
				node->State = SlaveControl::BringingItBack;
			} else if (!slave->GetCell()->IsTiberiumLand()) {
				slave->QueueGuard(); // 0x522D20
				node->State = SlaveControl::ScanningForTiberium;
			} else if (!slave->IsHarvesting()) { // 0x522FC0
				node->State = SlaveControl::ScanningForTiberium;
			}
			break;
		case SlaveControl::BringingItBack: {
			// A destination whose cell is too far from home (the cell
			// difference as 16-bit words, its Magnitude as a short).
			bool tooFar = false;
			if (slave->Destination != nullptr) {
				CellStruct home;
				HomeCell(&home);
				CoordStruct where;
				CellStruct const there = CellOfCoords(*slave->Destination->GetCoords(&where)); // slot 18
				CellStruct const offset{static_cast<short>(there.X - home.X), static_cast<short>(there.Y - home.Y)};
				tooFar = static_cast<short>(Magnitude(offset)) > RulesClass::Instance->ApproachTargetResetMultiplier; // 0x6B1A70; +0xDF8
			}
			CellStruct home;
			HomeCell(&home);
			CellStruct at;
			CellStruct const here = *slave->GetMapCoords(&at); // slot 110
			if (here.X == home.X && here.Y == home.Y && slave->Destination == nullptr) {
				slave->UnloadTiberiumTo(Owner); // 0x522D50
				slave->Limbo(); // slot 53
				node->State = SlaveControl::Respawning;
				Start_Timer(node->RespawnTimer, ReloadRate); // +0x34
			} else if (slave->Destination == nullptr || tooFar) {
				slave->SetDestination(Home_Cell_Object(*this), true);
				slave->QueueMission(Mission::Move, false);
			}
			break;
		}
		case SlaveControl::Respawning:
			if (node->RespawnTimer.GetTimeLeft() == 0) { // in line
				slave->Health = slave->Type->Strength;          // +0x6C; +0x6C0, +0xA0
				slave->EstimatedHealth = slave->Type->Strength; // +0x70
				node->State = SlaveControl::Unknown;
			}
			break;
		case SlaveControl::Dead:
			if (node->RespawnTimer.GetTimeLeft() == 0) {
				CreateSlave(node); // 0x6AF650
			}
			break;
		default:
			break;
		}
	}
}

// gamemd 0x6B04C0 SlaveManagerClass::DeploySlaves() (?)
// The count is read once, the slave before the node's state. An Unknown
// node without a slave (CreateSlave keeps a null one) calls Unlimbo
// through null.
void SlaveManagerClass::DeploySlaves()
{
	// FIX DeploySlavesNullSlave: the executable unlimboes an Unknown node's
	// slave unchecked (through null for a node CreateSlave left empty);
	// this passes such a node over.
	for (int i = SlaveNodes.Count - 1; i >= 0; --i) { // +0x48, +0x3C
		SlaveControl * const node = SlaveNodes.Items[i];
		InfantryClass * const slave = node->Slave;
		if (node->State != SlaveControl::Unknown) {
			continue;
		}
		CellStruct home;
		HomeCell(&home); // in line, the words added directly
		if (Is_No_Cell(home)) {
			continue;
		}
		CoordStruct centre;
		CoordStruct const at = *MapClass::Instance.GetCellAt(home)->GetCoords(&centre); // 0x5657A0; slot 18
		CoordStruct spot;
		CoordStruct const where = *MapClass::PickInfantrySublocation(&spot, at, false); // 0x4ACA10
		// The two "no spot" answers, the statics at 0xB0B5D8 and 0xB0B618.
		if (where.X == InitialValues::g_b0b5d8 && where.Y == InitialValues::g_b0b5dc && where.Z == InitialValues::g_b0b5e0) {
			continue;
		}
		if (where.X == InitialValues::g_b0b618 && where.Y == InitialValues::g_b0b61c && where.Z == InitialValues::g_b0b620) {
			continue;
		}
		if constexpr (Fixes::Enabled) {
			if (slave == nullptr) {
				continue; // FIX DeploySlavesNullSlave
			}
		}
		if (slave->Unlimbo(where, static_cast<DirType>(0))) { // slot 54
			CoordStruct from;
			slave->Scatter(*Owner->GetCoords(&from), true, true); // slot 18; slot 93
			node->State = SlaveControl::ScanningForTiberium;
		}
	}
}

// gamemd 0x6AFD60 SlaveManagerClass::UpdateMiner() (?)
// The owner is read anew for each test. A manager without an owner is not
// expected here (Update calls this only with one): the original calls
// through the null owner in Scanning, Working and ScanningAgain, and in
// PackingUp; so does this.
void SlaveManagerClass::UpdateMiner()
{
	switch (State) { // +0x5C
	case Ready:
		if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Building) { // +0x24; slot 11
			Mission const mission = Owner->CurrentMission; // +0xAC
			if (mission != Mission::Selling && mission != Mission::Construction) {
				State = ScanningAgain;
				LastScanFrame = 0x7FFFFFFF; // +0x60
			}
		}
		return;
	case Scanning: {
		if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Unit
			&& static_cast<FootClass *>(Owner)->Destination != nullptr) { // +0x5A4
			State = Travelling;
			LastScanFrame = 0x7FFFFFFF;
			return;
		}
		CellStruct found;
		// LIBRARY Gamma12 Harvester.LongScan= (Ares 3.0), here and below.
		int const longScan = RulesClass::Instance->SlaveMinerLongScan / 256; // +0x1788
		CellStruct const ore = *Owner->ScanForTiberium(&found,
			Library::Points ? Library::Gamma12::Long_Scan(Owner, longScan) : longScan, 1); // slot 206
		if (!Is_No_Cell(ore)) {
			CellStruct drop;
			NearByDeployCell(&drop, ore); // 0x6B0300
			if (!Is_No_Cell(drop)) {
				Owner->SetDestination(MapClass::Instance.GetCellAt(drop), true); // 0x5657A0; slot 288
				Owner->QueueMission(Mission::Move, false); // slot 122
				State = Travelling;
				LastScanFrame = 0x7FFFFFFF;
				return;
			}
		}
		State = Ready;
		LastScanFrame = Unsorted::CurrentFrame; // 0xA8ED84
		return;
	}
	case Travelling:
		if (Owner == nullptr || Owner->WhatAmI() != AbstractType::Unit) {
			State = Ready;
			LastScanFrame = Unsorted::CurrentFrame;
			return;
		}
		if (static_cast<FootClass *>(Owner)->Destination != nullptr) {
			return; // still on its way
		}
		if (static_cast<UnitClass *>(Owner)->TryToDeploy()) { // 0x7393C0
			State = Working;
			LastScanFrame = 0x7FFFFFFF;
			return;
		}
		// Quirk kept: the manager's own pace timer waits 30 frames.
		State = Deploying;
		Start_Timer(RespawnTimer, 30); // +0x50
		LastScanFrame = 0x7FFFFFFF;
		return;
	case Deploying:
		if (Owner == nullptr || Owner->WhatAmI() != AbstractType::Unit) {
			State = Ready;
			LastScanFrame = Unsorted::CurrentFrame;
			return;
		}
		State = static_cast<UnitClass *>(Owner)->TryToDeploy() ? Working : Scanning;
		LastScanFrame = 0x7FFFFFFF;
		return;
	case Working:
		if (Owner->WhatAmI() == AbstractType::Building && static_cast<BuildingClass *>(Owner)->BState != 0) { // +0x534
			State = ScanningAgain;
			LastScanFrame = 0x7FFFFFFF;
			return;
		}
		if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Unit
			&& !static_cast<FootClass *>(Owner)->IsDeploying // +0x68C
			&& Owner->CurrentMission == Mission::Guard) { // +0xAC
			State = Travelling;
			LastScanFrame = 0x7FFFFFFF;
		}
		return;
	case ScanningAgain: {
		if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Unit) {
			State = Ready;
			LastScanFrame = Unsorted::CurrentFrame;
			return;
		}
		CellStruct found;
		int const shortScan = RulesClass::Instance->SlaveMinerShortScan / 256; // +0x1780
		CellStruct const nearOre = *Owner->ScanForTiberium(&found,
			Library::Points ? Library::Gamma12::Short_Scan(Owner, shortScan) : shortScan, 0);
		if (Is_No_Cell(nearOre)) {
			// No ore close by: the miner moves on when a deploy cell by the
			// ore further off is nearer that ore, by more than the
			// correction, than the miner is. Neither answer is checked for
			// the zero cell. The distances are Magnitude's arithmetic
			// (0x6B1A70) in line, through CellStruct::operator- (0x588C60).
			CellStruct farFound;
			int const longScan = RulesClass::Instance->SlaveMinerLongScan / 256;
			CellStruct const ore = *Owner->ScanForTiberium(&farFound,
				Library::Points ? Library::Gamma12::Long_Scan(Owner, longScan) : longScan, 1);
			CellStruct drop;
			NearByDeployCell(&drop, ore);
			int const fromDrop = Magnitude(drop - ore);
			CellStruct at;
			int const fromOwner = Magnitude(*Owner->GetMapCoords(&at) - ore); // slot 110
			// LIBRARY Gamma12 Harvester.ScanCorrection= (Ares 3.0).
			int const correction = RulesClass::Instance->SlaveMinerScanCorrection / 256; // +0x178C
			if ((Library::Points ? Library::Gamma12::Scan_Correction(Owner, correction) : correction)
					+ static_cast<short>(fromDrop)
				< static_cast<short>(fromOwner)) {
				Owner->unknown_bool_4F8 = true; // +0x4F8
				Owner->SetArchiveTarget(Owner->GetCell()); // slot 111; 0x70C610
				Owner->QueueMission(Mission::Selling, false);
				State = PackingUp;
				LastScanFrame = 0x7FFFFFFF;
			}
		}
		if (State != PackingUp) {
			DeploySlaves(); // 0x6B04C0
		}
		return;
	}
	case PackingUp:
		if (Owner->WhatAmI() == AbstractType::Unit) {
			All_Slaves_Guard(); // 0x6B0490
			State = Scanning;
			LastScanFrame = 0x7FFFFFFF;
		}
		return;
	default:
		return;
	}
}

// gamemd 0x6B0260 SlaveManagerClass::IsOreNear() const (?)
bool SlaveManagerClass::IsOreNear() const
{
	CellStruct found;
	// LIBRARY Gamma12 Harvester.ShortScan= (Ares 3.0).
	int const shortScan = RulesClass::Instance->SlaveMinerShortScan / 256; // +0x1780
	CellStruct const ore = *Owner->ScanForTiberium(&found,
		Library::Points ? Library::Gamma12::Short_Scan(Owner, shortScan) : shortScan, 0); // +0x24; slot 206
	return !Is_No_Cell(ore);
}

// gamemd 0x6B02C0 SlaveManagerClass::LongScanOre(CellStruct *) const (?)
CellStruct * SlaveManagerClass::LongScanOre(CellStruct * result) const
{
	CellStruct found;
	// LIBRARY Gamma12 Harvester.LongScan= (Ares 3.0).
	int const longScan = RulesClass::Instance->SlaveMinerLongScan / 256; // +0x1788
	*result = *Owner->ScanForTiberium(&found,
		Library::Points ? Library::Gamma12::Long_Scan(Owner, longScan) : longScan, 1); // +0x24; slot 206
	return result;
}

// gamemd 0x6B0750 SlaveManagerClass::HomeCellNorth(CellStruct *) const (?)
CellStruct * SlaveManagerClass::HomeCellNorth(CellStruct * result) const
{
	if (Owner == nullptr || Owner->WhatAmI() != AbstractType::Building) { // +0x24; slot 11
		*result = NoCell();
		return result;
	}
	// The owner is asked again (and once more for the cast).
	CellStruct home;
	if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Building) {
		BuildingClass const * const building = static_cast<BuildingClass const *>(Owner);
		CellStruct const offset{static_cast<short>(building->Type->GetFoundationWidth() - 1), // +0x520; 0x45EC90
			static_cast<short>(building->Type->GetFoundationHeight(false) / 2)};             // 0x45ECA0
		CellStruct at;
		home = *Owner->GetMapCoords(&at) + offset; // slot 110; 0x42D510
	} else {
		// Not reached: the owner was a building above.
		CellStruct at;
		home = *Owner->GetMapCoords(&at);
	}
	CellStruct const north{home.X, static_cast<short>(home.Y - 1)};
	if (MapClass::Instance.GetCellAt(north)->GetBuilding() == Owner) { // 0x5657A0, 0x47C520
		*result = north;
		return result;
	}
	*result = NoCell();
	return result;
}

// gamemd 0x6B0A90 SlaveManagerClass::KillNode(int) (?)
void SlaveManagerClass::KillNode(int index)
{
	SlaveControl * const node = SlaveNodes.Items[index]; // +0x3C
	if (node->Slave != nullptr) {
		node->Slave->SlaveOwner = nullptr; // +0x2DC
	}
	node->Slave = nullptr;
	node->State = SlaveControl::Dead;
	// The middle word of the timer comes off the stack in the original
	// and is left alone here (as in LostSlave).
	node->RespawnTimer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
	node->RespawnTimer.TimeLeft = RegenRate;                // +0x30
}

// gamemd 0x6B10D0 SlaveManagerClass::SetState(int) (?)
void SlaveManagerClass::SetState(int state)
{
	State = state; // +0x5C
	LastScanFrame = state == Ready ? Unsorted::CurrentFrame : 0x7FFFFFFF; // +0x60
}
