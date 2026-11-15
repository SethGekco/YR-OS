// The radar's new track table and the Point2D vectors' constructors (wave
// 18g): RadarClass::NewTrackTable, VectorClass<Point2D>::VectorClass(int,
// Point2D *) and DynamicVectorClass<Point2D>::DynamicVectorClass(int,
// Point2D *). Expected values by hand from the disassembly: the table has
// 256 empty buckets growing by 10 and TrackHash as its function, the old
// one is left as it was (not freed); a vector given storage uses it, one
// given none and a capacity gets a block it owns, one of capacity 0 has
// nothing; the dynamic vector starts with no items, growing by 10.
// VERIFIES 0x6558D0
// VERIFIES 0x658D60
// VERIFIES 0x6AC8D0
#include "fakes.h"

#include "radar/radarclass.h"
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

void TestTable()
{
	RadarClass & radar = RadarClass::Instance;
	RadarClass::TrackTable * const saved = radar.unknown_1258;
	auto * old = new RadarClass::TrackTable;
	old->BucketCount = 7;
	radar.unknown_1258 = old;
	radar.NewTrackTable();
	RadarClass::TrackTable * const table = radar.unknown_1258;
	Check("table: a new one", table != nullptr && table != old);
	Check("table: the old one left as it was", old->BucketCount == 7);
	if (table != nullptr) {
		Check("table: 256 buckets, step 10, TrackHash", table->BucketCount == 256 && table->BucketGrowthStep == 10
			&& table->BucketHashFunction == &RadarClass::TrackHash && table->Buckets != nullptr);
		bool empty = table->Buckets != nullptr;
		for (int i = 0; empty && i < 256; ++i) {
			DynamicVectorClass<RadarClass::TrackedObject> const & bucket = table->Buckets[i];
			empty = bucket.Count == 0 && bucket.Capacity == 0 && bucket.Items == nullptr && bucket.CapacityIncrement == 10
				&& bucket.IsInitialized && !bucket.IsAllocated;
		}
		Check("table: every bucket empty, growing by 10", empty);
		delete[] table->Buckets;
		delete table;
	}
	delete old;
	radar.unknown_1258 = saved;
}

void TestVectors()
{
	Point2D storage[2] = {{1, 2}, {3, 4}};

	VectorClass<Point2D> owned(3, nullptr);
	Check("vector: a block of 3 it owns", owned.Items != nullptr && owned.Capacity == 3 && owned.IsInitialized
		&& owned.IsAllocated);
	VectorClass<Point2D> given(2, storage);
	Check("vector: the storage given", given.Items == storage && given.Capacity == 2 && given.IsInitialized
		&& !given.IsAllocated && given.Items[1].X == 3);
	VectorClass<Point2D> none(0, storage);
	Check("vector: capacity 0, nothing", none.Items == nullptr && none.Capacity == 0 && !none.IsAllocated);

	DynamicVectorClass<Point2D> dynamic(4, nullptr);
	Check("dynamic: a block of 4, no items, growing by 10", dynamic.Items != nullptr && dynamic.Capacity == 4
		&& dynamic.IsAllocated && dynamic.Count == 0 && dynamic.CapacityIncrement == 10);
	DynamicVectorClass<Point2D> lent(2, storage);
	Check("dynamic: the storage given", lent.Items == storage && !lent.IsAllocated && lent.Count == 0
		&& lent.CapacityIncrement == 10);
}

} // namespace

int main()
{
	TestTable();
	TestVectors();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
