// The vector functions of Point2D claimed in wave 13b (lower range):
// template bodies of runtime/vectorclass.h that tools/vectors.py matched
// with converted instantiations (ledger/vectors.tsv names them). Expected
// values by hand from the template bodies.
// VERIFIES 0x5D07F0
// VERIFIES 0x5D0850
// VERIFIES 0x5D09C0
// VERIFIES 0x5D0950
// VERIFIES 0x5D0AA0
#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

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

Point2D P(int n)
{
	return Point2D{n, -n};
}

} // namespace

int main()
{
	// VectorClass<Point2D>: SetCapacity keeps what fits, FindItemIndex looks
	// through all Capacity (0 when not initialized), operator== compares
	// capacities and every item.
	{
		VectorClass<Point2D> vector;
		Check("SetCapacity(3) owns three", vector.SetCapacity(3) && vector.Capacity == 3 && vector.IsAllocated
			&& vector.IsInitialized);
		for (int i = 0; i < 3; ++i) {
			vector.Items[i] = P(i);
		}
		Check("SetCapacity(5) keeps them", vector.SetCapacity(5) && vector.Capacity == 5 && vector.Items[2] == P(2));
		vector.Items[3] = P(1);
		vector.Items[4] = P(4);
		Check("FindItemIndex: the first equal one", vector.FindItemIndex(P(1)) == 1 && vector.FindItemIndex(P(4)) == 4);
		Check("FindItemIndex: none", vector.FindItemIndex(Point2D{1, 1}) == -1);
		vector.IsInitialized = false;
		Check("FindItemIndex: not initialized", vector.FindItemIndex(Point2D{1, 1}) == 0);
		vector.IsInitialized = true;

		VectorClass<Point2D> other;
		other.SetCapacity(5);
		for (int i = 0; i < 5; ++i) {
			other.Items[i] = vector.Items[i];
		}
		Check("operator==: equal", vector == other);
		other.Items[4] = Point2D{4, 4};
		Check("operator==: one differs", !(vector == other));
		other.Items[4] = vector.Items[4];
		other.SetCapacity(4);
		Check("operator==: capacities differ", !(vector == other) && !(other == vector));

		Point2D block[2] = {Point2D{9, 9}, Point2D{9, 9}};
		Check("SetCapacity onto a block", vector.SetCapacity(2, block) && vector.Items == block && !vector.IsAllocated
			&& block[0] == P(0) && block[1] == P(1));
		vector.Clear();
	}
	// DynamicVectorClass<Point2D>: SetCapacity cuts Count, FindItemIndex
	// looks through Count only.
	{
		DynamicVectorClass<Point2D> vector;
		for (int i = 0; i < 4; ++i) {
			vector.AddItem(P(i));
		}
		Check("dynamic: grown by ten", vector.Count == 4 && vector.Capacity == 10);
		Check("dynamic: FindItemIndex", vector.FindItemIndex(P(3)) == 3 && vector.FindItemIndex(P(5)) == -1);
		vector.Items[6] = P(6);
		Check("dynamic: not past Count", vector.FindItemIndex(P(6)) == -1);
		Check("dynamic: SetCapacity(2) cuts Count", vector.SetCapacity(2) && vector.Capacity == 2 && vector.Count == 2
			&& vector.Items[1] == P(1));
		Check("dynamic: the cut item is gone", vector.FindItemIndex(P(2)) == -1);
		Check("dynamic: SetCapacity(0) clears", vector.SetCapacity(0) && vector.Count == 0 && vector.Items == nullptr);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
