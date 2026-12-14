#pragma once
// Not game functions: library Gamma 6, Ares 0.6 (2014-04-03), 0.7
// (2014-07-03) and 0.8, series A6, from the releases' documentation each
// diffed against the one before (docs/LIBRARIES.md, "Gamma 6"). Gamma 6
// carries Gamma 5 to 1: `Gamma5::In_Series()` and the earlier ones hold
// for it, and what 0.6 to 0.8 changed asks for the series here.

class CCINIClass;
class INIClass;
class TechnoTypeClass;

namespace Library {
namespace Gamma6 {

// Whether a Gamma series of 6 or later is chosen.
bool In_Series();

// Read with the techno type and the rules' (a game mode's, a map's)
// [General], after Gamma 5's (Library's readers).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_General(CCINIClass * ini);

// Forgets what was read (Library::Clear).
void Reset();

} // namespace Gamma6
} // namespace Library
