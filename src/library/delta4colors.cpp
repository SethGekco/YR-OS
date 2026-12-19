// Library Delta 4 (Phobos 0.4): unlimited skirmish colours
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [General] SkirmishUnlimitedColors= (no): a player colour handed on (the
// spawner's, PlayerColorToColorScheme) is an index into [Colors], its
// scheme that entry's second (2 * index + 1, as gamemd's table has it for
// the eight it knows); -2 (random) and an index past the list keep
// gamemd's answer. Asked before Ares' customizable dropdown colours, which
// it disables. [AudioVisual] AnimRemapDefaultColorScheme= (none; a 0.4
// key first documented in 0.4.0.2's pages): the [Colors] entry, its
// shaded scheme as a house's, an AltPalette=yes animation without an
// owner is drawn in (Alt_Palette in delta4.cpp); without it gamemd's
// first scheme.

#include "library/delta4.h"

#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "library/library.h"

#include <string>

namespace Library {
namespace Delta4 {

namespace {

bool unlimited = false; // [General] SkirmishUnlimitedColors=
std::string animScheme;  // [AudioVisual] AnimRemapDefaultColorScheme=
int animIndex = -1;      // its scheme, once found

} // namespace

void Read_Color_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	unlimited = ini->ReadBool("General", "SkirmishUnlimitedColors", unlimited);
	char name[64];
	if (ini->ReadString("AudioVisual", "AnimRemapDefaultColorScheme", "", name, sizeof(name)) > 0) {
		animScheme = name;
		animIndex = -1;
	}
}

int Anim_Default_Scheme()
{
	if (!In_Series() || animScheme.empty()) {
		return -1;
	}
	// Looked up when first drawn ([Colors] may be read after [AudioVisual]),
	// again while not found.
	if (animIndex < 0) {
		animIndex = ColorScheme::FindIndex(animScheme.c_str(), 53); // a house's shades
	}
	return animIndex;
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
	animScheme.clear();
	animIndex = -1;
}

} // namespace Delta4
} // namespace Library
