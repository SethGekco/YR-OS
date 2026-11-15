// VERIFIES 0x6C95E0
// VERIFIES 0x6C9600
// VERIFIES 0x6C9650
// VERIFIES 0x6C9680
// VERIFIES 0x6C9690
// VERIFIES 0x6C96B0
// VERIFIES 0x6C9600 (StorageClass::GetTotalValue), 0x6C9650 (GetTotalAmount),
// 0x6C9680 (GetAmount), 0x6C9690 (AddAmount), 0x6C96B0 (RemoveAmount).
// Expected values worked out by hand from the pseudocode; amounts are
// halves and wholes so the sums are exact in any rounding mode.
#include "rules/rulesclass.h"
#include "runtime/storageclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <limits>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

StorageClass Make(float a, float b, float c, float d)
{
	StorageClass storage;
	storage.Tiberiums[0] = a;
	storage.Tiberiums[1] = b;
	storage.Tiberiums[2] = c;
	storage.Tiberiums[3] = d;
	return storage;
}

} // namespace

int main()
{
	// StorageClass::StorageClass (0x6C95E0).
	{
		StorageClass fresh;
		Check("a fresh storage holds nothing", fresh.Tiberiums[0] == 0.0f && fresh.Tiberiums[1] == 0.0f
			&& fresh.Tiberiums[2] == 0.0f && fresh.Tiberiums[3] == 0.0f);
	}

	StorageClass storage = Make(1.5f, 2.5f, 0.0f, 4.0f);
	// 0 + 1.5 -> 1; 1 + 2.5 -> 3; 3 + 0 -> 3; 3 + 4 -> 7.
	Check("total truncates per step", storage.GetTotalAmount() == 7.0f);
	Check("GetAmount", storage.GetAmount(1) == 2.5f && storage.GetAmount(3) == 4.0f);

	storage.AddAmount(0.5f, 0);
	Check("AddAmount", storage.Tiberiums[0] == 2.0f);
	storage.AddAmount(-0.5f, 0);
	Check("AddAmount negative", storage.Tiberiums[0] == 1.5f);

	// The result is what was removed: the amount asked for, or what was
	// held when that was less (by hand from the disassembly: the value left
	// on the x87 stack, which HouseClass::TakeMoney reads).
	Check("RemoveAmount part", storage.RemoveAmount(1.0f, 3) == 1.0f && storage.Tiberiums[3] == 3.0f);
	Check("RemoveAmount more than held empties", storage.RemoveAmount(10.0f, 3) == 3.0f && storage.Tiberiums[3] == 0.0f);
	Check("RemoveAmount exactly held", storage.RemoveAmount(2.5f, 1) == 2.5f && storage.Tiberiums[1] == 0.0f);
	{
		// An unordered comparison takes the "all of it" branch too.
		StorageClass odd = Make(0.0f, 0.0f, 6.0f, 0.0f);
		float const removed = odd.RemoveAmount(std::numeric_limits<float>::quiet_NaN(), 2);
		Check("RemoveAmount of a NaN amount empties and answers what was held", removed == 6.0f && odd.Tiberiums[2] == 0.0f);
	}

	// Values 10, 20, 30, 40 per unit; amounts 1.5, 2.5, 0, 4:
	// 10 * 1.5 + 0 = 15; 20 * 2.5 + 15 = 65; type 2 skipped; 40 * 4 + 65 = 225.
	// The types' destructor (wave 18b) tells the rules
	// (AbstractClass::AnnounceExpiredPointer) and takes each type out of
	// TiberiumClass::Array: listed here, gone after the block.
	RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	TiberiumClass ** const savedItems = TiberiumClass::Array.Items;
	int const savedCount = TiberiumClass::Array.Count;
	{
		TiberiumClass types[4];
		TiberiumClass * items[4] = {&types[0], &types[1], &types[2], &types[3]};
		for (int i = 0; i < 4; ++i) {
			types[i].Value = 10 * (i + 1);
		}
		TiberiumClass::Array.Items = items;
		TiberiumClass::Array.Count = 4;
		StorageClass valued = Make(1.5f, 2.5f, 0.0f, 4.0f);
		Check("GetTotalValue", valued.GetTotalValue() == 225);
		valued.Tiberiums[2] = -1.0f;
		Check("negative amount does not count", valued.GetTotalValue() == 225);
		// 10 * 0.75 = 7.5 -> 7; 20 * 0.75 + 7 = 22.
		StorageClass fractions = Make(0.75f, 0.75f, 0.0f, 0.0f);
		Check("GetTotalValue truncates per type", fractions.GetTotalValue() == 22);
		StorageClass nothing = Make(0.0f, 0.0f, 0.0f, 0.0f);
		Check("GetTotalValue of nothing", nothing.GetTotalValue() == 0);
		// A fraction below one truncates to nothing each step.
		StorageClass small = Make(0.5f, 0.5f, 0.5f, 0.5f);
		Check("total of fractions is 0", small.GetTotalAmount() == 0.0f);
	}
	Check("the types' destructors emptied the list", TiberiumClass::Array.Count == 0);
	TiberiumClass::Array.Items = savedItems;
	TiberiumClass::Array.Count = savedCount;
	RulesClass::Instance = savedRules;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
