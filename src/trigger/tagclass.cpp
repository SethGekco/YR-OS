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
