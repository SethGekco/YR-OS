#pragma once

// (?) Command button shape `index` (TabClass::CommandButtonShapes, a
// thiscall with the index in ECX) given up: freed (operator delete) when
// it is a block of its own (CommandButtonShapeOwned, then cleared), and
// its pointer cleared either way. Nothing calls it; TabClass::DisposeOfArt
// has the same body in line. Named by behavior.
void Free_Command_Button_Shape(int index);
