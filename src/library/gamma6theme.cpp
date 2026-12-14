#include "library/gamma6.h"

#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stricmp.h"
#include "theme/themeclass.h"

#include <string>
#include <unordered_map>

// Not game functions: library Gamma 6, Ares 0.7's loading themes
// ([Country] LoadingTheme=, new/sidescountries/uicountry; a mission map's
// [Basic] LoadingTheme=, ui-features/campaignloadscreen); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

std::unordered_map<int, std::string> CountryThemes; // by HouseTypeClass index
bool MapThemeGiven = false;
std::string MapTheme;

// A theme's index; none: -1, no music.
int Theme_Index(std::string const & name)
{
	if (Game_stricmp(name.c_str(), "none") == 0) {
		return -1;
	}
	return ThemeClass::Instance.FindIndex(name.c_str());
}

} // namespace

void Read_Country_Themes(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		CountryThemes.clear();
	}
	char value[0x20];
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) {
		HouseTypeClass const * const country = HouseTypeClass::Array.Items[i];
		if (country != nullptr && ini->ReadString(country->ID, "LoadingTheme", "", value, sizeof(value)) != 0) {
			CountryThemes[i] = value;
		}
	}
	// Gamma 7 (Ares 0.A): [Side] LoadingTheme=.
	Gamma7::Read_Side_Themes(ini);
}

void Read_Map_Theme(INIClass * map)
{
	MapThemeGiven = false;
	MapTheme.clear();
	// Gamma 7 (Ares 0.A): the map's [House] Degrades.
	Gamma7::Read_Map_Degrades(map);
	if (!In_Series() || map == nullptr) {
		return;
	}
	char value[0x20];
	if (map->ReadString("Basic", "LoadingTheme", "", value, sizeof(value)) != 0) {
		MapThemeGiven = true;
		MapTheme = value;
	}
}

int Loading_Theme(int fallback)
{
	if (!In_Series()) {
		return fallback;
	}
	if (SessionClass::Instance.GameMode == 0) {
		// A mission: its map's.
		return MapThemeGiven ? Theme_Index(MapTheme) : fallback;
	}
	// A match: the local player's country's.
	if (NodeNameType::Array.Count == 0 || NodeNameType::Array.Items[0] == nullptr) {
		return fallback;
	}
	int const country = NodeNameType::Array.Items[0]->GetCountry();
	auto const found = CountryThemes.find(country);
	if (found != CountryThemes.end()) {
		return Theme_Index(found->second);
	}
	// Gamma 7 (Ares 0.A): else its side's [Side] LoadingTheme=.
	char const * const side = Gamma7::Side_Theme(country);
	return side != nullptr ? Theme_Index(side) : fallback;
}

void Reset_Theme()
{
	CountryThemes.clear();
	MapThemeGiven = false;
	MapTheme.clear();
}

} // namespace Gamma6
} // namespace Library
