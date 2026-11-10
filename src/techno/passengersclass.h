#pragma once

class FootClass;

// The passengers of a transport (YRpp TechnoClass.h, class PassengersClass):
// a count and a chain of FootClass objects linked through their NextObject.
class PassengersClass
{
public:
	// Pushes `passenger` (with the foot objects already chained behind it)
	// in front of the chain after taking it off the map, and recounts the
	// chain up to its first non-foot link.
	void AddPassenger(FootClass * passenger);

	// The first passenger, null when empty.
	// gamemd 0x473450 PassengersClass::GetFirstPassenger() const
	FootClass * GetFirstPassenger() const { return FirstPassenger; }

	// Unlinks and returns the first passenger, or null when empty.
	FootClass * RemoveFirstPassenger();

	// Unlinks `passenger` wherever it is in the chain; nothing happens when
	// it is not there (or null).
	void RemovePassenger(FootClass * passenger);

	// The 1-based position of `candidate` in the chain, 0 when the chain is
	// empty or a non-foot object is met first. See the definition for the
	// case of a candidate that is not in the chain.
	int IndexOf(FootClass const * candidate) const;

	// The room the passengers take: their types' Size added up along the
	// chain, NumPassengers links at most. The sum is truncated to a whole
	// number after every passenger, so fractional sizes do not add up.
	int GetTotalSize() const;

	int NumPassengers = 0;                 // +0x00
	FootClass * FirstPassenger = nullptr;  // +0x04
};
