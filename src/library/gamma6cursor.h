#pragma once

// Library Gamma 6's cursor data (Ares 0.8's Toggle Power), apart from
// gamma6.h as it needs DisplayClass.

#include "display/displayclass.h"

namespace Library {
namespace Gamma6 {

// TogglePowerCursor= and TogglePowerNoCursor= (gamma6power.cpp): the
// cursors for the toggle actions (0x21 may toggle, 0x22 may not) with
// TogglePowerAllowed=yes (Gamma 2's Cursor_Data asks); null otherwise.
DisplayClass::MouseCursor const * Toggle_Cursor_Data(int cursor);

} // namespace Gamma6
} // namespace Library
