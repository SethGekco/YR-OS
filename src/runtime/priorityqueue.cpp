#include "runtime/priorityqueue.h"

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
