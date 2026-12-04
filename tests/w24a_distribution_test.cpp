// VERIFIES 0x4E0DE0
// VERIFIES 0x4E0C30
// VERIFIES 0x510460
// VERIFIES 0x6F26E0
//
// Wave 24a: the deleting destructors of DiscreteDistributionClass's
// elements (the cells', the building types' and the AI trigger types'),
// which the vectors' delete[] of a block calls with flag 3. Expected by
// hand from the disassembly: the block (its count in front) is freed with
// nothing done to the elements, so a vector that grows, shrinks and is
// cleared keeps the values it copied and ends empty; one element made with
// new is freed by delete.
#include "runtime/discretedistributionclass.h"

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

template<class Object>
void TestOne(char const * name)
{
	char line[96];
	DynamicVectorClass<Object> vector;
	vector.SetCapacity(4, nullptr);
	Object item;
	item.Value = nullptr;
	item.Weight = 7;
	vector.AddItem(item);
	// A smaller block: the old one freed with its count (flag 3).
	vector.SetCapacity(2, nullptr);
	std::snprintf(line, sizeof(line), "%s: the item copied into the new block", name);
	Check(line, vector.Count == 1 && vector.Capacity == 2 && vector.Items[0].Weight == 7);
	vector.Clear();
	std::snprintf(line, sizeof(line), "%s: cleared", name);
	Check(line, vector.Items == nullptr && vector.Capacity == 0 && vector.Count == 0);
	// One element (flag 1).
	delete new Object();
}

} // namespace

int main()
{
	TestOne<CellDistributionObject>("cells");
	TestOne<BuildingTypeDistributionObject>("building types");
	TestOne<AITriggerTypeDistributionObject>("AI trigger types");
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w24a_distribution: all passed\n");
	return 0;
}
