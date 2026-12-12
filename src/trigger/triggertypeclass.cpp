#include "trigger/triggertypeclass.h"

#include "trigger/tactionclass.h"
#include "trigger/teventclass.h"

#include "platform/stricmp.h"

namespace {

// Walks the event chain for one kind.
bool HasEventOfKind(TEventClass const * first, int kind)
{
	for (TEventClass const * event = first; event != nullptr; event = event->NextEvent) {
		if (event->EventKind == kind) {
			return true;
		}
	}
	return false;
}

// Walks the event chain for either of two kinds carrying `value`.
bool HasEventOfKinds(TEventClass const * first, int kindA, int kindB, int value)
{
	for (TEventClass const * event = first; event != nullptr; event = event->NextEvent) {
		if ((event->EventKind == kindA || event->EventKind == kindB) && event->Value == value) {
			return true;
		}
	}
	return false;
}

} // namespace

// gamemd 0x726F50 TriggerTypeClass::HasCrossesVerticalLineEvent() const
bool TriggerTypeClass::HasCrossesVerticalLineEvent() const
{
	return HasEventOfKind(FirstEvent, TEventClass::CrossesVerticalLine);
}

// gamemd 0x726F80 TriggerTypeClass::HasCrossesHorizontalLineEvent() const
bool TriggerTypeClass::HasCrossesHorizontalLineEvent() const
{
	return HasEventOfKind(FirstEvent, TEventClass::CrossesHorizontalLine);
}

// gamemd 0x726FB0 TriggerTypeClass::HasZoneEntryByEvent() const
bool TriggerTypeClass::HasZoneEntryByEvent() const
{
	return HasEventOfKind(FirstEvent, TEventClass::ZoneEntryBy);
}

// gamemd 0x726FE0 TriggerTypeClass::HasAllowWinAction() const
bool TriggerTypeClass::HasAllowWinAction() const
{
	for (TActionClass const * action = FirstAction; action != nullptr; action = action->NextAction) {
		if (action->ActionKind == TActionClass::AllowWin) {
			return true;
		}
	}
	return false;
}

// gamemd 0x727010 TriggerTypeClass::HasGlobalSetOrClearedEvent(int variable) const
bool TriggerTypeClass::HasGlobalSetOrClearedEvent(int variable) const
{
	return HasEventOfKinds(FirstEvent, TEventClass::GlobalSet, TEventClass::GlobalCleared, variable);
}

// gamemd 0x727050 TriggerTypeClass::HasLocalSetOrClearedEvent(int variable) const
bool TriggerTypeClass::HasLocalSetOrClearedEvent(int variable) const
{
	return HasEventOfKinds(FirstEvent, TEventClass::LocalSet, TEventClass::LocalCleared, variable);
}

// gamemd 0x4E6560 TriggerTypeClass::Array initializer (?)
// gamemd 0x4E65A0 TriggerTypeClass::Array exit routine (?)
DynamicVectorClass<TriggerTypeClass *> TriggerTypeClass::Array;
TriggerTypeClass **& TriggerTypeClass::ArrayItems = TriggerTypeClass::Array.Items;
int & TriggerTypeClass::ArrayCount = TriggerTypeClass::Array.Count;

// gamemd 0x727120 TriggerTypeClass::FindByNameOrID(char const *)
TriggerTypeClass * TriggerTypeClass::FindByNameOrID(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < ArrayCount; ++i) {
			TriggerTypeClass * type = ArrayItems[i];
			// _stricmp(type->ID, name), then the same against Name.
			if (Platform_Stricmp(type->ID, name) == 0 || Platform_Stricmp(type->Name, name) == 0) {
				return type;
			}
		}
	}
	return nullptr;
}

// gamemd 0x7271E0 TriggerTypeClass::GetFlags()
unsigned TriggerTypeClass::GetFlags() const
{
	unsigned flags = 0;
	for (TEventClass const * event = FirstEvent; event != nullptr; event = event->NextEvent) {
		flags |= TEventClass::GetAttachType(event->EventKind);
	}
	for (TActionClass const * action = FirstAction; action != nullptr; action = action->NextAction) {
		flags |= static_cast<unsigned>(TActionClass::GetFlags(action->ActionKind));
	}
	if (NextTrigger == nullptr) {
		return flags;
	}
	return NextTrigger->GetFlags() | flags;
}

// gamemd 0x7279E0 TriggerTypeClass::RemoveAction(TActionClass *)
bool TriggerTypeClass::RemoveAction(TActionClass * action)
{
	if (action == nullptr) {
		// A null action matches a null chain head in the original, which
		// then reads through it (a crash); absent here.
		return false;
	}
	if (FirstAction == action) {
		FirstAction = action->NextAction;
		delete action;  // the scalar deleting destructor, vtable +0x20
		return true;
	}
	for (TActionClass * link = FirstAction; link != nullptr; link = link->NextAction) {
		if (link->NextAction == action) {
			link->NextAction = action->NextAction;
			delete action;
			return true;
		}
	}
	return false;
}

// gamemd 0x727A40 TriggerTypeClass::RemoveEvent(TEventClass *)
bool TriggerTypeClass::RemoveEvent(TEventClass * event)
{
	if (event == nullptr) {
		return false;
	}
	if (FirstEvent == event) {
		FirstEvent = event->NextEvent;
		delete event;
		return true;
	}
	for (TEventClass * link = FirstEvent; link != nullptr; link = link->NextEvent) {
		if (link->NextEvent == event) {
			link->NextEvent = event->NextEvent;
			delete event;
			return true;
		}
	}
	return false;
}

#include "object/pointerexpirednotification.h"
#include "object/pointerexpirednotification.h"

// gamemd 0x726C80 TriggerTypeClass::TriggerTypeClass(char const*)
TriggerTypeClass::TriggerTypeClass(char const * id)
	: AbstractTypeClass(id)
{
	ArrayIndex = -1;
	Difficulty[0] = true;
	Difficulty[1] = true;
	Difficulty[2] = true;
	Enabled = true;
	MustTransfer = false;
	House = nullptr;
	NextTrigger = nullptr;
	FirstEvent = nullptr;
	FirstAction = nullptr;
	// The original stores the four vtable pointers here, then appends to
	// the three lists with DynamicVectorClass::AddItem inlined.
	PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
	ArrayIndex = Array.Count;
	Array.AddItem(this);
}

// gamemd 0x727090 TriggerTypeClass::PointerExpired(AbstractClass *, bool)
void TriggerTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (NextTrigger != nullptr && static_cast<AbstractClass *>(NextTrigger) == object) {
		NextTrigger = NextTrigger->NextTrigger;
	}
	// Each action is told first (the dead one included, when it is in the
	// chain), then the head moves on. The executable reads address 0x28
	// for a null object with no action (no event); the null stays here.
	for (TActionClass * action = FirstAction; action != nullptr; action = action->NextAction) {
		action->PointerExpired(object, true);
	}
	if (FirstAction != nullptr && static_cast<AbstractClass *>(FirstAction) == object) {
		FirstAction = FirstAction->NextAction;
	}
	for (TEventClass * event = FirstEvent; event != nullptr; event = event->NextEvent) {
		event->PointerExpired(object, true);
	}
	if (FirstEvent != nullptr && static_cast<AbstractClass *>(FirstEvent) == object) {
		FirstEvent = FirstEvent->NextEvent;
	}
}

// gamemd 0x727BB0 TriggerTypeClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL TriggerTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xC02D1591, 0x11D20A2A, 0x6000A7AC, 0xB55B0508.
	*id = ClassID{0xC02D1591, 0x0A2A, 0x11D2, {0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TriggerTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFA30 VectorClass<TriggerTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4EFA80 DynamicVectorClass<TriggerTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TriggerTypeClass *>::~VectorClass();
// gamemd 0x4EA680 VectorClass<TriggerTypeClass *>::operator==(VectorClass<TriggerTypeClass *> const &) const
template bool VectorClass<TriggerTypeClass *>::operator==(VectorClass<TriggerTypeClass *> const &) const;
// gamemd 0x4EA6C0 VectorClass<TriggerTypeClass *>::SetCapacity(int, TriggerTypeClass * *)
template bool VectorClass<TriggerTypeClass *>::SetCapacity(int, TriggerTypeClass * *);
// gamemd 0x4EA800 DynamicVectorClass<TriggerTypeClass *>::SetCapacity(int, TriggerTypeClass * *)
template bool DynamicVectorClass<TriggerTypeClass *>::SetCapacity(int, TriggerTypeClass * *);
// gamemd 0x4EA770 VectorClass<TriggerTypeClass *>::Clear()
template void VectorClass<TriggerTypeClass *>::Clear();
// gamemd 0x4E85A0 DynamicVectorClass<TriggerTypeClass *>::Clear()
template void DynamicVectorClass<TriggerTypeClass *>::Clear();
// gamemd 0x4EA7A0 VectorClass<TriggerTypeClass *>::FindItemIndex(TriggerTypeClass * const &) const
template int VectorClass<TriggerTypeClass *>::FindItemIndex(TriggerTypeClass * const &) const;
// gamemd 0x4EA8B0 DynamicVectorClass<TriggerTypeClass *>::FindItemIndex(TriggerTypeClass * const &) const
template int DynamicVectorClass<TriggerTypeClass *>::FindItemIndex(TriggerTypeClass * const &) const;
// gamemd 0x4EA7E0 VectorClass<TriggerTypeClass *>::GetItemIndex(TriggerTypeClass * const *) const
// gamemd 0x4E85D0 VectorClass<TriggerTypeClass *>::GetItemIndex(TriggerTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TriggerTypeClass *>::GetItemIndex(TriggerTypeClass * const *) const;
// gamemd 0x4E85F0 VectorClass<TriggerTypeClass *>::GetItem(int) const
template TriggerTypeClass * VectorClass<TriggerTypeClass *>::GetItem(int) const;

// gamemd 0x727C80 TriggerTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TriggerTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "housetype/housetypeclass.h"
#include "runtime/crc.h"
#include "runtime/gamenew.h"

// gamemd 0x727B30 TriggerTypeClass::ComputeCRC(CRCEngine &) const
void TriggerTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	// Each id through the object's second interface (+0x04, slot 4).
	if (House != nullptr) { // +0xA4
		crc(House->Fetch_ID());
	}
	if (NextTrigger != nullptr) { // +0xA8
		crc(NextTrigger->Fetch_ID());
	}
	if (FirstEvent != nullptr) { // +0xAC
		crc(FirstEvent->Fetch_ID());
	}
	if (FirstAction != nullptr) { // +0xB0
		crc(FirstAction->Fetch_ID());
	}
}

// gamemd 0x727AA0 TriggerTypeClass::FindOrAllocate(char const *) (?)
TriggerTypeClass * TriggerTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < ArrayCount; ++i) { // 0x8B4188
		if (Platform_Stricmp(ArrayItems[i]->ID, name) == 0) { // 0x8B417C; +0x24
			return ArrayItems[i];
		}
	}
	return GameNew<TriggerTypeClass>(name); // 0xB4 bytes; 0x726C80
}

#include "ini/iniclass.h"

// gamemd 0x727880 TriggerTypeClass::SaveToINIList(CCINIClass*)
void TriggerTypeClass::SaveToINIList(INIClass * ini)
{
	static char const * const sections[3] = {"Triggers", "Events", "Actions"}; // 0x844A3C, 0x844A2C, 0x844A34
	for (char const * section : sections) {
		int const count = ini->GetKeyCount(section); // 0x526960
		for (int i = 0; i < count; ++i) {
			char value[32];
			// The key is this section's, the value [Triggers]'s.
			ini->ReadString("Triggers", ini->GetKeyName(section, i), "", value, 0x20); // 0x526CC0, 0x528A10
			ini->Clear(value, nullptr); // 0x5257C0
		}
		ini->Clear(section, nullptr);
	}
	// The count is read again for every type.
	for (int i = 0; i < ArrayCount; ++i) { // 0x8B4188
		ArrayItems[i]->SaveToINI(ini); // slot 26 (+0x68)
	}
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x727BF0 TriggerTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TriggerTypeClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x410960, then the vtables
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NextTrigger)); // +0xA8; 0x6CF240 on 0xB0C110
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&FirstEvent));  // +0xAC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&FirstAction)); // +0xB0
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&House));       // +0xA4
	return 0;
}

// gamemd 0x726E00 TriggerTypeClass::~TriggerTypeClass()
// gamemd 0x727CD0 TriggerTypeClass::~TriggerTypeClass() (deleting)
TriggerTypeClass::~TriggerTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	TriggerTypeClass * const type = this;
	int index = Array.FindItemIndex(type); // 0x8B4178
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// The actions, then the events (slot 8, the deleting destructor), each
	// one's next link read before it goes. The fields are not cleared
	// here: each death is announced to NotifyInvalidActionOrEvent, which
	// still holds this type, and PointerExpired moves the chain head on.
	for (TActionClass * action = FirstAction; action != nullptr;) { // +0xB0
		TActionClass * const next = action->NextAction; // +0x28
		delete action;
		action = next;
	}
	for (TEventClass * event = FirstEvent; event != nullptr;) { // +0xAC
		TEventClass * const next = event->NextEvent; // +0x28
		delete event;
		event = next;
	}
	AbstractClass * const self = this;
	index = PointerExpiredNotification::NotifyInvalidType.Array.FindItemIndex(self); // 0xB0F670
	if (index != -1 && index < PointerExpiredNotification::NotifyInvalidType.Array.Count) {
		PointerExpiredNotification::NotifyInvalidType.Array.RemoveItem(index);
	}
	index = PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.FindItemIndex(self); // 0xB0F658
	if (index != -1 && index < PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.Count) {
		PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.RemoveItem(index);
	}
	// NextTrigger is left alone; AbstractTypeClass's destructor (0x4109C0)
	// follows.
}

namespace {

// The table at 0x8449F8: 0x844A20, 0x844A10, 0x844A04. "Semi-persistant"
// is spelled so in the executable.
char const * const PersistenceNames[3] = {"Volatile", "Semi-persistant", "Persistent"}; // 0x8449F8

} // namespace

// gamemd 0x727190 TriggerTypeClass::PersistenceFromName(char const *) (?)
int TriggerTypeClass::PersistenceFromName(char const * name)
{
	for (int i = 0; i < 3; ++i) {
		if (Platform_Stricmp(name, PersistenceNames[i]) == 0) { // 0x7C8D20
			return i;
		}
	}
	return 0;
}

// gamemd 0x7271D0 TriggerTypeClass::PersistenceName(int) (?)
char const * TriggerTypeClass::PersistenceName(int persistence)
{
	return PersistenceNames[persistence]; // ECX, not checked
}

void TriggerTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	Put32(image, 0x98, static_cast<unsigned>(ArrayIndex));
	image[0x9C] = Difficulty[0] ? 1 : 0;
	image[0x9D] = Difficulty[1] ? 1 : 0;
	image[0x9E] = Difficulty[2] ? 1 : 0;
	image[0x9F] = Enabled ? 1 : 0;
	image[0xA0] = MustTransfer ? 1 : 0;
	Put32(image, 0xA4, IdOf(House));
	Put32(image, 0xA8, IdOf(NextTrigger));
	Put32(image, 0xAC, IdOf(FirstEvent));
	Put32(image, 0xB0, IdOf(FirstAction));
}

void TriggerTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0x98));
	Difficulty[0] = image[0x9C] != 0;
	Difficulty[1] = image[0x9D] != 0;
	Difficulty[2] = image[0x9E] != 0;
	Enabled = image[0x9F] != 0;
	MustTransfer = image[0xA0] != 0;
	House = FromId<HouseTypeClass>(Get32(image, 0xA4));
	NextTrigger = FromId<TriggerTypeClass>(Get32(image, 0xA8));
	FirstEvent = FromId<TEventClass>(Get32(image, 0xAC));
	FirstAction = FromId<TActionClass>(Get32(image, 0xB0));
}
