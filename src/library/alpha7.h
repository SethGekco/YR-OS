#pragma once

// Library Alpha 7: RockPatch CE ("Celebration Edition", internally 1.09,
// builds #0030 to #0055) and its CE74 branch (#0100 to #0106, the "74 unit
// bug" fixed, no tag changes), RP-7, as its help pages (RockPatch_CE_Help)
// describe it. Every change of Alpha 6 stays but the keys CE renamed and
// the one it dropped; docs/LIBRARIES.md lists what each reproduces and how.
// Not game functions.

class INIClass;

namespace Library {
namespace Alpha7 {

// True in series 7 and on, where CE's names replace the older ones
// (Important_Changes.htm, "Celebration Edition"): each reader asks Key
// for the name to read, `old` before CE and `renamed` from it on. Only the
// name in force is read (as 1.08's renames).
bool Renamed();
char const * Key(char const * old, char const * renamed);

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Alpha7
} // namespace Library
