#pragma once

class TechnoClass;

// The radio-contact layer of a game object: which other objects it is talking
// to (docking, loading, ...). Names from YRpp's RadioClass.h.
// MERGE: RadioClass derives from MissionClass/ObjectClass/AbstractClass,
// which belong to the 0x401000-0x5fffff conversion; only the two words of
// the embedded VectorClass<TechnoClass*> RadioLinks (at +0xE0) that the
// converted methods read are declared.
class RadioClass
{
public:
	// Link `index`; the index is not checked. YRpp has this as an inline
	// helper of the same name.
	TechnoClass * GetNthLink(int index) const;

	// True when at least one link slot is occupied.
	bool HasAnyLink() const;

	TechnoClass ** RadioLinks_Items;  // +0xE4 VectorClass::Items
	int RadioLinks_Capacity;          // +0xE8 VectorClass::Capacity
};
