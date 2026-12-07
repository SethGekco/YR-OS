// VERIFIES 0x763610
// VERIFIES 0x763690
// VERIFIES 0x6E5B60
// VERIFIES 0x6E6310
// VERIFIES 0x6F0FC0
// VERIFIES 0x6F1920
// VERIFIES 0x71F4E0
// VERIFIES 0x71FA80
// VERIFIES 0x71E830 (TEventClass::~TEventClass, the complete form of 0x71FA80: the same body)
// VERIFIES 0x6DD5B0
// VERIFIES 0x6DD300
// VERIFIES 0x727240
// VERIFIES 0x7275D0
// VERIFIES 0x726950
// VERIFIES 0x726140 (TriggerClass::~TriggerClass, the complete form of 0x726950: the same body)
// Expected values by hand from the pseudocode and the disassembly: the
// waypoint letters (Waypoint::Name 0x763610, Waypoint::Index 0x763690),
// the tag type constructor and finder (0x6E5B60, 0x6E6310), the team type
// finders (0x6F0FC0, 0x6F1920), the map line readers and writers of events,
// actions and trigger types (0x71F4E0, 0x6DD5B0, 0x6DD300, 0x727240,
// 0x7275D0) and the destructors of events and triggers (0x71FA80,
// 0x726950).
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "trigger/waypointname.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(char const * a, char const * b)
{
	return std::strcmp(a, b) == 0;
}

template<class T>
bool Lists(DynamicVectorClass<T> const & vector, T item)
{
	for (int i = 0; i < vector.Count; ++i) {
		if (vector.Items[i] == item) {
			return true;
		}
	}
	return false;
}

bool Notified(PointerExpiredNotification const & list, AbstractClass * object)
{
	return Lists(list.Array, object);
}

void TestWaypoints()
{
	Check("waypoint name: -1 is empty", Same(Waypoint::Name(-1), ""));
	Check("waypoint name: 0 is A", Same(Waypoint::Name(0), "A"));
	Check("waypoint name: 25 is Z", Same(Waypoint::Name(25), "Z"));
	Check("waypoint name: 26 is AA", Same(Waypoint::Name(26), "AA"));
	Check("waypoint name: 27 is AB", Same(Waypoint::Name(27), "AB"));
	Check("waypoint name: 701 is ZZ", Same(Waypoint::Name(701), "ZZ"));
	Check("waypoint name: one buffer", Waypoint::Name(3) == Waypoint::Name(4));
	Check("waypoint index: A", Waypoint::Index("A") == 0);
	Check("waypoint index: lower case z", Waypoint::Index("z") == 25);
	Check("waypoint index: AA", Waypoint::Index("AA") == 26);
	Check("waypoint index: ab", Waypoint::Index("ab") == 27);
	Check("waypoint index: ZZ", Waypoint::Index("ZZ") == 701);
	Check("waypoint index: a digit first", Waypoint::Index("1A") == -1);
	Check("waypoint index: a digit second", Waypoint::Index("B1") == 1);
	Check("waypoint index: empty", Waypoint::Index("") == -1);
}

void TestTagTypes()
{
	int const before = TagTypeClass::Array.Count;
	static TagTypeClass tag("TAGX");
	Check("tag type: the ID", Same(tag.ID, "TAGX"));
	Check("tag type: Name is the ID", Same(tag.Name, "TAGX"));
	Check("tag type: ArrayIndex is the count before", tag.ArrayIndex == before);
	Check("tag type: appended", TagTypeClass::Array.Count == before + 1 && TagTypeClass::Array.Items[before] == &tag);
	Check("tag type: listens for dead types", Notified(PointerExpiredNotification::NotifyInvalidType, &tag));
	Check("tag type: no triggers, repeat kind 0", tag.FirstTrigger == nullptr && tag.Persistence == 0);

	Check("tag type find: by ID without case", TagTypeClass::FindOrAllocate("tagx") == &tag);
	Check("tag type find: <none>", TagTypeClass::FindOrAllocate("<none>") == nullptr);
	Check("tag type find: none", TagTypeClass::FindOrAllocate("NONE") == nullptr);
	TagTypeClass * const made = TagTypeClass::FindOrAllocate("TAGNEW");
	Check("tag type find: a new one", made != nullptr && made != &tag && Same(made->ID, "TAGNEW")
		&& TagTypeClass::Array.Items[TagTypeClass::Array.Count - 1] == made);
	Check("tag type find: found again", TagTypeClass::FindOrAllocate("TagNew") == made);
}

TeamTypeClass * TeamA()
{
	static TeamTypeClass team("TEAMA");
	return &team;
}

void TestTeamTypes()
{
	TeamTypeClass * const team = TeamA();
	std::strcpy(team->Name, "Alpha Team");
	Check("team type by name or ID: ID", TeamTypeClass::FindByNameOrID("teama") == team);
	Check("team type by name or ID: Name", TeamTypeClass::FindByNameOrID("ALPHA TEAM") == team);
	Check("team type by name or ID: unknown", TeamTypeClass::FindByNameOrID("TEAMZ") == nullptr);
	Check("team type by name or ID: null", TeamTypeClass::FindByNameOrID(nullptr) == nullptr);

	Check("team type find: by ID", TeamTypeClass::FindOrAllocate("TeamA") == team);
	Check("team type find: not by Name", TeamTypeClass::FindOrAllocate("Alpha Team") != team);
	Check("team type find: <none>", TeamTypeClass::FindOrAllocate("<none>") == nullptr);
	Check("team type find: none", TeamTypeClass::FindOrAllocate("None") == nullptr);
	int const before = TeamTypeClass::Array.Count;
	TeamTypeClass * const made = TeamTypeClass::FindOrAllocate("TEAMNEW");
	Check("team type find: a new one", made != nullptr && Same(made->ID, "TEAMNEW")
		&& TeamTypeClass::Array.Count == before + 1);
}

void TestEvents()
{
	{
		char line[] = "5,7,0,42";
		std::strtok(line, ",");
		TEventClass * const event = new TEventClass();
		event->Value = 9;
		event->LoadFromINI();
		Check("event line: kind", event->EventKind == 7);
		Check("event line: a number", event->Value == 42 && event->TeamType == nullptr);
		std::uintptr_t const address = reinterpret_cast<std::uintptr_t>(event);
		Check("event: listed while alive", Lists(TEventClass::Array, event)
			&& Notified(PointerExpiredNotification::NotifyInvalidType, event)
			&& Notified(PointerExpiredNotification::NotifyInvalidActionOrEvent, event));
		delete event;
		bool listed = false;
		for (int i = 0; i < TEventClass::Array.Count; ++i) {
			listed = listed || reinterpret_cast<std::uintptr_t>(TEventClass::Array.Items[i]) == address;
		}
		DynamicVectorClass<AbstractClass *> const & types = PointerExpiredNotification::NotifyInvalidType.Array;
		DynamicVectorClass<AbstractClass *> const & events = PointerExpiredNotification::NotifyInvalidActionOrEvent.Array;
		for (int i = 0; i < types.Count; ++i) {
			listed = listed || reinterpret_cast<std::uintptr_t>(types.Items[i]) == address;
		}
		for (int i = 0; i < events.Count; ++i) {
			listed = listed || reinterpret_cast<std::uintptr_t>(events.Items[i]) == address;
		}
		Check("event: the destructor takes it off the three lists", !listed);
	}
	static TEventClass team;
	{
		char line[] = "x,9,1,Alpha Team";
		std::strtok(line, ",");
		team.Value = 9;
		team.LoadFromINI();
		Check("event line: a team type by Name", team.EventKind == 9 && team.TeamType == TeamA());
		Check("event line: Value starts at 0", team.Value == 0);
	}
	static TEventClass text;
	{
		char line[] = "x,60,2,12,Hello";
		std::strtok(line, ",");
		text.LoadFromINI();
		Check("event line: a number and a text", text.EventKind == 60 && text.Value == 12 && Same(text.String, "Hello"));
	}
	static TEventClass shortLine;
	if constexpr (Fixes::Enabled) {
		// The executable's atoi reads the missing fields through null (FIX
		// TriggerIniMissingNumber).
		char line[] = "x,4";
		std::strtok(line, ",");
		shortLine.Value = 3;
		shortLine.LoadFromINI();
		Check("event line: missing fields read as 0", shortLine.EventKind == 4 && shortLine.Value == 0);
	}
}

void ReadAction(TActionClass & action, char * line)
{
	std::strtok(line, ",");
	action.LoadFromINI();
}

void TestActions()
{
	TeamTypeClass * const team = TeamA();
	static TriggerTypeClass triggerType("TRIGA");
	static TagTypeClass tagType("TAGA");
	{
		TActionClass action;
		char line[] = "x,1,0,55,1,2,3,4,C";
		ReadAction(action, line);
		Check("action line: kind and a number", action.ActionKind == 1 && action.Value == 55);
		Check("action line: the four parameters", action.Param3 == 1 && action.Param4 == 2 && action.Param5 == 3
			&& action.Param6 == 4);
		Check("action line: the waypoint's letters", action.Waypoint == 2);
	}
	{
		TActionClass action;
		char line[] = "x,4,1,TEAMA,0,0,0,0,A";
		ReadAction(action, line);
		Check("action line: a team type by ID", action.TeamType == team);
	}
	{
		TActionClass action;
		action.TeamType = team;
		char line[] = "x,4,1,-1,0,0,0,0,A";
		ReadAction(action, line);
		Check("action line: -1 is no team type", action.TeamType == nullptr);
	}
	{
		TActionClass action;
		char line[] = "x,4,1,0,0,0,0,0,A";
		ReadAction(action, line);
		Check("action line: a short number indexes the team types", action.TeamType == TeamTypeClass::Array.Items[0]);
	}
	if constexpr (Fixes::Enabled) {
		// The executable reads past the array.
		TActionClass action;
		char line[] = "x,4,1,99,0,0,0,0,A";
		ReadAction(action, line);
		Check("action line: an index past the array is none (fix)", action.TeamType == nullptr);
	}
	{
		TActionClass action;
		char line[] = "x,12,2,triga,0,0,0,0,A";
		ReadAction(action, line);
		Check("action line: a trigger type", action.TriggerType == &triggerType);
	}
	{
		TActionClass action;
		char line[] = "x,70,3,TAGA,0,0,0,0,A";
		ReadAction(action, line);
		Check("action line: a tag type", action.TagType == &tagType);
	}
	{
		TActionClass action;
		char line[] = "x,11,4,  hello world \t,0,0,0,0,B";
		ReadAction(action, line);
		Check("action line: a text without the blanks around it", Same(action.Text, "hello world"));
		Check("action line: the text's waypoint", action.Waypoint == 1);
	}
	{
		TActionClass action;
		char line[] = "x,11,4,abcdefghijklmnopqrstuvwxyz0123456789,0,0,0,0,A";
		ReadAction(action, line);
		Check("action line: at most 31 characters", Same(action.Text, "abcdefghijklmnopqrstuvwxyz01234"));
	}
	{
		TActionClass action;
		std::strcpy(action.Text, "old");
		char line[] = "x,11,4,-1,0,0,0,0,A";
		ReadAction(action, line);
		Check("action line: -1 is no text", action.Text[0] == '\0');
	}
	{
		TActionClass action;
		char line[] = "x,104,5,TEAMA,1,2,3,4,77";
		ReadAction(action, line);
		Check("action line: how 5 keeps the last field in Value", action.TeamType == team && action.Value == 77
			&& action.Waypoint == 0);
	}
	{
		TActionClass action;
		char line[] = "x,106,9,HTNK,0,0,0,0,12";
		ReadAction(action, line);
		Check("action line: a techno type's ID", Same(action.TechnoID, "HTNK") && action.Value == 12);
	}
	{
		TActionClass action;
		char line[] = "x,30,11,5,0,0,0,0,9";
		ReadAction(action, line);
		Check("action line: how 11, Value and Value2", action.Value == 5 && action.Value2 == 9);
	}
	{
		TActionClass action;
		char line[] = "x,20,8,NOTHEME,0,0,0,0,A";
		ReadAction(action, line);
		Check("action line: an unknown theme", action.Value == -1);
	}
	if constexpr (Fixes::Enabled) {
		// The executable's atoi reads the missing fields through null (FIX
		// TriggerIniMissingNumber).
		TActionClass action;
		action.Waypoint = 6;
		action.Value = 8;
		char line[] = "x,1,0,3,1,2";
		ReadAction(action, line);
		Check("action line: missing fields", action.Value == 3 && action.Param4 == 2 && action.Param5 == 0
			&& action.Param6 == 0 && action.Waypoint == 6);
	}
}

void TestActionLines()
{
	TeamTypeClass * const team = TeamA();
	{
		TActionClass action;
		action.ActionKind = 0x0B;
		std::strcpy(action.Text, "hi");
		action.Param3 = 1;
		action.Param4 = 2;
		action.Param5 = 3;
		action.Param6 = 4;
		action.Waypoint = 0;
		char buffer[128] = "X=";
		action.PrepareSaveToINI(buffer);
		Check("action save: a text, appended", Same(buffer, "X=11,4,hi,1,2,3,4,A"));
		action.Text[0] = '\0';
		action.Waypoint = 27;
		buffer[0] = '\0';
		action.PrepareSaveToINI(buffer);
		Check("action save: an empty text is -1", Same(buffer, "11,4,-1,1,2,3,4,AB"));
	}
	{
		TActionClass action;
		action.ActionKind = 0x04;
		action.TeamType = team;
		action.Waypoint = -1;
		char buffer[128] = "";
		action.PrepareSaveToINI(buffer);
		Check("action save: a team type", Same(buffer, "4,1,TEAMA,0,0,0,0,"));
		action.TeamType = nullptr;
		action.Value = 6;
		buffer[0] = '\0';
		action.PrepareSaveToINI(buffer);
		Check("action save: no team type falls to a number", Same(buffer, "4,0,6,0,0,0,0,"));
	}
	{
		TActionClass action;
		action.ActionKind = 0x68;
		action.TeamType = team;
		action.Value = 77;
		char buffer[128] = "";
		action.PrepareSaveToINI(buffer);
		Check("action save: how 5 ends with Value", Same(buffer, "104,5,TEAMA,0,0,0,0,77"));
	}
	{
		TActionClass action;
		action.ActionKind = 0x6A;
		std::strcpy(action.TechnoID, "HTNK");
		action.Value = 12;
		char buffer[128] = "";
		action.PrepareSaveToINI(buffer);
		Check("action save: a techno type", Same(buffer, "106,9,HTNK,0,0,0,0,12"));
	}
	{
		TActionClass action;
		action.ActionKind = 0x15;
		action.Value = 3;
		action.Waypoint = 2;
		char buffer[128] = "";
		action.PrepareSaveToINI(buffer);
		Check("action save: a speech nothing has is none", Same(buffer, "21,6,none,0,0,0,0,C"));
	}
	{
		TActionClass action;
		action.ActionKind = 1;
		action.Value = 55;
		action.Param6 = 9;
		action.Waypoint = 1;
		char buffer[128] = "";
		action.PrepareSaveToINI(buffer);
		Check("action save: a number", Same(buffer, "1,0,55,0,0,0,9,B"));
	}
}

void TestTriggerTypes()
{
	static HouseTypeClass first;
	static HouseTypeClass americans;
	std::strcpy(first.ID, "First");
	first.ArrayIndex = 0;
	std::strcpy(americans.ID, "Americans");
	americans.ArrayIndex = 1;
	HouseTypeClass * houses[2] = {&first, &americans};
	HouseTypeClass ** const savedHouses = HouseTypeClass::ArrayItems;
	int const savedHouseCount = HouseTypeClass::ArrayCount;
	HouseTypeClass::ArrayItems = houses;
	HouseTypeClass::ArrayCount = 2;

	INIClass ini;
	ini.WriteString("Triggers", "T1", "<none>,T2,My Name,0,1,0,1,1");
	ini.WriteString("Events", "T1", "2,13,0,5,8,0,7");
	ini.WriteString("Actions", "T1", "2,1,0,55,0,0,0,0,A,11,4,hello,0,0,0,0,B");
	ini.WriteString("Triggers", "T3", "Americans,<none>,Other,1,0,0,0,0");

	static TriggerTypeClass one("T1");
	static TriggerTypeClass missing("T9");
	Check("trigger type line: none without a line", !missing.LoadFromINI(&ini));
	Check("trigger type line: read", one.LoadFromINI(&ini));
	Check("trigger type line: <none> is the first country", one.House == &first);
	Check("trigger type line: the next type is found or made", one.NextTrigger != nullptr
		&& Same(one.NextTrigger->ID, "T2"));
	Check("trigger type line: the name", Same(one.Name, "My Name"));
	Check("trigger type line: 0 for disabled", one.Enabled);
	Check("trigger type line: the difficulties", one.Difficulty[0] && !one.Difficulty[1] && one.Difficulty[2]);
	Check("trigger type line: MustTransfer", one.MustTransfer);
	TEventClass const * event = one.FirstEvent;
	Check("trigger type line: the events in reverse", event != nullptr && event->EventKind == 8 && event->Value == 7
		&& event->NextEvent != nullptr && event->NextEvent->EventKind == 13 && event->NextEvent->Value == 5
		&& event->NextEvent->NextEvent == nullptr);
	TActionClass const * action = one.FirstAction;
	Check("trigger type line: the actions in order", action != nullptr && action->ActionKind == 1 && action->Value == 55
		&& action->Waypoint == 0 && action->NextAction != nullptr && action->NextAction->ActionKind == 11
		&& Same(action->NextAction->Text, "hello") && action->NextAction->Waypoint == 1
		&& action->NextAction->NextAction == nullptr);

	// The whole list: T1 again (its event chain grows) and T3, made.
	int const before = TriggerTypeClass::ArrayCount;
	TriggerTypeClass::LoadFromINIList(&ini);
	TriggerTypeClass * three = nullptr;
	for (int i = 0; i < TriggerTypeClass::ArrayCount; ++i) {
		if (Same(TriggerTypeClass::ArrayItems[i]->ID, "T3")) {
			three = TriggerTypeClass::ArrayItems[i];
		}
	}
	Check("trigger type list: a new type for a new key", three != nullptr && TriggerTypeClass::ArrayCount == before + 1);
	Check("trigger type list: the new type read its line", three != nullptr && three->House == &americans
		&& three->NextTrigger == nullptr && Same(three->Name, "Other") && !three->Enabled && !three->Difficulty[0]
		&& !three->MustTransfer);
	int events = 0;
	for (TEventClass const * each = one.FirstEvent; each != nullptr; each = each->NextEvent) {
		++events;
	}
	Check("trigger type list: the known type read again", events == 4);

	HouseTypeClass::ArrayItems = savedHouses;
	HouseTypeClass::ArrayCount = savedHouseCount;
}

void TestTriggerDestructor()
{
	static TriggerTypeClass type("TDEAD");
	TriggerClass * const trigger = new TriggerClass(&type);
	Check("trigger: listed while alive", Lists(TriggerClass::Array, trigger)
		&& Notified(PointerExpiredNotification::NotifyInvalidType, trigger)
		&& Notified(PointerExpiredNotification::NotifyInvalidTrigger, trigger));
	std::uintptr_t const address = reinterpret_cast<std::uintptr_t>(trigger);
	delete trigger;
	bool listed = false;
	for (int i = 0; i < TriggerClass::Array.Count; ++i) {
		listed = listed || reinterpret_cast<std::uintptr_t>(TriggerClass::Array.Items[i]) == address;
	}
	for (DynamicVectorClass<AbstractClass *> const * list : {&PointerExpiredNotification::NotifyInvalidType.Array,
			&PointerExpiredNotification::NotifyInvalidTrigger.Array}) {
		for (int i = 0; i < list->Count; ++i) {
			listed = listed || reinterpret_cast<std::uintptr_t>(list->Items[i]) == address;
		}
	}
	Check("trigger: the destructor takes it off the three lists", !listed);
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	TestWaypoints();
	TestTagTypes();
	TestTeamTypes();
	TestEvents();
	TestActions();
	TestActionLines();
	TestTriggerTypes();
	TestTriggerDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
