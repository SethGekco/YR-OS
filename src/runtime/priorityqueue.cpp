#include "runtime/priorityqueue.h"

#include <cstdint>
#include <new>

// gamemd 0x5AD870 PriorityQueueClass::SiftDown(int) (?)
void PriorityQueueClass::SiftDown(int index)
{
	PriorityQueueNode ** const nodes = Nodes;
	int const count = Count;

	// Pick the smaller child, if any is smaller than the node itself. The
	// first comparison is written as "not (parent <= left)" in the original,
	// which also picks the left child when a key is NaN; it is kept as is.
	int left = index * 2;
	int right = index * 2 + 1;
	int smallest = index;
	if (!(count < left) && !(nodes[index]->Key <= nodes[left]->Key)) {
		smallest = left;
	}
	if (right <= count && nodes[right]->Key < nodes[smallest]->Key) {
		smallest = right;
	}
	if (smallest == index) {
		return;
	}

	int current = index;
	int child;
	do {
		child = smallest;
		PriorityQueueNode * const swapped = nodes[current];
		nodes[current] = nodes[child];
		nodes[child] = swapped;

		left = child * 2;
		right = child * 2 + 1;
		smallest = child;
		if (left <= count && nodes[left]->Key < nodes[child]->Key) {
			smallest = left;
		}
		if (right <= count && nodes[right]->Key < nodes[smallest]->Key) {
			smallest = right;
		}
		current = child;
	} while (smallest != child);
}

// gamemd 0x5AC960 PriorityQueueClass::Pop() (?)
PriorityQueueNode * PriorityQueueClass::Pop()
{
	if (Count == 0) {
		return nullptr;
	}
	PriorityQueueNode * const top = Nodes[1];
	Nodes[1] = Nodes[Count];
	Nodes[Count] = nullptr;
	--Count;
	int const count = Count;
	// The smaller of the top and its left child (the top for equal keys
	// and for a NaN), then of that and the right child (the same).
	int smallest = 1;
	if (count >= 2 && Nodes[1]->Key > Nodes[2]->Key) {
		smallest = 2;
	}
	if (count >= 3 && Nodes[smallest]->Key > Nodes[3]->Key) {
		smallest = 3;
	} else if (smallest == 1) {
		return top;
	}
	int current = 1;
	int child;
	do {
		child = smallest;
		PriorityQueueNode * const swapped = Nodes[current];
		Nodes[current] = Nodes[child];
		Nodes[child] = swapped;
		int const left = child * 2;
		int const right = child * 2 + 1;
		smallest = child;
		if (left <= Count && Nodes[child]->Key > Nodes[left]->Key) {
			smallest = left;
		}
		if (right <= Count && Nodes[smallest]->Key > Nodes[right]->Key) {
			smallest = right;
		}
		current = child;
	} while (smallest != child);
	return top;
}

// gamemd 0x5AC340 PriorityQueueClass::~PriorityQueueClass() (deleting)
// (the entry the callers reach with 1: this body, then the queue freed
// when the flag's low bit is set, which `delete` does here)
PriorityQueueClass::~PriorityQueueClass()
{
	::operator delete(Nodes); // +0x08, 0x7C8B3D
}

// gamemd 0x74F620 PriorityQueueClass::Clear() (?)
void PriorityQueueClass::Clear()
{
	for (int i = 0; i <= Count; ++i) {
		Nodes[i] = nullptr;
	}
	Count = 0;
}

void PriorityQueueClass::Insert(PriorityQueueNode * node)
{
	unsigned position = static_cast<unsigned>(Count) + 1;
	if (position >= static_cast<unsigned>(Capacity)) {
		return;
	}
	while (position > 1) {
		unsigned const parent = position >> 1;
		// fcomp; test ah, 0x41: the node stops below a parent whose key is
		// not larger (a NaN either way stops it).
		if (!(Nodes[parent]->Key > node->Key)) {
			break;
		}
		Nodes[position] = Nodes[parent];
		position = parent;
	}
	Nodes[position] = node;
	++Count;
	if (reinterpret_cast<std::uintptr_t>(LMost) < reinterpret_cast<std::uintptr_t>(node)) {
		LMost = node;
	}
	if (reinterpret_cast<std::uintptr_t>(node) < reinterpret_cast<std::uintptr_t>(RMost)) {
		RMost = node;
	}
}
