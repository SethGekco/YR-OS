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

	// Moves the node at `index` down until both children have larger keys (?).
	void SiftDown(int index);
};
