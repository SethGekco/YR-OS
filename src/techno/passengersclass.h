#pragma once

class ObjectClass;

// The passengers of a transport (YRpp TechnoClass.h, class PassengersClass):
// a count and a chain of FootClass objects linked through their NextObject.
// The passengers are typed ObjectClass until FootClass exists (MERGE).
class PassengersClass
{
public:
	// Unlinks and returns the first passenger, or null when empty.
	ObjectClass * RemoveFirstPassenger();

	// Unlinks `passenger` wherever it is in the chain; nothing happens when
	// it is not there (or null).
	void RemovePassenger(ObjectClass * passenger);

	// The 1-based position of `candidate` in the chain, 0 when the chain is
	// empty or a non-foot object is met first. See the definition for the
	// case of a candidate that is not in the chain.
	int IndexOf(ObjectClass const * candidate) const;

	int NumPassengers = 0;                   // +0x00
	ObjectClass * FirstPassenger = nullptr;  // +0x04
};
