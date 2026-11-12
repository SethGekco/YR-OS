// VERIFIES 0x726F50
// VERIFIES 0x726F80
// VERIFIES 0x726FB0
// VERIFIES 0x726FE0
// VERIFIES 0x727010
// VERIFIES 0x727050
// VERIFIES 0x71F680
// VERIFIES 0x71F950
// VERIFIES 0x71F9C0
// VERIFIES 0x6E3B60
// VERIFIES 0x6E3EE0
// VERIFIES 0x6E5380
// VERIFIES 0x6E57C0
// VERIFIES 0x6E5850
// VERIFIES 0x726400
// VERIFIES 0x726F50 .. 0x727050 (TriggerTypeClass::Has*), 0x71F680
// (TEventClass::GetAttachType), 0x71F950 / 0x71F9C0 (GetStateA / GetStateB),
// 0x6E3B60 / 0x6E3EE0 (TActionClass::GetMode / GetFlags), 0x6E5380
// (TagClass::ContainsTrigger), 0x6E57C0 (ShouldReplace), 0x6E5850
// (IsOnlyInstanceOfType) and 0x726400 (TriggerClass::ResetTimers). Expected
// values read off the pseudocode's switch tables and worked out by hand.
#include "game/globals.h"
#include "scenario/scenarioclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

TEventClass MakeEvent(int kind, int value, TEventClass * next)
{
	TEventClass event{};
	event.EventKind = kind;
	event.Value = value;
	event.NextEvent = next;
	return event;
}

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	// TriggerTypeClass: five chained events, two actions.
	TEventClass e5 = MakeEvent(TEventClass::RandomDelay, 10, nullptr);
	TEventClass e4 = MakeEvent(TEventClass::LocalCleared, 2, &e5);
	TEventClass e3 = MakeEvent(TEventClass::CrossesVerticalLine, 0, &e4);
	TEventClass e2 = MakeEvent(TEventClass::GlobalSet, 7, &e3);
	TEventClass e1 = MakeEvent(TEventClass::ElapsedTime, 4, &e2);
	TActionClass a2{};
	a2.ActionKind = TActionClass::AllowWin;
	TActionClass a1{};
	a1.ActionKind = 3;
	a1.NextAction = &a2;
	TriggerTypeClass type{};
	type.FirstEvent = &e1;
	type.FirstAction = &a1;

	Check("vertical line event", type.HasCrossesVerticalLineEvent());
	Check("no horizontal line event", !type.HasCrossesHorizontalLineEvent());
	Check("no zone entry event", !type.HasZoneEntryByEvent());
	Check("global set 7", type.HasGlobalSetOrClearedEvent(7));
	Check("no global set 8", !type.HasGlobalSetOrClearedEvent(8));
	Check("local cleared 2", type.HasLocalSetOrClearedEvent(2));
	Check("no local 7", !type.HasLocalSetOrClearedEvent(7));
	Check("allow win action", type.HasAllowWinAction());
	a1.NextAction = nullptr;
	Check("no allow win action", !type.HasAllowWinAction());
	type.FirstAction = nullptr;
	Check("no actions", !type.HasAllowWinAction());
	TriggerTypeClass empty{};
	Check("no events", !empty.HasCrossesVerticalLineEvent() && !empty.HasGlobalSetOrClearedEvent(0));
	e2.EventKind = TEventClass::GlobalCleared;
	Check("global cleared counts too", type.HasGlobalSetOrClearedEvent(7));
	e4.EventKind = TEventClass::LocalSet;
	Check("local set counts too", type.HasLocalSetOrClearedEvent(2));

	// TEventClass tables.
	Check("attach type 0", TEventClass::GetAttachType(0) == 3);
	Check("attach type 8 (any event)", TEventClass::GetAttachType(8) == 0x1F);
	Check("attach type zone entry", TEventClass::GetAttachType(0x18) == 5);
	Check("attach type elapsed time", TEventClass::GetAttachType(0x0D) == 0x10);
	Check("attach type thieved by", TEventClass::GetAttachType(3) == 8);
	Check("attach type unknown", TEventClass::GetAttachType(0x3E) == 0 && TEventClass::GetAttachType(-1) == 0);
	TEventClass probe{};
	probe.EventKind = 1;
	Check("state A of 1", probe.GetStateA());
	Check("state B of 1", !probe.GetStateB());
	probe.EventKind = 0x0D;
	Check("state A of elapsed time", !probe.GetStateA());
	Check("state B of elapsed time", probe.GetStateB());
	probe.EventKind = 0x3B;
	Check("state A of 0x3B", probe.GetStateA());
	Check("state B of 0x3B", !probe.GetStateB());

	// TActionClass tables.
	Check("mode 1", TActionClass::GetMode(1) == 0x0D);
	Check("mode 0x14", TActionClass::GetMode(0x14) == 1);
	Check("mode 100", TActionClass::GetMode(100) == 2);
	Check("mode 99", TActionClass::GetMode(99) == 0x26);
	Check("mode 0x83", TActionClass::GetMode(0x83) == 0x2F);
	Check("mode 0x90", TActionClass::GetMode(0x90) == 0x0A);
	Check("mode 0", TActionClass::GetMode(0) == 0);
	Check("mode 0x91", TActionClass::GetMode(0x91) == 0);
	Check("flags 0xE", TActionClass::GetFlags(0x0E) == 2);
	Check("flags 0x6F", TActionClass::GetFlags(0x6F) == 2);
	Check("flags 0xF", TActionClass::GetFlags(0x0F) == 0);

	// TagClass.
	TriggerTypeClass plainType{};
	TriggerTypeClass transferType{};
	transferType.MustTransfer = true;
	TriggerClass t2{};
	t2.Type = &plainType;
	TriggerClass t1{};
	t1.Type = &plainType;
	t1.NextTrigger = &t2;
	TriggerClass t3{};
	TagTypeClass * tagTypeX = reinterpret_cast<TagTypeClass *>(0x10);
	TagTypeClass * tagTypeY = reinterpret_cast<TagTypeClass *>(0x20);
	TagClass tag{};
	tag.Type = tagTypeX;
	tag.FirstTrigger = &t1;
	Check("contains first trigger", tag.ContainsTrigger(&t1));
	Check("contains chained trigger", tag.ContainsTrigger(&t2));
	Check("does not contain another", !tag.ContainsTrigger(&t3));
	Check("does not contain null", !tag.ContainsTrigger(nullptr));
	Check("no transfer", !tag.ShouldReplace());
	t2.Type = &transferType;
	Check("transfer on a chained trigger", tag.ShouldReplace());
	TagClass other{};
	other.Type = tagTypeY;
	TagClass * tags[2] = {&tag, &other};
	TagClass::ArrayItems = tags;
	TagClass::ArrayCount = 2;
	Check("only instance", tag.IsOnlyInstanceOfType());
	other.Type = tagTypeX;
	Check("not the only instance", !tag.IsOnlyInstanceOfType() && !other.IsOnlyInstanceOfType());
	TagClass::ArrayCount = 1;
	Check("alone in the array", tag.IsOnlyInstanceOfType());

	// TriggerClass::ResetTimers: event 0 is not a timer, event 1 is an
	// elapsed-time of 4 seconds (60 frames), event 2 a random delay of 10.
	static ScenarioClass scenario;  // static storage: everything else starts zeroed
	new (&scenario.Random) Randomizer(1234u);
	ScenarioClass::Instance = &scenario;
	Unsorted::CurrentFrame = 1000;
	TEventClass r2 = MakeEvent(TEventClass::RandomDelay, 10, nullptr);
	TEventClass r1 = MakeEvent(TEventClass::ElapsedTime, 4, &r2);
	TEventClass r0 = MakeEvent(1, 0, &r1);
	TriggerTypeClass timed{};
	timed.FirstEvent = &r0;
	TriggerClass trigger{};
	trigger.Type = &timed;
	trigger.OccuredEvents = 0xFFFFFFFFu;
	trigger.Timer.StartTime = -1;
	trigger.Timer.TimeLeft = 0;
	trigger.ResetTimers();
	Check("timer started now", trigger.Timer.StartTime == 1000);
	// The random delay comes last and overwrites the elapsed-time value:
	// (10 / 2 + r) * 15 with r in 0..10.
	Check("random delay range", trigger.Timer.TimeLeft >= 75 && trigger.Timer.TimeLeft <= 225 && trigger.Timer.TimeLeft % 15 == 0);
	Check("occurred bits 1 and 2 cleared", trigger.OccuredEvents == 0xFFFFFFF9u);

	r1.NextEvent = nullptr;
	trigger.OccuredEvents = 0xFFFFFFFFu;
	trigger.ResetTimers();
	Check("elapsed time alone: 4 seconds", trigger.Timer.TimeLeft == 60);
	Check("occurred bit 1 cleared", trigger.OccuredEvents == 0xFFFFFFFDu);

	TriggerTypeClass untimed{};
	untimed.FirstEvent = &r0;
	r0.NextEvent = nullptr;
	trigger.Type = &untimed;
	trigger.Timer.StartTime = 5;
	trigger.OccuredEvents = 0xFFFFFFFFu;
	trigger.ResetTimers();
	Check("no timer events: nothing changes", trigger.Timer.StartTime == 5 && trigger.OccuredEvents == 0xFFFFFFFFu);

	// The type destructors (wave 12t) delete their chains: the stack
	// events and actions are unlinked first.
	type.FirstEvent = nullptr;
	timed.FirstEvent = nullptr;
	untimed.FirstEvent = nullptr;
	TagClass::ArrayItems = nullptr;
	TagClass::ArrayCount = 0;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
