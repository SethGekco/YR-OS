// Library Delta 4 (Phobos 0.4): unlimited skirmish colours
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [General] SkirmishUnlimitedColors= (no): a player colour handed on (the
// spawner's, PlayerColorToColorScheme) is an index into [Colors], its
// scheme that entry's second (2 * index + 1, as gamemd's table has it for
// the eight it knows); -2 (random) and an index past the list keep
// gamemd's answer. Asked before Ares' customizable dropdown colours, which
// it disables.

#include "library/delta4.h"

#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "library/library.h"

namespace Library {
namespace Delta4 {

namespace {

bool unlimited = false; // [General] SkirmishUnlimitedColors=

} // namespace

void Read_Color_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	unlimited = ini->ReadBool("General", "SkirmishUnlimitedColors", unlimited);
}

bool Skirmish_Scheme(int color, int * scheme)
{
	if (!In_Series() || !unlimited || color < 0 || scheme == nullptr) {
		return false;
	}
	int const made = 2 * color + 1;
	if (made >= ColorScheme::Array.Count) {
		return false;
	}
	*scheme = made;
	return true;
}

void Reset_Colors()
{
	unlimited = false;
}

} // namespace Delta4
} // namespace Library
