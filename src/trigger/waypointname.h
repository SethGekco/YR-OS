#pragma once

// Waypoint numbers as the map file writes them: letters, A to Z for 0 to
// 25, then two letters (AA = 26). Neither function belongs to a class in
// the executable (both are __fastcall with the argument in ECX, next to
// WaypointPathClass's code); the trigger and team-type readers and writers
// call them.
namespace Waypoint {

// (?) The letters of waypoint `index` in a buffer of the executable's own
// (0xB72654, rewritten by every call): empty for -1, one letter below 26
// ("%c" of 'A' + index), else index / 26 + '@' and index % 26 + 'A'
// ("%c%c", wsprintfA). Named by behavior.
char const * Name(int index);

// (?) The waypoint the letters `name` stand for: -1 when the first is
// not a letter (isalpha), the first letter's place in the alphabet when
// the second is not one, else 26 times (that place plus one) plus the
// second's. Letters of either case count (toupper). Named by behavior.
int Index(char const * name);

} // namespace Waypoint
