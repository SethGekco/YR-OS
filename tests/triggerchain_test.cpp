// VERIFIES 0x726250
// VERIFIES 0x726290
// VERIFIES 0x7262D0
// VERIFIES 0x726310
// VERIFIES 0x726350
// VERIFIES 0x7263A0
// VERIFIES 0x7263D0
// VERIFIES 0x726720
// VERIFIES 0x6E55C0
// VERIFIES 0x6E55D0
// VERIFIES 0x6E5230
// VERIFIES 0x6E5DD0
// VERIFIES 0x6E5E00
// VERIFIES 0x6E62E0
// VERIFIES 0x6E6220
// VERIFIES 0x6E6250
// VERIFIES 0x6E6280
// VERIFIES 0x6E62B0
// VERIFIES 0x7271E0
// VERIFIES 0x7279E0
// VERIFIES 0x727A40
// VERIFIES the TriggerClass chain queries 0x726250, 0x726290, 0x7262D0,
// 0x726310, 0x726350, the notifications 0x7263A0 / 0x7263D0 and Destroy
// 0x726720; TagClass::AddTrigger 0x6E55C0, RemoveTrigger 0x6E55D0, Destroy
// 0x6E5230; TagTypeClass::AddTrigger 0x6E5DD0, RemoveTrigger 0x6E5E00,
// ContainsTrigger 0x6E62E0, HasAllowWinAction 0x6E6220,
// HasCrossesHorizontalLineEvent 0x6E6250, HasCrossesVerticalLineEvent
// 0x6E6280, HasZoneEntryByEvent 0x6E62B0; TriggerTypeClass::GetFlags
// 0x7271E0, RemoveAction 0x7279E0, RemoveEvent 0x727A40. Expected values
// worked out by hand from the pseudocode.
#include "game/globals.h"
#include "scenario/scenarioclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

TEventClass * NewEvent(int kind, int value, TEventClass * next)
{
	TEventClass * event = new TEventClass;
	event->EventKind = kind;
	event->Value = value;
	event->NextEvent = next;
	return event;
}

TActionClass * NewAction(int kind, TActionClass * next)
{
	TActionClass * action = new TActionClass;
	action->ActionKind = kind;
	action->NextAction = next;
	return action;
}

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	Unsorted::CurrentFrame = 1000;

	// Three trigger types: A watches global 3 and crosses a horizontal
	// line; B has AllowWin and an elapsed timer; C watches local 5 and a
	// zone entry.
	TriggerTypeClass typeA;
	typeA.FirstEvent = NewEvent(TEventClass::GlobalSet, 3, NewEvent(TEventClass::CrossesHorizontalLine, 0, nullptr));
	TriggerTypeClass typeB;
	typeB.FirstEvent = NewEvent(TEventClass::ElapsedTime, 4, nullptr);
	typeB.FirstAction = NewAction(TActionClass::AllowWin, NewAction(0x0E, nullptr));
	TriggerTypeClass typeC;
	typeC.FirstEvent = NewEvent(TEventClass::LocalCleared, 5, NewEvent(TEventClass::ZoneEntryBy, 0, nullptr));
	TriggerTypeClass typeD;  // nothing at all

	// --- TriggerClass chain queries ---
	TriggerClass a;
	a.Type = &typeA;
	TriggerClass b;
	b.Type = &typeB;
	TriggerClass c;
	c.Type = &typeC;
	TriggerClass d;
	d.Type = &typeD;
	// Chain d -> b -> c -> a (d first).
	d.NextTrigger = &b;
	b.NextTrigger = &c;
	c.NextTrigger = &a;

	Check("WhatAmI", static_cast<int>(a.WhatAmI()) == 38 && static_cast<int>(TagClass().WhatAmI()) == 44);
	Check("horizontal on the chain end", a.HasCrossesHorizontalLineEvent());
	Check("horizontal reached through c and a", b.HasCrossesHorizontalLineEvent() && c.HasCrossesHorizontalLineEvent());
	Check("chain horizontal recurses to the end", d.HasCrossesHorizontalLineEvent());
	Check("chain vertical none", !d.HasCrossesVerticalLineEvent());
	Check("chain zone entry", d.HasZoneEntryByEvent() && !a.HasZoneEntryByEvent());
	Check("chain allow win", d.HasAllowWinAction() && !c.HasAllowWinAction());
	// Global: only one link down (quirk).
	Check("global on this trigger", a.HasGlobalSetOrClearedEvent(3) && !a.HasGlobalSetOrClearedEvent(4));
	Check("global one link down", c.HasGlobalSetOrClearedEvent(3));
	Check("global two links down is missed", !b.HasGlobalSetOrClearedEvent(3) && !d.HasGlobalSetOrClearedEvent(3));

	// Notifications reset the timers of the matching triggers only.
	a.Timer.TimeLeft = 0;
	b.Timer.TimeLeft = 0;
	c.Timer.TimeLeft = 0;
	d.Timer.TimeLeft = 0;
	d.NotifyGlobalChanged(3);
	// A's ResetTimers: no ElapsedTime/RandomDelay events, so nothing set;
	// but the call happened (StartTime untouched too). Use B's timer to see
	// a reset: B watches nothing global, so it must stay.
	Check("global notify leaves B", b.Timer.TimeLeft == 0 && b.Timer.StartTime == -1);
	typeB.FirstEvent->NextEvent = NewEvent(TEventClass::GlobalCleared, 9, nullptr);
	d.NotifyGlobalChanged(9);
	Check("global notify resets B", b.Timer.TimeLeft == 60 && b.Timer.StartTime == 1000);
	b.Timer.TimeLeft = 0;
	d.NotifyGlobalChanged(1);
	Check("global notify of another variable", b.Timer.TimeLeft == 0);
	typeC.FirstEvent->NextEvent->NextEvent = NewEvent(TEventClass::ElapsedTime, 2, nullptr);
	d.NotifyLocalChanged(5);
	Check("local notify resets C", c.Timer.TimeLeft == 30 && b.Timer.TimeLeft == 0);
	c.Timer.TimeLeft = 0;
	a.NotifyLocalChanged(5);
	Check("local notify starts at this trigger", c.Timer.TimeLeft == 0);

	// --- Destroy ---
	Check("destroy list empty", DestroyedObjects.Count == 0);
	a.Destroy();
	Check("trigger destroyed", a.Destroyed && DestroyedObjects.Count == 1 && DestroyedObjects.Items[0] == &a);
	TagClass tag;
	tag.Destroy();
	Check("tag destroyed", tag.Destroyed && DestroyedObjects.Count == 2 && DestroyedObjects.Items[1] == &tag);
	Check("destroy list grew by ten", DestroyedObjects.Capacity == 10);
	// A full list that may not grow drops the object.
	AbstractClass * fixed[2] = {};
	DestroyedObjects.SetCapacity(2, fixed);
	DestroyedObjects.Count = 2;
	TriggerClass extra;
	extra.Type = &typeD;
	extra.Destroy();
	Check("full fixed list drops", extra.Destroyed && DestroyedObjects.Count == 2);
	DestroyedObjects.SetCapacity(0);

	// --- TagClass trigger chain ---
	TagClass t;
	TriggerClass t1;
	TriggerClass t2;
	TriggerClass t3;
	t.AddTrigger(&t1);
	t.AddTrigger(&t2);
	t.AddTrigger(&t3);
	Check("tag chain order", t.FirstTrigger == &t3 && t3.NextTrigger == &t2 && t2.NextTrigger == &t1 && t1.NextTrigger == nullptr);
	t.AddTrigger(nullptr);
	Check("tag add null ignored", t.FirstTrigger == &t3);
	Check("tag remove middle", t.RemoveTrigger(&t2) && t3.NextTrigger == &t1);
	Check("tag remove absent", !t.RemoveTrigger(&t2) && !t.RemoveTrigger(nullptr));
	Check("tag remove head", t.RemoveTrigger(&t3) && t.FirstTrigger == &t1);
	Check("tag remove last", t.RemoveTrigger(&t1) && t.FirstTrigger == nullptr);
	Check("tag remove from empty", !t.RemoveTrigger(&t1));

	// --- TagTypeClass trigger type chain ---
	TagTypeClass tt;
	Check("tag type add", tt.AddTrigger(&typeA) && tt.AddTrigger(&typeB) && tt.FirstTrigger == &typeB && typeB.NextTrigger == &typeA);
	Check("tag type add null", !tt.AddTrigger(nullptr) && tt.FirstTrigger == &typeB);
	Check("tag type contains", tt.ContainsTrigger(&typeA) && tt.ContainsTrigger(&typeB) && !tt.ContainsTrigger(&typeC) && !tt.ContainsTrigger(nullptr));
	Check("tag type allow win", tt.HasAllowWinAction());
	Check("tag type horizontal", tt.HasCrossesHorizontalLineEvent());
	Check("tag type vertical", !tt.HasCrossesVerticalLineEvent());
	Check("tag type zone", !tt.HasZoneEntryByEvent());
	Check("tag type add C", tt.AddTrigger(&typeC) && tt.HasZoneEntryByEvent());
	Check("tag type remove middle", tt.RemoveTrigger(&typeB) && typeC.NextTrigger == &typeA && !tt.HasAllowWinAction());
	Check("tag type remove absent", !tt.RemoveTrigger(&typeB) && !tt.RemoveTrigger(nullptr));
	Check("tag type remove head", tt.RemoveTrigger(&typeC) && tt.FirstTrigger == &typeA);
	Check("tag type remove last", tt.RemoveTrigger(&typeA) && tt.FirstTrigger == nullptr);
	Check("tag type empty queries", !tt.HasAllowWinAction() && !tt.HasCrossesHorizontalLineEvent());

	// --- TriggerTypeClass::GetFlags ---
	// RemoveTrigger leaves the removed type's NextTrigger as it was (quirk),
	// so the links are cleared by hand first.
	Check("removed type keeps its link", typeB.NextTrigger == &typeA);
	typeA.NextTrigger = nullptr;
	typeB.NextTrigger = nullptr;
	typeC.NextTrigger = nullptr;
	// A: GlobalSet (0x1B) -> 0x10; CrossesHorizontalLine (0x19) -> 1.
	Check("flags A", typeA.GetFlags() == 0x11);
	// B: ElapsedTime (0x0D) -> 0x10; GlobalCleared (0x1C) -> 0x10; actions
	// AllowWin (0x0F) -> 0, 0x0E -> 2.
	Check("flags B", typeB.GetFlags() == 0x12);
	// D: nothing.
	Check("flags D", typeD.GetFlags() == 0);
	// Chained: B -> D -> A.
	typeB.NextTrigger = &typeD;
	typeD.NextTrigger = &typeA;
	Check("flags chained", typeB.GetFlags() == 0x13 && typeD.GetFlags() == 0x11);
	typeB.NextTrigger = nullptr;
	typeD.NextTrigger = nullptr;

	// --- RemoveAction / RemoveEvent (they delete) ---
	TActionClass * actionHead = typeB.FirstAction;
	TActionClass * actionSecond = actionHead->NextAction;
	Check("remove absent action", !typeB.RemoveAction(nullptr) && !typeB.RemoveAction(typeA.FirstAction));
	Check("remove second action", typeB.RemoveAction(actionSecond) && actionHead->NextAction == nullptr && typeB.FirstAction == actionHead);
	Check("remove head action", typeB.RemoveAction(actionHead) && typeB.FirstAction == nullptr);
	TEventClass * eventHead = typeA.FirstEvent;
	TEventClass * eventSecond = eventHead->NextEvent;
	Check("remove head event", typeA.RemoveEvent(eventHead) && typeA.FirstEvent == eventSecond);
	Check("remove last event", typeA.RemoveEvent(eventSecond) && typeA.FirstEvent == nullptr);
	Check("remove from empty", !typeA.RemoveEvent(eventSecond));
	// Clean the rest up through the same path.
	while (typeB.FirstEvent != nullptr) {
		typeB.RemoveEvent(typeB.FirstEvent);
	}
	while (typeC.FirstEvent != nullptr) {
		typeC.RemoveEvent(typeC.FirstEvent);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
