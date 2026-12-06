// VERIFIES 0x6E5300 (TagClass::HasCrossesVerticalLineEvent), VERIFIES
// 0x6E5320 (HasCrossesHorizontalLineEvent), VERIFIES 0x6E5340
// (HasZoneEntryByEvent), VERIFIES 0x6E5360 (HasAllowWinAction), GlobalChanged
// (0x6E55A0), VERIFIES 0x6E55B0 (LocalChanged), NotifyGlobalChanged
// (0x6E57F0), VERIFIES 0x6E5820 (NotifyLocalChanged),
// VERIFIES 0x6E61F0 (TagTypeClass::GetFlags), VERIFIES 0x6E58A0
// (TagClass::WhatAmI), VERIFIES 0x6E6490 (TagTypeClass::WhatAmI) and
// VERIFIES 0x6E64B0 (TagTypeClass::GetArrayIndex). Expected values worked
// out by hand from the pseudocode and the disassembly.
// VERIFIES 0x6E55A0
// VERIFIES 0x6E57F0
#include "game/globals.h"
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

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	Unsorted::CurrentFrame = 500;
	// Two trigger types in a chain: the first watches global 3 and an
	// elapsed time, the second crosses a vertical line and allows a win.
	TEventClass global;
	global.EventKind = TEventClass::GlobalSet;
	global.Value = 3;
	TEventClass elapsed;
	elapsed.EventKind = TEventClass::ElapsedTime;
	elapsed.Value = 2;
	global.NextEvent = &elapsed;
	TriggerTypeClass firstType;
	firstType.FirstEvent = &global;
	TEventClass vertical;
	vertical.EventKind = TEventClass::CrossesVerticalLine;
	TActionClass win;
	win.ActionKind = TActionClass::AllowWin;
	TriggerTypeClass secondType;
	secondType.FirstEvent = &vertical;
	secondType.FirstAction = &win;
	firstType.NextTrigger = &secondType;

	TriggerClass second;
	second.Type = &secondType;
	TriggerClass first;
	first.Type = &firstType;
	first.NextTrigger = &second;

	TagTypeClass tagType;
	tagType.FirstTrigger = &firstType;
	TagClass tag;
	tag.Type = &tagType;
	tag.FirstTrigger = &first;

	Check("kinds", tag.WhatAmI() == AbstractType::Tag && tagType.WhatAmI() == AbstractType::TagType);
	tagType.ArrayIndex = 7;
	Check("array index", tagType.GetArrayIndex() == 7);

	Check("vertical line down the chain", tag.HasCrossesVerticalLineEvent());
	Check("no horizontal line", !tag.HasCrossesHorizontalLineEvent());
	Check("no zone entry", !tag.HasZoneEntryByEvent());
	Check("allow win down the chain", tag.HasAllowWinAction());
	tag.Type = nullptr;
	Check("without a type: nothing", !tag.HasCrossesVerticalLineEvent() && !tag.HasAllowWinAction());
	tag.Type = &tagType;

	// GetFlags: every chained type's flags or-ed. GlobalSet attaches to the
	// logic (0x10), ElapsedTime to the map (4), CrossesVerticalLine to the
	// map (4); AllowWin's action flags are 0.
	unsigned const expected = firstType.GetFlags() | secondType.GetFlags();
	Check("tag type flags", tagType.GetFlags() == expected && expected != 0);

	// GlobalChanged resets the timers of the chain's triggers that watch
	// the variable: the first one (ElapsedTime 2 seconds = 30 frames).
	first.Timer.StartTime = -1;
	first.OccuredEvents = 0xFF;
	second.Timer.StartTime = -1;
	tag.GlobalChanged(3);
	Check("global 3: the first trigger's timer restarts", first.Timer.StartTime == 500 && first.Timer.TimeLeft == 30
		&& first.OccuredEvents == 0xFD);
	Check("the second does not watch it", second.Timer.StartTime == -1);
	first.Timer.StartTime = -1;
	tag.GlobalChanged(4);
	Check("another variable: nothing", first.Timer.StartTime == -1);
	tag.LocalChanged(3);
	Check("a local variable: nothing (GlobalSet is global)", first.Timer.StartTime == -1);
	global.EventKind = TEventClass::LocalSet;
	tag.LocalChanged(3);
	Check("local 3", first.Timer.StartTime == 500);

	// The statics walk the array.
	TagClass other;
	other.Type = &tagType;
	other.FirstTrigger = nullptr; // a tag without triggers is skipped
	TagClass * items[2] = {&tag, &other};
	TagClass::ArrayItems = items;
	TagClass::ArrayCount = 2;
	first.Timer.StartTime = -1;
	TagClass::NotifyLocalChanged(3);
	Check("NotifyLocalChanged", first.Timer.StartTime == 500);
	global.EventKind = TEventClass::GlobalCleared;
	first.Timer.StartTime = -1;
	TagClass::NotifyGlobalChanged(3);
	Check("NotifyGlobalChanged", first.Timer.StartTime == 500);
	TagClass::ArrayItems = nullptr;
	TagClass::ArrayCount = 0;
	// The type destructors (wave 12t) delete their chains: the stack
	// objects are unlinked first.
	tagType.FirstTrigger = nullptr;
	firstType.FirstEvent = nullptr;
	firstType.NextTrigger = nullptr;
	secondType.FirstEvent = nullptr;
	secondType.FirstAction = nullptr;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
