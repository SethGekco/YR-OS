// VERIFIES 0x720940
// VERIFIES 0x721270
// VERIFIES 0x7209B0
// VERIFIES 0x720E50
// VERIFIES 0x721210
// VERIFIES 0x720940 (ThemeClass::GetName), 0x721270 (GetID), 0x7209B0
// (GetUIName), 0x720E50 (GetLength), 0x721210 (FindIndex). Expected values
// worked out by hand from the pseudocode.
#include "theme/themeclass.h"

#include <cstdio>
#include <cstring>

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
	static ThemeControl controls[2];
	std::memset(controls, 0, sizeof(controls));
	std::strcpy(controls[0].ID, "INTRO");
	controls[0].Length = 60.0f;
	std::strcpy(controls[1].ID, "GRINDER");
	controls[1].UIName[0] = u'G';
	controls[1].UIName[1] = u'r';
	controls[1].Length = 123.9f;
	ThemeControl * items[2] = {&controls[0], &controls[1]};
	ThemeClass theme{};
	theme.Themes.Items = items;
	theme.Themes.Count = 2;

	Check("GetName 1", theme.GetName(1) == controls[1].ID);
	Check("GetName out of range", std::strcmp(theme.GetName(2), "No theme") == 0);
	Check("GetName negative is out of range", std::strcmp(theme.GetName(static_cast<unsigned>(-1)), "No theme") == 0);
	Check("GetID 0", theme.GetID(0) == controls[0].ID);
	Check("GetID negative", std::strcmp(theme.GetID(-1), "none") == 0);
	Check("GetID out of range", std::strcmp(theme.GetID(2), "none") == 0);
	Check("GetUIName 1", theme.GetUIName(1) == controls[1].UIName && theme.GetUIName(1)[0] == u'G');
	Check("GetUIName out of range", theme.GetUIName(5) == nullptr);
	Check("GetLength truncates", theme.GetLength(1) == 123 && theme.GetLength(0) == 60);
	Check("GetLength out of range", theme.GetLength(7) == 0);
	Check("FindIndex case-insensitive", theme.FindIndex("grinder") == 1 && theme.FindIndex("Intro") == 0);
	Check("FindIndex unknown", theme.FindIndex("NOPE") == -1);
	Check("FindIndex empty", theme.FindIndex("") == -1);
	Check("FindIndex null", theme.FindIndex(nullptr) == -1);
	theme.Themes.Count = 0;
	Check("FindIndex in an empty list", theme.FindIndex("INTRO") == -1);
	Check("GetName in an empty list", std::strcmp(theme.GetName(0), "No theme") == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
