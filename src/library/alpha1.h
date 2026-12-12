#pragma once

// Not a game function: library Alpha 1, RockPatch 1.00 to 1.04c (series
// RP-1; docs/LIBRARIES.md). Written from RockPatch's own help pages.

class AnimTypeClass;
class CCINIClass;

namespace Library {
namespace Alpha1 {

// What the library reads from [General].
struct GeneralSettings
{
	// LoadSpecialYuriUI= (1.01): Yuri's side loads its own sidebar
	// archives (SIDEC03.MIX) where the executable gives it the Soviets'
	// (SIDEC02.MIX). The help: the archive must exist to play as Yuri,
	// and holds Yuri's own sidebar files (BKGDLGY.SHP, BKGDMDY.SHP,
	// BKGDSMY.SHP, RADARY.SHP, UIBKGDY.PAL, RADARYURI.PAL), the names the
	// executable already loads for Yuri.
	bool LoadSpecialYuriUI = false;

	// Spyplane= and SpyplanesNum= (1.04; the spelling of this series,
	// SpyPlane and SpyPlanesNum from 1.05): the spy plane superweapon's
	// aircraft type (the executable's SPYP) and how many come (-1, the
	// default: the executable's one for each entry of the Allied paradrop
	// list).
	char Spyplane[32] = "SPYP";
	int SpyplanesNum = -1;
};

extern GeneralSettings General;

// Reads the keys above from [General] (the defaults when absent), and
// the lists [NewInfDeaths] and [NewInfMutations] (a list whose section is
// absent stays as it was). After the rules' [Animations].
void Read_General(CCINIClass * ini);

// [NewInfDeaths] and [NewInfMutations] (1.00): `n=<animation>` lines, the
// animations declared in [Animations]. A warhead's InfDeath 100 + n plays
// [NewInfDeaths] n as the soldier's death, as InfDeath 3 plays
// InfantryExplode (the soldier goes). InfDeath 10 + n, n from 1 to 89
// (11 to 99), makes [NewInfMutations] n the mutant, as InfDeath 9 makes
// InfantryMutate (the animation's MakeInfantry picks the AnimToInfantry
// entry it becomes). InfDeath 10 stays InfantryBrute (1.01b). Null for
// none: the library not chosen, another number, or no such entry.
AnimTypeClass * New_Infantry_Death(int infDeath);
AnimTypeClass * New_Infantry_Mutation(int infDeath);

// Whether Yuri's side keeps its own side number for its archives: the
// library is chosen and LoadSpecialYuriUI is on.
bool Special_Yuri_UI();

// The command line (1.04): `-LOG` (any letter case, anywhere in an
// argument, as the game reads its later switches) writes the game's debug
// prints to DEBUG.txt in the game folder, made new each run; the release
// executable prints nothing. A log a tool already installed
// (Debug::LogSink, OPENYR_LOG) is left.
void Start_Up(int argc, char const * const * argv);

// Whether this library's DEBUG.txt is being written.
bool Logging();

// Back to the defaults (a new game, a test); the log closed.
void Reset();

} // namespace Alpha1
} // namespace Library
