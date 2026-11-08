#include "trigger/triggerclass.h"

#include "game/globals.h"
#include "scenario/scenarioclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggertypeclass.h"

// gamemd 0x726910 TriggerClass::GetHouse() const
// (?) named by behavior, see the header
HouseClass * TriggerClass::GetHouse() const
{
	return House;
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
