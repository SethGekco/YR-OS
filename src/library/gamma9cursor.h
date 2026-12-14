#pragma once

// Library Gamma 9's cursor data (Ares 0.D), apart from gamma9.h as it
// needs DisplayClass.

#include "display/displayclass.h"

namespace Library {
namespace Gamma9 {

// The data of `cursor` where the series' named cursors change it: a
// [MouseCursors] entry over gamemd's cursor of that name (not Default),
// Ares' own and the new named cursors (FirstNamedCursor on), Gamma 2's
// EngineerDamageCursorId as EngineerDamage, Gamma 6's TogglePowerCursorId
// and TogglePowerNoCursorId as TogglePower and NoTogglePower (their
// [General] keys no longer read), and Gamma 1's weapon cursors by their
// Cursor= and NoCursor= names (NoCursor= not given: Disallowed). Null for
// another cursor or without the series.
DisplayClass::MouseCursor const * Cursor_Data(int cursor);

} // namespace Gamma9
} // namespace Library
