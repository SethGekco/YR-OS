#include "trigger/tagtypeclass.h"

#include "ini/iniclass.h"
#include "trigger/triggertypeclass.h"

#include <cstdio>

#include "platform/stricmp.h"

TagTypeClass ** TagTypeClass::ArrayItems = nullptr;
int TagTypeClass::ArrayCount = 0;

// gamemd 0x6E5E70 TagTypeClass::FindByNameOrID(char const *)
TagTypeClass * TagTypeClass::FindByNameOrID(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < ArrayCount; ++i) {
			TagTypeClass * type = ArrayItems[i];
			// _stricmp(type->ID, name), then the same against Name.
			if (Platform_Stricmp(type->ID, name) == 0 || Platform_Stricmp(type->Name, name) == 0) {
				return type;
			}
		}
	}
	return nullptr;
}

#include "trigger/triggertypeclass.h"

// gamemd 0x6E5DD0 TagTypeClass::AddTrigger(TriggerTypeClass *)
bool TagTypeClass::AddTrigger(TriggerTypeClass * trigger)
{
	if (trigger == nullptr) {
		return false;
	}
	trigger->NextTrigger = FirstTrigger;
	FirstTrigger = trigger;
	return true;
}

// gamemd 0x6E5E00 TagTypeClass::RemoveTrigger(TriggerTypeClass *)
bool TagTypeClass::RemoveTrigger(TriggerTypeClass * trigger)
{
	if (trigger == nullptr) {
		// The original would read the null's NextTrigger once it reached
		// the end of the chain (a crash).
		return false;
	}
	if (FirstTrigger == trigger) {
		FirstTrigger = trigger->NextTrigger;
		return true;
	}
	for (TriggerTypeClass * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link->NextTrigger == trigger) {
			link->NextTrigger = trigger->NextTrigger;
			return true;
		}
	}
	return false;
}

// gamemd 0x6E62E0 TagTypeClass::ContainsTrigger(TriggerTypeClass *)
bool TagTypeClass::ContainsTrigger(TriggerTypeClass const * trigger) const
{
	for (TriggerTypeClass const * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link == trigger) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6E6220 TagTypeClass::HasAllowWinAction()
bool TagTypeClass::HasAllowWinAction() const
{
	for (TriggerTypeClass const * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link->HasAllowWinAction()) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6E6250 TagTypeClass::HasCrossesHorizontalLineEvent()
bool TagTypeClass::HasCrossesHorizontalLineEvent() const
{
	for (TriggerTypeClass const * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link->HasCrossesHorizontalLineEvent()) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6E6280 TagTypeClass::HasCrossesVerticalLineEvent()
bool TagTypeClass::HasCrossesVerticalLineEvent() const
{
	for (TriggerTypeClass const * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link->HasCrossesVerticalLineEvent()) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6E62B0 TagTypeClass::HasZoneEntryByEvent()
bool TagTypeClass::HasZoneEntryByEvent() const
{
	for (TriggerTypeClass const * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link->HasZoneEntryByEvent()) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6E61F0 TagTypeClass::GetFlags()
unsigned TagTypeClass::GetFlags() const
{
	unsigned flags = 0;
	for (TriggerTypeClass const * trigger = FirstTrigger; trigger != nullptr; trigger = trigger->NextTrigger) {
		flags |= trigger->GetFlags();
	}
	return flags;
}

// gamemd 0x6E63A0 TagTypeClass::GetClassID(ClassID *) const
long TagTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x54F6E433, 0x11D209ED, 0x6000A5AC, 0xB55B0508.
	*id = ClassID{0x54F6E433, 0x09ED, 0x11D2, {0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x6E5E50 TagTypeClass::PointerExpired(AbstractClass *, bool)
void TagTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	// A null object with an empty chain also compares equal; the original
	// then reads the next link through null. Here the chain stays empty.
	if (static_cast<AbstractClass *>(FirstTrigger) == object && FirstTrigger != nullptr) {
		FirstTrigger = FirstTrigger->NextTrigger;
	}
}

// gamemd 0x6E6160 TagTypeClass::SaveToINI(INIClass *)
// The section name is the string the pointer at 0x7F4550 holds ("Tags");
// the line is built with wsprintfA in a 128-byte buffer, which the longest
// name (48), ID (24) and number always fit.
bool TagTypeClass::SaveToINI(INIClass * ini)
{
	char line[128];
	if (FirstTrigger == nullptr) {
		std::snprintf(line, sizeof line, "%s,<none>", Name);
	} else {
		std::snprintf(line, sizeof line, "%d,%s,%s", Persistence, Name, FirstTrigger->ID);
	}
	ini->WriteString("Tags", ID, line);
	return true;
}

// The vector functions the executable holds for TagTypeClass *: byte for byte the
// template bodies of runtime/vectorclass.h (each compared with the
// instantiation the template was converted from).
// gamemd 0x6E67A0 VectorClass<TagTypeClass *>::~VectorClass() (deleting)
// gamemd 0x6E67F0 DynamicVectorClass<TagTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TagTypeClass *>::~VectorClass();
// gamemd 0x6E6540 VectorClass<TagTypeClass *>::operator==(VectorClass<TagTypeClass *> const &) const
template bool VectorClass<TagTypeClass *>::operator==(VectorClass<TagTypeClass *> const &) const;
// gamemd 0x6E6580 VectorClass<TagTypeClass *>::SetCapacity(int, TagTypeClass * *)
template bool VectorClass<TagTypeClass *>::SetCapacity(int, TagTypeClass * *);
// gamemd 0x6E66C0 DynamicVectorClass<TagTypeClass *>::SetCapacity(int, TagTypeClass * *)
template bool DynamicVectorClass<TagTypeClass *>::SetCapacity(int, TagTypeClass * *);
// gamemd 0x6E6630 VectorClass<TagTypeClass *>::Clear()
template void VectorClass<TagTypeClass *>::Clear();
// gamemd 0x6E64E0 DynamicVectorClass<TagTypeClass *>::Clear()
template void DynamicVectorClass<TagTypeClass *>::Clear();
// gamemd 0x6E6660 VectorClass<TagTypeClass *>::FindItemIndex(TagTypeClass * const &) const
template int VectorClass<TagTypeClass *>::FindItemIndex(TagTypeClass * const &) const;
// gamemd 0x6E6770 DynamicVectorClass<TagTypeClass *>::FindItemIndex(TagTypeClass * const &) const
template int DynamicVectorClass<TagTypeClass *>::FindItemIndex(TagTypeClass * const &) const;
// gamemd 0x6E66A0 VectorClass<TagTypeClass *>::GetItemIndex(TagTypeClass * const *) const
// gamemd 0x6E6510 VectorClass<TagTypeClass *>::GetItemIndex(TagTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TagTypeClass *>::GetItemIndex(TagTypeClass * const *) const;
// gamemd 0x6E6530 VectorClass<TagTypeClass *>::GetItem(int) const
template TagTypeClass * VectorClass<TagTypeClass *>::GetItem(int) const;

// gamemd 0x6E6470 TagTypeClass::Save(IStream *, BOOL)
long TagTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "runtime/crc.h"

// gamemd 0x6E63E0 TagTypeClass::ComputeCRC(CRCEngine &) const
void TagTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(Persistence); // +0x9C
}

#include "ini/iniclass.h"

// gamemd 0x6E5FE0 TagTypeClass::SaveToINIList(CCINIClass*)
void TagTypeClass::SaveToINIList(INIClass * ini)
{
	// The section's name is the string the pointer at 0x7F4550 names.
	char const * const section = "Tags";
	int const count = ini->GetKeyCount(section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char value[32];
		ini->ReadString(section, ini->GetKeyName(section, i), "", value, 0x20); // 0x526CC0, 0x528A10
		ini->Clear(value, nullptr); // 0x5257C0: the section the value names
	}
	ini->Clear(section, nullptr);
	// The count is read again for every type.
	for (int i = 0; i < ArrayCount; ++i) { // 0xB0E790
		ArrayItems[i]->SaveToINI(ini); // slot 26 (+0x68)
	}
}
