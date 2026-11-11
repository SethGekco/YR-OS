#pragma once

#include "runtime/vectorclass.h"

// The game's bucketed hash table (names from YRpp HashTable.h). The map's
// path-finding code is its only converted user so far: it hashes by hand
// (MapClass::ZoneConnectionBucket) and reads and fills the buckets in line,
// so only the layout is declared here.

// One entry of a bucket: `Key` first, then the value. Two entries are equal
// when their keys are: the executable's vector members for both
// instantiations (FindItemIndex 0x58A230, 0x58A3A0, 0x58A7E0, 0x58AA20,
// operator== 0x58A110, 0x58A260) compare the key alone.
template<class K, class V>
struct HashObject
{
	K Key;   // +0x00
	V Value; // +0x04 (for a 4-byte key)
};

template<class K, class V>
inline bool operator==(HashObject<K, V> const & left, HashObject<K, V> const & right)
{
	return left.Key == right.Key;
}

// 0x10 bytes.
template<class K, class V>
struct HashTable
{
	DynamicVectorClass<HashObject<K, V>> * Buckets = nullptr; // +0x00  BucketCount of them
	unsigned (*BucketHashFunction)(K const &) = nullptr;      // +0x04
	int BucketCount = 0;                                      // +0x08
	int BucketGrowthStep = 0;                                 // +0x0C
};
