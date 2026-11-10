#include "spotlight/spotlightclass.h"

DynamicVectorClass<SpotlightClass *> SpotlightClass::Array;

// gamemd 0x5FF250 SpotlightClass::SpotlightClass(CoordStruct, int)
SpotlightClass::SpotlightClass(CoordStruct coords, int size)
{
	Coords = coords;
	MovementRadius = 0;
	DisableFlags = 0;
	Size = size;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x5FF2D0 SpotlightClass::~SpotlightClass()
SpotlightClass::~SpotlightClass()
{
	// The removal is inlined (FindItemIndex through the vtable).
	int const index = Array.FindItemIndex(this);
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (int k = index; k < Array.Count; ++k) {
			Array.Items[k] = Array.Items[k + 1];
		}
	}
}

// gamemd 0x5FF320 SpotlightClass::Update()
void SpotlightClass::Update()
{
	MovementRadius += 8;
	if (MovementRadius >= 80) {
		// The destructor is inlined in the original, followed by the
		// release of the storage.
		delete this;
	}
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to SpotlightClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x5FFFC0 DynamicVectorClass<SpotlightClass *>::Clear()
template void DynamicVectorClass<SpotlightClass *>::Clear();
