#pragma once

#include "object/objectclass.h"

class OverlayTypeClass;

// An overlay placed on a cell (YRpp OverlayClass.h): an ObjectClass
// followed by its type. The vtable (0x7EF3D4) has ObjectClass's 122
// slots; only the kind and the type are declared, and the class stays
// abstract (ObjectClass's Limbo pure) until its methods (0x5FD000-0x5FE000)
// are converted.
class OverlayClass : public ObjectClass
{
public:
	// gamemd 0x5FDF50 OverlayClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Overlay; }

	// The ore type (TiberiumClass ArrayIndex) whose images or slope images
	// include overlay type `overlayIndex`; -1 for no overlay or one that is
	// not Tiberium; 0 (after a debug log) for a Tiberium overlay no ore
	// type claims. A __fastcall free function in the executable (the index
	// in ECX); YRpp lists it here.
	static int GetTiberiumType(int overlayIndex);

	OverlayTypeClass * Type = nullptr; // +0xAC
};
