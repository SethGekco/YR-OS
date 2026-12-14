// Library Gamma 7 (Ares 0.A): [Side] LoadingTheme=
// (new/sidescountries/uiside, "Loading Theme"), the theme a country
// without its own [Country] LoadingTheme= plays (Gamma 6); gamma7.h.

#include "library/gamma7.h"

#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "side/sideclass.h"

#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_map<int, std::string> SideThemes; // by SideClass index

} // namespace

void Read_Side_Themes(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		SideThemes.clear();
	}
	char value[0x20];
	for (int i = 0; i < SideClass::Array.Count; ++i) {
		SideClass const * const side = SideClass::Array.Items[i];
		if (side != nullptr && ini->ReadString(side->ID, "LoadingTheme", "", value, sizeof(value)) != 0) {
			SideThemes[i] = value;
		}
	}
}

char const * Side_Theme(int country)
{
	if (!In_Series() || SideThemes.empty() || country < 0 || country >= HouseTypeClass::Array.Count
		|| HouseTypeClass::Array.Items[country] == nullptr) {
		return nullptr;
	}
	auto const found = SideThemes.find(HouseTypeClass::Array.Items[country]->SideIndex);
	return found != SideThemes.end() ? found->second.c_str() : nullptr;
}

void Reset_Side_Themes()
{
	SideThemes.clear();
}

} // namespace Gamma7
} // namespace Library
