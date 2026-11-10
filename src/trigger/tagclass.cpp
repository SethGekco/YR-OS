#include "trigger/tagclass.h"

#include "types/technotypeclass.h"

#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"

#include "object/pointerexpirednotification.h"
#include "runtime/crc.h"
#include "trigger/tagtypeclass.h"

DynamicVectorClass<TagClass *> TagClass::Array;
TagClass **& TagClass::ArrayItems = TagClass::Array.Items;
int & TagClass::ArrayCount = TagClass::Array.Count;

// gamemd 0x6E4DE0 TagClass::TagClass(TagTypeClass*)
TagClass::TagClass(TagTypeClass * type)
	: AbstractClass()
	, Type(type)
{
	FirstTrigger = nullptr;
	InstanceCount = 0;
	// The zero cell at 0xB0E700 (its initializer is 0x6E4CF0).
	DefaultCoords = CellStruct{0, 0};
	Destroyed = false;
	IsExecuting = false;
	// The three appends are DynamicVectorClass::AddItem inlined.
	Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidTrigger.Array.AddItem(this);
	if (type != nullptr) {
		for (TriggerTypeClass * triggerType = type->FirstTrigger; triggerType != nullptr;
			triggerType = triggerType->NextTrigger) {
			// operator new(0x48); a failed allocation is written through in
			// the original.
			TriggerClass * const trigger = new TriggerClass(triggerType);
			trigger->NextTrigger = FirstTrigger;
			FirstTrigger = trigger;
		}
	}
}

// gamemd 0x6E5380 TagClass::ContainsTrigger(TriggerClass const * trigger) const
bool TagClass::ContainsTrigger(TriggerClass const * trigger) const
{
	for (TriggerClass const * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link == trigger) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6E57C0 TagClass::ShouldReplace() const
bool TagClass::ShouldReplace() const
{
	for (TriggerClass const * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link->Type->MustTransfer) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6E5850 TagClass::IsOnlyInstanceOfType() const
bool TagClass::IsOnlyInstanceOfType() const
{
	for (int i = 0; i < ArrayCount; ++i) {
		TagClass const * other = ArrayItems[i];
		if (other != this && other->Type == Type) {
			return false;
		}
	}
	return true;
}

#include "trigger/destroyedobjects.h"

// gamemd 0x6E55C0 TagClass::AddTrigger(TriggerClass *)
void TagClass::AddTrigger(TriggerClass * trigger)
{
	if (trigger == nullptr) {
		// The original writes the chain head into a null trigger (a crash).
		return;
	}
	trigger->NextTrigger = FirstTrigger;
	FirstTrigger = trigger;
}

// gamemd 0x6E55D0 TagClass::RemoveTrigger(TriggerClass *)
bool TagClass::RemoveTrigger(TriggerClass * trigger)
{
	if (trigger == nullptr) {
		return false;
	}
	if (FirstTrigger == trigger) {
		FirstTrigger = trigger->NextTrigger;
		return true;
	}
	for (TriggerClass * link = FirstTrigger; link != nullptr; link = link->NextTrigger) {
		if (link->NextTrigger == trigger) {
			link->NextTrigger = trigger->NextTrigger;
			return true;
		}
	}
	return false;
}

// gamemd 0x6E5230 TagClass::Destroy()
void TagClass::Destroy()
{
	Destroyed = true;
	// The inlined DynamicVectorClass::AddItem, as TriggerClass::Destroy.
	DestroyedObjects.AddItem(this);
}

// gamemd 0x6E5300 TagClass::HasCrossesVerticalLineEvent()
bool TagClass::HasCrossesVerticalLineEvent() const
{
	// The original tests Type, then calls through FirstTrigger unchecked.
	return Type != nullptr && FirstTrigger != nullptr && FirstTrigger->HasCrossesVerticalLineEvent();
}

// gamemd 0x6E5320 TagClass::HasCrossesHorizontalLineEvent()
bool TagClass::HasCrossesHorizontalLineEvent() const
{
	return Type != nullptr && FirstTrigger != nullptr && FirstTrigger->HasCrossesHorizontalLineEvent();
}

// gamemd 0x6E5340 TagClass::HasZoneEntryByEvent()
bool TagClass::HasZoneEntryByEvent() const
{
	return Type != nullptr && FirstTrigger != nullptr && FirstTrigger->HasZoneEntryByEvent();
}

// gamemd 0x6E5360 TagClass::HasAllowWinAction()
bool TagClass::HasAllowWinAction() const
{
	return Type != nullptr && FirstTrigger != nullptr && FirstTrigger->HasAllowWinAction();
}

// gamemd 0x6E55A0 TagClass::GlobalChanged(int)
// From the disassembly: the call's `this` is FirstTrigger (Ghidra passes
// the tag through).
void TagClass::GlobalChanged(int variable)
{
	if (FirstTrigger != nullptr) {
		FirstTrigger->NotifyGlobalChanged(variable);
	}
}

// gamemd 0x6E55B0 TagClass::LocalChanged(int)
void TagClass::LocalChanged(int variable)
{
	if (FirstTrigger != nullptr) {
		FirstTrigger->NotifyLocalChanged(variable);
	}
}

// gamemd 0x6E57F0 TagClass::NotifyGlobalChanged(int)
// From the disassembly: every array entry's FirstTrigger gets the call.
void TagClass::NotifyGlobalChanged(int variable)
{
	for (int i = 0; i < ArrayCount; ++i) {
		ArrayItems[i]->GlobalChanged(variable);
	}
}

// gamemd 0x6E5820 TagClass::NotifyLocalChanged(int)
void TagClass::NotifyLocalChanged(int variable)
{
	for (int i = 0; i < ArrayCount; ++i) {
		ArrayItems[i]->LocalChanged(variable);
	}
}

// gamemd 0x6E56A0 TagClass::GetClassID(ClassID *) const
long TagClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x54F6E432, 0x11D209ED, 0x6000A5AC, 0xB55B0508.
	*id = ClassID{0x54F6E432, 0x09ED, 0x11D2, {0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x6E52A0 TagClass::GetInstance(TagTypeClass*)
// A null type is not refused here (TriggerClass::GetInstance refuses it): a
// tag whose Type is null answers, else a tag is built from the null type.
TagClass * TagClass::GetInstance(TagTypeClass * type)
{
	for (int i = 0; i < ArrayCount; ++i) {
		if (ArrayItems[i]->Type == type) {
			return ArrayItems[i];
		}
	}
	// The original answers null when the 0x38-byte allocation fails.
	return new TagClass(type);
}

// gamemd 0x6E5610 TagClass::PointerExpired(AbstractClass *, bool)
void TagClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (static_cast<AbstractClass *>(Type) == object) {
		Type = nullptr;
	}
	// Also for a null object and no trigger: the comparison holds, and the
	// original then reads the next link through the null trigger; here the
	// chain stays empty.
	if (static_cast<AbstractClass *>(FirstTrigger) == object && FirstTrigger != nullptr) {
		FirstTrigger = FirstTrigger->NextTrigger;
	}
	if (Type != nullptr) {
		return;
	}
	Destroyed = true;
	// The inlined DynamicVectorClass::AddItem, as Destroy.
	DestroyedObjects.AddItem(this);
}

// gamemd 0x6E56E0 TagClass::ComputeCRC(CRCEngine &) const
// The type's id is read without a check: a tag without a type faults in
// the original; here its id is left out.
void TagClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	if (Type != nullptr) {
		crc(Type->Fetch_ID());
	}
	if (FirstTrigger != nullptr) {
		crc(FirstTrigger->Fetch_ID());
	}
	crc(Destroyed);
}
