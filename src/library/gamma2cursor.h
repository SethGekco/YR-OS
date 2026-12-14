#pragma once

// Library Gamma 2's cursor data (Ares 0.2), apart from gamma2.h as it
// needs DisplayClass.

#include "display/displayclass.h"

namespace Library {
namespace Gamma2 {

// "Animated Super Weapon Cursor" (Type 1): the paradrop's (47), the
// Chronosphere's (58) and the Iron Curtain's (57) cursors as gamemd's
// table has them with an interval of 4; from Gamma 12 ("Animated
// Cursors", Ares 3.0) Detonate (51) and IvanBomb (38) too; null for
// another cursor or without the series.
DisplayClass::MouseCursor const * Cursor_Data(int cursor);

// Multi Engineer (gamma2engineer.cpp): EngineerDamageCursorId's data, the
// rules' EngineerDamageCursor.* over the sabotage cursor's (30; "a
// previously unused detonator cursor", its frames not given: modelled);
// null for another cursor or without the series. Cursor_Data answers it.
DisplayClass::MouseCursor const * Engineer_Cursor_Data(int cursor);

} // namespace Gamma2
} // namespace Library
