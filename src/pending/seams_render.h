#pragma once

// Not game functions: the render range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "core/basicstructures.h"
#include "runtime/structures.h"

class BuildingClass;
class CellClass;
class DisplayClass;
class FactoryClass;
class HouseClass;
class ObjectClass;
class TechnoClass;

namespace Seam {

// (?) The cell's two radar colours, of its left and its right half,
// written to `left` and `right`. Caller: RadarClass::sub_654EA0
// (0x654EA0).
void CellClass_GetRadarColors(CellClass * self, ColorStruct * left, ColorStruct * right);

// (?) The factory's SpecialItem (+0x68), a four-byte getter. Caller:
// SelectClass::Action (0x6AAD00).
int FactoryClass_GetSpecialItem(FactoryClass const * self);

// (?) The house starts placing `object`, the finished building of the
// factory building `factory` (sets the display's placement state). Caller:
// SelectClass::Action (0x6AAD00).
bool HouseClass_sub_4FB840(HouseClass * self, BuildingClass * factory, TechnoClass * object);

// (?) The selected object best placed to act on `cell` (or, without a
// cell, on `target`), a __fastcall free function. Caller:
// RTacticalClass::Action (0x6539D0).
ObjectClass * sub_5353D0(CellStruct const * cell, ObjectClass * target);

// (0x639DA0, the planning mode's answer for the selection, was a seam
// here; converted in wave 15b as Planning::SelectionMode.)

// Slot 46 of the map object (YRpp ConvertAction), called directly; the
// member since wave 15b (DisplayClass::ConvertAction). Caller:
// RTacticalClass::Action (0x6539D0).
bool DisplayClass_ConvertAction(DisplayClass * self, CellStruct const * cell, bool shrouded, ObjectClass * object,
	int action, bool unknown);

// Slot 48 of the map object (YRpp LeftMouseButtonUp), called directly; the
// member since wave 15b (DisplayClass::LeftMouseButtonUp). Caller:
// RTacticalClass::Action (0x6539D0).
void DisplayClass_LeftMouseButtonUp(DisplayClass * self, CoordStruct const * coords, CellStruct const * cell,
	ObjectClass * object, int action, unsigned unknown);

} // namespace Seam
