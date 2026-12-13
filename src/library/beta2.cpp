#include "library/beta2.h"

#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/alpha7.h"
#include "library/library.h"
#include "runtime/color.h"

#include <cstdio>

// Not game functions: library Beta 2 (NPatch SE); beta2.h.

namespace Library {
namespace Beta2 {

namespace {

bool DropDownColors = false;
bool NewMainMenu = true;

// The scheme of [Colors] MPC01 to MPC16 (`entry` 1 to 16), as gamemd makes
// a [Colors] entry's for houses (53 shades), or -1.
int Entry_Scheme(int entry)
{
	char name[8];
	std::snprintf(name, sizeof(name), "MPC%02d", entry);
	return ColorScheme::FindIndex(name, 53);
}

} // namespace

bool In_Series()
{
	return Beta_Series() >= 2;
}

void Read_General(CCINIClass * ini)
{
	DropDownColors = ini->ReadBool("UISettings", "UseDropDownColors", DropDownColors);
	NewMainMenu = ini->ReadBool("UISettings", "UseNewMainMenu", NewMainMenu);
	if (Use_Drop_Down_Colors()) {
		Drop_Down_Colors();
	}
}

bool Use_Drop_Down_Colors()
{
	return In_Series() && DropDownColors;
}

void Drop_Down_Colors()
{
	Alpha7::Clear_Extra_Colors();
	bool inRow = true;
	for (int entry = 1; entry <= 16; ++entry) {
		int const scheme = Entry_Scheme(entry);
		if (scheme == -1) {
			if (entry >= 10) {
				inRow = false;
			}
			continue;
		}
		if (entry >= 10 && !inRow) {
			continue;
		}
		ColorStruct const & base = ColorScheme::Array.Items[scheme]->BaseColor;
		HsvColor const hsv{base.R, base.G, base.B};
		ColorStruct rgb;
		hsv.ToRgb(&rgb);
		int const value = rgb.R | (rgb.G << 8) | (rgb.B << 16);
		if (entry <= 8) {
			Alpha1::Put_Menu_Color(entry - 1, value);
		} else {
			Alpha7::Put_Menu_Color(entry, value);
		}
	}
}

bool Drop_Down_Scheme(int color, int * scheme)
{
	int const index = color == -2 ? 8 : color;
	if (!Use_Drop_Down_Colors() || index < 0 || index >= 16) {
		return false;
	}
	int const found = Entry_Scheme(index + 1);
	if (found == -1) {
		return false;
	}
	*scheme = found;
	return true;
}

bool Use_New_Main_Menu()
{
	return In_Series() && NewMainMenu;
}

void Reset()
{
	DropDownColors = false;
	NewMainMenu = true;
	Reset_Crews();
	Reset_Power();
	Reset_Beams();
	Reset_Bays();
}

} // namespace Beta2
} // namespace Library
