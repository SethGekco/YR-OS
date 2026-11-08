// VERIFIES 0x748FD0
// VERIFIES 0x749020
// VERIFIES 0x749060
// VERIFIES 0x7490A0
// VERIFIES 0x7490C0
// VERIFIES 0x7490D0
// VERIFIES 0x749100
// VERIFIES 0x749150
// VERIFIES 0x749040
// VERIFIES 0x748FD0 (UnitTrackerClass::UnitTrackerClass), 0x749020
// (IncrementUnitCount), 0x749060 (PopulateUnitCount), 0x7490A0
// (GetUnitCount), 0x7490C0 (GetArray), 0x7490D0 (ClearUnitCount), 0x749100
// (ToNetworkFormat), 0x749150 (ToPCFormat). Expected values worked out by
// hand from the pseudocode.
#include "house/unittrackerclass.h"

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

bool AllZero(UnitTrackerClass const & tracker, int count)
{
	for (int i = 0; i < count; ++i) {
		if (tracker.UnitTotals[i] != 0) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	static UnitTrackerClass tracker;
	Check("constructor count", tracker.UnitCount == 0x200);
	Check("constructor zeroes", AllZero(tracker, 0x200));
	Check("constructor format", tracker.InNetworkFormat == 0);
	Check("GetArray", tracker.GetArray() == tracker.UnitTotals);

	tracker.IncrementUnitCount(3);
	tracker.IncrementUnitCount(3);
	tracker.IncrementUnitCount(0);
	tracker.IncrementUnitCount(0x200);  // not below the count
	tracker.IncrementUnitCount(-1);     // refused (would write before the array)
	Check("increment", tracker.UnitTotals[3] == 2 && tracker.UnitTotals[0] == 1);
	Check("sum", tracker.GetUnitCount() == 3);

	tracker.PopulateUnitCount(10);
	Check("populate count", tracker.UnitCount == 10);
	Check("populate zeroes everything", AllZero(tracker, 0x200));
	tracker.IncrementUnitCount(10);  // not below the count any more
	tracker.IncrementUnitCount(9);
	Check("increment within the new count", tracker.UnitTotals[9] == 1 && tracker.UnitTotals[10] == 0);
	tracker.UnitTotals[20] = 5;  // beyond the count: not summed, not cleared
	Check("sum within the count", tracker.GetUnitCount() == 1);

	tracker.ToNetworkFormat();
	Check("to network swaps", tracker.UnitTotals[9] == 0x01000000 && tracker.InNetworkFormat == 1);
	Check("to network leaves the rest", tracker.UnitTotals[20] == 5);
	tracker.ToNetworkFormat();
	Check("to network twice does nothing", tracker.UnitTotals[9] == 0x01000000);
	tracker.ToPCFormat();
	Check("to pc swaps back", tracker.UnitTotals[9] == 1 && tracker.InNetworkFormat == 0);
	tracker.ToPCFormat();
	Check("to pc twice does nothing", tracker.UnitTotals[9] == 1);

	tracker.UnitTotals[0] = 0x12345678;
	tracker.ToNetworkFormat();
	Check("byte order", static_cast<unsigned>(tracker.UnitTotals[0]) == 0x78563412u);
	tracker.ToPCFormat();

	tracker.ClearUnitCount();
	Check("clear within the count", AllZero(tracker, 10) && tracker.UnitTotals[20] == 5);

	// DecrementUnitCount: within the count only, negative refused.
	tracker.UnitTotals[2] = 3;
	tracker.DecrementUnitCount(2);
	tracker.DecrementUnitCount(2);
	tracker.DecrementUnitCount(10);  // not below the count of 10
	tracker.DecrementUnitCount(-1);
	Check("decrement", tracker.UnitTotals[2] == 1 && tracker.UnitTotals[10] == 0);
	tracker.DecrementUnitCount(2);
	tracker.DecrementUnitCount(2);
	Check("decrement below zero", tracker.UnitTotals[2] == -1);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
