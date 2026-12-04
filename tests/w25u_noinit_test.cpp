// The loading constructors and complete destructors between the functions
// (wave 25b, upper range). The no-init constructors of TActionClass
// 0x6DD180, TEventClass 0x71E800, TemporalClass 0x71A5A0 (AbstractClass's,
// 0x4101C0) and TaskForceClass 0x6E7F50 (AbstractTypeClass's, 0x410960)
// join no list; UnitTypeClass's 0x7472C0 is TechnoTypeClass's body (the
// type into Array once); WarheadTypeClass's 0x75D1B0 makes AnimList empty
// and keeps the debris lists. The complete destructors of TaskForceClass
// 0x6E7F80 and TeamTypeClass 0x6F08F0 take the type out of its lists.
// Expected values by hand from the disassembly.
// VERIFIES 0x6DD180
// VERIFIES 0x71E800
// VERIFIES 0x71A5A0
// VERIFIES 0x6E7F50
// VERIFIES 0x7472C0
// VERIFIES 0x75D1B0
// VERIFIES 0x6E7F80
// VERIFIES 0x6F08F0
#include "fakes.h"
#include "w12a_typerules.h"

#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "temporal/temporalclass.h"
#include "trigger/tactionclass.h"
#include "trigger/teventclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <new>

class AnimTypeClass;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<class T>
bool Listed(DynamicVectorClass<T *> const & list, void const * object)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == object) {
			return true;
		}
	}
	return false;
}

bool Notified(void const * object)
{
	return Listed(PointerExpiredNotification::NotifyInvalidType.Array, object)
		|| Listed(PointerExpiredNotification::NotifyInvalidActionOrEvent.Array, object);
}

// The objects are made in storage that is never released: the loading
// constructors leave them out of every list, so nothing is to undo.
alignas(TActionClass) unsigned char ActionStorage[sizeof(TActionClass)];
alignas(TEventClass) unsigned char EventStorage[sizeof(TEventClass)];
alignas(TemporalClass) unsigned char TemporalStorage[sizeof(TemporalClass)];
alignas(TaskForceClass) unsigned char ForceStorage[sizeof(TaskForceClass)];

void TestNoInit()
{
	int const actions = TActionClass::Array.Count;
	TActionClass * const action = new (ActionStorage) TActionClass(AbstractClass::NoInit{});
	Check("action: in no list", TActionClass::Array.Count == actions && !Notified(action));

	int const events = TEventClass::Array.Count;
	TEventClass * const event = new (EventStorage) TEventClass(AbstractClass::NoInit{});
	Check("event: in no list", TEventClass::Array.Count == events && !Notified(event));

	int const weapons = TemporalClass::Array.Count;
	new (TemporalStorage) TemporalClass(AbstractClass::NoInit{});
	Check("temporal: not in Array", TemporalClass::Array.Count == weapons);

	int const forces = TaskForceClass::Array.Count;
	TaskForceClass * const force = new (ForceStorage) TaskForceClass(AbstractClass::NoInit{});
	Check("task force: not in Array, the UI name resolved from the empty label", TaskForceClass::Array.Count == forces
		&& force->UIName[0] == 0);
}

void TestTypeBodies()
{
	// 0x7472C0: TechnoTypeClass's body, so the unit type goes into Array
	// once.
	UnitTypeClass * const unit = new UnitTypeClass;
	bool const outside = TechnoTypeClass::Array.FindItemIndex(unit) < 0;
	unit->unknown_3C0 = 5;
	unit->ConstructNoInit();
	int const count = TechnoTypeClass::Array.Count;
	unit->ConstructNoInit();
	Check("unit type: into Array once, the word at +0x3C0 cleared", outside
		&& TechnoTypeClass::Array.FindItemIndex(unit) >= 0 && TechnoTypeClass::Array.Count == count
		&& unit->unknown_3C0 == 0);
	delete unit;

	// 0x75D1B0: AnimList made empty (increment 10), the debris lists kept.
	WarheadTypeClass * const warhead = new WarheadTypeClass;
	warhead->AnimList.AddItem(reinterpret_cast<AnimTypeClass *>(0x10));
	warhead->AnimList.CapacityIncrement = 3;
	warhead->DebrisMaximums.AddItem(7);
	warhead->ConstructNoInit();
	Check("warhead: AnimList empty, increment 10", warhead->AnimList.Count == 0
		&& warhead->AnimList.CapacityIncrement == 10 && warhead->AnimList.IsInitialized);
	Check("warhead: the debris lists kept", warhead->DebrisMaximums.Count == 1 && warhead->DebrisMaximums.Items[0] == 7);
	delete warhead;
}

void TestDestructors()
{
	// 0x6E7F80: the task force leaves Array.
	TaskForceClass * const force = new TaskForceClass("W25UTF");
	bool const listed = Listed(TaskForceClass::Array, force);
	delete force;
	Check("task force: in Array, then out", listed && !Listed(TaskForceClass::Array, force));

	// 0x6F08F0: the team type leaves Array and the invalid-type list.
	TeamTypeClass * const team = new TeamTypeClass("W25UTT");
	// The constructor (0x6F06E0) puts it on both.
	bool const teamListed = Listed(TeamTypeClass::Array, team)
		&& Listed(PointerExpiredNotification::NotifyInvalidType.Array, team);
	delete team;
	Check("team type: out of Array and the invalid-type list", teamListed && !Listed(TeamTypeClass::Array, team)
		&& !Listed(PointerExpiredNotification::NotifyInvalidType.Array, team));
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestNoInit();
	TestTypeBodies();
	TestDestructors();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w25u_noinit_test: all passed\n");
	return 0;
}
