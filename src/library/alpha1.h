#pragma once

// Not a game function: library Alpha 1, RockPatch 1.00 to 1.04c (series
// RP-1; docs/LIBRARIES.md). Written from RockPatch's own help pages.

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
};

extern GeneralSettings General;

// Reads the keys above from [General] (the defaults when absent).
void Read_General(CCINIClass * ini);

// Whether Yuri's side keeps its own side number for its archives: the
// library is chosen and LoadSpecialYuriUI is on.
bool Special_Yuri_UI();

// Back to the defaults (a new game, a test).
void Reset();

} // namespace Alpha1
} // namespace Library
