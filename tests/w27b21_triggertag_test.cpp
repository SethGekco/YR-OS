// Wave 27, batch 21: two trigger action handlers and the tag's question of
// its type's trigger chain. Expected values by hand from the disassembly:
//  - SetTiberiumGrowth (0x6E0270): the byte at +0x90 (Value's low byte)
//    stored at ScenarioClass +0x34A6 (TiberiumGrowthEnabled); AL = 1;
//  - WakeupAllIdle (0x6E02B0): over FootClass::Array (count read each
//    step), each foot whose slot 97 answers 0 (Mission::Sleep), Health
//    (+0x6C) above 0, IsAlive (+0x90), IsOnMap (+0x74), not InLimbo
//    (+0x81) and an Owner (+0x21C) other than the house argument gets
//    slot 122 with (5 = Mission::Guard, 0); AL = 1, an empty list too;
//  - HasCrossesHorizontalLineEvent (0x6E5320) and its three neighbours
//    0x6E5300, 0x6E5340, 0x6E5360: the tag's Type (+0x24) tested, then
//    the TYPE's question (TagTypeClass 0x6E6250, 0x6E6280, 0x6E62B0,
//    0x6E6220: its chain of trigger types, +0xA0 then +0xA8); the tag's
//    own triggers (FirstTrigger, +0x28) are never read. 1 or 0 in EAX.
#include "fakes.h"

#include "game/globals.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

// A foot whose mission queue is recorded (slot 122).
struct Sleeper : FakeFoot
{
	void QueueMission(Mission mission, bool start) override
	{
		++Queued;
		LastMission = mission;
		LastStart = start;
	}
	int Queued = 0;
	Mission LastMission = Mission::None;
	bool LastStart = true;
};

// VERIFIES 0x6E0270
void TestSetTiberiumGrowth(ScenarioClass & scenario)
{
	TActionClass action;
	CellStruct const cell{0, 0};
	struct Row
	{
		int Value;
		bool Before;
		bool After;
	};
	// Only the low byte counts: 0x100 is off, 0x1FF on.
	Row const rows[] = {{1, false, true}, {0, true, false}, {0x100, true, false}, {0x1FF, false, true},
		{-256, true, false}, {0x80, false, true}};
	for (Row const & row : rows) {
		action.Value = row.Value;
		scenario.TiberiumGrowthEnabled = row.Before;
		scenario.VeinGrowthEnabled = false;
		scenario.IceGrowthEnabled = false;
		bool const answer = action.SetTiberiumGrowth(nullptr, nullptr, nullptr, cell);
		Check("SetTiberiumGrowth " + std::to_string(row.Value), answer && scenario.TiberiumGrowthEnabled == row.After
			&& !scenario.VeinGrowthEnabled && !scenario.IceGrowthEnabled);
	}
}

// VERIFIES 0x6E02B0
void TestWakeupAllIdle()
{
	HouseClass house;
	HouseClass other;
	TActionClass action;
	CellStruct const cell{0, 0};
	// One foot that passes every test, then one failing each test alone.
	enum Fault { None, Awake, Dead, NotAlive, OffMap, Limbo, Own, Count };
	std::vector<Sleeper> feet(Count);
	for (int i = 0; i < Count; ++i) {
		Sleeper & foot = feet[static_cast<std::size_t>(i)];
		foot.CurrentMission = Mission::Sleep;
		foot.Health = 10;
		foot.IsAlive = true;
		foot.IsOnMap = true;
		foot.InLimbo = false;
		foot.Owner = &other;
	}
	feet[Awake].CurrentMission = Mission::Guard;
	feet[Dead].Health = 0;
	feet[NotAlive].IsAlive = false;
	feet[OffMap].IsOnMap = false;
	feet[Limbo].InLimbo = true;
	feet[Own].Owner = &house;
	std::vector<FootClass *> list;
	for (Sleeper & foot : feet) {
		list.push_back(&foot);
	}
	FootClass ** const savedItems = FootClass::Array.Items;
	int const savedCount = FootClass::Array.Count;
	FootClass::Array.Items = list.data();
	FootClass::Array.Count = Count;
	Check("WakeupAllIdle: true", action.WakeupAllIdle(&house, nullptr, nullptr, cell));
	Check("WakeupAllIdle: the sleeper to guard, not at once", feet[None].Queued == 1
		&& feet[None].LastMission == Mission::Guard && !feet[None].LastStart);
	char const * const names[Count] = {"", "awake", "dead", "not alive", "off the map", "in limbo", "the house's own"};
	for (int i = Awake; i < Count; ++i) {
		Check(std::string("WakeupAllIdle: not ") + names[i], feet[static_cast<std::size_t>(i)].Queued == 0);
	}
	// A null house: the house's own foot passes now; a foot with no owner
	// equals the null house and is skipped.
	feet[None].Queued = 0;
	action.WakeupAllIdle(nullptr, nullptr, nullptr, cell);
	Check("WakeupAllIdle: no house, the house's own and the sleeper", feet[None].Queued == 1 && feet[Own].Queued == 1);
	feet[None].Queued = 0;
	feet[Own].Queued = 0;
	feet[None].Owner = nullptr;
	action.WakeupAllIdle(nullptr, nullptr, nullptr, cell);
	Check("WakeupAllIdle: no house, an ownerless foot skipped", feet[None].Queued == 0 && feet[Own].Queued == 1);
	// An empty list: true, nothing asked.
	FootClass::Array.Count = 0;
	feet[None].Queued = 0;
	Check("WakeupAllIdle: empty list true", action.WakeupAllIdle(&house, nullptr, nullptr, cell) && feet[None].Queued == 0);
	FootClass::Array.Items = savedItems;
	FootClass::Array.Count = savedCount;
}

// VERIFIES 0x6E5320
// VERIFIES 0x6E5300
// VERIFIES 0x6E5340
// VERIFIES 0x6E5360
void TestTagQuestions()
{
	// The four questions as one table: the event kind or action kind that
	// answers each.
	struct Question
	{
		char const * Name;
		bool (TagClass::*Ask)() const;
		int Event;  // -1: an action
		int Action;
	};
	Question const questions[] = {
		{"horizontal line", &TagClass::HasCrossesHorizontalLineEvent, TEventClass::CrossesHorizontalLine, -1},
		{"vertical line", &TagClass::HasCrossesVerticalLineEvent, TEventClass::CrossesVerticalLine, -1},
		{"zone entry", &TagClass::HasZoneEntryByEvent, TEventClass::ZoneEntryBy, -1},
		{"allow win", &TagClass::HasAllowWinAction, -1, TActionClass::AllowWin},
	};
	for (Question const & question : questions) {
		std::string const name = question.Name;
		TEventClass event;
		TActionClass action;
		TriggerTypeClass plain;  // answers nothing
		TriggerTypeClass answer; // answers the question
		if (question.Event >= 0) {
			event.EventKind = question.Event;
			answer.FirstEvent = &event;
		} else {
			action.ActionKind = question.Action;
			answer.FirstAction = &action;
		}
		TagTypeClass tagType;
		TagClass tag;

		// The type's chain answers, down the chain; no trigger at all.
		tagType.FirstTrigger = &plain;
		plain.NextTrigger = &answer;
		tag.Type = &tagType;
		tag.FirstTrigger = nullptr;
		Check(name + ": the type's chain answers, no triggers", (tag.*question.Ask)());

		// The tag's own trigger answers but the type's chain does not: no.
		plain.NextTrigger = nullptr;
		TriggerClass trigger;
		trigger.Type = &answer;
		tag.FirstTrigger = &trigger;
		Check(name + ": the tag's own trigger is not asked", !(tag.*question.Ask)());

		// No type: no, whatever the triggers.
		tag.Type = nullptr;
		Check(name + ": no type", !(tag.*question.Ask)());

		// A type with no chain: no.
		tag.Type = &tagType;
		tagType.FirstTrigger = nullptr;
		Check(name + ": an empty chain", !(tag.*question.Ask)());

		// The chain's first type answers.
		tagType.FirstTrigger = &answer;
		Check(name + ": the first type answers", (tag.*question.Ask)());

		// Unlinked before the stack objects go (the type destructors
		// delete their chains).
		tag.Type = nullptr;
		tag.FirstTrigger = nullptr;
		trigger.Type = nullptr;
		tagType.FirstTrigger = nullptr;
		answer.FirstEvent = nullptr;
		answer.FirstAction = nullptr;
		answer.NextTrigger = nullptr;
		plain.NextTrigger = nullptr;
	}
}

} // namespace

int main()
{
	// The type destructors announce the death, and the rules hear it:
	// rules that outlive every type, never deleted.
	RulesClass::Instance = new RulesClass;
	Unsorted::CurrentFrame = 900;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	TestSetTiberiumGrowth(scenario);
	TestWakeupAllIdle();
	TestTagQuestions();
	ScenarioClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("w27b21 trigger and tag: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
