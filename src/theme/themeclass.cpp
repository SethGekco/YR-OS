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

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

// gamemd 0x721140 ThemeClass::IsAvailable(int)
bool ThemeClass::IsAvailable(int index) const
{
	// The two special indices (-2 and -3) are always available; the compare
	// against the count is unsigned, so any other negative index is not.
	if (index == -3 || index == -2) {
		return true;
	}
	if (static_cast<unsigned>(Themes_Count) <= static_cast<unsigned>(index)) {
		return false;
	}
	ThemeControl const * theme = Themes_Items[index];
	if (!theme->Exists) {
		return false;
	}
	if (!theme->Normal) {
		return false;
	}
	// A theme bound to a side plays for that side's player only.
	if (HouseClass::CurrentPlayer != nullptr && theme->Side != -1
		&& HouseClass::CurrentPlayer->Type->SideIndex != theme->Side) {
		return false;
	}
	// In the campaign, a theme waits for the scenario it is introduced in.
	if (SessionClass::Instance.GameMode == 0 && ScenarioClass::Instance->TechLevel < theme->Scenario) {
		return false;
	}
	return true;
}

// gamemd 0x7211E0 ThemeClass::IsNormal(int)
bool ThemeClass::IsNormal(int index) const
{
	if (index != -3 && index != -2 && static_cast<unsigned>(index) < static_cast<unsigned>(Themes_Count)) {
		return Themes_Items[index]->Normal;
	}
	return false;
}
