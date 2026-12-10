#include "team/scripttypeclass.h"

#include "team/teamtypeclass.h"

#include "text/stricmp.h"
#include "runtime/fixes.h"

#include <new>

// gamemd 0x4E7160 ScriptTypeClass::Array initializer (?)
// gamemd 0x4E71A0 ScriptTypeClass::Array exit routine (?)
DynamicVectorClass<ScriptTypeClass *> ScriptTypeClass::Array;

// gamemd 0x6916B0 ScriptTypeClass::ScriptTypeClass(const char*)
ScriptTypeClass::ScriptTypeClass(char const * id)
	: AbstractTypeClass(id)
{
	IsGlobal = 0;
	ActionsCount = 0;
	// The original stores the four vtable pointers, appends to Array
	// (DynamicVectorClass::AddItem inlined) and takes the index the search
	// of Array finds, -1 when the append failed.
	Array.AddItem(this);
	ArrayIndex = Array.FindItemIndex(this);
}

// gamemd 0x691C00 ScriptTypeClass::FindOrAllocate(const char*)
ScriptTypeClass * ScriptTypeClass::FindOrAllocate(char const * id)
{
	// The runtime's _stricmp (0x7C8D20) against "<none>" (0x817474) and
	// "none" (0x817694), then against every ID; the constructor is inlined
	// in the original.
	if (Game_stricmp(id, "<none>") == 0 || Game_stricmp(id, "none") == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Game_stricmp(Array.Items[i]->ID, id) == 0) {
			return Array.Items[i];
		}
	}
	// operator new (0x7C8E17) answers null when it fails, and so does this.
	return new (std::nothrow) ScriptTypeClass(id);
}

// gamemd 0x691D50 ScriptTypeClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL ScriptTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x42F3A647, 0x11D20789, 0x6000A5AC, 0xB55B0508.
	*id = ClassID{0x42F3A647, 0x0789, 0x11D2, {0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x691E30 ScriptTypeClass::PointerExpired(AbstractClass *, bool)
// The dead type's index is looked up at the first action 18 only, by a
// forward scan of the array, and the function returns as soon as the scan
// fails (the later actions are then left alone).
void ScriptTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (object == nullptr || object->WhatAmI() != AbstractType::TeamType) {
		return;
	}
	int index = -1;
	for (int i = 0; i < ActionsCount; ++i) {
		ScriptActionNode & node = ScriptActions[i];
		if (node.Action != 18) {
			continue;
		}
		if (index == -1) {
			int const count = TeamTypeClass::Array.Count;
			int found = 0;
			for (;; ++found) {
				if (found >= count) {
					return;
				}
				if (TeamTypeClass::Array.Items[found] == object) {
					break;
				}
			}
			index = found;
		}
		if (node.Argument > index) {
			--node.Argument;
		} else if (node.Argument == index) {
			node.Argument = 0;
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ScriptTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F04D0 VectorClass<ScriptTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0520 DynamicVectorClass<ScriptTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ScriptTypeClass *>::~VectorClass();
// gamemd 0x4ECEE0 VectorClass<ScriptTypeClass *>::operator==(VectorClass<ScriptTypeClass *> const &) const
template bool VectorClass<ScriptTypeClass *>::operator==(VectorClass<ScriptTypeClass *> const &) const;
// gamemd 0x4ECF20 VectorClass<ScriptTypeClass *>::SetCapacity(int, ScriptTypeClass * *)
template bool VectorClass<ScriptTypeClass *>::SetCapacity(int, ScriptTypeClass * *);
// gamemd 0x4ED060 DynamicVectorClass<ScriptTypeClass *>::SetCapacity(int, ScriptTypeClass * *)
template bool DynamicVectorClass<ScriptTypeClass *>::SetCapacity(int, ScriptTypeClass * *);
// gamemd 0x4ECFD0 VectorClass<ScriptTypeClass *>::Clear()
template void VectorClass<ScriptTypeClass *>::Clear();
// gamemd 0x4E8C00 DynamicVectorClass<ScriptTypeClass *>::Clear()
template void DynamicVectorClass<ScriptTypeClass *>::Clear();
// gamemd 0x4ED000 VectorClass<ScriptTypeClass *>::FindItemIndex(ScriptTypeClass * const &) const
template int VectorClass<ScriptTypeClass *>::FindItemIndex(ScriptTypeClass * const &) const;
// gamemd 0x4ED110 DynamicVectorClass<ScriptTypeClass *>::FindItemIndex(ScriptTypeClass * const &) const
template int DynamicVectorClass<ScriptTypeClass *>::FindItemIndex(ScriptTypeClass * const &) const;
// gamemd 0x4ED040 VectorClass<ScriptTypeClass *>::GetItemIndex(ScriptTypeClass * const *) const
// gamemd 0x4E8C30 VectorClass<ScriptTypeClass *>::GetItemIndex(ScriptTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ScriptTypeClass *>::GetItemIndex(ScriptTypeClass * const *) const;
// gamemd 0x4E8C50 VectorClass<ScriptTypeClass *>::GetItem(int) const
template ScriptTypeClass * VectorClass<ScriptTypeClass *>::GetItem(int) const;

// gamemd 0x691DE0 ScriptTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL ScriptTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "runtime/crc.h"

// gamemd 0x691E00 ScriptTypeClass::ComputeCRC(CRCEngine &) const
void ScriptTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(ActionsCount); // +0xA0
}

#include "ini/iniclass.h"
#include "text/strtrim.h"
#include "trigger/triggerimage.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

// gamemd 0x723CA0 ScriptActionNode::FromString(char const *) (?)
void ScriptActionNode::FromString(char const * text)
{
	if (text == nullptr) {
		return;
	}
	// sscanf "%d,%d" (0x7CA530, 0x81C000) into the stack slots of the
	// executable's arguments: a number the scan does not reach keeps what
	// the slot held, the text's address for the action and the node's
	// for the argument (the low 32 bits here).
	int action = static_cast<int>(reinterpret_cast<std::uintptr_t>(text));
	int argument = static_cast<int>(reinterpret_cast<std::uintptr_t>(this));
	if constexpr (Fixes::Enabled) {
		// FIX ScriptNodeUnreadNumber: the executable keeps the text's and
		// the node's addresses as the action and the argument a short
		// line does not give; this makes them 0.
		action = 0;
		argument = 0;
	}
	std::sscanf(text, "%d,%d", &action, &argument);
	Action = action;
	Argument = argument;
}

// gamemd 0x723CE0 ScriptActionNode::ToString(char *) const (?)
int ScriptActionNode::ToString(char * buffer) const
{
	if (buffer == nullptr) {
		return 0;
	}
	std::sprintf(buffer, "%d,%d", Action, Argument); // 0x7C8EF4
	return static_cast<int>(std::strlen(buffer));
}

// gamemd 0x723D20 ScriptActionNode::ArgumentKind(int) (?)
int ScriptActionNode::ArgumentKind(int action)
{
	switch (static_cast<unsigned>(action)) { // ja 0x723DAA above 0x3B
	case 0x00:
	case 0x39:
		return 0x0F;
	case 0x01:
	case 0x03:
	case 0x0F:
	case 0x10:
	case 0x3B:
		return 0x09;
	case 0x04:
		return 0x13;
	case 0x05:
	case 0x06:
	case 0x0D:
	case 0x20:
	case 0x2A:
	case 0x32:
		return 0x0A;
	case 0x08:
		return 0x25;
	case 0x0B:
		return 0x12;
	case 0x0C:
	case 0x26:
		return 0x16;
	case 0x11:
		return 0x14;
	case 0x12:
		return 0x0C;
	case 0x14:
		return 0x0D;
	case 0x18:
		return 0x04;
	case 0x19:
		return 0x03;
	case 0x1A:
		return 0x02;
	case 0x1B:
		return 0x01;
	case 0x22:
		return 0x20;
	case 0x27:
	case 0x28:
		return 0x1D;
	case 0x2E:
	case 0x2F:
	case 0x38:
	case 0x3A:
		return 0x24;
	case 0x33:
		return 0x29;
	case 0x34:
		return 0x2A;
	default:
		return 0;
	}
}

// gamemd 0x6918A0 ScriptTypeClass::LoadFromINI(CCINIClass *)
bool ScriptTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!AbstractTypeClass::LoadFromINI(ini)) { // 0x410A60
		return false;
	}
	ActionsCount = 0; // +0xA0
	for (int i = 0; i < 50; ++i) {
		char key[0x10];
		char value[0x80];
		std::sprintf(key, "%d", i); // 0x817F6C
		strtrim(key); // 0x727CF0
		if (ini->ReadString(ID, key, "", value, sizeof(value)) <= 0) { // 0x528A10
			continue;
		}
		ScriptActionNode node; // read even when the table is full
		node.Action = 0;
		node.Argument = 0;
		node.FromString(value); // 0x723CA0
		if (ActionsCount < 50) {
			ScriptActions[ActionsCount++] = node; // +0xA4
		}
	}
	return true;
}

// gamemd 0x6917F0 ScriptTypeClass::SaveToINI(CCINIClass *)
bool ScriptTypeClass::SaveToINI(INIClass * ini)
{
	if (!AbstractTypeClass::SaveToINI(ini)) { // 0x410B90
		return false;
	}
	for (int i = 0; i < 50; ++i) {
		char key[0x10];
		std::sprintf(key, "%d", i);
		strtrim(key);
		if (i < ActionsCount) {
			char value[0x80];
			ScriptActions[i].ToString(value); // 0x723CE0
			ini->WriteString(ID, key, value); // 0x528660
		} else {
			ini->Clear(ID, key); // 0x5257C0
		}
	}
	return true;
}

// gamemd 0x691970 ScriptTypeClass::LoadFromINIList(CCINIClass*, bool)
void ScriptTypeClass::LoadFromINIList(INIClass * ini, int global)
{
	int const count = ini->GetKeyCount("ScriptTypes"); // 0x526960; 0x83E728
	for (int i = 0; i < count; ++i) {
		char id[0x18];
		if (ini->ReadString("ScriptTypes", ini->GetKeyName("ScriptTypes", i), "", id, sizeof(id)) <= 0) {
			continue;
		}
		// FindOrAllocate inlined, the constructor with it; slot 25 is
		// called on its answer unchecked.
		ScriptTypeClass * const script = FindOrAllocate(id);
		if constexpr (Fixes::Enabled) {
			// FIX ScriptListNoneEntry: the executable calls slot 25 on the
			// null answer for "<none>" and "none" (or a failed allocation)
			// and stores into it (a fault); this passes the key over.
			if (script == nullptr) {
				continue;
			}
		}
		script->LoadFromINI(ini); // slot 25
		script->IsGlobal = global; // +0x9C
	}
}

// gamemd 0x691B30 ScriptTypeClass::SaveToINIList(CCINIClass*, bool)
void ScriptTypeClass::SaveToINIList(INIClass * ini, int global)
{
	(void)ini;
	(void)global;
}

// gamemd 0x691B40 ScriptTypeClass::FindByIDOrName(char const *) (?)
ScriptTypeClass * ScriptTypeClass::FindByIDOrName(char const * name)
{
	if (name == nullptr) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Game_stricmp(name, Array.Items[i]->ID) == 0 || Game_stricmp(name, Array.Items[i]->Name) == 0) { // +0x24, +0x64
			return Array.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x691BB0 ScriptTypeClass::FindByName(char const *) (?)
ScriptTypeClass * ScriptTypeClass::FindByName(char const * name)
{
	if (name == nullptr) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Game_stricmp(name, Array.Items[i]->Name) == 0) {
			return Array.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x691D90 ScriptTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL ScriptTypeClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x410960, then the vtables
	return 0;
}

// gamemd 0x691770 ScriptTypeClass::~ScriptTypeClass()
// gamemd 0x691FA0 ScriptTypeClass::~ScriptTypeClass() (deleting)
ScriptTypeClass::~ScriptTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	ScriptTypeClass * const self = this;
	int const index = Array.FindItemIndex(self); // 0x8B41C8
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// AbstractTypeClass's destructor (0x4109C0) follows.
}

void ScriptTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	Put32(image, 0x98, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x9C, static_cast<unsigned>(IsGlobal));
	Put32(image, 0xA0, static_cast<unsigned>(ActionsCount));
	for (int i = 0; i < 50; ++i) {
		Put32(image, 0xA4 + 8 * i, static_cast<unsigned>(ScriptActions[i].Action));
		Put32(image, 0xA8 + 8 * i, static_cast<unsigned>(ScriptActions[i].Argument));
	}
}

void ScriptTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0x98));
	IsGlobal = static_cast<int>(Get32(image, 0x9C));
	ActionsCount = static_cast<int>(Get32(image, 0xA0));
	for (int i = 0; i < 50; ++i) {
		ScriptActions[i].Action = static_cast<int>(Get32(image, 0xA4 + 8 * i));
		ScriptActions[i].Argument = static_cast<int>(Get32(image, 0xA8 + 8 * i));
	}
}
