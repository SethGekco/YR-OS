#pragma once

#include "runtime/vectorclass.h"

// (?) A vector of bits over a VectorClass<unsigned char> (its vtable
// 0x7F65F4) that keeps one bit out of the bytes: the bit at CachedIndex
// lives in CachedBit until another bit is asked for (Cache), when it is
// written back (BitArray::Set) and the new one read (BitArray::Get). 0x1C
// bytes. The functions at 0x74BCA0-0x74BF80 are its members; nothing in
// the executable calls or points at the five converted here (dead code,
// converted as written). Named by behavior.
class BitVectorClass
{
public:
	BitVectorClass() = default;

	// (?) A vector of `count` bits over `bytes` (0x74BBA0, no caller): the
	// bit count `count`, nothing cached, the byte vector made (count + 7)
	// / 8 bytes through its vtable (slot 2) over `bytes` (its own block
	// when null). Named by behavior.
	BitVectorClass(unsigned count, unsigned char * bytes);

	// (?) A copy of `other` (0x74BBF0, no caller): nothing cached, then
	// the other's cached bit and index taken, the bytes copied as
	// operator= copies them and the other's bit count, last. Named by
	// behavior.
	BitVectorClass(BitVectorClass const & other);

	// (?) A copy of `other` (0x74BCA0): the cached bit written back
	// (CachedIndex then -1); the other's cached bit and index taken; the
	// bytes copied (VectorClass's assignment in line: emptied through the
	// vtable, then a block of the other's capacity, nothing copied when
	// the block cannot be had); the other's bit count. Named by behavior.
	BitVectorClass & operator=(BitVectorClass const & other);

	// (?) Whether `other` holds the same bits (0x74BD50): this vector's
	// cache first moved to its own index (Cache(CachedIndex) in line: it is
	// written back and forgotten when the index is past BitCount); then
	// equal bit counts and equal bytes (VectorClass::operator==, slot 1).
	// The other's cached bit is not written back, so a bit it caches
	// compares as its bytes hold it. Named by behavior.
	bool operator==(BitVectorClass const & other);

	// (?) Makes the vector `count` bits long (0x74BDC0). The cached bit is
	// written back. For 0: the bit count 0 and the bytes emptied (slot 3),
	// true. Otherwise the bytes are made (count + 7) / 8 (slot 2, the
	// storage the vector's own), the bit count becomes `count` whether that
	// worked or not, and when it did every bit from the old count on is
	// cleared through the cache (the last one stays cached). Answers what
	// SetCapacity answered. Named by behavior.
	bool Resize(unsigned count);

	// (?) The cached bit written back, the bit count 0 and the bytes
	// emptied (slot 3) (0x74BEA0). Named by behavior.
	void Clear();

	// (?) Every byte of the storage (Capacity of them, none when it is
	// not positive) set to 0, the cache dropped (CachedIndex -1, the
	// cached bit not written back); the bit count kept (0x74BEE0, no
	// caller). Named by behavior.
	void Reset();

	// (?) As Reset, the bytes set to 0xFF (0x74BF10, no caller). Named by
	// behavior.
	void SetAll();

	// (?) Moves the cache to bit `index` (0x74BF40): an index at or past
	// the bit count (unsigned) means none (-1). When it differs from
	// CachedIndex the cached bit is written back (when there is one) and
	// the new one read (when there is one). Named by behavior.
	void Cache(unsigned index);

	unsigned BitCount = 0;            // +0x00
	bool CachedBit = false;           // +0x04
	int CachedIndex = -1;             // +0x08  -1: no bit cached
	VectorClass<unsigned char> Bytes; // +0x0C
};
