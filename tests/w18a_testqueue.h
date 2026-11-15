#pragma once

// Not a game type: a PriorityQueueClass over a test's own slot array.
// PriorityQueueClass's destructor (the body of 0x5AC340, wave 18a) frees
// the slot block; this one clears Nodes first, so a queue on the stack or
// in a fixture leaves the array alone. Initialised like the queue itself
// (`TestQueue queue{}`, `TestQueue queue{{count, capacity, slots}}`).

#include "runtime/priorityqueue.h"

struct TestQueue : PriorityQueueClass
{
	~TestQueue() { Nodes = nullptr; }
};
