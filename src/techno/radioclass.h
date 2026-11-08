#pragma once

class TechnoClass;

// The radio-contact layer of a game object: which other objects it is talking
// to (docking, loading, ...). Names from YRpp's RadioClass.h. Converted from
// gamemd 0x65AD30 / 0x65AD50 / 0x65AD90 / 0x65ADC0 / 0x65ADF0 / 0x65AE30.
// MERGE: RadioClass derives from MissionClass/ObjectClass/AbstractClass,
// which belong to the 0x401000-0x5fffff conversion; only the two words of
// the embedded VectorClass<TechnoClass*> RadioLinks (at +0xE0) that the
// converted methods read are declared. SetLinkCount (0x65AE60) waits for
// VectorClass::SetCapacity.
class RadioClass
{
public:
	// Link `index`; the index is not checked. YRpp has this as an inline
	// helper of the same name.
	TechnoClass * GetNthLink(int index) const;

	// True when at least one link slot is occupied.
	bool HasAnyLink() const;

	// Whether `techno` occupies a slot. Null is never contained.
	bool ContainsLink(TechnoClass const * techno) const;

	// The slot `techno` occupies, or -1 (also for null).
	int FindLinkIndex(TechnoClass const * techno) const;

	// Whether a slot is empty.
	bool HasFreeLink() const;

	// Whether a slot is empty or already holds `techno`.
	bool HasFreeLink(TechnoClass const * techno) const;

	TechnoClass ** RadioLinks_Items;  // +0xE4 VectorClass::Items
	int RadioLinks_Capacity;          // +0xE8 VectorClass::Capacity
};
