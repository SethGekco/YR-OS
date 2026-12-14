// Library Gamma 6 (Ares 0.7): the loading theme. A mission plays its
// map's [Basic] LoadingTheme=, a match the local player's [Country]
// LoadingTheme=; none: no music; not given: gamemd's LOADING. The hooks
// (ScenarioClass::StartScenario's theme and its reading of the map) are
// checked by the code review.

#include "w12n_common.h"

#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "theme/themeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

int main()
{
	static ThemeControl themes[3] = {};
	std::strcpy(themes[0].ID, "LOADING");
	std::strcpy(themes[1].ID, "G6MAPTHEME");
	std::strcpy(themes[2].ID, "G6LANDTHEME");
	ThemeControl * items[3] = {&themes[0], &themes[1], &themes[2]};
	ThemeControl ** const savedItems = ThemeClass::Instance.Themes.Items;
	int const savedCount = ThemeClass::Instance.Themes.Count;
	ThemeClass::Instance.Themes.Items = items;
	ThemeClass::Instance.Themes.Count = 3;
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	HouseTypeClass & land = *new HouseTypeClass("G6THEMELAND"); // kept
	HouseTypeClass & quiet = *new HouseTypeClass("G6QUIETLAND"); // kept
	NodeNameType me{};
	me.InitialCountry = land.ArrayIndex;
	me.Country = land.ArrayIndex;
	NodeNameType::Array.AddItem(&me);
	CCINIClass rules;
	rules.WriteString("G6THEMELAND", "LoadingTheme", "G6LANDTHEME");
	rules.WriteString("G6QUIETLAND", "LoadingTheme", "none");
	CCINIClass map;
	map.WriteString("Basic", "LoadingTheme", "G6MAPTHEME");
	CCINIClass silent;
	silent.WriteString("Basic", "LoadingTheme", "none");
	CCINIClass plain;
	int const loading = ThemeClass::Instance.FindIndex("LOADING");

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Library::Read_General(&rules);
	Library::Gamma6::Read_Map_Theme(&map);
	session.GameMode = 0;
	Check("gamma5: LOADING", Library::Gamma6::Loading_Theme(loading) == loading);
	Library::Select(Library::Id::Gamma6);
	Library::Read_General(&rules);
	Library::Gamma6::Read_Map_Theme(&map);
	Check("gamma6: a mission, its map's", Library::Gamma6::Loading_Theme(loading) == 1);
	Library::Gamma6::Read_Map_Theme(&silent);
	Check("gamma6: none, no music", Library::Gamma6::Loading_Theme(loading) == -1);
	Library::Gamma6::Read_Map_Theme(&plain);
	Check("gamma6: not given, LOADING", Library::Gamma6::Loading_Theme(loading) == loading);
	session.GameMode = 5;
	Check("gamma6: a match, the player's country's", Library::Gamma6::Loading_Theme(loading) == 2);
	me.InitialCountry = quiet.ArrayIndex;
	me.Country = quiet.ArrayIndex;
	Check("gamma6: a country's none, no music", Library::Gamma6::Loading_Theme(loading) == -1);
	me.InitialCountry = 0;
	me.Country = 0;
	Check("gamma6: a country without one, LOADING", land.ArrayIndex == 0 || quiet.ArrayIndex == 0
		|| Library::Gamma6::Loading_Theme(loading) == loading);
	Library::Clear();
	NodeNameType::Array.RemoveItem(NodeNameType::Array.FindItemIndex(&me));
	session.GameMode = savedMode;
	ThemeClass::Instance.Themes.Items = savedItems;
	ThemeClass::Instance.Themes.Count = savedCount;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
