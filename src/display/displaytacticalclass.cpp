// The battlefield's gadget (display/displaytacticalclass.h), wave 17a.

#include "display/displaytacticalclass.h"

#include "display/displayclass.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

// gamemd 0x4A86E0 DisplayTacticalClass::Instance initializer (?)
// gamemd 0x4A8710 DisplayTacticalClass::Instance exit routine (?)
DisplayTacticalClass DisplayTacticalClass::Instance; // 0x8A06F8

DisplayTacticalClass::DisplayTacticalClass()
	: GadgetClass(0, 0, 0, 0, 0x7F, true)
{
}

// gamemd 0x4AEBB0 DisplayTacticalClass::~DisplayTacticalClass()
DisplayTacticalClass::~DisplayTacticalClass() = default;

// gamemd 0x4AAC10 DisplayTacticalClass::Action(unsigned int, unsigned int *, KeyModifier)
bool DisplayTacticalClass::Action(unsigned flags, unsigned * key, KeyModifier modifier)
{
	(void)modifier;
	ObjectClass * object = nullptr; // zeroed first
	Point2D point{0, 0};
	if ((flags & 0x55) != 0) {
		// The position the input manager kept with the last mouse key.
		point.X = InputManagerClass::Instance->field_0; // 0x87F770; +0x00
		point.Y = InputManagerClass::Instance->field_4; // +0x04
	} else {
		WWMouseClass::Instance->GetX(); // 0x887640; slot 11, the answer dropped
		WWMouseClass::Instance->GetY(); // slot 12, the answer dropped
		WWMouseClass::Instance->GetCoords(&point); // slot 13
	}
	// 0x6D2280 on the tactical view (0x887324); its answer is not read.
	// The executable calls it without a null check: without a view it
	// reads the null view's bounds (a fault).
	bool ask = true;
	if constexpr (Fixes::Enabled) {
		// FIX DisplayTacticalNoView: the executable asks a null tactical
		// view for the click's coordinates (a fault); this skips the
		// question (its answer is not read).
		ask = TacticalClass::Instance != nullptr;
	}
	if (ask) {
		CoordStruct unused;
		TacticalClass::Instance->ClientToCoords(&unused, point);
	}
	point.X -= DSurface::ViewBounds.X; // 0x886FA0
	point.Y -= DSurface::ViewBounds.Y; // 0x886FA4
	CellStruct cell;
	CoordStruct coords;
	bool fogged;
	bool shrouded; // the original writes it over the flags argument's byte
	DisplayClass & map = DisplayClass::Instance;
	map.ProcessClickCoords(&point, &cell, &coords, &object, &fogged, &shrouded); // 0x692300 on 0x87F7E8
	if (cell.X != map.CurrentFoundation_CenterCell.X || cell.Y != map.CurrentFoundation_CenterCell.Y) { // 0x88095C
		CellStruct result; // the original's is the ClientToCoords buffer
		map.SetCursorPos(&result, &cell); // 0x4A91B0 on 0x87F7E8
	}
	return GadgetClass::Action(0, key, KeyModifier{}); // 0x4E1530
}
