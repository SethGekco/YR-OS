// The bit vector with a one-bit cache over the bytes (BitVectorClass (?),
// dead code at 0x74BCA0-0x74BF80, wave 25a): moving the cache (the old bit
// written back, the new one read, none past the bit count), clearing,
// resizing (the new bits cleared through the cache, the last one left
// cached), copying and comparing. The bytes are lent by the test
// (SetCapacity with a block) or copied from a lent block, so every bit
// read is one the test wrote. Expected values by hand from the
// disassembly (the bit of index i is byte i / 8, bit i % 8).
// VERIFIES 0x74BCA0
// VERIFIES 0x74BD50
// VERIFIES 0x74BDC0
// VERIFIES 0x74BEA0
// VERIFIES 0x74BF40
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

// A vector over `count` lent bytes holding `bits` bits.
void Lend(BitVectorClass & vector, unsigned char * bytes, int count, unsigned bits)
{
	vector.Bytes.SetCapacity(count, bytes);
	vector.BitCount = bits;
}

void TestCache()
{
	unsigned char bytes[2] = {0x05, 0x80}; // bits 0, 2 and 15
	BitVectorClass vector;
	Check("made: no bits, nothing cached", vector.BitCount == 0 && vector.CachedIndex == -1 && !vector.CachedBit
		&& vector.Bytes.Capacity == 0);
	Lend(vector, bytes, 2, 16);

	vector.Cache(2);
	Check("cache 2: read, set", vector.CachedIndex == 2 && vector.CachedBit && bytes[0] == 0x05);
	vector.CachedBit = false;
	vector.Cache(2);
	Check("cache 2 again: nothing written or read", vector.CachedIndex == 2 && !vector.CachedBit && bytes[0] == 0x05);
	vector.Cache(15);
	Check("cache 15: bit 2 written back clear, 15 read set", bytes[0] == 0x01 && vector.CachedIndex == 15
		&& vector.CachedBit);
	vector.Cache(16);
	Check("cache 16, the bit count: bit 15 written back, none cached", bytes[1] == 0x80 && vector.CachedIndex == -1
		&& vector.CachedBit);
	vector.Cache(0xFFFFFFFFu);
	Check("cache -1 with none cached: nothing", vector.CachedIndex == -1 && vector.CachedBit && bytes[0] == 0x01
		&& bytes[1] == 0x80);
	vector.Cache(1);
	Check("cache 1 with none cached: nothing written, bit 1 read clear", vector.CachedIndex == 1 && !vector.CachedBit
		&& bytes[0] == 0x01 && bytes[1] == 0x80);

	// Clear: the cached bit written back first; the lent block stays in
	// Items with capacity 0 (VectorClass's Clear).
	vector.CachedBit = true;
	vector.Clear();
	Check("clear: bit 1 written back set", bytes[0] == 0x03 && bytes[1] == 0x80);
	Check("clear: no bits, none cached, the bytes emptied", vector.BitCount == 0 && vector.CachedIndex == -1
		&& vector.Bytes.Capacity == 0 && !vector.Bytes.IsAllocated);
}

void TestResize()
{
	// Growing: the cached bit 2 written back clear into the lent bytes,
	// the bytes copied into a block of their own of (20 + 7) / 8 = 3, bits
	// 4 to 18 cleared there and bit 19 left cached (clear) over a byte
	// that still has it set.
	unsigned char lent[3] = {0xFF, 0xFF, 0xFF};
	BitVectorClass vector;
	Lend(vector, lent, 3, 4);
	vector.CachedIndex = 2;
	vector.CachedBit = false;
	Check("grow: true", vector.Resize(20));
	Check("grow: bit 2 written back into the lent bytes", lent[0] == 0xFB && lent[1] == 0xFF && lent[2] == 0xFF);
	Check("grow: 20 bits in 3 bytes of its own", vector.BitCount == 20 && vector.Bytes.Capacity == 3
		&& vector.Bytes.IsAllocated && vector.Bytes.Items != lent);
	Check("grow: bits 4 to 18 cleared, 0 to 3 kept", vector.Bytes.Items[0] == 0x0B && vector.Bytes.Items[1] == 0x00
		&& vector.Bytes.Items[2] == 0xF8);
	Check("grow: bit 19 cached clear", vector.CachedIndex == 19 && !vector.CachedBit);
	vector.Cache(20);
	Check("grow: bit 19 written back", vector.Bytes.Items[2] == 0xF0 && vector.CachedIndex == -1);

	// Shrinking: nothing cached, the block cut to (5 + 7) / 8 = 1 byte, no
	// bit touched.
	Check("shrink: true", vector.Resize(5));
	Check("shrink: 5 bits in 1 byte, nothing cached", vector.BitCount == 5 && vector.Bytes.Capacity == 1
		&& vector.Bytes.Items[0] == 0x0B && vector.CachedIndex == -1);

	// The same byte count with more bits: the bytes copied again (new
	// block), bits 5 to 7 cleared through the cache, 7 left cached.
	vector.Bytes.Items[0] = 0xFF;
	Check("grow within the byte: true", vector.Resize(8));
	Check("grow within the byte: 5 and 6 cleared, 7 cached", vector.BitCount == 8 && vector.Bytes.Capacity == 1
		&& vector.Bytes.Items[0] == 0x9F && vector.CachedIndex == 7 && !vector.CachedBit);

	// 0: the cached bit written back, no bits, the bytes freed.
	unsigned char * const before = vector.Bytes.Items;
	before[0] = 0x80;
	vector.CachedBit = true;
	Check("zero: true", vector.Resize(0));
	Check("zero: no bits, none cached, the bytes freed", vector.BitCount == 0 && vector.CachedIndex == -1
		&& vector.Bytes.Capacity == 0 && !vector.Bytes.IsAllocated && vector.Bytes.Items == nullptr);
}

void TestCompare()
{
	unsigned char a[2] = {0x0F, 0x00};
	unsigned char b[2] = {0x0F, 0x00};
	BitVectorClass left;
	BitVectorClass right;
	Lend(left, a, 2, 8);
	Lend(right, b, 2, 8);
	Check("same bits: equal", left == right);
	right.BitCount = 7;
	Check("other bit counts: not equal", !(left == right));
	right.BitCount = 8;
	b[1] = 0x02;
	Check("another byte (past the bits too): not equal", !(left == right));

	// A cache past the bit count is written back first (bit 9: byte 1).
	left.CachedIndex = 9;
	left.CachedBit = true;
	Check("a cache past the count written back first: equal", left == right);
	Check("... and forgotten", left.CachedIndex == -1 && a[1] == 0x02);

	// A cache within the count stays (bit 0 cached clear, its byte set).
	left.CachedIndex = 0;
	left.CachedBit = false;
	Check("a cache within the count kept: equal by the bytes", left == right);
	Check("... not written back", left.CachedIndex == 0 && a[0] == 0x0F);

	// The other's cache is not looked at.
	right.CachedIndex = 1;
	right.CachedBit = false;
	Check("the other's cache not written back", left == right && b[0] == 0x0F && right.CachedIndex == 1);
}

void TestAssign()
{
	unsigned char mine[1] = {0x00};
	unsigned char theirs[2] = {0xA5, 0x5A};
	BitVectorClass target;
	BitVectorClass source;
	Lend(target, mine, 1, 8);
	Lend(source, theirs, 2, 12);
	target.CachedIndex = 3;
	target.CachedBit = true;
	source.CachedIndex = 5;
	source.CachedBit = false;
	BitVectorClass & answer = (target = source);
	Check("assign: answers the target", &answer == &target);
	Check("assign: the target's bit 3 written back first", mine[0] == 0x08);
	Check("assign: the source's cache and count taken", target.CachedIndex == 5 && !target.CachedBit
		&& target.BitCount == 12);
	Check("assign: the bytes copied into a block of their own", target.Bytes.Capacity == 2
		&& target.Bytes.IsAllocated && target.Bytes.Items != theirs && target.Bytes.Items[0] == 0xA5
		&& target.Bytes.Items[1] == 0x5A);
	Check("assign: the source untouched", source.CachedIndex == 5 && theirs[0] == 0xA5 && theirs[1] == 0x5A);

	// An empty source: no bytes.
	BitVectorClass empty;
	target = empty;
	Check("assign an empty one: no bytes, nothing cached", target.Bytes.Capacity == 0 && target.Bytes.Items == nullptr
		&& !target.Bytes.IsAllocated && target.BitCount == 0 && target.CachedIndex == -1);
}

} // namespace

int main()
{
	TestCache();
	TestResize();
	TestCompare();
	TestAssign();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
