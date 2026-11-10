#pragma once

#include "object/objectclass.h"

class OverlayTypeClass;

// An overlay placed on a cell (YRpp OverlayClass.h): an ObjectClass
// followed by its type. The vtable (0x7EF3D4) has ObjectClass's 122
// slots; only the kind and the type are declared: its other methods
// (0x5FD000-0x5FE000) are not converted, so every slot it overrides in the
// executable still runs ObjectClass's body here.
class OverlayClass : public ObjectClass
{
public:
	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DC7-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long GetClassID(ClassID * id) const override;

	// gamemd 0x5FDF50 OverlayClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Overlay; }

	// Slot 12 (+0x30): the object's size, 0xB0 bytes.
	// gamemd 0x5FDF00 OverlayClass::Size() const
	int Size() const override { return 0xB0; }

	// Slot 34 (+0x88): the overlay type.
	ObjectTypeClass * GetType() const override;

	// Slot 69 (+0x114): an overlay is drawn by its cell; nothing here
	// (ret 8).
	// gamemd 0x5FDF60 OverlayClass::DrawIt(Point2D *, RectangleStruct *) const
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		(void)location;
		(void)bounds;
	}

	// The ore type (TiberiumClass ArrayIndex) whose images or slope images
	// include overlay type `overlayIndex`; -1 for no overlay or one that is
	// not Tiberium; 0 (after a debug log) for a Tiberium overlay no ore
	// type claims. A __fastcall free function in the executable (the index
	// in ECX); YRpp lists it here.
	static int GetTiberiumType(int overlayIndex);

	// (?) Where the picture of overlay type `overlayIndex` is drawn
	// relative to its cell's usual spot, in pixels: X always 0; Y -12 for
	// a Tiberium, Wall or Crate type and for the type whose own ArrayIndex
	// is 0x7E, one more up for a type on Railroad land and one more for
	// `overlayIndex` 0x7E. Written to `result`, which is also the answer
	// (CellClass 0x480110, not converted, is the only caller). The index
	// is not checked. A __fastcall free function in the executable (the
	// result in ECX, the index in EDX); named by behavior and kept here
	// beside GetTiberiumType.
	static Point2D * GetDrawOffset(Point2D * result, int overlayIndex);

	OverlayTypeClass * Type = nullptr; // +0xAC
};
