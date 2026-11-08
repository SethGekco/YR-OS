#include "trigger/triggertypeclass.h"

#include "trigger/tactionclass.h"
#include "trigger/teventclass.h"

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
