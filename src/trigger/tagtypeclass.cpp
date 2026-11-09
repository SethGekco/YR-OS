#include "trigger/tagtypeclass.h"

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
