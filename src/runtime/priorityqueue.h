#pragma once

// An element of the game's binary heap (YRpp PriorityQueueClass). Only the
// sort key is known from the converted function (?).
struct PriorityQueueNode
{
	int Unknown00; // +0x00
	float Key;     // +0x04 the heap is ordered ascending on this
};

// A min-heap of node pointers, 1-based: Nodes[1] is the top. The template
// in YRpp holds T**; the executable's instantiation keys on a float at +4.
class PriorityQueueClass
{
public:
	int Count;                  // +0x00
	int Capacity;               // +0x04
	PriorityQueueNode ** Nodes; // +0x08
	// YRpp's names for the next two. The executable's inserts (the one
	// inlined at 0x74E6B0) raise the first to the highest node address
	// stored so far and lower the second to the lowest, compared unsigned.
	PriorityQueueNode * LMost = nullptr;  // +0x0C
	PriorityQueueNode * RMost = nullptr;  // +0x10

	// The slot block is freed (operator delete; the nodes it points at are
	// not). `delete queue` is the executable's deleting form: the block,
	// then the queue. A queue whose block it does not own (a test's array)
	// has Nodes cleared before it goes.
	~PriorityQueueClass();

	// Moves the node at `index` down until both children have larger keys (?).
	void SiftDown(int index);

	// Takes the top node off: null for an empty heap; else the last node
	// takes the top's place (its old slot cleared, Count one less) and
	// sinks to where neither child has a smaller key. The sinking is
	// SiftDown's but for a NaN key: the top stays where SiftDown would
	// take its left child. Inlined by several callers.
	PriorityQueueNode * Pop();

	// Nulls the entries 0 to Count and sets Count to 0; LMost and RMost
	// stay. Inlined by several callers.
	void Clear();

	// Not a function of the executable: the insert its callers inline
	// (0x74E6B0, 0x74EF10, ...). 1-based positions compared unsigned, the
	// smaller key nearer the top, an equal key not passed; a heap at its
	// capacity takes no more (Count + 1 must stay below Capacity).
	// LMost becomes the highest node address handed in so far and RMost
	// the lowest, compared unsigned.
	void Insert(PriorityQueueNode * node);
};
