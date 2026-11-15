#pragma once

#include "ui/gadgetclass.h"

// The battlefield's gadget: the first on the map's button list, the one
// that takes the clicks on the tactical view (RTTI DisplayClass::
// TacticalClass, vtable 0x7E608C; named here after RadarClass's
// RTacticalClass, since `TacticalClass` is the tactical view's class).
// Every slot but the destructor and Action is GadgetClass's.
class DisplayTacticalClass : public GadgetClass
{
public:
	// What the static initializer 0x4A86E0 builds: GadgetClass(0, 0, 0,
	// 0, 0x7F, true) (sticky: the left press and release join the flags,
	// already in 0x7F).
	DisplayTacticalClass();

	// Slot 0 (the deleting destructor 0x4AEBB0): GadgetClass's.
	~DisplayTacticalClass() override;

	// Slot 31 (+0x7C): a click on the battlefield. The mouse position (the
	// input manager's kept one for flags 0x55; else the mouse's, read
	// through slots 11 and 12, whose answers are dropped, then slot 13)
	// goes through TacticalClass::ClientToCoords (the answer is not read),
	// then, less the view's corner, through the map's ProcessClickCoords;
	// a cell other than the foundation's centre (DisplayClass +0x1174)
	// moves the placement there (SetCursorPos). Ends with
	// GadgetClass::Action(0, key, 0), whose answer is the answer. `flags`
	// is overwritten by ProcessClickCoords's shroud byte (not read after)
	// and `modifier` is not read.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	// The one object (0x8A06F8).
	static DisplayTacticalClass Instance;
};
