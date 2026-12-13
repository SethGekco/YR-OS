#pragma once

// Library Gamma 1's cursor data (Ares 0.1), apart from gamma1.h as it
// needs DisplayClass.

#include "display/displayclass.h"

namespace Library {
namespace Gamma1 {

// Action=Custom (gamma1supers.cpp): a weapon's Cursor.* for its action's
// cursor, its NoCursor.* for the "cannot" one above it; the game's cannot
// cursor (60) for the "cannot" one of a weapon that is not custom
// (SW.FireIntoShroud=no). Null for another cursor or without the series.
DisplayClass::MouseCursor const * Cursor_Data(int cursor);

} // namespace Gamma1
} // namespace Library
