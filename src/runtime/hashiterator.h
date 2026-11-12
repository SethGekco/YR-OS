#pragma once

// A place in a HashTable (runtime/hashtable.h) while its entries are walked
// (YRpp HashTable.h), 0xC bytes: the bucket, the entry in it to look at
// next, and whether the walk has passed the last bucket. All zero to start.
struct HashIterator
{
	int BucketIndex = 0;       // +0x00
	int InBucketIndex = 0;     // +0x04
	bool OutOfBuckets = false; // +0x08
};
