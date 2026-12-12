// VERIFIES 0x6E4DE0 (TagClass::TagClass) and VERIFIES 0x6E8A90
// (TeamClass::TeamClass). Expected values read off the pseudocode.
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "scenario/scenarioclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Last(DynamicVectorClass<AbstractClass *> const & list, AbstractClass const * item)
{
	return list.Count > 0 && list.Items[list.Count - 1] == item;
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
	Unsorted::CurrentFrame = 321;

	// A tag without a type: registered three times, nothing chained.
	{
		int const types = PointerExpiredNotification::NotifyInvalidType.Array.Count;
		int const triggers = PointerExpiredNotification::NotifyInvalidTrigger.Array.Count;
		static TagClass bare(nullptr);
		Check("bare tag fields", bare.Type == nullptr && bare.FirstTrigger == nullptr && bare.InstanceCount == 0
			&& bare.DefaultCoords.X == 0 && bare.DefaultCoords.Y == 0 && !bare.Destroyed && !bare.IsExecuting);
		Check("bare tag registered", TagClass::Array.Count == 1 && TagClass::Array.Items[0] == &bare
			&& TagClass::ArrayCount == 1 && TagClass::ArrayItems[0] == &bare
			&& PointerExpiredNotification::NotifyInvalidType.Array.Count == types + 1
			&& Last(PointerExpiredNotification::NotifyInvalidType.Array, &bare)
			&& PointerExpiredNotification::NotifyInvalidTrigger.Array.Count == triggers + 1
			&& Last(PointerExpiredNotification::NotifyInvalidTrigger.Array, &bare));
	}

	// A tag type with a chain of two trigger types: one trigger each, the
	// chain reversed (each new trigger is pushed on the front).
	static TriggerTypeClass firstType("01000001");
	static TriggerTypeClass secondType("01000002");
	static TagTypeClass tagType;
	firstType.NextTrigger = &secondType;
	tagType.FirstTrigger = &firstType;
	int const liveTriggers = TriggerClass::Array.Count;
	static TagClass tag(&tagType);
	Check("two triggers made", TriggerClass::Array.Count == liveTriggers + 2);
	Check("chain is the type's chain reversed", tag.FirstTrigger != nullptr && tag.FirstTrigger->Type == &secondType
		&& tag.FirstTrigger->NextTrigger != nullptr && tag.FirstTrigger->NextTrigger->Type == &firstType
		&& tag.FirstTrigger->NextTrigger->NextTrigger == nullptr);
	Check("tag type kept", tag.Type == &tagType && TagClass::Array.Count == 2);

	// A team without a type: the defaults and the five lists.
	{
		int const types = PointerExpiredNotification::NotifyInvalidType.Array.Count;
		int const tags = PointerExpiredNotification::NotifyInvalidTag.Array.Count;
		int const objects = PointerExpiredNotification::NotifyInvalidObject.Array.Count;
		static TeamClass bare(nullptr, nullptr, 77);
		Check("bare team words", bare.Type == nullptr && bare.CurrentScript == nullptr && bare.Owner == nullptr
			&& bare.Target == nullptr && bare.SpawnCell == nullptr && bare.ClosestMember == nullptr
			&& bare.QueuedFocus == nullptr && bare.Focus == nullptr && bare.unknown_44 == 77
			&& bare.TotalObjects == 0 && bare.TotalThreatValue == 0 && bare.CreationFrame == 321
			&& bare.FirstUnit == nullptr && bare.Tag == nullptr);
		Check("bare team timers", bare.GuardAreaTimer.StartTime == 321 && bare.GuardAreaTimer.TimeLeft == 0
			&& bare.SuspendTimer.StartTime == 321 && bare.SuspendTimer.TimeLeft == 0);
		Check("bare team flags", !bare.IsTransient && !bare.NeedsReGrouping && !bare.GuardSlowerIsNotUnderStrength
			&& !bare.IsForcedActive && !bare.IsHasBeen && !bare.IsFullStrength && bare.IsUnderStrength
			&& !bare.IsReforming && !bare.IsLagging && bare.NeedsToDisappear && !bare.JustDisappeared
			&& !bare.IsMoving && bare.StepCompleted && !bare.TargetNotAssigned && !bare.IsLeavingMap
			&& !bare.IsSuspended && !bare.AchievedGreatSuccess);
		bool counts = true;
		for (int const count : bare.CountObjects) {
			counts = counts && count == 0;
		}
		Check("bare team counts", counts);
		Check("bare team registered", TeamClass::Array.Count == 1 && TeamClass::ArrayItems[0] == &bare
			&& PointerExpiredNotification::NotifyInvalidType.Array.Count == types + 1
			&& PointerExpiredNotification::NotifyInvalidTag.Array.Count == tags + 1
			&& PointerExpiredNotification::NotifyInvalidObject.Array.Count == objects + 1
			&& Last(PointerExpiredNotification::NotifyInvalidObject.Array, &bare)
			&& PointerExpiredNotification::NotifyInvalidNeuron.Array.Count == 1
			&& PointerExpiredNotification::NotifyInvalidNeuron.Array.Items[0] == &bare);
	}

	// A typed team: no waypoint, no tag, not a base defense.
	static TeamTypeClass type("01000010-G");
	static ScriptTypeClass scriptType("01000030-G");
	type.ScriptType = &scriptType;
	static HouseClass house;
	house.BaseDefenseTeamCount = 4;
	int const scripts = ScriptClass::Array.Count;
	static TeamClass plain(&type, &house, 0);
	Check("plain: instance counted", type.cntInstances == 1);
	Check("plain: no spawn cell, no tag", plain.SpawnCell == nullptr && plain.Tag == nullptr);
	Check("plain: a script of the type's script type", plain.CurrentScript != nullptr
		&& plain.CurrentScript->Type == &scriptType && ScriptClass::Array.Count == scripts + 1);
	Check("plain: the house's base defense count untouched", house.BaseDefenseTeamCount == 4 && plain.Owner == &house);

	// A base defense type with a waypoint and a tag type.
	std::vector<CellClass *> cells(0x40000, nullptr);
	static CellClass spawn;
	scenario.Waypoints[9] = CellStruct{5, 7};
	cells[7 * 0x200 + 5] = &spawn;
	MapClass::Instance.Cells.Items = cells.data();
	type.IsBaseDefense = true;
	type.Waypoint = 9;
	type.Tag = &tagType;
	int const liveTags = TagClass::Array.Count;
	static TeamClass defense(&type, &house, 0);
	Check("defense: counted on the house", house.BaseDefenseTeamCount == 5);
	Check("defense: spawn cell is the waypoint's", defense.SpawnCell == &spawn);
	Check("defense: second instance", type.cntInstances == 2);
	Check("defense: a new tag of the type's tag type", defense.Tag != nullptr && defense.Tag->Type == &tagType
		&& TagClass::Array.Count == liveTags + 1 && defense.Tag->FirstTrigger != nullptr);
	// No owner: the count is left alone even for a base defense type.
	static TeamClass ownerless(&type, nullptr, 0);
	Check("ownerless: house count untouched", house.BaseDefenseTeamCount == 5 && type.cntInstances == 3);
	// A waypoint on the zero cell reads as "none".
	scenario.Waypoints[9] = CellStruct{0, 0};
	static TeamClass nowhere(&type, &house, 0);
	Check("zero waypoint: no spawn cell", nowhere.SpawnCell == nullptr);

	MapClass::Instance.Cells.Items = nullptr;
	ScenarioClass::Instance = nullptr;
	// The tag type's destructor (wave 12t) deletes its chain: the static
	// trigger types are unlinked first.
	tagType.FirstTrigger = nullptr;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
