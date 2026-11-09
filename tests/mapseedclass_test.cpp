// VERIFIES 0x597F80 (MapSeedClass::GetUIString_Load), VERIFIES 0x597FA0
// (GetUIString_Save), VERIFIES 0x597FC0 (GetUIString_Delete) and VERIFIES
// 0x597FE0 (GetUIString_GameSaved): each asks the string table for its
// label, so each answers what LoadString answers for that label in the same
// table state (no table loaded here).
#include "mapseed/mapseedclass.h"

#include "text/stringtable.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	WideChar const * load = MapSeedClass::GetUIString_Load();
	WideChar const * save = MapSeedClass::GetUIString_Save();
	WideChar const * remove = MapSeedClass::GetUIString_Delete();
	WideChar const * saved = MapSeedClass::GetUIString_GameSaved();
	Check("every string is answered", load != nullptr && save != nullptr && remove != nullptr && saved != nullptr);
	Check("Load is GUI:LoadMapMenu", load == StringTable::LoadString("GUI:LoadMapMenu", nullptr, "", 0));
	Check("Save is GUI:SaveMapMenu", save == StringTable::LoadString("GUI:SaveMapMenu", nullptr, "", 0));
	Check("Delete is GUI:DeleteMapMenu", remove == StringTable::LoadString("GUI:DeleteMapMenu", nullptr, "", 0));
	Check("GameSaved is GUI:MapSaved", saved == StringTable::LoadString("GUI:MapSaved", nullptr, "", 0));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
