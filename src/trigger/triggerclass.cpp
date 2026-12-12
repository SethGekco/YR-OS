#include "trigger/triggerclass.h"

#include "types/technotypeclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "scenario/scenarioclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggertypeclass.h"

#include <new>

// gamemd 0x726910 TriggerClass::GetHouse() const
// (?) named by behavior, see the header
HouseClass * TriggerClass::GetHouse() const
{
	return House;
}

// gamemd 0x7266C0 TriggerClass::SetEventOccured(unsigned char) (?)
void TriggerClass::SetEventOccured(unsigned char index)
{
	OccuredEvents |= 1u << (index & 0x1F); // +0x40
}

// gamemd 0x7266E0 TriggerClass::ClearEventOccured(unsigned char) (?)
void TriggerClass::ClearEventOccured(unsigned char index)
{
	OccuredEvents &= ~(1u << (index & 0x1F));
}

// gamemd 0x726700 TriggerClass::HasEventOccured(unsigned char) const (?)
bool TriggerClass::HasEventOccured(unsigned char index) const
{
	return (OccuredEvents & (1u << (index & 0x1F))) != 0;
}

// gamemd 0x726780 TriggerClass::IsDestroyed() const (?)
bool TriggerClass::IsDestroyed() const
{
	return Destroyed; // +0x30
}

// gamemd 0x726920 TriggerClass::SetHouse(HouseClass *) (?)
void TriggerClass::SetHouse(HouseClass * house)
{
	House = house; // +0x2C
}

// gamemd 0x726400 TriggerClass::ResetTimers()
void TriggerClass::ResetTimers()
{
	// The bit index is a byte in the original and the shift takes it modulo
	// 32; a type with more than 32 events wraps around. Kept.
	unsigned char bit = 0;
	for (TEventClass const * event = Type->FirstEvent; event != nullptr; event = event->NextEvent) {
		if (event->EventKind == TEventClass::ElapsedTime) {
			int seconds = event->Value;
			Timer.StartTime = Unsorted::CurrentFrame;
			// The original stores an uninitialized stack word in the timer's
			// clock slot (+0x04), which carries no data; left alone here.
			Timer.TimeLeft = seconds * 15;
			OccuredEvents &= ~(1u << (bit & 0x1F));
		}
		if (event->EventKind == TEventClass::RandomDelay) {
			int extra = ScenarioClass::Instance->Random.RandomRanged(0, event->Value);
			int seconds = event->Value;
			Timer.StartTime = Unsorted::CurrentFrame;
			Timer.TimeLeft = (seconds / 2 + extra) * 15;
			OccuredEvents &= ~(1u << (bit & 0x1F));
		}
		++bit;
	}
}

#include "trigger/destroyedobjects.h"

// gamemd 0x726250 TriggerClass::HasCrossesHorizontalLineEvent() const
bool TriggerClass::HasCrossesHorizontalLineEvent() const
{
	if (NextTrigger == nullptr) {
		return Type->HasCrossesHorizontalLineEvent();
	}
	if (Type->HasCrossesHorizontalLineEvent()) {
		return true;
	}
	return NextTrigger->HasCrossesHorizontalLineEvent();
}

// gamemd 0x726290 TriggerClass::HasCrossesVerticalLineEvent() const
bool TriggerClass::HasCrossesVerticalLineEvent() const
{
	if (NextTrigger == nullptr) {
		return Type->HasCrossesVerticalLineEvent();
	}
	if (Type->HasCrossesVerticalLineEvent()) {
		return true;
	}
	return NextTrigger->HasCrossesVerticalLineEvent();
}

// gamemd 0x7262D0 TriggerClass::HasZoneEntryByEvent() const
bool TriggerClass::HasZoneEntryByEvent() const
{
	if (NextTrigger == nullptr) {
		return Type->HasZoneEntryByEvent();
	}
	if (Type->HasZoneEntryByEvent()) {
		return true;
	}
	return NextTrigger->HasZoneEntryByEvent();
}

// gamemd 0x726310 TriggerClass::HasAllowWinAction() const
bool TriggerClass::HasAllowWinAction() const
{
	if (NextTrigger == nullptr) {
		return Type->HasAllowWinAction();
	}
	if (Type->HasAllowWinAction()) {
		return true;
	}
	return NextTrigger->HasAllowWinAction();
}

// gamemd 0x726350 TriggerClass::HasGlobalSetOrClearedEvent(int variable) const
bool TriggerClass::HasGlobalSetOrClearedEvent(int variable) const
{
	if (NextTrigger == nullptr) {
		return Type->HasGlobalSetOrClearedEvent(variable);
	}
	if (Type->HasGlobalSetOrClearedEvent(variable)) {
		return true;
	}
	// Quirk: unlike the three above, this asks the next trigger's type
	// directly instead of recursing, so a third trigger in the chain is
	// never consulted.
	return NextTrigger->Type->HasGlobalSetOrClearedEvent(variable);
}

// gamemd 0x7263A0 TriggerClass::NotifyGlobalChanged(int variable)
void TriggerClass::NotifyGlobalChanged(int variable)
{
	for (TriggerClass * trigger = this; trigger != nullptr; trigger = trigger->NextTrigger) {
		if (trigger->Type->HasGlobalSetOrClearedEvent(variable)) {
			trigger->ResetTimers();
		}
	}
}

// gamemd 0x7263D0 TriggerClass::NotifyLocalChanged(int variable)
void TriggerClass::NotifyLocalChanged(int variable)
{
	for (TriggerClass * trigger = this; trigger != nullptr; trigger = trigger->NextTrigger) {
		if (trigger->Type->HasLocalSetOrClearedEvent(variable)) {
			trigger->ResetTimers();
		}
	}
}

// gamemd 0x726720 TriggerClass::Destroy()
void TriggerClass::Destroy()
{
	Destroyed = true;
	// The inlined DynamicVectorClass::AddItem: a full vector that may not
	// grow drops the trigger (it is still marked destroyed).
	DestroyedObjects.AddItem(this);
}

#include "game/globals.h"
#include "object/pointerexpirednotification.h"
#include "object/pointerexpirednotification.h"
#include "scenario/scenarioclass.h"
#include "trigger/triggertypeclass.h"

// gamemd 0x4E65E0 TriggerClass::Array initializer (?)
// gamemd 0x4E6620 TriggerClass::Array exit routine (?)
DynamicVectorClass<TriggerClass *> TriggerClass::Array; // 0xA8EAE8

// gamemd 0x725FA0 TriggerClass::TriggerClass(TriggerTypeClass*)
TriggerClass::TriggerClass(TriggerTypeClass * type)
	: AbstractClass()
	, Type(type)
{
	NextTrigger = nullptr;
	House = nullptr;
	Destroyed = false;
	// The timer's clock word is written 0 here, unlike the other
	// constructors' uninitialized stack word.
	Timer.StartTime = Unsorted::CurrentFrame;
	Timer.Clock = 0;
	Timer.TimeLeft = 0;
	OccuredEvents = 0;
	Enabled = true;
	// The original stores the four vtable pointers, then appends to the
	// three lists with DynamicVectorClass::AddItem inlined.
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidTrigger.Array.AddItem(this);
	Array.AddItem(this);
	if (Type != nullptr) {
		ResetTimers();
		int const difficulty = ScenarioClass::Instance->Difficulty1;
		if (!Type->Enabled
			|| (difficulty == 0 && !Type->Difficulty[0])
			|| (difficulty == 1 && !Type->Difficulty[1])
			|| (difficulty == 2 && !Type->Difficulty[2])) {
			Enabled = false;
		}
	}
}

// gamemd 0x726820 TriggerClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL TriggerClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xC02D1590, 0x11D20A2A, 0x6000A7AC, 0xB55B0508.
	*id = ClassID{0xC02D1590, 0x0A2A, 0x11D2, {0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x726690 TriggerClass::PointerExpired(AbstractClass *, bool)
void TriggerClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (reinterpret_cast<AbstractClass *>(Type) == object) {
		Type = nullptr;
	}
	// The executable would read address 0x28 for a null object with no next
	// trigger; the null stays here.
	if (NextTrigger != nullptr && static_cast<AbstractClass *>(NextTrigger) == object) {
		NextTrigger = NextTrigger->NextTrigger;
	}
	if (reinterpret_cast<AbstractClass *>(House) == object) {
		House = nullptr;
	}
}

// gamemd 0x726630 TriggerClass::GetInstance(TriggerTypeClass*)
TriggerClass * TriggerClass::GetInstance(TriggerTypeClass * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i]->Type == type) {
			return Array.Items[i];
		}
	}
	// operator new (0x7C8E17) of 0x48 bytes: null when it fails.
	return new (std::nothrow) TriggerClass(type);
}

#include "runtime/crc.h"
#include "runtime/fixes.h"

// gamemd 0x726790 TriggerClass::ComputeCRC(CRCEngine &) const
void TriggerClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	// FIX TriggerCRCNoType: the executable reads the type's id unchecked,
	// so a trigger without a type reads through null (a fault); this
	// leaves its id out.
	if (!Fixes::Enabled || Type != nullptr) {
		crc(Type->Fetch_ID());
	}
	if (NextTrigger != nullptr) {
		crc(NextTrigger->Fetch_ID());
	}
	crc(Destroyed);
	crc(Enabled);
	// CDTimerClass::GetTimeLeft inlined: the frames left, none once the
	// timer has run out; the stored count while it is stopped.
	int remaining = Timer.TimeLeft;
	if (Timer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - Timer.StartTime;
		remaining = elapsed < remaining ? remaining - elapsed : 0;
	}
	crc(remaining);
	crc(static_cast<int>(OccuredEvents));
}

// gamemd 0x7264C0 TriggerClass::RegisterEvent(TriggerEvent, ObjectClass *, bool, bool, TechnoClass *)
bool TriggerClass::RegisterEvent(int event, ObjectClass * object, bool forceFire, bool persistent, TechnoClass * source)
{
	if (!Enabled || Destroyed) { // +0x44, +0x30
		return false;
	}
	bool all = true;
	if (!forceFire) {
		int index = 0;
		for (TEventClass * item = Type->FirstEvent; item != nullptr; item = item->NextEvent, ++index) { // +0xAC, +0x28
			// (The shift count is masked to five bits, as x86's is.)
			unsigned const bit = 1u << (index & 0x1F);
			bool occurred = (OccuredEvents & bit) != 0; // +0x40
			if (!occurred) {
				// The house of the type's country (HouseTypeClass +0xB4).
				// The original reads the index through the type's house
				// without a null test and faults on a type that has none;
				// such a type has no house here.
				HouseClass * const house = Type->House != nullptr // +0xA4
					? HouseClass::FindByCountryIndex(Type->House->TypeIndex)
					: nullptr;
				// `persistent` goes by address: the event's test may set it,
				// for this event and every later one.
				occurred = item->HasOccured(event, house, object, &Timer, &persistent, source); // +0x34
				if (!occurred) {
					all = false;
				}
			}
			if (occurred) {
				if (item->GetHouse() != nullptr) {
					House = item->GetHouse(); // +0x2C
				}
				if (persistent && item->GetStateA() && item->GetStateB()) {
					OccuredEvents |= bit;
				}
			}
		}
		if (!all) {
			return false;
		}
	}
	if (persistent) {
		ResetTimers();
	}
	return all;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TriggerClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EF990 VectorClass<TriggerClass *>::~VectorClass() (deleting)
// gamemd 0x4EF9E0 DynamicVectorClass<TriggerClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TriggerClass *>::~VectorClass();
// gamemd 0x4EA420 VectorClass<TriggerClass *>::operator==(VectorClass<TriggerClass *> const &) const
template bool VectorClass<TriggerClass *>::operator==(VectorClass<TriggerClass *> const &) const;
// gamemd 0x4EA460 VectorClass<TriggerClass *>::SetCapacity(int, TriggerClass * *)
template bool VectorClass<TriggerClass *>::SetCapacity(int, TriggerClass * *);
// gamemd 0x4EA5A0 DynamicVectorClass<TriggerClass *>::SetCapacity(int, TriggerClass * *)
template bool DynamicVectorClass<TriggerClass *>::SetCapacity(int, TriggerClass * *);
// gamemd 0x4EA510 VectorClass<TriggerClass *>::Clear()
template void VectorClass<TriggerClass *>::Clear();
// gamemd 0x4E8540 DynamicVectorClass<TriggerClass *>::Clear()
template void DynamicVectorClass<TriggerClass *>::Clear();
// gamemd 0x4EA540 VectorClass<TriggerClass *>::FindItemIndex(TriggerClass * const &) const
template int VectorClass<TriggerClass *>::FindItemIndex(TriggerClass * const &) const;
// gamemd 0x4EA650 DynamicVectorClass<TriggerClass *>::FindItemIndex(TriggerClass * const &) const
template int DynamicVectorClass<TriggerClass *>::FindItemIndex(TriggerClass * const &) const;
// gamemd 0x4EA580 VectorClass<TriggerClass *>::GetItemIndex(TriggerClass * const *) const
// gamemd 0x4E8570 VectorClass<TriggerClass *>::GetItemIndex(TriggerClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TriggerClass *>::GetItemIndex(TriggerClass * const *) const;
// gamemd 0x4E8590 VectorClass<TriggerClass *>::GetItem(int) const
template TriggerClass * VectorClass<TriggerClass *>::GetItem(int) const;

// gamemd 0x7268F0 TriggerClass::Enable() (?)
void TriggerClass::Enable()
{
	Enabled = true;
	ResetTimers();
}

#include "trigger/tactionclass.h"

// gamemd 0x7265C0 TriggerClass::FireActions(ObjectClass *, CellStruct)
bool TriggerClass::FireActions(ObjectClass * object, CellStruct cell)
{
	if (!Enabled || Destroyed) { // +0x44, +0x30
		return false;
	}
	bool fired = false;
	for (TActionClass * action = Type->FirstAction; action != nullptr; action = action->NextAction) { // +0xB0, +0x28
		// The house of the type's country (HouseTypeClass +0xB4), looked
		// up again for every action. As in RegisterEvent: the original
		// reads the index through the type's house without a null test
		// and faults on a type that has none; such a type has no house
		// here.
		HouseClass * const house = Type->House != nullptr // +0xA4
			? HouseClass::FindByCountryIndex(Type->House->TypeIndex)
			: nullptr;
		if (action->Execute(house, object, this, cell)) {
			fired = true;
		}
	}
	return fired;
}

// gamemd 0x7268D0 TriggerClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TriggerClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

void TriggerClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Type));
	Put32(image, 0x28, IdOf(NextTrigger));
	Put32(image, 0x2C, IdOf(House));
	image[0x30] = Destroyed ? 1 : 0;
	Put32(image, 0x34, static_cast<unsigned>(Timer.StartTime));
	Put32(image, 0x38, static_cast<unsigned>(Timer.Clock));
	Put32(image, 0x3C, static_cast<unsigned>(Timer.TimeLeft));
	Put32(image, 0x40, OccuredEvents);
	image[0x44] = Enabled ? 1 : 0;
}

void TriggerClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	Type = FromId<TriggerTypeClass>(Get32(image, 0x24));
	NextTrigger = FromId<TriggerClass>(Get32(image, 0x28));
	House = FromId<HouseClass>(Get32(image, 0x2C));
	Destroyed = image[0x30] != 0;
	Timer.StartTime = static_cast<int>(Get32(image, 0x34));
	Timer.Clock = static_cast<int>(Get32(image, 0x38));
	Timer.TimeLeft = static_cast<int>(Get32(image, 0x3C));
	OccuredEvents = Get32(image, 0x40);
	Enabled = image[0x44] != 0;
}

// gamemd 0x726860 TriggerClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TriggerClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x4101C0) and the vtables again: the
	// language's part.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type));        // +0x24
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NextTrigger)); // +0x28
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&House));       // +0x2C
	return 0;
}
