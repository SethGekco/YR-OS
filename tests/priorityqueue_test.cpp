// VERIFIES 0x5AD870 (PriorityQueueClass::SiftDown). Expected orders worked
// out by hand from the pseudocode (a 1-based min-heap on the float key).
#include "runtime/priorityqueue.h"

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

bool Keys_Are(PriorityQueueClass const & queue, float const * want)
{
	for (int i = 1; i <= queue.Count; ++i) {
		if (queue.Nodes[i]->Key != want[i - 1]) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	PriorityQueueNode nodes[6] = {{0, 9.0f}, {0, 1.0f}, {0, 3.0f}, {0, 4.0f}, {0, 2.0f}, {0, 0.0f}};
	PriorityQueueNode * slots[7] = {nullptr, &nodes[0], &nodes[1], &nodes[2], &nodes[3], &nodes[4], nullptr};
	PriorityQueueClass queue{5, 6, slots};

	queue.SiftDown(1);
	float const sunk[] = {1.0f, 2.0f, 3.0f, 4.0f, 9.0f};
	Check("root sinks to the bottom", Keys_Are(queue, sunk));
	Check("the moved node is the same object", queue.Nodes[5] == &nodes[0]);

	queue.SiftDown(1);
	Check("a heap stays as it is", Keys_Are(queue, sunk));

	// Only a left child.
	PriorityQueueNode two[2] = {{0, 5.0f}, {0, 3.0f}};
	PriorityQueueNode * pair[3] = {nullptr, &two[0], &two[1]};
	PriorityQueueClass small{2, 2, pair};
	small.SiftDown(1);
	float const swapped[] = {3.0f, 5.0f};
	Check("left child only", Keys_Are(small, swapped));

	// Equal keys do not move (the first test is "parent <= child").
	PriorityQueueNode same[3] = {{0, 2.0f}, {0, 2.0f}, {0, 2.0f}};
	PriorityQueueNode * sameSlots[4] = {nullptr, &same[0], &same[1], &same[2]};
	PriorityQueueClass flat{3, 3, sameSlots};
	flat.SiftDown(1);
	Check("equal keys stay", flat.Nodes[1] == &same[0] && flat.Nodes[2] == &same[1] && flat.Nodes[3] == &same[2]);

	// Sifting a node that is not the root.
	PriorityQueueNode deep[7] = {{0, 0.0f}, {0, 8.0f}, {0, 1.0f}, {0, 5.0f}, {0, 6.0f}, {0, 2.0f}, {0, 3.0f}};
	PriorityQueueNode * deepSlots[8] = {nullptr, &deep[0], &deep[1], &deep[2], &deep[3], &deep[4], &deep[5], &deep[6]};
	PriorityQueueClass tree{7, 7, deepSlots};
	tree.SiftDown(2);
	float const fixedSubtree[] = {0.0f, 5.0f, 1.0f, 8.0f, 6.0f, 2.0f, 3.0f};
	Check("subtree at 2", Keys_Are(tree, fixedSubtree));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
