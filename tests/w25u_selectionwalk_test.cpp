// The filtered walk over a list of objects between the functions (wave
// 25b): For_Each_Object_If 0x732140 runs the action on each item the test
// passes, the test with its word and the action with its own. Items are
// stand-in addresses (the walk never reads an object). Expected values by
// hand from the disassembly.
// VERIFIES 0x732140
#include "game/selectionwalk.h"

#include <cstdint>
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

int Slots[4];
std::vector<int> Tested;
std::vector<int> Acted;
std::intptr_t TestWord = 0;
std::intptr_t ActionWord = 0;

int IndexOf(ObjectClass * object)
{
	return static_cast<int>(reinterpret_cast<int *>(object) - Slots);
}

bool Odd(ObjectClass * object, std::intptr_t argument)
{
	Tested.push_back(IndexOf(object));
	TestWord = argument;
	return (IndexOf(object) & 1) != 0;
}

void Act(ObjectClass * object, std::intptr_t argument)
{
	Acted.push_back(IndexOf(object));
	ActionWord = argument;
}

void TestWalk()
{
	DynamicVectorClass<ObjectClass *> list;
	for (int i = 0; i < 4; ++i) {
		list.AddItem(reinterpret_cast<ObjectClass *>(&Slots[i]));
	}
	Game::For_Each_Object_If(list, Odd, Act, 11, 22);
	Check("every item tested in order", Tested == std::vector<int>({0, 1, 2, 3}));
	Check("the action on the odd ones", Acted == std::vector<int>({1, 3}));
	Check("each callback with its own word", TestWord == 11 && ActionWord == 22);

	Tested.clear();
	Acted.clear();
	DynamicVectorClass<ObjectClass *> empty;
	Game::For_Each_Object_If(empty, Odd, Act, 1, 2);
	Check("an empty list: nothing called", Tested.empty() && Acted.empty());
}

} // namespace

int main()
{
	TestWalk();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w25u_selectionwalk_test: all passed\n");
	return 0;
}
