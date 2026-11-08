#include "theme/themeclass.h"

#include "text/stricmp.h"

namespace {

// The texts the executable carries at 0x844770 and 0x817694.
char const NoThemeText[] = "No theme";
char const NoneText[] = "none";

} // namespace

// gamemd 0x720940 ThemeClass::GetName(unsigned index) const
char const * ThemeClass::GetName(unsigned index) const
{
	if (index < static_cast<unsigned>(Themes_Count)) {
		return Themes_Items[index]->ID;
	}
	return NoThemeText;
}

// gamemd 0x721270 ThemeClass::GetID(int index) const
char const * ThemeClass::GetID(int index) const
{
	if (index >= 0 && index < Themes_Count) {
		return Themes_Items[index]->ID;
	}
	return NoneText;
}

// gamemd 0x7209B0 ThemeClass::GetUIName(unsigned index) const
WideChar const * ThemeClass::GetUIName(unsigned index) const
{
	if (index < static_cast<unsigned>(Themes_Count)) {
		return Themes_Items[index]->UIName;
	}
	return nullptr;
}

// gamemd 0x720E50 ThemeClass::GetLength(unsigned index) const
int ThemeClass::GetLength(unsigned index) const
{
	if (index < static_cast<unsigned>(Themes_Count)) {
		// The float truncated toward zero (the _ftol at 0x7C5F00).
		return static_cast<int>(Themes_Items[index]->Length);
	}
	return 0;
}

// gamemd 0x721210 ThemeClass::FindIndex(char const * id) const
int ThemeClass::FindIndex(char const * id) const
{
	if (id != nullptr && id[0] != 0) {
		for (int i = 0; i < Themes_Count; ++i) {
			if (Game_stricmp(Themes_Items[i]->ID, id) == 0) {
				return i;
			}
		}
	}
	return -1;
}
