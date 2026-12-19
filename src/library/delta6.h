#pragma once

// Library Delta 6: Phobos 0.5 (2026, the release branch until its stable
// is published), series P6 (docs/LIBRARIES.md "Delta 6"). Delta 5's keys
// and fixes go on in it; where 0.5 changed one of them (a renamed or
// redefined key, a new default), the earlier series keeps its own and
// this one asks for the new. Read by gamemd's own files: forward
// declarations only (VC6).

class INIClass;

namespace Library {
namespace Delta6 {

// Delta_Series() is 6 or more.
bool In_Series();

// A key 0.5 renamed "for consistency" (its migration notes): the name to
// read in `section`. Before Delta 6 the old one. From Delta 6 the new one,
// unless only the old one is given there, which is still read and noted
// in debug.log (the new one wins when both are).
char const * Key(INIClass * ini, char const * section, char const * newer, char const * older);
// Whether `newer` is given in `section` and read (Delta 6 on): for the
// readers' checks of whether a section holds any of their keys.
bool Given(INIClass * ini, char const * section, char const * newer);

} // namespace Delta6
} // namespace Library
