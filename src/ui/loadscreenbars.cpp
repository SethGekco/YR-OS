#include "ui/loadscreenbars.h"

#include "library/alpha8.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "ui/pcx.h"

namespace {

// 0x844B24: pointers to the thirty names (0x835A38 .. 0x835C7C), ten for
// each side.
char const * const BarNames[3][10] = {
	{"mpascrnlbar01.pcx", "mpascrnlbar02.pcx", "mpascrnlbar03.pcx", "mpascrnlbar04.pcx", "mpascrnlbar05.pcx",
		"mpascrnlbar06.pcx", "mpascrnlbar07.pcx", "mpascrnlbar08.pcx", "mpascrnlbar09.pcx", "mpascrnlbar10.pcx"},
	{"mpsscrnlbar01.pcx", "mpsscrnlbar02.pcx", "mpsscrnlbar03.pcx", "mpsscrnlbar04.pcx", "mpsscrnlbar05.pcx",
		"mpsscrnlbar06.pcx", "mpsscrnlbar07.pcx", "mpsscrnlbar08.pcx", "mpsscrnlbar09.pcx", "mpsscrnlbar10.pcx"},
	{"mpyscrnlbar01.pcx", "mpyscrnlbar02.pcx", "mpyscrnlbar03.pcx", "mpyscrnlbar04.pcx", "mpyscrnlbar05.pcx",
		"mpyscrnlbar06.pcx", "mpyscrnlbar07.pcx", "mpyscrnlbar08.pcx", "mpyscrnlbar09.pcx", "mpyscrnlbar10.pcx"},
};

} // namespace

// gamemd 0x5CA110 LoadScreen::Bar_Picture(int) (?)
BSurface * LoadScreen::Bar_Picture(int bar)
{
	// Thirty compares and calls in the executable, one for each side and
	// bar; anything else falls through to null.
	int const side = ScenarioClass::Instance->PlayerSideIndex; // 0xA8B230, +0x34B8
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 the fourth side's UI (1.10): MP04SCRN01.PCX to
		// MP04SCRN10.PCX.
		if (Library::Alpha8::Fourth_Ui(side)) {
			return Library::Alpha8::Fourth_Bar(side, bar);
		}
		// LIBRARY Gamma6 [Side] MultiplayerScore.Bars= (Ares 0.7); a
		// file not there, gamemd's.
		if (BSurface * const own = Library::Gamma6::Score_Bar(side, bar)) {
			return own;
		}
	}
	if (side < 0 || side > 2 || bar < 0 || bar > 9) {
		return nullptr;
	}
	return PCX::Instance.GetSurface(BarNames[side][bar], nullptr); // 0x6BA140
}
