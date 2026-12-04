// The lower range's other functions nothing calls (wave 26, batch A01):
// Wstring's vector deleting destructor, the empty notice slot, the debug
// print of a text, the constant 750, an aircraft's mission check and the
// AI trigger's yellow power condition. Expected values by hand from the
// disassembly.
// VERIFIES 0x40B010
// VERIFIES 0x410580
// VERIFIES 0x4129B0
// VERIFIES 0x413590
// VERIFIES 0x414A20
// VERIFIES 0x41F030
#include "fakes.h"
#include "w12a_typerules.h"

#include "aitrigger/aitriggertypeclass.h"
#include "house/houseclass.h"
#include "runtime/debuglog.h"
#include "runtime/emptystubs.h"
#include "runtime/lowervectors.h"
#include "runtime/wstring.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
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

void TestWstrings()
{
	// One string, not freed: destroyed, the answer itself.
	alignas(Wstring) unsigned char one[sizeof(Wstring)];
	Wstring * const single = new (one) Wstring("abc");
	Check("one: itself", Delete_Wstrings(single, 0) == single);
	Check("one: destroyed", single->Buffer == nullptr);
	// One string, freed.
	Wstring * const heap = new Wstring("def");
	Check("one, freed: itself", Delete_Wstrings(heap, 1) == heap);

	// Three strings after their count (the word before the first): all
	// destroyed, the count word's address the answer.
	alignas(8) unsigned char block[8 + 3 * sizeof(Wstring)];
	int * const count = reinterpret_cast<int *>(block + 4);
	*count = 3;
	Wstring * const items = reinterpret_cast<Wstring *>(block + 8);
	new (items + 0) Wstring("a");
	new (items + 1) Wstring("b");
	new (items + 2) Wstring("c");
	Check("array: the count word", Delete_Wstrings(items, 2) == static_cast<void *>(count));
	Check("array: each destroyed", items[0].Buffer == nullptr && items[1].Buffer == nullptr && items[2].Buffer == nullptr);
	// A count of 0 or less destroys none.
	new (items + 0) Wstring("x");
	*count = 0;
	Delete_Wstrings(items, 2);
	Check("array of 0: none destroyed", items[0].Buffer != nullptr);
	*count = -2;
	Delete_Wstrings(items, 2);
	Check("array of -2: none destroyed", items[0].Buffer != nullptr);
	items[0].~Wstring();

	// An empty array freed from its count word.
	void * const raw = ::operator new(sizeof(int) + sizeof(Wstring));
	*static_cast<int *>(raw) = 0;
	Wstring * const none = reinterpret_cast<Wstring *>(static_cast<char *>(raw) + sizeof(int));
	Check("array of 0, freed: the block", Delete_Wstrings(none, 3) == raw);
}

void TestSmallOnes()
{
	Debug::LogText("w26a01: nothing is printed\n");
	Check("750", EmptyStubs::Value750() == 750);

	// Leaked as the game's objects are.
	FakeAircraft & jet = *new FakeAircraft;
	Check("notice: false", !jet.ObjectClass::Receive_Notice(0x117B, 0) && !jet.ObjectClass::Receive_Notice(0, 1));

	jet.Airstrike = nullptr;
	for (Mission const run : {Mission::Retreat, Mission::ParadropApproach, Mission::ParadropOverfly,
		Mission::SpyplaneApproach, Mission::SpyplaneOverfly}) {
		Check("suits: a run without an airstrike, no", !jet.AircraftClass::MissionSuits(run));
	}
	for (Mission const other : {Mission::None, Mission::Sleep, Mission::Attack, Mission::QMove, Mission::Guard,
		Mission::Patrol, Mission::Wait, Mission::AttackMove}) {
		Check("suits: any other, yes", jet.AircraftClass::MissionSuits(other));
	}
	Check("suits: past the table, yes", jet.AircraftClass::MissionSuits(static_cast<Mission>(0x20))
		&& jet.AircraftClass::MissionSuits(static_cast<Mission>(-100)));
	int strike = 0;
	jet.Airstrike = reinterpret_cast<AirstrikeClass *>(&strike);
	Check("suits: a run with an airstrike, yes", jet.AircraftClass::MissionSuits(Mission::Retreat)
		&& jet.AircraftClass::MissionSuits(Mission::SpyplaneOverfly));
	jet.Airstrike = nullptr;

	// The enemy's power surplus (Power_Output less Power_Drain) below 100.
	AITriggerTypeClass const & trigger = *new AITriggerTypeClass();
	HouseClass & owner = *new HouseClass;
	HouseClass & enemy = *new HouseClass;
	enemy.PowerOutput = 150;
	enemy.PowerDrain = 51;
	Check("yellow: 99 below 100", trigger.EnemyYellowPower(&owner, &enemy));
	enemy.PowerDrain = 50;
	Check("yellow: 100 not below", !trigger.EnemyYellowPower(&owner, &enemy));
	enemy.PowerDrain = 400;
	Check("yellow: below 0 too", trigger.EnemyYellowPower(&owner, &enemy));
	Check("yellow: no enemy, no", !trigger.EnemyYellowPower(&owner, nullptr));
}

} // namespace

int main()
{
	TestWstrings();
	TestSmallOnes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
