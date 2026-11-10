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
