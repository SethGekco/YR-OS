// BitVectorClass's two fills between the functions (wave 25b): Reset
// 0x74BEE0 (every byte 0) and SetAll 0x74BF10 (every byte 0xFF), each
// dropping the cache without writing the cached bit back and keeping the
// bit count. The bytes are lent by the test (SetCapacity with a block).
// The two constructors no caller reaches: (count, bytes) 0x74BBA0 (the
// bit count, then a capacity of whole bytes over the block, or a block
// of its own without one) and the copy 0x74BBF0 (the cache taken as it
// is, the bytes copied into a block of its own, the bit count last).
// Expected values by hand from the disassembly.
// VERIFIES 0x74BEE0
// VERIFIES 0x74BF10
// VERIFIES 0x74BBA0
// VERIFIES 0x74BBF0
#include "runtime/bitvectorclass.h"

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

void TestReset()
{
	unsigned char bytes[4] = {0x12, 0x34, 0x56, 0x78};
	BitVectorClass vector;
	vector.Bytes.SetCapacity(3, bytes);
	vector.BitCount = 20;
	vector.Cache(1);
	vector.CachedBit = true;
	vector.Reset();
	Check("reset: the three bytes 0, the fourth untouched", bytes[0] == 0 && bytes[1] == 0 && bytes[2] == 0
		&& bytes[3] == 0x78);
	Check("reset: the cache dropped, the bit not written back", vector.CachedIndex == -1 && vector.CachedBit);
	Check("reset: the bit count and capacity kept", vector.BitCount == 20 && vector.Bytes.Capacity == 3);

	vector.Cache(9);
	vector.CachedBit = false;
	vector.SetAll();
	Check("set all: the three bytes 0xFF, the fourth untouched", bytes[0] == 0xFF && bytes[1] == 0xFF
		&& bytes[2] == 0xFF && bytes[3] == 0x78);
	Check("set all: the cache dropped, the bit not written back", vector.CachedIndex == -1 && !vector.CachedBit
		&& vector.BitCount == 20);

	// No storage: nothing written, the cache still dropped.
	BitVectorClass empty;
	empty.CachedIndex = 4;
	empty.Reset();
	Check("reset without storage: the cache dropped", empty.CachedIndex == -1 && empty.Bytes.Items == nullptr);
	empty.CachedIndex = 4;
	empty.SetAll();
	Check("set all without storage: the cache dropped", empty.CachedIndex == -1);
	vector.Bytes.SetCapacity(0, nullptr);
}

void TestConstructors()
{
	unsigned char bytes[4] = {0x12, 0x34, 0x56, 0x78};
	{
		BitVectorClass lent(17, bytes);
		Check("(count, bytes): the bit count, three whole bytes over the block", lent.BitCount == 17
			&& lent.Bytes.Capacity == 3 && lent.Bytes.Items == bytes && !lent.Bytes.IsAllocated);
		Check("(count, bytes): no bit cached", lent.CachedIndex == -1 && !lent.CachedBit);
		lent.CachedIndex = 5;
		lent.CachedBit = true;

		BitVectorClass copy(lent);
		Check("copy: the bit count and the cache as they are", copy.BitCount == 17 && copy.CachedIndex == 5
			&& copy.CachedBit);
		Check("copy: the bytes in a block of its own", copy.Bytes.Capacity == 3 && copy.Bytes.Items != bytes
			&& copy.Bytes.IsAllocated && copy.Bytes.Items[0] == 0x12 && copy.Bytes.Items[1] == 0x34
			&& copy.Bytes.Items[2] == 0x56);
		Check("copy: the original's bytes untouched", bytes[0] == 0x12 && bytes[3] == 0x78);
		copy.CachedIndex = -1;
		lent.CachedIndex = -1;
		lent.Bytes.SetCapacity(0, nullptr);
	}
	{
		BitVectorClass own(9, nullptr);
		Check("(count, no bytes): two bytes of its own", own.BitCount == 9 && own.Bytes.Capacity == 2
			&& own.Bytes.Items != nullptr && own.Bytes.IsAllocated);
		BitVectorClass none(0, nullptr);
		Check("(0, no bytes): no storage", none.BitCount == 0 && none.Bytes.Capacity == 0);
	}
}

} // namespace

int main()
{
	TestReset();
	TestConstructors();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w25u_bitvector_test: all passed\n");
	return 0;
}
