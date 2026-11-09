#include "trigger/tagclass.h"

#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"

TagClass ** TagClass::ArrayItems = nullptr;
int TagClass::ArrayCount = 0;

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
