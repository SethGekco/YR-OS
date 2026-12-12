#include "team/taskforceclass.h"

// gamemd 0x4E7060 TaskForceClass::Array initializer (?)
// gamemd 0x4E70A0 TaskForceClass::Array exit routine (?)
DynamicVectorClass<TaskForceClass *> TaskForceClass::Array;

// gamemd 0x6E7F50 TaskForceClass::TaskForceClass(NoInitClass const &) (?)
TaskForceClass::TaskForceClass(NoInit tag)
	: AbstractTypeClass(tag) // 0x410960
{
}

// gamemd 0x6E7E80 TaskForceClass::TaskForceClass(const char*)
TaskForceClass::TaskForceClass(char const * id)
	: AbstractTypeClass(id)
{
	Group = -1;
	CountEntries = 0;
	IsGlobal = 0;
	// The original stores the four vtable pointers, appends to Array
	// (DynamicVectorClass::AddItem inlined) and zeroes the six entries.
	Array.AddItem(this);
	for (TaskForceEntryStruct & entry : Entries) {
		entry.Amount = 0;
		entry.Type = nullptr;
	}
}

// gamemd 0x6E8710 TaskForceClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL TaskForceClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x61DE341E, 0x11D20774, 0x6000A5AC, 0xB55B0508.
	*id = ClassID{0x61DE341E, 0x0774, 0x11D2, {0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TaskForceClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0390 VectorClass<TaskForceClass *>::~VectorClass() (deleting)
// gamemd 0x4F03E0 DynamicVectorClass<TaskForceClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TaskForceClass *>::~VectorClass();
// gamemd 0x4ECA20 VectorClass<TaskForceClass *>::operator==(VectorClass<TaskForceClass *> const &) const
template bool VectorClass<TaskForceClass *>::operator==(VectorClass<TaskForceClass *> const &) const;
// gamemd 0x4ECA60 VectorClass<TaskForceClass *>::SetCapacity(int, TaskForceClass * *)
template bool VectorClass<TaskForceClass *>::SetCapacity(int, TaskForceClass * *);
// gamemd 0x4ECBA0 DynamicVectorClass<TaskForceClass *>::SetCapacity(int, TaskForceClass * *)
template bool DynamicVectorClass<TaskForceClass *>::SetCapacity(int, TaskForceClass * *);
// gamemd 0x4ECB10 VectorClass<TaskForceClass *>::Clear()
template void VectorClass<TaskForceClass *>::Clear();
// gamemd 0x4E8B40 DynamicVectorClass<TaskForceClass *>::Clear()
template void DynamicVectorClass<TaskForceClass *>::Clear();
// gamemd 0x4ECB40 VectorClass<TaskForceClass *>::FindItemIndex(TaskForceClass * const &) const
template int VectorClass<TaskForceClass *>::FindItemIndex(TaskForceClass * const &) const;
// gamemd 0x4ECC50 DynamicVectorClass<TaskForceClass *>::FindItemIndex(TaskForceClass * const &) const
template int DynamicVectorClass<TaskForceClass *>::FindItemIndex(TaskForceClass * const &) const;
// gamemd 0x4ECB80 VectorClass<TaskForceClass *>::GetItemIndex(TaskForceClass * const *) const
// gamemd 0x4E8B70 VectorClass<TaskForceClass *>::GetItemIndex(TaskForceClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TaskForceClass *>::GetItemIndex(TaskForceClass * const *) const;
// gamemd 0x4E8B90 VectorClass<TaskForceClass *>::GetItem(int) const
template TaskForceClass * VectorClass<TaskForceClass *>::GetItem(int) const;

// gamemd 0x6E8680 TaskForceClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TaskForceClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "runtime/crc.h"

#include <new>

// gamemd 0x6E8750 TaskForceClass::ComputeCRC(CRCEngine &) const
void TaskForceClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(Group);        // +0x98
	crc(CountEntries); // +0x9C
}

#include "aircrafttype/aircrafttypeclass.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "text/stricmp.h"
#include "text/strtrim.h"
#include "trigger/hexid.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

// gamemd 0x4C4EF0 TaskForceEntryStruct::FromString(char const *) (?)
void TaskForceEntryStruct::FromString(char const * text)
{
	Amount = 0;
	Type = nullptr;
	// sscanf "%d,%s" (0x7CA530, 0x82085C) into the amount and a 64-byte
	// stack buffer: a longer type name overruns it, as in the original.
	// Modelling: a field the scan does not reach keeps the original's
	// stale stack value (the text's address for the amount, an unset
	// buffer for the name), which cannot be had; here 0 and an empty name.
	int amount = 0;
	char shortName[0x40] = {}; // the original's stack buffer
	char longName[0x200] = {};
	char * name = shortName;
	if constexpr (Fixes::Enabled) {
		// FIX TaskForceEntryNameBound: the executable scans a type name of
		// 64 characters or more into its 64-byte stack buffer unbounded
		// (an overrun); this takes the whole name in a larger buffer.
		name = longName;
		std::sscanf(text, "%d,%511s", &amount, name);
	} else {
		std::sscanf(text, "%d,%s", &amount, name); // unbounded, as in the executable
	}
	Amount = amount;
	int index = InfantryTypeClass::FindIndex(name); // 0x523C90
	if (index != -1) {
		Type = InfantryTypeClass::Array.Items[index]; // 0xA8E34C
		return;
	}
	index = UnitTypeClass::FindIndex(name); // 0x747370
	if (index != -1) {
		Type = UnitTypeClass::Array.Items[index]; // 0xA83CE4
		return;
	}
	index = AircraftTypeClass::FindIndex(name); // 0x41CAA0
	if (index != -1) {
		Type = AircraftTypeClass::Array.Items[index]; // 0xA8B21C
	}
}

namespace {

// The executable's buffer of ToString (0x8A37A0).
char EntryText[0x80]; // 0x8A37A0

} // namespace

// gamemd 0x4C4F90 TaskForceEntryStruct::ToString() const (?)
char const * TaskForceEntryStruct::ToString() const
{
	// The type is read unchecked: a null one faults, as in the original.
	if constexpr (Fixes::Enabled) {
		// FIX TaskForceEntryNoType: the executable prints the ID of a null
		// type (read at address 0x24, a fault); this prints an empty one.
		std::sprintf(EntryText, "%d,%s", Amount, Type != nullptr ? Type->ID : ""); // 0x82085C
	} else {
		std::sprintf(EntryText, "%d,%s", Amount, Type->ID); // 0x82085C; +0x24, unchecked
	}
	return EntryText;
}

// gamemd 0x4C4FC0 TaskForceEntryStruct::ComputeCRC(CRCEngine &) const (?)
void TaskForceEntryStruct::ComputeCRC(CRCEngine & crc) const
{
	crc(Amount); // 0x4A1D50
	if (Type != nullptr) {
		crc(static_cast<int>(Type->WhatAmI())); // slot 11 (+0x2C)
		crc(Type->Fetch_ID());                  // IRTTITypeInfo slot 4 (+0x10) at +0x04
	}
}

// gamemd 0x6E8160 TaskForceClass::GetTotalAmount() const (?)
int TaskForceClass::GetTotalAmount() const
{
	int total = 0;
	for (int i = 0; i < CountEntries; ++i) {
		total += Entries[i].Amount; // +0xA4
	}
	return total;
}

// gamemd 0x6E8780 TaskForceClass::GetTechLevel() const (?)
int TaskForceClass::GetTechLevel() const
{
	int level = 0;
	for (int i = 0; i < CountEntries; ++i) {
		int const type = Entries[i].Type->TechLevel; // +0xA8; +0x634, unchecked
		if (type > level) {
			level = type;
		} else if (type == -1 && SessionClass::Instance.GameMode != 0) { // 0xA8B238
			level = 11;
		}
	}
	return level;
}

// gamemd 0x6E8180 TaskForceClass::Find(char const *) (?)
TaskForceClass * TaskForceClass::Find(char const * name)
{
	if (name == nullptr) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Game_stricmp(name, Array.Items[i]->ID) == 0) { // 0x7C8D20; +0x24
			return Array.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x6E81D0 TaskForceClass::FindByName(char const *) (?)
TaskForceClass * TaskForceClass::FindByName(char const * name)
{
	if (name == nullptr) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Game_stricmp(name, Array.Items[i]->Name) == 0) { // +0x64
			return Array.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x6E8000 TaskForceClass::TaskForceClass(TaskForceClass const &) (?)
TaskForceClass::TaskForceClass(TaskForceClass const & other)
	: AbstractTypeClass(other), Group(other.Group), CountEntries(other.CountEntries), IsGlobal(other.IsGlobal)
{
	// The entries one by one, the count read again each time.
	for (int i = 0; i < CountEntries; ++i) {
		Entries[i] = other.Entries[i]; // +0xA4, 8 bytes each
	}
}

// gamemd 0x6E80F0 TaskForceClass::operator=(TaskForceClass const &) (?)
TaskForceClass TaskForceClass::operator=(TaskForceClass const & other)
{
	if (&other != this) {
		Group = other.Group; // +0x98
		CountEntries = other.CountEntries; // +0x9C
		IsGlobal = other.IsGlobal; // +0xA0
		for (int i = 0; i < CountEntries; ++i) {
			Entries[i] = other.Entries[i];
		}
	}
	return TaskForceClass(*this); // 0x6E8000 into the caller's result
}

// gamemd 0x6E85B0 TaskForceClass::IsInfantryOnly() const (?)
bool TaskForceClass::IsInfantryOnly() const
{
	for (int i = 0; i < CountEntries; ++i) { // +0x9C, read each time
		if (Entries[i].Type->WhatAmI() != AbstractType::InfantryType) { // +0xA8; slot 11
			return false;
		}
	}
	return true;
}

// gamemd 0x6E85F0 TaskForceClass::FindOrAllocate(char const *)
TaskForceClass * TaskForceClass::FindOrAllocate(char const * id)
{
	if (Game_stricmp("<none>", id) == 0 || Game_stricmp("none", id) == 0) { // 0x817474, 0x817694
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Game_stricmp(Array.Items[i]->ID, id) == 0) {
			return Array.Items[i];
		}
	}
	// operator new (0x7C8E17) answers null when it fails, and so does this.
	return new (std::nothrow) TaskForceClass(id); // 0xD4 bytes; 0x6E7E80
}

// gamemd 0x6E8220 TaskForceClass::LoadFromINIList(CCINIClass *, bool)
void TaskForceClass::LoadFromINIList(INIClass * ini, int global)
{
	int const count = ini->GetKeyCount("TaskForces"); // 0x526960; 0x842DB8
	for (int i = 0; i < count; ++i) {
		char id[0x18];
		if (ini->ReadString("TaskForces", ini->GetKeyName("TaskForces", i), "", id, sizeof(id)) <= 0) { // 0x526CC0, 0x528A10
			continue;
		}
		// FindOrAllocate inlined.
		TaskForceClass * const force = FindOrAllocate(id);
		SwizzleManagerClass::Instance.Here_I_Am(HexIDValue(id), force); // 0x412610; 0x6CF2C0 on 0xB0C110
		if constexpr (Fixes::Enabled) {
			// FIX TaskForceListNoneEntry: the executable calls slot 25 on
			// the null answer for "<none>" and "none" (or a failed
			// allocation) and stores into it (a fault); this passes the
			// key over.
			if (force == nullptr) {
				continue;
			}
		}
		force->LoadFromINI(ini); // slot 25, unchecked
		force->IsGlobal = global; // +0xA0
	}
}

// gamemd 0x6E8340 TaskForceClass::SaveToINIList(CCINIClass *, bool)
void TaskForceClass::SaveToINIList(INIClass * ini, int global)
{
	int const count = ini->GetKeyCount("TaskForces");
	for (int i = 0; i < count; ++i) {
		char section[0x20];
		ini->ReadString("TaskForces", ini->GetKeyName("TaskForces", i), "", section, sizeof(section));
		ini->Clear(section, nullptr); // 0x5257C0
	}
	ini->Clear("TaskForces", nullptr);
	int listed = 0;
	for (int i = 0; i < Array.Count; ++i) {
		TaskForceClass * const force = Array.Items[i];
		if (force->IsGlobal != global) {
			continue;
		}
		char key[0x20];
		std::sprintf(key, "%d", listed++); // 0x817F6C
		strtrim(key); // 0x727CF0
		ini->WriteString("TaskForces", key, force->ID); // 0x528660
		force->SaveToINI(ini); // slot 26
	}
}

// gamemd 0x6E8420 TaskForceClass::LoadFromINI(CCINIClass *)
bool TaskForceClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!AbstractTypeClass::LoadFromINI(ini)) { // 0x410A60
		return false;
	}
	CountEntries = 0; // +0x9C
	for (int i = 0; i < 6; ++i) {
		char key[0x20];
		char value[0x80];
		std::sprintf(key, "%d", i);
		if (ini->ReadString(ID, key, "", value, sizeof(value)) <= 0) {
			continue;
		}
		// Read into the next free entry, which counts only with a type
		// (an unknown one stays there until overwritten).
		TaskForceEntryStruct entry;
		entry.FromString(value); // 0x4C4EF0
		Entries[CountEntries] = entry; // +0xA4
		if (Entries[CountEntries].Type != nullptr) {
			++CountEntries;
		}
	}
	Group = ini->ReadInteger(ID, "Group", Group); // 0x5276D0; 0x842DC4; +0x98
	return true;
}

// gamemd 0x6E8510 TaskForceClass::SaveToINI(CCINIClass *)
bool TaskForceClass::SaveToINI(INIClass * ini)
{
	if (!AbstractTypeClass::SaveToINI(ini)) { // 0x410B90
		return false;
	}
	for (int i = 0; i < 6; ++i) {
		char key[0x20];
		std::sprintf(key, "%d", i);
		if (i < CountEntries) {
			ini->WriteString(ID, key, Entries[i].ToString()); // 0x4C4F90
		} else {
			ini->Clear(ID, key);
		}
	}
	ini->WriteInteger(ID, "Group", Group, 0); // 0x5275C0
	return true;
}

// gamemd 0x6E86A0 TaskForceClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TaskForceClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x410960, then the vtables
	for (TaskForceEntryStruct & entry : Entries) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&entry.Type)); // +0xA8, +0xB0, ...; 0x6CF240
	}
	return 0;
}

// gamemd 0x6E7F80 TaskForceClass::~TaskForceClass()
// gamemd 0x6E87F0 TaskForceClass::~TaskForceClass() (deleting)
TaskForceClass::~TaskForceClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	TaskForceClass * const self = this;
	int const index = Array.FindItemIndex(self); // 0xA8E8D0
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// AbstractTypeClass's destructor (0x4109C0) follows.
}

void TaskForceClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	Put32(image, 0x98, static_cast<unsigned>(Group));
	Put32(image, 0x9C, static_cast<unsigned>(CountEntries));
	Put32(image, 0xA0, static_cast<unsigned>(IsGlobal));
	for (int i = 0; i < 6; ++i) {
		Put32(image, 0xA4 + 8 * i, static_cast<unsigned>(Entries[i].Amount));
		Put32(image, 0xA8 + 8 * i, IdOf(Entries[i].Type));
	}
}

void TaskForceClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	Group = static_cast<int>(Get32(image, 0x98));
	CountEntries = static_cast<int>(Get32(image, 0x9C));
	IsGlobal = static_cast<int>(Get32(image, 0xA0));
	for (int i = 0; i < 6; ++i) {
		Entries[i].Amount = static_cast<int>(Get32(image, 0xA4 + 8 * i));
		Entries[i].Type = FromId<TechnoTypeClass>(Get32(image, 0xA8 + 8 * i));
	}
}
