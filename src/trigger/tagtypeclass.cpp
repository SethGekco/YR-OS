#include "trigger/tagtypeclass.h"

#include "ini/iniclass.h"
#include "trigger/triggertypeclass.h"

#include <cstdio>

#include "platform/stricmp.h"

// gamemd 0x6E5AE0 TagTypeClass::Array initializer (?)
// gamemd 0x6E5B20 TagTypeClass::Array exit routine (?)
DynamicVectorClass<TagTypeClass *> TagTypeClass::Array;
TagTypeClass **& TagTypeClass::ArrayItems = TagTypeClass::Array.Items;
int & TagTypeClass::ArrayCount = TagTypeClass::Array.Count;

#include "object/pointerexpirednotification.h"
#include "runtime/gamenew.h"

#include <cstring>

// gamemd 0x6E5B60 TagTypeClass::TagTypeClass(char const*)
TagTypeClass::TagTypeClass(char const * id)
	: AbstractTypeClass(id)
{
	ArrayIndex = -1;   // +0x98
	Persistence = 0;   // +0x9C
	FirstTrigger = nullptr; // +0xA0
	// The original stores the four vtable pointers, then copies the ID
	// into Name through a 48-character buffer (strncpy, the 49th byte
	// cleared); its test of the ID's address against null never fails.
	char name[0x31];
	std::strncpy(name, ID, 0x30); // 0x7C91D0
	name[0x30] = '\0';
	std::memcpy(Name, name, sizeof(name)); // +0x64
	ArrayIndex = Array.Count; // 0xB0E790
	Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this); // 0xB0F670
}

// gamemd 0x6E6310 TagTypeClass::FindOrAllocate(char const *) (?)
TagTypeClass * TagTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < ArrayCount; ++i) { // 0xB0E790
		if (Platform_Stricmp(ArrayItems[i]->ID, name) == 0) { // 0xB0E784; +0x24
			return ArrayItems[i];
		}
	}
	return GameNew<TagTypeClass>(name); // 0xA4 bytes; 0x6E5B60
}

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
long OPENYR_SYSTEM_CALL TagTypeClass::GetClassID(ClassID * id) const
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
	// A null object with an empty chain also compares equal. Modelling:
	// the executable then reads the next link through null, but the
	// announcement that calls this asks a null object its kind first
	// (AbstractClass::AnnounceExpiredPointer) and faults there, so no mod
	// reaches it; here the chain stays empty.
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
long OPENYR_SYSTEM_CALL TagTypeClass::Save(IStream * stream, int clearDirty)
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

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/tagclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x6E6410 TagTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TagTypeClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x410960, then the vtables
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&FirstTrigger)); // +0xA0; 0x6CF240 on 0xB0C110
	return 0;
}

// gamemd 0x6E5CA0 TagTypeClass::~TagTypeClass()
// gamemd 0x6E64C0 TagTypeClass::~TagTypeClass() (deleting)
TagTypeClass::~TagTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// The chain is taken off the type first, so the death of each trigger
	// type finds no FirstTrigger to move on; each link is unlinked before
	// it is deleted (slot 8, the deleting destructor).
	TriggerTypeClass * link = FirstTrigger; // +0xA0
	FirstTrigger = nullptr;
	while (link != nullptr) {
		TriggerTypeClass * const next = link->NextTrigger; // +0xA8
		link->NextTrigger = nullptr;
		delete link;
		link = next;
	}
	// Every tag of this type; a deleted tag leaves the array, so the same
	// index is looked at again. The array and its count are read again
	// on every pass. Quirk kept: the announcement above already took this
	// type off every tag in NotifyInvalidType (TagClass::PointerExpired
	// nulls Type, marks the tag destroyed and queues it in
	// DestroyedObjects), so the walk normally finds none.
	for (int i = 0; i < TagClass::Array.Count; ++i) { // 0xB0E730
		TagClass * const tag = TagClass::Array.Items[i]; // 0xB0E724
		if (tag->Type == this) { // +0x24
			delete tag;
			--i;
		}
	}
	// DynamicVectorClass::RemoveItem inlined after each search (slot 4).
	AbstractClass * const self = this;
	int index = PointerExpiredNotification::NotifyInvalidType.Array.FindItemIndex(self); // 0xB0F670
	if (index != -1 && index < PointerExpiredNotification::NotifyInvalidType.Array.Count) {
		PointerExpiredNotification::NotifyInvalidType.Array.RemoveItem(index);
	}
	TagTypeClass * const type = this;
	index = Array.FindItemIndex(type); // 0xB0E780
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// AbstractTypeClass's destructor (0x4109C0) follows.
}

void TagTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	Put32(image, 0x98, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x9C, static_cast<unsigned>(Persistence));
	Put32(image, 0xA0, IdOf(FirstTrigger));
}

void TagTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0x98));
	Persistence = static_cast<int>(Get32(image, 0x9C));
	FirstTrigger = FromId<TriggerTypeClass>(Get32(image, 0xA0));
}
