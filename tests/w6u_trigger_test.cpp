// VERIFIES 0x6E52A0
// VERIFIES 0x6E5610
// VERIFIES 0x6E56E0
// VERIFIES 0x726630
// VERIFIES 0x6E63A0
// VERIFIES 0x6E5E50
// VERIFIES 0x6E64A0
// VERIFIES 0x6E6160
// VERIFIES 0x691D50
// VERIFIES 0x691E30
// VERIFIES 0x691F80
// VERIFIES 0x6E8710
// TagClass::GetInstance / PointerExpired / ComputeCRC,
// TriggerClass::GetInstance, TagTypeClass's class id, PointerExpired, Size
// and SaveToINI, ScriptTypeClass's class id, PointerExpired and Size, and
// TaskForceClass's class id. Expected values by hand from the pseudocode;
// the checksum is compared with an engine fed the same values by hand.
#include "runtime/fixes.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Whether the sixteen bytes of `id` read as these four little-endian dwords.
bool Dwords(ClassID const & id, unsigned a, unsigned b, unsigned c, unsigned d)
{
	unsigned words[4];
	std::memcpy(words, &id, sizeof words);
	return words[0] == a && words[1] == b && words[2] == c && words[3] == d;
}

template<class T>
void Name(T & type, char const * id, char const * name)
{
	std::strncpy(type.ID, id, sizeof(type.ID) - 1);
	std::strncpy(type.Name, name, sizeof(type.Name) - 1);
}

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	Unsorted::CurrentFrame = 100;

	// 0x6E52A0: the tag of a type, made when there is none. The objects
	// are static or leaked.
	{
		static TagTypeClass firstType;
		static TagTypeClass secondType;
		int const before = TagClass::Array.Count;
		TagClass * const made = TagClass::GetInstance(&firstType);
		Check("TagClass::GetInstance makes a tag", made != nullptr && made->Type == &firstType
			&& TagClass::Array.Count == before + 1 && TagClass::Array.Items[before] == made);
		Check("TagClass::GetInstance finds it again", TagClass::GetInstance(&firstType) == made
			&& TagClass::Array.Count == before + 1);
		TagClass * const other = TagClass::GetInstance(&secondType);
		Check("TagClass::GetInstance: one per type", other != nullptr && other != made && other->Type == &secondType
			&& TagClass::Array.Count == before + 2);
		// The first match in array order answers.
		static TagClass twin(&firstType);
		Check("TagClass::GetInstance: the first of two", TagClass::GetInstance(&firstType) == made);
		// No type is a type like any other here.
		int const count = TagClass::Array.Count;
		TagClass * const bare = TagClass::GetInstance(nullptr);
		Check("TagClass::GetInstance without a type makes a bare tag", bare != nullptr && bare->Type == nullptr
			&& TagClass::Array.Count == count + 1);
		Check("TagClass::GetInstance without a type finds the bare tag", TagClass::GetInstance(nullptr) == bare
			&& TagClass::Array.Count == count + 1);
	}

	// 0x726630.
	{
		static TriggerTypeClass firstType;
		static TriggerTypeClass secondType;
		int const before = TriggerClass::Array.Count;
		Check("TriggerClass::GetInstance refuses no type", TriggerClass::GetInstance(nullptr) == nullptr
			&& TriggerClass::Array.Count == before);
		TriggerClass * const made = TriggerClass::GetInstance(&firstType);
		Check("TriggerClass::GetInstance makes a trigger", made != nullptr && made->Type == &firstType
			&& TriggerClass::Array.Count == before + 1 && TriggerClass::Array.Items[before] == made);
		Check("TriggerClass::GetInstance finds it again", TriggerClass::GetInstance(&firstType) == made
			&& TriggerClass::Array.Count == before + 1);
		TriggerClass * const other = TriggerClass::GetInstance(&secondType);
		Check("TriggerClass::GetInstance: one per type", other != nullptr && other != made
			&& other->Type == &secondType && TriggerClass::Array.Count == before + 2);
	}

	// 0x6E5610.
	{
		TagTypeClass type;
		TriggerClass second;
		TriggerClass first;
		first.NextTrigger = &second;
		TagClass tag;
		tag.Type = &type;
		tag.FirstTrigger = &first;
		int const queued = DestroyedObjects.Count;

		TriggerClass stranger;
		tag.PointerExpired(&stranger, true);
		Check("TagClass::PointerExpired: a stranger", tag.Type == &type && tag.FirstTrigger == &first && !tag.Destroyed
			&& DestroyedObjects.Count == queued);
		// Only the head of the chain is compared.
		tag.PointerExpired(&second, true);
		Check("TagClass::PointerExpired: a later trigger stays", tag.FirstTrigger == &first
			&& first.NextTrigger == &second && !tag.Destroyed);
		tag.PointerExpired(&first, true);
		Check("TagClass::PointerExpired: the first trigger is skipped", tag.FirstTrigger == &second
			&& tag.Type == &type && !tag.Destroyed && DestroyedObjects.Count == queued);
		tag.PointerExpired(&second, false);
		Check("TagClass::PointerExpired: the last trigger leaves none", tag.FirstTrigger == nullptr
			&& !tag.Destroyed && DestroyedObjects.Count == queued);
		// Nothing dies with a typed tag that has no trigger (the executable
		// reads the next link through the null trigger: FIX
		// TagExpiredNoTrigger).
		if constexpr (Fixes::Enabled) {
			tag.PointerExpired(nullptr, true);
			Check("TagClass::PointerExpired: no object", tag.Type == &type && tag.FirstTrigger == nullptr
				&& !tag.Destroyed && DestroyedObjects.Count == queued);
		}

		tag.FirstTrigger = &first;
		tag.PointerExpired(&type, true);
		Check("TagClass::PointerExpired: the type dies, the tag with it", tag.Type == nullptr && tag.Destroyed
			&& tag.FirstTrigger == &first && DestroyedObjects.Count == queued + 1
			&& DestroyedObjects.Items[queued] == &tag);
		// A tag without a type is queued again by every call.
		tag.PointerExpired(&stranger, true);
		Check("TagClass::PointerExpired: queued once per call", DestroyedObjects.Count == queued + 2
			&& DestroyedObjects.Items[queued + 1] == &tag && tag.FirstTrigger == &first);
		DestroyedObjects.Count = queued;
	}

	// 0x6E56E0.
	{
		TagTypeClass type;
		type.UniqueID = 0x1234;
		TriggerClass trigger;
		trigger.UniqueID = 0x77;
		TagClass tag;
		tag.UniqueID = 9;
		tag.Type = &type;
		tag.FirstTrigger = &trigger;
		tag.Destroyed = true;
		{
			CRCEngine own;
			tag.ComputeCRC(own);
			CRCEngine model;
			tag.AbstractClass::ComputeCRC(model);
			model(0x1234);
			model(0x77);
			model(true);
			Check("TagClass::ComputeCRC with a trigger", own() == model());
		}
		tag.FirstTrigger = nullptr;
		tag.Destroyed = false;
		{
			CRCEngine own;
			tag.ComputeCRC(own);
			CRCEngine model;
			tag.AbstractClass::ComputeCRC(model);
			model(0x1234);
			model(false);
			Check("TagClass::ComputeCRC without a trigger", own() == model());
			CRCEngine wrong;
			tag.AbstractClass::ComputeCRC(wrong);
			wrong(0x1234);
			wrong(0);
			wrong(false);
			Check("TagClass::ComputeCRC: the missing trigger adds nothing", own() != wrong());
		}
	}

	// TagTypeClass.
	{
		TagTypeClass type;
		ClassID id{};
		Check("TagTypeClass::GetClassID", type.GetClassID(&id) == 0
			&& Dwords(id, 0x54F6E433, 0x11D209ED, 0x6000A5AC, 0xB55B0508));
		Check("TagTypeClass::GetClassID without a place", type.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("TagTypeClass::Size", type.Size() == 0xA4);

		TriggerTypeClass second;
		TriggerTypeClass first;
		first.NextTrigger = &second;
		type.FirstTrigger = &first;
		TriggerTypeClass stranger;
		type.PointerExpired(&stranger, true);
		Check("TagTypeClass::PointerExpired: a stranger", type.FirstTrigger == &first);
		type.PointerExpired(&second, true);
		Check("TagTypeClass::PointerExpired: a later trigger type stays", type.FirstTrigger == &first
			&& first.NextTrigger == &second);
		type.PointerExpired(&first, false);
		Check("TagTypeClass::PointerExpired: the first is skipped", type.FirstTrigger == &second);
		type.PointerExpired(&second, true);
		Check("TagTypeClass::PointerExpired: the last leaves none", type.FirstTrigger == nullptr);
		type.PointerExpired(nullptr, true);
		Check("TagTypeClass::PointerExpired: no object", type.FirstTrigger == nullptr);
	}

	// 0x6E6160.
	{
		INIClass ini;
		char line[128];
		TagTypeClass lone;
		Name(lone, "01000010", "Lone Tag");
		lone.Persistence = 2;
		Check("TagTypeClass::SaveToINI answers true", lone.SaveToINI(&ini));
		ini.ReadString("Tags", "01000010", "", line, sizeof line);
		// No persistence in this form.
		Check("TagTypeClass::SaveToINI without a trigger", std::strcmp(line, "Lone Tag,<none>") == 0);

		TriggerTypeClass triggerType;
		Name(triggerType, "01000020", "Attack");
		TriggerTypeClass later;
		Name(later, "01000021", "Later");
		triggerType.NextTrigger = &later;
		TagTypeClass tagType;
		Name(tagType, "01000011", "Attack Tag");
		tagType.Persistence = 2;
		tagType.FirstTrigger = &triggerType;
		Check("TagTypeClass::SaveToINI answers true again", tagType.SaveToINI(&ini));
		ini.ReadString("Tags", "01000011", "", line, sizeof line);
		Check("TagTypeClass::SaveToINI with a trigger", std::strcmp(line, "2,Attack Tag,01000020") == 0);
		ini.ReadString("Tags", "01000010", "", line, sizeof line);
		Check("TagTypeClass::SaveToINI keeps the other line", std::strcmp(line, "Lone Tag,<none>") == 0);
		// The tag type's destructor (wave 12t) deletes its chain: the
		// stack trigger type is unlinked first.
		tagType.FirstTrigger = nullptr;
	}

	// ScriptTypeClass.
	{
		ScriptTypeClass script;
		ClassID id{};
		Check("ScriptTypeClass::GetClassID", script.GetClassID(&id) == 0
			&& Dwords(id, 0x42F3A647, 0x11D20789, 0x6000A5AC, 0xB55B0508));
		Check("ScriptTypeClass::GetClassID without a place",
			script.GetClassID(nullptr) == static_cast<long>(0x80004003u));
		Check("ScriptTypeClass::Size", script.Size() == 0x234);

		// Action 18 names a team type by its index: when one dies, the
		// later indexes move down and its own becomes 0.
		static TeamTypeClass teams[4];
		int const savedCount = TeamTypeClass::Array.Count;
		for (int i = 0; i < 3; ++i) {
			TeamTypeClass::Array.AddItem(&teams[i]);
		}
		int const base = savedCount;
		auto fill = [&](ScriptTypeClass & s) {
			s.ActionsCount = 5;
			s.ScriptActions[0] = ScriptActionNode{18, base + 0};
			s.ScriptActions[1] = ScriptActionNode{5, base + 2};
			s.ScriptActions[2] = ScriptActionNode{18, base + 1};
			s.ScriptActions[3] = ScriptActionNode{18, base + 2};
			s.ScriptActions[4] = ScriptActionNode{18, base + 5};
			s.ScriptActions[5] = ScriptActionNode{18, base + 2}; // beyond the count
		};
		auto same = [&](ScriptTypeClass const & s) {
			return s.ScriptActions[0].Argument == base + 0 && s.ScriptActions[1].Argument == base + 2
				&& s.ScriptActions[2].Argument == base + 1 && s.ScriptActions[3].Argument == base + 2
				&& s.ScriptActions[4].Argument == base + 5 && s.ScriptActions[5].Argument == base + 2;
		};
		fill(script);
		script.PointerExpired(nullptr, true);
		Check("ScriptTypeClass::PointerExpired: no object", same(script));
		TagTypeClass tagType;
		script.PointerExpired(&tagType, true);
		Check("ScriptTypeClass::PointerExpired: not a team type", same(script));
		script.PointerExpired(&teams[3], true);
		Check("ScriptTypeClass::PointerExpired: a team type that is not listed", same(script));

		script.PointerExpired(&teams[1], true);
		Check("ScriptTypeClass::PointerExpired: an earlier index stays", script.ScriptActions[0].Argument == base + 0);
		Check("ScriptTypeClass::PointerExpired: other actions stay", script.ScriptActions[1].Action == 5
			&& script.ScriptActions[1].Argument == base + 2);
		Check("ScriptTypeClass::PointerExpired: the dead index becomes 0", script.ScriptActions[2].Argument == 0);
		Check("ScriptTypeClass::PointerExpired: later indexes move down", script.ScriptActions[3].Argument == base + 1
			&& script.ScriptActions[4].Argument == base + 4);
		Check("ScriptTypeClass::PointerExpired: only the actions in use", script.ScriptActions[5].Argument == base + 2);
		Check("ScriptTypeClass::PointerExpired: the actions themselves stay", script.ScriptActions[0].Action == 18
			&& script.ScriptActions[2].Action == 18 && script.ScriptActions[3].Action == 18
			&& script.ScriptActions[4].Action == 18 && script.ActionsCount == 5);

		// The array is not changed by the call.
		Check("ScriptTypeClass::PointerExpired leaves the array", TeamTypeClass::Array.Count == savedCount + 3
			&& TeamTypeClass::Array.Items[savedCount + 1] == &teams[1]);

		// A script without action 18 is left alone whatever dies.
		ScriptTypeClass plain;
		plain.ActionsCount = 2;
		plain.ScriptActions[0] = ScriptActionNode{17, base + 1};
		plain.ScriptActions[1] = ScriptActionNode{19, base + 2};
		plain.PointerExpired(&teams[1], true);
		Check("ScriptTypeClass::PointerExpired: no action 18", plain.ScriptActions[0].Argument == base + 1
			&& plain.ScriptActions[1].Argument == base + 2);
		TeamTypeClass::Array.Count = savedCount;
	}

	// 0x6E8710.
	{
		TaskForceClass force;
		ClassID id{};
		Check("TaskForceClass::GetClassID", force.GetClassID(&id) == 0
			&& Dwords(id, 0x61DE341E, 0x11D20774, 0x6000A5AC, 0xB55B0508));
		Check("TaskForceClass::GetClassID without a place",
			force.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	}

	ScenarioClass::Instance = savedScenario;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
