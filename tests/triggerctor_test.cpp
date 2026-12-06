// VERIFIES 0x726C80 (TriggerTypeClass::TriggerTypeClass), VERIFIES 0x725FA0
// (TriggerClass::TriggerClass), VERIFIES 0x6DD000 (TActionClass::TActionClass),
// VERIFIES 0x71E6A0 (TEventClass::TEventClass), VERIFIES 0x727CA0
// (TriggerTypeClass::WhatAmI), VERIFIES 0x727CC0 (GetArrayIndex), TriggerClass::WhatAmI
// (0x726940), VERIFIES 0x6E4640 (TActionClass::WhatAmI),
// VERIFIES 0x71FA60 (TEventClass::WhatAmI), VERIFIES 0x6E3B40
// (TActionClass::RadarBlackout), VERIFIES 0x6E2A10 (DeleteTrigger), VERIFIES
// 0x6E02B0 (WakeupAllIdle), VERIFIES 0x6E0250 (SetVeinGrowth), VERIFIES
// 0x6E0270 (SetTiberiumGrowth), VERIFIES 0x6E0290 (SetIceGrowth) and
// ToggleTrainCrate (0x6E3B20). Expected values worked out by hand from the
// pseudocode.
// VERIFIES 0x726940
// VERIFIES 0x6E3B20
#include "fakes.h"

#include "game/globals.h"
#include "object/pointerexpirednotification.h"
#include "object/pointerexpirednotification.h"
#include "scenario/scenarioclass.h"
#include "trigger/tactionclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "rules/rulesclass.h"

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

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	Unsorted::CurrentFrame = 900;
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;

	// TriggerTypeClass.
	int const typesBefore = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	int const actionOrEventBefore = PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.Count;
	TriggerTypeClass type("01000001");
	Check("trigger type defaults", std::strcmp(type.ID, "01000001") == 0 && type.Difficulty[0] && type.Difficulty[1]
		&& type.Difficulty[2] && type.Enabled && !type.MustTransfer && type.House == nullptr
		&& type.NextTrigger == nullptr && type.FirstEvent == nullptr && type.FirstAction == nullptr);
	Check("trigger type registered", TriggerTypeClass::Array.Count == 1 && TriggerTypeClass::Array.Items[0] == &type
		&& TriggerTypeClass::ArrayItems[0] == &type && TriggerTypeClass::ArrayCount == 1
		&& type.ArrayIndex == 0 && type.GetArrayIndex() == 0
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == typesBefore + 1
		&& PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.Count == actionOrEventBefore + 1);
	TriggerTypeClass second("01000002");
	Check("second index", second.ArrayIndex == 1 && TriggerTypeClass::Array.Count == 2);
	Check("kind", type.WhatAmI() == AbstractType::TriggerType);

	// TriggerClass.
	int const triggersBefore = PointerExpiredNotification::NotifyInvalidTrigger.Array.Count;
	TriggerClass trigger(&type);
	Check("trigger defaults", trigger.Type == &type && trigger.NextTrigger == nullptr && trigger.House == nullptr
		&& !trigger.Destroyed && trigger.Timer.StartTime == 900 && trigger.Timer.Clock == 0 && trigger.Timer.TimeLeft == 0
		&& trigger.OccuredEvents == 0 && trigger.Enabled);
	Check("trigger registered", TriggerClass::Array.Count == 1 && TriggerClass::Array.Items[0] == &trigger
		&& PointerExpiredNotification::NotifyInvalidTrigger.Array.Count == triggersBefore + 1);
	Check("trigger kind", trigger.WhatAmI() == AbstractType::Trigger);
	scenario.Difficulty1 = 1;
	second.Difficulty[1] = false;
	TriggerClass disabled(&second);
	Check("not at this difficulty: disabled", !disabled.Enabled);
	second.Difficulty[1] = true;
	second.Enabled = false;
	TriggerClass disabledType(&second);
	Check("a disabled type: disabled", !disabledType.Enabled);
	second.Enabled = true;
	TriggerClass untyped(nullptr);
	Check("no type: enabled, timers untouched", untyped.Enabled && untyped.Timer.TimeLeft == 0);

	// TActionClass and TEventClass.
	TActionClass action;
	Check("action defaults", action.ArrayIndex == 0 && action.NextAction == nullptr && action.ActionKind == 0
		&& action.TeamType == nullptr && action.Value == 0 && action.TechnoID[0] == '\0' && action.Text[0] == '\0'
		&& TActionClass::Array.Count == 1 && TActionClass::Array.Items[0] == &action);
	TActionClass action2;
	Check("second action", action2.ArrayIndex == 1 && action2.WhatAmI() == AbstractType::Action);
	TEventClass event;
	Check("event defaults", event.ArrayIndex == 0 && event.NextEvent == nullptr && event.EventKind == 0
		&& event.TeamType == nullptr && event.Value == 0 && event.String[0] == '\0' && event.House == nullptr
		&& TEventClass::Array.Count == 1 && event.WhatAmI() == AbstractType::Event);

	// The handlers.
	HouseClass house;
	CellStruct cell{0, 0};
	action.Value = 300;
	Check("RadarBlackout without a house", !action.RadarBlackout(nullptr, nullptr, nullptr, cell));
	Check("RadarBlackout", action.RadarBlackout(&house, nullptr, nullptr, cell) && house.RecheckRadar
		&& house.RadarBlackoutTimer.TimeLeft == 300 && house.RadarBlackoutTimer.StartTime == 900);

	action.TriggerType = &type;
	Check("DeleteTrigger", action.DeleteTrigger(nullptr, nullptr, nullptr, cell) && trigger.Destroyed && !disabled.Destroyed);
	action.TriggerType = nullptr;
	disabled.Destroyed = false;
	Check("DeleteTrigger without a type", action.DeleteTrigger(nullptr, nullptr, nullptr, cell) && !disabled.Destroyed);

	// A fresh ObjectClass starts in limbo; the placed ones leave it.
	FakeFoot sleeper;
	sleeper.CurrentMission = Mission::Sleep;
	sleeper.Health = 10;
	sleeper.IsAlive = true;
	sleeper.IsOnMap = true;
	sleeper.InLimbo = false;
	FakeFoot own;
	own.CurrentMission = Mission::Sleep;
	own.Health = 10;
	own.IsAlive = true;
	own.IsOnMap = true;
	own.InLimbo = false;
	own.Owner = &house;
	FakeFoot awake;
	awake.CurrentMission = Mission::Guard;
	awake.Health = 10;
	awake.IsAlive = true;
	awake.IsOnMap = true;
	awake.InLimbo = false;
	FakeFoot limbo;
	limbo.CurrentMission = Mission::Sleep;
	limbo.Health = 10;
	limbo.IsAlive = true;
	limbo.IsOnMap = true;
	limbo.InLimbo = true;
	// The list is FootClass::Array (0x8B3DC0); the four feet stand in for
	// its contents while the handler runs.
	FootClass * feet[4] = {&sleeper, &own, &awake, &limbo};
	FootClass ** const savedItems = FootClass::Array.Items;
	int const savedCount = FootClass::Array.Count;
	FootClass::Array.Items = feet;
	FootClass::Array.Count = 4;
	Check("WakeupAllIdle", action.WakeupAllIdle(&house, nullptr, nullptr, cell));
	Check("the sleeper is sent to guard", sleeper.QueuedMission == Mission::Guard);
	Check("the house's own, the awake and the limboed are not", own.QueuedMission == Mission::None
		&& awake.QueuedMission == Mission::None && limbo.QueuedMission == Mission::None);
	FootClass::Array.Items = savedItems;
	FootClass::Array.Count = savedCount;

	action.Value = 1;
	Check("SetVeinGrowth", action.SetVeinGrowth(nullptr, nullptr, nullptr, cell) && scenario.VeinGrowthEnabled);
	action.Value = 0x100; // only the low byte counts
	Check("SetTiberiumGrowth low byte", action.SetTiberiumGrowth(nullptr, nullptr, nullptr, cell) && !scenario.TiberiumGrowthEnabled);
	action.Value = 2;
	Check("SetIceGrowth", action.SetIceGrowth(nullptr, nullptr, nullptr, cell) && scenario.IceGrowthEnabled);
	Check("ToggleTrainCrate", action.ToggleTrainCrate(nullptr, nullptr, nullptr, cell) && scenario.TrainCrate
		&& action.ToggleTrainCrate(nullptr, nullptr, nullptr, cell) && !scenario.TrainCrate);

	ScenarioClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
