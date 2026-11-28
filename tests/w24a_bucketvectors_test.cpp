// VERIFIES 0x58A630
// VERIFIES 0x58A840
//
// Wave 24a: the deleting destructors (slot 0) of the zone tables' bucket
// vectors, DynamicVectorClass<HashObject<unsigned, unsigned>> and
// DynamicVectorClass<HashObject<unsigned, SubzoneConnectionStruct>>.
// Expected values by hand from the disassembly: one vector's destructor
// frees an owned block and leaves Items null, the owned flag and the
// capacity clear; a borrowed block is kept (Items unchanged); the array
// path (`delete[]`, flag 3) does that for each vector of the block.
#include "map/mapclass.h"
#include "runtime/hashtable.h"

#include <cstdio>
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

template<class V>
void TestOne(char const * name)
{
	using Bucket = DynamicVectorClass<HashObject<unsigned, V>>;
	char line[96];

	// Owned: freed.
	alignas(Bucket) unsigned char storage[sizeof(Bucket)];
	Bucket * const owned = new (storage) Bucket();
	owned->SetCapacity(4, nullptr);
	bool const had = owned->Items != nullptr && owned->IsAllocated && owned->Capacity == 4;
	owned->~Bucket();
	std::snprintf(line, sizeof(line), "%s: an owned block freed, the capacity and flag clear", name);
	Check(line, had && owned->Items == nullptr && !owned->IsAllocated && owned->Capacity == 0);

	// Borrowed: kept.
	HashObject<unsigned, V> items[2] = {};
	Bucket * const borrowed = new (storage) Bucket();
	borrowed->SetCapacity(2, items);
	borrowed->~Bucket();
	std::snprintf(line, sizeof(line), "%s: a borrowed block kept", name);
	Check(line, borrowed->Items == items && !borrowed->IsAllocated && borrowed->Capacity == 0);

	// The array path: each bucket's block freed with the array.
	Bucket * const buckets = new Bucket[3];
	buckets[0].SetCapacity(4, nullptr);
	buckets[2].SetCapacity(8, nullptr);
	delete[] buckets;
}

} // namespace

int main()
{
	TestOne<unsigned>("HashObject<unsigned, unsigned>");
	TestOne<SubzoneConnectionStruct>("HashObject<unsigned, SubzoneConnectionStruct>");
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w24a_bucketvectors: all passed\n");
	return 0;
}
