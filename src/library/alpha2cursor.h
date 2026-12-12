#pragma once

// Library Alpha 2's cursor data (RockPatch 1.05), apart from alpha2.h as
// it needs DisplayClass.

#include "display/displayclass.h"

namespace Library {
namespace Alpha2 {

// The cursor's data where the series changes it, null for the
// executable's own entry: a custom cursor's ([MousePointers]), and the
// paradrop's (cursor 47, both paradrop actions) with an interval of 4.
// 1.05: "The ParaDrop mouse cursor now animates"; the help's example of a
// new paradrop pointer, NewPara=259,10,4,516,-1, is the executable's
// entry with that interval (the interval of its other animated
// superweapon cursors).
DisplayClass::MouseCursor const * Cursor_Data(int cursor);

} // namespace Alpha2
} // namespace Library
