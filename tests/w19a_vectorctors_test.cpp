// The type selection's vector constructors (wave 19a, foundation): the
// DynamicVectorClass<TechnoClass *> constructor 0x7342D0 (Game::TypeSelect
// 0x732950 collects into one) and the VectorClass<char const *> constructor
// 0x7343E0 (the name list of Game::SelectedTypeNames 0x732D10). Each for no
// capacity, a capacity with no storage (a block of its own) and a capacity
// over given storage.
//
// Expected values by hand from the pseudocode: Items +0x04, Capacity +0x08,
// IsInitialized +0x0C true, IsAllocated +0x0D only for the block of its
// own; the dynamic vector's Count +0x10 0 and CapacityIncrement +0x14 10.
// VERIFIES 0x7342D0
// VERIFIES 0x7343E0
#include "runtime/vectorclass.h"

#include <cstdio>

class TechnoClass;

namespace {

int failures = 0;

void Check(bool ok, char const * what)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void TestTechnoList()
{
	{
		DynamicVectorClass<TechnoClass *> list(0, nullptr);
		Check(list.Items == nullptr, "techno list (0): no storage");
		Check(list.Capacity == 0, "techno list (0): capacity 0");
		Check(list.IsInitialized, "techno list (0): initialized");
		Check(!list.IsAllocated, "techno list (0): nothing owned");
		Check(list.Count == 0, "techno list (0): none counted");
		Check(list.CapacityIncrement == 10, "techno list (0): a growth of 10");
	}
	{
		// Capacity without storage, but given storage is ignored at 0.
		TechnoClass * given[4] = {};
		DynamicVectorClass<TechnoClass *> list(0, given);
		Check(list.Items == nullptr, "techno list (0, storage): the storage ignored");
		Check(!list.IsAllocated, "techno list (0, storage): nothing owned");
	}
	{
		DynamicVectorClass<TechnoClass *> list(7, nullptr);
		Check(list.Items != nullptr, "techno list (7): a block");
		Check(list.Capacity == 7, "techno list (7): capacity 7");
		Check(list.IsInitialized, "techno list (7): initialized");
		Check(list.IsAllocated, "techno list (7): the block owned");
		Check(list.Count == 0, "techno list (7): none counted");
		Check(list.CapacityIncrement == 10, "techno list (7): a growth of 10");
	}
	{
		TechnoClass * given[3] = {};
		DynamicVectorClass<TechnoClass *> list(3, given);
		Check(list.Items == given, "techno list (3, storage): the given storage");
		Check(list.Capacity == 3, "techno list (3, storage): capacity 3");
		Check(list.IsInitialized, "techno list (3, storage): initialized");
		Check(!list.IsAllocated, "techno list (3, storage): not owned");
		Check(list.Count == 0, "techno list (3, storage): none counted");
		Check(list.CapacityIncrement == 10, "techno list (3, storage): a growth of 10");
	}
}

void TestNameList()
{
	{
		VectorClass<char const *> names(0, nullptr);
		Check(names.Items == nullptr, "names (0): no storage");
		Check(names.Capacity == 0, "names (0): capacity 0");
		Check(names.IsInitialized, "names (0): initialized");
		Check(!names.IsAllocated, "names (0): nothing owned");
	}
	{
		VectorClass<char const *> names(5, nullptr);
		Check(names.Items != nullptr, "names (5): a block");
		Check(names.Capacity == 5, "names (5): capacity 5");
		Check(names.IsInitialized, "names (5): initialized");
		Check(names.IsAllocated, "names (5): the block owned");
	}
	{
		char const * given[2] = {"E1", "MTNK"};
		VectorClass<char const *> names(2, given);
		Check(names.Items == given, "names (2, storage): the given storage");
		Check(names.Capacity == 2, "names (2, storage): capacity 2");
		Check(names.IsInitialized, "names (2, storage): initialized");
		Check(!names.IsAllocated, "names (2, storage): not owned");
		Check(names.Items[1] == given[1], "names (2, storage): the storage untouched");
	}
}

} // namespace

int main()
{
	TestTechnoList();
	TestNameList();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_vectorctors: ok\n");
	return 0;
}
