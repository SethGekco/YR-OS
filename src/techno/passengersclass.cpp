#include "techno/passengersclass.h"

#include "object/objectclass.h"

// gamemd 0x473430 PassengersClass::RemoveFirstPassenger()
ObjectClass * PassengersClass::RemoveFirstPassenger()
{
	ObjectClass * const first = FirstPassenger;
	if (first == nullptr) {
		return nullptr;
	}
	FirstPassenger = first->NextObject;
	first->NextObject = nullptr;
	--NumPassengers;
	return first;
}

// gamemd 0x4734B0 PassengersClass::RemovePassenger(FootClass *)
void PassengersClass::RemovePassenger(ObjectClass * passenger)
{
	if (passenger == nullptr || FirstPassenger == nullptr) {
		return;
	}
	ObjectClass * previous = FirstPassenger;
	ObjectClass * current = previous->NextObject;
	if (previous == passenger) {
		FirstPassenger = current;
		--NumPassengers;
		return;
	}
	if (current == nullptr) {
		return;
	}
	// Walk until `current` is the passenger; give up at the chain's end.
	while (current != passenger) {
		ObjectClass * const next = current->NextObject;
		previous = current;
		if (next == nullptr) {
			return;
		}
		current = next;
	}
	// Quirk: unlike RemoveFirstPassenger, the removed passenger keeps its
	// NextObject link.
	previous->NextObject = previous->NextObject->NextObject;
	--NumPassengers;
}

// gamemd 0x473500 PassengersClass::IndexOf(FootClass *) const
int PassengersClass::IndexOf(ObjectClass const * candidate) const
{
	ObjectClass const * node = FirstPassenger;
	if (node == nullptr) {
		return 0;
	}
	int index = 0;
	for (;;) {
		++index;
		if (node == candidate) {
			return index;
		}
		ObjectClass const * const next = node->NextObject;
		if (next == nullptr) {
			// Quirk (disassembly 0x473513-0x473526): the original does not
			// advance here and loops forever, counting, when the candidate
			// is not in the chain. No caller passes an outsider; the hang
			// is replaced by "not found" (0), recorded in docs/PLAN.md.
			return 0;
		}
		// Only FootClass objects count: a passenger chain that runs into
		// something else ends the search.
		if ((next->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
			return 0;
		}
		node = next;
	}
}
