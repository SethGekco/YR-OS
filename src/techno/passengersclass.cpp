#include "techno/passengersclass.h"

#include "foot/footclass.h"
#include "runtime/fpu.h"
#include "types/technotypeclass.h"

namespace {

// A link of the chain read back as the FootClass the game stores there: the
// executable copies the pointer unchanged.
FootClass * AsFoot(ObjectClass * object)
{
	return static_cast<FootClass *>(object);
}

bool IsFoot(ObjectClass const * object)
{
	return (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
}

} // namespace

// gamemd 0x4733A0 PassengersClass::AddPassenger(FootClass*)
void PassengersClass::AddPassenger(FootClass * passenger)
{
	if (passenger == nullptr) {
		return;
	}
	passenger->Limbo(); // through the vtable (slot 53)
	// The passenger may bring a chain of its own: the old chain is hung
	// behind its last foot link. A chain that runs into a non-foot object is
	// dropped (the passenger is relinked alone), quirk kept.
	ObjectClass * tail = passenger->NextObject;
	bool hung = false;
	if (tail != nullptr && IsFoot(tail)) {
		for (;;) {
			ObjectClass * const next = tail->NextObject;
			if (next == nullptr) {
				tail->NextObject = FirstPassenger;
				hung = true;
				break;
			}
			if (!IsFoot(next)) {
				break;
			}
			tail = next;
		}
	}
	if (!hung) {
		passenger->NextObject = FirstPassenger;
	}
	FirstPassenger = passenger;
	// Recounted from the head up to the first non-foot link.
	NumPassengers = 0;
	for (ObjectClass * node = passenger;;) {
		++NumPassengers;
		node = node->NextObject;
		if (node == nullptr || !IsFoot(node)) {
			return;
		}
	}
}

// gamemd 0x473430 PassengersClass::RemoveFirstPassenger()
FootClass * PassengersClass::RemoveFirstPassenger()
{
	FootClass * const first = FirstPassenger;
	if (first == nullptr) {
		return nullptr;
	}
	FirstPassenger = AsFoot(first->NextObject);
	first->NextObject = nullptr;
	--NumPassengers;
	return first;
}

// gamemd 0x4734B0 PassengersClass::RemovePassenger(FootClass *)
void PassengersClass::RemovePassenger(FootClass * passenger)
{
	if (passenger == nullptr || FirstPassenger == nullptr) {
		return;
	}
	ObjectClass * previous = FirstPassenger;
	ObjectClass * current = previous->NextObject;
	if (previous == passenger) {
		FirstPassenger = AsFoot(current);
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
int PassengersClass::IndexOf(FootClass const * candidate) const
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
		if (!IsFoot(next)) {
			return 0;
		}
		node = next;
	}
}

// gamemd 0x473460 PassengersClass::GetTotalSize()
int PassengersClass::GetTotalSize() const
{
	// From the disassembly (the pseudocode loses the x87 work): the total
	// is kept as an int; each step loads it (fild), adds the type's Size
	// (a double) and converts back with the truncating helper 0x7C5F00.
	int total = 0;
	ObjectClass const * passenger = FirstPassenger;
	for (int i = 0; i < NumPassengers && passenger != nullptr; ++i) {
		TechnoTypeClass const * const type = passenger->GetTechnoType(); // slot 33
		total = FPU::Ftol(static_cast<double>(total) + type->Size);
		passenger = passenger->NextObject;
	}
	return total;
}
