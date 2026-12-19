#pragma once

#include "platform/systemcall.h"
#include <cstdint>

// (?) The sound system's doubly linked ring: a node of 12 bytes at the
// start of everything it lists (events, event descriptions, queued
// requests), and a list head of the same shape. YRpp declares the three
// words as VocClassHeader { Next, Prev, Magic } without the functions; the
// names here are chosen by behavior. The third word tells a head from a
// node: a head holds its own address there, a node a sort key (0 unless
// the list is kept ordered), so walking a ring stops at the entry whose
// third word is its own address. Converted from the fastcall helpers at
// 0x4072C0-0x407480.
struct AudioListNode
{
	// Makes this a list head with nothing in it: all three words point at
	// itself.
	void InitHead();

	// Makes this a node that is in no list: both links point at itself,
	// the key is 0.
	void InitNode();

	// Adds `node` at the end of the ring this entry heads (before this
	// entry).
	void OPENYR_FASTCALL AddTail(AudioListNode * node);

	// Adds `node` at the front (after this entry).
	void OPENYR_FASTCALL AddHead(AudioListNode * node);

	// Adds `node` before the first entry whose key is not below `node`'s
	// (a signed comparison), at the end when there is none, and answers
	// how many entries were passed over (the executable leaves that count
	// in EAX; whether a caller reads it is not known).
	int OPENYR_FASTCALL AddSorted(AudioListNode * node);

	// Takes this node out of its ring and leaves it linked to itself.
	void Remove();

	// (?) As AddSorted the other way round: `node` (in EDX) goes before
	// the first entry whose key is not above its own (signed), at the end
	// when there is none (a null link or the head ends the walk). Nothing
	// calls it (0x407330). Named by behavior.
	void OPENYR_FASTCALL AddSortedDescending(AudioListNode * node);

	// (?) Every entry of the ring this entry heads moved, in order, to
	// just before `node` (in EDX; at the end of the ring `node` heads),
	// this head left empty (InitHead); nothing for an empty ring. Nothing
	// calls it (0x407380). Named by behavior.
	void OPENYR_FASTCALL MoveAllBefore(AudioListNode * node);

	// (?) Entry `index` (in EDX, from 0) of the ring this entry heads, null
	// when the ring has no such entry (the walk stops at this head, so a
	// negative index is null too). Nothing calls it (0x407400). Named by
	// behavior.
	AudioListNode * OPENYR_FASTCALL GetAt(int index);

	// How many entries the ring has, this head not counted.
	int Count() const;

	// The first entry of the ring this entry heads, null when the ring is
	// empty (the next entry is a head) or `list` itself is null. The
	// executable has this body three times (0x4073C0 and 0x4073E0 with
	// the null test, 0x407470 without it).
	static AudioListNode * First(AudioListNode * list);

	// (?) The entry after `node`, null when that is the head or `node` is
	// null: the same instructions as First (0x4073E0).
	static AudioListNode * Next_(AudioListNode * node);

	// (?) A walk's next step: the entry after `*cursor` (Next_) becomes
	// the cursor, unless the cursor is null already; the answer is the
	// cursor. Three walks of the sound system carry this body (0x4035D0,
	// 0x402C20, 0x4031F0).
	static AudioListNode * Step(AudioListNode ** cursor);

	// As First, without the null test of the list (0x407470).
	AudioListNode * GetFirst();

	// The last entry of the ring this entry heads, null when the ring is
	// empty.
	AudioListNode * GetLast();

	// (?) The entry after this one in its ring, the head passed over: the
	// next one, or (when that is a head) the one after it; null when that
	// is a head too (an empty ring). The next word is read without a null
	// check. Nothing calls it (0x407490). Named by behavior.
	AudioListNode * NextWrapped();

	// (?) As NextWrapped toward the front: the entry before this one, the
	// head passed over (0x4074B0). Nothing calls it. Named by behavior.
	AudioListNode * PrevWrapped();

	AudioListNode * Next = nullptr; // +0x00
	AudioListNode * Prev = nullptr; // +0x04
	// +0x08: a head's own address, a node's sort key. One word in the
	// executable; pointer-sized here so that a head can hold its address.
	std::uintptr_t Key = 0;
};

// (?) A fixed pool of equally sized blocks (the events come out of one):
// one allocation holding a free list. Named by behavior. In the
// executable the pool is an 8-byte header followed by `count` items of
// `size` + 8 bytes, each item's first word linking the free ones and the
// caller's block starting 8 bytes in; here header and item prefix are 16
// bytes and the item size is rounded up to 16, so that a block is
// aligned for any host type.
struct AudioPoolTag
{
	// A pool of `count` blocks of `size` bytes, all free; null when the
	// memory cannot be had. A count of 0, which makes the executable link
	// four billion items past its 8-byte allocation, gives a pool with
	// nothing in it.
	static AudioPoolTag * Create(unsigned count, unsigned size);

	// Frees the pool (the blocks handed out go with it).
	static void Destroy(AudioPoolTag * pool);

	// A free block, null when none is left. The block is not cleared.
	void * Take();

	// Gives `block` (from Take) back; it is the next one Take hands out.
	void Give(void * block);

	// (?) How many blocks are free (the free list walked). Nothing calls
	// it (0x407540). Named by behavior.
	int FreeCount() const;

	struct Item
	{
		Item * Next; // +0x00
	};

	Item * Free = nullptr; // +0x00  the first free item
};
