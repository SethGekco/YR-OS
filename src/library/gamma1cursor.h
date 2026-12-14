#pragma once

// Library Gamma 1's cursor data (Ares 0.1), apart from gamma1.h as it
// needs DisplayClass.

#include "display/displayclass.h"

class INIClass;

namespace Library {
namespace Gamma1 {

// Action=Custom (gamma1supers.cpp): a weapon's Cursor.* for its action's
// cursor, its NoCursor.* for the "cannot" one above it; the game's cannot
// cursor (60) for the "cannot" one of a weapon that is not custom
// (SW.FireIntoShroud=no). Null for another cursor or without the series.
DisplayClass::MouseCursor const * Cursor_Data(int cursor);

// A cursor's keys <prefix>Frame=, Count=, Interval=, MiniFrame=,
// MiniCount= and HotSpot= over `cursor` (a key not given leaves its
// field), as Cursor.* are read; Gamma 2's EngineerDamageCursor.* too.
// Gamma 6 (0.8): first the one-line form, <prefix without its dot>=
// Frame,Count,Interval,MiniFrame,MiniCount,HotSpotX,HotSpotY (Cursor_Line:
// each value given in turn over its field, the hot spot as HotSpot='s
// words; a separate key given as well wins, modelled), for every cursor
// read so (a weapon's Cursor= and NoCursor=, which make its cursors
// custom as Gamma 2's Cursor.* do; EngineerDamageCursor=).
void Read_Cursor_Keys(INIClass * ini, char const * section, char const * prefix, DisplayClass::MouseCursor & cursor);
void Cursor_Line(char const * line, DisplayClass::MouseCursor & cursor);

} // namespace Gamma1
} // namespace Library
