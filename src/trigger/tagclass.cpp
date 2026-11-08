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
