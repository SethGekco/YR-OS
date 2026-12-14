// Library Gamma 7 (Ares 0.A): [Side] LoadingTheme=, the theme of a match
// for a country without its own [Country] LoadingTheme= (Gamma 6's
// Loading_Theme). The hook (Gamma 6's theme lookup) is checked here
// through Loading_Theme itself.

#include "w12n_common.h"

#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "theme/themeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

int main()
{
	static ThemeControl themes[3] = {};
	std::strcpy(themes[0].ID, "LOADING");
	std::strcpy(themes[1].ID, "G7SIDETHEME");
	std::strcpy(themes[2].ID, "G7LANDTHEME");
	ThemeControl * items[3] = {&themes[0], &themes[1], &themes[2]};
	ThemeControl ** const savedItems = ThemeClass::Instance.Themes.Items;
	int const savedCount = ThemeClass::Instance.Themes.Count;
	ThemeClass::Instance.Themes.Items = items;
	ThemeClass::Instance.Themes.Count = 3;
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	SideClass & side = *new SideClass("G7THEMESIDE");          // kept
	HouseTypeClass & land = *new HouseTypeClass("G7THEMELAND"); // kept
	HouseTypeClass & plain = *new HouseTypeClass("G7PLAINLAND"); // kept
	land.SideIndex = side.GetArrayIndex();
	plain.SideIndex = side.GetArrayIndex();
	NodeNameType me{};
	me.InitialCountry = plain.ArrayIndex;
	me.Country = plain.ArrayIndex;
	NodeNameType::Array.AddItem(&me);
	CCINIClass rules;
	rules.WriteString("G7THEMESIDE", "LoadingTheme", "G7SIDETHEME");
	rules.WriteString("G7THEMELAND", "LoadingTheme", "G7LANDTHEME");
	int const loading = ThemeClass::Instance.FindIndex("LOADING");
	session.GameMode = 5;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Read_General(&rules);
	Check("gamma6: no side theme, LOADING", Library::Gamma6::Loading_Theme(loading) == loading);

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Read_General(&rules);
	Check("gamma7: the side's", Library::Gamma6::Loading_Theme(loading) == 1);
	me.InitialCountry = land.ArrayIndex;
	me.Country = land.ArrayIndex;
	Check("gamma7: the country's own first", Library::Gamma6::Loading_Theme(loading) == 2);
	plain.SideIndex = -1;
	me.InitialCountry = plain.ArrayIndex;
	me.Country = plain.ArrayIndex;
	Check("gamma7: no side, LOADING", Library::Gamma6::Loading_Theme(loading) == loading);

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
